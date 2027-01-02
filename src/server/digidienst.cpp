#include "digidienst.h"
#include "digiauftrag.h"
#include "digibogen.h"
#include "digieingabe.h"
#include "digifreigabe.h"
#include "digifilm.h"
#include "digihilfen.h"
#include "digiregeln.h"
#include "digitexte.h"
#include "digianzeige.h"
#include "monitorfolge.h"

#include "kern/qsatz.h"
#include "kern/satz.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/formation.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/phasenstand.h"
#include "kern/punktzettel.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonDocument>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QSet>
#include <QTimer>

#include <algorithm>
#include <set>
#include <tuple>

namespace tz {

using namespace digi;

namespace {

bool gleicheAjsEintraege(const std::vector<AjsEintrag> &a, const std::vector<AjsEintrag> &b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const AjsEintrag &x, const AjsEintrag &y) {
               return x.tanz == y.tanz && x.startnummer == y.startnummer && x.wertungsrichterId == y.wertungsrichterId
                      && x.wert1 == y.wert1 && x.wert2 == y.wert2 && x.wert3 == y.wert3 && x.wert4 == y.wert4 && x.wert5 == y.wert5;
           });
}

// Die Reihenfolge zählt nicht: Jeder Bogen trägt seine Lifts neu ein.
bool gleicheLifts(const std::vector<Liftwertung> &a, const std::vector<Liftwertung> &b)
{
    const auto sortiert = [](const std::vector<Liftwertung> &l) {
        std::multiset<std::tuple<int, std::string, int>> m;
        for (const Liftwertung &x : l)
            m.emplace(x.startnummer, x.tanz, x.wertungsrichterId);
        return m;
    };
    return sortiert(a) == sortiert(b);
}

} // namespace

bool istLokaleAdresse(const QHostAddress &a)
{
    if (a.isLoopback())
        return true;
    bool ok = false;
    const quint32 v4 = a.toIPv4Address(&ok); // auch ::ffff:127.0.0.1
    return ok && (v4 >> 24) == 127;
}

QStringList digiAdressen(quint16 port)
{
    QList<QPair<int, QString>> liste;
    for (const QNetworkInterface &nic : QNetworkInterface::allInterfaces()) {
        const auto f = nic.flags();
        if (!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::IsRunning) || (f & QNetworkInterface::IsLoopBack))
            continue;
        for (const QNetworkAddressEntry &e : nic.addressEntries()) {
            const QHostAddress ip = e.ip();
            if (ip.protocol() != QAbstractSocket::IPv4Protocol || ip.isLoopback() || ip.isLinkLocal())
                continue;
            const quint32 v = ip.toIPv4Address();
            int rang = 3;
            if ((v >> 16) == 0xC0A8)
                rang = 0; // 192.168.x.x
            else if ((v >> 24) == 10)
                rang = 1;
            else if ((v >> 20) == 0xAC1)
                rang = 2; // 172.16–31
            // VPN-Tunnel und virtuelle Adapter erreichen die Geräte im WLAN meist nicht.
            if ((f & QNetworkInterface::IsPointToPoint) || nic.type() == QNetworkInterface::Virtual)
                rang += 10;
            const QString url = QStringLiteral("http://%1:%2/digi").arg(ip.toString()).arg(port);
            if (std::none_of(liste.begin(), liste.end(), [&](const auto &p) { return p.second == url; }))
                liste.append({rang, url});
        }
    }
    std::stable_sort(liste.begin(), liste.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    QStringList ergebnis;
    for (const auto &p : liste)
        ergebnis << p.second;
    return ergebnis;
}

DigiDienst::DigiDienst(QObject *eltern)
    : QObject(eltern)
    , m_zugang(m_stand, {[this] { return jetzt(); },
                         [this](const QString &art, const QString &text, const QJsonObject &daten) { protokolliere(art, text, daten); },
                         [this](bool sofort) { geaendert(sofort); },
                         [this] { emit statusGeaendert(); }})
    , m_uhr([] { return QDateTime::currentMSecsSinceEpoch(); })
    , m_takt(new QTimer(this))
{
    m_takt->setInterval(1000);
    connect(m_takt, &QTimer::timeout, this, &DigiDienst::pruefeVerbindungen);
    m_takt->start();
    // Entprellt schreiben: der Takt wird nur gestartet, wenn er nicht läuft,
    // damit Dauereingaben das Schreiben nicht immer weiter hinausschieben.
    m_ablageTakt = new QTimer(this);
    m_ablageTakt->setSingleShot(true);
    m_ablageTakt->setInterval(250);
    connect(m_ablageTakt, &QTimer::timeout, this, [this] {
        const QString vorher = ablageFehler();
        speichereAblage();
        if (ablageFehler() != vorher)
            emit statusGeaendert(); // Warnung am Turnierrechner zeigen oder wegnehmen
    });
}

DigiDienst::~DigiDienst()
{
    if (m_ablageTakt->isActive())
        speichereAblage();
}

void DigiDienst::zuruecksetzen()
{
    if (m_ablageTakt->isActive())
        speichereAblage(); // ausstehende Änderungen noch in die bisherige Datei
    m_ablageTakt->stop();
    m_ablagePfad.clear();
    m_ablageFehler.clear();
    m_schreibfehler = false;
    m_protokollBefund.clear();
    m_protokoll.leere();
    m_stand.pinTurniere.clear();
    m_stand.freigaben.clear();
    m_stand.boegen.clear();
    m_handstand.clear();
    m_countdowns.clear();
    m_zugang.leere();
    m_summenschluessel.clear();
    m_stand.veranstaltung = {};
    emit statusGeaendert();
}

void DigiDienst::setzeVeranstaltung(const Veranstaltung &v)
{
    pruefeHandaenderungen(v, m_bediener);
    m_stand.veranstaltung = v;
    m_zugang.ergaenzePins();
    bool geaendert = false;
    for (DigiFreigabe &f : m_stand.freigaben) {
        // Anderes Wertungsgericht, sonst dieselbe Runde: Die Freigabe folgt, alle übrigen werten ohne Unterbrechung weiter.
        const Turnier *t = nullptr;
        if (const Runde *r = findeRunde(m_stand.veranstaltung, f.turnierId, f.rundenIndex, &t)) {
            DigiFreigabe neu = f;
            neu.wertungsrichterIds = effektiveWertungsrichter(*t, *r);
            if (const std::string jetzt = digiAjsAbdruck(*r); nurGerichtGewechselt(f.ajsAbdruck, jetzt))
                neu.ajsAbdruck = jetzt; // absolute Wertung: der Abdruck nennt die Gruppen mit ihren Wertungsrichtern
            if (neu.wertungsrichterIds != f.wertungsrichterIds && !neu.wertungsrichterIds.empty() && passtNoch(m_stand.veranstaltung, neu)) {
                f.wertungsrichterIds = neu.wertungsrichterIds;
                for (auto &[schluessel, b] : m_stand.boegen) // die Bögen der übrigen gelten weiter
                    if (b.turnierId == f.turnierId && b.rundenIndex == f.rundenIndex && !b.ajsAbdruck.empty() && b.ajsAbdruck == f.ajsAbdruck
                        && std::find(neu.wertungsrichterIds.begin(), neu.wertungsrichterIds.end(), b.wertungsrichterId) != neu.wertungsrichterIds.end())
                        b.ajsAbdruck = neu.ajsAbdruck;
                f.ajsAbdruck = neu.ajsAbdruck;
                geaendert = true;
                QJsonObject d = rundenDaten(f.turnierId, f.rundenIndex, f.id);
                d["wertungsrichter"] = alsJson(f.wertungsrichterIds);
                protokolliere(QStringLiteral("freigabe_angepasst"),
                              QSATZ("%1: Freigabe %2 an das geänderte Wertungsgericht angepasst").arg(rundenText(f.turnierId, f.rundenIndex), f.id), d);
            }
        }
        const bool p = passtNoch(m_stand.veranstaltung, f);
        geaendert = geaendert || p != f.passt;
        f.passt = p;
    }
    for (const auto &[schluessel, b] : m_stand.boegen)
        if (b.abgesendet)
            trageBogenEin(m_stand.veranstaltung, b);
    if (geaendert)
        emit statusGeaendert();
    oeffneLaufendeRunden();
}

bool DigiDienst::wendeAn(Veranstaltung &v) const
{
    bool geaendert = false;
    for (const auto &[schluessel, b] : m_stand.boegen) {
        if (!b.abgesendet)
            continue;
        const Veranstaltung vorher = v;
        if (trageBogenEin(v, b)) {
            const Runde *alt = findeRunde(vorher, b.turnierId, b.rundenIndex);
            const Runde *neu = findeRunde(v, b.turnierId, b.rundenIndex);
            geaendert = geaendert || !alt || alt->wertungen != neu->wertungen
                        || alt->erfassteZettel != neu->erfassteZettel || !gleicheLifts(alt->lifts, neu->lifts)
                        || !gleicheAjsEintraege(alt->ajs.wertungen, neu->ajs.wertungen);
        }
    }
    return geaendert;
}

DigiDienst::Antwort DigiDienst::meldePaar(const QString &token, const QString &freigabeId, const QJsonObject &anfrage)
{
    Antwort fehler;
    Sitzung *s = sitzung(token, &fehler);
    if (!s)
        return fehler;
    const DigiFreigabe *f = freigabe(freigabeId);
    if (!f)
        return fehlerAntwort(404, "freigabe_unbekannt", QSATZ("Die Runde ist nicht (mehr) zur Wertung freigegeben."));
    const int wrId = s->wertungsrichterId;
    if (spalte(f->wertungsrichterIds, wrId) < 0 || wertetNicht(findeRunde(m_stand.veranstaltung, *f), wrId))
        return fehlerAntwort(403, "nicht_eingeteilt", QSATZ("Sie sind für diese Runde nicht eingeteilt."));
    if (!f->passt)
        return fehlerAntwort(409, "runde_geaendert", QSATZ("Die Runde wurde am Turnierrechner geändert."));
    if (!meldetPaare(m_stand.veranstaltung, *f))
        return fehlerAntwort(409, "nicht_moeglich", QSATZ("Hier lässt sich kein Paar melden."));
    const int nr = anfrage["startnummer"].toInt();
    if (const std::string grund = paarFehltHindernis(*findeTurnier(m_stand.veranstaltung, f->turnierId), f->rundenIndex, nr); !grund.empty())
        return fehlerAntwort(422, "startnummer", q(grund));
    QJsonObject d = rundenDaten(f->turnierId, f->rundenIndex, f->id);
    d["wertungsrichterId"] = wrId;
    d["startnummer"] = nr;
    protokolliere(QStringLiteral("paar_fehlt"),
                  QSATZ("%1, %2: Nr. %3 fehlt auf dem Bogen").arg(rundenText(f->turnierId, f->rundenIndex), wrText(wrId)).arg(nr), d);
    emit paarFehlt(f->turnierId, f->rundenIndex, wrId, nr);
    return {200, QJsonObject{{"gemeldet", true}, {"startnummer", nr}}};
}

QString DigiDienst::gibFrei(int turnierId, int rundenIndex, QString *fehler)
{
    const Runde *r = findeRunde(m_stand.veranstaltung, turnierId, rundenIndex);
    if (!r || !istAjsRunde(*r))
        return gibTanzFrei(turnierId, rundenIndex, -1, fehler);
    // AJS: nächster noch nicht (passend) freigegebener Tanz.
    const Turnier *t = findeTurnier(m_stand.veranstaltung, turnierId);
    const int n = static_cast<int>(effektiveTaenze(*t, *r).size());
    QString letzte;
    for (int i = 0; i < n; ++i) {
        const auto it = std::find_if(m_stand.freigaben.cbegin(), m_stand.freigaben.cend(), [&](const DigiFreigabe &f) {
            return f.turnierId == turnierId && f.rundenIndex == rundenIndex && f.tanz == i && f.passt && passtNoch(m_stand.veranstaltung, f);
        });
        if (it == m_stand.freigaben.cend())
            return gibTanzFrei(turnierId, rundenIndex, i, fehler);
        letzte = it->id;
    }
    if (letzte.isEmpty())
        return gibTanzFrei(turnierId, rundenIndex, 0, fehler); // Fehlermeldung der Prüfungen
    return letzte;
}

void DigiDienst::oeffneLaufendeRunden()
{
    for (const Turnier &t : m_stand.veranstaltung.turniere) {
        const int ri = t.ablauf.runde;
        if (!pinsFrei(t.id) || t.ablauf.schritt != Ablaufschritt::Wertung || ri < 0 || ri >= static_cast<int>(t.runden.size())
            || turnierstand(t).zustand != Turnierzustand::Laeuft)
            continue;
        const Runde &r = t.runden[static_cast<std::size_t>(ri)];
        if (r.eingabeart == Eingabeart::Kreuzsumme)
            continue;
        if (!istAjsRunde(r)) {
            gibTanzFrei(t.id, ri, -1); // schon passend offen: ändert nichts
            continue;
        }
        // AJS: Den Takt der Tänze gibt die Turnierleitung vor, von selbst öffnet nur der Anfang.
        // Waren Tänze schon fertig (PIN-Freigabe zurückgenommen und neu erteilt), geht es beim ersten offenen weiter.
        if (std::any_of(m_stand.freigaben.cbegin(), m_stand.freigaben.cend(),
                        [&](const DigiFreigabe &f) { return f.turnierId == t.id && f.rundenIndex == ri; }))
            continue;
        const std::vector<int> ids = effektiveWertungsrichter(t, r);
        const int n = static_cast<int>(effektiveTaenze(t, r).size());
        for (int i = 0; i < n; ++i) {
            const bool fertig = std::all_of(ids.begin(), ids.end(), [&](int wr) {
                const DigiBogen *b = bogen(t.id, ri, wr, i);
                return wertetNicht(&r, wr) || (b && b->abgesendet);
            });
            if (gibTanzFrei(t.id, ri, i).isEmpty() || !fertig)
                break;
        }
    }
}

QString DigiDienst::gibTanzFrei(int turnierId, int rundenIndex, int tanz, QString *fehler)
{
    if (const QString grund = freigabeHindernis(turnierId, rundenIndex, tanz); !grund.isEmpty()) {
        if (fehler)
            *fehler = grund;
        return {};
    }
    DigiFreigabe neu = neueFreigabe(m_stand.veranstaltung, turnierId, rundenIndex, tanz);
    const Abloesung bisher = loeseAb(m_stand, neu);
    protokolliere(bisher.eintraege);
    if (!bisher.schonFrei.isEmpty())
        return bisher.schonFrei;
    neu.id = zufallsKennung(8);
    protokolliere(uebernimmBoegen(m_stand, neu, bisher.geaendert));
    m_stand.freigaben.append(neu);
    m_stand.pinTurniere.insert(turnierId); // wer werten soll, muss sich anmelden können
    protokolliere({freigabeEintrag(m_stand.veranstaltung, neu)});
    geaendert(true);
    emit statusGeaendert();
    emit rundeFreigegeben(turnierId, rundenIndex, tanz);
    return neu.id;
}

void DigiDienst::protokolliere(const QList<Protokolleintrag> &eintraege)
{
    for (const Protokolleintrag &e : eintraege)
        protokolliere(e.art, e.text, e.daten);
}

void DigiDienst::sperre(int turnierId, int rundenIndex)
{
    bool gesperrt = false;
    for (int i = 0; i < m_stand.freigaben.size();) {
        if (m_stand.freigaben[i].turnierId == turnierId && m_stand.freigaben[i].rundenIndex == rundenIndex) {
            protokolliere(QStringLiteral("sperre"), QSATZ("%1 gesperrt").arg(rundenText(turnierId, rundenIndex)),
                          rundenDaten(turnierId, rundenIndex, m_stand.freigaben[i].id));
            m_stand.freigaben.removeAt(i);
            gesperrt = true;
        } else {
            ++i;
        }
    }
    if (gesperrt) {
        geaendert(true);
        emit statusGeaendert();
    }
}

bool DigiDienst::entsperreBogen(int turnierId, int rundenIndex, int wertungsrichterId, const QString &begruendung,
                                const QString &wer, int tanz)
{
    if (begruendung.trimmed().isEmpty())
        return false;
    const auto it = m_stand.boegen.find({turnierId, rundenIndex, wertungsrichterId, tanz});
    if (it == m_stand.boegen.end() || !it->second.abgesendet)
        return false;
    if (darfEntsperren && !darfEntsperren(it->second))
        return false;
    it->second.abgesendet = false;
    it->second.korrektur = true;
    ++it->second.revision; // R4-WT-2: daran ist eine wiederholte Abgabe von vorher zu erkennen
    it->second.fest.clear(); // alle Tänze wieder offen, danach neu unterschreiben
    it->second.unterschrift.clear();
    for (auto &[schluessel, bogen] : m_stand.boegen) // AJS: die Prüfsumme gilt für die ganze Runde
        if (bogen.turnierId == turnierId && bogen.rundenIndex == rundenIndex && bogen.wertungsrichterId == wertungsrichterId)
            bogen.wdsfPruefsumme = -1;
    it->second.uebernommen = false;
    it->second.zeitpunkt = jetzt();
    m_stand.pinTurniere.insert(turnierId); // das Digi ist zurückgegeben, der Wertungsrichter meldet sich neu an
    if (tanz >= 0)
        if (Turnier *t = findeTurnier(m_stand.veranstaltung, turnierId);
            t && rundenIndex >= 0 && rundenIndex < static_cast<int>(t->runden.size()))
            entferneAjsDigiWerte(t->runden[static_cast<std::size_t>(rundenIndex)], wertungsrichterId, tanz);
    QJsonObject d = rundenDaten(turnierId, rundenIndex, it->second.freigabeId);
    d["wertungsrichterId"] = wertungsrichterId;
    d["wer"] = wer.trimmed();
    d["begruendung"] = begruendung.trimmed();
    d["revision"] = it->second.revision;
    d["pruefsumme"] = it->second.pruefsumme;
    QString tanzText;
    if (tanz >= 0) {
        d["tanz"] = tanz;
        if (tanz < static_cast<int>(it->second.taenze.size()))
            tanzText = QStringLiteral(" (") + q(it->second.taenze[static_cast<std::size_t>(tanz)]) + QLatin1Char(')');
    }
    protokolliere(QStringLiteral("entsperrt"),
                  QSATZ("%1, %2%3: zur Korrektur geöffnet von %4 – Begründung: %5")
                      .arg(rundenText(turnierId, rundenIndex), wrText(wertungsrichterId), tanzText,
                           wer.trimmed().isEmpty() ? QSATZ("(ohne Namen)") : wer.trimmed(), begruendung.trimmed()),
                  d);
    geaendert(true);
    emit bogenEntsperrt(turnierId, rundenIndex, wertungsrichterId, tanz, begruendung.trimmed(), wer.trimmed());
    emit statusGeaendert();
    oeffneLaufendeRunden(); // waren die PINs zurückgenommen, ist die Runde noch zu
    return true;
}

QList<DigiFreigabe> DigiDienst::freigaben() const { return m_stand.freigaben; }

const DigiFreigabe *DigiDienst::freigabe(const QString &id) const
{
    for (const DigiFreigabe &f : m_stand.freigaben)
        if (f.id == id)
            return &f;
    return nullptr;
}

bool DigiDienst::setzePinFreigabe(int turnierId, bool frei, const QString &wer)
{
    const Turnier *t = findeTurnier(m_stand.veranstaltung, turnierId);
    if (!t || pinsFrei(turnierId) == frei)
        return false;
    if (frei) {
        m_stand.pinTurniere.insert(turnierId);
    } else {
        m_stand.pinTurniere.remove(turnierId);
        m_zugang.vergissScheine();
    }
    protokolliere(frei ? QStringLiteral("pins_frei") : QStringLiteral("pins_gesperrt"),
                  (frei ? QSATZ("%1: PINs freigegeben von %2") : QSATZ("%1: PIN-Freigabe zurückgenommen von %2"))
                      .arg(q(t->titel), wer.trimmed()),
                  QJsonObject{{"turnierId", turnierId}, {"wer", wer.trimmed()}});
    if (!frei) // ohne PIN-Freigabe wertet niemand; die Bögen bleiben für die nächste Freigabe liegen
        for (const DigiFreigabe &f : freigaben())
            if (f.turnierId == turnierId)
                sperre(turnierId, f.rundenIndex);
    geaendert(true);
    emit statusGeaendert();
    if (frei)
        oeffneLaufendeRunden();
    return true;
}

// --- Digi-App -----------------------------------------------------------------

bool DigiDienst::verwirfEntwurf(int turnierId, int rundenIndex, int wertungsrichterId, const QString &begruendung,
                                const QString &wer, int tanz)
{
    if (begruendung.trimmed().isEmpty())
        return false;
    auto it = m_stand.boegen.find({turnierId, rundenIndex, wertungsrichterId, tanz});
    if (it == m_stand.boegen.end() || it->second.abgesendet)
        return false;
    DigiBogen &b = it->second;
    b.revision += 1;
    b.verworfen += 1;
    b.fest.clear();
    b.gebiete.clear();
    b.punkte.clear();
    b.lifts.clear();
    b.werte.assign(b.tanz >= 0 ? 1 : b.taenze.size(), std::vector<int>(b.startnummern.size(), b.tanz >= 0 ? -1 : 0));
    b.werte2 = b.tanz >= 0 ? std::vector<std::vector<int>>(1, std::vector<int>(b.startnummern.size(), -1)) : std::vector<std::vector<int>>{};
    QJsonObject d = rundenDaten(turnierId, rundenIndex, b.freigabeId);
    d["wertungsrichterId"] = wertungsrichterId;
    d["tanz"] = tanz;
    d["revision"] = b.revision;
    d["verworfen"] = b.verworfen;
    d["wer"] = wer.trimmed();
    d["begruendung"] = begruendung.trimmed();
    protokolliere(QStringLiteral("entwurf_verworfen"), QSATZ("%1, %2: Entwurf verworfen von %3 – %4")
                      .arg(rundenText(turnierId, rundenIndex), wrText(wertungsrichterId), wer.trimmed(), begruendung.trimmed()), d);
    geaendert(true);
    emit entwurfGeaendert(turnierId, rundenIndex, wertungsrichterId, tanz);
    return true;
}

DigiDienst::Antwort DigiDienst::verwaltungsAktion(const QJsonObject &anfrage)
{
    const QString aktion = anfrage["aktion"].toString();
    const int wr = anfrage["wertungsrichterId"].toInt();
    const QString wer = anfrage["wer"].toString().trimmed().left(100);
    const QString begruendung = anfrage["begruendung"].toString().trimmed().left(500);
    bool ok = false;
    QString fehler;
    if (aktion == QLatin1String("sitzung_beenden")) ok = beendeSitzung(wr, wer);
    else if (aktion == QLatin1String("neue_pin")) ok = erneuerePin(wr, wer);
    else if (aktion == QLatin1String("entwurf_verwerfen")) {
        if (begruendung.isEmpty()) return fehlerAntwort(422, "begruendung_fehlt", QSATZ("Eine Begründung ist erforderlich."));
        ok = verwirfEntwurf(anfrage["turnierId"].toInt(), anfrage["runde"].toInt(), wr, begruendung, wer,
                            anfrage["tanz"].toInt(-1));
    } else if (aktion == QLatin1String("binden")) ok = bindeGeraet(wr, anfrage["name"].toString(), wer, &fehler);
    else if (aktion == QLatin1String("loesen")) ok = loeseBindung(wr, wer);
    else if (aktion == QLatin1String("geraetename")) ok = setzeGeraetename(wr, anfrage["name"].toString(), wer);
    else if (aktion == QLatin1String("tanz_freigeben")) {
        const int tanz = anfrage["tanz"].toInt(-1);
        const QString id = tanz < 0 ? gibFrei(anfrage["turnierId"].toInt(), anfrage["runde"].toInt(), &fehler)
                                    : gibTanzFrei(anfrage["turnierId"].toInt(), anfrage["runde"].toInt(), tanz, &fehler);
        if (!id.isEmpty()) return {200, QJsonObject{{"ok", true}, {"freigabe", id}}};
    } else if (aktion == QLatin1String("pins_freigeben") || aktion == QLatin1String("pins_zuruecknehmen"))
        ok = setzePinFreigabe(anfrage["turnierId"].toInt(), aktion == QLatin1String("pins_freigeben"), wer);
    else if (aktion == QLatin1String("uhr_starten"))
        ok = starteUhr(anfrage["turnierId"].toInt(), anfrage["runde"].toInt(), anfrage["tanz"].toInt(-1), anfrage["sekunden"].toInt());
    else if (aktion == QLatin1String("uhr_stoppen")) {
        stoppeUhr(anfrage["turnierId"].toInt(), anfrage["runde"].toInt(), anfrage["tanz"].toInt(-1));
        ok = true;
    } else return fehlerAntwort(400, "aktion_unbekannt", QSATZ("Unbekannte Verwaltungsaktion."));
    if (!ok) return fehlerAntwort(404, "aktion_nicht_moeglich", fehler.isEmpty() ? QSATZ("Aktion nicht möglich.") : fehler);
    return {200, QJsonObject{{"ok", true}}};
}

QString DigiDienst::spracheVorAnmeldung() const { return q(grundsprache(m_stand.veranstaltung)); }

bool DigiDienst::starteUhr(int turnierId, int rundenIndex, int tanz, int sekunden)
{
    if (sekunden < 5 || sekunden > 600)
        return false;
    for (const DigiFreigabe &f : std::as_const(m_stand.freigaben)) {
        if (f.turnierId != turnierId || f.rundenIndex != rundenIndex || f.tanz != tanz || !istAjs(f) || !f.passt)
            continue;
        const qint64 dauer = sekunden * qint64(1000);
        m_countdowns[{turnierId, rundenIndex, tanz}] = Countdown{jetzt() + dauer, dauer};
        emit statusGeaendert();
        return true;
    }
    return false;
}

void DigiDienst::stoppeUhr(int turnierId, int rundenIndex, int tanz)
{
    if (m_countdowns.erase({turnierId, rundenIndex, tanz}))
        emit statusGeaendert();
}

std::optional<qint64> DigiDienst::uhrRest(int turnierId, int rundenIndex, int tanz) const
{
    // Nach dem Ende bleibt „0:00“ noch stehen: Zeit zum Bestätigen.
    constexpr qint64 kNachlauf = 20000;
    const auto it = m_countdowns.find({turnierId, rundenIndex, tanz});
    if (it == m_countdowns.end() || it->second.ende - jetzt() < -kNachlauf)
        return std::nullopt;
    return it->second.ende - jetzt();
}

QJsonObject DigiDienst::status() const
{
    const qint64 nun = jetzt();
    QJsonArray freigaben;
    for (const DigiFreigabe &f : m_stand.freigaben) {
        QJsonArray wrs;
        for (int id : f.wertungsrichterIds) {
            if (wertetNicht(findeRunde(m_stand.veranstaltung, f), id))
                continue;
            QJsonObject o = m_zugang.geraetestatus(id, nun);
            ergaenzeBogenstatus(o, m_stand, f, id);
            o["gebunden"] = gebunden(id);
            o["geraetename"] = geraetename(id);
            wrs.append(o);
        }
        QJsonObject o = freigabestatus(m_stand.veranstaltung, f);
        const auto rest = uhrRest(f.turnierId, f.rundenIndex, f.tanz);
        o["uhrRestMs"] = rest ? QJsonValue(double(*rest)) : QJsonValue();
        o["wertungsrichter"] = wrs;
        freigaben.append(o);
    }
    QJsonArray alle;
    for (const QJsonValue &w : pinListe())
        alle.append(m_zugang.geraetestatus(w.toObject()["id"].toInt(), nun));
    return QJsonObject{{"version", kDigiSchnittstelle},
                       {"zeit", double(nun)},
                       {"freigaben", freigaben},
                       {"wertungsrichter", alle}};
}

void DigiDienst::meldeAlleBoegenDa(int turnierId, int rundenIndex, bool weitergeleitet, const QString &grund)
{
    const DigiRundenstand s = rundenstand(turnierId, rundenIndex);
    QJsonObject d = rundenDaten(turnierId, rundenIndex, {});
    d["eingeteilt"] = s.eingeteilt;
    d["da"] = s.da;
    d["weitergeleitet"] = weitergeleitet;
    d["grund"] = grund;
    protokolliere(QStringLiteral("alle_boegen"),
                  QSATZ("%1: Alle Bögen da (%2/%3), %4")
                      .arg(rundenText(turnierId, rundenIndex)).arg(s.da).arg(s.eingeteilt)
                      .arg(weitergeleitet ? QSATZ("zur Auswertung weitergeleitet") : grund), d);
}

DigiDienst::Antwort DigiDienst::auftrag(const QString &token, int akku, int laedt)
{
    Antwort fehler;
    Sitzung *s = sitzung(token, &fehler);
    if (!s)
        return fehler;
    const int wrId = s->wertungsrichterId;
    if ((akku >= 0 && akku != s->akku) || (laedt >= 0 && laedt != s->laedt)) {
        s->akku = akku >= 0 ? std::min(akku, 100) : s->akku;
        s->laedt = laedt >= 0 ? laedt : s->laedt;
        emit statusGeaendert();
    }
    const auto uhr = [this](const DigiFreigabe &f) -> std::optional<Uhrstand> {
        const auto rest = uhrRest(f.turnierId, f.rundenIndex, f.tanz);
        if (!rest)
            return std::nullopt;
        return Uhrstand{*rest, m_countdowns.at({f.turnierId, f.rundenIndex, f.tanz}).dauer};
    };
    return {200, QJsonObject{{"version", kDigiSchnittstelle},
                             {"pruefsummen", wdsfPruefsummen(m_stand, wrId)},
                             {"wertungsrichter", wrJson(m_stand.veranstaltung, wrId)},
                             {"veranstaltung", q(m_stand.veranstaltung.titel)},
                             {"veranstaltungskennung", q(m_stand.veranstaltung.kennung.empty() ? m_stand.veranstaltung.datumVon : m_stand.veranstaltung.kennung)}, // unterscheidet liegen gebliebene Bögen früherer Turniere
                             {"vorgabe", vorgabe(wrId)}, // nur diese Runde zeigt das Gerät; die übrigen braucht es zum Nachsenden und für die Prüfsumme
                             {"runden", rundenFuerGeraet(m_stand, wrId, s->geraet, uhr)}}};
}

DigiDienst::Antwort DigiDienst::oeffneFilmVon(const QString &token, const QJsonObject &anfrage)
{
    Antwort fehler;
    const Sitzung *s = sitzung(token, &fehler);
    if (!s)
        return fehler;
    const int wrId = s->wertungsrichterId;
    const QByteArray film = QByteArray::fromBase64(anfrage["film"].toString().toLatin1(), QByteArray::Base64UrlEncoding);
    const QByteArray kennung = filmKennungAus(film);
    if (kennung.isEmpty())
        return fehlerAntwort(422, "film_ungueltig", QSATZ("Der QR-Film ist beschädigt. Bitte noch einmal scannen."));
    const auto von = m_zugang.sitzungDesFilms(kennung);
    if (!von)
        return fehlerAntwort(404, "film_unbekannt", QSATZ("Der QR-Film gehört nicht zu diesem Turnierrechner."));
    if (von->wertungsrichterId != wrId) {
        protokolliere(QStringLiteral("film_abgewiesen"), QSATZ("%1: QR-Film von %2 abgewiesen").arg(wrText(wrId), wrText(von->wertungsrichterId)),
                      QJsonObject{{"wertungsrichterId", wrId}, {"filmVon", von->wertungsrichterId}, {"geraet", s->geraet}});
        return fehlerAntwort(403, "film_fremd", QSATZ("Der QR-Film gehört einem anderen Wertungsrichter."));
    }
    const std::optional<QJsonObject> inhalt = oeffneFilm(film, von->token);
    if (!inhalt)
        return fehlerAntwort(422, "film_ungueltig", QSATZ("Der QR-Film ist beschädigt. Bitte noch einmal scannen."));
    const int boegen = static_cast<int>((*inhalt)["boegen"].toArray().size());
    protokolliere(QStringLiteral("film"), QSATZ("%1: QR-Film mit %2 Bögen auf Gerät %3 gelesen").arg(wrText(wrId)).arg(boegen).arg(s->geraet),
                  QJsonObject{{"wertungsrichterId", wrId}, {"boegen", boegen}, {"geraet", s->geraet}});
    return {200, QJsonObject{{"inhalt", *inhalt}}};
}

DigiDienst::Antwort DigiDienst::speichereEntwurf(const QString &token, const QString &freigabeId,
                                                 const QJsonObject &anfrage)
{
    // Gleiche Prüfungen wie beim Absenden, aber ohne Vollständigkeitsprüfung
    // und ohne Sperre; ältere Revisionen werden ignoriert.
    QJsonObject a = anfrage;
    a["_entwurf"] = true;
    return sendeAb(token, freigabeId, a);
}

DigiDienst::Antwort DigiDienst::sendeAb(const QString &token, const QString &freigabeId, const QJsonObject &anfrage)
{
    const bool nurEntwurf = anfrage["_entwurf"].toBool(); // nur intern über speichereEntwurf gesetzt
    Antwort fehler;
    const Sitzung *s = sitzung(token, &fehler);
    if (!s)
        return fehler;
    const int wrId = s->wertungsrichterId;
    const DigiFreigabe *f = freigabe(freigabeId);
    if (!f)
        return fehlerAntwort(404, "freigabe_unbekannt", QSATZ("Die Runde ist nicht (mehr) zur Wertung freigegeben."));
    if (spalte(f->wertungsrichterIds, wrId) < 0 || wertetNicht(findeRunde(m_stand.veranstaltung, *f), wrId))
        return fehlerAntwort(403, "nicht_eingeteilt", QSATZ("Sie sind für diese Runde nicht eingeteilt."));
    if (anfrage.contains("wertungsrichterId") && anfrage["wertungsrichterId"].toInt() != wrId)
        return fehlerAntwort(403, "fremde_spalte", QSATZ("Es kann nur die eigene Wertung abgegeben werden."));
    if (!f->passt)
        return fehlerAntwort(409, "runde_geaendert", QSATZ("Die Runde wurde am Turnierrechner geändert."));

    DigiEingabe e;
    if (const auto a = istAjs(*f) ? pruefeAjsEingabe(m_stand, *f, wrId, anfrage, nurEntwurf, &e) : pruefeEingabe(m_stand, *f, wrId, anfrage, nurEntwurf, &e))
        return *a;
    if (!nurEntwurf && pruefeAbgabe)
        if (const QString grund = pruefeAbgabe(*f, wrId); !grund.isEmpty())
            return fehlerAntwort(409, "runde_geaendert", grund);
    return istAjs(*f) ? bucheAjs(*s, *f, e, nurEntwurf) : buche(*s, *f, e, nurEntwurf);
}

DigiBogen &DigiDienst::uebernimm(const Sitzung &s, const DigiFreigabe &f, const DigiEingabe &e)
{
    DigiBogen &b = m_stand.boegen[{f.turnierId, f.rundenIndex, s.wertungsrichterId, f.tanz}];
    b.freigabeId = f.id;
    b.turnierId = f.turnierId;
    b.rundenIndex = f.rundenIndex;
    b.wertungsrichterId = s.wertungsrichterId;
    b.startnummern = f.startnummern;
    b.taenze = f.taenze;
    b.werte = e.werte;
    b.fest = e.fest;
    b.revision = std::max(b.revision, e.revision);
    b.zeitpunkt = jetzt();
    b.geraet = s.geraet;
    return b;
}

DigiDienst::Antwort DigiDienst::bucheAjs(const Sitzung &s, const DigiFreigabe &f, const DigiEingabe &e, bool nurEntwurf)
{
    const int wrId = s.wertungsrichterId;
    const DigiBogen *alt = bogen(f.turnierId, f.rundenIndex, wrId, f.tanz);
    const DigiBogen vorher = alt ? *alt : DigiBogen{};
    DigiBogen &b = uebernimm(s, f, e);
    b.tanz = f.tanz;
    b.ajsAbdruck = f.ajsAbdruck;
    b.werte2 = e.werte2;
    QJsonObject d = rundenDaten(f.turnierId, f.rundenIndex, f.id);
    if (nurEntwurf) {
        protokolliere(QStringLiteral("entwurf"), QSATZ("%1, %2: AJS-Entwurf Rev. %3").arg(rundenText(f.turnierId, f.rundenIndex), wrText(wrId)).arg(b.revision), d);
        geaendert();
        emit entwurfGeaendert(b.turnierId, b.rundenIndex, b.wertungsrichterId, f.tanz);
        const int fehlend = fehlendeAjsWerte(m_stand.veranstaltung, f, b);
        return {200, QJsonObject{{"revision", b.revision}, {"fertig", fehlend == 0}, {"fehlend", fehlend}}};
    }
    b.abgesendet = true;
    const bool korrektur = b.korrektur;
    b.korrektur = false;
    b.unterschrift = e.unterschrift;
    const int wdsf = wdsfPruefsummeDerRunde(m_stand, f, wrId);
    for (auto &[k, bogen] : m_stand.boegen)
        if (bogen.turnierId == f.turnierId && bogen.rundenIndex == f.rundenIndex && bogen.wertungsrichterId == wrId)
            bogen.wdsfPruefsumme = wdsf; // Prüfsumme der ganzen Runde
    const QJsonObject bogenJson = ajsBogenJson(b);
    b.pruefsumme = pruefsummeUeber(bogenJson);
    if (!sichereAbgabe(b, vorher))
        return fehlerAntwort(503, "nicht_gespeichert", QSATZ("Der Turnierrechner kann die Wertung nicht speichern."));
    d["wertungsrichterId"] = wrId;
    d["tanz"] = f.tanz;
    d["bogen"] = bogenJson;
    d["pruefsumme"] = b.pruefsumme;
    d["kurz"] = kurzePruefsumme(b.pruefsumme); // die der WDSF steht nur verschlüsselt in der Ablage
    d["unterschrieben"] = !b.unterschrift.empty();
    protokolliere(korrektur ? QStringLiteral("ajs_korrektur") : QStringLiteral("ajs_absendung"),
                  QSATZ("%1, %2: AJS-Bogen für Tanz %3 Rev. %4 – Prüfsumme %5")
                      .arg(rundenText(f.turnierId, f.rundenIndex), wrText(wrId)).arg(f.tanz + 1).arg(b.revision)
                      .arg(kurzePruefsumme(b.pruefsumme)), d);
    const QJsonObject antwort{{"abgesendet", true}, {"revision", b.revision}, {"fertig", true},
                              {"pruefsumme", b.pruefsumme}, {"kurz", kurzePruefsumme(b.pruefsumme)}, {"wdsf", b.wdsfPruefsumme}};
    meldeAbgabe(b);
    return {200, antwort};
}

DigiDienst::Antwort DigiDienst::buche(const Sitzung &s, const DigiFreigabe &f, const DigiEingabe &e, bool nurEntwurf)
{
    const int wrId = s.wertungsrichterId;
    const DigiBogen *alt = bogen(f.turnierId, f.rundenIndex, wrId);
    const DigiBogen vorher = alt ? *alt : DigiBogen{};
    const DigiAenderungen neu = aenderungen(m_stand.veranstaltung, f, vorher, e);
    DigiBogen &b = uebernimm(s, f, e);
    b.gebiete = e.punkte.empty() ? std::vector<std::string>{} : e.gebiete;
    b.punkte = e.punkte;
    b.lifts = e.lifts;
    const int fertig = fertigeTaenze(m_stand.veranstaltung, f, b.werte, b.lifts);
    QJsonObject d = rundenDaten(f.turnierId, f.rundenIndex, f.id);
    d["wertungsrichterId"] = wrId;
    d["geraet"] = s.geraet;
    d["adresse"] = s.adresse;
    d["revision"] = b.revision;
    d["gesetzt"] = neu.gesetzt;
    d["aenderungen"] = neu.zellen;
    if (nurEntwurf) {
        protokolliere(QStringLiteral("entwurf"), QSATZ("%1, %2: Entwurf Rev. %3, %4 Werte gesetzt – %5")
                                                     .arg(rundenText(f.turnierId, f.rundenIndex), wrText(wrId))
                                                     .arg(b.revision)
                                                     .arg(neu.gesetzt)
                                                     .arg(zellenText(neu.zellen)),
                      d);
        geaendert();
        emit entwurfGeaendert(b.turnierId, b.rundenIndex, wrId, b.tanz);
        if (fertig != neu.fertigVorher)
            emit statusGeaendert();
        return {200, QJsonObject{{"revision", b.revision}, {"fertig", fertig}}}; // warum ein Tanz offen bleibt, sagt das Absenden
    }
    b.abgesendet = true;
    b.warnungBestaetigt = e.warnung;
    b.unterschrift = e.unterschrift;
    b.wdsfPruefsumme = wdsfPruefsummeDerRunde(m_stand, f, wrId);
    const bool korrektur = b.korrektur;
    b.korrektur = false;
    if (!sichereAbgabe(b, vorher))
        return fehlerAntwort(503, "nicht_gespeichert", QSATZ("Der Turnierrechner kann die Wertung nicht speichern."));
    // Vollständiger Bogen mit Prüfsumme über genau diese Angaben.
    const QJsonObject inhalt = bogenJson(b);
    const QString pruefsumme = pruefsummeUeber(inhalt);
    d["bogen"] = inhalt;
    d["pruefsumme"] = pruefsumme;
    d["warnungBestaetigt"] = e.warnung; // die Prüfsumme der WDSF steht nur verschlüsselt in der Ablage
    d["unterschrieben"] = !b.unterschrift.empty();
    protokolliere(korrektur ? QStringLiteral("korrektur") : QStringLiteral("absendung"),
                  QSATZ("%1, %2: %3 Rev. %4%5 – %6 – Prüfsumme %7")
                      .arg(rundenText(f.turnierId, f.rundenIndex), wrText(wrId),
                           korrektur ? QSATZ("Korrektur abgesendet") : QSATZ("Bogen abgesendet"))
                      .arg(b.revision)
                      .arg(e.warnung ? QSATZ(" (Abweichung bestätigt)") : QString(), zellenText(neu.zellen), pruefsumme.left(19)),
                  d);
    const QJsonObject antwort{{"abgesendet", true}, {"revision", b.revision}, {"fertig", fertig}, {"wdsf", b.wdsfPruefsumme}};
    meldeAbgabe(b);
    return {200, antwort};
}

void DigiDienst::meldeAbgabe(const DigiBogen &b)
{
    const int turnierId = b.turnierId, rundenIndex = b.rundenIndex, wrId = b.wertungsrichterId, tanz = b.tanz;
    m_handstand.erase({turnierId, rundenIndex, wrId, tanz}); // ab jetzt gilt der neue Bogen
    trageBogenEin(m_stand.veranstaltung, b);
    emit bogenAbgesendet(turnierId, rundenIndex, wrId, tanz);
    emit statusGeaendert();
}

} // namespace tz

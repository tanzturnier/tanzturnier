#include "digidienst.h"
#include "digiauftrag.h"
#include "digibogen.h"
#include "digieingabe.h"
#include "digifilm.h"
#include "digihilfen.h"
#include "digiregeln.h"
#include "digitexte.h"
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

// Kennungen wie Spalten sortieren: "B" vor "AA".
bool kennungKleiner(const std::string &a, const std::string &b)
{
    return a.size() != b.size() ? a.size() < b.size() : a < b;
}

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

QString zufallsKennung(int zeichen)
{
    // Ohne leicht verwechselbare Zeichen (0/O, 1/I/L).
    static const char kAlphabet[] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
    QString s;
    for (int i = 0; i < zeichen; ++i)
        s += QLatin1Char(kAlphabet[QRandomGenerator::system()->bounded(int(sizeof(kAlphabet) - 1))]);
    return s;
}

QString DigiDienst::zufallsToken(int zeichen) const
{
    return zufallsKennung(zeichen);
}

void DigiDienst::ergaenzePins()
{
    QSet<QString> vergeben;
    for (const QString &p : std::as_const(m_pins))
        vergeben.insert(p);
    const auto vorher = m_pins.size();
    for (const Wertungsrichter &w : m_stand.veranstaltung.wertungsrichter) {
        if (m_pins.contains(w.id))
            continue;
        QString pin;
        do
            pin = QStringLiteral("%1").arg(QRandomGenerator::system()->bounded(1000000), 6, 10, QLatin1Char('0'));
        while (vergeben.contains(pin));
        vergeben.insert(pin);
        m_pins.insert(w.id, pin);
    }
    if (m_pins.size() != vorher)
        geaendert();
}

void DigiDienst::zuruecksetzen()
{
    if (m_ablageTakt->isActive())
        speichereAblage(); // ausstehende Änderungen noch in die bisherige Datei
    m_ablageTakt->stop();
    m_ablagePfad.clear();
    m_ablageFehler.clear();
    m_schreibfehler = false;
    m_digisVon = m_rechner;
    m_protokollBefund.clear();
    m_protokoll.leere();
    m_fehlversuche.clear();
    m_pinFragen.clear();
    m_scheine.clear();
    m_digis.clear();
    m_pinTurniere.clear();
    m_stand.freigaben.clear();
    m_stand.boegen.clear();
    m_handstand.clear();
    m_countdowns.clear();
    m_sitzungen.clear();
    m_verdraengt.clear();
    m_beendet.clear();
    m_bindungen.clear();
    m_pins.clear();
    m_summenschluessel.clear();
    m_tokens.clear();
    m_stand.veranstaltung = {};
    emit statusGeaendert();
}

void DigiDienst::setzeVeranstaltung(const Veranstaltung &v)
{
    pruefeHandaenderungen(v, m_bediener);
    m_stand.veranstaltung = v;
    ergaenzePins();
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
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(m_stand.veranstaltung, turnierId, rundenIndex, &t);
    const bool ajs = istAjsRunde(*r);

    DigiFreigabe neu;
    neu.turnierId = turnierId;
    neu.rundenIndex = rundenIndex;
    neu.startnummern = r->startnummern;
    neu.taenze = effektiveTaenze(*t, *r);
    neu.wertungsrichterIds = effektiveWertungsrichter(*t, *r);
    neu.tanz = tanz;
    neu.ajsAbdruck = digiAjsAbdruck(*r);
    neu.bausteinAbdruck = schnappschussText(r->schnappschuss);
    // Schon passend freigegeben: bisherige ID. Nicht mehr passende Freigaben
    // der Runde (Runde geändert, anderes Verfahren) werden ersetzt.
    std::set<int> verwerfeTaenze; // AJS-Tänze mit geänderter Festlegung
    for (int i = 0; i < m_stand.freigaben.size();) {
        const DigiFreigabe &f = m_stand.freigaben[i];
        if (f.turnierId != turnierId || f.rundenIndex != rundenIndex) {
            ++i;
            continue;
        }
        const bool passend = f.passt && passtNoch(m_stand.veranstaltung, f);
        if (passend && f.tanz == tanz)
            return f.id;
        if (passend && (f.tanz < 0) == (tanz < 0)) {
            ++i; // anderer Tanz derselben AJS-Runde
            continue;
        }
        if (f.tanz >= 0 && f.ajsAbdruck != neu.ajsAbdruck)
            verwerfeTaenze.insert(f.tanz);
        protokolliere(QStringLiteral("freigabe_ersetzt"),
                      QSATZ("%1: Freigabe %2 ersetzt, die Runde wurde geändert").arg(rundenText(turnierId, rundenIndex), f.id),
                      rundenDaten(turnierId, rundenIndex, f.id));
        m_stand.freigaben.removeAt(i);
    }
    neu.id = zufallsToken(8);
    // Bögen derselben Runde (bei AJS desselben Tanzes) behalten, solange sie
    // zum Fingerabdruck passen.
    for (auto it = m_stand.boegen.begin(); it != m_stand.boegen.end();) {
        DigiBogen &b = it->second;
        // Nur Paare dazugekommen (z. B. eins, das auf dem Bogen fehlte): Der offene Bogen wächst mit,
        // die bisherigen Wertungen bleiben, zu bestätigen ist neu.
        if (b.turnierId == turnierId && b.rundenIndex == rundenIndex && tanz < 0 && b.tanz < 0 && !b.abgesendet && b.taenze == neu.taenze
            && b.startnummern.size() < neu.startnummern.size()
            && std::all_of(b.startnummern.begin(), b.startnummern.end(), [&](int nr) { return spalte(neu.startnummern, nr) >= 0; })) {
            const auto erweitere = [&](std::vector<std::vector<int>> &zeilen, int leer) {
                for (auto &z : zeilen) {
                    std::vector<int> n(neu.startnummern.size(), leer);
                    for (std::size_t s = 0; s < z.size() && s < b.startnummern.size(); ++s)
                        n[static_cast<std::size_t>(spalte(neu.startnummern, b.startnummern[s]))] = z[s];
                    z = std::move(n);
                }
            };
            erweitere(b.werte, 0);
            erweitere(b.punkte, -1);
            b.startnummern = neu.startnummern;
            b.fest.clear();
            b.unterschrift.clear();
            ++b.revision;
            QJsonObject d = rundenDaten(turnierId, rundenIndex, neu.id);
            d["wertungsrichterId"] = b.wertungsrichterId;
            d["werte"] = alsJson(b.werte);
            protokolliere(QStringLiteral("bogen_angepasst"),
                          QSATZ("%1, %2: Bogen an die geänderte Paarliste angepasst").arg(rundenText(turnierId, rundenIndex), wrText(b.wertungsrichterId)), d);
        }
        // Ein Tanz fällt weg oder kommt wieder dazu (WDSF): Was für die übrigen Tänze gewertet ist, bleibt; zu bestätigen ist neu.
        // Punkte je Gebiet und Lifts hängen an der Stelle des Tanzes und gibt es dort nicht.
        else if (b.turnierId == turnierId && b.rundenIndex == rundenIndex && tanz < 0 && b.tanz < 0 && !b.abgesendet && b.taenze != neu.taenze
                 && b.startnummern == neu.startnummern && b.werte.size() == b.taenze.size() && b.punkte.empty() && b.lifts.empty()
                 && std::any_of(neu.taenze.begin(), neu.taenze.end(), [&](const std::string &x) { return std::find(b.taenze.begin(), b.taenze.end(), x) != b.taenze.end(); })) {
            std::vector<std::vector<int>> werte;
            for (const std::string &x : neu.taenze) {
                const auto alt = std::find(b.taenze.begin(), b.taenze.end(), x);
                werte.push_back(alt == b.taenze.end() ? std::vector<int>(neu.startnummern.size(), 0) : b.werte[static_cast<std::size_t>(alt - b.taenze.begin())]);
            }
            b.werte = std::move(werte);
            b.taenze = neu.taenze;
            b.fest.clear();
            b.unterschrift.clear();
            ++b.revision;
            QJsonObject d = rundenDaten(turnierId, rundenIndex, neu.id);
            d["wertungsrichterId"] = b.wertungsrichterId;
            d["werte"] = alsJson(b.werte);
            protokolliere(QStringLiteral("bogen_angepasst"),
                          QSATZ("%1, %2: Bogen an die geänderten Tänze angepasst").arg(rundenText(turnierId, rundenIndex), wrText(b.wertungsrichterId)), d);
        }
        if (b.turnierId == turnierId && b.rundenIndex == rundenIndex
            && (b.tanz == tanz || (b.tanz < 0) != (tanz < 0) || verwerfeTaenze.count(b.tanz))) {
            const bool behalten = b.tanz == tanz && b.startnummern == neu.startnummern && b.taenze == neu.taenze
                                  && b.ajsAbdruck == neu.ajsAbdruck
                                  && !verwerfeTaenze.count(b.tanz);
            if (behalten) {
                b.freigabeId = neu.id;
            } else {
                QJsonObject d = rundenDaten(turnierId, rundenIndex, b.freigabeId);
                d["wertungsrichterId"] = b.wertungsrichterId;
                d["startnummern"] = alsJson(b.startnummern);
                d["werte"] = alsJson(b.werte);
                if (b.tanz >= 0) {
                    d["tanz"] = b.tanz;
                    d["werte2"] = alsJson(b.werte2);
                }
                d["revision"] = b.revision;
                d["abgesendet"] = b.abgesendet;
                protokolliere(QStringLiteral("bogen_verworfen"),
                              starterSatz(m_stand.veranstaltung, t,
                                          QSATZ("%1, %2: Bogen (Rev. %3) verworfen, Paare, Tänze oder Wertungsverfahren der "
                                             "Runde geändert"))
                                  .arg(rundenText(turnierId, rundenIndex), wrText(b.wertungsrichterId))
                                  .arg(b.revision),
                              d);
                it = m_stand.boegen.erase(it);
                continue;
            }
        }
        ++it;
    }
    m_stand.freigaben.append(neu);
    m_pinTurniere.insert(turnierId); // wer werten soll, muss sich anmelden können
    QJsonObject d = rundenDaten(turnierId, rundenIndex, neu.id);
    d["startnummern"] = alsJson(neu.startnummern);
    QJsonArray taenze;
    for (const auto &tz : neu.taenze)
        taenze.append(q(tz));
    d["taenze"] = taenze;
    d["wertungsrichter"] = alsJson(neu.wertungsrichterIds);
    if (ajs) {
        d["tanz"] = tanz;
        d["verfahren"] = q(r->ajs.regeln.verfahren);
        d["fassung"] = q(r->ajs.regeln.fassung);
        protokolliere(QStringLiteral("freigabe"),
                      starterSatz(m_stand.veranstaltung, t, QSATZ("%1: %2 freigegeben (AJS %3, %4 Paare, %5 Wertungsrichter)"))
                          .arg(rundenText(turnierId, rundenIndex), q(neu.taenze[static_cast<std::size_t>(tanz)]),
                               q(r->ajs.regeln.fassung))
                          .arg(neu.startnummern.size())
                          .arg(neu.wertungsrichterIds.size()),
                      d);
    } else {
        protokolliere(QStringLiteral("freigabe"),
                      starterSatz(m_stand.veranstaltung, t, QSATZ("%1 freigegeben (%2 Paare, %3 Tänze, %4 Wertungsrichter)"))
                                                      .arg(rundenText(turnierId, rundenIndex))
                                                      .arg(neu.startnummern.size())
                                                      .arg(neu.taenze.size())
                                                      .arg(neu.wertungsrichterIds.size()),
                      d);
    }
    geaendert(true);
    emit statusGeaendert();
    emit rundeFreigegeben(turnierId, rundenIndex, tanz);
    return neu.id;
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
    m_pinTurniere.insert(turnierId); // das Digi ist zurückgegeben, der Wertungsrichter meldet sich neu an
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

void DigiDienst::erzeugePins()
{
    m_pins.clear();
    m_tokens.clear();
    m_scheine.clear();
    for (auto it = m_sitzungen.cbegin(); it != m_sitzungen.cend(); ++it)
        m_verdraengt.insert(it.key(), it->wertungsrichterId);
    m_sitzungen.clear();
    ergaenzePins();
    protokolliere(QStringLiteral("pins_neu"), QSATZ("Neue PINs für alle Wertungsrichter, alle Geräte abgemeldet"), {});
    geaendert(true);
    emit statusGeaendert();
}

bool DigiDienst::setzePinFreigabe(int turnierId, bool frei, const QString &wer)
{
    const Turnier *t = findeTurnier(m_stand.veranstaltung, turnierId);
    if (!t || pinsFrei(turnierId) == frei)
        return false;
    if (frei) {
        m_pinTurniere.insert(turnierId);
    } else {
        m_pinTurniere.remove(turnierId);
        m_scheine.clear();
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

std::vector<const Turnier *> DigiDienst::pinfreieTurniere(int wertungsrichterId) const
{
    std::vector<const Turnier *> liste;
    for (const Turnier &t : m_stand.veranstaltung.turniere) {
        if (!pinsFrei(t.id))
            continue;
        const Turnierzustand z = turnierstand(t).zustand;
        if (z == Turnierzustand::Abgeschlossen || z == Turnierzustand::Ausgefallen)
            continue;
        // Runden können ein eigenes Wertungsgericht haben.
        const bool dabei = !wertungsrichterId || spalte(t.wertungsrichterIds, wertungsrichterId) >= 0
                           || std::any_of(t.runden.begin(), t.runden.end(), [&](const Runde &r) {
                                  return spalte(effektiveWertungsrichter(t, r), wertungsrichterId) >= 0;
                              });
        if (dabei)
            liste.push_back(&t);
    }
    return liste;
}

QJsonArray DigiDienst::offeneTurniere() const
{
    QJsonArray a;
    for (const Turnier *t : pinfreieTurniere()) {
        QString flaeche;
        for (const Flaeche &f : m_stand.veranstaltung.flaechen)
            if (f.id == t->flaecheId)
                flaeche = q(f.halle.empty() ? f.kuerzel : f.kuerzel.empty() ? f.halle : f.halle + " · " + f.kuerzel);
        a.append(QJsonObject{{"id", t->id}, {"name", q(turnierTitel(*t))}, {"flaeche", flaeche}});
    }
    return a;
}

// --- Digi-App -----------------------------------------------------------------

QJsonObject DigiDienst::stelleScheinAus(int wertungsrichterId, const QString &geraet)
{
    const qint64 nun = jetzt();
    m_scheine.removeIf([nun](const auto &e) { return e->bis < nun; });
    const QString schein = zufallsToken(24);
    m_scheine.insert(schein, {wertungsrichterId, geraet, nun + 120000});
    QJsonArray turniere;
    for (const Turnier *t : pinfreieTurniere(wertungsrichterId))
        turniere.append(q(t->titel));
    const QJsonObject wr = wrJson(m_stand.veranstaltung, wertungsrichterId);
    return {{"gefunden", true}, {"schein", schein}, {"turniere", turniere},
            {"wr", QJsonObject{{"kennung", wr["kennung"]}, {"name", wr["name"]}}}};
}

int DigiDienst::Pinbremse::fehlversuch(qint64 nun, int grenze)
{
    fehler.removeIf([nun](qint64 t) { return nun - t > 60'000; });
    gueltig.removeIf([nun](const QHash<int, qint64>::iterator &x) { return nun - x.value() > 600'000; });
    fehler.append(nun);
    const int n = static_cast<int>(fehler.size());
    if (n >= grenze + gueltig.size()) {
        fehler.clear();
        gesperrtBis = nun + 30'000;
    }
    return n;
}

QJsonObject DigiDienst::fragePin(const QString &pin, const QString &geraet, const QHostAddress &von)
{
    const qint64 nun = jetzt();
    const QString adresse = von.toString();
    Pinbremse &bremse = m_pinFragen[adresse];
    if (bremse.gesperrtBis > nun)
        return {{"gefunden", false}, {"sekunden", int((bremse.gesperrtBis - nun + 999) / 1000)}};
    const QString p = pin.trimmed();
    const int wrId = p.isEmpty() || geraet.isEmpty() ? 0 : m_pins.key(p, 0);
    if (wrId && findeWertungsrichter(m_stand.veranstaltung, wrId) && !pinfreieTurniere(wrId).empty()) {
        bremse.gueltig.insert(wrId, nun);
        return stelleScheinAus(wrId, geraet);
    }
    // Eine PIN für den anderen Saal ist kein Angriff: mehr Spielraum als bei der
    // Anmeldung, aber zu wenig zum Durchprobieren von einer Million PINs.
    bremse.fehlversuch(nun, 10);
    return {{"gefunden", false}};
}

QJsonObject DigiDienst::werteOhnePin(const QString &geraet)
{
    const int wrId = digiWertungsrichter(geraet);
    return wrId && digiFest(geraet) && bereit(wrId) ? stelleScheinAus(wrId, geraet) : QJsonObject{{"gefunden", false}};
}

bool DigiDienst::bereit(int wertungsrichterId) const
{
    for (const Turnier *t : pinfreieTurniere(wertungsrichterId)) {
        bool freigegeben = false;
        for (const DigiFreigabe &f : m_stand.freigaben) {
            if (f.turnierId != t->id)
                continue;
            freigegeben = true;
            if (f.passt && spalte(f.wertungsrichterIds, wertungsrichterId) >= 0 && !wertetNicht(findeRunde(m_stand.veranstaltung, f), wertungsrichterId)
                && !rundeFertig(f.turnierId, f.rundenIndex, wertungsrichterId))
                return true;
        }
        if (!freigegeben)
            return true;
    }
    return false;
}

int DigiDienst::digiWertungsrichter(const QString &geraet) const
{
    for (auto it = m_bindungen.cbegin(); it != m_bindungen.cend(); ++it)
        if (it->geraet == geraet && findeWertungsrichter(m_stand.veranstaltung, it.key()))
            return it.key();
    return 0;
}

QJsonObject DigiDienst::digiStand(const QString &geraet) const
{
    const int wrId = digiFest(geraet) ? digiWertungsrichter(geraet) : 0;
    const QJsonObject wr = wrId ? wrJson(m_stand.veranstaltung, wrId) : QJsonObject();
    QStringList freigaben;
    for (const DigiFreigabe &f : m_stand.freigaben)
        freigaben << f.id + (f.passt ? QLatin1Char('+') : QLatin1Char('-'));
    return {{"turniere", offeneTurniere()},
            {"wr", wrId ? QJsonValue(QJsonObject{{"kennung", wr["kennung"]}, {"name", wr["name"]}}) : QJsonValue()},
            {"bereit", wrId && bereit(wrId)},
            {"name", m_digis.value(geraet).name},
            {"freigaben", freigaben.join(QLatin1Char(' '))}};
}

QString DigiDienst::digiText(const QString &geraet) const
{
    const Digi d = m_digis.value(geraet);
    return d.name.isEmpty() ? d.digi : d.name + QStringLiteral(" (") + d.digi + QLatin1Char(')');
}

void DigiDienst::digiZurueck(const QString &geraet)
{
    QList<Sitzung> offen;
    for (const Sitzung &s : std::as_const(m_sitzungen))
        if (s.geraet == geraet)
            offen << s;
    for (const Sitzung &s : std::as_const(offen))
        abmelden(s.token);
}

void DigiDienst::bindeDigi(const QString &geraet, const QString &digi, const QString &wer)
{
    Digi &d = m_digis[geraet];
    d.digi = digi;
    if (d.fest)
        return;
    d.fest = true;
    protokolliere(QStringLiteral("digi_gebunden"), QSATZ("Digi %1 fest an diesen Turnierrechner gebunden von %2").arg(digiText(geraet), wer.trimmed()),
                  QJsonObject{{"digi", digi}, {"name", d.name}, {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
}

bool DigiDienst::ordneDigiZu(const QString &geraet, const QString &digi, int wertungsrichterId, const QString &wer)
{
    if (geraet.isEmpty() || !findeWertungsrichter(m_stand.veranstaltung, wertungsrichterId))
        return false;
    bindeDigi(geraet, digi, wer);
    m_bindungen.removeIf([&](const auto &e) { return e->geraet == geraet; });
    m_bindungen[wertungsrichterId] = Bindung{geraet, m_digis.value(geraet).name};
    protokolliere(QStringLiteral("digi_zugeordnet"), QSATZ("Digi %1 fest %2 zugeordnet von %3").arg(digiText(geraet), wrText(wertungsrichterId), wer.trimmed()),
                  QJsonObject{{"digi", digi}, {"wertungsrichterId", wertungsrichterId}, {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
    return true;
}

bool DigiDienst::loeseDigi(const QString &geraet, const QString &grund)
{
    const auto it = m_digis.find(geraet);
    if (it == m_digis.end() || !it->fest)
        return false;
    it->fest = false;
    m_bindungen.removeIf([&](const auto &e) { return e->geraet == geraet; });
    protokolliere(QStringLiteral("digi_geloest"), QSATZ("Digi %1 nicht mehr fest an diesen Turnierrechner gebunden: %2").arg(digiText(geraet), grund.trimmed()),
                  QJsonObject{{"digi", it->digi}, {"grund", grund.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
    return true;
}

void DigiDienst::benenneDigi(const QString &geraet, const QString &digi, const QString &name, const QString &wer)
{
    const QString neu = name.trimmed().left(40);
    Digi &d = m_digis[geraet];
    d.digi = digi;
    if (d.name == neu)
        return;
    d.name = neu;
    for (Bindung &b : m_bindungen)
        if (b.geraet == geraet)
            b.name = neu;
    protokolliere(QStringLiteral("digi_benannt"), QSATZ("Digi %1 heißt jetzt „%2“ (%3)").arg(digi, neu, wer.trimmed()),
                  QJsonObject{{"digi", digi}, {"name", neu}, {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
}

QString DigiDienst::geraetText(int wertungsrichterId, const QString &geraet) const
{
    const QString name = m_bindungen.value(wertungsrichterId).name;
    return name.isEmpty() ? geraet : geraet + QStringLiteral(" (") + name + QLatin1Char(')');
}

void DigiDienst::beendeSitzungenVon(int wertungsrichterId)
{
    QStringList tokens;
    for (auto it = m_sitzungen.cbegin(); it != m_sitzungen.cend(); ++it)
        if (it->wertungsrichterId == wertungsrichterId)
            tokens << it.key();
    for (const QString &token : std::as_const(tokens)) {
        m_beendet.insert(token, wertungsrichterId);
        m_sitzungen.remove(token);
    }
}

bool DigiDienst::beendeSitzung(int wertungsrichterId, const QString &wer)
{
    bool vorhanden = false;
    for (const Sitzung &s : m_sitzungen)
        vorhanden = vorhanden || s.wertungsrichterId == wertungsrichterId;
    if (!vorhanden)
        return false;
    beendeSitzungenVon(wertungsrichterId);
    protokolliere(QStringLiteral("sitzung_beendet"), QSATZ("%1: Sitzung beendet von %2").arg(wrText(wertungsrichterId), wer.trimmed()),
                  QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
    return true;
}

bool DigiDienst::erneuerePin(int wertungsrichterId, const QString &wer)
{
    if (!findeWertungsrichter(m_stand.veranstaltung, wertungsrichterId))
        return false;
    QSet<QString> vergeben;
    for (const QString &p : std::as_const(m_pins))
        vergeben.insert(p);
    QString neu;
    do
        neu = QStringLiteral("%1").arg(QRandomGenerator::system()->bounded(1000000), 6, 10, QLatin1Char('0'));
    while (vergeben.contains(neu));
    m_pins[wertungsrichterId] = neu;
    m_tokens[wertungsrichterId] = zufallsToken(16);
    beendeSitzungenVon(wertungsrichterId);
    protokolliere(QStringLiteral("pin_neu"), QSATZ("%1: neue PIN von %2").arg(wrText(wertungsrichterId), wer.trimmed()),
                  QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
    return true;
}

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

bool DigiDienst::bindeGeraet(int wertungsrichterId, const QString &name, const QString &wer, QString *fehler)
{
    for (const Sitzung &s : m_sitzungen) {
        if (s.wertungsrichterId != wertungsrichterId)
            continue;
        m_bindungen[wertungsrichterId] = Bindung{s.geraet, name.trimmed().left(80)};
        protokolliere(QStringLiteral("geraet_gebunden"), QSATZ("%1 an %2 gebunden von %3")
                          .arg(wrText(wertungsrichterId), geraetText(wertungsrichterId, s.geraet), wer.trimmed()),
                      QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"geraet", s.geraet},
                                  {"name", name.trimmed().left(80)}, {"wer", wer.trimmed()}});
        geaendert(true);
        emit statusGeaendert();
        return true;
    }
    if (fehler)
        *fehler = QSATZ("Der Wertungsrichter ist nicht angemeldet.");
    return false;
}

bool DigiDienst::loeseBindung(int wertungsrichterId, const QString &wer)
{
    if (!m_bindungen.remove(wertungsrichterId))
        return false;
    protokolliere(QStringLiteral("bindung_geloest"), QSATZ("Gerätebindung von %1 durch %2 gelöst")
                      .arg(wrText(wertungsrichterId), wer.trimmed()),
                  QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
    return true;
}

bool DigiDienst::setzeGeraetename(int wertungsrichterId, const QString &name, const QString &wer)
{
    if (!m_bindungen.contains(wertungsrichterId))
        return false;
    m_bindungen[wertungsrichterId].name = name.trimmed().left(80);
    protokolliere(QStringLiteral("geraetename"), QSATZ("Gerätename für %1 von %2 geändert")
                      .arg(wrText(wertungsrichterId), wer.trimmed()),
                  QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"name", m_bindungen[wertungsrichterId].name},
                              {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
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

QString DigiDienst::pin(int wertungsrichterId) const { return m_pins.value(wertungsrichterId); }

QString DigiDienst::anmeldeToken(int wertungsrichterId)
{
    if (!findeWertungsrichter(m_stand.veranstaltung, wertungsrichterId))
        return {};
    QString &t = m_tokens[wertungsrichterId];
    if (t.isEmpty()) {
        t = zufallsToken(16);
        geaendert(); // gedruckte QR-Codes müssen einen Neustart überstehen
    }
    return t;
}

QString DigiDienst::spracheVorAnmeldung() const { return q(grundsprache(m_stand.veranstaltung)); }

QJsonArray DigiDienst::pinListe() const
{
    std::vector<const Wertungsrichter *> liste;
    for (const Wertungsrichter &w : m_stand.veranstaltung.wertungsrichter)
        liste.push_back(&w);
    std::stable_sort(liste.begin(), liste.end(),
                     [](const Wertungsrichter *a, const Wertungsrichter *b) { return kennungKleiner(a->kennung, b->kennung); });
    QJsonArray a;
    for (const Wertungsrichter *w : liste) {
        QJsonObject o = wrJson(m_stand.veranstaltung, w->id);
        o["pin"] = m_pins.value(w->id);
        a.append(o);
    }
    return a;
}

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
    QHash<int, const Sitzung *> jeWr;
    for (const Sitzung &s : m_sitzungen)
        jeWr.insert(s.wertungsrichterId, &s);
    const auto geraetJson = [&](int wrId) {
        QJsonObject o = wrJson(m_stand.veranstaltung, wrId);
        const Sitzung *s = jeWr.value(wrId, nullptr);
        o["angemeldet"] = s != nullptr;
        o["verbunden"] = s && s->verbunden;
        o["letzterKontakt"] = s ? QJsonValue(double(s->letzterKontakt)) : QJsonValue();
        o["sekundenSeitKontakt"] = s ? QJsonValue(double((nun - s->letzterKontakt) / 1000)) : QJsonValue();
        o["akku"] = s && s->akku >= 0 ? QJsonValue(s->akku) : QJsonValue();
        o["laedt"] = s && s->laedt >= 0 ? QJsonValue(s->laedt == 1) : QJsonValue();
        o["geraet"] = s ? s->geraet : QString();
        o["adresse"] = s ? s->adresse : QString();
        return o;
    };

    QJsonArray freigaben;
    for (const DigiFreigabe &f : m_stand.freigaben) {
        const Turnier *t = nullptr;
        findeRunde(m_stand.veranstaltung, f.turnierId, f.rundenIndex, &t);
        QJsonArray wrs;
        for (int id : f.wertungsrichterIds) {
            if (wertetNicht(findeRunde(m_stand.veranstaltung, f), id))
                continue;
            QJsonObject o = geraetJson(id);
            const DigiBogen *b = bogen(f.turnierId, f.rundenIndex, id, f.tanz);
            if (istAjs(f)) {
                o["fertig"] = b && fehlendeAjsWerte(m_stand.veranstaltung, f, *b) == 0;
                o["fehlend"] = b ? fehlendeAjsWerte(m_stand.veranstaltung, f, *b) : static_cast<int>(f.startnummern.size()) * ajsVorgabe(m_stand.veranstaltung, f, id).werte;
                o["pruefsumme"] = b ? b->pruefsumme : QString();
                o["kurz"] = b ? kurzePruefsumme(b->pruefsumme) : QString();
            } else {
                o["fertig"] = b ? fertigeTaenze(m_stand.veranstaltung, f, b->werte, b->lifts) : 0;
                o["taenze"] = static_cast<int>(f.taenze.size());
            }
            o["abgesendet"] = b && b->abgesendet;
            o["uebernommen"] = b && b->uebernommen;
            o["wdsf"] = b ? b->wdsfPruefsumme : -1;
            o["unterschrieben"] = b && !b->unterschrift.empty();
            o["verworfen"] = b ? b->verworfen : 0;
            o["gebunden"] = m_bindungen.contains(id);
            o["geraetename"] = m_bindungen.value(id).name;
            o["warnungBestaetigt"] = b && b->abgesendet && b->warnungBestaetigt;
            wrs.append(o);
        }
        freigaben.append(QJsonObject{{"id", f.id},
                                     {"turnierId", f.turnierId},
                                     {"turnier", t ? q(turnierTitel(*t)) : QString()},
                                     {"runde", f.rundenIndex},
                                     {"rundenName", t && f.passt ? q(rundenName(*t, f.rundenIndex)) : QString()},
                                     {"art", istAjs(f) ? "ajs" : (istEndrunde(m_stand.veranstaltung, f) ? "plaetze" : "kreuze")},
                                     {"tanz", f.tanz},
                                     {"tanzName", istAjs(f) && f.tanz < static_cast<int>(f.taenze.size()) ? q(f.taenze[static_cast<std::size_t>(f.tanz)]) : QString()},
                                     {"dauer", istAjs(f) && findeRunde(m_stand.veranstaltung, f) && f.passt ? ajsMusikdauer(*findeRunde(m_stand.veranstaltung, f), f.tanz) : 0},
                                     {"uhrRestMs", [&] { const auto u = uhrRest(f.turnierId, f.rundenIndex, f.tanz); return u ? QJsonValue(double(*u)) : QJsonValue(); }()},
                                     {"passt", f.passt},
                                     {"wertungsrichter", wrs}});
    }
    QJsonArray alle;
    for (const QJsonValue &w : pinListe()) {
        QJsonObject o = geraetJson(w.toObject()["id"].toInt());
        alle.append(o);
    }
    return QJsonObject{{"version", kDigiSchnittstelle},
                       {"zeit", double(nun)},
                       {"freigaben", freigaben},
                       {"wertungsrichter", alle}};
}

DigiRundenstand DigiDienst::rundenstand(int turnierId, int rundenIndex) const
{
    DigiRundenstand stand;
    const Runde *r = findeRunde(m_stand.veranstaltung, turnierId, rundenIndex);
    if (!r)
        return stand;

    QList<const DigiFreigabe *> relevante;
    for (const DigiFreigabe &f : m_stand.freigaben)
        if (f.turnierId == turnierId && f.rundenIndex == rundenIndex && f.passt)
            relevante.append(&f);

    const Turnier *turnier = findeTurnier(m_stand.veranstaltung, turnierId);
    if (!turnier)
        return stand;
    const int erwarteteTaenze = istAjsRunde(*r) ? static_cast<int>(effektiveTaenze(*turnier, *r).size()) : 1;
    int passendeFreigaben = 0;
    for (const DigiFreigabe *f : relevante) {
        if (istAjs(*f)) {
            ++passendeFreigaben;
            for (int wr : f->wertungsrichterIds)
                if (ajsGruppeVon(r->ajs, wr) >= 0 && !wertetNicht(r, wr)) {
                    ++stand.eingeteilt;
                    const DigiBogen *b = bogen(turnierId, rundenIndex, wr, f->tanz);
                    if (b && b->abgesendet && b->uebernommen)
                        ++stand.da;
                    if (b && b->korrektur)
                        stand.befunde << QSATZ("%1: Bogen von %2 ist zur Korrektur geöffnet.")
                                           .arg(q(f->taenze[static_cast<std::size_t>(f->tanz)]), wrText(wr));
                }
        } else {
            ++passendeFreigaben;
            for (int wr : f->wertungsrichterIds) {
                ++stand.eingeteilt;
                const DigiBogen *b = bogen(turnierId, rundenIndex, wr);
                if (b && b->abgesendet && b->uebernommen)
                    ++stand.da;
                if (b && b->warnungBestaetigt)
                    stand.befunde << QSATZ("%1: %2 statt Vorgabe (bestätigt).")
                                       .arg(wrText(wr), rundenText(turnierId, rundenIndex));
                if (b && b->korrektur)
                    stand.befunde << QSATZ("%1: Bogen ist zur Korrektur geöffnet.").arg(wrText(wr));
                if (b && b->abgesendet && !b->werte.empty())
                    if (const auto g = gebieteVon(m_stand.veranstaltung, *f, wr); !g.empty())
                        for (const QString &s : punktBefunde(m_stand.veranstaltung, *f, g, b->gebiete == g ? b->punkte : std::vector<std::vector<int>>{}, b->werte[0]))
                            stand.befunde << QSATZ("%1: %2").arg(wrText(wr), s);
            }
            // Lift (F I 6.7.2), auch vom Papier: ab der Mehrheit der Wertungsrichter muss disqualifiziert werden.
            for (const std::string &tanz : f->taenze)
                for (int nr : f->startnummern) {
                    const auto k = std::count_if(r->lifts.begin(), r->lifts.end(), [&](const Liftwertung &l) { return l.startnummer == nr && l.tanz == tanz; });
                    if (!k || r->einzelvortrag)
                        continue;
                    stand.befunde << (2 * k > static_cast<int>(f->wertungsrichterIds.size())
                                          ? QSATZ("%1, Nr. %2: %3 von %4 Wertungsrichtern werten Lift. Disqualifikation Pflicht (TSO F I 6.7.2).")
                                          : QSATZ("%1, Nr. %2: %3 von %4 Wertungsrichtern werten Lift."))
                                         .arg(q(tanz)).arg(nr).arg(k).arg(f->wertungsrichterIds.size());
                }
            // Lift-Verstoß (G I 17.6): die Mehrzahl der Wertungsrichter einer Gruppe gibt 0 Punkte in TQ.
            for (const Wrgruppe &g : r->wrGruppen)
                for (std::size_t s = 0; s < f->startnummern.size(); ++s) {
                    int null = 0;
                    for (int wr : g.wertungsrichterIds)
                        if (const DigiBogen *b = bogen(turnierId, rundenIndex, wr); b && b->abgesendet && b->gebiete == g.gebiete)
                            null += std::any_of(b->punkte.begin(), b->punkte.end(), [&](const auto &z) { return s < z.size() && z[s] == 0; });
                    if (2 * null > static_cast<int>(g.wertungsrichterIds.size()))
                        stand.befunde << QSATZ("Nr. %1: %2 von %3 Wertungsrichtern geben 0 Punkte in TQ (Lift). Disqualifikation prüfen (TSO G 17.6).")
                                             .arg(f->startnummern[s]).arg(null).arg(g.wertungsrichterIds.size());
                }
        }
    }
    stand.freigegeben = passendeFreigaben == erwarteteTaenze && passendeFreigaben > 0;
    stand.alleDa = stand.freigegeben && stand.eingeteilt > 0 && stand.da == stand.eingeteilt;
    return stand;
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

QJsonArray DigiDienst::rundenUebersicht() const
{
    QJsonArray a;
    for (const Turnier &t : m_stand.veranstaltung.turniere)
        for (int i = 0; i < static_cast<int>(t.runden.size()); ++i) {
            const Runde &r = t.runden[static_cast<std::size_t>(i)];
            QString freigabeId;
            bool passt = true;
            for (const DigiFreigabe &f : m_stand.freigaben)
                if (f.turnierId == t.id && f.rundenIndex == i) {
                    freigabeId = f.id;
                    passt = f.passt;
                }
            QJsonObject o{{"turnierId", t.id},
                          {"turnier", q(turnierTitel(t))},
                          {"runde", i},
                          {"rundenName", q(rundenName(t, i))},
                          {"art", erfassungsartKennung(erfassungsart(r))},
                          {"paare", static_cast<int>(r.startnummern.size())},
                          {"digital", r.eingabe == Eingabeweg::Digital},
                          {"freigabe", freigabeId.isEmpty() ? QJsonValue() : QJsonValue(freigabeId)},
                          {"passt", passt},
                          {"pins", pinsFrei(t.id)}};
            // Starterbezeichnung (Schritt 8) nur, wenn sie von „Paare“ abweicht:
            // die Nutzlast für Einzel bleibt unverändert. Die Seite setzt den
            // Text über textContent ein (stammt aus einer Regeldatei).
            const Starterbezeichnung b = starterbezeichnung(t, regelnDesTurniers(m_stand.veranstaltung, t));
            if (!b.standard())
                o["starter"] = q(b.mehrzahl);
            a.append(o);
        }
    return a;
}

void DigiDienst::pruefeVerbindungen()
{
    const qint64 nun = jetzt();
    bool geaendert = false;
    for (Sitzung &s : m_sitzungen) {
        const bool v = nun - s.letzterKontakt <= m_frist;
        geaendert = geaendert || v != s.verbunden;
        s.verbunden = v;
    }
    if (geaendert)
        emit statusGeaendert();
}

DigiDienst::Sitzung *DigiDienst::sitzung(const QString &token, Antwort *fehler)
{
    const auto it = m_sitzungen.find(token);
    if (it == m_sitzungen.end()) {
        *fehler = m_beendet.contains(token)
                      ? fehlerAntwort(401, "sitzung_beendet", QSATZ("Diese Sitzung wurde am Turnierrechner beendet."))
                      : m_verdraengt.contains(token)
                      ? fehlerAntwort(401, "verdraengt", QSATZ("Auf einem anderen Gerät angemeldet."))
                      : fehlerAntwort(401, "sitzung_unbekannt", QSATZ("Bitte neu anmelden."));
        return nullptr;
    }
    Sitzung &s = *it;
    s.letzterKontakt = jetzt();
    if (!s.verbunden) {
        s.verbunden = true;
        emit statusGeaendert();
    }
    return &s;
}

DigiDienst::Antwort DigiDienst::anmelden(const QJsonObject &anfrage, const QHostAddress &von)
{
    const qint64 nun = jetzt();
    const QString adresse = von.toString();
    Pinbremse &bremse = m_fehlversuche[adresse];
    if (bremse.gesperrtBis > nun) {
        Antwort a = fehlerAntwort(429, "zu_viele_versuche", QSATZ("Zu viele falsche Eingaben. Bitte kurz warten."));
        a.inhalt["sekunden"] = int((bremse.gesperrtBis - nun + 999) / 1000);
        protokolliere(QStringLiteral("anmeldung_abgewiesen"),
                      QSATZ("Anmeldeversuch von %1 während der Sperre abgewiesen").arg(adresse),
                      QJsonObject{{"adresse", adresse}, {"geraet", anfrage["geraet"].toString().left(64)}});
        return a;
    }
    const QString schein = anfrage["schein"].toString();
    const Schein ausgestellt = schein.isEmpty() ? Schein{} : m_scheine.value(schein);
    if (!schein.isEmpty() && (ausgestellt.bis < nun || !findeWertungsrichter(m_stand.veranstaltung, ausgestellt.wertungsrichterId)))
        return fehlerAntwort(401, "schein_ungueltig", QSATZ("Bitte die PIN noch einmal eingeben."));
    // Mit Schein zählt die Kennung der App: Ein Gerät heißt überall gleich.
    const QString geraet = schein.isEmpty() ? anfrage["geraet"].toString().left(64) : ausgestellt.geraet;
    if (geraet.isEmpty())
        return fehlerAntwort(400, "geraet_fehlt", QSATZ("Gerätekennung fehlt."));

    const QString pin = anfrage["pin"].toString().trimmed();
    const QString token = anfrage["token"].toString().trimmed();
    int wrId = ausgestellt.wertungsrichterId;
    bool perToken = false;
    for (auto it = m_pins.cbegin(); it != m_pins.cend() && !wrId && !pin.isEmpty(); ++it)
        if (it.value() == pin)
            wrId = it.key();
    for (auto it = m_tokens.cbegin(); it != m_tokens.cend() && !wrId && !token.isEmpty(); ++it)
        if (it.value() == token) {
            wrId = it.key();
            perToken = true;
        }
    if (!wrId || !findeWertungsrichter(m_stand.veranstaltung, wrId)) {
        const QString grund = perToken || !token.isEmpty() ? QStringLiteral("token_ungueltig")
                                                            : QStringLiteral("pin_falsch");
        const int versuch = bremse.fehlversuch(nun, 5);
        // Eingegebene PINs und Tokens nie ins Protokoll.
        protokolliere(QStringLiteral("anmeldung_fehlgeschlagen"),
                      QSATZ("Anmeldung abgelehnt (%1, %2. Fehlversuch) von %3, Gerät %4")
                          .arg(grund == QLatin1String("pin_falsch") ? QSATZ("PIN unbekannt") : QSATZ("QR-Code ungültig"))
                          .arg(versuch)
                          .arg(adresse, geraet),
                      QJsonObject{{"grund", grund}, {"versuch", versuch}, {"geraet", geraet}, {"adresse", adresse}});
        if (bremse.gesperrtBis > nun) {
            protokolliere(QStringLiteral("anmeldung_gesperrt"),
                          QSATZ("Adresse %1 nach %2 Fehlversuchen für 30 s gesperrt").arg(adresse).arg(versuch),
                          QJsonObject{{"adresse", adresse}, {"geraet", geraet}, {"sekunden", 30}});
        }
        return perToken || !token.isEmpty()
                   ? fehlerAntwort(401, "token_ungueltig", QSATZ("Der QR-Code ist nicht mehr gültig. Bitte PIN eingeben."))
                   : fehlerAntwort(401, "pin_falsch", QSATZ("PIN unbekannt."));
    }
    bremse.gueltig.insert(wrId, nun);

    if (const auto gebunden = m_bindungen.constFind(wrId); gebunden != m_bindungen.cend()
        && gebunden->geraet != geraet) {
        protokolliere(QStringLiteral("anmeldung_abgewiesen"),
                      QSATZ("%1: Anmeldung von gebundenem Gerät %2 abgewiesen (gebunden an %3)")
                          .arg(wrText(wrId), geraet, gebunden->geraet),
                      QJsonObject{{"wertungsrichterId", wrId}, {"geraet", geraet},
                                  {"gebundenesGeraet", gebunden->geraet}, {"grund", "gebunden"}});
        return fehlerAntwort(409, "geraet_gebunden", QSATZ("Dieser Wertungsrichter ist an ein anderes Gerät gebunden."));
    }

    // Schon auf einem anderen Gerät angemeldet? Erst nach Rückfrage verdrängen.
    QStringList bisherige;
    bool anderesGeraet = false, andererVerbunden = false;
    for (auto it = m_sitzungen.cbegin(); it != m_sitzungen.cend(); ++it)
        if (it->wertungsrichterId == wrId) {
            bisherige << it.key();
            if (it->geraet != geraet) {
                anderesGeraet = true;
                andererVerbunden = andererVerbunden || it->verbunden;
            }
        }
    if (anderesGeraet && !anfrage["ersetzen"].toBool()) {
        Antwort a = fehlerAntwort(409, "bereits_angemeldet",
                                  QSATZ("Dieser Wertungsrichter ist schon auf einem anderen Gerät angemeldet."));
        a.inhalt["wertungsrichter"] = wrJson(m_stand.veranstaltung, wrId);
        a.inhalt["andererVerbunden"] = andererVerbunden;
        return a;
    }
    for (const QString &alt : std::as_const(bisherige)) {
        const Sitzung vorher = m_sitzungen.value(alt);
        if (vorher.geraet != geraet) {
            m_verdraengt.insert(alt, wrId);
            protokolliere(QStringLiteral("verdraengt"),
                          QSATZ("%1: Gerät %2 (%3) durch Gerät %4 (%5) ersetzt")
                              .arg(wrText(wrId), vorher.geraet, vorher.adresse, geraet, adresse),
                          QJsonObject{{"wertungsrichterId", wrId},
                                      {"altesGeraet", vorher.geraet},
                                      {"alteAdresse", vorher.adresse},
                                      {"geraet", geraet},
                                      {"adresse", adresse}});
        }
        m_sitzungen.remove(alt);
    }
    if (perToken)
        m_tokens[wrId] = zufallsToken(16); // Einmal-Token verbraucht
    m_scheine.remove(schein);
    protokolliere(QStringLiteral("anmeldung"),
                  QSATZ("%1 angemeldet (%2) von %3, Gerät %4")
                      .arg(wrText(wrId), perToken ? QSATZ("QR-Code") : schein.isEmpty() ? QSATZ("PIN") : QSATZ("Digi-App"), adresse, geraet),
                  QJsonObject{{"wertungsrichterId", wrId},
                              {"weg", perToken ? "token" : schein.isEmpty() ? "pin" : "app"},
                              {"geraet", geraet},
                              {"adresse", adresse}});
    geaendert();

    Sitzung s;
    s.token = zufallsToken(32);
    s.wertungsrichterId = wrId;
    s.geraet = geraet;
    s.adresse = adresse;
    s.letzterKontakt = nun;
    m_sitzungen.insert(s.token, s);
    emit statusGeaendert();
    return {200, QJsonObject{{"version", kDigiSchnittstelle}, {"sitzung", s.token}, {"wertungsrichter", wrJson(m_stand.veranstaltung, wrId)}}};
}

DigiDienst::Antwort DigiDienst::abmelden(const QString &token)
{
    const Sitzung s = m_sitzungen.value(token);
    if (!m_sitzungen.remove(token))
        return fehlerAntwort(401, "sitzung_unbekannt", QSATZ("Bitte neu anmelden."));
    protokolliere(QStringLiteral("abmeldung"), QSATZ("%1 abgemeldet, Gerät %2").arg(wrText(s.wertungsrichterId), s.geraet),
                  QJsonObject{{"wertungsrichterId", s.wertungsrichterId}, {"geraet", s.geraet}, {"adresse", s.adresse}});
    geaendert();
    emit statusGeaendert();
    return {200, QJsonObject{{"abgemeldet", true}}};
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
    // Meist ist die Sitzung des alten Geräts gerade durch diese Anmeldung verdrängt worden.
    QString alte;
    int von = 0;
    for (auto it = m_sitzungen.cbegin(); it != m_sitzungen.cend() && !von; ++it)
        if (filmKennung(it.key()) == kennung) {
            alte = it.key();
            von = it->wertungsrichterId;
        }
    for (const auto *liste : {&m_verdraengt, &m_beendet})
        for (auto it = liste->cbegin(); it != liste->cend() && !von; ++it)
            if (filmKennung(it.key()) == kennung) {
                alte = it.key();
                von = it.value();
            }
    if (!von)
        return fehlerAntwort(404, "film_unbekannt", QSATZ("Der QR-Film gehört nicht zu diesem Turnierrechner."));
    if (von != wrId) {
        protokolliere(QStringLiteral("film_abgewiesen"), QSATZ("%1: QR-Film von %2 abgewiesen").arg(wrText(wrId), wrText(von)),
                      QJsonObject{{"wertungsrichterId", wrId}, {"filmVon", von}, {"geraet", s->geraet}});
        return fehlerAntwort(403, "film_fremd", QSATZ("Der QR-Film gehört einem anderen Wertungsrichter."));
    }
    const std::optional<QJsonObject> inhalt = oeffneFilm(film, alte);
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

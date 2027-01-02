// Dauerhafte Ablage des Digi-Zustands (`<name>.digi`) und Anbindung des
// Protokolls (`<name>.digiprotokoll`). Teil von DigiDienst, eigene Datei,
// damit die Gerätelogik in digidienst.cpp übersichtlich bleibt.
//
// Entscheidung (ADR „Digi-Zustand in Begleitdateien“): eigene Datei statt
// Abschnitt in der Veranstaltungsdatei, weil
//   - der Zustand bei jedem Tastendruck am Gerät wechselt, die
//     Veranstaltungsdatei aber über den 300-ms-Modellabgleich und den
//     Speichertakt der Oberfläche geschrieben wird (keine Kopplung, kein
//     Mitschreiben der ganzen Veranstaltung je Entwurf),
//   - er Geheimnisse enthält (PINs, Einmal-Tokens, Sitzungen), die nicht mit
//     der Veranstaltungsdatei weitergegeben werden sollen (Mail, Archiv),
//   - das Veranstaltungsformat unverändert bleibt.
// PINs stehen im Klartext darin, weil die WR-PIN-Liste jederzeit erneut
// gedruckt werden muss; die Datei wird mit Rechten nur für den Besitzer
// angelegt (unter Windows wirkungslos, siehe arc42 Risiken).
#include "digidienst.h"
#include "digizustand.h"
#include "monitorfolge.h"

#include "daten/speicher.h"
#include "kern/qsatz.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimer>

#include <algorithm>
#include <map>

namespace tz {

using namespace digi;

namespace {

constexpr int kAblageVersion = 1;
constexpr int kEntprelltMs = 250;
constexpr int kNochmalMs = 2000; // nach einem Schreibfehler
constexpr QFileDevice::Permissions kNurBesitzer = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

QString zeitstempel(qint64 ms)
{
    return QDateTime::fromMSecsSinceEpoch(ms).toString(QStringLiteral("yyyyMMdd-HHmmss"));
}

} // namespace

QString DigiDienst::begleitdatei(const QString &veranstaltungsPfad, const QString &endung)
{
    if (veranstaltungsPfad.isEmpty())
        return {};
    const QFileInfo i(veranstaltungsPfad);
    return i.absolutePath() + QLatin1Char('/') + i.completeBaseName() + QLatin1Char('.') + endung;
}

void DigiDienst::geaendert(bool sofort)
{
    if (m_ablagePfad.isEmpty())
        return;
    if (sofort)
        speichereAblage();
    else if (!m_ablageTakt->isActive())
        m_ablageTakt->start(kEntprelltMs);
}

bool DigiDienst::sichereAbgabe(DigiBogen &b, const DigiBogen &vorher)
{
    const bool schonGemeldet = m_schreibfehler;
    if (speichereAblage())
        return true;
    b.abgesendet = false;
    b.korrektur = vorher.korrektur;
    b.warnungBestaetigt = vorher.warnungBestaetigt;
    b.pruefsumme = vorher.pruefsumme;
    if (!schonGemeldet) { // das Gerät wiederholt alle paar Sekunden, einmal genügt
        QJsonObject d = rundenDaten(b.turnierId, b.rundenIndex, b.freigabeId);
        d["wertungsrichterId"] = b.wertungsrichterId;
        d["revision"] = b.revision;
        protokolliere(QStringLiteral("abgabe_nicht_gespeichert"),
                      QSATZ("%1, %2: Abgabe nicht angenommen, sie ließ sich nicht speichern – %3")
                          .arg(rundenText(b.turnierId, b.rundenIndex), wrText(b.wertungsrichterId), m_ablageFehler), d);
    }
    emit entwurfGeaendert(b.turnierId, b.rundenIndex, b.wertungsrichterId, b.tanz);
    emit statusGeaendert();
    return false;
}

void DigiDienst::setzeRechnerkennung(const QString &k)
{
    m_rechner = k;
    pruefeDigiHerkunft();
}

void DigiDienst::pruefeDigiHerkunft()
{
    if (m_rechner.isEmpty() || m_digisVon == m_rechner)
        return;
    m_digisVon = m_rechner;
    // Bindungen aus dem Browser (andere Form der Kennung) gelten weiter.
    static const QRegularExpression app(QStringLiteral("^[A-Z0-9]{1,8}-[0-9a-f]{16}$"));
    const auto geloest = m_bindungen.removeIf([&](const auto &e) { return app.match(e->geraet).hasMatch(); });
    if (geloest || !m_digis.isEmpty()) {
        m_digis.clear();
        protokolliere(QStringLiteral("digi_bindungen_geloest"),
                      QSATZ("Ablage eines anderen Turnierrechners: feste Bindungen der Digi-Apps gelöst, bitte neu zuordnen"),
                      QJsonObject{{"zuordnungen", int(geloest)}});
        emit statusGeaendert();
    }
    geaendert();
}

QString DigiDienst::ablageFehler() const
{
    return !m_ablageFehler.isEmpty() ? m_ablageFehler : m_protokoll.fehler();
}

void DigiDienst::protokolliere(const QString &art, const QString &text, QJsonObject daten)
{
    const QString vorher = ablageFehler();
    m_protokoll.haengeAn(art, text, std::move(daten), jetzt());
    if (ablageFehler() != vorher) // Warnung zeigen oder wegnehmen; später, der Aufrufer ist noch mitten in der Änderung
        QMetaObject::invokeMethod(this, &DigiDienst::statusGeaendert, Qt::QueuedConnection);
    geaendert(); // Anker (letzte Nummer/Hash) im Zustand nachziehen
    emit protokollErweitert();
}

DigiProtokollPruefung DigiDienst::pruefeProtokoll() const
{
    DigiProtokollPruefung p = m_protokoll.pruefe(m_protokoll.letzteNr(), m_protokoll.letzterHash());
    // Ein beim Laden erkannter Befund bleibt sichtbar, auch wenn danach
    // stimmig weitergeschrieben (und der Anker erneuert) wurde.
    if (!m_protokollBefund.isEmpty()) {
        p.text = QSATZ("Beim Laden festgestellt: %1 – seitdem: %2").arg(m_protokollBefund, p.text);
        p.ok = false;
    }
    return p;
}

QJsonObject DigiDienst::zustandAlsJson() const
{
    QJsonArray pins, tokens, sitzungen, verdraengt, beendet, bindungen, freigaben, boegen;
    for (auto it = m_pins.cbegin(); it != m_pins.cend(); ++it)
        pins.append(QJsonObject{{"wr", it.key()}, {"pin", it.value()}});
    for (auto it = m_tokens.cbegin(); it != m_tokens.cend(); ++it)
        tokens.append(QJsonObject{{"wr", it.key()}, {"token", it.value()}});
    for (const Sitzung &s : m_sitzungen)
        sitzungen.append(QJsonObject{{"token", s.token},
                                     {"wr", s.wertungsrichterId},
                                     {"geraet", s.geraet},
                                     {"adresse", s.adresse},
                                     {"letzterKontakt", double(s.letzterKontakt)}});
    for (auto it = m_verdraengt.cbegin(); it != m_verdraengt.cend(); ++it)
        verdraengt.append(QJsonObject{{"token", it.key()}, {"wr", it.value()}});
    for (auto it = m_beendet.cbegin(); it != m_beendet.cend(); ++it)
        beendet.append(QJsonObject{{"token", it.key()}, {"wr", it.value()}});
    for (auto it = m_bindungen.cbegin(); it != m_bindungen.cend(); ++it)
        bindungen.append(QJsonObject{{"wr", it.key()}, {"geraet", it->geraet}, {"name", it->name}});
    for (const DigiFreigabe &f : m_stand.freigaben)
        freigaben.append(freigabeAlsJson(f));
    for (const auto &[schluessel, b] : m_stand.boegen)
        boegen.append(bogenAlsJson(b));
    QJsonArray pinTurniere;
    for (int id : m_stand.pinTurniere)
        pinTurniere.append(id);
    QJsonArray digis;
    for (auto it = m_digis.cbegin(); it != m_digis.cend(); ++it)
        digis.append(QJsonObject{{"geraet", it.key()}, {"digi", it->digi}, {"name", it->name}, {"fest", it->fest}});
    return QJsonObject{{"format", "tanzturnier-digi"},
                       {"version", kAblageVersion},
                       {"veranstaltung", QString::fromStdString(m_stand.veranstaltung.titel)},
                       {"gespeichert", double(jetzt())},
                       {"pins", pins},
                       {"pinTurniere", pinTurniere}, // additiv 2026-12-25
                       {"digis", digis},             // additiv 2026-12-25
                       {"rechner", m_digisVon},      // additiv 2026-12-25: für ihn gelten die Kennungen in digis
                       {"tokens", tokens},
                       {"sitzungen", sitzungen},
                       {"verdraengt", verdraengt},
                       {"beendet", beendet},
                       {"bindungen", bindungen},
                       {"freigaben", freigaben},
                       {"boegen", boegen},
                       {"summen", verschluesselteSummen(m_stand, m_pins, m_summenschluessel)}, // additiv 2026-12-26
                       {"protokoll", QJsonObject{{"nr", double(m_protokoll.letzteNr())},
                                                 {"hash", m_protokoll.letzterHash()},
                                                 {"befund", m_protokollBefund}}}};
}

bool DigiDienst::ladeZustand(const QJsonObject &o, QStringList *verworfen)
{
    if (o["format"].toString() != QLatin1String("tanzturnier-digi") || o["version"].toInt() < 1
        || o["version"].toInt() > kAblageVersion)
        return false;
    ladeZugang(o);
    m_stand.pinTurniere.clear();
    m_stand.freigaben.clear();
    m_stand.boegen.clear();
    m_handstand.clear();
    m_summenschluessel.clear();
    for (const QJsonValue &v : o["freigaben"].toArray())
        if (const DigiFreigabe f = freigabeAus(v); !f.id.isEmpty())
            m_stand.freigaben.append(f);
    for (const QJsonValue &v : o["pinTurniere"].toArray())
        m_stand.pinTurniere.insert(v.toInt());
    if (!o.contains("pinTurniere")) // ältere Datei: wo schon gewertet wird, sind die PINs verteilt
        for (const DigiFreigabe &f : std::as_const(m_stand.freigaben))
            m_stand.pinTurniere.insert(f.turnierId);
    for (const QJsonValue &v : o["boegen"].toArray()) {
        DigiBogen b;
        if (leseBogen(v, &b))
            m_stand.boegen[{b.turnierId, b.rundenIndex, b.wertungsrichterId, b.tanz}] = b;
        else
            *verworfen << QSATZ("%1, %2: Bogen mit unpassender Form verworfen")
                              .arg(rundenText(b.turnierId, b.rundenIndex), wrText(b.wertungsrichterId));
    }
    for (int wr : leseSummen(o["summen"].toArray(), m_pins, m_stand, m_summenschluessel))
        *verworfen << QSATZ("%1: Prüfsummen passen nicht zur PIN oder wurden verändert, verworfen").arg(wrText(wr));
    return true;
}

void DigiDienst::ladeZugang(const QJsonObject &o)
{
    m_pins.clear();
    m_digis.clear();
    m_tokens.clear();
    m_sitzungen.clear();
    m_verdraengt.clear();
    m_beendet.clear();
    m_bindungen.clear();
    for (const QJsonValue &v : o["pins"].toArray())
        if (const QString pin = v["pin"].toString(); !pin.isEmpty())
            m_pins.insert(v["wr"].toInt(), pin);
    for (const QJsonValue &v : o["tokens"].toArray())
        if (const QString t = v["token"].toString(); !t.isEmpty())
            m_tokens.insert(v["wr"].toInt(), t);
    for (const QJsonValue &v : o["sitzungen"].toArray()) {
        Sitzung s;
        s.token = v["token"].toString();
        s.wertungsrichterId = v["wr"].toInt();
        s.geraet = v["geraet"].toString();
        s.adresse = v["adresse"].toString();
        s.letzterKontakt = v["letzterKontakt"].toInteger();
        s.verbunden = false; // erst mit dem nächsten Kontakt
        if (!s.token.isEmpty())
            m_sitzungen.insert(s.token, s);
    }
    for (const QJsonValue &v : o["verdraengt"].toArray())
        m_verdraengt.insert(v["token"].toString(), v["wr"].toInt());
    for (const QJsonValue &v : o["beendet"].toArray())
        m_beendet.insert(v["token"].toString(), v["wr"].toInt());
    for (const QJsonValue &v : o["bindungen"].toArray())
        if (const QString g = v["geraet"].toString(); !g.isEmpty())
            m_bindungen.insert(v["wr"].toInt(), Bindung{g, v["name"].toString()});
    for (const QJsonValue &v : o["digis"].toArray())
        if (const QString g = v["geraet"].toString(); !g.isEmpty())
            m_digis.insert(g, {v["digi"].toString(), v["name"].toString(), v["fest"].toBool()});
    m_digisVon = o["rechner"].toString();
}

bool DigiDienst::speichereAblage()
{
    m_ablageTakt->stop();
    if (m_ablagePfad.isEmpty())
        return true;
    const bool protokollOffen = !m_protokoll.schreibeOffene(); // R4-DB-3, vor dem Zustand: Er nennt die letzte Zeile.
    const QString ziel = begleitdatei(m_ablagePfad, QStringLiteral("digi"));
    QSaveFile f(ziel);
    const QByteArray inhalt = QJsonDocument(zustandAlsJson()).toJson(QJsonDocument::Indented);
    if (!f.open(QIODevice::WriteOnly) || f.write(inhalt) != inhalt.size() || !f.commit()) {
        m_ablageFehler = QSATZ("Digi-Zustand nicht gespeichert (%1): %2").arg(ziel, mitPlattenursache(ziel, f.errorString()));
        m_schreibfehler = true;
        m_ablageTakt->start(kNochmalMs);
        return false;
    }
    QFile::setPermissions(ziel, kNurBesitzer);
    if (m_schreibfehler)
        m_ablageFehler.clear();
    m_schreibfehler = false;
    if (protokollOffen)
        m_ablageTakt->start(kNochmalMs);
    return true;
}

void DigiDienst::setzeAblage(const QString &veranstaltungsPfad, bool mitnehmen)
{
    const QString neu = veranstaltungsPfad.isEmpty() ? QString() : QFileInfo(veranstaltungsPfad).absoluteFilePath();
    if (neu == m_ablagePfad)
        return;
    if (m_ablageTakt->isActive())
        speichereAblage(); // erst den bisherigen Stand an den bisherigen Ort
    if (neu.isEmpty()) {
        m_ablagePfad.clear();
        m_protokoll.setzeDatei({}, jetzt());
        return;
    }
    const bool umzug = !m_ablagePfad.isEmpty() || mitnehmen;
    const QString alt = m_ablagePfad;
    const QString digi = begleitdatei(neu, QStringLiteral("digi"));
    const QString prot = begleitdatei(neu, QStringLiteral("digiprotokoll"));
    m_ablageFehler.clear();

    if (!umzug && QFile::exists(digi)) {
        ladeAblage(neu); // Neustart oder Veranstaltungswechsel: Zustand übernehmen.
        return;
    }
    if (umzug) {
        // „Speichern unter“ auf eine schon vorhandene Veranstaltung: deren
        // Begleitdateien bleiben erhalten, nur umbenannt.
        const QString endung = QStringLiteral(".ersetzt-") + zeitstempel(jetzt());
        for (const QString &d : {digi, prot})
            if (QFile::exists(d))
                QFile::rename(d, d + endung);
    }
    m_ablagePfad = neu;
    m_protokoll.setzeDatei(prot, jetzt());
    protokolliere(!alt.isEmpty() ? QStringLiteral("ablage_umgezogen") : QStringLiteral("ablage_angelegt"),
                  !alt.isEmpty() ? QSATZ("Digi-Zustand und Protokoll von %1 nach %2 übernommen")
                              .arg(QFileInfo(alt).fileName(), QFileInfo(neu).fileName())
                        : QSATZ("Digi-Zustand angelegt neben %1").arg(QFileInfo(neu).fileName()),
                  QJsonObject{{"datei", QFileInfo(digi).fileName()}});
    speichereAblage();
}

void DigiDienst::ladeAblage(const QString &neu)
{
    const QString digi = begleitdatei(neu, QStringLiteral("digi"));
    const QString prot = begleitdatei(neu, QStringLiteral("digiprotokoll"));
    QFile f(digi);
    QJsonObject o;
    if (f.open(QIODevice::ReadOnly))
        o = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    QStringList verworfen;
    QJsonObject anker;
    const bool geladen = !o.isEmpty() && ladeZustand(o, &verworfen);
    if (geladen) {
        anker = o["protokoll"].toObject();
    } else {
        // Defekte Datei beiseitelegen, nie überschreiben.
        const QString beiseite = digi + QStringLiteral(".defekt-") + zeitstempel(jetzt());
        QFile::rename(digi, beiseite);
        m_ablageFehler = QSATZ("Digi-Zustand %1 war nicht lesbar und liegt jetzt unter %2.").arg(digi, beiseite);
    }
    // Ein Befund bleibt stehen, auch über weitere Neustarts.
    const DigiProtokollPruefung pruefung = pruefeProtokolldatei(prot, anker);
    m_protokollBefund = anker["befund"].toString();
    if (!pruefung.ok && m_protokollBefund.isEmpty())
        m_protokollBefund = pruefung.text;
    m_ablagePfad = neu;
    m_protokoll.setzeDatei(prot, jetzt());
    if (!pruefung.ok && m_ablageFehler.isEmpty())
        m_ablageFehler = QSATZ("Protokollprüfung beim Laden: %1").arg(pruefung.text);
    ergaenzePins();
    if (geladen)
        gleicheGeladenesAb();
    protokolliere(geladen ? QStringLiteral("ablage_geladen") : QStringLiteral("ablage_defekt"),
                  geladen ? QSATZ("Digi-Zustand geladen: %1 Freigaben, %2 Bögen, %3 Sitzungen – Protokoll: %4")
                                .arg(m_stand.freigaben.size())
                                .arg(m_stand.boegen.size())
                                .arg(m_sitzungen.size())
                                .arg(pruefung.text)
                          : m_ablageFehler,
                  QJsonObject{{"datei", QFileInfo(digi).fileName()},
                              {"pruefungOk", pruefung.ok},
                              {"pruefung", pruefung.text}});
    for (const QString &v : std::as_const(verworfen))
        protokolliere(QStringLiteral("ablage_bogen_verworfen"), v, {});
    speichereAblage();
    emit statusGeaendert();
}

void DigiDienst::gleicheGeladenesAb()
{
    pruefeDigiHerkunft();
    for (DigiFreigabe &f : m_stand.freigaben)
        f.passt = passtNoch(m_stand.veranstaltung, f);
    leseHandstand();
    pruefeHandaenderungen(m_stand.veranstaltung, {}, true); // vor dem Eintragen: noch steht hier der Stand der Datei
    for (const auto &[schluessel, b] : m_stand.boegen)
        if (b.abgesendet)
            trageBogenEin(m_stand.veranstaltung, b);
}

void DigiDienst::meldeUebernahme(int turnierId, int rundenIndex, int wertungsrichterId, bool uebernommen, int tanz)
{
    QJsonObject d = rundenDaten(turnierId, rundenIndex, {});
    d["wertungsrichterId"] = wertungsrichterId;
    d["uebernommen"] = uebernommen;
    if (tanz >= 0)
        d["tanz"] = tanz;
    if (const auto it = m_stand.boegen.find({turnierId, rundenIndex, wertungsrichterId, tanz}); it != m_stand.boegen.end()) {
        DigiBogen *b = &it->second;
        b->uebernommen = uebernommen;
        d["freigabe"] = b->freigabeId;
        d["revision"] = b->revision;
    }
    protokolliere(QStringLiteral("uebernahme"),
                  uebernommen ? QSATZ("%1, %2: Bogen ins Veranstaltungsmodell übernommen")
                                    .arg(rundenText(turnierId, rundenIndex), wrText(wertungsrichterId))
                              : QSATZ("%1, %2: Bogen NICHT übernommen (Runde nicht mehr in der Wertung oder geändert)")
                                    .arg(rundenText(turnierId, rundenIndex), wrText(wertungsrichterId)),
                  d);
}

int DigiDienst::meldeAbgesendeteNach()
{
    if (!pruefeAbgabe)
        return 0;
    std::vector<Schluessel> nachholen;
    for (const auto &[schluessel, b] : m_stand.boegen) {
        if (!b.abgesendet)
            continue;
        const DigiFreigabe *f = freigabe(b.freigabeId);
        if (!f || !f->passt || !pruefeAbgabe(*f, b.wertungsrichterId).isEmpty())
            continue;
        nachholen.push_back(schluessel);
    }
    for (const auto &[t, r, wr, tz] : nachholen) {
        protokolliere(QStringLiteral("nachgeholt"),
                      QSATZ("%1, %2: abgesendeter Bogen fehlte im Modell, wird erneut übernommen")
                          .arg(rundenText(t, r), wrText(wr)),
                      [&] {
                          QJsonObject d = rundenDaten(t, r, {});
                          d["wertungsrichterId"] = wr;
                          return d;
                      }());
        emit bogenAbgesendet(t, r, wr, tz);
    }
    return static_cast<int>(nachholen.size());
}

} // namespace tz

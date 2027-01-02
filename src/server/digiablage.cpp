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

namespace {

constexpr int kAblageVersion = 1;
constexpr int kEntprelltMs = 250;
constexpr int kNochmalMs = 2000; // nach einem Schreibfehler
constexpr QFileDevice::Permissions kNurBesitzer = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

QJsonArray zahlen(const std::vector<int> &v)
{
    QJsonArray a;
    for (int x : v)
        a.append(x);
    return a;
}

QJsonArray zahlen(const std::vector<std::vector<int>> &v)
{
    QJsonArray a;
    for (const auto &zeile : v)
        a.append(zahlen(zeile));
    return a;
}

QJsonArray texte(const std::vector<std::string> &v)
{
    QJsonArray a;
    for (const auto &x : v)
        a.append(QString::fromStdString(x));
    return a;
}

std::vector<int> zahlenAus(const QJsonValue &v)
{
    std::vector<int> r;
    for (const QJsonValue &x : v.toArray())
        r.push_back(x.toInt());
    return r;
}

std::vector<std::string> texteAus(const QJsonValue &v)
{
    std::vector<std::string> r;
    for (const QJsonValue &x : v.toArray())
        r.push_back(x.toString().toStdString());
    return r;
}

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

QString DigiDienst::wrText(int wertungsrichterId) const
{
    const Wertungsrichter *w = findeWertungsrichter(m_veranstaltung, wertungsrichterId);
    if (!w)
        return QSATZ("WR %1").arg(wertungsrichterId);
    return (QString::fromStdString(w->kennung) + QLatin1Char(' ') + QString::fromStdString(w->name)).trimmed();
}

QString DigiDienst::rundenText(int turnierId, int rundenIndex) const
{
    for (const Turnier &t : m_veranstaltung.turniere)
        if (t.id == turnierId) {
            const QString runde = rundenIndex >= 0 && rundenIndex < static_cast<int>(t.runden.size())
                                      ? QString::fromStdString(rundenName(t, rundenIndex))
                                      : QSATZ("Runde %1").arg(rundenIndex + 1);
            return QString::fromStdString(turnierTitel(t)) + QStringLiteral(" · ") + runde;
        }
    return QSATZ("Turnier %1 · Runde %2").arg(turnierId).arg(rundenIndex + 1);
}

QJsonObject DigiDienst::rundenDaten(int turnierId, int rundenIndex, const QString &freigabeId) const
{
    QJsonObject o{{"turnierId", turnierId}, {"runde", rundenIndex}, {"rundenText", rundenText(turnierId, rundenIndex)}};
    if (!freigabeId.isEmpty())
        o["freigabe"] = freigabeId;
    return o;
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
    for (const DigiFreigabe &f : m_freigaben) {
        QJsonObject x{{"id", f.id},
                      {"turnierId", f.turnierId},
                      {"runde", f.rundenIndex},
                      {"startnummern", zahlen(f.startnummern)},
                      {"taenze", texte(f.taenze)},
                      {"wertungsrichter", zahlen(f.wertungsrichterIds)},
                      {"passt", f.passt},
                      {"tanz", f.tanz},
                      {"ajsAbdruck", QString::fromStdString(f.ajsAbdruck)}};
        if (!f.bausteinAbdruck.empty()) // additiv (Regel-Engine Schritt 6); fehlt = nicht geprüft
            x["bausteinAbdruck"] = QString::fromStdString(f.bausteinAbdruck);
        freigaben.append(x);
    }
    for (const auto &[schluessel, b] : m_boegen) {
        QJsonArray werte;
        for (const auto &z : b.werte)
            werte.append(zahlen(z));
        QJsonObject bj{{"freigabe", b.freigabeId},
                                  {"turnierId", b.turnierId},
                                  {"runde", b.rundenIndex},
                                  {"wr", b.wertungsrichterId},
                                  {"startnummern", zahlen(b.startnummern)},
                                  {"taenze", texte(b.taenze)},
                                  {"werte", werte},
                                  {"revision", b.revision},
                                  {"abgesendet", b.abgesendet},
                                  {"warnungBestaetigt", b.warnungBestaetigt},
                                  {"zeit", double(b.zeitpunkt)},
                                  {"geraet", b.geraet},
                                  {"korrektur", b.korrektur},
                                  {"tanz", b.tanz},
                                  {"werte2", zahlen(b.werte2)},
                                  {"pruefsumme", b.pruefsumme},
                                  {"uebernommen", b.uebernommen},
                                  {"verworfen", b.verworfen},
                                  {"fest", zahlen(b.fest)},
                                  {"unterschrift", zahlen(b.unterschrift)},
                                  {"ajsAbdruck", QString::fromStdString(b.ajsAbdruck)}};
        if (!b.punkte.empty()) { // additiv 2026-12-26: Punkte je Wertungsgebiet
            bj["gebiete"] = texte(b.gebiete);
            bj["punkte"] = zahlen(b.punkte);
        }
        if (!b.lifts.empty()) // additiv 2026-12-28: „L“ je Tanz
            bj["lifts"] = zahlen(b.lifts);
        boegen.append(bj);
    }
    // WDSF 7.23: Prüfsummen nie im Klartext, je Wertungsrichter mit seiner PIN verschlüsselt. Ohne
    // PIN (nicht mehr in der Veranstaltung) kann sie niemand abrufen, dann entfallen sie.
    std::map<int, QJsonArray> summenJeWr;
    for (const auto &[schluessel, b] : m_boegen)
        if (b.wdsfPruefsumme >= 0)
            summenJeWr[b.wertungsrichterId].append(QJsonArray{b.turnierId, b.rundenIndex, b.tanz, b.wdsfPruefsumme});
    QJsonArray summen;
    for (const auto &[wr, liste] : summenJeWr) {
        const QString pin = m_pins.value(wr);
        if (pin.isEmpty())
            continue;
        Summenschluessel &k = m_summenschluessel[wr];
        if (k.pin != pin)
            k = summenschluessel(pin);
        if (const QJsonObject block = verschluessleSummen(k, wr, liste); !block.isEmpty())
            summen.append(block);
    }
    QJsonArray pinTurniere;
    for (int id : m_pinTurniere)
        pinTurniere.append(id);
    QJsonArray digis;
    for (auto it = m_digis.cbegin(); it != m_digis.cend(); ++it)
        digis.append(QJsonObject{{"geraet", it.key()}, {"digi", it->digi}, {"name", it->name}, {"fest", it->fest}});
    return QJsonObject{{"format", "tanzturnier-digi"},
                       {"version", kAblageVersion},
                       {"veranstaltung", QString::fromStdString(m_veranstaltung.titel)},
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
                       {"summen", summen}, // additiv 2026-12-26: Prüfsummen, verschlüsselt
                       {"protokoll", QJsonObject{{"nr", double(m_protokoll.letzteNr())},
                                                 {"hash", m_protokoll.letzterHash()},
                                                 {"befund", m_protokollBefund}}}};
}

bool DigiDienst::ladeZustand(const QJsonObject &o, QStringList *verworfen)
{
    if (o["format"].toString() != QLatin1String("tanzturnier-digi") || o["version"].toInt() < 1
        || o["version"].toInt() > kAblageVersion)
        return false;
    m_pins.clear();
    m_pinTurniere.clear();
    m_digis.clear();
    m_tokens.clear();
    m_sitzungen.clear();
    m_verdraengt.clear();
    m_beendet.clear();
    m_bindungen.clear();
    m_freigaben.clear();
    m_boegen.clear();
    m_handstand.clear();
    m_summenschluessel.clear();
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
    for (const QJsonValue &v : o["bindungen"].toArray()) {
        Bindung b;
        b.geraet = v["geraet"].toString();
        b.name = v["name"].toString();
        if (!b.geraet.isEmpty())
            m_bindungen.insert(v["wr"].toInt(), b);
    }
    for (const QJsonValue &v : o["freigaben"].toArray()) {
        DigiFreigabe f;
        f.id = v["id"].toString();
        f.turnierId = v["turnierId"].toInt();
        f.rundenIndex = v["runde"].toInt();
        f.startnummern = zahlenAus(v["startnummern"]);
        f.taenze = texteAus(v["taenze"]);
        f.wertungsrichterIds = zahlenAus(v["wertungsrichter"]);
        f.passt = v["passt"].toBool(true);
        f.tanz = v["tanz"].toInt(-1);
        f.ajsAbdruck = v["ajsAbdruck"].toString().toStdString();
        f.bausteinAbdruck = v["bausteinAbdruck"].toString().toStdString();
        if (!f.id.isEmpty())
            m_freigaben.append(f);
    }
    for (const QJsonValue &v : o["pinTurniere"].toArray())
        m_pinTurniere.insert(v.toInt());
    for (const QJsonValue &v : o["digis"].toArray())
        if (const QString g = v["geraet"].toString(); !g.isEmpty())
            m_digis.insert(g, {v["digi"].toString(), v["name"].toString(), v["fest"].toBool()});
    m_digisVon = o["rechner"].toString();
    if (!o.contains("pinTurniere")) // ältere Datei: wo schon gewertet wird, sind die PINs verteilt
        for (const DigiFreigabe &f : std::as_const(m_freigaben))
            m_pinTurniere.insert(f.turnierId);
    for (const QJsonValue &v : o["boegen"].toArray()) {
        DigiBogen b;
        b.freigabeId = v["freigabe"].toString();
        b.turnierId = v["turnierId"].toInt();
        b.rundenIndex = v["runde"].toInt();
        b.wertungsrichterId = v["wr"].toInt();
        b.startnummern = zahlenAus(v["startnummern"]);
        b.taenze = texteAus(v["taenze"]);
        for (const QJsonValue &z : v["werte"].toArray())
            b.werte.push_back(zahlenAus(z));
        b.revision = v["revision"].toInt();
        b.abgesendet = v["abgesendet"].toBool();
        b.warnungBestaetigt = v["warnungBestaetigt"].toBool();
        b.zeitpunkt = v["zeit"].toInteger();
        b.geraet = v["geraet"].toString();
        b.korrektur = v["korrektur"].toBool();
        b.tanz = v["tanz"].toInt(-1); // AJS-Tanz (additiv 2026-12-20), -1 = ganze Runde
        for (const QJsonValue &z : v["werte2"].toArray())
            b.werte2.push_back(zahlenAus(z));
        b.pruefsumme = v["pruefsumme"].toString();
        b.uebernommen = v["uebernommen"].toBool();
        b.verworfen = v["verworfen"].toInt();
        b.ajsAbdruck = v["ajsAbdruck"].toString().toStdString();
        b.fest = zahlenAus(v["fest"]); // additiv 2026-12-25
        for (const QJsonValue &z : v["unterschrift"].toArray())
            b.unterschrift.push_back(zahlenAus(z));
        b.wdsfPruefsumme = v["wdsf"].toInt(-1); // Klartext nur in Dateien vor 2026-12-26, sonst unten aus "summen"
        b.gebiete = texteAus(v["gebiete"]);
        for (const QJsonValue &z : v["punkte"].toArray())
            b.punkte.push_back(zahlenAus(z));
        if (b.punkte.size() != b.gebiete.size()
            || std::any_of(b.punkte.begin(), b.punkte.end(), [&](const auto &z) { return z.size() != b.startnummern.size(); })) {
            b.gebiete.clear();
            b.punkte.clear();
        }
        for (const QJsonValue &z : v["lifts"].toArray())
            b.lifts.push_back(zahlenAus(z));
        if (b.lifts.size() > b.taenze.size())
            b.lifts.clear();
        // Form gegen Tänze × Startnummern prüfen; Anzeige und Eintragen
        // greifen sonst ungeprüft zu.
        const bool formOk = (b.tanz >= 0 ? b.werte.size() == 1 : b.werte.size() == b.taenze.size())
                            && std::all_of(b.werte.begin(), b.werte.end(), [&](const std::vector<int> &z) {
                                   return z.size() == b.startnummern.size();
                               });
        if (b.fest.size() != (b.tanz >= 0 ? b.startnummern.size() : b.taenze.size()))
            b.fest.clear();
        if (!formOk) {
            if (verworfen)
                *verworfen << QSATZ("%1, %2: Bogen mit unpassender Form verworfen")
                                  .arg(rundenText(b.turnierId, b.rundenIndex), wrText(b.wertungsrichterId));
            continue;
        }
        m_boegen[{b.turnierId, b.rundenIndex, b.wertungsrichterId, b.tanz}] = std::move(b);
    }
    for (const QJsonValue &v : o["summen"].toArray()) {
        const int wr = v["wr"].toInt();
        const Summenschluessel k = summenschluessel(m_pins.value(wr), salzVon(v.toObject()));
        const auto liste = entschluessleSummen(k, v.toObject());
        if (!liste) {
            if (verworfen)
                *verworfen << QSATZ("%1: Prüfsummen passen nicht zur PIN oder wurden verändert, verworfen").arg(wrText(wr));
            continue;
        }
        m_summenschluessel.insert(wr, k);
        for (const QJsonValue &x : *liste)
            if (const auto it = m_boegen.find({x[0].toInt(), x[1].toInt(), wr, x[2].toInt()}); it != m_boegen.end())
                it->second.wdsfPruefsumme = x[3].toInt(-1);
    }
    return true;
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
        // Neustart oder Veranstaltungswechsel: Zustand übernehmen.
        QFile f(digi);
        QJsonObject o;
        if (f.open(QIODevice::ReadOnly))
            o = QJsonDocument::fromJson(f.readAll()).object();
        f.close();
        QStringList verworfen;
        QJsonObject anker;
        bool geladen = false;
        if (!o.isEmpty() && ladeZustand(o, &verworfen)) {
            geladen = true;
            anker = o["protokoll"].toObject();
        } else {
            // Defekte Datei beiseitelegen, nie überschreiben.
            const QString beiseite = digi + QStringLiteral(".defekt-") + zeitstempel(jetzt());
            QFile::rename(digi, beiseite);
            m_ablageFehler = QSATZ("Digi-Zustand %1 war nicht lesbar und liegt jetzt unter %2.").arg(digi, beiseite);
        }
        // Protokollkette samt Anker prüfen, bevor angehängt wird. Eine beim
        // Absturz abgerissene letzte Zeile ist kein Befund (wird abgetrennt
        // und vermerkt), alles andere bleibt als Befund stehen.
        DigiProtokollPruefung pruefung;
        pruefung.text = QSATZ("keine Protokolldatei");
        m_protokollBefund = anker["befund"].toString();
        if (QFile p(prot); p.open(QIODevice::ReadOnly)) {
            QByteArray inhalt = p.readAll();
            if (!inhalt.isEmpty() && !inhalt.endsWith('\n'))
                inhalt.truncate(inhalt.lastIndexOf('\n') + 1);
            pruefung = pruefeDigiProtokoll(inhalt, anker.isEmpty() ? -1 : anker["nr"].toInteger(),
                                           anker["hash"].toString());
        } else if (!anker.isEmpty() && anker["nr"].toInteger() > 0) {
            pruefung.ok = false;
            pruefung.text = QSATZ("Protokolldatei fehlt, der Digi-Zustand kennt %1 Einträge.").arg(anker["nr"].toInteger());
        }
        if (!pruefung.ok && m_protokollBefund.isEmpty())
            m_protokollBefund = pruefung.text;
        m_ablagePfad = neu;
        m_protokoll.setzeDatei(prot, jetzt());
        if (!pruefung.ok && m_ablageFehler.isEmpty())
            m_ablageFehler = QSATZ("Protokollprüfung beim Laden: %1").arg(pruefung.text);
        if (geladen) {
            ergaenzePins();
            pruefeDigiHerkunft();
            for (DigiFreigabe &fr : m_freigaben)
                fr.passt = passtNoch(fr);
            leseHandstand();
            pruefeHandaenderungen(m_veranstaltung, {}, true); // vor dem Eintragen: noch steht hier der Stand der Datei
            for (const auto &[schluessel, b] : m_boegen)
                if (b.abgesendet)
                    trageBogenEin(m_veranstaltung, b);
        } else {
            ergaenzePins();
        }
        protokolliere(geladen ? QStringLiteral("ablage_geladen") : QStringLiteral("ablage_defekt"),
                      geladen ? QSATZ("Digi-Zustand geladen: %1 Freigaben, %2 Bögen, %3 Sitzungen – Protokoll: %4")
                                    .arg(m_freigaben.size())
                                    .arg(m_boegen.size())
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

void DigiDienst::meldeUebernahme(int turnierId, int rundenIndex, int wertungsrichterId, bool uebernommen, int tanz)
{
    QJsonObject d = rundenDaten(turnierId, rundenIndex, {});
    d["wertungsrichterId"] = wertungsrichterId;
    d["uebernommen"] = uebernommen;
    if (tanz >= 0)
        d["tanz"] = tanz;
    if (const auto it = m_boegen.find({turnierId, rundenIndex, wertungsrichterId, tanz}); it != m_boegen.end()) {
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
    for (const auto &[schluessel, b] : m_boegen) {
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

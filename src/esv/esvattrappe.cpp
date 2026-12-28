#include "esvattrappe.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QDateTime>
#include <QRegularExpression>

namespace tz {

namespace {

using Status = HttpStatus;
using O = QJsonObject;
using A = QJsonArray;

HttpAntwort meldung(int code, const QString &fehler, const QJsonValue &detail = QJsonValue(), bool nurImRumpf = false)
{
    return HttpAntwort(O{{"code", code}, {"fehler", fehler}, {"detail", detail}}, nurImRumpf ? Status::Ok : static_cast<Status>(code));
}
QByteArray json(const A &a) { return QJsonDocument(a).toJson(QJsonDocument::Compact); }
QByteArray json(const O &o) { return QJsonDocument(o).toJson(QJsonDocument::Compact); }

QString fehlertext(int code)
{
    switch (code) {
    case 400: return QStringLiteral("Datenkonstrukt ungültig");
    case 403: return QStringLiteral("Login inkorrekt");
    case 404: return QStringLiteral("Ressource existiert nicht");
    case 405: return QStringLiteral("Ergebnisupload erst mit Turnierbeginn möglich");
    case 406: return QStringLiteral("Media-Type wird nicht unterstützt");
    case 415: return QStringLiteral("Neuere Version des Turnierprogramms erforderlich");
    case 601: return QStringLiteral("Token abgelehnt");
    case 602: return QStringLiteral("Veranstaltung bereits hochgeladen und Datensatz geschlossen");
    case 603: return QStringLiteral("Ergebnisupload nach Frist, Turnier wird der nächsten Woche zugerechnet");
    case 604: return QStringLiteral("Ergebnisdatensatz unvollständig");
    case 605: return QStringLiteral("Starter nicht startberechtigt in angefragter Turnierart");
    case 606: return QStringLiteral("Datenempfang unvollständig");
    case 610: return QStringLiteral("Zugriff zur Sandbox abgelehnt, Turnier-ID des Arbeitssystems verwendet");
    default: return QStringLiteral("Fehler");
    }
}

const O kLtv{{"id", 10}, {"name", "TBW"}};
O verein(int id, const QString &name) { return {{"id", id}, {"name", name}, {"ltv", kLtv}}; }

O lizenztraeger(const QString &id, const QString &vorname, const QString &nachname, const A &lizenzen, bool mitNamen = true)
{
    // Die Doku schreibt das Feld „nachame“; der Nachbau liefert es so, das Schema-Feld „nachname“ bei der Chairperson.
    O o{{"id", id}, {"wdsfMin", id == QLatin1String("DE100000003") ? QJsonValue(10090003) : QJsonValue()}, {"lizenzNr", QJsonValue()},
        {"titel", mitNamen && id == QLatin1String("DE100000001") ? QJsonValue("Dr.") : QJsonValue()},
        {"vorname", mitNamen ? QJsonValue(vorname) : QJsonValue()}, {"club", verein(501, "TSC Erfunden Musterstadt")},
        {"staat", "GER"}, {"lizenzen", lizenzen}};
    o[id == QLatin1String("DE100000009") ? "nachname" : "nachame"] = mitNamen ? QJsonValue(nachname) : QJsonValue();
    return o;
}

A alleLizenztraeger(bool mitNamen)
{
    return {lizenztraeger("DE100000001", "Anna", "Ahorn", {"WR-A-Std", "WR-A-Lat"}, mitNamen),
            lizenztraeger("DE100000002", "Bernd", "Birke", {"WR-S-Std", "WR-S-Lat"}, mitNamen),
            lizenztraeger("DE100000003", "Clara", "Castanie", {"WR-A-Std", "WR-B-Lat"}, mitNamen),
            lizenztraeger("DE100000007", "Theo", "Tanne", {"TL"}, mitNamen),
            lizenztraeger("DE100000008", "Britta", "Buche", {"TL", "WR-C"}, mitNamen),
            lizenztraeger("DE100000009", "Carl", "Zeder", {"WR-S-DM-Std"}, mitNamen)};
}

O turnier(int id, const QString &art, const QString &klasse, const QString &zeit, bool level2, const QString &wettbewerbsart = {},
          const QString &startgruppe = QStringLiteral("Hgr"))
{
    const bool formation = id == EsvAttrappe::kTurnierFormation;
    O o{{"id", id},
        {"datumVon", "2027-03-13T00:00:00+01:00"},
        {"datumBis", "2027-03-13T00:00:00+01:00"},
        {"startzeitPlan", zeit},
        {"startzeitPlanKorrigiert", id == EsvAttrappe::kTurnierLatein ? QJsonValue("15:30") : QJsonValue()},
        {"titel", QJsonValue()},
        {"veranstalter", verein(501, "TSC Erfunden Musterstadt")},
        {"ausrichter", verein(501, "TSC Erfunden Musterstadt")},
        {"wettbewerbsart", !wettbewerbsart.isEmpty() ? wettbewerbsart : formation ? QStringLiteral("FormationStdLat") : QStringLiteral("Einzel")},
        {"turnierform", formation || wettbewerbsart == QLatin1String("FormationJMC") ? "LT" : wettbewerbsart.isEmpty() ? "OT" : "RLT"},
        {"startgruppe", startgruppe},
        {"startklasseLiga", klasse},
        {"turnierart", art},
        {"zulassung", A{"DTV"}},
        {"wanderpokal", false},
        {"turnierrang", 2},
        {"aufstiegsturnier", !formation},
        {"ranglistenId", ""}, // die ESV liefert hier einen leeren Text statt null
        {"wdsfTurnierId", QJsonValue()},
        {"startgebuehr", formation ? QJsonValue("frei") : QJsonValue(12.5)},
        {"bemerkungen", QJsonValue()},
        {"wertungsrichter", A{"DE100000001", "DE100000002", "DE100000003"}},
        {"turnierleiter", "DE100000007"},
        {"beisitzer", "DE100000008"},
        {"chairman", QJsonValue()}};
    // Doku: flaechenID, Schema: flaechenId.
    o[level2 ? "flaechenId" : "flaechenID"] = "A";
    return o;
}

O veranstaltung(bool level2)
{
    A turniere{turnier(EsvAttrappe::kTurnierStandard, "Std", "D", "14:00", level2),
               turnier(EsvAttrappe::kTurnierLatein, "Lat", "C", "15:00", level2)};
    if (level2) // Formationen gibt es nur über Level 2
    {
        turniere.append(turnier(EsvAttrappe::kTurnierFormation, "Lat", "OL", "18:00", level2));
        turniere.append(turnier(EsvAttrappe::kTurnierJmcFormation, "JMC", "VL", "19:00", level2, "FormationJMC", "Jug"));
        turniere.append(turnier(EsvAttrappe::kTurnierJmcSolo, "JMC", "A", "20:00", level2, "SoloWeiblich"));
        turniere.append(turnier(EsvAttrappe::kTurnierJmcDuo, "JMC", "A", "20:30", level2, "Duo"));
        turniere.append(turnier(EsvAttrappe::kTurnierMannschaft, "Std", "A", "21:00", level2, "Mannschaft"));
    }
    O ausrichter = verein(501, "TSC Erfunden Musterstadt");
    ausrichter["kontaktTelefon"] = "01234 567890";
    ausrichter["kontaktEmail"] = "turnier@tsc-erfunden.example";
    return {{"id", EsvAttrappe::kVeranstaltung},
            {"datumVon", "2027-03-13T00:00:00+01:00"},
            {"datumBis", "2027-03-13T00:00:00+01:00"},
            {"turnierstaette", O{{"name", "Stadthalle"}, {"anschrift", "Am Markt 1"}, {"plz", "12345"}, {"ort", "Musterstadt"}}},
            {"veranstalter", verein(501, "TSC Erfunden Musterstadt")},
            {"ausrichter", ausrichter},
            {"titel", "Frühjahrsturnier Musterstadt"},
            {"bemerkung", "Parkplätze hinter der Halle.\nEinlass ab 12 Uhr."},
            {"wertungsrichter", A{alleLizenztraeger(true).at(0), alleLizenztraeger(true).at(1), alleLizenztraeger(true).at(2)}},
            {"funktionaere", A{alleLizenztraeger(true).at(3), alleLizenztraeger(true).at(4)}},
            {"flaechen", A{O{{"id", "A"}, {"typ", "Parkett"}, {"laenge", "16,5"}, {"breite", 10}}}},
            {"turniere", turniere}};
}

O person(const QString &id, const QString &vorname, const QString &nachname, const QString &geschlecht, bool mitNamen, bool level2)
{
    O o{{"id", id}, {"titel", QJsonValue()}, {"vorname", mitNamen ? QJsonValue(vorname) : QJsonValue()},
        {"nachname", mitNamen ? QJsonValue(nachname) : QJsonValue()}, {"geschlecht", mitNamen ? QJsonValue(geschlecht) : QJsonValue()},
        {"wdsfMin", QJsonValue()}, {"nationalitaet", "GER"}};
    if (level2)
        o["startaufstellung"] = true;
    return o;
}

O buch(const QString &art, const QString &klasse, const QString &ziel, int punkte, int plaetze, bool level2)
{
    O o{{"turnierart", art}, {"startgruppe", "Hgr"}, {"startliga", QJsonValue()}, {"startklasse", klasse},
        {"naechsteStartklasse", ziel.isEmpty() ? QJsonValue() : QJsonValue(ziel)},
        {"punkte", O{{"ist", punkte}, {"ziel", 100}}}, {"platzierungen", O{{"ist", plaetze}, {"ziel", 7}}},
        {"regeln", O{{"minPunkte", 2}, {"platzierungBis", 5}}}, {"flags", O{{"laufzettel", punkte > 90}, {"verwarnungSchrittbegrenzung", false}}}};
    if (level2)
        o["wettbewerbsart"] = "Einzel";
    return o;
}

O meldung(int turnier, bool gemeldet, const QJsonValue &startNr = QJsonValue(), bool sperre = false)
{
    return {{"turnierId", turnier}, {"meldung", gemeldet}, {"bestaetigt", "2027-02-01T10:00:00+01:00"}, {"startNr", startNr},
            {"startsperre", sperre}};
}

// `veranstaltung` false: Gesamtliste einer Wettbewerbsart (ohne Meldungen, bei Level 1 ohne Namen).
O startliste(bool veranstaltung, bool level2, bool formation)
{
    const bool namen = veranstaltung || level2;
    const auto paar = [&](int id, const A &personen, const A &meldungen, const A &startbuch) {
        O o{{"id", id}, {"team", QJsonValue()}, {"personen", personen}, {"club", verein(501 + id % 2, id % 2 ? "TSC Erfunden Musterstadt" : "TC Beispiel Neustadt")},
            {"staat", "GER"}, {"meldungen", veranstaltung ? meldungen : A{}}, {"startbuch", startbuch}};
        if (level2)
            o["aufstellung"] = QJsonValue();
        return o;
    };
    A starter;
    if (!formation) {
        starter.append(paar(70001, {person("DE200000001", "Max", "Muster", "m", namen, level2), person("DE200000002", "Erika", "Beispiel", "w", namen, level2)},
                            {meldung(EsvAttrappe::kTurnierStandard, true), meldung(EsvAttrappe::kTurnierLatein, true)},
                            {buch("Std", "D", "C", 95, 6, level2), buch("Lat", "C", "B", 10, 1, level2)}));
        starter.append(paar(70002, {person("DE200000003", "Paul", "Probe", "m", namen, level2), person("DE200000004", "Tina", "Test", "w", namen, level2)},
                            {meldung(EsvAttrappe::kTurnierStandard, true), meldung(EsvAttrappe::kTurnierLatein, false)},
                            {buch("Std", "D", "C", 20, 2, level2)}));
        starter.append(paar(70003, {person("DE200000005", "Nils", "Nirgends", "m", namen, level2), person("DE200000006", "Ida", "Irgendwo", "w", namen, level2)},
                            {meldung(EsvAttrappe::kTurnierLatein, true, QJsonValue(), true)}, {buch("Lat", "C", "B", 0, 0, level2)}));
    }
    if (level2 && (veranstaltung || formation)) {
        A personen;
        for (int i = 0; i < 4; ++i) {
            O p = person(QStringLiteral("DE30000000%1").arg(i), QStringLiteral("Vorname%1").arg(i), QStringLiteral("Nachname%1").arg(i), i % 2 ? "w" : "m", true, true);
            p["startaufstellung"] = i < 3;
            personen.append(p);
        }
        starter.append(O{{"id", 80001},
                         {"team", O{{"name", "TSC Erfunden A"}, {"kapitaen", "Vorname0 Nachname0"}, {"trainer", "Toni Trainer"}, {"musikTitel", "Stadt im Licht"}, {"aufstellungVersion", 3}}},
                         {"personen", personen},
                         {"club", verein(501, "TSC Erfunden Musterstadt")},
                         {"staat", "GER"},
                         {"meldungen", veranstaltung ? A{meldung(EsvAttrappe::kTurnierFormation, true, 12)} : A{}},
                         {"startbuch", A{O{{"wettbewerbsart", "FormationStdLat"}, {"turnierart", "Lat"}, {"startgruppe", "Hgr"}, {"startliga", "OL"},
                                           {"startklasse", QJsonValue()}, {"naechsteStartklasse", QJsonValue()}, {"punkte", QJsonValue()},
                                           {"platzierungen", QJsonValue()}, {"regeln", QJsonValue()}, {"flags", QJsonValue()}}}},
                         {"aufstellung", O{{"min", 6}, {"max", 8}, {"ausland", QJsonValue()}}}});
    }
    if (level2 && veranstaltung) {
        // JMC: Formation als Team ohne Trainer, Solistin, Duo aus zwei Tänzerinnen.
        A gruppe;
        for (int i = 0; i < 3; ++i)
            gruppe.append(person(QStringLiteral("DE40000000%1").arg(i), QStringLiteral("Jazz%1").arg(i), QStringLiteral("Tänzerin%1").arg(i), "w", true, true));
        const auto jmcBuch = [](const char *art, const QJsonValue &liga, const QJsonValue &klasse) {
            return A{O{{"wettbewerbsart", art}, {"turnierart", "JMC"}, {"startgruppe", "Hgr"}, {"startliga", liga}, {"startklasse", klasse},
                       {"naechsteStartklasse", QJsonValue()}, {"punkte", QJsonValue()}, {"platzierungen", QJsonValue()}, {"regeln", QJsonValue()},
                       {"flags", QJsonValue()}}};
        };
        starter.append(O{{"id", 80002},
                         {"team", O{{"name", "Jazzwerk"}, {"kapitaen", QJsonValue()}, {"trainer", QJsonValue()}, {"musikTitel", "Nachtzug"}}},
                         {"personen", gruppe}, {"club", verein(502, "TC Beispiel Neustadt")}, {"staat", "GER"},
                         {"meldungen", A{meldung(EsvAttrappe::kTurnierJmcFormation, true, 7)}},
                         {"startbuch", jmcBuch("FormationJMC", "VL", QJsonValue())},
                         {"aufstellung", O{{"min", 8}, {"max", 16}, {"ausland", QJsonValue()}}}});
        starter.append(O{{"id", 70010}, {"team", QJsonValue()}, {"personen", A{person("DE400000010", "Sina", "Solo", "w", true, true)}},
                         {"club", verein(502, "TC Beispiel Neustadt")}, {"staat", "GER"},
                         {"meldungen", A{meldung(EsvAttrappe::kTurnierJmcSolo, true)}}, {"startbuch", jmcBuch("SoloWeiblich", QJsonValue(), "A")},
                         {"aufstellung", QJsonValue()}});
        starter.append(O{{"id", 70011}, {"team", QJsonValue()},
                         {"personen", A{person("DE400000011", "Dana", "Duett", "w", true, true), person("DE400000012", "Elif", "Zweit", "w", true, true)}},
                         {"club", verein(501, "TSC Erfunden Musterstadt")}, {"staat", "GER"},
                         {"meldungen", A{meldung(EsvAttrappe::kTurnierJmcDuo, true)}}, {"startbuch", jmcBuch("Duo", QJsonValue(), "A")},
                         {"aufstellung", QJsonValue()}});
    }
    return {{"digitaleStartaufstellung", veranstaltung && level2 ? A{EsvAttrappe::kTurnierFormation} : A{}},
            {"status", veranstaltung ? QJsonValue(1) : QJsonValue()},
            {"nachmeldungen", veranstaltung ? A{EsvAttrappe::kTurnierStandard} : A{}},
            {"starter", starter}};
}

bool bekanntesTurnier(int id)
{
    return id == EsvAttrappe::kTurnierStandard || id == EsvAttrappe::kTurnierLatein || (id >= EsvAttrappe::kTurnierFormation && id <= EsvAttrappe::kTurnierMannschaft);
}

} // namespace

EsvAttrappe::EsvAttrappe(const QByteArray &benutzer, const QByteArray &kennwort, const QByteArray &token)
    : m_anmeldung("Basic " + (benutzer + ':' + kennwort).toBase64()), m_token(token)
{
    const QString b = QStringLiteral("/api/v1");
    const auto get = [&](const QString &pfad, auto handler) { m_http.route(b + pfad, HttpMethode::Get, handler); };
    const auto post = [&](const QString &pfad, auto handler) { m_http.route(b + pfad, HttpMethode::Post, handler); };

    get(QStringLiteral("/fremd"), [this] {
        ++fremd;
        return HttpAntwort("application/json", "[]");
    });

    get(QStringLiteral("/veranstaltungen"), [this](const HttpAnfrage &a) {
        bool l2 = false;
        if (auto v = vorab(QStringLiteral("GET /api/v1/veranstaltungen"), a, "veranstaltungsliste", false, &l2))
            return *v;
        return daten("veranstaltungsliste", l2,
                     json(A{O{{"id", kVeranstaltung}, {"datumVon", "2027-03-13T00:00:00+01:00"}, {"datumBis", "2027-03-13T00:00:00+01:00"},
                               {"ort", "Musterstadt"}, {"titel", "Frühjahrsturnier Musterstadt"}},
                             O{{"id", 4712}, {"datumVon", "2027-04-10T00:00:00+02:00"}, {"datumBis", "2027-04-11T00:00:00+02:00"},
                               {"ort", "Neustadt"}, {"titel", QJsonValue()}}}));
    });
    get(QStringLiteral("/turniere/<arg>"), [this](int id, const HttpAnfrage &a) {
        bool l2 = false;
        if (auto v = vorab(QStringLiteral("GET /api/v1/turniere/%1").arg(id), a, "veranstaltung", false, &l2))
            return *v;
        if (id != kVeranstaltung)
            return meldung(404, fehlertext(404));
        return daten("veranstaltung", l2, json(veranstaltung(l2)));
    });
    get(QStringLiteral("/startliste/veranstaltung/<arg>"), [this](int id, const HttpAnfrage &a) {
        bool l2 = false;
        if (auto v = vorab(QStringLiteral("GET /api/v1/startliste/veranstaltung/%1").arg(id), a, "startliste", false, &l2))
            return *v;
        if (id != kVeranstaltung)
            return meldung(404, fehlertext(404));
        return daten("startliste", l2, json(startliste(true, l2, false)));
    });
    get(QStringLiteral("/startaufstellung/<arg>/<arg>"), [this](int turnier, int team, const HttpAnfrage &a) {
        bool l2 = false;
        if (auto v = vorab(QStringLiteral("GET /api/v1/startaufstellung/%1/%2").arg(turnier).arg(team), a, "startaufstellung", false, &l2))
            return *v;
        const auto wert = [&](const char *name) { return a.query().queryItemValue(QLatin1String(name), QUrl::FullyDecoded); };
        abfragen << a.query().toString(QUrl::FullyDecoded);
        bool ok = false;
        const int karte = wert("startkarte").toInt(&ok);
        const QString runde = wert("gelesen"), zeitpunkt = wert("zeitpunkt");
        static const QRegularExpression kuerzel(QStringLiteral("^[A-Za-z0-9._-]{1,10}$"));
        if (!ok || (a.query().hasQueryItem(QStringLiteral("gelesen")) && !kuerzel.match(runde).hasMatch())
            || (!zeitpunkt.isEmpty() && !QDateTime::fromString(zeitpunkt, Qt::ISODate).isValid()))
            return meldung(400, fehlertext(400));
        if (turnier != kTurnierFormation || team != kTeamFormation)
            return meldung(404, QStringLiteral("Mannschaft nicht gefunden"));
        if (aufstellungVersion == 0)
            return meldung(404, QStringLiteral("Keine Startaufstellung vorhanden"));
        if (karte > startkarte || karte < startkarteGenuegt)
            return meldung(409, QStringLiteral("Startkartenversion %1 ist veraltet, aktuell ist Version %2").arg(karte).arg(startkarte));
        if (!runde.isEmpty())
            gelesen << runde;
        const auto personen = [](const QStringList &ids) {
            A l;
            for (const QString &id : ids)
                l.append(O{{"id", id}, {"vorname", "Vorname"}, {"nachname", "Nachname"}, {"geschlecht", "w"}});
            return l;
        };
        return HttpAntwort("application/json",
                           json(O{{"turnier", turnier}, {"mannschaft", team}, {"startkarte", startkarte}, {"version", aufstellungVersion},
                                  {"erstelltAm", "2027-03-13T13:41:07+01:00"},
                                  {"gelesenAm", gelesen.isEmpty() ? QJsonValue() : QJsonValue("2027-03-13T14:02:11+01:00")},
                                  {"einsatz", personen(einsatz)}, {"ersatz", personen(ersatzleute)}}));
    });
    get(QStringLiteral("/startliste/wettbewerbsart/<arg>"), [this](const QString &art, const HttpAnfrage &a) {
        bool l2 = false;
        if (auto v = vorab(QStringLiteral("GET /api/v1/startliste/wettbewerbsart/%1").arg(art), a, "startliste", false, &l2))
            return *v;
        const bool formation = art == QLatin1String("FormationStdLat");
        if (art != QLatin1String("Einzel") && !formation)
            return meldung(404, fehlertext(404));
        if (formation && !l2) // Gruppen und Formationen nur über Level 2
            return meldung(406, fehlertext(406));
        return daten("startliste", l2, json(startliste(false, l2, formation)));
    });

    const auto ranglisten = [this](const QString &stichtag, const QString &ids, const HttpAnfrage &a) {
        bool l2 = false;
        const QString pfad = stichtag.isEmpty() ? ids : stichtag + QLatin1Char('/') + ids;
        if (auto v = vorab(QStringLiteral("GET /api/v1/ranglisten/") + pfad, a, "ranglisten", false, &l2))
            return *v;
        A listen;
        for (const QString &id : ids.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            if (id != QLatin1String("Hgr-Std") && id != QLatin1String("Hgr-Lat"))
                return meldung(404, fehlertext(404));
            listen.append(O{{"id", id},
                            {"stand", stichtag.isEmpty() ? "2027-03-01T00:00:00+01:00" : "2027-01-15T00:00:00+01:00"},
                            {"starter", A{O{{"id", 70001}, {"rang", O{{"rl", 1}, {"dm", 3}}},
                                            {"personen", A{O{{"id", "DE200000001"}, {"titel", QJsonValue()}, {"vorname", "Max"}, {"nachname", "Muster"}},
                                                           O{{"id", "DE200000002"}, {"titel", QJsonValue()}, {"vorname", "Erika"}, {"nachname", "Beispiel"}}}},
                                            {"club", verein(502, "TSC Erfunden Musterstadt")}, {"punkte", 1234.5}, {"anzahlTurniere", 6}}}}});
        }
        return daten("ranglisten", l2, json(listen));
    };
    get(QStringLiteral("/ranglisten/<arg>"), [ranglisten](const QString &ids, const HttpAnfrage &a) { return ranglisten(QString(), ids, a); });
    get(QStringLiteral("/ranglisten/<arg>/<arg>"),
        [ranglisten](const QString &stichtag, const QString &ids, const HttpAnfrage &a) { return ranglisten(stichtag, ids, a); });

    const auto funktionaer = [this](const QString &id, const QString &jahr, const HttpAnfrage &a) {
        bool l2 = false;
        if (auto v = vorab(QStringLiteral("GET /api/v1/funktionaer/") + id + (jahr.isEmpty() ? QString() : QLatin1Char('/') + jahr), a,
                           "funktionaer", false, &l2))
            return *v;
        for (const auto &e : alleLizenztraeger(true))
            if (e.toObject().value("id").toString() == id) {
                O o = e.toObject();
                if (jahr == QLatin1String("2026")) // im Vorjahr hatte niemand eine Lizenz
                    o["lizenzen"] = A{};
                return daten("funktionaer", l2, json(o));
            }
        return meldung(404, fehlertext(404));
    };
    get(QStringLiteral("/funktionaer/<arg>"), [funktionaer](const QString &id, const HttpAnfrage &a) { return funktionaer(id, QString(), a); });
    get(QStringLiteral("/funktionaer/<arg>/<arg>"),
        [funktionaer](const QString &id, const QString &jahr, const HttpAnfrage &a) { return funktionaer(id, jahr, a); });
    const auto funktionaere = [this](const QString &jahr, const HttpAnfrage &a) {
        bool l2 = false;
        if (auto v = vorab(QStringLiteral("GET /api/v1/funktionaere") + (jahr.isEmpty() ? QString() : QLatin1Char('/') + jahr), a, "funktionaere",
                           false, &l2))
            return *v;
        return daten("funktionaere", l2, json(alleLizenztraeger(l2))); // 1.6.2: Namen und Titel NULL
    };
    get(QStringLiteral("/funktionaere"), [funktionaere](const HttpAnfrage &a) { return funktionaere(QString(), a); });
    get(QStringLiteral("/funktionaere/<arg>"), [funktionaere](const QString &jahr, const HttpAnfrage &a) { return funktionaere(jahr, a); });

    get(QStringLiteral("/aufstiegstabelle/<arg>/<arg>"), [this](const QString &art, int jahr, const HttpAnfrage &a) {
        bool l2 = false;
        if (auto v = vorab(QStringLiteral("GET /api/v1/aufstiegstabelle/%1/%2").arg(art).arg(jahr), a, "aufstiegstabellen", false, &l2))
            return *v;
        if (art != QLatin1String("Einzel"))
            return meldung(404, fehlertext(404));
        const auto k = [](const QString &klasse, const QJsonValue &ziel, int punkte, int plaetze, bool doppelstart = false) {
            return O{{"klasse", klasse}, {"zielklasse", ziel}, {"punkte", punkte}, {"plaetze", plaetze}, {"bisPlatz", 5}, {"doppelstart", doppelstart}};
        };
        return daten("aufstiegstabellen", l2,
                     json(A{O{{"ltv", A{"TBW", "HTV"}},
                              {"minPunkte", 2},
                              {"tabellen", A{O{{"startgruppen", A{"Hgr", "HgrII"}}, {"turnierart", "Std"},
                                               {"kriterien", A{k("BSW", QJsonValue(), 0, 0), k("D", "C", 100, 7), k("C", "B", 150, 7), k("B", "A", 200, 7, true)}}}}}}}));
    });

    // --- schreibend ---
    const auto schreibe = [this](const QString &zeile, const HttpAnfrage &a, const QByteArray &name, int turnier,
                                 const std::function<std::optional<HttpAntwort>(bool level2)> &pruefe) {
        bool l2 = false;
        if (auto v = vorab(zeile, a, name, true, &l2))
            return *v;
        rumpf = a.body();
        inhaltstyp = a.value("Content-Type");
        pruefsumme = a.value("X-DTV-Pruefsumme");
        if (!bekanntesTurnier(turnier))
            return meldung(404, fehlertext(404));
        if (fehlerImRumpf)
            return meldung(604, fehlertext(604), QStringLiteral("starter[0].ergebnis fehlt"), true);
        if (auto v = pruefe(l2))
            return *v;
        return meldung(200, QStringLiteral("OK"));
    };
    post(QStringLiteral("/ergebnis/<arg>"), [this, schreibe](int id, const HttpAnfrage &a) {
        return schreibe(QStringLiteral("POST /api/v1/ergebnis/%1").arg(id), a, "ergebnis", id, [&](bool l2) -> std::optional<HttpAntwort> {
            const QJsonDocument d = QJsonDocument::fromJson(a.body());
            if (!d.isObject())
                return meldung(400, fehlertext(400));
            const O o = d.object();
            if (!o["starter"].isArray() || !o["taenze"].isArray())
                return meldung(604, fehlertext(604), QStringLiteral("starter oder taenze fehlt"));
            if (l2 && !o["endergebnis"].isBool()) // Level 2 verlangt das Feld
                return meldung(400, fehlertext(400), QStringLiteral("endergebnis fehlt"));
            const QByteArray summe = a.value("X-DTV-Pruefsumme");
            if (!l2 && !summe.isEmpty()
                && summe != QCryptographicHash::hash(a.body(), QCryptographicHash::Sha1).toHex().left(6))
                return meldung(606, fehlertext(606));
            if (l2 ? o["endergebnis"].toBool() : !summe.isEmpty())
                ++endergebnisse;
            return std::nullopt;
        });
    });
    post(QStringLiteral("/ausgefallen/<arg>"), [schreibe](int id, const HttpAnfrage &a) {
        return schreibe(QStringLiteral("POST /api/v1/ausgefallen/%1").arg(id), a, "turnierausfall", id, [&](bool) -> std::optional<HttpAntwort> {
            if (!QJsonDocument::fromJson(a.body()).isObject())
                return meldung(400, fehlertext(400));
            return std::nullopt;
        });
    });
    post(QStringLiteral("/wrzettelpdf/<arg>"), [schreibe](int id, const HttpAnfrage &a) {
        return schreibe(QStringLiteral("POST /api/v1/wrzettelpdf/%1").arg(id), a, QByteArray(), id, [&](bool) -> std::optional<HttpAntwort> {
            if (!a.value("Content-Type").startsWith("multipart/form-data; boundary=") || !a.body().contains("Content-Type: application/pdf"))
                return meldung(400, fehlertext(400));
            return std::nullopt;
        });
    });
    post(QStringLiteral("/wrzetteldigi/<arg>/<arg>"), [schreibe](int id, const QString &runde, const HttpAnfrage &a) {
        return schreibe(QStringLiteral("POST /api/v1/wrzetteldigi/%1/%2").arg(id).arg(runde), a, "wrzettel", id,
                        [&](bool) -> std::optional<HttpAntwort> {
                            if (!QJsonDocument::fromJson(a.body()).isArray())
                                return meldung(400, fehlertext(400));
                            return std::nullopt;
                        });
    });
}

HttpAntwort EsvAttrappe::daten(const QByteArray &name, bool level2, const QByteArray &json) const
{
    return HttpAntwort(level2 ? "application/vnd.tanzsport.esv.v1." + name + ".l2+json" : QByteArray("application/json"), ersatz.value(name, json));
}

std::optional<HttpAntwort> EsvAttrappe::vorab(const QString &zeile, const HttpAnfrage &a, const QByteArray &name, bool schreiben, bool *level2)
{
    anfragen << zeile;
    userAgents << a.value("User-Agent");
    annehmen = a.value("Accept");
    xToken = a.value("X-Token");
    if (a.value("Authorization") != m_anmeldung)
        return meldung(403, fehlertext(403));
    // „Software/Version; Token=…“
    const QByteArray agent = a.value("User-Agent");
    const qsizetype t = agent.indexOf("; Token=");
    if (t <= 0 || !agent.left(t).contains('/') || agent.mid(t + 8) != m_token)
        return meldung(601, fehlertext(601));
    if (leiteWeiter) {
        HttpAntwort r(Status::TemporaryRedirect);
        r.setzeKopf("Location", "/api/v1/fremd");
        return r;
    }
    if (antworteMit > 0)
        return meldung(antworteMit, antworteMit == 403 && !fehlertextFuer403.isEmpty() ? fehlertextFuer403 : fehlertext(antworteMit));
    // Level aus dem Medientyp. Die PDF-Zettel haben keinen (multipart).
    const QByteArray typ = schreiben ? a.value("Content-Type") : a.value("Accept");
    const QByteArray basis = "application/vnd.tanzsport.esv.v1." + name;
    *level2 = !name.isEmpty() && typ == basis + ".l2+json";
    const bool level1 = name.isEmpty() || typ.isEmpty() || typ == "*/*" || typ == "application/json" || typ == basis + ".l1+json";
    if ((!*level2 && !level1) || (*level2 && nurLevel1))
        return meldung(406, fehlertext(406));
    return std::nullopt;
}

bool EsvAttrappe::starte(quint16 port)
{
    return m_http.oeffne(QHostAddress::LocalHost, port);
}

} // namespace tz

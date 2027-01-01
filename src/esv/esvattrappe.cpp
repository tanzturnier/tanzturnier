#include "esvattrappe.h"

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

// Wortlaut erfunden; den der ESV kennen wir nicht.
HttpAntwort jahrAbgelehnt(const QString &jahr) { return meldung(400, fehlertext(400), QStringLiteral("Jahr %1 nicht zulässig").arg(jahr)); }

const O kLtv{{"id", 10}, {"name", "TBW"}};
O verein(int id, const QString &name) { return {{"id", id}, {"name", name}, {"ltv", kLtv}}; }

O lizenztraeger(const QString &id, const QString &vorname, const QString &nachname, const A &lizenzen)
{
    // Die Doku schreibt das Feld „nachame“; der Nachbau liefert es so, das Schema-Feld „nachname“ bei der Chairperson.
    O o{{"id", id}, {"wdsfMin", id == QLatin1String("DE100000003") ? QJsonValue(10090003) : QJsonValue()}, {"lizenzNr", QJsonValue()},
        {"titel", id == QLatin1String("DE100000001") ? QJsonValue("Dr.") : QJsonValue()},
        {"vorname", vorname}, {"club", verein(501, "TSC Erfunden Musterstadt")},
        {"staat", "GER"}, {"lizenzen", lizenzen}};
    o[id == QLatin1String("DE100000009") ? "nachname" : "nachame"] = nachname;
    return o;
}

A alleLizenztraeger()
{
    return {lizenztraeger("DE100000001", "Anna", "Ahorn", {"WR-A-Std", "WR-A-Lat"}),
            lizenztraeger("DE100000002", "Bernd", "Birke", {"WR-S-Std", "WR-S-Lat"}),
            lizenztraeger("DE100000003", "Clara", "Castanie", {"WR-A-Std", "WR-B-Lat"}),
            lizenztraeger("DE100000007", "Theo", "Tanne", {"TL"}),
            lizenztraeger("DE100000008", "Britta", "Buche", {"TL", "WR-C"}),
            lizenztraeger("DE100000009", "Carl", "Zeder", {"WR-S-DM-Std"})};
}

O turnier(int id, const QString &art, const QString &klasse, const QString &zeit, const QString &wettbewerbsart = {},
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
    o["flaechenId"] = "A"; // so im Schema; die Doku schreibt flaechenID
    return o;
}

O veranstaltung()
{
    const A turniere{turnier(EsvAttrappe::kTurnierStandard, "Std", "D", "14:00"),
                     turnier(EsvAttrappe::kTurnierLatein, "Lat", "C", "15:00"),
                     turnier(EsvAttrappe::kTurnierFormation, "Lat", "OL", "18:00"),
                     turnier(EsvAttrappe::kTurnierJmcFormation, "JMC", "VL", "19:00", "FormationJMC", "Jug"),
                     turnier(EsvAttrappe::kTurnierJmcSolo, "JMC", "A", "20:00", "SoloWeiblich"),
                     turnier(EsvAttrappe::kTurnierJmcDuo, "JMC", "A", "20:30", "Duo"),
                     turnier(EsvAttrappe::kTurnierMannschaft, "Std", "A", "21:00", "Mannschaft")};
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
            {"wertungsrichter", A{alleLizenztraeger().at(0), alleLizenztraeger().at(1), alleLizenztraeger().at(2)}},
            {"funktionaere", A{alleLizenztraeger().at(3), alleLizenztraeger().at(4)}},
            {"flaechen", A{O{{"id", "A"}, {"typ", "Parkett"}, {"laenge", "16,5"}, {"breite", 10}}}},
            {"turniere", turniere}};
}

O person(const QString &id, const QString &vorname, const QString &nachname, const QString &geschlecht)
{
    return {{"id", id}, {"titel", QJsonValue()}, {"vorname", vorname}, {"nachname", nachname}, {"geschlecht", geschlecht},
            {"wdsfMin", QJsonValue()}, {"nationalitaet", "GER"}, {"startaufstellung", true}};
}

O buch(const QString &art, const QString &klasse, const QString &ziel, int punkte, int plaetze)
{
    return {{"wettbewerbsart", "Einzel"}, {"turnierart", art}, {"startgruppe", "Hgr"}, {"startliga", QJsonValue()}, {"startklasse", klasse},
        {"naechsteStartklasse", ziel.isEmpty() ? QJsonValue() : QJsonValue(ziel)},
        {"punkte", O{{"ist", punkte}, {"ziel", 100}}}, {"platzierungen", O{{"ist", plaetze}, {"ziel", 7}}},
        {"regeln", O{{"minPunkte", 2}, {"platzierungBis", 5}}}, {"flags", O{{"laufzettel", punkte > 90}, {"verwarnungSchrittbegrenzung", false}}}};
}

O meldung(int turnier, bool gemeldet, const QJsonValue &startNr = QJsonValue(), bool sperre = false)
{
    return {{"turnierId", turnier}, {"meldung", gemeldet}, {"bestaetigt", "2027-02-01T10:00:00+01:00"}, {"startNr", startNr},
            {"startsperre", sperre}};
}

// `veranstaltung` false: Gesamtliste einer Wettbewerbsart (ohne Meldungen).
O startliste(bool veranstaltung, bool formation)
{
    const auto paar = [&](int id, const A &personen, const A &meldungen, const A &startbuch) {
        return O{{"id", id}, {"team", QJsonValue()}, {"personen", personen}, {"club", verein(501 + id % 2, id % 2 ? "TSC Erfunden Musterstadt" : "TC Beispiel Neustadt")},
            {"staat", "GER"}, {"meldungen", veranstaltung ? meldungen : A{}}, {"startbuch", startbuch}, {"aufstellung", QJsonValue()}};
    };
    A starter;
    if (!formation) {
        starter.append(paar(70001, {person("DE200000001", "Max", "Muster", "m"), person("DE200000002", "Erika", "Beispiel", "w")},
                            {meldung(EsvAttrappe::kTurnierStandard, true), meldung(EsvAttrappe::kTurnierLatein, true)},
                            {buch("Std", "D", "C", 95, 6), buch("Lat", "C", "B", 10, 1)}));
        starter.append(paar(70002, {person("DE200000003", "Paul", "Probe", "m"), person("DE200000004", "Tina", "Test", "w")},
                            {meldung(EsvAttrappe::kTurnierStandard, true), meldung(EsvAttrappe::kTurnierLatein, false)},
                            {buch("Std", "D", "C", 20, 2)}));
        starter.append(paar(70003, {person("DE200000005", "Nils", "Nirgends", "m"), person("DE200000006", "Ida", "Irgendwo", "w")},
                            {meldung(EsvAttrappe::kTurnierLatein, true, QJsonValue(), true)}, {buch("Lat", "C", "B", 0, 0)}));
    }
    if (veranstaltung || formation) {
        A personen;
        for (int i = 0; i < 4; ++i) {
            O p = person(QStringLiteral("DE30000000%1").arg(i), QStringLiteral("Vorname%1").arg(i), QStringLiteral("Nachname%1").arg(i), i % 2 ? "w" : "m");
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
    if (veranstaltung) {
        // JMC: Formation als Team ohne Trainer, Solistin, Duo aus zwei Tänzerinnen.
        A gruppe;
        for (int i = 0; i < 3; ++i)
            gruppe.append(person(QStringLiteral("DE40000000%1").arg(i), QStringLiteral("Jazz%1").arg(i), QStringLiteral("Tänzerin%1").arg(i), "w"));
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
        starter.append(O{{"id", 70010}, {"team", QJsonValue()}, {"personen", A{person("DE400000010", "Sina", "Solo", "w")}},
                         {"club", verein(502, "TC Beispiel Neustadt")}, {"staat", "GER"},
                         {"meldungen", A{meldung(EsvAttrappe::kTurnierJmcSolo, true)}}, {"startbuch", jmcBuch("SoloWeiblich", QJsonValue(), "A")},
                         {"aufstellung", QJsonValue()}});
        starter.append(O{{"id", 70011}, {"team", QJsonValue()},
                         {"personen", A{person("DE400000011", "Dana", "Duett", "w"), person("DE400000012", "Elif", "Zweit", "w")}},
                         {"club", verein(501, "TSC Erfunden Musterstadt")}, {"staat", "GER"},
                         {"meldungen", A{meldung(EsvAttrappe::kTurnierJmcDuo, true)}}, {"startbuch", jmcBuch("Duo", QJsonValue(), "A")},
                         {"aufstellung", QJsonValue()}});
    }
    return {{"digitaleStartaufstellung", veranstaltung ? A{EsvAttrappe::kTurnierFormation} : A{}},
            {"status", veranstaltung ? QJsonValue(1) : QJsonValue()},
            {"nachmeldungen", veranstaltung ? A{EsvAttrappe::kTurnierStandard} : A{}},
            {"starter", starter}};
}

bool bekanntesTurnier(int id)
{
    return id == EsvAttrappe::kTurnierStandard || id == EsvAttrappe::kTurnierLatein || (id >= EsvAttrappe::kTurnierFormation && id <= EsvAttrappe::kTurnierMannschaft);
}

} // namespace

QJsonObject EsvAttrappe::vorlageVeranstaltung() { return veranstaltung(); }
QJsonObject EsvAttrappe::vorlageStartliste() { return startliste(true, false); }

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
        if (auto v = vorab(QStringLiteral("GET /api/v1/veranstaltungen"), a, "veranstaltungsliste", false))
            return *v;
        return daten("veranstaltungsliste",
                     json(A{O{{"id", kVeranstaltung}, {"datumVon", "2027-03-13T00:00:00+01:00"}, {"datumBis", "2027-03-13T00:00:00+01:00"},
                               {"ort", "Musterstadt"}, {"titel", "Frühjahrsturnier Musterstadt"}},
                             O{{"id", 4712}, {"datumVon", "2027-04-10T00:00:00+02:00"}, {"datumBis", "2027-04-11T00:00:00+02:00"},
                               {"ort", "Neustadt"}, {"titel", QJsonValue()}}}));
    });
    get(QStringLiteral("/turniere/<arg>"), [this](int id, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("GET /api/v1/turniere/%1").arg(id), a, "veranstaltung", false))
            return *v;
        if (id != kVeranstaltung)
            return meldung(404, fehlertext(404));
        return daten("veranstaltung", json(veranstaltung()));
    });
    get(QStringLiteral("/startliste/veranstaltung/<arg>"), [this](int id, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("GET /api/v1/startliste/veranstaltung/%1").arg(id), a, "startliste", false))
            return *v;
        if (id != kVeranstaltung)
            return meldung(404, fehlertext(404));
        return daten("startliste", json(startliste(true, false)));
    });
    get(QStringLiteral("/startaufstellung/<arg>/<arg>"), [this](int turnier, int team, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("GET /api/v1/startaufstellung/%1/%2").arg(turnier).arg(team), a, QByteArray(), false))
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
        if (auto v = vorab(QStringLiteral("GET /api/v1/startliste/wettbewerbsart/%1").arg(art), a, "startliste", false))
            return *v;
        const bool formation = art == QLatin1String("FormationStdLat");
        if (art != QLatin1String("Einzel") && !formation)
            return meldung(404, fehlertext(404));
        if (ersatz.contains("starterliste")) // Medientyp derselbe, Inhalt ein anderer als der Startliste
            return HttpAntwort("application/vnd.tanzsport.esv.v1.startliste.l2+json", ersatz.value("starterliste"));
        return daten("startliste", json(startliste(false, formation)));
    });

    const auto ranglisten = [this](const QString &stichtag, const QString &ids, const HttpAnfrage &a) {
        const QString pfad = stichtag.isEmpty() ? ids : stichtag + QLatin1Char('/') + ids;
        if (auto v = vorab(QStringLiteral("GET /api/v1/ranglisten/") + pfad, a, "ranglisten", false))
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
        return daten("ranglisten", json(listen));
    };
    get(QStringLiteral("/ranglisten/<arg>"), [ranglisten](const QString &ids, const HttpAnfrage &a) { return ranglisten(QString(), ids, a); });
    get(QStringLiteral("/ranglisten/<arg>/<arg>"),
        [ranglisten](const QString &stichtag, const QString &ids, const HttpAnfrage &a) { return ranglisten(stichtag, ids, a); });

    const auto funktionaer = [this](const QString &id, const QString &jahr, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("GET /api/v1/funktionaer/") + id + (jahr.isEmpty() ? QString() : QLatin1Char('/') + jahr), a,
                           "funktionaer", false))
            return *v;
        if (lehneJahrAb && !jahr.isEmpty())
            return jahrAbgelehnt(jahr);
        for (const auto &e : alleLizenztraeger())
            if (e.toObject().value("id").toString() == id) {
                O o = e.toObject();
                if (jahr == QLatin1String("2026")) // im Vorjahr hatte niemand eine Lizenz
                    o["lizenzen"] = A{};
                return daten("funktionaer", json(o));
            }
        return meldung(404, fehlertext(404));
    };
    get(QStringLiteral("/funktionaer/<arg>"), [funktionaer](const QString &id, const HttpAnfrage &a) { return funktionaer(id, QString(), a); });
    get(QStringLiteral("/funktionaer/<arg>/<arg>"),
        [funktionaer](const QString &id, const QString &jahr, const HttpAnfrage &a) { return funktionaer(id, jahr, a); });
    const auto funktionaere = [this](const QString &jahr, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("GET /api/v1/funktionaere") + (jahr.isEmpty() ? QString() : QLatin1Char('/') + jahr), a, "funktionaere",
                           false))
            return *v;
        if (lehneJahrAb && !jahr.isEmpty())
            return jahrAbgelehnt(jahr);
        return daten("funktionaere", json(alleLizenztraeger()));
    };
    get(QStringLiteral("/funktionaere"), [funktionaere](const HttpAnfrage &a) { return funktionaere(QString(), a); });
    get(QStringLiteral("/funktionaere/<arg>"), [funktionaere](const QString &jahr, const HttpAnfrage &a) { return funktionaere(jahr, a); });

    get(QStringLiteral("/aufstiegstabelle/<arg>/<arg>"), [this](const QString &art, int jahr, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("GET /api/v1/aufstiegstabelle/%1/%2").arg(art).arg(jahr), a, "aufstiegstabellen", false))
            return *v;
        if (art != QLatin1String("Einzel"))
            return meldung(404, fehlertext(404));
        const auto k = [](const QString &klasse, const QJsonValue &ziel, int punkte, int plaetze, bool doppelstart = false) {
            return O{{"klasse", klasse}, {"zielklasse", ziel}, {"punkte", punkte}, {"plaetze", plaetze}, {"bisPlatz", 5}, {"doppelstart", doppelstart}};
        };
        return daten("aufstiegstabellen",
                     json(A{O{{"ltv", A{"TBW", "HTV"}},
                              {"minPunkte", 2},
                              {"tabellen", A{O{{"startgruppen", A{"Hgr", "HgrII"}}, {"turnierart", "Std"},
                                               {"kriterien", A{k("BSW", QJsonValue(), 0, 0), k("D", "C", 100, 7), k("C", "B", 150, 7), k("B", "A", 200, 7, true)}}}}}}}));
    });

    // --- schreibend ---
    const auto schreibe = [this](const QString &zeile, const HttpAnfrage &a, const QByteArray &name, int turnier,
                                 const std::function<std::optional<HttpAntwort>()> &pruefe) {
        if (auto v = vorab(zeile, a, name, true))
            return *v;
        rumpf = a.body();
        inhaltstyp = a.value("Content-Type");
        if (!bekanntesTurnier(turnier))
            return meldung(404, fehlertext(404));
        if (schreibantwort)
            return HttpAntwort("text/html", *schreibantwort);
        if (fehlerImRumpf)
            return meldung(604, fehlertext(604), QStringLiteral("starter[0].ergebnis fehlt"), true);
        if (auto v = pruefe())
            return *v;
        return meldung(200, QStringLiteral("OK"));
    };
    post(QStringLiteral("/ergebnis/<arg>"), [this, schreibe](int id, const HttpAnfrage &a) {
        return schreibe(QStringLiteral("POST /api/v1/ergebnis/%1").arg(id), a, "ergebnis", id, [&]() -> std::optional<HttpAntwort> {
            const QJsonDocument d = QJsonDocument::fromJson(a.body());
            if (!d.isObject())
                return meldung(400, fehlertext(400));
            const O o = d.object();
            if (!o["starter"].isArray() || !o["taenze"].isArray())
                return meldung(604, fehlertext(604), QStringLiteral("starter oder taenze fehlt"));
            if (!o["endergebnis"].isBool())
                return meldung(400, fehlertext(400), QStringLiteral("endergebnis fehlt"));
            if (o["endergebnis"].toBool())
                ++endergebnisse;
            return std::nullopt;
        });
    });
    post(QStringLiteral("/ausgefallen/<arg>"), [schreibe](int id, const HttpAnfrage &a) {
        return schreibe(QStringLiteral("POST /api/v1/ausgefallen/%1").arg(id), a, "turnierausfall", id, [&]() -> std::optional<HttpAntwort> {
            if (!QJsonDocument::fromJson(a.body()).isObject())
                return meldung(400, fehlertext(400));
            return std::nullopt;
        });
    });
    post(QStringLiteral("/wrzettelpdf/<arg>"), [schreibe](int id, const HttpAnfrage &a) {
        return schreibe(QStringLiteral("POST /api/v1/wrzettelpdf/%1").arg(id), a, QByteArray(), id, [&]() -> std::optional<HttpAntwort> {
            if (!a.value("Content-Type").startsWith("multipart/form-data; boundary=") || !a.body().contains("Content-Type: application/pdf"))
                return meldung(400, fehlertext(400));
            return std::nullopt;
        });
    });
    post(QStringLiteral("/wrzetteldigi/<arg>/<arg>"), [schreibe](int id, const QString &runde, const HttpAnfrage &a) {
        return schreibe(QStringLiteral("POST /api/v1/wrzetteldigi/%1/%2").arg(id).arg(runde), a, "wrzettel", id,
                        [&]() -> std::optional<HttpAntwort> {
                            if (!QJsonDocument::fromJson(a.body()).isArray())
                                return meldung(400, fehlertext(400));
                            return std::nullopt;
                        });
    });
}

HttpAntwort EsvAttrappe::daten(const QByteArray &name, const QByteArray &json) const
{
    return HttpAntwort("application/vnd.tanzsport.esv.v1." + name + ".l2+json", ersatz.value(name, json));
}

std::optional<HttpAntwort> EsvAttrappe::vorab(const QString &zeile, const HttpAnfrage &a, const QByteArray &name, bool schreiben)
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
    // Nur Level 2 (Fassung 2.0). Die PDF-Zettel und die Startaufstellung haben keinen eigenen Medientyp.
    const QByteArray typ = schreiben ? a.value("Content-Type") : a.value("Accept");
    if (!name.isEmpty() && typ != "application/vnd.tanzsport.esv.v1." + name + ".l2+json")
        return meldung(406, fehlertext(406));
    return std::nullopt;
}

bool EsvAttrappe::starte(quint16 port)
{
    return m_http.oeffne(QHostAddress::LocalHost, port);
}

} // namespace tz

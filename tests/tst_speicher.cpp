// Tests für Speichern/Laden (src/daten/speicher.*) und das Laden des Regelwerks.
// Alle Daten sind SELBST KONSTRUIERT.

#include "testregelwerk.h"
#include "daten/chairkennwort.h"
#include "daten/speicher.h"
#include "kern/stammdaten.h"
#include "kern/rundenablauf.h"
#include "kern/verfahren.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QtTest>

#include <set>

using namespace tz;

namespace {

Verein verein(const char *name, const char *ltv, const char *nation = "")
{
    Verein v;
    v.name = name;
    v.ltv = ltv;
    v.nation = nation;
    return v;
}

Person person(const char *vorname, const char *nachname, const char *dtv = "", const char *wdsf = "")
{
    Person p;
    p.vorname = vorname;
    p.nachname = nachname;
    p.dtvId = dtv;
    p.wdsfId = wdsf;
    return p;
}

// Version 2 mit allen Feldern auf Werten ungleich dem Standard.
Veranstaltung beispiel()
{
    Veranstaltung v;
    v.titel = "Süddeutsche Tanzsporttage – Größe & Maß";
    v.datumVon = "2026-12-19";
    v.datumBis = "2026-12-20";
    v.turnierstaette = {"Festhalle Würzburg", "Straße der Äpfel 5", "97070", "Würzburg"};
    v.veranstalter = verein("TSC Blau-Weiß Grünstadt e. V.", "TBW", "GER");
    v.ausrichter = verein("Tanzsportclub Ößlingen", "LTV Bayern");
    v.startnummernModus = StartnummernModus::JeTurnier;

    Funktionaer f1;
    f1.id = 1;
    f1.funktion = "Turnierleiter";
    f1.name = "Jürgen Müller";
    f1.verein = verein("TSC Köln", "TNW");
    f1.verbandsId = "TL-77";
    Funktionaer f2;
    f2.id = 5;
    f2.funktion = "Beisitzer";
    f2.name = "Beate Weiß";
    f2.verein = verein("TC Straßburg", "TBW");
    v.funktionaere = {f1, f2};

    const char *wr[][4] = {{"A", "Dr. Käthe Größmann", "TC Düsseldorf", "TNW"},
                           {"B", "Max Mustermann", "TSZ Aachen", "TNW"},
                           {"C", "Zoë Çelik", "TSC Ørsted", ""}};
    for (int i = 0; i < 3; ++i) {
        Wertungsrichter w;
        w.id = 11 + i;
        w.kennung = wr[i][0];
        w.name = wr[i][1];
        w.verein = verein(wr[i][2], wr[i][3]);
        v.wertungsrichter.push_back(w);
    }
    v.wertungsrichter[0].verbandsId = "WR-1";
    v.wertungsrichter[0].sprache = "en";
    v.wertungsrichter[0].wdsfId = "10090001";
    v.wertungsrichter[0].esvLizenzen = {{"WR-A-Std", "WR-A-Lat"}, "2027-03-01", 2027, false, kLizenzquelleZwe};
    v.wertungsrichter[1].esvLizenzen = {{}, "2027-03-01", 2027, true}; // der ESV unbekannt
    v.wertungsrichter[0].wdsfLizenzen = {10090001, {{"Adjudicator", "Active", "General", "2027-12-31", "", "2027-06-30"}, {"Athlete", "Expired", "", "2026-11-01", "", ""}}, "2027-03-01", false};
    v.wertungsrichter[1].wdsfLizenzen = {10090002, {}, "2027-03-01", true}; // der WDSF unbekannt

    Flaeche fl;
    fl.id = 3;
    fl.kuerzel = "A";
    fl.belag = "Parkett";
    fl.laenge = 20.5;
    fl.breite = 14;
    fl.halle = "Halle Süd";
    v.flaechen = {fl};
    v.panels = {{2, "Panel Nord", {11, 13}}};

    Starter s1;
    s1.id = 1;
    s1.partner = person("Jörg", "Schäfer", "DTV-1", "10001");
    s1.partnerin = person("Åsa", "Weiß-Öztürk", "DTV-2", "10002");
    s1.verein = verein("TSC Mainz", "TRP", "GER");
    s1.globaleNummer = 101;
    s1.paarId = "P-55";
    Starter s2;
    s2.id = 2;
    s2.partner = person("Hans", "Maier");
    s2.partnerin = person("Greta", "Maier");
    s2.verein = verein("TC Ulm", "TBW", "AUT");
    Starter s3;
    s3.id = 3;
    s3.art = StarterArt::Einzel;
    s3.partner = person("Solo", "Tänzer");
    Starter s4;
    s4.id = 7;
    s4.art = StarterArt::Team;
    s4.teamname = "Formation Ost";
    s4.kurzname = "Ost";
    s4.trainer = "Alex Beispiel";
    s4.musikthema = "Tanz der Beispiele";
    v.starter = {s1, s2, s3, s4};

    Turnier t;
    t.id = 42;
    t.titel = "Hgr. S Standard";
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "S";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.datum = "2026-12-19";
    t.uhrzeit = "14:30";
    t.turnierNummer = "123456";
    t.wdsfNummer = "65738";
    t.weltranglisteStand = "2026-12-01";
    t.wdsfZuordnung = {65738, {{9001, 11, 0}, {9000, 0, 1}}};
    t.kuerzel = "HS";
    t.zulassung = "DTV offen";
    t.flaecheId = 3;
    t.wertungsrichterIds = {11, 12, 13};
    t.rollen.turnierleiterId = 1;
    t.rollen.beisitzerIds = {5};
    t.rollen.protokollIds = {5, 1};
    t.rollen.musikIds = {1, 5};
    t.rollen.chairmanId = 1;

    Meldung m1;
    m1.starterId = 1;
    m1.startnummer = 101;
    m1.anwesenheit = Anwesenheit::Anwesend;
    m1.gesetztFuerRunde = 2;
    m1.weltranglistenplatz = 17;
    m1.wdsfTeilnehmer = 501;
    m1.meldedatum = "2026-11-30";
    Meldung m2;
    m2.starterId = 2;
    m2.startnummer = 102;
    m2.anwesenheit = Anwesenheit::FehltEntschuldigt;
    m2.status = Meldestatus::Nachgemeldet;
    Meldung m3;
    m3.starterId = 3;
    m3.startnummer = 103;
    m3.anwesenheit = Anwesenheit::FehltUnentschuldigt;
    m3.status = Meldestatus::Abgemeldet;
    Meldung m4;
    m4.starterId = 7;
    m4.startnummer = 104;
    t.meldungen = {m1, m2, m3, m4};

    Runde vor;
    vor.art = Rundenart::Vorrunde;
    vor.startnummern = {101, 102, 103};
    vor.zuQualifizieren = 2;
    vor.wertungen = {
        {{1, 1, 0}, {0, 1, 1}, {0, 0, 0}}, // Langsamer Walzer
        {{1, 0, 1}, {1, 1, 1}, {0, 0, 1}}, // Tango
    };
    vor.eingabe = Eingabeweg::Digital;
    Runde zwi;
    zwi.art = Rundenart::Zwischenrunde;
    zwi.startnummern = {101, 102};
    zwi.zuQualifizieren = 1;
    zwi.taenze = {"Tango"};
    zwi.wertungsrichterIds = {12, 13};
    zwi.wertungen = {{{1, 1}, {0, 0}}};
    Runde end;
    end.art = Rundenart::Endrunde;
    end.startnummern = {101, 102};
    end.wertungen = {{{1, 2, 1}, {2, 1, 2}}, {{2, 1, 1}, {1, 2, 0}}};
    t.runden = {vor, zwi, end};

    Turnier leer;
    leer.id = 43;
    leer.titel = "Leeres Turnier";

    v.turniere = {t, leer};
    return v;
}

// Feste Datei im alten Format 1: Starter und Wertungsrichter je Turnier.
// Paar Schäfer/Weiß startet in beiden Turnieren (mit derselben Nummer),
// Wertungsrichterin Größmann ebenfalls; im zweiten Turnier steht ein Paar
// ohne Namen und ein Paar doppelt (zwei Einträge, nie zusammenführen).
const char *const kVersion1 = R"({
  "format": 1,
  "titel": "Alte Datei",
  "datumVon": "2025-05-01",
  "datumBis": "2025-05-01",
  "turnierstaette": {"name": "Halle", "anschrift": "", "plz": "", "ort": "Ulm"},
  "veranstalter": {"name": "TC Ulm", "ltv": "TBW"},
  "ausrichter": {"name": "TC Ulm", "ltv": "TBW"},
  "funktionaere": [{"rolle": "Turnierleiter", "name": "Jürgen Müller", "club": {"name": "TSC Köln", "ltv": "TNW"}}],
  "turniere": [
    {"id": 1, "titel": "D Standard", "wettbewerbsart": "Einzel", "turnierform": "OT",
     "startgruppe": "Hgr.", "startklasse": "D", "turnierart": "Standard",
     "taenze": ["Langsamer Walzer", "Tango"],
     "wertungsrichter": [
       {"kennung": "A", "name": "Dr. Käthe Größmann", "club": {"name": "TC Düsseldorf", "ltv": "TNW"}},
       {"kennung": "B", "name": "Max Mustermann", "club": {"name": "TSZ Aachen", "ltv": "TNW"}},
       {"kennung": "C", "name": "Ute Eins", "club": {"name": "TC Nord", "ltv": "HATV"}}],
     "starter": [
       {"startnummer": 11, "partner": {"vorname": "Jörg", "nachname": "Schäfer"},
        "partnerin": {"vorname": "Åsa", "nachname": "Weiß"}, "club": {"name": "TSC Mainz", "ltv": "TRP"},
        "staat": "GER", "status": "anwesend"},
       {"startnummer": 12, "partner": {"vorname": "Hans", "nachname": "Maier"},
        "partnerin": {"vorname": "Greta", "nachname": "Maier"}, "club": {"name": "TC Ulm", "ltv": "TBW"},
        "staat": "", "status": "entschuldigt"}],
     "runden": [{"art": "endrunde", "startnummern": [11, 12], "zuQualifizieren": 0,
                 "wertungen": [[[1, 2, 1], [2, 1, 2]], [[1, 1, 2], [2, 2, 1]]]}]},
    {"id": 2, "titel": "C Standard", "wettbewerbsart": "Einzel", "turnierform": "OT",
     "startgruppe": "Hgr.", "startklasse": "C", "turnierart": "Standard",
     "taenze": ["Tango"],
     "wertungsrichter": [
       {"kennung": "A", "name": "Zoë Neu", "club": {"name": "TC Süd", "ltv": "TBW"}},
       {"kennung": "B", "name": "Dr. Käthe Größmann", "club": {"name": "TC Düsseldorf", "ltv": "TNW"}},
       {"kennung": "C", "name": "", "club": {"name": "", "ltv": ""}}],
     "starter": [
       {"startnummer": 11, "partner": {"vorname": "Jörg", "nachname": "Schäfer"},
        "partnerin": {"vorname": "Åsa", "nachname": "Weiß"}, "club": {"name": "TSC Mainz", "ltv": "TRP"},
        "staat": "GER", "status": "fehlt"},
       {"startnummer": 21, "partner": {"vorname": "", "nachname": ""},
        "partnerin": {"vorname": "", "nachname": ""}, "club": {"name": "", "ltv": ""}, "status": "gemeldet"},
       {"startnummer": 22, "partner": {"vorname": "Ole", "nachname": "Zwilling"},
        "partnerin": {"vorname": "", "nachname": ""}, "club": {"name": "TC Ulm", "ltv": "TBW"}, "status": "gemeldet"},
       {"startnummer": 23, "partner": {"vorname": "Ole", "nachname": "Zwilling"},
        "partnerin": {"vorname": "", "nachname": ""}, "club": {"name": "TC Ulm", "ltv": "TBW"}, "status": "gemeldet"}],
     "runden": [{"art": "vorrunde", "startnummern": [11, 21, 22, 23], "zuQualifizieren": 2,
                 "wertungen": [[[1, 1, 0], [0, 1, 1], [1, 0, 0], [0, 0, 1]]]}]}
  ]
})";

QByteArray dateiInhalt(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void schreibe(const QString &pfad, const QByteArray &daten)
{
    QFile f(pfad);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(daten);
}

// Ändert Runde `j` des ersten Turniers im JSON.
template <typename F>
QJsonObject mitRunde(QJsonObject o, int j, F aendern)
{
    QJsonArray turniere = o["turniere"].toArray();
    QJsonObject t = turniere[0].toObject();
    QJsonArray runden = t["runden"].toArray();
    QJsonObject r = runden[j].toObject();
    aendern(r);
    runden[j] = r;
    t["runden"] = runden;
    turniere[0] = t;
    o["turniere"] = turniere;
    return o;
}

// Format-2-Datei aus einem Turnier (ohne Phasenfelder), wie ein älterer
// Programmstand sie geschrieben hätte.
QJsonObject format2Mit(const Turnier &t)
{
    Veranstaltung v;
    v.datumVon = "2026-06-01";
    v.turniere = {t};
    QJsonObject o = nachJson(v);
    o["format"] = 2;
    return o;
}

Runde kreuzrunde(Rundenart art, std::vector<int> nummern, int zuQualifizieren)
{
    Runde r;
    r.art = art;
    r.startnummern = std::move(nummern);
    r.zuQualifizieren = zuQualifizieren;
    return r;
}

} // namespace

class TstSpeicher : public QObject
{
    Q_OBJECT

private slots:
    // Prüfrunde 4, R4-VW-1: Ein Stand bis Format 9 löscht diese Felder beim Speichern, er muss die Datei ablehnen.
    void neueFelderNurMitNeuemFormat_data()
    {
        QTest::addColumn<int>("feld");
        QTest::newRow("esvWettbewerbsart") << 0;
        QTest::newRow("abmeldungAusEsv") << 1;
        QTest::newRow("esvAngenommen") << 2;
        QTest::newRow("wdsfHochgeladen") << 3;
        QTest::newRow("netz.teams") << 4;
    }
    void neueFelderNurMitNeuemFormat()
    {
        QFETCH(int, feld);
        Veranstaltung v;
        v.titel = "Probe";
        v.starter.emplace_back().id = 1;
        Turnier &t = v.turniere.emplace_back();
        t.id = 1;
        t.meldungen.emplace_back().starterId = 1;
        const int ohne = nachJson(v)["format"].toInt();
        QCOMPARE(ohne, kFormatVersion); // ohne die Felder wie bisher
        switch (feld) {
        case 0: t.esvWettbewerbsart = "SoloStandard"; break;
        case 1:
            t.meldungen[0].status = Meldestatus::Abgemeldet;
            t.meldungen[0].abmeldungAusEsv = true;
            break;
        case 2: t.ablauf.esvAngenommen = true; break;
        case 3: t.ablauf.wdsfHochgeladen = "offen"; break;
        case 4: v.netz.teams["rechner"] = "3/18"; break;
        }
        const QJsonObject o = nachJson(v);
        QVERIFY2(o["format"].toInt() > 9, qPrintable(QString::number(o["format"].toInt())));
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(o, w, &fehler), qPrintable(fehler));
        QCOMPARE(nachJson(w), o);
    }
    // Fehlt „zaehlung“, stammt die Datei aus einem Stand, der nicht Angetretene noch mitzählte: abgeschlossene Turniere nennen.
    void zaehlungNichtAngetretener()
    {
        Veranstaltung v;
        v.kennung = "z";
        Turnier t;
        t.id = 4;
        for (int nr = 1; nr <= 3; ++nr) {
            Meldung m;
            m.starterId = m.startnummer = nr;
            t.meldungen.push_back(m);
        }
        Runde r;
        r.art = Rundenart::Endrunde;
        r.startnummern = {1, 2, 3};
        t.runden = {r};
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        v.turniere = {t};
        QVERIFY(!nachJson(v).contains("zaehlung")); // nur, wo es darauf ankommt
        v.turniere[0].runden[0].ausfaelle.push_back({2, 0, Ausfallart::NichtAngetreten, false, {}, {}});
        QJsonObject o = nachJson(v);
        QVERIFY(o.contains("zaehlung"));
        Veranstaltung w;
        QVERIFY(ausJson(o, w));
        QVERIFY(andersGezaehlte(w).empty());
        o.remove("zaehlung");
        QVERIFY(ausJson(o, w));
        QCOMPARE(andersGezaehlte(w), (std::vector<std::pair<int, std::vector<int>>>{{4, {2}}}));
        QVERIFY(!nachJson(w).contains("zaehlung")); // bis das Programm darauf hingewiesen hat
        w.turniere[0].runden[0].ausfaelle[0].art = Ausfallart::Aufgabe; // Abbruch zählt weiter mit
        QVERIFY(andersGezaehlte(w).empty());
    }

    // R2-VW-1: Ein vor dem 30.12.2026 abgeschlossenes Turnier (Feld „dqPlatzFrei“ fehlt) zeigt dieselben Plätze wie damals,
    // auch nach dem Speichern. Offene und neu abgeschlossene lassen den Platz des Disqualifizierten frei (TSO C 19.1).
    void abgeschlosseneBehaltenPlaetzeNachDisqualifikation()
    {
        Veranstaltung v;
        Turnier t;
        t.id = 4;
        t.turnierform = "OT";
        t.taenze = {"Langsamer Walzer"};
        for (int nr = 1; nr <= 5; ++nr) {
            v.starter.push_back({});
            v.starter.back().id = nr;
            Meldung m;
            m.starterId = m.startnummer = nr;
            m.anwesenheit = Anwesenheit::Anwesend;
            t.meldungen.push_back(m);
        }
        Runde vor;
        vor.art = Rundenart::Vorrunde;
        vor.startnummern = {1, 2, 3, 4, 5};
        vor.zuQualifizieren = 2;
        vor.schnitt = 2;
        vor.eingabeart = Eingabeart::Kreuzsumme;
        vor.kreuzsummen = {5, 4, 3, 2, 1};
        vor.ausfaelle.push_back({3, 1, Ausfallart::Disqualifikation, false, {}, {}});
        Runde end;
        end.art = Rundenart::Endrunde;
        end.startnummern = {1, 2};
        end.wertungen = {{{1}, {2}}};
        t.wertungsrichterIds = {1};
        t.runden = {vor, end};
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        v.turniere = {t};
        const auto platz = [](const Veranstaltung &w, int nr) { // Gesamtergebnis und Liste der Ausgeschiedenen
            int a = 0, b = 0;
            for (const Ergebniszeile &z : gesamtergebnisImTurnier(w.turniere[0]).zeilen)
                if (z.startnummer == nr)
                    a = z.platz.von;
            for (const AusgeschiedenesPaar &p : ausgeschiedenePaare(w.turniere[0], 0))
                if (p.startnummer == nr)
                    b = p.platzVon;
            return a == b ? a : -1;
        };
        Veranstaltung w;
        QVERIFY(ausJson(nachJson(v), w));
        QCOMPARE(platz(w, 4), 4); // offen: der Platz bleibt frei
        QVERIFY(!turnierNachJson(w.turniere[0]).contains("dqPlatzFrei"));

        schliesseTurnierAb(v.turniere[0], "2026-12-31T18:00:00");
        QVERIFY(ausJson(nachJson(v), w));
        QCOMPARE(platz(w, 4), 4); // mit diesem Stand abgeschlossen
        QCOMPARE(platz(w, 5), 5);

        QJsonObject o = nachJson(v);
        QJsonArray l = o["turniere"].toArray();
        QJsonObject alt = l[0].toObject();
        QVERIFY(alt.contains("dqPlatzFrei"));
        // Prüfrunde 3, R3-VW-1: Ein Stand bis Format 7 löscht das Feld beim Speichern, er muss die Datei ablehnen.
        QCOMPARE(o["format"].toInt(), kFormatStichrundenausfall);
        alt.remove("dqPlatzFrei");
        l[0] = alt;
        o["turniere"] = l;
        QVERIFY(ausJson(o, w));
        QCOMPARE(platz(w, 4), 3); // wie damals ausgehängt
        QCOMPARE(platz(w, 5), 4);
        QVERIFY(nachJson(w)["format"].toInt() < kFormatStichrundenausfall); // ohne das Feld wie bisher
        Veranstaltung x;
        QVERIFY(ausJson(nachJson(w), x));
        QCOMPARE(platz(x, 4), 3);

        oeffneTurnierWieder(x.turniere[0], "2026-12-31T19:00:00", "Test");
        QCOMPARE(platz(x, 4), 4); // Korrektur: heutige Zählung, auch nach dem Abschließen
        schliesseTurnierAb(x.turniere[0], "2026-12-31T19:05:00");
        QCOMPARE(platz(x, 4), 4);
        QVERIFY(turnierNachJson(x.turniere[0]).contains("dqPlatzFrei"));
    }

    // WDSF-Zertifizierung 1.2 und 1.3: Kennwort der Chairperson nie im Klartext in der Datei.
    void kennwortDerChairperson()
    {
        const QString kennwort = QStringLiteral("Beispiel 2026");
        Veranstaltung v, w;
        QVERIFY(!pruefeChairKennwort(v, QString()));
        QVERIFY(!setzeChairKennwort(v, QStringLiteral("kurz")));
        QVERIFY(setzeChairKennwort(v, kennwort) && setzeChairKennwort(w, kennwort));
        QVERIFY(v.chairKennwort.wert != w.chairKennwort.wert); // eigenes Salz
        const QByteArray datei = QJsonDocument(nachJson(v)).toJson();
        QVERIFY(!datei.contains(kennwort.toUtf8()));
        Veranstaltung gelesen;
        QString fehler;
        QVERIFY2(ausJson(QJsonDocument::fromJson(datei).object(), gelesen, &fehler), qPrintable(fehler));
        QVERIFY(pruefeChairKennwort(gelesen, kennwort));
        QVERIFY(!pruefeChairKennwort(gelesen, QStringLiteral("beispiel 2026")));
        QVERIFY(!nachJson(Veranstaltung{}).contains(QStringLiteral("chairKennwort")));
    }

    void rundreiseJson()
    {
        const Veranstaltung v = beispiel();
        const QJsonObject json = nachJson(v);
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(json, w, &fehler), qPrintable(fehler));
        QCOMPARE(QJsonDocument(nachJson(w)), QJsonDocument(json));
        pruefeFelder(w);
    }

    // Videovorlagen (ADR-29) reisen als JSON-Objekt in der Veranstaltung mit; alte
    // Dateien ohne die Felder laden leer, und eine Wahl ohne Vorlage verfällt.
    void videovorlagenRundreise()
    {
        Veranstaltung v = beispiel();
        v.videovorlagen.push_back({"abc", "Vereinsfarben", R"({"art":"tanzturnier-videovorlage","format":1,"name":"Vereinsfarben"})"});
        v.videovorlage = "abc";
        const QJsonObject json = nachJson(v);
        QVERIFY(json.value("videovorlagen").toArray().at(0).toObject().value("inhalt").isObject());
        Veranstaltung w;
        QVERIFY(ausJson(json, w));
        QCOMPARE(w.videovorlagen.size(), size_t(1));
        QCOMPARE(w.videovorlagen[0].kennung, std::string("abc"));
        QCOMPARE(w.videovorlagen[0].name, std::string("Vereinsfarben"));
        QCOMPARE(w.videovorlage, std::string("abc"));
        // Mitgelieferter Satz: nur die Kennung; je Turnier eine eigene Vorlage (additiv 2026-12-29).
        Veranstaltung satz;
        satz.videovorlage = "satz:dtv";
        satz.turniere.resize(2);
        satz.turniere[1].videovorlage = "satz:wdsf-pd";
        const QJsonObject kurz = nachJson(satz);
        QVERIFY(!kurz.value("turniere").toArray().at(0).toObject().contains("videovorlage"));
        Veranstaltung gelesen;
        QVERIFY(ausJson(kurz, gelesen));
        QCOMPARE(gelesen.videovorlage, std::string("satz:dtv"));
        QVERIFY(gelesen.turniere[0].videovorlage.empty());
        QCOMPARE(gelesen.turniere[1].videovorlage, std::string("satz:wdsf-pd"));
        QCOMPARE(QJsonDocument(nachJson(w)), QJsonDocument(json));

        QJsonObject ohne = json;
        ohne.remove("videovorlagen");
        Veranstaltung x;
        QVERIFY(ausJson(ohne, x));
        QVERIFY(x.videovorlagen.empty());
        QVERIFY(x.videovorlage.empty()); // gewählte Vorlage gibt es nicht mehr

        Veranstaltung alt;
        QVERIFY(ausJson(nachJson(beispiel()), alt));
        QVERIFY(alt.videovorlagen.empty() && alt.videovorlage.empty());
    }

    // Veranstaltungsweite WR-Kürzel (bis 3 Zeichen) und Turnierkürzel
    // (Wasserzeichen) bleiben beim Speichern/Laden erhalten.
    void kuerzelRundreise()
    {
        Veranstaltung v = beispiel();
        v.wertungsrichter[0].kennung = "QX";
        v.wertungsrichter[1].kennung = "ZZY";
        v.turniere[0].kuerzel = "XY";
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        QCOMPARE(w.wertungsrichter[0].kennung, std::string("QX"));
        QCOMPARE(w.wertungsrichter[1].kennung, std::string("ZZY"));
        QCOMPARE(w.wertungsrichter[2].kennung, std::string("C"));
        QCOMPARE(w.turniere[0].kuerzel, std::string("XY"));
        // leeres Turnierkürzel bleibt leer (kein Wasserzeichen)
        v.turniere[0].kuerzel.clear();
        QVERIFY(ausJson(nachJson(v), w, &fehler));
        QVERIFY(w.turniere[0].kuerzel.empty());
    }

    // Gespeicherte Auslosung: bleibt nach Speichern/Laden identisch; Dateien
    // ohne Auslosung laden weiter (additives Feld, keine neue Formatversion).
    void auslosungRundreise()
    {
        Veranstaltung v = beispiel();
        Turnier t;
        t.id = 99;
        t.taenze = {"Samba", "Jive"};
        Runde r;
        r.art = Rundenart::Vorrunde;
        r.startnummern = {5, 6, 7};
        r.auslosung.herkunft = Losherkunft::Extern;
        r.auslosung.gruppen = {{{7}, {5}, {6}}, {{6}, {7}, {5}}};
        r.auslosung.jeTanz = true;
        r.auslosung.zeitpunkt = "2026-12-19T11:22:33";
        t.runden.push_back(r);
        Runde ohne = r;
        ohne.auslosung = {};
        t.runden.push_back(ohne);
        v.turniere.push_back(t);
        QTemporaryDir dir;
        const QString pfad = dir.filePath("v.json");
        QVERIFY(speichere(v, pfad));
        Veranstaltung w;
        QString fehler;
        QVERIFY2(lade(pfad, w, &fehler), qPrintable(fehler));
        const Rundenauslosung &a = w.turniere.back().runden[0].auslosung;
        QCOMPARE(a.herkunft, Losherkunft::Extern);
        QCOMPARE(a.gruppen, r.auslosung.gruppen);
        QCOMPARE(a.jeTanz, true);
        QCOMPARE(a.zeitpunkt, r.auslosung.zeitpunkt);
        QCOMPARE(w.turniere.back().runden[1].auslosung.herkunft, Losherkunft::Keine);
        QVERIFY(!nachJson(w)["turniere"].toArray().last()["runden"].toArray()[1].toObject().contains("auslosung"));
        // ausgelost, für alle Tänze gleich, mit Startwert
        v.turniere.back().runden[0].auslosung.herkunft = Losherkunft::Ausgelost;
        v.turniere.back().runden[0].auslosung.startwert = 4711;
        v.turniere.back().runden[0].auslosung.jeTanz = false;
        QVERIFY(ausJson(nachJson(v), w));
        QCOMPARE(w.turniere.back().runden[0].auslosung.startwert, 4711);
        QCOMPARE(w.turniere.back().runden[0].auslosung.jeTanz, false);
        QCOMPARE(QJsonDocument(nachJson(w)), QJsonDocument(nachJson(v)));
    }

    // Mehrplatz (Stufe 2a): stabile Veranstaltungskennung, additiv gespeichert.
    // Vergabe (Neu, Duplizieren, Speichern unter, erstes Speichern alter
    // Dateien) liegt in src/app und wird im Selbsttest geprüft.
    void veranstaltungskennungRundreise()
    {
        Veranstaltung v;
        v.kennung = "3f0c8a52-1d2e-4b7a-9c3d-5e6f7a8b9c0d";
        v.titel = "Kennungsprobe";
        Veranstaltung w;
        QVERIFY(ausJson(nachJson(v), w));
        QCOMPARE(w.kennung, v.kennung);
        QTemporaryDir dir;
        const QString pfad = dir.filePath(QStringLiteral("k.json"));
        QVERIFY(speichere(v, pfad));
        Veranstaltung x;
        QVERIFY(lade(pfad, x));
        QCOMPARE(x.kennung, v.kennung);
    }

    void alteDateiOhneKennungLaedtMitLeererKennung()
    {
        QJsonObject o = nachJson(Veranstaltung{});
        o.remove(QStringLiteral("kennung"));
        Veranstaltung w;
        w.kennung = "vorher";
        QVERIFY(ausJson(o, w));
        QVERIFY(w.kennung.empty()); // wird beim nächsten Speichern vergeben
    }

    void formatVersionWirdGeschrieben()
    {
        QCOMPARE(nachJson(Veranstaltung{})["format"].toInt(), kFormatVersion);
    }

    // Felder einer Runde, die der Ablauf nie so schreibt: Die Datei wird abgelehnt und das Feld genannt.
    void unmoeglicheRundenfelderAbgelehnt()
    {
        Turnier t;
        t.id = 1;
        t.runden = {kreuzrunde(Rundenart::Endrunde, {1, 2}, 0), kreuzrunde(Rundenart::Endrunde, {3, 4}, 0)};
        Veranstaltung v;
        v.turniere = {t};
        const auto meldung = [&](int runde, const char *feld, const QJsonValue &wert) {
            const QJsonObject o = mitRunde(nachJson(v), runde, [&](QJsonObject &r) { r[QLatin1String(feld)] = wert; });
            Veranstaltung w;
            QString fehler;
            return ausJson(o, w, &fehler) ? QStringLiteral("angenommen") : fehler;
        };
        for (const int zahl : {0, -2})
            QVERIFY2(meldung(0, "zielzahl", zahl).contains(QStringLiteral("zielzahl")), qPrintable(QString::number(zahl)));
        for (const int zahl : {-1, 1, 6})
            QCOMPARE(meldung(0, "zielzahl", zahl), QStringLiteral("angenommen"));
        QVERIFY(meldung(0, "siegerWeiter", true).contains(QStringLiteral("siegerWeiter"))); // vor der ersten Runde gibt es keine
        QCOMPARE(meldung(1, "siegerWeiter", true), QStringLiteral("angenommen"));
    }

    // Format 6 nur mit Sperre oder Duell-Finale; ein älterer Stand lehnt die Datei dann ab, statt die Felder zu verlieren.
    void formatNurMitSperreOderDuell()
    {
        const auto pruefe = [](const Veranstaltung &v, int soll) {
            const QJsonObject o = nachJson(v);
            Veranstaltung w;
            QString fehler;
            return o["format"].toInt() == soll && ausJson(o, w, &fehler) && nachJson(w) == o;
        };
        Veranstaltung v = beispiel();
        QVERIFY(!v.starter.empty() && !v.turniere.empty() && !v.turniere[0].runden.empty() && !v.turniere[0].runden[0].startnummern.empty());
        const int vorher = nachJson(v)["format"].toInt();
        QVERIFY(vorher < kFormatSperreDuell);
        v.starter[0].gesperrt = true;
        QVERIFY(pruefe(v, kFormatSperreDuell));
        v.starter[0].gesperrt = false;
        QVERIFY(pruefe(v, vorher));
        Rundenausfall x;
        x.startnummer = v.turniere[0].runden[0].startnummern[0];
        x.art = Ausfallart::NichtAngetreten;
        x.sperre = true;
        v.turniere[0].runden[0].ausfaelle.push_back(x);
        QVERIFY(pruefe(v, kFormatSperreDuell));
        v.turniere[0].runden[0].ausfaelle.pop_back();
        v.turniere[0].runden[0].duell = true;
        QCOMPARE(nachJson(v)["format"].toInt(), kFormatSperreDuell);
    }

    // Format 7 nur mit offener Nachmeldung, digital unterschriebenem Bogen oder Rangliste: Ein Stand bis Format 6 übergeht
    // die Felder und löscht sie beim Speichern, er muss die Datei also ablehnen. Alle anderen Dateien bleiben unverändert.
    void formatNurMitGeschuetztenFeldern()
    {
        const auto pruefe = [](const Veranstaltung &v, int soll) {
            const QJsonObject o = nachJson(v);
            Veranstaltung w;
            QString fehler;
            QCOMPARE(o["format"].toInt(), soll);
            QVERIFY2(ausJson(o, w, &fehler), qPrintable(fehler));
            QCOMPARE(nachJson(w), o);
        };
        Veranstaltung v = beispiel();
        QVERIFY(!v.turniere.empty() && !v.turniere[0].runden.empty() && !v.turniere[0].meldungen.empty());
        Turnier &t = v.turniere[0];
        const QJsonObject vorher = nachJson(v);
        QVERIFY(vorher["format"].toInt() <= 6);
        t.meldungen[0].nachmeldungOffen = true;
        pruefe(v, 7);
        t.meldungen[0].nachmeldungOffen = false;
        t.runden[0].digitalAbgegeben = {1};
        pruefe(v, 7);
        t.runden[0].digitalAbgegeben.clear();
        t.esvRanglistenId = "Hgr-Std";
        v.starter[0].gesperrt = true; // allein Format 6
        pruefe(v, 7);
        v.starter[0].gesperrt = false;
        t.esvRanglistenId.clear();
        QCOMPARE(nachJson(v), vorher);
    }

    void leereVeranstaltung()
    {
        Veranstaltung w;
        w.titel = "vorher";
        QVERIFY(ausJson(nachJson(Veranstaltung{}), w));
        QVERIFY(w.titel.empty());
        QVERIFY(w.turniere.empty());
        QVERIFY(w.funktionaere.empty());
    }

    void rundreiseDatei()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString pfad = dir.filePath("veranstaltung.json");
        const Veranstaltung v = beispiel();
        QString fehler;
        QVERIFY2(speichere(v, pfad, &fehler), qPrintable(fehler));

        QJsonParseError pe;
        const auto doc = QJsonDocument::fromJson(dateiInhalt(pfad), &pe);
        QCOMPARE(pe.error, QJsonParseError::NoError);
        QVERIFY(doc.isObject());
        QCOMPARE(doc.object(), nachJson(v));

        Veranstaltung w;
        QVERIFY2(lade(pfad, w, &fehler), qPrintable(fehler));
        QCOMPARE(QJsonDocument(nachJson(w)), QJsonDocument(nachJson(v)));
        pruefeFelder(w);
    }

    void speichernUeberschreibtVorhandeneDatei()
    {
        QTemporaryDir dir;
        const QString pfad = dir.filePath("v.json");
        Veranstaltung a;
        a.titel = "alt";
        QVERIFY(speichere(a, pfad));
        Veranstaltung b;
        b.titel = "neu";
        QVERIFY(speichere(b, pfad));
        Veranstaltung w;
        QVERIFY(lade(pfad, w));
        QCOMPARE(QString::fromStdString(w.titel), QString("neu"));
    }

    void speichernInNichtVorhandenesVerzeichnisScheitert()
    {
        QTemporaryDir dir;
        QString fehler;
        QVERIFY(!speichere(Veranstaltung{}, dir.filePath("gibtsnicht/v.json"), &fehler));
        QVERIFY(!fehler.isEmpty());
    }

    void unbekannteFormatversionWirdAbgelehnt_data()
    {
        QTest::addColumn<int>("format");
        QTest::newRow("99") << 99;
        QTest::newRow("0") << 0;
        QTest::newRow("negativ") << -1;
        QTest::newRow("naechste") << kFormatHoechstens + 1;
    }
    // Beschädigte Datei: Eine Liste mit falschem Typ läse sich als leer.
    void listeMitFalschemTypWirdAbgelehnt()
    {
        const QJsonObject json = nachJson(beispiel());
        const auto fehlerBei = [](const QJsonObject &o) {
            Veranstaltung w;
            QString fehler;
            return ausJson(o, w, &fehler) ? QString() : fehler;
        };
        QCOMPARE(fehlerBei(json), QString());
        for (const char *feld : {"turniere", "starter", "wertungsrichter", "zahlungen"}) {
            QJsonObject o = json;
            o[QLatin1String(feld)] = QStringLiteral("x");
            QVERIFY2(fehlerBei(o).contains(QLatin1String(feld)), feld);
            o[QLatin1String(feld)] = QJsonObject{};
            QVERIFY2(fehlerBei(o).contains(QLatin1String(feld)), feld);
        }
        QJsonObject o = json;
        QJsonArray l = o["turniere"].toArray();
        QJsonObject t = l[0].toObject();
        t["meldungen"] = 3;
        l[0] = t;
        o["turniere"] = l;
        QVERIFY(fehlerBei(o).contains(QStringLiteral("turniere[0].meldungen")));
        l[0] = 1;
        o["turniere"] = l;
        QVERIFY(fehlerBei(o).contains(QStringLiteral("turniere[0]")));
    }
    // V-5: Von Hand verfälschte Werte läsen sich als 0 oder leer, und das nächste Speichern schriebe das fest.
    void verfaelschteWerteWerdenGemeldet_data()
    {
        QTest::addColumn<QString>("stelle"); // Schritte durch Punkte getrennt
        QTest::addColumn<QJsonValue>("wert");
        QTest::addColumn<QString>("genannt");
        QTest::newRow("Startnummer als Text") << "turniere.0.meldungen.0.startnummer" << QJsonValue("12") << "turniere[0].meldungen[0].startnummer ist keine ganze Zahl, sondern „12“";
        QTest::newRow("Startnummer mit Komma") << "turniere.0.meldungen.0.startnummer" << QJsonValue(12.5) << "turniere[0].meldungen[0].startnummer";
        QTest::newRow("Starter der Meldung") << "turniere.0.meldungen.0.starter" << QJsonValue(true) << "turniere[0].meldungen[0].starter";
        QTest::newRow("Meldung ist eine Zahl") << "turniere.0.meldungen.0" << QJsonValue(5) << "turniere[0].meldungen[0] ist kein Eintrag, sondern „[5]“";
        QTest::newRow("Starter ist eine Zahl") << "starter.0" << QJsonValue(5) << "starter[0] ist kein Eintrag";
        QTest::newRow("ID des Starters") << "starter.0.id" << QJsonValue("eins") << "starter[0].id";
        QTest::newRow("Wertungsrichter ist null") << "wertungsrichter.0" << QJsonValue() << "wertungsrichter[0] ist kein Eintrag";
        QTest::newRow("Runde ist Text") << "turniere.0.runden.0" << QJsonValue("x") << "turniere[0].runden[0] ist kein Eintrag";
        QTest::newRow("Startnummer der Runde") << "turniere.0.runden.0.startnummern.0" << QJsonValue("7") << "turniere[0].runden[0].startnummern[0]";
        QTest::newRow("Wertung") << "turniere.0.runden.0.wertungen.0.1.0" << QJsonValue("1") << "turniere[0].runden[0].wertungen[0][1][0]";
    }
    void verfaelschteWerteWerdenGemeldet()
    {
        QFETCH(QString, stelle);
        QFETCH(QJsonValue, wert);
        QFETCH(QString, genannt);
        const auto setze = [&](const auto &selbst, const QJsonValue &v, QStringList weg) -> QJsonValue {
            if (weg.isEmpty())
                return wert;
            const QString schritt = weg.takeFirst();
            if (v.isArray()) {
                QJsonArray l = v.toArray();
                const int i = schritt.toInt();
                if (i >= l.size())
                    return QJsonValue(QJsonValue::Undefined);
                l[i] = selbst(selbst, l[i], weg);
                return l;
            }
            QJsonObject o = v.toObject();
            o[schritt] = selbst(selbst, o[schritt], weg);
            return o;
        };
        Veranstaltung v = beispiel();
        if (v.turniere[0].runden[0].wertungen.empty() || v.turniere[0].runden[0].wertungen[0].size() < 2)
            v.turniere[0].runden[0].wertungen = {{{1}, {0}}};
        const QJsonObject o = nachJson(v);
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(o, w, &fehler), qPrintable(fehler));
        const QJsonObject falsch = setze(setze, o, stelle.split(QLatin1Char('.'))).toObject();
        QVERIFY(falsch != o);
        QVERIFY(!ausJson(falsch, w, &fehler));
        QVERIFY2(fehler.contains(genannt) && fehler.endsWith(QStringLiteral("Die Datei ist beschädigt.")), qPrintable(fehler));
    }
    // V-5: 24 Meldungen ohne Starterliste öffneten sich ohne ein einziges Paar. Einzelne Lücken und fehlende Felder
    // hindern das Öffnen nicht, und im Netz geht ein Turnier ohne seine Starter auf den Weg.
    void fehlendeStarterlisteWirdGemeldet()
    {
        QTemporaryDir dir;
        const QString pfad = dir.filePath("ball.json");
        const auto liest = [&](const QJsonObject &o) {
            QFile f(pfad);
            if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(o).toJson()) < 0)
                return QStringLiteral("nicht geschrieben");
            f.close();
            Veranstaltung v;
            Veranstaltungskopf k;
            QString fehler, imKopf;
            const bool ganz = lade(pfad, v, &fehler), kopf = ladeKopf(pfad, k, &imKopf);
            if (ganz != kopf || fehler != imKopf)
                return QStringLiteral("Liste und Öffnen verschieden: %1 / %2").arg(fehler, imKopf);
            return ganz ? QString() : fehler;
        };
        Veranstaltung v = beispiel();
        QVERIFY(!v.turniere[0].meldungen.empty() && !v.starter.empty());
        const QJsonObject ganz = nachJson(v);
        QCOMPARE(liest(ganz), QString());
        for (const QJsonValue &leer : {QJsonValue(QJsonValue::Undefined), QJsonValue(), QJsonValue(QJsonArray{})}) {
            QJsonObject o = ganz;
            o["starter"] = leer;
            QVERIFY2(liest(o).contains(QStringLiteral("aber keinen der gemeldeten Starter")), qPrintable(liest(o)));
            Veranstaltung w;
            QVERIFY(ausJson(o, w));
        }
        // Eine Meldung zeigt ins Leere, eine Zahl fehlt oder ist null: bleibt lesbar.
        QJsonObject o = ganz;
        QJsonArray turniere = o["turniere"].toArray();
        QJsonObject t = turniere[0].toObject();
        QJsonArray meldungen = t["meldungen"].toArray();
        QJsonObject m = meldungen[0].toObject();
        m.remove("gesetztFuerRunde");
        m["startnummer"] = QJsonValue();
        meldungen[0] = m;
        meldungen.append(QJsonObject{{"starter", 9999}});
        t["meldungen"] = meldungen;
        turniere[0] = t;
        o["turniere"] = turniere;
        QCOMPARE(liest(o), QString());
    }
    void unbekannteFormatversionWirdAbgelehnt()
    {
        QFETCH(int, format);
        QJsonObject json = nachJson(beispiel());
        json["format"] = format;
        Veranstaltung w;
        w.titel = "unberuehrt";
        QString fehler;
        QVERIFY(!ausJson(json, w, &fehler));
        QVERIFY(!fehler.isEmpty());
        QVERIFY2(fehler.contains(QString::number(format)), qPrintable(fehler));
        QCOMPARE(QString::fromStdString(w.titel), QString("unberuehrt"));
    }

    void formatFehltWirdAbgelehnt()
    {
        QJsonObject json = nachJson(beispiel());
        json.remove("format");
        Veranstaltung w;
        QString fehler;
        QVERIFY(!ausJson(json, w, &fehler));
        QVERIFY(!fehler.isEmpty());
    }

    void ausJsonOhneFehlerzeiger()
    {
        QJsonObject json;
        json["format"] = 99;
        Veranstaltung w;
        QVERIFY(!ausJson(json, w));
    }

    void ladeNichtExistierendeDatei()
    {
        QTemporaryDir dir;
        Veranstaltung w;
        QString fehler;
        QVERIFY(!lade(dir.filePath("gibtsnicht.json"), w, &fehler));
        QVERIFY(!fehler.isEmpty());
    }

    void ladeKaputtesJson()
    {
        QTemporaryDir dir;
        const QString pfad = dir.filePath("kaputt.json");
        schreibe(pfad, "{ \"format\": 1, \"titel\": ");
        Veranstaltung w;
        QString fehler;
        QVERIFY(!lade(pfad, w, &fehler));
        QVERIFY(!fehler.isEmpty());
    }

    void ladeLeereDatei()
    {
        QTemporaryDir dir;
        const QString pfad = dir.filePath("leer.json");
        schreibe(pfad, "");
        Veranstaltung w;
        QVERIFY(!lade(pfad, w));
    }

    void ladeJsonKeinObjekt()
    {
        QTemporaryDir dir;
        const QString pfad = dir.filePath("array.json");
        schreibe(pfad, "[1, 2, 3]");
        Veranstaltung w;
        QVERIFY(!lade(pfad, w));
    }

    void ladeDateiMitUnbekannterFormatversion()
    {
        QTemporaryDir dir;
        const QString pfad = dir.filePath("neu.json");
        schreibe(pfad, "{\"format\": 99}");
        Veranstaltung w;
        QString fehler;
        QVERIFY(!lade(pfad, w, &fehler));
        QVERIFY(!fehler.isEmpty());
    }

    // Vergabe je Turniertag und dreistellige Nummern für WDSF (additiv 2026-12-25).
    void startnummernvergabe()
    {
        Veranstaltung v = beispiel();
        QVERIFY(!nachJson(v).contains("startnummernWdsfZuerst"));
        QVERIFY(!nachJson(v).contains("startnummernUebrigeAb"));
        v.startnummernModus = StartnummernModus::JeTag;
        v.startnummernWdsfZuerst = true;
        v.startnummernUebrigeAb = 500;
        QVERIFY(!nachJson(v).contains("startnummernDreistellig"));
        v.startnummernDreistellig = true;
        Veranstaltung w;
        QVERIFY(ausJson(nachJson(v), w));
        QCOMPARE(w.startnummernModus, StartnummernModus::JeTag);
        QVERIFY(w.startnummernWdsfZuerst);
        QCOMPARE(w.startnummernUebrigeAb, 500);
        QVERIFY(w.startnummernDreistellig);
    }

    void unbekannteEnumWerteFallenAufStandardZurueck()
    {
        QJsonObject json = nachJson(beispiel());
        json["startnummernModus"] = "quatsch";
        QJsonArray starter = json["starter"].toArray();
        QJsonObject st = starter[2].toObject();
        st["art"] = "quatsch";
        starter[2] = st;
        json["starter"] = starter;
        QJsonArray turniere = json["turniere"].toArray();
        QJsonObject t = turniere[0].toObject();
        QJsonArray meldungen = t["meldungen"].toArray();
        QJsonObject m = meldungen[1].toObject();
        m["status"] = "quatsch";
        m["anwesenheit"] = "quatsch";
        meldungen[1] = m;
        t["meldungen"] = meldungen;
        QJsonArray runden = t["runden"].toArray();
        QJsonObject r = runden[0].toObject();
        // runde.art ist ab Format 3 streng (rundenartStrengErstAbFormat3).
        r["eingabe"] = "quatsch";
        runden[0] = r;
        t["runden"] = runden;
        turniere[0] = t;
        json["turniere"] = turniere;

        Veranstaltung w;
        QVERIFY(ausJson(json, w));
        QCOMPARE(w.startnummernModus, StartnummernModus::Einheitlich);
        QCOMPARE(w.starter[2].art, StarterArt::Paar);
        QCOMPARE(w.turniere[0].meldungen[1].status, Meldestatus::Regulaer);
        QCOMPARE(w.turniere[0].meldungen[1].anwesenheit, Anwesenheit::Offen);
        QCOMPARE(w.turniere[0].runden[0].eingabe, Eingabeweg::Papier);
    }

    void version1WirdUeberfuehrt()
    {
        QJsonParseError pe;
        const auto doc = QJsonDocument::fromJson(QByteArray(kVersion1), &pe);
        QVERIFY2(doc.isObject(), qPrintable(pe.errorString()));
        Veranstaltung v;
        QString fehler;
        QVERIFY2(ausJson(doc.object(), v, &fehler), qPrintable(fehler));
        QCOMPARE(v.titel, std::string("Alte Datei"));

        // Funktionär mit ID, Rolle → Funktion.
        QCOMPARE(v.funktionaere.size(), size_t(1));
        QCOMPARE(v.funktionaere[0].id, 1);
        QCOMPARE(v.funktionaere[0].funktion, std::string("Turnierleiter"));

        // Wertungsrichter: Größmann einmal im Pool, der namenlose nicht zusammengeführt.
        QCOMPARE(v.wertungsrichter.size(), size_t(5));
        const Turnier &a = v.turniere[0];
        const Turnier &b = v.turniere[1];
        QCOMPARE(a.wertungsrichterIds.size(), size_t(3)); // Länge und Reihenfolge wie in v1
        QCOMPARE(b.wertungsrichterIds.size(), size_t(3));
        QCOMPARE(a.wertungsrichterIds[0], b.wertungsrichterIds[1]);
        QCOMPARE(findeWertungsrichter(v, b.wertungsrichterIds[0])->name, std::string("Zoë Neu"));
        QVERIFY(findeWertungsrichter(v, b.wertungsrichterIds[2])->name.empty());
        // Kennungen waren nicht eindeutig (A in beiden Turnieren) → neu vergeben.
        std::set<std::string> kennungen;
        for (const auto &w : v.wertungsrichter)
            QVERIFY(kennungen.insert(w.kennung).second);

        // Starter: Paar Schäfer/Weiß in zwei Turnieren = ein Eintrag.
        QCOMPARE(a.meldungen.size(), size_t(2)); // so viele wie v1-Starter
        QCOMPARE(b.meldungen.size(), size_t(4));
        QCOMPARE(a.meldungen[0].starterId, b.meldungen[0].starterId);
        QCOMPARE(v.starter.size(), size_t(5)); // Schäfer, Maier, namenlos, Zwilling ×2
        QVERIFY(b.meldungen[2].starterId != b.meldungen[3].starterId); // Doppel im selben Turnier
        const Starter *paar = findeStarter(v, a.meldungen[0].starterId);
        QVERIFY(paar);
        QCOMPARE(paar->verein.nation, std::string("GER"));
        QCOMPARE(paar->art, StarterArt::Paar);
        QCOMPARE(findeStarter(v, b.meldungen[2].starterId)->art, StarterArt::Einzel);

        // Status → Anwesenheit.
        QCOMPARE(a.meldungen[0].anwesenheit, Anwesenheit::Anwesend);
        QCOMPARE(a.meldungen[1].anwesenheit, Anwesenheit::FehltEntschuldigt);
        QCOMPARE(b.meldungen[0].anwesenheit, Anwesenheit::FehltUnentschuldigt);
        QCOMPARE(b.meldungen[1].anwesenheit, Anwesenheit::Offen);
        QCOMPARE(b.meldungen[1].startnummer, 21);

        // Nummern widerspruchsfrei → einheitlich, globale Nummer gesetzt.
        QCOMPARE(v.startnummernModus, StartnummernModus::Einheitlich);
        QCOMPARE(paar->globaleNummer, 11);

        // Wertungen unverändert, auch nach normalisiere.
        Veranstaltung n = v;
        normalisiere(n);
        QCOMPARE(n.turniere[0].runden[0].wertungen, v.turniere[0].runden[0].wertungen);
        QCOMPARE(n.turniere[1].runden[0].wertungen, v.turniere[1].runden[0].wertungen);
        QCOMPARE(v.turniere[0].runden[0].wertungen[1][1], (std::vector<int>{2, 2, 1}));

        // Gespeichert wird als Version 2, verlustfrei wieder lesbar.
        Veranstaltung w;
        QVERIFY(ausJson(nachJson(v), w));
        QCOMPARE(QJsonDocument(nachJson(w)), QJsonDocument(nachJson(v)));
    }

    void version1WiderspruechlicheNummernJeTurnier()
    {
        QJsonObject o = QJsonDocument::fromJson(QByteArray(kVersion1)).object();
        // Paar Schäfer/Weiß bekommt im zweiten Turnier eine andere Nummer.
        QJsonArray turniere = o["turniere"].toArray();
        QJsonObject t = turniere[1].toObject();
        QJsonArray starter = t["starter"].toArray();
        QJsonObject s = starter[0].toObject();
        s["startnummer"] = 99;
        starter[0] = s;
        t["starter"] = starter;
        turniere[1] = t;
        o["turniere"] = turniere;
        Veranstaltung v;
        QVERIFY(ausJson(o, v));
        QCOMPARE(v.startnummernModus, StartnummernModus::JeTurnier);
        QCOMPARE(v.turniere[1].meldungen[0].startnummer, 99);
        QCOMPARE(v.turniere[0].meldungen[0].startnummer, 11);
    }

    void regelwerkLaedt()
    {
        const QByteArray daten = dateiInhalt(QStringLiteral(TZ_REGELWERK_PFAD));
        QVERIFY2(!daten.isEmpty(), "Regelwerkdatei nicht lesbar: " TZ_REGELWERK_PFAD);
        Regelwerk r;
        QString fehler;
        QVERIFY2(ladeRegelwerk(daten, r, &fehler), qPrintable(fehler));
        QVERIFY(!r.bezeichnung.empty());
        QVERIFY(!r.stand.empty());

        const Wettbewerbsart *einzel = r.wettbewerbsart("Einzel");
        QVERIFY(einzel);
        QVERIFY(!einzel->startgruppen.empty());
        QVERIFY(!einzel->startklassen.empty());
        QVERIFY(!einzel->turnierformen.empty());
        const Turnierart *standard = einzel->turnierart("Standard");
        QVERIFY(standard);
        QCOMPARE(standard->taenze.size(), size_t(5));
        QCOMPARE(QString::fromStdString(standard->taenze.front()), QString("Langsamer Walzer"));
        QVERIFY(einzel->turnierart("Latein"));
        QVERIFY(!einzel->turnierart("Gibtsnicht"));
        QVERIFY(!r.wettbewerbsart("Gibtsnicht"));
    }

    // ADR 2026-12-19: Regeldaten je Fassung nebeneinander; Fassung an der Veranstaltung.
    void regelwerkFassungen()
    {
        Regelwerk r26, r27;
        QVERIFY(ladeRegelwerk(dateiInhalt(QStringLiteral(TZ_REGELWERK_2026_PFAD)), r26));
        QVERIFY(ladeRegelwerk(dateiInhalt(QStringLiteral(TZ_REGELWERK_PFAD)), r27));
        QCOMPARE(r26.fassung, std::string("2026"));
        QCOMPARE(r27.fassung, std::string("2027"));
        Aufstiegstabelle a;
        QVERIFY(ladeAufstiegstabelle(dateiInhalt(QStringLiteral(TZ_AUFSTIEG_PFAD)), a));
        QCOMPARE(a.fassung, std::string("2026"));

        QTemporaryDir dir;
        // Rundgang: gespeicherte Fassung bleibt, auch gegen das Datum.
        Veranstaltung v;
        v.titel = "Fassungstest";
        v.datumVon = "2027-02-01";
        v.regelwerk.tso = "2026";
        const QString pfad = dir.filePath("fassung.json");
        QVERIFY(speichere(v, pfad));
        Veranstaltung g;
        QVERIFY(lade(pfad, g));
        QCOMPARE(g.regelwerk.tso, std::string("2026"));
        QCOMPARE(g.regelwerk.wdsf, std::string("2027"));
        // Alte Datei ohne Feld: Fassung aus dem Datum.
        for (const auto &[datum, soll] : {std::pair{"2026-12-19", "2026"}, std::pair{"2027-01-09", "2027"},
                                         std::pair{"", "2027"}}) {
            QJsonObject o = nachJson(v);
            o.remove("regelwerk");
            o["datumVon"] = QString::fromLatin1(datum);
            Veranstaltung alt;
            QVERIFY(ausJson(o, alt));
            QCOMPARE(alt.regelwerk.tso, std::string(soll));
        }
    }

    // Ergänzte Felder: Soll-WR-Zahl, Tänze je Klasse, Klassen je Gruppe.
    void regelwerkErgaenzungen()
    {
        Regelwerk r;
        QVERIFY(ladeRegelwerk(dateiInhalt(QStringLiteral(TZ_REGELWERK_PFAD)), r));
        const Wettbewerbsart *e = r.wettbewerbsart("Einzel");
        QVERIFY(e);
        QCOMPARE(e->sollWertungsrichter("OT"), 5);
        QCOMPARE(e->turnierform("OT")->wertungsrichterMin, 3);
        // D 8.1 / 8.1.8: Zahlen ohne Genehmigung, Genehmigung möglich (beide Fassungen gleich).
        QCOMPARE(e->turnierform("OT")->wertungsrichterZulaessig, (std::vector<int>{5}));
        QVERIFY(e->turnierform("OT")->wertungsrichterGenehmigungMoeglich);
        QCOMPARE(e->turnierform("EL")->wertungsrichterZulaessig, (std::vector<int>{5, 3}));
        QCOMPARE(e->turnierform("LM")->wertungsrichterZulaessig, (std::vector<int>{7, 5}));
        QVERIFY(!e->turnierform("DM")->wertungsrichterGenehmigungMoeglich);
        {
            Regelwerk r26;
            QVERIFY(ladeRegelwerk(dateiInhalt(QStringLiteral(TZ_REGELWERK_2026_PFAD)), r26));
            QCOMPARE(r26.wettbewerbsart("Einzel")->turnierform("OT")->wertungsrichterZulaessig, (std::vector<int>{5}));
        }
        QCOMPARE(e->sollWertungsrichter("DM"), 9);
        QCOMPARE(e->sollWertungsrichter("XX"), 0);
        QCOMPARE(e->taenzeFuer("Standard", "D").size(), size_t(4));
        const auto d = e->taenzeFuer("Standard", "D");
        QVERIFY(std::ranges::find(d, std::string("Wiener Walzer")) == d.end());
        QCOMPARE(e->taenzeFuer("Latein", "C").size(), size_t(5));
        QCOMPARE(e->taenzeFuer("Latein", "D").back(), std::string("Jive"));
        QVERIFY(e->klasseZulaessig("Hauptgruppe", "C"));
        QVERIFY(!e->klasseZulaessig("Kinder I", "A"));
        QVERIFY(e->klasseZulaessig("Unbekannte Gruppe", "A")); // nicht erfasst: keine Warnung
    }

    void aufstiegstabelleLaedt()
    {
        Aufstiegstabelle t;
        QString fehler;
        QVERIFY2(ladeAufstiegstabelle(dateiInhalt(QStringLiteral(TZ_AUFSTIEG_PFAD)), t, &fehler), qPrintable(fehler));
        QCOMPARE(t.klassenfolge.front(), std::string("E"));
        QCOMPARE(t.gueltigBis, std::string("2026-12-31")); // ab 2027 rechnet die ESV
        QCOMPARE(t.turnierrang("OT"), 1);
        QCOMPARE(t.turnierrang("EL"), 2);
        QCOMPARE(t.turnierrang("RM"), 0);
        const Aufstiegsregel *regel = t.regel(aufstiegsStartgruppe("Hgr."), aufstiegsTurnierart("Std"), "D");
        QVERIFY(regel);
        QCOMPARE(regel->inKlasse, std::string("C"));
        QCOMPARE(regel->punkte, 100);
        QVERIFY(!ladeAufstiegstabelle("{}", t, &fehler));
        QVERIFY(!fehler.isEmpty());
    }

    // Felder des geführten Ablaufs: Rundreise, und Dateien ohne sie laden mit Vorgaben.
    void ablaufRundreise()
    {
        Veranstaltung v = beispiel();
        v.aufstiegBerechnen = true;
        v.urkunden.aufVordruck = true;
        v.urkunden.obenMm = 77.5;
        v.urkunden.bildPfad = "/tmp/logo.png";
        v.checkin.nachmeldung = Nachmeldemodus::NurEintragen;
        v.checkin.entschuldigteEinchecken = true;
        v.checkin.codeSchluessel = "geheim";
        Turnier &t = v.turniere.at(0);
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Qualifikation;
        t.ablauf.runde = 0;
        t.ablauf.beginn = "2026-12-19T10:00:00";
        t.ablauf.zuschauer = 120;
        t.ablauf.vorkommnisse = "Musikausfall im Tango";
        t.ablauf.turnierrang = "I";
        t.ablauf.unterschrieben = true;
        t.ablauf.papierhaft = true; // additiv 2026-12-20: papierhafte Durchführung (D 7.2)
        t.ablauf.abweichungGenehmigt = true;                    // D 8.1.8
        t.ablauf.genehmigungDurch = "LTV-Sportwart, 10.12.2026"; // additiv (F1)
        t.ablauf.genehmigteZahl = 3;                            // additiv 2026-12-29
        t.ablauf.platzGeteilt = {3, 7};
        t.ablauf.bestaetigtePunkte = {"Punkt A"};
        t.ablauf.vermerke.push_back({"2026-12-19T11:00:00", "Schnitt", "Begründung"});
        t.ablauf.gerichtswechsel = {{3, 6, 1, {1, 2, 3}, {1, 2, 6}, {{1, {{1, 2}, {3}}, {{3}, {1, 2}}}}, "Bernd Ahlers"}, {2, 0, 1, {1, 2, 6}, {1, 6}, {}}};
        t.ablauf.gerichtswechsel.back().gestrichen = {0, {1, 2, 6}, {1, 2}, {{1, 2}}, {"LW"}, {2}, {5, -1}, {1}, true, false};
        t.ablauf.ajsAusgefallen = {2};
        t.meisterschaftsplaetze = 3;
        t.stichrunden.push_back({0, {1, 2}, 1, {{{1, 2}, {2, 1}}}});
        {
            Stichrunde st; // additiv 2026-12-19: Stichrunde um Platz 1
            st.zweck = Stichrundenzweck::PlatzEins;
            st.startnummern = {3, 4};
            st.platzVon = 1;
            st.platzBis = 2;
            st.taenze = {"LW"};
            st.wertungsrichterIds = {1};
            st.erfassteZettel = {1};
            st.angesetzt = "2026-12-19T12:00:00";
            st.angesetztDurch = "Veranstalter";
            st.wertungen = {{{1}, {2}}};
            t.stichrunden.push_back(st);
        }
        QVERIFY(!t.runden.empty());
        Runde &r = t.runden.front();
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.kreuzsummen.assign(r.startnummern.size(), 3);
        r.erfassteZettel = {1};
        r.ausfaelle.push_back({r.startnummern.front(), 2, Ausfallart::Disqualifikation, false, "Grund"});
        r.lifts.push_back({r.startnummern.front(), "Tango", 1});
        r.schnitt = 6;
        r.schnittBegruendung = "weil";
        r.beendet = "2026-12-19T10:40:00";
        const QJsonObject json = nachJson(v);
        Veranstaltung w;
        QVERIFY(ausJson(json, w));
        QCOMPARE(QJsonDocument(nachJson(w)), QJsonDocument(json));
        const Turnier &u = w.turniere.at(0);
        QVERIFY(w.aufstiegBerechnen && w.urkunden.aufVordruck && w.urkunden.obenMm == 77.5);
        QVERIFY(w.checkin.nachmeldung == Nachmeldemodus::NurEintragen && w.checkin.entschuldigteEinchecken && w.checkin.codeSchluessel == "geheim");
        QCOMPARE(u.ablauf.zustand, Ablaufzustand::Laeuft);
        QCOMPARE(u.ablauf.schritt, Ablaufschritt::Qualifikation);
        QCOMPARE(u.ablauf.vermerke.size(), size_t(1));
        QVERIFY(u.ablauf.gerichtswechsel == t.ablauf.gerichtswechsel);
        QVERIFY(u.ablauf.abweichungGenehmigt);
        QCOMPARE(u.ablauf.genehmigungDurch, std::string("LTV-Sportwart, 10.12.2026"));
        QCOMPARE(u.ablauf.genehmigteZahl, 3);
        QCOMPARE(u.ablauf.platzGeteilt, (std::vector<int>{3, 7}));
        QVERIFY(u.ablauf.papierhaft);
        QVERIFY(u.ablauf.unterschrieben);
        QCOMPARE(u.stichrunden.size(), size_t(2));
        QCOMPARE(u.stichrunden[0].zweck, Stichrundenzweck::Meisterschaft);
        QCOMPARE(u.stichrunden[1].zweck, Stichrundenzweck::PlatzEins);
        QCOMPARE(u.stichrunden[1].platzBis, 2);
        QCOMPARE(u.stichrunden[1].angesetztDurch, std::string("Veranstalter"));
        QCOMPARE(u.stichrunden[1].erfassteZettel, (std::vector<int>{1}));
        QVERIFY(u.stichrunden[1].ausfaelle.empty());
        QCOMPARE(u.runden.front().ausfaelle.front().art, Ausfallart::Disqualifikation);
        QCOMPARE(u.runden.front().lifts.front().tanz, std::string("Tango"));
        QCOMPARE(u.runden.front().eingabeart, Eingabeart::Kreuzsumme);
        QCOMPARE(u.runden.front().schnittBegruendung, std::string("weil"));

        // Datei ohne die neuen Felder (wie vor dem Ablauf gespeichert): Vorgaben.
        QJsonObject alt = nachJson(beispiel());
        alt.remove("aufstiegBerechnen");
        alt.remove("urkunden");
        QJsonArray turniere = alt["turniere"].toArray();
        for (qsizetype i = 0; i < turniere.size(); ++i) {
            QJsonObject o = turniere[i].toObject();
            for (const char *k : {"ablauf", "stichrunden", "meisterschaftsplaetze"})
                o.remove(QLatin1String(k));
            turniere[i] = o;
        }
        alt["turniere"] = turniere;
        Veranstaltung x;
        QVERIFY(ausJson(alt, x));
        QVERIFY(!x.aufstiegBerechnen);
        QCOMPARE(x.urkunden.obenMm, 90.0);
        QCOMPARE(x.turniere.at(0).ablauf.zustand, Ablaufzustand::Unbestimmt);
        QCOMPARE(x.turniere.at(0).ablauf.runde, -1);
        QVERIFY(x.turniere.at(0).runden.front().ausfaelle.empty());
        QCOMPARE(x.turniere.at(0).runden.front().eingabeart, Eingabeart::Einzelkreuze);
    }

    // TSO 2027: Schrittvermerke (F I 10.2) und Sonderstart (F I 6.6) – Rundreise
    // und alte Dateien ohne die Felder.
    void tso2027FelderRundreise()
    {
        Veranstaltung v = beispiel();
        Turnier &t = v.turniere.at(0);
        QVERIFY(!t.runden.empty() && t.meldungen.size() >= 2);
        t.meldungen[0].sonderstart = Sonderstart::MittanzenderSieger;
        t.meldungen[1].sonderstart = Sonderstart::Aufsteiger;
        Runde &r = t.runden.front();
        r.schrittvermerke.push_back({r.startnummern.front(), false});
        r.schrittvermerke.push_back({r.startnummern.back(), true});
        const QJsonObject json = nachJson(v);
        Veranstaltung w;
        QVERIFY(ausJson(json, w));
        QCOMPARE(QJsonDocument(nachJson(w)), QJsonDocument(json));
        const Turnier &u = w.turniere.at(0);
        QCOMPARE(u.meldungen[0].sonderstart, Sonderstart::MittanzenderSieger);
        QCOMPARE(u.meldungen[1].sonderstart, Sonderstart::Aufsteiger);
        QCOMPARE(u.runden.front().schrittvermerke.size(), size_t(2));
        QVERIFY(!u.runden.front().schrittvermerke[0].disqualifikation);
        QVERIFY(u.runden.front().schrittvermerke[1].disqualifikation);

        // Trickbegrenzung (G I 8.3.1): Probe am Turnier, sonst an der Runde; alte Dateien ohne die Felder
        QVERIFY(!json["turniere"].toArray().at(0).toObject().contains("trickProbe"));
        Veranstaltung tv = beispiel();
        Turnier &tt = tv.turniere.at(0);
        tt.trickProbe = {tt.meldungen[1].starterId};
        tt.runden.front().trickvermerke = {{tt.runden.front().startnummern.front(), false}, {tt.runden.front().startnummern.back(), true}};
        Veranstaltung tw;
        QVERIFY(ausJson(nachJson(tv), tw));
        QCOMPARE(QJsonDocument(nachJson(tw)), QJsonDocument(nachJson(tv)));
        QCOMPARE(tw.turniere.at(0).trickProbe, tt.trickProbe);
        QCOMPARE(tw.turniere.at(0).runden.front().trickvermerke.size(), size_t(2));
        QVERIFY(!tw.turniere.at(0).runden.front().trickvermerke[0].disqualifikation);
        QVERIFY(tw.turniere.at(0).runden.front().trickvermerke[1].disqualifikation);

        Veranstaltung x;
        QVERIFY(ausJson(nachJson(beispiel()), x));
        QCOMPARE(x.turniere.at(0).meldungen[0].sonderstart, Sonderstart::Keine);
        QVERIFY(x.turniere.at(0).runden.front().schrittvermerke.empty());
    }

    void regelwerkLeeresObjektWirdAbgelehnt()
    {
        Regelwerk r;
        QString fehler;
        QVERIFY(!ladeRegelwerk("{}", r, &fehler));
        QVERIFY(!fehler.isEmpty());
    }

    void regelwerkOhneWettbewerbsartenWirdAbgelehnt()
    {
        Regelwerk r;
        QVERIFY(!ladeRegelwerk("{\"bezeichnung\": \"x\", \"wettbewerbsarten\": []}", r));
    }

    // --- Regelwerk als Daten (ADR 2026-12-19) ---------------------------------
    static QJsonObject regelwerk2027()
    {
        return QJsonDocument::fromJson(dateiInhalt(QStringLiteral(TZ_REGELWERK_PFAD))).object();
    }
    // Dieselbe Fassung in Schema 1 (dort sind unbekannte Felder nur Warnungen).
    static QJsonObject ohneFormation2027()
    {
        QJsonObject o = abgeleitet();
        o["schema"] = 1;
        for (const char *k : {"ablaeufe", "bausteine", "beispiele", "wertungen"})
            o.remove(QLatin1String(k));
        QJsonObject einzel = o["wettbewerbsarten"].toArray().at(0).toObject();
        for (const char *k : {"ablauf", "startbar"})
            einzel.remove(QLatin1String(k));
        o["wettbewerbsarten"] = QJsonArray{einzel};
        return o;
    }
    static QJsonObject abgeleitet()
    {
        QJsonObject o = regelwerk2027();
        o["fassung"] = "2027-test";
        o["anzeigename"] = "Testfassung";
        o["basiertAuf"] = "2027";
        o.remove("revision"); // eigene Fassung, eigene Zählung (dtv-tso-2027 ist seit Paket 1 Revision 2)
        QJsonObject regeln = o["regeln"].toObject();
        QJsonObject runden = regeln["runden"].toObject();
        QJsonArray tab = runden["tabelle"].toArray();
        for (int i = 0; i < tab.size(); ++i) {
            QJsonObject z = tab[i].toObject();
            if (z["von"].toInt() == 7) {
                z["ersteRunde"] = 4; // abweichende Kreuzvorgabe für 7–12 Paare
                tab[i] = z;
            }
        }
        runden["tabelle"] = tab;
        regeln["runden"] = runden;
        o["regeln"] = regeln;
        return o;
    }
    static QByteArray bytes(const QJsonObject &o) { return QJsonDocument(o).toJson(); }

    void regelwerkAbgeleiteteFassungWirkt()
    {
        Regelwerk r;
        QString f;
        QVERIFY2(ladeRegelwerk(bytes(abgeleitet()), r, &f), qPrintable(f));
        r.herkunft = Regelherkunft::Eigen;
        QCOMPARE(kreuzvorgabeErsteRunde(10, r), 4);
        QCOMPARE(kreuzvorgabeErsteRunde(10, tso("2027")), 6);
        QCOMPARE(regelwerkVermerk(r), std::string("nach angepasstem Regelwerk Testfassung (Basis TSO 2027)"));
        QCOMPARE(regelwerkVermerk(tso("2027")), std::string("nach TSO 2027"));
    }

    void regelwerkFehlerJeArtAbgelehnt()
    {
        auto pruefe = [](QJsonObject o, const char *erwartet) {
            Regelwerk r;
            QString f;
            const bool ok = ladeRegelwerk(QJsonDocument(o).toJson(), r, &f);
            return !ok && f.contains(QString::fromUtf8(erwartet));
        };
        QJsonObject o = abgeleitet();
        o.remove("verband");
        QVERIFY(pruefe(o, "Feld verband: fehlt"));
        o = abgeleitet();
        o["schema"] = "1";
        QVERIFY(pruefe(o, "Feld schema: ganze Zahl erwartet"));
        o = abgeleitet();
        o["schema"] = 3; // Schema 2 liest der Lader seit Regel-Engine Schritt 4
        QVERIFY(pruefe(o, "Version 3 wird nicht unterstützt"));
        o = abgeleitet();
        o["verband"] = "XYZ";
        QVERIFY(pruefe(o, "Feld verband: unbekannter Wert „XYZ“"));
        auto mitTabelle = [](QJsonArray tab) {
            QJsonObject fassung = abgeleitet();
            QJsonObject regeln = fassung["regeln"].toObject(), runden = regeln["runden"].toObject();
            runden["tabelle"] = tab;
            regeln["runden"] = runden;
            fassung["regeln"] = regeln;
            return fassung;
        };
        auto zeile = [](int von, int bis, int a, int b) {
            return QJsonObject{{"von", von}, {"bis", bis}, {"ersteRunde", a}, {"zweiteRunde", b}};
        };
        QVERIFY(pruefe(mitTabelle({zeile(7, 12, 6, 0), zeile(14, 24, 12, 6)}), "Lücke zwischen 12 und 14 Paaren"));
        QVERIFY(pruefe(mitTabelle({zeile(7, 12, 6, 0), zeile(12, 24, 12, 6)}), "Überlappung"));
        QVERIFY(pruefe(mitTabelle({zeile(8, 12, 6, 0)}), "Lücke: die Tabelle muss bei 7 Paaren"));
        QVERIFY(pruefe(mitTabelle({QJsonObject{{"von", 7}, {"bis", "12"}, {"ersteRunde", 6}, {"zweiteRunde", 0}}}),
                       "Feld regeln.runden.tabelle[0].bis: ganze Zahl erwartet"));
        o = abgeleitet();
        {
            QJsonObject regeln = o["regeln"].toObject(), v = regeln["verfahren"].toObject();
            v["endrunde"] = "orakel";
            regeln["verfahren"] = v;
            o["regeln"] = regeln;
        }
        QVERIFY(pruefe(o, "Feld regeln.verfahren.endrunde: unbekannte Verfahrenskennung „orakel“"));
        o = abgeleitet();
        {
            QJsonObject regeln = o["regeln"].toObject(), z = regeln["zustaendig"].toObject();
            z.remove("ersatzNachBeginn");
            regeln["zustaendig"] = z;
            o["regeln"] = regeln;
        }
        QVERIFY(pruefe(o, "Feld regeln.zustaendig.ersatzNachBeginn: fehlt"));
        // Syntaxfehler mit Zeile und Spalte.
        Regelwerk r;
        QString f;
        QVERIFY(!ladeRegelwerk("{\n  \"schema\": 1,\n  oops\n}", r, &f));
        QVERIFY2(f.contains("Zeile 3"), qPrintable(f));
        // Unbekanntes Zusatzfeld: nur Warnung.
        // (Schema 1; Schema 2 lehnt unbekannte Felder ab, siehe tst_regelwerkschema2.)
        o = QJsonDocument::fromJson(dateiInhalt(QStringLiteral(TZ_TESTDATEN "/regelwerke/schema1/dtv-tso-2026.json"))).object();
        o["zusatz"] = 1;
        QStringList w;
        QVERIFY(ladeRegelwerk(QJsonDocument(o).toJson(), r, &f, &w));
        QVERIFY(w.join(' ').contains("Feld zusatz: unbekannt"));
    }

    void regelwerkPruefsummeKanonisch()
    {
        Regelwerk a, b;
        QVERIFY(ladeRegelwerk(QJsonDocument(abgeleitet()).toJson(QJsonDocument::Indented), a));
        QVERIFY(ladeRegelwerk(QJsonDocument(abgeleitet()).toJson(QJsonDocument::Compact), b));
        QCOMPARE(a.pruefsumme, b.pruefsumme);
        QCOMPARE(a.pruefsumme.size(), std::size_t(64));
        QVERIFY(a.pruefsumme != tso("2027").pruefsumme);
    }

    // --- Schritt 0 Regel-Engine (2026-12-21): Revision, zweite Prüfsumme -----
    void regelwerkRevisionUndRechengrundlage()
    {
        Regelwerk a, b;
        QString f;
        QStringList w;
        QVERIFY2(ladeRegelwerk(bytes(abgeleitet()), a, &f, &w), qPrintable(f));
        QCOMPARE(a.revision, 1); // Vorgabe ohne Feld
        QCOMPARE(a.pruefsummeRechengrundlage.size(), std::size_t(64));
        QJsonObject o = abgeleitet();
        o["revision"] = 2;
        QVERIFY2(ladeRegelwerk(bytes(o), b, &f, &w), qPrintable(f));
        QVERIFY2(w.isEmpty(), qPrintable(w.join(u'\n')));
        QCOMPARE(b.revision, 2);
        QVERIFY(b.pruefsumme != a.pruefsumme);
        o["revision"] = 0;
        QVERIFY(!ladeRegelwerk(bytes(o), b, &f));
        QVERIFY2(f.contains("Feld revision"), qPrintable(f));
        // Nur Texte geändert: erste Summe anders, Rechengrundlage gleich (Entscheidung 5).
        o = abgeleitet();
        o["hinweis"] = "anderer Hinweis";
        QJsonObject regeln = o["regeln"].toObject();
        regeln["offen"] = QJsonArray{"neuer offener Punkt"};
        regeln["nichtUmgesetzt"] = QJsonArray{};
        QJsonObject runden = regeln["runden"].toObject();
        runden["kommentar"] = "Kommentar geändert";
        regeln["runden"] = runden;
        o["regeln"] = regeln;
        QVERIFY2(ladeRegelwerk(bytes(o), b, &f), qPrintable(f));
        QVERIFY(b.pruefsumme != a.pruefsumme);
        QCOMPARE(b.pruefsummeRechengrundlage, a.pruefsummeRechengrundlage);
        // Rechenwert geändert: beide Summen anders.
        QCOMPARE(tso("2027").pruefsummeRechengrundlage.size(), std::size_t(64));
        QVERIFY(a.pruefsummeRechengrundlage != tso("2027").pruefsummeRechengrundlage);
    }

    // Mitgelieferte Fassung eingebettet; später ändert sich die installierte Datei.
    void regelwerkMitgelieferterStandEingebettet()
    {
        QTemporaryDir dir;
        Veranstaltung v;
        v.datumVon = "2027-03-01";
        v.regelwerk.tso = "2027";
        Turnier t;
        t.turnierform = "OT";
        v.turniere.push_back(t);
        const QString pfad = dir.filePath("v.json");
        QVERIFY(speichere(v, pfad));
        const std::string summeAlt = tso("2027").pruefsumme;
        QJsonObject datei = QJsonDocument::fromJson(dateiInhalt(pfad)).object();
        QVERIFY(datei["regelwerk"].toObject()["tsoInhalt"].isObject());
        QVERIFY(datei["regelwerk"].toObject()["tsoMitgeliefert"].toBool());

        // Mitgelieferte Fassungen auch bei einem Fehlschlag mitten im Test wiederherstellen.
        auto wiederherstellen = qScopeGuard([] {
            entferneRegelwerke(Regelherkunft::Mitgeliefert);
            meldeMitgelieferteRegelwerkeAn(nullptr, QStringLiteral(TZ_REGELWERK_ORDNER));
        });
        auto installiere = [](const QJsonObject &o) {
            Regelwerk r;
            QString f;
            QVERIFY2(ladeRegelwerk(QJsonDocument(o).toJson(), r, &f), qPrintable(f));
            r.herkunft = Regelherkunft::Mitgeliefert;
            std::string e;
            QVERIFY2(registriereRegelwerk(std::move(r), &e), e.c_str());
        };
        // 1. Rechenwert der installierten Fassung geändert: gespeicherter Stand gilt, Rückfrage.
        QJsonObject neu = regelwerk2027();
        {
            QJsonObject regeln = neu["regeln"].toObject(), pausen = regeln["pausen"].toObject();
            pausen["minuten"] = pausen["minuten"].toInt() + 7;
            regeln["pausen"] = pausen;
            neu["regeln"] = regeln;
        }
        installiere(neu);
        QVERIFY(findeRegelwerk(Verband::DTV, "2027")->pruefsumme != summeAlt);
        Veranstaltung g;
        QVERIFY(lade(pfad, g));
        const auto abw = pruefeRegelstand(g);
        QCOMPARE(abw.size(), std::size_t(1));
        QCOMPARE(abw[0].art, Standabweichung::GespeicherterStand);
        QVERIFY(abw[0].gespeichert && abw[0].gespeichert->mitgeliefertStand);
        const Regelwerk &rw = regelnDesTurniers(g, g.turniere[0]);
        QCOMPARE(rw.pruefsumme, summeAlt);
        QCOMPARE(regelwerkVermerk(g, g.turniere[0]), std::string("nach TSO 2027")); // nicht „angepasst“
        QVERIFY(mitgelieferteFassung(g, g.turniere[0]));
        // Beim Speichern bleibt die Kennzeichnung erhalten.
        QVERIFY(speichere(g, pfad));
        QVERIFY(QJsonDocument::fromJson(dateiInhalt(pfad)).object()["regelwerk"].toObject()["tsoMitgeliefert"].toBool());

        // 2. Nur Hinweistext geändert: keine Rückfrage nötig.
        QJsonObject text = regelwerk2027();
        text["hinweis"] = text["hinweis"].toString() + " (Textpflege)";
        installiere(text);
        Veranstaltung h;
        QVERIFY(lade(pfad, h));
        const auto abw2 = pruefeRegelstand(h);
        QCOMPARE(abw2.size(), std::size_t(1));
        QCOMPARE(abw2[0].art, Standabweichung::NurTexte);

        // 3. Altdatei: nur Prüfsumme, kein Inhalt → Stand fehlt (Hinweis, installierte gilt).
        QJsonObject alt = datei;
        QJsonObject rj = alt["regelwerk"].toObject();
        rj.remove("tsoInhalt");
        rj.remove("tsoMitgeliefert");
        rj["tsoPruefsumme"] = QString(64, u'0');
        alt["regelwerk"] = rj;
        Veranstaltung x;
        QVERIFY(ausJson(alt, x));
        const auto abw3 = pruefeRegelstand(x);
        QCOMPARE(abw3.size(), std::size_t(1));
        QCOMPARE(abw3[0].art, Standabweichung::StandFehlt);
        // Speichern ohne die Rückfrage ersetzt den unbekannten Stand nicht still.
        const QJsonObject zurueck = nachJson(x)["regelwerk"].toObject();
        QCOMPARE(zurueck["tsoPruefsumme"].toString(), QString(64, u'0'));
        QVERIFY(!zurueck.contains("tsoInhalt"));
        // Nach der Entscheidung (Summe gelöscht) gilt und speichert die installierte.
        x.regelwerk.tsoPruefsumme.clear();
        QCOMPARE(nachJson(x)["regelwerk"].toObject()["tsoPruefsumme"].toString().toStdString(),
                 findeRegelwerk(Verband::DTV, "2027")->pruefsumme);

        // 4. Altdatei mit eingebetteter eigener Fassung ohne Kennzeichen bleibt „eigen“.
        Regelwerk eigen;
        QVERIFY(ladeRegelwerk(bytes(abgeleitet()), eigen));
        eigen.herkunft = Regelherkunft::Eingebettet;
        QVERIFY(eigen.eigen());
        eigen.mitgeliefertStand = true;
        QVERIFY(!eigen.eigen());

        // Mitgelieferte Fassungen wiederherstellen.
        entferneRegelwerke(Regelherkunft::Mitgeliefert);
        QStringList m;
        meldeMitgelieferteRegelwerkeAn(&m, QStringLiteral(TZ_REGELWERK_ORDNER));
        QVERIFY2(m.isEmpty(), qPrintable(m.join(u'\n')));
        QCOMPARE(tso("2027").pruefsumme, summeAlt);
    }

    // Review Schritt 0, Funde 1/2: Abgelehnte Einbettung (z. B. neueres Schema)
    // bleibt samt Kennzeichen und Prüfsumme über Laden/Speichern erhalten –
    // mit und ohne installierte Fassung gleicher Kennung.
    void regelwerkAbgelehnteEinbettungBleibt()
    {
        auto pruefe = [](const QString &kennung) {
            QJsonObject inhalt = regelwerk2027();
            inhalt["fassung"] = kennung;
            inhalt["schema"] = 99; // neuerer Programmstand
            inhalt["zukunft"] = QJsonObject{{"baustein", "skating@2"}};
            const QString summe(64, u'a');
            Veranstaltung v;
            v.datumVon = "2027-03-01";
            v.regelwerk.tso = kennung.toStdString();
            QJsonObject o = nachJson(v);
            QJsonObject rj = o["regelwerk"].toObject();
            rj["tsoPruefsumme"] = summe;
            rj["tsoInhalt"] = inhalt;
            rj["tsoMitgeliefert"] = true;
            rj.remove("tsoPruefsummeRechengrundlage");
            o["regelwerk"] = rj;

            QTemporaryDir dir;
            const QString pfad = dir.filePath("v.json");
            QJsonObject stand = o;
            for (int generation = 0; generation < 2; ++generation) {
                Veranstaltung g;
                QVERIFY(ausJson(stand, g));
                QVERIFY2(QString::fromStdString(g.regelwerk.tsoEinbettungFehler).contains("schema"),
                         g.regelwerk.tsoEinbettungFehler.c_str());
                QVERIFY(speichere(g, pfad));
                stand = QJsonDocument::fromJson(dateiInhalt(pfad)).object();
                const QJsonObject zurueck = stand["regelwerk"].toObject();
                QCOMPARE(zurueck["tso"].toString(), kennung);
                QCOMPARE(zurueck["tsoInhalt"].toObject(), inhalt);
                QVERIFY(zurueck["tsoMitgeliefert"].toBool());
                QCOMPARE(zurueck["tsoPruefsumme"].toString(), summe);
                // Netz: nachJson ohne Datei liefert dasselbe.
                QCOMPARE(nachJson(g)["regelwerk"].toObject()["tsoInhalt"].toObject(), inhalt);
            }
        };
        pruefe(QStringLiteral("2027"));            // installiert: Zweig „Stand unbekannt“
        pruefe(QStringLiteral("2027-abgelehnt"));  // nicht installiert: Platzhalter
        // Installiert: beim Öffnen als „Stand fehlt“ mit Meldung des Laders erkannt.
        QJsonObject inhalt = regelwerk2027();
        inhalt["schema"] = 99;
        Veranstaltung v;
        v.datumVon = "2027-03-01";
        v.regelwerk.tso = "2027";
        QJsonObject o = nachJson(v);
        QJsonObject rj = o["regelwerk"].toObject();
        rj["tsoPruefsumme"] = QString(64, u'a');
        rj["tsoInhalt"] = inhalt;
        o["regelwerk"] = rj;
        Veranstaltung g;
        QVERIFY(ausJson(o, g));
        const auto abw = pruefeRegelstand(g);
        QCOMPARE(abw.size(), std::size_t(1));
        QCOMPARE(abw[0].art, Standabweichung::StandFehlt);
        QVERIFY(!abw[0].einbettungFehler.empty());
        // Bewusster Wechsel (wie in pruefeRegelwerksstand): installierte gilt und wird gespeichert.
        g.regelwerk.tsoPruefsumme.clear();
        g.regelwerk.tsoInhalt.clear();
        g.regelwerk.tsoMitgeliefert = false;
        const QJsonObject nachWechsel = nachJson(g)["regelwerk"].toObject();
        QCOMPARE(nachWechsel["tsoPruefsumme"].toString().toStdString(), tso("2027").pruefsumme);
        QVERIFY(nachWechsel["tsoMitgeliefert"].toBool());
    }

    // Fund 3: gespeicherte Prüfsumme passt nicht zum eingebetteten Inhalt →
    // berechnete Summe gilt, Einbettung wird gefunden, Hinweis gesetzt.
    void regelwerkEinbettungPruefsummeBerichtigt()
    {
        QJsonObject inhalt = abgeleitet();
        inhalt["fassung"] = "2027-summe";
        inhalt["hinweis"] = "eindeutig für regelwerkEinbettungPruefsummeBerichtigt";
        Regelwerk erwartet;
        QVERIFY(ladeRegelwerk(bytes(inhalt), erwartet));
        QVERIFY(!findeRegelwerk(Verband::DTV, "2027-summe"));
        Veranstaltung v;
        v.datumVon = "2027-03-01";
        v.regelwerk.tso = "2027-summe";
        QJsonObject o = nachJson(v);
        QJsonObject rj = o["regelwerk"].toObject();
        rj["tsoPruefsumme"] = QString(64, u'0');
        rj["tsoInhalt"] = inhalt;
        o["regelwerk"] = rj;
        Veranstaltung g;
        QVERIFY(ausJson(o, g));
        QCOMPARE(g.regelwerk.tsoPruefsumme, erwartet.pruefsumme);
        QVERIFY2(QString::fromStdString(g.regelwerk.tsoEinbettungHinweis).contains("Prüfsumme"),
                 g.regelwerk.tsoEinbettungHinweis.c_str());
        QVERIFY(g.regelwerk.tsoEinbettungFehler.empty());
        Turnier t;
        t.turnierform = "OT";
        const Regelwerk &rw = regelnDesTurniers(g, t);
        QVERIFY(!rw.fehlt);
        QCOMPARE(rw.pruefsumme, erwartet.pruefsumme);
        QCOMPARE(kreuzvorgabeErsteRunde(10, rw), 4);
        // Gespeichert wird die berechnete Summe.
        QCOMPARE(nachJson(g)["regelwerk"].toObject()["tsoPruefsumme"].toString().toStdString(), erwartet.pruefsumme);
        // Passende Summe: kein Hinweis.
        rj["tsoPruefsumme"] = QString::fromStdString(erwartet.pruefsumme);
        o["regelwerk"] = rj;
        Veranstaltung h;
        QVERIFY(ausJson(o, h));
        QVERIFY(h.regelwerk.tsoEinbettungHinweis.empty());
    }

    // Fund 4: Kennzeichen „mitgeliefert“ gilt nur mit installierter
    // mitgelieferter Fassung gleicher Kennung; sonst eigen (ESV-Warnung).
    void regelwerkMitgeliefertKennzeichenGeprueft()
    {
        QJsonObject inhalt = abgeleitet();
        inhalt["fassung"] = "2027-kennzeichen";
        inhalt["hinweis"] = "eindeutig für regelwerkMitgeliefertKennzeichenGeprueft";
        Regelwerk erwartet;
        QVERIFY(ladeRegelwerk(bytes(inhalt), erwartet));
        Veranstaltung v;
        v.datumVon = "2027-03-01";
        v.regelwerk.tso = "2027-kennzeichen";
        QJsonObject o = nachJson(v);
        QJsonObject rj = o["regelwerk"].toObject();
        rj["tsoPruefsumme"] = QString::fromStdString(erwartet.pruefsumme);
        rj["tsoInhalt"] = inhalt;
        rj["tsoMitgeliefert"] = true; // falsch: keine mitgelieferte Fassung „2027-kennzeichen“
        o["regelwerk"] = rj;
        Veranstaltung g;
        QVERIFY(ausJson(o, g));
        Turnier t;
        t.turnierform = "OT";
        const Regelwerk &rw = regelnDesTurniers(g, t);
        QVERIFY(!rw.fehlt);
        QVERIFY(rw.eigen());
        QVERIFY(!mitgelieferteFassung(g, t));
        QVERIFY(regelwerkVermerk(g, t).rfind("nach angepasstem Regelwerk", 0) == 0);
        QVERIFY2(QString::fromStdString(g.regelwerk.tsoEinbettungHinweis).contains("mitgeliefert"),
                 g.regelwerk.tsoEinbettungHinweis.c_str());
        // Wirksam ist es nicht, zurückgeschrieben wird es trotzdem (Mehrplatz mit
        // unterschiedlich ausgestatteten Rechnern); beim nächsten Laden erneut geprüft.
        const QJsonObject zurueck = nachJson(g)["regelwerk"].toObject();
        QVERIFY(zurueck["tsoMitgeliefert"].toBool());
        QCOMPARE(zurueck["tsoInhalt"].toObject(), inhalt);
        Veranstaltung g2;
        QVERIFY(ausJson(nachJson(g), g2));
        QVERIFY(regelnDesTurniers(g2, t).eigen());
        // Mitgelieferte Fassung gleicher Kennung installiert: Kennzeichen gilt, kein Hinweis.
        Veranstaltung m;
        m.datumVon = "2027-03-01";
        m.regelwerk.tso = "2027";
        Veranstaltung mg;
        QVERIFY(ausJson(nachJson(m), mg));
        QVERIFY(mg.regelwerk.tsoEinbettungHinweis.empty());
        QVERIFY(mitgelieferteFassung(mg, t));
    }

    // Fund 7: Turnierteil ohne Hilfsveranstaltung, Inhalt gleich.
    void turnierNachJsonWieInVeranstaltung()
    {
        const Veranstaltung v = beispiel();
        QVERIFY(!v.turniere.empty());
        for (const Turnier &t : v.turniere) {
            Veranstaltung mini;
            mini.turniere.push_back(t);
            QCOMPARE(turnierNachJson(t), nachJson(mini)["turniere"].toArray().first().toObject());
        }
    }

    void unbekanntesRundenverfahrenAbgelehnt()
    {
        QJsonObject o = nachJson(beispiel());
        QJsonArray turniere = o["turniere"].toArray();
        int ti = -1;
        for (int i = 0; i < turniere.size() && ti < 0; ++i)
            if (!turniere[i].toObject()["runden"].toArray().isEmpty())
                ti = i;
        QVERIFY(ti >= 0);
        QJsonObject t = turniere[ti].toObject();
        QJsonArray runden = t["runden"].toArray();
        QJsonObject r = runden[0].toObject();
        r["verfahren"] = "ziffernsumme";
        runden[0] = r;
        t["runden"] = runden;
        turniere[ti] = t;
        o["turniere"] = turniere;
        Veranstaltung v;
        QString fehler;
        QVERIFY(!ausJson(o, v, &fehler));
        QVERIFY2(fehler.contains(QStringLiteral("Feld turniere[%1].runden[0].verfahren").arg(ti)), qPrintable(fehler));
        QVERIFY2(fehler.contains("ziffernsumme"), qPrintable(fehler));
        // "ajs" und fehlendes Feld bleiben lesbar.
        r.remove("verfahren");
        runden[0] = r;
        t["runden"] = runden;
        turniere[ti] = t;
        o["turniere"] = turniere;
        QVERIFY(ausJson(o, v, &fehler));
    }

    // --- Format 3 (Regel-Engine Schritt 6) -------------------------------------

    void format3PhasenfelderRundreise()
    {
        Veranstaltung v = beispiel();
        Turnier &t = v.turniere[0];
        t.runden[0].phase = "vorrunde";
        t.runden[0].phasentyp = Phasentyp::Auswahl;
        t.runden[1].phase = "kleines-finale";
        t.runden[1].phasentyp = Phasentyp::Platzierung;
        t.runden[1].plaetze.anschliessendAn = "grosses-finale";
        t.runden[1].feldAus = {0, Feldliste::Uebrige};
        t.runden[2].plaetze.ab = 1;
        t.runden[2].feldAus = {0, Feldliste::Gewaehlte};
        Rundenschnappschuss sn;
        sn.ablauf = "formation";
        sn.wertung = "kreuze";
        sn.bausteine = {{Facette::Auswertung, "kreuzsumme@1", {}},
                        {Facette::Auswahl, "entscheidung@1", {{"liste", "[1,\"a\"]"}, {"zahl", "3"}}}, // nach Namen geordnet wie im Lader
                        {Facette::Platzierung, "platz-nach-rangschluessel@1", {}}};
        t.runden[0].schnappschuss = sn;
        const QJsonObject o = nachJson(v);
        QCOMPARE(o["format"].toInt(), 3);
        const QJsonObject r1 = o["turniere"].toArray()[0].toObject()["runden"].toArray()[1].toObject();
        QCOMPARE(r1["phasentyp"].toString(), QString("platzierung"));
        QCOMPARE(r1["plaetze"].toObject()["anschliessendAn"].toString(), QString("grosses-finale"));
        QCOMPARE(r1["feldAus"].toObject()["liste"].toString(), QString("uebrige"));
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(o, w, &fehler), qPrintable(fehler));
        QCOMPARE(QJsonDocument(nachJson(w)).toJson(), QJsonDocument(o).toJson());
        const Turnier &u = w.turniere[0];
        QCOMPARE(u.runden[0].phase, std::string("vorrunde"));
        QVERIFY(u.runden[0].phasentyp == Phasentyp::Auswahl);
        QVERIFY(u.runden[1].phasentyp == Phasentyp::Platzierung);
        QCOMPARE(u.runden[1].plaetze.anschliessendAn, std::string("grosses-finale"));
        QCOMPARE(u.runden[1].feldAus.runde, 0);
        QVERIFY(u.runden[1].feldAus.liste == Feldliste::Uebrige);
        QCOMPARE(u.runden[2].plaetze.ab, 1);
        QVERIFY(u.runden[2].phase.empty()); // nicht gesetzt: bleibt abgeleitet, kein Ergänzen bei Format 3
        QVERIFY(u.runden[2].schnappschuss.leer());
        const Rundenschnappschuss &g = u.runden[0].schnappschuss;
        QCOMPARE(g.ablauf, std::string("formation"));
        QVERIFY(!g.abgeleitet);
        QCOMPARE(g.bausteine.size(), std::size_t(3));
        QVERIFY(g.bausteine[1].facette == Facette::Auswahl);
        QCOMPARE(g.bausteine[1].parameter, sn.bausteine[1].parameter);
        // Der Turnierteil im Netz trägt die Felder mit.
        QCOMPARE(turnierNachJson(t), o["turniere"].toArray()[0].toObject());
    }

    void format3StrengesLaden_data()
    {
        QTest::addColumn<int>("runde");
        QTest::addColumn<QString>("feld");
        QTest::addColumn<QString>("wert");
        QTest::addColumn<QString>("pfad");
        QTest::newRow("phasentyp") << 2 << "phasentyp" << R"("kleinesFinale")" << ".phasentyp";
        QTest::newRow("phasentyp-zahl") << 2 << "phasentyp" << "2" << ".phasentyp";
        QTest::newRow("phase-leer") << 0 << "phase" << R"("")" << ".phase";
        // Review-Fund 5: Rundenart und Ausfallart ab Format 3 streng.
        QTest::newRow("art-unbekannt") << 1 << "art" << R"("halbfinale")" << ".art";
        QTest::newRow("art-zahl") << 1 << "art" << "1" << ".art";
        QTest::newRow("ausfallart-unbekannt")
            << 2 << "ausfaelle" << R"([{"startnummer": 1, "abTanz": 0, "art": "nichtAngetreten"}, {"startnummer": 2, "abTanz": 0, "art": "ohnmacht"}])"
            << ".ausfaelle[1].art";
        QTest::newRow("ausfallart-fehlt") << 2 << "ausfaelle" << R"([{"startnummer": 1, "abTanz": 0}])" << ".ausfaelle[0].art";
        QTest::newRow("feldAus-liste") << 1 << "feldAus" << R"({"runde": 0, "liste": "alle"})" << ".feldAus.liste";
        QTest::newRow("feldAus-spaeter") << 1 << "feldAus" << R"({"runde": 1, "liste": "uebrige"})" << ".feldAus.runde";
        QTest::newRow("plaetze-leer") << 2 << "plaetze" << "{}" << ".plaetze";
        QTest::newRow("plaetze-null") << 2 << "plaetze" << R"({"ab": 0})" << ".plaetze.ab";
        QTest::newRow("baustein-unbekannt")
            << 0 << "schnappschuss" << R"({"bausteine": [{"facette": "auswertung", "baustein": "zauberwert@1"}]})"
            << ".schnappschuss.bausteine[0].baustein";
        QTest::newRow("baustein-neuere-version")
            << 0 << "schnappschuss"
            << R"({"bausteine": [{"facette": "auswertung", "baustein": "kreuzsumme@1"}, {"facette": "auswertung", "baustein": "skating@2"}]})"
            << ".schnappschuss.bausteine[1].baustein";
        QTest::newRow("baustein-nicht-umgesetzt")
            << 0 << "schnappschuss" << R"({"bausteine": [{"facette": "auswertung", "baustein": "rangschnitt@1"}]})"
            << ".schnappschuss.bausteine[0].baustein";
        QTest::newRow("facette-falsch")
            << 0 << "schnappschuss" << R"({"bausteine": [{"facette": "auswahl", "baustein": "kreuzsumme@1"}]})"
            << ".schnappschuss.bausteine[0].facette";
        QTest::newRow("facette-unbekannt")
            << 0 << "schnappschuss" << R"({"bausteine": [{"facette": "magie", "baustein": "kreuzsumme@1"}]})"
            << ".schnappschuss.bausteine[0].facette";
    }
    void format3StrengesLaden()
    {
        QFETCH(int, runde);
        QFETCH(QString, feld);
        QFETCH(QString, wert);
        QFETCH(QString, pfad);
        const QJsonValue w = QJsonDocument::fromJson(("[" + wert + "]").toUtf8()).array().first();
        const QJsonObject o = mitRunde(nachJson(beispiel()), runde, [&](QJsonObject &r) { r[feld] = w; });
        Veranstaltung v;
        v.titel = "unberuehrt";
        QString fehler;
        QVERIFY(!ausJson(o, v, &fehler));
        QVERIFY2(fehler.contains(QStringLiteral("Feld turniere[0].runden[%1]%2:").arg(runde).arg(pfad)), qPrintable(fehler));
        QVERIFY2(fehler.contains(QStringLiteral("neueren Programmstand")), qPrintable(fehler));
        QCOMPARE(QString::fromStdString(v.titel), QString("unberuehrt"));
    }

    // Review-Fund 5: fehlende Rundenart ab Format 3 abgelehnt; Format 1/2 lesen
    // unbekannte Rundenart und Ausfallart weiter mit dem bisherigen Ersatz.
    void rundenartStrengErstAbFormat3()
    {
        const QJsonObject ohneArt = mitRunde(nachJson(beispiel()), 1, [](QJsonObject &r) { r.remove("art"); });
        Veranstaltung v;
        QString fehler;
        QVERIFY(!ausJson(ohneArt, v, &fehler));
        QVERIFY2(fehler.contains(QStringLiteral("Feld turniere[0].runden[1].art: fehlt")), qPrintable(fehler));
        for (int alt : {2}) {
            QJsonObject o = mitRunde(nachJson(beispiel()), 1, [](QJsonObject &r) {
                r["art"] = "halbfinale";
                r["ausfaelle"] = QJsonArray{QJsonObject{{"startnummer", 1}, {"abTanz", 0}, {"art", "ohnmacht"}}};
            });
            o["format"] = alt;
            Veranstaltung w;
            QVERIFY2(ausJson(o, w, &fehler), qPrintable(fehler));
        }
    }

    void neueresFormatAbgelehnt()
    {
        QJsonObject o = nachJson(beispiel());
        o["format"] = kFormatHoechstens + 1;
        Veranstaltung v;
        QString fehler;
        QVERIFY(!ausJson(o, v, &fehler));
        QVERIFY2(fehler.contains(QStringLiteral("neueren Programmstand")), qPrintable(fehler));
        QVERIFY2(fehler.contains(QString::number(kFormatHoechstens + 1)), qPrintable(fehler));
    }

    // Altdateien: Phase und Phasentyp aus der heutigen Ableitung, plaetze und
    // feldAus bleiben leer, Schnappschuss abgeleitet; Ergebnis unverändert;
    // danach Format 3 ohne weiteres Ergänzen.
    void altdateiVersion1ErgaenztPhasenstand()
    {
        Veranstaltung v;
        QString fehler;
        QVERIFY2(ausJson(QJsonDocument::fromJson(QByteArray(kVersion1)).object(), v, &fehler), qPrintable(fehler));
        const Runde &e = v.turniere[0].runden[0];
        QCOMPARE(e.phase, std::string("endrunde"));
        QVERIFY(e.phasentyp == Phasentyp::Platzierung);
        QVERIFY(e.plaetze.leer());
        QCOMPARE(e.feldAus.runde, -1);
        QVERIFY(e.schnappschuss.abgeleitet);
        QVERIFY(!e.schnappschuss.bausteine.empty());
        QCOMPARE(e.schnappschuss.bausteine.front().kennung, std::string("skating@1"));
        // Einzige (offene) Kreuzrunde: bleibt abgeleitet (altdateiOffeneRundeBleibtAbgeleitet).
        const Runde &k = v.turniere[1].runden[0];
        QVERIFY(k.phase.empty() && !k.phasentyp && k.schnappschuss.leer());
        QCOMPARE(phaseDerRunde(v.turniere[1], 0), std::string("vorrunde"));
        const QJsonObject s1 = nachJson(v);
        Veranstaltung w;
        QVERIFY2(ausJson(s1, w, &fehler), qPrintable(fehler));
        QCOMPARE(QJsonDocument(nachJson(w)).toJson(), QJsonDocument(s1).toJson());
    }

    void altdateiSichtungHoffnungsrundeZweiEndrunden()
    {
        // General Look (≤ 6 Paare, keine Qualifikation), Hoffnungsrunde (nur
        // Paare der Runde davor, Qualifizierte gehen an ihr vorbei), zwei
        // Endrunden ohne Platzvorgabe (Altdatei).
        Turnier t;
        t.id = 7;
        t.taenze = {"LW"};
        t.wertungsrichterIds = {1, 2, 3};
        t.runden = {kreuzrunde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 4),
                    kreuzrunde(Rundenart::Zwischenrunde, {5, 6, 7, 8}, 2),
                    kreuzrunde(Rundenart::Zwischenrunde, {1, 2, 3, 4, 5, 6}, 0),
                    kreuzrunde(Rundenart::Endrunde, {1, 2, 3}, 0),
                    kreuzrunde(Rundenart::Endrunde, {4, 5, 6}, 0)};
        Turnier gl;
        gl.id = 8;
        gl.taenze = {"LW"};
        gl.runden = {kreuzrunde(Rundenart::Vorrunde, {1, 2, 3, 4}, 0), kreuzrunde(Rundenart::Endrunde, {1, 2, 3, 4}, 0)};
        for (const Turnier &x : {t, gl}) {
            Veranstaltung v;
            QString fehler;
            QVERIFY2(ausJson(format2Mit(x), v, &fehler), qPrintable(fehler));
            const Turnier &u = v.turniere[0];
            for (int i = 0; i < static_cast<int>(x.runden.size()); ++i) {
                const Runde &r = u.runden[static_cast<std::size_t>(i)];
                QCOMPARE(r.phase, phaseDerRunde(x, i));
                QVERIFY(r.phasentyp == phasentypDerRunde(x.runden[static_cast<std::size_t>(i)]));
                QVERIFY(r.plaetze.leer());
                QCOMPARE(r.feldAus.runde, -1);
                QCOMPARE(rundenName(u, i), rundenName(x, i));
                QCOMPARE(weitergekommene(u, i), weitergekommene(x, i));
            }
            QCOMPARE(indexDerPlatzierungsrunde(u), indexDerPlatzierungsrunde(x));
            QCOMPARE(platzierungAusgewertet(u), platzierungAusgewertet(x));
        }
        Veranstaltung v;
        QVERIFY(ausJson(format2Mit(t), v));
        QCOMPARE(v.turniere[0].runden[1].phase, std::string("hoffnungsrunde"));
        QCOMPARE(v.turniere[0].runden[4].phase, std::string("endrunde"));
        QVERIFY(ausJson(format2Mit(gl), v));
        QCOMPARE(v.turniere[0].runden[0].phase, std::string("sichtung"));
        QVERIFY(v.turniere[0].runden[0].phasentyp == Phasentyp::Sichtung);
    }

    void altdateiOffeneRundeBleibtAbgeleitet()
    {
        // Die letzte Runde eines Turniers ist noch offen: ihre Phase hängt von
        // Vorgabe, Starterfeld und der Folgerunde ab (Sichtung, Hoffnungsrunde).
        // Beim Ergänzen einer Altdatei bleibt sie daher leer (= abgeleitet),
        // außer eine Platzierungsrunde (nur von der Rundenart abhängig).
        // Weiterarbeiten nach dem Öffnen ergibt dasselbe wie ohne Ergänzung.
        Turnier voll;
        voll.id = 7;
        voll.taenze = {"LW"};
        voll.wertungsrichterIds = {1, 2, 3};
        voll.runden = {kreuzrunde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 4),
                       kreuzrunde(Rundenart::Zwischenrunde, {5, 6, 7, 8}, 2),
                       kreuzrunde(Rundenart::Zwischenrunde, {1, 2, 3, 4, 5, 6}, 0)};
        Turnier t = voll;
        t.runden.pop_back(); // gespeichert vor der dritten Runde
        Veranstaltung v;
        QString fehler;
        QVERIFY2(ausJson(format2Mit(t), v, &fehler), qPrintable(fehler));
        Turnier &u = v.turniere[0];
        QCOMPARE(u.runden[0].phase, std::string("vorrunde"));
        QVERIFY(u.runden[1].phase.empty() && !u.runden[1].phasentyp && u.runden[1].schnappschuss.leer());
        u.runden.push_back(voll.runden[2]);
        QCOMPARE(phaseDerRunde(u, 1), std::string("hoffnungsrunde"));
        QCOMPARE(rundenName(u, 1), rundenName(voll, 1));
        // Sichtung als offene erste Runde, danach Vorgabe gesetzt: wird Auswahl.
        Turnier gl;
        gl.id = 8;
        gl.taenze = {"LW"};
        gl.runden = {kreuzrunde(Rundenart::Vorrunde, {1, 2, 3, 4}, 0)};
        QVERIFY2(ausJson(format2Mit(gl), v, &fehler), qPrintable(fehler));
        Runde &r = v.turniere[0].runden[0];
        QVERIFY(r.phase.empty() && !r.phasentyp);
        QCOMPARE(phaseDerRunde(v.turniere[0], 0), std::string("sichtung"));
        r.zuQualifizieren = 2;
        QVERIFY(phasentypDerRunde(r) == Phasentyp::Auswahl);
        QCOMPARE(phaseDerRunde(v.turniere[0], 0), std::string("vorrunde"));
        // Gespeichert bleibt die offene Runde leer, auch nach Laden als Format 3.
        Veranstaltung w;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        QVERIFY(w.turniere[0].runden[0].phase.empty() && !w.turniere[0].runden[0].phasentyp);
        // Platzierungsrunde als letzte Runde: festgehalten.
        Turnier e;
        e.id = 9;
        e.taenze = {"LW"};
        e.runden = {kreuzrunde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 4), kreuzrunde(Rundenart::Endrunde, {1, 2, 3, 4}, 0)};
        QVERIFY2(ausJson(format2Mit(e), v, &fehler), qPrintable(fehler));
        QCOMPARE(v.turniere[0].runden[1].phase, std::string("endrunde"));
        QVERIFY(v.turniere[0].runden[1].phasentyp == Phasentyp::Platzierung);
        QVERIFY(!v.turniere[0].runden[1].schnappschuss.leer());
    }

    void altdateiAjsUnlesbarOhneBaustein()
    {
        // AJS-Block mit unbekanntem Verfahren: Runde gesperrt (regelnUnlesbar),
        // Schnappschuss ohne die Kennung, die der Lader ablehnen würde;
        // Laden → Speichern → Laden geht.
        Turnier t;
        t.id = 9;
        t.taenze = {"LW"};
        Runde r = kreuzrunde(Rundenart::Endrunde, {1, 2}, 0);
        r.verfahren = Wertungsverfahren::Ajs;
        t.runden = {r};
        QJsonObject o = mitRunde(format2Mit(t), 0, [](QJsonObject &x) {
            QJsonObject a = x["ajs"].toObject();
            a["regeln"] = QJsonObject{{"fassung", "2031"}, {"verfahren", "ajs-4"}};
            x["ajs"] = a;
        });
        Veranstaltung v;
        QString fehler;
        QVERIFY2(ausJson(o, v, &fehler), qPrintable(fehler));
        const Runde &u = v.turniere[0].runden[0];
        QVERIFY(!u.ajs.regelnUnlesbar.empty());
        for (const Bausteinvermerk &b : u.schnappschuss.bausteine)
            QVERIFY2(b.kennung != "ajs-4" && b.facette != Facette::Auswertung, b.kennung.c_str());
        Veranstaltung w;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        QCOMPARE(QJsonDocument(nachJson(w)).toJson(), QJsonDocument(nachJson(v)).toJson());
    }

    void laderWarnungenBeimAnmelden()
    {
        QTemporaryDir ordner, leer;
        QJsonObject o = ohneFormation2027();
        o["zusatz"] = 1;
        QJsonArray arten = o["wettbewerbsarten"].toArray();
        QJsonObject art = arten[0].toObject();
        QJsonArray ta = art["turnierarten"].toArray();
        QJsonObject t0 = ta[0].toObject();
        t0["extra"] = true; // bisher ganz ohne Warnung
        ta[0] = t0;
        art["turnierarten"] = ta;
        arten[0] = art;
        o["wettbewerbsarten"] = arten;
        QFile f(QDir(ordner.path()).filePath("dtv-tso-2027-test.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(bytes(o));
        f.close();
        auto ohneUmgebung = qScopeGuard([] {
            qunsetenv("TANZTURNIER_REGELWERKE");
            entferneRegelwerke(Regelherkunft::Eigen);
        });
        qputenv("TANZTURNIER_REGELWERKE", ordner.path().toLocal8Bit());
        QStringList m, w;
        QCOMPARE(meldeEigeneRegelwerkeAn(&m, &w), 1);
        QVERIFY2(m.isEmpty(), qPrintable(m.join(u'\n')));
        const QString alle = w.join(u'\n');
        QVERIFY2(alle.contains("dtv-tso-2027-test.json: Feld zusatz: unbekannt"), qPrintable(alle));
        QVERIFY2(alle.contains("wettbewerbsarten[0].turnierarten[0].extra"), qPrintable(alle));
        QVERIFY(regelwerkLaderWarnungen().join(u'\n').contains("Feld zusatz"));
        qputenv("TANZTURNIER_REGELWERKE", leer.path().toLocal8Bit());
        meldeEigeneRegelwerkeAn();
        QVERIFY(!regelwerkLaderWarnungen().join(u'\n').contains("Feld zusatz"));
        qunsetenv("TANZTURNIER_REGELWERKE");
    }

    void regelwerkEinspielenUndEinbetten()
    {
        QTemporaryDir ordner, dir;
        auto ohneUmgebung = qScopeGuard([] {
            qunsetenv("TANZTURNIER_REGELWERKE");
            entferneRegelwerke(Regelherkunft::Eigen);
        });
        qputenv("TANZTURNIER_REGELWERKE", ordner.path().toLocal8Bit());
        // Mitgelieferte Kennung darf nicht überdeckt werden.
        QJsonObject ueber = abgeleitet();
        ueber["fassung"] = "2027";
        const QString p1 = dir.filePath("ueber.json"), p2 = dir.filePath("eigen.json");
        QFile f1(p1);
        QVERIFY(f1.open(QIODevice::WriteOnly));
        f1.write(bytes(ueber));
        f1.close();
        QString fehler;
        QVERIFY(!spieleRegelwerkEin(p1, &fehler));
        QVERIFY2(fehler.contains("mitgelieferten Fassung"), qPrintable(fehler));
        QFile f2(p2);
        QVERIFY(f2.open(QIODevice::WriteOnly));
        f2.write(bytes(abgeleitet()));
        f2.close();
        QVERIFY2(spieleRegelwerkEin(p2, &fehler), qPrintable(fehler));
        QVERIFY(QFile::exists(QDir(ordner.path()).filePath("dtv-tso-2027-test.json")));
        const Regelwerk *eigen = findeRegelwerk(Verband::DTV, "2027-test");
        QVERIFY(eigen && eigen->herkunft == Regelherkunft::Eigen);

        // Veranstaltung nach der eigenen Fassung: Inhalt und Prüfsumme eingebettet.
        Veranstaltung v;
        v.datumVon = "2027-03-01";
        v.regelwerk.tso = "2027-test";
        const QString pfad = dir.filePath("v.json");
        QVERIFY(speichere(v, pfad));
        const QJsonObject gespeichert = QJsonDocument::fromJson(dateiInhalt(pfad)).object()["regelwerk"].toObject();
        QCOMPARE(gespeichert["tsoPruefsumme"].toString().toStdString(), eigen->pruefsumme);
        QVERIFY(gespeichert["tsoInhalt"].isObject());
        QVERIFY(gespeichert["wdsfPruefsumme"].isString());
        // Mitgeliefert: seit 2026-12-21 ebenfalls eingebettet und gekennzeichnet (Entscheidung 3).
        QVERIFY(gespeichert["wdsfInhalt"].isObject());
        QVERIFY(gespeichert["wdsfMitgeliefert"].toBool());
        QVERIFY(!gespeichert.contains("tsoMitgeliefert"));
        QVERIFY(gespeichert["tsoPruefsummeRechengrundlage"].isString());

        // Ohne installierte eigene Datei gilt die eingebettete Fassung.
        entferneRegelwerke(Regelherkunft::Eigen);
        QVERIFY(!findeRegelwerk(Verband::DTV, "2027-test"));
        Veranstaltung g;
        QVERIFY(lade(pfad, g));
        Turnier t;
        t.turnierform = "OT";
        const Regelwerk &rw = regelnDesTurniers(g, t);
        QVERIFY(!rw.fehlt);
        QCOMPARE(rw.herkunft, Regelherkunft::Eingebettet);
        QCOMPARE(kreuzvorgabeErsteRunde(10, rw), 4);
        QCOMPARE(regelwerkVermerk(g, t), std::string("nach angepasstem Regelwerk Testfassung (Basis TSO 2027)"));
        QVERIFY(!mitgelieferteFassung(g, t));

        // Abweichende installierte Datei gleicher Kennung: die eingebettete gilt weiter
        // (über die Prüfsumme), die installierte ist getrennt auffindbar.
        QJsonObject anders = abgeleitet();
        anders["anzeigename"] = "Testfassung neu";
        QFile f3(p2);
        QVERIFY(f3.open(QIODevice::WriteOnly));
        f3.write(bytes(anders));
        f3.close();
        QVERIFY(spieleRegelwerkEin(p2, &fehler));
        const Regelwerk *inst = findeRegelwerk(Verband::DTV, "2027-test");
        QVERIFY(inst && inst->pruefsumme != g.regelwerk.tsoPruefsumme);
        QCOMPARE(regelnDesTurniers(g, t).herkunft, Regelherkunft::Eingebettet);
        entferneRegelwerke(Regelherkunft::Eigen);
        qunsetenv("TANZTURNIER_REGELWERKE");
    }

    void regelwerkFehltWirdGemeldet()
    {
        Veranstaltung v;
        v.regelwerk.tso = "1999";
        Turnier t;
        t.turnierform = "OT";
        QVERIFY(regelnDesTurniers(v, t).fehlt);
        QVERIFY(!regelwerkFehlt(v, t).empty());
        QVERIFY(schlageRundenfolgeVor(20, true, regelnDesTurniers(v, t)).empty());
        // WDSF: Daten vorhanden, Rundenfolge nicht umgesetzt → klare Meldung, keine Rechnung.
        Turnier w;
        w.turnierform = "WDSF Open";
        Veranstaltung x;
        x.datumVon = "2027-03-01";
        const Regelwerk &wr = regelnDesTurniers(x, w);
        QVERIFY(!wr.fehlt);
        QCOMPARE(wr.regeln.pausen.minuten, 20);
        QCOMPARE(wr.regeln.zustaendig.gleichstandPlatzEins, std::string("chairperson"));
        // Seit 2026-12-20 rechnet der Kern die Open-Tabelle (regeln.runden.wdsfOpen, 7–384 Paare,
        // ab 193 als Vorschlag, Management 1.11); darüber bleibt es bei der Meldung.
        QVERIFY(rundenfolgeNichtUmgesetzt(wr, w, 30).empty());
        QVERIFY(rundenfolgeNichtUmgesetzt(wr, w, 400).find("noch nicht umgesetzt") != std::string::npos);
        for (int i = 0; i < 400; ++i)
            w.meldungen.push_back(Meldung{});
        std::string f;
        for (int i = 0; i < 400; ++i)
            w.meldungen[static_cast<std::size_t>(i)].startnummer = i + 1;
        QVERIFY(!legeErsteRundeAn(w, false, wr, &f));
        QVERIFY(f.find("noch nicht umgesetzt") != std::string::npos);
        QVERIFY(w.runden.empty());
        w.meldungen.resize(30);
        f.clear();
        QVERIFY2(legeErsteRundeAn(w, false, wr, &f), f.c_str());
        QCOMPARE(w.runden.size(), std::size_t(1));
        QCOMPARE(w.runden.front().startnummern.size(), std::size_t(30));
        QCOMPARE(w.runden.front().zuQualifizieren, 24);
    }

    // regeln.runden.wdsfTabelle: Lücken, falsche Ziele und unbekannte Felder lehnt der Lader ab bzw. meldet sie.
    void regelwerkWdsfTabelle()
    {
        QFile datei(QStringLiteral(TZ_REGELWERK_ORDNER "/wdsf-2027.json"));
        QVERIFY(datei.open(QIODevice::ReadOnly));
        const QByteArray gut = datei.readAll();
        Regelwerk r;
        QString fehler;
        QVERIFY2(ladeRegelwerk(gut, r, &fehler), qPrintable(fehler));
        QCOMPARE(r.regeln.runden.wdsfTabelle.size(), std::size_t(30));
        QCOMPARE(r.regeln.runden.wdsfTabelle.back().bis, 384);
        QVERIFY(r.regeln.runden.wdsfTabelle.back().vorschlag && !r.regeln.runden.wdsfTabelle[28].vorschlag);
        QCOMPARE(r.regeln.runden.wdsfTabelle.back().sterne, 24);
        const QByteArray zeile = "{\"von\": 12, \"bis\": 14, \"sterne\": 0, \"zielgroessen\": [10, 6]}";
        QCOMPARE(gut.count(zeile), 1);
        for (const QByteArray &falsch : {QByteArray("{\"von\": 13, \"bis\": 14, \"sterne\": 0, \"zielgroessen\": [10, 6]}"),
                                         QByteArray("{\"von\": 12, \"bis\": 14, \"sterne\": 0, \"zielgroessen\": [10, 7]}"),
                                         QByteArray("{\"von\": 12, \"bis\": 14, \"sterne\": 0, \"zielgroessen\": [12, 6]}"),
                                         QByteArray("{\"von\": 12, \"bis\": 14, \"zielgroessen\": [10, 6]}")}) {
            fehler.clear();
            QVERIFY(!ladeRegelwerk(QByteArray(gut).replace(zeile, falsch), r, &fehler));
            QVERIFY2(fehler.contains(QStringLiteral("wdsfTabelle")), qPrintable(fehler));
        }
    }

    void regelwerkKaputtesJson()
    {
        Regelwerk r;
        QString fehler;
        QVERIFY(!ladeRegelwerk("{ nicht json", r, &fehler));
        QVERIFY(!fehler.isEmpty());
        QVERIFY(!ladeRegelwerk("[]", r));
    }

    // Prüfrunde 2, SK-2: Der Ausfall in der Stichrunde bleibt erhalten und hebt nur dann die Formatversion.
    void ausfallInStichrunde()
    {
        Veranstaltung v;
        Turnier t;
        t.id = 1;
        Stichrunde s;
        s.zweck = Stichrundenzweck::PlatzEins;
        s.startnummern = {11, 12};
        s.wertungen = {{{1}, {2}}, {{2}, {1}}};
        t.stichrunden.push_back(s);
        v.turniere.push_back(t);
        const QJsonObject ohne = nachJson(v);
        QCOMPARE(ohne["format"].toInt(), kFormatVersion);
        QVERIFY(!ohne["turniere"][0]["stichrunden"][0].toObject().contains("ausfaelle"));
        v.turniere[0].stichrunden[0].ausfaelle.push_back({11, 1, Ausfallart::Aufgabe, false, {}, {}});
        const QJsonObject mit = nachJson(v);
        QCOMPARE(mit["format"].toInt(), 8);
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(mit, w, &fehler), qPrintable(fehler));
        const auto &a = w.turniere[0].stichrunden[0].ausfaelle;
        QVERIFY(a.size() == 1 && a[0].startnummer == 11 && a[0].abTanz == 1 && a[0].art == Ausfallart::Aufgabe);
        QCOMPARE(nachJson(w), mit);
        QVERIFY(ausJson(ohne, w, &fehler) && w.turniere[0].stichrunden[0].ausfaelle.empty());
    }

private:
    // Gezielte Feldprüfungen unabhängig von der JSON-Gleichheit: jedes Feld,
    // das nicht geschrieben oder nicht gelesen wird, fällt hier auf.
    static void pruefeFelder(const Veranstaltung &w)
    {
        const Veranstaltung v = beispiel();
        QCOMPARE(QString::fromStdString(w.titel), QString::fromUtf8("Süddeutsche Tanzsporttage – Größe & Maß"));
        QCOMPARE(QString::fromStdString(w.turnierstaette.anschrift), QString::fromUtf8("Straße der Äpfel 5"));
        QCOMPARE(QString::fromStdString(w.turnierstaette.ort), QString::fromUtf8("Würzburg"));
        QCOMPARE(QString::fromStdString(w.ausrichter.name), QString::fromUtf8("Tanzsportclub Ößlingen"));
        QCOMPARE(QString::fromStdString(w.veranstalter.ltv), QString("TBW"));
        QCOMPARE(w.veranstalter.nation, std::string("GER"));
        QCOMPARE(w.startnummernModus, StartnummernModus::JeTurnier);

        QCOMPARE(w.funktionaere.size(), size_t(2));
        QCOMPARE(w.funktionaere[1].id, 5);
        QCOMPARE(QString::fromStdString(w.funktionaere[0].funktion), QString("Turnierleiter"));
        QCOMPARE(QString::fromStdString(w.funktionaere[0].name), QString::fromUtf8("Jürgen Müller"));
        QCOMPARE(w.funktionaere[0].verbandsId, std::string("TL-77"));
        QCOMPARE(QString::fromStdString(w.funktionaere[1].verein.name), QString::fromUtf8("TC Straßburg"));

        QCOMPARE(w.wertungsrichter.size(), size_t(3));
        QCOMPARE(w.wertungsrichter[2].id, 13);
        QCOMPARE(QString::fromStdString(w.wertungsrichter[0].kennung), QString("A"));
        QCOMPARE(QString::fromStdString(w.wertungsrichter[0].name), QString::fromUtf8("Dr. Käthe Größmann"));
        QCOMPARE(w.wertungsrichter[0].verbandsId, std::string("WR-1"));
        QCOMPARE(w.wertungsrichter[0].sprache, std::string("en"));
        QVERIFY(w.wertungsrichter[1].sprache.empty());
        QCOMPARE(w.wertungsrichter[0].wdsfId, std::string("10090001"));
        QVERIFY(w.wertungsrichter[0].esvLizenzen == v.wertungsrichter[0].esvLizenzen);
        QVERIFY(w.wertungsrichter[1].esvLizenzen == v.wertungsrichter[1].esvLizenzen);
        QVERIFY(w.wertungsrichter[2].esvLizenzen == EsvLizenzstand{}); // nie abgefragt
        QVERIFY(w.wertungsrichter[0].wdsfLizenzen == v.wertungsrichter[0].wdsfLizenzen);
        QVERIFY(w.wertungsrichter[1].wdsfLizenzen == v.wertungsrichter[1].wdsfLizenzen);
        QVERIFY(w.wertungsrichter[2].wdsfLizenzen == WdsfLizenzstand{});
        QCOMPARE(QString::fromStdString(w.wertungsrichter[2].verein.name), QString::fromUtf8("TSC Ørsted"));
        QVERIFY(w.wertungsrichter[2].verein.ltv.empty());

        QCOMPARE(w.flaechen.size(), size_t(1));
        QCOMPARE(w.flaechen[0].id, 3);
        QCOMPARE(w.flaechen[0].kuerzel, std::string("A"));
        QCOMPARE(w.flaechen[0].belag, std::string("Parkett"));
        QCOMPARE(w.flaechen[0].laenge, 20.5);
        QCOMPARE(w.flaechen[0].breite, 14.0);
        QCOMPARE(QString::fromStdString(w.flaechen[0].halle), QString::fromUtf8("Halle Süd"));
        QCOMPARE(w.panels.size(), size_t(1));
        QCOMPARE(w.panels[0].id, 2);
        QCOMPARE(w.panels[0].name, std::string("Panel Nord"));
        QCOMPARE(w.panels[0].wertungsrichterIds, (std::vector<int>{11, 13}));

        QCOMPARE(w.starter.size(), size_t(4));
        const Starter &s1 = w.starter[0];
        QCOMPARE(s1.id, 1);
        QCOMPARE(s1.art, StarterArt::Paar);
        QCOMPARE(QString::fromStdString(s1.partner.vorname), QString::fromUtf8("Jörg"));
        QCOMPARE(s1.partner.dtvId, std::string("DTV-1"));
        QCOMPARE(s1.partnerin.wdsfId, std::string("10002"));
        QCOMPARE(QString::fromStdString(s1.partnerin.nachname), QString::fromUtf8("Weiß-Öztürk"));
        QCOMPARE(s1.verein.nation, std::string("GER"));
        QCOMPARE(s1.globaleNummer, 101);
        QCOMPARE(s1.paarId, std::string("P-55"));
        QCOMPARE(w.starter[2].art, StarterArt::Einzel);
        QCOMPARE(w.starter[3].id, 7);
        QCOMPARE(w.starter[3].art, StarterArt::Team);
        QCOMPARE(w.starter[3].teamname, std::string("Formation Ost"));
        QCOMPARE(w.starter[3].kurzname, std::string("Ost"));
        QCOMPARE(w.starter[0].kurzname, std::string());
        QCOMPARE(w.starter[3].trainer, std::string("Alex Beispiel"));
        QCOMPARE(w.starter[3].musikthema, std::string("Tanz der Beispiele"));

        QCOMPARE(w.turniere.size(), size_t(2));
        const Turnier &t = w.turniere[0];
        QCOMPARE(t.id, 42);
        QCOMPARE(QString::fromStdString(t.wettbewerbsart), QString("Einzel"));
        QCOMPARE(QString::fromStdString(t.turnierart), QString("Standard"));
        QCOMPARE(t.taenze, v.turniere[0].taenze);
        QCOMPARE(t.datum, std::string("2026-12-19"));
        QCOMPARE(t.uhrzeit, std::string("14:30"));
        QCOMPARE(t.turnierNummer, std::string("123456"));
        QCOMPARE(t.kuerzel, std::string("HS"));
        QCOMPARE(t.zulassung, std::string("DTV offen"));
        QCOMPARE(t.flaecheId, 3);
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{11, 12, 13}));
        QCOMPARE(t.rollen.turnierleiterId, 1);
        QCOMPARE(t.rollen.beisitzerIds, std::vector<int>{5});
        QCOMPARE(t.rollen.protokollIds, (std::vector<int>{5, 1}));
        QCOMPARE(t.rollen.musikIds, (std::vector<int>{1, 5}));
        QCOMPARE(t.rollen.chairmanId, 1);

        QCOMPARE(t.meldungen.size(), size_t(4));
        QCOMPARE(t.meldungen[0].starterId, 1);
        QCOMPARE(t.meldungen[0].startnummer, 101);
        QCOMPARE(t.meldungen[0].anwesenheit, Anwesenheit::Anwesend);
        QCOMPARE(t.meldungen[0].gesetztFuerRunde, 2);
        QCOMPARE(t.meldungen[0].weltranglistenplatz, 17);
        QCOMPARE(t.meldungen[1].weltranglistenplatz, 0);
        QCOMPARE(t.weltranglisteStand, std::string("2026-12-01"));
        QVERIFY(t.wdsfZuordnung == v.turniere[0].wdsfZuordnung);
        QCOMPARE(t.meldungen[0].wdsfTeilnehmer, 501);
        QCOMPARE(t.meldungen[1].wdsfTeilnehmer, 0);
        QCOMPARE(t.wdsfNummer, std::string("65738"));
        QCOMPARE(t.meldungen[0].meldedatum, std::string("2026-11-30"));
        QCOMPARE(t.meldungen[1].status, Meldestatus::Nachgemeldet);
        QCOMPARE(t.meldungen[1].anwesenheit, Anwesenheit::FehltEntschuldigt);
        QCOMPARE(t.meldungen[2].status, Meldestatus::Abgemeldet);
        QCOMPARE(t.meldungen[2].anwesenheit, Anwesenheit::FehltUnentschuldigt);
        QCOMPARE(t.meldungen[3].starterId, 7);
        QCOMPARE(t.meldungen[3].status, Meldestatus::Regulaer);

        QCOMPARE(t.runden.size(), size_t(3));
        QCOMPARE(t.runden[0].art, Rundenart::Vorrunde);
        QCOMPARE(t.runden[1].art, Rundenart::Zwischenrunde);
        QCOMPARE(t.runden[2].art, Rundenart::Endrunde);
        QCOMPARE(t.runden[0].zuQualifizieren, 2);
        QCOMPARE(t.runden[1].zuQualifizieren, 1);
        QCOMPARE(t.runden[2].zuQualifizieren, 0);
        QCOMPARE(t.runden[0].startnummern, (std::vector<int>{101, 102, 103}));
        QCOMPARE(t.runden[0].eingabe, Eingabeweg::Digital);
        QCOMPARE(t.runden[2].eingabe, Eingabeweg::Papier);
        QCOMPARE(t.runden[1].taenze, std::vector<std::string>{"Tango"});
        QCOMPARE(t.runden[1].wertungsrichterIds, (std::vector<int>{12, 13}));
        QVERIFY(t.runden[0].taenze.empty());

        // wertungen[tanz][starter][wr]
        for (size_t r = 0; r < 3; ++r)
            QCOMPARE(t.runden[r].wertungen, v.turniere[0].runden[r].wertungen);

        QCOMPARE(w.turniere[1].id, 43);
        QVERIFY(w.turniere[1].runden.empty());
        QVERIFY(w.turniere[1].meldungen.empty());
    }

    // Platzierungsrunde zur Qualifikation (TSO I 21.3) und geloste WR-Gruppen der Stichrunde (G I 18.1)
    void stichrundeQualifikationUndGruppen()
    {
        Veranstaltung v;
        Turnier t;
        Stichrunde s;
        s.zweck = Stichrundenzweck::Qualifikation;
        s.startnummern = {7, 8};
        s.platzVon = 7;
        s.platzBis = 8;
        s.wrGruppen = {{"untere", {"TQ", "MM"}, {1, 2}}, {"obere", {"PS", "CP"}, {3, 4}}};
        s.gleichstandGruppe = "untere";
        t.stichrunden = {s};
        v.turniere = {t};
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        const Stichrunde &x = w.turniere.at(0).stichrunden.at(0);
        QCOMPARE(x.zweck, Stichrundenzweck::Qualifikation);
        QVERIFY(x.wrGruppen == s.wrGruppen);
        QCOMPARE(x.gleichstandGruppe, s.gleichstandGruppe);
    }
};

QTEST_APPLESS_MAIN(TstSpeicher)
#include "tst_speicher.moc"

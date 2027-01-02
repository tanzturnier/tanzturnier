// Abbildung der eigenen Daten auf die HeatDraw-Dokumente (src/heatdraw): je Dokumentart Beispiele, dazu Freigabe,
// Datenschutz und die Gültigkeit jedes Dokuments gegen das Schema.
#include "heatdrawbeispiele.h"

#include "heatdraw/heatdrawcodes.h"
#include "kern/ablauf.h"
#include "kern/kombiniert.h"
#include "kern/stichrunde.h"
#include "testregelwerk.h"

#include <QtTest>

using namespace tz;
using namespace tz::beispiel;
using namespace Qt::StringLiterals;

namespace {

const QString kT = u"/competitions/t7"_s;

QJsonObject starter(const QJsonObject &dokument, const QString &id)
{
    for (const auto &x : dokument["entries"].toArray())
        if (x.toObject()["entryId"] == id)
            return x.toObject();
    return {};
}

// „s101 advanced“, „s105 eliminated 5-6“, „s107 DNS“
QStringList zeilen(const QJsonObject &dokument)
{
    QStringList l;
    for (const auto &x : dokument["entries"].toArray()) {
        const QJsonObject o = x.toObject();
        QStringList t{o["entryId"].toString()};
        for (const char *f : {"outcome", "irm"})
            if (o.contains(QLatin1String(f)))
                t << o[QLatin1String(f)].toString();
        if (o.contains("rank"))
            t << QString::number(o["rank"].toInt()) + (o.contains("rankTo") ? u'-' + QString::number(o["rankTo"].toInt()) : QString());
        l << t.join(u' ');
    }
    return l;
}

Veranstaltung laufendes(int paare)
{
    Veranstaltung v = veranstaltung(paare);
    v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
    return v;
}

// Vorrunde mit acht, Endrunde mit vier Paaren, gewertet, aber nicht abgeschlossen.
Veranstaltung bisEndrunde()
{
    Veranstaltung v = laufendes(8);
    Turnier &t = v.turniere[0];
    t.runden = {runde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 4)};
    werte(t.runden[0], kVorrunde, kVorrunde);
    t.runden.push_back(runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0));
    werte(t.runden[1], kEndrunde, kEndrunde);
    return v;
}

} // namespace

class TstHeatdraw : public QObject {
    Q_OBJECT
private slots:
    void veranstaltungUndStarter()
    {
        const Veranstaltung v = veranstaltung(2);
        const HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        QCOMPARE(pfade(s), (QStringList{u""_s, kT}));
        const QJsonObject e = *inhalt(s, u""_s);
        QCOMPARE(e["name"], u"Winterpokal"_s);
        QCOMPARE(e["venue"], u"Stadthalle"_s);
        QCOMPARE(e["city"], u"Musterstadt"_s);
        QCOMPARE(e["organizer"], u"TSC Beispiel"_s);
        QCOMPARE(e["startDate"], u"2027-03-13"_s);
        QCOMPARE(e["endDate"], u"2027-03-14"_s);
        QCOMPARE(e["timeZone"], u"Europe/Berlin"_s);
        QCOMPARE(e["floors"].toArray(), (QJsonArray{QJsonObject{{"floorId", "f1"}, {"name", "A"}, {"hall", u"Großer Saal"_s}}}));
        const QJsonObject t = *inhalt(s, kT);
        QCOMPARE(t["title"], u"Hgr. C Standard"_s);
        QCOMPARE(t["disciplines"].toArray(), QJsonArray{"standard"});
        const QJsonObject p = starter(t, u"s101"_s);
        QCOMPARE(p["kind"], u"couple"_s);
        QCOMPARE(p["startNumber"].toInt(), 1);
        QCOMPARE(p["status"], u"registered"_s);
        QCOMPARE(p["nation"], u"GER"_s);
        QCOMPARE(p["persons"].toArray()[0].toObject(),
                 (QJsonObject{{"name", "Paul1 Probe"}, {"wdsfMin", "10001"}, {"nationalId", QJsonObject{{"federation", "DTV"}, {"number", "DE100001"}}}}));
        QVERIFY(!p["persons"].toArray()[1].toObject().contains("wdsfMin")); // leere Nummern fehlen ganz
    }

    void meldestaende()
    {
        Veranstaltung v = veranstaltung(5);
        auto &m = v.turniere[0].meldungen;
        m[0].anwesenheit = Anwesenheit::Anwesend;
        m[1].anwesenheit = Anwesenheit::FehltEntschuldigt;
        m[2].anwesenheit = Anwesenheit::FehltUnentschuldigt;
        m[3].status = Meldestatus::Abgemeldet;
        const HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        QStringList l;
        for (const auto &x : (*inhalt(s, kT))["entries"].toArray())
            l << x.toObject()["status"].toString();
        QCOMPARE(l, (QStringList{u"present"_s, u"excused"_s, u"no_show"_s, u"withdrawn"_s, u"registered"_s}));
    }

    void solo()
    {
        Veranstaltung v = veranstaltung(1);
        v.starter[0].art = StarterArt::Einzel;
        v.turniere[0].turnierart = "Latein";
        const HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        const QJsonObject e = starter(*inhalt(s, kT), u"s101"_s);
        QCOMPARE(e["kind"], u"single"_s);
        QCOMPARE(e["persons"].toArray().size(), 1);
        QCOMPARE((*inhalt(s, kT))["disciplines"].toArray(), QJsonArray{"latin"});
    }

    // Team: Namen der Mitglieder bleiben im Haus, nur die Kennungen gehen hinaus.
    void formation()
    {
        Veranstaltung v = veranstaltung(2);
        for (Starter &s : v.starter) {
            s.art = StarterArt::Team;
            s.teamname = "Formation " + std::to_string(s.id);
            s.trainer = "Geheimtrainer";
        }
        v.starter[0].aufstellung.resize(2);
        v.starter[0].aufstellung[0].person = {"Geheim", "Mitglied", "DE300001", ""};
        v.starter[0].aufstellung[1].person = {"Geheim", "Ohnenummer", "", ""};
        Turnier &t = v.turniere[0];
        t.wettbewerbsart = "Formation";
        t.turnierart = "Latein";
        t.taenze = {"Vortrag"};
        const HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        const QJsonObject e = starter(*inhalt(s, kT), u"s101"_s);
        QCOMPARE(e["kind"], u"team"_s);
        QCOMPARE(e["displayName"], u"Formation 101"_s);
        QCOMPARE(e["persons"].toArray(), (QJsonArray{QJsonObject{{"nationalId", QJsonObject{{"federation", "DTV"}, {"number", "DE300001"}}}}}));
        QCOMPARE(starter(*inhalt(s, kT), u"s102"_s)["persons"].toArray(), QJsonArray{QJsonObject()});
    }

    void rundenUndFreigabe()
    {
        Veranstaltung v = laufendes(8);
        Turnier &t = v.turniere[0];
        t.runden = {runde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 4)};
        t.runden[0].auslosung.gruppen = {{{1, 2, 3, 4}, {5, 6, 7, 8}}, {{1, 3, 5, 7}, {2, 4, 6, 8}}};
        HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        QJsonObject r = *inhalt(s, kT + u"/rounds/r1"_s);
        QCOMPARE(r["code"], u"1"_s);
        QCOMPARE(r["kind"], u"recall"_s);
        QVERIFY(r["status"] != u"official"_s);
        QCOMPARE(r["dances"].toArray(), (QJsonArray{QJsonObject{{"code", "waltz"}}, QJsonObject{{"code", "tango"}}}));
        QCOMPARE(r["heats"].toArray().size(), 4);
        QCOMPARE(r["heats"].toArray()[2].toObject(),
                 (QJsonObject{{"dance", "tango"}, {"number", 1}, {"floorId", "f1"}, {"entryIds", QJsonArray{"s101", "s103", "s105", "s107"}}}));

        // Gewertet, aber nicht freigegeben: kein Ergebnis und keine Änderung, die es verrät.
        werte(t.runden[0], kVorrunde, kVorrunde);
        s = heatdrawDokumente(v, kUmfeld);
        r = *inhalt(s, kT + u"/rounds/r1"_s);
        QVERIFY(r["status"] != u"official"_s);
        for (const QString &z : zeilen(r))
            QVERIFY2(!z.contains(u' '), qPrintable(z));

        t.runden.push_back(runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0)); // nächste Runde angelegt = freigegeben
        s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        r = *inhalt(s, kT + u"/rounds/r1"_s);
        QCOMPARE(r["status"], u"official"_s);
        QCOMPARE(zeilen(r), (QStringList{u"s101 advanced"_s, u"s102 advanced"_s, u"s103 advanced"_s, u"s104 advanced"_s, u"s105 eliminated 5-6"_s,
                                         u"s106 eliminated 5-6"_s, u"s107 eliminated 7-8"_s, u"s108 eliminated 7-8"_s}));
        const QJsonObject f = *inhalt(s, kT + u"/rounds/r2"_s);
        QCOMPARE(f["code"], u"F"_s);
        QCOMPARE(f["kind"], u"final"_s);
        QVERIFY(f["sequence"].toInt() > r["sequence"].toInt());
        QCOMPARE(f["heats"].toArray().size(), 1); // gleiche Einteilung in beiden Tänzen: einmal, ohne Tanz
        QVERIFY(!f["heats"].toArray()[0].toObject().contains("dance"));
    }

    void endergebnisErstNachAbschluss()
    {
        Veranstaltung v = bisEndrunde();
        HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        QVERIFY(!inhalt(s, kT + u"/result"_s)); // gewertet, aber das Turnier läuft noch
        QCOMPARE(zeilen(*inhalt(s, kT + u"/rounds/r2"_s)), (QStringList{u"s101"_s, u"s102"_s, u"s103"_s, u"s104"_s}));
        schliesseTurnierAb(v.turniere[0], "2027-03-13T18:30");
        s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        const QJsonObject e = *inhalt(s, kT + u"/result"_s);
        QCOMPARE(e["status"], u"official"_s);
        QCOMPARE(zeilen(e), (QStringList{u"s101 1"_s, u"s102 2"_s, u"s103 3"_s, u"s104 4"_s, u"s105 5-6"_s, u"s106 5-6"_s, u"s107 7-8"_s, u"s108 7-8"_s}));
    }

    void hoffnungsrunde()
    {
        Veranstaltung v = laufendes(8);
        Turnier &t = v.turniere[0];
        t.runden = {runde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 4)};
        werte(t.runden[0], kVorrunde, kVorrunde);
        t.runden.push_back(runde(Rundenart::Zwischenrunde, {5, 6, 7, 8}, 1));
        werte(t.runden[1], {{1, 1, 1}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}}, {{1, 1, 1}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}});
        t.runden.push_back(runde(Rundenart::Endrunde, {1, 2, 3, 4, 5}, 0));
        const HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        const QJsonObject r = *inhalt(s, kT + u"/rounds/r2"_s);
        QCOMPARE(r["code"], u"R"_s);
        QCOMPARE(r["kind"], u"redance"_s);
        QCOMPARE(r["name"].toObject()["de"], u"Hoffnungsrunde"_s);
        QCOMPARE(zeilen(*inhalt(s, kT + u"/rounds/r1"_s)).mid(3, 2), (QStringList{u"s104 advanced"_s, u"s105 redance"_s}));
        QCOMPARE(zeilen(r), (QStringList{u"s105 advanced"_s, u"s106 eliminated 6-8"_s, u"s107 eliminated 6-8"_s, u"s108 eliminated 6-8"_s}));
    }

    // Ausgefallenes Paar: nur das Kürzel, nie der Grund (prüft fehler()).
    void ausgefallenesPaar()
    {
        Veranstaltung v = bisEndrunde();
        Turnier &t = v.turniere[0];
        t.runden[0].ausfaelle = {ausfall(7, Ausfallart::Verletzung, 1), ausfall(8, Ausfallart::NichtAngetreten)};
        const HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        const QJsonObject r = *inhalt(s, kT + u"/rounds/r1"_s);
        QCOMPARE(starter(r, u"s107"_s)["irm"], u"DNF"_s);
        QCOMPARE(starter(r, u"s108"_s)["irm"], u"DNS"_s);
    }

    // Jedes der beiden Turniere ist für sich vollständig, mit eigenen Startern und eigenem Platz.
    void gemeinsamGetanzt()
    {
        Veranstaltung v = veranstaltung(3);
        v.turniere.push_back(v.turniere[0]);
        v.turniere[1].id = 9;
        v.turniere[1].titel = "Hgr. II C Standard";
        v.turniere[0].meldungen.resize(1);
        v.turniere[1].meldungen.erase(v.turniere[1].meldungen.begin());
        const std::string f = kombiniere(v, 7, 9, "Verband", "2027-03-01");
        QVERIFY2(f.empty(), f.c_str());
        Turnier &t = v.turniere[0];
        t.runden = {runde(Rundenart::Endrunde, {1, 2, 3}, 0)};
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        werte(t.runden[0], {{2, 2, 2}, {1, 1, 1}, {3, 3, 3}}, {{2, 2, 2}, {1, 1, 1}, {3, 3, 3}});
        schliesseTurnierAb(t, "2027-03-13T18:30");
        const HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        const QString z = u"/competitions/t9"_s;
        QCOMPARE(pfade(s), (QStringList{u""_s, kT, kT + u"/rounds/r1"_s, kT + u"/result"_s, z, z + u"/rounds/r1"_s, z + u"/result"_s}));
        QCOMPARE((*inhalt(s, z))["title"], u"Hgr. II C Standard"_s);
        QCOMPARE(zeilen(*inhalt(s, kT)), QStringList{u"s101"_s});
        QCOMPARE(zeilen(*inhalt(s, z)), (QStringList{u"s102"_s, u"s103"_s}));
        QCOMPARE((*inhalt(s, z + u"/rounds/r1"_s))["heats"].toArray()[0].toObject()["entryIds"].toArray(), (QJsonArray{"s102", "s103"}));
        QCOMPARE(zeilen(*inhalt(s, kT + u"/result"_s)), QStringList{u"s101 1"_s});
        QCOMPARE(zeilen(*inhalt(s, z + u"/result"_s)), (QStringList{u"s102 1"_s, u"s103 2"_s}));
    }

    void zeitplanMitLaufendemTanz()
    {
        Veranstaltung v = laufendes(4);
        Turnier &t = v.turniere[0];
        t.runden = {runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0)};
        const auto block = [&](Positionsart art, const char *titel, int tanz, int dauer) {
            Zeitplanposition p;
            p.art = art;
            p.titel = titel;
            p.dauer = dauer;
            if (art != Positionsart::FreierBlock) {
                p.turnierId = 7;
                p.runde = "endrunde";
                p.tanz = tanz;
            }
            fuegePositionEin(v, p, "2027-03-13", 1, 0);
        };
        block(Positionsart::FreierBlock, "Stellprobe", -1, 1200);
        block(Positionsart::Tanz, "", 0, 300);
        block(Positionsart::Tanz, "", 1, 300);
        block(Positionsart::Siegerehrung, "", -1, 600);
        v.zeitplan.tage[0].beginn = "10:00";
        QVERIFY(!inhalt(heatdrawDokumente(v, kUmfeld), u"/schedule"_s)); // Entwurf bleibt im Haus
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        QJsonArray l = (*inhalt(s, u"/schedule"_s))["items"].toArray();
        QCOMPARE(l.size(), 4);
        QCOMPARE(l.at(0)["kind"], u"rehearsal"_s);
        QCOMPARE(l.at(0)["text"]["de"], u"Stellprobe"_s);
        QCOMPARE(l.at(0)["plannedStart"], u"2027-03-13T10:00:00+01:00"_s);
        QCOMPARE(l.at(0)["expectedMinutes"].toInt(), 20);
        QCOMPARE(l.at(1)["kind"], u"round"_s);
        QCOMPARE(l.at(1)["roundId"], u"r1"_s);
        QCOMPARE(l.at(1)["dances"].toArray(), QJsonArray{"waltz"});
        QCOMPARE(l.at(1)["state"], u"upcoming"_s);
        QCOMPARE(l.at(3)["kind"], u"award_ceremony"_s);
        QCOMPARE(l.at(3)["competitionId"], u"t7"_s);

        const QString r = kT + u"/rounds/r1"_s;
        QVERIFY(!inhalt(s, r)->contains("current"));
        const int walzer = v.zeitplan.tage[0].positionen[1].id, tango = v.zeitplan.tage[0].positionen[2].id;
        QVERIFY(startePosition(v, walzer, "2027-03-13T10:08:00"));
        s = heatdrawDokumente(v, kUmfeld); // 10:10
        QCOMPARE(fehler(s), QString());
        QCOMPARE((*inhalt(s, r))["current"].toObject(), (QJsonObject{{"dance", "waltz"}, {"heats", QJsonArray{1}}}));
        l = (*inhalt(s, u"/schedule"_s))["items"].toArray();
        QCOMPARE(l.at(1)["state"], u"running"_s);
        QCOMPARE(l.at(1)["actualStart"], u"2027-03-13T10:08:00+01:00"_s);
        QVERIFY(l.at(2).toObject().contains("estimatedStart"));
        QVERIFY(startePosition(v, tango, "2027-03-13T10:10:00"));
        QCOMPARE((*inhalt(heatdrawDokumente(v, kUmfeld), r))["current"]["dance"], u"tango"_s);
        // Nach der geplanten Dauer ist nicht mehr sicher, was getanzt wird.
        QVERIFY(!inhalt(heatdrawDokumente(v, {u"2027-03-13T10:16:00"_s, kUmfeld.zeitzone}), r)->contains("current"));
        // Mehrere Gruppen: Welche tanzt, weiß das Programm nicht.
        t.runden[0].auslosung.gruppen = {{{1, 2}, {3, 4}}};
        QVERIFY(!inhalt(heatdrawDokumente(v, kUmfeld), r)->contains("current"));
    }

    void testkennzeichen()
    {
        Veranstaltung v = veranstaltung(2);
        QVERIFY(!inhalt(heatdrawDokumente(v, kUmfeld), {})->contains("test"));
        v.heatdraw.test = true;
        const HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        QCOMPARE((*inhalt(s, {}))["test"], QJsonValue(true));
    }

    // Nur mit eigenem Schalter, ohne Namen, und wer keine Nummer hat, fehlt überall.
    void offizielle()
    {
        Veranstaltung v = veranstaltung(4);
        mitOffiziellen(v);
        v.heatdraw.offizielle = false;
        for (const HeatdrawDokument &d : heatdrawDokumente(v, kUmfeld).dokumente)
            QVERIFY(!QJsonDocument(d.inhalt).toJson().contains("official"));
        v.heatdraw.offizielle = true;
        const HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString()); // auch: kein Name
        const auto dtv = [](const char *nr) { return QJsonObject{{"federation", "DTV"}, {"number", nr}}; };
        QCOMPARE((*inhalt(s, {}))["officials"].toArray(),
                 (QJsonArray{QJsonObject{{"officialId", "w1"}, {"wdsfMin", "90001"}, {"nationalId", dtv("DE90001")}},
                             QJsonObject{{"officialId", "w3"}, {"nationalId", dtv("DE90003")}},
                             QJsonObject{{"officialId", "o1"}, {"nationalId", dtv("DE90011")}}}));
        QCOMPARE((*inhalt(s, kT))["officials"].toArray(),
                 (QJsonArray{QJsonObject{{"officialId", "w1"}, {"role", "adjudicator"}, {"letter", "A"}},
                             QJsonObject{{"officialId", "w3"}, {"role", "adjudicator"}, {"letter", "C"}},
                             QJsonObject{{"officialId", "o1"}, {"role", "competition_director"}},
                             QJsonObject{{"officialId", "w1"}, {"role", "scrutineer"}}}));
    }

    // Ersatz nach der Vorrunde: Am Turnier stehen beide, an jeder Runde, wer wirklich wertet.
    void offizielleBeiWechselndemGericht()
    {
        Veranstaltung v = bisEndrunde();
        mitOffiziellen(v);
        Wertungsrichter ersatz;
        ersatz.id = 4;
        ersatz.kennung = "D";
        ersatz.verbandsId = "DE90004";
        v.wertungsrichter.push_back(ersatz);
        for (const char *kennung : {"vorrunde", "endrunde", ""}) {
            Zeitplanposition p;
            p.art = *kennung ? Positionsart::Runde : Positionsart::Siegerehrung;
            p.turnierId = 7;
            p.runde = kennung;
            p.dauer = 600;
            fuegePositionEin(v, p, "2027-03-13", 1, 0);
        }
        v.zeitplan.tage[0].beginn = "10:00";
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        const auto dabei = [&] {
            const HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
            QStringList l{fehler(s)};
            for (const auto &x : (*inhalt(s, u"/schedule"_s))["items"].toArray()) {
                QStringList ids;
                for (const auto &id : x[u"officialIds"].toArray())
                    ids << id.toString();
                l << ids.join(u' ');
            }
            return l;
        };
        QCOMPARE(dabei(), (QStringList{{}, {}, {}, u"o1"_s})); // überall dasselbe Gericht: gilt für alle
        v.turniere[0].runden[0].wertungsrichterIds = {1, 2, 3};
        v.turniere[0].wertungsrichterIds = {1, 2, 4};
        QCOMPARE(dabei(), (QStringList{{}, u"w1 w3 o1"_s, u"w1 w4 o1"_s, u"o1"_s}));
        QCOMPARE((*inhalt(heatdrawDokumente(v, kUmfeld), kT))["officials"].toArray().size(), 5);
    }

    void rundeVorDerAnlage()
    {
        Veranstaltung v = veranstaltung(4);
        Zeitplanposition p;
        p.art = Positionsart::Runde;
        p.turnierId = 7;
        p.runde = "endrunde";
        p.dauer = 600;
        fuegePositionEin(v, p, "2027-03-13", 1, 0);
        v.zeitplan.tage[0].beginn = "10:00";
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        const HeatdrawSatz s = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(fehler(s), QString());
        const QJsonObject x = (*inhalt(s, u"/schedule"_s))["items"].toArray().at(0).toObject();
        QCOMPARE(x["roundCode"], u"F"_s);
        QVERIFY(!x.contains("roundId"));
    }

    void codes()
    {
        QCOMPARE(heatdrawSchluessel(u"Cha-Cha-Cha"_s), u"cha_cha_cha"_s);
        QCOMPARE(heatdrawSchluessel(u"Kür für Große"_s), u"kuer_fuer_grosse"_s);
        QCOMPARE(heatdrawSchluessel(u"2. Tanz"_s), u"x_2_tanz"_s);
        QCOMPARE(heatdrawSchluessel(u"?"_s), u"x"_s);
        const auto t = heatdrawTaenze({"Tango", "Tango", "Slowfox", "Gesellschaftstanz"});
        QCOMPARE(t[0].code, u"tango"_s);
        QVERIFY(t[0].de.isEmpty());
        QCOMPARE(t[1].code, u"tango_2"_s);
        QCOMPARE(t[2].code, u"slow_foxtrot"_s);
        QVERIFY(!t[3].de.isEmpty());
        Turnier x;
        for (const auto &[art, soll] : {std::pair{"Standard (5 Paare)", "standard"}, std::pair{"Kombination", "standard latin"}, std::pair{"JMC", "jmc"}}) {
            x.turnierart = art;
            QCOMPARE(heatdrawDisziplinen(x).join(u' '), QString::fromLatin1(soll));
        }
        x.turnierart = "Latein";
        x.wettbewerbsart = "ShowDance";
        QCOMPARE(heatdrawDisziplinen(x), QStringList{u"showdance_latin"_s});
    }

    void hindernisseUndLaengen()
    {
        Veranstaltung v = veranstaltung(1);
        QCOMPARE(heatdrawDokumente(v, {kUmfeld.jetzt, u"gibt/es/nicht"_s}).hindernis, HeatdrawHindernis::OhneZeitzone);
        v.titel = std::string(500, 'x');
        v.turniere[0].titel = std::string(500, 'y');
        v.starter[0].verein.name = std::string(500, 'z');
        v.starter[0].verein.nation = "Deutschland";
        QCOMPARE(fehler(heatdrawDokumente(v, kUmfeld)), QString());
        v.datumVon.clear();
        v.datumBis.clear();
        QCOMPARE((*inhalt(heatdrawDokumente(v, kUmfeld), u""_s))["startDate"], u"2027-03-13"_s); // vom Turnier
        v.turniere[0].datum.clear();
        QCOMPARE(heatdrawDokumente(v, kUmfeld).hindernis, HeatdrawHindernis::OhneDatum);
    }

    // Gleiches Modell, gleiche Prüfsummen; eine Änderung trifft nur ihr Dokument.
    void pruefsummen()
    {
        Veranstaltung v = bisEndrunde();
        const HeatdrawSatz a = heatdrawDokumente(v, kUmfeld);
        QCOMPARE(heatdrawDokumente(v, kUmfeld).dokumente[1].pruefsumme, a.dokumente[1].pruefsumme);
        v.turniere[0].meldungen[0].anwesenheit = Anwesenheit::Anwesend;
        const HeatdrawSatz b = heatdrawDokumente(v, kUmfeld);
        QStringList anders;
        for (std::size_t i = 0; i < a.dokumente.size(); ++i)
            if (a.dokumente[i].pruefsumme != b.dokumente[i].pruefsumme)
                anders << a.dokumente[i].pfad;
        QCOMPARE(anders, QStringList{kT});
    }
};

QTEST_GUILESS_MAIN(TstHeatdraw)
#include "tst_heatdraw.moc"

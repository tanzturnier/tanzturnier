// Formation und Solo-Formation (DTV-TSO 2027 Teil G I/G II) über den geführten
// Ablauf mit der mitgelieferten Regeldatei: Mehrheit der Kreuze, Großes und
// Kleines Finale, Zwischenrunde, Startfolge und WR-Gruppen je Runde,
// Gleichstand über die unteren Wertungsrichter, Stichrunden, Platzziffern.
// Erwartete Plätze sind von Hand gerechnet.
#include "daten/speicher.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "testregelwerk.h"

#include <QtTest>

using namespace tz;

namespace {

Turnier turnier(int starter, int wr, const std::string &form = "LT", const std::string &art = "Formation")
{
    Turnier t;
    t.wettbewerbsart = art;
    t.turnierform = form;
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "Regionalliga";
    t.taenze = {"Vortrag"};
    for (int i = 1; i <= wr; ++i)
        t.wertungsrichterIds.push_back(i);
    for (int i = 1; i <= starter; ++i) {
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    return t;
}

// Je Starter so viele Kreuze wie angegeben, die ersten Spalten zuerst.
void kreuze(Runde &r, const std::vector<int> &summen)
{
    for (std::size_t s = 0; s < summen.size(); ++s)
        for (std::size_t w = 0; w < r.wertungen[0][s].size(); ++w)
            r.wertungen[0][s][w] = static_cast<int>(w) < summen[s] ? 1 : 0;
}

Platzbereich platz(const Turnier &t, int nr)
{
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, tso("2027")).zeilen)
        if (z.startnummer == nr)
            return z.platz;
    return {};
}

int zahlMitMehrheit(const Schnittanalyse &a) { return a.vorschlag < 0 ? 0 : a.optionen[static_cast<std::size_t>(a.vorschlag)].paare; }

} // namespace

class TstFormation : public QObject
{
    Q_OBJECT

private slots:
    void ablaeufeAusfuehrbar()
    {
        for (const char *art : {"Formation", "Solo-Formation"})
            for (const char *form : {"LT", "LT1", "AT", "AT1", "DM", "EL"}) {
                const Turnier t = turnier(8, 6, form, art);
                const Ablaufbezug b = ablaufDesTurniers(t, tso("2027"));
                std::string g;
                for (const auto &x : b.sperrgruende)
                    g += x + "\n";
                QVERIFY2(b.ausfuehrbar() && !b.implizit, (std::string(art) + " " + form + ": " + g).c_str());
            }
        // Einzel in derselben Datei läuft wie bisher.
        QVERIFY(ablaufDesTurniers(turnier(8, 5, "OT", "Einzel"), tso("2027")).implizit);
    }

    void kreuzvorgabe_data()
    {
        QTest::addColumn<int>("starter");
        QTest::addColumn<QString>("form");
        QTest::addColumn<int>("soll");
        QTest::newRow("6") << 6 << "LT" << 4;
        QTest::newRow("7") << 7 << "LT" << 5;    // 4,67
        QTest::newRow("8") << 8 << "LT" << 5;    // 5,33
        QTest::newRow("11") << 11 << "LT" << 7;  // 7,33
        QTest::newRow("12") << 12 << "LT" << 8;
        QTest::newRow("DM") << 8 << "DM" << 6;
        QTest::newRow("DM mit 6: gleich Zwischenrunde") << 6 << "DM" << 4;
    }
    void kreuzvorgabe()
    {
        QFETCH(int, starter);
        QFETCH(QString, form);
        QFETCH(int, soll);
        Turnier t = turnier(starter, 6, form.toStdString());
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, tso("2027"), &f), f.c_str());
        QCOMPARE(t.runden.front().zuQualifizieren, soll);
        QVERIFY(t.runden.front().einzelvortrag);
        QCOMPARE(t.runden.front().wrGruppen.size(), std::size_t(2));
    }

    void fuenfStarterTanzenDasFinale()
    {
        Turnier t = turnier(5, 6);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, tso("2027"), &f), f.c_str());
        QCOMPARE(t.runden.size(), std::size_t(1));
        QVERIFY(istPlatzierungsrunde(t.runden[0]));
        QCOMPARE(rundenName(t, 0), std::string("Großes Finale"));
        QCOMPARE(auswertungskennung(t.runden[0]), std::string("majoritaet@1"));
    }

    // 8 Starter: fünf mit Mehrheit ins Große Finale, drei ins Kleine (G I 15.3.3).
    void grossesUndKleinesFinale()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(8, 6);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, rw, &f), f.c_str());
        kreuze(t.runden[0], {6, 6, 5, 4, 4, 3, 1, 1});
        const Schnittanalyse a = schnittanalyse(t, 0, rw);
        QCOMPARE(zahlMitMehrheit(a), 5);
        QCOMPARE(a.optionen[static_cast<std::size_t>(a.vorschlag)].zulaessigkeit, Zulaessigkeit::Pflicht);
        QVERIFY2(legeNaechsteRundeAn(t, 0, 5, Rundenart::Endrunde, rw, &f), f.c_str());
        QCOMPARE(t.runden.size(), std::size_t(3));
        QCOMPARE(rundenName(t, 1), std::string("Kleines Finale")); // zuerst getanzt
        QCOMPARE(rundenName(t, 2), std::string("Großes Finale"));
        QCOMPARE(t.runden[1].startnummern, (std::vector<int>{6, 7, 8}));
        QCOMPARE(t.runden[2].startnummern, (std::vector<int>{1, 2, 3, 4, 5}));
        QVERIFY(!folgerundeWeichtAb(t, 0, 5, rw));
        // Kreuz nachgetragen: Nr. 6 hat jetzt die Mehrheit, das Feld weicht ab.
        kreuze(t.runden[0], {6, 6, 5, 4, 4, 4, 1, 1});
        QVERIFY(folgerundeWeichtAb(t, 0, 6, rw));
        kreuze(t.runden[0], {6, 6, 5, 4, 4, 3, 1, 1});

        t.runden[1].wertungen = {{{2, 2, 2, 2, 1, 1}, {1, 1, 1, 1, 2, 2}, {3, 3, 3, 3, 3, 3}}};
        QCOMPARE(platz(t, 7), (Platzbereich{6, 6}));
        QCOMPARE(platz(t, 6), (Platzbereich{7, 7}));
        QCOMPARE(platz(t, 8), (Platzbereich{8, 8}));
        t.runden[2].wertungen = {{{1, 1, 1, 1, 1, 1}, {2, 2, 2, 2, 2, 2}, {3, 3, 3, 3, 3, 3}, {4, 4, 4, 4, 4, 4}, {5, 5, 5, 5, 5, 5}}};
        QCOMPARE(platz(t, 1), (Platzbereich{1, 1}));
        QCOMPARE(platz(t, 5), (Platzbereich{5, 5}));
        QCOMPARE(platz(t, 7), (Platzbereich{6, 6}));

        // Navigation: Kleines Finale → Großes Finale → Ende und zurück.
        t.ablauf.runde = 1;
        t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
        schrittWeiter(t);
        QCOMPARE(t.ablauf.runde, 2);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Rundenermittlung);
        schrittZurueck(t);
        QCOMPARE(t.ablauf.runde, 1);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Endrundenergebnis);
        schrittZurueck(t);
        schrittZurueck(t);
        schrittZurueck(t);
        QCOMPARE(t.ablauf.runde, 0);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Qualifikation);
    }

    // Zu wenige mit Mehrheit: aufgefüllt bis zur Hälfte (G I 15.3.1), kein Schnitt durch Gleichstand.
    void auffuellenNachKreuzsumme()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(8, 6);
        QVERIFY(legeErsteRundeAn(t, true, rw));
        kreuze(t.runden[0], {6, 6, 6, 3, 3, 3, 2, 1});
        const Schnittanalyse a = schnittanalyse(t, 0, rw);
        QCOMPARE(zahlMitMehrheit(a), 6); // 4 wäre die Hälfte, Nr. 4–6 sind gleich
        QCOMPARE(a.optionen.front().paare, 3);
        QCOMPARE(a.optionen.front().zulaessigkeit, Zulaessigkeit::Unzulaessig);
    }

    // Mehr als 7 mit Mehrheit: Zwischenrunde, danach höchstens 6 (15.3.4, 15.3.5).
    void zwischenrunde()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(11, 6);
        QVERIFY(legeErsteRundeAn(t, true, rw));
        kreuze(t.runden[0], {6, 6, 5, 5, 4, 4, 4, 4, 2, 1, 1});
        QCOMPARE(zahlMitMehrheit(schnittanalyse(t, 0, rw)), 8);
        std::string f;
        QVERIFY2(legeNaechsteRundeAn(t, 0, 8, Rundenart::Zwischenrunde, rw, &f), f.c_str());
        QCOMPARE(t.runden.size(), std::size_t(2));
        QCOMPARE(rundenName(t, 1), std::string("Zwischenrunde"));
        QCOMPARE(t.runden[1].zuQualifizieren, 5); // zwei Drittel von 8
        kreuze(t.runden[1], {6, 6, 6, 5, 5, 4, 4, 1});
        const Schnittanalyse a = schnittanalyse(t, 1, rw);
        QCOMPARE(zahlMitMehrheit(a), 5); // 7 mit Mehrheit, höchstens 6, Nr. 6 und 7 gleich
        QVERIFY2(legeNaechsteRundeAn(t, 1, 5, Rundenart::Endrunde, rw, &f), f.c_str());
        QCOMPARE(t.runden.size(), std::size_t(3));
        QCOMPARE(rundenName(t, 2), std::string("Endrunde"));
        QCOMPARE(platz(t, 6), (Platzbereich{6, 7}));
        QCOMPARE(platz(t, 8), (Platzbereich{8, 8}));
        QCOMPARE(platz(t, 9), (Platzbereich{9, 9}));
        QCOMPARE(platz(t, 10), (Platzbereich{10, 11}));
    }

    void losungen()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(4, 6);
        QVERIFY(legeErsteRundeAn(t, true, rw));
        QVERIFY(startfolge(t, t.runden[0]).empty());
        QVERIFY(!wrGruppenHindernis(t, t.runden[0]).empty());
        loseStartfolge(t, 0, 4711, "2027-03-06T18:00:00");
        std::vector<int> l = startfolge(t, t.runden[0]);
        std::sort(l.begin(), l.end());
        QCOMPARE(l, (std::vector<int>{1, 2, 3, 4}));
        loseWrGruppen(t, 0, 4711);
        QCOMPARE(wrGruppenHindernis(t, t.runden[0]), std::string());
        QCOMPARE(t.runden[0].wrGruppen[0].wertungsrichterIds.size(), std::size_t(3));
        QCOMPARE(gebieteText(t.runden[0].wrGruppen[0]), std::string("TQ/MM"));

        // Speichern und Laden
        Veranstaltung v, w;
        v.turniere = {t};
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        const Runde &r = w.turniere.at(0).runden.at(0);
        QCOMPARE(r.bezeichnung, std::string("Großes Finale"));
        QVERIFY(r.einzelvortrag);
        QCOMPARE(r.auswertung, std::string("majoritaet@1"));
        QCOMPARE(r.gleichstandGruppe, std::string("untere"));
        QCOMPARE(r.wrGruppen.size(), std::size_t(2));
        QCOMPARE(r.wrGruppen[1].gebiete, (std::vector<std::string>{"TS", "CP"}));
        QCOMPARE(r.wrGruppen[1].wertungsrichterIds, t.runden[0].wrGruppen[1].wertungsrichterIds);
    }

    // 19.3: gleich nach Regeln 5–8, die unteren Wertungsrichter entscheiden.
    void gleichstandUntereWr()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(3, 6);
        QVERIFY(legeErsteRundeAn(t, true, rw));
        Runde &r = t.runden[0];
        r.wertungen = {{{1, 1, 2, 2, 2, 1}, {2, 2, 1, 1, 1, 2}, {3, 3, 3, 3, 3, 3}}};
        // ungelost: geteilt, mit Hinweis
        QCOMPARE(platz(t, 1), (Platzbereich{1, 2}));
        r.wrGruppen[0].wertungsrichterIds = {1, 2, 3}; // Nr. 1: 1 1 2, Nr. 2: 2 2 1
        r.wrGruppen[1].wertungsrichterIds = {4, 5, 6};
        QCOMPARE(platz(t, 1), (Platzbereich{1, 1}));
        QCOMPARE(platz(t, 2), (Platzbereich{2, 2}));
        r.wrGruppen[0].wertungsrichterIds = {3, 4, 5}; // Nr. 1: 2 2 2, Nr. 2: 1 1 1
        r.wrGruppen[1].wertungsrichterIds = {1, 2, 6};
        QCOMPARE(platz(t, 2), (Platzbereich{1, 1}));
        QCOMPARE(werteEndrundeImTurnier(t, t.runden[0]).ergebnis.tanzplaetze[0], (std::vector<double>{2, 1, 3}));
    }

    // 17.6: Mehrheit der unteren Wertungsrichter, nicht des ganzen Gerichts.
    void liftNurUntereWr()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(3, 6);
        QVERIFY(legeErsteRundeAn(t, true, rw));
        Runde &r = t.runden[0];
        r.wertungen = {{{1, 1, 1, 1, 1, 1}, {2, 2, 2, 2, 2, 2}, {3, 3, 3, 3, 3, 3}}};
        r.wrGruppen[0].wertungsrichterIds = {1, 2, 3};
        r.wrGruppen[1].wertungsrichterIds = {4, 5, 6};
        r.lifts = {{1, "Vortrag", 1}, {1, "Vortrag", 2}};
        auto dq = [&] {
            for (const auto &h : werteEndrundeImTurnier(t, t.runden[0]).hinweise)
                if (h.find("17.6") != std::string::npos)
                    return true;
            return false;
        };
        QVERIFY(dq());
        r.lifts = {{1, "Vortrag", 4}, {1, "Vortrag", 5}, {1, "Vortrag", 6}};
        QVERIFY(!dq());
    }

    void stichrunden()
    {
        const Regelwerk &rw = tso("2027");
        QCOMPARE(stichrundenplaetze(turnier(3, 6, "LT"), rw).von, 0);
        QCOMPARE(stichrundenplaetze(turnier(3, 6, "EL"), rw).von, 0);
        QCOMPARE(stichrundenplaetze(turnier(3, 6, "DM"), rw).bis, 2);
        QCOMPARE(stichrundenplaetze(turnier(3, 6, "AT"), rw).bis, 4);
        QCOMPARE(stichrundenplaetze(turnier(3, 5, "OT", "Einzel"), rw).bis, 1);
        // Aufstieg: Gleichstand um Platz 2, auch bei den unteren WR gleich
        Turnier t = turnier(4, 6, "AT");
        QVERIFY(legeErsteRundeAn(t, true, rw));
        Runde &r = t.runden[0];
        r.wrGruppen[0].wertungsrichterIds = {1, 2, 3};
        r.wrGruppen[1].wertungsrichterIds = {4, 5, 6};
        r.wertungen = {{{1, 1, 1, 1, 1, 1}, {2, 3, 4, 2, 3, 4}, {4, 2, 3, 4, 2, 3}, {3, 4, 2, 3, 4, 2}}};
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, rw);
        QVERIFY2(a.moeglich, a.grund.c_str());
        QCOMPARE(a.platz, (Platzbereich{2, 4}));
        QCOMPARE(a.startnummern, (std::vector<int>{2, 3, 4}));
        std::string f;
        QVERIFY2(legeStichrundeAn(t, a, "2027-03-06T21:00:00", "Turnierleiter", rw, &f), f.c_str());
        QCOMPARE(stichrundenName(t.stichrunden[0]), std::string("Stichrunde um Platz 2"));
        t.stichrunden[0].wertungen = {{{2, 2, 2, 2, 2, 2}, {1, 1, 1, 1, 1, 1}, {3, 3, 3, 3, 3, 3}}};
        QVERIFY(!stichrundeUmPlatzEins(t, rw).moeglich);
        QCOMPARE(platz(t, 3), (Platzbereich{2, 2}));
        QCOMPARE(platz(t, 2), (Platzbereich{3, 3}));
        QCOMPARE(platz(t, 4), (Platzbereich{4, 4}));
        QCOMPARE(platz(t, 1), (Platzbereich{1, 1}));
    }

    // Ausfall in der Vorrunde: kein Kleines Finale mehr (G I 20.4).
    void ausfallTanztNichtWeiter()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(8, 6);
        QVERIFY(legeErsteRundeAn(t, true, rw));
        kreuze(t.runden[0], {6, 6, 5, 4, 4, 0, 1, 2});
        Rundenausfall a;
        a.startnummer = 6;
        a.art = Ausfallart::Aufgabe;
        t.runden[0].ausfaelle = {a};
        std::string f;
        QVERIFY2(legeNaechsteRundeAn(t, 0, 5, Rundenart::Endrunde, rw, &f), f.c_str());
        QCOMPARE(t.runden[1].startnummern, (std::vector<int>{7, 8}));
    }

    void platzziffernLiga()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(5, 6);
        t.meldungen[4].anwesenheit = Anwesenheit::FehltUnentschuldigt;
        QVERIFY(legeErsteRundeAn(t, true, rw));
        QCOMPARE(t.runden[0].startnummern.size(), std::size_t(4));
        QVERIFY(platzziffern(t, rw).empty());
        Runde &r = t.runden[0];
        r.wrGruppen[0].wertungsrichterIds = {1, 3, 5}; // auch dort gleich
        r.wrGruppen[1].wertungsrichterIds = {2, 4, 6};
        r.wertungen = {{{1, 1, 1, 1, 1, 1}, {2, 2, 2, 2, 2, 2}, {3, 3, 4, 4, 3, 4}, {4, 4, 3, 3, 4, 3}}};
        r.wrGruppen[0].wertungsrichterIds = {1, 2, 3}; // 3 3 4 gegen 4 4 3
        r.wrGruppen[1].wertungsrichterIds = {4, 5, 6};
        const auto l = platzziffern(t, rw);
        QCOMPARE(l.size(), std::size_t(5));
        auto von = [&](int nr) {
            for (const auto &p : l)
                if (p.startnummer == nr)
                    return p.zehntel;
            return -1;
        };
        QCOMPARE(von(3), 30);
        QCOMPARE(von(4), 40);
        QCOMPARE(von(5), 70); // nicht angetreten: 4 + 3 (G I 20.3)
        QCOMPARE(platzzifferText(35), std::string("3,5"));
    }
};

QTEST_GUILESS_MAIN(TstFormation)
#include "tst_formation.moc"

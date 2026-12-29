// WDSF-Wettbewerbsarten der Fassung 2027 neben Paaren und Formation: Solo
// (Solo Competition Rules), Synchro Duo, Trio und Teams (Synchro Competition
// Rules), Choreographic (Rule Q), dazu das Finale mit Solotänzen („Revised
// Format“) und die Rundenfolge sehr großer Felder. Zahlen von Hand aus den Regeln.
#include "daten/speicher.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/aufstellung.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/rundenablauf.h"
#include "kern/auslosung.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/testmodus.h"
#include "kern/verfahren.h"
#include "testregelwerk.h"

#include <QJsonObject>
#include <QtTest>

#include <algorithm>
#include <set>

using namespace tz;

namespace {

using L = std::vector<std::string>;

const Regelwerk &wdsf()
{
    meldeTestRegelwerkeAn();
    const Regelwerk *r = findeRegelwerk(Verband::WDSF, "2027");
    if (!r)
        qFatal("WDSF 2027 nicht geladen");
    return *r;
}

Turnier turnier(const std::string &art, int starter, int wr, const std::string &form, const std::string &gruppe = "Adult")
{
    Turnier t;
    t.wettbewerbsart = art;
    t.turnierform = form;
    t.zulassung = "WDSF";
    t.startgruppe = gruppe;
    t.turnierart = "Latein";
    if (const Wettbewerbsart *w = wdsf().wettbewerbsart(art))
        t.taenze = w->taenzeFuer(t.turnierart, "", gruppe);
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

// Jeder Wertungsrichter gibt dem Team in beiden Kategorien denselben Wert (Hundertstel).
void punkte(Turnier &t, int ri, const std::vector<int> &werte)
{
    Runde &r = t.runden.at(static_cast<std::size_t>(ri));
    r.ajs.toleranz = 100;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i)
        for (int id : t.wertungsrichterIds)
            setzeAjsWertung(r.ajs, 0, r.startnummern[i], id, werte.at(i), werte.at(i));
}
std::vector<int> fallend(int n)
{
    std::vector<int> l;
    for (int i = 0; i < n; ++i)
        l.push_back(950 - 25 * i);
    return l;
}
// Zahlen der Vorschau: Kreuz- bzw. Zielzahl je Auswahlrunde, das Finale negativ.
std::vector<int> plan(const Turnier &t)
{
    std::vector<int> l;
    for (const GeplanteRunde &g : rundenplanDesTurniers(t, true, wdsf()))
        l.push_back(g.art == Rundenart::Endrunde ? -g.paare : g.kreuze);
    return l;
}

} // namespace

class TstWdsfarten : public QObject
{
    Q_OBJECT

private slots:
    void artenVorhanden()
    {
        const std::vector<std::pair<std::string, StarterArt>> arten{
            {"SoloWeiblich", StarterArt::Einzel},          {"SoloMaennlich", StarterArt::Einzel},
            {"Synchro Duo weiblich", StarterArt::Paar},    {"Synchro Duo männlich", StarterArt::Paar},
            {"Synchro Trio weiblich", StarterArt::Team},   {"Synchro Trio männlich", StarterArt::Team},
            {"Synchro Trio mix", StarterArt::Team},        {"Synchro Small Team", StarterArt::Team},
            {"Synchro Big Team", StarterArt::Team},        {"Choreographic Small Team", StarterArt::Team},
            {"Choreographic Big Team", StarterArt::Team}};
        for (const auto &[art, starter] : arten) {
            QVERIFY2(wdsf().wettbewerbsart(art), art.c_str());
            const Turnier t = turnier(art, 6, 7, "WDSF Open");
            QCOMPARE(int(starterartDesTurniers(t, wdsf())), int(starter));
            const Ablaufbezug b = ablaufDesTurniers(t, wdsf());
            QVERIFY2(b.ablauf, art.c_str());
            QCOMPARE(hatAufstellung(t), art.ends_with(" Team"));
        }
        // Keine gemischte Kategorie bei Solo und Duo (Solo Rules I.5, Synchro Rules 4).
        QVERIFY(!wdsf().wettbewerbsart("Synchro Duo mix") && !wdsf().wettbewerbsart("SoloMix"));
    }

    // Juvenile I tanzt drei Tänze (Solo Rules I.4.2/4.4, Synchro Rules 5.1.1/5.2.1), alle anderen fünf.
    void taenzeJuvenile()
    {
        for (const char *art : {"SoloWeiblich", "SoloMaennlich", "Synchro Duo weiblich", "Synchro Trio mix"}) {
            const Wettbewerbsart *w = wdsf().wettbewerbsart(art);
            QVERIFY(w);
            QCOMPARE(w->taenzeFuer("Latein", "", "Juvenile I"), (L{"Samba", "Cha-Cha-Cha", "Jive"}));
            QCOMPARE(w->taenzeFuer("Standard", "", "Juvenile I"), (L{"Langsamer Walzer", "Tango", "Quickstep"}));
            QCOMPARE(w->taenzeFuer("Latein", "", "Juvenile II").size(), std::size_t(5));
            QCOMPARE(w->taenzeFuer("Standard", "", "Adult").size(), std::size_t(5));
        }
        QCOMPARE(wdsf().wettbewerbsart("SoloWeiblich")->taenzeFuer("Kombination", "", "Adult").size(), std::size_t(10));
        QCOMPARE(wdsf().wettbewerbsart("Einzel")->taenzeFuer("Latein", "", "Juvenile I").size(), std::size_t(5));
    }

    // Skating in allen Runden (Solo Rules I.11.1, Synchro Rules 14.1): auch bei einer WM keine absolute Wertung.
    void soloDuoTrioNurSkating()
    {
        for (const char *art : {"SoloWeiblich", "SoloMaennlich", "Synchro Duo weiblich", "Synchro Duo männlich", "Synchro Trio mix"}) {
            Turnier t = turnier(art, 12, 10, "WDSF WM");
            QVERIFY(!ajsRegelnFuer(wdsf(), t).vorhanden);
            QVERIFY(ajsWertungsrichterHinweis(wdsf(), t).empty());
            std::string f;
            QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
            QVERIFY(!istAjsRunde(t.runden[0]) && !t.runden[0].einzelvortrag);
            QCOMPARE(int(t.runden[0].art), int(Rundenart::Vorrunde));
            QCOMPARE(t.runden[0].taenze.empty() ? t.taenze.size() : t.runden[0].taenze.size(), std::size_t(5));
        }
        QVERIFY(ajsRegelnFuer(wdsf(), turnier("Einzel", 12, 10, "WDSF WM")).vorhanden); // Paare wie bisher
    }

    // Auswahl nach E.8 mit den Rundentabellen der WDSF wie bei den Paaren.
    void soloRundenfolge()
    {
        for (const char *art : {"SoloWeiblich", "Synchro Duo weiblich", "Synchro Trio mix"}) {
            QCOMPARE(plan(turnier(art, 6, 7, "WDSF Open")), (std::vector<int>{-6}));
            QCOMPARE(plan(turnier(art, 20, 7, "WDSF Open")), (std::vector<int>{12, 6, -6}));
            QCOMPARE(plan(turnier(art, 60, 7, "WDSF Open")), (std::vector<int>{36, 24, 12, 6, -6}));
            QCOMPARE(plan(turnier(art, 20, 7, "WDSF WM")), plan(turnier("Einzel", 20, 7, "WDSF WM")));
        }
    }

    void synchroPlan_data()
    {
        QTest::addColumn<std::string>("art");
        QTest::addColumn<int>("starter");
        QTest::addColumn<std::vector<int>>("erwartet");
        const std::string s = "Synchro Small Team", c = "Choreographic Big Team";
        QTest::newRow("Synchro 6: nur Finale") << s << 6 << std::vector<int>{-6};
        QTest::newRow("Synchro 7: zweite Runde Pflicht (14.4)") << s << 7 << std::vector<int>{6, -6};
        QTest::newRow("Synchro 12") << s << 12 << std::vector<int>{6, -6};
        QTest::newRow("Synchro 13") << s << 13 << std::vector<int>{9, 6, -6};
        QTest::newRow("Synchro 24: mindestens die Hälfte (14.5)") << s << 24 << std::vector<int>{12, 6, -6};
        QTest::newRow("Choreographic 8: nur Finale (Q 14.4)") << c << 8 << std::vector<int>{-8};
        QTest::newRow("Choreographic 9") << c << 9 << std::vector<int>{6, -6};
        QTest::newRow("Choreographic 14: die Hälfte sind 7") << c << 14 << std::vector<int>{7, -7};
        QTest::newRow("Choreographic 16: höchstens 8 (Q 14.5)") << c << 16 << std::vector<int>{8, -8};
        QTest::newRow("Choreographic 17") << c << 17 << std::vector<int>{11, 6, -6};
    }
    void synchroPlan()
    {
        QFETCH(std::string, art);
        QFETCH(int, starter);
        QFETCH(std::vector<int>, erwartet);
        QCOMPARE(plan(turnier(art, starter, 10, "WDSF Open")), erwartet);
        QCOMPARE(plan(turnier(art, starter, 7, "WDSF Open Skating")), erwartet);
        // Mehr als eine Runde: Es beginnt mit der Vorrunde, nie mit einer Zwischenrunde.
        for (const char *form : {"WDSF Open", "WDSF Open Skating"}) {
            Turnier t = turnier(art, starter, form == std::string("WDSF Open") ? 10 : 7, form);
            QVERIFY(legeErsteRundeAn(t, false, wdsf()));
            QCOMPARE(rundenName(t, 0), std::string(erwartet.size() > 1 ? "Vorrunde" : "Finale"));
        }
    }

    // Teams mit absoluter Wertung: gelost je Runde, höchstens 6 im Finale, bei Gleichstand 7 (14.6).
    void synchroTeamsAbsolut()
    {
        Turnier t = turnier("Synchro Small Team", 8, 8, "WDSF Open");
        QCOMPARE(t.taenze, L{"Vortrag"});
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        QVERIFY(istAjsRunde(t.runden[0]) && t.runden[0].einzelvortrag);
        QCOMPARE(t.runden[0].ajs.regeln.gruppen, (L{"TQ+MM", "TS+CP"}));
        Turnier g = t;
        punkte(t, 0, fallend(8));
        QVERIFY(!legeFolgerundeNachAjsAn(t, 0, 3, Rundenart::Endrunde, wdsf(), &f)); // weniger als die Hälfte
        QVERIFY(!legeFolgerundeNachAjsAn(t, 0, 7, Rundenart::Endrunde, wdsf(), &f)); // kein Gleichstand
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 6, Rundenart::Endrunde, wdsf(), &f), f.c_str());
        QCOMPARE(t.runden[1].phase, std::string("endrunde"));
        punkte(g, 0, {950, 925, 900, 875, 850, 800, 800, 700});
        QVERIFY2(legeFolgerundeNachAjsAn(g, 0, 7, Rundenart::Endrunde, wdsf(), &f), f.c_str());
        // Titelturnier: mindestens 10 Wertungsrichter (14.2.1)
        const auto *w = wdsf().wettbewerbsart("Synchro Small Team");
        QCOMPARE(w->turnierform("WDSF Open")->wertungsrichterMin, 8);
        QCOMPARE(w->turnierform("WDSF WM")->wertungsrichterMin, 10);
    }

    // Choreographic: höchstens 8 im Finale, auch ohne Gleichstand (Q 14.5).
    void choreographicAbsolut()
    {
        Turnier t = turnier("Choreographic Small Team", 10, 10, "WDSF WM");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        punkte(t, 0, fallend(10));
        QCOMPARE(ajsTestziel(t, 0, wdsf()), 6);
        Turnier a = t, b = t, c = t;
        QVERIFY(!legeFolgerundeNachAjsAn(a, 0, 4, Rundenart::Endrunde, wdsf(), &f));
        QVERIFY(!legeFolgerundeNachAjsAn(a, 0, 9, Rundenart::Endrunde, wdsf(), &f));
        QVERIFY2(legeFolgerundeNachAjsAn(b, 0, 8, Rundenart::Endrunde, wdsf(), &f), f.c_str());
        QVERIFY2(legeFolgerundeNachAjsAn(c, 0, 6, Rundenart::Endrunde, wdsf(), &f), f.c_str());
    }

    // Mit Genehmigung Kreuze und Plätze statt absoluter Wertung (Synchro 14.2, Q 14.1): eigene Turnierform.
    void teamsMitSkating()
    {
        for (const char *art : {"Synchro Big Team", "Choreographic Big Team"}) {
            Turnier t = turnier(art, 6, 7, "WDSF Open Skating");
            std::string f;
            QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
            Runde &r = t.runden[0];
            QVERIFY(!istAjsRunde(r) && r.einzelvortrag && istPlatzierungsrunde(r));
            QCOMPARE(r.auswertung, std::string("majoritaet@1"));
            for (int s = 0; s < 6; ++s)
                for (int w = 0; w < 7; ++w)
                    r.wertungen[0][static_cast<std::size_t>(s)][static_cast<std::size_t>(w)] = 6 - s;
            for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, wdsf()).zeilen)
                QCOMPARE(z.platz.von, 7 - z.startnummer);
        }
    }

    // Synchro und Choreographic kennen keine Mehrheitsregel (nur die Formation, F.7.5): Es zählt die Kreuzzahl.
    void teamsNachKreuzzahl()
    {
        const auto weiter = [](const char *art, const std::vector<int> &kreuze) {
            Turnier t = turnier(art, static_cast<int>(kreuze.size()), 7, "WDSF Open Skating");
            std::string f;
            if (!legeErsteRundeAn(t, true, wdsf(), &f))
                return std::vector<int>{-1};
            for (std::size_t s = 0; s < kreuze.size(); ++s)
                for (int w = 0; w < kreuze[s]; ++w)
                    t.runden[0].wertungen[0][s][static_cast<std::size_t>(w)] = 1;
            const Schnittanalyse a = schnittanalyse(t, 0, wdsf());
            std::vector<int> l;
            if (a.vorschlag >= 0)
                l.push_back(a.optionen[static_cast<std::size_t>(a.vorschlag)].paare);
            return l;
        };
        using V = std::vector<int>;
        // Nur vier Teams haben eine Mehrheit, trotzdem sechs im Finale.
        QCOMPARE(weiter("Synchro Big Team", {7, 7, 7, 7, 3, 3, 2, 2, 2}), V{6});
        // Sieben Teams haben eine Mehrheit, trotzdem nur sechs.
        QCOMPARE(weiter("Synchro Big Team", {7, 7, 7, 6, 6, 6, 5, 1, 0}), V{6});
        QCOMPARE(weiter("Synchro Big Team", {7, 7, 7, 7, 7, 3, 3, 1, 0}), V{7}); // Gleichstand (14.6)
        QCOMPARE(weiter("Synchro Big Team", {7, 7, 7, 7, 7, 3, 3, 3, 0}), V{5}); // acht wären zu viel
        QCOMPARE(weiter("Choreographic Big Team", {7, 7, 7, 7, 7, 3, 3, 3, 0}), V{8}); // Q 14.5
        QCOMPARE(weiter("Choreographic Big Team", {7, 7, 7, 7, 7, 3, 2, 2, 2, 0}), V{6});
    }

    // --- Finale mit Solotänzen („Revised Format“) ---------------------------------

    void solofinale()
    {
        Turnier t = turnier("Einzel", 6, 7, "WDSF WM", "Youth");
        t.taenze = {"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
        QVERIFY(solofinaleVorgesehen(t, wdsf()));
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        QVERIFY(istPlatzierungsrunde(t.runden[0]));
        QCOMPARE(t.runden[0].solotaenze, (L{"Samba", "Paso Doble"}));
        // Tanzfolge nach der Liste 2026: Cha-Cha-Cha vor der Samba.
        QVERIFY(istSolotanz(t, t.runden[0], 1) && !istSolotanz(t, t.runden[0], 0) && istSolotanz(t, t.runden[0], 3));
        // Auf jeden Solotanz folgt derselbe Tanz in der Gruppe (Overview 2026).
        const auto a = auftritteDerRunde(t, t.runden[0]);
        QCOMPARE(a.size(), std::size_t(7));
        QCOMPARE(a[0], (std::pair<std::string, bool>{"Cha-Cha-Cha", false}));
        QCOMPARE(a[1], (std::pair<std::string, bool>{"Samba", true}));
        QCOMPARE(a[2], (std::pair<std::string, bool>{"Samba", false}));
        QCOMPARE(a[4], (std::pair<std::string, bool>{"Paso Doble", true}));
        // Eine Wertung je Tanz (Handbook 1.8): es bleibt bei fünf Tänzen.
        QCOMPARE(t.runden[0].wertungen.size(), std::size_t(5));
        // Andere Wahl, z. B. nach der Liste eines Grand Slam; Unbekanntes wird abgelehnt.
        QVERIFY(setzeSolotaenze(t, 0, {"Rumba", "Cha-Cha-Cha"}, wdsf(), &f));
        QCOMPARE(t.runden[0].solotaenze, (L{"Cha-Cha-Cha", "Rumba"}));
        QVERIFY(!setzeSolotaenze(t, 0, {"Tango"}, wdsf(), &f));
        Veranstaltung v;
        v.turniere.push_back(t);
        Veranstaltung w;
        QVERIFY(ausJson(nachJson(v), w));
        QCOMPARE(w.turniere[0].runden[0].solotaenze, (L{"Cha-Cha-Cha", "Rumba"}));
        QVERIFY(setzeSolotaenze(t, 0, {}, wdsf(), &f) && t.runden[0].solotaenze.empty());
        QCOMPARE(effektiveTaenze(t, t.runden[0]), t.taenze); // ohne Solotänze wieder die Folge des Turniers
        // Die Liste gilt für ein Kalenderjahr.
        QCOMPARE(solotaenzeAusJahr(wdsf(), "2026-12-31"), 0);
        QCOMPARE(solotaenzeAusJahr(wdsf(), "2027-01-01"), 2026);
        QCOMPARE(solotaenzeAusJahr(wdsf(), ""), 0);
    }

    // Finale mit absoluter Wertung (AJS 3.0): Solotänze nach der Liste 2026, kein Gruppentanz danach.
    void solofinaleAbsolut()
    {
        std::string f;
        Turnier t = turnier("Einzel", 6, 10, "WDSF World Open");
        t.taenze = {"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        Runde &r = t.runden[0];
        QVERIFY(istAjsRunde(r) && istPlatzierungsrunde(r) && hatSolotaenze(t, r));
        QCOMPARE(effektiveTaenze(t, r), (L{"Cha-Cha-Cha", "Samba", "Rumba", "Paso Doble", "Jive"}));
        QCOMPARE(auftritteDerRunde(t, r), (std::vector<std::pair<std::string, bool>>{
                                              {"Cha-Cha-Cha", false}, {"Samba", true}, {"Rumba", false}, {"Paso Doble", true}, {"Jive", false}}));
        Turnier s = turnier("Einzel", 6, 10, "WDSF World Open");
        s.turnierart = "Standard";
        s.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
        QVERIFY2(legeErsteRundeAn(s, true, wdsf(), &f), f.c_str());
        QCOMPARE(effektiveTaenze(s, s.runden[0]), s.taenze);
        QVERIFY(istSoloauftritt(s, s.runden[0], 1) && istSoloauftritt(s, s.runden[0], 3) && !istSoloauftritt(s, s.runden[0], 0));
        // Wandert ein Tanz, bleibt er solo.
        QCOMPARE(setzeTanzfolge(t, 0, {"Samba", "Cha-Cha-Cha", "Rumba", "Jive", "Paso Doble"}), std::string());
        QVERIFY(istSoloauftritt(t, r, 0) && !istSoloauftritt(t, r, 1) && !istSoloauftritt(t, r, 3) && istSoloauftritt(t, r, 4));
        // Andere Solotänze, solange nichts erfasst ist; die Startfolge entfällt.
        loseSolofolgen(t, r, 1, "2027-01-01T20:00:00");
        QVERIFY(setzeSolotaenze(t, 0, {"Rumba", "Jive"}, wdsf(), &f) && !hatAuslosung(r));
        QVERIFY(istSoloauftritt(t, r, 2) && istSoloauftritt(t, r, 3) && !istSoloauftritt(t, r, 0));
        setzeAjsWertung(r.ajs, 0, 1, 1, 800, -1);
        QVERIFY(!setzeSolotaenze(t, 0, {"Rumba", "Samba"}, wdsf(), &f) && !f.empty());
        // Zurück auf Skating: die Tanzfolge des Turniers gilt wieder.
        r.ajs.wertungen.clear();
        QVERIFY2(stelleRundeAufKreuzeUm(t, 0, &f), f.c_str());
        QCOMPARE(effektiveTaenze(t, r), t.taenze);
        QVERIFY2(stelleRundeAufKreuzeUm(s, 0, &f), f.c_str());
        QVERIFY(!hatSolotaenze(s, s.runden[0]) && !hatAuslosung(s.runden[0]));
    }

    void startfolgeDerSolotaenze_data()
    {
        QTest::addColumn<QString>("form");
        QTest::addColumn<QString>("gruppe");
        QTest::newRow("absolut") << "WDSF World Open" << "Adult";
        QTest::newRow("Skating, Revised Format") << "WDSF WM" << "Youth";
    }
    void startfolgeDerSolotaenze()
    {
        QFETCH(QString, form);
        QFETCH(QString, gruppe);
        std::string f;
        Veranstaltung v;
        v.regelwerk.wdsf = "2027";
        v.turniere = {turnier("Einzel", 6, 10, form.toStdString(), gruppe.toStdString())};
        Turnier &t = v.turniere[0];
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        Runde &r = t.runden[0];
        QCOMPARE(istAjsRunde(r), form == "WDSF World Open");
        const auto taenze = effektiveTaenze(t, r);
        const int samba = static_cast<int>(std::find(taenze.begin(), taenze.end(), "Samba") - taenze.begin());
        const int paso = static_cast<int>(std::find(taenze.begin(), taenze.end(), "Paso Doble") - taenze.begin());
        QVERIFY(istSoloauftritt(t, r, samba) && istSoloauftritt(t, r, paso));

        // Ohne Losung geht es nicht zur Wertung.
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        t.ablauf.runde = 0;
        const Ablaufkontext k;
        QCOMPARE(weiterGesperrt(v, t, k), std::string("Die Startfolge der Solotänze ist noch nicht gelost."));
        QVERIFY(!solofolgenGelost(t, r) && solofolge(t, r, samba).empty());
        loseSolofolgen(t, r, 4711, "2027-01-01T20:00:00");
        QVERIFY(weiterGesperrt(v, t, k).find("Solotänze") == std::string::npos);
        QVERIFY(solofolgenGelost(t, r) && auslosungPasst(t, r));
        QCOMPARE(r.auslosung.herkunft, Losherkunft::Ausgelost);
        // Jeder Solotanz hat seine eigene Folge mit allen Paaren, ein Gruppentanz keine.
        for (int d : {samba, paso}) {
            std::vector<int> folge = solofolge(t, r, d);
            std::sort(folge.begin(), folge.end());
            QCOMPARE(folge, r.startnummern);
        }
        QVERIFY(solofolge(t, r, samba) != solofolge(t, r, paso));
        const int jive = static_cast<int>(taenze.size()) - 1;
        QVERIFY(solofolge(t, r, jive).empty());
        QCOMPARE(r.auslosung.gruppen[static_cast<std::size_t>(jive)].size(), std::size_t(1));
        // Beide Folgen sind unabhängig: über viele Startwerte kommt jedes Paar an jede Stelle.
        std::set<std::pair<int, int>> stellen;
        int gleich = 0;
        for (std::uint64_t w = 1; w <= 400; ++w) {
            Turnier x = t;
            loseSolofolgen(x, x.runden[0], w, "");
            const auto a = solofolge(x, x.runden[0], samba), b = solofolge(x, x.runden[0], paso);
            stellen.insert({a.front(), b.front()});
            gleich += a == b;
        }
        QCOMPARE(stellen.size(), std::size_t(36));
        QVERIFY(gleich < 10);
        // Gleicher Startwert, gleiche Folge.
        Turnier nochmal = t;
        loseSolofolgen(nochmal, nochmal.runden[0], 4711, "");
        QCOMPARE(solofolge(nochmal, nochmal.runden[0], paso), solofolge(t, r, paso));

        // Von Hand: nur vollständige Folgen für jeden Solotanz.
        const std::vector<int> a{3, 1, 2, 6, 5, 4}, b{6, 5, 4, 3, 2, 1};
        QVERIFY(!setzeSolofolgen(t, r, {a}, ""));
        QVERIFY(!setzeSolofolgen(t, r, {a, {1, 2, 3}}, ""));
        QVERIFY(!setzeSolofolgen(t, r, {a, {1, 1, 2, 3, 4, 5}}, ""));
        QVERIFY(setzeSolofolgen(t, r, {a, b}, "2027-01-01T20:01:00"));
        QCOMPARE(r.auslosung.herkunft, Losherkunft::VonHand);
        QCOMPARE(solofolge(t, r, samba), a);
        QCOMPARE(solofolge(t, r, paso), b);

        // Scheidet ein Paar nach dem ersten Solo aus, fehlt es nur im zweiten.
        {
            Turnier x = t;
            x.runden[0].ausfaelle.push_back({3, std::min(samba, paso) + 1, Ausfallart::Disqualifikation, false, "", {}});
            QCOMPARE(solofolge(x, x.runden[0], samba), a);
            QCOMPARE(solofolge(x, x.runden[0], paso), (std::vector<int>{6, 5, 4, 2, 1}));
            QVERIFY(solofolgenGelost(x, x.runden[0]));
        }

        // Speichern und Laden.
        Veranstaltung w;
        QVERIFY(ausJson(nachJson(v), w));
        QCOMPARE(solofolge(w.turniere[0], w.turniere[0].runden[0], samba), a);
        QCOMPARE(solofolge(w.turniere[0], w.turniere[0].runden[0], paso), b);

        // Rückzug: die Übrigen rücken auf. Ein neues Paar tanzt als letztes.
        passeRundenauslosungAn(t, r, {1, 2, 3, 4, 5, 7});
        r.startnummern = {1, 2, 3, 4, 5, 7};
        normalisiere(t);
        QCOMPARE(solofolge(t, r, samba), (std::vector<int>{3, 1, 2, 5, 4, 7}));
        QCOMPARE(solofolge(t, r, paso), (std::vector<int>{5, 4, 3, 2, 1, 7}));
        // Passt die Losung nicht zum Feld, sperrt der Schritt.
        r.auslosung.gruppen[static_cast<std::size_t>(samba)].pop_back();
        QVERIFY(!solofolgenGelost(t, r) && !weiterGesperrt(v, t, k).empty());
    }

    void solofinaleNurWoVorgesehen()
    {
        std::string f;
        Turnier open = turnier("Einzel", 6, 7, "WDSF Open", "Youth");
        QVERIFY(legeErsteRundeAn(open, true, wdsf(), &f));
        QVERIFY(open.runden[0].solotaenze.empty() && solofinaleMoeglich(open, 0, wdsf())); // wählbar, nicht vorgegeben
        Turnier vor = turnier("Einzel", 12, 7, "WDSF KM", "Under 21");
        QVERIFY(legeErsteRundeAn(vor, true, wdsf(), &f));
        QVERIFY(vor.runden[0].solotaenze.empty() && !solofinaleMoeglich(vor, 0, wdsf())); // nur das Finale
        Turnier zehn = turnier("Einzel", 6, 7, "WDSF WM", "Youth");
        zehn.turnierart = "Kombination";
        zehn.taenze = wdsf().wettbewerbsart("Einzel")->taenzeFuer("Kombination", "", "Youth");
        QCOMPARE(solotaenzeVorgabe(zehn, wdsf()), (L{"Tango", "Slowfox", "Samba", "Paso Doble"}));
        Turnier dtv = turnier("Einzel", 6, 5, "OT", "Hauptgruppe");
        dtv.zulassung.clear();
        QVERIFY(legeErsteRundeAn(dtv, true, tso("2027"), &f));
        QVERIFY(!solofinaleMoeglich(dtv, 0, tso("2027")));
    }

    // --- Sehr große Felder: Vorschlag statt Tabelle ------------------------------------

    void grosseFelder()
    {
        const Turnier o193 = turnier("Einzel", 193, 9, "WDSF Open"), o300 = turnier("Einzel", 300, 9, "WDSF Open"),
                      w300 = turnier("Einzel", 300, 9, "WDSF World Open");
        QCOMPARE(plan(o193), (std::vector<int>{156, 96, 48, 24, 12, 6, -6}));
        QCOMPARE(plan(o300), (std::vector<int>{192, 96, 48, 24, 12, 6, -6}));
        QCOMPARE(plan(w300), plan(o300));
        QVERIFY(wdsfPlanIstVorschlag(o193, 193, wdsf()) && wdsfPlanIstVorschlag(w300, 300, wdsf()));
        QVERIFY(!wdsfPlanIstVorschlag(o193, 192, wdsf()) && !wdsfPlanIstVorschlag(w300, 280, wdsf()));
        QVERIFY(plan(turnier("Einzel", 385, 9, "WDSF Open")).empty()); // hier wäre 192 weniger als die Hälfte
        // Der Hinweis steht beim Check-in, vor der ersten Runde.
        Veranstaltung v;
        v.datumVon = "2027-05-01";
        v.turniere.push_back(o193);
        v.turniere[0].ablauf.schritt = Ablaufschritt::Checkin;
        const auto h = schrittHinweise(v, v.turniere[0], {}, "2027-05-01T09:00:00");
        QVERIFY(std::any_of(h.begin(), h.end(), [](const std::string &s) { return s.find("keine Rundentabelle") != std::string::npos; }));
    }
};

QTEST_GUILESS_MAIN(TstWdsfarten)
#include "tst_wdsfarten.moc"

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
#include "kern/zeitplan.h"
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

    // Zu viele Teams für „mindestens die Hälfte“ und das Finale mit der Höchstzahl: In jeder Runde wählt die Chairperson
    // mit Begründung, das Programm nie still (Entscheidung 30.12.2026).
    void teamfeldZuGross_data()
    {
        QTest::addColumn<QString>("art");
        QTest::addColumn<int>("teams");
        QTest::addColumn<std::vector<int>>("weniger");
        QTest::addColumn<std::vector<int>>("mehr");
        QTest::newRow("Synchro, 49") << "Synchro Small Team" << 49 << std::vector{12, 6} << std::vector{25, 13};
        QTest::newRow("Choreographic, 65") << "Choreographic Small Team" << 65 << std::vector{16, 8} << std::vector{33, 17};
    }
    void teamfeldZuGross()
    {
        QFETCH(QString, art);
        QFETCH(int, teams);
        QFETCH(std::vector<int>, weniger);
        QFETCH(std::vector<int>, mehr);
        Turnier t = turnier(art.toStdString(), teams, 10, "WDSF WM");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        for (int ri = 0; ri < 2; ++ri) {
            const auto i = static_cast<std::size_t>(ri);
            // Fallend ohne Gleichstand: Von Team zu Team gibt ein Wertungsrichter mehr einen Schritt weniger.
            Runde &r = t.runden[i];
            r.ajs.toleranz = 100;
            for (int k = 0; k < static_cast<int>(r.startnummern.size()); ++k)
                for (int w = 0; w < 10; ++w) {
                    const int wert = 950 - 25 * (k / 10 + (w < k % 10));
                    setzeAjsWertung(r.ajs, 0, r.startnummern[static_cast<std::size_t>(k)], t.wertungsrichterIds[static_cast<std::size_t>(w)], wert, wert);
                }
            QVERIFY(werteAjsRunde(t, r).auswertbar);
            const Punkteschnittabwaegung x = punkteschnittWahl(t, ri, ajsTestziel(t, ri, wdsf()), wdsf()).abwaegung;
            QCOMPARE(x.zuWenige, weniger[i]);
            QCOMPARE(x.zuViele, mehr[i]);
            const Rundenart ziel = ri == 0 ? Rundenart::Zwischenrunde : Rundenart::Endrunde;
            for (int k = 2; k <= mehr[i] + 1; ++k) {
                Turnier u = t;
                QVERIFY(!legeFolgerundeNachAjsAn(u, ri, k, ziel, wdsf(), &f)); // ohne Begründung keine Zahl
                u.runden[i].schnittBegruendung = "Zeitplan (entschieden von Test)";
                QCOMPARE(legeFolgerundeNachAjsAn(u, ri, k, ziel, wdsf(), &f), k == weniger[i] || k == mehr[i]);
            }
            t.runden[i].schnittBegruendung = "Zeitplan (entschieden von Test)";
            QVERIFY2(legeFolgerundeNachAjsAn(t, ri, mehr[i], ziel, wdsf(), &f), f.c_str());
            QCOMPARE(t.runden[i].schnittBegruendung, std::string("Zeitplan (entschieden von Test)"));
        }
        QCOMPARE(t.runden.back().phase, std::string("endrunde"));
    }

    // Dasselbe mit Kreuzen: beide Seiten stehen zur Wahl, jede nur mit Begründung.
    void teamfeldZuGrossMitKreuzen()
    {
        Turnier t = turnier("Synchro Small Team", 25, 9, "WDSF Open Skating");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        Runde &r = t.runden[0];
        QVERIFY(!istAjsRunde(r));
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.kreuzsummen.clear();
        for (int k = 0; k < 25; ++k)
            r.kreuzsummen.push_back(k < 9 ? 9 : k < 12 ? 8 : k < 13 ? 7 : k < 20 ? 3 : 0);
        const Schnittanalyse a = schnittanalyse(t, 0, wdsf());
        QCOMPARE(a.vorschlag, -1);
        for (int k : {12, 13}) {
            QVERIFY(schnittoption(a, k) >= 0);
            QCOMPARE(a.optionen[static_cast<std::size_t>(schnittoption(a, k))].zulaessigkeit, Zulaessigkeit::Turnierleitung);
        }
        QCOMPARE(a.optionen[static_cast<std::size_t>(schnittoption(a, 9))].zulaessigkeit, Zulaessigkeit::Unzulaessig);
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

    // --- Prüfung 2027 (docs/wdsf-wettbewerbsarten-pruefung-2027.md) --------------------

    // Jede Art der Datei hat einen Ablauf und beginnt mit ihren Tänzen; offene Arten sperren.
    void jedeArtBeginntOderSperrt()
    {
        int offen = 0;
        for (const Wettbewerbsart &w : wdsf().wettbewerbsarten) {
            QVERIFY2(!w.turnierarten.empty() && !w.turnierformen.empty(), w.name.c_str());
            for (const Turnierart &a : w.turnierarten) {
                Turnier t = turnier(w.name, w.name == "Team Match" ? 2 : 6, 9, w.turnierformen.front().kuerzel, w.startgruppen.empty() ? "" : w.startgruppen.front());
                t.turnierart = a.name;
                t.taenze = w.taenzeFuer(a.name, "", t.startgruppe);
                QVERIFY2(!t.taenze.empty(), (w.name + " " + a.name).c_str());
                std::string f;
                const bool los = legeErsteRundeAn(t, true, wdsf(), &f);
                const bool soll = w.name != "Breaking" && w.name != "Hip Hop Freestyle" && w.name != "Flamenco Duo" && w.name != "Flamenco Solo Triple Dance";
                QVERIFY2(los == soll, (w.name + " " + a.name + ": " + f).c_str());
                offen += !soll;
            }
        }
        QCOMPARE(offen, 4);
    }

    // Eine fremde Disziplin läuft nicht mehr mit dem Ablauf der Paare an (W1).
    void fremdeDisziplinSperrt()
    {
        std::string f;
        Turnier t = turnier("Einzel", 8, 9, "WDSF WM");
        t.turnierart = "Showdance Latin";
        t.taenze = {"Showdance Latin"};
        QVERIFY(!legeErsteRundeAn(t, true, wdsf(), &f) && f.find("Turnierart") != std::string::npos);
        Turnier u = turnier("Einzel", 8, 9, "WDSF Open");
        u.wettbewerbsart = "Pole Dance";
        QVERIFY(!legeErsteRundeAn(u, true, wdsf(), &f) && !f.empty());
        // Ein laufendes Turnier aus einer älteren Datei geht weiter.
        u.runden.push_back({});
        QVERIFY(ablaufsperre(u, wdsf()).empty());
        // Beim DTV bleibt es, wie es war.
        u.runden.clear();
        u.zulassung.clear();
        QVERIFY(ablaufsperre(u, tso("2027")).empty());
    }

    // ShowDance (H.11, H.16, H.17): jedes Paar allein, vier Kriterien, Choreography and Presentation × 1,5.
    void showdance()
    {
        Turnier t = turnier("ShowDance", 13, 10, "WDSF WM");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        const Runde &r = t.runden[0];
        QVERIFY(istAjsRunde(r) && r.einzelvortrag);
        QCOMPARE(ajsSpalten(r.ajs, 0).size(), std::size_t(4));
        const auto &k = r.ajs.regeln.komponenten;
        QCOMPARE(k.size(), std::size_t(4));
        for (const AjsKomponentenregel &x : k)
            QCOMPARE(x.gewicht, x.kuerzel == "CP" ? 1500 : 1000);
        QCOMPARE(int(starterartDesTurniers(t, wdsf())), int(StarterArt::Paar));
    }

    // Team Match (G.2): Noten 1 bis 3 in halben Schritten, die kleinste Summe gewinnt.
    void teamMatch()
    {
        Turnier t = turnier("Team Match", 2, 3, "WDSF Team Match");
        QCOMPARE(t.taenze.size(), std::size_t(20));
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        Runde &r = t.runden[0];
        QVERIFY(istPlatzierungsrunde(r) && ajsNotensumme(r.ajs.regeln));
        QVERIFY(!pruefeAjsWert(125, r.ajs.regeln).empty() && !pruefeAjsWert(350, r.ajs.regeln).empty() && pruefeAjsWert(150, r.ajs.regeln).empty());
        QVERIFY2(pruefeAjsFestlegung(t, r).empty(), pruefeAjsFestlegung(t, r).empty() ? "" : pruefeAjsFestlegung(t, r).front().c_str());
        for (int tanz = 0; tanz < 20; ++tanz)
            for (int id : t.wertungsrichterIds) {
                setzeAjsWerte(r.ajs, tanz, 1, id, {200});
                setzeAjsWerte(r.ajs, tanz, 2, id, {tanz == 7 ? 150 : 200});
            }
        const AjsAuswertung e = werteAjsRunde(t, r);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        QCOMPARE(e.paare[0].gesamt, 120000); // 60 Noten zu 2
        QCOMPARE(e.paare[1].gesamt, 118500);
        QCOMPARE(e.paare[1].platz.von, 1);
        QCOMPARE(e.paare[0].platz.von, 2);
        // Gespeichert und wieder gelesen rechnet die Runde gleich.
        Veranstaltung v, w;
        v.turniere.push_back(t);
        QVERIFY(ausJson(nachJson(v), w));
        QCOMPARE(werteAjsRunde(w.turniere[0], w.turniere[0].runden[0]).paare[1].platz.von, 1);
    }

    // Hip Hop Choreography: fünf Werte je Wertungsrichter, auch nach Speichern und Laden.
    void fuenfWerte()
    {
        Turnier t = turnier("Hip Hop Choreography Duo", 6, 7, "WDSF Open");
        t.turnierart = "Hip Hop Choreography";
        t.taenze = {"Vortrag"};
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        Runde &r = t.runden[0];
        QCOMPARE(ajsSpalten(r.ajs, 0).size(), std::size_t(5));
        r.ajs.toleranz = r.ajs.regeln.toleranzen.front();
        for (int nr = 1; nr <= 6; ++nr)
            for (int id : t.wertungsrichterIds)
                setzeAjsWerte(r.ajs, 0, nr, id, {800, 800, 800, 800, nr == 4 ? 900 : 500 + 25 * nr});
        const AjsAuswertung e = werteAjsRunde(t, r);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        QCOMPARE(e.paare[e.rangfolge[0]].startnummer, 4);
        QCOMPARE(e.paare[e.rangfolge[5]].startnummer, 1);
        Veranstaltung v, w;
        v.turniere.push_back(t);
        QVERIFY(ausJson(nachJson(v), w));
        const Runde &g = w.turniere[0].runden[0];
        QCOMPARE(ajsWertung(g.ajs, 0, 4, 1)->wert5, 900);
        QCOMPARE(werteAjsRunde(w.turniere[0], g).paare[3].gesamt, e.paare[3].gesamt);
    }

    // W4, W5: Altersgruppen und Turnierformen der Paare; gleiche Rundenfolge wie die Grundform.
    void gruppenUndFormen()
    {
        const Wettbewerbsart *e = wdsf().wettbewerbsart("Einzel");
        for (const char *g : {"Juvenile I", "Juvenile II", "Juvenile I/II", "Junior I", "Junior II", "Junior I/II", "Youth", "Under 21", "Adult", "Senior I", "Senior II", "Senior III",
                              "Senior IV", "Senior V", "PD Adult", "PD Master Class I", "PD Master Class II", "PD Master Class III"})
            QVERIFY2(std::find(e->startgruppen.begin(), e->startgruppen.end(), g) != e->startgruppen.end(), g);
        for (const auto &[form, wie] : {std::pair("WDSF Open WM", "WDSF WM"), std::pair("WDSF Open KM", "WDSF KM"), std::pair("WDSF PD WM", "WDSF WM"),
                                        std::pair("WDSF PD World Cup", "WDSF World Cup"), std::pair("WDSF PD Open", "WDSF Open"), std::pair("WDSF Open Rising Stars", "WDSF Open")}) {
            QVERIFY2(e->turnierform(form), form);
            for (int n : {6, 7, 13, 25, 50, 97})
                QCOMPARE(plan(turnier("Einzel", n, 9, form, "Senior II")), plan(turnier("Einzel", n, 9, wie, "Senior II")));
        }
        Turnier smooth = turnier("Einzel", 13, 7, "WDSF Open");
        smooth.turnierart = "Smooth";
        smooth.taenze = e->taenzeFuer("Smooth", "", "Adult");
        QCOMPARE(smooth.taenze.size(), std::size_t(4));
        QVERIFY(!plan(smooth).empty());
    }

    // W7: Heats nach Fläche und Turnierform (B.3.5), Halbfinale mindestens zwei (E.8.1.4).
    void heats()
    {
        const auto vorschlag = [](const std::string &form, int paare, double laenge, double breite, int maxPaare = 0, std::optional<int> amTurnier = {}) {
            Veranstaltung v;
            v.datumVon = "2027-05-01";
            v.flaechen.push_back({1, "A", "", laenge, breite, "", maxPaare});
            Turnier t = turnier("Einzel", paare, 9, form, "Senior I");
            t.id = 1;
            t.flaecheId = 1;
            t.zeitvorgaben.paareJeGruppe = amTurnier;
            std::string f;
            if (!legeErsteRundeAn(t, true, wdsf(), &f))
                return -1;
            v.turniere.push_back(t);
            return gruppenvorschlag(v, v.turniere[0], 0);
        };
        QCOMPARE(vorschlag("WDSF WM", 7, 0, 0), 2);       // ein Halbfinale, auch unter acht Paaren
        QCOMPARE(vorschlag("WDSF WM", 8, 20, 15), 2);
        QCOMPARE(vorschlag("WDSF Open", 8, 20, 15), 2);
        QCOMPARE(vorschlag("WDSF WM", 40, 0, 0), 5);      // Fläche unbekannt: acht je Heat wie bisher
        QCOMPARE(vorschlag("WDSF WM", 40, 15, 10), 7);    // 150 m² bei 25 m² je Paar: sechs
        QCOMPARE(vorschlag("WDSF Open", 40, 15, 10), 6);  // 20 m² je Paar: sieben
        QCOMPARE(vorschlag("WDSF WM", 40, 30, 20, 20), 4); // die Fläche erlaubt mehr, die Regel höchstens zehn
        QCOMPARE(vorschlag("WDSF WM", 60, 30, 20, 20), 5); // vor der 48er-Runde zwölf
        QCOMPARE(vorschlag("WDSF WM", 8, 20, 15, 0, 8), 1); // ausdrücklich am Turnier festgelegt
        // Weicht die Chairperson ab, sagt es das Programm.
        Veranstaltung v;
        v.datumVon = "2027-05-01";
        std::string f;
        Turnier t = turnier("Einzel", 8, 9, "WDSF WM", "Senior I");
        QVERIFY(legeErsteRundeAn(t, true, wdsf(), &f));
        v.turniere.push_back(t);
        QVERIFY(!heathinweis(v, v.turniere[0], 0, 1).empty() && heathinweis(v, v.turniere[0], 0, 2).empty());
        // Open: ein Heat im Halbfinale ab 250 m² (B.3.5).
        v.turniere[0].turnierform = "WDSF Open";
        v.turniere[0].flaecheId = 1;
        v.flaechen.push_back({1, "A", "", 20, 12, "", 0});
        QVERIFY(!heathinweis(v, v.turniere[0], 0, 1).empty());
        v.flaechen[0].breite = 13;
        QVERIFY(heathinweis(v, v.turniere[0], 0, 1).empty());
    }

    // Absolute Wertung: höchstens sechs je Heat, nach Gleichstand sieben (HB 4.2). Befund R2-WC-3.
    void heatsBeiAbsoluterWertung()
    {
        const auto heats = [](int paare) {
            Veranstaltung v;
            v.datumVon = "2027-05-01";
            v.turniere.push_back(turnier("Einzel", paare, 9, "WDSF WM", "Adult"));
            std::vector<int> l;
            for (const Planrunde &r : planrunden(v, v.turniere[0]))
                if (phasentypDerArt(r.art) == Phasentyp::Auswahl)
                    l.push_back(r.gruppen);
            return l;
        };
        QCOMPARE(heats(40), (std::vector<int>{5, 5, 4, 2})); // zwei Runden mit Kreuzen, Viertelfinale 24, Halbfinale 12
        QCOMPARE(heats(20), (std::vector<int>{3, 3, 2})); // 20, 16, 12
        Veranstaltung v;
        v.datumVon = "2027-05-01";
        Turnier t = turnier("Einzel", 40, 9, "WDSF WM", "Adult");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        Runde r = t.runden[0];
        r.art = Rundenart::Zwischenrunde;
        r.verfahren = Wertungsverfahren::Ajs;
        for (const auto &[paare, soll] : {std::pair{24, 4}, {26, 4}, {28, 4}, {29, 5}, {19, 4}}) {
            r.startnummern.assign(t.runden[0].startnummern.begin(), t.runden[0].startnummern.begin() + paare);
            r.zuQualifizieren = 12;
            Veranstaltung w = v;
            w.turniere = {t};
            w.turniere[0].runden.push_back(r);
            QCOMPARE(gruppenvorschlag(w, w.turniere[0], 1), soll);
            if (paare == 24) {
                QVERIFY(heathinweis(w, w.turniere[0], 1, 3).find("absoluter Wertung") != std::string::npos);
                QVERIFY(heathinweis(w, w.turniere[0], 1, 4).empty());
                w.turniere[0].runden[1].verfahren = Wertungsverfahren::Kreuze;
                QCOMPARE(gruppenvorschlag(w, w.turniere[0], 1), 3);
            }
        }
    }

    // Disziplinen mit eigenem Ablauf: Heatgröße je Art, bei den Titelturnieren Caribbean zwei Heats im Halbfinale.
    void heatsWeitererArten()
    {
        const auto heats = [](const std::string &art, const std::string &turnierart, int n, const std::string &form) {
            Veranstaltung v;
            v.datumVon = "2027-05-01";
            Turnier t = turnier(art, n, 11, form);
            t.turnierart = turnierart;
            t.taenze = wdsf().wettbewerbsart(art)->taenzeFuer(turnierart, "", "Adult");
            v.turniere.push_back(t);
            std::vector<int> l;
            for (const Planrunde &r : planrunden(v, v.turniere[0]))
                l.push_back(r.einzelvortrag ? 0 : r.gruppen);
            return l;
        };
        using I = std::vector<int>;
        QCOMPARE(heats("Caribbean Dances", "Caribbean Dances", 8, "WDSF WM"), (I{2, 1}));
        QCOMPARE(heats("Caribbean Dances", "Caribbean Dances", 8, "WDSF Open"), (I{1, 1}));
        QCOMPARE(heats("Electric Boogie Duo", "Electric Boogie", 12, "WDSF Open"), (I{2, 1}));
        QCOMPARE(heats("Disco Dance Solo", "Disco Dance", 32, "WDSF Open"), (I{6, 6, 0})); // 32 zu sechst, 16 zu dritt
        QCOMPARE(heats("Disco Dance Solo", "Disco Dance", 12, "WDSF Open Skating"), (I{4, 1}));
        QCOMPARE(heats("Disco Dance Small Team", "Disco Dance", 12, "WDSF Open"), (I{0, 0}));
        QCOMPARE(heats("Street Duo", "Street Dance Show", 12, "WDSF Open"), (I{0, 0}));
    }

    // Pausen: ShowDance 30 Minuten zwischen allen Runden (H.17.5), auch die Formen mit Skating zählen als Meisterschaft.
    void pausen()
    {
        const auto minuten = [](const std::string &art, int n, const std::string &form) {
            Veranstaltung v;
            v.datumVon = "2027-05-01";
            Turnier t = turnier(art, n, 11, form);
            v.turniere.push_back(t);
            const auto p = planrunden(v, v.turniere[0]);
            std::vector<int> l;
            for (std::size_t i = 0; i + 1 < p.size(); ++i)
                l.push_back(pauseZwischen(v, v.turniere[0], p[i], p[i + 1]).minuten);
            return l;
        };
        using I = std::vector<int>;
        QCOMPARE(minuten("ShowDance", 13, "WDSF PD Open"), (I{30, 30}));
        QCOMPARE(minuten("Stage Duo", 20, "WDSF Open WM Skating"), (I{20, 30}));
        QCOMPARE(minuten("Stage Duo", 20, "WDSF Open Skating"), (I{20, 20}));
        QCOMPARE(minuten("Caribbean Dances", 8, "WDSF World Cup"), (I{30}));
    }

    // Befund WR-1: In der laufenden Veranstaltung gilt dieselbe Pause wie im Zeitplan, mit der Fundstelle des Verbands.
    void pauseVorDemFinale_data()
    {
        QTest::addColumn<QString>("art");
        QTest::addColumn<QString>("form");
        QTest::addColumn<int>("minuten");
        QTest::addColumn<QString>("fundstelle");
        QTest::newRow("WM") << "Einzel" << "WDSF WM" << 30 << "WDSF CR E.9.1";
        QTest::newRow("Open KM") << "Einzel" << "WDSF Open KM" << 30 << "WDSF CR E.9.1";
        QTest::newRow("Grand Slam") << "Einzel" << "WDSF Grand Slam" << 30 << "WDSF CR E.9.1";
        QTest::newRow("Open") << "Einzel" << "WDSF Open" << 20 << "WDSF CR E.9.1";
        QTest::newRow("World Cup") << "Einzel" << "WDSF World Cup" << 20 << "WDSF CR E.9.1";
        QTest::newRow("PD Super Grand Prix") << "Einzel" << "WDSF PD Super Grand Prix" << 30 << "WDSF PD Rules PD-E.7.1";
        QTest::newRow("PD WM") << "Einzel" << "WDSF PD WM" << 30 << "WDSF PD Rules PD-E.7.1";
        QTest::newRow("Caribbean World Cup") << "Caribbean Dances" << "WDSF World Cup" << 30 << "WDSF Caribbean Rules 1.77";
        QTest::newRow("ShowDance") << "ShowDance" << "WDSF PD Open" << 30 << "WDSF CR H.17.5";
    }
    void pauseVorDemFinale()
    {
        QFETCH(QString, art);
        QFETCH(QString, form);
        QFETCH(int, minuten);
        QFETCH(QString, fundstelle);
        Veranstaltung v;
        v.datumVon = "2027-05-01";
        v.turniere.push_back(turnier(art.toStdString(), 12, 11, form.toStdString()));
        Turnier &t = v.turniere[0];
        t.id = 1;
        if (art == QStringLiteral("Caribbean Dances"))
            t.turnierart = "Caribbean Dances";
        t.taenze = wdsf().wettbewerbsart(t.wettbewerbsart)->taenzeFuer(t.turnierart, "", "Adult");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        const Runde semi = t.runden[0];
        t.runden[0].beendet = "2027-05-01T14:00:00";
        t.runden.push_back(semi);
        t.runden[1].art = Rundenart::Endrunde;
        t.runden[1].beendet.clear();
        QCOMPARE(pausenvorgabe(t, 0, wdsf()).minuten, minuten);
        t.ablauf.runde = 1;
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        const auto hinweis = [&](const char *jetzt) {
            for (const std::string &x : schrittHinweise(v, t, {}, jetzt))
                if (x.find("Frühestens ab") != std::string::npos || x.find("Empfohlen ab") != std::string::npos)
                    return QString::fromStdString(x);
            return QString();
        };
        const QString h = hinweis("2027-05-01T14:19:00");
        QVERIFY2(h.contains(QStringLiteral("14:%1 Uhr").arg(minuten)) && h.contains(fundstelle), qPrintable(h));
        QCOMPARE(hinweis("2027-05-01T14:25:00").isEmpty(), minuten == 20);
        QVERIFY(hinweis("2027-05-01T14:30:00").isEmpty());
    }

    // Testqualität Runde 3: Sind durch Gleichstand mehr Paare in der Runde als geplant, kommt mindestens die Hälfte weiter (Rules E.8.1.2).
    void mindestensDieHaelfteWeiter()
    {
        for (const char *form : {"WDSF WM", "WDSF World Open"}) {
            Turnier t = turnier("Einzel", 30, 9, form);
            QVERIFY(legeErsteRundeAn(t, true, wdsf(), nullptr));
            const auto folge = rundenplanDesTurniers(t, false, wdsf());
            QVERIFY(folge.size() > 2 && folge[1].art == Rundenart::Zwischenrunde);
            const int k = folge[1].kreuze;
            QVERIFY(k > 6);
            QCOMPARE(zielgroesseFolgerunde(t, 0, 2 * k, wdsf()), k);
            const bool titel = istWdsfMeisterschaftOderCup(t);
            QCOMPARE(zielgroesseFolgerunde(t, 0, 2 * k + 1, wdsf()), titel ? k + 1 : k);
            QCOMPARE(zielgroesseFolgerunde(t, 0, 2 * k + 3, wdsf()), titel ? k + 2 : k);
        }
    }

    // Befund WR-2: Die Titelturniere der PD Master Class laufen wie WM und World Cup (PD-E.3.5.2, PD-E.3.5.3).
    void masterClassTitelturniere()
    {
        for (const auto &[form, wie] : {std::pair("WDSF PD Open World Championship Master Class", "WDSF PD WM"), std::pair("WDSF PD Open World Cup Master Class", "WDSF PD World Cup"),
                                        std::pair("WDSF PD Open Master Class", "WDSF PD Open")}) {
            QVERIFY2(wdsf().wettbewerbsart("Einzel")->turnierform(form), form);
            QCOMPARE(istWdsfMeisterschaftOderCup(turnier("Einzel", 30, 9, form)), istWdsfMeisterschaftOderCup(turnier("Einzel", 30, 9, wie)));
            for (int n : {6, 7, 13, 25, 30, 50, 97})
                QCOMPARE(plan(turnier("Einzel", n, 9, form, "PD Master Class I")), plan(turnier("Einzel", n, 9, wie, "PD Master Class I")));
            Turnier a = turnier("Einzel", 30, 9, form, "PD Master Class I"), b = turnier("Einzel", 30, 9, wie, "PD Master Class I");
            QVERIFY(legeErsteRundeAn(a, true, wdsf(), nullptr) && legeErsteRundeAn(b, true, wdsf(), nullptr));
            QCOMPARE(zielgroesseFolgerunde(a, 0, 25, wdsf()), zielgroesseFolgerunde(b, 0, 25, wdsf())); // Gleichstand
            Turnier gross = turnier("Einzel", 120, 9, form, "PD Master Class I"), wieGross = turnier("Einzel", 120, 9, wie, "PD Master Class I");
            QVERIFY(legeErsteRundeAn(gross, true, wdsf(), nullptr) && legeErsteRundeAn(wieGross, true, wdsf(), nullptr));
            QCOMPARE(int(losartDerRunde(gross, gross.runden[0], wdsf())), int(losartDerRunde(wieGross, wieGross.runden[0], wdsf()))); // E.8.1.5
            const GeplanteRunde semi{Rundenart::Zwischenrunde, 12};
            QCOMPARE(pausenvorgabe(a, semi, wdsf(), Rundenart::Endrunde).minuten, pausenvorgabe(b, semi, wdsf(), Rundenart::Endrunde).minuten);
        }
    }

    // Befund WR-3: Altersgruppen nach E.2, Caribbean 1.31, Stage L.5.6 und Disco O.5.5; der Ablauf ändert sich durch sie nicht.
    void altersgruppenVollstaendig()
    {
        const auto fehlt = [](const std::string &art, const L &soll) {
            const Wettbewerbsart *w = wdsf().wettbewerbsart(art);
            QString aus;
            for (const std::string &g : soll)
                if (!w || std::count(w->startgruppen.begin(), w->startgruppen.end(), g) != 1)
                    aus += QString::fromStdString(art + ": " + g + "; ");
            return aus;
        };
        for (const char *art : {"SoloWeiblich", "SoloMaennlich", "Synchro Duo weiblich", "Synchro Duo männlich"}) {
            QCOMPARE(fehlt(art, {"Juvenile I/II", "Junior I/II", "Senior V"}), QString());
            QCOMPARE(plan(turnier(art, 20, 7, "WDSF Open", "Senior V")), plan(turnier(art, 20, 7, "WDSF Open", "Adult")));
            QCOMPARE(turnier(art, 20, 7, "WDSF Open", "Juvenile I/II").taenze.size(), std::size_t(5)); // wie Juvenile II und wie beim Trio
        }
        for (const char *art : {"Caribbean Dances", "Caribbean Einzeltanz", "Caribbean Shine Solo weiblich", "Caribbean Shine Duo männlich", "Caribbean Show Dance", "Caribbean Show Dance Duo"})
            QCOMPARE(fehlt(art, {"Juvenile I/II", "Junior I/II"}), QString());
        for (const char *art : {"Stage Solo weiblich", "Stage Duo", "Stage Trio", "Stage Show Dance Duo", "Disco Dance Solo", "Disco Dance Duo", "Acrobatic Disco Dance Solo", "Disco Slow Duo"})
            QCOMPARE(fehlt(art, {"Junior I/II"}), QString());
    }

    // W8: Vorgabe sind in jeder Runde alle fünf Tänze (Entscheidung des Nutzers 2026-12-30). Vier legt die Chairperson
    // fest, der Tanz wechselt je Runde (E.8.1.1); der Zeitplan rechnet dann für diese Runde mit vier.
    void vierTaenze()
    {
        std::string f;
        Turnier t = turnier("Einzel", 193, 9, "WDSF Open");
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        const auto weiter = [&](int ri) {
            Runde &r = t.runden[static_cast<std::size_t>(ri)];
            const int n = r.zuQualifizieren;
            for (auto &tanz : r.wertungen)
                for (int i = 0; i < n; ++i)
                    std::fill(tanz[static_cast<std::size_t>(i)].begin(), tanz[static_cast<std::size_t>(i)].end(), 1);
            r.erfassteZettel = t.wertungsrichterIds;
            return legeNaechsteRundeAn(t, ri, n, Rundenart::Zwischenrunde, wdsf(), &f);
        };
        for (const char *tanz : {"Jive", "Paso Doble", "Rumba"}) {
            const int ri = static_cast<int>(t.runden.size()) - 1;
            QVERIFY(t.runden[static_cast<std::size_t>(ri)].taenze.empty());
            QCOMPARE(t.runden[static_cast<std::size_t>(ri)].wertungen.size(), std::size_t(5));
            QCOMPARE(faelligerTanz(t, ri, wdsf()), std::string(tanz));
            QVERIFY(tanzWeglassenHinweise(t, ri, tanz, wdsf()).empty()); // vier sind hier regelgerecht
            QCOMPARE(lasseTanzWeg(t, ri, tanz, "Kim"), std::string());
            QCOMPARE(t.runden[static_cast<std::size_t>(ri)].wertungen.size(), std::size_t(4));
            QVERIFY2(weiter(ri), f.c_str());
        }
        QCOMPARE(t.runden[3].startnummern.size(), std::size_t(48));
        QVERIFY(t.runden[3].taenze.empty() && faelligerTanz(t, 3, wdsf()).empty());
        // Zeitplan: ohne Entscheidung fünf, mit ihr vier, die übrigen Runden weiter fünf.
        Veranstaltung v;
        v.datumVon = "2027-05-01";
        v.turniere.push_back(turnier("Einzel", 70, 9, "WDSF Open"));
        for (const Planrunde &p : planrunden(v, v.turniere[0]))
            QCOMPARE(p.taenze.size(), std::size_t(5));
        QVERIFY(legeErsteRundeAn(v.turniere[0], true, wdsf(), &f));
        QCOMPARE(planrunden(v, v.turniere[0]).at(0).taenze.size(), std::size_t(5));
        QVERIFY(lasseTanzWeg(v.turniere[0], 0, "Jive", "Kim").empty());
        QCOMPARE(planrunden(v, v.turniere[0]).at(0).taenze.size(), std::size_t(4));
        QCOMPARE(planrunden(v, v.turniere[0]).at(1).taenze.size(), std::size_t(5));
        // Bis 60 Paare und beim DTV ist kein Tanz an der Reihe.
        Turnier k = turnier("Einzel", 60, 9, "WDSF Open");
        QVERIFY(legeErsteRundeAn(k, true, wdsf(), &f) && k.runden[0].taenze.empty() && faelligerTanz(k, 0, wdsf()).empty());
        QCOMPARE(tanzWeglassenHinweise(k, 0, "Jive", wdsf()).size(), std::size_t(1));
        Turnier dtv = turnier("Einzel", 70, 5, "OT", "Hauptgruppe");
        dtv.zulassung.clear();
        QVERIFY(legeErsteRundeAn(dtv, true, tso("2027"), &f) && dtv.runden[0].taenze.empty() && faelligerTanz(dtv, 0, tso("2027")).empty());
        // Änderbar: anderer Tanz oder alle fünf, aber nicht nur drei.
        Turnier c = turnier("Einzel", 70, 9, "WDSF Open");
        QVERIFY(legeErsteRundeAn(c, true, wdsf(), &f));
        QVERIFY(setzeTanzfolge(c, 0, {"Samba", "Rumba", "Paso Doble", "Jive"}).empty());
        QVERIFY(setzeTanzfolge(c, 0, c.taenze).empty() && c.runden[0].taenze.empty() && c.runden[0].wertungen.size() == 5);
        QVERIFY(!setzeTanzfolge(c, 0, {"Samba", "Rumba", "Jive"}).empty());
        // Je Tanz gelost und ein anderer Tanz kommt dazu: Die Auslosung entfällt.
        QVERIFY(setzeTanzfolge(c, 0, {"Samba", "Rumba", "Paso Doble", "Jive"}).empty());
        loseRunde(c, c.runden[0], Losart::JeTanz, 7, 3, "");
        QVERIFY(setzeTanzfolge(c, 0, {"Samba", "Cha-Cha-Cha", "Rumba", "Jive"}).empty() && !hatAuslosung(c.runden[0]));
    }

    // W9: vor der 96er-Runde eine Auslosung für alle Tänze, außer bei Meisterschaften, Cups (E.8.1.5) und Grand Slams (C.2.8.2).
    void losartGrosserFelder()
    {
        std::string f;
        const auto art = [&](const std::string &form, int paare, bool gewaehlt = false) {
            Turnier t = turnier("Einzel", paare, 9, form);
            t.losartGewaehlt = gewaehlt;
            return legeErsteRundeAn(t, true, wdsf(), &f) ? int(losartDerRunde(t, t.runden[0], wdsf())) : -1;
        };
        QCOMPARE(art("WDSF Open", 97), int(Losart::AlleTaenzeGleich));
        // Gleichstand auf Platz 96: 97 Paare, aber weiter die 96er-Runde.
        Turnier gl = turnier("Einzel", 150, 9, "WDSF Open");
        QVERIFY2(legeErsteRundeAn(gl, true, wdsf(), &f), f.c_str());
        gl.runden[0].zuQualifizieren = 96;
        gl.runden.push_back(gl.runden[0]);
        gl.runden[1].startnummern.resize(97);
        QCOMPARE(int(losartDerRunde(gl, gl.runden[1], wdsf())), int(Losart::JeTanz));
        QCOMPARE(int(losartDerRunde(gl, gl.runden[0], wdsf())), int(Losart::AlleTaenzeGleich));
        QCOMPARE(art("WDSF Open", 96), int(Losart::JeTanz));
        QCOMPARE(art("WDSF WM", 130), int(Losart::JeTanz));
        QCOMPARE(art("WDSF Grand Slam", 130), int(Losart::JeTanz)); // Rules C.2.8.2
        QCOMPARE(art("WDSF Open", 130, true), int(Losart::JeTanz)); // ausdrücklich so gewählt
        Veranstaltung v, w;
        v.turniere.push_back(turnier("Einzel", 2, 5, "WDSF Open"));
        v.turniere[0].losartGewaehlt = true;
        QVERIFY(ausJson(nachJson(v), w) && w.turniere[0].losartGewaehlt);
    }

    // W10: Tanzfolge und Solotänze der Grand Slams je Ort (Solo Dances 2026).
    void solofolgeJeOrt()
    {
        std::string f;
        Turnier t = turnier("Einzel", 6, 10, "WDSF Grand Slam");
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        QVERIFY(stelleRundeAufAjsUm(t, 0, wdsf(), &f) || istAjsRunde(t.runden[0]));
        const auto folgen = solofolgenDerOrte(t, wdsf());
        QCOMPARE(folgen.size(), std::size_t(5));
        QCOMPARE(solofolgeFuerOrt(folgen, "Stuttgart"), 2);
        QCOMPARE(solofolgeFuerOrt(folgen, "Rome"), 3);
        QCOMPARE(solofolgeFuerOrt(folgen, "Shanghai"), 4);
        QCOMPARE(solofolgeFuerOrt(folgen, "Romanshorn"), -1);
        QCOMPARE(solofolgeFuerOrt(folgen, ""), -1);
        QVERIFY2(setzeSolofolge(t, 0, folgen[2], wdsf(), &f), f.c_str());
        QCOMPARE(effektiveTaenze(t, t.runden[0]), (L{"Samba", "Rumba", "Cha-Cha-Cha", "Paso Doble", "Jive"}));
        std::vector<int> solo;
        for (int i = 0; i < 5; ++i)
            if (istSoloauftritt(t, t.runden[0], i))
                solo.push_back(i);
        QCOMPARE(solo, (std::vector<int>{1, 3}));
        QVERIFY(solofolgenDerOrte(turnier("Einzel", 6, 10, "WDSF WM"), wdsf()).empty());
    }

    // Letzte Station der Grand Slams (Schanghai): je Tanz drei Heats zu zwei Paaren, jeder einmal gegen jeden.
    void duellfinale()
    {
        std::string f;
        Turnier t = turnier("Einzel", 6, 11, "WDSF Grand Slam");
        QVERIFY2(legeErsteRundeAn(t, true, wdsf(), &f), f.c_str());
        QVERIFY(istAjsRunde(t.runden[0]) && t.runden[0].ajs.regeln.fassung == "24" && hatSolotaenze(t, t.runden[0]) && !istDuellfinale(t.runden[0]));
        const auto folgen = solofolgenDerOrte(t, wdsf());
        const Solofolge duell = folgen[static_cast<std::size_t>(solofolgeFuerOrt(folgen, "Schanghai"))];
        loseSolofolgen(t, t.runden[0], 1, "");
        QVERIFY2(setzeSolofolge(t, 0, duell, wdsf(), &f), f.c_str());
        Runde &r = t.runden[0];
        QVERIFY(istDuellfinale(r) && !hatSolotaenze(t, r) && !hatAuslosung(r));
        QCOMPARE(effektiveTaenze(t, r), t.taenze);
        for (int d = 0; d < 5; ++d) // wie veröffentlicht: zwei Werte je Wertungsrichter
            QCOMPARE(ajsSpalten(r.ajs, d).size(), std::size_t(2));

        std::set<Auslosung> verschieden;
        for (std::uint64_t w = 1; w <= 50; ++w) {
            loseDuelle(t, r, w, "2027-12-11T20:00:00");
            QVERIFY(duelleGelost(t, r) && r.auslosung.jeTanz);
            std::set<std::pair<int, int>> paare;
            for (const auto &tanz : r.auslosung.gruppen) {
                QCOMPARE(tanz.size(), std::size_t(3));
                for (const auto &heat : tanz) {
                    QCOMPARE(heat.size(), std::size_t(2));
                    paare.insert({heat[0], heat[1]});
                }
            }
            QCOMPARE(paare.size(), std::size_t(15));
            verschieden.insert(r.auslosung.gruppen);
        }
        QVERIFY(verschieden.size() > 45);
        const Auslosung los = r.auslosung.gruppen;
        loseDuelle(t, r, 50, "");
        QCOMPARE(r.auslosung.gruppen, los); // gleicher Startwert, gleiches Los

        Veranstaltung v, w;
        v.turniere.push_back(t);
        QVERIFY(ausJson(nachJson(v), w) && istDuellfinale(w.turniere[0].runden[0]));
        QCOMPARE(w.turniere[0].runden[0].auslosung.gruppen, los);

        // Von Hand: doppelte Begegnung und drei Paare fallen auf.
        Auslosung falsch = los;
        falsch[1] = falsch[0];
        QVERIFY(!duellHindernis(falsch).empty() && duellHindernis(los).empty());
        QVERIFY(!duellHindernis({{{1, 2, 3}, {4, 5, 6}}}).empty());
        r.auslosung.gruppen = falsch;
        QVERIFY(!duelleGelost(t, r));
        r.auslosung.gruppen = los;

        // Wandert ein Tanz, wandern seine Duelle mit.
        L andere = t.taenze;
        std::swap(andere[0], andere[4]);
        QCOMPARE(setzeTanzfolge(t, 0, andere), std::string());
        QVERIFY(duelleGelost(t, t.runden[0]) && t.runden[0].auslosung.gruppen[4] == los[0]);

        // Zieht ein Paar vor dem Finale zurück, tanzt sein Gegner allein; auch nach neuem Losen.
        Turnier rueck = t;
        rueck.runden[0].ausfaelle.push_back({3, 0, Ausfallart::NichtAngetreten});
        passeRundenauslosungAn(rueck, rueck.runden[0], antretendePaare(rueck.runden[0]));
        QVERIFY(duelleGelost(rueck, rueck.runden[0]));
        loseDuelle(rueck, rueck.runden[0], 9, "");
        QVERIFY(duelleGelost(rueck, rueck.runden[0]));
        for (const auto &tanz : rueck.runden[0].auslosung.gruppen)
            QCOMPARE(std::count_if(tanz.begin(), tanz.end(), [](const auto &h) { return h.size() == 1; }), 1);

        // Andere Fassung: bleibt ein Duell, auch die Auslosung (R4-TL-3). Solotänze oder Skating: keines mehr.
        Turnier alt = t;
        QVERIFY2(stelleRundeAufAjsUm(alt, 0, wdsf(), &f, "3.0"), f.c_str());
        QVERIFY(istDuellfinale(alt.runden[0]) && !hatSolotaenze(alt, alt.runden[0]) && duelleGelost(alt, alt.runden[0])
                && alt.runden[0].auslosung.gruppen == t.runden[0].auslosung.gruppen);
        Turnier solo = t;
        QVERIFY2(setzeSolofolge(solo, 0, folgen[0], wdsf(), &f), f.c_str());
        QVERIFY(!istDuellfinale(solo.runden[0]) && hatSolotaenze(solo, solo.runden[0]) && !hatAuslosung(solo.runden[0]));
        Turnier skating = t;
        QVERIFY2(stelleRundeAufKreuzeUm(skating, 0, &f), f.c_str());
        QVERIFY(!skating.runden[0].duell);
        QVERIFY(!setzeSolofolge(skating, 0, duell, wdsf(), &f) && !f.empty() && !skating.runden[0].duell);

        // Nur mit sechs Paaren und bevor etwas erfasst ist.
        Turnier fuenf = turnier("Einzel", 5, 11, "WDSF Grand Slam");
        QVERIFY2(legeErsteRundeAn(fuenf, true, wdsf(), &f), f.c_str());
        QVERIFY(!setzeSolofolge(fuenf, 0, duell, wdsf(), &f) && f.find("sechs") != std::string::npos);
        Turnier erfasst = turnier("Einzel", 6, 11, "WDSF Grand Slam");
        QVERIFY(legeErsteRundeAn(erfasst, true, wdsf(), &f));
        QVERIFY(setzeSolotaenze(erfasst, 0, {}, wdsf(), &f)); // auch ohne einen Solotanz
        setzeAjsWertung(erfasst.runden[0].ajs, 0, 1, 1, 800, -1);
        QVERIFY(!setzeSolofolge(erfasst, 0, duell, wdsf(), &f) && !istDuellfinale(erfasst.runden[0]));
    }
};

QTEST_GUILESS_MAIN(TstWdsfarten)
#include "tst_wdsfarten.moc"

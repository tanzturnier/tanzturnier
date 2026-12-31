// Testmodus (kern/testmodus.h): Erkennung am Veranstaltungsnamen und zufällig
// ausgefüllte Runden, die ohne Nacharbeit auswertbar sind.
#include "testregelwerk.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/stammdaten.h"
#include "kern/testmodus.h"

#include <algorithm>
#include <set>

using namespace tz;

namespace {

Turnier turnierMit(int paare, Rundenart art, int kreuze)
{
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.taenze = {"Langsamer Walzer", "Tango", "Quickstep"};
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    Runde r;
    r.art = art;
    r.zuQualifizieren = kreuze;
    for (int i = 0; i < paare; ++i)
        r.startnummern.push_back(100 + i);
    t.runden.push_back(r);
    normalisiere(t);
    return t;
}

int kreuze(const Runde &r, std::size_t d, std::size_t w)
{
    int n = 0;
    for (const auto &zeile : r.wertungen[d])
        n += zeile[w];
    return n;
}

} // namespace

class TstTestmodus : public QObject
{
    Q_OBJECT
private slots:
    void erkennung()
    {
        Veranstaltung v;
        for (const char *ja : {"Test: Herbstpokal", "test:x", "  TEST:", "Test:"}) {
            v.titel = ja;
            QVERIFY2(istTestveranstaltung(v), ja);
        }
        for (const char *nein : {"", "Test", "Testturnier: A", "Herbstpokal Test: A", "Test Herbstpokal"}) {
            v.titel = nein;
            QVERIFY2(!istTestveranstaltung(v), nein);
        }
    }

    void titelUmstellen()
    {
        QCOMPARE(titelMitTest(" Herbstpokal "), std::string("Test: Herbstpokal"));
        QCOMPARE(titelMitTest("test:Herbstpokal"), std::string("test:Herbstpokal")); // nicht doppelt
        QCOMPARE(titelOhneTest("Test: Herbstpokal"), std::string("Herbstpokal"));
        QCOMPARE(titelOhneTest("  TEST:test: Ball Test: A "), std::string("Ball Test: A"));
        QCOMPARE(titelOhneTest("Testball"), std::string("Testball"));
        QCOMPARE(titelOhneTest("Test:"), std::string());
    }

    void grosseKreuzrunde()
    {
        Turnier t = turnierMit(96, Rundenart::Vorrunde, 48);
        QVERIFY(fuelleRundeZufaellig(t, 0, 7) > 0);
        const Runde &r = t.runden[0];
        for (std::size_t d = 0; d < 3; ++d)
            for (std::size_t w = 0; w < 5; ++w)
                QCOMPARE(kreuze(r, d, w), 48);
        QVERIFY(kreuzrundeUnvollstaendig(t, r).empty());
        // Nichts mehr offen: zweiter Aufruf ändert nichts.
        const auto vorher = r.wertungen;
        QCOMPARE(fuelleRundeZufaellig(t, 0, 8), 0);
        QCOMPARE(r.wertungen, vorher);
        // Anderer Startwert, anderes Ergebnis.
        Turnier u = turnierMit(96, Rundenart::Vorrunde, 48);
        fuelleRundeZufaellig(u, 0, 8);
        QVERIFY(u.runden[0].wertungen != vorher);
    }

    void eingabenBleiben()
    {
        Turnier t = turnierMit(12, Rundenart::Vorrunde, 6);
        Runde &r = t.runden[0];
        r.wertungen[0][11][1] = 1;            // angefangener Zettel
        r.wertungen[0][3][0] = 1;             // vollständig vermerkter Zettel mit nur einem Kreuz
        setzeZettelErfasst(r, 1, true);
        r.ausfaelle.push_back({});
        r.ausfaelle.back().startnummer = 100; // ab dem zweiten Tanz ausgefallen
        r.ausfaelle.back().abTanz = 1;
        fuelleRundeZufaellig(t, 0, 3);
        QCOMPARE(r.wertungen[0][11][1], 1);
        QCOMPARE(kreuze(r, 0, 0), 1);
        QCOMPARE(kreuze(r, 1, 0), 0);
        QCOMPARE(kreuze(r, 0, 1), 6);
        for (std::size_t d = 1; d < 3; ++d)
            for (std::size_t w = 1; w < 5; ++w) {
                QCOMPARE(kreuze(r, d, w), 6);
                QCOMPARE(r.wertungen[d][0][w], 0);
            }
    }

    void kreuzsummen()
    {
        Turnier t = turnierMit(24, Rundenart::Vorrunde, 12);
        Runde &r = t.runden[0];
        r.eingabeart = Eingabeart::Kreuzsumme;
        QCOMPARE(fuelleRundeZufaellig(t, 0, 5), 24);
        QVERIFY(kreuzrundeUnvollstaendig(t, r).empty());
        int summe = 0;
        for (int x : r.kreuzsummen) {
            QVERIFY(x >= 0 && x <= 15);
            summe += x;
        }
        QCOMPARE(summe, 12 * 3 * 5);
        r.kreuzsummen[4] = -1;
        const auto vorher = r.kreuzsummen;
        QCOMPARE(fuelleRundeZufaellig(t, 0, 6), 1);
        QCOMPARE(r.kreuzsummen[3], vorher[3]);
    }

    void endrunde()
    {
        for (unsigned startwert = 0; startwert < 50; ++startwert) {
            Turnier t = turnierMit(7, Rundenart::Endrunde, 0);
            Runde &r = t.runden[0];
            r.wertungen[0][2][0] = 3;                                   // von Hand
            r.lifts.push_back({104, "Tango", 2});
            r.ausfaelle.push_back({});
            r.ausfaelle.back().startnummer = 106;
            r.ausfaelle.back().abTanz = 2;
            QVERIFY(fuelleRundeZufaellig(t, 0, startwert) > 0);
            QCOMPARE(r.wertungen[0][2][0], 3);
            const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
            QVERIFY2(e.auswertbar, e.fehler.empty() ? "unvollständig" : e.fehler.front().c_str());
        }
    }

    void ajs()
    {
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        Turnier t = turnierMit(12, Rundenart::Zwischenrunde, 6);
        t.turnierform = "WDSF World Open";
        t.startgruppe = "Adult";
        t.wertungsrichterIds = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
        normalisiere(t);
        std::string fehler;
        QVERIFY2(stelleRundeAufAjsUm(t, 0, *wdsf, &fehler, "3.0"), fehler.c_str());
        Runde &r = t.runden[0];
        r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Solo, AjsTanzart::Gruppe};
        r.ajs.toleranz = 150;
        setzeAjsWertung(r.ajs, 1, 100, 1, 925);
        QVERIFY(fuelleRundeZufaellig(t, 0, 11) > 0);
        QCOMPARE(ajsWertung(r.ajs, 1, 100, 1)->wert1, 925);
        for (const AjsEintrag &e : r.ajs.wertungen) {
            QCOMPARE(pruefeAjsWert(e.wert1, r.ajs.regeln), std::string());
            if (e.tanz == 1)
                QCOMPARE(pruefeAjsWert(e.wert2, r.ajs.regeln), std::string());
        }
        const AjsAuswertung a = werteAjsRunde(t, r);
        QVERIFY2(a.auswertbar, a.fehler.empty() ? "unvollständig" : a.fehler.front().c_str());
        QCOMPARE(fuelleRundeZufaellig(t, 0, 12), 0);
    }

    // AJS 24: Raster 0,1; Finale ohne doppelte Werte, Zwischenrunde ohne Gleichstand an der Grenze.
    void ajs24()
    {
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        for (const Rundenart art : {Rundenart::Zwischenrunde, Rundenart::Endrunde})
            for (unsigned saat = 1; saat <= 10; ++saat) {
                Turnier t = turnierMit(12, art, art == Rundenart::Endrunde ? 0 : 6);
                t.turnierform = "WDSF World Open";
                t.startgruppe = "Adult";
                t.wertungsrichterIds = {1, 2, 3, 4, 5, 6, 7, 8, 9};
                normalisiere(t);
                std::string fehler;
                QVERIFY2(stelleRundeAufAjsUm(t, 0, *wdsf, &fehler, "3.0"), fehler.c_str());
                Runde &r = t.runden[0];
                r.ajs.regeln = ajs24Regeln();
                r.ajs.kriterien = 2;
                r.ajs.gruppen = {t.wertungsrichterIds};
                r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Solo, AjsTanzart::Gruppe};
                QVERIFY(fuelleRundeZufaellig(t, 0, saat) > 0);
                const AjsAuswertung a = werteAjsRunde(t, r);
                QVERIFY2(a.auswertbar, a.fehler.empty() ? "unvollständig" : a.fehler.front().c_str());
            }
    }

    void testpaare()
    {
        for (const auto modus : {StartnummernModus::Einheitlich, StartnummernModus::JeTurnier}) {
            Veranstaltung v;
            v.startnummernModus = modus;
            v.turniere.resize(2);
            v.turniere[0].id = 1;
            v.turniere[1].id = 2;
            QCOMPARE(legeTeststarterAn(v, 0, 60, StarterArt::Paar), 60);
            QCOMPARE(legeTeststarterAn(v, 0, 5, StarterArt::Paar), 5); // kommt hinzu
            QCOMPARE(legeTeststarterAn(v, 1, 7, StarterArt::Paar), 7);
            QCOMPARE(v.starter.size(), std::size_t(72));
            QCOMPARE(v.turniere[0].meldungen.size(), std::size_t(65));
            QCOMPARE(v.turniere[1].meldungen.size(), std::size_t(7));
            std::set<int> nummern;
            for (const Meldung &m : v.turniere[0].meldungen)
                nummern.insert(m.startnummer);
            QCOMPARE(nummern.size(), std::size_t(65));
            QVERIFY(*nummern.begin() > 0);
            std::set<std::string> namen;
            for (const Starter &s : v.starter)
                namen.insert(s.partner.nachname);
            QCOMPARE(namen.size(), std::size_t(72));
            QCOMPARE(legeTeststarterAn(v, 2, 3, StarterArt::Paar), 0);
            QCOMPARE(legeTeststarterAn(v, 0, 0, StarterArt::Paar), 0);
        }
    }

    void starterart()
    {
        Turnier t;
        auto art = [&](const char *name, const Regelwerk &r) {
            t.wettbewerbsart = name;
            return starterartDesTurniers(t, r);
        };
        // Mitgelieferte Regeldatei: „Einzel“ sind einzelne Paare; Unbekanntes nach dem Namen.
        QVERIFY(art("Einzel", tso()) == StarterArt::Paar);
        QVERIFY(art("Formation", tso()) == StarterArt::Team);
        QVERIFY(art("Solo-Formation", tso()) == StarterArt::Team);
        QVERIFY(art("Mannschaft", tso()) == StarterArt::Team);
        QVERIFY(art("Solo", tso()) == StarterArt::Einzel);
        // Angabe der Regeldatei (Schema 2) geht vor.
        Regelwerk r = tso();
        r.ablaeufe.implizit = false;
        Artablauf a;
        a.art = "Kür";
        for (const auto &[wert, soll] : {std::pair("paar", StarterArt::Paar), std::pair("duo", StarterArt::Paar),
                                         std::pair("einzel", StarterArt::Einzel), std::pair("gruppe", StarterArt::Team),
                                         std::pair("mannschaft", StarterArt::Team)}) {
            a.teilnehmer.art = wert;
            r.ablaeufe.arten = {a};
            QVERIFY2(art("Kür", r) == soll, wert);
        }
        Veranstaltung v;
        v.turniere.resize(1);
        QCOMPARE(legeTeststarterAn(v, 0, 2, StarterArt::Team), 2);
        QCOMPARE(legeTeststarterAn(v, 0, 1, StarterArt::Einzel), 1);
        QVERIFY(v.starter[0].art == StarterArt::Team && v.starter[0].teamname == "Team Test-1" && v.starter[0].partner.nachname.empty());
        QVERIFY(v.starter[2].art == StarterArt::Einzel && v.starter[2].partner.nachname == "Test-3"
                && v.starter[2].partnerin.nachname.empty());
    }

    void ungueltigeRunde()
    {
        Turnier t;
        QCOMPARE(fuelleRundeZufaellig(t, -1, 1), 0);
        QCOMPARE(fuelleRundeZufaellig(t, 0, 1), 0);
    }
};

QTEST_GUILESS_MAIN(TstTestmodus)
#include "tst_testmodus.moc"

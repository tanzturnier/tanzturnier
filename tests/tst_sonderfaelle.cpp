// Tests für Qualifikation bei Gleichstand (src/kern/qualifikation.*), Ausfälle,
// Lift, Wertungsgericht (src/kern/sonderfaelle.*) und die Abschluss-Prüfliste
// (src/kern/abschluss.*). Alle Fälle sind SELBST KONSTRUIERT; die Regeln
// stammen aus DTV-TSO 2026 (F I 6.5, 6.7; C 12, 16, 19; D 2, 4, 7, 8, 11).

#include "testregelwerk.h"
#include "kern/abschluss.h"
#include "kern/auswertung.h"
#include "kern/qualifikation.h"
#include "kern/skating.h"
#include "kern/fundstellen.h"
#include "kern/sonderfaelle.h"

#include <QtTest>

#include <string>
#include <vector>

using namespace tz;

namespace {

const Schnittoption *option(const Schnittanalyse &a, int paare, Rundenziel z)
{
    for (const auto &o : a.optionen)
        if (o.paare == paare && o.ziel == z)
            return &o;
    return nullptr;
}

Zulaessigkeit zul(const Schnittanalyse &a, int paare, Rundenziel z)
{
    const Schnittoption *o = option(a, paare, z);
    return o ? o->zulaessigkeit : Zulaessigkeit::Unzulaessig;
}

bool enthaelt(const std::vector<std::string> &v, const std::string &teil)
{
    for (const auto &s : v)
        if (s.find(teil) != std::string::npos)
            return true;
    return false;
}

int fehlerZahl(const std::vector<Pruefhinweis> &h)
{
    int n = 0;
    for (const auto &x : h)
        n += x.schwere == Pruefhinweis::Schwere::Fehler ? 1 : 0;
    return n;
}

// Endrunde mit n Startern, jeder WR setzt Starter i auf Platz i+1.
std::vector<TanzWertungen> geordneteEndrunde(int taenze, int n, int wr)
{
    std::vector<TanzWertungen> w(static_cast<std::size_t>(taenze));
    for (auto &t : w)
        for (int s = 0; s < n; ++s)
            t.push_back(std::vector<int>(static_cast<std::size_t>(wr), s + 1));
    return w;
}

} // namespace

class TstSonderfaelle : public QObject
{
    Q_OBJECT

private slots:
    // --- Qualifikation ------------------------------------------------------
    void kreuzsummenErgebnis()
    {
        const auto e = ergebnisAusKreuzsummen({5, 9, 9, 2}, 2);
        QCOMPARE(e.kreuze, (std::vector<int>{5, 9, 9, 2}));
        QCOMPARE(e.moeglicheSchnitte, (std::vector<int>{2, 3, 4}));
    }

    void hoechstzahlZwischenrundenNachPaarzahl()
    {
        QCOMPARE(hoechstzahlZwischenrunden(48), 2);
        QCOMPARE(hoechstzahlZwischenrunden(49), 3);
        QCOMPARE(hoechstzahlZwischenrunden(79), 3); // TSO 2027 F I 6.5.1.1: ab 80, bis 2026 ab 97
        QCOMPARE(hoechstzahlZwischenrunden(96), 4);
        QCOMPARE(hoechstzahlZwischenrunden(113), 4); // Rückmeldung vom 30.12.2026: 80, dann 48
        QCOMPARE(hoechstzahlZwischenrunden(114), 5); // Kreuzvorgaben 6.5.4.6 mit der Hälfte-Regel
    }

    // 12 Paare, Gleichstand auf Platz 6/7: Endrunde mit 7 „kann", Zwischenrunde auch.
    void vorrunde12GleichstandBis7()
    {
        const auto e = ergebnisAusKreuzsummen({18, 17, 16, 15, 14, 10, 10, 5, 4, 3, 2, 1}, 6);
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 12;
        const auto a = analysiereSchnitte(e, 6, r);
        QCOMPARE(zul(a, 7, Rundenziel::Endrunde), Zulaessigkeit::Zulaessig);
        QCOMPARE(zul(a, 7, Rundenziel::Zwischenrunde), Zulaessigkeit::Zulaessig);
        QCOMPARE(zul(a, 5, Rundenziel::Endrunde), Zulaessigkeit::Unzulaessig); // < Hälfte
        QVERIFY(a.vorschlag >= 0);
        QCOMPARE(a.optionen[a.vorschlag].paare, 7);
        QCOMPARE(a.optionen[a.vorschlag].ziel, Rundenziel::Endrunde);
        QVERIFY(pruefeSchnittwahl(a, 7, Rundenziel::Endrunde).empty());
        QVERIFY(pruefeSchnittwahl(a, 7, Rundenziel::Zwischenrunde).empty());
        QVERIFY(enthaelt(pruefeSchnittwahl(a, 6, Rundenziel::Endrunde), "gleicher Kreuzzahl"));
        QVERIFY(enthaelt(pruefeSchnittwahl(a, 8, Rundenziel::Zwischenrunde), "nur bis Platz 7"));
    }

    // 12 Paare, Gleichstand auf 6 bis 8: Zwischenrunde Pflicht (6.5.4.4).
    void vorrunde12GleichstandBis8()
    {
        const auto e = ergebnisAusKreuzsummen({18, 17, 16, 15, 14, 10, 10, 10, 4, 3, 2, 1}, 6);
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 12;
        const auto a = analysiereSchnitte(e, 6, r);
        QCOMPARE(zul(a, 8, Rundenziel::Zwischenrunde), Zulaessigkeit::Zulaessig);
        QCOMPARE(zul(a, 9, Rundenziel::Zwischenrunde), Zulaessigkeit::Zulaessig);
        QVERIFY(option(a, 8, Rundenziel::Endrunde) == nullptr);
        QCOMPARE(zul(a, 5, Rundenziel::Endrunde), Zulaessigkeit::Unzulaessig);
        QCOMPARE(a.optionen[a.vorschlag].paare, 8);
        QVERIFY(pruefeSchnittwahl(a, 9, Rundenziel::Zwischenrunde).empty());
        QVERIFY(!pruefeSchnittwahl(a, 5, Rundenziel::Endrunde).empty());
    }

    // Ohne Gleichstand: Endrunde mit 6 ist Pflicht, 7 und Zwischenrunde nicht.
    void vorrunde12OhneGleichstand()
    {
        const auto e = ergebnisAusKreuzsummen({18, 17, 16, 15, 14, 13, 10, 9, 4, 3, 2, 1}, 6);
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 12;
        const auto a = analysiereSchnitte(e, 6, r);
        QCOMPARE(zul(a, 6, Rundenziel::Endrunde), Zulaessigkeit::Pflicht);
        QCOMPARE(zul(a, 7, Rundenziel::Endrunde), Zulaessigkeit::Unzulaessig);
        QCOMPARE(zul(a, 8, Rundenziel::Zwischenrunde), Zulaessigkeit::Unzulaessig);
        QCOMPARE(zul(a, 12, Rundenziel::Zwischenrunde), Zulaessigkeit::Unzulaessig); // alle 12
        QVERIFY(!pruefeSchnittwahl(a, 12, Rundenziel::Zwischenrunde).empty());
        QCOMPARE(a.optionen[a.vorschlag].paare, 6);
        QVERIFY(!pruefeSchnittwahl(a, 7, Rundenziel::Endrunde).empty());
    }

    // Nach einer Zwischenrunde: Gleichstand bis 7 → Endrunde mit 7 Pflicht.
    void nachZwischenrundeGleichstandBis7()
    {
        const auto e = ergebnisAusKreuzsummen({18, 17, 16, 15, 14, 10, 10, 5, 4, 3, 2, 1}, 6);
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 24;
        r.getanzteZwischenrunden = 1;
        const auto a = analysiereSchnitte(e, 6, r);
        QCOMPARE(zul(a, 7, Rundenziel::Endrunde), Zulaessigkeit::Pflicht);
        QCOMPARE(zul(a, 7, Rundenziel::Zwischenrunde), Zulaessigkeit::Unzulaessig);
        QVERIFY(!pruefeSchnittwahl(a, 7, Rundenziel::Zwischenrunde).empty());
    }

    // Nach der zweiten Zwischenrunde: Gleichstand 5 bis 8 → größtmögliche Endrunde (4).
    void nachZweiterZwischenrundeGleichstandBis8()
    {
        const auto e = ergebnisAusKreuzsummen({18, 17, 16, 15, 10, 10, 10, 10, 4, 3, 2, 1}, 6);
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 48;
        r.getanzteZwischenrunden = 2;
        const auto a = analysiereSchnitte(e, 6, r);
        QCOMPARE(zul(a, 4, Rundenziel::Endrunde), Zulaessigkeit::Pflicht); // Hälfte ausgesetzt
        QCOMPARE(zul(a, 8, Rundenziel::Zwischenrunde), Zulaessigkeit::Unzulaessig);
        QCOMPARE(a.optionen[a.vorschlag].paare, 4);
    }

    // Nach der ersten Zwischenrunde, Gleichstand bis 8: nicht geregelt → Turnierleitung.
    void nachErsterZwischenrundeGleichstandBis8()
    {
        const auto e = ergebnisAusKreuzsummen({18, 17, 16, 15, 14, 10, 10, 10, 4, 3, 2, 1}, 6);
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 24;
        r.getanzteZwischenrunden = 1;
        const auto a = analysiereSchnitte(e, 6, r);
        QCOMPARE(zul(a, 8, Rundenziel::Zwischenrunde), Zulaessigkeit::Turnierleitung);
        QCOMPARE(zul(a, 5, Rundenziel::Endrunde), Zulaessigkeit::Unzulaessig); // Hälfte
        QCOMPARE(a.vorschlag, -1);
        const auto g = pruefeSchnittwahl(a, 8, Rundenziel::Zwischenrunde);
        QCOMPARE(g.size(), std::size_t(1));
        QVERIFY(g[0].rfind("Hinweis:", 0) == 0);
    }

    // Zwischenrunde mit Teiler 24, Gleichstand auf 24 bis 26 (6.5.4.3).
    void gleichstandAmTeiler()
    {
        std::vector<int> s;
        for (int i = 0; i < 23; ++i)
            s.push_back(100 - i);
        s.insert(s.end(), {50, 50, 50, 10, 9, 8, 7});
        const auto e = ergebnisAusKreuzsummen(s, 24);
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 30;
        const auto a = analysiereSchnitte(e, 24, r);
        QCOMPARE(zul(a, 26, Rundenziel::Zwischenrunde), Zulaessigkeit::Pflicht);
        QCOMPARE(zul(a, 23, Rundenziel::Zwischenrunde), Zulaessigkeit::Unzulaessig);
        QCOMPARE(zul(a, 27, Rundenziel::Zwischenrunde), Zulaessigkeit::Turnierleitung);
        QCOMPARE(zul(a, 6, Rundenziel::Endrunde), Zulaessigkeit::Unzulaessig);
        QCOMPARE(a.optionen[a.vorschlag].paare, 26);
        QVERIFY(enthaelt(pruefeSchnittwahl(a, 23, Rundenziel::Zwischenrunde), "Teiler"));
    }

    // 6.5.4.1: mindestens die Hälfte; nach Gleichstand am Teiler ausgesetzt (6.5.4.3).
    void haelfteRegel()
    {
        std::vector<int> s;
        for (int i = 0; i < 26; ++i)
            s.push_back(100 - i);
        const auto e = ergebnisAusKreuzsummen(s, 12);
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 48;
        r.getanzteZwischenrunden = 1;
        auto a = analysiereSchnitte(e, 12, r);
        QCOMPARE(zul(a, 12, Rundenziel::Zwischenrunde), Zulaessigkeit::Unzulaessig);
        QCOMPARE(zul(a, 13, Rundenziel::Zwischenrunde), Zulaessigkeit::Turnierleitung);
        r.gleichstandAmTeilerVorher = true;
        a = analysiereSchnitte(e, 12, r);
        QCOMPARE(zul(a, 12, Rundenziel::Zwischenrunde), Zulaessigkeit::Pflicht);
    }

    // 6.5.1.1: höchstens zwei Zwischenrunden bei weniger als 49 Paaren.
    void hoechstensZweiZwischenrunden()
    {
        std::vector<int> s;
        for (int i = 0; i < 14; ++i)
            s.push_back(100 - i);
        const auto e = ergebnisAusKreuzsummen(s, 12);
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 48;
        r.getanzteZwischenrunden = 2;
        const auto a = analysiereSchnitte(e, 12, r);
        QCOMPARE(zul(a, 12, Rundenziel::Zwischenrunde), Zulaessigkeit::Unzulaessig);
    }

    void einladungsturnierFreieWahl()
    {
        const auto e = ergebnisAusKreuzsummen({9, 8, 7, 6, 5, 4, 3, 2, 1}, 6);
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 9;
        r.auswahlDurchTurnierleiter = true;
        const auto a = analysiereSchnitte(e, 6, r);
        QCOMPARE(zul(a, 3, Rundenziel::Endrunde), Zulaessigkeit::Zulaessig);
        QCOMPARE(zul(a, 7, Rundenziel::Endrunde), Zulaessigkeit::Zulaessig);
        QCOMPARE(zul(a, 2, Rundenziel::Endrunde), Zulaessigkeit::Unzulaessig);
    }

    // Nach Ausfällen sind nur zwei Paare da: „mindestens drei“ ginge nie, die Turnierleitung nimmt beide.
    void einladungsturnierMitZweiUebrigen()
    {
        const auto e = ergebnisAusKreuzsummen({9, 8}, 3);
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 5;
        r.auswahlDurchTurnierleiter = true;
        QCOMPARE(zul(analysiereSchnitte(e, 3, r), 2, Rundenziel::Endrunde), Zulaessigkeit::Turnierleitung);
    }

    // Zweite Zwischenrunde, Vorgabe über 6 und alle gleich: Irgendeine Zahl muss gehen.
    void keineZahlAuchBeiGroesseremTeiler()
    {
        const auto e = ergebnisAusKreuzsummen(std::vector<int>(14, 5), 7);
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 48;
        r.getanzteZwischenrunden = 2;
        QCOMPARE(zul(analysiereSchnitte(e, 7, r), 14, Rundenziel::Zwischenrunde), Zulaessigkeit::Turnierleitung);
    }

    void kleinesFeldAlleInDieEndrunde()
    {
        const auto e = ergebnisAusKreuzsummen({0, 0, 0, 0, 0}, 5); // General Look
        Schnittrahmen r;
        r.regeln = &tso();
        r.paareDerVorrunde = 5;
        const auto a = analysiereSchnitte(e, 5, r);
        QCOMPARE(zul(a, 5, Rundenziel::Endrunde), Zulaessigkeit::Pflicht);
        QCOMPARE(a.optionen.size(), std::size_t(1));
    }

    // --- Paar fällt aus -----------------------------------------------------
    void ausfallKreuzrunde()
    {
        Kreuzwertungen w(2, std::vector<std::vector<int>>(3, std::vector<int>(3, 1)));
        trageAusfallInKreuzrundeEin(w, 1, 1);
        QCOMPARE(w[0][1], (std::vector<int>{1, 1, 1}));
        QCOMPARE(w[1][1], (std::vector<int>{0, 0, 0}));
        QCOMPARE(w[1][0], (std::vector<int>{1, 1, 1}));
        trageAusfallInKreuzrundeEin(w, 7, 0); // unbekannter Starter: nichts passiert
        QCOMPARE(w[0][2], (std::vector<int>{1, 1, 1}));
    }

    void ausfallEndrundeEinPaar()
    {
        // Starter 0 gewinnt Tanz 1 und bricht in Tanz 2 ab; die anderen rücken auf.
        auto w = geordneteEndrunde(2, 4, 3);
        w[1] = {{1, 1, 1}, {1, 1, 1}, {2, 2, 2}, {3, 3, 3}};
        trageAusfallInEndrundeEin(w, 0, 1);
        QCOMPARE(w[0][0], (std::vector<int>{1, 1, 1}));
        QCOMPARE(w[1][0], (std::vector<int>{4, 4, 4}));
        QVERIFY(pruefeEndrunde(w).empty());
        QVERIFY(pruefeEndrundeMitAusfaellen(w, {{0, 1}}).empty());
        QVERIFY(!pruefeEndrundeMitAusfaellen(w, {{0, 0}}).empty()); // Tanz 1 hatte er getanzt
    }

    // Zwei Paare fallen im selben Tanz aus: beide schlechteste Wertung (6.7.5).
    void ausfallEndrundeZweiPaare()
    {
        std::vector<TanzWertungen> w{{{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}}};
        trageAusfallInEndrundeEin(w, 2, 0);
        trageAusfallInEndrundeEin(w, 3, 0);
        QVERIFY(!pruefeEndrunde(w).empty()); // die normale Prüfung lehnt das ab
        QVERIFY(pruefeEndrundeMitAusfaellen(w, {{2, 0}, {3, 0}}).empty());
        const auto p = werteTanz(w[0]);
        QCOMPARE(p, (std::vector<double>{1, 2, 3.5, 3.5}));
    }

    void ausfallOhneSchlechtesteWertungErkannt()
    {
        std::vector<TanzWertungen> w{{{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}};
        const auto h = pruefeEndrundeMitAusfaellen(w, {{1, 0}});
        QVERIFY(enthaelt(h, "schlechteste Wertung 3"));
    }

    void vermerkUndTurnierbericht()
    {
        const std::vector<std::string> taenze{"Langsamer Walzer", "Tango", "Wiener Walzer"};
        Ausfall a{12, 1, 2, Ausfallart::Aufgabe, false, {}};
        QCOMPARE(ergebnisvermerk(a, taenze), std::string("Aufgabe ab Tanz 3 (Wiener Walzer) in Runde 2"));
        QVERIFY(gehoertInTurnierbericht(a));
        Ausfall n{12, 0, 0, Ausfallart::NichtAngetreten, true, {}};
        QCOMPARE(ergebnisvermerk(n, taenze), std::string("Nicht angetreten (entschuldigt) zu Runde 1"));
        QVERIFY(!gehoertInTurnierbericht(n));
        n.entschuldigt = false;
        QVERIFY(gehoertInTurnierbericht(n)); // C 12.5
        Ausfall d{12, 0, 0, Ausfallart::Disqualifikation, false, {}};
        QVERIFY(enthaelt(pruefeAusfall(d, 5), "C 19.2"));
        d.begruendung = "Lift (Mehrheit WR)";
        QVERIFY(pruefeAusfall(d, 5).empty());
        QVERIFY(!pruefeAusfall({12, 0, 5, Ausfallart::Aufgabe, false, {}}, 5).empty());
    }

    void lift()
    {
        QVERIFY(liftMehrheit({true, true, false}));
        QVERIFY(!liftMehrheit({true, false, false}));
        QVERIFY(!liftMehrheit({true, true, false, false}));
        QVERIFY(!liftMehrheit({}));
        std::vector<TanzWertungen> w{{{1, kLift, 1}, {2, 1, 2}, {3, 3, 3}}};
        QCOMPARE(ersetzeLiftInEndrunde(w), 1);
        QCOMPARE(w[0][0][1], 3);
    }

    // --- Wertungsgericht ----------------------------------------------------
    void wertungsgerichtAnzahl()
    {
        Wertungsgerichtslage l;
        l.sollAnzahl = 5;
        l.wertungsrichter = {{"A", "V1", ""}, {"B", "V2", ""}, {"C", "V3", ""}};
        auto h = pruefeWertungsgericht(l);
        QCOMPARE(fehlerZahl(h), 0);
        QCOMPARE(h.size(), std::size_t(1)); // Warnung: Genehmigung D 8.1.8
        l.abweichungGenehmigt = true;
        QVERIFY(pruefeWertungsgericht(l).empty());
        l.wertungsrichter.push_back({"D", "V4", ""});
        QCOMPARE(fehlerZahl(pruefeWertungsgericht(l)), 1); // gerade
        l.wertungsrichter.resize(2);
        QVERIFY(fehlerZahl(pruefeWertungsgericht(l)) >= 2); // < 3 und gerade
    }

    // Formation und AJS: zwei gleich große Gruppen, gerade Zahl ist richtig. Auch,
    // wenn die Regelfassung die Formation nicht kennt (WM am 19.12.2026, Fassung 2026).
    void geradeZahlBeiFormationUndAjs()
    {
        Veranstaltung v;
        v.datumVon = "2026-12-19";
        Turnier t;
        t.datum = "2026-12-19";
        t.turnierform = "WDSF WM";
        t.wettbewerbsart = "Formation";
        for (int i = 0; i < 10; ++i) {
            Wertungsrichter w;
            w.id = i + 1;
            w.kennung = std::string(1, static_cast<char>('A' + i));
            v.wertungsrichter.push_back(w);
            t.wertungsrichterIds.push_back(w.id);
        }
        QVERIFY(pruefeWertungsgericht(wertungsgerichtslage(v, t, 0)).empty());
        t.turnierform = "LT"; // DTV-Formation (D 8.1.9)
        QVERIFY(pruefeWertungsgericht(wertungsgerichtslage(v, t, 0)).empty());

        t.wettbewerbsart = "Einzel";
        QVERIFY(enthaelt({pruefeWertungsgericht(wertungsgerichtslage(v, t, 0)).at(0).text}, "TSO D 8.1.1"));
        t.turnierform = "WDSF SubKM"; // Skating: Hinweis bleibt, aber ohne TSO
        const auto h = pruefeWertungsgericht(wertungsgerichtslage(v, t, 0));
        QCOMPARE(h.size(), std::size_t(1));
        QVERIFY(h[0].text.find("Gerade Zahl") == 0 && h[0].text.find("TSO") == std::string::npos);
        Runde r;
        r.verfahren = Wertungsverfahren::Ajs;
        t.runden.push_back(r);
        QVERIFY(pruefeWertungsgericht(wertungsgerichtslage(v, t, 0)).empty());
    }

    void wertungsgerichtVereine()
    {
        Wertungsgerichtslage l;
        l.sollAnzahl = 5;
        l.wertungsrichter = {{"A", "X", ""}, {"B", "X", ""}, {"C", "V3", ""}, {"D", "V4", ""}, {"E", "V5", ""}};
        QVERIFY(pruefeWertungsgericht(l).empty());
        l.vereineDerStarter = {"X"};
        QCOMPARE(fehlerZahl(pruefeWertungsgericht(l)), 1);
        l.wdsf = true; // keine Vereinsregel, auch nicht bei dreien mit „Germany“ als Verein
        l.wertungsrichter[2].verein = "X";
        QVERIFY(pruefeWertungsgericht(l).empty());
        l.wdsf = false;
        l.wertungsrichter[2].verein = "V3";
        l.vereineDerStarter.clear();
        l.wertungsrichter[3].verein = "V3"; // zweites Doppel
        QCOMPARE(fehlerZahl(pruefeWertungsgericht(l)), 1);
        Wertungsgerichtslage drei;
        drei.sollAnzahl = 3;
        drei.wertungsrichter = {{"A", "X", ""}, {"B", "X", ""}, {"C", "V3", ""}};
        QCOMPARE(fehlerZahl(pruefeWertungsgericht(drei)), 1); // erst ab fünf zulässig
    }

    // Derselbe Verein in anderer Schreibweise: Hinweis statt Fehler, denn ob es derselbe ist, weiß das Programm nicht.
    // Befund BC-08 vom 2026-12-31.
    void vereineInAehnlicherSchreibweise()
    {
        for (const auto &[a, b, aehnlich] :
             {std::tuple{"TSC Beispiel", "TSC Beispiel e.V.", true}, std::tuple{"TSC Beispiel", "tsc  beispiel e. V.", true}, std::tuple{"TSC Blau-Gold", "TSC Blau Gold eV", true},
              std::tuple{"TSC Grün-Weiß", "TSC Gruen-Weiss", true}, std::tuple{"TSC Beispiel", "TSC Beispiel", false}, std::tuple{"TSC Beispiel", "1. TSC Beispiel", false},
              std::tuple{"TSC Beispiel", "TC Beispiel", false}, std::tuple{"TSC Beispiel", "TSC Beispielstadt", false}, std::tuple{"TSC Rot-Gold", "TSC Rot-Weiß", false}})
            QVERIFY2(vereinAehnlich({a, "", ""}, {b, "", ""}) == aehnlich, b);
        // Gleicher Name, anderer Landesverband: zwei Vereine
        QVERIFY(!vereinAehnlich({"TSC Rot-Gold", "TBW", ""}, {"TSC Rot-Gold e.V.", "HTV", ""}));
        QVERIFY(vereinAehnlich({"TSC Rot-Gold", "TBW", ""}, {"TSC Rot-Gold e.V.", "TBW", ""}));

        Wertungsgerichtslage l;
        l.sollAnzahl = 5;
        l.wertungsrichter = {{"A", "TSC Beispiel", ""}, {"B", "TSC Beispiel e.V.", ""}, {"C", "V3", ""}, {"D", "V4", ""}, {"E", "V5", ""}};
        QVERIFY(pruefeWertungsgericht(l).empty()); // zwei eines Vereins, niemand startet: erlaubt
        for (const char *starter : {"TSC Beispiel", "TSC Beispiel e.V.", "TSC BEISPIEL"}) {
            l.vereineDerStarter = {starter};
            l.startervereine = {{starter, "", ""}};
            const auto h = pruefeWertungsgericht(l);
            QCOMPARE(h.size(), std::size_t(1));
            QCOMPARE(h[0].schwere, Pruefhinweis::Schwere::Warnung);
            QVERIFY2(h[0].text.find("„TSC Beispiel“, „TSC Beispiel e.V.“") != std::string::npos && h[0].text.find("D 8.3.3") != std::string::npos, h[0].text.c_str());
        }
        // Zwei gleich geschriebene, das startende Paar anders
        l.wertungsrichter[1].verein = "TSC Beispiel";
        QCOMPARE(pruefeWertungsgericht(l).size(), std::size_t(1));
        l.startervereine = {{"TSC Beispiel", "", ""}, {"TSC BEISPIEL", "", ""}};
        l.vereineDerStarter = {"TSC Beispiel", "TSC BEISPIEL"}; // schon ein Fehler: nicht noch ein Hinweis
        QCOMPARE(pruefeWertungsgericht(l).size(), std::size_t(1));
        QCOMPARE(fehlerZahl(pruefeWertungsgericht(l)), 1);
        // Zweites Doppel nur in anderer Schreibweise
        l.vereineDerStarter.clear();
        l.startervereine.clear();
        l.wertungsrichter[3].verein = "V3 e.V.";
        QCOMPARE(pruefeWertungsgericht(l).size(), std::size_t(1));
        l.wdsf = true;
        QVERIFY(pruefeWertungsgericht(l).empty());
        l.wdsf = false;
        // Kein Wertungsrichter aus einem teilnehmenden Verein (G I 11.13.2)
        l.wertungsrichter[1].verein = "V2";
        l.wertungsrichter[3].verein = "V4";
        l.startervereine = {{"TSC Beispiel e. V.", "", ""}};
        QVERIFY(pruefeWertungsgericht(l).empty());
        l.neutralFundstelle = "TSO G I 11.13.2";
        const auto h = pruefeWertungsgericht(l);
        QVERIFY(h.size() == 1 && h[0].schwere == Pruefhinweis::Schwere::Warnung && h[0].text.find("G I 11.13.2") != std::string::npos);
    }

    void wertungsrichterTanztSelbst()
    {
        Wertungsgerichtslage l;
        l.sollAnzahl = 3;
        l.wertungsrichter = {{"A", "V1", "p1"}, {"B", "V2", "p2"}, {"C", "V3", "p3"}};
        l.personenAktivAmTag = {"p2"};
        QVERIFY(enthaelt({pruefeWertungsgericht(l)[0].text}, "D 11.10"));
        l.wertungsrichter[2].kennung = "A";
        QCOMPARE(fehlerZahl(pruefeWertungsgericht(l)), 2);
    }

    void wertungsrichterFaelltAus()
    {
        QCOMPARE(fehlerZahl(pruefeWertungsrichterAusfall(5, 1, 5)), 1); // 4: gerade
        const auto bsw = tz::pruefeWertungsrichterAusfall(5, 1, 5, tso(), {3, 5, 7}, true, true); // Breitensport: ohne TSO
        QCOMPARE(fehlerZahl(bsw), 0);
        for (const auto &x : bsw)
            QVERIFY2(x.text.find("TSO") == std::string::npos && x.text.find("D 8") == std::string::npos, x.text.c_str());
        // Mit den Zahlen der Turnierform: Formation nennt D 8.1.9, die DM keine Genehmigung, LM mit fünf ist vorgesehen.
        const auto text = [](int vorher, int fort, std::vector<int> zulaessig, bool genehmigung) {
            std::string s;
            for (const auto &x : pruefeWertungsrichterAusfall(vorher, fort, zulaessig.back(), tso(), zulaessig, genehmigung))
                s += x.text + "\n";
            return s;
        };
        for (int fort : {1, 2}) {
            const std::string s = text(6, fort, {6}, true);
            QVERIFY2(s.find("D 8.1.9") != std::string::npos && s.find("D 8.1.8") == std::string::npos, s.c_str());
        }
        QVERIFY(text(8, 2, {6}, true).find("gerade Zahl") == std::string::npos);
        QVERIFY(text(9, 2, {9}, false).find("D 8.1.8") == std::string::npos);
        QVERIFY(text(9, 2, {9}, false).find("vorgesehen sind 9") != std::string::npos);
        QVERIFY(text(7, 2, {5, 7}, true).find("Genehmigung") == std::string::npos);
        auto h = pruefeWertungsrichterAusfall(5, 2, 5);
        QCOMPARE(fehlerZahl(h), 0);
        QCOMPARE(h.size(), std::size_t(2)); // D 8.2 + Genehmigung
        QCOMPARE(fehlerZahl(pruefeWertungsrichterAusfall(3, 1, 3)), 1);
        // Unter drei: kein Weiterwerten, auch nicht im Hinweistext; vier sind möglich, mit Warnung.
        QVERIFY(!enthaelt({pruefeWertungsrichterAusfall(3, 1, 3)[0].text}, "ist möglich"));
        QVERIFY(enthaelt({pruefeWertungsrichterAusfall(3, 1, 3)[1].text}, "gesperrt"));
        QVERIFY(enthaelt({pruefeWertungsrichterAusfall(5, 1, 5)[0].text}, "ist möglich"));
        QVERIFY(enthaelt({pruefeWertungsrichterAusfall(7, 2, 7)[0].text}, "D 8.2"));
        // Unter der Sollzahl: Hinweis auf die Genehmigung D 8.1.8; Turnierbericht je Fassung.
        QVERIFY(enthaelt({pruefeWertungsrichterAusfall(7, 2, 7)[1].text}, "D 8.1.8"));
        QVERIFY(enthaelt({pruefeWertungsrichterAusfall(5, 1, 5, "2026")[0].text}, "C 16.2"));
        QVERIFY(!enthaelt({pruefeWertungsrichterAusfall(5, 1, 5, "2026")[0].text}, "C 16.3.2"));
    }

    // F2 (TSO D 4.4, D 6.2, D 8.2): Ersatz vor Beginn durch den Turnierleiter,
    // danach durch die Chairperson; ist keine benannt, Warnung statt Sperre – in beiden Fassungen.
    void ersatzwertungsrichter()
    {
        for (const std::string f : {"2026", "2027"}) {
            const auto vor = pruefeWertungsrichterErsatz(false, false, f);
            QCOMPARE(vor.regel, Ersatzregel::TurnierleiterDarf);
            QVERIFY(enthaelt({vor.text}, "D 4.4"));
            const auto mit = pruefeWertungsrichterErsatz(true, true, f);
            QCOMPARE(mit.regel, Ersatzregel::NurDurchChairperson);
            QVERIFY(enthaelt({mit.text}, "D 8.2") && enthaelt({mit.text}, "D 6.2"));
            const auto ohne = pruefeWertungsrichterErsatz(true, false, f);
            QCOMPARE(ohne.regel, Ersatzregel::OhneChairperson);
            QVERIFY(enthaelt({ohne.text}, "D 8.2") && enthaelt({ohne.text}, "D 6.2"));
            QVERIFY(enthaelt({ohne.text}, "keine benannt") && enthaelt({ohne.text}, "wer entschieden hat"));
            QVERIFY(enthaelt({ohne.text}, f == "2026" ? "C 16.2" : "C 16.3.2"));
            // Behauptet weder ein Verbot ohne Chairperson noch eine Erlaubnis.
            QVERIFY(!enthaelt({ohne.text}, "gesperrt") && !enthaelt({ohne.text}, "nur die Chairperson"));
        }
        // WDSF: eigener Text, ohne Fundstellen der TSO.
        Regelwerk werk;
        werk.regeln.zustaendig.ersatzNachBeginn = "chairperson";
        werk.verband = "WDSF";
        const auto wdsf = pruefeWertungsrichterErsatz(true, false, werk);
        QCOMPARE(wdsf.regel, Ersatzregel::OhneChairperson);
        QVERIFY(enthaelt({wdsf.text}, "keine benannt") && enthaelt({wdsf.text}, "wer entschieden hat"));
        QVERIFY(!enthaelt({wdsf.text}, "TSO") && !enthaelt({wdsf.text}, "D 8.2"));
    }

    // F1 (TSO D 8.1, D 8.1.8): Genehmigung nur unterhalb der vorgesehenen Zahlen
    // und nur, wo die Turnierform sie kennt.
    void wertungsrichterzahlGenehmigung()
    {
        // OT: 5 vorgesehen, 3 nur mit Genehmigung.
        auto p = pruefeWertungsrichterzahl(3, {5}, true, "Offenes Turnier");
        QCOMPARE(p.status, WrZahl::GenehmigungNoetig);
        QVERIFY(enthaelt({p.text}, "D 8.1.8") && enthaelt({p.text}, "Offenes Turnier"));
        QCOMPARE(pruefeWertungsrichterzahl(5, {5}, true, "OT").status, WrZahl::InOrdnung);
        QCOMPARE(pruefeWertungsrichterzahl(7, {5}, true, "OT").status, WrZahl::InOrdnung); // D 8.1.7: Hinweis woanders
        // EL: 5 oder 3 ohne Genehmigung.
        QCOMPARE(pruefeWertungsrichterzahl(3, {5, 3}, true, "EL").status, WrZahl::InOrdnung);
        // LM: 7 oder 5; 3 braucht Genehmigung.
        QCOMPARE(pruefeWertungsrichterzahl(5, {7, 5}, true, "LM").status, WrZahl::InOrdnung);
        QCOMPARE(pruefeWertungsrichterzahl(3, {7, 5}, true, "LM").status, WrZahl::GenehmigungNoetig);
        // DM (D 8.1.1): keine Genehmigung vorgesehen, auch eine gerade Zahl darunter ist unzulässig.
        for (int n : {3, 7, 8}) {
            p = pruefeWertungsrichterzahl(n, {9}, false, "DM");
            QCOMPARE(p.status, WrZahl::Unzulaessig);
            QVERIFY(enthaelt({p.text}, "TSO D 8.1") && !enthaelt({p.text}, "D 8.1.8"));
        }
        QCOMPARE(pruefeWertungsrichterzahl(9, {9}, false, "DM").status, WrZahl::InOrdnung);
        QCOMPARE(pruefeWertungsrichterzahl(11, {9}, false, "DM").status, WrZahl::InOrdnung); // D 8.1.7
        // Formation (D 8.1.9): ungerade nie, eine andere gerade mit Genehmigung, auch eine größere.
        QCOMPARE(pruefeWertungsrichterzahl(6, {6}, true, "LT").status, WrZahl::InOrdnung);
        for (int n : {3, 5, 7})
            QCOMPARE(pruefeWertungsrichterzahl(n, {6}, true, "LT").status, WrZahl::Unzulaessig);
        for (int n : {4, 8}) {
            p = pruefeWertungsrichterzahl(n, {6}, true, "LT");
            QCOMPARE(p.status, WrZahl::GenehmigungNoetig);
            QVERIFY(enthaelt({p.text}, "TSO D 8.1.9") && enthaelt({p.text}, "gerade Zahl") && !enthaelt({p.text}, "D 8.1.8"));
        }
        // Unter drei meldet pruefeWertungsgericht, WDSF regelt die Zahl anders.
        QCOMPARE(pruefeWertungsrichterzahl(2, {9}, false, "DM").status, WrZahl::InOrdnung);
        QCOMPARE(pruefeWertungsrichterzahl(5, {8, 10, 12}, false, "WM", *findeRegelwerk(Verband::WDSF, "2027")).status, WrZahl::InOrdnung);
        // Gerade Zahl und nicht hinterlegte Regeldaten: keine Aussage hier.
        QCOMPARE(pruefeWertungsrichterzahl(4, {5}, true, "OT").status, WrZahl::InOrdnung);
        QCOMPARE(pruefeWertungsrichterzahl(3, {}, true, "OT").status, WrZahl::InOrdnung);
        // Zulässige Zahl ohne Genehmigung: keine Warnung „weniger als vorgesehen“.
        Wertungsgerichtslage l;
        l.sollAnzahl = 5;
        l.zulaessig = {5, 3};
        l.wertungsrichter = {{"A", "V1", ""}, {"B", "V2", ""}, {"C", "V3", ""}};
        QVERIFY(pruefeWertungsgericht(l).empty());
        l.zulaessig = {5};
        QCOMPARE(pruefeWertungsgericht(l).size(), std::size_t(1));
    }

    // Fundstellen je Regelwerksfassung (zentrale Zuordnung, Abgleich b2).
    void fundstellenJeFassung()
    {
        QCOMPARE(fundstelle("2027", Fundstelle::ErgebnisAusgeschiedene), std::string("C 16.2.2"));
        QCOMPARE(fundstelle("2026", Fundstelle::ErgebnisAusgeschiedene), std::string("C 16.1"));
        QCOMPARE(fundstelle("2026", Fundstelle::Turnierbericht), std::string("C 16.2"));
        QCOMPARE(fundstelle("2027", Fundstelle::Turnierbericht), std::string("C 16.3.2"));
        QCOMPARE(fundstelle("2026", Fundstelle::QualifizierteBekanntgeben), std::string("C 17.3"));
        QCOMPARE(fundstelle("2026", Fundstelle::WertungszettelEinsenden), std::string("C 16.3.1"));
        QCOMPARE(fundstelle("2026", Fundstelle::StichrundePflicht), std::string("F I 6.5.5.1"));
        QCOMPARE(fundstelle("", Fundstelle::StichrundePflicht), std::string("F I 6.5.6.1")); // leer = neueste
        QVERIFY(!regelGilt("2026", Fundstelle::GeschlageneTeilnehmende));
        QVERIFY(regelGilt("2027", Fundstelle::GeschlageneTeilnehmende));
        QVERIFY(geschlagenHinweis("2026").find("16.2.2") == std::string::npos);
        QVERIFY(geschlagenHinweis("2027").find("TSO C 16.2.2") != std::string::npos);
        QCOMPARE(fundstelle("2026", Fundstelle::KeinAustauschWertungsrichter), std::string("D 8.2"));
    }

    void wertungsrichterSpalten()
    {
        Kreuzwertungen w{{{1, 0, 1}, {1, 1}}};
        const auto h = pruefeWertungsrichterSpalten(w, 3);
        QCOMPARE(h.size(), std::size_t(1));
        QVERIFY(enthaelt(h, "Starter 2"));
    }

    void kreuzzahlJeWertungsrichter()
    {
        // 1 Tanz, 4 Starter, 2 WR; Soll 2: WR 1 richtig, WR 2 mit 3 Kreuzen.
        Kreuzwertungen w{{{1, 1}, {1, 1}, {0, 1}, {0, 0}}};
        const auto h = pruefeKreuzzahl(w, 2);
        QCOMPARE(h.size(), std::size_t(1));
        QVERIFY(enthaelt(h, "WR 2: 3 statt 2"));
        QVERIFY(pruefeKreuzzahl({}, 6).empty());
    }

    // --- Abschluss ----------------------------------------------------------
    void abschlussEsvDatei()
    {
        Abschlusslage l;
        l.regeln = &tso();
        l.runden = {{"Vorrunde", false, true, {}, true, true, true},
                    {"Endrunde", true, true, {}, true, true, true}};
        l.turnierleiterBenannt = l.beisitzerBenannt = true;
        l.turnierberichtErstellt = l.ergebnislisteErstellt = l.aufstiegBerechnet = true;
        l.wertungszettelZurEinsendung = l.datensicherung = true;
        l.esvNoetig = true;
        const auto offen = offeneAbschlusspunkte(l);
        QCOMPARE(offen.size(), std::size_t(1));
        QVERIFY(offen[0].aktion == Abschlussaktion::EsvDatei);
        QVERIFY(!offen[0].fehler); // normaler Arbeitsstand, kein Fehler
        QVERIFY(enthaelt(offenePunkteZumAbschluss(l), "D 7.2"));

        l.esvErstellt = true;
        QVERIFY(offenePunkteZumAbschluss(l).empty());
        QVERIFY(enthaelt(erledigteAbschlusspunkte(l), "ESV-Ergebnisdatei erstellt"));

        l.esvErstellt = false;
        l.esvNoetig = false; // WDSF oder papierhaft: kein ESV-Punkt
        QVERIFY(offenePunkteZumAbschluss(l).empty());
    }

    void abschlussVollstaendig()
    {
        Abschlusslage l;
        l.regeln = &tso();
        l.runden = {{"Vorrunde", false, true, {}, true, true, true},
                    {"Endrunde", true, true, {}, true, true, true}};
        l.turnierleiterBenannt = l.beisitzerBenannt = true;
        l.turnierberichtErstellt = l.ergebnislisteErstellt = l.aufstiegBerechnet = true;
        l.unterschriftenTurnierleitung = l.wertungszettelZurEinsendung = l.datensicherung = true;
        QVERIFY(offenePunkteZumAbschluss(l).empty());

        l.ersterOrdnung = false;
        l.aufstiegBerechnet = false;
        QVERIFY(offenePunkteZumAbschluss(l).empty()); // II. Ordnung: kein Aufstieg nötig

        l.stichrundenOffen = 1;
        l.disqualifikationenOhneBegruendung = 1;
        l.runden[0].naechsteRundeFestgelegt = false;
        l.runden[1].pruefhinweise = {"Tanz 1, WR 2: Platz 3 doppelt"};
        const auto o = offenePunkteZumAbschluss(l);
        QCOMPARE(o.size(), std::size_t(4));
        QVERIFY(enthaelt(o, "6.5.6.1"));
        QVERIFY(enthaelt(o, "C 19.2"));
        QVERIFY(enthaelt(o, "Endrunde: Tanz 1, WR 2"));
    }

    void abschlussLeer()
    {
        Abschlusslage leer;
        leer.regeln = &tso();
        const auto o = offenePunkteZumAbschluss(leer);
        QVERIFY(enthaelt(o, "Keine Runde"));
        QVERIFY(!enthaelt(o, "D 7.2")); // Normalfall: digitale Signatur in der ESV, keine Unterschrift
        Abschlusslage papier = leer;
        papier.papierhaft = true;
        QVERIFY(enthaelt(offenePunkteZumAbschluss(papier), "D 7.2")); // nur papierhaft
        papier.unterschriftenTurnierleitung = true;
        QVERIFY(!enthaelt(offenePunkteZumAbschluss(papier), "D 7.2"));
        QVERIFY(enthaelt(o, "C 16.3.2"));
        QVERIFY(enthaelt(o, "C 16.6.1"));
        Abschlusslage l;
        l.regeln = &tso();
        l.runden = {{"Vorrunde", false, true, {}, true, true, true}};
        QVERIFY(enthaelt(offenePunkteZumAbschluss(l), "keine Endrunde"));
    }

    // TSO D 8.3.1: höchstens ein Wertungsrichter je Landesverband, ohne Angabe keine Aussage
    void wertungsrichterAusVerschiedenenVerbaenden()
    {
        Wertungsgerichtslage l;
        l.wertungsrichter = {{"A", "V1", "a", "HTV"}, {"B", "V2", "b", "NTV"}, {"C", "V3", "c", "HTV"}, {"D", "V4", "d", ""}, {"E", "V5", "e", ""}};
        const auto zahl = [&] {
            const auto h = pruefeWertungsgericht(l);
            return std::count_if(h.begin(), h.end(), [](const Pruefhinweis &x) {
                return x.schwere == Pruefhinweis::Schwere::Warnung && x.text.find("D 8.3.1") != std::string::npos && x.text.find("A, C") != std::string::npos;
            });
        };
        QCOMPARE(zahl(), 0);
        l.andereVerbaende = true;
        QCOMPARE(zahl(), 1);
        l.wertungsrichter[2].ltv = "TNW";
        QCOMPARE(zahl(), 0);
    }
};

QTEST_APPLESS_MAIN(TstSonderfaelle)
#include "tst_sonderfaelle.moc"

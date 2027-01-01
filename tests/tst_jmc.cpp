// Jazz und Modern/Contemporary (DTV-TSO 2027 Teil I) über den geführten Ablauf
// mit der mitgelieferten Regeldatei: Formation und Small Group nach der Mehrheit
// der Kreuze, Solo und Duo nach Teilern mit Gleichstand, Startfolge nach
// Startnummern, Verzicht auf die Vorrunde, Platzierungsrunde und Platzziffern.
// Erwartete Werte sind von Hand aus dem Regeltext gerechnet. Annahmen J-A1 ff.:
// docs/wettbewerbsarten/jmc.md, Abschnitt 8.
#include "daten/speicher.h"
#include "kern/ablauf.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/punktzettel.h"
#include "kern/rundenablauf.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "testregelwerk.h"

#include <QtTest>

#include <numeric>

using namespace tz;

namespace {

Turnier turnier(const std::string &art, const std::string &form, int starter, int wr = 5)
{
    Turnier t;
    t.wettbewerbsart = art;
    t.turnierform = form;
    t.turnierart = "JMC";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = art == "FormationJMC" ? "Regionalliga" : art == "SmallGroup" ? "" : "A";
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

const Regelwerk &regeln() { return tso("2027"); }

void kreuze(Runde &r, const std::vector<int> &summen)
{
    QCOMPARE(summen.size(), r.startnummern.size());
    for (std::size_t s = 0; s < summen.size(); ++s)
        for (std::size_t w = 0; w < r.wertungen[0][s].size(); ++w)
            r.wertungen[0][s][w] = static_cast<int>(w) < summen[s] ? 1 : 0;
}

void plaetze(Runde &r)
{
    for (std::size_t s = 0; s < r.startnummern.size(); ++s)
        for (int &w : r.wertungen[0][s])
            w = static_cast<int>(s) + 1;
}

// `voll` Starter mit allen fünf Kreuzen, danach die einzeln genannten Summen, der Rest ohne.
std::vector<int> summen(int starter, int voll, const std::vector<int> &dann = {})
{
    std::vector<int> l(static_cast<std::size_t>(voll), 5);
    l.insert(l.end(), dann.begin(), dann.end());
    l.resize(static_cast<std::size_t>(starter), 0);
    return l;
}

const Schnittoption *vorschlag(const Schnittanalyse &a)
{
    return a.vorschlag < 0 ? nullptr : &a.optionen[static_cast<std::size_t>(a.vorschlag)];
}

bool weiter(Turnier &t, int anzahl, std::string *f, const std::string &option = {})
{
    const int ri = static_cast<int>(t.runden.size()) - 1;
    return option.empty() ? legeNaechsteRundeAn(t, ri, anzahl, zielFuerSchnitt(t, ri, anzahl, regeln()), regeln(), f)
                          : legeNaechsteRundeNachEntscheidungAn(t, ri, anzahl, option, "Test", "2027-03-06T12:00:00", regeln(), f);
}

std::vector<std::string> phasen(const Turnier &t)
{
    std::vector<std::string> l;
    for (const Runde &r : t.runden)
        l.push_back(r.phase);
    return l;
}

Platzbereich platz(const Turnier &t, int nr)
{
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, regeln()).zeilen)
        if (z.startnummer == nr)
            return z.platz;
    return {};
}

using Folge = std::vector<std::string>;

} // namespace

class TstJmc : public QObject
{
    Q_OBJECT

private slots:
    void alleArtenLaufen()
    {
        for (const char *art : {"FormationJMC", "SmallGroup", "Solo", "SoloMaennlich", "SoloWeiblich", "Duo"}) {
            const Wettbewerbsart *w = regeln().wettbewerbsart(art);
            QVERIFY2(w, art);
            for (const Turnierform &f : w->turnierformen) {
                const Turnier t = turnier(art, f.kuerzel, 8);
                const std::string sperre = ablaufsperre(t, regeln());
                QVERIFY2(sperre.empty(), sperre.c_str());
                for (int z : f.wertungsrichterZulaessig)
                    QCOMPARE(z % 2, 1); // Majorität: immer ungerade (D 8.1.3 bis 8.1.5)
            }
        }
    }

    // I 60.5.1: Teiler je Starterzahl (Annahme J-A2) und ganze Rundenfolge ohne Gleichstand.
    void teilerSoloDuo_data()
    {
        QTest::addColumn<int>("starter");
        QTest::addColumn<std::vector<int>>("felder");
        const auto z = [](int n, const std::vector<int> &l) { QTest::addRow("%d", n) << n << l; };
        z(5, {5});
        z(6, {6});
        z(7, {7, 6});
        z(12, {12, 6});
        z(13, {13, 9, 6});
        z(14, {14, 9, 6});
        z(15, {15, 10, 6});
        z(16, {16, 12, 6});
        z(18, {18, 12, 6});
        z(24, {24, 12, 6});
        z(25, {25, 24, 12, 6});
        z(36, {36, 24, 12, 6});
        z(48, {48, 24, 12, 6});
        z(60, {60, 48, 24, 6});  // nach der zweiten Zwischenrunde darf die Endrunde kleiner als die Hälfte sein
        z(100, {100, 50, 48, 6}); // über 96 mindestens die Hälfte
    }
    void teilerSoloDuo()
    {
        QFETCH(int, starter);
        QFETCH(std::vector<int>, felder);
        Turnier t = turnier("Solo", "OT", starter);
        const auto vorschau = ablaufvorschau(t, starter, regeln());
        std::vector<int> plan;
        for (const GeplanteRunde &g : vorschau)
            plan.push_back(g.paare);
        QCOMPARE(plan, felder);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
        for (std::size_t i = 0; i + 1 < felder.size(); ++i) {
            Runde &r = t.runden.back();
            QCOMPARE(static_cast<int>(r.startnummern.size()), felder[i]);
            QCOMPARE(r.zuQualifizieren, felder[i + 1]);
            kreuze(r, summen(felder[i], felder[i + 1]));
            const Schnittanalyse a = schnittanalyse(t, static_cast<int>(i), regeln());
            QVERIFY(vorschlag(a));
            QCOMPARE(vorschlag(a)->paare, felder[i + 1]);
            QCOMPARE(vorschlag(a)->zulaessigkeit, Zulaessigkeit::Pflicht);
            QVERIFY2(weiter(t, felder[i + 1], &f), f.c_str());
        }
        QCOMPARE(t.runden.back().phase, std::string("endrunde"));
        QCOMPARE(t.runden.size(), felder.size());
    }

    // I 60.5.2: Alle Gleichstehenden kommen weiter, danach gilt der ursprüngliche Teiler, auch unter der Hälfte.
    void gleichstandAmTeiler()
    {
        Turnier t = turnier("Duo", "DM", 24, 7);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
        kreuze(t.runden[0], summen(24, 11, {3, 3, 3})); // Platz 12–14 gleich
        const Schnittanalyse a = schnittanalyse(t, 0, regeln());
        QCOMPARE(vorschlag(a)->paare, 14);
        QCOMPARE(vorschlag(a)->ziel, Rundenziel::Zwischenrunde);
        QVERIFY(a.basis.platzgleichheitAmTeiler);
        QVERIFY(!weiter(t, 12, &f)); // mitten durch die Gleichstehenden geht es nicht
        QVERIFY2(weiter(t, 14, &f), f.c_str());
        QCOMPARE(t.runden[1].zuQualifizieren, 6); // Teiler 24–12–6, nicht 14–9–6
        kreuze(t.runden[1], summen(14, 6));       // 6 von 14: unter der Hälfte, hier erlaubt
        QCOMPARE(vorschlag(schnittanalyse(t, 1, regeln()))->paare, 6);
        QVERIFY2(weiter(t, 6, &f), f.c_str());
        QCOMPARE(phasen(t), (Folge{"vorrunde", "zwischenrunde", "endrunde"}));
    }

    // I 60.5.1: Die Hälfte zählt die Angetretenen. Elf im Feld, eines nicht angetreten: fünf von zehn genügen für die
    // Endrunde. Befund SE-1 vom 1.1.2027.
    void haelfteOhneNichtAngetretene()
    {
        Turnier t = turnier("Solo", "OT", 11);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
        kreuze(t.runden[0], summen(11, 5, {2, 2, 2, 2})); // Platz 6 bis 9 gleich
        Schnittanalyse a = schnittanalyse(t, 0, regeln());
        QCOMPARE(vorschlag(a)->paare, 9);
        QCOMPARE(vorschlag(a)->ziel, Rundenziel::Zwischenrunde);
        t.runden[0].ausfaelle = {{11, 0, Ausfallart::NichtAngetreten, true, "Test"}};
        a = schnittanalyse(t, 0, regeln());
        QCOMPARE(vorschlag(a)->paare, 5);
        QCOMPARE(vorschlag(a)->ziel, Rundenziel::Endrunde);
        t.runden[0].ausfaelle[0].art = Ausfallart::Verletzung; // in der Runde ausgefallen: gestartet
        QCOMPARE(vorschlag(schnittanalyse(t, 0, regeln()))->paare, 9);
    }

    // I 60.5.3: Gleichstand bis Platz 7 nach der Vorrunde: Endrunde mit 7 möglich, die Turnierleitung wählt.
    void siebenNachVorrunde()
    {
        for (const char *wahl : {"endrunde", "zwischenrunde"}) {
            Turnier t = turnier("Solo", "OT", 11);
            std::string f;
            QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
            kreuze(t.runden[0], summen(11, 5, {2, 2, 1}));
            const Schnittanalyse a = schnittanalyse(t, 0, regeln());
            QCOMPARE(vorschlag(a)->paare, 7);
            QCOMPARE(vorschlag(a)->zulaessigkeit, Zulaessigkeit::Zulaessig);
            const Ablaufentscheidung e = offeneEntscheidung(t, 0, 7, regeln());
            QVERIFY(e.noetig);
            QCOMPARE(e.optionen.size(), std::size_t(2));
            QVERIFY(!weiter(t, 7, &f)); // keine stille Wahl
            QVERIFY2(weiter(t, 7, &f, wahl), f.c_str());
            QCOMPARE(phasen(t), (Folge{"vorrunde", wahl}));
            QCOMPARE(static_cast<int>(t.runden[1].startnummern.size()), 7);
            if (t.runden[1].phase == "zwischenrunde")
                QCOMPARE(t.runden[1].zuQualifizieren, 6);
        }
    }

    // I 60.5.3: nach einer Zwischenrunde ist die Endrunde mit 7 vorgeschrieben.
    void siebenNachZwischenrunde()
    {
        Turnier t = turnier("Solo", "OT", 13);
        std::string f;
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        kreuze(t.runden[0], summen(13, 9));
        QVERIFY2(weiter(t, 9, &f), f.c_str());
        kreuze(t.runden[1], summen(9, 5, {2, 2, 1}));
        const Schnittanalyse a = schnittanalyse(t, 1, regeln());
        QCOMPARE(vorschlag(a)->paare, 7);
        QCOMPARE(vorschlag(a)->zulaessigkeit, Zulaessigkeit::Pflicht);
        QVERIFY(!offeneEntscheidung(t, 1, 7, regeln()).noetig);
        QVERIFY2(weiter(t, 7, &f), f.c_str());
        QCOMPARE(t.runden[2].phase, std::string("endrunde"));
    }

    // I 60.5.3: Gleichstand bis Platz 8 oder weiter: größte Zahl bis 6, die Hälfte bleibt Bedingung.
    void achtUndMehr()
    {
        // 10 Starter, 1–5 vorn, 6–8 gleich: 5 ist die Hälfte, Endrunde mit 5.
        Turnier t = turnier("Solo", "OT", 10);
        std::string f;
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        kreuze(t.runden[0], summen(10, 5, {2, 2, 1}));
        t.runden[0].wertungen[0][7][1] = 1; // Nr. 8 auch zwei Kreuze
        Schnittanalyse a = schnittanalyse(t, 0, regeln());
        QCOMPARE(vorschlag(a)->paare, 5);
        QCOMPARE(vorschlag(a)->ziel, Rundenziel::Endrunde);
        // 12 Starter, 1–4 vorn, 5–8 gleich: 4 ist unter der Hälfte, also Zwischenrunde mit 8.
        t = turnier("Solo", "OT", 12);
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        kreuze(t.runden[0], summen(12, 4, {2, 2, 2, 2}));
        a = schnittanalyse(t, 0, regeln());
        QCOMPARE(vorschlag(a)->paare, 8);
        QCOMPARE(vorschlag(a)->ziel, Rundenziel::Zwischenrunde);
        QVERIFY2(weiter(t, 8, &f), f.c_str());
        QCOMPARE(t.runden[1].zuQualifizieren, 6);
        // Danach gilt die Ausnahme nach Gleichstand: auch 3 von 8 sind erlaubt.
        kreuze(t.runden[1], summen(8, 3, {2, 2, 2, 2, 2}));
        a = schnittanalyse(t, 1, regeln());
        QCOMPARE(vorschlag(a)->paare, 3);
        QVERIFY2(weiter(t, 3, &f), f.c_str());
        QCOMPARE(t.runden[2].phase, std::string("endrunde"));
    }

    // Höchstens zwei Zwischenrunden (I 60.1): danach bleibt nur die Endrunde, notfalls entscheidet die Turnierleitung.
    void nachZweiterZwischenrunde()
    {
        Turnier t = turnier("Solo", "OT", 25);
        std::string f;
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        kreuze(t.runden[0], summen(25, 24));
        QVERIFY(weiter(t, 24, &f));
        kreuze(t.runden[1], summen(24, 12));
        QVERIFY(weiter(t, 12, &f));
        QCOMPARE(t.runden[2].phase, std::string("zweite-zwischenrunde"));
        QCOMPARE(t.runden[2].bezeichnung, std::string("2. Zwischenrunde"));
        kreuze(t.runden[2], summen(12, 0, {4, 4, 4, 4, 4, 4, 4, 4, 1}));
        Schnittanalyse a = schnittanalyse(t, 2, regeln());
        QVERIFY(!vorschlag(a)); // acht gleich an der Spitze: kein Schnitt bis sieben möglich
        for (const Schnittoption &o : a.optionen) { // J-A12: mit Begründung geht es weiter
            QCOMPARE(o.zulaessigkeit, Zulaessigkeit::Turnierleitung);
            QCOMPARE(o.ziel, Rundenziel::Zwischenrunde); // acht passen nicht in die Endrunde
            QVERIFY(schnittBrauchtBegruendung(a, o.paare));
        }
        {
            Turnier u = t;
            QVERIFY2(weiter(u, 8, &f), f.c_str());
            QCOMPARE(u.runden[3].phase, std::string("zweite-zwischenrunde"));
            QCOMPARE(u.runden[3].bezeichnung, std::string("3. Zwischenrunde"));
            kreuze(u.runden[3], summen(8, 6));
            QVERIFY2(weiter(u, 6, &f), f.c_str());
            QCOMPARE(u.runden[4].phase, std::string("endrunde"));
        }
        kreuze(t.runden[2], summen(12, 2, {3, 3, 3, 3, 3, 3}));
        a = schnittanalyse(t, 2, regeln());
        QCOMPARE(vorschlag(a)->paare, 2); // I 60.5.1: hier ohne die Hälfte
        QVERIFY2(weiter(t, 2, &f), f.c_str());
        QCOMPARE(t.runden[3].phase, std::string("endrunde"));
    }

    // Immer alle gleich: Es geht mit Begründung in weitere Zwischenrunden, nie in die Sackgasse oder mit acht ins Finale
    // (Entscheidung 30.12.2026).
    void immerAlleGleich_data()
    {
        QTest::addColumn<QString>("art");
        QTest::addColumn<QString>("form");
        QTest::newRow("Solo JMC") << "Solo" << "OT";
        QTest::newRow("Einladungsturnier") << "" << "IT";
        QTest::newRow("offenes Turnier") << "" << "OT";
    }
    void immerAlleGleich()
    {
        QFETCH(QString, art);
        QFETCH(QString, form);
        Turnier t = turnier(art.toStdString(), form.toStdString(), 8);
        if (art.isEmpty()) {
            t.turnierart = "Latein";
            t.startklasse = "S";
        }
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
        bool begruendet = false;
        for (int ri = 0; ri < 4; ++ri) {
            kreuze(t.runden.back(), summen(8, 0, std::vector<int>(8, 3)));
            const Schnittanalyse a = schnittanalyse(t, ri, regeln());
            const int i = schnittoption(a, 8);
            QVERIFY(i >= 0);
            const Schnittoption &o = a.optionen[static_cast<std::size_t>(i)];
            QVERIFY2(o.zulaessigkeit != Zulaessigkeit::Unzulaessig, o.begruendung.c_str());
            QCOMPARE(o.ziel, Rundenziel::Zwischenrunde);
            begruendet = begruendet || schnittBrauchtBegruendung(a, 8);
            QVERIFY2(weiter(t, 8, &f), f.c_str());
            QVERIFY(istAuswahlrunde(t.runden.back()));
            for (int j = 0; j <= ri; ++j)
                QVERIFY(rundenName(t, j) != rundenName(t, ri + 1));
        }
        QVERIFY(begruendet);
        kreuze(t.runden.back(), summen(8, 6));
        QVERIFY2(weiter(t, 6, &f), f.c_str());
        QVERIFY(istPlatzierungsrunde(t.runden.back()));
    }

    // I 17.2, 60.4.1: Runde 1 aufsteigend, Runde 2 absteigend, danach abwechselnd (J-A5); niemand muss losen.
    void startfolge()
    {
        Turnier t = turnier("Solo", "OT", 13);
        std::string f;
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        std::vector<int> auf(13);
        std::iota(auf.begin(), auf.end(), 1);
        QVERIFY(t.runden[0].einzelvortrag && t.runden[0].folgeNachNummer);
        QCOMPARE(tz::startfolge(t, t.runden[0]), auf);
        loseStartfolge(t, 0, 4711, "2027-03-06T12:00:00"); // auch ein Startwert ändert nichts
        QCOMPARE(tz::startfolge(t, t.runden[0]), auf);
        kreuze(t.runden[0], summen(13, 9));
        QVERIFY(weiter(t, 9, &f));
        QCOMPARE(tz::startfolge(t, t.runden[1]), (std::vector<int>{9, 8, 7, 6, 5, 4, 3, 2, 1}));
        kreuze(t.runden[1], summen(9, 6));
        QVERIFY(weiter(t, 6, &f));
        QCOMPARE(tz::startfolge(t, t.runden[2]), (std::vector<int>{1, 2, 3, 4, 5, 6}));
        // Formation: in jeder Runde gelost (I 17.2).
        t = turnier("FormationJMC", "LT", 8);
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        QVERIFY(t.runden[0].einzelvortrag && !t.runden[0].folgeNachNummer && !hatAuslosung(t.runden[0]));
        // Die Angaben überstehen Speichern und Laden.
        Veranstaltung v;
        v.turniere.push_back(turnier("Duo", "OT", 8));
        for (int i = 1; i <= 8; ++i) // ohne Starterliste gälte die Datei als beschädigt
            v.starter.emplace_back().id = i;
        QVERIFY(legeErsteRundeAn(v.turniere[0], true, regeln(), &f));
        QTemporaryDir ordner;
        const QString pfad = ordner.filePath("jmc.json");
        QVERIFY(speichere(v, pfad));
        Veranstaltung wieder;
        QVERIFY(lade(pfad, wieder));
        QVERIFY(wieder.turniere[0].runden[0].folgeNachNummer);
        QCOMPARE(wieder.turniere[0].runden[0].gebiete, v.turniere[0].runden[0].gebiete);
    }

    // I 19.3, 19.4: Kreuze je Wertungsrichter; Rundung nach TSO Anhang 4.
    void kreuzvorgabeGruppen()
    {
        const Ablaufdefinition *sg = regeln().ablaeufe.ablaufdefinition("jmc-small-group");
        const Ablaufdefinition *fo = regeln().ablaeufe.ablaufdefinition("jmc-formation-liga");
        QVERIFY(sg && fo);
        // Anhang 4, Tabelle für 1/2 und 2/3 (Auszug): Starter, Hälfte, zwei Drittel
        const int tabelle[][3] = {{3, 2, 2}, {4, 2, 3}, {5, 3, 3}, {7, 4, 5}, {8, 4, 5}, {10, 5, 7}, {11, 6, 7}, {13, 7, 9},
                                  {16, 8, 11}, {20, 10, 13}, {25, 13, 17}, {26, 13, 17}, {28, 14, 19}, {50, 25, 33}};
        for (const auto &[n, halb, zwei] : tabelle) {
            QCOMPARE(kreuzvorgabeDerPhase(*sg->phase("vorrunde"), n, "OT"), halb);
            QCOMPARE(kreuzvorgabeDerPhase(*fo->phase("vorrunde"), n, "LT"), zwei);
            QCOMPARE(kreuzvorgabeDerPhase(*sg->phase("zwischenrunde"), n, "OT"), std::min(6, halb));
            QCOMPARE(kreuzvorgabeDerPhase(*fo->phase("zwischenrunde"), n, "LT"), std::min(6, zwei));
        }
    }

    // I 17.9: bis sieben Starter Vor- und Endrunde mit allen; die Chairperson kann auf die Vorrunde verzichten.
    void bisSiebenStarter()
    {
        for (const char *art : {"SmallGroup", "FormationJMC"}) {
            Turnier t = turnier(art, "DM", 7, 7);
            const Ablaufentscheidung e = entscheidungErsteRunde(t, true, regeln());
            QVERIFY(e.noetig);
            QCOMPARE(e.durch, std::string("chairperson"));
            QCOMPARE(e.optionen.front().first, std::string("vorrunde")); // der Regelfall
            std::string f;
            QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
            QCOMPARE(t.runden[0].phase, std::string("vorrunde"));
            kreuze(t.runden[0], summen(7, 2));
            const Schnittanalyse a = schnittanalyse(t, 0, regeln());
            QCOMPARE(vorschlag(a)->paare, 7);
            QVERIFY2(weiter(t, 7, &f), f.c_str());
            QCOMPARE(phasen(t), (Folge{"vorrunde", "endrunde"}));
            QCOMPARE(static_cast<int>(t.runden[1].startnummern.size()), 7);
            QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f, 0, "endrunde"), f.c_str());
            QCOMPARE(phasen(t), (Folge{"endrunde"}));
            QVERIFY(!legeErsteRundeAn(t, true, regeln(), &f, 0, "platzierungsrunde")); // steht nicht zur Wahl
        }
        QVERIFY(!entscheidungErsteRunde(turnier("SmallGroup", "DM", 8, 7), true, regeln()).noetig);
        QVERIFY(!entscheidungErsteRunde(turnier("Solo", "DM", 6, 7), true, regeln()).noetig);
    }

    // I 17.1, 17.4: Platzierungsrunde nur im Ligaturnier, nicht bei einem Ausgeschiedenen und nicht mit Zwischenrunde.
    void platzierungsrunde()
    {
        std::string f;
        const auto nachVorrunde = [&](const char *art, const char *form, int starter, int mehrheit) {
            Turnier t = turnier(art, form, starter);
            if (!legeErsteRundeAn(t, true, regeln(), &f))
                return t;
            kreuze(t.runden[0], summen(starter, mehrheit));
            weiter(t, vorschlag(schnittanalyse(t, 0, regeln()))->paare, &f);
            return t;
        };
        Turnier t = nachVorrunde("FormationJMC", "LT", 10, 6);
        QCOMPARE(phasen(t), (Folge{"vorrunde", "platzierungsrunde", "endrunde"}));
        plaetze(t.runden[1]);
        plaetze(t.runden[2]);
        QCOMPARE(platz(t, 1), (Platzbereich{1, 1}));
        QCOMPARE(platz(t, 7), (Platzbereich{7, 7})); // die Plätze schließen an die Endrunde an
        QCOMPARE(platz(t, 10), (Platzbereich{10, 10}));
        QCOMPARE(platzziffern(t, regeln()).size(), std::size_t(10)); // I 22
        QCOMPARE(phasen(nachVorrunde("FormationJMC", "LT", 8, 7)), (Folge{"vorrunde", "endrunde"}));
        QCOMPARE(phasen(nachVorrunde("FormationJMC", "LT", 12, 8)), (Folge{"vorrunde", "zwischenrunde"}));
        t = nachVorrunde("FormationJMC", "DM", 10, 6);
        QCOMPARE(phasen(t), (Folge{"vorrunde", "endrunde"}));
        plaetze(t.runden[1]);
        QVERIFY(platzziffern(t, regeln()).empty()); // Platzziffern nur im Ligaturnier (I 22.1)
        QCOMPARE(phasen(nachVorrunde("SmallGroup", "OT", 10, 6)), (Folge{"vorrunde", "endrunde"}));
    }

    // I 17.3: mindestens die Hälfte und mindestens drei; zu wenige mit Mehrheit werden nach Kreuzsumme aufgefüllt (J-A3).
    void mindestzahl()
    {
        Turnier t = turnier("SmallGroup", "OT", 10);
        std::string f;
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        kreuze(t.runden[0], summen(10, 3, {2, 2, 2, 1}));
        const Schnittanalyse a = schnittanalyse(t, 0, regeln());
        QCOMPARE(vorschlag(a)->paare, 6); // 5 wären die Hälfte, Nr. 4–6 stehen gleich
        // Mehr als sieben mit Mehrheit: weitere Zwischenrunden (I 17.5)
        t = turnier("SmallGroup", "OT", 16);
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        kreuze(t.runden[0], summen(16, 9));
        QVERIFY(weiter(t, 9, &f));
        kreuze(t.runden[1], summen(9, 8));
        QVERIFY2(weiter(t, 8, &f), f.c_str());
        kreuze(t.runden[2], summen(8, 6));
        QVERIFY2(weiter(t, 6, &f), f.c_str());
        QCOMPARE(phasen(t), (Folge{"vorrunde", "zwischenrunde", "zwischenrunde", "endrunde"}));
    }

    // TSO D 12.2 und DTV-Wertungsrichterzettel JMC: jeder Wertungsrichter punktet in allen drei Gebieten.
    void wertungsgebieteFuerAlle()
    {
        const std::vector<std::string> soll{"Präsentationsfähigkeit", "Technik", "Choreographie"};
        for (const char *art : {"FormationJMC", "SmallGroup", "Solo", "Duo"}) {
            Turnier t = turnier(art, "DM", 9, 7);
            std::string f;
            QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
            for (int id : t.wertungsrichterIds)
                QCOMPARE(wertungsgebiete(t.runden[0], id), soll);
            QVERIFY(wrGruppenHindernis(t, t.runden[0]).empty()); // keine WR-Gruppen, nichts zu losen
            QVERIFY(!nullErlaubt("Technik", t, regeln()));
        }
    }

    // I 17.8, 60.6.1: Stichrunde nur bei der DM um Platz 1 und 2 und bei Qualifikationsturnieren.
    void stichrunden()
    {
        const auto plaetzeVon = [](const char *art, const char *form) {
            const Ablaufdefinition *a = ablaufDesTurniers(turnier(art, form, 8), regeln(), false).ablauf;
            int n = 0;
            for (const Stichrundenregel &s : a->stichrunde)
                n += std::find(s.turnierformen.begin(), s.turnierformen.end(), form) != s.turnierformen.end();
            return n;
        };
        QCOMPARE(plaetzeVon("Solo", "DM"), 1);
        QCOMPARE(plaetzeVon("Duo", "QT"), 1);
        QCOMPARE(plaetzeVon("Solo", "OT"), 0);
        QCOMPARE(plaetzeVon("SmallGroup", "DM"), 1);
        QCOMPARE(plaetzeVon("SmallGroup", "OT"), 0);
        QCOMPARE(plaetzeVon("FormationJMC", "RM"), 1);
        QCOMPARE(plaetzeVon("FormationJMC", "LT"), 0);
    }

    // I 11.2.4, 21.3: Regionalmeisterschaft, zwölf Formationen über 8 auf 6. Die ersten sieben fahren zur DM;
    // Nr. 7 und 8 sind in der Zwischenrunde ausgeschieden, ihre Kreuze entscheiden das nicht.
    void platzierungsrundeZurQualifikation()
    {
        std::string f;
        Turnier t = turnier("FormationJMC", "RM", 12);
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        kreuze(t.runden[0], summen(12, 8));
        QVERIFY2(weiter(t, 8, &f), f.c_str());
        kreuze(t.runden[1], summen(8, 6, {2, 1}));
        QVERIFY2(weiter(t, 6, &f), f.c_str());
        t.meisterschaftsplaetze = 7;
        QVERIFY(!stichrundeZurMeisterschaft(t, regeln()).moeglich); // Endrunde fehlt noch
        plaetze(t.runden[2]);
        QCOMPARE(platz(t, 7), (Platzbereich{7, 7})); // nach Kreuzen, nicht eindeutig im Sinn von I 21.3

        Turnier acht = t;
        acht.meisterschaftsplaetze = 8; // beide berechtigt
        QVERIFY(!stichrundeZurMeisterschaft(acht, regeln()).moeglich);
        acht.meisterschaftsplaetze = 6; // die Endrunde hat entschieden
        QVERIFY(!stichrundeZurMeisterschaft(acht, regeln()).moeglich);
        acht.meisterschaftsplaetze = 10; // zwei aus der Vorrunde: alle vier tanzen
        QCOMPARE(stichrundeZurMeisterschaft(acht, regeln()).startnummern, (std::vector<int>{9, 10, 11, 12}));
        acht = t;
        acht.turnierform = "DM";
        QVERIFY(!stichrundeZurMeisterschaft(acht, regeln()).moeglich);

        const Stichrundenanlass a = stichrundeZurMeisterschaft(t, regeln());
        QVERIFY2(a.moeglich, a.grund.c_str());
        QCOMPARE(a.zweck, Stichrundenzweck::Qualifikation);
        QCOMPARE(a.platz, (Platzbereich{7, 8}));
        QCOMPARE(a.startnummern, (std::vector<int>{7, 8}));
        QCOMPARE(a.freiePlaetze, 1);
        QVERIFY2(legeStichrundeAn(t, a, "2027-03-06T21:00:00", "Turnierleiter", regeln(), &f), f.c_str());
        QVERIFY(t.ablauf.vermerke.back().text.find("TSO I 21.3") != std::string::npos);
        QVERIFY(t.ablauf.vermerke.back().text.find("F I") == std::string::npos);
        QVERIFY(stichrundeUmPlatzEinsOffen(t));
        QVERIFY(stichrundenBericht(t, t.stichrunden[0], regeln()).fundstelleGeteilt.empty());
        t.stichrunden[0].wertungen = {{{2, 2, 2, 2, 2}, {1, 1, 1, 1, 1}}};
        QVERIFY(!stichrundeUmPlatzEinsOffen(t));
        QCOMPARE(platz(t, 8), (Platzbereich{7, 7})); // das Ergebnis der RM ändert sich
        QCOMPARE(platz(t, 7), (Platzbereich{8, 8}));
        QCOMPARE(platz(t, 6), (Platzbereich{6, 6}));
        QCOMPARE(platz(t, 9), (Platzbereich{9, 12}));
        QCOMPARE(werteStichrundeImTurnier(t, t.stichrunden[0], regeln()).ergebnis.berechtigt, (std::vector<int>{8}));
        // Danach andere Kreuze, andere Ausgeschiedene: Die Runde passt nicht mehr.
        t.meisterschaftsplaetze = 6;
        QVERIFY(stichrundeUeberholt(t, t.stichrunden[0]));
        QVERIFY(!stichrundeUmPlatzEinsOffen(t));
        QCOMPARE(platz(t, 7), (Platzbereich{7, 7}));
    }

    // I 22.4: Wer die Runde abgebrochen hat, tanzt nicht mit und bleibt dahinter.
    void platzierungsrundeOhneAbgebrochene()
    {
        std::string f;
        Turnier t = turnier("FormationJMC", "RM", 12);
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        kreuze(t.runden[0], summen(12, 6, {2, 2, 2, 2, 2, 1}));
        t.runden[0].ausfaelle.push_back({7, 0, Ausfallart::Aufgabe, true, "", {}});
        QVERIFY2(weiter(t, 6, &f), f.c_str());
        plaetze(t.runden[1]);
        t.meisterschaftsplaetze = 7;
        const Stichrundenanlass a = stichrundeZurMeisterschaft(t, regeln());
        QVERIFY2(a.moeglich, a.grund.c_str());
        QCOMPARE(a.startnummern, (std::vector<int>{8, 9, 10, 11, 12}));
        QCOMPARE(a.platz, (Platzbereich{7, 11}));
        QVERIFY2(legeStichrundeAn(t, a, "2027-03-06T21:00:00", "TL", regeln(), &f), f.c_str());
        t.stichrunden[0].wertungen = {{{5, 5, 5, 5, 5}, {4, 4, 4, 4, 4}, {3, 3, 3, 3, 3}, {2, 2, 2, 2, 2}, {1, 1, 1, 1, 1}}};
        QCOMPARE(platz(t, 12), (Platzbereich{7, 7}));
        QCOMPARE(platz(t, 8), (Platzbereich{11, 11}));
        QCOMPARE(platz(t, 7), (Platzbereich{12, 12}));
    }

    // I 54.2.3, 60.6.1: Qualifikationsturnier, Gleichstand in der Endrunde um den letzten berechtigten Platz.
    void stichrundeUmLetztenBerechtigtenPlatz()
    {
        std::string f;
        Turnier t = turnier("Solo", "QT", 5);
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        // Nr. 4 und 5 spiegelbildlich, sonst eindeutig
        t.runden.back().wertungen = {{{1, 1, 1, 1, 1}, {2, 2, 2, 2, 2}, {3, 3, 3, 3, 3}, {4, 4, 5, 5, 4}, {5, 5, 4, 4, 5}}};
        t.meisterschaftsplaetze = 4;
        QVERIFY(!stichrundeUmPlatzEins(t, regeln()).moeglich); // eindeutig
        // Mit vier Wertungsrichtern echter Gleichstand
        t.wertungsrichterIds.pop_back();
        for (auto &z : t.runden.back().wertungen[0])
            z.pop_back();
        t.runden.back().wertungsrichterIds.clear();
        QCOMPARE(platz(t, 4), (Platzbereich{4, 5}));
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, regeln());
        QVERIFY2(a.moeglich, a.grund.c_str());
        QCOMPARE(a.startnummern, (std::vector<int>{4, 5}));
        t.meisterschaftsplaetze = 3;
        QVERIFY(!stichrundeUmPlatzEins(t, regeln()).moeglich);
        t.meisterschaftsplaetze = 5;
        QVERIFY(!stichrundeUmPlatzEins(t, regeln()).moeglich);
    }

    // I 61.1.2, 22.4: Wer in der Endrunde abbricht, steht hinter allen, die sie getanzt haben.
    void abbruchInDerEndrunde()
    {
        Turnier t = turnier("Solo", "OT", 5);
        std::string f;
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        // Nr. 1 bricht ab: Die übrigen stehen auf 1 bis 4, Nr. 1 bekommt überall die 5.
        for (std::size_t s = 1; s < 5; ++s)
            for (int &w : t.runden[0].wertungen[0][s])
                w = static_cast<int>(s);
        t.runden[0].ausfaelle.push_back({1, 0, Ausfallart::Aufgabe, true, "", {}});
        QCOMPARE(platz(t, 1), (Platzbereich{5, 5}));
        QCOMPARE(platz(t, 2), (Platzbereich{1, 1}));
    }
};

QTEST_GUILESS_MAIN(TstJmc)
#include "tst_jmc.moc"

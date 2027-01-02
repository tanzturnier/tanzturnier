// Formation und Solo-Formation (DTV-TSO 2027 Teil G I/G II) über den geführten
// Ablauf mit der mitgelieferten Regeldatei: Mehrheit der Kreuze, Großes und
// Kleines Finale, Zwischenrunde, Startfolge und WR-Gruppen je Runde,
// Gleichstand über die unteren Wertungsrichter, Stichrunden, Platzziffern.
// Erwartete Plätze sind von Hand gerechnet. Dazu die WDSF-Formation (Competition
// Rules Teil F) mit absoluter Wertung, geprüft an veröffentlichten Wertungen.
#include "daten/speicher.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/startbuch.h"
#include "kern/beschluss.h"
#include "kern/auswertung.h"
#include "kern/ablauf.h"
#include "kern/aufstellung.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/freigabe.h"
#include "kern/punktzettel.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/testmodus.h"
#include "kern/trickbegrenzung.h"
#include "kern/startnummern.h"
#include "kern/verfahren.h"
#include "testregelwerk.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#include <map>
#include <set>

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

const Regelwerk &wdsf()
{
    meldeTestRegelwerkeAn();
    const Regelwerk *r = findeRegelwerk(Verband::WDSF, "2027");
    if (!r)
        qFatal("WDSF 2027 nicht geladen");
    return *r;
}

// Jeder WR gibt der Formation `nr` in beiden Kategorien denselben Wert.
void punkte(Turnier &t, int ri, const std::vector<int> &werte)
{
    Runde &r = t.runden.at(static_cast<std::size_t>(ri));
    r.ajs.toleranz = 100;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i)
        for (int id : t.wertungsrichterIds)
            setzeAjsWertung(r.ajs, 0, r.startnummern[i], id, werte.at(i), werte.at(i));
}

int zahlMitMehrheit(const Schnittanalyse &a) { return a.vorschlag < 0 ? 0 : a.optionen[static_cast<std::size_t>(a.vorschlag)].paare; }

} // namespace

class TstFormation : public QObject
{
    Q_OBJECT

private slots:
    // DTV-Zertifizierung 1.9.2: Kreuze und Plätze gegen die Summen über die Wertungsgebiete.
    void punktzettelGegenSummen()
    {
        const std::vector<int> nr = {11, 12, 13, 14};
        const Punktmatrix p = {{8, 6, 9, 5}, {7, 6, 8, 6}}; // Summen 15, 12, 17, 11
        QCOMPARE(punktsummen(p, 4), (std::vector<int>{15, 12, 17, 11}));
        QVERIFY(pruefePunktzettel(nr, {}, p, {1, 0, 1, 0}, false).empty());
        const auto k = pruefePunktzettel(nr, {}, p, {1, 1, 0, 0}, false);
        QCOMPARE(k.size(), std::size_t(2));
        QCOMPARE(k[0], std::string("Nr. 11 hat 15 Punkte und ein Kreuz, Nr. 13 hat 17 Punkte und keines."));
        QCOMPARE(k[1], std::string("Nr. 12 hat 12 Punkte und ein Kreuz, Nr. 13 hat 17 Punkte und keines."));
        QVERIFY(pruefePunktzettel(nr, {13}, p, {1, 1, 0, 0}, false).empty()); // 13 tanzt nicht mehr
        QVERIFY(pruefePunktzettel(nr, {}, p, {2, 3, 1, 4}, true).empty());
        const auto pl = pruefePunktzettel(nr, {}, p, {1, 3, 2, 4}, true);
        QCOMPARE(pl.size(), std::size_t(1));
        QCOMPARE(pl[0], std::string("Nr. 11 hat 15 Punkte und Platz 1, Nr. 13 hat 17 Punkte und Platz 2."));
        // Gleiche Summe: der Wertungsrichter entscheidet selbst.
        const Punktmatrix gleich = {{8, 7, 9, 5}, {7, 8, 8, 6}};
        QVERIFY(pruefePunktzettel(nr, {}, gleich, {1, 0, 1, 0}, false).empty());
        QVERIFY(pruefePunktzettel(nr, {}, gleich, {0, 1, 1, 0}, false).empty());
        // Offene Punkte
        const auto offen = pruefePunktzettel(nr, {}, {{8, -1, 9, 5}, {7, 6, 8, -1}}, {1, 0, 1, 0}, false);
        QCOMPARE(offen.size(), std::size_t(1));
        QCOMPARE(offen[0], std::string("Punkte je Wertungsgebiet fehlen bei Nr. 12, 14."));
        QCOMPARE(pruefePunktzettel(nr, {}, {}, {1, 0, 1, 0}, false).size(), std::size_t(1));
        // 0 nur in TQ und nur, wo Lifts verboten sind (G I 17.6)
        QVERIFY(nullErlaubt("TQ", turnier(8, 6), tso("2027")) && !nullErlaubt("MM", turnier(8, 6), tso("2027")));
        QVERIFY(!nullErlaubt("TQ", turnier(8, 6, "LT", "Solo-Formation"), tso("2027")));
        QVERIFY(!nullErlaubt("TQ", turnier(8, 5, "OT", "Einzel"), tso("2027")));
        QVERIFY(punkteGueltig({{0, 10}, {1, -1}}, {true, false}, 2) && !punkteGueltig({{1, 10}, {0, 1}}, {true, false}, 2));
        QVERIFY(!punkteGueltig({{1, 11}}, {false}, 2) && !punkteGueltig({{1}}, {false}, 2) && !punkteGueltig({{1, 1}}, {false, false}, 2));
    }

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
        QTest::newRow("DM mit 6: Vorrunde für die Endrunde") << 6 << "DM" << 4;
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

    // Wo ein Turnier beginnt (G I 14.3, 15.1.1, 15.3.3, G II entsprechend): immer Vorrunde, nie Zwischenrunde.
    // Bei wenigen Startern darf die Turnierleitung verzichten, nur nicht beim Aufstieg.
    void beginn_data()
    {
        QTest::addColumn<QString>("fassung");
        QTest::addColumn<QString>("art");
        for (const char *a : {"Formation", "Solo-Formation"})
            for (const char *f : {"2026", "2027"})
                if (QByteArray(f) == "2027" || QByteArray(a) == "Formation")
                    QTest::addRow("%s %s", a, f) << QString::fromLatin1(f) << QString::fromLatin1(a);
    }
    void beginn()
    {
        QFETCH(QString, fassung);
        QFETCH(QString, art);
        const Regelwerk &rw = tso(fassung.toStdString());
        for (const auto &[form, bis] : {std::pair{"LT", 5}, {"EL", 5}, {"BSW", 5}, {"DM", 6}, {"AT", 0}})
            for (int n = 2; n <= 14; ++n) {
                Turnier t = turnier(n, 6, form);
                t.wettbewerbsart = art.toStdString();
                if (art != "Formation" && std::string(form) == "BSW")
                    continue;
                std::string f;
                QVERIFY2(legeErsteRundeAn(t, true, rw, &f), f.c_str());
                QVERIFY2(istAuswahlrunde(t.runden[0]) && rundenName(t, 0) == "Vorrunde", (form + std::string(" ") + std::to_string(n)).c_str());
                QVERIFY(t.runden[0].zuQualifizieren > 0);
                const Ablaufentscheidung e = entscheidungErsteRunde(t, true, rw);
                QCOMPARE(e.noetig, n <= bis);
                if (!e.noetig)
                    continue;
                QCOMPARE(e.optionen.front().second, std::string("Vorrunde"));
                QVERIFY2(legeErsteRundeAn(t, true, rw, &f, 0, e.optionen.back().first), f.c_str());
                QVERIFY(istPlatzierungsrunde(t.runden[0]));
            }
        // Kein Ablauf führt vom Beginn in eine Zwischenrunde.
        for (const Ablaufdefinition &a : rw.ablaeufe.ablaeufe)
            for (const Uebergang &u : a.start)
                for (const Ziel &z : u.ziele) {
                    QVERIFY2(z.ziel != "zwischenrunde", a.name.c_str());
                    QVERIFY2(std::find(z.optionen.begin(), z.optionen.end(), "zwischenrunde") == z.optionen.end(), a.name.c_str());
                }
    }

    // DM mit 6: Vorrunde, dann Endrunde mit 4. Liga mit 5: Finale mit allen Startern der Vorrunde.
    void kleineFelderNachDerVorrunde()
    {
        const Regelwerk &rw = tso("2026");
        std::string f;
        Turnier dm = turnier(6, 6, "DM");
        QVERIFY2(legeErsteRundeAn(dm, true, rw, &f), f.c_str());
        kreuze(dm.runden[0], {6, 6, 5, 4, 2, 1});
        QVERIFY2(legeNaechsteRundeAn(dm, 0, 4, Rundenart::Endrunde, rw, &f), f.c_str());
        QCOMPARE(dm.runden.size(), std::size_t(2));
        QCOMPARE(rundenName(dm, 1), std::string("Endrunde"));
        QCOMPARE(aufstellungskuerzel(dm, 0), std::string("VR"));
        QCOMPARE(aufstellungskuerzel(dm, 1), std::string("ER"));
        QCOMPARE(dm.runden[1].startnummern, (std::vector<int>{1, 2, 3, 4}));

        Turnier liga = turnier(5, 6, "LT");
        QVERIFY2(legeErsteRundeAn(liga, true, rw, &f), f.c_str());
        kreuze(liga.runden[0], {6, 6, 5, 1, 0});
        const Schnittanalyse a = schnittanalyse(liga, 0, rw);
        QVERIFY(a.vorschlag >= 0);
        QCOMPARE(a.optionen[static_cast<std::size_t>(a.vorschlag)].paare, 5);
        QVERIFY2(legeNaechsteRundeAn(liga, 0, 5, Rundenart::Endrunde, rw, &f), f.c_str());
        QCOMPARE(liga.runden.size(), std::size_t(2)); // kein Kleines Finale
        QCOMPARE(rundenName(liga, 1), std::string("Großes Finale"));
        QCOMPARE(liga.runden[1].startnummern.size(), std::size_t(5));
    }

    void stornieren()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(8, 6);
        QCOMPARE(stornoAb(t), -1);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, rw, &f), f.c_str());
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.runde = 0;
        kreuze(t.runden[0], {6, 6, 5, 4, 4, 3, 1, 1});
        QVERIFY2(legeNaechsteRundeAn(t, 0, 5, Rundenart::Endrunde, rw, &f), f.c_str());
        const auto vorrunde = t.runden[0].wertungen;
        for (int ri : {1, 2}) { // vom Kleinen wie vom Großen Finale zurück zur Vorrunde
            Turnier x = t;
            x.ablauf.runde = ri;
            x.ablauf.schritt = Ablaufschritt::Rundenermittlung;
            QCOMPARE(stornoAb(x), 1);
            QVERIFY(storniereRunde(x, "2027-03-06T20:00:00"));
            QCOMPARE(x.runden.size(), std::size_t(1));
            QCOMPARE(x.ablauf.runde, 0);
            QCOMPARE(x.ablauf.schritt, Ablaufschritt::Qualifikation);
            QCOMPARE(x.runden[0].wertungen, vorrunde);
            QVERIFY(x.ablauf.vermerke.size() == t.ablauf.vermerke.size()); // ohne Wertungen kein Vermerk
            QVERIFY2(legeNaechsteRundeAn(x, 0, 5, Rundenart::Endrunde, rw, &f), f.c_str());
        }
        t.runden.resize(1);
        QVERIFY(storniereRunde(t, "2027-03-06T20:00:00"));
        QVERIFY(t.runden.empty());
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Checkin);
        QVERIFY(t.ablauf.vermerke.back().text.find("Vorrunde") != std::string::npos);
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QVERIFY(!storniereRunde(t, {}));
    }

    // 8 Starter: fünf mit Mehrheit ins Große Finale, drei ins Kleine (G I 15.3.3).
    // DM: Gleichstand nach Vor- und Zwischenrunde lässt keine Zahl nach der Regel zu, dann entscheidet die Turnierleitung.
    void dmGleichstandNachZwischenrunde()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(8, 10, "DM");
        t.startklasse = "1. Bundesliga";
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, rw, &f), f.c_str());
        kreuze(t.runden[0], {10, 9, 8, 8, 7, 5, 5, 3});
        QVERIFY2(legeNaechsteRundeAn(t, 0, 7, Rundenart::Zwischenrunde, rw, &f), f.c_str());
        kreuze(t.runden[1], {10, 10, 9, 4, 4, 4, 4});
        const Schnittanalyse a = schnittanalyse(t, 1, rw);
        int frei = 0;
        for (const Schnittoption &o : a.optionen)
            if (o.zulaessigkeit != Zulaessigkeit::Unzulaessig)
                frei = frei ? -1 : o.paare;
        QCOMPARE(frei, 7);
        QVERIFY(schnittBrauchtBegruendung(a, 7));
        QVERIFY2(legeNaechsteRundeAn(t, 1, 7, Rundenart::Endrunde, rw, &f), f.c_str());
    }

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
        // Zwischenergebnis vor dem Großen Finale: Die Plätze des Kleinen stehen schon fest.
        std::map<int, Platzbereich> zwischen;
        for (const Ergebniszeile &z : zwischenergebnis(t, 2, rw).zeilen)
            zwischen[z.startnummer] = z.platz;
        QCOMPARE(zwischen[7], (Platzbereich{6, 6}));
        QCOMPARE(zwischen[6], (Platzbereich{7, 7}));
        QCOMPARE(zwischen[8], (Platzbereich{8, 8}));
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

    // Hobbyliga: 10 Formationen, 5 Wertungsrichter, wie am 11.06.2023 getanzt (4, 4 und 4 Kreuze an
    // der Grenze, 6 weiter). Die Fassung 2026 galt bis 31.12.2026 und kannte bis Revision 2 keine Formation.
    void breitensport_data()
    {
        QTest::addColumn<QString>("fassung");
        QTest::newRow("2026") << QStringLiteral("2026");
        QTest::newRow("2027") << QStringLiteral("2027");
    }
    void breitensport()
    {
        QFETCH(QString, fassung);
        const Regelwerk &rw = tso(fassung.toStdString());
        Turnier t = turnier(10, 5, "BSW");
        t.startklasse = "BSW";
        const Ablaufbezug b = ablaufDesTurniers(t, rw);
        QVERIFY2(b.ausfuehrbar() && !b.implizit, b.sperrgruende.empty() ? "" : b.sperrgruende.front().c_str());
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, rw, &f), f.c_str());
        QVERIFY(t.runden[0].einzelvortrag);
        QVERIFY(t.runden[0].wrGruppen.empty()); // ungerade Zahl, keine Teilung
        QCOMPARE(t.runden[0].zuQualifizieren, 7);
        QCOMPARE(umgekehrteStartfolge(t, 0), std::vector<int>{});
        const std::vector<int> folge{1, 4, 5, 6, 9, 3, 7, 2, 8, 10};
        QVERIFY(!setzeStartfolge(t, 0, {1, 4, 5}, "x") && !hatAuslosung(t.runden[0])); // unvollständig
        QVERIFY(!setzeStartfolge(t, 0, {1, 4, 5, 6, 9, 3, 7, 2, 8, 8}, "x"));
        QVERIFY(setzeStartfolge(t, 0, folge, "2026-12-29T08:20:00"));
        QCOMPARE(startfolge(t, t.runden[0]), folge);
        QCOMPARE(t.runden[0].auslosung.herkunft, Losherkunft::VonHand);
        QCOMPARE(wrGruppenHindernis(t, t.runden[0]), std::string());

        kreuze(t.runden[0], {5, 4, 1, 0, 5, 2, 5, 1, 4, 4});
        QCOMPARE(zahlMitMehrheit(schnittanalyse(t, 0, rw)), 6);
        QVERIFY2(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde, rw, &f), f.c_str());
        QCOMPARE(t.runden.size(), std::size_t(3));
        QCOMPARE(rundenName(t, 1), std::string("Kleines Finale"));
        QCOMPARE(t.runden[1].startnummern, (std::vector<int>{3, 4, 6, 8}));
        QCOMPARE(t.runden[2].startnummern, (std::vector<int>{1, 2, 5, 7, 9, 10}));
        // Beide Finals kehren die Vorrunde um, das Große nicht das Kleine.
        QCOMPARE(umgekehrteStartfolge(t, 1), (std::vector<int>{8, 3, 6, 4}));
        QCOMPARE(umgekehrteStartfolge(t, 2), (std::vector<int>{10, 2, 7, 9, 5, 1}));
        QVERIFY(setzeStartfolge(t, 2, umgekehrteStartfolge(t, 2), "x"));
    }

    // Breitensport im Einzel: Abläufe wie jedes Einzelturnier, aber ohne ESV, Aufstieg und Startbuch.
    void breitensportEinzel_data() { breitensport_data(); }
    void breitensportEinzel()
    {
        QFETCH(QString, fassung);
        const Regelwerk &rw = tso(fassung.toStdString());
        const Wettbewerbsart *w = rw.wettbewerbsart("Einzel");
        QVERIFY(w && w->turnierform("BSW") && w->klasseZulaessig("Hauptgruppe", "BSW", "Latein"));
        Veranstaltung v;
        v.datumVon = fassung == "2026" ? "2026-06-01" : "2027-06-01";
        v.regelwerk.tso = fassung.toStdString();
        v.aufstiegBerechnen = true;
        Turnier t = turnier(10, 5, "BSW");
        t.wettbewerbsart = "Einzel";
        t.startgruppe = "Hauptgruppe";
        t.startklasse = "BSW";
        t.turnierart = "Latein";
        t.taenze = {"Cha-Cha-Cha", "Rumba", "Jive"};
        Turnier ot = t;
        ot.turnierform = "OT";
        ot.startklasse = "D";
        std::string f;
        for (Turnier *x : {&t, &ot})
            QVERIFY2(legeErsteRundeAn(*x, true, rw, &f), f.c_str());
        QVERIFY(!t.runden[0].einzelvortrag);
        QCOMPARE(t.runden[0].zuQualifizieren, ot.runden[0].zuQualifizieren);
        Abschlussangaben a;
        a.aufstiegBerechnen = true;
        const auto offen = [&](const Turnier &x) {
            std::string l;
            for (const std::string &p : offenePunkteImTurnier(v, x, a))
                l += p + "|";
            return l;
        };
        QVERIFY(offen(ot).find("ESV") != std::string::npos && offen(ot).find("Einsendung") != std::string::npos);
        QVERIFY2(offen(t).find("ESV") == std::string::npos && offen(t).find("Einsendung") == std::string::npos
                     && offen(t).find("Aufstieg") == std::string::npos, offen(t).c_str());
        QVERIFY(hatStartbuchbezug(v, ot) && !hatStartbuchbezug(v, t));
        QVERIFY(beschlussrahmen(t, rw).text.find("Breitensport") == 0);
        Ablaufkontext k;
        k.wettbewerbsart = w;
        for (const std::string &h : schrittHinweise(v, t, k, "2026-06-01T08:00:00"))
            QVERIFY2(h.find("Tänze weichen") == std::string::npos && h.find("nicht vorgesehen") == std::string::npos, h.c_str());
    }

    // Regelwerk ohne Formation (eigene Fassung, alter eingebetteter Stand): Ablauf wie für Paare,
    // aber nie in Gruppen.
    void ohneAblaufTrotzdemStartfolge()
    {
        Regelwerk rw = tso("2026");
        rw.ablaeufe = {};
        Turnier t = turnier(10, 5, "LT");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, rw, &f), f.c_str());
        QVERIFY(ablaufDesTurniers(t, rw).implizit && t.runden[0].einzelvortrag);
        loseStartfolge(t, 0, 7, "x");
        QCOMPARE(startfolge(t, t.runden[0]).size(), std::size_t(10));
        t.runden.clear();
        t.taenze = {"Samba"};
        QVERIFY(legeErsteRundeAn(t, true, rw, &f) && !t.runden[0].einzelvortrag);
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

    // G I 15.3.1 bis 15.3.3, 16.1: Hälfte und „höchstens fünf“ zählen die Angetretenen. Wer vor der Runde zurückzieht, ist
    // nicht gestartet; wer in der Runde ausfällt oder disqualifiziert wird, schon. Befunde SE-1 und R3-DTV-1 vom 1.1.2027.
    void nichtAngetreteneZaehlenNicht_data()
    {
        QTest::addColumn<QString>("art");
        QTest::addColumn<std::vector<int>>("summen"); // der letzte Starter fällt aus
        QTest::addColumn<int>("angetreten");          // Zahl der Weiterkommenden, wenn er nicht antritt
        QTest::addColumn<int>("gestartet");           // … wenn er in der Runde ausfällt oder disqualifiziert wird
        for (const char *art : {"Formation", "Solo-Formation"}) {
            const QByteArray a = art;
            QTest::newRow((a + ": fünf am Start, alle ins Finale").constData()) << QString(art) << std::vector<int>{6, 6, 5, 2, 1, 0} << 5 << 3;
            QTest::newRow((a + ": fünf am Start, kein Kleines Finale").constData()) << QString(art) << std::vector<int>{6, 6, 6, 3, 3, 0} << 5 << 3;
            QTest::newRow((a + ": drei von sechs genügen").constData()) << QString(art) << std::vector<int>{6, 6, 4, 3, 3, 2, 0} << 3 << 5;
        }
    }
    void nichtAngetreteneZaehlenNicht()
    {
        QFETCH(QString, art);
        QFETCH(std::vector<int>, summen);
        QFETCH(int, angetreten);
        QFETCH(int, gestartet);
        const Regelwerk &rw = tso("2027");
        const int n = static_cast<int>(summen.size());
        Turnier t = turnier(n, 6, "LT", art.toStdString());
        QVERIFY(legeErsteRundeAn(t, true, rw));
        zieheVorRundeZurueck(t, 0, n, true, 0);
        kreuze(t.runden[0], summen);
        QCOMPARE(gestarteteDerRunde(t.runden[0]), n - 1);
        QCOMPARE(zahlMitMehrheit(schnittanalyse(t, 0, rw)), angetreten);
        Turnier weiter = t;
        std::string f;
        QVERIFY2(legeNaechsteRundeAn(weiter, 0, angetreten, zielFuerSchnitt(weiter, 0, angetreten, rw), rw, &f), f.c_str());
        QCOMPARE(weiter.runden.size(), std::size_t(angetreten == n - 1 ? 2 : 3)); // alle im Finale: kein Kleines
        for (const Ausfallart a : {Ausfallart::Aufgabe, Ausfallart::Verletzung, Ausfallart::Disqualifikation}) {
            t.runden[0].ausfaelle = {{n, 0, a, false, "Test"}};
            QCOMPARE(gestarteteDerRunde(t.runden[0]), n);
            QCOMPARE(zahlMitMehrheit(schnittanalyse(t, 0, rw)), gestartet);
        }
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
        QVERIFY(legeErsteRundeAn(t, true, rw, nullptr, 0, "grosses-finale"));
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
        QVERIFY(legeErsteRundeAn(t, true, rw, nullptr, 0, "grosses-finale"));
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

    // G I 19.3, 17.6: Fällt ein oberer Wertungsrichter ersatzlos aus, entscheiden die vollzähligen unteren weiter. Fällt ein
    // unterer aus, bleibt der Platz geteilt, mit dem wirklichen Grund. Befund R3-DTV-Z-01 vom 1.1.2027.
    void gleichstandNachAusfallEinesWertungsrichters()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(5, 6);
        QVERIFY(legeErsteRundeAn(t, true, rw, nullptr, 0, "grosses-finale"));
        t.runden[0].wrGruppen[0].wertungsrichterIds = {1, 2, 3};
        t.runden[0].wrGruppen[1].wertungsrichterIds = {4, 5, 6};
        const auto hinweis = [](const Turnier &x) {
            std::string s;
            for (const std::string &h : werteEndrundeImTurnier(x, x.runden[0]).hinweise)
                s += h + "\n";
            return QString::fromStdString(s);
        };
        Turnier oben = t;
        QVERIFY(streicheAusLaufenderRunde(oben, 0, 6));
        oben.runden[0].wertungen = {{{1, 2, 1, 3, 2}, {2, 1, 2, 1, 3}, {3, 3, 3, 2, 1}, {4, 4, 4, 4, 4}, {5, 5, 5, 5, 5}}};
        QCOMPARE(platz(oben, 1), (Platzbereich{1, 1})); // gleich nach Regel 5 bis 8; untere: 1 2 1 gegen 2 1 2
        QCOMPARE(platz(oben, 2), (Platzbereich{2, 2}));
        QVERIFY2(hinweis(oben).contains(QStringLiteral("entschieden durch die Wertungen der Gruppe „untere“")), qPrintable(hinweis(oben)));
        // Lift: weiter nur die unteren
        oben.runden[0].lifts = {{1, "Vortrag", 3}, {1, "Vortrag", 4}, {1, "Vortrag", 5}};
        QVERIFY2(!hinweis(oben).contains(QStringLiteral("17.6")), qPrintable(hinweis(oben)));
        oben.runden[0].lifts = {{1, "Vortrag", 1}, {1, "Vortrag", 2}};
        QVERIFY2(hinweis(oben).contains(QStringLiteral("17.6")), qPrintable(hinweis(oben)));

        Turnier unten = t;
        QVERIFY(streicheAusLaufenderRunde(unten, 0, 3));
        unten.runden[0].wertungen = oben.runden[0].wertungen;
        QCOMPARE(platz(unten, 1), (Platzbereich{1, 2}));
        QVERIFY2(hinweis(unten).contains(QStringLiteral("In der WR-Gruppe „untere“ ist ein Wertungsrichter ausgefallen")), qPrintable(hinweis(unten)));
        QVERIFY2(!hinweis(unten).contains(QStringLiteral("nicht gelost")), qPrintable(hinweis(unten)));
        for (Wrgruppe &g : unten.runden[0].wrGruppen)
            g.wertungsrichterIds.clear();
        QVERIFY2(hinweis(unten).contains(QStringLiteral("nicht gelost")), qPrintable(hinweis(unten)));
    }

    // Gegenprüfung zu R3-DTV-Z-01 (N1): Fällt zugleich ein oberer aus, sind die Gruppen wieder gleich groß. Die untere ist
    // trotzdem unvollständig, auch wenn jemand gar nicht antrat. Ausfälle wie im Programm mit Vermerk.
    void gleichstandNachAusfallUntenUndOben()
    {
        const Regelwerk &rw = tso("2027");
        for (const int n : {6, 8}) {
            const int je = n / 2;
            Turnier t = turnier(5, n);
            QVERIFY(legeErsteRundeAn(t, true, rw, nullptr, 0, "grosses-finale"));
            t.ablauf.runde = 0;
            Runde &r = t.runden[0];
            std::vector<int> unten, oben;
            r.wertungen = {TanzWertungen(5)};
            for (int w = 1; w <= n; ++w) {
                (w <= je ? unten : oben).push_back(w);
                for (int s = 0; s < 5; ++s) // die unteren setzen Nr. 1 vor Nr. 2, die oberen umgekehrt
                    r.wertungen[0][static_cast<std::size_t>(s)].push_back(s > 1 ? s + 1 : (w <= je) == (s == 0) ? 1 : 2);
            }
            r.wrGruppen[0].wertungsrichterIds = unten;
            r.wrGruppen[1].wertungsrichterIds = oben;
            const auto hinweis = [](const Turnier &x) {
                std::string s;
                for (const std::string &h : werteEndrundeImTurnier(x, x.runden[0]).hinweise)
                    s += h + "\n";
                return QString::fromStdString(s);
            };
            const auto faelltAus = [](Turnier &x, int id) { return nimmWertungsrichterHeraus(x, id) && streicheAusLaufenderRunde(x, 0, id); };
            QCOMPARE(platz(t, 1), (Platzbereich{1, 1}));

            QVERIFY(faelltAus(t, je) && faelltAus(t, n));
            QCOMPARE(t.runden[0].wrGruppen[0].wertungsrichterIds.size(), t.runden[0].wrGruppen[1].wertungsrichterIds.size());
            QCOMPARE(platz(t, 1), (Platzbereich{1, 2}));
            QVERIFY2(hinweis(t).contains(QStringLiteral("In der WR-Gruppe „untere“ ist ein Wertungsrichter ausgefallen")), qPrintable(hinweis(t)));
            Turnier nichtDa = t; // rechnet mit einer Kopie der Runde ohne Nr. 5
            nichtDa.runden[0].ausfaelle.push_back({5, 0, Ausfallart::NichtAngetreten, {}});
            QVERIFY(nieGestartet(nichtDa, 5));
            QCOMPARE(platz(nichtDa, 1), (Platzbereich{1, 2}));
            // Lift: Mehrheit aller, nicht der verbliebenen unteren
            Turnier lift = t;
            for (int w = 1; w < je; ++w)
                lift.runden[0].lifts.push_back({1, "Vortrag", w});
            QVERIFY2(!hinweis(lift).contains(QStringLiteral("17.6")), qPrintable(hinweis(lift)));

            // Ein vollwertiger Ersatz in der Gruppe ist keine Lücke.
            Turnier ersetzt = t;
            Runde &e = ersetzt.runden[0];
            Gerichtswechsel w;
            w.altId = je;
            w.neuId = 99;
            ersetzt.ablauf.gerichtswechsel.push_back(w);
            e.wertungsrichterIds.push_back(99);
            e.wrGruppen[0].wertungsrichterIds.push_back(99);
            QCOMPARE(gleichstandGruppeHindernis(ersetzt, e), std::string());

            // Beide zurückgenommen: wieder vollzählig. Ebenso nach neuer Losung, und die Rücknahme danach hält die Gruppen gleich groß.
            Turnier zurueck = t, gelost = t;
            loseWrGruppen(gelost, 0, 7);
            QCOMPARE(gleichstandGruppeHindernis(gelost, gelost.runden[0]), std::string());
            for (Turnier *x : {&zurueck, &gelost}) {
                for (int i = 0; i < 2; ++i)
                    QVERIFY(nimmGerichtswechselZurueck(Veranstaltung(), *x, "2027-03-06T21:00:00", "Irrtum", ""));
                QCOMPARE(wrGruppenHindernis(*x, x->runden[0]), std::string());
                QCOMPARE(gleichstandGruppeHindernis(*x, x->runden[0]), std::string());
            }
            QCOMPARE(platz(zurueck, 1), (Platzbereich{1, 1}));
        }
    }

    // Gegenprüfung zu R3-DTV-Z-02 (N3): Nach der Auswertung sind Ausfall, Ersatz und Losen ausgeblendet. Der Grund nennt den
    // Weg über die Wertung, und der geht.
    void stichrundeMitUngerademGerichtNenntWeg()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(4, 6, "AT");
        QVERIFY(legeErsteRundeAn(t, true, rw));
        kreuze(t.runden[0], {6, 5, 4, 3});
        QVERIFY(legeNaechsteRundeAn(t, 0, 4, Rundenart::Endrunde, rw));
        t.ablauf.runde = 1;
        t.runden[1].wrGruppen[0].wertungsrichterIds = {1, 2, 3};
        t.runden[1].wrGruppen[1].wertungsrichterIds = {4, 5, 6};
        t.runden[1].wertungen = {{{1, 1, 1, 1, 1, 1}, {2, 3, 4, 2, 3, 4}, {4, 2, 3, 4, 2, 3}, {3, 4, 2, 3, 4, 2}}};
        const auto endrunde = t.runden[1].wertungen;
        QVERIFY(nimmWertungsrichterHeraus(t, 6)); // erst für die Stichrunde
        const auto setzeAn = [&rw](Turnier &x, std::string *f) { return legeStichrundeAn(x, stichrundeUmPlatzEins(x, rw), "2027-03-06T21:00:00", "TL", rw, f, 7); };
        std::string f;
        QVERIFY(!setzeAn(t, &f));
        const QString grund = QString::fromStdString(f);
        for (const char *weg : {"stehen 5", "‹ Zurück", "Ersatz einsetzen", "weiteren Wertungsrichter herausnehmen"})
            QVERIFY2(grund.contains(QString::fromUtf8(weg)), qPrintable(grund));
        QVERIFY2(!grund.contains(QStringLiteral("zurücknehmen")) && !grund.contains(QStringLiteral("neu losen")), qPrintable(grund));
        Turnier ersatz = t, weniger = t;
        QVERIFY(setzeErsatzwertungsrichter(ersatz, 6, 7, "TL"));
        QVERIFY(nimmWertungsrichterHeraus(weniger, 5));
        for (Turnier *x : {&ersatz, &weniger}) {
            QVERIFY2(setzeAn(*x, &f), f.c_str());
            QCOMPARE(x->runden[1].wertungen, endrunde);
            QCOMPARE(x->stichrunden[0].wrGruppen[0].wertungsrichterIds.size(), x->stichrunden[0].wrGruppen[1].wertungsrichterIds.size());
        }
    }

    // Befund R3-DTV-Z-02 vom 1.1.2027: Mit fünf Wertungsrichtern geht es nicht in die nächste Runde, der Grund nennt die Auswege.
    void ungeradesGerichtNenntAuswege()
    {
        Turnier t = turnier(5, 6);
        QVERIFY(legeErsteRundeAn(t, true, tso("2027"), nullptr, 0, "grosses-finale"));
        QVERIFY(nimmWertungsrichterHeraus(t, 6));
        t.runden[0].wertungsrichterIds.clear();
        loseWrGruppen(t, 0, 4711);
        const QString h = QString::fromStdString(wrGruppenHindernis(t, t.runden[0]));
        for (const char *weg : {"Ersatz einsetzen", "Ausfall zurücknehmen", "weiteren Wertungsrichter herausnehmen", "neu losen"})
            QVERIFY2(h.contains(QString::fromUtf8(weg)), qPrintable(h));
        QVERIFY(nimmWertungsrichterHeraus(t, 5)); // der genannte Weg geht
        loseWrGruppen(t, 0, 4711);
        QCOMPARE(wrGruppenHindernis(t, t.runden[0]), std::string());
    }

    // 17.6: Mehrheit der unteren Wertungsrichter, nicht des ganzen Gerichts.
    void liftNurUntereWr()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(3, 6);
        QVERIFY(legeErsteRundeAn(t, true, rw, nullptr, 0, "grosses-finale"));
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

    // G I 8.3, 8.3.1: begrenzt nur bis zur Regionalliga, Solo-Formation gar nicht (G II 58.3)
    void trickregelJeLiga()
    {
        const Regelwerk &rw = tso("2027");
        for (const auto &[liga, gilt] : {std::pair("Landesliga", true), std::pair("Oberliga", true), std::pair("Regionalliga", true),
                                         std::pair("2. Bundesliga Nord", false), std::pair("1. Bundesliga", false)}) {
            Turnier t = turnier(8, 6);
            t.startklasse = liga;
            QCOMPARE(trickregel(t, rw) != nullptr, gilt);
            t.wettbewerbsart = "Solo-Formation";
            QVERIFY(!trickregel(t, rw));
        }
    }

    // Probe verwarnt, Vorrunde zweiter Verstoß: Disqualifikation. Kleines und Großes Finale: sofort.
    void trickbegrenzung()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(8, 6);
        setzeTrickvermerk(t, kTrickProbe, 2, true); // in der Probe nur Verwarnung
        QCOMPARE(t.trickProbe, std::vector<int>{2});
        QVERIFY(disqualifizierte(t).empty());
        QCOMPARE(verwarnungDisqualifikationImTurnier(t, 2), 0); // nicht der ESV-Wert der Schrittbegrenzung
        QVERIFY(legeErsteRundeAn(t, true, rw));
        QVERIFY(trickDisqualifikationVorgesehen(t, 0, 2));
        QVERIFY(!trickDisqualifikationVorgesehen(t, 0, 3));
        setzeTrickvermerk(t, 0, 3, false);
        QVERIFY(!trickDisqualifikationVorgesehen(t, 0, 3)); // der eigene Vermerk zählt nicht
        QVERIFY(pruefeTrickbegrenzung(t, rw).empty());
        setzeTrickvermerk(t, 0, 2, false);
        auto h = pruefeTrickbegrenzung(t, rw);
        QCOMPARE(h.size(), std::size_t(1));
        QCOMPARE(h[0].text, std::string("Startnummer 2: zweiter Verstoß gegen die Trickbegrenzung im selben Turnier (Vorrunde), nach TSO G I 8.3.1 ist die "
                                        "Formation zu disqualifizieren"));
        setzeTrickvermerk(t, 0, 2, true); // ersetzt
        QCOMPARE(t.runden[0].trickvermerke.size(), std::size_t(2));
        QVERIFY(pruefeTrickbegrenzung(t, rw).empty());
        QCOMPARE(disqualifizierte(t), std::vector<int>{2});
        QCOMPARE(verwarnungDisqualifikationImTurnier(t, 2), 3);

        // Weiter ohne Nr. 2: Sie hat 6 Kreuze, zählt aber nicht mehr. Mehrheit (4 von 6) haben Nr. 1, 3, 4, 5.
        kreuze(t.runden[0], {6, 6, 5, 4, 4, 3, 1, 1});
        QCOMPARE(zahlMitMehrheit(schnittanalyse(t, 0, rw)), 4);
        std::string f;
        QVERIFY2(legeNaechsteRundeAn(t, 0, 4, Rundenart::Endrunde, rw, &f), f.c_str());
        QCOMPARE(t.runden[1].startnummern, (std::vector<int>{6, 7, 8}));
        QCOMPARE(t.runden[2].startnummern, (std::vector<int>{1, 3, 4, 5}));

        // Platzierungsrunden: Disqualifikation ohne vorherige Verwarnung
        QVERIFY(trickDisqualifikationVorgesehen(t, 1, 7) && trickDisqualifikationVorgesehen(t, 2, 4));
        setzeTrickvermerk(t, 1, 7, false);
        h = pruefeTrickbegrenzung(t, rw);
        QCOMPARE(h.size(), std::size_t(1));
        QVERIFY(h[0].text.find("Platzierungsrunde (Kleines Finale)") != std::string::npos);
        entferneTrickvermerk(t, 1, 7);
        // Disqualifikation ohne Vorgeschichte in der Vorrunde
        entferneTrickvermerk(t, kTrickProbe, 2);
        QVERIFY(t.trickProbe.empty());
        h = pruefeTrickbegrenzung(t, rw);
        QCOMPARE(h.size(), std::size_t(1));
        QVERIFY(h[0].text.find("schon beim ersten Verstoß (Vorrunde)") != std::string::npos);
        t.startklasse = "1. Bundesliga";
        h = pruefeTrickbegrenzung(t, rw);
        QCOMPARE(h.size(), std::size_t(1));
        QVERIFY(h[0].text.find("nicht begrenzt") != std::string::npos);
    }

    // Wirkung wie jede Disqualifikation nach der Runde (C 19.1): Feld, Plätze, Platzziffern; neben einer Lift-Disqualifikation.
    void trickDisqualifikationWieJede()
    {
        const Regelwerk &rw = tso("2027");
        for (const int wo : {0, 1, 2}) {
            const int nr = wo == 0 ? 4 : wo == 1 ? 7 : 2;
            const auto lauf = [&](bool trick) {
                Turnier t = turnier(8, 6);
                const auto disqualifiziere = [&](int ri) {
                    if (ri != wo)
                        return;
                    if (trick)
                        setzeTrickvermerk(t, ri, nr, true);
                    else
                        t.runden[static_cast<std::size_t>(ri)].ausfaelle.push_back({nr, 1, Ausfallart::Disqualifikation, false, "erfunden", {}});
                };
                if (!legeErsteRundeAn(t, true, rw))
                    return t;
                kreuze(t.runden[0], {6, 6, 5, 4, 4, 3, 1, 1});
                disqualifiziere(0);
                if (!legeNaechsteRundeAn(t, 0, zahlMitMehrheit(schnittanalyse(t, 0, rw)), Rundenart::Endrunde, rw) || t.runden.size() != 3)
                    return t;
                t.runden[1].wertungen = {{{2, 2, 2, 2, 2, 2}, {1, 1, 1, 1, 1, 1}, {3, 3, 3, 3, 3, 3}}};
                t.runden[2].wertungen = {{{1, 1, 1, 1, 1, 1}, {2, 2, 2, 2, 2, 2}, {3, 3, 3, 3, 3, 3}, {4, 4, 4, 4, 4, 4}}};
                if (t.runden[2].startnummern.size() == 5)
                    t.runden[2].wertungen[0].push_back({5, 5, 5, 5, 5, 5});
                disqualifiziere(1);
                disqualifiziere(2);
                return t;
            };
            const Turnier a = lauf(true), b = lauf(false);
            QCOMPARE(a.runden.size(), std::size_t(3));
            for (std::size_t i = 0; i < 3; ++i)
                QCOMPARE(a.runden[i].startnummern, b.runden[i].startnummern);
            const Gesamtergebnis ga = gesamtergebnisImTurnier(a, rw), gb = gesamtergebnisImTurnier(b, rw);
            QCOMPARE(ga.zeilen.size(), std::size_t(8));
            QCOMPARE(gb.zeilen.size(), std::size_t(8));
            for (std::size_t i = 0; i < 8; ++i) {
                QCOMPARE(ga.zeilen[i].startnummer, gb.zeilen[i].startnummer);
                QCOMPARE(ga.zeilen[i].platz, gb.zeilen[i].platz);
                QCOMPARE(ga.zeilen[i].status, gb.zeilen[i].status);
                QCOMPARE(ga.zeilen[i].geschlagen, gb.zeilen[i].geschlagen);
                if (ga.zeilen[i].startnummer == nr)
                    QCOMPARE(ga.zeilen[i].status, Ergebnisstatus::Disqualifiziert);
            }
            const auto pa = platzziffern(a, rw), pb = platzziffern(b, rw);
            QCOMPARE(pa.size(), std::size_t(8));
            for (std::size_t i = 0; i < pa.size(); ++i) {
                QCOMPARE(pa[i].zehntel, pb[i].zehntel);
                if (pa[i].startnummer == nr)
                    QCOMPARE(pa[i].zehntel, 80); // letzter Platz des Turniers (G I 20.5)
            }
            QCOMPARE(verwarnungDisqualifikationImTurnier(a, nr), verwarnungDisqualifikationImTurnier(b, nr));
        }
        // Lift (gewöhnliche Disqualifikation) und Trick für dieselbe Formation: Jede lässt sich für sich zurücknehmen.
        Turnier t = turnier(3, 6);
        QVERIFY(legeErsteRundeAn(t, true, rw));
        t.runden[0].ausfaelle.push_back({1, 0, Ausfallart::Disqualifikation, false, "Lift", {}});
        setzeTrickvermerk(t, 0, 1, true);
        QCOMPARE(disqualifizierte(t), std::vector<int>{1});
        QCOMPARE(verwarnungDisqualifikationImTurnier(t, 1), 3);
        entferneTrickvermerk(t, 0, 1);
        QCOMPARE(disqualifizierte(t), std::vector<int>{1});
        setzeTrickvermerk(t, 0, 1, true);
        t.runden[0].ausfaelle.clear();
        QCOMPARE(disqualifizierte(t), std::vector<int>{1});
        entferneTrickvermerk(t, 0, 1);
        QVERIFY(disqualifizierte(t).empty());
        // Abmelden nimmt die Vermerke mit, sonst erbt sie die nächste Formation mit der Nummer
        setzeTrickvermerk(t, kTrickProbe, 2, false);
        setzeTrickvermerk(t, 0, 2, false);
        entferneMeldung(t, 2);
        QVERIFY(t.trickProbe.empty() && t.runden[0].trickvermerke.empty());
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
        kreuze(t.runden[0], {6, 5, 4, 3}); // Vorrunde ist Pflicht (G I 14.3), alle vier kommen weiter (15.3.6)
        QVERIFY(legeNaechsteRundeAn(t, 0, 4, Rundenart::Endrunde, rw));
        Runde &r = t.runden[1];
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

    // Prüfrunde 2, SK-2: Nr. 3 tritt zur Stichrunde nicht an. Nr. 4 rückt vor sie, bleibt aber hinter Nr. 2.
    void stichrundeMitAusfall()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(4, 6, "AT");
        QVERIFY(legeErsteRundeAn(t, true, rw));
        kreuze(t.runden[0], {6, 5, 4, 3});
        QVERIFY(legeNaechsteRundeAn(t, 0, 4, Rundenart::Endrunde, rw));
        t.runden[1].wrGruppen[0].wertungsrichterIds = {1, 2, 3};
        t.runden[1].wrGruppen[1].wertungsrichterIds = {4, 5, 6};
        t.runden[1].wertungen = {{{1, 1, 1, 1, 1, 1}, {2, 3, 4, 2, 3, 4}, {4, 2, 3, 4, 2, 3}, {3, 4, 2, 3, 4, 2}}};
        QVERIFY(legeStichrundeAn(t, stichrundeUmPlatzEins(t, rw), "2027-03-06T21:00:00", "TL", rw));
        Stichrunde &s = t.stichrunden[0];
        s.wertungen = {{{1, 1, 1, 1, 1, 1}, {2, 2, 2, 2, 2, 2}, {3, 3, 3, 3, 3, 3}}};
        s.ausfaelle.push_back({3, 0, Ausfallart::NichtAngetreten, false, {}, {}});
        for (std::size_t w = 0; w < 6; ++w)
            setzeAusgefalleneAnsEnde(s.wertungen[0], w, ausgefallenImTanz(s, 0));
        QCOMPARE(platz(t, 2), (Platzbereich{2, 2}));
        QCOMPARE(platz(t, 4), (Platzbereich{3, 3}));
        QCOMPARE(platz(t, 3), (Platzbereich{4, 4}));
        QVERIFY(stichrundenausfallSaetze(t, s).front().find("F I") == std::string::npos); // gilt nur für Paare
    }

    // G I 15.3.1: An der Endrunde nimmt mindestens die Hälfte der Zwischenrunde teil.
    void endrundeMindestensDieHaelfte()
    {
        for (const char *fassung : {"2026", "2027"}) {
            const Regelwerk &rw = tso(fassung);
            Turnier t = turnier(11, 6);
            QVERIFY(legeErsteRundeAn(t, true, rw));
            kreuze(t.runden[0], {6, 6, 5, 5, 4, 4, 4, 4, 2, 1, 1});
            QVERIFY(legeNaechsteRundeAn(t, 0, 8, Rundenart::Zwischenrunde, rw));
            // drei mit Mehrheit, der Vierte eindeutig
            kreuze(t.runden[1], {6, 6, 6, 3, 2, 2, 2, 2});
            QCOMPARE(zahlMitMehrheit(schnittanalyse(t, 1, rw)), 4);
            // Nr. 4 und 5 gleich: fünf statt drei
            kreuze(t.runden[1], {6, 6, 6, 3, 3, 2, 2, 2});
            const Schnittanalyse a = schnittanalyse(t, 1, rw);
            QCOMPARE(zahlMitMehrheit(a), 5);
            for (const Schnittoption &o : a.optionen)
                QCOMPARE(o.zulaessigkeit == Zulaessigkeit::Unzulaessig, o.paare < 4 || o.paare > 6);
            // Zwei oder sieben: zu wenige oder zu viele, das entscheidet die Turnierleitung
            kreuze(t.runden[1], {5, 5, 4, 4, 4, 4, 4, 0});
            QCOMPARE(schnittanalyse(t, 1, rw).vorschlag, -1);
        }
    }

    // G I 15.3.1 gegen 15.3.5 (G II 65.3.1, 65.3.5): Sind wegen Gleichstands nur weniger als die Hälfte oder mehr als sechs
    // möglich, nennt die Begründung die Höchstzahl. Befund RW-4 vom 2026-12-31: Dort stand „Abweichend von der Mehrheit“.
    void mehrAlsSechsNachZwischenrunde()
    {
        for (const auto &[art, fundstelle] : {std::pair{"Formation", "G I 15.3.5"}, std::pair{"Solo-Formation", "G II 65.3.5"}}) {
            const Regelwerk &rw = tso("2027");
            Turnier t = turnier(11, 6);
            t.wettbewerbsart = art;
            QVERIFY(legeErsteRundeAn(t, true, rw));
            kreuze(t.runden[0], {6, 6, 6, 6, 6, 6, 6, 6, 6, 1, 1});
            std::string f;
            QVERIFY2(legeNaechsteRundeAn(t, 0, 9, Rundenart::Zwischenrunde, rw, &f), f.c_str());
            kreuze(t.runden[1], {6, 6, 6, 6, 4, 4, 4, 4, 2});
            const Schnittanalyse a = schnittanalyse(t, 1, rw);
            QCOMPARE(a.vorschlag, -1);
            int geprueft = 0;
            for (const Schnittoption &o : a.optionen)
                if (o.paare >= 8) {
                    ++geprueft;
                    QCOMPARE(o.zulaessigkeit, Zulaessigkeit::Turnierleitung);
                    QVERIFY2(o.begruendung.starts_with("Mehr als 6") && o.begruendung.find(fundstelle) != std::string::npos
                                 && o.begruendung.find("Abweichend") == std::string::npos, o.begruendung.c_str());
                }
            QCOMPARE(geprueft, 2);
        }
    }

    // G I 15.4, 18.1, 19.3: Auch zur Stichrunde wird gelost, und bei Gleichstand entscheiden die unteren.
    void stichrundeMitUnterenWertungsrichtern()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(4, 6, "AT");
        QVERIFY(legeErsteRundeAn(t, true, rw));
        kreuze(t.runden[0], {6, 5, 4, 3});
        QVERIFY(legeNaechsteRundeAn(t, 0, 4, Rundenart::Endrunde, rw));
        Runde &r = t.runden[1];
        r.wrGruppen[0].wertungsrichterIds = {1, 2, 3};
        r.wrGruppen[1].wertungsrichterIds = {4, 5, 6};
        r.wertungen = {{{1, 1, 1, 1, 1, 1}, {2, 3, 4, 2, 3, 4}, {4, 2, 3, 4, 2, 3}, {3, 4, 2, 3, 4, 2}}};
        std::string f;
        QVERIFY2(legeStichrundeAn(t, stichrundeUmPlatzEins(t, rw), "2027-03-06T21:00:00", "TL", rw, &f, 7), f.c_str());
        Stichrunde &s = t.stichrunden[0];
        QCOMPARE(s.wrGruppen.size(), std::size_t(2));
        QCOMPARE(s.wrGruppen[0].wertungsrichterIds.size(), std::size_t(3));
        QVERIFY(!s.gleichstandGruppe.empty());
        QVERIFY(t.ablauf.vermerke.back().text.find("G I 15.4") != std::string::npos);
        QVERIFY(t.ablauf.vermerke.back().text.find("F I") == std::string::npos);
        // andere Startwerte, andere Gruppen
        bool anders = false;
        for (std::uint64_t los = 8; los < 20 && !anders; ++los) {
            Turnier u = t;
            u.stichrunden.clear();
            QVERIFY(legeStichrundeAn(u, stichrundeUmPlatzEins(u, rw), "2027-03-06T21:00:00", "TL", rw, &f, los));
            anders = u.stichrunden[0].wrGruppen[0].wertungsrichterIds != s.wrGruppen[0].wertungsrichterIds;
        }
        QVERIFY(anders);
        // Nr. 2 und 3 drei zu drei; unten (4, 5, 6) steht Nr. 3 vorn
        const auto unten = std::find_if(s.wrGruppen.begin(), s.wrGruppen.end(), [&](const Wrgruppe &g) { return g.name == s.gleichstandGruppe; });
        QVERIFY(unten != s.wrGruppen.end());
        for (Wrgruppe &g : s.wrGruppen)
            g.wertungsrichterIds = g.name == s.gleichstandGruppe ? std::vector<int>{4, 5, 6} : std::vector<int>{1, 2, 3};
        s.wertungen = {{{1, 1, 1, 2, 2, 2}, {2, 2, 2, 1, 1, 1}, {3, 3, 3, 3, 3, 3}}};
        QCOMPARE(platz(t, 3), (Platzbereich{2, 2}));
        QCOMPARE(platz(t, 2), (Platzbereich{3, 3}));
        QVERIFY(!werteStichrundeImTurnier(t, s, rw).ergebnis.hinweise.empty());
    }

    // Aufstiegsturnier: Eine angesetzte, nicht gewertete Stichrunde um Platz 2 hält das Ergebnis offen.
    void stichrundeUmPlatzZweiOffen()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(4, 6, "AT");
        QVERIFY(legeErsteRundeAn(t, true, rw));
        kreuze(t.runden[0], {6, 5, 4, 3});
        QVERIFY(legeNaechsteRundeAn(t, 0, 4, Rundenart::Endrunde, rw));
        t.runden[1].wrGruppen[0].wertungsrichterIds = {1, 2, 3};
        t.runden[1].wrGruppen[1].wertungsrichterIds = {4, 5, 6};
        t.runden[1].wertungen = {{{1, 1, 1, 1, 1, 1}, {2, 3, 4, 2, 3, 4}, {4, 2, 3, 4, 2, 3}, {3, 4, 2, 3, 4, 2}}};
        QVERIFY(legeStichrundeAn(t, stichrundeUmPlatzEins(t, rw), "2027-03-06T21:00:00", "TL", rw));
        QVERIFY(stichrundeUmPlatzEinsOffen(t));
        t.runden[1].wertungen[0][1] = {2, 2, 2, 2, 2, 2}; // Korrektur: Platz 2 steht fest
        t.runden[1].wertungen[0][2] = {3, 3, 3, 3, 3, 3};
        t.runden[1].wertungen[0][3] = {4, 4, 4, 4, 4, 4};
        QVERIFY(!stichrundeUmPlatzEinsOffen(t));
    }

    // G I 20.4: Wer abbricht, bekommt den letzten Platz der Runde, die dahinter rücken auf.
    void platzzifferNachAbbruch()
    {
        const Regelwerk &rw = tso("2027");
        Turnier t = turnier(12, 6);
        QVERIFY(legeErsteRundeAn(t, true, rw));
        kreuze(t.runden[0], {6, 6, 5, 5, 4, 4, 4, 4, 0, 0, 0, 0});
        t.runden[0].ausfaelle.push_back({12, 0, Ausfallart::Aufgabe, true, "", {}});
        std::string f;
        QVERIFY2(legeNaechsteRundeAn(t, 0, 8, Rundenart::Zwischenrunde, rw, &f), f.c_str());
        kreuze(t.runden[1], {6, 6, 6, 5, 5, 3, 2, 1});
        QVERIFY2(legeNaechsteRundeAn(t, 1, 5, Rundenart::Endrunde, rw, &f), f.c_str());
        Runde &r = t.runden[2];
        r.wrGruppen[0].wertungsrichterIds = {1, 2, 3};
        r.wrGruppen[1].wertungsrichterIds = {4, 5, 6};
        for (std::size_t s = 0; s < 5; ++s)
            r.wertungen[0][s].assign(6, static_cast<int>(s) + 1);
        const auto l = platzziffern(t, rw);
        QCOMPARE(l.size(), std::size_t(12));
        for (const auto &p : l)
            QCOMPARE(p.zehntel, p.startnummer == 12 ? 120 : p.startnummer >= 9 ? 100 : p.startnummer * 10);
    }

    // C 5.1, D 8.3.1: Bundesligen schreibt das Präsidium aus, Regionalligen nicht.
    void vomPraesidiumAusgeschriebeneTurniere()
    {
        const Regelwerk &rw = tso("2027");
        const auto ja = [&](const char *art, const char *form, const char *klasse) {
            Turnier t = turnier(8, 6, form, art);
            t.startklasse = klasse;
            return vomPraesidiumAusgeschrieben(t, rw);
        };
        QVERIFY(ja("Formation", "LT", "1. Bundesliga"));
        QVERIFY(ja("Formation", "LT", "2. Bundesliga Nord"));
        QVERIFY(!ja("Formation", "LT", "Regionalliga"));
        QVERIFY(ja("Formation", "DM", ""));
        QVERIFY(!ja("Formation", "AT", "Regionalliga"));
        QVERIFY(ja("FormationJMC", "RM", ""));
        QVERIFY(ja("FormationJMC", "LT", "2. Bundesliga"));
        QVERIFY(!ja("FormationJMC", "LT", "Verbandsliga"));
        QVERIFY(ja("SmallGroup", "RM", ""));
        QVERIFY(!ja("Solo", "QT", "A"));
        QVERIFY(ja("Einzel", "DM", "S"));
        QVERIFY(!ja("Einzel", "OT", "S"));
        QVERIFY(!vomDtvVergeben("LT")); // Vergabe und offene Wertung hängen weiter nur an der Turnierform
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
        QVERIFY(legeErsteRundeAn(t, true, rw, nullptr, 0, "grosses-finale"));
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

    // --- WDSF, Teil F: absolute Wertung ----------------------------------------

    // Von der WDSF veröffentlichte Wertungen der WM und EM 2022 bis 2025
    // (Quelle steht in der Datei): jede Kategorie und jede Summe, 171 Vorträge.
    void wdsfVeroeffentlichteWertungen()
    {
        QFile f(QFileInfo(QStringLiteral(TZ_AJS_DATEN)).dir().filePath(QStringLiteral("formation-wdsf.json")));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonArray runden = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("runden")).toArray();
        QCOMPARE(runden.size(), 18);
        const Turnier wm = turnier(8, 10, "WDSF WM");
        const AjsRegeln &g = ajsRegelnFuer(wdsf(), wm);
        QVERIFY(g.vorhanden);
        QCOMPARE(g.komponenten.at(2).kuerzel, std::string("TS"));
        int vortraege = 0, kategorien = 0;
        for (const auto &x : runden) {
            const QJsonObject o = x.toObject();
            const QByteArray wo = (o["name"].toString() + u' ' + o["runde"].toString()).toUtf8();
            AjsRunde a;
            a.regeln = g;
            a.toleranz = o["toleranz"].toInt();
            a.gruppen = {{1, 2, 3, 4, 5}, {6, 7, 8, 9, 10}};
            a.tanzarten = {AjsTanzart::Solo};
            std::vector<int> nummern;
            const QJsonArray nrn = o["starter"].toArray(), werte = o["werte"].toArray();
            for (qsizetype i = 0; i < nrn.size(); ++i) {
                nummern.push_back(nrn[i].toInt());
                const QJsonArray z = werte[i].toArray();
                for (int w = 0; w < 10; ++w)
                    setzeAjsWertung(a, 0, nummern.back(), w + 1, z[2 * w].toInt(), z[2 * w + 1].toInt());
            }
            const AjsAuswertung e = werteAjs(a, nummern, 1);
            QVERIFY2(e.auswertbar, wo.constData());
            for (qsizetype i = 0; i < nrn.size(); ++i, ++vortraege) {
                const AjsPaarergebnis &p = e.paare[static_cast<std::size_t>(i)];
                QVERIFY2(p.gesamt == o["gesamt"].toArray()[i].toInt(), wo.constData());
                for (int k = 0; k < 4; ++k, ++kategorien)
                    QVERIFY2(p.taenze[0].komponenten[static_cast<std::size_t>(k)].ergebnis
                                 == o["komponenten"].toArray()[i].toArray()[k].toInt(), wo.constData());
            }
        }
        QCOMPARE(vortraege, 171);
        QCOMPARE(kategorien, 684);
    }

    // F.7: mehr als fünf Formationen tanzen eine zweite Runde, bis zu zwölf dürfen alle hinein.
    void wdsfRundenfolge()
    {
        const Regelwerk &rw = wdsf();
        Turnier t = turnier(8, 10, "WDSF WM");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, rw, &f), f.c_str());
        QVERIFY(istAjsRunde(t.runden[0]));
        QVERIFY(t.runden[0].einzelvortrag);
        QCOMPARE(t.runden[0].ajs.gruppen.size(), std::size_t(2));
        QCOMPARE(t.runden[0].ajs.regeln.gruppen, (std::vector<std::string>{"TQ+MM", "TS+CP"}));
        QCOMPARE(int(ajsTanzart(t.runden[0], 0)), int(AjsTanzart::Solo));
        QVERIFY(!istAjsSolotanz(t.runden[0], 0));
        // Kreuze sieht der Ablauf hier nicht vor.
        QVERIFY(!stelleRundeAufKreuzeUm(t, 0, &f));
        punkte(t, 0, {900, 875, 850, 825, 800, 775, 750, 725});
        QVERIFY(!legeFolgerundeNachAjsAn(t, 0, 3, Rundenart::Zwischenrunde, rw, &f)); // weniger als die Hälfte
        QVERIFY2(QByteArray(f.c_str()).contains("Mindestens die Hälfte"), f.c_str());
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 8, Rundenart::Zwischenrunde, rw, &f), f.c_str());
        QCOMPARE(t.runden[1].phase, std::string("zwischenrunde"));
        QCOMPARE(int(t.runden[1].startnummern.size()), 8);
        QVERIFY(t.runden[1].einzelvortrag && istAjsRunde(t.runden[1]));
        punkte(t, 1, {900, 875, 850, 825, 800, 775, 750, 725});
        QVERIFY(!legeFolgerundeNachAjsAn(t, 1, 7, Rundenart::Endrunde, rw, &f)); // ohne Gleichstand höchstens 6
        QVERIFY2(QByteArray(f.c_str()).contains("Höchstens 6"), f.c_str());
        QVERIFY2(legeFolgerundeNachAjsAn(t, 1, 6, Rundenart::Endrunde, rw, &f), f.c_str());
        QCOMPARE(t.runden[2].phase, std::string("endrunde"));
        QVERIFY(istPlatzierungsrunde(t.runden[2]));
        QCOMPARE(int(ajsTanzart(t.runden[2], 0)), int(AjsTanzart::Solo));
        punkte(t, 2, {800, 900, 850, 850, 700, 750});
        const auto pl = [&t, &rw](int nr) {
            for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, rw).zeilen)
                if (z.startnummer == nr)
                    return std::pair(z.platz.von, z.platz.bis);
            return std::pair(0, 0);
        };
        QCOMPARE(pl(2), std::pair(1, 1));
        QCOMPARE(pl(3), std::pair(2, 3)); // gleiche Summe teilt den Platz
        QCOMPARE(pl(4), std::pair(2, 3));
        QCOMPARE(pl(5), std::pair(6, 6));
        QCOMPARE(pl(7), std::pair(7, 7));
        QCOMPARE(pl(8), std::pair(8, 8));
    }

    // F.7.4: sieben im Finale nur bei Gleichstand an der Grenze.
    void wdsfSiebenBeiGleichstand()
    {
        const Regelwerk &rw = wdsf();
        Turnier t = turnier(8, 10, "WDSF WM");
        std::string f;
        QVERIFY(legeErsteRundeAn(t, false, rw, &f));
        punkte(t, 0, {900, 875, 850, 825, 800, 775, 750, 725});
        QVERIFY(legeFolgerundeNachAjsAn(t, 0, 8, Rundenart::Zwischenrunde, rw, &f));
        punkte(t, 1, {900, 875, 850, 825, 800, 775, 775, 725});
        QVERIFY2(legeFolgerundeNachAjsAn(t, 1, 7, Rundenart::Endrunde, rw, &f), f.c_str());
        QCOMPARE(int(t.runden[2].startnummern.size()), 7);
    }

    // F.7.3, F.7.4: welche Zahlen nach Gleichstand an der Grenze zum Finale bleiben (0 = keine).
    void wdsfGleichstandAnGrenze_data()
    {
        QTest::addColumn<std::vector<int>>("werte");
        QTest::addColumn<int>("alle");
        QTest::addColumn<int>("ohne");
        QTest::addColumn<int>("zuWenige");
        QTest::addColumn<int>("zuViele");
        QTest::newRow("kein Gleichstand") << std::vector{900, 875, 850, 825, 800, 775, 750, 725} << 6 << 0 << 0 << 0;
        QTest::newRow("6. und 7. gleich") << std::vector{900, 875, 850, 825, 800, 775, 775, 725} << 7 << 5 << 0 << 0;
        QTest::newRow("6. bis 8. gleich: acht sind zu viele") << std::vector{900, 875, 850, 825, 800, 775, 775, 775} << 0 << 5 << 0 << 0;
        QTest::newRow("4. bis 7. gleich: drei sind zu wenige") << std::vector{900, 875, 850, 800, 800, 800, 800, 725} << 7 << 0 << 0 << 0;
        QTest::newRow("4. bis 8. gleich: drei sind zu wenige, acht zu viele") << std::vector{900, 875, 850, 800, 800, 800, 800, 800} << 0 << 0 << 3 << 8;
    }
    void wdsfGleichstandAnGrenze()
    {
        QFETCH(std::vector<int>, werte);
        QFETCH(int, alle);
        QFETCH(int, ohne);
        QFETCH(int, zuWenige);
        QFETCH(int, zuViele);
        const Regelwerk &rw = wdsf();
        Turnier t = turnier(8, 10, "WDSF WM");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, rw, &f), f.c_str());
        punkte(t, 0, {900, 875, 850, 825, 800, 775, 750, 725});
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 8, Rundenart::Zwischenrunde, rw, &f), f.c_str());
        punkte(t, 1, werte);
        QCOMPARE(ajsTestziel(t, 1, rw), 6);
        const Punkteschnittwahl w = punkteschnittWahl(t, 1, 6, rw);
        QCOMPARE(w.alle, alle);
        QCOMPARE(w.ohne, ohne);
        const bool gleich = werte[5] == werte[6];
        QCOMPARE(w.hindernis.empty(), !gleich || (alle > 0 && ohne > 0));
        QCOMPARE(w.abwaegung.zuWenige, zuWenige);
        QCOMPARE(w.abwaegung.zuViele, zuViele);
        QCOMPARE(testrundeHatSchnitt(t, 1, rw), alle > 0 || ohne > 0 || zuViele > 0);
        // Was die Wahl nennt, legt der Ablauf auch an, und um die Grenze nur das
        // (vier wären ein eigener Schnitt weiter oben, F.7.3).
        for (int k = 5; k <= 8; ++k) {
            Turnier u = t;
            const bool geht = legeFolgerundeNachAjsAn(u, 1, k, Rundenart::Endrunde, rw, &f);
            if (k == alle || k == ohne)
                QVERIFY2(geht, f.c_str());
            else if (gleich)
                QVERIFY(!geht);
        }
    }

    // Wo Höchstzahl und „mindestens die Hälfte“ sich ausschließen, wählt die Chairperson mit Begründung (Entscheidung
    // 30.12.2026). Ohne Begründung geht keine Zahl, still wählt das Programm nie.
    void wdsfSchnittBleibtMoeglich()
    {
        const Regelwerk &rw = wdsf();
        const auto schnitte = [&](int n, int gleichBei, const std::string &grund = {}) {
            Turnier t = turnier(n, 10, "WDSF WM");
            std::string f;
            if (!legeErsteRundeAn(t, false, rw, &f))
                return std::vector<int>{-1};
            std::vector<int> werte;
            for (int i = 0; i < n; ++i)
                werte.push_back(950 - 25 * (i == gleichBei ? i - 1 : i));
            punkte(t, 0, werte);
            std::vector<int> l;
            for (int k = 2; k <= n; ++k) {
                Turnier u = t;
                u.runden[0].schnittBegruendung = grund;
                if (legeFolgerundeNachAjsAn(u, 0, k, Rundenart::Zwischenrunde, rw, &f))
                    l.push_back(k);
            }
            return l;
        };
        QCOMPARE(schnitte(23, -1), (std::vector<int>{12}));
        QCOMPARE(schnitte(23, 12), std::vector<int>{}); // 12. und 13. gleich
        QCOMPARE(schnitte(23, 12, "Zeitplan"), (std::vector<int>{11, 13}));
        QCOMPARE(schnitte(25, -1), std::vector<int>{}); // die Hälfte sind schon 13
        QCOMPARE(schnitte(25, -1, "Zeitplan"), (std::vector<int>{12, 13}));
        QCOMPARE(schnitte(23, -1, "Zeitplan"), (std::vector<int>{12})); // die Regel geht vor
    }

    // Disqualifizierte und Ausgefallene können nicht weiterkommen: Die Hälfte zählt höchstens die Gewerteten.
    void wdsfHaelfteOhneAusgefallene()
    {
        const Regelwerk &rw = wdsf();
        Turnier t = turnier(6, 10, "WDSF WM");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, rw, &f), f.c_str());
        punkte(t, 0, {900, 875, 850, 825, 800, 775});
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 6, Rundenart::Zwischenrunde, rw, &f), f.c_str());
        punkte(t, 1, {900, 875, 850, 825, 800, 775});
        const std::vector<int> nr = t.runden[1].startnummern;
        t.runden[1].ausfaelle.push_back({nr[5], 0, Ausfallart::Disqualifikation, false, "Test"});
        for (std::size_t i : {2, 3, 4})
            t.runden[1].ausfaelle.push_back({nr[i], 0, Ausfallart::NichtAngetreten, false, "Test"});
        const Punkteschnittwahl w = punkteschnittWahl(t, 1, 2, rw);
        QVERIFY2(w.hindernis.empty() && !w.abwaegung.noetig(), w.hindernis.c_str());
        QCOMPARE(w.alle, 2);
        QVERIFY2(legeFolgerundeNachAjsAn(t, 1, 2, Rundenart::Endrunde, rw, &f), f.c_str());
        QCOMPARE(t.runden[2].phase, std::string("endrunde"));
    }

    // F.7.3: Hälfte und „bis fünf“ zählen auch hier nur, wer angetreten ist. Befund SE-1 vom 1.1.2027.
    void wdsfNichtAngetreteneZaehlenNicht()
    {
        const Regelwerk &rw = wdsf();
        std::string f;
        Turnier t = turnier(7, 10, "WDSF WM");
        QVERIFY2(legeErsteRundeAn(t, false, rw, &f), f.c_str());
        punkte(t, 0, {900, 875, 850, 825, 800, 775, 750});
        zieheVorRundeZurueck(t, 0, 7, true, 0);
        QVERIFY2(punkteschnittWahl(t, 0, 3, rw).hindernis.empty(), punkteschnittWahl(t, 0, 3, rw).hindernis.c_str());
        QVERIFY(QString::fromStdString(punkteschnittWahl(t, 0, 2, rw).hindernis).contains(QStringLiteral("3 von 6")));
        t.runden[0].ausfaelle[0].art = Ausfallart::Aufgabe; // gestartet
        QVERIFY(QString::fromStdString(punkteschnittWahl(t, 0, 3, rw).hindernis).contains(QStringLiteral("4 von 7")));

        Turnier fuenf = turnier(6, 10, "WDSF KM");
        QVERIFY2(legeErsteRundeAn(fuenf, false, rw, &f), f.c_str());
        punkte(fuenf, 0, {900, 875, 850, 825, 800, 775});
        zieheVorRundeZurueck(fuenf, 0, 6, true, 0);
        QVERIFY2(legeFolgerundeNachAjsAn(fuenf, 0, 5, Rundenart::Endrunde, rw, &f), f.c_str());
        QCOMPARE(fuenf.runden[1].phase, std::string("endrunde"));

        Turnier k = turnier(7, 10, "WDSF Invitational"); // mit Kreuzen
        QVERIFY2(legeErsteRundeAn(k, false, rw, &f), f.c_str());
        QCOMPARE(erfassungsart(k.runden[0]), Erfassungsart::Kreuze);
        kreuze(k.runden[0], {10, 9, 8, 3, 2, 1, 0});
        const auto drei = [&] {
            const Schnittanalyse a = schnittanalyse(k, 0, rw);
            return std::any_of(a.optionen.begin(), a.optionen.end(), [](const Schnittoption &o) { return o.paare == 3 && o.zulaessigkeit != Zulaessigkeit::Unzulaessig; });
        };
        QVERIFY(!drei()); // vier von sieben
        zieheVorRundeZurueck(k, 0, 7, true, 0);
        QVERIFY(drei());
    }

    // Vor der zweiten Runde kommen bei Gleichstand immer alle weiter (E.8.1.2).
    void wdsfGleichstandVorZweiterRunde()
    {
        const Regelwerk &rw = wdsf();
        Turnier t = turnier(13, 10, "WDSF WM");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, rw, &f), f.c_str());
        punkte(t, 0, {950, 925, 900, 875, 850, 825, 800, 775, 750, 750, 700, 675, 650});
        const Punkteschnittwahl w = punkteschnittWahl(t, 0, ajsTestziel(t, 0, rw), rw);
        QCOMPARE(w.alle, 10);
        QCOMPARE(w.ohne, 0);
    }

    // Bis fünf Formationen folgt auf die erste Runde das Finale.
    void wdsfFuenfFormationen()
    {
        const Regelwerk &rw = wdsf();
        Turnier t = turnier(5, 10, "WDSF KM");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, rw, &f), f.c_str());
        punkte(t, 0, {900, 875, 850, 825, 800});
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 5, Rundenart::Endrunde, rw, &f), f.c_str());
        QCOMPARE(t.runden[1].phase, std::string("endrunde"));
    }

    void wdsfVorschlag_data()
    {
        QTest::addColumn<int>("starter");
        QTest::addColumn<int>("erwartet");
        for (auto [s, e] : {std::pair(5, 5), {10, 10}, {12, 12}, {13, 9}, {15, 10}, // so bei WM und EM 2022 bis 2025
                            {20, 12}}) // höchstens 12, sonst reicht ein Finale mit 6 nicht für die Hälfte (F.7.3, F.7.4)
            QTest::addRow("%d", s) << s << e;
    }
    void wdsfVorschlag()
    {
        QFETCH(int, starter);
        QFETCH(int, erwartet);
        Turnier t = turnier(starter, 10, "WDSF WM");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, wdsf(), &f), f.c_str());
        const Phase *p = punkteschnittphase(t, 0, wdsf());
        QVERIFY(p);
        QCOMPARE(punkteschnittVorschlag(*p, starter), erwartet);
        const Phase *z = ablaufDesTurniers(t, wdsf()).ablauf->phase("zwischenrunde");
        QCOMPARE(punkteschnittVorschlag(*z, erwartet), std::min(erwartet, 6));
    }

    // Jede Runde: neue Startfolge, und die Gruppen TQ+MM / TS+CP werden neu gelost.
    void wdsfGruppenGelost()
    {
        Turnier t = turnier(8, 10, "WDSF WM");
        std::string f;
        QVERIFY(legeErsteRundeAn(t, false, wdsf(), &f));
        std::set<std::vector<int>> gesehen;
        for (unsigned s = 1; s <= 8; ++s) {
            loseStartfolge(t, 0, s, "2027-12-04T18:00:00");
            loseWrGruppen(t, 0, s);
            const auto &g = t.runden[0].ajs.gruppen;
            QCOMPARE(int(g.at(0).size()), 5);
            QCOMPARE(int(g.at(1).size()), 5);
            std::set<int> alle(g[0].begin(), g[0].end());
            alle.insert(g[1].begin(), g[1].end());
            QCOMPARE(int(alle.size()), 10);
            gesehen.insert(g[0]);
        }
        QVERIFY(gesehen.size() > 1);
    }

    // Einladungsturnier: Kreuze und Plätze nach F.7, keine absolute Wertung.
    void wdsfEinladung()
    {
        Turnier t = turnier(9, 7, "WDSF Invitational");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, wdsf(), &f), f.c_str());
        QVERIFY(!istAjsRunde(t.runden[0]));
        QVERIFY(!ajsRegelnFuer(wdsf(), t).vorhanden);
        QVERIFY(!stelleRundeAufAjsUm(t, 0, wdsf(), &f));
        QCOMPARE(t.runden[0].zuQualifizieren, 6);
    }

    // Speichern und Laden ändert an einer Runde mit eigenem AJS-Block nichts.
    void wdsfSpeichern()
    {
        Veranstaltung v;
        Turnier t = turnier(8, 10, "WDSF WM");
        std::string f;
        QVERIFY(legeErsteRundeAn(t, false, wdsf(), &f));
        punkte(t, 0, {900, 875, 850, 825, 800, 775, 750, 725});
        v.regelwerk.wdsf = "2027";
        v.turniere.push_back(t);
        Veranstaltung w;
        QString q;
        QVERIFY2(ausJson(nachJson(v), w, &q), qPrintable(q));
        const Runde &r = w.turniere.at(0).runden.at(0);
        QVERIFY(r.ajs.regeln.immerZweiWerte);
        QCOMPARE(werteAjsRunde(w.turniere[0], r).paare.at(0).gesamt, werteAjsRunde(t, t.runden[0]).paare.at(0).gesamt);
    }
};

QTEST_GUILESS_MAIN(TstFormation)
#include "tst_formation.moc"

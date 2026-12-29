// Ligatabelle JMC-Formationen (TSO 2027 I 22, 23.1; Anhang 2 Regeln 10 und 11).
// Erwartete Werte sind von Hand gerechnet, die Rechnung steht jeweils dabei.
#include "daten/ligadatei.h"
#include "daten/speicher.h"
#include "druck/druck.h"
#include "kern/ablauf.h"
#include "kern/formation.h"
#include "kern/ligatabelle.h"
#include "testregelwerk.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace tz;

namespace {

Ligaregeln regeln() { return ligaregelnJmc("2027-03-06").value_or(Ligaregeln{}); }

struct Eintrag {
    const char *name;
    int zehntel;
    std::vector<int> wertungen = {};
    Ligastatus status = Ligastatus::Ertanzt;
};

// Eingelesenes Turnier (nicht von Hand).
Ligaturnier turnier(const std::string &ort, const std::string &datum, const std::vector<Eintrag> &l)
{
    Ligaturnier t;
    t.ort = ort;
    t.datum = datum;
    t.datei = ort + ".json";
    t.turnierId = 1;
    for (const Eintrag &x : l) {
        Ligateilnehmer y;
        y.startnummer = static_cast<int>(t.teilnehmer.size()) + 1;
        y.name = x.name;
        y.verein = "TSC";
        y.status = x.status;
        y.zehntel = x.zehntel;
        y.wertungen = x.wertungen;
        y.wertung = x.wertungen.empty() ? Ligawertung::Keine : Ligawertung::Finale;
        t.gestartet += x.status != Ligastatus::NichtAngetreten;
        t.teilnehmer.push_back(y);
    }
    return t;
}

Ligazusammenstellung liga(const std::vector<Ligaturnier> &l)
{
    Ligazusammenstellung z;
    z.titel = "Regionalliga Süd";
    z.regeln = regeln();
    for (const Ligaturnier &t : l)
        fuegeLigaturnierHinzu(z, t);
    return z;
}

std::string folge(const Ligazusammenstellung &z, const Ligatabelle &e)
{
    std::string s;
    for (const Ligazeile &x : e.zeilen)
        s += (s.empty() ? "" : " ") + findeLigaformation(z, x.formationId)->name + "=" + platzText(x.platz) + (x.offen ? "?" : "");
    return s;
}

bool hinweis(const Ligatabelle &e, const char *teil)
{
    return std::any_of(e.hinweise.begin(), e.hinweise.end(), [&](const std::string &s) { return s.find(teil) != std::string::npos; });
}

// Veranstaltung mit einem JMC-Ligaturnier: `starter` Formationen, IDs M1, M2, …
Veranstaltung veranstaltung(int starter, int wr = 5)
{
    Veranstaltung v;
    v.titel = "Ligatag";
    v.datumVon = v.datumBis = "2027-03-06";
    v.regelwerk.tso = "2027";
    v.turnierstaette.ort = "Bremen";
    Turnier t;
    t.id = 7;
    t.titel = "Hauptgruppe Regionalliga JMC";
    t.wettbewerbsart = "FormationJMC";
    t.turnierform = "LT";
    t.turnierart = "JMC";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "Regionalliga";
    t.datum = "2027-03-06";
    t.taenze = {"Vortrag"};
    for (int i = 1; i <= wr; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
    }
    for (int i = 1; i <= starter; ++i) {
        Starter s;
        s.id = i;
        s.art = StarterArt::Team;
        s.teamname = "Team " + std::to_string(i);
        s.verein.name = "Verein " + std::to_string(i);
        s.paarId = "M" + std::to_string(i);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    v.turniere = {t};
    return v;
}

const Ligateilnehmer &nr(const Ligaturnier &t, int n)
{
    return *std::find_if(t.teilnehmer.begin(), t.teilnehmer.end(), [n](const Ligateilnehmer &x) { return x.startnummer == n; });
}

} // namespace

class TstLigatabelle : public QObject
{
    Q_OBJECT

private slots:
    void regelnAusDerDatei()
    {
        const Ligaregeln r = regeln();
        QCOMPARE(r.turniereVon, 3); // I 23.1.1
        QCOMPARE(r.turniereBis, 6);
        QCOMPARE(r.nichtAngetretenZuschlag, 3); // I 22.3
        QCOMPARE(r.abstiegAbNichtAntritten, 2); // I 25.6
        QVERIFY(!ligaregelnJmc("2026-03-07"));  // bis 2026 galt erst die Majorität der Plätze
        Veranstaltung v = veranstaltung(5);
        QVERIFY(ligaregelnImTurnier(v, v.turniere[0]));
        v.turniere[0].turnierform = "DM";
        QVERIFY(!ligaregelnImTurnier(v, v.turniere[0]));
    }

    // Datei aus der Zeit vor Revision 6: Das eingebettete Regelwerk kennt keine Rangliste, die installierte Fassung schon.
    void aeltereDatei()
    {
        Veranstaltung alt;
        QString f;
        QVERIFY2(lade(QStringLiteral(TZ_TESTDATEN "/vergleichslauf/veranstaltungen/zufall-dtv-2027-3.json"), alt, &f), qPrintable(f));
        Veranstaltung v = veranstaltung(5);
        v.regelwerk = alt.regelwerk;
        QVERIFY(regelnDesTurniers(v, v.turniere[0]).revision < 6);
        const auto r = ligaregelnImTurnier(v, v.turniere[0]);
        QVERIFY(r);
        QCOMPARE(r->turniereBis, 6);
    }

    // Regel 9 und 10. A, B, C, D in drei Turnieren:
    // A 1 2 3 = 6; B 2 2 2 = 6 (halbe Plätze gibt es in T2: A und B teilen 1.–2. → 1,5)
    void summeUndRegelZehn()
    {
        const Ligazusammenstellung z = liga({turnier("X", "2027-01-10", {{"A", 10}, {"B", 20}, {"C", 30}, {"D", 40}}),
                                             turnier("Y", "2027-02-10", {{"A", 15}, {"B", 15}, {"C", 30}, {"D", 40}}),
                                             turnier("Z", "2027-03-10", {{"A", 30}, {"B", 20}, {"C", 10}, {"D", 40}})});
        const Ligatabelle e = werteLiga(z);
        QVERIFY(e.vollstaendig);
        // A 5,5; B 5,5; C 7; D 12. Rang 1: A hat einen 1. Platz, B keinen (1,5 zählt erst bei „2. und besser“).
        QCOMPARE(folge(z, e), std::string("A=1. B=2. C=3. D=4."));
        QCOMPARE(e.zeilen[0].summe, 55);
        QCOMPARE(e.zeilen[0].regel, 10);
        QCOMPARE(e.zeilen[0].begruendung, std::string("Gleiche Summe, Regel 10: 1 × Platz 1 und besser, Summe 1"));
        QVERIFY(e.zeilen[2].begruendung.empty());
        QCOMPARE(e.gleichstaende.size(), std::size_t(1));
        QCOMPARE(e.gleichstaende[0].schritte, (std::vector<std::string>{"Regel 10, Rang 1, Platz 1 und besser: A 1 (1), B 0 (0)"}));
        QVERIFY(e.hinweise.empty());
    }

    // Regel 11 mit 15 Wertungen (Mehrheit 8). Beide 18 Punkte, kein Platz „1. und besser“ → Regel 10 trennt nicht.
    // A: Finale 4 4 4 5 3 | 2 Kreuze bei Kreuzvorgabe 7 von 10: 7 7 10 10 10 | Finale 6 6 5 6 7
    // B: 1 Kreuz: 7 10 10 10 10                               | Finale 4 4 4 4 4 | Finale 6 6 6 5 7
    // „6 und besser“: A 9 (3+4+4+4+5+5+6+6+6 = 43), B 9 (20+5+18 = 43) → gleich; „7 und besser“: A 12, B 11.
    void regelElfMitKreuzen()
    {
        const std::vector<Ligaturnier> l{
            turnier("X", "2027-01-10", {{"A", 40, {4, 4, 4, 5, 3}}, {"B", 80, {7, 10, 10, 10, 10}}}),
            turnier("Y", "2027-02-10", {{"A", 80, {7, 7, 10, 10, 10}}, {"B", 40, {4, 4, 4, 4, 4}}}),
            turnier("Z", "2027-03-10", {{"A", 60, {6, 6, 5, 6, 7}}, {"B", 60, {6, 6, 6, 5, 7}}})};
        const Ligazusammenstellung z = liga(l);
        const Ligatabelle e = werteLiga(z);
        QCOMPARE(folge(z, e), std::string("A=1. B=2."));
        QCOMPARE(e.zeilen[0].regel, 11);
        QCOMPARE(e.gleichstaende[0].schritte,
                 (std::vector<std::string>{"Regel 10, Rang 1, Platz 1 und besser: A 0 (0), B 0 (0)",
                                           "Regel 11, Rang 1, Platz 6 und besser: A 9 (43), B 9 (43)",
                                           "Regel 11, Rang 1, Platz 7 und besser: A 12 (64), B 11 (57)"}));
        QCOMPARE(e.zeilen[1].begruendung, std::string("Gleiche Summe, Regel 11: 11 Wertungen Platz 7 und besser, Summe 57"));

        // Fehlen einer Formation Wertungen, wird nichts entschieden, auch nicht für die andere.
        auto ohne = l;
        ohne[2].teilnehmer[1].wertungen.clear();
        const Ligazusammenstellung zo = liga(ohne);
        const Ligatabelle o = werteLiga(zo);
        QCOMPARE(folge(zo, o), std::string("A=1.–2.? B=1.–2.?"));
        QVERIFY(hinweis(o, "Einzelwertungen fehlen für B (Z)"));
        QCOMPARE(o.gleichstaende[0].schritte.back(), std::string("Regel 11, Rang 1: Einzelwertungen fehlen, offen."));

        // Gleiche Wertungen in anderer Reihenfolge: geteilt, aber entschieden, soweit die Regel reicht.
        auto gleich = l;
        gleich[0] = turnier("X", "2027-01-10", {{"A", 40, {4, 4, 4, 4, 4}}, {"B", 80, {7, 7, 10, 10, 10}}});
        gleich[1] = turnier("Y", "2027-02-10", {{"A", 80, {7, 7, 10, 10, 10}}, {"B", 40, {4, 4, 4, 4, 4}}});
        gleich[2].teilnehmer[1].wertungen = {7, 6, 5, 6, 6};
        const Ligazusammenstellung zg = liga(gleich);
        const Ligatabelle g = werteLiga(zg);
        QCOMPARE(folge(zg, g), std::string("A=1.–2. B=1.–2."));
        QCOMPARE(g.zeilen[0].begruendung, std::string("Gleiche Summe, auch nach Regel 11 gleich."));
    }

    // Unterschiedlich viele Wertungsrichter: alle Wertungen zusammen, Mehrheit aus der Gesamtzahl (5 + 7 + 5 = 17 → 9).
    // „1.“: A 5, B 7, keine Mehrheit. „2. und besser“: A 5+5 = 10 (Summe 15), B 7+5 = 12 (Summe 17) → B.
    void verschiedeneWertungsrichterzahl()
    {
        // Regel 10 hier: A 1 3 2, B 3 1 2, gleich in Zahl (1 × Platz 1) und Summe.
        const Ligazusammenstellung z = liga({turnier("X", "2027-01-10", {{"A", 10, {1, 1, 1, 1, 1}}, {"B", 30, {3, 3, 3, 3, 3}}}),
                                             turnier("Y", "2027-02-10", {{"A", 30, {3, 3, 3, 3, 3, 3, 3}}, {"B", 10, {1, 1, 1, 1, 1, 1, 1}}}),
                                             turnier("Z", "2027-03-10", {{"A", 20, {2, 2, 2, 2, 2}}, {"B", 20, {2, 2, 2, 2, 2}}})});
        const Ligatabelle e = werteLiga(z);
        QCOMPARE(folge(z, e), std::string("B=1. A=2."));
        QCOMPARE(e.gleichstaende[0].schritte.back(), std::string("Regel 11, Rang 1, Platz 2 und besser: A 10 (15), B 12 (17)"));
    }

    // Drei gleich nach Regel 10: Regel 11 vergibt nur den ersten Platz, danach wieder Regel 10 (Anhang 2, Regel 11d).
    void dreiGleiche()
    {
        // Je 6: A 1 2 3, B 2 3 1, C 3 1 2. Rang 1: je einmal Platz 1. Regel 11 (15 Wertungen): „1.“ A 6, B 5, C 5; „2.“ A 11, B 10, C 10 → A.
        // Rang 2, Regel 10 für B und C: je „2. und besser“ 2 × (Summe 3). Regel 11: beide 10 bei „2.“, Summe B 15, C 14 → C.
        const Ligazusammenstellung z = liga(
            {turnier("X", "2027-01-10", {{"A", 10, {1, 1, 1, 1, 1}}, {"B", 20, {2, 2, 2, 2, 2}}, {"C", 30, {3, 3, 3, 3, 3}}}),
             turnier("Y", "2027-02-10", {{"A", 20, {1, 2, 2, 2, 2}}, {"B", 30, {3, 3, 3, 3, 3}}, {"C", 10, {1, 1, 1, 1, 2}}}),
             turnier("Z", "2027-03-10", {{"A", 30, {2, 3, 3, 3, 3}}, {"B", 10, {1, 1, 1, 1, 1}}, {"C", 20, {1, 1, 2, 2, 2}}})});
        const Ligatabelle e = werteLiga(z);
        QCOMPARE(folge(z, e), std::string("A=1. C=2. B=3."));
        QCOMPARE(e.gleichstaende[0].schritte.size(), std::size_t(4));
        QCOMPARE(e.gleichstaende[0].schritte[2], std::string("Regel 10, Rang 2, Platz 2 und besser: B 2 (3), C 2 (3)"));
    }

    // I 22.3: schlechteste Platzziffer + 3, auch für nicht Gemeldete; der Hinweis zu I 25.6.
    void nichtAngetreten()
    {
        Ligazusammenstellung z = liga({turnier("X", "2027-01-10", {{"A", 10}, {"B", 20}, {"C", 30}}),
                                       turnier("Y", "2027-02-10", {{"A", 10}, {"B", 20}}),
                                       turnier("Z", "2027-03-10", {{"A", 15}, {"B", 15}, {"C", 45, {}, Ligastatus::NichtAngetreten}})});
        Ligatabelle e = werteLiga(z);
        QCOMPARE(e.zeilen[2].zellen[1].zehntel, 50); // 2 + 3
        QVERIFY(e.zeilen[2].zellen[1].nichtGemeldet);
        QCOMPARE(e.zeilen[2].summe, 125);
        QCOMPARE(ligazellenText(e.zeilen[2].zellen[2]), std::string("4,5 n"));
        QVERIFY(hinweis(e, "C ist in Y nicht"));
        QVERIFY(hinweis(e, "C ist zu 2 Ligaturnieren nicht angetreten: Abstieg nach TSO I 25.6 prüfen."));
        // Aus der Wertung genommen: die Platzziffern der übrigen bleiben.
        z.formationen[2].ausserWertung = true;
        e = werteLiga(z);
        QCOMPARE(folge(z, e), std::string("A=1. B=2."));
        QVERIFY(e.hinweise.empty());
    }

    void anzahlDerTurniere()
    {
        const Ligaturnier t = turnier("X", "2027-01-10", {{"A", 10}, {"B", 20}});
        QVERIFY(hinweis(werteLiga(liga({t})), "1 von mindestens 3"));
        std::vector<Ligaturnier> l;
        for (int i = 0; i < 7; ++i)
            l.push_back(turnier("X" + std::to_string(i), "2027-01-1" + std::to_string(i), {{"A", 10}, {"B", 20}}));
        QVERIFY(hinweis(werteLiga(liga(l)), "7 Ligaturniere, vorgesehen sind höchstens 6"));
        Ligazusammenstellung z = liga({t});
        QVERIFY(!fuegeLigaturnierHinzu(z, t).empty()); // schon da
        QCOMPARE(z.turniere.size(), std::size_t(1));
    }

    // Einlesen aus einer Veranstaltung: 10 Formationen, Kreuzvorgabe zwei Drittel = 7 (I 19.3),
    // 6 mit Mehrheit in die Endrunde, 4 in die Platzierungsrunde.
    void einlesen()
    {
        Veranstaltung v = veranstaltung(11);
        Turnier &t = v.turniere[0];
        t.meldungen[10].anwesenheit = Anwesenheit::FehltUnentschuldigt;
        const Regelwerk &rw = tso("2027");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, rw, &f), f.c_str());
        Runde &vr = t.runden[0];
        QCOMPARE(vr.startnummern.size(), std::size_t(10));
        QCOMPARE(vr.zuQualifizieren, 7);
        const int kreuze[] = {5, 5, 5, 5, 5, 5, 2, 2, 1, 0}; // Summe 35 = 5 × 7
        for (std::size_t s = 0; s < 10; ++s)
            for (std::size_t w = 0; w < 5; ++w)
                vr.wertungen[0][s][w] = static_cast<int>(w) < kreuze[s];
        QCOMPARE(ligaturnierHindernis(v, t), std::string("Das Ergebnis steht noch nicht fest."));
        QVERIFY2(legeNaechsteRundeAn(t, 0, 6, zielFuerSchnitt(t, 0, 6, rw), rw, &f), f.c_str());
        QCOMPARE(t.runden.size(), std::size_t(3));
        for (std::size_t r = 1; r < 3; ++r)
            for (std::size_t s = 0; s < t.runden[r].startnummern.size(); ++s)
                for (int &w : t.runden[r].wertungen[0][s])
                    w = static_cast<int>(s) + 1;
        QVERIFY(ligaturnierHindernis(v, t).empty());
        Ligaturnier l = leseLigaturnier(v, t, "bremen.json");
        QCOMPARE(l.ort, std::string("Bremen"));
        QCOMPARE(l.gestartet, 10);
        QCOMPARE(l.teilnehmer.size(), std::size_t(11));
        QCOMPARE(nr(l, 3).teamId, std::string("M3"));
        QCOMPARE(nr(l, 3).zehntel, 30);
        QCOMPARE(nr(l, 3).wertungen, (std::vector<int>{3, 3, 3, 3, 3}));
        QCOMPARE(nr(l, 3).wertung, Ligawertung::Finale);
        QCOMPARE(nr(l, 7).zehntel, 70); // Platz aus der Platzierungsrunde, Wertungen aus der Vorrunde
        QCOMPARE(nr(l, 7).wertungen, (std::vector<int>{7, 7, 10, 10, 10}));
        QVERIFY(nr(l, 7).platzierungsrunde);
        QCOMPARE(nr(l, 10).wertungen, (std::vector<int>{10, 10, 10, 10, 10}));
        QCOMPARE(nr(l, 11).status, Ligastatus::NichtAngetreten);
        QCOMPARE(nr(l, 11).zehntel, 130);
        QCOMPARE(nr(l, 11).wertungen, (std::vector<int>{13, 13, 13, 13, 13}));

        // Nur Kreuzsummen erfasst: dieselben Werte
        t.runden[0].eingabeart = Eingabeart::Kreuzsumme;
        t.runden[0].kreuzsummen.assign(std::begin(kreuze), std::end(kreuze));
        QCOMPARE(nr(leseLigaturnier(v, t, "b"), 7).wertungen, nr(l, 7).wertungen);
        t.runden[0].eingabeart = Eingabeart::Einzelkreuze;

        // Disqualifiziert in der Endrunde: letzter Platz des Turniers (I 22.5)
        Rundenausfall dq;
        dq.startnummer = 2;
        dq.art = Ausfallart::Disqualifikation;
        for (Runde &r : t.runden)
            if (r.startnummern.size() == 6) {
                r.ausfaelle = {dq};
                for (std::size_t s = 0; s < 6; ++s) // die übrigen fünf auf den Plätzen 1 bis 5
                    r.wertungen[0][s].assign(5, r.startnummern[s] == 2 ? 0 : r.startnummern[s] - (r.startnummern[s] > 2));
            }
        QVERIFY(ligaturnierHindernis(v, t).empty());
        l = leseLigaturnier(v, t, "bremen.json");
        QCOMPARE(nr(l, 2).status, Ligastatus::Disqualifiziert);
        QCOMPARE(nr(l, 2).zehntel, 100);
        QCOMPARE(nr(l, 2).wertungen, (std::vector<int>{10, 10, 10, 10, 10}));

        // Über die Datei: lesen verändert sie nicht
        QTemporaryDir o;
        const QString pfad = o.filePath(QStringLiteral("bremen.json"));
        QVERIFY(speichere(v, pfad));
        QFile d(pfad);
        QVERIFY(d.open(QIODevice::ReadOnly));
        const QByteArray vorher = d.readAll();
        Veranstaltung w;
        QVERIFY(lade(pfad, w));
        QVERIFY(ligaregelnImTurnier(w, w.turniere[0]));
        QCOMPARE(nr(leseLigaturnier(w, w.turniere[0], "x"), 7).wertungen, nr(l, 7).wertungen);
        d.seek(0);
        QCOMPARE(d.readAll(), vorher);
    }

    void gemeinsamGetanzt()
    {
        // I 12.1: Jugend (ungerade Nummern) und Kinder (gerade) tanzen zusammen, jede Gruppe zählt für sich.
        Veranstaltung v = veranstaltung(10);
        v.turniere[0].startklasse = "Landesliga";
        v.turniere[0].startgruppe = "Jugend";
        v.turniere.push_back(v.turniere[0]);
        v.turniere[1].id = 8;
        v.turniere[1].startgruppe = "Kinder";
        v.turniere[1].meldungen.clear();
        v.turniere[0].kombination.mitTurnierIds = {8};
        Turnier &t = v.turniere[0];
        for (Meldung &m : t.meldungen)
            m.ursprungTurnierId = m.startnummer % 2 ? 7 : 8;
        t.meldungen[9].anwesenheit = Anwesenheit::FehltUnentschuldigt; // Nr. 10, Kinder
        const Regelwerk &rw = tso("2027");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, rw, &f), f.c_str());
        const int kreuze[] = {5, 5, 5, 5, 5, 5, 3, 2, 0}; // Nr. 1 bis 9
        for (std::size_t s = 0; s < 9; ++s)
            for (std::size_t w = 0; w < 5; ++w)
                t.runden[0].wertungen[0][s][w] = static_cast<int>(w) < kreuze[s];
        QVERIFY2(legeNaechsteRundeAn(t, 0, 6, zielFuerSchnitt(t, 0, 6, rw), rw, &f), f.c_str());
        for (std::size_t r = 1; r < t.runden.size(); ++r)
            for (std::size_t s = 0; s < t.runden[r].startnummern.size(); ++s)
                for (int &w : t.runden[r].wertungen[0][s])
                    w = static_cast<int>(s) + 1;
        QVERIFY2(ligaturnierHindernis(v, t).empty(), ligaturnierHindernis(v, t).c_str());
        QVERIFY(ligaturnierHindernis(v, v.turniere[1]).empty());
        const Ligaturnier jugend = leseLigaturnier(v, t, "x"), kinder = leseLigaturnier(v, v.turniere[1], "x");
        QCOMPARE(jugend.gestartet, 5);
        QCOMPARE(kinder.gestartet, 4);
        QCOMPARE(kinder.teilnehmer.size(), std::size_t(5));
        QCOMPARE(nr(jugend, 5).zehntel, 30); // gemeinsam Platz 5, unter der Jugend Platz 3
        QCOMPARE(nr(jugend, 5).wertungen, (std::vector<int>{3, 3, 3, 3, 3}));
        QCOMPARE(nr(kinder, 2).zehntel, 10);
        QCOMPARE(nr(kinder, 6).wertungen, (std::vector<int>{3, 3, 3, 3, 3}));
        QCOMPARE(nr(kinder, 10).zehntel, 70); // 4 gestartet + 3 (I 22.3)
        QCOMPARE(nr(jugend, 7).wertungen, (std::vector<int>{4, 4, 4, 5, 5})); // drei Kreuze, je vier an die Jugend
    }

    void zuordnung()
    {
        Ligaturnier a = turnier("X", "2027-02-10", {{"Impuls", 10}, {"Ägäis", 20}, {"Neu", 30}});
        Ligaturnier b = turnier("Y", "2027-01-10", {{"Impuls Hamburg", 10}, {"ägäis ", 20}, {"Neu", 30}});
        a.teilnehmer[0].teamId = b.teilnehmer[0].teamId = "M1"; // gleiche ID, anderer Name
        a.teilnehmer[2].teamId = "M3";                          // gleicher Name, andere ID
        b.teilnehmer[2].teamId = "M4";
        Ligazusammenstellung z = liga({a, b});
        QCOMPARE(z.turniere[0].ort, std::string("Y")); // nach Datum
        QCOMPARE(z.formationen.size(), std::size_t(4));
        QCOMPARE(z.turniere[0].teilnehmer[0].formationId, z.turniere[1].teilnehmer[0].formationId);
        QCOMPARE(z.turniere[0].teilnehmer[1].formationId, z.turniere[1].teilnehmer[1].formationId);
        QVERIFY(hinweis(werteLiga(z), "Neu steht zweimal in der Tabelle"));
        const int neuX = z.turniere[1].teilnehmer[2].formationId;
        QVERIFY(!setzeLigazuordnung(z, 0, 2, z.turniere[0].teilnehmer[0].formationId).empty()); // dort schon belegt
        QVERIFY(setzeLigazuordnung(z, 0, 2, neuX).empty());
        QCOMPARE(z.formationen.size(), std::size_t(3)); // die leere Zeile ist weg
        // Neu einlesen behält die Wahl
        aktualisiereLigaturnier(z, 0, b);
        QCOMPARE(z.turniere[0].teilnehmer[2].formationId, neuX);
        QVERIFY(setzeLigazuordnung(z, 0, 2, 0).empty()); // zählt nicht mit
        QCOMPARE(z.formationen.size(), std::size_t(3));
        QVERIFY(setzeLigazuordnung(z, 0, 2, kNeueFormation).empty());
        QCOMPARE(z.formationen.size(), std::size_t(4));
        entferneLigaturnier(z, 0);
        QCOMPARE(z.formationen.size(), std::size_t(3));
    }

    void vonHand()
    {
        Ligazusammenstellung z = liga({turnier("X", "2027-01-10", {{"A", 10, {1, 1, 1}}, {"B", 20, {2, 2, 2}}, {"C", 30, {3, 3, 3}}}),
                                       turnier("Y", "2027-02-10", {{"A", 20, {2, 2, 2}}, {"B", 10, {1, 1, 1}}, {"C", 30, {3, 3, 3}}})});
        Ligaturnier h;
        h.ort = "Kiel";
        h.datum = "2027-01-20";
        QVERIFY(fuegeLigaturnierHinzu(z, h).empty());
        QVERIFY(z.turniere[1].vonHand());
        Ligatabelle e = werteLiga(z);
        QVERIFY(!e.vollstaendig);
        QVERIFY(e.zeilen[0].platz.ohnePlatz());
        QVERIFY(hinweis(e, "Die Platzziffer von A in Kiel fehlt"));
        for (const char *falsch : {"0", "3,3", "x", "1000", "-1", "3,", "2,55"})
            QVERIFY2(!setzeLigaplatzziffer(z, 1, z.formationen[0].id, falsch).empty(), falsch);
        QVERIFY(!setzeLigaplatzziffer(z, 0, z.formationen[0].id, "1").empty()); // eingelesenes Turnier
        QVERIFY(setzeLigaplatzziffer(z, 1, z.formationen[0].id, "1,5").empty());
        QVERIFY(setzeLigaplatzziffer(z, 1, z.formationen[1].id, " 1.5").empty());
        QVERIFY(setzeLigaplatzziffer(z, 1, z.formationen[2].id, "N").empty());
        e = werteLiga(z);
        // A 1 1,5 2; B 2 1,5 1: Summe, Zahl und Summe der ersten Plätze gleich → Regel 11, aber ohne Wertungen aus Kiel
        QCOMPARE(folge(z, e), std::string("A=1.–2.? B=1.–2.? C=3."));
        QCOMPARE(e.zeilen[2].zellen[1].zehntel, 45); // 1,5 + 3
        QVERIFY(hinweis(e, "A (Kiel), B (Kiel)"));
        QVERIFY(setzeLigaplatzziffer(z, 1, z.formationen[0].id, "").empty());
        QVERIFY(!werteLiga(z).vollstaendig);
        const int d = neueLigaformation(z, "D", "TSC");
        QCOMPARE(findeLigaformation(z, d)->name, std::string("D"));
        entferneLigaturnier(z, 1);
        QVERIFY(findeLigaformation(z, d));
    }

    void speichernUndLaden()
    {
        Ligazusammenstellung z = liga({turnier("X", "2027-01-10", {{"A", 15, {1, 2}}, {"B", 15, {2, 1}}, {"C", 60, {6, 6}, Ligastatus::NichtAngetreten}})});
        z.formationen[1].ausserWertung = true;
        z.turniere[0].teilnehmer[0].wertung = Ligawertung::Kreuze;
        z.turniere[0].teilnehmer[0].platzierungsrunde = true;
        setzeLigazuordnung(z, 0, 2, 0);
        neueLigaformation(z, "D", "TSC");
        QTemporaryDir o;
        const QString pfad = o.filePath(QStringLiteral("saison.liga"));
        QString f;
        QVERIFY2(speichereLiga(z, pfad, &f), qPrintable(f));
        Ligazusammenstellung y;
        QVERIFY2(ladeLiga(pfad, y, &f), qPrintable(f));
        QCOMPARE(ligaNachJson(y), ligaNachJson(z));
        QCOMPARE(y.turniere[0].teilnehmer[0].wertungen, (std::vector<int>{1, 2}));
        QCOMPARE(y.turniere[0].teilnehmer[2].formationId, 0);
        QCOMPARE(y.regeln.turniereBis, 6);
        // Abgelehnt, und das Ziel bleibt, wie es war
        for (auto [k, w] : std::initializer_list<std::pair<const char *, QJsonValue>>{{"art", "x"}, {"format", 99}, {"formationen", QJsonArray{}}}) {
            QJsonObject j = ligaNachJson(z);
            j[QLatin1String(k)] = w;
            QVERIFY(!ligaAusJson(j, y, &f));
            QCOMPARE(ligaNachJson(y), ligaNachJson(z));
        }
        QVERIFY(!ladeLiga(o.filePath(QStringLiteral("fehlt.liga")), y, &f));
        QVERIFY(!f.isEmpty());
    }

    void druck()
    {
        Ligazusammenstellung z = liga({turnier("X", "2027-01-10", {{"A", 10}, {"B", 20}}), turnier("Y", "2027-02-10", {{"A", 20}, {"B", 10}}),
                                       turnier("Z", "2027-03-10", {{"A", 15}, {"B", 15}})});
        QVERIFY(!ligatabelle({}).fehler.isEmpty());
        const Dokument d = ligatabelle(z);
        QVERIFY(d.fehler.isEmpty());
        QCOMPARE(d.abschnitte[0].zeilen[0].zellen,
                 (QStringList{QStringLiteral("1.–2. ?"), "A", "TSC", "1", "2", "1,5", "4,5"}));
        QTemporaryDir o;
        const QString pdf = qEnvironmentVariable("TZ_LIGA_PDF", o.filePath(QStringLiteral("liga.pdf")));
        QCOMPARE(speicherePdf(d, pdf), 1);
        const Dokument en = ligatabelle(z, DruckSprache::Englisch);
        QCOMPARE(en.liste, QStringLiteral("League table"));
        QCOMPARE(en.abschnitte[0].zeilen[0].zellen.last(), QStringLiteral("4.5"));
        QVERIFY2(en.abschnitte[2].hinweise.join(u'\n').contains(QStringLiteral("Rule 11")), qPrintable(en.abschnitte[2].hinweise.join(u'\n')));
    }
};

QTEST_MAIN(TstLigatabelle)
#include "tst_ligatabelle.moc"

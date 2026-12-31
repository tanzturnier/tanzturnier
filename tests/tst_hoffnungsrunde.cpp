// Hoffnungsrunde als allgemeiner Baustein (docs/regelwerk-format.md, Phase
// `hoffnungsrunde`, Auswahl aufsteiger@1): anlegen, zusammenführen, Plätze,
// Gleichstände, Ausfälle, Rücknahme, Korrektur, Speichern mitten in der Runde.
// Regeldatei: tests/daten/regelwerke/schema2/hoffnungsrunde.json. Erwartete
// Werte sind von Hand gerechnet.
#include "daten/speicher.h"
#include "druck/druck.h"
#include "html/htmlexport.h"
#include "server/leitungsdaten.h"
#include "server/monitorfolge.h"
#include "kern/ablauf.h"
#include "kern/ablaufplan.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/freigabe.h"
#include "kern/rundenablauf.h"
#include "kern/startnummern.h"
#include "kern/zeitplan.h"
#include "testregelwerk.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <map>
#include <numeric>

using namespace tz;

namespace {

const std::string kJetzt = "2027-03-06T12:00:00";

const Regelwerk &regeln()
{
    static const Regelwerk r = [] {
        QFile f(QStringLiteral(TZ_TESTDATEN "/regelwerke/schema2/hoffnungsrunde.json"));
        if (!f.open(QIODevice::ReadOnly))
            qFatal("hoffnungsrunde.json fehlt");
        Regelwerk x;
        QString fehler;
        if (!ladeRegelwerk(f.readAll(), x, &fehler))
            qFatal("%s", qPrintable(fehler));
        return x;
    }();
    return r;
}

Turnier turnier(int starter, int wr = 5)
{
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.taenze = {"LW", "QU"};
    for (int i = 1; i <= wr; ++i)
        t.wertungsrichterIds.push_back(i);
    for (int i = 1; i <= starter; ++i) {
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    std::string f;
    if (!legeErsteRundeAn(t, false, regeln(), &f))
        qFatal("%s", f.c_str());
    return t;
}

// Kreuzsummen je Startnummer (über alle Tänze); nicht genannt = 0.
void kreuze(Turnier &t, int ri, std::map<int, int> summen)
{
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    for (std::size_t s = 0; s < r.startnummern.size(); ++s) {
        int rest = summen[r.startnummern[s]];
        for (auto &tanz : r.wertungen)
            for (int &w : tanz[s])
                w = rest-- > 0 ? 1 : 0;
    }
    r.erfassteZettel = t.wertungsrichterIds;
    r.zettelstandBekannt = true;
}

// Plätze in der Reihenfolge `folge`, bei allen Wertungsrichtern gleich.
void plaetze(Turnier &t, int ri, const std::vector<int> &folge)
{
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    for (auto &tanz : r.wertungen)
        for (std::size_t s = 0; s < r.startnummern.size(); ++s)
            for (int &w : tanz[s])
                w = static_cast<int>(std::find(folge.begin(), folge.end(), r.startnummern[s]) - folge.begin()) + 1;
    r.erfassteZettel = t.wertungsrichterIds;
    r.zettelstandBekannt = true;
}

// 1–4: 10, 5–8: 6, 9–12: 3 Kreuze …: `je` Starter mit gleicher Summe.
std::map<int, int> stufen(const std::vector<std::pair<int, int>> &l)
{
    std::map<int, int> m;
    int nr = 1;
    for (const auto &[zahl, summe] : l)
        for (int i = 0; i < zahl; ++i)
            m[nr++] = summe;
    return m;
}

bool weiter(Turnier &t, int anzahl, std::string *f)
{
    const int ri = static_cast<int>(t.runden.size()) - 1;
    return legeNaechsteRundeAn(t, ri, anzahl, zielFuerSchnitt(t, ri, anzahl, regeln()), regeln(), f);
}

std::vector<int> bereich(int von, int bis)
{
    std::vector<int> n(static_cast<std::size_t>(bis - von + 1));
    std::iota(n.begin(), n.end(), von);
    return n;
}

Platzbereich platz(const Gesamtergebnis &g, int nr)
{
    for (const Ergebniszeile &z : g.zeilen)
        if (z.startnummer == nr)
            return z.platz;
    return {};
}
Platzbereich platz(const Turnier &t, int nr) { return platz(gesamtergebnisImTurnier(t, regeln()), nr); }

// 16 Starter, Vorrunde gewertet: 1–6 je 10, 7–10 je 6, 11–14 je 3, 15–16 je 1.
Turnier nachVorrunde()
{
    Turnier t = turnier(16);
    kreuze(t, 0, stufen({{6, 10}, {4, 6}, {4, 3}, {2, 1}}));
    return t;
}

// … und Hoffnungsrunde: 6 direkt, 10 tanzen, 6 Aufsteiger; gewertet.
Turnier nachHoffnungsrunde()
{
    Turnier t = nachVorrunde();
    std::string f;
    if (!legeHoffnungsrundeAn(t, 0, 6, 6, regeln(), &f))
        qFatal("%s", f.c_str());
    // Weiter: 9, 11, 12, 13, 14, 16. Raus: 7 und 8 je 3, 10 mit 2, 15 mit 0.
    kreuze(t, 1, {{9, 10}, {11, 9}, {12, 8}, {13, 7}, {14, 6}, {16, 5}, {7, 3}, {8, 3}, {10, 2}, {15, 0}});
    return t;
}

// Aller Text einer Liste, Zellen mit | getrennt.
QString druckText(const Veranstaltung &v, Liste l, int ri)
{
    Druckauftrag a;
    a.liste = l;
    a.turnierIndex = 0;
    a.rundenIndex = ri;
    const Dokument d = erzeuge(v, a);
    QString s = d.titel;
    for (const Abschnitt &x : d.abschnitte) {
        s += u'\n' + x.ueberschrift + u'\n' + x.kopfzeilen.join(u'\n') + u'\n';
        for (const Zeile &z : x.zeilen)
            s += z.zellen.join(u'|') + u'\n';
        s += x.hinweise.join(u'\n');
    }
    return s;
}

Veranstaltung mit(const Turnier &t)
{
    Veranstaltung v;
    v.kennung = "test";
    for (const Meldung &m : t.meldungen) {
        Starter s;
        s.id = m.starterId;
        v.starter.push_back(s);
    }
    v.turniere.push_back(t);
    return v;
}

} // namespace

class TstHoffnungsrunde : public QObject
{
    Q_OBJECT

private slots:
    // Vorrunde, Hoffnungsrunde, Zwischenrunde, Endrunde mit allen Plätzen.
    void ganzesTurnier()
    {
        Turnier t = nachHoffnungsrunde();
        std::string f;
        QCOMPARE(t.runden.size(), std::size_t(2));
        QCOMPARE(t.runden[1].startnummern, bereich(7, 16));
        QCOMPARE(t.runden[1].direktWeiter, bereich(1, 6));
        QCOMPARE(t.runden[1].zuQualifizieren, 6);
        QCOMPARE(rundenName(t, 1), std::string("Hoffnungsrunde"));
        QCOMPARE(aufsteigerschnitte(t, 1, *kreuzphase(t, 1, regeln())).optionen.empty(), false);
        QVERIFY2(weiter(t, 6, &f), f.c_str());
        QCOMPARE(t.runden[2].startnummern, (std::vector<int>{1, 2, 3, 4, 5, 6, 9, 11, 12, 13, 14, 16}));
        QCOMPARE(t.runden[2].art, Rundenart::Zwischenrunde);
        QCOMPARE(rundenName(t, 2), std::string("1. Zwischenrunde")); // die Hoffnungsrunde zählt nicht mit
        QCOMPARE(t.runden[1].schnitt, 6);
        kreuze(t, 2, {{1, 10}, {2, 9}, {3, 8}, {9, 8}, {4, 7}, {16, 6}, {5, 4}, {6, 3}, {11, 2}, {12, 2}, {13, 1}});
        QVERIFY2(weiter(t, 6, &f), f.c_str());
        QCOMPARE(t.runden[3].art, Rundenart::Endrunde);
        QCOMPARE(t.runden[3].startnummern, (std::vector<int>{1, 2, 3, 4, 9, 16}));
        plaetze(t, 3, {9, 1, 2, 3, 4, 16});
        const Gesamtergebnis g = gesamtergebnisImTurnier(t, regeln());
        QVERIFY2(g.hinweise.empty(), g.hinweise.empty() ? "" : g.hinweise.front().c_str());
        QCOMPARE(g.zeilen.size(), std::size_t(16));
        const std::map<int, Platzbereich> soll{{9, {1, 1}}, {1, {2, 2}}, {2, {3, 3}}, {3, {4, 4}}, {4, {5, 5}}, {16, {6, 6}},
                                              {5, {7, 7}}, {6, {8, 8}}, {11, {9, 10}}, {12, {9, 10}}, {13, {11, 11}}, {14, {12, 12}},
                                              // Hoffnungsrunde: nur deren Kreuze, nicht die der Vorrunde (7, 8 und 10 hatten dort je 6, 15 nur 1)
                                              {7, {13, 14}}, {8, {13, 14}}, {10, {15, 15}}, {15, {16, 16}}};
        for (const auto &[nr, p] : soll)
            QVERIFY2(platz(g, nr) == p, qPrintable(QStringLiteral("Nr. %1: %2–%3").arg(nr).arg(platz(g, nr).von).arg(platz(g, nr).bis)));
    }

    // Freiwillig: ohne sie geht es wie bisher von der Vorrunde weiter.
    void freiwillig()
    {
        Turnier t = nachVorrunde();
        const Hoffnungsrundenangebot a = hoffnungsrundenangebot(t, 0, regeln());
        QVERIFY(a.vorgesehen);
        QCOMPARE(a.starter, 16);
        QCOMPARE(a.direkt, (std::vector<int>{6, 10, 14})); // nur zwischen verschiedenen Summen
        std::string f;
        QVERIFY2(weiter(t, 10, &f), f.c_str());
        QCOMPARE(t.runden[1].startnummern, bereich(1, 10));
        QVERIFY(!istHoffnungsrunde(t, 1));
        QVERIFY(!hoffnungsrundenangebot(t, 1, regeln()).vorgesehen); // nur nach der Vorrunde
    }

    // DTV und WDSF bieten sie nicht an.
    void nichtBeiDtvUndWdsf()
    {
        for (const char *fassung : {"2026", "2027"}) {
            Turnier t = nachVorrunde();
            t.runden[0].phase.clear();
            t.runden[0].schnappschuss = {};
            std::string f;
            QVERIFY(!hoffnungsrundenangebot(t, 0, tso(fassung)).vorgesehen);
            QVERIFY(!legeHoffnungsrundeAn(t, 0, 6, 4, tso(fassung), &f));
            QVERIFY(!f.empty());
            QCOMPARE(t.runden.size(), std::size_t(1));
        }
    }

    void ungueltigeZahlen_data()
    {
        QTest::addColumn<int>("direkt");
        QTest::addColumn<int>("aufsteiger");
        QTest::newRow("Gleichstand geteilt") << 8 << 4;
        QTest::newRow("niemand direkt") << 0 << 4;
        QTest::newRow("alle direkt") << 16 << 1;
        QTest::newRow("keine Aufsteiger") << 6 << 0;
        QTest::newRow("alle steigen auf") << 6 << 10;
    }
    void ungueltigeZahlen()
    {
        QFETCH(int, direkt);
        QFETCH(int, aufsteiger);
        Turnier t = nachVorrunde();
        const QJsonObject vorher = nachJson(mit(t));
        std::string f;
        QVERIFY(!legeHoffnungsrundeAn(t, 0, direkt, aufsteiger, regeln(), &f));
        QVERIFY(!f.empty());
        QCOMPARE(nachJson(mit(t)), vorher); // abgelehnt: nichts geändert
    }

    // Gleichstand am Schnitt der Hoffnungsrunde: mehr oder weniger, nie geteilt.
    void gleichstandAmAufstieg()
    {
        Turnier t = nachVorrunde();
        std::string f;
        QVERIFY(legeHoffnungsrundeAn(t, 0, 6, 6, regeln(), &f));
        // 5 klar, dann drei mit 4 Kreuzen am Schnitt.
        kreuze(t, 1, {{7, 10}, {8, 9}, {9, 8}, {10, 7}, {11, 6}, {12, 4}, {13, 4}, {14, 4}, {15, 1}});
        const Schnittanalyse a = schnittanalyse(t, 1, regeln());
        std::vector<int> zahlen;
        for (const Schnittoption &o : a.optionen)
            zahlen.push_back(o.paare);
        QVERIFY(std::count(zahlen.begin(), zahlen.end(), 5));
        QVERIFY(std::count(zahlen.begin(), zahlen.end(), 8));
        QVERIFY(!std::count(zahlen.begin(), zahlen.end(), 6));
        QVERIFY(!weiter(t, 6, &f));
        QVERIFY2(weiter(t, 8, &f), f.c_str());
        QCOMPARE(t.runden[2].startnummern, bereich(1, 14));
        QVERIFY(mehrAlsVerlangt(t, 2));
    }

    // Prüfrunde 2026-12-31, TAF-2: Fünf haben die Majorität (TAF L.3.2 b), verlangt waren vier Aufsteiger. Dann steigen alle
    // fünf auf, solange die Rundenstärke reicht; weniger nur mit Begründung.
    void alleMitMajoritaetSteigenAuf()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *taf = findeRegelwerk(Verband::TAF, "2027");
        QVERIFY(taf);
        const Wettbewerbsart *art = taf->wettbewerbsart("Ballett Duo");
        QVERIFY(art);
        Turnier t = turnier(20);
        t.wettbewerbsart = art->name;
        t.turnierart = art->turnierarten.front().name;
        t.turnierform = art->turnierformen.front().kuerzel;
        t.startgruppe = art->startgruppen.empty() ? "" : art->startgruppen.back();
        t.startklasse = art->startklassen.empty() ? "" : art->startklassen.back();
        t.taenze = art->taenzeFuer(t.turnierart, t.startklasse, t.startgruppe);
        QCOMPARE(t.taenze.size(), std::size_t(1));
        t.runden.clear();
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, *taf, &f), f.c_str());
        kreuze(t, 0, stufen({{8, 5}, {5, 3}, {7, 1}}));
        QVERIFY2(legeHoffnungsrundeAn(t, 0, 8, 4, *taf, &f), f.c_str());
        kreuze(t, 1, {{9, 5}, {10, 4}, {11, 4}, {12, 4}, {13, 3}, {14, 1}, {15, 1}});
        const Schnittanalyse a = schnittanalyse(t, 1, *taf);
        QVERIFY(a.vorschlag >= 0);
        QCOMPARE(a.optionen[static_cast<std::size_t>(a.vorschlag)].paare, 5);
        QVERIFY(!a.basis.platzgleichheitAmTeiler);
        bool vier = false;
        for (const Schnittoption &o : a.optionen) {
            if (o.paare != 4)
                continue;
            vier = true;
            QVERIFY(o.zulaessigkeit == Zulaessigkeit::Turnierleitung);
            QVERIFY2(o.begruendung.find("5") != std::string::npos, o.begruendung.c_str());
        }
        QVERIFY(vier);
        QVERIFY(schnittBrauchtBegruendung(a, 4) && !schnittBrauchtBegruendung(a, 5));
    }

    // Ein einziger Aufsteiger; mit ihm sind sechs in der Endrunde.
    void einAufsteiger()
    {
        Turnier t = turnier(10);
        kreuze(t, 0, stufen({{5, 10}, {5, 2}}));
        std::string f;
        QVERIFY2(legeHoffnungsrundeAn(t, 0, 5, 1, regeln(), &f), f.c_str());
        kreuze(t, 1, {{8, 5}, {6, 1}});
        QVERIFY2(weiter(t, 1, &f), f.c_str());
        QCOMPARE(t.runden[2].art, Rundenart::Endrunde);
        QCOMPARE(t.runden[2].startnummern, (std::vector<int>{1, 2, 3, 4, 5, 8}));
        const auto pruefe = [&](const char *wann) {
            const Platzbereich a = platz(t, 6), b = platz(t, 10);
            QVERIFY2(a == (Platzbereich{7, 7}) && b == (Platzbereich{8, 10}),
                     qPrintable(QStringLiteral("%1: %2–%3, %4–%5").arg(QLatin1String(wann)).arg(a.von).arg(a.bis).arg(b.von).arg(b.bis)));
        };
        pruefe("vor der Endrunde");
        plaetze(t, 2, {8, 1, 2, 3, 4, 5});
        pruefe("nach der Endrunde");
    }

    // Direkt Qualifizierte sind während der Hoffnungsrunde weiter im Turnier.
    void waehrendDerHoffnungsrunde()
    {
        Turnier t = nachHoffnungsrunde();
        QCOMPARE(weitergekommene(t, 0), bereich(1, 6));
        QCOMPARE(nummernSpaetererRunden(t, 1), bereich(1, 6));
        std::vector<int> noch = nochImTurnier(t, 1);
        std::sort(noch.begin(), noch.end());
        QCOMPARE(noch, bereich(1, 16));
        QCOMPARE(feldDerGewaehlten(t, 0), bereich(1, 6));
        QCOMPARE(rundeDerGewaehlten(t, 0), -1);
        QCOMPARE(zielDerGewaehlten(t, 0), std::string("die nächste Runde"));
        QVERIFY(!platz(t, 1).ohnePlatz());
        for (int nr = 7; nr <= 16; ++nr)
            QVERIFY(platz(t, nr).von > platz(t, 1).von);
        std::string f;
        QVERIFY(weiter(t, 6, &f));
        QCOMPARE(rundeDerGewaehlten(t, 0), 2);
        QCOMPARE(feldDerGewaehlten(t, 0), bereich(1, 6));
        QCOMPARE(feldDerGewaehlten(t, 1), (std::vector<int>{9, 11, 12, 13, 14, 16}));
        QCOMPARE(zielDerGewaehlten(t, 1), std::string("die 1. Zwischenrunde"));
    }

    // Disqualifiziert während der Hoffnungsrunde: fehlt in der nächsten Runde.
    void disqualifikation()
    {
        Turnier t = nachVorrunde();
        std::string f;
        QVERIFY(legeHoffnungsrundeAn(t, 0, 6, 6, regeln(), &f));
        t.runden[1].ausfaelle.push_back({16, 0, Ausfallart::Disqualifikation, {}, "Test"});
        kreuze(t, 1, {{7, 10}, {8, 9}, {9, 8}, {10, 7}, {11, 6}, {12, 5}, {13, 2}, {14, 1}});
        QVERIFY2(weiter(t, 6, &f), f.c_str());
        QCOMPARE(t.runden[2].startnummern, bereich(1, 12));
        QVERIFY(platz(t, 16).ohnePlatz());
        QCOMPARE(platz(t, 13), (Platzbereich{13, 13}));
        QCOMPARE(platz(t, 15), (Platzbereich{15, 15}));

        // In der Vorrunde disqualifiziert: weder direkt weiter noch in der Hoffnungsrunde.
        t = nachVorrunde();
        t.runden[0].ausfaelle.push_back({1, 0, Ausfallart::Disqualifikation, {}, "Test"});
        QCOMPARE(hoffnungsrundenangebot(t, 0, regeln()).direkt, (std::vector<int>{5, 9, 13}));
        QVERIFY2(legeHoffnungsrundeAn(t, 0, 5, 4, regeln(), &f), f.c_str());
        QCOMPARE(t.runden[1].direktWeiter, bereich(2, 6));
        QCOMPARE(t.runden[1].startnummern, bereich(7, 16));
    }

    // Zurücknehmen: Vorrunde steht wieder vor der Wahl, ihre Wertungen bleiben.
    void ruecknahme()
    {
        Turnier t = nachVorrunde();
        const auto wertungen = t.runden[0].wertungen;
        std::string f;
        QVERIFY(!nimmHoffnungsrundeZurueck(t, 0, kJetzt));
        QVERIFY(legeHoffnungsrundeAn(t, 0, 6, 6, regeln(), &f));
        QVERIFY(!weiter(t, 20, &f));
        QVERIFY(!legeNaechsteRundeAn(t, 0, 10, Rundenart::Zwischenrunde, regeln(), &f)); // erst zurücknehmen
        QVERIFY(nimmHoffnungsrundeZurueck(t, 0, kJetzt));
        QCOMPARE(t.runden.size(), std::size_t(1));
        QCOMPARE(t.runden[0].schnitt, 0);
        QCOMPARE(t.runden[0].wertungen, wertungen);
        QVERIFY2(weiter(t, 10, &f), f.c_str());
        // Andere Zahlen ohne Umweg: ersetzt die angelegte.
        t = nachVorrunde();
        QVERIFY(legeHoffnungsrundeAn(t, 0, 6, 6, regeln(), &f));
        QVERIFY2(legeHoffnungsrundeAn(t, 0, 10, 2, regeln(), &f), f.c_str());
        QCOMPARE(t.runden.size(), std::size_t(2));
        QCOMPARE(t.runden[1].startnummern, bereich(11, 16));
        QCOMPARE(t.runden[1].zuQualifizieren, 2);
    }

    // Korrektur der Vorrunde: die angelegte Hoffnungsrunde wird als unpassend erkannt.
    void korrektur()
    {
        Turnier t = nachVorrunde();
        std::string f;
        QVERIFY(legeHoffnungsrundeAn(t, 0, 6, 6, regeln(), &f));
        t.runden[0].beendet = kJetzt;
        QVERIFY(!hoffnungsrundeWeichtAb(t, 0));
        auto k = stufen({{6, 10}, {4, 6}, {4, 3}, {2, 1}});
        std::swap(k[6], k[7]);
        kreuze(t, 0, k);
        QVERIFY(hoffnungsrundeWeichtAb(t, 0));
        QVERIFY(feldNachKorrekturOffen(t, 0, regeln()));
        t.runden[1].feldBehalten = {6, 8, 9, 10, 11, 12, 13, 14, 15, 16}; // mit Begründung behalten
        QVERIFY(!hoffnungsrundeWeichtAb(t, 0));
        // Neue Kreuzgleichheit am Schnitt.
        t.runden[1].feldBehalten.clear();
        kreuze(t, 0, stufen({{7, 10}, {3, 6}, {4, 3}, {2, 1}}));
        QVERIFY(hoffnungsrundeWeichtAb(t, 0));
    }

    // Andere Startnummer für einen direkt Qualifizierten: gilt auch in der Liste der Hoffnungsrunde.
    void umnummerieren()
    {
        Veranstaltung v = mit(nachHoffnungsrunde());
        std::string f;
        QVERIFY(setzeStartnummer(v, v.turniere[0], 1, 99));
        Turnier &t = v.turniere[0];
        QCOMPARE(t.runden[1].direktWeiter.front(), 99);
        QVERIFY(weiter(t, 6, &f));
        QVERIFY(std::count(t.runden[2].startnummern.begin(), t.runden[2].startnummern.end(), 99));
        QVERIFY(!std::count(t.runden[2].startnummern.begin(), t.runden[2].startnummern.end(), 1));
    }

    // Ablaufplan: Weg in die Hoffnungsrunde als Wahl der Turnierleitung.
    void ablaufplan()
    {
        const Ablaufplan p = ablaufplanDerArt(regeln(), "Einzel", {}, {});
        int kanten = 0;
        for (const Plankante &k : p.kanten)
            kanten += p.knoten[static_cast<std::size_t>(k.nach)].titel == "Hoffnungsrunde" && k.entscheidung;
        QCOMPARE(kanten, 1);
    }

    // Startfolge umgekehrt: nach der letzten Runde, die alle getanzt haben.
    void umgekehrteFolge()
    {
        Turnier t = nachHoffnungsrunde();
        std::string f;
        QVERIFY(weiter(t, 6, &f));
        t.runden[0].taenze = {"LW"};
        t.runden[0].auslosung.herkunft = Losherkunft::Ausgelost;
        t.runden[0].auslosung.gruppen.assign(1, {});
        t.runden[0].auslosung.gruppen[0].push_back(bereich(1, 16));
        QCOMPARE(startfolge(t, t.runden[0]), bereich(1, 16));
        QCOMPARE(umgekehrteStartfolge(t, 2), (std::vector<int>{16, 14, 13, 12, 11, 9, 6, 5, 4, 3, 2, 1}));
    }

    // Format 4 nur mit Hoffnungsrunde; Laden mitten in ihr, danach geht es weiter.
    void speichernUndLaden()
    {
        QCOMPARE(nachJson(mit(nachVorrunde()))["format"].toInt(), 3);
        const Turnier vorher = nachHoffnungsrunde();
        const QJsonObject o = nachJson(mit(vorher));
        QCOMPARE(o["format"].toInt(), 4);
        Veranstaltung v;
        QString fehler;
        QVERIFY2(ausJson(o, v, &fehler), qPrintable(fehler));
        QCOMPARE(nachJson(v), o);
        Turnier &t = v.turniere[0];
        QCOMPARE(t.runden[1].direktWeiter, bereich(1, 6));
        std::string f;
        QVERIFY2(weiter(t, 6, &f), f.c_str());
        QCOMPARE(t.runden[2].startnummern, (std::vector<int>{1, 2, 3, 4, 5, 6, 9, 11, 12, 13, 14, 16}));
    }

    void ladenStreng_data()
    {
        QTest::addColumn<QJsonValue>("wert");
        QTest::newRow("tanzt selbst mit") << QJsonValue(QJsonArray{1, 7});
        QTest::newRow("doppelt") << QJsonValue(QJsonArray{1, 1});
        QTest::newRow("keine Zahl") << QJsonValue(QJsonArray{"1"});
        QTest::newRow("null") << QJsonValue(QJsonArray{0});
        QTest::newRow("leer") << QJsonValue(QJsonArray{});
    }
    void ladenStreng()
    {
        QFETCH(QJsonValue, wert);
        QJsonObject o = nachJson(mit(nachHoffnungsrunde()));
        QJsonArray ts = o["turniere"].toArray();
        QJsonObject t = ts[0].toObject();
        QJsonArray rs = t["runden"].toArray();
        QJsonObject r = rs[1].toObject();
        r["direktWeiter"] = wert;
        rs[1] = r;
        t["runden"] = rs;
        ts[0] = t;
        o["turniere"] = ts;
        Veranstaltung v;
        QString f;
        QVERIFY(!ausJson(o, v, &f));
        QVERIFY2(f.contains(QLatin1String("direktWeiter")), qPrintable(f));
    }

    // Ausdrucke: alle Listen in beiden Lagen, die Aussagen in den richtigen.
    void ausdrucke()
    {
        Turnier t = nachHoffnungsrunde();
        std::string f;
        for (const bool zusammen : {false, true}) {
            if (zusammen)
                QVERIFY(weiter(t, 6, &f));
            const Veranstaltung v = mit(t);
            for (int l = 0; l <= static_cast<int>(Liste::Vorstellungsliste); ++l)
                for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri)
                    druckText(v, static_cast<Liste>(l), ri); // kein Absturz, auch wenn die nächste Runde fehlt
            const QString direkt = druckText(v, Liste::QualifiziertePaare, 0);
            QVERIFY2(direkt.contains(zusammen ? QStringLiteral("1. Zwischenrunde") : QStringLiteral("nächste Runde")), qPrintable(direkt));
            QVERIFY2(direkt.contains(QStringLiteral("6 von 16 Paaren")), qPrintable(direkt));
            QVERIFY2(direkt.contains(QStringLiteral("In der Hoffnungsrunde: Nr. 7, 8, 9")), qPrintable(direkt));
            const QString bericht = druckText(v, Liste::Turnierbericht, 0);
            QVERIFY2(bericht.contains(QStringLiteral("6 direkt weiter, 10 in der Hoffnungsrunde")), qPrintable(bericht));
            QCOMPARE(bericht.contains(QStringLiteral("dazu 6 direkt Qualifizierte")), true);
            QVERIFY(druckText(v, Liste::Qualifikationsuebersicht, 0).contains(QStringLiteral("|Hoffnungsrunde")));
        }
        const QString auf = druckText(mit(t), Liste::QualifiziertePaare, 1);
        QVERIFY2(auf.contains(QStringLiteral("6 von 10 Paaren")) && auf.contains(QStringLiteral("Direkt qualifiziert: Nr. 1, 2, 3, 4, 5, 6.")), qPrintable(auf));
        const QString raus = druckText(mit(t), Liste::AusgeschiedenePaare, 1);
        QVERIFY2(raus.contains(QStringLiteral("13.")) && raus.contains(QStringLiteral("16.")), qPrintable(raus));
    }

    void webseiten()
    {
        Turnier t = nachVorrunde();
        std::string f;
        QVERIFY(legeHoffnungsrundeAn(t, 0, 6, 6, regeln(), &f));
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 1;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        const auto seiten = [](const Veranstaltung &v, bool englisch) {
            QTemporaryDir o;
            HtmlExportOptionen e;
            e.sprache = englisch ? HtmlSprache::Englisch : HtmlSprache::Deutsch;
            QString alles;
            if (!exportiereHtml(v, o.path(), e).ok)
                return alles;
            for (const QFileInfo &i : QDir(o.path()).entryInfoList({QStringLiteral("*.html")}, QDir::Files)) {
                QFile d(i.filePath());
                if (d.open(QIODevice::ReadOnly))
                    alles += QString::fromUtf8(d.readAll());
            }
            return alles;
        };
        QString s = seiten(mit(t), false);
        QVERIFY(s.contains(QStringLiteral("6 Paare in die nächste Runde")));
        QVERIFY(s.contains(QStringLiteral(", 10 in die Hoffnungsrunde")));
        QVERIFY(s.contains(QStringLiteral("in der Hoffnungsrunde")));
        QVERIFY(seiten(mit(t), true).contains(QStringLiteral("6 couples to the next round")));
        // Leitung am Tablet und Saalmonitor.
        const Veranstaltung v = mit(t);
        const QByteArray j = QJsonDocument(leitungTeil(v, v.turniere[0], QStringLiteral("zwischenstand"), 0)).toJson(QJsonDocument::Compact);
        QVERIFY2(QString::fromUtf8(j).contains(QStringLiteral("6 direkt weiter, 10 in der Hoffnungsrunde")), j.constData());
    }

    void saalmonitor()
    {
        Turnier t = nachVorrunde();
        std::string f;
        t.datum = "2027-03-06";
        QVERIFY(legeHoffnungsrundeAn(t, 0, 6, 6, regeln(), &f));
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 1;
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        Monitorauswahl a;
        a.qualifizierte = a.ausgeschiedene = true;
        const Monitorfolge m = monitorfolge(mit(t), a, "2027-03-06");
        bool direkt = false, hoffnung = false;
        for (const Bildschirm &b : m.bildschirme) {
            QVERIFY(b.art != Bildschirmart::Ausgeschiedene); // niemand ist schon ausgeschieden
            direkt |= b.ueberschrift == "Direkt qualifiziert für die nächste Runde" && b.nummern == bereich(1, 6);
            hoffnung |= b.ueberschrift == "In der Hoffnungsrunde" && b.nummern == bereich(7, 16);
        }
        QVERIFY(direkt);
        QVERIFY(hoffnung);
    }

    // Der Zeitplan rechnet nach der Hoffnungsrunde mit beiden Gruppen.
    // 12 Starter: Der Plan kennt nach der Vorrunde nur die Endrunde; nach der Hoffnungsrunde tanzen sieben, also
    // kommt eine Zwischenrunde dazu, im Zeitplan wie im Druckdialog.
    void planMitZusaetzlicherZwischenrunde()
    {
        Turnier t = turnier(12);
        kreuze(t, 0, stufen({{4, 10}, {4, 6}, {4, 3}}));
        std::string f;
        QVERIFY2(legeHoffnungsrundeAn(t, 0, 4, 3, regeln(), &f), f.c_str());
        const auto kennungen = [](const Turnier &x) {
            QStringList l;
            for (const Planrunde &p : planrunden(mit(x), x))
                l << QStringLiteral("%1(%2)").arg(QString::fromStdString(p.kennung)).arg(p.paare);
            return l.join(u' ');
        };
        const auto liste = [](const Turnier &x) {
            QStringList l;
            for (const Rundeneintrag &e : rundenEintraege(x, regeln()))
                l << QStringLiteral("%1:%2%3").arg(e.index).arg(e.name, e.geplant ? QStringLiteral("*") : QString());
            return l.join(u' ');
        };
        QVERIFY2(kennungen(t).startsWith(QStringLiteral("vorrunde(12) hoffnungsrunde(8) zwischenrunde-1(7) endrunde(")), qPrintable(kennungen(t)));
        QCOMPARE(liste(t), QStringLiteral("0:Vorrunde 1:Hoffnungsrunde 2:1. Zwischenrunde* 3:Endrunde*"));
        kreuze(t, 1, {{5, 10}, {6, 9}, {7, 8}});
        QVERIFY2(weiter(t, 3, &f), f.c_str());
        QVERIFY2(kennungen(t).startsWith(QStringLiteral("vorrunde(12) hoffnungsrunde(8) zwischenrunde-1(7) endrunde(")), qPrintable(kennungen(t)));
        QCOMPARE(liste(t), QStringLiteral("0:Vorrunde 1:Hoffnungsrunde 2:1. Zwischenrunde 3:Endrunde*"));
        QCOMPARE(liste(nachHoffnungsrunde()), QStringLiteral("0:Vorrunde 1:Hoffnungsrunde 2:1. Zwischenrunde* 3:Endrunde*"));
    }

    // Nachtragen: Ein direkt Qualifiziertes gehört nicht in die Hoffnungsrunde.
    void nachtragenAbgelehnt()
    {
        Turnier t = nachHoffnungsrunde();
        QVERIFY(!paarFehltHindernis(t, 1, 3).empty());
        QVERIFY(!nimmFehlendesPaarAuf(t, 1, 3));
        QCOMPARE(t.runden[1].startnummern, bereich(7, 16));
    }

    // Die Phase darf in der Regeldatei beliebig heißen: Auch nach einer Änderung an der Runde geht es weiter.
    void andereKennung()
    {
        QFile f(QStringLiteral(TZ_TESTDATEN "/regelwerke/schema2/hoffnungsrunde.json"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QByteArray roh = f.readAll();
        roh.replace("\"hoffnungsrunde\": \"hoffnungsrunde\"", "\"hoffnungsrunde\": \"trostrunde\"");
        roh.replace("\"id\": \"hoffnungsrunde\"", "\"id\": \"trostrunde\"");
        roh.replace("\"phase\": \"hoffnungsrunde\"", "\"phase\": \"trostrunde\"");
        roh.replace("     \"hoffnungsrunde\",\n", "     \"trostrunde\",\n"); // Folge der Beispielrechnung
        Regelwerk r;
        QString fehler;
        QVERIFY2(ladeRegelwerk(roh, r, &fehler), qPrintable(fehler));
        Turnier t = nachVorrunde();
        std::string g;
        QVERIFY2(legeHoffnungsrundeAn(t, 0, 6, 6, r, &g), g.c_str());
        QCOMPARE(t.runden[1].phase, std::string("trostrunde"));
        kreuze(t, 1, {{7, 10}, {8, 9}, {9, 8}, {10, 7}, {11, 6}, {12, 5}});
        t.runden[1].zuQualifizieren = 5; // wie das Feld „Kreuzvorgabe“
        gibPhaseFrei(t.runden[1]);
        const Schnittanalyse a = schnittanalyse(t, 1, r);
        QVERIFY(a.vorschlag >= 0);
        QCOMPARE(a.optionen[static_cast<std::size_t>(a.vorschlag)].paare, 5);
        QVERIFY2(legeNaechsteRundeAn(t, 1, 5, zielFuerSchnitt(t, 1, 5, r), r, &g), g.c_str());
        QCOMPARE(t.runden[2].startnummern, bereich(1, 11));
    }

    // Ein direkt qualifiziertes Paar fällt aus, während die Hoffnungsrunde schon steht: Festlegung und
    // Hoffnungsrunde bleiben, es tanzt nur nicht weiter.
    void direktQualifiziertesFaelltAus()
    {
        for (const Ausfallart art : {Ausfallart::Disqualifikation, Ausfallart::Aufgabe}) {
            Turnier t = nachHoffnungsrunde();
            t.runden[0].ausfaelle.push_back({2, static_cast<int>(t.taenze.size()), art, false, "Test"});
            QVERIFY(!hoffnungsrundeWeichtAb(t, 0));
            QCOMPARE(direktQualifizierte(t, 1), (std::vector<int>{1, 3, 4, 5, 6}));
            std::string f;
            QVERIFY2(weiter(t, 6, &f), f.c_str());
            QCOMPARE(t.runden[2].startnummern.size(), std::size_t(11));
            QVERIFY(!std::count(t.runden[2].startnummern.begin(), t.runden[2].startnummern.end(), 2));
        }
    }

    void zeitplan()
    {
        Turnier t = nachVorrunde();
        std::string f;
        QVERIFY(legeHoffnungsrundeAn(t, 0, 6, 6, regeln(), &f));
        const Veranstaltung v = mit(t);
        const std::vector<Planrunde> p = planrunden(v, v.turniere[0]);
        const auto h = std::find_if(p.begin(), p.end(), [](const Planrunde &x) { return x.kennung == "hoffnungsrunde"; });
        QVERIFY(h != p.end());
        QCOMPARE(h->paare, 10);
        QVERIFY(h + 1 != p.end());
        QCOMPARE((h + 1)->paare, 12);
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen"); // Schriftmaße der Ausdrucke
    QGuiApplication app(argc, argv);
    TstHoffnungsrunde t;
    return QTest::qExec(&t, argc, argv);
}
#include "tst_hoffnungsrunde.moc"

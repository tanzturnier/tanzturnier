// Senioren Diamond Cup (TSO F I 4.12.3, 4.13.1.3; Ausschreibung Senioren-Turnierserie 2027): Vorrunde und
// 1. Zwischenrunde mit allen Paaren, danach die besten 14 nach der Summe beider Runden, 2. Zwischenrunde, Endrunde.
// Auslegungen: docs/wettbewerbsarten/diamond-cup.md. Erwartete Werte sind von Hand gerechnet.
#include "daten/speicher.h"
#include "druck/druck.h"
#include "feed/feed.h"
#include "html/htmlexport.h"
#include "kern/ablauf.h"
#include "kern/ablaufplan.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/rundenablauf.h"
#include "kern/stichrunde.h"
#include "kern/zeitplan.h"
#include "server/leitungsdaten.h"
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
#include <random>

using namespace tz;

namespace {

const Regelwerk &regeln() { return tso("2027"); }

Turnier leer(int paare, const char *form = "SQ", const char *gruppe = "Senioren Diamond")
{
    Turnier t;
    t.id = 1;
    t.titel = "Diamond";
    t.wettbewerbsart = "Einzel";
    t.turnierform = form;
    t.startgruppe = gruppe;
    t.startklasse = "A/S";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    for (int i = 1; i <= paare; ++i) {
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    return t;
}

Turnier turnier(int paare, const char *form = "SQ", const char *gruppe = "Senioren Diamond")
{
    Turnier t = leer(paare, form, gruppe);
    std::string f;
    if (!legeErsteRundeAn(t, false, regeln(), &f))
        qFatal("%s", f.c_str());
    return t;
}

// Kreuzsummen je Startnummer über alle Tänze; nicht genannt = 0.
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

// Nr. 1 … n mit `erste`, `erste`-1, … Kreuzen (nie unter 0).
std::map<int, int> treppe(int n, int erste)
{
    std::map<int, int> m;
    for (int i = 1; i <= n; ++i)
        m[i] = std::max(0, erste + 1 - i);
    return m;
}

void plaetze(Turnier &t, const std::vector<int> &folge)
{
    Runde &r = t.runden.back();
    for (auto &tanz : r.wertungen)
        for (std::size_t s = 0; s < r.startnummern.size(); ++s)
            for (int &w : tanz[s])
                w = static_cast<int>(std::find(folge.begin(), folge.end(), r.startnummern[s]) - folge.begin()) + 1;
    r.erfassteZettel = t.wertungsrichterIds;
    r.zettelstandBekannt = true;
}

bool weiter(Turnier &t, int anzahl, std::string *f = nullptr)
{
    const int ri = static_cast<int>(t.runden.size()) - 1;
    return legeNaechsteRundeAn(t, ri, anzahl, zielFuerSchnitt(t, ri, anzahl, regeln()), regeln(), f);
}

int vorschlag(const Turnier &t)
{
    const Schnittanalyse a = schnittanalyse(t, static_cast<int>(t.runden.size()) - 1, regeln());
    return a.vorschlag < 0 ? 0 : a.optionen[static_cast<std::size_t>(a.vorschlag)].paare;
}

std::vector<int> bereich(int von, int bis)
{
    std::vector<int> n(static_cast<std::size_t>(bis - von + 1));
    std::iota(n.begin(), n.end(), von);
    return n;
}

QString platz(const Turnier &t, int nr)
{
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, regeln()).zeilen)
        if (z.startnummer == nr)
            return z.platz.ohnePlatz() ? QStringLiteral("-") : QStringLiteral("%1-%2").arg(z.platz.von).arg(z.platz.bis);
    return QStringLiteral("fehlt");
}

// Vorrunde getanzt (Treppe von 24 abwärts), 1. Zwischenrunde angelegt.
Turnier nachVorrunde(int paare, const std::map<int, int> &vr)
{
    Turnier t = turnier(paare);
    kreuze(t, 0, vr);
    std::string f;
    if (!weiter(t, static_cast<int>(antretendePaare(t.runden[0]).size()), &f))
        qFatal("%s", f.c_str());
    return t;
}

// 16 Paare wie im Beispiel: Nr. 16 hat in der 1. Zwischenrunde mehr Kreuze als Nr. 9, in der Summe weniger.
// Summen: 1–8 je 40, 9: 20+0, 10: 15+4, 11: 14+4, 12: 13+4, 13: 12+4, 14: 10+5, 15: 9+5, 16: 0+10.
Turnier nachZweiRunden()
{
    std::map<int, int> a, b;
    for (int i = 1; i <= 8; ++i)
        a[i] = b[i] = 20;
    a.insert({{9, 20}, {10, 15}, {11, 14}, {12, 13}, {13, 12}, {14, 10}, {15, 9}, {16, 0}});
    b.insert({{9, 0}, {10, 4}, {11, 4}, {12, 4}, {13, 4}, {14, 5}, {15, 5}, {16, 10}});
    Turnier t = nachVorrunde(16, a);
    kreuze(t, 1, b);
    return t;
}

Veranstaltung mit(const Turnier &t)
{
    Veranstaltung v;
    v.kennung = "test";
    v.titel = "Erfundener Cup";
    v.datumVon = v.datumBis = "2027-03-06";
    for (int i = 0; i < 5; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = std::string(1, static_cast<char>('A' + i));
        w.name = "Richter " + w.kennung;
        v.wertungsrichter.push_back(w);
    }
    for (const Meldung &m : t.meldungen) {
        Starter s;
        s.id = m.starterId;
        s.partner.vorname = "Paul" + std::to_string(s.id);
        s.partnerin.vorname = "Paula" + std::to_string(s.id);
        v.starter.push_back(s);
    }
    v.turniere.push_back(t);
    return v;
}

QString druckText(const Veranstaltung &v, Liste l, int ri)
{
    Druckauftrag a;
    a.liste = l;
    a.turnierIndex = 0;
    a.rundenIndex = ri;
    const Dokument d = erzeuge(v, a);
    QString s = d.titel + d.fehler;
    for (const Abschnitt &x : d.abschnitte) {
        s += u'\n' + x.ueberschrift + u'\n' + x.kopfzeilen.join(u'\n') + u'\n';
        for (const Zeile &z : x.zeilen)
            s += z.zellen.join(u'|') + u'\n';
        s += x.hinweise.join(u'\n');
    }
    return s;
}

} // namespace

class TstDiamondCup : public QObject
{
    Q_OBJECT

private slots:
    void ablaufwahl_data()
    {
        QTest::addColumn<QString>("fassung");
        QTest::addColumn<QString>("form");
        QTest::addColumn<QString>("gruppe");
        QTest::addColumn<QString>("ablauf");
        QTest::newRow("Qualifikation") << "2027" << "SQ" << "Senioren Diamond" << "diamond-cup";
        QTest::newRow("Abschluss") << "2027" << "SA" << "Senioren Diamond" << "diamond-cup";
        QTest::newRow("aus der ESV als Einladungsturnier") << "2027" << "EL" << "Senioren Diamond" << "diamond-cup";
        QTest::newRow("Breitensport") << "2027" << "BSW" << "Senioren Diamond" << "einzel";
        QTest::newRow("Gold Cup") << "2027" << "SQ" << "Senioren Gold" << "einzel";
        QTest::newRow("Gold Cup Abschluss") << "2027" << "SA" << "Senioren Gold" << "einzel";
        QTest::newRow("Einladung Hauptgruppe") << "2027" << "EL" << "Hauptgruppe" << "einzel";
    }
    void ablaufwahl()
    {
        QFETCH(QString, fassung);
        QFETCH(QString, form);
        QFETCH(QString, gruppe);
        QFETCH(QString, ablauf);
        const Turnier t = leer(24, form.toLatin1(), gruppe.toUtf8());
        const Ablaufbezug b = ablaufDesTurniers(t, tso(fassung.toStdString()));
        QVERIFY2(b.ausfuehrbar(), b.sperrgruende.empty() ? "" : b.sperrgruende.front().c_str());
        QCOMPARE(QString::fromStdString(b.ablauf->name), ablauf);
    }

    // Ohne eigene Kreuzvorgabe wüsste niemand, wie viele Kreuze zu geben sind: Der Ablauf ist gesperrt, nicht geraten.
    void zielzahlBrauchtKreuzvorgabe()
    {
        Regelwerk r = regeln();
        for (Ablaufdefinition &a : r.ablaeufe.ablaeufe)
            if (a.name == "diamond-cup")
                a.phasen[1].kreuzvorgabe = {};
        const Ablaufbezug b = ablaufDesTurniers(leer(24), r);
        QVERIFY(!b.ausfuehrbar());
        QVERIFY(!b.sperrgruende.empty() && b.sperrgruende.front().find("kreuzvorgabe") != std::string::npos);
    }

    // Ausschreibung: Kreuzvorgabe 2/3 und 1/2 der Paare (kaufmännisch gerundet), dann 6; Zielzahl 14, dann 6.
    void kreuzvorgaben_data()
    {
        QTest::addColumn<int>("paare");
        QTest::addColumn<int>("vorrunde");
        QTest::addColumn<int>("zwischenrunde");
        QTest::newRow("24") << 24 << 16 << 12;
        QTest::newRow("21") << 21 << 14 << 11;
        QTest::newRow("15") << 15 << 10 << 8;
        QTest::newRow("7") << 7 << 5 << 4;
    }
    void kreuzvorgaben()
    {
        QFETCH(int, paare);
        QFETCH(int, vorrunde);
        QFETCH(int, zwischenrunde);
        const Turnier t = nachVorrunde(paare, treppe(paare, 24));
        QCOMPARE(t.runden[0].zuQualifizieren, vorrunde);
        QCOMPARE(zielDerRunde(t.runden[0]), paare);
        QCOMPARE(t.runden[1].zuQualifizieren, zwischenrunde);
        QCOMPARE(zielDerRunde(t.runden[1]), std::min(14, paare));
        QCOMPARE(t.runden[1].startnummern, bereich(1, paare));
        QCOMPARE(rundenName(t, 0), std::string("Vorrunde"));
        QCOMPARE(rundenName(t, 1), std::string("1. Zwischenrunde"));
    }

    // 24 → 14 → Endrunde mit 7 (Gleichstand auf Platz 6), alle Plätze.
    void vierundzwanzigPaare()
    {
        Turnier t = nachVorrunde(24, treppe(24, 24));
        // Nach der Vorrunde scheidet niemand aus, auch nicht auf Wunsch.
        std::map<int, int> zr = treppe(24, 24);
        zr[15] = 9, zr[16] = 9;                      // Summen 19 und 18
        zr[17] = 10;                                 // 8 + 10 = 18: teilt mit Nr. 16
        kreuze(t, 1, zr);
        QCOMPARE(vorschlag(t), 14);
        std::string f;
        QVERIFY2(weiter(t, 14, &f), f.c_str());
        QCOMPARE(t.runden[2].startnummern, bereich(1, 14));
        QCOMPARE(t.runden[2].zuQualifizieren, 6);
        QCOMPARE(rundenName(t, 2), std::string("2. Zwischenrunde"));
        QVERIFY(t.runden[2].kreuzeAusRunden.empty()); // jetzt zählt nur noch diese Runde
        kreuze(t, 2, {{14, 25}, {13, 24}, {12, 23}, {11, 22}, {10, 21}, {9, 15}, {8, 15}, {7, 3}, {6, 3}});
        QCOMPARE(vorschlag(t), 7);
        QVERIFY2(weiter(t, 7, &f), f.c_str());
        QCOMPARE(t.runden[3].art, Rundenart::Endrunde);
        QCOMPARE(t.runden[3].startnummern, bereich(8, 14));
        plaetze(t, {8, 9, 10, 11, 12, 13, 14});
        QCOMPARE(platz(t, 8), QStringLiteral("1-1"));
        QCOMPARE(platz(t, 14), QStringLiteral("7-7"));
        QCOMPARE(platz(t, 7), QStringLiteral("8-9")); // nach den Kreuzen der 2. Zwischenrunde
        QCOMPARE(platz(t, 1), QStringLiteral("10-14"));
        QCOMPARE(platz(t, 15), QStringLiteral("15-15"));
        QCOMPARE(platz(t, 16), QStringLiteral("16-17"));
        QCOMPARE(platz(t, 17), QStringLiteral("16-17"));
        QCOMPARE(platz(t, 24), QStringLiteral("24-24"));
    }

    void einundzwanzigPaare()
    {
        Turnier t = nachVorrunde(21, treppe(21, 24));
        kreuze(t, 1, treppe(21, 24));
        QVERIFY(weiter(t, 14));
        kreuze(t, 2, treppe(14, 25));
        QCOMPARE(vorschlag(t), 6);
        QVERIFY(weiter(t, 6));
        QCOMPARE(t.runden[3].startnummern, bereich(1, 6));
        plaetze(t, bereich(1, 6));
        for (int nr = 1; nr <= 21; ++nr)
            QCOMPARE(platz(t, nr), QStringLiteral("%1-%1").arg(nr));
    }

    void vorrundeScheidetNiemandAus()
    {
        Turnier t = turnier(24);
        kreuze(t, 0, treppe(24, 24));
        const Schnittanalyse a = schnittanalyse(t, 0, regeln());
        for (const Schnittoption &o : a.optionen)
            QCOMPARE(o.zulaessigkeit, o.paare == 24 ? Zulaessigkeit::Pflicht : Zulaessigkeit::Unzulaessig);
        std::string f;
        QVERIFY(!weiter(t, 14, &f));
        QVERIFY(!f.empty());
        QCOMPARE(t.runden.size(), std::size_t(1));
    }

    // Die Summe entscheidet anders als die 1. Zwischenrunde allein.
    void summeEntscheidet()
    {
        Turnier t = nachZweiRunden();
        QCOMPARE(t.runden[1].kreuzeAusRunden, std::vector<int>{0});
        QCOMPARE(kreuzsummenDerRunde(t.runden[1])[15], 10);
        QCOMPARE(wertungskreuze(t, t.runden[1])[8], 20);
        QCOMPARE(wertungskreuzeText(t, t.runden[1], 10), std::string("19 (15 + 4)"));
        QCOMPARE(wertungskreuzeText(t, t.runden[0], 10), std::string("15"));
        QCOMPARE(vorschlag(t), 14);
        QVERIFY(weiter(t, 14));
        QCOMPARE(t.runden[2].startnummern, bereich(1, 14)); // mit Nr. 9 (0 Kreuze zuletzt), ohne Nr. 16 (10)
        QCOMPARE(platz(t, 15), QStringLiteral("15-15"));
        QCOMPARE(platz(t, 16), QStringLiteral("16-16"));
    }

    // Gleichstand auf Platz 14: alle Gleichstehenden kommen weiter.
    void gleichstandAufPlatzVierzehn()
    {
        Turnier t = nachZweiRunden();
        kreuze(t, 1, {{1, 20}, {2, 20}, {3, 20}, {4, 20}, {5, 20}, {6, 20}, {7, 20}, {8, 20}, {10, 4}, {11, 4}, {12, 4}, {13, 4}, {14, 5}, {15, 6}, {16, 10}});
        const Schnittanalyse a = schnittanalyse(t, 1, regeln());
        QVERIFY(a.basis.platzgleichheitAmTeiler);
        QCOMPARE(vorschlag(t), 15); // 14 und 15 je 15 Kreuze
        QVERIFY(!weiter(t, 14));
        QVERIFY(weiter(t, 15));
        QCOMPARE(t.runden[2].startnummern, bereich(1, 15));
        QVERIFY(mehrAlsVerlangt(t, 2));
    }

    // 8 Gleiche bis über Platz 7 hinaus: Endrunde mit weniger, geht auch das nicht, entscheidet die Turnierleitung.
    void gleichstandVorDerEndrunde()
    {
        Turnier t = nachZweiRunden();
        QVERIFY(weiter(t, 14));
        kreuze(t, 2, {{1, 25}, {2, 24}, {3, 23}, {4, 22}, {5, 10}, {6, 10}, {7, 10}, {8, 10}});
        QCOMPARE(vorschlag(t), 4);
        kreuze(t, 2, {{1, 10}, {2, 10}, {3, 10}, {4, 10}, {5, 10}, {6, 10}, {7, 10}, {8, 10}});
        QCOMPARE(vorschlag(t), 0);
        std::string f;
        t.runden[2].schnittBegruendung = "Turnierleitung: noch eine Zwischenrunde";
        QVERIFY2(weiter(t, 8, &f), f.c_str());
        QCOMPARE(t.runden[3].art, Rundenart::Zwischenrunde);
        QCOMPARE(t.runden[3].startnummern, bereich(1, 8));
        QCOMPARE(rundenName(t, 3), std::string("3. Zwischenrunde"));
        kreuze(t, 3, treppe(8, 25));
        QCOMPARE(vorschlag(t), 6);
        QVERIFY(weiter(t, 6));
        QCOMPARE(t.runden[4].art, Rundenart::Endrunde);
    }

    // Der Schnitt vor der Endrunde wie beim übrigen Einzel (F I 6.5.4.4) nach zwei getanzten Zwischenrunden.
    void endrundenschnittWieEinzel()
    {
        std::mt19937 zufall(2027);
        Turnier t = nachZweiRunden();
        QVERIFY(weiter(t, 14));
        for (int lauf = 0; lauf < 300; ++lauf) {
            std::map<int, int> k;
            const int breite = 2 + lauf % 9;
            for (int nr = 1; nr <= 14; ++nr)
                k[nr] = static_cast<int>(zufall() % static_cast<unsigned>(breite));
            kreuze(t, 2, k);
            const Vorrundenergebnis e = vorrundenergebnis(t, 2);
            Schnittrahmen r;
            r.paareDerVorrunde = r.paareImTurnier = 16;
            r.getanzteZwischenrunden = 2;
            r.turnierart = "Standard";
            const Schnittanalyse soll = analysiereSchnitte(e, 6, r, regeln()), ist = schnittanalyse(t, 2, regeln());
            const int s = soll.vorschlag < 0 ? 0 : soll.optionen[static_cast<std::size_t>(soll.vorschlag)].paare;
            QVERIFY2(vorschlag(t) == s, qPrintable(QStringLiteral("Lauf %1: %2 statt %3").arg(lauf).arg(vorschlag(t)).arg(s)));
            QCOMPARE(ist.optionen.empty(), false);
        }
    }

    // Annahme: bis 14 Paare tanzen alle auch die 2. Zwischenrunde.
    void hoechstensVierzehn_data()
    {
        QTest::addColumn<int>("paare");
        for (int n : {7, 10, 14})
            QTest::addRow("%d", n) << n;
    }
    void hoechstensVierzehn()
    {
        QFETCH(int, paare);
        Turnier t = nachVorrunde(paare, treppe(paare, 24));
        kreuze(t, 1, treppe(paare, 24));
        QCOMPARE(vorschlag(t), paare);
        QVERIFY(weiter(t, paare));
        QCOMPARE(t.runden[2].art, Rundenart::Zwischenrunde);
        QCOMPARE(t.runden[2].startnummern, bereich(1, paare));
        kreuze(t, 2, treppe(paare, 24));
        QCOMPARE(vorschlag(t), 6);
        QVERIFY(weiter(t, 6));
        QCOMPARE(t.runden[3].art, Rundenart::Endrunde);
    }

    // Annahme: bis 6 Paare wählt die Turnierleitung, ob es Vorrunden gibt; danach folgt gleich die Endrunde.
    void hoechstensSechs_data()
    {
        QTest::addColumn<int>("paare");
        for (int n : {3, 5, 6})
            QTest::addRow("%d", n) << n;
    }
    void hoechstensSechs()
    {
        QFETCH(int, paare);
        Turnier t = leer(paare);
        const auto wahl = entscheidungErsteRunde(t, false, regeln());
        QCOMPARE(wahl.optionen.size(), std::size_t(2));
        QVERIFY(legeErsteRundeAn(t, false, regeln()));
        QCOMPARE(t.runden[0].art, Rundenart::Vorrunde);
        kreuze(t, 0, treppe(paare, 20));
        QVERIFY(weiter(t, paare));
        QCOMPARE(t.runden[1].art, Rundenart::Zwischenrunde);
        kreuze(t, 1, treppe(paare, 20));
        QVERIFY(weiter(t, paare));
        QCOMPARE(t.runden[2].art, Rundenart::Endrunde);
        QCOMPARE(t.runden[2].startnummern, bereich(1, paare));

        Turnier direkt = leer(paare);
        std::string f;
        QVERIFY2(legeErsteRundeAn(direkt, false, regeln(), &f, 0, "endrunde"), f.c_str());
        QCOMPARE(direkt.runden[0].art, Rundenart::Endrunde);
    }

    // Ausfall zwischen Vorrunde und 1. Zwischenrunde: tanzt nicht weiter, Platz nach den Kreuzen der Vorrunde.
    void ausfallVorDerZwischenrunde()
    {
        Turnier t = nachZweiRunden();
        t.runden[1].ausfaelle.push_back({9, 0, Ausfallart::NichtAngetreten, true, "", {}});
        QCOMPARE(wertungskreuze(t, t.runden[1])[8], 20);
        QCOMPARE(vorschlag(t), 14); // Nr. 15 rückt auf
        QVERIFY(weiter(t, 14));
        QCOMPARE(t.runden[2].startnummern, (std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15}));
        QCOMPARE(platz(t, 9), QStringLiteral("15-15")); // 20 vor Nr. 16 mit 10
        QCOMPARE(platz(t, 16), QStringLiteral("16-16"));
    }

    // Abbruch in der 1. Zwischenrunde: Die Kreuze bis dahin zählen wie beim Einzel.
    void abbruchInDerZwischenrunde()
    {
        Turnier t = nachZweiRunden();
        t.runden[1].ausfaelle.push_back({16, 1, Ausfallart::Verletzung, false, "", {}});
        QCOMPARE(kreuzsummenDerRunde(t.runden[1])[15], 5); // nur der erste Tanz
        QCOMPARE(wertungskreuze(t, t.runden[1])[15], 5);
        QCOMPARE(vorschlag(t), 14);
    }

    void disqualifikation_data()
    {
        QTest::addColumn<int>("runde");
        QTest::newRow("in der Vorrunde") << 0;
        QTest::newRow("in der 1. Zwischenrunde") << 1;
    }
    void disqualifikation()
    {
        QFETCH(int, runde);
        Turnier t = nachZweiRunden();
        if (runde == 0) { // vor dem Anlegen der 1. Zwischenrunde
            const Turnier fertig = t;
            t.runden.resize(1);
            t.runden[0].ausfaelle.push_back({9, 3, Ausfallart::Disqualifikation, false, "erfunden", {}});
            QCOMPARE(vorschlag(t), 15);
            QVERIFY(weiter(t, 15));
            QVERIFY(std::count(t.runden[1].startnummern.begin(), t.runden[1].startnummern.end(), 9) == 0);
            kreuze(t, 1, {{1, 20}, {2, 20}, {3, 20}, {4, 20}, {5, 20}, {6, 20}, {7, 20}, {8, 20}, {10, 4}, {11, 4}, {12, 4}, {13, 4}, {14, 5}, {15, 5}, {16, 10}});
        } else {
            t.runden[1].ausfaelle.push_back({9, 3, Ausfallart::Disqualifikation, false, "erfunden", {}});
        }
        QCOMPARE(vorschlag(t), 14);
        QVERIFY(weiter(t, 14));
        QCOMPARE(t.runden[2].startnummern, (std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15}));
        QCOMPARE(platz(t, 9), QStringLiteral("-")); // C 19.1
    }

    // Korrektur der Vorrunde, nachdem die 1. Zwischenrunde schon steht: Die Summe rechnet sofort mit.
    void korrekturDerVorrunde()
    {
        Turnier t = nachZweiRunden();
        std::map<int, int> vr{{1, 20}, {2, 20}, {3, 20}, {4, 20}, {5, 20}, {6, 20}, {7, 20}, {8, 20}, {9, 20}, {10, 15}, {11, 14}, {12, 13}, {13, 12}, {14, 10}, {15, 11}};
        Turnier frueh = t;
        kreuze(frueh, 0, vr);
        QVERIFY(weiter(frueh, 14));
        QVERIFY(std::count(frueh.runden[2].startnummern.begin(), frueh.runden[2].startnummern.end(), 15) == 1);
        QVERIFY(std::count(frueh.runden[2].startnummern.begin(), frueh.runden[2].startnummern.end(), 14) == 0);
        // Nach dem Anlegen der 2. Zwischenrunde: gemeldet, nicht still geändert.
        QVERIFY(weiter(t, 14));
        t.runden[1].beendet = "2027-03-06T12:00:00";
        t.runden[0].beendet = "2027-03-06T11:00:00";
        QVERIFY(!feldNachKorrekturOffen(t, 1, regeln()));
        kreuze(t, 0, vr);
        QVERIFY(feldNachKorrekturOffen(t, 1, regeln()));
        QVERIFY(!feldNachKorrekturOffen(t, 0, regeln()));
        QVERIFY(!folgefeldWarnung(t, 1, regeln()).empty());
        QCOMPARE(t.runden[2].startnummern, bereich(1, 14));
    }

    // Die Kreuzvorgabe ist nicht die Zielzahl: Eine geänderte Vorgabe verschiebt den Schnitt nicht.
    void kreuzvorgabeVerschiebtSchnittNicht()
    {
        Turnier t = nachZweiRunden();
        t.runden[1].zuQualifizieren = 10;
        QCOMPARE(vorschlag(t), 14);
        QCOMPARE(werteKreuzrunde(t, 1, regeln()).teiler, 14);
        QCOMPARE(werteKreuzrunde(t, 1, regeln()).naechste.starter.size(), std::size_t(14));
    }

    // Gold Cup: gewöhnliche Runden der TSO, kein neues Feld.
    void goldCupUnveraendert()
    {
        Turnier gold = turnier(24, "SQ", "Senioren Gold"), andere = turnier(24, "OT", "Senioren III");
        QCOMPARE(gold.runden[0].zuQualifizieren, andere.runden[0].zuQualifizieren);
        QCOMPARE(gold.runden[0].phase, andere.runden[0].phase);
        QCOMPARE(gold.runden[0].zielzahl, 0);
        kreuze(gold, 0, treppe(24, 24));
        QCOMPARE(vorschlag(gold), 12);
        QVERIFY(weiter(gold, 12));
        QVERIFY(gold.runden[1].kreuzeAusRunden.empty());
        const QByteArray j = QJsonDocument(turnierNachJson(gold)).toJson();
        QVERIFY(!j.contains("zielzahl") && !j.contains("kreuzeAusRunden"));
    }

    // Begonnen vor Revision 18 oder nachträglich umgestellt: weiter wie begonnen.
    void begonneneTurniereBleiben()
    {
        for (const bool ohnePhase : {false, true}) {
            Turnier alt = turnier(24, "SQ", "Senioren Gold");
            if (ohnePhase)
                alt.runden[0].phase.clear(); // noch älter: ohne Phase gespeichert
            alt.startgruppe = "Senioren Diamond";
            QCOMPARE(ablaufDesTurniers(alt, regeln()).ablauf->name, std::string("einzel"));
            kreuze(alt, 0, treppe(24, 24));
            QCOMPARE(vorschlag(alt), 12);
            QVERIFY(weiter(alt, 12));
            QCOMPARE(alt.runden[1].startnummern, bereich(1, 12));
        }
        Turnier neu = nachZweiRunden();
        neu.turnierform = "OT";
        neu.startgruppe = "Senioren Gold";
        QCOMPARE(ablaufDesTurniers(neu, regeln()).ablauf->name, std::string("diamond-cup"));
        QCOMPARE(vorschlag(neu), 14);
    }

    void speichern()
    {
        const Turnier t = nachZweiRunden();
        Veranstaltung v;
        QString fehler;
        QVERIFY2(ausJson(nachJson(mit(t)), v, &fehler), qPrintable(fehler));
        QCOMPARE(v.turniere[0].runden[0].zielzahl, kAlleWeiter);
        QCOMPARE(v.turniere[0].runden[1].zielzahl, 14);
        QCOMPARE(v.turniere[0].runden[1].kreuzeAusRunden, std::vector<int>{0});
        QCOMPARE(vorschlag(v.turniere[0]), 14);
        // Ein älterer Stand überginge die Felder und ließe andere Paare weiter: Er muss die Datei ablehnen.
        QCOMPARE(nachJson(mit(t))["format"].toInt(), kFormatZielzahl);
        QVERIFY(nachJson(mit(turnier(24, "SQ", "Senioren Gold")))["format"].toInt() < kFormatZielzahl);
    }

    void fehlerhafteDatei_data()
    {
        QTest::addColumn<QString>("feld");
        QTest::addColumn<QJsonValue>("wert");
        QTest::newRow("Zielzahl 0") << "zielzahl" << QJsonValue(0);
        QTest::newRow("Zielzahl -2") << "zielzahl" << QJsonValue(-2);
        QTest::newRow("Zielzahl als Text") << "zielzahl" << QJsonValue(QStringLiteral("14"));
        QTest::newRow("eigene Runde") << "kreuzeAusRunden" << QJsonValue(QJsonArray{1});
        QTest::newRow("doppelt") << "kreuzeAusRunden" << QJsonValue(QJsonArray{0, 0});
        QTest::newRow("negativ") << "kreuzeAusRunden" << QJsonValue(QJsonArray{-1});
        QTest::newRow("leer") << "kreuzeAusRunden" << QJsonValue(QJsonArray{});
    }
    void fehlerhafteDatei()
    {
        QFETCH(QString, feld);
        QFETCH(QJsonValue, wert);
        QJsonObject o = nachJson(mit(nachZweiRunden()));
        QJsonArray turniere = o["turniere"].toArray();
        QJsonObject t = turniere[0].toObject();
        QJsonArray runden = t["runden"].toArray();
        QJsonObject r = runden[1].toObject();
        r[feld] = wert;
        runden[1] = r;
        t["runden"] = runden;
        turniere[0] = t;
        o["turniere"] = turniere;
        Veranstaltung v;
        QString fehler;
        QVERIFY(!ausJson(o, v, &fehler));
        QVERIFY2(fehler.contains(feld), qPrintable(fehler));
    }

    // Planung: schon vor dem Turnier stehen vier Runden fest.
    void zeitplanVorschau()
    {
        Turnier t = leer(24);
        const auto plan = planrunden(mit(t), t);
        QStringList l;
        for (const Planrunde &p : plan)
            l << QStringLiteral("%1:%2").arg(QString::fromStdString(planrundenName(p.kennung))).arg(p.paare);
        QCOMPARE(l.join(u' '), QStringLiteral("Vorrunde:24 1. Zwischenrunde:24 2. Zwischenrunde:14 Endrunde:6"));
    }

    // Wie beim Einzel entscheidet über die Stichrunde um Platz 1 der Veranstalter; die Formation schreibt sie vor.
    void stichrundeUmPlatzEinsNachWahl()
    {
        Turnier t = nachZweiRunden();
        QVERIFY(weiter(t, 14));
        kreuze(t, 2, treppe(14, 24));
        QVERIFY(weiter(t, 6));
        QVERIFY(stichrundeNachWahl(t, regeln()));
        QVERIFY(stichrundeNachWahl(turnier(24, "SQ", "Senioren Gold"), regeln()));
        Runde &r = t.runden.back();
        plaetze(t, bereich(1, 6));
        // Nr. 1 und 2 spiegelbildlich: je zweieinhalb Tänze gewonnen ist nicht möglich, daher nur vier Tänze geteilt
        t.taenze.pop_back();
        for (Runde &x : t.runden)
            x.wertungen.pop_back();
        t.wertungsrichterIds.pop_back();
        for (auto &tanz : r.wertungen)
            for (auto &z : tanz)
                z.pop_back();
        r.erfassteZettel = t.wertungsrichterIds;
        for (std::size_t d = 0; d < r.wertungen.size(); ++d)
            if (d % 2)
                std::swap(r.wertungen[d][0], r.wertungen[d][1]);
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, regeln());
        QVERIFY2(a.moeglich, a.grund.c_str());
        QCOMPARE(a.startnummern, (std::vector<int>{1, 2}));
    }

    // Öffentliche Fassung: Das gesperrte Paar fehlt, die Summen der übrigen bleiben.
    void druck()
    {
        Turnier t = nachZweiRunden();
        QVERIFY(weiter(t, 14));
        const Veranstaltung v = mit(t);
        const QString q = druckText(v, Liste::Qualifikationsuebersicht, 1);
        QVERIFY2(q.contains(QStringLiteral("|19 (15 + 4)|weiter")), qPrintable(q));
        QVERIFY2(q.contains(QStringLiteral("|10 (0 + 10)|ausgeschieden 16")), qPrintable(q));
        QVERIFY(q.indexOf(QStringLiteral("Paul9")) < q.lastIndexOf(QStringLiteral("Paul16")));
        const QString a = druckText(v, Liste::AusgeschiedenePaare, 1);
        QVERIFY2(a.contains(QStringLiteral("14 (9 + 5)")), qPrintable(a));
        const QString w = druckText(v, Liste::Wertungen, 1);
        QVERIFY2(w.contains(QStringLiteral("10 (0 + 10)")), qPrintable(w));
        const QString m = druckText(v, Liste::VorlaeufigeWertungstabelle, -1);
        QVERIFY2(m.contains(QStringLiteral("Ergebnis der 1. Zwischenrunde|20|20|20|20|20|20|20|20|0|4|4|4|4|5|5")), qPrintable(m));
        QVERIFY2(m.contains(QStringLiteral("Kreuze aus 2 Runden|40|40|40|40|40|40|40|40|20|19|18|17|16|15|14")), qPrintable(m));
    }

    void webseitenTabletUndFeed()
    {
        Turnier t = nachZweiRunden();
        QVERIFY(weiter(t, 14));
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 2;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.runden[0].beendet = t.runden[1].beendet = "2027-03-06T12:00:00";
        const Veranstaltung v = mit(t);
        QTemporaryDir o;
        HtmlExportOptionen e;
        QVERIFY(exportiereHtml(v, o.path(), e).ok);
        QString alles;
        for (const QFileInfo &i : QDir(o.path()).entryInfoList({QStringLiteral("*.html")}, QDir::Files)) {
            QFile d(i.filePath());
            QVERIFY(d.open(QIODevice::ReadOnly));
            alles += QString::fromUtf8(d.readAll());
        }
        QVERIFY(alles.contains(QStringLiteral("19 (15 + 4)")));
        QVERIFY(alles.contains(QStringLiteral("(ab 15 Kreuzen)")));
        QVERIFY(alles.contains(QStringLiteral("aus 2 Runden zusammen")));

        const QString z = QString::fromUtf8(QJsonDocument(leitungTeil(v, v.turniere[0], QStringLiteral("zwischenstand"), 1)).toJson(QJsonDocument::Compact));
        QVERIFY2(z.contains(QStringLiteral("\"kreuze\":\"10 (0 + 10)\"")), qPrintable(z));

        FeedOptionen fo;
        bool gefunden = false;
        for (const FeedDokument &d : feedDokumente(v, fo)) {
            if (!d.kennung.endsWith(QStringLiteral(".r2")))
                continue;
            gefunden = true;
            const QJsonArray l = d.inhalt.value(QStringLiteral("results")).toArray();
            QCOMPARE(l.size(), 16);
            QCOMPARE(l.last().toObject().value(QStringLiteral("number")).toInt(), 16);
            QCOMPARE(l.last().toObject().value(QStringLiteral("total")).toInt(), 10);
            QCOMPARE(l.last().toObject().value(QStringLiteral("combinedTotal")).toInt(), 10);
            QCOMPARE(l.at(8).toObject().value(QStringLiteral("number")).toInt(), 9);
            QCOMPARE(l.at(8).toObject().value(QStringLiteral("combinedTotal")).toInt(), 20);
        }
        QVERIFY(gefunden);
    }

    void ablaufplan()
    {
        const Ablaufplan p = ablaufplanDerArt(regeln(), "Einzel", "diamond-cup", {});
        QVERIFY2(p.sperrgruende.empty(), p.sperrgruende.empty() ? "" : p.sperrgruende.front().c_str());
        QCOMPARE(p.startgruppen, std::vector<std::string>{"Senioren Diamond"});
        QString s;
        for (const std::string &x : plantexte(p, true))
            s += QString::fromStdString(x) + u'\n';
        QVERIFY2(s.contains(QStringLiteral("weiter: 14, bei Gleichstand mehr")), qPrintable(s));
        QVERIFY(s.contains(QStringLiteral("Kreuze aus 2 Runden zusammengezählt")));
        int diamond = 0;
        for (const Ablaufvariante &v : ablaufvarianten(regeln()))
            diamond += v.ablauf == "diamond-cup" && v.turnierformen == std::vector<std::string>{"SQ", "SA", "EL"};
        QCOMPARE(diamond, 1);
    }

    // Rückmeldung eines Anwenders 2027-01-01: In der Übersicht der Abläufe waren Gold Cup und Diamond Cup nicht zu finden.
    void cupsInDerUebersicht()
    {
        const auto l = ablaufuebersicht(regeln());
        QVERIFY(l.size() > 3);
        QCOMPARE(l[0].variante.ablauf, std::string("einzel")); // die übrigen Turniere bleiben der erste Eintrag
        QVERIFY(!l[0].variante.cup && l[0].variante.startgruppen.empty() && l[0].variante.turnierformen.empty());
        const Ablaufuebersicht &gold = l[1], &diamond = l[2];
        QVERIFY(gold.variante.cup && diamond.variante.cup);
        QCOMPARE(gold.variante.startgruppen, std::vector<std::string>{"Senioren Gold"});
        QCOMPARE(gold.variante.turnierformen, (std::vector<std::string>{"SQ", "SA"}));
        QCOMPARE(gold.variante.ablauf, std::string("einzel"));
        QCOMPARE(gold.runden.size(), l[0].runden.size());
        QVERIFY(!gold.gesperrt);
        QCOMPARE(diamond.variante.startgruppen, std::vector<std::string>{"Senioren Diamond"});
        QCOMPARE(diamond.variante.ablauf, std::string("diamond-cup"));
        QCOMPARE(std::count_if(l.begin(), l.end(), [](const Ablaufuebersicht &a) { return a.variante.cup; }), 2); // nicht „Unter 21“
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen"); // Schriftmaße der Ausdrucke
    QGuiApplication app(argc, argv);
    TstDiamondCup t;
    return QTest::qExec(&t, argc, argv);
}
#include "tst_diamondcup.moc"

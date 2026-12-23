// Tests für Aufstiegspunkte und -platzierungen (src/kern/aufstieg.*) mit der
// Tabelle aus regelwerk/dtv-aufstieg.json (DTV-TSO 2026 Anhang 5). Der Lader
// steht hier im Test, weil kern ohne Qt bleibt; ein Lader in src/daten fehlt
// noch. Fälle SELBST KONSTRUIERT; Regeln F I 7.1, Teil C 19.1.

#include "kern/aufstieg.h"

#include <QtTest>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <string>
#include <vector>

using namespace tz;
using P = Platzbereich;

namespace {

std::vector<std::string> strings(const QJsonArray &a)
{
    std::vector<std::string> v;
    for (const auto &x : a)
        v.push_back(x.toString().toStdString());
    return v;
}

Aufstiegstabelle ladeTabelle()
{
    const QString pfad = QFileInfo(QStringLiteral(__FILE__)).dir().filePath(
        QStringLiteral("../regelwerk/dtv-aufstieg.json"));
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    Aufstiegstabelle t;
    t.stand = o.value("stand").toString().toStdString();
    t.klassenfolge = strings(o.value("klassenfolge").toArray());
    t.klassenOhnePunkte = strings(o.value("klassenOhnePunkte").toArray());
    t.punkteHoechstens = o.value("punkteHoechstens").toInt();
    for (const auto &x : o.value("regeln").toArray()) {
        const QJsonObject r = x.toObject();
        t.regeln.push_back({r.value("startgruppe").toString().toStdString(),
                            r.value("turnierart").toString().toStdString(),
                            r.value("inKlasse").toString().toStdString(),
                            r.value("platzierungen").toInt(), r.value("bisPlatz").toInt(),
                            r.value("punkte").toInt()});
    }
    return t;
}

// n Paare auf den Plätzen 1..n (Startnummer = Platz).
std::vector<Aufstiegseingabe> reihe(int n)
{
    std::vector<Aufstiegseingabe> v;
    for (int i = 1; i <= n; ++i)
        v.push_back({i, {i, i}, false, std::nullopt, std::nullopt});
    return v;
}

Aufstiegseingabe ein(int nr, P platz)
{
    Aufstiegseingabe a;
    a.startnummer = nr;
    a.platz = platz;
    return a;
}

const Aufstiegsturnier hgrStdD{"Hauptgruppe", "Standard", "D", true};

} // namespace

class TstAufstieg : public QObject
{
    Q_OBJECT

    Aufstiegstabelle tab;

private slots:
    void initTestCase()
    {
        tab = ladeTabelle();
        QVERIFY(!tab.regeln.empty());
    }

    void tabelleAusAnhang5()
    {
        QCOMPARE(tab.stand, std::string("2026-12-19"));
        QCOMPARE(tab.punkteHoechstens, 20);
        QCOMPARE(tab.naechsteKlasse("D"), std::string("C"));
        QCOMPARE(tab.naechsteKlasse("S"), std::string());
        // Stichproben, je eine Zelle aus Anhang 5.
        const auto *r = tab.regel("Hauptgruppe", "Standard", "D");
        QVERIFY(r);
        QCOMPARE(r->inKlasse, std::string("C"));
        QCOMPARE(r->platzierungen, 7);
        QCOMPARE(r->bisPlatz, 6);
        QCOMPARE(r->punkte, 100);
        r = tab.regel("Hauptgruppe II", "Latein", "A");
        QVERIFY(r);
        QCOMPARE(r->platzierungen, 10);
        QCOMPARE(r->bisPlatz, 3);
        QCOMPARE(r->punkte, 200);
        r = tab.regel("Senioren I", "Latein", "C");
        QVERIFY(r);
        QCOMPARE(r->platzierungen, 5);
        QCOMPARE(r->bisPlatz, 5);
        QCOMPARE(r->punkte, 80);
        r = tab.regel("Senioren IV", "Standard", "A");
        QCOMPARE(r->platzierungen, 7);
        QCOMPARE(r->punkte, 150);
        r = tab.regel("Jugend", "Latein", "B");
        QCOMPARE(r->platzierungen, 7);
        QCOMPARE(r->bisPlatz, 3);
        QCOMPARE(r->punkte, 120);
        QVERIFY(tab.regel("Kinder", "Standard", "D"));            // Kinder I/II zusammen (F I 1.7)
        QVERIFY(!tab.regel("Kinder I", "Standard", "C"));         // Kinder nur D→C
        QVERIFY(!tab.regel("Senioren V", "Latein", "D"));         // keine Senioren V Latein
        QVERIFY(!tab.regel("Unter 21", "Standard", "A"));         // nicht in Anhang 5
        QVERIFY(!tab.regel("Hauptgruppe", "Standard", "E"));      // E-Klasse nicht in Anhang 5
        QVERIFY(!tab.regel("Hauptgruppe", "Standard", "S"));
    }

    void punkteUndPlatzierungen()
    {
        const auto z = berechneAufstieg(hgrStdD, reihe(8), tab);
        QCOMPARE(z.size(), std::size_t(8));
        QCOMPARE(z[0].punkte, 7);
        QVERIFY(z[0].platzierung);
        QCOMPARE(z[5].punkte, 2);
        QVERIFY(z[5].platzierung);  // Platz 6 ≤ 6
        QCOMPARE(z[6].punkte, 1);
        QVERIFY(!z[6].platzierung); // Platz 7
        QCOMPARE(z[7].punkte, 0);
        QCOMPARE(z[0].aufstieg, Dreiwert::Unbekannt); // ohne Startbuchstand
    }

    // Letzter von drei: 0 Punkte, Platzierung trotzdem (Mindestpunktzahl aufgehoben).
    void letzterVonDrei()
    {
        const auto z = berechneAufstieg(hgrStdD, reihe(3), tab);
        QCOMPARE(z[2].punkte, 0);
        QVERIFY(z[2].platzierung);
    }

    // 7.1.2 und 7.1.5: geteilter Platz zählt als besserer, platzgleiche Paare
    // sind nicht geschlagen.
    void geteiltePlaetze()
    {
        std::vector<Aufstiegseingabe> v{ein(1, {1, 1}), ein(2, {2, 3}), ein(3, {2, 3}), ein(4, {4, 4}),
                                        ein(5, {5, 7}), ein(6, {5, 7}), ein(7, {5, 7}), ein(8, {8, 8})};
        const auto z = berechneAufstieg(hgrStdD, v, tab);
        QCOMPARE(z[1].punkte, 5);
        QCOMPARE(z[2].punkte, 5);
        QCOMPARE(z[4].punkte, 1);
        QVERIFY(z[4].platzierung); // 5.–7.: besserer Platz 5 ≤ 6
        const Aufstiegsturnier hgrStdB{"Hauptgruppe", "Standard", "B", true}; // 7 x 1-3
        const auto b = berechneAufstieg(hgrStdB, {ein(1, {3, 4}), ein(2, {3, 4}), ein(3, {1, 1})}, tab);
        QVERIFY(b[0].platzierung);
    }

    void hoechstensZwanzig()
    {
        const auto z = berechneAufstieg(hgrStdD, reihe(25), tab);
        QCOMPARE(z[0].punkte, 20);
        QCOMPARE(z[4].punkte, 20);
        QCOMPARE(z[5].punkte, 19);
    }

    // C 19.1: kein Punkt für ein disqualifiziertes Paar, es selbst bekommt nichts.
    void disqualifiziertesPaar()
    {
        auto v = reihe(4);
        v[3] = {4, {}, true, 0, 0};
        const auto z = berechneAufstieg(hgrStdD, v, tab);
        QCOMPARE(z[0].punkte, 2);
        QCOMPARE(z[3].punkte, 0);
        QVERIFY(!z[3].platzierung);
        QCOMPARE(z[3].aufstieg, Dreiwert::Nein);
    }

    void sonderklasseUndZweiteOrdnung()
    {
        const auto s = berechneAufstieg({"Hauptgruppe", "Standard", "S", true}, reihe(5), tab);
        QCOMPARE(s[0].punkte, 0);
        QCOMPARE(s[0].aufstieg, Dreiwert::Nein);
        const auto e = berechneAufstieg({"Hauptgruppe", "Standard", "D", false}, reihe(5), tab);
        QCOMPARE(e[0].punkte, 0);
        QVERIFY(!e[0].platzierung);
        QVERIFY(e[0].hinweis.find("7.1.1") != std::string::npos);
    }

    void ohneTabelleNichtBerechenbar()
    {
        const auto z = berechneAufstieg({"Unter 21", "Standard", "A", true},
                                        {{1, {1, 1}, false, 500, 50}, ein(2, {2, 2})}, tab);
        QCOMPARE(z[0].punkte, 1);
        QVERIFY(!z[0].platzierung);
        QCOMPARE(z[0].aufstieg, Dreiwert::Unbekannt);
        QVERIFY(!z[0].hinweis.empty());
    }

    void aufstiegErreicht()
    {
        auto v = reihe(8);
        v[0].bisherigePunkte = 95;      // + 7 = 102 ≥ 100
        v[0].bisherigePlatzierungen = 6; // + 1 = 7 ≥ 7
        v[1].bisherigePunkte = 95;      // + 6 = 101
        v[1].bisherigePlatzierungen = 5; // + 1 = 6 < 7
        v[6].bisherigePunkte = 99;      // + 1 = 100
        v[6].bisherigePlatzierungen = 7; // Platz 7: keine neue, aber schon 7
        const auto z = berechneAufstieg(hgrStdD, v, tab);
        QCOMPARE(z[0].aufstieg, Dreiwert::Ja);
        QCOMPARE(z[1].aufstieg, Dreiwert::Nein);
        QCOMPARE(z[6].aufstieg, Dreiwert::Ja);
    }

    void eingabenAusGesamtergebnis()
    {
        Gesamtergebnis g;
        g.zeilen = {{5, {1, 1}, 1, -1, 1, Ergebnisstatus::Platziert},
                    {7, {}, 0, 3, 0, Ergebnisstatus::Disqualifiziert}};
        const auto e = aufstiegseingaben(g);
        QCOMPARE(e.size(), std::size_t(2));
        QCOMPARE(e[0].startnummer, 5);
        QVERIFY(e[1].disqualifiziert);
    }
};

QTEST_APPLESS_MAIN(TstAufstieg)
#include "tst_aufstieg.moc"

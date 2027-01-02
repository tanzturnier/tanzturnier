// Nimmt der Turnierrechner den Bogen eines Geräts an, und darf ein abgegebener zurück? Ohne Oberfläche.
#include "digiabgabe.h"
#include "sprache.h"

#include <QTest>

#include <functional>

using namespace tz;

namespace {

constexpr int kTurnier = 7, kA = 11, kB = 12;
const QString kZu = QStringLiteral("Die Runde ist nicht mehr zur Einzelwertung geöffnet.");
const QString kGeaendert = QStringLiteral("Die Runde wurde geändert. Bitte gleich noch einmal versuchen.");
const QString kVonHand = QStringLiteral("Für diesen Zettel liegen bereits manuelle Eingaben vor.");
const QString kWertung = QStringLiteral("Für diesen Zettel liegt bereits eine Wertung vor.");

// Zwei Tänze, drei Paare, zwei Wertungsrichter; die Runde wird gerade gewertet, noch kein Zettel da.
Veranstaltung veranstaltung()
{
    Veranstaltung v;
    Turnier anderes;
    anderes.id = 3;
    v.turniere.push_back(anderes);
    Turnier t;
    t.id = kTurnier;
    t.taenze = {"SB", "CC"};
    t.wertungsrichterIds = {kA, kB};
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.schritt = Ablaufschritt::Wertung;
    t.ablauf.runde = 0;
    Runde r;
    r.art = Rundenart::Vorrunde;
    r.startnummern = {101, 102, 103};
    r.wertungen.assign(2, std::vector<std::vector<int>>(3, std::vector<int>(2, 0)));
    t.runden.push_back(r);
    v.turniere.push_back(t);
    return v;
}
Turnier &turnier(Veranstaltung &v) { return v.turniere[1]; }
Runde &runde(Veranstaltung &v) { return v.turniere[1].runden[0]; }

DigiFreigabe freigabe(int tanz = -1)
{
    DigiFreigabe f;
    f.turnierId = kTurnier;
    f.rundenIndex = 0;
    f.startnummern = {101, 102, 103};
    f.taenze = {"SB", "CC"};
    f.wertungsrichterIds = {kA, kB};
    f.tanz = tanz;
    return f;
}

// Bogen von Wertungsrichter B: Kreuze für 101 und 103, im Cha-Cha-Cha ein Lift der 102.
DigiBogen bogen()
{
    DigiBogen b;
    b.turnierId = kTurnier;
    b.wertungsrichterId = kB;
    b.startnummern = {101, 102, 103};
    b.taenze = {"SB", "CC"};
    b.werte = {{1, 0, 1}, {1, 0, 0}};
    b.lifts = {{}, {102}};
    return b;
}
Veranstaltung mitBogen()
{
    Veranstaltung v = veranstaltung();
    Runde &r = runde(v);
    for (size_t d = 0; d < 2; ++d)
        for (size_t i = 0; i < 3; ++i)
            r.wertungen[d][i][1] = bogen().werte[d][i];
    r.erfassteZettel = {kB};
    r.lifts.push_back({102, "CC", kB});
    return v;
}

} // namespace

class TstDigiabgabe : public QObject {
    Q_OBJECT
private slots:
    void cleanup() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void freierZettelDarfKommen()
    {
        Veranstaltung v = veranstaltung();
        QCOMPARE(digiAbgabeHindernis(v, freigabe(), kA), QString());
        QCOMPARE(digiAbgabeHindernis(v, freigabe(0), kA), QString());
        QCOMPARE(gewerteteRunde(v, kTurnier, 0), &runde(v));
    }

    void rundeNichtOffen_data()
    {
        QTest::addColumn<std::function<void(Veranstaltung &)>>("aendern");
        auto fall = [](const char *name, std::function<void(Veranstaltung &)> f) { QTest::newRow(name) << std::move(f); };
        fall("Turnier gelöscht", [](Veranstaltung &v) { v.turniere.pop_back(); });
        fall("anderer Schritt", [](Veranstaltung &v) { turnier(v).ablauf.schritt = Ablaufschritt::Rundenermittlung; });
        fall("andere Runde", [](Veranstaltung &v) { turnier(v).ablauf.runde = 1; });
        fall("Runde gelöscht", [](Veranstaltung &v) { turnier(v).runden.clear(); });
        fall("Turnier abgeschlossen", [](Veranstaltung &v) { turnier(v).ablauf.zustand = Ablaufzustand::Abgeschlossen; });
        fall("Turnier ausgefallen", [](Veranstaltung &v) { turnier(v).ablauf.zustand = Ablaufzustand::Ausgefallen; });
        fall("nur Kreuzsummen", [](Veranstaltung &v) { runde(v).eingabeart = Eingabeart::Kreuzsumme; });
    }
    void rundeNichtOffen()
    {
        QFETCH(std::function<void(Veranstaltung &)>, aendern);
        Veranstaltung v = mitBogen();
        aendern(v);
        QCOMPARE(digiAbgabeHindernis(v, freigabe(), kA), kZu);
        QCOMPARE(digiAbgabeHindernis(v, freigabe(1), kA), kZu);
        QVERIFY(!bogenUnveraendertImModell(v, bogen()));
    }
    void rundeAusserhalb()
    {
        Veranstaltung v = veranstaltung();
        turnier(v).ablauf.runde = -1;
        QVERIFY(!gewerteteRunde(v, kTurnier, -1));
        turnier(v).ablauf.runde = 1;
        QVERIFY(!gewerteteRunde(v, kTurnier, 1));
    }

    void rundeGeaendert_data()
    {
        QTest::addColumn<std::function<void(Veranstaltung &)>>("aendern");
        auto fall = [](const char *name, std::function<void(Veranstaltung &)> f) { QTest::newRow(name) << std::move(f); };
        fall("Paar herausgenommen", [](Veranstaltung &v) { runde(v).startnummern = {101, 103}; });
        fall("Tanz weggefallen", [](Veranstaltung &v) { runde(v).taenze = {"SB"}; });
        fall("Wertungsrichter ersetzt", [](Veranstaltung &v) { runde(v).wertungsrichterIds = {kA, 13}; });
    }
    void rundeGeaendert()
    {
        QFETCH(std::function<void(Veranstaltung &)>, aendern);
        Veranstaltung v = veranstaltung();
        aendern(v);
        QCOMPARE(digiAbgabeHindernis(v, freigabe(), kA), kGeaendert);
        QCOMPARE(digiAbgabeHindernis(v, freigabe(0), kA), kGeaendert);
    }

    // Erfasst heißt: dieser Wertungsrichter; die Zettel der anderen stören nicht.
    void wertungLiegtVor_data()
    {
        QTest::addColumn<std::function<void(Veranstaltung &)>>("aendern");
        auto fall = [](const char *name, std::function<void(Veranstaltung &)> f) { QTest::newRow(name) << std::move(f); };
        fall("Zettel", [](Veranstaltung &v) { runde(v).erfassteZettel = {kB}; });
        fall("Tanzzettel", [](Veranstaltung &v) { runde(v).erfassteTanzzettel = {{kB, "CC"}}; });
        fall("Lift", [](Veranstaltung &v) { runde(v).lifts = {{102, "SB", kB}}; });
    }
    void wertungLiegtVor()
    {
        QFETCH(std::function<void(Veranstaltung &)>, aendern);
        Veranstaltung v = veranstaltung();
        aendern(v);
        QCOMPARE(digiAbgabeHindernis(v, freigabe(), kB), kWertung);
        QCOMPARE(digiAbgabeHindernis(v, freigabe(), kA), QString());
        QCOMPARE(digiAbgabeHindernis(v, freigabe(0), kB), QString()); // AJS prüft nur seine eigenen Werte
    }

    void vonHandBegonnen()
    {
        Veranstaltung v = veranstaltung();
        runde(v).wertungen[1][2][1] = 1;
        QCOMPARE(digiAbgabeHindernis(v, freigabe(), kB), kVonHand);
        QCOMPARE(digiAbgabeHindernis(v, freigabe(), kA), QString());
        runde(v).wertungen[1][2].resize(1); // kürzere Zeile aus einem alten Stand
        QCOMPARE(digiAbgabeHindernis(v, freigabe(), kB), QString());
    }

    void ajsJeTanz()
    {
        Veranstaltung v = veranstaltung();
        AjsEintrag e;
        e.tanz = 1;
        e.wertungsrichterId = kB;
        e.wert1 = e.wert2 = -1;
        runde(v).ajs.wertungen = {e};
        QCOMPARE(digiAbgabeHindernis(v, freigabe(1), kB), QString()); // Zeile ohne Wert zählt nicht
        runde(v).ajs.wertungen[0].wert2 = 0;
        QCOMPARE(digiAbgabeHindernis(v, freigabe(1), kB), kVonHand);
        runde(v).ajs.wertungen[0].wert2 = -1;
        runde(v).ajs.wertungen[0].wert1 = 0;
        QCOMPARE(digiAbgabeHindernis(v, freigabe(1), kB), kVonHand);
        QCOMPARE(digiAbgabeHindernis(v, freigabe(0), kB), QString());
        QCOMPARE(digiAbgabeHindernis(v, freigabe(1), kA), QString());
    }

    // Die Texte gehen ans Gerät und bleiben übersetzt (Kontext tz::Hauptfenster).
    void englisch()
    {
        Veranstaltung zu = veranstaltung(), geaendert = zu, wertung = zu, vonHand = zu;
        turnier(zu).runden.clear();
        runde(geaendert).startnummern = {101};
        runde(wertung).erfassteZettel = {kA};
        runde(vonHand).wertungen[0][0][0] = 1;
        richteSpracheEin(Oberflaechensprache::Englisch);
        QSet<QString> texte;
        for (const Veranstaltung *v : {&zu, &geaendert, &wertung, &vonHand})
            texte << digiAbgabeHindernis(*v, freigabe(), kA);
        QCOMPARE(texte.size(), 4);
        for (const QString &deutsch : {kZu, kGeaendert, kWertung, kVonHand, QString()})
            QVERIFY2(!texte.contains(deutsch), qPrintable(deutsch));
    }

    void unveraenderterBogenDarfZurueck() { QVERIFY(bogenUnveraendertImModell(mitBogen(), bogen())); }

    void geaenderterBogenBleibt_data()
    {
        QTest::addColumn<std::function<void(Veranstaltung &)>>("aendern");
        auto fall = [](const char *name, std::function<void(Veranstaltung &)> f) { QTest::newRow(name) << std::move(f); };
        fall("Kreuz geändert", [](Veranstaltung &v) { runde(v).wertungen[1][2][1] = 1; });
        fall("Zettel zurückgenommen", [](Veranstaltung &v) { runde(v).erfassteZettel.clear(); });
        fall("Lift weg", [](Veranstaltung &v) { runde(v).lifts.clear(); });
        fall("Lift dazu", [](Veranstaltung &v) { runde(v).lifts.push_back({101, "SB", kB}); });
        fall("Paar weg", [](Veranstaltung &v) { runde(v).startnummern = {101, 102}; });
        fall("Tanz getauscht", [](Veranstaltung &v) { runde(v).taenze = {"CC", "SB"}; });
        fall("Tanz ohne Wertungen", [](Veranstaltung &v) { runde(v).wertungen.pop_back(); });
        fall("Wertungen eines Tanzes dazu", [](Veranstaltung &v) { runde(v).wertungen.push_back(runde(v).wertungen[0]); });
        fall("Zeile fehlt", [](Veranstaltung &v) { runde(v).wertungen[0].pop_back(); });
        fall("Spalte fehlt", [](Veranstaltung &v) { runde(v).wertungen[0][0].resize(1); });
        fall("nicht mehr im Gericht", [](Veranstaltung &v) { runde(v).wertungsrichterIds = {kA}; });
    }
    void geaenderterBogenBleibt()
    {
        QFETCH(std::function<void(Veranstaltung &)>, aendern);
        Veranstaltung v = mitBogen();
        aendern(v);
        QVERIFY(!bogenUnveraendertImModell(v, bogen()));
    }
    // AJS: ein Bogen je Tanz; verglichen wird nur dieser Tanz.
    void ajsBogen()
    {
        Veranstaltung v = veranstaltung();
        runde(v).verfahren = Wertungsverfahren::Ajs;
        DigiBogen b = bogen();
        b.tanz = 1;
        b.werte = {{800, -1, 725}};
        for (const auto &[nr, wert] : {std::pair{101, 800}, {103, 725}}) {
            AjsEintrag e;
            e.tanz = 1;
            e.startnummer = nr;
            e.wertungsrichterId = kB;
            e.wert1 = wert;
            runde(v).ajs.wertungen.push_back(e);
        }
        QVERIFY(bogenUnveraendertImModell(v, b));
        Veranstaltung andererTanz = v;
        runde(andererTanz).taenze = {"CC", "SB"};
        QVERIFY(!bogenUnveraendertImModell(andererTanz, b));
        runde(v).ajs.wertungen[1].wert1 = 750;
        QVERIFY(!bogenUnveraendertImModell(v, b));
    }
    void fremderLiftStoertNicht()
    {
        Veranstaltung v = mitBogen();
        runde(v).lifts.push_back({101, "SB", kA});
        QVERIFY(bogenUnveraendertImModell(v, bogen()));
    }
};

QTEST_GUILESS_MAIN(TstDigiabgabe)
#include "tst_digiabgabe.moc"

// Platzhalter der Videovorlagen und ihre Namen im Editor, Layouts aus einzelnen Elementen (videovorlage.h).
#include "videovorlage.h"

#include <QtTest>

#include <algorithm>

using namespace tz;

namespace {

Videoszene liste()
{
    Videoszene s;
    s.bild = Videobild::Ergebnis;
    s.form = Videoform::Liste;
    s.titel = QStringLiteral("Ergebnis");
    s.untertitel = QStringLiteral("TSC Musterstadt · GER");
    s.danach = {QStringLiteral("11"), QStringLiteral("12")};
    s.spalten = {QStringLiteral("LW"), QStringLiteral("TG")};
    s.felder = {{QStringLiteral("turnier"), QStringLiteral("Hauptgruppe S")}, {QStringLiteral("startnummer"), QStringLiteral("42")}};
    Videozeile z;
    z.links = QStringLiteral("1.");
    z.mitte = QStringLiteral("Anna Muster / Ben Beispiel");
    z.rechts = QStringLiteral("ohne Platz");
    z.rang = 1;
    z.nummer = QStringLiteral("7");
    z.werte = {QStringLiteral("3"), QStringLiteral("5")};
    s.zeilen = {z, z};
    s.zeilen[1].rang = kOhnePlatz;
    s.zeilen[1].werte.clear();
    return s;
}

QString wert(const Videoszene &s, const char *name, int zeile = -1) { return fuellePlatzhalter(u'{' + QLatin1String(name) + u'}', s, zeile); }

bool gezeigt(const Videoszene &s, Zeigebedingung b, const char *feld, int zeile = -1, bool logo = false)
{
    Vorlagenelement e;
    e.bedingung = b;
    e.bedingungFeld = QLatin1String(feld);
    return elementGezeigt(e, s, zeile, logo);
}

} // namespace

class TestVideoplatzhalter : public QObject
{
    Q_OBJECT
private slots:
    void werteDerSzene()
    {
        const Videoszene s = liste();
        QCOMPARE(fuellePlatzhalter(QStringLiteral("Nr. {startnummer}: { titel } {unbekannt}{offen"), s), QStringLiteral("Nr. 42: Ergebnis {offen"));
        QCOMPARE(wert(s, "danach"), QStringLiteral("11   12"));
        QCOMPARE(wert(s, "spalten"), QStringLiteral("LW   TG"));
        QCOMPARE(wert(s, "spalte2"), QStringLiteral("TG"));
        for (const char *leer : {"spalte0", "spalte3", "spalteX", "links", "nr"})
            QCOMPARE(wert(s, leer), QString());
        QCOMPARE(wert(s, "turnier"), QStringLiteral("Hauptgruppe S"));
    }

    void werteDerZeile()
    {
        Videoszene s = liste();
        QCOMPARE(wert(s, "mitte", 0), QStringLiteral("Anna Muster / Ben Beispiel"));
        QCOMPARE(wert(s, "startnummer", 0), QStringLiteral("7")); // die Zeile geht der Szene vor
        QCOMPARE(wert(s, "turnier", 0), QStringLiteral("Hauptgruppe S"));
        QCOMPARE(wert(s, "nr", 1), QStringLiteral("2"));
        QCOMPARE(wert(s, "nr", 9), QStringLiteral("10"));
        QCOMPARE(wert(s, "mitte", 9), QString());
        QCOMPARE(wert(s, "werte", 0), QStringLiteral("3   5"));
        QCOMPARE(wert(s, "wert2", 0), QStringLiteral("5"));
        QCOMPARE(wert(s, "wert3", 0), QString());
        QCOMPARE(wert(s, "gesamt", 0), QString()); // ohne Summenspalte ist die letzte Zahl keine Summe
        s.summenspalte = true;
        QCOMPARE(wert(s, "gesamt", 0), QStringLiteral("5"));
        QCOMPARE(wert(s, "gesamt", 1), QString());
    }

    void platzangabe()
    {
        Videoszene s = liste();
        QCOMPARE(wert(s, "platzangabe", 0), QString());
        QCOMPARE(wert(s, "platzangabe", 1), QStringLiteral("ohne Platz"));
        s.zeilen[1].rechtsUnten = QStringLiteral("disqualifiziert");
        QCOMPARE(wert(s, "platzangabe", 1), QStringLiteral("disqualifiziert"));
        s.bild = Videobild::Ausgeschiedene;
        s.zeilen[0].rechtsUnten = QStringLiteral("Platz 31–48");
        QCOMPARE(wert(s, "platzangabe", 0), QStringLiteral("Platz 31–48"));
        s.zeilen[0].rang = 0;
        QCOMPARE(wert(s, "platz", 0), QString());
        QCOMPARE(wert(s, "platz", 1), QStringLiteral("1."));
    }

    void nummern()
    {
        Videoszene s;
        s.form = Videoform::Nummern;
        s.nummern = {QStringLiteral("11"), QStringLiteral("12"), QStringLiteral("13")};
        QCOMPARE(vorlagenzeilen(s), 3);
        QCOMPARE(vorlagenzeilen(liste()), 2);
        QCOMPARE(wert(s, "links", 1), QStringLiteral("12"));
        QCOMPARE(wert(s, "mitte", 1), QStringLiteral("12"));
        QCOMPARE(wert(s, "links", 3), QString());
        QCOMPARE(wert(s, "nr", 1), QStringLiteral("2"));
    }

    void bedingungen()
    {
        using Z = Zeigebedingung;
        Videoszene s = liste();
        QVERIFY(gezeigt(s, Z::Immer, "oberzeile"));
        QVERIFY(gezeigt(s, Z::WennGefuellt, "titel") && !gezeigt(s, Z::WennLeer, "titel"));
        QVERIFY(!gezeigt(s, Z::WennGefuellt, "titel,oberzeile")); // „gefüllt“ verlangt alle
        QVERIFY(gezeigt(s, Z::WennGefuellt, "titel, !oberzeile"));
        QVERIFY(!gezeigt(s, Z::WennLeer, "titel,oberzeile")); // „leer“ duldet keinen
        QVERIFY(gezeigt(s, Z::WennLeer, "legende,oberzeile"));
        QVERIFY(gezeigt(s, Z::WennGefuellt, "logo", -1, true) && !gezeigt(s, Z::WennGefuellt, "logo"));
        QVERIFY(gezeigt(s, Z::WennGefuellt, "gerade", 1) && !gezeigt(s, Z::WennGefuellt, "gerade", 0));
        QVERIFY(gezeigt(s, Z::WennGefuellt, "plaetze") && !gezeigt(s, Z::WennGefuellt, "flaggen"));
        Videoszene ohnePlatz = s;
        ohnePlatz.zeilen.removeFirst();
        QVERIFY(!gezeigt(ohnePlatz, Z::WennGefuellt, "plaetze")); // „ohne Platz“ allein ist keine Reihung
        s.zeilen[1].flagge = QStringLiteral("land/GER");
        QVERIFY(gezeigt(s, Z::WennGefuellt, "flaggen", 0)); // eine Flagge hält die Spalte für alle frei
        QVERIFY(gezeigt(s, Z::WennGefuellt, "flagge", 1) && !gezeigt(s, Z::WennGefuellt, "flagge", 0));
        s.zeilen[0].hervor = true;
        QVERIFY(gezeigt(s, Z::WennGefuellt, "hervor", 0) && !gezeigt(s, Z::WennGefuellt, "hervor", 1));
    }

    void untertitelOhneLand()
    {
        Videoszene s = liste();
        QCOMPARE(wert(s, "untertitelOhneLand"), s.untertitel); // ohne Flagge bleibt alles stehen
        s.flagge = QStringLiteral("land/GER");
        QCOMPARE(wert(s, "untertitelOhneLand"), QStringLiteral("TSC Musterstadt"));
    }

    void klarnamen()
    {
        QCOMPARE(platzhalterKlarname("titel", Videobild::Paar), QStringLiteral("Name"));
        QCOMPARE(platzhalterKlarname("titel", Videobild::Ergebnis), QStringLiteral("Überschrift"));
        QCOMPARE(platzhalterKlarname("untertitel", Videobild::Offizieller), QStringLiteral("Aufgabe"));
        QCOMPARE(platzhalterKlarname("kennung", Videobild::Siegerehrung), QStringLiteral("Platz"));
        QCOMPARE(platzhalterKlarname("kennung", Videobild::AlsNaechstes), QStringLiteral("Beginn"));
        QCOMPARE(platzhalterKlarname("danach", Videobild::Einteilung), QStringLiteral("Nummern der nächsten Gruppe"));
        QCOMPARE(platzhalterKlarname("wert3", Videobild::Ergebnis), QStringLiteral("Zahl 3"));
        QCOMPARE(platzhalterKlarname("spalte12", Videobild::Ergebnis), QStringLiteral("Spaltenkopf 12"));
        QCOMPARE(platzhalterKlarname("eigenes", Videobild::Ergebnis), QStringLiteral("eigenes"));
    }

    // Was der Editor zeigt, muss beim Lesen wieder denselben Platzhalter ergeben.
    void klarnamenHinUndZurueck()
    {
        for (const Videobild b : {Videobild::Paar, Videobild::Offizieller, Videobild::Siegerehrung, Videobild::KissAndCry, Videobild::Ergebnis, Videobild::AlsNaechstes}) {
            QSet<QString> namen;
            for (const Platzhalter &p : vorlagenPlatzhalter(true)) {
                const QString klar = platzhalterKlarname(p.name, b);
                QVERIFY2(!klar.isEmpty() && !namen.contains(klar), qPrintable(p.name + u' ' + klar)); // jeder Name nur einmal
                namen << klar;
                const QString text = QStringLiteral("Nr. {%1}, {%1}").arg(p.name);
                QCOMPARE(ohneKlarnamen(mitKlarnamen(text, b), b), text);
            }
        }
        QCOMPARE(ohneKlarnamen(QStringLiteral("{ zahl 2 } {Quatsch}"), Videobild::Ergebnis), QStringLiteral("{wert2} {Quatsch}"));
    }

    void layoutAusElementen()
    {
        const QHash<Videobild, int> anzahl = {{Videobild::Tanz, 11}, {Videobild::Offizieller, 11}, {Videobild::Paar, 16}, {Videobild::Siegerehrung, 15},
                                              {Videobild::Pause, 5}, {Videobild::Uhr, 3}, {Videobild::Ergebnis, 23}, {Videobild::Podest, 10},
                                              {Videobild::KissAndCry, 11}, {kStartnummern, 10}, {kRandTafel, 4}, {kRandUhr, 3}};
        for (auto it = anzahl.begin(); it != anzahl.end(); ++it) {
            const Vorlagenlayout l = elementlayout(it.key());
            QVERIFY2(l.elemente.size() == it.value(), qPrintable(QStringLiteral("%1: %2").arg(static_cast<int>(it.key())).arg(l.elemente.size())));
            QVERIFY(!l.hatBaustein());
            // Schrift erscheint erst, wenn die Flächen ihrer Klasse stehen.
            for (const bool jeZeile : {false, true}) {
                double ende = 0;
                for (const Vorlagenelement &e : l.elemente)
                    if (e.art == Elementart::Flaeche && e.jeZeile == jeZeile && !e.nachZeilen)
                        ende = std::max(ende, e.verzoegerung + e.dauer);
                for (const Vorlagenelement &e : l.elemente)
                    QVERIFY(e.art != Elementart::Text || e.jeZeile != jeZeile || e.nachZeilen || e.verzoegerung >= ende);
            }
        }
        QVERIFY(elementlayout(Videobild::Podest).zeilenVonHinten); // der Sieger zuletzt
        QVERIFY(!elementlayout(Videobild::Ergebnis).zeilenVonHinten);
        QCOMPARE(elementlayout(kRandTafel).elemente.first().mindestbreite, 260.0);
    }
};

QTEST_GUILESS_MAIN(TestVideoplatzhalter)
#include "tst_videoplatzhalter.moc"

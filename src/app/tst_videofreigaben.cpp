// Freigabe der Ergebnisse für die Videoausgabe (videofreigaben.h): was ohne Rückfrage hinausgeht
// und wann eine Korrektur die Freigabe wieder aufhebt.
#include "videofreigaben.h"

#include "daten/regelwerkdatei.h"
#include "demodaten.h"
#include "videolagen.h"

#include <QtTest>

#include <algorithm>

using namespace tz;
using Stufe = VideoFreigaben::Stufe;
using Umfang = VideoFreigaben::Umfang;

namespace {

void stelle(Veranstaltung &v, const QStringList &lagen)
{
    for (const QString &name : lagen) {
        QString grund;
        QVERIFY2(stelleVideolage(v, name, QDateTime(QDate(2027, 3, 13), QTime(12, 0)), &grund), qPrintable(name + u' ' + grund));
    }
}

Videowahl wahl(int runde, int tanz = 0)
{
    Videowahl w;
    w.turnier = 0;
    w.runde = runde;
    w.tanz = tanz;
    return w;
}

QString titel(const Turnier &t) { return QString::fromStdString(t.startklasse); }

} // namespace

class TestVideofreigaben : public QObject
{
    Q_OBJECT
private:
    static bool frei(const VideoFreigaben &f, Videobild b, const Videowahl &w, const Veranstaltung &v)
    {
        Videowahl x = w;
        x.bild = b;
        return f.freigegeben(b, w, baueVideoszene(v, x));
    }

private slots:
    void initTestCase() { QVERIFY(meldeMitgelieferteRegelwerkeAn(nullptr, QStringLiteral(TZ_REGELWERK_ORDNER)) > 0); }

    void stufen()
    {
        const Veranstaltung v = druckDemo();
        VideoFreigaben f(v);
        const Videowahl w = wahl(1);
        const auto verraten = {Videobild::Ergebnis, Videobild::Wertung, Videobild::Podest, Videobild::Siegerehrung};
        for (const Videobild b : verraten)
            QVERIFY(!frei(f, b, w, v));
        for (const Videobild b : {Videobild::Paar, Videobild::Tanz, Videobild::Qualifizierte, Videobild::Infotext})
            QVERIFY(frei(f, b, w, v));
        f.setze(0, Stufe::Siegerehrung);
        QCOMPARE(f.stufe(0), Stufe::Siegerehrung);
        for (const Videobild b : verraten)
            QCOMPARE(frei(f, b, w, v), b == Videobild::Siegerehrung);
        f.siegerGezeigt(0);
        QCOMPARE(f.stufe(0), Stufe::Alles);
        for (const Videobild b : verraten)
            QVERIFY(frei(f, b, w, v));
        f.setze(0, Stufe::Gesperrt);
        f.siegerGezeigt(0); // ohne Freigabe ändert der Sieger nichts
        QCOMPARE(f.stufe(0), Stufe::Gesperrt);
    }

    void ohneErgebnisKeineFreigabe()
    {
        Veranstaltung v = druckDemo();
        stelle(v, {QStringLiteral("letzter Tanz offen")});
        VideoFreigaben f(v);
        f.setze(0, Stufe::Alles);
        QCOMPARE(f.stufe(0), Stufe::Gesperrt);
        f.siegerGezeigt(0);
        QCOMPARE(f.stufe(0), Stufe::Gesperrt);
        f.setze(7, Stufe::Alles); // dieses Turnier gibt es nicht
        QCOMPARE(f.stufe(7), Stufe::Gesperrt);
        QVERIFY(!f.platzFrei(wahl(-1)));
    }

    void korrekturHebtFreigabeAuf()
    {
        Veranstaltung v = druckDemo();
        VideoFreigaben f(v);
        f.setze(0, Stufe::Alles);
        stelle(v, {QStringLiteral("Vereinsname korrigiert")}); // Namen gehören nicht zum Stand
        f.pruefe(titel);
        QCOMPARE(f.stufe(0), Stufe::Alles);
        QVERIFY(f.erloschen().isEmpty());

        const Veranstaltung vorher = v;
        stelle(v, {QStringLiteral("Ergebnis korrigiert")});
        QCOMPARE(f.stufe(0), Stufe::Gesperrt); // schon vor der Prüfung
        f.pruefe(titel);
        QVERIFY(f.istErloschen(0) && !f.istErloschen(1));
        QCOMPARE(f.erloschen().value(f.schluessel(0)), QStringLiteral("C"));
        v = vorher; // zurückgenommen: bleibt trotzdem erloschen
        f.pruefe(titel);
        QCOMPARE(f.stufe(0), Stufe::Gesperrt);
        f.setze(0, Stufe::Siegerehrung);
        QVERIFY(!f.istErloschen(0));
    }

    void freigabeGiltJeTurnier()
    {
        Veranstaltung v = druckDemo();
        VideoFreigaben f(v);
        f.setze(0, Stufe::Alles);
        std::swap(v.turniere[0], v.turniere[1]); // die Kennung zählt, nicht die Stelle
        QCOMPARE(f.stufe(0), Stufe::Gesperrt);
        QCOMPARE(f.stufe(1), Stufe::Alles);
        v.turniere[0].id = 0;
        QCOMPARE(f.schluessel(0), -1);
        QCOMPARE(f.schluessel(1), v.turniere[1].id);
    }

    // Ergebnis nach Tanz im Skatingsystem: jede Freigabe gilt genau einem Tanz.
    void nachTanz()
    {
        Veranstaltung v = druckDemo();
        VideoFreigaben f(v);
        QCOMPARE(f.umfang(Videobild::Tanzpunkte, wahl(1, 0)), Umfang::Tanz);
        f.gibFrei(Videobild::Tanzpunkte, wahl(1, 0));
        QVERIFY(frei(f, Videobild::Tanzpunkte, wahl(1, 0), v));
        QVERIFY(!frei(f, Videobild::Tanzpunkte, wahl(1, 1), v));
        QVERIFY(!frei(f, Videobild::Ergebnis, wahl(1, 0), v));
        stelle(v, {QStringLiteral("Ergebnis korrigiert")});
        QVERIFY(!frei(f, Videobild::Tanzpunkte, wahl(1, 0), v));
        f.setze(0, Stufe::Alles);
        QVERIFY(frei(f, Videobild::Tanzpunkte, wahl(1, 1), v));
    }

    // Absolute Wertung: Die Punkte sind im Saal offen, nur der letzte Tanz ist das Endergebnis.
    void nachTanzMitAbsoluterWertung()
    {
        Veranstaltung v = druckDemo();
        stelle(v, {QStringLiteral("absolute Wertung"), QStringLiteral("absolute Wertung vollständig")});
        VideoFreigaben f(v);
        QCOMPARE(f.umfang(Videobild::Tanzpunkte, wahl(1, 4)), Umfang::Alles);
        QVERIFY(frei(f, Videobild::Tanzpunkte, wahl(1, 3), v));
        QVERIFY(!frei(f, Videobild::Tanzpunkte, wahl(1, 4), v));
        f.gibFrei(Videobild::Tanzpunkte, wahl(1, 4));
        QVERIFY(frei(f, Videobild::Tanzpunkte, wahl(1, 4), v));
    }

    void zwischenstand()
    {
        Veranstaltung v = druckDemo();
        stelle(v, {QStringLiteral("letzter Tanz offen")});
        VideoFreigaben f(v);
        QVERIFY(!frei(f, Videobild::Zwischenstand, wahl(1), v));
        QCOMPARE(f.umfang(Videobild::Zwischenstand, wahl(1)), Umfang::Zwischenstand);
        f.gibFrei(Videobild::Zwischenstand, wahl(1));
        QVERIFY(frei(f, Videobild::Zwischenstand, wahl(1), v));
        auto &tanz = v.turniere[0].runden[1].wertungen[0];
        std::swap(tanz[4], tanz[5]);
        std::swap(tanz[0], tanz[5]);
        QVERIFY(!frei(f, Videobild::Zwischenstand, wahl(1), v));
    }

    // Das Kleine Finale hat seine eigene Freigabe, das Große bleibt gesperrt.
    void kleinesFinale()
    {
        Veranstaltung v = druckDemo();
        stelle(v, {QStringLiteral("Formation Vorrunde"), QStringLiteral("Formation Finals"), QStringLiteral("Formation Kleines Finale gewertet"),
                   QStringLiteral("Formation gewertet")});
        VideoFreigaben f(v);
        QCOMPARE(f.umfang(Videobild::Wertung, wahl(1)), Umfang::Finale);
        QCOMPARE(f.umfang(Videobild::Wertung, wahl(2)), Umfang::Alles);
        QVERIFY(!frei(f, Videobild::Wertung, wahl(1), v));
        f.gibFrei(Videobild::Wertung, wahl(1));
        QVERIFY(frei(f, Videobild::Wertung, wahl(1), v));
        QVERIFY(f.platzFrei(wahl(1)) && !f.platzFrei(wahl(2)));
        QVERIFY(!frei(f, Videobild::Wertung, wahl(2), v));
        QVERIFY(!frei(f, Videobild::Ergebnis, wahl(1), v));
        QCOMPARE(f.stufe(0), Stufe::Gesperrt);
        auto &tanz = v.turniere[0].runden[1].wertungen[0];
        std::swap(tanz[0], tanz[1]);
        QVERIFY(!frei(f, Videobild::Wertung, wahl(1), v) && !f.platzFrei(wahl(1)));
    }

    // Kiss and Cry nach offener Wertung: Die Wertungen dürfen hinaus, der Platz erst mit Freigabe.
    void offeneWertung()
    {
        Veranstaltung v = druckDemo();
        stelle(v, {QStringLiteral("Formation Vorrunde"), QStringLiteral("Formation Finals"), QStringLiteral("Formation Kleines Finale gewertet"),
                   QStringLiteral("Formation gewertet")});
        VideoFreigaben f(v);
        Videowahl w = wahl(2);
        w.bild = Videobild::KissAndCry;
        w.startnummer = v.turniere[0].runden[2].startnummern.front();
        QCOMPARE(f.umfang(w.bild, w), Umfang::Siegerehrung);
        QVERIFY(f.freigegeben(w.bild, w, baueVideoszene(v, w)));
        w.seite = baueVideoszene(v, w).seiten - 1;
        const Videoszene platz = baueVideoszene(v, w);
        QVERIFY(platz.form == Videoform::Punkte && !platz.zeilen.last().rechts.isEmpty());
        QVERIFY(!f.freigegeben(w.bild, w, platz));
        f.gibFrei(w.bild, w);
        QCOMPARE(f.stufe(0), Stufe::Siegerehrung);
        QVERIFY(f.freigegeben(w.bild, w, platz));
        QVERIFY(!frei(f, Videobild::Ergebnis, wahl(2), v));
    }
};

QTEST_GUILESS_MAIN(TestVideofreigaben)
#include "tst_videofreigaben.moc"

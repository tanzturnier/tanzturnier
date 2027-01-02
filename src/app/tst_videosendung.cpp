// Was auf Sendung bleiben darf (videosendung.h) und der Takt der Automatik (videoautomatiklauf.h).
#include "videoautomatiklauf.h"
#include "videosendung.h"

#include "daten/regelwerkdatei.h"
#include "demodaten.h"
#include "kern/stammdaten.h"
#include "videolagen.h"

#include <QtTest>

#include <algorithm>

using namespace tz;
using U = Sendeurteil;

namespace {

void stelle(Veranstaltung &v, const QStringList &namen)
{
    for (const QString &n : namen) {
        QString grund;
        if (!stelleVideolage(v, n, QDateTime(QDate(2027, 3, 13), QTime(12, 0)), &grund))
            qFatal("%s", qPrintable(n + u' ' + grund));
    }
}

Sendestand gesendet(const Veranstaltung &v, Videobild bild, int nummer = 0, int seite = 0)
{
    Sendestand s;
    s.wahl.bild = bild;
    s.wahl.turnier = 0;
    s.wahl.runde = static_cast<int>(v.turniere[0].runden.size()) - 1;
    s.wahl.startnummer = nummer;
    s.wahl.seite = seite;
    s.szene = baueVideoszene(v, s.wahl);
    s.turnierId = v.turniere[0].id;
    if (const Starter *st = starterMitNummer(v, v.turniere[0], nummer))
        s.starterId = st->id;
    return s;
}

Automatikschritt schritt(int startnummer, bool wiederholt = false)
{
    Automatikschritt s;
    s.wahl.startnummer = startnummer; // daran erkennt ihn der Test
    s.wiederholt = wiederholt;
    return s;
}

// Startnummer des Schritts, 0 = nichts, -1 = leeren.
int nr(const VideoAutomatiklauf::Tat &t) { return t.leeren ? -1 : t.zeige ? t.zeige->wahl.startnummer : 0; }

} // namespace

class TestVideosendung : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase() { QVERIFY(meldeMitgelieferteRegelwerkeAn(nullptr, QStringLiteral(TZ_REGELWERK_ORDNER)) > 0); }

    void unveraendert()
    {
        const Veranstaltung v = druckDemo();
        QCOMPARE(pruefeSendestand(v, Sendestand()).urteil, U::Bleibt);
        for (const Videobild b : {Videobild::Ergebnis, Videobild::Wertung, Videobild::Podest, Videobild::Tanz, Videobild::Eroeffnung}) {
            const Sendestand s = gesendet(v, b);
            const Sendepruefung p = pruefeSendestand(v, s);
            QCOMPARE(p.urteil, U::Aktualisiert);
            QVERIFY(p.szene == s.szene);
        }
    }

    // Entscheidungen gehen nach einer Korrektur weg, alles andere zeigt den neuen Stand.
    void korrektur()
    {
        Veranstaltung v = druckDemo();
        const Sendestand ergebnis = gesendet(v, Videobild::Ergebnis), wertung = gesendet(v, Videobild::Wertung), paar = gesendet(v, Videobild::Paar, 11);
        stelle(v, {QStringLiteral("Ergebnis korrigiert")});
        QCOMPARE(pruefeSendestand(v, ergebnis).urteil, U::DatenGeaendert);
        QCOMPARE(pruefeSendestand(v, wertung).urteil, U::DatenGeaendert);
        v.starter[0].verein.name = "TC Neuer Name";
        const Sendepruefung p = pruefeSendestand(v, paar);
        QCOMPARE(p.urteil, U::Aktualisiert);
        QVERIFY(!(p.szene == paar.szene));
    }

    void wasNachEinerAenderungWeggeht_data()
    {
        QTest::addColumn<int>("bild");
        QTest::addColumn<int>("runde");
        QTest::addColumn<bool>("weg");
        const auto zeile = [](const char *name, Videobild b, int runde, bool weg) { QTest::newRow(name) << static_cast<int>(b) << runde << weg; };
        zeile("Qualifizierte", Videobild::Qualifizierte, 0, true);
        zeile("Ausgeschiedene", Videobild::Ausgeschiedene, 0, true);
        zeile("Einteilung", Videobild::Einteilung, 0, true);
        zeile("nach Tanz", Videobild::Tanzpunkte, 1, true);
        zeile("Siegerehrung", Videobild::Siegerehrung, 1, true);
        zeile("Wertungsgericht", Videobild::Wertungsgericht, 1, false);
        zeile("Tanz", Videobild::Tanz, 1, false);
    }
    void wasNachEinerAenderungWeggeht()
    {
        QFETCH(int, bild);
        QFETCH(int, runde);
        QFETCH(bool, weg);
        const Veranstaltung v = druckDemo();
        Sendestand s;
        s.wahl.bild = static_cast<Videobild>(bild);
        s.wahl.turnier = 0;
        s.wahl.runde = runde;
        s.turnierId = 1;
        s.szene = baueVideoszene(v, s.wahl);
        QVERIFY(s.szene.form != Videoform::Leer);
        QCOMPARE(pruefeSendestand(v, s).urteil, U::Aktualisiert);
        s.szene.titel += u'x';
        QCOMPARE(pruefeSendestand(v, s).urteil, weg ? U::DatenGeaendert : U::Aktualisiert);
    }

    void turnierVerschobenOderWeg()
    {
        Veranstaltung v = druckDemo();
        const Sendestand tanz = gesendet(v, Videobild::Tanz);
        Sendestand pause = gesendet(v, Videobild::Pause), info = gesendet(v, Videobild::Infotext);
        std::swap(v.turniere[0], v.turniere[1]);
        QCOMPARE(pruefeSendestand(v, tanz).turnier, 1);
        QVERIFY(pruefeSendestand(v, tanz).szene == tanz.szene);
        QCOMPARE(pruefeSendestand(v, pause).turnier, 1);
        QCOMPARE(pruefeSendestand(v, info).turnier, 0);
        v.turniere.pop_back();
        QCOMPARE(pruefeSendestand(v, tanz).urteil, U::TurnierWeg);
        QCOMPARE(pruefeSendestand(v, pause).urteil, U::Bleibt); // der Text gilt weiter
    }

    void nichtMehrDarstellbar()
    {
        Veranstaltung v = druckDemo();
        const Sendestand s = gesendet(v, Videobild::Ergebnis);
        stelle(v, {QStringLiteral("letzter Tanz offen")});
        const Sendepruefung p = pruefeSendestand(v, s);
        QCOMPARE(p.urteil, U::NichtDarstellbar);
        QVERIFY(!p.szene.hinweis.isEmpty());
    }

    void startnummerGehoertJemandAnderem()
    {
        Veranstaltung v = druckDemo();
        const Sendestand s = gesendet(v, Videobild::Paar, 11);
        std::swap(v.turniere[0].meldungen[0].starterId, v.turniere[0].meldungen[1].starterId);
        QCOMPARE(pruefeSendestand(v, s).urteil, U::AndererStarter);
    }

    // Kiss and Cry: eigene Punkte geändert → weg. Der Platz kommt als weitere Seite dazu.
    void punkteDesPaars()
    {
        Veranstaltung v = druckDemo();
        stelle(v, {QStringLiteral("absolute Wertung"), QStringLiteral("absolute Wertung vollständig")});
        Sendestand s = gesendet(v, Videobild::KissAndCry, 11, 1);
        QCOMPARE(pruefeSendestand(v, s).urteil, U::Bleibt);
        Sendestand ohnePlatz = s; // gesendet, bevor der Platz feststand
        ohnePlatz.szene.seiten -= 1;
        QVERIFY(ohnePlatz.szene.zeilen.last().rechts.isEmpty());
        const Sendepruefung p = pruefeSendestand(v, ohnePlatz);
        QCOMPARE(p.urteil, U::PlatzDa);
        QCOMPARE(p.szene.seiten, s.szene.seiten);
        Sendestand geaendert = s;
        geaendert.szene.titel += QStringLiteral("x");
        QCOMPARE(pruefeSendestand(v, geaendert).urteil, U::PunkteGeaendert);

        // Der Platz galt beim Aufdecken („1 von 3“) und bleibt stehen, wenn das nächste Paar dazukommt.
        Sendestand platz = gesendet(v, Videobild::KissAndCry, 11, s.szene.seiten - 1);
        Videozeile &feld = platz.szene.zeilen.last();
        QVERIFY(!feld.rechts.isEmpty());
        feld.rechts = QStringLiteral("7.");
        feld.rechtsUnten.clear();
        QCOMPARE(pruefeSendestand(v, platz).urteil, U::PunkteGeaendert);
        feld.rechtsUnten = QStringLiteral("7 von 7");
        QCOMPARE(pruefeSendestand(v, platz).urteil, U::Bleibt);
    }

    void gleicheEinblendung()
    {
        Videowahl a;
        a.bild = Videobild::Einteilung;
        a.turnier = 0;
        a.runde = 1;
        Videowahl b = a;
        b.startnummer = 12; // gehört nicht zur Einteilung
        QVERIFY(gleicheSendung(Videobild::Einteilung, a, b));
        QVERIFY(!gleicheSendung(Videobild::Tanz, a, b));
        b.gruppe = 1;
        QVERIFY(!gleicheSendung(Videobild::Einteilung, a, b));
        a.bild = Videobild::Tanz;
        QVERIFY(gleicheSendung(Videobild::Tanz, a, b));
        b.runde = 0;
        QVERIFY(!gleicheSendung(Videobild::Tanz, a, b));
        a = b;
        a.bild = Videobild::Siegerehrung;
        a.platz = 3;
        QVERIFY(!gleicheSendung(Videobild::Siegerehrung, a, b));
    }

    // Einmaliges zuerst, dann reihum das Wiederkehrende, dazwischen eine Minute nur das Tanzen.
    void automatikReihenfolge()
    {
        const Veranstaltung v = druckDemo();
        VideoAutomatiklauf l;
        l.beginne();
        QVERIFY(l.planFaellig(v, 0));
        Automatikplan p;
        p.lage = QStringLiteral("x");
        p.schritte = {schritt(1), schritt(2, true), schritt(3), schritt(4, true)};
        QVERIFY(l.plane(v, p, 0));
        QVERIFY(!l.planFaellig(v, 29999) && l.planFaellig(v, 30000));
        QCOMPARE(nr(l.takt(9999, 2)), 0); // Ruhe nach einer neuen Lage
        QCOMPARE(nr(l.takt(10000, 2)), 1);
        l.stehtBis(18000);
        QCOMPARE(nr(l.takt(17999, 2)), 0);
        QCOMPARE(nr(l.takt(18000, 2)), 3);
        l.stehtBis(26000);
        QCOMPARE(nr(l.takt(26000, 2)), -1);
        l.istWeg();
        QCOMPARE(nr(l.takt(85999, 2)), 0);
        QCOMPARE(nr(l.takt(86000, 2)), 2);
        QCOMPARE(nr(l.takt(86000, 2)), 4);
        QCOMPARE(nr(l.takt(86000, 2)), 2);
        QVERIFY(!l.plane(v, p, 90000)); // dieselbe Lage: nichts von vorn
        QCOMPARE(nr(l.takt(90000, 2)), 4);
        QCOMPARE(nr(l.takt(90000, 2)), 2);
        p.lage = QStringLiteral("y");
        QVERIFY(l.plane(v, p, 90000));
        QCOMPARE(nr(l.takt(99999, 2)), 0);
        l.ohneRuhe();
        for (int soll : {1, 3, 2, 4}) // von vorn, auch die Reihe der wiederkehrenden
            QCOMPARE(nr(l.takt(90000, 2)), soll);
    }

    void automatikWartetAufDenSaal()
    {
        Veranstaltung v = druckDemo();
        v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        v.turniere[0].ablauf.runde = 1;
        VideoAutomatiklauf l;
        l.beginne();
        Automatikplan p;
        p.schritte = {schritt(1)};
        p.schritte[0].turnierId = 1;
        p.schritte[0].wartetAuf = 1;
        l.plane(v, p, 1000);
        QCOMPARE(nr(l.takt(120999, 2)), 0);
        // Zurück an der Vorrunde und wieder vor: Die Wartezeit beginnt neu.
        v.turniere[0].ablauf.runde = 0;
        l.plane(v, Automatikplan(), 60000);
        v.turniere[0].ablauf.runde = 1;
        l.plane(v, p, 61000);
        QCOMPARE(nr(l.takt(121000, 2)), 0);
        QCOMPARE(nr(l.takt(181000, 2)), 1);

        // Ergebnis: Die Zeit seit dem Abschluss zählt mit.
        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        l.beginne();
        p.lage = QStringLiteral("Ergebnis");
        p.schritte[0].wartetAuf = kAutomatikErgebnis;
        p.schritte[0].abschlussVor = 90;
        l.plane(v, p, 200000);
        l.ohneRuhe();
        QCOMPARE(nr(l.takt(229999, 2)), 0);
        QCOMPARE(nr(l.takt(230000, 2)), 1);
    }

    // Ergebnisseiten: jede nur einmal, und höchstens kAutomatikTafeln am Stück, solange getanzt wird.
    void automatikErgebnisseiten()
    {
        const Veranstaltung v = druckDemo();
        VideoAutomatiklauf l;
        l.beginne();
        Automatikplan p;
        p.laeuft = true;
        for (int i = 1; i <= kAutomatikTafeln + 1; ++i) {
            p.schritte << schritt(i);
            p.schritte.last().merkmal = QString::number(i);
        }
        l.plane(v, p, 0);
        for (int i = 1; i <= kAutomatikTafeln; ++i) {
            QCOMPARE(nr(l.takt(0, 2)), i);
            l.stehtBis(0);
        }
        QCOMPARE(nr(l.takt(0, 2)), -1);
        l.istWeg();
        QCOMPARE(nr(l.takt(60000, 2)), 0); // die Pause ist um, der Block beginnt neu
        QCOMPARE(nr(l.takt(60000, 2)), kAutomatikTafeln + 1);
        p.lage = QStringLiteral("neu");
        l.plane(v, p, 60000);
        QCOMPARE(nr(l.takt(70000, 2)), 0); // schon gezeigt, auch in der neuen Lage
    }

    void automatikPlanPasstNichtMehr()
    {
        Veranstaltung v = druckDemo();
        VideoAutomatiklauf l;
        l.beginne();
        Automatikplan p;
        p.schritte = {schritt(1)};
        p.schritte[0].wahl.turnier = 1;
        p.schritte[0].turnierId = 2;
        l.plane(v, p, 0);
        QVERIFY(!l.planFaellig(v, 1));
        std::swap(v.turniere[0], v.turniere[1]);
        QVERIFY(l.planFaellig(v, 1));
        v.turniere.pop_back();
        QVERIFY(l.planFaellig(v, 1));
    }
};

QTEST_GUILESS_MAIN(TestVideosendung)
#include "tst_videosendung.moc"

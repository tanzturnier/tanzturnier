// Freie Fenster (freiesfenster.h): ohne Besitzer im Fenstersystem, aber weiter Kind des Hauptfensters.
// Ob Windows sie dann wirklich hinter das Hauptfenster lässt, zeigt nur ein Windows-Rechner; hier
// steht, was Qt ihm beim Anzeigen als Besitzer nennt.
#include "freiesfenster.h"

#include "systemmeldung.h"

#include <QDialog>
#include <QMessageBox>
#include <QSignalSpy>
#include <QWindow>
#include <QtTest>

class TstFreiesFenster : public QObject {
    Q_OBJECT

    static void zeige(QWidget &w)
    {
        tz::holeNachVorn(&w);
        QVERIFY(QTest::qWaitForWindowActive(&w));
    }

private slots:
    void init()
    {
#ifdef Q_OS_MACOS
        if (!QByteArray(QTest::currentTestFunction()).startsWith("vorn"))
            QSKIP("macOS ordnet die Fenster selbst frei an");
#endif
    }

    // Rückmeldung aus der Praxis (2027-01-01): Das Turnierfenster öffnete sich hinter dem Hauptfenster. Der
    // Doppelklick in der Turnierliste öffnet es, danach holt das System das Hauptfenster wieder nach vorn.
    void vornAuchWennDasHauptfensterNachzieht()
    {
        QWidget haupt;
        zeige(haupt);
        QWidget turnier(&haupt, Qt::Window);
        tz::machFrei(&turnier);
        for (int mal = 0; mal < 2; ++mal) { // neu geöffnet und erneut aufgerufen
            tz::holeNachVorn(&turnier);
            QTest::qWait(20);
            haupt.activateWindow(); // der Rest des Klicks
            QTest::qWait(250);
            QVERIFY(turnier.isActiveWindow());
            QTest::qWait(600); // später darf es in den Hintergrund
            haupt.activateWindow();
            QTest::qWait(250);
            QVERIFY(haupt.isActiveWindow());
        }
    }

    void vornAberNichtGegenDenNutzer()
    {
        QWidget haupt;
        zeige(haupt);
        QWidget turnier(&haupt, Qt::Window), checkin(&haupt, Qt::Window);
        tz::machFrei(&turnier);
        tz::machFrei(&checkin);

        zeige(turnier); // Klick in das Hauptfenster
        haupt.activateWindow();
        QTest::mouseClick(&haupt, Qt::LeftButton);
        QTest::qWait(250);
        QVERIFY(haupt.isActiveWindow());

        zeige(turnier); // Menü „Fenster → Hauptfenster“
        tz::holeNachVorn(&haupt);
        QTest::qWait(250);
        QVERIFY(haupt.isActiveWindow());

        zeige(turnier); // anderes freies Fenster
        checkin.show();
        checkin.activateWindow();
        QTest::qWait(250);
        QVERIFY(checkin.isActiveWindow());

        zeige(turnier); // Rückfrage des Hauptfensters
        QDialog frage(&haupt);
        frage.setModal(true);
        frage.show();
        frage.activateWindow();
        QTest::qWait(250);
        QVERIFY(frage.isActiveWindow());
        frage.close();

        zeige(turnier); // gleich wieder geschlossen
        turnier.close();
        haupt.activateWindow();
        QTest::qWait(250);
        QVERIFY(!turnier.isVisible());
    }

    void ohneBesitzer()
    {
        QWidget haupt;
        zeige(haupt);
        QDialog gewoehnlich(&haupt);
        gewoehnlich.show();
        QCOMPARE(gewoehnlich.windowHandle()->transientParent(), haupt.windowHandle());

        QWidget turnier(&haupt, Qt::Window);
        QDialog checkin(&haupt);
        for (QWidget *w : {&turnier, static_cast<QWidget *>(&checkin)}) {
            tz::machFrei(w);
            zeige(*w);
            QVERIFY(!w->windowHandle()->transientParent());
            QCOMPARE(w->parentWidget(), &haupt);
            QCOMPARE(w->windowType(), Qt::Window); // Dialoge hält X11 sonst über allen Fenstern
            // Neues Systemfenster: Qt trägt den Besitzer dabei wieder ein.
            w->setWindowFlag(Qt::WindowStaysOnTopHint);
            w->show();
            QVERIFY(!w->windowHandle()->transientParent());
        }
        QCOMPARE(tz::freieFenster(&haupt), (QList<QWidget *>{&turnier, &checkin}));
        turnier.hide();
        QCOMPARE(tz::freieFenster(&haupt), QList<QWidget *>{&checkin});
    }

    // Meldung nach dem Schließen des Hauptfensters („Eingabe gesichert“ am Arbeitsplatz ohne Netz): Ist sie bestätigt,
    // endet das Programm. Es lief unsichtbar weiter und hielt den Webserver-Port.
    void meldungNachDemHauptfensterHaeltNichtFest()
    {
        QWidget haupt;
        zeige(haupt);
        QTimer::singleShot(0, &haupt, [&haupt] {
            QMetaObject::invokeMethod(&haupt, [&haupt] { // eingereiht wie die Meldung des Netzbetriebs
                auto *box = new QMessageBox(QMessageBox::Information, QStringLiteral("Netzwerk"), QStringLiteral("Gesichert"), QMessageBox::Ok, &haupt);
                box->setAttribute(Qt::WA_DeleteOnClose);
                box->setWindowModality(Qt::NonModal);
                connect(box, &QDialog::finished, qApp, &tz::Systemmeldung::beendeOhneFenster, Qt::QueuedConnection);
                box->show();
                QTimer::singleShot(300, box, &QDialog::accept);
            }, Qt::QueuedConnection);
            haupt.close();
        });
        QTimer frist;
        frist.setSingleShot(true);
        connect(&frist, &QTimer::timeout, qApp, [] { QCoreApplication::exit(3); });
        frist.start(5000);
        QElapsedTimer uhr;
        uhr.start();
        QCOMPARE(qApp->exec(), 0);
        QVERIFY(uhr.elapsed() >= 250); // die Meldung war zu sehen
    }

    void hauptfensterRaeumtAb()
    {
        auto *haupt = new QWidget;
        zeige(*haupt);
        QPointer<QWidget> turnier = new QWidget(haupt, Qt::Window);
        tz::machFrei(turnier);
        zeige(*turnier);
        delete haupt;
        QVERIFY(!turnier);
    }

    // Eine Meldung des Hauptfensters aus dem Turnierfenster heraus holt es nicht nach vorn.
    void dialogVorDemAktivenFenster()
    {
        QWidget haupt;
        zeige(haupt);
        auto *turnier = new QWidget(&haupt, Qt::Window);
        tz::machFrei(turnier);
        zeige(*turnier);

        QDialog meldung(&haupt);
        meldung.setModal(true);
        meldung.show();
        QCOMPARE(meldung.windowHandle()->transientParent(), turnier->windowHandle());
        QCOMPARE(meldung.parentWidget(), &haupt);
        QVERIFY(QTest::qWaitForWindowActive(&meldung));
        QDialog rueckfrage(&haupt); // aus der Meldung heraus
        rueckfrage.setModal(true);
        rueckfrage.show();
        QCOMPARE(rueckfrage.windowHandle()->transientParent(), meldung.windowHandle());
        rueckfrage.close();

        delete turnier; // z. B. vom Hauptrechner gelöscht: Die Meldung bleibt stehen
        QVERIFY(meldung.isVisible());
        QVERIFY(!meldung.windowHandle()->transientParent());
        meldung.close();

        zeige(haupt);
        QDialog eigene(&haupt);
        eigene.show();
        QCOMPARE(eigene.windowHandle()->transientParent(), haupt.windowHandle());
    }

    void dialogBleibtAnSeinemFenster()
    {
        QWidget haupt;
        zeige(haupt);
        QWidget turnier(&haupt, Qt::Window);
        tz::machFrei(&turnier);
        zeige(turnier);
        QDialog d(&turnier);
        d.show();
        QCOMPARE(d.windowHandle()->transientParent(), turnier.windowHandle());
    }

    void programmEndetMitDemHauptfenster()
    {
        QSignalSpy ende(qApp, &QGuiApplication::lastWindowClosed);
        QWidget haupt;
        QWidget turnier(&haupt, Qt::Window);
        tz::machFrei(&turnier);
        QTimer::singleShot(0, &haupt, [&] {
            haupt.show();
            turnier.show();
            turnier.close();
            QCOMPARE(ende.size(), 0); // das Hauptfenster ist noch offen
            turnier.show();
            haupt.close();
        });
        QTimer::singleShot(5000, qApp, [] { QCoreApplication::exit(1); });
        QCOMPARE(QCoreApplication::exec(), 0);
        QCOMPARE(ende.size(), 1);
    }

    void ausDerTaskleiste()
    {
        QWidget w;
        w.show();
        w.showMinimized();
        QVERIFY(w.isMinimized());
        tz::holeNachVorn(&w);
        QVERIFY(!w.isMinimized());
        QVERIFY(w.isVisible());
    }
};

QTEST_MAIN(TstFreiesFenster)
#include "tst_freiesfenster.moc"

// Mausrad über Feldern in Tabellen und rollenden Seiten (radsperre.h): Das Feld bleibt, die Liste rollt.
#include "radsperre.h"

#include <QComboBox>
#include <QDateEdit>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimeEdit>
#include <QVBoxLayout>
#include <QtTest>

class TstRadsperre : public QObject {
    Q_OBJECT

    // Wie vom Fenstersystem: Nur dann reicht Qt das Ereignis an die Liste weiter.
    static void rad(QWidget *feld, int raste = -1)
    {
        QWidget *fenster = feld->window();
        QTest::wheelEvent(fenster->windowHandle(), feld->mapTo(fenster, feld->rect().center()), QPoint(0, 120 * raste));
        QCoreApplication::processEvents();
    }

private slots:
    void initTestCase()
    {
        // Ohne Sperre verstellt das Rad das Feld: sonst prüfte dieser Test nichts.
        QComboBox feld;
        feld.addItems({"offen", "anwesend", "fehlt"});
        feld.show();
        QVERIFY(QTest::qWaitForWindowExposed(&feld));
        rad(&feld);
        if (feld.currentIndex() != 1)
            QSKIP("Auf diesem System verstellt das Mausrad keine Auswahlfelder");
        tz::richteRadsperreEin();
    }

    void auswahlInTabelle()
    {
        QTableWidget t(60, 2);
        for (int z = 0; z < t.rowCount(); ++z) {
            auto *box = new QComboBox;
            box->addItems({"offen", "anwesend", "fehlt entschuldigt", "fehlt unentschuldigt"});
            box->setCurrentIndex(1);
            t.setCellWidget(z, 1, box);
        }
        t.resize(400, 300);
        t.show();
        QVERIFY(QTest::qWaitForWindowExposed(&t));
        auto *feld = qobject_cast<QComboBox *>(t.cellWidget(2, 1));
        QSignalSpy gewaehlt(feld, &QComboBox::activated);
        rad(feld);
        rad(feld);
        QCOMPARE(feld->currentIndex(), 1);
        QCOMPARE(gewaehlt.size(), 0);
        QVERIFY(t.verticalScrollBar()->value() > 0); // gerollt wird trotzdem
        feld->setFocus(); // auch das angeklickte Feld bleibt
        t.verticalScrollBar()->setValue(0);
        rad(feld);
        QCOMPARE(feld->currentIndex(), 1);
        QVERIFY(t.verticalScrollBar()->value() > 0);
    }

    void zahlDatumUhrzeitInRollbarerSeite()
    {
        QScrollArea seite;
        auto *inhalt = new QWidget;
        auto *l = new QVBoxLayout(inhalt);
        auto *zahl = new QSpinBox;
        zahl->setValue(5);
        auto *datum = new QDateEdit(QDate(2026, 12, 19));
        auto *uhr = new QTimeEdit(QTime(11, 0));
        for (QWidget *w : std::initializer_list<QWidget *>{zahl, datum, uhr})
            l->addWidget(w);
        auto *hoch = new QWidget;
        hoch->setFixedHeight(2000);
        l->addWidget(hoch);
        seite.setWidget(inhalt);
        seite.setWidgetResizable(true);
        seite.resize(300, 300);
        seite.show();
        QVERIFY(QTest::qWaitForWindowExposed(&seite));
        for (QWidget *w : std::initializer_list<QWidget *>{zahl, datum, uhr}) {
            w->setFocus();
            seite.verticalScrollBar()->setValue(0);
            QCoreApplication::processEvents();
            rad(w);
            QVERIFY(seite.verticalScrollBar()->value() > 0);
        }
        QCOMPARE(zahl->value(), 5);
        QCOMPARE(datum->date(), QDate(2026, 12, 19));
        QCOMPARE(uhr->time(), QTime(11, 0));
    }

    // Außerhalb von Listen bleibt alles, wie es das System vorgibt.
    void freiesFeld()
    {
        QWidget fenster;
        auto *l = new QVBoxLayout(&fenster);
        auto *zahl = new QSpinBox;
        zahl->setValue(5);
        l->addWidget(zahl);
        fenster.show();
        QVERIFY(QTest::qWaitForWindowExposed(&fenster));
        zahl->setFocus();
        rad(zahl);
        QCOMPARE(zahl->value(), 4);
    }
};

QTEST_MAIN(TstRadsperre)
#include "tst_radsperre.moc"

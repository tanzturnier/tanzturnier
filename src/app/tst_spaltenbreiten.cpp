// Spalten bleiben lesbar (spaltenbreiten.h): Gestreckte Spalten fallen nie unter ihren Inhalt, die Tabelle rollt dann.
#include "spaltenbreiten.h"

#include <QHeaderView>
#include <QScrollBar>
#include <QTableWidget>
#include <QtTest>

class TstSpaltenbreiten : public QObject {
    Q_OBJECT

    // Aufbau wie auf der Seite „Turnierleitung“: Name und Verein gestreckt, rechts lange Lizenzen
    struct Probe : QTableWidget {
        Probe(const QString &lizenzen = QStringLiteral("Adjudicator (General), Chairperson (General), Adjudicator (Professional)"))
            : QTableWidget(2, 4)
        {
            setHorizontalHeaderLabels({"Funktion", "Name", "Verein", "Lizenzen"});
            verticalHeader()->hide();
            horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
            horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
            horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
            const QStringList zeile{"Chairperson", "Maximiliane Mustermann", "TSC Beispielstadt", lizenzen};
            for (int z = 0; z < 2; ++z)
                for (int s = 0; s < 4; ++s)
                    setItem(z, s, new QTableWidgetItem(zeile[s]));
            tz::haltSpaltenLesbar(this);
        }
        int inhalt(int s) const { return static_cast<const QAbstractItemView *>(this)->sizeHintForColumn(s); }
        bool lesbar() const { return columnWidth(1) >= inhalt(1) && columnWidth(2) >= inhalt(2); }
        void zeige(int breite)
        {
            resize(breite, 200);
            show();
            QVERIFY(QTest::qWaitForWindowExposed(this));
            QTest::qWait(20);
        }
    };

private slots:
    void rolltStattZuKuerzen()
    {
        Probe t;
        t.zeige(420);
        QVERIFY(t.lesbar());
        QVERIFY(t.horizontalScrollBar()->isVisible());
        QCOMPARE(t.horizontalScrollBar()->maximum(), t.horizontalHeader()->length() - t.viewport()->width());
    }

    void fuelltDenPlatzWennErReicht()
    {
        Probe t;
        t.zeige(1600);
        QCOMPARE(t.horizontalHeader()->length(), t.viewport()->width());
        QVERIFY(std::abs(t.columnWidth(1) - t.columnWidth(2)) <= 1); // gleich breit wie bei Qt
        QVERIFY(!t.horizontalScrollBar()->isVisible());
        // schmaler und wieder breiter
        t.resize(420, 200);
        QTRY_VERIFY(t.horizontalScrollBar()->isVisible());
        QVERIFY(t.lesbar());
        t.resize(1600, 200);
        QTRY_COMPARE(t.horizontalHeader()->length(), t.viewport()->width());
    }

    void folgtDemInhalt()
    {
        Probe t;
        t.zeige(420);
        const int vorher = t.columnWidth(1);
        t.item(0, 1)->setText("Maximiliane Mustermann-Beispielhausen");
        QTRY_VERIFY(t.columnWidth(1) > vorher);
        QVERIFY(t.lesbar());
        // Seiten setzen den Modus nach dem Füllen erneut
        t.setRowCount(0);
        t.resizeColumnsToContents();
        t.horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        t.insertRow(0);
        t.setItem(0, 1, new QTableWidgetItem("Maximiliane Mustermann"));
        QTRY_VERIFY(t.horizontalHeader()->sectionResizeMode(1) == QHeaderView::Interactive);
        QTRY_VERIFY(t.lesbar());
    }

    void sehrLangerTextIstBegrenzt()
    {
        Probe t;
        t.item(0, 2)->setText(QString("Verein ").repeated(60));
        t.zeige(420);
        QVERIFY(t.columnWidth(2) >= t.fontMetrics().averageCharWidth() * 40);
        QVERIFY(t.columnWidth(2) < t.inhalt(2) / 2);
    }

    void gestreckteLetzteSpalte()
    {
        QTableWidget t(1, 3);
        t.setHorizontalHeaderLabels({"A", "B", "Hinweis"});
        t.horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        t.horizontalHeader()->setStretchLastSection(true);
        t.setItem(0, 0, new QTableWidgetItem(QString("lang ").repeated(12)));
        t.setItem(0, 2, new QTableWidgetItem("Startbuch fehlt noch"));
        tz::haltSpaltenLesbar(&t);
        t.resize(300, 150);
        t.show();
        QVERIFY(QTest::qWaitForWindowExposed(&t));
        const auto inhalt = [&] { return static_cast<QAbstractItemView &>(t).sizeHintForColumn(2); };
        QTRY_VERIFY(t.columnWidth(2) >= inhalt());
        t.resize(1200, 150);
        QTRY_COMPARE(t.horizontalHeader()->length(), t.viewport()->width());
        // letzte Spalte ausgeblendet: die davor füllt
        t.setColumnHidden(2, true);
        QTRY_COMPARE(t.horizontalHeader()->length(), t.viewport()->width());
    }

    void gezogeneBreiteBleibt()
    {
        Probe t;
        t.zeige(420);
        QWidget *kopf = t.horizontalHeader()->viewport();
        const int rand = t.columnViewportPosition(1) + t.columnWidth(1) - 2, vorher = t.columnWidth(1);
        QTest::mousePress(kopf, Qt::LeftButton, {}, QPoint(rand, 8));
        QTest::mouseMove(kopf, QPoint(rand - 20, 8));
        QMouseEvent zug(QEvent::MouseMove, QPointF(rand - 60, 8), kopf->mapToGlobal(QPointF(rand - 60, 8)), Qt::NoButton, Qt::LeftButton, {});
        QApplication::sendEvent(kopf, &zug);
        QTest::mouseRelease(kopf, Qt::LeftButton, {}, QPoint(rand - 60, 8));
        const int gezogen = t.columnWidth(1);
        QVERIFY(gezogen < vorher);
        t.item(0, 2)->setText("TSC Anderswo");
        t.resize(900, 200);
        QTest::qWait(20);
        QCOMPARE(t.columnWidth(1), gezogen);
    }

    void absichtlichGekuerztBleibtGekuerzt()
    {
        Probe t;
        t.setProperty(tz::kRestKuerzen, true);
        t.zeige(420);
        QVERIFY(!t.lesbar());
        QCOMPARE(t.horizontalHeader()->sectionResizeMode(1), QHeaderView::Stretch);
    }
};

QTEST_MAIN(TstSpaltenbreiten)
#include "tst_spaltenbreiten.moc"

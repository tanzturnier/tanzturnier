// Fenster passen auf den Bildschirm, Dialoge wachsen mit ihrem Inhalt (fenstergroesse.h): später eingeblendete, umbrechende Texte
// dürfen Felder nicht übereinanderschieben.
#include "fenstergroesse.h"
#include "systemfarben.h"
#include "umbruchzeile.h"

#include <QDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSplitter>
#include <QVBoxLayout>
#include <QtTest>

class TstFenstergroesse : public QObject {
    Q_OBJECT

    // Aufbau wie im Dialog „Programmlizenz“
    struct Probe : QDialog {
        QLineEdit *oben, *unten;
        QLabel *meldung;
        Probe()
        {
            auto *l = new QVBoxLayout(this);
            auto *gruppe = new QGroupBox(QStringLiteral("Gruppe"), this);
            auto *gl = new QVBoxLayout(gruppe);
            auto *form = new QFormLayout;
            form->addRow(QStringLiteral("Oben"), oben = new QLineEdit(gruppe));
            form->addRow(QStringLiteral("Unten"), unten = new QLineEdit(gruppe));
            gl->addLayout(form);
            meldung = new QLabel(gruppe);
            meldung->setWordWrap(true);
            meldung->hide();
            gl->addWidget(meldung);
            l->addWidget(gruppe);
        }
        bool heil() const
        {
            return oben->height() >= oben->minimumSizeHint().height() && unten->height() >= unten->minimumSizeHint().height()
                   && oben->geometry().bottom() < unten->geometry().top() && unten->geometry().bottom() < meldung->geometry().top()
                   && meldung->height() >= meldung->heightForWidth(meldung->width());
        }
    };

private slots:
    void initTestCase() { tz::richteFenstergroesseEin(); }

    void waechstMitDerMeldung()
    {
        Probe d;
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        const QSize vorher = d.size();
        d.meldung->setText(QStringLiteral("Eine Meldung, die in diesem schmalen Fenster über mehrere Zeilen läuft. ").repeated(3));
        d.meldung->show();
        QCoreApplication::processEvents();
        QTRY_VERIFY(d.heil());
        QVERIFY(d.height() > vorher.height());
        QCOMPARE(d.width(), vorher.width());
        // Längerer Text im schon sichtbaren Feld
        d.meldung->setText(d.meldung->text().repeated(2));
        QCoreApplication::processEvents();
        QTRY_VERIFY(d.heil());
        // Kein Hin und Her beim Tippen
        const int hoch = d.height();
        d.meldung->hide();
        QCoreApplication::processEvents();
        QCOMPARE(d.height(), hoch);
    }

    // R2-FL-3: Macht Qt selbst das Fenster höher (Mindesthöhe), rückt es mit nach oben.
    void ruecktNachWennQtVergroessert()
    {
        Probe d;
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        QCoreApplication::processEvents();
        const QRect platz = d.screen()->availableGeometry();
        d.move(platz.left(), platz.bottom() - d.frameGeometry().height());
        auto *block = new QWidget(&d);
        block->setMinimumHeight(200);
        d.layout()->addWidget(block);
        QCoreApplication::processEvents();
        QCoreApplication::processEvents();
        QTRY_VERIFY(d.frameGeometry().bottom() <= platz.bottom());
    }

    // Anlass: Prüfrunde 2026-12-31, FL-6. Wächst der Dialog erst nach dem Anzeigen, liegt er unter X11 bei jedem Öffnen
    // woanders: Mit dem Anzeigen steht die Höhe fest.
    void oeffnetGleichInDerRichtigenHoehe()
    {
        struct Zaehler : QObject {
            QList<QSize> groessen;
            bool gezeigt = false;
            bool eventFilter(QObject *, QEvent *e) override
            {
                gezeigt = gezeigt || e->type() == QEvent::Show;
                if (gezeigt && e->type() == QEvent::Resize)
                    groessen << static_cast<QResizeEvent *>(e)->size();
                return false;
            }
        };
        Probe d;
        d.meldung->setText(QStringLiteral("Eine Meldung, die in diesem schmalen Fenster über mehrere Zeilen läuft. ").repeated(3));
        d.meldung->show();
        d.resize(260, 100);
        Zaehler z;
        d.installEventFilter(&z);
        d.show();
        const QSize angezeigt = d.size();
        const bool verschoben = d.testAttribute(Qt::WA_Moved);
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        QTest::qWait(50);
        QVERIFY(d.heil());
        QCOMPARE(d.size(), angezeigt);
        QVERIFY(!verschoben); // sonst wählt das System keinen Platz mehr
    }

    // FL-2, FL-5: Ein Rollbereich mit `ganzOeffnen` zeigt alles, solange der Bildschirm reicht; danach rollt er, die Knöpfe bleiben.
    void oeffnetMitGanzemInhalt()
    {
        QDialog d;
        auto *inhalt = new QWidget;
        auto *l = new QVBoxLayout(inhalt);
        auto *feld = new QWidget;
        feld->setMinimumHeight(500);
        l->addWidget(feld);
        auto *aussen = new QVBoxLayout(&d);
        QScrollArea *rolle = tz::rollbar(inhalt, true);
        aussen->addWidget(rolle, 1);
        auto *knopf = new QPushButton(QStringLiteral("Fertig"));
        aussen->addWidget(knopf);
        d.resize(300, 200);
        d.show();
        const QSize angezeigt = d.size();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        QCOMPARE(d.size(), angezeigt);
        QCOMPARE(rolle->verticalScrollBar()->maximum(), 0);
        // Von Hand kleiner gezogen: bleibt so, wächst aber um das, was dazukommt.
        d.resize(300, 300);
        feld->setMinimumHeight(540);
        QTRY_COMPARE(d.height(), 340);
        // Mehr, als der Bildschirm hat
        feld->setMinimumHeight(5000);
        const QRect platz = d.screen()->availableGeometry();
        QTRY_VERIFY(d.height() > 340);
        QVERIFY(d.frameGeometry().height() <= platz.height());
        QVERIFY(rolle->verticalScrollBar()->maximum() > 0);
        QVERIFY(d.rect().contains(knopf->geometry()));
    }

    void bleibtAufDemBildschirm()
    {
        Probe d;
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        const QRect platz = d.screen()->availableGeometry();
        d.move(platz.left(), platz.bottom() - d.frameGeometry().height());
        d.meldung->setText(QStringLiteral("Viel Text. ").repeated(5000));
        d.meldung->show();
        QCoreApplication::processEvents();
        QVERIFY(d.frameGeometry().height() <= platz.height());
        QVERIFY(d.frameGeometry().top() >= platz.top());
        QVERIFY(d.frameGeometry().bottom() <= platz.bottom());
    }

    void beginntAufDemBildschirm()
    {
        QWidget w;
        const QRect platz = w.screen()->availableGeometry();
        w.resize(platz.width() + 300, platz.height() + 300);
        w.move(platz.left() + 60, platz.top() + 60);
        tz::begrenzeAufBildschirm(&w);
        QVERIFY(platz.contains(w.geometry()));
        // Was passt, bleibt, wie es ist.
        const QRect klein(platz.left() + 20, platz.top() + 20, 200, 100);
        w.setGeometry(klein);
        tz::begrenzeAufBildschirm(&w);
        QCOMPARE(w.geometry(), klein);
    }

    // Rückmeldung aus der Praxis (2027-01-01): Auf dem Mac stand das Programmfenster nach dem Start nicht in der Mitte.
    // Auch ein Inhalt, der breiter ist als die Vorgabe, darf es nicht verschieben.
    void startfensterInDerMitte()
    {
        QMainWindow w;
        auto *inhalt = new QWidget;
        (new QVBoxLayout(inhalt))->addWidget(new QWidget);
        inhalt->layout()->itemAt(0)->widget()->setMinimumSize(500, 100);
        w.setCentralWidget(inhalt);
        w.resize(300, 200);
        tz::zentriere(&w);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QTest::qWait(50);
        QVERIFY(w.width() >= 500);
        const QPoint ab = w.frameGeometry().center() - w.screen()->availableGeometry().center();
        QVERIFY2(std::abs(ab.x()) <= 1 && std::abs(ab.y()) <= 1, qPrintable(QStringLiteral("%1, %2").arg(ab.x()).arg(ab.y())));
    }

    // Prüfrunde 2026-12-31, FL-9 und FL-10: Zu langer Text endet mit „…“ und steht ganz in der Sprechblase.
    void kurztext()
    {
        const QString lang = QStringLiteral("Veranstaltungen auf diesem Rechner in /ein/langer/Pfad/bis/zum/letzten/Ordner");
        tz::Kurztext t({}, Qt::ElideMiddle);
        t.setzeText(lang);
        t.resize(t.sizeHint().width() + 10, 20);
        t.show();
        QCOMPARE(t.text(), lang);
        QCOMPARE(t.toolTip(), QString());
        t.resize(t.sizeHint().width() / 2, 20);
        QVERIFY(t.text().contains(u'…') && t.text().endsWith("Ordner"));
        QCOMPARE(t.toolTip(), lang);
        QVERIFY(t.fontMetrics().horizontalAdvance(t.text()) <= t.width());
        QVERIFY(t.sizeHint().width() > t.width()); // wird wieder breit, sobald Platz ist
        t.setzeText(QStringLiteral("kurz"));
        QCOMPARE(t.text(), QStringLiteral("kurz"));
        QCOMPARE(t.toolTip(), QString());
    }

    // Eine breite, verdeckte Seite darf das Fenster nicht breit machen; Knöpfe brechen um.
    void seitenstapelUndUmbruch()
    {
        tz::Seitenstapel stapel;
        auto *schmal = new QWidget;
        schmal->setMinimumSize(100, 50);
        auto *breit = new QWidget;
        breit->setMinimumSize(2000, 50);
        stapel.addWidget(schmal);
        stapel.addWidget(breit);
        QCOMPARE(stapel.minimumSizeHint().width(), 100);
        stapel.setCurrentWidget(breit);
        QCOMPARE(stapel.minimumSizeHint().width(), 2000);

        QWidget w;
        auto *zeile = new tz::Umbruchzeile(&w);
        QList<QWidget *> knoepfe;
        for (int i = 0; i < 6; ++i) {
            auto *k = new QLabel(QStringLiteral("Knopf mit Text"), &w);
            knoepfe << k;
            zeile->addWidget(k);
            if (i == 4)
                zeile->addStretch();
        }
        const int breite = zeile->sizeHint().width();
        QCOMPARE(zeile->heightForWidth(breite), zeile->sizeHint().height());
        QVERIFY(zeile->heightForWidth(breite / 2) > zeile->sizeHint().height());
        const QRect platz(0, 0, breite / 2, zeile->heightForWidth(breite / 2));
        zeile->setGeometry(platz);
        for (qsizetype i = 0; i < knoepfe.size(); ++i) {
            QVERIFY(platz.contains(knoepfe[i]->geometry()));
            for (qsizetype j = i + 1; j < knoepfe.size(); ++j)
                QVERIFY(!knoepfe[i]->geometry().intersects(knoepfe[j]->geometry()));
        }
        QCOMPARE(knoepfe.last()->geometry().right(), platz.right()); // der Rest steht rechts
    }

    // In der Spalte eines Teilers bleibt umbrochener Text ganz lesbar, auch bei kleinster Fensterhöhe.
    void umbruchtext()
    {
        QWidget w;
        auto *teiler = new QSplitter(&w);
        (new QVBoxLayout(&w))->addWidget(teiler);
        auto *spalte = new QWidget(teiler);
        auto *l = new QVBoxLayout(spalte);
        auto *tabelle = new QWidget;
        tabelle->setMinimumSize(50, 40);
        auto *text = new tz::Umbruchtext;
        text->setText(QStringLiteral("Ein Satz, der in einer schmalen Spalte mehrere Zeilen braucht. ").repeated(4));
        l->addWidget(tabelle, 1);
        l->addWidget(text);
        w.resize(250, 100);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        for (int breite : {250, 400, 250}) {
            w.resize(breite, 50);
            QTRY_VERIFY(text->height() >= text->heightForWidth(text->width()));
            w.resize(breite, w.minimumHeight());
            QCoreApplication::processEvents();
            QVERIFY(text->height() >= text->heightForWidth(text->width()));
        }
    }

    // Befund der Gegenprüfung vom 1.1.2027: Ein leerer Hinweis verlangte die Höhe -1.
    void leererHinweisOhneNegativeHoehe()
    {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("Negative sizes")));
        QWidget w;
        auto *l = new QVBoxLayout(&w);
        auto *text = new QLabel(&w);
        text->setWordWrap(true);
        QScrollArea *r = tz::rollbarerHinweis(text);
        l->addWidget(r);
        text->show();
        QVERIFY(text->heightForWidth(200) < 0);
        w.resize(200, 100);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        text->setText(QStringLiteral("Hinweis"));
        QTRY_VERIFY(r->height() > 0);
        text->clear();
        QCoreApplication::processEvents();
        QVERIFY(r->minimumHeight() >= 0);
    }
};

QTEST_MAIN(TstFenstergroesse)
#include "tst_fenstergroesse.moc"

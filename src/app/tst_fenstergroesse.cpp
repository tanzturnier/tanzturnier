// Fenster passen auf den Bildschirm, Dialoge wachsen mit ihrem Inhalt (fenstergroesse.h): später eingeblendete, umbrechende Texte
// dürfen Felder nicht übereinanderschieben.
#include "fenstergroesse.h"
#include "umbruchzeile.h"

#include <QDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QScreen>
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
};

QTEST_MAIN(TstFenstergroesse)
#include "tst_fenstergroesse.moc"

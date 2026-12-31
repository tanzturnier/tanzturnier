// Dialog „Sicherungen“: Die Liste steht sofort da, gelesen wird nur die gewählte Datei.
#include "sicherungsdialog.h"

#include "daten/speicher.h"

#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

using namespace tz;

class TestSicherungsdialog : public QObject {
    Q_OBJECT
private slots:
    // R2-DB-1: Der Dialog las beim Öffnen und nach jeder neuen Sicherung alle Dateien. Bei einer großen Veranstaltung stand das
    // Programm samt Webserver und Digis viele Sekunden. Gezählt wird, welche Zeilen ein Prüfergebnis haben, nicht die Zeit.
    void liestNurDieGewaehlte()
    {
        QTemporaryDir dir;
        const QString pfad = dir.filePath(QStringLiteral("Probe.json"));
        Veranstaltung v;
        v.titel = "Probe";
        v.turniere.resize(2);
        v.turniere[0].id = 1;
        v.turniere[1].id = 2;
        QVERIFY(speichere(v, pfad));
        Sicherungseinstellungen e;
        QStringList pfade; // neueste zuerst, wie die Liste
        for (int i = 0; i < 6; ++i) {
            const auto r = legeSicherungAn(v, pfad, Sicherungsanlass::VonHand, e, QDateTime::currentDateTime().addSecs(-60 * i));
            QVERIFY(r.ok);
            pfade << r.pfad;
        }
        QFile kaputt(pfade[2]);
        QVERIFY(kaputt.open(QIODevice::WriteOnly) && kaputt.write("{ abgeschnitten") > 0);
        kaputt.close();
        for (const Sicherungseintrag &s : sicherungsliste(pfad))
            QVERIFY(!s.geprueft && !s.lesbar && s.groesse > 0 && s.anlass == Sicherungsanlass::VonHand && s.zeit.isValid());

        Sicherungsdienst dienst;
        dienst.setzeEinstellungen(e);
        dienst.setzeQuelle([&v] { return &v; }, [&pfad] { return pfad; });
        int uebernommen = 0;
        SicherungsDialog d(&dienst, [&v] { return &v; }, [&pfad] { return pfad; }, [&](const Veranstaltung &) { ++uebernommen; });
        const QTreeWidget *l = d.liste();
        const auto knopf = [&d]() -> QPushButton * {
            for (QPushButton *b : d.findChildren<QPushButton *>())
                if (b->text().startsWith(QStringLiteral("Wiederherstellen")))
                    return b;
            return nullptr;
        }();
        QVERIFY(knopf);
        const auto geprueft = [l] {
            int n = 0;
            for (int i = 0; i < l->topLevelItemCount(); ++i)
                n += !l->topLevelItem(i)->text(5).contains(QStringLiteral("beim Auswählen"));
            return n;
        };
        QCOMPARE(l->topLevelItemCount(), 6);
        QCOMPARE(geprueft(), 0);
        QVERIFY(!knopf->isEnabled());

        d.liste()->setCurrentItem(l->topLevelItem(1));
        QCOMPARE(geprueft(), 1);
        QCOMPARE(l->topLevelItem(1)->text(3), QStringLiteral("2"));
        QVERIFY(knopf->isEnabled());

        // Eine neue Sicherung kommt oben dazu: nichts wird neu gelesen, die Auswahl bleibt.
        QVERIFY(dienst.jetztSichern().ok);
        QCOMPARE(l->topLevelItemCount(), 7);
        QCOMPARE(geprueft(), 1);
        QCOMPARE(l->currentItem()->data(0, Qt::UserRole).toString(), pfade[1]);
        QVERIFY(knopf->isEnabled());

        // Die beschädigte fällt beim Auswählen auf und lässt sich nicht wiederherstellen, auch nicht am Knopf vorbei.
        d.liste()->setCurrentItem(l->topLevelItem(3));
        QCOMPARE(l->currentItem()->data(0, Qt::UserRole).toString(), pfade[2]);
        QCOMPARE(geprueft(), 2);
        QVERIFY(l->topLevelItem(3)->text(5).startsWith(QStringLiteral("beschädigt")));
        QVERIFY(!knopf->isEnabled());
        QVERIFY(!d.wiederherstellen(pfade[2], [](const QString &) { return true; }));
        QCOMPARE(uebernommen, 0);

        // Wird eine schon geprüfte Datei danach beschädigt, gilt das alte Ergebnis nicht weiter.
        QFile spaeter(pfade[1]);
        QVERIFY(spaeter.open(QIODevice::WriteOnly) && spaeter.write("{") > 0);
        spaeter.close();
        d.liste()->setCurrentItem(l->topLevelItem(2));
        QVERIFY(!knopf->isEnabled());
    }
};

QTEST_MAIN(TestSicherungsdialog)
#include "tst_sicherungsdialog.moc"

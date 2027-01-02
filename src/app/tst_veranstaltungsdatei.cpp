// Datei der geöffneten Veranstaltung: was wann gespeichert wird und was geschieht, wenn
// jemand anderes sie geändert oder gesperrt hat oder das Schreiben scheitert.
#include "daten/sicherung.h"
#include "daten/speicher.h"
#include "ordner.h"
#include "seiten.h"
#include "server/webserver.h"
#include "veranstaltungsdatei.h"

#include <QAbstractButton>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

using namespace tz;

namespace {

struct Fenster {
    QWidget fenster;
    Veranstaltung v;
    Webserver server;
    Kontext kontext;
    QStringList meldungen;
    Veranstaltungsdatei *datei;

    Fenster()
    {
        v.titel = "Pokal";
        kontext.server = &server;
        datei = new Veranstaltungsdatei({.fenster = &fenster,
                                         .v = v,
                                         .kontext = kontext,
                                         .zeigtAuswahl = [] { return false; },
                                         .nurAnsicht = [] { return false; },
                                         .gewaehltesTurnier = [] { return -1; },
                                         .zeigeSeite = {},
                                         .melde = [this](const QString &t, int) { meldungen << t; }});
        datei->anzeige()->setParent(&fenster);
    }
    bool oeffne(const QString &pfad)
    {
        std::unique_ptr<Dateisperre> sperre;
        if (!datei->istOffen(pfad) && !datei->sperre(pfad, sperre, nullptr))
            return false;
        datei->uebernimm(pfad, std::move(sperre), dateistand(pfad));
        datei->zeigeGeoeffnet(false);
        return true;
    }
    QList<QMessageBox *> boxen() const { return fenster.findChildren<QMessageBox *>(); }
    QMessageBox *fremdBox() const { return fenster.findChild<QMessageBox *>(QStringLiteral("fremdeAenderung")); }
};

QString titelIn(const QString &pfad)
{
    Veranstaltung v;
    return lade(pfad, v) ? QString::fromStdString(v.titel) : QStringLiteral("unlesbar");
}

void schreibe(const QString &pfad, const char *titel)
{
    Veranstaltung v;
    v.titel = titel;
    QVERIFY(speichere(v, pfad));
}

// Beantwortet die nächste modale Rückfrage.
void antworte(QMessageBox::StandardButton knopf, QString *text = nullptr)
{
    QTimer::singleShot(0, qApp, [knopf, text] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        QVERIFY(box);
        if (text)
            *text = box->text();
        box->button(knopf)->click();
    });
}

} // namespace

class TestVeranstaltungsdatei : public QObject {
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> m_ordner;
    QString pfad(const char *name = "a.json") const { return m_ordner->filePath(QString::fromLatin1(name)); }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("tanzturnier-test"));
        QCoreApplication::setApplicationName(QStringLiteral("tst_veranstaltungsdatei"));
    }
    void init()
    {
        m_ordner = std::make_unique<QTemporaryDir>();
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_ordner->path());
        schreibe(pfad(), "Anfang");
    }

    void ohnePfadWirdNichtGespeichert()
    {
        Fenster f;
        f.datei->vermerkeAenderung();
        QVERIFY(f.datei->geaendert());
        QVERIFY(!f.datei->taktLaeuft());
        QVERIFY(!f.datei->speichereJetzt());
        QVERIFY(f.boxen().isEmpty());
    }

    void speichertKurzNachDerAenderung()
    {
        Fenster f;
        QVERIFY(f.oeffne(pfad()));
        QCOMPARE(f.datei->anzeige()->text(), QStringLiteral("Geöffnet"));
        QSignalSpy gewechselt(f.datei, &Veranstaltungsdatei::standGewechselt);
        f.datei->vermerkeAenderung();
        QVERIFY(f.datei->taktLaeuft());
        QCOMPARE(titelIn(pfad()), QStringLiteral("Anfang"));
        QTRY_COMPARE_WITH_TIMEOUT(titelIn(pfad()), QStringLiteral("Pokal"), 4000);
        QVERIFY(!f.datei->geaendert());
        QVERIFY(gewechselt.count() > 0);
        QVERIFY(!f.v.kennung.empty()); // alte Datei bekommt beim Speichern eine Kennung
        QVERIFY2(f.datei->anzeige()->text().startsWith(QStringLiteral("Gespeichert ")), qPrintable(f.datei->anzeige()->text()));
        QCOMPARE(f.datei->anzeige()->toolTip(), QDir::toNativeSeparators(pfad()));
    }

    // Wer ununterbrochen tippt, schiebt das Speichern höchstens zwei Sekunden hinaus.
    void fortlaufendeEingabenHaltenNichtAuf()
    {
        Fenster f;
        QVERIFY(f.oeffne(pfad()));
        QElapsedTimer seit;
        seit.start();
        while (f.datei->pfad() == pfad() && titelIn(pfad()) != QStringLiteral("Pokal") && seit.elapsed() < 6000) {
            f.datei->vermerkeAenderung();
            QTest::qWait(100);
        }
        QVERIFY2(seit.elapsed() < 5000, qPrintable(QString::number(seit.elapsed())));
        QVERIFY2(seit.elapsed() >= 1900, qPrintable(QString::number(seit.elapsed())));
    }

    void fremdeAenderungWirdNichtUeberschrieben()
    {
        Fenster f;
        QVERIFY(f.oeffne(pfad()));
        schreibe(pfad(), "Fremder Stand");
        QString grund;
        f.datei->setzeGeaendert(true);
        QVERIFY(!f.datei->hindernis().isEmpty());
        QVERIFY(!f.datei->speichereJetzt(&grund));
        QVERIFY(!grund.isEmpty());
        QCOMPARE(f.datei->speicherfehler(), grund);
        QCOMPARE(f.datei->anzeige()->text(), QStringLiteral("Nicht gespeichert!"));
        QCOMPARE(titelIn(pfad()), QStringLiteral("Fremder Stand"));
        QVERIFY(f.datei->geaendert());
        QVERIFY(f.fremdBox());
        QVERIFY(!f.fremdBox()->isModal());
        QVERIFY(!f.datei->speichereJetzt());
        QCOMPARE(f.boxen().size(), 1); // nur einmal fragen

        // „Später“, dann ausdrücklich speichern: die Frage kommt wieder.
        f.fremdBox()->close();
        QTRY_VERIFY(!f.fremdBox());
        QVERIFY(!f.datei->speichereJetzt());
        QVERIFY(!f.fremdBox());
        QVERIFY(!f.datei->speichern());
        QVERIFY(f.fremdBox());

        QSignalSpy unter(f.datei, &Veranstaltungsdatei::speichernUnterGewuenscht);
        f.fremdBox()->findChild<QPushButton *>(QStringLiteral("fremdSpeichernUnter"))->click();
        QTRY_COMPARE(unter.count(), 1);
    }

    // Auch nach dem eigenen Speichern zählt der Stand, den dieses Fenster geschrieben hat.
    void fremdeAenderungNachEigenemSpeichern()
    {
        Fenster f;
        QVERIFY(f.oeffne(pfad()));
        QVERIFY(f.datei->speichereJetzt());
        QVERIFY(f.datei->speichereJetzt());
        schreibe(pfad(), "Fremder Stand");
        QVERIFY(!f.datei->speichereJetzt());
        QCOMPARE(titelIn(pfad()), QStringLiteral("Fremder Stand"));
    }

    void ueberschreibenSichertDenFremdenStand()
    {
        Fenster f;
        QVERIFY(f.oeffne(pfad()));
        schreibe(pfad(), "Fremder Stand");
        QVERIFY(!f.datei->speichereJetzt());
        f.fremdBox()->findChild<QPushButton *>(QStringLiteral("fremdUeberschreiben"))->click();
        QTRY_COMPARE(titelIn(pfad()), QStringLiteral("Pokal"));
        QVERIFY(f.datei->speicherfehler().isEmpty());
        QTRY_VERIFY(!f.fremdBox());
        QStringList gesichert;
        for (const Sicherungseintrag &e : sicherungen(pfad()))
            gesichert << titelIn(e.pfad);
        QCOMPARE(gesichert, QStringList{QStringLiteral("Fremder Stand")});
    }

    void speicherfehlerEinmalMelden()
    {
        Fenster f;
        QVERIFY(QDir(m_ordner->path()).mkdir(QStringLiteral("unter")));
        const QString p = pfad("unter/b.json");
        schreibe(p, "Anfang");
        QVERIFY(f.oeffne(p));
        QVERIFY(QDir(pfad("unter")).removeRecursively());
        QVERIFY(!f.datei->speichereJetzt());
        QVERIFY(!f.datei->speichereJetzt());
        QCOMPARE(f.boxen().size(), 1);
        QVERIFY(!f.datei->speicherfehler().isEmpty());
        QVERIFY(f.meldungen.constLast().startsWith(QStringLiteral("Speichern fehlgeschlagen: ")));

        QString text;
        f.datei->setzeGeaendert(true);
        antworte(QMessageBox::No, &text);
        QVERIFY(!f.datei->darfSchliessen());
        QVERIFY2(text.contains(QStringLiteral("Die Änderungen gehen dann verloren")), qPrintable(text));
        antworte(QMessageBox::Yes);
        QVERIFY(f.datei->darfSchliessen());

        // Der Ordner ist wieder da: gespeichert, und ein neuer Fehler wird wieder gemeldet.
        QVERIFY(QDir(m_ordner->path()).mkdir(QStringLiteral("unter")));
        QVERIFY(f.datei->speichereJetzt());
        QVERIFY(f.datei->speicherfehler().isEmpty());
        QCOMPARE(f.meldungen.constLast(), QString());
        QVERIFY(QDir(pfad("unter")).removeRecursively());
        QVERIFY(!f.datei->speichereJetzt());
        QCOMPARE(f.boxen().size(), 2);
    }

    void sperreDesselbenRechners()
    {
        Fenster a;
        Fenster b;
        QVERIFY(a.oeffne(pfad()));
        QString grund;
        std::unique_ptr<Dateisperre> sperre;
        QVERIFY(!b.datei->sperre(pfad(), sperre, &grund));
        QVERIFY2(grund.contains(QStringLiteral("schon in einem anderen Fenster")), qPrintable(grund));
        a.datei->verwirf();
        QVERIFY(a.datei->pfad().isEmpty());
        QVERIFY(b.datei->sperre(pfad(), sperre, &grund));
    }

    void sperreEinesAnderenRechners()
    {
        QFile s(Dateisperre::sperrdatei(pfad()));
        QVERIFY(s.open(QIODevice::WriteOnly));
        s.write("4711\nTanzturnier\nsaal-2\n\n\n");
        s.close();
        Fenster f;
        bool trotzdem = false;
        QStringList gefragt;
        f.datei->setzeSperrfrage([&](const QString &, const QString &text) {
            gefragt << text;
            return trotzdem;
        });
        std::unique_ptr<Dateisperre> sperre;
        QString grund;
        QVERIFY(!f.datei->sperre(pfad(), sperre, &grund));
        QCOMPARE(grund, QStringLiteral("Die Veranstaltung ist auf dem Rechner „saal-2“ geöffnet."));
        QCOMPARE(gefragt.size(), 1);
        QVERIFY(gefragt.constFirst().contains(QStringLiteral("„a.json“")));
        trotzdem = true;
        QVERIFY(f.datei->sperre(pfad(), sperre, &grund));
        QVERIFY(sperre->haelt());
    }

    void speichernUnter()
    {
        Fenster f;
        QVERIFY(f.oeffne(pfad()));
        std::unique_ptr<Dateisperre> sperre;
        QString belegt;
        QVERIFY(f.datei->sperreZiel(pfad("neu.json"), sperre, &belegt));
        f.datei->zieheUm(pfad("neu.json"), std::move(sperre));
        QCOMPARE(f.datei->pfad(), pfad("neu.json"));
        QVERIFY(!Dateisperre::belegt(pfad()));
        QVERIFY(f.datei->speichern());
        QCOMPARE(f.meldungen.constLast(), QStringLiteral("Gespeichert: %1").arg(QDir::toNativeSeparators(pfad("neu.json"))));
        QCOMPARE(titelIn(pfad("neu.json")), QStringLiteral("Pokal"));
        QCOMPARE(titelIn(pfad()), QStringLiteral("Anfang"));
    }

    // Auf die offene Datei selbst, in der ein fremder Stand liegt: der wird vorher gesichert.
    void speichernUnterAufDieselbeDatei()
    {
        Fenster f;
        QVERIFY(f.oeffne(pfad()));
        schreibe(pfad(), "Fremder Stand");
        std::unique_ptr<Dateisperre> sperre;
        QString belegt;
        QVERIFY(f.datei->sperreZiel(pfad(), sperre, &belegt));
        QVERIFY(sperre && sperre->haelt());
        QCOMPARE(sicherungen(pfad()).size(), 1);
        f.datei->zieheUm(pfad(), std::move(sperre));
        QVERIFY(f.datei->istOffen(pfad()));
        QVERIFY(f.datei->speichereJetzt());
    }

    void schliessen()
    {
        Fenster f;
        QVERIFY(f.datei->darfSchliessen()); // nichts eingegeben
        f.datei->vermerkeAenderung();
        antworte(QMessageBox::No);
        QVERIFY(!f.datei->darfSchliessen());
        antworte(QMessageBox::Yes);
        QVERIFY(f.datei->darfSchliessen());

        QVERIFY(f.oeffne(pfad()));
        f.datei->vermerkeAenderung();
        QVERIFY(f.datei->schliesse());
        QCOMPARE(titelIn(pfad()), QStringLiteral("Pokal"));
        QVERIFY(f.datei->pfad().isEmpty() && !f.datei->geaendert() && !f.datei->taktLaeuft());
        QVERIFY(!Dateisperre::belegt(pfad()));
    }

    // Dieselbe Datei erneut geöffnet behält die Sperre; wiederhergestellte Sicherung ist keine fremde Änderung.
    void erneutGelesen()
    {
        Fenster f;
        QVERIFY(f.oeffne(pfad()));
        QVERIFY(f.oeffne(pfad()));
        QVERIFY(Dateisperre::belegt(pfad()));
        schreibe(pfad(), "Wiederhergestellt");
        f.datei->liesStandNeu();
        QVERIFY(f.datei->hindernis().isEmpty());
        QVERIFY(f.datei->speichereJetzt());
    }
};

QTEST_MAIN(TestVeranstaltungsdatei)
#include "tst_veranstaltungsdatei.moc"

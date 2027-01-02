// Senden an HeatDraw aus dem Programm (src/app/heatdrawausgabe.*, heatdrawdialog.*): Schalter je Veranstaltung, Kopie,
// anderer Rechner, Neustart, fehlendes Token. Gegenstelle ist immer die Attrappe.
#include "heatdrawausgabe.h"
#include "heatdrawbeispiele.h"
#include "heatdrawdialog.h"

#include "daten/speicher.h"
#include "heatdraw/heatdrawattrappe.h"

#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace tz;
using namespace tz::beispiel;

namespace {

struct Aufbau {
    QTemporaryDir ordner;
    HeatdrawAttrappe server;
    Veranstaltung v = veranstaltung(2);

    Aufbau()
    {
        server.oeffne();
        QSettings().clear();
        QFile f(datei());
        if (f.open(QIODevice::WriteOnly))
            f.write("{}");
    }
    QString datei(const char *name = "a.json") const { return ordner.filePath(QLatin1String(name)); }
    // Wie nach einem Programmstart
    std::unique_ptr<HeatdrawAusgabe> starte(Veranstaltung &x, const QString &pfad)
    {
        auto a = std::make_unique<HeatdrawAusgabe>(x);
        a->sender().setzeZugang({server.adresse(), server.token()}); // vor allem anderen: nie der echte Dienst
        a->setzeOrdner(ordner.filePath(QStringLiteral("stand")));
        a->setzeRuhe(5);
        a->setzeDatei(pfad);
        return a;
    }
    bool aktuell(HeatdrawAusgabe &a) const
    {
        return QTest::qWaitFor([&] { return a.sender().stand() == HeatdrawSender::Stand::Aktuell; }, 5000);
    }
};

} // namespace

class TstHeatdrawausgabe : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(QStringLiteral("tst-heatdraw-%1").arg(QCoreApplication::applicationPid()));
        QCoreApplication::setApplicationName(QStringLiteral("tst"));
#ifndef Q_OS_WIN
        qputenv("TZ", "Europe/Berlin");
#endif
    }
    void cleanupTestCase() { QSettings().clear(); }

    void ausHeisstNichts()
    {
        Aufbau b;
        auto a = b.starte(b.v, b.datei());
        a->aenderung();
        QTest::qWait(60);
        QCOMPARE(b.server.anfragen.size(), std::size_t(0));
        QSignalSpy geaendert(a.get(), &HeatdrawAusgabe::geaendert);
        a->schalte(true);
        QCOMPARE(geaendert.size(), 1);
        QVERIFY(b.aktuell(*a));
        QCOMPARE(b.server.pfade().size(), 2);
        QVERIFY(b.v.heatdraw.eventId != b.v.kennung);
        a->schalte(false);
        const std::size_t n = b.server.anfragen.size();
        b.v.titel = "Neu";
        a->aenderung();
        QTest::qWait(60);
        QCOMPARE(b.server.anfragen.size(), n);
    }

    // Die Zuordnung steht in der Datei; nach einem Neustart geht es mit derselben Kennung und den Versionen weiter.
    void neustart()
    {
        Aufbau b;
        {
            auto a = b.starte(b.v, b.datei());
            a->schalte(true);
            QVERIFY(b.aktuell(*a));
        }
        Veranstaltung x;
        QString fehler;
        QVERIFY2(ausJson(nachJson(b.v), x, &fehler), qPrintable(fehler));
        QCOMPARE(x.heatdraw, b.v.heatdraw);
        x.titel = "Neu";
        auto a = b.starte(x, b.datei());
        a->aenderung();
        QVERIFY(b.aktuell(*a));
        const auto &d = b.server.dokumente()[QStringLiteral("/events/") + QString::fromStdString(x.heatdraw.eventId)];
        QCOMPARE(d.version, qint64(2));
        QCOMPARE(d.inhalt["name"].toString(), QStringLiteral("Neu"));
    }

    // Kopie der Datei, ein anderer Rechner und „Speichern unter“ senden nicht von selbst.
    void nurVonEinerStelle()
    {
        Aufbau b;
        auto a = b.starte(b.v, b.datei());
        a->schalte(true);
        QVERIFY(b.aktuell(*a));
        const std::size_t n = b.server.anfragen.size();
        Veranstaltung kopie = b.v;
        auto k = b.starte(kopie, b.datei("kopie.json"));
        k->aenderung();
        QCOMPARE(k->schalter(), HeatdrawAusgabe::Schalter::AndereStelle);
        Veranstaltung neu = b.v; // „Speichern unter“
        neu.kennung = "andere";
        auto s = b.starte(neu, b.datei("neu.json"));
        s->aenderung();
        QCOMPARE(s->schalter(), HeatdrawAusgabe::Schalter::Aus);
        auto client = b.starte(b.v, b.datei());
        client->setzeErlaubnis([] { return false; });
        client->aenderung();
        QTest::qWait(60);
        QCOMPARE(b.server.anfragen.size(), n);
        s->schalte(true);
        QVERIFY(neu.heatdraw.eventId != b.v.heatdraw.eventId); // eine eigene Veranstaltung beim Dienst
        QSettings().clear(); // anderer Rechner
        QCOMPARE(k->schalter(), HeatdrawAusgabe::Schalter::AndereStelle);
        k->schalte(true); // ausdrücklich übernommen
        QCOMPARE(k->schalter(), HeatdrawAusgabe::Schalter::An);
        QCOMPARE(kopie.heatdraw.eventId, b.v.heatdraw.eventId);
    }

    // Probe und echtes Turnier sind beim Dienst zwei Veranstaltungen; die alte verschwindet, auch wenn das Netz gerade
    // fehlt und das Programm dazwischen endet.
    void testschalter()
    {
        Aufbau b;
        const auto pfad = [&] { return QStringLiteral("/events/") + QString::fromStdString(b.v.heatdraw.eventId); };
        const auto weg = [&](const QString &p) { return QTest::qWaitFor([&] { return b.server.dokumente()[p].zurueckgezogen; }, 8000); };
        QString probe, echt;
        const quint16 port = b.server.port();
        {
            auto a = b.starte(b.v, b.datei());
            a->schalte({true, true, false});
            QVERIFY(b.aktuell(*a));
            probe = pfad();
            QCOMPARE(b.server.inhalt(probe)["test"], QJsonValue(true));
            a->schalte({true, false, false});
            echt = pfad();
            QVERIFY(echt != probe);
            QVERIFY(weg(probe));
            QVERIFY(b.aktuell(*a));
            QVERIFY(!b.server.inhalt(echt).contains("test"));
            b.server.schliesse();
            a->schalte({true, true, false});
            QTest::qWait(60);
        }
        QVERIFY(b.server.oeffne(port));
        auto a = b.starte(b.v, b.datei());
        a->aenderung();
        QVERIFY(weg(echt));
        QVERIFY(b.aktuell(*a));
        QTRY_VERIFY(QSettings().value(QStringLiteral("heatdraw/zurueckziehen")).toStringList().isEmpty());
        // Wer in einer Kopie probt, zieht das laufende Turnier nicht zurück.
        Veranstaltung kopie = b.v;
        auto k = b.starte(kopie, b.datei("kopie.json"));
        k->schalte({true, false, false});
        QVERIFY(b.aktuell(*k));
        QVERIFY(!b.server.dokumente()[pfad()].zurueckgezogen);
    }

    // Der Dienst legte die Probe an, bevor er das Kennzeichen kannte.
    void kennzeichenNachtraeglichAusgewertet()
    {
        Aufbau b;
        auto a = b.starte(b.v, b.datei());
        a->schalte({true, true, false});
        QVERIFY(b.aktuell(*a));
        const QString alt = QStringLiteral("/events/") + QString::fromStdString(b.v.heatdraw.eventId);
        QJsonObject ohne = b.server.inhalt(alt);
        ohne.remove("test");
        b.server.setzeDokument(alt, 1, ohne);
        b.v.titel = "Neu";
        a->aenderung();
        QVERIFY(QTest::qWaitFor([&] { return b.server.dokumente()[alt].zurueckgezogen; }, 5000));
        QVERIFY(b.aktuell(*a));
        QCOMPARE(b.server.inhalt(QStringLiteral("/events/") + QString::fromStdString(b.v.heatdraw.eventId))["test"], QJsonValue(true));
    }

    // Senden ist die Vorgabe (Wunsch des Nutzers, 2027-01-02) und lässt sich je Veranstaltung abwählen.
    void vorgabeAn()
    {
        Aufbau b;
        const std::string heute = QDate::currentDate().toString(Qt::ISODate).toStdString();
        const auto datiere = [](Veranstaltung &v, const std::string &tag) { v.datumVon = v.datumBis = v.turniere[0].datum = tag; };
        b.server.heute = QDate::currentDate();
        const auto still = [&](Veranstaltung v, bool vorgabe, bool nurGeoeffnet) {
            auto a = b.starte(v, b.datei());
            a->setzeVorgabe(vorgabe);
            nurGeoeffnet ? a->aenderung() : a->bearbeitet();
            QTest::qWait(60);
            return b.server.anfragen.empty() && !v.heatdraw.an;
        };
        datiere(b.v, heute);
        QVERIFY(still(b.v, false, false)); // Selbsttest, Demo, Prüfstände
        QVERIFY(still(b.v, true, true));   // nur angesehen
        Veranstaltung x = b.v;
        datiere(x, "2020-01-01");
        QVERIFY(still(x, true, false)); // vorbei
        x = b.v;
        x.heatdraw.fuer = "andere"; // Kopie, beim Original abgewählt
        QVERIFY(still(x, true, false));
        // Testturnier und Abwahl überstehen Speichern und Laden.
        const QString datei = b.ordner.filePath("gespeichert.json");
        x = b.v;
        x.heatdraw.fuer = x.kennung;
        QVERIFY(speichere(x, datei));
        Veranstaltung geladen;
        QVERIFY(lade(datei, geladen));
        QCOMPARE(geladen.heatdraw, x.heatdraw);
        QVERIFY(still(geladen, true, false));
        x = b.v;
        x.turniere.clear();
        QVERIFY(still(x, true, false));
        {
            x = b.v;
            auto a = b.starte(x, b.datei());
            a->setzeVorgabe(true);
            HeatdrawDialog d(*a);
            QVERIFY(d.schalter()->isChecked());
            d.schalter()->setChecked(false);
            d.accept();
            a->bearbeitet();
            QTest::qWait(60);
            QVERIFY(b.server.anfragen.empty() && !a->vorgabeGilt()); // abgewählt bleibt abgewählt
        }
        {
            x = b.v;
            x.heatdraw = {"andere", "00000000-0000-4000-8000-000000000001", true, true, true};
            auto k = b.starte(x, b.datei("kopie.json"));
            k->setzeVorgabe(true);
            k->bearbeitet();
            QVERIFY(b.aktuell(*k));
            QVERIFY(x.heatdraw.eventId != "00000000-0000-4000-8000-000000000001");
            QCOMPARE(k->wahl(), (HeatdrawAusgabe::Wahl{true, true, false}));
        }
        auto a = b.starte(b.v, b.datei());
        QSignalSpy greift(a.get(), &HeatdrawAusgabe::vorgabeGreift);
        a->setzeVorgabe(true);
        a->bearbeitet();
        QVERIFY(b.aktuell(*a));
        QCOMPARE(a->wahl(), (HeatdrawAusgabe::Wahl{true, false, false}));
        QCOMPARE(greift.size(), 1);
    }

    void fremdeKennung()
    {
        Aufbau b;
        auto a = b.starte(b.v, b.datei());
        b.v.heatdraw = {b.v.kennung, "3f0e8a52-6c1d-4f5e-9a57-2d1b7c9e4a10", false};
        b.server.fremd = QStringList{QStringLiteral("3f0e8a52-6c1d-4f5e-9a57-2d1b7c9e4a10")};
        a->schalte(true);
        QVERIFY(b.aktuell(*a));
        QVERIFY(b.v.heatdraw.eventId != "3f0e8a52-6c1d-4f5e-9a57-2d1b7c9e4a10");
    }

    void letzterStandVorDemSchliessen()
    {
        Aufbau b;
        auto a = b.starte(b.v, b.datei());
        a->schalte(true);
        QVERIFY(b.aktuell(*a));
        a->setzeRuhe(60'000);
        b.v.titel = "Schluss";
        a->aenderung();
        a->schliesseAb();
        QCOMPARE(b.server.inhalt(QStringLiteral("/events/") + QString::fromStdString(b.v.heatdraw.eventId))["name"].toString(), QStringLiteral("Schluss"));
    }

    void dialog()
    {
        Aufbau b;
        auto a = b.starte(b.v, b.datei());
        {
            HeatdrawDialog d(*a);
            QVERIFY(d.schalter()->isEnabled() && !d.schalter()->isChecked());
            QSignalSpy geprueft(&a->sender(), &HeatdrawSender::geprueft);
            d.pruefKnopf()->click();
            QVERIFY(geprueft.wait(5000));
            QVERIFY(!d.meldung()->isHidden());
            QVERIFY(a->schalter() == HeatdrawAusgabe::Schalter::Aus); // Prüfen schaltet nichts ein
            d.schalter()->setChecked(true);
            d.accept();
        }
        QVERIFY(b.aktuell(*a));
        QCOMPARE(a->wahl(), (HeatdrawAusgabe::Wahl{true, false, false})); // Offizielle und Test nur auf Wunsch
        {
            HeatdrawDialog d(*a);
            d.offizielle()->setChecked(true);
            d.test()->setChecked(true);
            d.accept();
        }
        QCOMPARE(a->wahl(), (HeatdrawAusgabe::Wahl{true, true, true}));
        QVERIFY(b.aktuell(*a));
        HeatdrawDialog d(*a);
        QVERIFY(d.schalter()->isChecked());
        QVERIFY2(d.stand()->text().contains(QStringLiteral("Zuletzt erfolgreich gesendet")), qPrintable(d.stand()->text()));
    }

    // Bau ohne Token: sichtbar, mit klarer Meldung, nicht nutzbar, keine einzige Anfrage.
    void ohneToken()
    {
        Aufbau b;
        auto a = b.starte(b.v, b.datei());
        a->sender().setzeZugang({b.server.adresse(), {}});
        HeatdrawDialog d(*a);
        QVERIFY(!d.schalter()->isEnabled() && !d.pruefKnopf()->isEnabled());
        QVERIFY2(d.stand()->text().contains(QStringLiteral("keinen Zugang")), qPrintable(d.stand()->text()));
        a->schalte(true); // etwa eine Datei, in der es schon an ist
        QTest::qWait(60);
        QCOMPARE(a->sender().stand(), HeatdrawSender::Stand::Fehler);
        QCOMPARE(b.server.anfragen.size(), std::size_t(0));
    }
};

QTEST_MAIN(TstHeatdrawausgabe)
#include "tst_heatdrawausgabe.moc"

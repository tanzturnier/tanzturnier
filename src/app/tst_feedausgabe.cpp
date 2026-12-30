// Ergebnisdaten schreiben (src/app/feedausgabe.*, feeddialog.*): Zähler über einen
// Neustart, Zähler nicht speicherbar, Kopie, belegter Ordner, Trennung der Zugänge, Versand.
#include "feeddialog.h"
#include "feed/feedempfaenger.h"
#include "fenstergroesse.h"
#include "upload/zugangsdaten.h"

#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>

using namespace tz;

namespace {

Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.kennung = "../tst-feedausgabe"; // darf nicht in einen Pfad geraten
    Starter s;
    s.id = 1;
    s.partner = {"Paul", "Probe", "", ""};
    v.starter = {s};
    Turnier t;
    t.id = 7;
    Meldung m;
    m.starterId = m.startnummer = 1;
    t.meldungen = {m};
    v.turniere = {t};
    return v;
}

QJsonObject lies(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

} // namespace

class TstFeedausgabe : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        richteFenstergroesseEin();
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(QStringLiteral("tst-feedausgabe-%1").arg(QCoreApplication::applicationPid()));
        QCoreApplication::setApplicationName(QStringLiteral("tst"));
    }
    void init() { setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>()); } // nie der Schlüsselbund des Rechners
    void cleanup() { QSettings().clear(); }

    void versionUeberNeustart()
    {
        QTemporaryDir d, zaehler;
        Veranstaltung v = veranstaltung();
        const QString datei = d.filePath(QStringLiteral("t7.entries.json"));
        QString stream;
        {
            FeedAusgabe f(v, FeedZugang::Oeffentlich);
            f.setzeZaehlerOrdner(zaehler.path());
            f.setzeRuhe(10);
            QVERIFY(!f.ausloesen()); // aus
            speichereFeedEinstellung(v, FeedZugang::Oeffentlich, {true, d.path(), true}, QString());
            QVERIFY(f.ausloesen());
            QTRY_VERIFY(f.untaetig());
            QCOMPARE(lies(datei)["version"].toInt(), 1);
            stream = lies(datei)["stream"].toString();
            v.starter[0].partner.nachname = "Neu";
            QSignalSpy geschrieben(&f, &FeedAusgabe::geschrieben);
            f.aenderung();
            QTRY_COMPARE(geschrieben.size(), 1);
            QCOMPARE(geschrieben.takeFirst().at(0).toStringList(), (QStringList{"t7.entries.json", "index.json"}));
            f.aenderung(); // nichts Neues: keine Datei
            QTRY_COMPARE(geschrieben.size(), 1);
            QVERIFY(geschrieben.takeFirst().at(0).toStringList().isEmpty());
            v.starter[0].partner.nachname = "Zuletzt";
            f.setzeRuhe(60000);
            f.aenderung();
            f.schliesseAb(); // holt Anstehendes nach
        }
        QCOMPARE(lies(datei)["version"].toInt(), 3);
        QCOMPARE(QDir(zaehler.path()).entryList(QDir::Files).size(), 1);
        QFile::remove(datei);
        FeedAusgabe f(v, FeedZugang::Oeffentlich);
        f.setzeZaehlerOrdner(zaehler.path());
        QVERIFY(f.ausloesen()); // nach dem Start der volle Satz, gleiche Fassung
        QTRY_VERIFY(f.untaetig());
        QCOMPARE(lies(datei)["version"].toInt(), 3);
        QCOMPARE(lies(datei)["stream"].toString(), stream);
    }

    // Ausgeschaltet, Ordner gelöscht, wieder eingeschaltet: der volle Satz, nicht nur Neues.
    void geleerterOrdner()
    {
        QTemporaryDir d, zaehler;
        const Veranstaltung v = veranstaltung();
        const QString ziel = d.filePath(QStringLiteral("ziel"));
        FeedAusgabe f(v, FeedZugang::Oeffentlich), regie(v, FeedZugang::Regie);
        f.setzeZaehlerOrdner(zaehler.path());
        for (int i = 0; i < 2; ++i) {
            for (bool an : {true, false}) {
                FeedDialog dlg(v, QString(), f, regie);
                dlg.setzeEingaben(FeedZugang::Oeffentlich, an, ziel);
                dlg.accept();
                QTRY_VERIFY(f.untaetig());
            }
            QCOMPARE(QDir(ziel).entryList(QDir::Files), (QStringList{"index.json", "t7.entries.json"}));
            QVERIFY(QDir(ziel).removeRecursively());
        }
    }

    // Ohne gesicherten Zähler geht nichts hinaus.
    void zaehlerNichtSpeicherbar()
    {
        QTemporaryDir d;
        const Veranstaltung v = veranstaltung();
        const QString imWeg = d.filePath(QStringLiteral("zaehler"));
        QFile x(imWeg);
        QVERIFY(x.open(QIODevice::WriteOnly));
        x.close();
        const QString ziel = d.filePath(QStringLiteral("ziel"));
        speichereFeedEinstellung(v, FeedZugang::Oeffentlich, {true, ziel, true}, QString());
        FeedAusgabe f(v, FeedZugang::Oeffentlich);
        f.setzeZaehlerOrdner(imWeg);
        QSignalSpy meldung(&f, &FeedAusgabe::meldung);
        for (int i = 0; i < 2; ++i) {
            QVERIFY(f.ausloesen());
            QTRY_VERIFY(f.untaetig());
        }
        QCOMPARE(meldung.size(), 1); // derselbe Fehler nur einmal
        QVERIFY(!f.fehler().isEmpty() && !QFile::exists(ziel));
        QVERIFY(x.remove());
        QVERIFY(f.ausloesen());
        QTRY_VERIFY(f.untaetig());
        QVERIFY(f.fehler().isEmpty() && QFile::exists(ziel + QStringLiteral("/index.json")));
        QCOMPARE(meldung.size(), 2);
    }

    void kopieHaeltAn()
    {
        QTemporaryDir d, dateien;
        const QString original = dateien.filePath(QStringLiteral("a.json")), kopie = dateien.filePath(QStringLiteral("b.json"));
        for (const QString &p : {original, kopie}) {
            QFile f(p);
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        const Veranstaltung v = veranstaltung();
        speichereFeedEinstellung(v, FeedZugang::Oeffentlich, {true, d.path(), true}, original);
        FeedAusgabe f(v, FeedZugang::Oeffentlich);
        f.setzeDatei(kopie);
        QVERIFY(f.andereDatei() && !f.ausloesen());
        f.aenderung();
        QVERIFY(f.untaetig());
    }

    // Nur senden, ohne Ordner: gleiche Fassungen wie in den Dateien, der Schlüssel steht nicht in den Einstellungen.
    void versand()
    {
        QTemporaryDir d;
        FeedEmpfaenger e("geheim-1");
        QVERIFY(e.starte(0));
        Veranstaltung v = veranstaltung();
        FeedAusgabe a(v, FeedZugang::Oeffentlich), b(v, FeedZugang::Regie);
        for (FeedAusgabe *f : {&a, &b}) {
            f->setzeZaehlerOrdner(d.filePath(QStringLiteral("z")));
            f->setzeRuhe(10);
        }
        {
            FeedDialog dlg(v, QString(), a, b);
            dlg.setzeEmpfaenger(FeedZugang::Oeffentlich, false, e.adresse(), QStringLiteral("geheim-1"), false);
            dlg.show();
            dlg.pruefKnopf(FeedZugang::Oeffentlich)->click();
            QTRY_VERIFY(dlg.meldung()->isVisible() && dlg.pruefKnopf(FeedZugang::Oeffentlich)->isEnabled());
            QCOMPARE(e.eingaenge.size(), 1u);
            e.eingaenge.clear();
            dlg.setzeEmpfaenger(FeedZugang::Oeffentlich, true, e.adresse(), QStringLiteral("geheim-1"), false);
            dlg.accept();
            QVERIFY(!dlg.isVisible());
        }
        QTRY_COMPARE(a.sender().stand(), FeedSender::Stand::Aktuell);
        QCOMPARE(e.eingaenge.size(), 1u);
        QCOMPARE(e.eingaenge[0].kennung, QStringLiteral("t7"));
        QCOMPARE(e.eingaenge[0].version, 1);
        for (const QString &k : QSettings().allKeys())
            QVERIFY2(!QSettings().value(k).toString().contains(QStringLiteral("geheim")), qPrintable(k));
        v.starter[0].partner.nachname = "Neu";
        a.aenderung();
        QTRY_COMPARE(e.eingaenge.size(), 2u);
        QCOMPARE(e.eingaenge[1].version, 2);
        // Dazu ein Ordner: derselbe Inhalt, keine neue Fassung.
        FeedEinstellung x = ladeFeedEinstellung(v, FeedZugang::Oeffentlich);
        x.an = true;
        x.ordner = d.filePath(QStringLiteral("ziel"));
        speichereFeedEinstellung(v, FeedZugang::Oeffentlich, x, QString());
        QVERIFY(a.ausloesen());
        QTRY_VERIFY(a.untaetig());
        QFile f(x.ordner + QStringLiteral("/t7.entries.json"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), e.eingaenge[1].inhalt);
        // Beim Schließen geht die letzte Änderung noch hinaus, danach nichts mehr.
        v.starter[0].partner.nachname = "Zuletzt";
        a.setzeRuhe(60000);
        a.aenderung();
        a.schliesseAb();
        QCOMPARE(e.eingaenge.size(), 3u);
        QCOMPARE(e.eingaenge[2].version, 3);
        QCOMPARE(a.sender().stand(), FeedSender::Stand::Aus);
        // Wieder geöffnet: der volle Satz.
        a.setzeRuhe(10);
        a.neueVeranstaltung(false);
        QTRY_COMPARE(e.eingaenge.size(), 4u);
        QCOMPARE(e.eingaenge[3].version, 3);
        x.senden = false;
        speichereFeedEinstellung(v, FeedZugang::Oeffentlich, x, QString());
        a.aenderung();
        QTRY_COMPARE(a.sender().stand(), FeedSender::Stand::Aus);
        QVERIFY(!b.ausloesen());
    }

    void versandImDialog()
    {
        const Veranstaltung v = veranstaltung();
        QTemporaryDir d;
        FeedAusgabe a(v, FeedZugang::Oeffentlich), b(v, FeedZugang::Regie);
        a.setzeZaehlerOrdner(d.path());
        b.setzeZaehlerOrdner(d.path());
        const auto versuche = [&](bool o, const QString &x, bool r, const QString &y, const QString &schluessel) {
            FeedDialog dlg(v, QString(), a, b);
            dlg.setzeEmpfaenger(FeedZugang::Oeffentlich, o, x, schluessel, false);
            dlg.setzeEmpfaenger(FeedZugang::Regie, r, y, schluessel, false);
            dlg.show();
            dlg.accept();
            return !dlg.isVisible();
        };
        const QString eins = QStringLiteral("https://localhost:1/a"), zwei = QStringLiteral("https://localhost:1/b"), k = QStringLiteral("k");
        QVERIFY(!versuche(true, QString(), false, QString(), k));
        QVERIFY(!versuche(true, QStringLiteral("http://grafik.example.org"), false, QString(), k));
        QVERIFY(!versuche(true, eins, false, QString(), QString())); // ohne Schlüssel
        QVERIFY(!versuche(true, eins, true, eins, k));
        QVERIFY(!versuche(true, eins, false, eins, k)); // dort liegen vielleicht noch Vorabdaten
        QVERIFY(!ladeFeedEinstellung(v, FeedZugang::Oeffentlich).senden);
        QVERIFY(versuche(true, eins, true, zwei, k));
        QVERIFY(ladeFeedEinstellung(v, FeedZugang::Regie).senden);
        QVERIFY(versuche(true, eins, true, zwei, QString())); // der gespeicherte gilt weiter
        QVERIFY(!versuche(true, eins + u'x', false, QString(), QString())); // aber nicht für eine andere Adresse
        QVERIFY(versuche(false, QStringLiteral("https://ich:geheim@example.org"), false, QString(), QString()));
        QVERIFY(ladeFeedEinstellung(v, FeedZugang::Oeffentlich).adresse.isEmpty());
    }

    // Erscheint die Fehlermeldung, bleibt die Warnung zur Regie ganz lesbar.
    void dialogWaechstMitDerMeldung()
    {
        const Veranstaltung v = veranstaltung();
        FeedAusgabe a(v, FeedZugang::Oeffentlich), b(v, FeedZugang::Regie);
        FeedDialog d(v, QString(), a, b);
        d.show();
        d.setzeEingaben(FeedZugang::Oeffentlich, true, QDir::tempPath() + QStringLiteral("/daten"));
        d.setzeEingaben(FeedZugang::Regie, true, QDir::tempPath() + QStringLiteral("/daten/regie"));
        d.accept();
        QTRY_VERIFY(d.meldung()->isVisible());
        auto *reiter = d.findChild<QTabWidget *>();
        QCOMPARE(reiter->currentIndex(), 1); // zeigt das Feld, um das es geht
        for (int i = 0; i < reiter->count(); ++i) {
            reiter->setCurrentIndex(i);
            for (const QLabel *l : d.findChildren<QLabel *>())
                if (l->isVisible())
                    QTRY_VERIFY2(l->height() >= l->heightForWidth(l->width()), qPrintable(l->text()));
        }
    }

    void dialogTrenntDieZugaenge()
    {
        QTemporaryDir d;
        Veranstaltung v = veranstaltung();
        const QString offen = d.filePath(QStringLiteral("offen")), regie = d.filePath(QStringLiteral("regie"));
        FeedAusgabe a(v, FeedZugang::Oeffentlich), b(v, FeedZugang::Regie);
        a.setzeZaehlerOrdner(d.filePath(QStringLiteral("z")));
        b.setzeZaehlerOrdner(d.filePath(QStringLiteral("z")));
        const auto versuche = [&](bool o, const QString &x, bool r, const QString &y) {
            FeedDialog dlg(v, QString(), a, b);
            dlg.setzeEingaben(FeedZugang::Oeffentlich, o, x);
            dlg.setzeEingaben(FeedZugang::Regie, r, y);
            dlg.show();
            dlg.accept();
            return !dlg.isVisible(); // geschlossen = angenommen
        };
        {
            FeedDialog dlg(v, QString(), a, b); // ab Werk beides aus
            for (const QCheckBox *k : dlg.findChildren<QCheckBox *>())
                QCOMPARE(k->isChecked(), k->text().startsWith(QStringLiteral("Einzelne")));
        }
        QVERIFY(!versuche(true, QString(), false, QString()));
        QVERIFY(!versuche(true, QStringLiteral("offen"), false, QString()));
        QVERIFY(!versuche(true, offen, true, offen));
        QVERIFY(!versuche(true, offen, true, offen + QStringLiteral("/regie")));
        QVERIFY(!versuche(true, regie + QStringLiteral("/x/../offen"), true, regie));
        QVERIFY(!versuche(false, offen, true, offen)); // auch, wenn der öffentliche gerade aus ist
        QVERIFY(!versuche(true, offen, false, offen + QStringLiteral("/regie"))); // dort liegen vielleicht noch Vorabdaten
        QVERIFY(QDir().mkpath(offen));
        const QString verweis = d.filePath(QStringLiteral("verweis"));
        if (QFile::link(offen, verweis) && QFileInfo(verweis).isDir())
            QVERIFY(!versuche(true, offen, true, verweis + QStringLiteral("/neu")));
        QVERIFY(!ladeFeedEinstellung(v, FeedZugang::Regie).an);

        QVERIFY(versuche(true, offen, true, regie));
        QTRY_VERIFY(a.untaetig() && b.untaetig());
        QCOMPARE(lies(offen + QStringLiteral("/index.json"))["access"].toString(), QStringLiteral("public"));
        QCOMPARE(lies(regie + QStringLiteral("/index.json"))["access"].toString(), QStringLiteral("director"));
        // Der Regieordner taugt später nicht als öffentlicher.
        QVERIFY(!versuche(true, regie, false, QString()));
        QVERIFY(versuche(true, offen, false, regie));
        QVERIFY(!ladeFeedEinstellung(v, FeedZugang::Regie).an && !b.ausloesen());

        // XML-Nachrichten: erst mit dem Schalter, beim Ausschalten verschwinden sie.
        Runde r;
        r.art = Rundenart::Endrunde;
        r.startnummern = {1};
        v.turniere[0].turnierart = "Latein";
        v.turniere[0].runden = {r};
        const auto mitXml = [&](bool an) {
            FeedDialog dlg(v, QString(), a, b);
            for (QCheckBox *k : dlg.findChildren<QCheckBox *>())
                if (k->text().contains(QStringLiteral("XML")))
                    k->setChecked(an);
            dlg.accept();
            return QTest::qWaitFor([&] { return a.untaetig(); }) && QFile::exists(offen + QStringLiteral("/t7.ranking.xml"));
        };
        QVERIFY(QTest::qWaitFor([&] { return a.untaetig(); }) && !QFile::exists(offen + QStringLiteral("/t7.ranking.xml")));
        QVERIFY(mitXml(true));
        QVERIFY(ladeFeedEinstellung(v, FeedZugang::Oeffentlich).xml);
        QVERIFY(!mitXml(false));
    }
};

QTEST_MAIN(TstFeedausgabe)
#include "tst_feedausgabe.moc"

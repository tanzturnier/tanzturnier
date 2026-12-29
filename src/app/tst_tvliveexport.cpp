// Automatischer TV-/Grafik-Export (src/app/tvliveexport.*) ohne Fenster:
// Korrektur, nur Geändertes, geöffnete Kopie, nicht erreichbarer Ordner, Ausschalten.
#include "app/tvliveexport.h"

#include <QCoreApplication>
#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace tz;

namespace {

Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.kennung = "tst-tvliveexport";
    for (int i = 1; i <= 2; ++i) {
        Starter s;
        s.id = i;
        s.partner = {"Paul", "Probe" + std::to_string(i), "", ""};
        v.starter.push_back(s);
        Turnier t;
        t.id = i;
        Meldung m;
        m.starterId = m.startnummer = i;
        t.meldungen = {m};
        v.turniere.push_back(t);
    }
    return v;
}

} // namespace

class TstTvLiveexport : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("tst-tvliveexport-%1").arg(QCoreApplication::applicationPid()));
        QCoreApplication::setApplicationName(QStringLiteral("tst"));
    }
    void cleanup() { QSettings().clear(); }

    void korrekturSchreibtNurGeaendertes()
    {
        QTemporaryDir d;
        Veranstaltung v = veranstaltung();
        TvLiveExport tv(v);
        tv.setzeRuhe(10);
        QVERIFY(!tv.ausloesen()); // kein Ordner
        speichereTvExportOrdner(v, d.path(), QString());
        QSignalSpy geschrieben(&tv, &TvLiveExport::geschrieben);
        QVERIFY(tv.ausloesen());
        QTRY_COMPARE(geschrieben.size(), 1);
        QVERIFY(geschrieben.takeFirst().at(0).toStringList().contains(QStringLiteral("turnier-2/starters.csv")));

        v.starter[0].partner.nachname = "Neu";
        tv.aenderung();
        QTRY_COMPARE(geschrieben.size(), 1);
        const QStringList dateien = geschrieben.takeFirst().at(0).toStringList();
        QCOMPARE(dateien, (QStringList{QStringLiteral("turnier-1/data.xml"), QStringLiteral("turnier-1/starters.csv")}));

        // Mehrere Auslöser während eines Laufs: Am Ende steht der letzte Stand.
        for (const char *name : {"Eins", "Zwei", "Drei"}) {
            v.starter[0].partner.nachname = name;
            QVERIFY(tv.ausloesen());
        }
        QTRY_VERIFY(tv.untaetig());
        QFile f(d.filePath(QStringLiteral("turnier-1/starters.csv")));
        QVERIFY(f.open(QIODevice::ReadOnly) && f.readAll().contains("Drei"));
    }

    void schliessenHoltNach()
    {
        QTemporaryDir d;
        Veranstaltung v = veranstaltung();
        TvLiveExport tv(v);
        speichereTvExportOrdner(v, d.path(), QString());
        QVERIFY(tv.ausloesen());
        v.starter[0].partner.nachname = "Zuletzt";
        tv.aenderung(); // Ruhezeit läuft noch
        tv.schliesseAb();
        QFile f(d.filePath(QStringLiteral("turnier-1/starters.csv")));
        QVERIFY(f.open(QIODevice::ReadOnly) && f.readAll().contains("Zuletzt"));
        QTRY_VERIFY(tv.untaetig());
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
        speichereTvExportOrdner(v, d.path(), original);
        TvLiveExport tv(v);
        tv.setzeDatei(kopie);
        QVERIFY(tv.andereDatei() && !tv.ausloesen());
        tv.aenderung();
        QVERIFY(tv.untaetig());
        speichereTvExportOrdner(v, d.path(), kopie); // Ordner für die Kopie neu gesetzt
        QVERIFY(tv.ausloesen());
        QTRY_VERIFY(tv.untaetig());
        QVERIFY(QFile::remove(kopie)); // Datei verschoben
        tv.setzeDatei(original);
        QVERIFY(!tv.andereDatei());
    }

    void fehlerEinmalGemeldetUndNachgeholt()
    {
        QTemporaryDir d;
        const Veranstaltung v = veranstaltung();
        const QString ziel = d.filePath(QStringLiteral("grafik"));
        QFile imWeg(ziel); // Datei statt Ordner
        QVERIFY(imWeg.open(QIODevice::WriteOnly));
        imWeg.close();
        speichereTvExportOrdner(v, ziel, QString());
        TvLiveExport tv(v);
        QSignalSpy meldung(&tv, &TvLiveExport::meldung);
        for (int i = 0; i < 2; ++i) {
            QVERIFY(tv.ausloesen());
            QTRY_VERIFY(tv.untaetig());
        }
        QCOMPARE(meldung.size(), 1);
        QVERIFY(meldung.takeFirst().at(1).toBool());
        QVERIFY(imWeg.remove());
        QVERIFY(tv.ausloesen());
        QTRY_VERIFY(tv.untaetig());
        QCOMPARE(meldung.size(), 1);
        QVERIFY(!meldung.at(0).at(1).toBool());
        QVERIFY(QFile::exists(ziel + QStringLiteral("/turnier-1/starters.csv")));
    }

    void ausschalten()
    {
        QTemporaryDir d;
        const Veranstaltung v = veranstaltung();
        speichereTvExportOrdner(v, d.path(), QString());
        QCOMPARE(tvExportOrdner(v), d.path());
        speichereTvExportOrdner(v, QString(), QString());
        QVERIFY(tvExportOrdner(v).isEmpty());
        TvLiveExport tv(v);
        tv.aenderung();
        QVERIFY(tv.untaetig() && !tv.ausloesen());
    }
};

QTEST_GUILESS_MAIN(TstTvLiveexport)
#include "tst_tvliveexport.moc"

// Automatischer Webseiten-Export (src/app/liveexport.*) ohne Fenster und Netz:
// zurückgenommenes Ergebnis, geöffnete Kopie einer Veranstaltungsdatei,
// Änderungen, während der Arbeits-Thread noch rechnet.
#include "app/liveexport.h"
#include "kern/regelfassung.h"

#include <QCoreApplication>
#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

// Aus seiten.cpp, das hier sonst die ganze Oberfläche nachzöge.
namespace tz {
QString anzeigeTitel(const Turnier &t, int) { return QString::fromStdString(t.titel); }
}

using namespace tz;

namespace {

Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.kennung = "tst-liveexport";
    v.titel = "Testpokal";
    v.regelwerk.tso = "2027";
    for (int i = 1; i <= 3; ++i) {
        Starter s;
        s.id = i;
        s.partner = {"Paul" + std::to_string(i), "Probe" + std::to_string(i), "", ""};
        s.partnerin = {"Paula" + std::to_string(i), "Muster", "", ""};
        v.starter.push_back(s);
        v.wertungsrichter.push_back({i, std::string(1, char('A' + i - 1)), "WR " + std::to_string(i), {}, ""});
    }
    Turnier t;
    t.id = 1;
    t.titel = "Hgr. C Standard";
    t.taenze = {"Tango"};
    t.wertungsrichterIds = {1, 2, 3};
    Runde er;
    er.art = Rundenart::Endrunde;
    er.startnummern = {1, 2, 3};
    er.wertungen = {{{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}};
    er.erfassteZettel = {1, 2, 3};
    t.runden = {er};
    for (int i = 1; i <= 3; ++i) {
        Meldung m;
        m.starterId = m.startnummer = i;
        t.meldungen.push_back(m);
    }
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    v.turniere = {t};
    return v;
}

} // namespace

class TstLiveexport : public QObject
{
    Q_OBJECT

    QByteArray uebersicht(const QTemporaryDir &d) const
    {
        QFile f(d.filePath(QStringLiteral("index.html")));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("tst-liveexport-%1").arg(QCoreApplication::applicationPid()));
        QCoreApplication::setApplicationName(QStringLiteral("tst"));
    }
    void cleanup() { QSettings().clear(); }

    // „Turnier abschließen“ und gleich wieder geöffnet: Die Seiten sind danach
    // wieder wie beim letzten Abgleich, im Zielordner liegt aber der Sieger.
    void zurueckgenommenesErgebnis()
    {
        QTemporaryDir d;
        Veranstaltung v = veranstaltung();
        ExportEinstellungen e;
        e.ordner = d.path();
        e.live = true;
        speichereExportEinstellungen(v, e);
        LiveExport live(v);
        const auto fertig = [&] { return QTest::qWaitFor([&] { return live.untaetig(); }, 10000); };
        QVERIFY(live.aktualisiere(true) && fertig());
        {
            QSignalSpy gestartet(&live, &LiveExport::gestartet);
            QVERIFY(live.aktualisiere(true) && !live.laeuft() && fertig()); // nichts geändert: nur verglichen
            QCOMPARE(gestartet.size(), 0);
        }
        QVERIFY(!uebersicht(d).contains("Probe1"));
        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QVERIFY(live.ausloesen(1) && fertig());
        QVERIFY(uebersicht(d).contains("Probe1"));
        v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        QVERIFY(live.aktualisiere(true) && fertig());
        QVERIFY(!uebersicht(d).contains("Probe1"));
    }

    // Während des Vergleichs ändert sich das Modell und danach wieder zurück:
    // Es geht der verglichene Stand hinaus, und am Ende stimmt der Zielordner.
    void aenderungWaehrendDesVergleichs()
    {
        QTemporaryDir d;
        Veranstaltung v = veranstaltung();
        ExportEinstellungen e;
        e.ordner = d.path();
        e.live = true;
        speichereExportEinstellungen(v, e);
        LiveExport live(v);
        const auto fertig = [&] { return QTest::qWaitFor([&] { return live.untaetig(); }, 10000); };
        QVERIFY(live.aktualisiere(true));
        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QVERIFY(fertig());
        QVERIFY(!uebersicht(d).isEmpty() && !uebersicht(d).contains("Probe1"));
        QVERIFY(live.aktualisiere(true) && fertig());
        QVERIFY(uebersicht(d).contains("Probe1"));
        QVERIFY(live.aktualisiere(true));
        v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        QVERIFY(live.ausloesen(1)); // vorgemerkt, läuft nach dem Vergleich
        QVERIFY(fertig());
        QVERIFY(!uebersicht(d).contains("Probe1"));
    }

    // Ausschalten, Abbrechen, Pause und Wechsel der Veranstaltung während des
    // Vergleichs: Danach darf nichts mehr geschrieben werden.
    void vergleichVerfaellt()
    {
        QTemporaryDir d;
        Veranstaltung v = veranstaltung();
        ExportEinstellungen e;
        e.ordner = d.path();
        e.live = true;
        speichereExportEinstellungen(v, e);
        LiveExport live(v);
        QSignalSpy gestartet(&live, &LiveExport::gestartet);
        const auto fertig = [&] { return QTest::qWaitFor([&] { return live.untaetig(); }, 10000); };
        QVERIFY(live.aktualisiere(true));
        live.verwirf();
        QVERIFY(fertig());
        QVERIFY(live.aktualisiere(true));
        live.abbrechen();
        QVERIFY(fertig());
        QVERIFY(live.aktualisiere(true));
        v.kennung = "tst-andere";
        QVERIFY(fertig());
        v.kennung = "tst-liveexport";
        QVERIFY(live.aktualisiere(true));
        e.live = false;
        speichereExportEinstellungen(v, e);
        QVERIFY(fertig());
        QCOMPARE(gestartet.size(), 0);
        QVERIFY(uebersicht(d).isEmpty());
        e.live = true;
        speichereExportEinstellungen(v, e);
        QVERIFY(live.aktualisiere(true));
        live.pausiere(true);
        live.warte();
        QTest::qWait(50);
        QVERIFY(gestartet.isEmpty() && !live.untaetig()); // vorgemerkt
        live.pausiere(false);
        QVERIFY(fertig());
        QCOMPARE(gestartet.size(), 1);
        QVERIFY(!uebersicht(d).isEmpty());
        // Schließen holt eine anstehende Änderung nach.
        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        live.aenderung();
        QVERIFY(!live.schliesseAb(nullptr) && live.untaetig());
        QVERIFY(uebersicht(d).contains("Probe1"));
    }

    // Eigene Regelwerke werden neu eingelesen, während Seiten entstehen.
    void regelwerkeWaehrendDesExports()
    {
        QTemporaryDir d;
        Veranstaltung v = veranstaltung();
        v.regelwerk.tso = "eigene";
        const auto eigenes = [] {
            Regelwerk r;
            r.verband = "DTV";
            r.fassung = "eigene";
            r.anzeigename = "Eigenes Regelwerk";
            r.herkunft = Regelherkunft::Eigen;
            return r;
        };
        QVERIFY(registriereRegelwerk(eigenes()));
        ExportEinstellungen e;
        e.ordner = d.path();
        e.live = true;
        speichereExportEinstellungen(v, e);
        LiveExport live(v);
        for (int i = 0; i < 30; ++i) {
            v.turniere[0].titel = "Lauf " + std::to_string(i);
            QVERIFY(live.aktualisiere(true));
            while (!live.untaetig()) {
                const Regelkatalogaenderung aenderung;
                entferneRegelwerke(Regelherkunft::Eigen);
                QVERIFY(registriereRegelwerk(eigenes()));
                QCoreApplication::processEvents();
            }
            QVERIFY(uebersicht(d).contains("Lauf " + QByteArray::number(i)));
        }
        entferneRegelwerke(Regelherkunft::Eigen);
    }

    void kopieHaeltAn()
    {
        QTemporaryDir d, dateien;
        const QString original = dateien.filePath(QStringLiteral("a.json")), kopie = dateien.filePath(QStringLiteral("b.json"));
        for (const QString &p : {original, kopie}) {
            QFile f(p);
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        Veranstaltung v = veranstaltung();
        ExportEinstellungen e;
        e.ordner = d.path();
        e.live = true;
        speichereExportEinstellungen(v, e);
        {
            LiveExport live(v);
            live.setzeDatei(original);
            QVERIFY(!live.andereDatei() && live.aktualisiere(true));
            QVERIFY(QTest::qWaitFor([&] { return live.untaetig(); }, 10000));
        }
        LiveExport live(v);
        live.setzeDatei(kopie);
        QCOMPARE(live.bisherigeDatei(), original);
        QVERIFY(!live.aktualisiere(true) && !live.ausloesen(1));
        live.uebernimmDatei();
        QVERIFY(live.aktualisiere(true));
        QVERIFY(QTest::qWaitFor([&] { return live.untaetig(); }, 10000));
        // Original verschoben: Dann ist die geöffnete Datei die richtige.
        QVERIFY(QFile::remove(kopie));
        LiveExport danach(v);
        danach.setzeDatei(original);
        QVERIFY(!danach.andereDatei());
    }
};

QTEST_MAIN(TstLiveexport)
#include "tst_liveexport.moc"

// Prüft den TV-/Grafik-Export (src/tvexport): Dateinamen, feste Kopfzeilen im
// Format der Sendergrafik, CSV-Maskierung, Ländernamen und das Schreiben auf die Platte.
#include "tvexport/tvexport.h"

#include "kern/modell.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace tz;

namespace {

// Kleine Veranstaltung: ein Turnier mit zwei gemeldeten Paaren. Ein Name trägt
// ein Komma (für die CSV-Maskierung), ein Paar die Nation "GER".
Veranstaltung beispiel()
{
    Veranstaltung v;
    v.titel = "Beispiel";

    Starter a;
    a.id = 1;
    a.art = StarterArt::Paar;
    a.partner = {"Max", "von Test, Jr.", "", ""};
    a.partnerin = {"Erika", "Musterfrau", "", ""};
    a.verein = {"TSC Beispiel", "TBW", "GER"};

    Starter b;
    b.id = 2;
    b.art = StarterArt::Paar;
    b.partner = {"John", "Doe", "", ""};
    b.partnerin = {"Jane", "Doe", "", ""};
    b.verein = {"Dance Club", "", "USA"};

    v.starter = {a, b};

    Turnier t;
    t.id = 1;
    t.titel = "Hgr. S Standard";
    t.taenze = {"LW", "TG", "WW", "SF", "QS"};
    Meldung m1;
    m1.starterId = 1;
    m1.startnummer = 11;
    Meldung m2;
    m2.starterId = 2;
    m2.startnummer = 12;
    t.meldungen = {m1, m2};
    v.turniere = {t};
    return v;
}

QString ersteZeile(const QByteArray &inhalt)
{
    return QString::fromUtf8(inhalt).section(u'\n', 0, 0);
}

} // namespace

class TstTvExport : public QObject {
    Q_OBJECT
private slots:
    void dateienUndKoepfe();
    void maskierungUndLand();
    void schreibenAufPlatte();
    void laendernamen();
};

void TstTvExport::dateienUndKoepfe()
{
    const Veranstaltung v = beispiel();
    const TvExportPlan plan = planeTvExport(v, QStringLiteral("/ziel"));
    QVERIFY(plan.fehler.isEmpty());

    // Erwartete Dateien je Turnier.
    QVERIFY(plan.dateien.count(QStringLiteral("turnier-1/starters.csv")) == 1);
    QVERIFY(plan.dateien.count(QStringLiteral("turnier-1/overall/data.csv")) == 1);
    QVERIFY(plan.dateien.count(QStringLiteral("turnier-1/data.xml")) == 1);

    // Feste Kopfzeilen im Format der Sendergrafik.
    QCOMPARE(ersteZeile(plan.dateien.at(QStringLiteral("turnier-1/starters.csv"))),
             QStringLiteral("start number,name,country"));
    QCOMPARE(ersteZeile(plan.dateien.at(QStringLiteral("turnier-1/overall/data.csv"))),
             QStringLiteral("start number,rank,name,country,score"));
}

void TstTvExport::maskierungUndLand()
{
    const Veranstaltung v = beispiel();
    const TvExportPlan plan = planeTvExport(v, QStringLiteral("/ziel"));
    const QString starter = QString::fromUtf8(plan.dateien.at(QStringLiteral("turnier-1/starters.csv")));

    // Komma im Namen → Feld in Anführungszeichen; Nation als voller Name.
    QVERIFY(starter.contains(QStringLiteral("\"Max von Test, Jr. / Erika Musterfrau\"")));
    QVERIFY(starter.contains(QStringLiteral(",Germany")));
    QVERIFY(starter.contains(QStringLiteral("John Doe / Jane Doe")));
    QVERIFY(starter.contains(QStringLiteral(",USA")));
}

void TstTvExport::schreibenAufPlatte()
{
    const Veranstaltung v = beispiel();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const TvExportErgebnis erg = exportiereTv(v, dir.path());
    QVERIFY2(erg.ok, erg.fehler.join(QStringLiteral("; ")).toUtf8());
    QVERIFY(erg.dateien.contains(QStringLiteral("turnier-1/starters.csv")));

    QFile f(dir.filePath(QStringLiteral("turnier-1/starters.csv")));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(ersteZeile(f.readAll()), QStringLiteral("start number,name,country"));
}

void TstTvExport::laendernamen()
{
    QCOMPARE(landName(QStringLiteral("GER")), QStringLiteral("Germany"));
    QCOMPARE(landName(QStringLiteral("ITA")), QStringLiteral("Italy"));
    QCOMPARE(landName(QStringLiteral("XXX")), QStringLiteral("XXX")); // unbekannt: Code bleibt
    QCOMPARE(landName(QString()), QString());
}

QTEST_GUILESS_MAIN(TstTvExport)
#include "tst_tvexport.moc"

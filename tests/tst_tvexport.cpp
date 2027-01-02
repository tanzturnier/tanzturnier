// Prüft den TV-/Grafik-Export (src/tvexport): Dateinamen, feste Kopfzeilen im
// Format der Sendergrafik, CSV-Maskierung, Ländernamen und das Schreiben auf die Platte.
#include "tvexport/tvexport.h"

#include "kern/ajs.h"
#include "kern/freigabe.h"
#include "kern/modell.h"
#include "testregelwerk.h"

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

// Vorrunde mit fünf Paaren (1–5), Endrunde mit den drei besten. Alle Wertungen
// liegen vor, das Turnier läuft noch: Platz 1 hat Nr. 3, dann 1, dann 2.
Veranstaltung gewertet()
{
    Veranstaltung v;
    v.titel = "Beispiel";
    v.regelwerk.tso = "2027";
    for (int i = 1; i <= 3; ++i)
        v.wertungsrichter.push_back({i, std::string(1, char('A' + i - 1)), "WR " + std::to_string(i), {}, ""});
    Turnier t;
    t.id = 1;
    t.titel = "Hgr. C Standard";
    t.taenze = {"Tango"};
    t.wertungsrichterIds = {1, 2, 3};
    for (int i = 1; i <= 5; ++i) {
        Starter s;
        s.id = i;
        s.partner = {"Paul" + std::to_string(i), "Probe", "", ""};
        s.partnerin = {"Paula" + std::to_string(i), "Muster", "", ""};
        s.verein.nation = "GER";
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = i;
        t.meldungen.push_back(m);
    }
    Runde vr;
    vr.art = Rundenart::Vorrunde;
    vr.startnummern = {1, 2, 3, 4, 5};
    vr.zuQualifizieren = vr.schnitt = 3;
    vr.wertungen = {{{1, 1, 1}, {1, 1, 1}, {1, 1, 0}, {0, 0, 1}, {0, 0, 0}}};
    vr.erfassteZettel = {1, 2, 3};
    Runde er;
    er.art = Rundenart::Endrunde;
    er.startnummern = {1, 2, 3};
    er.wertungen = {{{2, 2, 2}, {3, 3, 3}, {1, 1, 1}}};
    er.erfassteZettel = {1, 2, 3};
    t.runden = {vr, er};
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    v.turniere = {t};
    return v;
}

QString inhalt(const TvExportPlan &p, const char *name)
{
    const auto it = p.dateien.find(QStringLiteral("turnier-1/") + QLatin1String(name));
    return it == p.dateien.end() ? QString() : QString::fromUtf8(it->second);
}

// Platz und score je Startnummer aus data.csv/results.csv: "3:1.:…" → {3, "1|2.00"}.
QMap<int, QString> stand(const QString &csv)
{
    QMap<int, QString> m;
    const QStringList zeilen = csv.split(u'\n', Qt::SkipEmptyParts);
    for (const QString &z : zeilen.mid(1)) {
        const QStringList f = z.split(u',');
        m.insert(f.value(0).toInt(), f.value(1) + u'|' + f.value(4));
    }
    return m;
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
    void disqualifikationAlsFeld();
    void schreibenAufPlatte();
    void laendernamen();
    void endergebnisErstNachAbschluss();
    void wiederGeoeffnetLoeschtErgebnis();
    void disqualifikationInDerOffenenRunde();
    void hoffnungsrundeNenntNiemandAusgeschieden();
    void zwischenstandWaehrendDerPruefung();
    void absoluteWertungInPunkten();
    void absoluteWertungInKreuzen();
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
             QStringLiteral("start number,rank,name,country,score,disqualified"));
}

// R2-AG-5: Disqualifikation als eigenes Feld, nicht nur am fehlenden Platz.
void TstTvExport::disqualifikationAlsFeld()
{
    Veranstaltung v = gewertet();
    v.turniere[0].runden.back().ausfaelle.push_back({5, 0, Ausfallart::Disqualifikation, false, "Test"});
    const TvExportPlan plan = planeTvExport(v, QStringLiteral("/ziel"));
    const QString alle = QString::fromUtf8(plan.dateien.at(QStringLiteral("turnier-1/overall/data.csv")));
    QVERIFY2(alle.startsWith(QStringLiteral("start number,rank,name,country,score,disqualified")) && alle.contains(QStringLiteral(",D\n")),
             qPrintable(alle));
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

    // Abgemeldete fehlen in der Starterdatei.
    Veranstaltung ab = v;
    ab.turniere[0].meldungen[1].status = Meldestatus::Abgemeldet;
    const QString rest = QString::fromUtf8(planeTvExport(ab, QStringLiteral("/ziel")).dateien.at(QStringLiteral("turnier-1/starters.csv")));
    QVERIFY(rest.contains(QStringLiteral("Erika Musterfrau")) && !rest.contains(QStringLiteral("Jane Doe")));

    // R2-DTV-1: Rangliste vor dem Start: Nummernfeld leer, in CSV und XML.
    Veranstaltung w = v;
    w.turniere[0].turnierform = "RLT";
    w.turniere[0].runden.clear();
    const TvExportPlan d = planeTvExport(w, QStringLiteral("/ziel"));
    const QStringList zeilen = QString::fromUtf8(d.dateien.at(QStringLiteral("turnier-1/starters.csv"))).split(u'\n', Qt::SkipEmptyParts);
    for (const QString &z : zeilen.mid(1))
        QVERIFY2(z.startsWith(u','), qPrintable(z));
    QVERIFY(QString::fromUtf8(d.dateien.at(QStringLiteral("turnier-1/data.xml"))).contains(QStringLiteral("Number=\"\"/>")));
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

// Die gewertete Endrunde darf bis „Turnier abschließen“ in keiner Datei zu sehen
// sein: Alles sieht aus wie vor der ersten Wertung.
void TstTvExport::endergebnisErstNachAbschluss()
{
    Veranstaltung v = gewertet();
    const TvExportPlan fertig = planeTvExport(v, QStringLiteral("/ziel"));
    const QMap<int, QString> erwartet{{1, "|"}, {2, "|"}, {3, "|"}, {4, "4|1.00"}, {5, "5|0.00"}};
    QCOMPARE(stand(inhalt(fertig, "overall/data.csv")), erwartet);
    QCOMPARE(stand(inhalt(fertig, "current/data.csv")), (QMap<int, QString>{{1, "|"}, {2, "|"}, {3, "|"}}));
    QVERIFY(inhalt(fertig, "final/results.csv").isEmpty());

    Veranstaltung vorher = v;
    vorher.turniere[0].runden[1].wertungen = {{{0, 0, 0}, {0, 0, 0}, {0, 0, 0}}};
    vorher.turniere[0].runden[1].erfassteZettel.clear();
    QVERIFY(planeTvExport(vorher, QStringLiteral("/ziel")).dateien == fertig.dateien); // auch die Reihenfolge

    schliesseTurnierAb(v.turniere[0], "2027-03-13T18:00");
    const TvExportPlan ende = planeTvExport(v, QStringLiteral("/ziel"));
    QCOMPARE(stand(inhalt(ende, "final/results.csv")), (QMap<int, QString>{{3, "1|1.00"}, {1, "2|2.00"}, {2, "3|3.00"}}));
    QVERIFY(stand(inhalt(ende, "overall/data.csv")).value(3).startsWith(u'1'));
}

void TstTvExport::wiederGeoeffnetLoeschtErgebnis()
{
    Veranstaltung v = gewertet();
    QTemporaryDir dir;
    const QString ergebnis = dir.filePath(QStringLiteral("turnier-1/final/results.csv"));
    const QString fremd = dir.filePath(QStringLiteral("turnier-1/final/eigenes.txt"));
    schliesseTurnierAb(v.turniere[0], "2027-03-13T18:00");
    QVERIFY(exportiereTv(v, dir.path()).ok);
    QVERIFY(QFile::exists(ergebnis));
    QFile f(fremd);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.close();

    oeffneTurnierWieder(v.turniere[0], "2027-03-13T18:05", "Korrektur");
    QVERIFY(exportiereTv(v, dir.path()).ok);
    QVERIFY(!QFile::exists(ergebnis));
    QVERIFY(QFile::exists(fremd));

    // Alle Runden zurückgenommen: auch der aktuelle Stand gilt nicht mehr.
    v.turniere[0].runden.clear();
    QVERIFY(exportiereTv(v, dir.path()).ok);
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("turnier-1/current/data.csv"))));
    QVERIFY(QFile::exists(dir.filePath(QStringLiteral("turnier-1/starters.csv"))));
}

// Noch nicht angesagt: Das Paar steht da wie die anderen der offenen Runde.
void TstTvExport::disqualifikationInDerOffenenRunde()
{
    Veranstaltung v = gewertet();
    const auto vorher = planeTvExport(v, QStringLiteral("/ziel")).dateien;
    Rundenausfall a;
    a.startnummer = 1;
    a.art = Ausfallart::Disqualifikation;
    v.turniere[0].runden[1].ausfaelle = {a};
    QVERIFY(planeTvExport(v, QStringLiteral("/ziel")).dateien == vorher);
}

// Steht erst die Hoffnungsrunde, tanzen darin nur die Schwächeren. Die Besten
// sind nicht ausgeschieden.
void TstTvExport::hoffnungsrundeNenntNiemandAusgeschieden()
{
    Veranstaltung v = gewertet();
    Runde &zweite = v.turniere[0].runden[1];
    zweite = {};
    zweite.art = Rundenart::Zwischenrunde;
    zweite.startnummern = {4, 5};
    zweite.zuQualifizieren = 1;
    QVERIFY(folgerundeOhneBeste(v.turniere[0], 0));
    // Ohne die Angabe der direkt Qualifizierten (Import) passt das Feld nicht zu den Wertungen: Die Runde bleibt zurück (R4-MP-1).
    const TvExportPlan import = planeTvExport(v, QStringLiteral("/ziel"));
    const QMap<int, QString> alle{{1, "|"}, {2, "|"}, {3, "|"}, {4, "|"}, {5, "|"}};
    QCOMPARE(stand(inhalt(import, "overall/data.csv")), alle);
    QCOMPARE(stand(inhalt(import, "current/data.csv")), alle);
    zweite.direktWeiter = {1, 2, 3}; // so legt das Programm sie an
    const TvExportPlan p = planeTvExport(v, QStringLiteral("/ziel"));
    QCOMPARE(stand(inhalt(p, "overall/data.csv")), (QMap<int, QString>{{1, "|"}, {2, "|"}, {3, "|"}, {4, "|"}, {5, "|"}}));
    QCOMPARE(stand(inhalt(p, "current/data.csv")), (QMap<int, QString>{{4, "|"}, {5, "|"}}));
    QCOMPARE(nochImTurnier(v.turniere[0], 0), (std::vector<int>{1, 2, 3, 4, 5})); // jede Nummer einmal
}

// AJS 24 zählt Kreuze: score nennt ihre Zahl, nicht Tausendstel davon.
void TstTvExport::absoluteWertungInKreuzen()
{
    Veranstaltung v = gewertet();
    Turnier &t = v.turniere[0];
    Runde &vr = t.runden[0];
    t.wertungsrichterIds = {1, 2, 3};
    vr.verfahren = Wertungsverfahren::Ajs;
    vr.wertungen.clear();
    vr.zuQualifizieren = 3;
    vr.ajs = {};
    vr.ajs.regeln = ajs24Regeln();
    vr.ajs.kriterien = 1;
    vr.ajs.gruppen = {{1, 2, 3}};
    // Je Wertungsrichter 1 bis 5; der dritte zieht Nr. 4 der Nr. 3 vor.
    const int werte[3][5] = {{90, 89, 88, 80, 70}, {90, 89, 88, 80, 70}, {90, 89, 80, 88, 70}};
    for (int id = 1; id <= 3; ++id)
        for (int nr = 1; nr <= 5; ++nr)
            setzeAjsWerte(vr.ajs, 0, nr, id, {10 * werte[id - 1][nr - 1]});
    const AjsAuswertung e = werteAjsRunde(t, vr);
    QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
    const auto s = stand(inhalt(planeTvExport(v, QStringLiteral("/ziel")), "overall/data.csv"));
    QCOMPARE(s.value(4), QStringLiteral("4|1.00"));
    QCOMPARE(s.value(5), QStringLiteral("5|0.00"));
}

// Der Rangschlüssel hält Tausendstel, score nennt Punkte.
// R4-MP-1: Eine Korrektur der Vorrunde ändert, wer in die Endrunde gehört. Bis das geklärt ist, gehen weder Plätze
// noch Ausgeschiedene noch das Feld der Endrunde an die Sendegrafik.
void TstTvExport::zwischenstandWaehrendDerPruefung()
{
    for (const bool fertig : {false, true}) {
        Veranstaltung v = gewertet();
        Turnier &t = v.turniere.front();
        t.runden[0].beendet = "2026-10-04T12:00:00";
        t.ablauf.zustand = fertig ? Ablaufzustand::Abgeschlossen : Ablaufzustand::Laeuft;
        t.runden[0].auslosung.gruppen = {{{1, 2, 3, 4, 5}}};
        t.runden[1].auslosung.gruppen = {{{1, 2, 3}}};
        TvExportOptionen o;
        o.xml = true;
        const auto plan = [&] { return planeTvExport(v, QStringLiteral("/ziel"), o); };
        const auto plaetze = [](const QString &csv) {
            int n = 0;
            for (const QString &x : stand(csv))
                n += !x.startsWith(u'|');
            return n;
        };
        // Ohne Widerspruch stehen Plätze da, sonst prüfte der Test nichts.
        QVERIFY(plaetze(inhalt(plan(), "overall/data.csv")) > 0);
        QCOMPARE(stand(inhalt(plan(), "current/data.csv")).size(), 3);
        t.runden[0].wertungen = {{{1, 1, 1}, {1, 1, 1}, {0, 0, 0}, {1, 1, 1}, {0, 0, 0}}}; // Nr. 4 statt Nr. 3
        const TvExportPlan p = plan();
        QCOMPARE(stand(inhalt(p, "overall/data.csv")).size(), 5);
        QCOMPARE(plaetze(inhalt(p, "overall/data.csv")), 0);
        QCOMPARE(plaetze(inhalt(p, "current/data.csv")), 0);
        QCOMPARE(stand(inhalt(p, "current/data.csv")).size(), 5); // nicht das alte Feld der Endrunde
        QVERIFY(inhalt(p, "data.xml").contains(QStringLiteral("Couples=\"1 2 3 4 5\"")));
        QVERIFY(inhalt(p, "final/results.csv").isEmpty());
        QVERIFY(p.veraltet.contains(QStringLiteral("turnier-1/final/results.csv")));
    }
}

void TstTvExport::absoluteWertungInPunkten()
{
    Veranstaltung v = gewertet();
    Turnier &t = v.turniere[0];
    Runde &vr = t.runden[0];
    const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
    QVERIFY(wdsf && wdsf->regeln.ajs.vorhanden);
    t.wertungsrichterIds = {1, 2, 3, 4, 5, 6, 7, 8};
    vr.verfahren = Wertungsverfahren::Ajs;
    vr.wertungen.clear();
    vr.ajs.regeln = wdsf->regeln.ajs;
    vr.ajs.toleranz = 120;
    vr.ajs.gruppen = {{1, 2, 3, 4}, {5, 6, 7, 8}};
    for (int nr = 1; nr <= 5; ++nr)
        for (int id = 1; id <= 8; ++id)
            setzeAjsWertung(vr.ajs, 0, nr, id, 900 - 50 * nr);
    const AjsAuswertung e = werteAjsRunde(t, vr);
    QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
    QCOMPARE(stand(inhalt(planeTvExport(v, QStringLiteral("/ziel")), "overall/data.csv")).value(4),
             QStringLiteral("4|%1").arg(e.paare[3].gesamt / 1000.0, 0, 'f', 2));
}

QTEST_GUILESS_MAIN(TstTvExport)
#include "tst_tvexport.moc"

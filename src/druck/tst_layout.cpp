// Designer-Layouts für Urkunden und Startnummern: Speichern/Laden (Datei und
// Vorlage), alte Dateien ohne Layout, Standardlayout = feste Ausgabe,
// Platzhalter (ein Durchgang), Drucksprache, Zeichnen ins PDF.
#include "testregelwerk.h"
#include "daten/layoutdatei.h"
#include "daten/speicher.h"
#include "druck/druck.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPainter>
#include <QPdfWriter>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <cmath>

using namespace tz;

namespace {

void meldePaar(Veranstaltung &v, Turnier &t, int nr, const char *a, const char *b, const char *c, const char *d,
               const std::string &verein)
{
    Starter s;
    s.id = static_cast<int>(v.starter.size()) + 1;
    s.partner = {a, b, {}, {}};
    s.partnerin = {c, d, {}, {}};
    s.verein.name = verein;
    s.globaleNummer = nr;
    v.starter.push_back(s);
    Meldung m;
    m.starterId = s.id;
    m.startnummer = nr;
    m.anwesenheit = Anwesenheit::Anwesend;
    t.meldungen.push_back(m);
}

// Ein Turnier mit gewerteter Endrunde (6 Paare, 3 WR, 2 Tänze, alle einig).
Veranstaltung beispiel(bool mitTurnierleiter = true)
{
    Veranstaltung v;
    v.titel = "Frühjahrspokal Musterstadt";
    v.datumVon = "2026-12-19";
    v.datumBis = "2026-12-19";
    v.turnierstaette = {"Stadthalle", "Weg 1", "12345", "Musterstadt"};
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = "Hgr.";
    t.startklasse = "D";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Quickstep"};
    for (int k = 0; k < 3; ++k) {
        Wertungsrichter w;
        w.id = k + 1;
        w.kennung = std::string(1, char('A' + k));
        w.name = "WR " + std::to_string(k + 1);
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(w.id);
    }
    if (mitTurnierleiter) {
        Funktionaer f;
        f.id = 1;
        f.name = "Toni Leiter";
        v.funktionaere.push_back(f);
        t.rollen.turnierleiterId = 1;
    }
    meldePaar(v, t, 11, "Jürgen", "Müller", "Käthe", "Böhm", "TSC Grün-Weiß");
    meldePaar(v, t, 12, "Sören", "Größler", "Anne", "Jäger", "{platz}"); // Daten wie ein Platzhalter
    meldePaar(v, t, 13, "Matthäus", "Schön", "Zoë", "Könnecke", "");    // ohne Verein
    meldePaar(v, t, 14, "Uwe", "Ölmann", "Hülya", "Dörfler", "TSK Nord");
    meldePaar(v, t, 15, "Bärbel", "Kühn", "Jörg", "Weißhaupt", "TC Gößnitz");
    meldePaar(v, t, 16, "Lukas", "Brünner", "Mia", "Säger", "TSA Süd");
    Runde r;
    r.art = Rundenart::Endrunde;
    for (const auto &m : t.meldungen)
        r.startnummern.push_back(m.startnummer);
    r.wertungen.assign(2, std::vector<std::vector<int>>(6, std::vector<int>(3)));
    for (int d = 0; d < 2; ++d)
        for (int i = 0; i < 6; ++i)
            for (int k = 0; k < 3; ++k)
                r.wertungen[d][i][k] = i + 1;
    t.runden.push_back(r);
    v.turniere.push_back(t);
    return v;
}

bool gleich(double a, double b) { return std::abs(a - b) < 1e-9; }

// Strukturvergleich der freien Seiten; leer = gleich, sonst die erste Abweichung.
QString vergleiche(const Dokument &a, const Dokument &b)
{
    if (!a.fehler.isEmpty() || !b.fehler.isEmpty())
        return QStringLiteral("Fehler: %1 / %2").arg(a.fehler, b.fehler);
    if (a.freieSeiten.size() != b.freieSeiten.size())
        return QStringLiteral("Seiten %1 / %2").arg(a.freieSeiten.size()).arg(b.freieSeiten.size());
    for (int i = 0; i < a.freieSeiten.size(); ++i) {
        const FreieSeite &x = a.freieSeiten[i], &y = b.freieSeiten[i];
        if (x.bildPfad != y.bildPfad || x.bildDaten != y.bildDaten)
            return QStringLiteral("Seite %1: Hintergrund").arg(i);
        if (x.felder.size() != y.felder.size())
            return QStringLiteral("Seite %1: %2 / %3 Felder").arg(i).arg(x.felder.size()).arg(y.felder.size());
        for (int k = 0; k < x.felder.size(); ++k) {
            const FreiesFeld &f = x.felder[k], &g = y.felder[k];
            const bool ok = gleich(f.x, g.x) && gleich(f.y, g.y) && gleich(f.b, g.b) && gleich(f.h, g.h)
                            && f.text == g.text && gleich(f.punkt, g.punkt) && f.fett == g.fett
                            && f.ausrichtung == g.ausrichtung && f.linie == g.linie && f.rahmen == g.rahmen
                            && f.schrift == g.schrift && f.kursiv == g.kursiv && f.farbe == g.farbe
                            && gleich(f.strichMm, g.strichMm) && f.strecke == g.strecke && f.bild == g.bild;
            if (!ok)
                return QStringLiteral("Seite %1, Feld %2: „%3“ (%4, %5, %6, %7) / „%8“ (%9, %10, %11, %12)")
                    .arg(i)
                    .arg(k)
                    .arg(f.text)
                    .arg(f.x)
                    .arg(f.y)
                    .arg(f.b)
                    .arg(f.h)
                    .arg(g.text)
                    .arg(g.x)
                    .arg(g.y)
                    .arg(g.b)
                    .arg(g.h);
        }
    }
    return {};
}

QStringList alleTexte(const Dokument &d)
{
    QStringList t;
    for (const FreieSeite &s : d.freieSeiten)
        for (const FreiesFeld &f : s.felder)
            if (!f.text.isEmpty())
                t << f.text;
    return t;
}

// Kleines Testbild als Datei.
QString testbild(const QTemporaryDir &dir, const QString &name, QColor farbe, int b = 300, int h = 200)
{
    QImage img(b, h, QImage::Format_RGB32);
    img.fill(farbe);
    const QString pfad = dir.filePath(name);
    img.save(pfad);
    return pfad;
}

} // namespace

class TestLayout : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    void platzhalter()
    {
        const QHash<QString, QString> w{{QStringLiteral("platz"), QStringLiteral("1.")},
                                        {QStringLiteral("name"), QStringLiteral("{platz}")},
                                        {QStringLiteral("verein"), QStringLiteral("{{verein}}")}};
        QCOMPARE(ersetzePlatzhalter(QStringLiteral("{platz} Platz"), w), QStringLiteral("1. Platz"));
        // Eingesetzte Werte werden nicht noch einmal ersetzt.
        QCOMPARE(ersetzePlatzhalter(QStringLiteral("{name}"), w), QStringLiteral("{platz}"));
        QCOMPARE(ersetzePlatzhalter(QStringLiteral("{verein}"), w), QStringLiteral("{{verein}}"));
        // Unbekannt bleibt stehen, Klammern verdoppelt = Klammer, Groß/klein egal.
        QCOMPARE(ersetzePlatzhalter(QStringLiteral("{unbekannt} {PLATZ}"), w), QStringLiteral("{unbekannt} 1."));
        QCOMPARE(ersetzePlatzhalter(QStringLiteral("{{platz}}"), w), QStringLiteral("{platz}"));
        QCOMPARE(ersetzePlatzhalter(QStringLiteral("offen {platz"), w), QStringLiteral("offen {platz"));
        QCOMPARE(ersetzePlatzhalter(QString(), w), QString());
        // Alle angebotenen Platzhalter haben einen Wert (Beispieldaten und echte Daten).
        const Veranstaltung v = beispiel();
        for (LayoutArt art : {LayoutArt::Urkunde, LayoutArt::Startnummer}) {
            const QHash<QString, QString> b = beispielWerte(art, DruckSprache::Deutsch);
            const QHash<QString, QString> echt = art == LayoutArt::Urkunde
                                                     ? urkundenWerte(v, 0, 11, 0, DruckSprache::Deutsch)
                                                     : startnummernWerte(v, 0, 11, "K", "F", DruckSprache::Deutsch);
            for (const auto &p : layoutPlatzhalter(art)) {
                QVERIFY2(b.contains(p.first), qPrintable(p.first));
                QVERIFY2(echt.contains(p.first), qPrintable(p.first));
            }
        }
        const QHash<QString, QString> u = urkundenWerte(v, 0, 11, 2, DruckSprache::Deutsch);
        QCOMPARE(u[QStringLiteral("platz")], QStringLiteral("1."));
        QCOMPARE(u[QStringLiteral("name")], QStringLiteral("Käthe Böhm"));
        QCOMPARE(u[QStringLiteral("name1")], QStringLiteral("Jürgen Müller"));
        QCOMPARE(u[QStringLiteral("klasse")], QStringLiteral("Hgr. D Standard"));
        QCOMPARE(u[QStringLiteral("turnierleiter")], QStringLiteral("Toni Leiter"));
    }

    // Ohne Layout bleibt die feste Ausgabe; das Standardlayout ergibt genau sie.
    void standardlayoutGleichFesterAusgabe()
    {
        for (bool tl : {true, false})
            for (bool vordruck : {false, true})
                for (DruckSprache sp : {DruckSprache::Deutsch, DruckSprache::Englisch})
                    for (int jePaar : {1, 2}) {
                        Veranstaltung v = beispiel(tl);
                        Urkundeneinstellung e;
                        e.aufVordruck = vordruck;
                        e.obenMm = 77;
                        e.linksMm = 31;
                        e.rechtsMm = 19;
                        Urkundenauftrag a;
                        a.eigeneDarstellung = true;
                        a.darstellung = e;
                        a.sprache = sp;
                        a.jePaar = jePaar;
                        const Dokument fest = urkunden(v, a); // nichts gewählt = feste Ausgabe
                        a.layout = kFesteAusgabe;
                        QVERIFY(vergleiche(fest, urkunden(v, a)).isEmpty());
                        Layout l = standardUrkundenLayout(e);
                        l.kennung = "std";
                        v.layouts.push_back(l);
                        a.layout = QStringLiteral("std");
                        const Dokument mitLayout = urkunden(v, a);
                        const QString abw = vergleiche(fest, mitLayout);
                        QVERIFY2(abw.isEmpty(), qPrintable(QStringLiteral("TL %1, Vordruck %2, Sprache %3, je Paar %4: %5")
                                                               .arg(tl)
                                                               .arg(vordruck)
                                                               .arg(static_cast<int>(sp))
                                                               .arg(jePaar)
                                                               .arg(abw)));
                        QCOMPARE(fest.freieSeiten.size(), jePaar * 6);
                        if (jePaar == 2) { // zweimal dasselbe Blatt
                            Dokument erstes = fest, zweites = fest;
                            erstes.freieSeiten = {fest.freieSeiten[0]};
                            zweites.freieSeiten = {fest.freieSeiten[1]};
                            QVERIFY(vergleiche(erstes, zweites).isEmpty());
                        }
                        // Gewählt in der Veranstaltung wirkt ohne Angabe im Auftrag.
                        v.urkundenLayout = "std";
                        a.layout.clear();
                        QVERIFY(vergleiche(fest, urkunden(v, a)).isEmpty());
                    }
        // Startnummern: A5 (zwei je Blatt) und A4, mit und ohne Kopf/Fuß.
        for (bool a5 : {true, false})
            for (const QString &kopf : {QStringLiteral("Frühjahrspokal"), QString()})
                for (const QString &fuss : {QStringLiteral("Sponsor"), QString()}) {
                    Veranstaltung v = beispiel();
                    Startnummernauftrag a;
                    a.turnierIndex = 0;
                    a.a5 = a5;
                    a.kopf = kopf;
                    a.fuss = fuss;
                    a.layout = kFesteAusgabe;
                    const Dokument fest = startnummern(v, a);
                    a.layout.clear();
                    Layout l = standardStartnummernLayout(a5, !kopf.isEmpty(), !fuss.isEmpty());
                    l.kennung = "nr";
                    v.layouts.push_back(l);
                    v.startnummernLayout = "nr";
                    const Dokument mitLayout = startnummern(v, a);
                    const QString abw = vergleiche(fest, mitLayout);
                    QVERIFY2(abw.isEmpty(), qPrintable(QStringLiteral("A5 %1, Kopf %2, Fuß %3: %4")
                                                           .arg(a5)
                                                           .arg(kopf)
                                                           .arg(fuss)
                                                           .arg(abw)));
                    QCOMPARE(mitLayout.querformat, fest.querformat);
                    a.layout = kFesteAusgabe;
                    QVERIFY(vergleiche(fest, startnummern(v, a)).isEmpty());
                }
    }

    // Feste Startnummern-Vorlagen: Millimeter am gezeichneten Blatt gemessen
    // (WDSF Number Cards, Stand 2027-01-01).
    void startnummernVorlagenMasse()
    {
        struct Fall {
            const char *vorlage;
            double breite, hoehe, zifferHoehe[2], zifferBreite[2], schmalMin;
        };
        const Fall faelle[] = {{kNummerWdsf, 210, 148, {125, 135}, {55, 60}, 40},
                               {kNummerWdsfKinder, 170, 130, {110, 120}, {45, 50}, 35},
                               {kNummerStandard, 210, 148, {125, 135}, {55, 60}, 40}};
        const double dpmm = 10, tol = 0.25; // Bildpunkte je mm, Messgenauigkeit
        const Fall werbung[] = {{kNummerWdsfWerbung, 210, 180, {125, 135}, {55, 60}, 40},
                                {kNummerWdsfKinderWerbung, 170, 150, {110, 120}, {45, 50}, 35}};
        QList<Fall> alle(std::begin(faelle), std::end(faelle));
        alle << werbung[0] << werbung[1];
        for (const Fall &f : alle)
            for (int nr : {10, 17, 171, 234, 568, 999, 777, 111, 1000, 2468, 8888}) {
                const bool vier = nr > 999;
                if (vier && std::string(f.vorlage) != kNummerStandard)
                    continue; // auf WDSF-Karten nicht zulässig
                Veranstaltung v = beispiel();
                v.turniere[0].meldungen.resize(1);
                v.turniere[0].meldungen[0].startnummer = nr;
                Startnummernauftrag a;
                a.turnierIndex = 0;
                a.a5 = false;
                a.layout = QString::fromLatin1(f.vorlage);
                const Dokument d = startnummern(v, a);
                QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
                QCOMPARE(d.seiteBreiteMm, f.breite);
                QCOMPARE(d.seiteHoeheMm, f.hoehe);
                QImage bild(qRound(f.breite * dpmm), qRound(f.hoehe * dpmm), QImage::Format_Grayscale8);
                bild.fill(Qt::white);
                QPainter p(&bild);
                QCOMPARE(d.freieSeiten.size(), 1);
                for (const FreiesFeld &feld : d.freieSeiten[0].felder)
                    zeichneFreiesFeld(p, feld, dpmm, bild);
                p.end();
                // Ziffern = zusammenhängende Spalten mit Farbe.
                QList<QPair<int, int>> spalten;
                int oben = bild.height(), unten = -1;
                bool drin = false;
                for (int x = 0; x < bild.width(); ++x) {
                    bool farbe = false;
                    for (int y = 0; y < bild.height(); ++y)
                        if (bild.constScanLine(y)[x] < 128) {
                            farbe = true;
                            oben = std::min(oben, y);
                            unten = std::max(unten, y);
                        }
                    if (farbe && !drin)
                        spalten << qMakePair(x, x);
                    if (farbe)
                        spalten.last().second = x;
                    drin = farbe;
                }
                // Werbefläche oben: 30 bzw. 20 mm, hier leer (keine Kopfzeile).
                const int versatz = !hatWerbeflaeche(f.vorlage) ? 0 : f.breite > 200 ? 300 : 200;
                const QString text = QString::number(nr);
                const QByteArray wo = QByteArray(f.vorlage) + " " + text.toLatin1();
                QVERIFY2(spalten.size() == text.size(), wo.constData());
                const double h = (unten - oben + 1) / dpmm;
                QVERIFY2(h >= f.zifferHoehe[0] - tol && h <= f.zifferHoehe[1] + tol, wo.constData());
                QVERIFY2(std::abs(oben - versatz - (bild.height() - 1 - unten)) <= 3, wo.constData()); // mittig
                QVERIFY2(spalten.first().first / dpmm >= 4.5 && spalten.last().second / dpmm <= f.breite - 4.5, wo.constData());
                for (int i = 0; i < spalten.size(); ++i) {
                    const double b = (spalten[i].second - spalten[i].first + 1) / dpmm;
                    const bool schmal = text[i] == QLatin1Char('1') || text[i] == QLatin1Char('7');
                    const double min = vier ? 30 : schmal ? f.schmalMin : f.zifferBreite[0];
                    QVERIFY2(b >= min - tol && b <= f.zifferBreite[1] + tol,
                             (wo + ": Breite " + QByteArray::number(b)).constData());
                    if (i > 0)
                        QVERIFY2((spalten[i].first - spalten[i - 1].second - 1) / dpmm >= 6 - tol, wo.constData());
                }
            }
    }

    // Wahl der Vorlage, zwei je A4-Blatt, Kopfzeile, Speichern, Ziffernzahl der WDSF.
    void startnummernVorlagenWahl()
    {
        Veranstaltung v = beispiel();
        Startnummernauftrag a;
        a.turnierIndex = 0;
        a.kopf = QStringLiteral("Kopf");
        // Ohne Wahl gilt die Standardvorlage, mit Kopfzeile.
        Dokument d = startnummern(v, a);
        QCOMPARE(d.freieSeiten.size(), 3);
        QVERIFY(!d.querformat && d.seiteBreiteMm <= 0);
        QCOMPARE(alleTexte(d).count(QStringLiteral("Kopf")), 6);
        QVERIFY(std::any_of(d.freieSeiten[0].felder.begin(), d.freieSeiten[0].felder.end(),
                            [](const FreiesFeld &f) { return f.ziffern.hoehe >= 125; }));
        // WDSF: nur die Nummer; Kinderkarte mit Schnittrahmen 170 × 130 auf dem Blatt.
        for (const char *k : {kNummerWdsf, kNummerWdsfKinder}) {
            v.startnummernLayout = k;
            d = startnummern(v, a);
            QCOMPARE(alleTexte(d), (QStringList{"11", "12", "13", "14", "15", "16"}));
            for (const FreieSeite &s : d.freieSeiten)
                for (const FreiesFeld &f : s.felder) {
                    QVERIFY(f.x >= 0 && f.y >= 0 && f.x + f.b <= 210 && f.y + f.h <= 297.01);
                    if (f.rahmen)
                        QVERIFY(gleich(f.b, 170) && gleich(f.h, 130));
                }
        }
        // Beispiel-PDFs zum Ansehen.
        const QString ordner = qEnvironmentVariable("TZ_DRUCK_BEISPIEL");
        if (!ordner.isEmpty())
            for (const char *k : {kNummerStandard, kNummerWdsf, kNummerWdsfKinder}) {
                Veranstaltung w = v;
                w.turniere[0].meldungen[0].startnummer = 171;
                w.turniere[0].meldungen[1].startnummer = 999;
                w.turniere[0].meldungen[2].startnummer = 2468;
                Startnummernauftrag bsp = a;
                bsp.layout = QString::fromLatin1(k);
                const Dokument x = startnummern(w, bsp);
                QPdfWriter pdf(QDir(ordner).filePath(x.kennung + QStringLiteral(".pdf")));
                QCOMPARE(drucke(x, pdf), 3);
            }
        // Die Wahl übersteht Speichern und Laden, auch die formatfüllende Ausgabe.
        for (const char *k : {kNummerWdsf, kNummerWdsfKinder, kNummerFest}) {
            v.startnummernLayout = k;
            Veranstaltung w;
            QVERIFY(ausJson(nachJson(v), w));
            QCOMPARE(w.startnummernLayout, std::string(k));
        }
        // WDSF lässt zwei bis drei Ziffern zu.
        v.turniere[0].meldungen[0].startnummer = 9;
        v.turniere[0].meldungen[1].startnummer = 1000;
        a.layout = QString::fromLatin1(kNummerWdsf);
        QCOMPARE(nummernAusserhalbWdsf(v, a), (std::vector<int>{9, 1000}));
        v.turniere[0].wdsfNummer = "65310"; // die WDSF vergibt selbst einstellige Nummern
        QCOMPARE(nummernAusserhalbWdsf(v, a), std::vector<int>{1000});
        a.layout = QString::fromLatin1(kNummerStandard);
        QVERIFY(nummernAusserhalbWdsf(v, a).empty());
    }

    // WDSF-Karten mit Werbefläche: Bild oder Text oben, eine Karte je A4-Blatt.
    void startnummernWerbeflaeche()
    {
        QTemporaryDir dir;
        LayoutBild logo;
        QVERIFY(layoutBildAusDatei(testbild(dir, "logo.png", QColor(0x17, 0x69, 0xaa), 900, 200), logo));
        for (const char *k : {kNummerWdsfWerbung, kNummerWdsfKinderWerbung}) {
            const bool gross = std::string(k) == kNummerWdsfWerbung;
            const double breite = gross ? 210 : 170, hoehe = gross ? 180 : 150, werbung = gross ? 30 : 20;
            Veranstaltung v = beispiel();
            v.startnummernLayout = k;
            Startnummernauftrag a;
            a.turnierIndex = 0;
            a.kopf = QStringLiteral("Sponsor");
            QCOMPARE(alleTexte(startnummern(v, a)).count(QStringLiteral("Sponsor")), 6);
            v.layoutBilder.push_back(logo);
            v.startnummernWerbebild = logo.kennung;
            for (bool a4 : {true, false}) {
                a.a5 = a4;
                const Dokument d = startnummern(v, a);
                QCOMPARE(d.freieSeiten.size(), 6);
                const double x = a4 ? (210 - breite) / 2 : 0, y = a4 && !gross ? (297 - hoehe) / 2 : 0;
                for (const FreieSeite &s : d.freieSeiten) {
                    int bilder = 0, ziffern = 0;
                    for (const FreiesFeld &f : s.felder) {
                        QVERIFY(f.x >= x - 0.01 && f.x + f.b <= x + breite + 0.01);
                        QVERIFY(f.y >= y - 0.01 && f.y + f.h <= y + hoehe + 0.01);
                        if (!f.bild.isEmpty()) {
                            ++bilder;
                            QVERIFY(f.y + f.h <= y + werbung);
                        }
                        if (f.ziffern.hoehe > 0) {
                            ++ziffern;
                            QVERIFY(gleich(f.y, y + werbung) && gleich(f.h, hoehe - werbung));
                        }
                    }
                    QCOMPARE(bilder, 1);
                    QCOMPARE(ziffern, 1);
                }
                QVERIFY(!alleTexte(d).contains(QStringLiteral("Sponsor"))); // Bild geht vor
                const QString ordner = qEnvironmentVariable("TZ_DRUCK_BEISPIEL");
                if (a4 && !ordner.isEmpty())
                    speicherePdf(d, QDir(ordner).filePath(d.kennung + QStringLiteral(".pdf")));
            }
            // Bild und Wahl überstehen Speichern und Laden; ohne Bilddaten entfällt der Verweis.
            Veranstaltung w;
            QJsonObject j = nachJson(v);
            QVERIFY(ausJson(j, w));
            QCOMPARE(w.startnummernWerbebild, logo.kennung);
            QCOMPARE(w.layoutBilder.size(), std::size_t(1));
            j["layoutBilder"] = QJsonArray();
            QVERIFY(ausJson(j, w));
            QVERIFY(w.startnummernWerbebild.empty());
        }
    }

    void zweiJePaarUndPlatzhalterdaten()
    {
        Veranstaltung v = beispiel();
        Layout l;
        l.kennung = "eigen";
        l.art = LayoutArt::Urkunde;
        LayoutObjekt o;
        o.text = "{platz} – {name} – {verein}";
        l.objekte.push_back(o);
        v.layouts.push_back(l);
        Urkundenauftrag a;
        a.layout = QStringLiteral("eigen");
        a.auswahl = Urkundenauftrag::Auswahl::Plaetze;
        a.von = 1;
        a.bis = 2;
        a.jePaar = 2;
        const QStringList t = alleTexte(urkunden(v, a));
        // Zwei gleiche Blätter mit beiden Namen ({name} = Paar), Vereinsname bleibt wörtlich.
        QCOMPARE(t, (QStringList{QStringLiteral("1. – Jürgen Müller / Käthe Böhm – TSC Grün-Weiß"),
                                 QStringLiteral("1. – Jürgen Müller / Käthe Böhm – TSC Grün-Weiß"),
                                 QStringLiteral("2. – Sören Größler / Anne Jäger – {platz}"),
                                 QStringLiteral("2. – Sören Größler / Anne Jäger – {platz}")}));
        a.jePaar = 1;
        QCOMPARE(alleTexte(urkunden(v, a)).first(), QStringLiteral("1. – Jürgen Müller / Käthe Böhm – TSC Grün-Weiß"));
        // Wer allein startet, bekommt auch bei zwei Urkunden je Paar nur eine.
        Veranstaltung solo = v;
        for (Starter &s : solo.starter)
            s.art = StarterArt::Einzel;
        a.jePaar = 2;
        QCOMPARE(alleTexte(urkunden(solo, a)).size(), 2);
        a.jePaar = 1;
        // Layout der falschen Art: feste Ausgabe.
        v.layouts.front().art = LayoutArt::Startnummer;
        QVERIFY(alleTexte(urkunden(v, a)).contains(QStringLiteral("Urkunde")));
    }

    void drucksprache()
    {
        leereFehlendeDruckuebersetzungen();
        Veranstaltung v = beispiel();
        Layout l = standardUrkundenLayout({});
        l.kennung = "std";
        LayoutObjekt frei;
        frei.text = "Urkunde für {name} am {datum}"; // Nutzertext: bleibt deutsch, nur die Platzhalter folgen
        l.objekte.push_back(frei);
        v.layouts.push_back(l);
        v.urkundenLayout = "std";
        Urkundenauftrag a;
        a.sprache = DruckSprache::Englisch;
        a.auswahl = Urkundenauftrag::Auswahl::Einzeln;
        a.startnummer = 11;
        const QStringList t = alleTexte(urkunden(v, a));
        QVERIFY2(t.contains(QStringLiteral("Certificate")), qPrintable(t.join(" | ")));
        QVERIFY(t.contains(QStringLiteral("Place 1")));
        QVERIFY(t.contains(QStringLiteral("Urkunde für Jürgen Müller / Käthe Böhm am 19 Dec 2026")));
        QVERIFY(t.contains(QStringLiteral("Tournament Director: Toni Leiter")));
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(), qPrintable(fehlendeDruckuebersetzungen().join(" | ")));
        a.sprache = DruckSprache::Deutsch;
        const QStringList de = alleTexte(urkunden(v, a));
        QVERIFY(de.contains(QStringLiteral("Urkunde")) && de.contains(QStringLiteral("1. Platz")));
        QVERIFY(de.contains(QStringLiteral("Urkunde für Jürgen Müller / Käthe Böhm am 19.12.2026")));
    }

    void speichernUndLaden()
    {
        QTemporaryDir dir;
        Veranstaltung v = beispiel();
        // Alte Datei ohne Layout: kein Schlüssel geschrieben, Laden ohne Layouts.
        const QJsonObject ohne = nachJson(v);
        QVERIFY(!ohne.contains("layouts") && !ohne.contains("layoutWahl"));
        Veranstaltung alt;
        QVERIFY(ausJson(ohne, alt));
        QVERIFY(alt.layouts.empty() && alt.urkundenLayout.empty());

        LayoutBild logo, scan, ungenutzt;
        QVERIFY(layoutBildAusDatei(testbild(dir, "logo.png", Qt::red), logo));
        QVERIFY(layoutBildAusDatei(testbild(dir, "scan.png", Qt::yellow, 4000, 2000), scan, nullptr, 500));
        QVERIFY(layoutBildAusDatei(testbild(dir, "weg.png", Qt::blue), ungenutzt));
        QCOMPARE(QImage::fromData(QByteArray::fromBase64(QByteArray::fromStdString(scan.daten))).width(), 500);
        QCOMPARE(scan.typ, std::string("jpg"));
        Layout l = standardUrkundenLayout({});
        l.kennung = neueLayoutKennung();
        l.name = "Vereinsurkunde";
        l.format = Seitenformat::Eigen;
        l.breiteMm = 200;
        l.hoeheMm = 280;
        l.hintergrund = scan.kennung;
        l.hintergrundDrucken = false;
        LayoutObjekt bild;
        bild.art = LayoutObjektArt::Bild;
        bild.bild = logo.kennung;
        bild.x = 80;
        bild.y = 15;
        bild.b = 40;
        bild.h = 20;
        l.objekte.push_back(bild);
        LayoutObjekt text;
        text.text = "Zeile 1\nZeile 2 {name}";
        text.schrift = "Times";
        text.kursiv = true;
        text.farbe = "#1769aa";
        text.ausrichtung = layoutausrichtung::rechts | layoutausrichtung::oben;
        l.objekte.push_back(text);
        Layout nr = standardStartnummernLayout(false);
        nr.kennung = neueLayoutKennung();
        v.layouts = {l, nr};
        v.layoutBilder = {logo, scan, ungenutzt};
        v.urkundenLayout = l.kennung;
        v.startnummernLayout = nr.kennung;
        const QJsonObject j = nachJson(v);
        QCOMPARE(j["layoutBilder"].toArray().size(), 2); // ungenutztes Bild nicht gespeichert
        QCOMPARE(kFormatVersion, 3); // Layouts additiv; Format 3 kam erst mit den Phasen (Regel-Engine Schritt 6)
        const QString pfad = dir.filePath("v.json");
        QVERIFY(speichere(v, pfad));
        Veranstaltung w;
        QVERIFY(lade(pfad, w));
        QCOMPARE(w.layouts.size(), std::size_t(2));
        QCOMPARE(w.layoutBilder.size(), std::size_t(2));
        QCOMPARE(w.urkundenLayout, l.kennung);
        QCOMPARE(w.startnummernLayout, nr.kennung);
        QCOMPARE(nachJson(w), j); // rund
        const LayoutObjekt &t2 = w.layouts[0].objekte.back();
        QCOMPARE(t2.text, text.text);
        QCOMPARE(t2.schrift, std::string("Times"));
        QVERIFY(t2.kursiv);
        QCOMPARE(t2.ausrichtung, text.ausrichtung);
        QCOMPARE(w.layouts[0].objekte[1].uebersetzbar, true); // „Urkunde“
        // Verweis auf ein fehlendes Layout: feste Ausgabe.
        QJsonObject kaputt = j;
        kaputt["layoutWahl"] = QJsonObject{{"urkunde", "gibt-es-nicht"}};
        QVERIFY(ausJson(kaputt, w));
        QVERIFY(w.urkundenLayout.empty());

        // Vorlage: speichern, laden, in eine andere Veranstaltung übernehmen.
        const QString vorlage = dir.filePath("vorlage.json");
        QVERIFY(speichereLayoutVorlage(l, v.layoutBilder, vorlage));
        Layout geladen;
        std::vector<LayoutBild> bilder;
        QVERIFY(ladeLayoutVorlage(vorlage, geladen, bilder));
        QCOMPARE(bilder.size(), std::size_t(2));
        QCOMPARE(layoutNachJson(geladen), layoutNachJson(l));
        Veranstaltung andere = beispiel();
        const std::string k1 = uebernimmLayout(andere, geladen, bilder);
        const std::string k2 = uebernimmLayout(andere, geladen, bilder);
        QVERIFY(k1 != k2 && k1 != l.kennung);
        QCOMPARE(andere.layoutBilder.size(), std::size_t(2)); // Bilder nicht verdoppelt
        QString fehler;
        QFile fremd(dir.filePath("fremd.json"));
        QVERIFY(fremd.open(QIODevice::WriteOnly));
        fremd.write("{\"art\": \"etwas\"}");
        fremd.close();
        QVERIFY(!ladeLayoutVorlage(fremd.fileName(), geladen, bilder, &fehler));
        QVERIFY(!fehler.isEmpty());
    }

    void zeichnenInsPdf()
    {
        QTemporaryDir dir;
        Veranstaltung v = beispiel();
        LayoutBild logo, scan;
        QVERIFY(layoutBildAusDatei(testbild(dir, "logo.png", Qt::red), logo));
        QVERIFY(layoutBildAusDatei(testbild(dir, "scan.jpg", Qt::yellow), scan));
        v.layoutBilder = {logo, scan};
        Layout l = standardUrkundenLayout({});
        l.kennung = "k";
        l.format = Seitenformat::A5;
        l.quer = true;
        l.hintergrund = scan.kennung;
        LayoutObjekt bild;
        bild.art = LayoutObjektArt::Bild;
        bild.bild = logo.kennung;
        bild.b = 30;
        bild.h = 20;
        l.objekte.push_back(bild);
        LayoutObjekt schraeg;
        schraeg.art = LayoutObjektArt::Linie;
        schraeg.x = 10;
        schraeg.y = 10;
        schraeg.b = 50;
        schraeg.h = 30;
        schraeg.strichMm = 1;
        schraeg.farbe = "#b3261e";
        l.objekte.push_back(schraeg);
        v.layouts = {l};
        v.urkundenLayout = "k";
        Urkundenauftrag a;
        a.auswahl = Urkundenauftrag::Auswahl::Endrunde;
        Dokument d = urkunden(v, a);
        QCOMPARE(d.freieSeiten.size(), 6);
        QCOMPARE(d.seiteBreiteMm, 210.0);
        QCOMPARE(d.seiteHoeheMm, 148.0);
        QVERIFY(d.querformat);
        // Hintergrund nicht mitgedruckt (Vordruck); im Designer sichtbar.
        QVERIFY(d.freieSeiten.front().bildDaten.isEmpty());
        QVERIFY(!layoutSeite(l, v.layoutBilder, {}, DruckSprache::Deutsch, true).bildDaten.isEmpty());
        const FreiesFeld &linie = d.freieSeiten.front().felder.back();
        QVERIFY(linie.strecke && linie.farbe == QStringLiteral("#b3261e"));
        QVERIFY(!d.freieSeiten.front().felder[d.freieSeiten.front().felder.size() - 2].bild.isEmpty());
        const QString pdf = dir.filePath("urkunden.pdf");
        QString fehler;
        QCOMPARE(speicherePdf(d, pdf, &fehler), 6);
        QVERIFY(QFileInfo(pdf).size() > 1000);
        v.layouts.front().hintergrundDrucken = true;
        d = urkunden(v, a);
        QVERIFY(!d.freieSeiten.front().bildDaten.isEmpty());
        QCOMPARE(speicherePdf(d, pdf, &fehler), 6);
        // Startnummern A5 quer, zwei je Blatt, Hintergrund mitgedruckt: je Hälfte, nicht übers ganze Blatt.
        {
            Layout nr = standardStartnummernLayout(true);
            nr.kennung = "nr";
            nr.format = Seitenformat::A5;
            nr.quer = true;
            nr.hintergrund = scan.kennung;
            nr.hintergrundDrucken = true;
            Veranstaltung s = v;
            s.layouts.push_back(nr);
            s.startnummernLayout = "nr";
            Startnummernauftrag na;
            na.turnierIndex = 0;
            const Dokument sd = startnummern(s, na);
            QCOMPARE(sd.freieSeiten.size(), 3);
            const FreieSeite &blatt = sd.freieSeiten.front();
            QVERIFY(blatt.bildDaten.isEmpty());
            QList<double> oben;
            for (const FreiesFeld &x : blatt.felder)
                if (x.bildFuellt) {
                    QVERIFY(!x.bild.isEmpty() && x.b == 210 && x.h == 148);
                    oben << x.y;
                }
            QCOMPARE(oben, (QList<double>{0, 148.5}));
            QCOMPARE(speicherePdf(sd, dir.filePath("nr.pdf"), &fehler), 3);
        }
        // Seitengröße im PDF: A5 quer.
        QPdfWriter schreiber(dir.filePath("probe.pdf"));
        Druckstatistik st;
        QCOMPARE(drucke(d, schreiber, &st), 6);
        const QSizeF mass = schreiber.pageLayout().fullRect(QPageLayout::Millimeter).size();
        QVERIFY2(std::abs(mass.width() - 210) < 1 && std::abs(mass.height() - 148) < 1,
                 qPrintable(QStringLiteral("%1 × %2").arg(mass.width()).arg(mass.height())));
        if (!qEnvironmentVariableIsEmpty("TZ_DRUCK_BEISPIEL"))
            speicherePdf(d, QDir(qEnvironmentVariable("TZ_DRUCK_BEISPIEL")).filePath("beispiel-urkunde-layout.pdf"));
    }
};

QTEST_MAIN(TestLayout)
#include "tst_layout.moc"

// Tests des HTML-Ergebnisexports mit einer erfundenen Veranstaltung:
// abgeschlossenes Turnier (Vorrunde mit Ausfall, Zwischenrunde als
// Kreuzsumme mit Disqualifikation, Endrunde mit geteiltem Platz und
// vierstelliger Startnummer), ausgefallenes Turnier, laufendes Turnier
// (Vorrunde ohne Kreuze, Endrunde ohne Wertungen), nicht begonnenes Turnier.
//
// TZ_HTML_BEISPIEL=<ordner>: schreibt den Beispielexport dorthin.
#include "testregelwerk.h"
#include "html/htmlexport.h"

#include "kern/equality.h"
#include "kern/ablaufdefinition.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/verfahren.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/gesamtergebnis.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/zeitplan.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <cmath>

using namespace tz;

namespace {

const char *kGeheim1 = "Knoechel-GEHEIM";
const char *kGeheim2 = "Grund-GEHEIM";

Starter paar(int id, const std::string &a, const std::string &b, const std::string &verein)
{
    Starter s;
    s.id = id;
    s.partner = {a, "Muster", "", ""};
    s.partnerin = {b, "Beispiel", "", ""};
    s.verein.name = verein;
    return s;
}

void melde(Turnier &t, int starterId, int nr)
{
    Meldung m;
    m.starterId = starterId;
    m.startnummer = nr;
    m.anwesenheit = Anwesenheit::Anwesend;
    t.meldungen.push_back(m);
}

// Nächste Runde: alle Paare mit mindestens so vielen Kreuzen wie das
// `ziel`-beste (Gleichstand an der Grenze kommt mit).
std::vector<int> weiter(const Runde &r, int ziel, const std::vector<int> &ohne = {})
{
    const auto summen = kreuzsummenDerRunde(r);
    std::vector<std::pair<int, int>> l;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i)
        if (std::find(ohne.begin(), ohne.end(), r.startnummern[i]) == ohne.end())
            l.push_back({summen[i], r.startnummern[i]});
    std::sort(l.begin(), l.end(), [](auto a, auto b) { return a.first > b.first; });
    const int grenze = l[static_cast<std::size_t>(ziel - 1)].first;
    std::vector<int> n;
    for (const auto &[s, nr] : l)
        if (s >= grenze)
            n.push_back(nr);
    std::sort(n.begin(), n.end());
    return n;
}

Veranstaltung fixture()
{
    Veranstaltung v;
    v.titel = "Herbstpokal <Test> & \"Probe\"";
    v.datumVon = "2026-10-03";
    v.datumBis = "2026-10-04";
    v.turnierstaette = {"Stadthalle", "Hauptstraße 1", "12345", "Musterstadt"};
    v.veranstalter.name = "TSC Beispiel";
    v.ausrichter.name = "TSC Beispiel";
    v.startnummernModus = StartnummernModus::JeTurnier;
    for (int i = 1; i <= 22; ++i)
        v.starter.push_back(paar(i, "Paar" + std::to_string(i), "Partnerin" + std::to_string(i), "Club " + std::to_string(i % 4)));
    // Sonderzeichen im Namen und im Verein (Escaping).
    v.starter[1].partner.vorname = "Max <b>\"Fett\"</b> & 'Co' %1";
    v.starter[1].verein.name = "Verein <script>x</script>";
    const char *kennungen[] = {"A", "B", "C", "D", "E"};
    for (int i = 0; i < 5; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = kennungen[i];
        w.name = std::string("Richterin ") + kennungen[i] + (i == 2 ? " & Söhne" : "");
        w.verein.name = "WR-Club";
        v.wertungsrichter.push_back(w);
    }
    v.funktionaere.push_back({1, "Turnierleiter", "Leitung Eins", {"TL-Club", "", ""}, ""});
    v.funktionaere.push_back({2, "Beisitzer", "Beisitz Zwei", {"BS-Club", "", ""}, ""});

    // --- Turnier 7: abgeschlossen ------------------------------------------------
    Turnier t;
    t.id = 7;
    t.titel = "Hgr. C Standard";
    t.startgruppe = "Hgr.";
    t.startklasse = "C";
    t.turnierart = "Standard";
    t.turnierform = "OT";
    t.datum = "2026-10-03";
    t.uhrzeit = "10:00";
    t.taenze = {"Langsamer Walzer", "Quickstep"};
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    t.rollen.turnierleiterId = 1;
    t.rollen.beisitzerIds = {2};
    std::vector<int> nummern = {1234};
    melde(t, 1, 1234);
    for (int i = 2; i <= 14; ++i) {
        melde(t, i, i);
        nummern.push_back(i);
    }
    Runde vr;
    vr.art = Rundenart::Vorrunde;
    vr.startnummern = nummern;
    vr.zuQualifizieren = 9;
    vr.wertungen.assign(2, std::vector<std::vector<int>>(14, std::vector<int>(5, 0)));
    for (int d = 0; d < 2; ++d)
        for (int i = 0; i < 14; ++i)
            for (int w = 0; w < 5; ++w)
                vr.wertungen[d][i][w] = (i + w + d) % 14 < 9 ? 1 : 0;
    // Nr. 1234 sicher weiter.
    for (int d = 0; d < 2; ++d)
        for (int w = 0; w < 5; ++w)
            vr.wertungen[d][0][w] = 1;
    vr.ausfaelle.push_back({3, 1, Ausfallart::Verletzung, false, kGeheim1});
    for (int w = 1; w <= 5; ++w)
        vr.erfassteZettel.push_back(w);
    t.runden.push_back(vr);

    Runde zr;
    zr.art = Rundenart::Zwischenrunde;
    zr.startnummern = weiter(t.runden[0], 9);
    zr.eingabeart = Eingabeart::Kreuzsumme;
    zr.zuQualifizieren = 6;
    for (std::size_t i = 0; i < zr.startnummern.size(); ++i)
        zr.kreuzsummen.push_back(zr.startnummern[i] == 1234 ? 100 : static_cast<int>(i) + 1);
    const int dq = zr.startnummern[zr.startnummern.size() - 2]; // nicht 1234 (steht vorn)
    zr.ausfaelle.push_back({dq, 0, Ausfallart::Disqualifikation, false, kGeheim2});
    t.runden.push_back(zr);

    Runde er;
    er.art = Rundenart::Endrunde;
    er.startnummern = weiter(t.runden[1], 6, {dq});
    if (er.startnummern.size() != 6)
        qFatal("Fixture: Endrunde braucht 6 Paare");
    // Nr. 1234 nach vorn (Index 0), damit sie im geteilten Platz steht.
    std::stable_partition(er.startnummern.begin(), er.startnummern.end(), [](int nr) { return nr == 1234; });
    // Nr. 1234 (Index 0) und das zweite Paar trennt auch Regel 11 nicht.
    er.wertungen.assign(2, std::vector<std::vector<int>>(6, std::vector<int>(5, 0)));
    const int a1[5] = {1, 1, 1, 2, 2}, a2[5] = {2, 2, 2, 1, 1};
    for (int w = 0; w < 5; ++w) {
        er.wertungen[0][0][w] = a1[w];
        er.wertungen[0][1][w] = a2[w];
        er.wertungen[1][0][w] = a2[w];
        er.wertungen[1][1][w] = a1[w];
        for (int i = 2; i < 6; ++i)
            er.wertungen[0][i][w] = er.wertungen[1][i][w] = i + 1;
    }
    // Paare an Index 2–4 im ersten Tanz: in Spalte 1–4 haben zwei Paare die
    // gleiche Mehrheit (3), damit die Summe in Klammern erscheint.
    const int mitte[5][3] = {{4, 5, 3}, {3, 5, 4}, {3, 4, 5}, {5, 3, 4}, {5, 3, 4}};
    for (int w = 0; w < 5; ++w)
        for (int k = 0; k < 3; ++k)
            er.wertungen[0][2 + k][w] = mitte[w][k];
    t.runden.push_back(er);
    t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    v.turniere.push_back(t);

    // --- Turnier 8: fällt aus ------------------------------------------------------
    Turnier aus;
    aus.id = 8;
    aus.titel = "Sen. II D Latein";
    aus.datum = "2026-10-03";
    aus.uhrzeit = "14:00";
    melde(aus, 15, 1);
    aus.ablauf.zustand = Ablaufzustand::Ausgefallen;
    v.turniere.push_back(aus);

    // --- Turnier 9: läuft (Vorrunde ohne Kreuze, Endrunde ohne Wertungen) ---------
    Turnier lauf;
    lauf.id = 9;
    lauf.titel = "Jug. B Standard";
    lauf.datum = "2026-10-04";
    lauf.uhrzeit = "11:00";
    lauf.taenze = {"Tango", "Slowfox"};
    lauf.wertungsrichterIds = {1, 2, 3};
    for (int i = 0; i < 8; ++i)
        melde(lauf, 15 + i, 21 + i);
    Runde lvr;
    lvr.art = Rundenart::Vorrunde;
    for (int i = 0; i < 8; ++i)
        lvr.startnummern.push_back(21 + i);
    lvr.wertungen.assign(2, std::vector<std::vector<int>>(8, std::vector<int>(3, 0)));
    lauf.runden.push_back(lvr);
    Runde ler;
    ler.art = Rundenart::Endrunde;
    ler.startnummern = {23, 24, 25, 26, 27, 28};
    ler.wertungen.assign(2, std::vector<std::vector<int>>(6, std::vector<int>(3, 0)));
    lauf.runden.push_back(ler);
    lauf.ablauf.zustand = Ablaufzustand::Laeuft;
    v.turniere.push_back(lauf);

    // --- Turnier 12: wie 9, aber als abgeschlossen markiert (Import) --------------
    Turnier fertigOhne = lauf;
    fertigOhne.id = 12;
    fertigOhne.titel = "Jug. A Standard";
    fertigOhne.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    v.turniere.push_back(fertigOhne);

    // --- Turnier 11: Vorrunde in der Eingabe (ein Zettel von dreien erfasst) -------
    Turnier eingabe;
    eingabe.id = 11;
    eingabe.titel = "Sen. I B Latein";
    eingabe.datum = "2026-10-04";
    eingabe.uhrzeit = "13:00";
    eingabe.taenze = {"Samba", "Rumba"};
    eingabe.wertungsrichterIds = {1, 2, 3};
    Runde evr;
    evr.art = Rundenart::Vorrunde;
    evr.zuQualifizieren = 4;
    for (int i = 0; i < 8; ++i) {
        melde(eingabe, 15 + i, 31 + i);
        evr.startnummern.push_back(31 + i);
    }
    evr.wertungen.assign(2, std::vector<std::vector<int>>(8, std::vector<int>(3, 0)));
    for (int d = 0; d < 2; ++d)
        for (int i = 0; i < 4; ++i)
            evr.wertungen[d][i][0] = 1;
    evr.erfassteZettel = {1};
    eingabe.runden.push_back(evr);
    eingabe.ablauf.zustand = Ablaufzustand::Laeuft;
    v.turniere.push_back(eingabe);

    // --- Turnier 10: noch nicht begonnen -----------------------------------------
    Turnier neu;
    neu.id = 10;
    neu.titel = "Kin. D Latein";
    neu.datum = "2026-10-04";
    neu.uhrzeit = "15:30";
    melde(neu, 1, 1);
    melde(neu, 2, 2);
    v.turniere.push_back(neu);
    return v;
}

QString lies(const QString &pfad)
{
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll());
}

QByteArray liesRoh(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Erste Zelle der Zeile mit der ID (Platz in Ranglisten).
QString ersteZelle(const QString &html, const QString &id)
{
    const QRegularExpression re(QStringLiteral("<tr id=\"%1\"[^>]*>\\s*<t[hd][^>]*>([^<]*)<").arg(QRegularExpression::escape(id)));
    const auto m = re.match(html);
    return m.hasMatch() ? m.captured(1) : QStringLiteral("<fehlt>");
}
QString zeile(const QString &html, const QString &id)
{
    const QRegularExpression re(QStringLiteral("<tr id=\"%1\"[^>]*>(.*?)</tr>").arg(QRegularExpression::escape(id)));
    const auto m = re.match(html);
    return m.hasMatch() ? m.captured(1) : QString();
}

// Alle href/src relativ und vorhanden (mit Anker), IDs je Seite eindeutig,
// keine Skripte, Stildatei ohne fremde Verweise. Liefert die Fehler.
QStringList pruefeVerweise(const QString &ordner)
{
    QStringList fehler;
    const QDir dir(ordner);
    const QRegularExpression verweis(QStringLiteral("(?:href|src)=\"([^\"]*)\""));
    const QRegularExpression ids(QStringLiteral("id=\"([^\"]+)\""));
    QStringList eigene;
    for (const QString &zeile : lies(dir.filePath(".tanzturnier-html")).split(u'\n', Qt::SkipEmptyParts))
        if (zeile.startsWith(QStringLiteral("datei ")) && zeile.endsWith(QStringLiteral(".html")))
            eigene << zeile.mid(6);
    if (eigene.isEmpty())
        fehler << QStringLiteral("Verzeichnis der Exportdateien fehlt");
    for (const QString &datei : eigene) {
        const QString s = lies(dir.filePath(datei));
        if (!s.startsWith(QStringLiteral("<!DOCTYPE html>")) || !s.contains(QStringLiteral("<meta charset=\"utf-8\">")))
            fehler << datei + ": Kopf";
        if (s.contains(QStringLiteral("<script")))
            fehler << datei + ": Skript";
        auto it = verweis.globalMatch(s);
        while (it.hasNext()) {
            const QString ziel = it.next().captured(1);
            if (ziel.contains(u':') || ziel.startsWith(u'/'))
                fehler << datei + ": nicht relativ " + ziel;
            const QString pfad = ziel.section(u'#', 0, 0);
            const QString anker = ziel.section(u'#', 1);
            if (!QFile::exists(dir.filePath(pfad)))
                fehler << datei + " → " + ziel;
            else if (!anker.isEmpty() && !lies(dir.filePath(pfad)).contains(QStringLiteral("id=\"%1\"").arg(anker)))
                fehler << datei + " → Anker " + ziel;
        }
        QStringList gesehen;
        auto id = ids.globalMatch(s);
        while (id.hasNext()) {
            const QString x = id.next().captured(1);
            if (gesehen.contains(x))
                fehler << datei + ": doppelte ID " + x;
            gesehen << x;
        }
    }
    const QString css = lies(dir.filePath("ergebnisse.css"));
    if (css.contains(QStringLiteral("url(")) || css.contains(QStringLiteral("@import")) || css.contains(QStringLiteral("http")))
        fehler << QStringLiteral("ergebnisse.css: fremder Verweis");
    return fehler;
}

HtmlExportOptionen festeZeit()
{
    HtmlExportOptionen o;
    o.zeitstempel = QDateTime(QDate(2026, 10, 4), QTime(18, 30));
    return o;
}

} // namespace

class TestHtml : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // Annahmen der Fixture, an den Kernfunktionen geprüft.
        const Veranstaltung v = fixture();
        const Turnier &t = v.turniere[0];
        const auto e = werteEndrundeImTurnier(t, t.runden[2]);
        QVERIFY(e.auswertbar);
        QVERIFY(e.ergebnis.plaetze[0].geteilt);
        QVERIFY(!kreuzeLiegenVor(v.turniere[2].runden[0]));
        QCOMPARE(turnierstand(v.turniere[1]).zustand, Turnierzustand::Ausgefallen);
    }

    // Regel-Engine Schritt 8: Seiten eines Turniers zeigen die Starterbezeichnung
    // seiner Wettbewerbsart; die Übersicht über alle Turniere bleibt unverändert.
    void starterbezeichnungAufTurnierseiten()
    {
        const Veranstaltung v = fixture();
        Regelwerk r = regelnDesTurniers(v, v.turniere[0]);
        QVERIFY(!r.fehlt);
        r.fassung = "test-html-bezeichnung-formation";
        r.anzeigename = "Test Formation";
        r.herkunft = Regelherkunft::Eigen;
        r.pruefsumme.clear();
        r.ablaeufe = impliziteAblaufdaten(r);
        r.ablaeufe.implizit = false;
        QVERIFY(!r.ablaeufe.arten.empty());
        for (Artablauf &a : r.ablaeufe.arten) {
            a.bezeichnungStarter = "Formation";
            a.bezeichnungStarterMehrzahl = "Formationen";
            a.bezeichnungStarterEnglisch = "formation";
            a.bezeichnungStarterMehrzahlEnglisch = "formations";
        }
        std::string fehler;
        // Eigene Testfassung auch bei einem Fehlschlag wieder abmelden (Review-Fund 9).
        auto abmelden = qScopeGuard([] { entferneRegelwerke(Regelherkunft::Eigen); });
        QVERIFY2(registriereRegelwerk(r, &fehler), fehler.c_str());
        Veranstaltung w = v;
        w.regelwerk.tso = r.fassung;
        w.regelwerk.tsoPruefsumme.clear();
        for (Turnier &t : w.turniere)
            t.wettbewerbsart = r.ablaeufe.arten.front().art;

        QTemporaryDir einzel, formation, englisch;
        QVERIFY(exportiereHtml(v, einzel.path(), festeZeit()).ok);
        QVERIFY(exportiereHtml(w, formation.path(), festeZeit()).ok);
        HtmlExportOptionen en = festeZeit();
        en.sprache = HtmlSprache::Englisch;
        QVERIFY(exportiereHtml(w, englisch.path(), en).ok);

        const QString vorher = lies(einzel.filePath("turnier-7-endrunde.html"));
        const QString nachher = lies(formation.filePath("turnier-7-endrunde.html"));
        // Spaltenköpfe ersetzt; Namen aus den Daten („Paar5 Muster“) bleiben.
        const QRegularExpression kopfPaar(QStringLiteral(">Paar( / Verein)?</th>"));
        QVERIFY(vorher.contains(kopfPaar));
        QVERIFY(!nachher.contains(kopfPaar));
        QVERIFY(nachher.contains(QRegularExpression(QStringLiteral(">Formation( / Verein)?</th>"))));
        QVERIFY(nachher.contains(QStringLiteral("Paar5 Muster")));
        const QString kreuz = lies(formation.filePath("turnier-7-runde-1.html"));
        QVERIFY(!kreuz.contains(QRegularExpression(QStringLiteral("\\bPaare?\\b"))));
        QVERIFY(kreuz.contains(QStringLiteral("Formationen")));
        const QString kreuzEn = lies(englisch.filePath("turnier-7-runde-1.html"));
        QVERIFY(!kreuzEn.contains(QRegularExpression(QStringLiteral("\\b[Cc]ouples?\\b"))));
        QVERIFY(kreuzEn.contains(QStringLiteral("ormation")));
        // Übersicht über alle Turniere: keine Ersetzung.
        QCOMPARE(lies(formation.filePath("index.html")), lies(einzel.filePath("index.html")));
    }

    void dateienUndLinks()
    {
        QTemporaryDir dir;
        const Veranstaltung v = fixture();
        const auto erg = exportiereHtml(v, dir.path(), festeZeit());
        QVERIFY2(erg.ok, qPrintable(erg.fehler.join(u'\n')));
        const QStringList erwartet = {
            "index.html", "ergebnisse.css", "turnier-7.html", "turnier-7-runde-1.html", "turnier-7-runde-2.html",
            "turnier-7-endrunde.html", "turnier-8.html", "turnier-9.html", "turnier-9-runde-1.html",
            "turnier-10.html", "turnier-10-startliste.html"};
        for (const auto &f : erwartet)
            QVERIFY2(QFile::exists(dir.filePath(f)), qPrintable(f));
        QVERIFY(!QFile::exists(dir.filePath("turnier-9-endrunde.html"))); // Endrunde ohne Wertungen
        QVERIFY(!QFile::exists(dir.filePath("turnier-8-startliste.html")));
        // Phasen-Vorgabe: Startliste nur vor dem Start, Ergebnis erst danach.
        QVERIFY(!QFile::exists(dir.filePath("turnier-7-startliste.html")));
        QVERIFY(!QFile::exists(dir.filePath("turnier-9-startliste.html")));
        const QString neu = lies(dir.filePath("turnier-10.html"));
        QVERIFY(neu.contains(QStringLiteral("href=\"turnier-10-startliste.html\"")));
        QVERIFY(!neu.contains(QStringLiteral("Rangliste")));

        const QStringList html = QDir(dir.path()).entryList({"*.html"}, QDir::Files);
        QVERIFY(html.size() >= erwartet.size() - 1);
        for (const QString &datei : html) {
            const QString s = lies(dir.filePath(datei));
            QVERIFY2(s.contains(QStringLiteral("<html lang=\"de\">")), qPrintable(datei));
            QVERIFY2(s.contains(QStringLiteral("Stand: 04.10.2026, 18:30 Uhr")), qPrintable(datei));
        }
        const QStringList fehler = pruefeVerweise(dir.path());
        QVERIFY2(fehler.isEmpty(), qPrintable(fehler.join(u'\n')));
    }

    void platzierungenWieKern()
    {
        QTemporaryDir dir;
        const Veranstaltung v = fixture();
        QVERIFY(exportiereHtml(v, dir.path(), festeZeit()).ok);
        const Turnier &t = v.turniere[0];
        const QString seite = lies(dir.filePath("turnier-7.html"));
        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        QCOMPARE(static_cast<int>(g.zeilen.size()), 14);
        bool dqGesehen = false;
        for (const auto &z : g.zeilen) {
            const QString id = QStringLiteral("t7-nr-%1").arg(z.startnummer);
            const QString erwartet = z.platz.ohnePlatz() ? QStringLiteral("–") : QString::fromStdString(platzText(z.platz));
            QCOMPARE(ersteZelle(seite, id), erwartet);
            if (z.status == Ergebnisstatus::Disqualifiziert) {
                dqGesehen = true;
                QVERIFY(zeile(seite, id).contains(QStringLiteral("disqualifiziert")));
            }
            // C 16.2.2: Spalte „Geschl.“ mit der Zahl aus dem Kern
            const QString geschlagen = z.geschlagen < 0 ? QStringLiteral("–") : QString::number(z.geschlagen);
            QVERIFY2(zeile(seite, id).contains(QStringLiteral("<td class=\"zahl\">%1</td>").arg(geschlagen)), qPrintable(id));
        }
        QVERIFY(dqGesehen);
        QVERIFY(seite.contains(QStringLiteral("Geschl.")));
        // Geteilter Platz in der Endrunde, vierstellige Startnummer vollständig.
        QCOMPARE(ersteZelle(seite, "t7-nr-1234"), QStringLiteral("1.–2."));
        QCOMPARE(ersteZelle(seite, "t7-er-1234"), QStringLiteral("1.–2."));
        QVERIFY(zeile(seite, "t7-er-1234").contains(QStringLiteral(">1234</th>")));
        // Summe der Tanzplätze aus dem Kern (1 + 2 = 3).
        QVERIFY(zeile(seite, "t7-er-1234").contains(QStringLiteral("<td class=\"zahl\">3</td>")));
        // Ausfall als neutraler Vermerk.
        QVERIFY(zeile(seite, "t7-nr-3").contains(QStringLiteral("Aufgabe ab Quickstep (Vorrunde)")));

        // Kreuzrunde: Summe je Paar und Ausgeschiedene wie im Kern.
        const QString vr = lies(dir.filePath("turnier-7-runde-1.html"));
        const auto summen = kreuzsummenDerRunde(t.runden[0]);
        for (std::size_t i = 0; i < t.runden[0].startnummern.size(); ++i) {
            const int nr = t.runden[0].startnummern[i];
            QVERIFY2(zeile(vr, QStringLiteral("t7-r1-%1").arg(nr)).contains(QStringLiteral("<td class=\"zahl\">%1</td>").arg(summen[i])),
                     qPrintable(QString::number(nr)));
        }
        const auto aus = ausgeschiedenePaare(t, 0);
        QVERIFY(!aus.empty());
        for (const auto &p : aus)
            QCOMPARE(ersteZelle(vr, QStringLiteral("t7-aus1-%1").arg(p.startnummer)),
                     QString::fromStdString(platzText({p.platzVon, p.platzBis})));
        QVERIFY(vr.contains(QStringLiteral("Kreuze je Wertungsrichter")));
        // Zwischenrunde mit Kreuzsumme: ehrlich ohne Einzelkreuze.
        const QString zr = lies(dir.filePath("turnier-7-runde-2.html"));
        QVERIFY(zr.contains(QStringLiteral("Einzelkreuze liegen nicht vor")));
        QVERIFY(!zr.contains(QStringLiteral("Kreuze je Wertungsrichter")));

        // Wertungstabelle: Platz je Tanz aus dem Kern, Skating-Zwischenwerte,
        // geteilter Gesamtplatz.
        const QString et = lies(dir.filePath("turnier-7-endrunde.html"));
        const Runde &er = t.runden[2];
        const auto e = werteEndrundeImTurnier(t, er);
        auto zahl = [](double x) { return x == std::floor(x) ? QString::number(static_cast<int>(x)) : QString::number(x, 'f', 1).replace(u'.', u','); };
        for (std::size_t d = 0; d < e.ergebnis.tanzplaetze.size(); ++d)
            for (std::size_t i = 0; i < er.startnummern.size(); ++i) {
                const QString z = zeile(et, QStringLiteral("t7-d%1-%2").arg(d + 1).arg(er.startnummern[i]));
                QVERIFY2(z.endsWith(QStringLiteral("<td class=\"zahl\">%1.</td>").arg(zahl(e.ergebnis.tanzplaetze[d][i]))),
                         qPrintable(z));
            }
        // Spalte 1–4 im ersten Tanz für Index 2: Anzahl und Summe der Wertungen ≤ 4.
        int anzahl = 0, summe = 0;
        for (int w : e.wertungen[0][2])
            if (w <= 4) {
                ++anzahl;
                summe += w;
            }
        QCOMPARE(anzahl, 3);
        QVERIFY2(zeile(et, QStringLiteral("t7-d1-%1").arg(er.startnummern[2])).contains(QStringLiteral(">%1 (%2)<").arg(anzahl).arg(summe)),
                 qPrintable(zeile(et, QStringLiteral("t7-d1-%1").arg(er.startnummern[2]))));
        QVERIFY(zeile(et, "t7-g-1234").contains(QStringLiteral(">1.–2.<")));
        QVERIFY(zeile(et, "t7-g-1234").contains(QStringLiteral("R11 geteilt")));
    }

    // Stichrunde um Platz 1: Plätze aus dem Gesamtergebnis (1., 2. statt 1.–2.)
    // und der Ergebnissatz in der Sprache des Exports (Deutsch = stichrundenText).
    void stichrundeUmPlatzEins()
    {
        Veranstaltung v = fixture();
        Turnier &t = v.turniere[0];
        std::vector<int> geteilt;
        for (const auto &z : gesamtergebnisImTurnier(t).zeilen)
            if (z.platz.von == 1 && z.platz.bis == 2)
                geteilt.push_back(z.startnummer);
        QCOMPARE(static_cast<int>(geteilt.size()), 2);
        const int sieger = geteilt[0] == 1234 ? geteilt[1] : geteilt[0]; // nicht 1234 gewinnt
        Stichrunde st;
        st.zweck = Stichrundenzweck::PlatzEins;
        st.startnummern = {sieger, 1234};
        st.platzVon = 1;
        st.platzBis = 2;
        st.freiePlaetze = 1;
        st.taenze = {t.taenze[0]};
        st.wertungen.assign(1, std::vector<std::vector<int>>(2, std::vector<int>(t.wertungsrichterIds.size(), 0)));
        std::fill(st.wertungen[0][0].begin(), st.wertungen[0][0].end(), 1);
        std::fill(st.wertungen[0][1].begin(), st.wertungen[0][1].end(), 2);
        t.stichrunden.push_back(st);
        const std::string satz = stichrundenText(t, t.stichrunden[0], regelnDesTurniers(v, t));
        QVERIFY(!satz.empty());

        QTemporaryDir de, en;
        QVERIFY(exportiereHtml(v, de.path(), festeZeit()).ok);
        HtmlExportOptionen o = festeZeit();
        o.sprache = HtmlSprache::Englisch;
        QVERIFY(exportiereHtml(v, en.path(), o).ok);
        const QString sd = lies(de.filePath("turnier-7.html"));
        const QString se = lies(en.filePath("turnier-7.html"));
        QCOMPARE(ersteZelle(sd, "t7-er-1234"), QStringLiteral("2."));
        QCOMPARE(ersteZelle(sd, QStringLiteral("t7-er-%1").arg(sieger)), QStringLiteral("1."));
        QCOMPARE(ersteZelle(sd, "t7-nr-1234"), QStringLiteral("2."));
        QVERIFY(sd.contains(QString::fromStdString(satz).toHtmlEscaped()));
        const QString erwartet = QStringLiteral("Dance-off for 1st place (skating): 1 No. %1, 2 No. 1234.").arg(sieger);
        QVERIFY2(se.contains(erwartet), qPrintable(erwartet));
        QVERIFY(!se.contains(QStringLiteral("Stichrunde um Platz 1")));
    }

    // Equality-Paare (TSO 2027 Anhang 8, Paket 1): Kennzeichen am Paar und
    // Legende auf allen Seiten des Turniers, nur mit gekennzeichnetem Paar;
    // englisch ohne deutsche Wörter.
    void equalityKennzeichen()
    {
        Veranstaltung v = fixture();
        Turnier &t = v.turniere[0];
        QTemporaryDir ohne;
        QVERIFY(exportiereHtml(v, ohne.path(), festeZeit()).ok);
        for (const QString &f : QDir(ohne.path()).entryList({QStringLiteral("*.html")}))
            QVERIFY2(!lies(ohne.filePath(f)).contains(QStringLiteral("Equality")), qPrintable(f));
        const int nr = 1234;
        for (const Meldung &m : t.meldungen)
            if (m.startnummer == nr)
                findeStarter(v, m.starterId)->zulassung = Startzulassung::DvetEquality;
        QTemporaryDir de, en;
        QVERIFY(exportiereHtml(v, de.path(), festeZeit()).ok);
        HtmlExportOptionen o = festeZeit();
        o.sprache = HtmlSprache::Englisch;
        QVERIFY(exportiereHtml(v, en.path(), o).ok);
        const QString sd = lies(de.filePath("turnier-7.html"));
        const QString se = lies(en.filePath("turnier-7.html"));
        QVERIFY(sd.contains(QStringLiteral(" (Equality)")));
        QVERIFY2(sd.contains(QStringLiteral("Equality: Equality-Paar, ohne Aufstiegswertung (Pilot DVET, TSO Anhang 8)")),
                 qPrintable(sd.left(3000)));
        QVERIFY(se.contains(QStringLiteral("Equality: equality couple, no promotion points or placings (DVET pilot, TSO Annex 8)")));
        QVERIFY(!se.contains(QStringLiteral("Equality-Paar")) && !se.contains(QStringLiteral("Anhang")));
        // auch auf den Unterseiten des Turniers (Runden, Endrunde, ggf. Startliste)
        const QStringList unterseiten = QDir(de.path()).entryList({QStringLiteral("turnier-7-*.html")});
        QVERIFY(!unterseiten.isEmpty());
        for (const QString &f : unterseiten)
            QVERIFY2(lies(de.filePath(f)).contains(QStringLiteral("Equality: Equality-Paar")), qPrintable(f));
    }

    // Kombiniertes Turnier (TSO F I 6.1/6.2, 7.1.10): Teilergebnisse je
    // Ursprungsturnier auf der Turnierseite des führenden Turniers, das
    // Partnerturnier zeigt nur seine Teilliste; ohne Kombination nichts davon.
    void kombiniertTeilergebnisse()
    {
        Veranstaltung v = fixture();
        v.regelwerk.tso = "2027";
        Turnier &f = v.turniere[0];
        Turnier p;
        p.id = 77;
        p.titel = "Hgr. II C Standard";
        p.startgruppe = "Hgr. II";
        p.startklasse = f.startklasse;
        p.turnierart = f.turnierart;
        p.wettbewerbsart = f.wettbewerbsart;
        p.datum = f.datum;
        for (Meldung &m : f.meldungen)
            if (m.startnummer % 2)
                m.ursprungTurnierId = 77;
        f.kombination.mitTurnierIds = {77};
        v.turniere.push_back(p);
        QTemporaryDir de, en;
        QVERIFY(exportiereHtml(v, de.path(), festeZeit()).ok);
        HtmlExportOptionen o = festeZeit();
        o.sprache = HtmlSprache::Englisch;
        QVERIFY(exportiereHtml(v, en.path(), o).ok);
        const QString sf = lies(de.filePath("turnier-7.html"));
        const QString sp = lies(de.filePath("turnier-77.html"));
        QVERIFY2(sf.contains(QStringLiteral("Teilergebnisse (kombiniertes Turnier)")), qPrintable(sf.left(2000)));
        QVERIFY(sf.contains(QStringLiteral("Teilergebnis Hgr. C Standard")) && sf.contains(QStringLiteral("Teilergebnis Hgr. II C Standard")));
        QVERIFY(sf.contains(QStringLiteral("TSO F I 7.1.10")));
        QVERIFY2(sp.contains(QStringLiteral("Teilergebnis Hgr. II C Standard")) && !sp.contains(QStringLiteral("Teilergebnis Hgr. C Standard")),
                 qPrintable(sp.left(3000)));
        QVERIFY(sp.contains(QStringLiteral("gemeinsam getanzt in „Hgr. C Standard“")));
        const QString ef = lies(en.filePath("turnier-7.html"));
        QVERIFY(ef.contains(QStringLiteral("Partial results (combined competition)")));
        QVERIFY(!ef.contains(QStringLiteral("Teilergebnis")) && !ef.contains(QStringLiteral("Gesamtergebnis")));
        QTemporaryDir ohne;
        QVERIFY(exportiereHtml(fixture(), ohne.path(), festeZeit()).ok);
        QVERIFY(!lies(ohne.filePath("turnier-7.html")).contains(QStringLiteral("Teilergebnis")));
        // Automatischer Export des führenden Turniers schreibt die mitgeführten mit.
        QTemporaryDir live;
        const HtmlExportErgebnis le = LokalerOrdner().uebernimm(planeHtmlExport(v, live.path(), liveExportOptionen({}, 7)));
        QVERIFY(le.ok && le.dateien.contains(QStringLiteral("turnier-77.html")) && !le.dateien.contains(QStringLiteral("turnier-9.html")));
        // Partnerseite: alle Verweise zeigen auf vorhandene Dateien.
        static const QRegularExpression href(QStringLiteral("href=\"([^\"#]+)"));
        for (auto it = href.globalMatch(sp); it.hasNext();) {
            const QString ziel = it.next().captured(1);
            if (!ziel.startsWith(QStringLiteral("http")))
                QVERIFY2(QFile::exists(de.filePath(ziel)), qPrintable(ziel));
        }
        // Ohne Titel: Name aus Gruppe/Klasse/Art.
        for (Turnier &x : v.turniere)
            x.titel.clear();
        QTemporaryDir ohneTitel;
        QVERIFY(exportiereHtml(v, ohneTitel.path(), festeZeit()).ok);
        const QString spOhne = lies(ohneTitel.filePath("turnier-77.html"));
        QVERIFY2(!spOhne.contains(QStringLiteral("„“")) && spOhne.contains(QStringLiteral("Teilergebnis Hgr. II C Standard")),
                 qPrintable(spOhne.left(3000)));
    }

    // Kleinfund 5a (Regel-Engine Schritt 8): Zwischenstand nach einer
    // AJS-Vorrunde mit Disqualifikation nach Tanz 1 – das disqualifizierte Paar
    // steht hinten wie im Gesamtergebnis, nicht nach seinen (höheren) Punkten.
    void zwischenstandAjsDisqualifikationHinten()
    {
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf && wdsf->regeln.ajs.vorhanden);
        Veranstaltung v = fixture();
        Turnier *t = nullptr;
        for (Turnier &x : v.turniere)
            if (x.id == 9)
                t = &x;
        QVERIFY(t);
        Runde &vr = t->runden[0];
        vr.verfahren = Wertungsverfahren::Ajs;
        vr.wertungen.clear();
        AjsRunde a;
        a.regeln = wdsf->regeln.ajs;
        a.toleranz = 120;
        a.gruppen = {{1, 2, 3, 4}, {5, 6, 7, 8}};
        for (int ti = 0; ti < 2; ++ti)
            for (int nr = 21; nr <= 28; ++nr)
                for (int id = 1; id <= 8; ++id)
                    setzeAjsWertung(a, ti, nr, id, 500 + 50 * (nr - 20));
        vr.ajs = a;
        vr.ausfaelle.push_back({22, 1, Ausfallart::Disqualifikation, false, "Test"}); // nach Tanz 1, mehr Punkte als 21
        const AjsAuswertung e = werteAjsRunde(*t, vr);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        QTemporaryDir dir;
        QVERIFY(exportiereHtml(v, dir.path(), festeZeit()).ok);
        const QString lauf = lies(dir.filePath("turnier-9.html"));
        QVERIFY(lauf.contains(QStringLiteral("läuft – Zwischenstand nach Vorrunde")));
        QCOMPARE(ersteZelle(lauf, "t9-nr-21"), QStringLiteral("7."));
        // Disqualifiziert: ohne Platz, mit Vermerk; Paar 21 rückt deshalb auf Platz 7.
        QCOMPARE(ersteZelle(lauf, "t9-nr-22"), QStringLiteral("–"));
        QVERIFY(zeile(lauf, QStringLiteral("t9-nr-22")).contains(QStringLiteral("disqualifiziert")));
        // Rückzug vor der Runde (Wertungen liegen trotzdem vor): Letzter der Runde.
        vr.ausfaelle = {{22, 0, Ausfallart::Aufgabe, false, {}}};
        QVERIFY(werteAjsRunde(*t, vr).auswertbar);
        QTemporaryDir dir2;
        QVERIFY(exportiereHtml(v, dir2.path(), festeZeit()).ok);
        const QString lauf2 = lies(dir2.filePath("turnier-9.html"));
        QCOMPARE(ersteZelle(lauf2, "t9-nr-21"), QStringLiteral("7."));
        QCOMPARE(ersteZelle(lauf2, "t9-nr-22"), QStringLiteral("8."));
    }

    void laufendUndAusgefallen()
    {
        QTemporaryDir dir;
        const Veranstaltung v = fixture();
        QVERIFY(exportiereHtml(v, dir.path(), festeZeit()).ok);
        const QString lauf = lies(dir.filePath("turnier-9.html"));
        QVERIFY(lauf.contains(QStringLiteral("läuft – Zwischenstand nach Vorrunde")));
        for (int nr : {23, 24, 25, 26, 27, 28}) {
            QCOMPARE(ersteZelle(lauf, QStringLiteral("t9-nr-%1").arg(nr)), QStringLiteral("–"));
            QVERIFY(zeile(lauf, QStringLiteral("t9-nr-%1").arg(nr)).contains(QStringLiteral("noch im Turnier")));
        }
        // Ohne Kreuze teilen sich die Ausgeschiedenen den Bereich der Runde.
        QCOMPARE(ersteZelle(lauf, "t9-nr-21"), QStringLiteral("7.–8."));
        QCOMPARE(ersteZelle(lauf, "t9-nr-22"), QStringLiteral("7.–8."));
        QVERIFY(lauf.contains(QStringLiteral("Kreuze liegen nicht vor (Vorrunde)")));
        QVERIFY(lauf.contains(QStringLiteral("Die Endrunde läuft")));
        const QString lvr = lies(dir.filePath("turnier-9-runde-1.html"));
        QVERIFY(lvr.contains(QStringLiteral("Die Wertungen dieser Runde liegen nicht vor.")));
        QVERIFY(!lvr.contains(QStringLiteral("Kreuze je Paar")));

        // Als abgeschlossen markiert, letzte Runde nicht auswertbar: nichts „läuft“.
        const QString fo = lies(dir.filePath("turnier-12.html"));
        QVERIFY(fo.contains(QStringLiteral("abgeschlossen – Ergebnis der Endrunde liegt nicht vor")));
        QVERIFY(!fo.contains(QStringLiteral("läuft")));
        QVERIFY(!fo.contains(QStringLiteral("noch im Turnier")));
        QVERIFY(!fo.contains(QStringLiteral("Zwischenstand")));
        QCOMPARE(ersteZelle(fo, "t12-nr-23"), QStringLiteral("–"));
        QCOMPARE(ersteZelle(fo, "t12-nr-21"), QStringLiteral("7.–8."));
        // Runde in der Eingabe: keine Teilsummen.
        const QString ein = lies(dir.filePath("turnier-11-runde-1.html"));
        QVERIFY(ein.contains(QStringLiteral("Die Runde läuft")));
        QVERIFY(!ein.contains(QStringLiteral("Kreuze je Paar")));
        QVERIFY(!ein.contains(QStringLiteral("Kreuze je Wertungsrichter")));
        QVERIFY(!ein.contains(QStringLiteral("<td class=\"zahl\">")));

        const QString ausf = lies(dir.filePath("turnier-8.html"));
        QVERIFY(ausf.contains(QStringLiteral("fällt aus")));
        QVERIFY(ausf.contains(QStringLiteral("Dieses Turnier fällt aus.")));
        const QString index = lies(dir.filePath("index.html"));
        QVERIFY(index.contains(QStringLiteral("href=\"turnier-8.html\"")));
        QVERIFY(index.contains(QStringLiteral("noch nicht begonnen")));
    }

    void escapingUndDatenschutz()
    {
        QTemporaryDir dir;
        const Veranstaltung v = fixture();
        QVERIFY(exportiereHtml(v, dir.path(), festeZeit()).ok);
        for (const QString &datei : QDir(dir.path()).entryList({"*.html"}, QDir::Files)) {
            const QString s = lies(dir.filePath(datei));
            QVERIFY2(!s.contains(QStringLiteral("<b>")), qPrintable(datei));
            QVERIFY2(!s.contains(QStringLiteral("<Test>")), qPrintable(datei));
            QVERIFY2(!s.contains(QStringLiteral("<script")), qPrintable(datei));
            QVERIFY2(!s.contains(QString::fromLatin1(kGeheim1)), qPrintable(datei));
            QVERIFY2(!s.contains(QString::fromLatin1(kGeheim2)), qPrintable(datei));
            QVERIFY2(!s.contains(QStringLiteral("Verletzung")), qPrintable(datei));
        }
        const QString index = lies(dir.filePath("index.html"));
        QVERIFY(index.contains(QStringLiteral("<title>Herbstpokal &lt;Test&gt; &amp; &quot;Probe&quot;</title>")));
        const QString t7 = lies(dir.filePath("turnier-7.html"));
        QVERIFY(t7.contains(QStringLiteral("Max &lt;b&gt;&quot;Fett&quot;&lt;/b&gt; &amp; 'Co' %1")));
        QVERIFY(t7.contains(QStringLiteral("Verein &lt;script&gt;x&lt;/script&gt;")));
        QVERIFY(t7.contains(QStringLiteral("Richterin C &amp; Söhne")));

        // Ungültige Farbe fällt auf die Vorgabe zurück.
        QTemporaryDir dir2;
        HtmlExportOptionen o = festeZeit();
        o.farbschema = HtmlFarbschema::Eigene;
        o.farbe = QStringLiteral("red;}body{background:url(http://x)}");
        QVERIFY(exportiereHtml(v, dir2.path(), o).ok);
        const QString css = lies(dir2.filePath("ergebnisse.css"));
        QVERIFY(!css.contains(QStringLiteral("http")));
        QVERIFY(css.contains(QStringLiteral("--akzent:#1d4f7a")));
    }

    void wiederholterExport()
    {
        QTemporaryDir dir;
        const Veranstaltung v = fixture();
        QFile fremd(dir.filePath("eigene-notiz.txt"));
        QVERIFY(fremd.open(QIODevice::WriteOnly));
        fremd.write("bleibt");
        fremd.close();
        QFile fremd2(dir.filePath("turnier-99.html")); // passt ins Muster, gehört aber nicht uns
        QVERIFY(fremd2.open(QIODevice::WriteOnly));
        fremd2.write("fremd");
        fremd2.close();

        QVERIFY(exportiereHtml(v, dir.path(), festeZeit()).ok);
        std::map<QString, QByteArray> erst;
        for (const QString &f : QDir(dir.path()).entryList(QDir::Files | QDir::Hidden))
            erst[f] = liesRoh(dir.filePath(f));
        const auto zweit = exportiereHtml(v, dir.path(), festeZeit());
        QVERIFY(zweit.ok);
        QVERIFY(zweit.entfernt.isEmpty());
        for (const auto &[f, inhalt] : erst)
            QVERIFY2(liesRoh(dir.filePath(f)) == inhalt, qPrintable(f));
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden).size(), static_cast<int>(erst.size()));

        // Option aus: eigene, nicht mehr erzeugte Seiten verschwinden, fremde bleiben.
        HtmlExportOptionen o = festeZeit();
        o.wertungenJeWertungsrichter = false;
        o.zwischenstaende = false;
        const auto dritt = exportiereHtml(v, dir.path(), o);
        QVERIFY(dritt.ok);
        QVERIFY(dritt.entfernt.contains(QStringLiteral("turnier-7-endrunde.html")));
        QVERIFY(dritt.entfernt.contains(QStringLiteral("turnier-9.html")));
        QVERIFY(!QFile::exists(dir.filePath("turnier-7-endrunde.html")));
        QVERIFY(!QFile::exists(dir.filePath("turnier-10.html")));
        const QStringList fehler = pruefeVerweise(dir.path());
        QVERIFY2(fehler.isEmpty(), qPrintable(fehler.join(u'\n')));
        QVERIFY(QFile::exists(dir.filePath("eigene-notiz.txt")));
        QCOMPARE(liesRoh(dir.filePath("turnier-99.html")), QByteArray("fremd"));
        const QString index = lies(dir.filePath("index.html"));
        QVERIFY(!index.contains(QStringLiteral("href=\"turnier-9.html\"")));
        QVERIFY(index.contains(QStringLiteral("Jug. B Standard")));
        QVERIFY(!lies(dir.filePath("turnier-7-runde-1.html")).contains(QStringLiteral("Kreuze je Wertungsrichter")));
    }

    // ADR „Regelwerk als Daten“: eigene Fassung im HTML-Kopf gekennzeichnet,
    // nie nur „TSO 2027“.
    void eigeneFassungGekennzeichnet()
    {
        QFile f(QStringLiteral(TZ_REGELWERK_ORDNER "/dtv-tso-2027.json"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        o["fassung"] = "2027-html";
        o["anzeigename"] = "Kreisliga";
        o["basiertAuf"] = "2027";
        Regelwerk r;
        QString fehler;
        QVERIFY2(ladeRegelwerk(QJsonDocument(o).toJson(), r, &fehler), qPrintable(fehler));
        r.herkunft = Regelherkunft::Eigen;
        auto abmelden = qScopeGuard([] { entferneRegelwerke(Regelherkunft::Eigen); });
        QVERIFY(registriereRegelwerk(r));
        QTemporaryDir dir;
        Veranstaltung v = fixture();
        v.regelwerk.tso = "2027-html";
        QVERIFY(exportiereHtml(v, dir.path(), festeZeit()).ok);
        const QString t7 = lies(dir.filePath("turnier-7.html"));
        QVERIFY2(t7.contains(QStringLiteral("angepasstes Regelwerk Kreisliga (Basis TSO 2027)")), qPrintable(t7.left(3000)));
        v.regelwerk.tso = "2027";
        QTemporaryDir dir2;
        QVERIFY(exportiereHtml(v, dir2.path(), festeZeit()).ok);
        QVERIFY(lies(dir2.filePath("turnier-7.html")).contains(QStringLiteral(">TSO 2027<")));
        entferneRegelwerke(Regelherkunft::Eigen);
    }

    void optionen()
    {
        QTemporaryDir dir;
        const Veranstaltung v = fixture();
        HtmlExportOptionen o = festeZeit();
        o.vereine = false;
        o.sprache = HtmlSprache::Englisch;
        o.titel = QStringLiteral("Eigener Titel");
        QTemporaryDir logoDir;
        const QString logo = logoDir.filePath("vereinslogo.PNG");
        QFile lf(logo);
        QVERIFY(lf.open(QIODevice::WriteOnly));
        lf.write("\x89PNG\r\n\x1a\n");
        lf.close();
        o.logoPfad = logo;
        const auto erg = exportiereHtml(v, dir.path(), o);
        QVERIFY(erg.ok);
        QVERIFY(QFile::exists(dir.filePath("logo.png")));
        const QString t7 = lies(dir.filePath("turnier-7.html"));
        QVERIFY(t7.contains(QStringLiteral("<html lang=\"en\">")));
        QVERIFY(t7.contains(QStringLiteral("src=\"logo.png\"")));
        QVERIFY(!t7.contains(logoDir.path()));
        QVERIFY(t7.contains(QStringLiteral("Eigener Titel")));
        QVERIFY(t7.contains(QStringLiteral(">Final<")));
        QVERIFY(!t7.contains(QStringLiteral("Club 1")));
        QVERIFY(!t7.contains(QStringLiteral("WR-Club")));
        QVERIFY(lies(dir.filePath("turnier-9.html")).contains(QStringLiteral("running – standings after First round")));
        // 5b: Der Turnierleiter heißt englisch nicht „Chairperson“ (das ist die Rolle nach TSO D 6).
        QVERIFY(t7.contains(QStringLiteral(">Tournament Director</th>")));
        QVERIFY(!t7.contains(QStringLiteral(">Chairperson</th>")));
    }

    // Check-in nach „Turnier beginnen“: noch keine Runde, also „vor dem Start“ – die Startliste bleibt online.
    void checkinIstVorDemStart()
    {
        QTemporaryDir dir;
        Veranstaltung v = fixture();
        Turnier *t = nullptr;
        for (Turnier &x : v.turniere)
            if (x.runden.empty() && !x.meldungen.empty())
                t = &x;
        QVERIFY(t);
        t->ablauf.zustand = Ablaufzustand::Laeuft;
        QVERIFY(exportiereHtml(v, dir.path(), festeZeit()).ok);
        QVERIFY(QFile::exists(dir.filePath(QStringLiteral("turnier-%1-startliste.html").arg(t->id))));
        QVERIFY(lies(dir.filePath(htmlTurnierDatei(*t))).contains(QStringLiteral("noch nicht begonnen")));
    }

    void phasenUndAusfall()
    {
        QTemporaryDir dir;
        const Veranstaltung v = fixture();
        HtmlExportOptionen o = festeZeit();
        o.phasen.startliste = {true, true, true};
        o.phasen.deckblatt = {true, true, false};
        o.farbschema = HtmlFarbschema::Gruen;
        o.nichtDurchgefuehrteAlsAusgefallen = true;
        o.ausgefalleneNichtExportieren = true;
        QVERIFY(exportiereHtml(v, dir.path(), o).ok);
        QVERIFY(QFile::exists(dir.filePath("turnier-7-startliste.html")));
        QVERIFY(!lies(dir.filePath("turnier-7.html")).contains(QStringLiteral("Offizielle")));
        QVERIFY(lies(dir.filePath("turnier-9.html")).contains(QStringLiteral("Offizielle")));
        QVERIFY(lies(dir.filePath("ergebnisse.css")).contains(QStringLiteral("--akzent:#1f5f3a")));
        // Nicht begonnen → fällt aus → wegen des zweiten Schalters gar nicht exportiert.
        QVERIFY(!QFile::exists(dir.filePath("turnier-8.html")));
        QVERIFY(!QFile::exists(dir.filePath("turnier-10.html")));
        const QString index = lies(dir.filePath("index.html"));
        QVERIFY(!index.contains(QStringLiteral("Sen. II D Latein")));
        QVERIFY(!index.contains(QStringLiteral("Kin. D Latein")));

        QTemporaryDir dir2;
        HtmlExportOptionen o2 = festeZeit();
        o2.nichtDurchgefuehrteAlsAusgefallen = true;
        QVERIFY(exportiereHtml(v, dir2.path(), o2).ok);
        QVERIFY(lies(dir2.filePath("turnier-10.html")).contains(QStringLiteral("Dieses Turnier fällt aus.")));
        const QStringList fehler = pruefeVerweise(dir.path()) + pruefeVerweise(dir2.path());
        QVERIFY2(fehler.isEmpty(), qPrintable(fehler.join(u'\n')));
    }

    void umfangUndNurGeaenderte()
    {
        QTemporaryDir dir;
        Veranstaltung v = fixture();
        QVERIFY(exportiereHtml(v, dir.path(), festeZeit()).ok);
        const QByteArray t9 = liesRoh(dir.filePath("turnier-9.html"));
        const QByteArray t7 = liesRoh(dir.filePath("turnier-7.html"));

        // Nur Turnier 7: Turnier 9 bleibt wie es war, die Übersicht ist neu.
        v.turniere[2].titel = "Jug. B Standard (neu)";
        HtmlExportOptionen o = festeZeit();
        o.umfang = HtmlUmfang::Turnier;
        o.turnierId = 7;
        auto erg = exportiereHtml(v, dir.path(), o);
        QVERIFY(erg.ok);
        QVERIFY(erg.entfernt.isEmpty());
        QVERIFY(erg.behalten.contains(QStringLiteral("turnier-9.html")));
        QVERIFY(!erg.dateien.contains(QStringLiteral("turnier-9.html")));
        QCOMPARE(liesRoh(dir.filePath("turnier-9.html")), t9);
        QVERIFY(lies(dir.filePath("index.html")).contains(QStringLiteral("Jug. B Standard (neu)")));

        // Ein Tag: nur die Turniere des 03.10.
        o.umfang = HtmlUmfang::Tag;
        o.tag = QStringLiteral("2026-10-03");
        erg = exportiereHtml(v, dir.path(), o);
        QVERIFY(erg.dateien.contains(QStringLiteral("turnier-8.html")));
        QVERIFY(!erg.dateien.contains(QStringLiteral("turnier-9.html")));

        // Nur geänderte: späterer Zeitstempel, unveränderte Turniere bleiben byte-gleich.
        HtmlExportOptionen g = festeZeit();
        QVERIFY(exportiereHtml(v, dir.path(), g).ok); // alles auf neuen Stand
        const QByteArray t7a = liesRoh(dir.filePath("turnier-7.html"));
        QCOMPARE(t7a, t7);
        g.nurGeaenderte = true;
        g.zeitstempel = g.zeitstempel.addSecs(3600);
        v.turniere[0].titel = "Hgr. C Standard (korrigiert)";
        erg = exportiereHtml(v, dir.path(), g);
        QVERIFY(erg.ok);
        QVERIFY(erg.dateien.contains(QStringLiteral("turnier-7.html")));
        QVERIFY(erg.dateien.contains(QStringLiteral("index.html")));
        QVERIFY(!erg.dateien.contains(QStringLiteral("turnier-9.html")));
        QVERIFY(erg.behalten.contains(QStringLiteral("turnier-9-runde-1.html")));
        QVERIFY(lies(dir.filePath("turnier-9.html")).contains(QStringLiteral("18:30 Uhr")));
        QVERIFY(lies(dir.filePath("index.html")).contains(QStringLiteral("19:30 Uhr")));
        QVERIFY(lies(dir.filePath("turnier-7.html")).contains(QStringLiteral("(korrigiert)")));
        const QStringList fehler = pruefeVerweise(dir.path());
        QVERIFY2(fehler.isEmpty(), qPrintable(fehler.join(u'\n')));
    }

    // Textexport: dieselben Seiten als .txt (UTF-8 mit BOM, feste Spalten),
    // Daten unmaskiert, aber ohne Begründungen; Formatwechsel räumt auf.
    void textexport()
    {
        QTemporaryDir dir;
        const Veranstaltung v = fixture();
        HtmlExportOptionen o = festeZeit();
        o.text = true;
        const auto erg = exportiereHtml(v, dir.path(), o);
        QVERIFY2(erg.ok, qPrintable(erg.fehler.join(u'\n')));
        for (const char *f : {"index.txt", "turnier-7.txt", "turnier-7-runde-1.txt", "turnier-7-endrunde.txt", "turnier-10-startliste.txt",
                              "index.html", "turnier-7.html"})
            QVERIFY2(QFile::exists(dir.filePath(f)), f);
        // Gleiche Freigabe wie HTML: keine Endrunden-Wertungstabelle für das laufende Turnier.
        QVERIFY(!QFile::exists(dir.filePath("turnier-9-endrunde.txt")));
        QVERIFY(!QFile::exists(dir.filePath("turnier-7-startliste.txt")));
        const QByteArray roh = liesRoh(dir.filePath("turnier-7.txt"));
        QVERIFY(roh.startsWith("\xEF\xBB\xBF"));
        const QString t7 = QString::fromUtf8(roh.mid(3));
        QVERIFY(!t7.contains(u'<') || t7.contains(QStringLiteral("Max <b>\"Fett\"</b> & 'Co' %1"))); // nur Daten, kein Markup
        QVERIFY(!t7.contains(QStringLiteral("<td")));
        QVERIFY(!t7.contains(QStringLiteral("&amp;")));
        QVERIFY(t7.contains(QStringLiteral("Max <b>\"Fett\"</b> & 'Co' %1")));
        QVERIFY(t7.contains(QStringLiteral("Verein <script>x</script>")));
        QVERIFY(t7.contains(QStringLiteral("Stand: 04.10.2026, 18:30 Uhr")));
        QVERIFY(t7.contains(QStringLiteral("Hgr. C Standard\n===============")));
        QVERIFY(!t7.contains(QStringLiteral("Seiten dieses Turniers"))); // Navigation entfällt
        for (const QString &datei : QDir(dir.path()).entryList({"*.txt"}, QDir::Files)) {
            const QString s = lies(dir.filePath(datei));
            QVERIFY2(!s.contains(QString::fromLatin1(kGeheim1)) && !s.contains(QString::fromLatin1(kGeheim2)), qPrintable(datei));
            QVERIFY2(!s.contains(QStringLiteral("Verletzung")), qPrintable(datei));
        }
        // Feste Spalten: Startnummern rechtsbündig unter „Nr.“, Platz wie im Kern.
        const QStringList zeilen = t7.split(u'\n');
        qsizetype kopf = -1;
        for (qsizetype i = 0; i < zeilen.size(); ++i)
            if (zeilen[i].startsWith(QStringLiteral("Platz")) && zeilen[i].contains(QStringLiteral("Geschl.")) && kopf < 0)
                kopf = i;
        QVERIFY(kopf >= 0);
        QVERIFY(zeilen[kopf + 1].startsWith(QStringLiteral("-----")));
        const qsizetype nrEnde = zeilen[kopf].indexOf(QStringLiteral("Nr.")) + 3;
        bool gesehen = false;
        for (qsizetype i = kopf + 2; i < zeilen.size() && !zeilen[i].isEmpty(); ++i) {
            const QRegularExpression nr(QStringLiteral("^\\S+\\s+(\\d+)\\b"));
            const auto m = nr.match(zeilen[i]);
            QVERIFY2(m.hasMatch(), qPrintable(zeilen[i]));
            QCOMPARE(m.capturedEnd(1), nrEnde);
            if (m.captured(1) == QStringLiteral("1234")) {
                QVERIFY(zeilen[i].startsWith(QStringLiteral("1.–2.")));
                gesehen = true;
            }
        }
        QVERIFY(gesehen);
        const QString index = lies(dir.filePath("index.txt"));
        QVERIFY(index.contains(QStringLiteral("läuft – Zwischenstand nach Vorrunde")));
        QVERIFY(index.contains(QStringLiteral("Turnierstätte: Stadthalle")));
        QVERIFY(lies(dir.filePath("turnier-7-runde-1.txt")).contains(QStringLiteral("Kreuze je Wertungsrichter")));

        // Englisch gilt auch für den Text.
        QTemporaryDir en;
        HtmlExportOptionen oe = o;
        oe.sprache = HtmlSprache::Englisch;
        QVERIFY(exportiereHtml(v, en.path(), oe).ok);
        const QString e7 = lies(en.filePath("turnier-7.txt"));
        QVERIFY(e7.contains(QStringLiteral("Rank")));
        QVERIFY(e7.contains(QStringLiteral("As of: 4 Oct 2026, 18:30")));

        // Nur Text: keine HTML-Dateien mehr, die eigenen verschwinden.
        HtmlExportOptionen nurText = o;
        nurText.html = false;
        const auto zweit = exportiereHtml(v, dir.path(), nurText);
        QVERIFY(zweit.ok);
        QVERIFY(zweit.entfernt.contains(QStringLiteral("index.html")));
        QVERIFY(zweit.entfernt.contains(QStringLiteral("ergebnisse.css")));
        QVERIFY(QDir(dir.path()).entryList({"*.html"}, QDir::Files).isEmpty());
        QVERIFY(QFile::exists(dir.filePath("turnier-7.txt")));
        // Und zurück: die Textdateien gehören uns und werden wieder entfernt.
        const auto dritt = exportiereHtml(v, dir.path(), festeZeit());
        QVERIFY(dritt.entfernt.contains(QStringLiteral("turnier-7.txt")));
        QVERIFY(QDir(dir.path()).entryList({"*.txt"}, QDir::Files).isEmpty());
    }

    // Eigenes Layout: Schnipsel und CSS roh, Platzhalter maskiert und in einem
    // Durchgang (Daten werden nie erneut ausgewertet), Bilder aus dem Ordner.
    void vorlage()
    {
        QTemporaryDir vorlagen;
        auto schreibe = [&](const QString &name, const QByteArray &inhalt) {
            QFile f(vorlagen.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(inhalt);
        };
        schreibe("kopf.html", "<a class=\"verein\" href=\"https://verein.example/\">{{titel}}</a> "
                              "<img src=\"vorlage-wappen.png\" alt=\"\"> {{seitentitel}} {{ unbekannt }}");
        schreibe("fuss.html", "<p>Stand {{stand}} ({{sprache}}) · <a href=\"{{startseite}}\">Start</a></p>");
        schreibe("stil.css", ".vorlage-kopf{background:#ffd}");
        schreibe("wappen.png", "\x89PNG\r\n\x1a\n");
        schreibe("mit leerzeichen.png", "\x89PNG\r\n\x1a\n");
        schreibe("notiz.txt", "nicht kopieren");

        QTemporaryDir dir;
        Veranstaltung v = fixture();
        v.titel = "Pokal <i>{{sprache}}</i> & %1";
        HtmlExportOptionen o = festeZeit();
        o.vorlage.ordner = vorlagen.path();
        o.text = true;
        const auto erg = exportiereHtml(v, dir.path(), o);
        QVERIFY2(erg.ok, qPrintable(erg.fehler.join(u'\n')));
        QVERIFY(erg.hinweise.join(u'\n').contains(QStringLiteral("unbekannte Platzhalter")));
        QVERIFY(erg.hinweise.join(u'\n').contains(QStringLiteral("mit leerzeichen.png")));
        QVERIFY(QFile::exists(dir.filePath("vorlage-wappen.png")));
        QVERIFY(!QFile::exists(dir.filePath("vorlage-notiz.txt")));
        QCOMPARE(lies(dir.filePath("eigenes.css")), QStringLiteral(".vorlage-kopf{background:#ffd}"));
        const QString t7 = lies(dir.filePath("turnier-7.html"));
        const QString titel = QStringLiteral("Pokal &lt;i&gt;{{sprache}}&lt;/i&gt; &amp; %1");
        QVERIFY2(t7.contains(QStringLiteral("<div class=\"vorlage-kopf\">\n<a class=\"verein\" href=\"https://verein.example/\">%1</a> "
                                            "<img src=\"vorlage-wappen.png\" alt=\"\"> Hgr. C Standard {{ unbekannt }}\n</div>\n"
                                            "<header class=\"kopf\">")
                                 .arg(titel)),
                 qPrintable(t7.left(1200)));
        QVERIFY(t7.contains(QStringLiteral("<p>Stand 04.10.2026, 18:30 Uhr (de) · <a href=\"index.html\">Start</a></p>\n</div>\n<footer")));
        QVERIFY(t7.contains(QStringLiteral("<link rel=\"stylesheet\" href=\"ergebnisse.css\">\n<link rel=\"stylesheet\" href=\"eigenes.css\">")));
        // Daten bleiben maskiert, auch im Kopf der Seite.
        QVERIFY(!t7.contains(QStringLiteral("<i>")));
        QVERIFY(t7.contains(QStringLiteral("Max &lt;b&gt;&quot;Fett&quot;&lt;/b&gt; &amp; 'Co' %1")));
        // Die Vorlage gilt nur für HTML.
        QVERIFY(!lies(dir.filePath("turnier-7.txt")).contains(QStringLiteral("verein.example")));
        const QString index = lies(dir.filePath("index.html"));
        QVERIFY(index.contains(QStringLiteral("alt=\"\"> %1 {{ unbekannt }}").arg(titel)));
        // Englisch: {{sprache}} folgt der Sprache des Exports.
        QTemporaryDir en;
        HtmlExportOptionen oe = o;
        oe.sprache = HtmlSprache::Englisch;
        QVERIFY(exportiereHtml(v, en.path(), oe).ok);
        QVERIFY(lies(en.filePath("index.html")).contains(QStringLiteral("(en) · <a href=\"index.html\">Start</a>")));

        // Ausdrückliche Schnipsel gehen dem Ordner vor; Standardstil ersetzen.
        HtmlExportOptionen o2 = o;
        o2.vorlage.kopfHtml = QStringLiteral("<strong>{{veranstalter}}</strong>");
        o2.vorlage.stilErsetzen = true;
        const auto zweit = exportiereHtml(v, dir.path(), o2);
        QVERIFY(zweit.ok);
        const QString t7b = lies(dir.filePath("turnier-7.html"));
        QVERIFY(t7b.contains(QStringLiteral("<div class=\"vorlage-kopf\">\n<strong>TSC Beispiel</strong>\n</div>")));
        QVERIFY(!t7b.contains(QStringLiteral("verein.example")));
        QVERIFY(!t7b.contains(QStringLiteral("ergebnisse.css")));
        QVERIFY(zweit.entfernt.contains(QStringLiteral("ergebnisse.css")));

        // Ohne Vorlage: eigene Dateien der Vorlage verschwinden wieder.
        const auto dritt = exportiereHtml(v, dir.path(), festeZeit());
        QVERIFY(dritt.entfernt.contains(QStringLiteral("vorlage-wappen.png")));
        QVERIFY(dritt.entfernt.contains(QStringLiteral("eigenes.css")));
        QVERIFY(!lies(dir.filePath("turnier-7.html")).contains(QStringLiteral("vorlage-kopf")));
        const QStringList fehler = pruefeVerweise(dir.path());
        QVERIFY2(fehler.isEmpty(), qPrintable(fehler.join(u'\n')));
    }

    // Planen schreibt nichts; erst das Ziel „lokaler Ordner“ übernimmt.
    void planUndZiel()
    {
        QTemporaryDir dir;
        const Veranstaltung v = fixture();
        const HtmlExportPlan plan = planeHtmlExport(v, dir.filePath("neu"), festeZeit());
        QVERIFY(plan.fehler.isEmpty());
        QVERIFY(plan.dateien.count(QStringLiteral("index.html")));
        QVERIFY(!QDir(dir.filePath("neu")).exists());
        LokalerOrdner ziel;
        const auto erg = ziel.uebernimm(plan);
        QVERIFY(erg.ok);
        QCOMPARE(erg.dateien.size(), static_cast<int>(plan.dateien.size()));
        QVERIFY(QFile::exists(dir.filePath("neu/.tanzturnier-html")));
        QVERIFY(!planeHtmlExport(v, QString(), festeZeit()).fehler.isEmpty());
    }

    // Automatischer Export nach einer Runde: dieselbe Freigabe wie von Hand –
    // nichts aus laufenden Runden, keine Wertungstabelle vor dem Ende, Phasen
    // und „nur abgeschlossene“ gelten weiter; nur das auslösende Turnier.
    void liveExportHaeltZurueck()
    {
        QTemporaryDir dir;
        Veranstaltung v = fixture();
        HtmlExportOptionen gespeichert;
        gespeichert.text = true;
        LokalerOrdner ziel;
        auto live = [&](int turnierId, const HtmlExportOptionen &o) {
            const HtmlExportOptionen lo = liveExportOptionen(o, turnierId);
            [&] {
                QCOMPARE(lo.umfang, HtmlUmfang::Turnier);
                QVERIFY(lo.nurGeaenderte);
            }();
            return ziel.uebernimm(planeHtmlExport(v, dir.path(), lo));
        };
        // Vorrunde in der Eingabe (Turnier 11): keine Teilsummen.
        auto erg = live(11, gespeichert);
        QVERIFY2(erg.ok, qPrintable(erg.fehler.join(u'\n')));
        QVERIFY(erg.dateien.contains(QStringLiteral("turnier-11-runde-1.txt")));
        QVERIFY(!erg.dateien.contains(QStringLiteral("turnier-7.html"))); // anderes Turnier
        const QString h11 = lies(dir.filePath("turnier-11-runde-1.html"));
        const QString t11 = lies(dir.filePath("turnier-11-runde-1.txt"));
        QVERIFY(h11.contains(QStringLiteral("Die Runde läuft")) && t11.contains(QStringLiteral("Die Runde läuft")));
        QVERIFY(!h11.contains(QStringLiteral("<td class=\"zahl\">")));
        QVERIFY(!t11.contains(QStringLiteral("Summe")) && !t11.contains(QStringLiteral("Kreuze je")));

        // Laufendes Turnier 9 (Endrunde ohne Wertungen): Zwischenstand ohne
        // Plätze der laufenden Runde, keine Wertungstabelle.
        erg = live(9, gespeichert);
        QVERIFY(erg.ok);
        QVERIFY(!QFile::exists(dir.filePath("turnier-9-endrunde.html")));
        QVERIFY(!QFile::exists(dir.filePath("turnier-9-endrunde.txt")));
        const QString t9 = lies(dir.filePath("turnier-9.txt"));
        QVERIFY(t9.contains(QStringLiteral("noch im Turnier")));
        QVERIFY(t9.contains(QStringLiteral("Die Endrunde läuft")));
        // Als abgeschlossen markiert, aber ohne auswertbare Endrunde (Turnier 12).
        erg = live(12, gespeichert);
        QVERIFY(!QFile::exists(dir.filePath("turnier-12-endrunde.txt")));
        QVERIFY(!lies(dir.filePath("turnier-12.txt")).contains(QStringLiteral("noch im Turnier")));

        // Phasen: kein Ergebnis „nach Start“ → auch automatisch keins.
        HtmlExportOptionen ohneErgebnis = gespeichert;
        ohneErgebnis.phasen.ergebnis = {false, false, true};
        ohneErgebnis.phasen.runden = {false, false, true};
        erg = live(9, ohneErgebnis);
        QVERIFY(erg.ok);
        for (const char *f : {"turnier-9.html", "turnier-9.txt"}) {
            const QString s = lies(dir.filePath(f));
            // Der Zustand („läuft – Zwischenstand nach …“) bleibt, die Rangliste nicht.
            QVERIFY2(!s.contains(QStringLiteral("Rangliste")) && !s.contains(QStringLiteral("noch im Turnier")), f);
        }
        QVERIFY(erg.entfernt.contains(QStringLiteral("turnier-9-runde-1.html")));
        // „Nur abgeschlossene Turniere“: das laufende bekommt keine Seite.
        HtmlExportOptionen nurFertige = gespeichert;
        nurFertige.zwischenstaende = false;
        erg = live(9, nurFertige);
        QVERIFY(!QFile::exists(dir.filePath("turnier-9.txt")));
        QVERIFY(!QFile::exists(dir.filePath("turnier-9.html")));

        // Endrunde vollständig gewertet: erst jetzt erscheint die Wertungstabelle.
        Runde &er = v.turniere[2].runden[1];
        for (std::size_t d = 0; d < er.wertungen.size(); ++d)
            for (std::size_t i = 0; i < er.wertungen[d].size(); ++i)
                for (int &w : er.wertungen[d][i])
                    w = static_cast<int>(i) + 1;
        QVERIFY(werteEndrundeImTurnier(v.turniere[2], er).auswertbar);
        erg = live(9, gespeichert);
        QVERIFY(erg.ok);
        QVERIFY(erg.dateien.contains(QStringLiteral("turnier-9-endrunde.txt")));
        QVERIFY(lies(dir.filePath("turnier-9.txt")).contains(QStringLiteral("Ergebnis")));
        // Endergebnis erst mit „Turnier abschließen“: bis dahin wie während der Endrunde, auch beim Export von Hand.
        HtmlExportOptionen spaeter = gespeichert;
        spaeter.endergebnisErstNachAbschluss = true;
        QVERIFY(spaeter.phasen.ergebnis[1]);
        v.turniere[2].ablauf.zustand = Ablaufzustand::Laeuft;
        for (const bool vonHand : {false, true}) {
            erg = vonHand ? exportiereHtml(v, dir.path(), spaeter) : live(9, spaeter);
            QVERIFY(erg.ok);
            QVERIFY(!QFile::exists(dir.filePath("turnier-9-endrunde.html")));
            const QString s = lies(dir.filePath("turnier-9.txt"));
            QVERIFY(!s.contains(QStringLiteral("noch im Turnier")) && !s.contains(QStringLiteral("tanzen noch")) && !s.contains(QStringLiteral("Plätze je Tanz")));
            QVERIFY(s.contains(QStringLiteral("folgt nach dem Turnierende")));
            QVERIFY(lies(dir.filePath("index.txt")).contains(QStringLiteral("Endrunde getanzt – Ergebnis folgt nach dem Turnierende")));
        }
        // Kleines Finale, Disqualifikation in der Endrunde und Beschluss verraten vorher nichts:
        // die Seite ist dieselbe, egal wie die Endrunden ausgegangen sind.
        {
            Veranstaltung w = v;
            Turnier &kt = w.turniere[2];
            const Runde &vor = kt.runden[0];
            Runde klein = kt.runden[1];
            const std::vector<int> gross = klein.startnummern;
            std::vector<int> raus;
            for (int nr : vor.startnummern)
                if (std::find(gross.begin(), gross.end(), nr) == gross.end())
                    raus.push_back(nr);
            const std::size_t n = std::min(raus.size(), gross.size());
            QVERIFY(n >= 2);
            raus.resize(n);
            klein.startnummern = raus;
            for (auto &tanz : klein.wertungen)
                tanz.resize(n);
            klein.plaetze.ab = static_cast<int>(gross.size()) + 1;
            kt.runden[1].plaetze.ab = 1;
            kt.runden.insert(kt.runden.begin() + 1, klein);
            QVERIFY(platzierungAusgewertet(kt));
            QTemporaryDir vergleich;
            HtmlExportOptionen o = festeZeit();
            o.text = true;
            o.endergebnisErstNachAbschluss = true;
            QVERIFY(exportiereHtml(w, vergleich.path(), o).ok);
            const QString vorher = lies(vergleich.filePath("turnier-9.html"));
            QVERIFY(!vorher.contains(QStringLiteral("nach Endrunde")));
            for (Runde *r : {&kt.runden[1], &kt.runden[2]}) {
                for (auto &tanz : r->wertungen)
                    std::reverse(tanz.begin(), tanz.end());
                r->ausfaelle.push_back({r->startnummern.front(), 0, Ausfallart::Disqualifikation, false, ""});
            }
            for (Meldung &m : kt.meldungen)
                m.beschluss.erfasst = true;
            QVERIFY(exportiereHtml(w, vergleich.path(), o).ok);
            QCOMPARE(lies(vergleich.filePath("turnier-9.html")), vorher);
            // Großes Finale läuft noch: auch dann nichts aus dem Kleinen.
            for (auto &tanz : kt.runden[2].wertungen)
                for (auto &reihe : tanz)
                    std::fill(reihe.begin(), reihe.end(), 0);
            QVERIFY(exportiereHtml(w, vergleich.path(), o).ok);
            const QString laeuft = lies(vergleich.filePath("turnier-9.html"));
            QVERIFY(laeuft.contains(QStringLiteral("noch im Turnier")) && !laeuft.contains(QStringLiteral("disqualifiziert (Endrunde)")));
            QVERIFY(!laeuft.contains(QStringLiteral("nach Endrunde")));
        }
        v.turniere[2].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        erg = live(9, spaeter);
        QVERIFY(QFile::exists(dir.filePath("turnier-9-endrunde.html")));
        QVERIFY(lies(dir.filePath("turnier-9.txt")).contains(QStringLiteral("Plätze je Tanz")));
        // Einstellungen: hin und zurück, Unlesbares ergibt die Vorgabe.
        QCOMPARE(htmlPhasenText({}), QStringLiteral("111/100/011/011/001"));
        QCOMPARE(htmlPhasenText(htmlPhasenAusText(QStringLiteral("100/111/001/001/000"))), QStringLiteral("100/111/001/001/000"));
        QCOMPARE(htmlPhasenText(htmlPhasenAusText(QStringLiteral("quatsch"))), htmlPhasenText({}));
        erg = live(9, gespeichert);
        // Unverändert: ein zweiter Lauf schreibt das Turnier nicht neu.
        erg = live(9, gespeichert);
        QVERIFY(!erg.dateien.contains(QStringLiteral("turnier-9.html")));
        QVERIFY(erg.behalten.contains(QStringLiteral("turnier-9-endrunde.txt")));
        QVERIFY(erg.dateien.contains(QStringLiteral("index.html")));
    }

    void zeitplan()
    {
        QTemporaryDir dir;
        Veranstaltung v = fixture();
        const auto block = [&](const char *titel) {
            Zeitplanposition p;
            p.art = Positionsart::FreierBlock;
            p.titel = titel;
            p.dauer = 1800;
            return fuegePositionEin(v, p, "2027-03-13", 0, 0);
        };
        const int eins = block("Eintanzen <A>");
        block("Pause");
        v.zeitplan.tage.front().beginn = "10:00";
        HtmlExportOptionen o;
        o.text = true;
        o.zeitstempel = QDateTime(QDate(2027, 3, 12), QTime(18, 0));
        // Entwurf: keine Seite, kein Verweis.
        QVERIFY(exportiereHtml(v, dir.path(), o).ok);
        QVERIFY(!QFile::exists(dir.filePath("zeitplan.html")));
        QVERIFY(!lies(dir.filePath("index.html")).contains(QStringLiteral("zeitplan.html")));

        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        QVERIFY(exportiereHtml(v, dir.path(), o).ok);
        QString s = lies(dir.filePath("zeitplan.html"));
        QVERIFY(lies(dir.filePath("index.html")).contains(QStringLiteral("href=\"zeitplan.html\"")));
        QVERIFY(s.contains(QStringLiteral("10:30")) && s.contains(QStringLiteral("Eintanzen &lt;A&gt;")));
        QVERIFY(!s.contains(QStringLiteral("Voraussichtlich")) && !s.contains(QStringLiteral("<strong>Stand")));

        // Turniertag: 20 Minuten später, mit deutlichem Stand; auch im Export eines einzelnen Turniers.
        QVERIFY(startePosition(v, eins, "2027-03-13T10:20:00"));
        o.zeitstempel = QDateTime(QDate(2027, 3, 13), QTime(10, 25));
        o.umfang = HtmlUmfang::Turnier;
        o.turnierId = v.turniere.front().id;
        o.nurGeaenderte = true;
        QVERIFY(exportiereHtml(v, dir.path(), o).ok);
        s = lies(dir.filePath("zeitplan.html"));
        QVERIFY(s.contains(QStringLiteral("<strong>Stand 10:25 Uhr.</strong>")));
        QVERIFY(s.contains(QStringLiteral("läuft seit 10:20")) && s.contains(QStringLiteral("10:50")));
        QVERIFY(lies(dir.filePath("zeitplan.txt")).contains(QStringLiteral("Stand 10:25 Uhr.")));
        o.sprache = HtmlSprache::Englisch;
        QVERIFY(exportiereHtml(v, dir.path(), o).ok);
        s = lies(dir.filePath("zeitplan.html"));
        QVERIFY(s.contains(QStringLiteral("As of 10:25.")) && s.contains(QStringLiteral("Break")));

        // Nicht mehr veröffentlicht (neue Planung): Die Seite verschwindet wieder.
        v.zeitplan = {};
        const auto erg = exportiereHtml(v, dir.path(), o);
        QVERIFY(erg.entfernt.contains(QStringLiteral("zeitplan.html")) && !QFile::exists(dir.filePath("zeitplan.html")));
    }

    void beispielexport()
    {
        const QByteArray ziel = qgetenv("TZ_HTML_BEISPIEL");
        if (ziel.isEmpty())
            QSKIP("TZ_HTML_BEISPIEL nicht gesetzt");
        HtmlExportOptionen o;
        o.untertitel = QStringLiteral("Beispielexport mit erfundenen Daten");
        o.text = true; // Textfassung daneben (docs/html-export.md)
        const auto erg = exportiereHtml(fixture(), QString::fromLocal8Bit(ziel), o);
        QVERIFY2(erg.ok, qPrintable(erg.fehler.join(u'\n')));
    }
};

QTEST_GUILESS_MAIN(TestHtml)
#include "tst_html.moc"

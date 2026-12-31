// Alle Wettbewerbsarten aus regelwerk/taf-2027.json einmal durchgetanzt (docs/wettbewerbsarten/taf-disziplinen.md):
// jede Art mit kleinen und großen Feldern vom Anlegen bis zum Gesamtergebnis, dazu Battles (TAF E.1.6, E.1.7.4)
// und Sichtungen (F.2.8.10, D.9.2) mit von Hand gerechneten Werten.
#include "daten/speicher.h"
#include "druck/druck.h"
#include "feed/feed.h"
#include "html/htmlexport.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/freigabe.h"
#include "kern/nachtrag.h"
#include "kern/paarsperre.h"
#include "kern/partnerlosung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/testmodus.h"
#include "kern/verfahren.h"
#include "server/leitungsdaten.h"
#include "server/monitorfolge.h"
#include "server/webserver.h"
#include "tvexport/tvexport.h"
#include "testregelwerk.h"

#include <QGuiApplication>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <functional>
#include <map>
#include <set>

using namespace tz;

namespace {

const std::string kJetzt = "2027-03-06T12:00:00";
const std::set<std::string> kGesperrt{"Acrobatic Dance", "Folklore/Nationale Tänze", "Song & Dance", "Rueda de Casino"};

const Regelwerk &taf()
{
    meldeTestRegelwerkeAn();
    const Regelwerk *r = findeRegelwerk(Verband::TAF, "2027");
    if (!r)
        qFatal("TAF 2027 nicht geladen");
    return *r;
}

Turnier turnier(const Wettbewerbsart &w, const Turnierart &a, int starter, int wr, const std::string &form = {})
{
    Turnier t;
    t.id = 1;
    t.zulassung = "TAF";
    t.verband = "TAF";
    t.wettbewerbsart = w.name;
    t.turnierart = a.name;
    t.turnierform = form.empty() ? w.turnierformen.front().kuerzel : form;
    t.startgruppe = w.startgruppen.empty() ? "" : w.startgruppen.back();
    t.startklasse = w.startklassen.empty() ? "" : w.startklassen.back();
    t.taenze = w.taenzeFuer(a.name, t.startklasse, t.startgruppe);
    for (int i = 1; i <= wr; ++i)
        t.wertungsrichterIds.push_back(i);
    for (int i = 1; i <= starter; ++i) {
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    return t;
}
Turnier turnier(const std::string &art, int starter, int wr)
{
    const Wettbewerbsart *w = taf().wettbewerbsart(art);
    if (!w)
        qFatal("%s fehlt", art.c_str());
    return turnier(*w, w->turnierarten.front(), starter, wr);
}

std::string rundeUnvollstaendig(const Turnier &t, const Runde &r)
{
    const Auswertungsbaustein *b = auswertungDerRunde(r);
    return b && b->unvollstaendig ? b->unvollstaendig(t, r) : std::string("ohne Auswertung");
}

// Tanzt bis zum Schluss; leer = in Ordnung.
std::string tanze(Turnier &t, unsigned saat)
{
    std::string f;
    if (!legeErsteRundeAn(t, false, taf(), &f))
        return "erste Runde: " + f;
    for (std::size_t ri = 0; ri < t.runden.size(); ++ri) {
        if (ri > 9)
            return "endet nicht";
        const int i = static_cast<int>(ri);
        if (t.runden[ri].auslosung.gruppen.empty())
            loseStartfolge(t, i, saat + ri, kJetzt);
        const Runde leer = t.runden[ri];
        for (unsigned versuch = 0; versuch < 300; ++versuch) { // Gleichstand am Schnitt: neu würfeln
            t.runden[ri] = leer;
            fuelleRundeZufaellig(t, i, saat + 97 * versuch + 13 * static_cast<unsigned>(ri));
            if (!istAuswahlrunde(t.runden[ri])
                || (testrundeHatSchnitt(t, i, taf())
                    && (istAjsRunde(t.runden[ri]) ? punkteschnittWahl(t, i, ajsTestziel(t, i, taf()), taf()).alle == ajsTestziel(t, i, taf())
                                                  : schnittanalyse(t, i, taf()).vorschlag >= 0)))
                break;
        }
        if (const std::string u = rundeUnvollstaendig(t, t.runden[ri]); !u.empty())
            return rundenName(t, i) + ": " + u;
        if (!istAuswahlrunde(t.runden[ri]))
            continue;
        int anzahl = 0;
        if (istAjsRunde(t.runden[ri])) {
            anzahl = ajsTestziel(t, i, taf());
        } else {
            const Schnittanalyse a = schnittanalyse(t, i, taf());
            if (a.vorschlag < 0)
                return rundenName(t, i) + ": kein Vorschlag bei " + std::to_string(t.runden[ri].startnummern.size());
            anzahl = a.optionen[static_cast<std::size_t>(a.vorschlag)].paare;
        }
        const std::size_t vorher = t.runden.size();
        if (vorher != ri + 1)
            return rundenName(t, i) + ": Auswahlrunde neben anderen Runden";
        const auto lege = istAjsRunde(t.runden[ri]) ? [](Turnier &x, int r, int k, std::string *g) { return legeFolgerundeNachAjsAn(x, r, k, zielFuerSchnitt(x, r, k, taf()), taf(), g); }
                                                    : [](Turnier &x, int r, int k, std::string *g) { return legeNaechsteRundeAn(x, r, k, zielFuerSchnitt(x, r, k, taf()), taf(), g); };
        if (!redanceOffen(t, i, anzahl + 2, taf()).empty()) // Gleichstand in der Setzliste: begründet ohne Redance
            t.runden[ri].schnittBegruendung = "Test";
        if (!lege(t, i, anzahl, &f))
            return rundenName(t, i) + ", " + std::to_string(anzahl) + " weiter: " + f;
    }
    return {};
}

} // namespace

// Alle Listen, Webseite und Feed: kein Absturz, keine offenen Platzhalter.
void gibAllesAus(Veranstaltung v, const std::string &wo)
{
    v.titel = "Probe";
    v.datumVon = v.datumBis = v.turniere[0].datum = "2027-03-06";
    v.regelwerk.taf = "2027";
    static const QRegularExpression offen(QStringLiteral("%[1-9]"));
    for (int l = 0; l <= static_cast<int>(Liste::Partnerliste); ++l)
        for (int ri = 0; ri < static_cast<int>(v.turniere[0].runden.size()); ++ri)
            for (const DruckSprache s : {DruckSprache::Deutsch, DruckSprache::Englisch}) {
                Druckauftrag a;
                a.liste = static_cast<Liste>(l);
                a.turnierIndex = 0;
                a.rundenIndex = ri;
                a.sprache = s;
                const Dokument d = erzeuge(v, a);
                for (const Abschnitt &x : d.abschnitte)
                    for (const Zeile &z : x.zeilen)
                        QVERIFY2(!z.zellen.join(u'|').contains(offen), qPrintable(QString::fromStdString(wo) + QStringLiteral("Liste %1: ").arg(l) + z.zellen.join(u'|')));
            }
    QTemporaryDir o;
    QVERIFY2(exportiereHtml(v, o.path(), {}).ok, wo.c_str());
    QVERIFY2(!feedDokumente(v, {}).empty(), wo.c_str());
}

// Webseiten des abgeschlossenen Turniers: Dateiname → Inhalt.
std::map<QString, QString> webseite(Turnier t, const HtmlExportOptionen &o = {})
{
    t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    t.datum = "2027-03-06";
    Veranstaltung v;
    v.titel = "Probe";
    v.datumVon = v.datumBis = t.datum;
    v.regelwerk.taf = "2027";
    v.turniere = {t};
    std::map<QString, QString> l;
    QTemporaryDir dir;
    for (const auto &[datei, inhalt] : planeHtmlExport(v, dir.path(), o).dateien)
        if (datei.endsWith(QStringLiteral(".html")))
            l[datei] = QString::fromUtf8(inhalt);
    return l;
}

// Datenzeilen: alle Arten, die das Regelwerk freigibt.
void offeneArten(const std::function<bool(const Wettbewerbsart &)> &wahl = {})
{
    QTest::addColumn<QString>("art");
    for (const Wettbewerbsart &w : taf().wettbewerbsarten)
        if (!kGesperrt.contains(w.name) && (!wahl || wahl(w)))
            QTest::newRow(w.name.c_str()) << QString::fromStdString(w.name);
}

class TstTafarten : public QObject
{
    Q_OBJECT

private slots:
    void jedeArt_data()
    {
        QTest::addColumn<QString>("art");
        for (const Wettbewerbsart &w : taf().wettbewerbsarten)
            QTest::newRow(w.name.c_str()) << QString::fromStdString(w.name);
    }
    // Bei jeder Feldgröße: jeder Starter bekommt genau einen Platz, die Plätze sind lückenlos, Speichern ändert nichts.
    void jedeArt()
    {
        QFETCH(QString, art);
        const Wettbewerbsart &w = *taf().wettbewerbsart(art.toStdString());
        QVERIFY(!w.turnierarten.empty() && !w.turnierformen.empty());
        const bool gesperrt = kGesperrt.contains(w.name);
        // Die erste Art eines Ablaufs mit allen Feldgrößen, weitere mit demselben Ablauf nur stichprobenweise.
        static std::set<std::string> gesehen;
        const Artablauf *ab = taf().ablaeufe.art(w.name);
        const bool neu = gesehen.insert((ab ? ab->ablauf : w.name) + "/" + std::to_string(w.turnierarten.front().taenze.size())).second;
        const std::vector<int> felder = neu ? std::vector<int>{1, 2, 5, 7, 8, 9, 13, 16, 17, 26, 40, 60, 110} : std::vector<int>{2, 9, 17, 40};
        for (const Turnierart &a : w.turnierarten)
            for (int n : felder) {
                Turnier t = turnier(w, a, std::max(2, n), 5);
                if (n == 1) // einer von zweien ist am Turniertag da
                    t.meldungen.back().anwesenheit = Anwesenheit::FehltEntschuldigt;
                const std::string wo = w.name + ", " + a.name + ", " + std::to_string(n) + " Starter: ";
                QVERIFY2(!t.taenze.empty(), wo.c_str());
                const std::string f = tanze(t, static_cast<unsigned>(1000 + n));
                if (gesperrt) {
                    QVERIFY2(!f.empty() && t.runden.empty(), wo.c_str());
                    continue;
                }
                QVERIFY2(f.empty(), (wo + f).c_str());
                const Gesamtergebnis g = gesamtergebnisImTurnier(t);
                QVERIFY2(g.zeilen.size() == static_cast<std::size_t>(n), (wo + "Gesamtergebnis mit " + std::to_string(g.zeilen.size())).c_str());
                const bool sichtung = istSichtung(t);
                if (sichtung) // eine Klasse je Starter, keine Plätze
                    QCOMPARE(sichtungsklassen(t).size(), static_cast<std::size_t>(n));
                std::vector<int> belegt(static_cast<std::size_t>(n), 0);
                for (const Ergebniszeile &z : g.zeilen) {
                    if (sichtung) {
                        QVERIFY2(z.platz.ohnePlatz(), wo.c_str());
                        continue;
                    }
                    QVERIFY2(z.platz.von >= 1 && z.platz.bis <= n, (wo + "Nr. " + std::to_string(z.startnummer) + " Platz " + platzText(z.platz)).c_str());
                    ++belegt[static_cast<std::size_t>(z.platz.von) - 1];
                }
                for (int p = 0, i = 0; i < n; ++i) { // geteilte Plätze belegen so viele, wie sich teilen
                    if (belegt[static_cast<std::size_t>(i)] > 0)
                        QVERIFY2(p == i, (wo + "Lücke vor Platz " + std::to_string(i + 1)).c_str());
                    p += belegt[static_cast<std::size_t>(i)];
                }
                if (n == 17) {
                    Veranstaltung v, x;
                    v.kennung = "t";
                    v.turniere = {t};
                    QString fehler;
                    QVERIFY2(ausJson(nachJson(v), x, &fehler), qPrintable(fehler));
                    QCOMPARE(nachJson(x), nachJson(v));
                    if (neu)
                        gibAllesAus(v, wo);
                }
            }
    }

    // E.1.6: A = 4, B = 3, C = 2, D = 1, X = 0,5. Gleiche Summe: Zahl der Buchstaben, dann Summe der Punkte.
    void setzliste()
    {
        Turnier t = turnier("Breaking Solo Girl", 6, 3);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, taf(), &f), f.c_str());
        Runde &r = t.runden[0];
        const auto gib = [&](int nr, std::vector<std::pair<int, int>> w) { // Punkte, Buchstabe in Hundertsteln
            for (std::size_t j = 0; j < w.size(); ++j)
                setzeAjsWerte(r.ajs, 0, nr, static_cast<int>(j) + 1, {100 * w[j].first, w[j].second});
        };
        gib(1, {{9, 400}, {9, 400}, {9, 400}}); // 12
        gib(2, {{8, 300}, {8, 300}, {8, 200}}); // 8 aus drei Buchstaben
        gib(3, {{8, 400}, {8, 400}, {3, 0}});   // 8 aus zweien
        gib(4, {{5, 100}, {5, 100}, {5, 100}}); // 3, 15 Punkte
        gib(5, {{6, 100}, {5, 100}, {5, 100}}); // 3, 16 Punkte
        gib(6, {{2, 50}, {2, 50}, {2, 50}});    // 1,5
        const AjsAuswertung e = werteAjsRunde(t, r);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        std::vector<int> folge;
        for (std::size_t i : e.rangfolge)
            folge.push_back(e.paare[i].startnummer);
        QCOMPARE(folge, (std::vector<int>{1, 2, 3, 5, 4, 6}));
        QCOMPARE(e.paare[1].buchstaben, 3);
        QCOMPARE(e.paare[2].buchstaben, 2);
        QCOMPARE(e.paare[0].gesamt, 12000);
        QCOMPARE(e.paare[5].gesamt, 1500);
    }

    // Vorläufig gesperrt (kern/paarsperre.h): in keiner öffentlichen Ausgabe, die Plätze der anderen bleiben.
    void gesperrtNirgends_data()
    {
        QTest::addColumn<QString>("art");
        QTest::addColumn<bool>("hoffnung");
        QTest::newRow("Discofox") << "Discofox" << false;
        QTest::newRow("Hoffnungsrunde") << "Discofox" << true;
        for (const char *a : {"Breaking Solo Boy", "Breaking Crew", "Discofox Sichtung", "Ballett Duo"})
            QTest::newRow(a) << a << false;
    }
    void gesperrtNirgends()
    {
        QFETCH(QString, art);
        QFETCH(bool, hoffnung);
        constexpr int nr = 40173;
        Veranstaltung v;
        v.kennung = "t";
        v.titel = "Probe";
        v.datumVon = v.datumBis = "2027-03-06";
        v.regelwerk.taf = "2027";
        Turnier t = turnier(art.toStdString(), 17, 5);
        t.titel = "Probe";
        t.datum = v.datumVon;
        t.meldungen[2].startnummer = nr;
        for (int i = 1; i <= 17; ++i) {
            Starter s;
            s.id = i;
            s.globaleNummer = i == 3 ? nr : i;
            s.partner.nachname = s.partnerin.nachname = i == 3 ? "Zyxgeheim" : "Muster" + std::to_string(i);
            s.gesperrt = i == 3;
            v.starter.push_back(s);
        }
        for (int i = 1; i <= 5; ++i)
            v.wertungsrichter.push_back({i, std::string(1, static_cast<char>('A' + i - 1)), "Richter", {}, ""});
        std::string f;
        if (hoffnung) { // die Nummer kommt direkt weiter
            QVERIFY2(legeErsteRundeAn(t, false, taf(), &f), f.c_str());
            Runde &r = t.runden[0];
            for (auto &tanz : r.wertungen)
                for (std::size_t s = 0; s < tanz.size(); ++s)
                    for (std::size_t w = 0; w < 5; ++w)
                        tanz[s][w] = r.startnummern[s] == nr || s < 5 || (s < 11 && w < 2);
            r.erfassteZettel = t.wertungsrichterIds;
            r.zettelstandBekannt = true;
            QVERIFY2(legeHoffnungsrundeAn(t, 0, 6, 4, taf(), &f), f.c_str());
            QVERIFY(std::find(t.runden[1].direktWeiter.begin(), t.runden[1].direktWeiter.end(), nr) != t.runden[1].direktWeiter.end());
        } else {
            f = tanze(t, 5);
            QVERIFY2(f.empty(), f.c_str());
            t.runden.back().verwarnungen.push_back({nr, "Test"});
        }
        v.turniere = {t};
        const auto plaetze = [nr](const Gesamtergebnis &g) {
            std::map<int, std::pair<int, int>> m;
            for (const Ergebniszeile &z : g.zeilen)
                m[z.startnummer] = {z.platz.von, z.platz.bis};
            m.erase(nr);
            return m;
        };
        for (const bool zu : {false, true}) {
            v.starter[2].gesperrt = zu;
            if (!hoffnung) {
                v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
                v.turniere[0].ablauf.schritt = Ablaufschritt::Turnierende;
                v.turniere[0].ablauf.ende = kJetzt;
            }
            std::map<QString, QByteArray> a;
            QTemporaryDir o;
            HtmlExportOptionen h;
            h.text = true;
            h.ergebnisErstNachAbschluss = false;
            h.phasen.ergebnis = h.phasen.runden = h.phasen.endrundentabelle = {true, true, true};
            for (const auto &[name, inhalt] : planeHtmlExport(v, o.path(), h).dateien)
                a[QStringLiteral("html/") + name] = inhalt;
            for (const FeedDokument &d : feedDokumente(v, {}))
                a[QStringLiteral("feed/") + d.name()] = QJsonDocument(d.inhalt).toJson();
            Monitorauswahl wahl;
            wahl.ausgeschiedene = true;
            wahl.turnierIds = {1};
            a["monitor"] = QJsonDocument(monitorJson(monitorfolge(v, wahl, kJetzt))).toJson();
            a["web"] = QJsonDocument(oeffentlichesErgebnis(v, v.turniere[0])).toJson();
            QStringList verraten;
            for (const auto &[name, inhalt] : a)
                if (inhalt.contains("Zyxgeheim") || inhalt.contains(QByteArray::number(nr)))
                    verraten << name;
            QVERIFY2(verraten.isEmpty() == zu, qPrintable(verraten.join(u' ')));
        }
        const OeffentlicheFassung o(v);
        QCOMPARE(plaetze(gesamtergebnisImTurnier(o.v().turniere[0])), plaetze(gesamtergebnisImTurnier(v.turniere[0])));
    }

    // L.3.2 b: Bei eigener Musik kommt ohne Majorität niemand weiter, auch wenn weniger übrig bleiben als angestrebt.
    void pflichtmajoritaet()
    {
        for (const int gleiche : {3, 8}) { // hinter den neun mit drei Kreuzen drei bzw. acht mit zweien
            Turnier t = turnier("Ballett Duo", 20, 5);
            std::string f;
            QVERIFY2(legeErsteRundeAn(t, false, taf(), &f), f.c_str());
            Runde &r = t.runden[0];
            r.wertungen.assign(1, std::vector<std::vector<int>>(20, std::vector<int>(5, 0)));
            for (int s = 0; s < 20; ++s)
                for (int w = 0; w < (s < 9 ? 3 : s < 9 + gleiche ? 2 : 1); ++w)
                    r.wertungen[0][static_cast<std::size_t>(s)][static_cast<std::size_t>(w)] = 1;
            r.erfassteZettel = t.wertungsrichterIds;
            r.zettelstandBekannt = true;
            const Schnittanalyse a = schnittanalyse(t, 0, taf());
            QVERIFY(a.vorschlag >= 0);
            QCOMPARE(a.optionen[static_cast<std::size_t>(a.vorschlag)].paare, 9);
            for (const Schnittoption &o : a.optionen)
                QCOMPARE(o.zulaessigkeit == Zulaessigkeit::Unzulaessig, o.paare > 9);
            for (int k : hoffnungsrundenangebot(t, 0, taf()).direkt)
                QVERIFY(k <= 9);
        }
    }

    // L.3.2: Wer die Majorität hat, kommt weiter, solange die Rundenstärke reicht (TAF-A51): 14 statt 12 von 20.
    void majoritaetUeberDemTeiler()
    {
        const auto analyse = [](int mit) {
            Turnier t = turnier("Ballett Duo", 20, 5);
            std::string f;
            if (!legeErsteRundeAn(t, false, taf(), &f))
                return Schnittanalyse{};
            Runde &r = t.runden[0];
            r.wertungen.assign(1, std::vector<std::vector<int>>(20, std::vector<int>(5, 0)));
            for (int s = 0; s < 20; ++s)
                for (int w = 0; w < (s < 6 ? 5 : s < 12 ? 4 : s < mit ? 3 : 1); ++w)
                    r.wertungen[0][static_cast<std::size_t>(s)][static_cast<std::size_t>(w)] = 1;
            r.erfassteZettel = t.wertungsrichterIds;
            r.zettelstandBekannt = true;
            return schnittanalyse(t, 0, taf());
        };
        const auto option = [](const Schnittanalyse &a, int k) {
            const auto it = std::find_if(a.optionen.begin(), a.optionen.end(), [k](const Schnittoption &o) { return o.paare == k; });
            return it == a.optionen.end() ? Schnittoption{} : *it;
        };
        const Schnittanalyse a = analyse(14);
        QVERIFY(a.vorschlag >= 0);
        QCOMPARE(a.optionen[static_cast<std::size_t>(a.vorschlag)].paare, 14);
        QCOMPARE(a.basis.starter.size(), std::size_t(14));
        QVERIFY(option(a, 14).zulaessigkeit == Zulaessigkeit::Zulaessig);
        QVERIFY(!a.basis.platzgleichheitAmTeiler);
        // Wer nur 12 nimmt, liest, dass 14 die Majorität haben, und braucht eine Begründung.
        QVERIFY(option(a, 12).zulaessigkeit == Zulaessigkeit::Turnierleitung);
        QVERIFY(option(a, 12).begruendung.find("14") != std::string::npos);
        // Mehr, als die Tabelle zulässt: wie bisher nach Kreuzsumme, der Grund nennt die Zahl (TAF-A47).
        const Schnittanalyse b = analyse(16);
        QVERIFY(b.vorschlag >= 0);
        QCOMPARE(b.optionen[static_cast<std::size_t>(b.vorschlag)].paare, 12);
        QVERIFY(option(b, 12).begruendung.find("16") != std::string::npos);
    }

    // Kampflos: Der Gegner kommt weiter, nicht der Verlierer mit den meisten Stimmen. Zwischenstand wie Gesamtergebnis.
    void kampflos()
    {
        Turnier t = turnier("Breaking Solo Boy", 12, 5);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, taf(), &f), f.c_str());
        for (int nr = 1; nr <= 12; ++nr) // Startnummer = Setzplatz; 9 und 10 mit Summe 2,5 und verschiedenen Punkten
            for (int id = 1; id <= 5; ++id)
                setzeAjsWerte(t.runden[0].ajs, 0, nr, id, {100 * std::vector<int>{10, 9, 9, 8, 8, 7, 7, 6, 6, 5, 4, 3}[static_cast<std::size_t>(nr) - 1], nr <= 2 ? 400 : nr <= 4 ? 300 : nr <= 6 ? 200 : nr <= 8 ? 100 : 50});
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 8, zielFuerSchnitt(t, 0, 8, taf()), taf(), &f), f.c_str());
        const auto platz = [&](const Gesamtergebnis &g, int nr) {
            for (const Ergebniszeile &z : g.zeilen)
                if (z.startnummer == nr)
                    return z.platz;
            return Platzbereich{};
        };
        QCOMPARE(platz(gesamtergebnisImTurnier(t), 9), (Platzbereich{9, 9}));
        QCOMPARE(platz(gesamtergebnisImTurnier(t), 10), (Platzbereich{10, 10}));
        Runde &r = t.runden[1];
        r.ausfaelle.push_back({1, 0, Ausfallart::NichtAngetreten, {}, {}});
        r.wertungen.assign(1, std::vector<std::vector<int>>(8, std::vector<int>(5, 0)));
        for (const auto &[nr, n] : std::map<int, int>{{4, 3}, {5, 2}, {3, 5}, {2, 5}})
            for (int w = 0; w < n; ++w)
                r.wertungen[0][static_cast<std::size_t>(nr) - 1][static_cast<std::size_t>(nr == 5 ? 4 - w : w)] = 1;
        r.erfassteZettel = t.wertungsrichterIds;
        r.zettelstandBekannt = true;
        QCOMPARE(rundeUnvollstaendig(t, r), std::string());
        QCOMPARE(feldDerFolgerunde(t, 1, 4, taf()), (std::vector<int>{2, 3, 4, 8}));
        QVERIFY2(legeNaechsteRundeAn(t, 1, 4, zielFuerSchnitt(t, 1, 4, taf()), taf(), &f), f.c_str());
        QCOMPARE(t.runden[2].startnummern, (std::vector<int>{2, 3, 4, 8}));
        const Gesamtergebnis g = gesamtergebnisImTurnier(t), z = zwischenergebnis(t, 2, taf());
        for (int nr : {5, 6, 7, 9, 10, 11, 12})
            QCOMPARE(platz(z, nr), platz(g, nr));
        QCOMPARE(platz(z, 6).von + 1, platz(z, 7).von);

        // Nur Kreuzsummen erfasst: 3:3 bei fünf Stimmen geht nicht.
        Turnier s = t;
        s.runden.resize(2);
        s.runden[1].ausfaelle.clear();
        s.runden[1].eingabeart = Eingabeart::Kreuzsumme;
        s.runden[1].kreuzsummen = {5, 5, 5, 3, 3, 0, 0, 0};
        QVERIFY(rundeUnvollstaendig(s, s.runden[1]).find("mehr Kreuze als die 5") != std::string::npos);
        s.runden[1].kreuzsummen = {5, 5, 5, 2, 3, 0, 0, 0};
        QCOMPARE(rundeUnvollstaendig(s, s.runden[1]), std::string());
        QCOMPARE(feldDerFolgerunde(s, 1, 4, taf()), (std::vector<int>{1, 2, 3, 5}));
    }

    // Crews: Um Platz 3 tanzen die Nächsten der Setzliste. Stehen Platz 4 und 5 gleich, braucht es erst einen Redance.
    void crewsGleichstand()
    {
        Turnier t = turnier("Breaking Crew", 6, 3);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, taf(), &f), f.c_str());
        for (int nr = 1; nr <= 6; ++nr)
            for (int id = 1; id <= 3; ++id)
                setzeAjsWerte(t.runden[0].ajs, 0, nr, id, {nr == 5 ? 600 : 1000 - 100 * nr, nr <= 1 ? 400 : nr == 2 ? 300 : nr == 3 ? 200 : 50});
        QVERIFY(!legeFolgerundeNachAjsAn(t, 0, 2, zielFuerSchnitt(t, 0, 2, taf()), taf(), &f));
        QVERIFY2(f.find("Redance") != std::string::npos, f.c_str());
        const Stichrundenanlass a = redanceAmSchnitt(t, 0, 4, taf());
        QCOMPARE(a.startnummern, (std::vector<int>{4, 5}));
        QVERIFY2(legeStichrundeAn(t, a, kJetzt, "Supervisor", taf(), &f), f.c_str());
        for (auto &tanz : t.stichrunden.back().wertungen)
            tanz = {{2, 2, 2}, {1, 1, 1}};
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 2, zielFuerSchnitt(t, 0, 2, taf()), taf(), &f), f.c_str());
        QCOMPARE(t.runden[1].startnummern, (std::vector<int>{3, 5}));
    }

    // Prüfrunde 2026-12-31, TAF-3: Gleichstand auf Setzplatz 1 und 2 wurde still ausgelost. Der Setzplatz bestimmt den Gegner
    // (TAF E.1.6 Nr. 3): Das Halbfinale gibt es erst nach dem Redance oder mit begründetem Verzicht.
    void gleicheSetzplaetzeBrauchenRedance()
    {
        Turnier t = turnier("Breaking Solo Girl", 8, 3);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, taf(), &f), f.c_str());
        for (int nr = 1; nr <= 8; ++nr)
            for (int id = 1; id <= 3; ++id)
                setzeAjsWerte(t.runden[0].ajs, 0, nr, id, {nr <= 2 ? 1000 : 1000 - 100 * nr, nr <= 2 ? 400 : nr == 3 ? 300 : nr == 4 ? 200 : 50});
        QCOMPARE(redanceAmSchnitt(t, 0, 4, taf()).startnummern, (std::vector<int>{1, 2}));
        const auto lege = [&f](Turnier &x) { return legeFolgerundeNachAjsAn(x, 0, 4, zielFuerSchnitt(x, 0, 4, taf()), taf(), &f); };
        QVERIFY(!lege(t));
        QVERIFY2(f.find("Redance") != std::string::npos && f.find("1, 2") != std::string::npos, f.c_str());
        QCOMPARE(t.runden.size(), std::size_t(1));
        Turnier verzicht = t;
        verzicht.runden[0].schnittBegruendung = "Zeitplan";
        QVERIFY2(lege(verzicht), f.c_str());
        QCOMPARE(verzicht.runden[0].schnittBegruendung, std::string("Zeitplan")); // für den Turnierbericht
        // Angesetzt, aber noch nicht getanzt: weiter gesperrt.
        QVERIFY2(legeStichrundeAn(t, redanceAmSchnitt(t, 0, 4, taf()), kJetzt, "Supervisor", taf(), &f), f.c_str());
        QVERIFY(!lege(t));
        for (auto &tanz : t.stichrunden.back().wertungen)
            tanz = {{2, 2, 2}, {1, 1, 1}};
        QVERIFY2(lege(t), f.c_str());
        QCOMPARE(t.runden[1].startnummern, (std::vector<int>{1, 2, 3, 4}));
        // Setzplatz 1 (Nr. 2) trifft auf den Vierten, gleich mit welchem Los.
        for (std::uint64_t los = 1; los <= 20; ++los) {
            setzeBegegnungen(t, 1, los, kJetzt);
            for (const std::vector<int> &p : t.runden[1].auslosung.gruppen.front())
                if (std::count(p.begin(), p.end(), 2))
                    QVERIFY(std::count(p.begin(), p.end(), 4));
        }
    }

    // TAF-A38, TAF-A49: In einem Battle rückt niemand nach, auch nicht der Verlierer der vorigen Runde.
    void battleOhneNachruecken()
    {
        Turnier t = turnier("Breaking Solo Boy", 8, 5);
        QCOMPARE(tanze(t, 4711), std::string());
        int begegnungen = 0;
        for (int ri = 1; ri < static_cast<int>(t.runden.size()); ++ri)
            if (t.runden[static_cast<std::size_t>(ri)].begegnungen) {
                ++begegnungen;
                QVERIFY(nachrueckKandidaten(t, ri).empty());
            }
        QVERIFY(begegnungen > 0);
        Turnier d = turnier("Discofox", 20, 5);
        QCOMPARE(tanze(d, 4711), std::string());
        QVERIFY(!nachrueckKandidaten(d, 1).empty());
    }

    // Sichtung: keine Siegerehrung, keine Urkunden, keine Medaillen.
    void sichtungOhnePlaetze()
    {
        Turnier t = turnier("Discofox Sichtung", 8, 5);
        QCOMPARE(tanze(t, 4711), std::string());
        QVERIFY(istSichtung(t));
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        Veranstaltung v;
        v.kennung = "s";
        v.regelwerk.taf = "2027";
        for (int i = 1; i <= 8; ++i) {
            Starter s;
            s.id = i;
            s.verein.name = "TSC Probe";
            v.starter.push_back(s);
        }
        v.turniere = {t};
        for (const Liste l : {Liste::Siegerehrungsliste, Liste::Urkunden, Liste::Medaillenspiegel}) {
            Druckauftrag a;
            a.liste = l;
            a.turnierIndex = l == Liste::Medaillenspiegel ? -1 : 0;
            const Dokument d = erzeuge(v, a);
            if (l != Liste::Medaillenspiegel)
                QVERIFY2(!d.fehler.isEmpty(), qPrintable(QString::number(static_cast<int>(l))));
            for (const Abschnitt &x : d.abschnitte)
                for (const Zeile &z : x.zeilen)
                    QVERIFY2(!z.zellen.join(u'|').contains(QStringLiteral("TSC Probe")), qPrintable(z.zellen.join(u'|')));
        }
        // Ergebnisliste: je Starter eine Klasse, keine Spalte „Platz“.
        const Dokument liste = ergebnisliste(v, 0);
        QVERIFY2(liste.fehler.isEmpty(), qPrintable(liste.fehler));
        QCOMPARE(liste.abschnitte.size(), 1);
        QCOMPARE(liste.abschnitte[0].spalten.back().titel, QStringLiteral("Klasse"));
        QCOMPARE(liste.abschnitte[0].zeilen.size(), 8);
        const std::map<int, std::string> klassen = sichtungsklassen(t);
        for (const Zeile &z : liste.abschnitte[0].zeilen)
            QCOMPARE(z.zellen.back(), QString::fromStdString(klassen.at(z.zellen.front().toInt())));
        const Dokument wertung = erzeuge(v, {Liste::AjsErgebnis, 0, 0});
        QVERIFY2(wertung.fehler.isEmpty(), qPrintable(wertung.fehler));
        for (const Abschnitt &x : wertung.abschnitte)
            QVERIFY2(!x.hinweise.join(u'|').contains(QStringLiteral("geteilt")), qPrintable(x.hinweise.join(u'|')));
        // Webseite: Klasse statt Platz, kein Podest.
        v.titel = "Probe";
        v.datumVon = v.datumBis = v.turniere[0].datum = "2027-03-06";
        QTemporaryDir o;
        QVERIFY(exportiereHtml(v, o.path(), {}).ok);
        static const QRegularExpression platz(QStringLiteral("Platz \\d|class=\"platz[123]|>\\d+\\.(–\\d+\\.)?</td>"));
        bool klasse = false;
        for (const QFileInfo &fi : QDir(o.path()).entryInfoList({QStringLiteral("*.html")}, QDir::Files)) {
            QFile f(fi.filePath());
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QString html = QString::fromUtf8(f.readAll());
            klasse |= html.contains(QStringLiteral(">Klasse</th>"));
            const auto m = platz.match(html);
            QVERIFY2(!m.hasMatch(), qPrintable(fi.fileName() + u' ' + html.mid(std::max<qsizetype>(0, m.capturedStart() - 150), 250)));
        }
        QVERIFY(klasse);
    }

    // Prüfrunde 2026-12-31, TAF-5: Die Ergebnisseiten erklärten DTV-Klassen, die der Battles Kreuze und Skating.
    void webseiteErklaertTafRegeln_data() { offeneArten(); }
    void webseiteErklaertTafRegeln()
    {
        QFETCH(QString, art);
        const bool battle = art.startsWith(QStringLiteral("Breaking")) || art.contains(QStringLiteral("Battle"));
        for (int starter : {2, 9}) {
            Turnier t = turnier(art.toStdString(), starter, 5);
            QCOMPARE(tanze(t, 4711), std::string());
            HtmlExportOptionen o;
            o.wertungenAuchGegenRegel = true; // auch die Seiten mit den Einzelwertungen
            for (const auto &[datei, html] : webseite(t, o)) {
                QVERIFY2(!html.contains(QStringLiteral("Hauptgruppe")) && !html.contains(QStringLiteral("von D über C")), qPrintable(datei));
                QVERIFY2(!battle || (!html.contains(QStringLiteral("Kreuz")) && !html.contains(QStringLiteral("Endrunde setzt"))), qPrintable(datei));
                if (datei == QStringLiteral("turnier-1.html") && !istSichtung(t))
                    QVERIFY(html.contains(QStringLiteral("Mini Kids")) && html.contains(QStringLiteral("Mehrheit aller Wertungsrichter")) == battle);
            }
        }
    }
    void webseiteNenntTafKlassen()
    {
        for (const char *klasse : {"C", "S"}) {
            Turnier t = turnier("Discofox", 9, 5);
            t.startklasse = klasse;
            QCOMPARE(tanze(t, 4711), std::string());
            QVERIFY(webseite(t).at(QStringLiteral("turnier-1.html")).contains(QStringLiteral("von C über B und A bis S")));
        }
    }

    // Prüfrunde 2026-12-31, TAF-1: Unter der Klassenliste standen Plätze, Punkte und ein Satz zur WDSF. Punkte und Platzierungen bleiben
    // intern (TAF K.2, D.9.2), auch die Reihenfolge verrät sie nicht.
    void webseiteDerSichtung_data()
    {
        offeneArten([](const Wettbewerbsart &w) { return QString::fromStdString(w.name).contains(QStringLiteral("Sichtung")); });
    }
    void webseiteDerSichtung()
    {
        QFETCH(QString, art);
        Turnier t = turnier(art.toStdString(), 9, 5);
        QCOMPARE(tanze(t, 4711), std::string());
        QVERIFY(istSichtung(t));
        const auto seiten = webseite(t);
        for (const auto &[datei, html] : seiten)
            for (const char *wort : {"Plätze je Tanz", "WDSF", "Punkte", "Summe"})
                QVERIFY2(!html.contains(QString::fromUtf8(wort)), qPrintable(datei + u' ' + QString::fromUtf8(wort)));
        const QString &html = seiten.at(QStringLiteral("turnier-1.html"));
        std::map<std::string, int> letzte; // je Klasse die letzte Startnummer
        static const QRegularExpression zeile(QStringLiteral("<tr id=\"t1-nr-(\\d+)\"><td class=\"f1\">([^<]*)</td>"));
        int zeilen = 0;
        for (auto it = zeile.globalMatch(html); it.hasNext(); ++zeilen) {
            const auto m = it.next();
            const int nr = m.captured(1).toInt();
            const std::string klasse = m.captured(2).toStdString();
            QCOMPARE(klasse, sichtungsklassen(t).at(nr));
            QVERIFY2(letzte[klasse] < nr, qPrintable(art));
            letzte[klasse] = nr;
        }
        QCOMPARE(zeilen, 9);
    }

    // Prüfrunde 2, R2-AG-3: Web-JSON, TV-Export und Tablet nannten Punkte und Plätze der Sichtung, Monitor, Ergebnisdaten und
    // Ergebnisliste ordneten nach dem Rechenwert.
    void sichtungNennNurKlassen()
    {
        Turnier t;
        std::vector<int> soll; // beste Klasse zuerst, darin nach Startnummer
        for (unsigned saat = 4711; saat < 4760; ++saat) { // Einstufung nach der Punktsumme: ein Feld, in dem deren Reihenfolge eine andere ist
            t = turnier("Show Dance Formation Sichtung", 9, 5);
            QCOMPARE(tanze(t, saat), std::string());
            const Gesamtergebnis roh = gesamtergebnisImTurnier(t, taf()), klassen = nachKlassen(t, roh);
            soll.clear();
            for (const Ergebniszeile &z : klassen.zeilen)
                soll.push_back(z.startnummer);
            std::vector<int> rang;
            for (const Ergebniszeile &z : roh.zeilen)
                rang.push_back(z.startnummer);
            if (rang != soll)
                break;
            soll.clear();
        }
        QCOMPARE(soll.size(), std::size_t(9));
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        t.datum = "2027-03-06";
        t.runden[0].beendet = "2027-03-06T11:00:00";
        const std::map<int, std::string> klassen = sichtungsklassen(t);
        Veranstaltung v;
        v.titel = "Probe";
        v.datumVon = v.datumBis = t.datum;
        v.regelwerk.taf = "2027";
        for (int i = 1; i <= 9; ++i) {
            Starter s;
            s.id = i;
            s.partner.nachname = "Probe" + std::to_string(i);
            v.starter.push_back(s);
        }
        v.turniere = {t};
        const auto pruefe = [&](const QJsonArray &zeilen, const char *nummer, const char *klasse) {
            std::vector<int> n;
            for (const QJsonValue &x : zeilen) {
                n.push_back(x[QLatin1String(nummer)].toInt());
                QCOMPARE(x[QLatin1String(klasse)].toString().toStdString(), klassen.at(n.back()));
                for (const char *intern : {"platz", "platzText", "punkte", "tanzpunkte", "summe", "geteilt", "rank", "total", "dancePoints"})
                    QVERIFY2(!x.toObject().contains(QLatin1String(intern)), intern);
            }
            QCOMPARE(n, soll);
        };
        const QJsonObject web = oeffentlichesErgebnis(v, v.turniere[0]);
        QCOMPARE(web["art"].toString(), QStringLiteral("sichtung"));
        pruefe(web["starter"].toArray(), "startnummer", "klasse");
        const QJsonObject tablet = leitungTeil(v, v.turniere[0], QStringLiteral("ergebnis"), -1);
        QVERIFY(tablet["sichtung"].toBool());
        pruefe(tablet["zeilen"].toArray(), "startnummer", "klasse");
        for (const QJsonValue &x : leitungTeil(v, v.turniere[0], QStringLiteral("wertung"), 0)["zeilen"].toArray())
            QVERIFY(!x.toObject().contains("platz") && x.toObject().contains("klasse"));
        int doku = 0;
        for (const FeedDokument &d : feedDokumente(v))
            if (d.art == QStringLiteral("round") || d.art == QStringLiteral("ranking")) {
                ++doku;
                pruefe(d.inhalt["results"].toArray(), "number", "class");
            }
        QCOMPARE(doku, 2);
        const TvExportPlan tv = planeTvExport(v, QStringLiteral("/nirgends"));
        for (const char *datei : {"turnier-1/current/data.csv", "turnier-1/overall/data.csv", "turnier-1/final/results.csv"}) {
            QVERIFY2(tv.dateien.contains(QLatin1String(datei)), datei);
            std::vector<int> n;
            for (const QByteArray &z : tv.dateien.at(QLatin1String(datei)).split('\n').mid(1))
                if (const QList<QByteArray> f = z.split(','); f.size() > 4) {
                    n.push_back(f[0].toInt());
                    QCOMPARE(f[1].toStdString(), klassen.at(n.back()));
                    QVERIFY2(f[4].isEmpty(), z.constData()); // keine Punkte
                }
            QCOMPARE(n, soll);
        }
        const Dokument liste = erzeuge(v, {Liste::Ergebnisliste, 0});
        std::vector<int> n;
        for (const Zeile &z : liste.abschnitte[0].zeilen)
            n.push_back(z.zellen[0].toInt());
        QCOMPARE(n, soll);
        n.clear();
        for (const Bildschirm &b : monitorfolge(v, {}, "2027-03-06T12:30:00").bildschirme)
            if (b.art == Bildschirmart::Ergebnis)
                for (const Monitorzeile &z : b.zeilen)
                    n.push_back(z.startnummer);
        QCOMPARE(n, soll);
        // Vor dem Abschluss verrät der TV-Export weder Klasse noch Reihenfolge.
        v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        v.turniere[0].runden[0].beendet.clear();
        n.clear();
        for (const QByteArray &z : planeTvExport(v, QStringLiteral("/nirgends")).dateien.at(QStringLiteral("turnier-1/overall/data.csv")).split('\n').mid(1))
            if (const QList<QByteArray> f = z.split(','); f.size() > 4) {
                n.push_back(f[0].toInt());
                QVERIFY2(f[1].isEmpty() && f[4].isEmpty(), z.constData());
            }
        QCOMPARE(n, (std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8, 9}));
    }

    // R2-AG-1, R2-AG-2 bei der K.-o.-Runde: Wer das Halbfinale verliert, tanzt noch um Platz 3 und ist nicht ausgeschieden.
    void battleUmPlatzDrei()
    {
        int gefunden = 0;
        for (const char *art : {"Breaking Solo Boy", "Breaking Crew"}) {
            Turnier t = turnier(art, 9, 5);
            QCOMPARE(tanze(t, 4711), std::string());
            for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
                const std::vector<int> zweite = rundenDerUebrigen(t, ri);
                if (zweite.empty())
                    continue;
                ++gefunden;
                const std::vector<int> &feld = t.runden[static_cast<std::size_t>(zweite.front())].startnummern;
                int geprueft = 0;
                for (const auto &[datei, html] : webseite(t))
                    for (int nr : feld) {
                        const qsizetype p = html.indexOf(QStringLiteral("<tr id=\"t1-r%1-%2\"").arg(ri + 1).arg(nr));
                        if (p < 0)
                            continue;
                        ++geprueft;
                        QVERIFY2(!html.mid(p, 60).contains(QStringLiteral("class=\"aus\"")), qPrintable(datei));
                    }
                QCOMPARE(geprueft, static_cast<int>(feld.size()));
                Veranstaltung v;
                v.regelwerk.taf = "2027";
                v.turniere = {t};
                const Dokument d = erzeuge(v, {Liste::Qualifikationsuebersicht, 0});
                const QString zweiteName = QString::fromStdString(rundenName(t, zweite.front())), diese = QString::fromStdString(rundenName(t, ri));
                bool da = false;
                for (const Abschnitt &a : d.abschnitte)
                    if (a.ueberschrift.startsWith(diese + QStringLiteral(" → "))) {
                        da = true;
                        QCOMPARE(a.ueberschrift, diese + QStringLiteral(" → ") + QString::fromStdString(rundenName(t, rundeDerGewaehlten(t, ri))));
                        QVERIFY2(!a.ueberschrift.endsWith(zweiteName), qPrintable(a.ueberschrift));
                        for (const Zeile &z : a.zeilen)
                            QCOMPARE(z.zellen[4] == zweiteName, std::find(feld.begin(), feld.end(), z.zellen[0].toInt()) != feld.end());
                    }
                QVERIFY(da);
            }
        }
        QVERIFY(gefunden >= 1);
    }

    // Prüfrunde 2026-12-31, TAF-4: In den Zwischenrunden ist im Discofox nur ein Tanz vorgesehen (F.2.5). Der Bericht verlangte dafür die
    // Entscheidung einer Chairperson, die es bei der TAF nicht gibt.
    void discofoxBerichtOhneChairperson()
    {
        for (int starter : {16, 60}) {
            Turnier t = turnier("Discofox", starter, 5);
            QCOMPARE(tanze(t, 4711), std::string());
            QVERIFY(std::any_of(t.runden.begin(), t.runden.end(), [&](const Runde &r) { return !weggelasseneTaenze(t, r).empty(); }));
            Veranstaltung v;
            v.regelwerk.taf = "2027";
            v.datumVon = v.datumBis = t.datum = "2027-03-06";
            v.turniere = {t};
            const auto bericht = [&] {
                QString x;
                const Dokument d = erzeuge(v, {Liste::Turnierbericht, 0});
                for (const Abschnitt &a : d.abschnitte)
                    for (const Zeile &z : a.zeilen)
                        x += z.zellen.join(u'|') + u'\n';
                return d.fehler + x;
            };
            QVERIFY2(!bericht().contains(QStringLiteral("Chairperson")), qPrintable(bericht()));
            // Weicht die Runde vom Ablauf ab, bleibt der Vermerk.
            for (Runde &r : v.turniere[0].runden)
                if (r.taenze == std::vector<std::string>{"Quick"})
                    r.taenze = {"Slow"};
            QVERIFY2(bericht().contains(QStringLiteral("Ohne Quick")), qPrintable(bericht()));
        }
    }

    // Crews: Um Platz 1 tanzen genau zwei. Gleiche auf Platz 2 trennt ein Redance, drei sind nie zulässig.
    void crewSchnittNurMitRedance()
    {
        Turnier t = turnier("Breaking Crew", 5, 3);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, taf(), &f), f.c_str());
        const int punkte[] = {900, 800, 800, 600, 500}, buchstaben[] = {400, 300, 300, 200, 100};
        for (int nr = 1; nr <= 5; ++nr)
            for (int id = 1; id <= 3; ++id)
                setzeAjsWerte(t.runden[0].ajs, 0, nr, id, {punkte[nr - 1], buchstaben[nr - 1]});
        for (int n : {2, 3})
            QVERIFY(!legeFolgerundeNachAjsAn(t, 0, n, zielFuerSchnitt(t, 0, n, taf()), taf(), &f));
        const Stichrundenanlass a = redanceAmSchnitt(t, 0, 2, taf());
        QCOMPARE(a.startnummern, (std::vector<int>{2, 3}));
        QVERIFY2(legeStichrundeAn(t, a, kJetzt, "Supervisor", taf(), &f), f.c_str());
        for (auto &tanz : t.stichrunden.back().wertungen)
            tanz = {{2, 2, 2}, {1, 1, 1}};
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 2, zielFuerSchnitt(t, 0, 2, taf()), taf(), &f), f.c_str());
    }
    // Gleiche Buchstabensumme am Schnitt: Punkte oder Redance trennen, dann geht es mit der verlangten Zahl weiter (E.1.6).
    void battleSchnittNachPunkten()
    {
        for (const bool redance : {false, true}) {
            Turnier t = turnier("Breaking Solo Girl", 5, 3);
            std::string f;
            QVERIFY2(legeErsteRundeAn(t, false, taf(), &f), f.c_str());
            const int punkte[] = {900, 800, 700, 600, redance ? 600 : 500}, buchstaben[] = {400, 300, 200, 100, 100};
            for (int nr = 1; nr <= 5; ++nr)
                for (int id = 1; id <= 3; ++id)
                    setzeAjsWerte(t.runden[0].ajs, 0, nr, id, {punkte[nr - 1], buchstaben[nr - 1]});
            if (redance) {
                QVERIFY(!legeFolgerundeNachAjsAn(t, 0, 4, zielFuerSchnitt(t, 0, 4, taf()), taf(), &f));
                const Stichrundenanlass a = redanceAmSchnitt(t, 0, 4, taf());
                QCOMPARE(a.startnummern, (std::vector<int>{4, 5}));
                QVERIFY2(legeStichrundeAn(t, a, kJetzt, "Supervisor", taf(), &f), f.c_str());
                for (auto &tanz : t.stichrunden.back().wertungen)
                    tanz = {{2, 2, 2}, {1, 1, 1}};
            }
            QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 4, zielFuerSchnitt(t, 0, 4, taf()), taf(), &f), f.c_str());
            std::vector<int> feld = t.runden[1].startnummern;
            std::sort(feld.begin(), feld.end());
            QCOMPARE(feld, (redance ? std::vector<int>{1, 2, 3, 5} : std::vector<int>{1, 2, 3, 4}));
        }
    }

    // Schaubild zu E.1.6: 1–16, 9–8, 5–12, 13–4, 3–14, 11–6, 7–10, 15–2; danach die Sieger benachbarter Paarungen.
    void paarungen()
    {
        QCOMPARE(turnierbaum(16), (std::vector<int>{1, 16, 9, 8, 5, 12, 13, 4, 3, 14, 11, 6, 7, 10, 15, 2}));
        QCOMPARE(turnierbaum(8), (std::vector<int>{1, 8, 5, 4, 3, 6, 7, 2}));
        QCOMPARE(turnierbaum(4), (std::vector<int>{1, 4, 3, 2}));
        Turnier t = turnier("House Battle Solo", 20, 3);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, taf(), &f), f.c_str());
        for (int nr = 1; nr <= 20; ++nr) // Startnummer = Setzplatz
            for (int id = 1; id <= 3; ++id)
                setzeAjsWerte(t.runden[0].ajs, 0, nr, id, {std::max(100, 1000 - 100 * ((nr - 1) / 2)), nr <= 4 ? 400 : nr <= 8 ? 300 : nr <= 12 ? 200 : nr <= 16 ? 100 : 50});
        // Punkte und Buchstaben trennen nicht alle: vier Redances ersetzt hier die Setzliste nach Nummern.
        for (int k = 0; k < 20; ++k) {
            const Stichrundenanlass a = redanceAmSchnitt(t, 0, 16, taf());
            if (!a.moeglich)
                break;
            QVERIFY2(legeStichrundeAn(t, a, kJetzt, "Supervisor", taf(), &f), f.c_str());
            Stichrunde &s = t.stichrunden.back();
            for (auto &tanz : s.wertungen)
                for (std::size_t i = 0; i < s.startnummern.size(); ++i)
                    for (int &w : tanz[i])
                        w = static_cast<int>(i) + 1;
        }
        const std::map<int, int> rang = [&] {
            std::map<int, int> m;
            for (const AjsPaarergebnis &p : werteAjsRunde(t, t.runden[0]).paare)
                m[p.startnummer] = p.platz.von;
            return m;
        }();
        for (int nr = 1; nr <= 16; ++nr)
            QCOMPARE(rang.at(nr), nr);
        QCOMPARE(ajsTestziel(t, 0, taf()), 16);
        QVERIFY(!legeFolgerundeNachAjsAn(t, 0, 12, zielFuerSchnitt(t, 0, 12, taf()), taf(), &f)); // nur 2, 4, 8, 16
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 16, zielFuerSchnitt(t, 0, 16, taf()), taf(), &f), f.c_str());
        QCOMPARE(t.runden.size(), std::size_t(2));
        loseStartfolge(t, 1, 5, kJetzt);
        const auto paare = [&](int ri) { return t.runden[static_cast<std::size_t>(ri)].auslosung.gruppen.front(); };
        using P = std::vector<std::vector<int>>;
        QCOMPARE(paare(1), (P{{1, 16}, {8, 9}, {5, 12}, {4, 13}, {3, 14}, {6, 11}, {7, 10}, {2, 15}}));

        // Zwei von drei Stimmen genügen, zwei verschränkte Arme nicht.
        const auto stimmen = [&](int ri, const std::map<int, int> &zahl) {
            Runde &r = t.runden[static_cast<std::size_t>(ri)];
            r.wertungen.assign(1, std::vector<std::vector<int>>(r.startnummern.size(), std::vector<int>(3, 0)));
            for (const auto &p : r.auslosung.gruppen.front()) {
                int w = 0;
                for (int nr : p)
                    for (int k = 0; k < (zahl.contains(nr) ? zahl.at(nr) : 0); ++k)
                        r.wertungen[0][static_cast<std::size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), nr) - r.startnummern.begin())][static_cast<std::size_t>(w++)] = 1;
            }
            r.erfassteZettel = t.wertungsrichterIds;
            r.zettelstandBekannt = true;
        };
        std::map<int, int> z{{1, 3}, {8, 2}, {9, 1}, {5, 3}, {4, 3}, {3, 3}, {6, 3}, {7, 3}, {2, 1}};
        stimmen(1, z);
        QVERIFY(offeneBegegnung(t, t.runden[1]).find("Nr. 2 gegen Nr. 15") != std::string::npos);
        QVERIFY(!rundeUnvollstaendig(t, t.runden[1]).empty());
        z[2] = 2;
        stimmen(1, z);
        QVERIFY2(rundeUnvollstaendig(t, t.runden[1]).empty(), rundeUnvollstaendig(t, t.runden[1]).c_str());
        const auto naechste = [&](int ri) {
            const Schnittanalyse a = schnittanalyse(t, ri, taf());
            if (a.vorschlag < 0)
                return false;
            const int n = a.optionen[static_cast<std::size_t>(a.vorschlag)].paare;
            return legeNaechsteRundeAn(t, ri, n, zielFuerSchnitt(t, ri, n, taf()), taf(), &f);
        };
        QVERIFY2(naechste(1), f.c_str());
        loseStartfolge(t, 2, 5, kJetzt);
        QCOMPARE(paare(2), (P{{1, 8}, {4, 5}, {3, 6}, {2, 7}}));
        stimmen(2, {{1, 3}, {4, 2}, {3, 2}, {2, 3}, {5, 1}});
        QVERIFY2(naechste(2), f.c_str());
        loseStartfolge(t, 3, 5, kJetzt);
        QCOMPARE(paare(3), (P{{1, 4}, {2, 3}}));
        {
            // Beide Verlierer des Halbfinales fallen aus: nur das Battle um Platz 1.
            const Turnier vorher = t;
            stimmen(3, {{1, 3}, {2, 3}});
            for (int nr : {3, 4})
                t.runden[3].ausfaelle.push_back({nr, 0, Ausfallart::Verletzung, true, "Test"});
            QVERIFY2(naechste(3), f.c_str());
            QCOMPARE(t.runden.size(), std::size_t(5));
            QCOMPARE(t.runden[4].phase, std::string("endrunde"));
            QCOMPARE(t.runden[4].startnummern.size(), std::size_t(2));
            // Beide derselben Begegnung fallen aus: Ein Sieger bleibt, das Turnier geht weiter.
            t = vorher;
            stimmen(3, {{1, 3}});
            for (int nr : {2, 3})
                t.runden[3].ausfaelle.push_back({nr, 0, Ausfallart::Verletzung, true, "Test"});
            QVERIFY2(naechste(3), f.c_str());
            QCOMPARE(t.runden.back().startnummern, (std::vector<int>{1}));
            for (std::size_t i = 4; i < t.runden.size(); ++i) {
                t.runden[i].wertungen.assign(1, std::vector<std::vector<int>>(t.runden[i].startnummern.size(), std::vector<int>(3, 1)));
                t.runden[i].erfassteZettel = t.wertungsrichterIds;
            }
            const Gesamtergebnis g = gesamtergebnisImTurnier(t);
            QCOMPARE(g.zeilen[0].startnummer, 1);
            QCOMPARE(g.zeilen[0].platz.von, 1);
            QCOMPARE(g.zeilen[1].startnummer, 4);
            t = vorher;
        }
        stimmen(3, {{1, 3}, {2, 2}, {3, 1}});
        QVERIFY2(naechste(3), f.c_str());
        // Die Sieger tanzen um Platz 1, die Verlierer des Halbfinales um Platz 3.
        QCOMPARE(t.runden.size(), std::size_t(6));
        std::vector<int> eins, drei;
        for (std::size_t i = 4; i < 6; ++i) {
            Runde &r = t.runden[i];
            std::vector<int> &l = r.phase == "endrunde" ? eins : drei;
            l = r.startnummern;
            r.wertungen.assign(1, std::vector<std::vector<int>>(2, std::vector<int>(3, 0)));
            for (std::size_t s = 0; s < 2; ++s)
                for (int &w : r.wertungen[0][s])
                    w = r.startnummern[s] == 2 || r.startnummern[s] == 4 ? 1 : 2;
            r.erfassteZettel = t.wertungsrichterIds;
        }
        std::sort(eins.begin(), eins.end());
        std::sort(drei.begin(), drei.end());
        QCOMPARE(eins, (std::vector<int>{1, 2}));
        QCOMPARE(drei, (std::vector<int>{3, 4}));
        // Verlierer nach der Runde, in der sie ausschieden, darin nach der Setzliste.
        std::vector<int> folge;
        for (const Ergebniszeile &x : gesamtergebnisImTurnier(t).zeilen)
            folge.push_back(x.startnummer);
        QCOMPARE(folge, (std::vector<int>{2, 1, 4, 3, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20}));
        // Geehrt werden alle vier, die Verlierer des Halbfinales zuerst. Der Name nennt den Wettbewerb.
        Veranstaltung v;
        t.titel.clear();
        v.turniere = {t};
        const Dokument d = siegerehrungsliste(v, 0);
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QStringList nummern;
        for (const Zeile &zeile : d.abschnitte.front().zeilen)
            nummern << zeile.zellen.join(QLatin1Char('|'));
        QVERIFY2(nummern.size() == 4, qPrintable(nummern.join(QLatin1Char('\n'))));
        QVERIFY2(d.turnier.contains(QString::fromStdString(t.wettbewerbsart)), qPrintable(d.turnier));
    }

    // Beide Stimmen in einer Begegnung: Zettelfehler, nicht zwei Sieger.
    // L.3.5: Wird der Sieger disqualifiziert, tanzen Platz 2 und 3 um den Sieg, der Dritte kommt aus dem Battle um Platz 3.
    void siegerDisqualifiziert()
    {
        Turnier t = turnier("Breaking Solo Boy", 6, 5);
        QCOMPARE(tanze(t, 77), std::string());
        const auto nummer = [&](int platz) {
            for (const Ergebniszeile &z : gesamtergebnisImTurnier(t).zeilen)
                if (z.platz == Platzbereich{platz, platz})
                    return z.startnummer;
            return 0;
        };
        const int sieger = nummer(1), zweiter = nummer(2), dritter = nummer(3);
        QVERIFY(sieger && zweiter && dritter);
        t.runden.back().ausfaelle.push_back({sieger, static_cast<int>(effektiveTaenze(t, t.runden.back()).size()), Ausfallart::Disqualifikation, {}, "Test"});
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, taf());
        QVERIFY2(a.moeglich, a.grund.c_str());
        QCOMPARE(a.startnummern, (std::vector<int>{std::min(zweiter, dritter), std::max(zweiter, dritter)}));
        std::string f;
        QVERIFY2(legeStichrundeAn(t, a, kJetzt, "Supervisor", taf(), &f), f.c_str());
        Stichrunde &s = t.stichrunden.back();
        for (auto &tanz : s.wertungen)
            for (std::size_t i = 0; i < tanz.size(); ++i)
                for (int &w : tanz[i])
                    w = s.startnummern[i] == dritter ? 1 : 2;
        s.erfassteZettel = t.wertungsrichterIds;
        QCOMPARE(nummer(1), dritter);
        QCOMPARE(nummer(2), zweiter);
    }

    void doppelteStimme()
    {
        Turnier t = turnier("Breaking Solo Boy", 8, 3);
        QCOMPARE(tanze(t, 3), std::string());
        Runde &r = t.runden[1];
        const auto p = r.auslosung.gruppen.front().front();
        for (int nr : p)
            r.wertungen[0][static_cast<std::size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), nr) - r.startnummern.begin())][0] = 1;
        QVERIFY(offeneBegegnung(t, r).find("bei beiden") != std::string::npos);
    }

    // Vier Crews: Platz 1/2 und Platz 3/4 der Setzliste, die übrigen scheiden aus.
    void crews()
    {
        for (int n : {3, 4, 7}) {
            Turnier t = turnier("House Battle Crew", n, 3);
            QCOMPARE(tanze(t, 11), std::string());
            QCOMPARE(t.runden.size(), std::size_t(3));
            QCOMPARE(gesamtergebnisImTurnier(t).zeilen.size(), std::size_t(n));
            for (std::size_t i = 1; i < t.runden.size(); ++i)
                QCOMPARE(t.runden[i].startnummern.size(), std::size_t(t.runden[i].phase == "platz-drei" ? std::min(n, 4) - 2 : 2));
        }
    }

    // Prüfrunde 2026-12-31, TAF-10: „hinter dem Crew“. Sätze mit „das Paar“ passen nicht zu jeder Starterbezeichnung.
    void crewSeitenOhneFalschenArtikel()
    {
        Turnier t = turnier("House Battle Crew", 7, 3);
        QCOMPARE(tanze(t, 11), std::string());
        HtmlExportOptionen o;
        o.wertungenAuchGegenRegel = true;
        static const QRegularExpression falsch(QStringLiteral("\\b([Dd]as|[Dd]em|[Ee]in|[Ee]inem|[Kk]ein) Crew\\b|\\bPaare? geschlagen"));
        bool erklaert = false;
        for (const auto &[datei, html] : webseite(t, o)) {
            const auto m = falsch.match(html);
            QVERIFY2(!m.hasMatch(), qPrintable(datei + QStringLiteral(": ") + m.captured()));
            erklaert |= html.contains(QStringLiteral("„Crews geschlagen“ sagt"));
        }
        QVERIFY(erklaert);
    }

    // Prüfrunde 2026-12-31, AA-5: Die Battles um Platz 1 und 3 blieben in englischen Ausgaben deutsch.
    void battleRundenEnglisch()
    {
        Turnier t = turnier("House Battle Crew", 7, 3);
        QCOMPARE(tanze(t, 11), std::string());
        QStringList namen;
        for (int i = 0; i < static_cast<int>(t.runden.size()); ++i)
            namen << QString::fromStdString(rundenNameEnglisch(t, i, taf()));
        QVERIFY2(namen.contains(QStringLiteral("Battle for place 1")) && namen.contains(QStringLiteral("Battle for place 3")), qPrintable(namen.join(u'|')));
        HtmlExportOptionen o;
        o.sprache = HtmlSprache::Englisch;
        o.wertungenAuchGegenRegel = true;
        for (const auto &[datei, html] : webseite(t, o))
            QVERIFY2(!html.contains(QStringLiteral("Battle um")), qPrintable(datei));
    }

    // F.2.8.10: höchste Klasse, für die mehr als die Hälfte ist. Fünf Richter: S, A, A, B, C → A.
    void sichtung()
    {
        Turnier t = turnier("Discofox Sichtung", 2, 5);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, taf(), &f), f.c_str());
        Runde &r = t.runden[0];
        const AjsRegeln &g = r.ajs.regeln;
        const auto wert = [&](const char *k) { return ajsWertAusEingabe(k, g, 0); };
        QCOMPARE(wert("Z"), -1);
        QCOMPARE(ajsWertText(wert("a"), g, 0), std::string("A"));
        const std::vector<const char *> eins{"S", "A", "A", "B", "C"}, zwei{"S", "S", "C", "C", "C"};
        for (std::size_t j = 0; j < 5; ++j) {
            setzeAjsWerte(r.ajs, 0, 1, static_cast<int>(j) + 1, {wert(eins[j])});
            setzeAjsWerte(r.ajs, 0, 2, static_cast<int>(j) + 1, {wert(zwei[j])});
        }
        const AjsAuswertung e = werteAjsRunde(t, r);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        QCOMPARE(e.paare[0].klasse, std::string("A"));
        QCOMPARE(e.paare[1].klasse, std::string("C"));
        // Alle in derselben Klasse: kein geteilter Platz 1.
        for (std::size_t j = 0; j < 5; ++j)
            setzeAjsWerte(r.ajs, 0, 2, static_cast<int>(j) + 1, {wert(eins[j])});
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        QCOMPARE(anzeigestand(t).kurz, std::string("Turnierende offen"));
    }

    // Nachtrag in die erste Runde (kern/nachtrag.h): nicht in gesetzte Begegnungen und nicht zu gelosten Partnern.
    void nachtrag()
    {
        Veranstaltung v;
        Turnier t = turnier("Discofox", 12, 5);
        for (Meldung &m : t.meldungen)
            m.anwesenheit = m.startnummer == 12 ? Anwesenheit::FehltEntschuldigt : Anwesenheit::Anwesend;
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, taf(), &f), f.c_str());
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        QCOMPARE(fehltInErsterRunde(v, t), (std::vector<int>{12}));
        QCOMPARE(nachtragHindernis(v, t, {12}), std::string());
        Turnier begegnung = t, gelost = t;
        begegnung.runden[0].begegnungen = true;
        QVERIFY(nachtragHindernis(v, begegnung, {12}).find("Begegnungen") != std::string::npos);
        gelost.runden[0].partner.push_back({});
        QVERIFY(nachtragHindernis(v, gelost, {12}).find("Partner schon gelost") != std::string::npos);
        QCOMPARE(trageInErsteRundeNach(v, t, {12}, kJetzt), std::string());
        QCOMPARE(t.runden[0].startnummern.size(), std::size_t{12});
    }

    // D.9.7.8: fünf Wertungsrichter, höchstens 300 Punkte; ab 150 erste Bundesliga.
    void bundesliga()
    {
        Turnier t = turnier("Show Dance Formation Sichtung", 2, 5);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, taf(), &f), f.c_str());
        Runde &r = t.runden[0];
        QCOMPARE(r.ajs.regeln.komponenten.size(), std::size_t(4));
        for (int id = 1; id <= 5; ++id) {
            std::vector<int> a, b;
            for (const AjsKomponentenregel &k : r.ajs.regeln.komponenten) {
                a.push_back(k.hoechstens / 2);
                b.push_back(k.hoechstens / 2 - (id == 1 && k.wert == 0 ? 100 : 0));
            }
            setzeAjsWerte(r.ajs, 0, 1, id, a);
            setzeAjsWerte(r.ajs, 0, 2, id, b);
        }
        const AjsAuswertung e = werteAjsRunde(t, r);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        QCOMPARE(e.paare[0].gesamt, 150000);
        QCOMPARE(e.paare[0].klasse, std::string("1. Bundesliga"));
        QCOMPARE(e.paare[1].klasse, std::string("2. Bundesliga"));
    }

    // Jack & Jill (F.4): je Tanz ein anderer Partner, die kleinere Seite tanzt mehrfach, im Finale jeder mit jedem.
    void partnerlosung_data()
    {
        QTest::addColumn<int>("leader");
        QTest::addColumn<int>("follower");
        for (const auto &[l, f] : {std::pair{12, 12}, {10, 16}, {16, 10}, {10, 9}, {24, 10}, {12, 30}})
            QTest::addRow("%d Leader, %d Follower", l, f) << l << f;
    }
    void partnerlosung()
    {
        QFETCH(int, leader);
        QFETCH(int, follower);
        Veranstaltung v;
        for (const auto &[art, n] : {std::pair{"Discofox Jack & Jill Leader", leader}, {"Discofox Jack & Jill Follower", follower}}) {
            Turnier t = turnier(art, n, 5);
            t.id = static_cast<int>(v.turniere.size()) + 1;
            QVERIFY(legeErsteRundeAn(t, false, taf(), nullptr));
            v.turniere.push_back(t);
        }
        v.regelwerk.taf = "2027";
        QCOMPARE(partnerturnier(v, 0, taf()), 1);
        QCOMPARE(partnerturnier(v, 1, taf()), 0);
        QVERIFY(!partnerlosungPasst(v, 0, 0, taf()));
        QCOMPARE(losePartner(v, 0, 0, 6, 42, kJetzt, taf()), std::string());
        QVERIFY(partnerlosungPasst(v, 0, 0, taf()) && partnerlosungPasst(v, 1, 0, taf()));
        const int klein = std::min(leader, follower), gross = std::max(leader, follower);
        for (int ti = 0; ti < 2; ++ti) {
            const Runde &r = v.turniere[static_cast<std::size_t>(ti)].runden.front();
            QVERIFY(auslosungPasst(v.turniere[static_cast<std::size_t>(ti)], r));
            QCOMPARE(r.partner.size(), std::size_t(2));
            std::set<std::pair<int, int>> paare;
            for (const auto &tanz : r.partner) {
                QCOMPARE(static_cast<int>(tanz.size()), gross);
                std::map<int, int> gewertet;
                std::map<int, std::set<int>> gruppen;
                std::map<int, int> jeGruppe;
                for (const Partnerzuteilung &p : tanz) {
                    gewertet[p.startnummer] += p.gewertet;
                    QVERIFY2(gruppen[p.startnummer].insert(p.gruppe).second, "zweimal in derselben Gruppe");
                    QVERIFY(++jeGruppe[p.gruppe] <= 6);
                    paare.insert({p.startnummer, p.partner});
                }
                if ((ti == 0 ? leader : follower) == klein)
                    for (const auto &[nr, zahl] : gewertet)
                        QCOMPARE(zahl, 1);
            }
            QCOMPARE(static_cast<int>(paare.size()), 2 * gross); // im zweiten Tanz niemand denselben
        }
        // Speichern und laden, drucken
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        QCOMPARE(w.turniere[1].runden[0].partner[1].back().partner, v.turniere[1].runden[0].partner[1].back().partner);
        Druckauftrag a;
        a.liste = Liste::Partnerliste;
        a.turnierIndex = 0;
        a.rundenIndex = 0;
        const Dokument d = erzeuge(v, a);
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(static_cast<int>(d.abschnitte.size()), 2);
        QCOMPARE(static_cast<int>(d.abschnitte.front().zeilen.size()), gross);
        // Finale
        for (Turnier &t : v.turniere) {
            Turnier x = turnier(t.wettbewerbsart, 6, 5);
            x.id = t.id;
            QVERIFY(legeErsteRundeAn(x, false, taf(), nullptr));
            t = x;
        }
        QCOMPARE(losePartner(v, 1, 0, 6, 43, kJetzt, taf()), std::string());
        std::set<std::pair<int, int>> alle;
        for (const Partnerzuteilung &p : v.turniere[0].runden[0].partner.front())
            alle.insert({p.startnummer, p.partner});
        QCOMPARE(alle.size(), std::size_t(36));
    }
    // Zwölf Leader in der Vorrunde, fünf Follower gleich im Finale: Die Follower tanzen als Partner mit, ihr Finale bleibt frei.
    // Zwei Tänze, zwei Partner – auch wenn eine Seite viel kleiner ist (F.4).
    void partnerWechseln()
    {
        for (const auto &[n, m] : {std::pair{3, 2}, {5, 2}, {7, 2}, {19, 3}, {25, 4}, {13, 12}, {12, 12}}) {
            Veranstaltung v;
            v.regelwerk.taf = "2027";
            for (const auto &[art, zahl] : {std::pair{"Discofox Jack & Jill Leader", n}, {"Discofox Jack & Jill Follower", m}}) {
                Turnier t = turnier(art, std::max(zahl, 9), 5);
                t.id = static_cast<int>(v.turniere.size()) + 1;
                QVERIFY(legeErsteRundeAn(t, false, taf(), nullptr));
                t.runden[0].startnummern.resize(static_cast<std::size_t>(zahl));
                v.turniere.push_back(t);
            }
            QCOMPARE(losePartner(v, 0, 0, 6, 11, kJetzt, taf()), std::string());
            std::set<std::pair<int, int>> da;
            for (const auto &tanz : v.turniere[0].runden[0].partner)
                for (const Partnerzuteilung &p : tanz)
                    QVERIFY2(da.insert({p.startnummer, p.partner}).second, qPrintable(QStringLiteral("%1 gegen %2").arg(n).arg(m)));
        }
    }

    // Befund TAF-9: Mit 20 Leadern und 20 Followern in der Vorrunde und je zwölf in der Zwischenrunde bekam fast immer
    // jemand einen Partner wieder. Gemieden wird es, wo es geht; derselbe Startwert ergibt dieselbe Losung.
    void partnerNichtWieder()
    {
        for (const auto &[leader, follower] : {std::pair{12, 12}, {12, 9}, {8, 12}, {7, 7}})
            for (std::uint64_t startwert = 1; startwert <= 40; ++startwert) {
                Veranstaltung v;
                v.regelwerk.taf = "2027";
                for (const char *art : {"Discofox Jack & Jill Leader", "Discofox Jack & Jill Follower"}) {
                    Turnier t = turnier(art, 20, 5);
                    t.id = static_cast<int>(v.turniere.size()) + 1;
                    QVERIFY(legeErsteRundeAn(t, false, taf(), nullptr));
                    v.turniere.push_back(t);
                }
                QCOMPARE(losePartner(v, 0, 0, 6, startwert, kJetzt, taf()), std::string());
                for (int ti = 0; ti < 2; ++ti) {
                    Turnier &t = v.turniere[static_cast<std::size_t>(ti)];
                    Runde r = t.runden[0];
                    r.partner.clear();
                    r.auslosung = {};
                    r.startnummern.resize(static_cast<std::size_t>(ti == 0 ? leader : follower));
                    t.runden.push_back(r);
                }
                Veranstaltung nochmal = v;
                QCOMPARE(losePartner(v, 0, 1, 6, startwert + 1000, kJetzt, taf()), std::string());
                QCOMPARE(losePartner(nochmal, 0, 1, 6, startwert + 1000, kJetzt, taf()), std::string());
                std::set<std::pair<int, int>> da;
                for (const Runde &r : v.turniere[0].runden)
                    for (const auto &tanz : r.partner)
                        for (const Partnerzuteilung &p : tanz)
                            QVERIFY2(da.insert({p.startnummer, p.partner}).second,
                                     qPrintable(QStringLiteral("%1/%2, Startwert %3: %4 mit %5 wieder").arg(leader).arg(follower).arg(startwert).arg(p.startnummer).arg(p.partner)));
                for (std::size_t d = 0; d < v.turniere[0].runden[1].partner.size(); ++d)
                    for (std::size_t i = 0; i < v.turniere[0].runden[1].partner[d].size(); ++i)
                        QCOMPARE(v.turniere[0].runden[1].partner[d][i].partner, nochmal.turniere[0].runden[1].partner[d][i].partner);
            }
        // Zu wenige für lauter neue Partner: gelost wird trotzdem.
        Veranstaltung v;
        v.regelwerk.taf = "2027";
        for (const char *art : {"Discofox Jack & Jill Leader", "Discofox Jack & Jill Follower"}) {
            Turnier t = turnier(art, 9, 5);
            t.id = static_cast<int>(v.turniere.size()) + 1;
            QVERIFY(legeErsteRundeAn(t, false, taf(), nullptr));
            t.runden[0].startnummern.resize(3);
            t.runden.push_back(t.runden[0]);
            v.turniere.push_back(t);
        }
        QCOMPARE(losePartner(v, 0, 0, 6, 1, kJetzt, taf()), std::string());
        QCOMPARE(losePartner(v, 0, 1, 6, 2, kJetzt, taf()), std::string());
        QVERIFY(partnerlosungPasst(v, 0, 1, taf()));
    }

    void partnerSchonImFinale()
    {
        Veranstaltung v;
        v.regelwerk.taf = "2027";
        for (const auto &[art, n] : {std::pair{"Discofox Jack & Jill Leader", 12}, {"Discofox Jack & Jill Follower", 5}}) {
            Turnier t = turnier(art, n, 5);
            t.id = static_cast<int>(v.turniere.size()) + 1;
            QVERIFY(legeErsteRundeAn(t, false, taf(), nullptr));
            v.turniere.push_back(t);
        }
        QVERIFY(!partnerlosungHindernis(v, 1, 0, taf()).empty()); // das Finale wartet auf die Leader
        QCOMPARE(losePartner(v, 0, 0, 6, 7, kJetzt, taf()), std::string());
        QVERIFY(auslosungPasst(v.turniere[0], v.turniere[0].runden[0]));
        QVERIFY(partnerlosungPasst(v, 0, 0, taf()));
        QVERIFY(v.turniere[1].runden[0].partner.empty());

        // Befund TAF-6: Die Zwischenrunde der Leader ist gewertet, ihr Finale steht. Das Finale der Follower ist deren
        // erste Runde und noch nicht gelost: Es wartet, und losen geht.
        Turnier &leader = v.turniere[0], &follower = v.turniere[1];
        leader.runden[0].wertungen[0][0][0] = 1;
        QVERIFY(partnerrundeGewertet(v, 0, 0, taf()));
        Runde finale = follower.runden[0]; // Endrunde
        finale.startnummern = {1, 2, 3, 4, 5};
        QVERIFY(istPlatzierungsrunde(finale));
        leader.runden.push_back(finale);
        follower.ablauf.zustand = Ablaufzustand::Laeuft;
        follower.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        follower.ablauf.runde = 0;
        QVERIFY(!partnerrundeGewertet(v, 1, 0, taf()));
        QCOMPARE(weiterGesperrt(v, follower, {}), std::string("Die Partner sind noch nicht gelost."));
        QCOMPARE(losePartner(v, 1, 0, 6, 8, kJetzt, taf()), std::string());
        QCOMPARE(weiterGesperrt(v, follower, {}), std::string());
        // Wertet das gemeinsame Finale drüben schon, bleibt die Losung.
        leader.runden[1].wertungen[0][0][0] = 1;
        QVERIFY(partnerrundeGewertet(v, 1, 0, taf()));
    }

    // Befund TAF-7: Orientalischer Tanz in den Altersklassen nach B.3 (D.7.3); Duos der Mini Kids und Kinder höchstens 2:15 (D.7.4).
    void altersklassenOrientalisch()
    {
        const std::vector<std::string> gross{"Mini Kids", "Kinder", "Junioren", "Erwachsene", "Erwachsene 2", "Erwachsene 3", "Altersübergreifend"};
        for (const auto &[art, soll] : std::vector<std::pair<std::string, std::vector<std::string>>>{
                 {"Orientalischer Tanz Duo", {"Junioren 1", "Junioren 2", "Erwachsene", "Erwachsene 2", "Erwachsene 3", "Altersübergreifend"}},
                 {"Orientalischer Tanz Kinder Duo", {"Mini Kids", "Kinder"}},
                 {"Orientalischer Tanz Gruppe", gross}, {"Orientalischer Tanz Formation", gross}}) {
            const Wettbewerbsart *w = taf().wettbewerbsart(art);
            QVERIFY2(w, art.c_str());
            QCOMPARE(w->startgruppen, soll);
        }
        const auto dauer = [](const char *art) {
            Turnier t = turnier(art, 5, 5);
            if (!legeErsteRundeAn(t, false, taf(), nullptr))
                return QStringLiteral("keine Runde");
            return QString::fromStdString(musikangabe(t, t.runden.back(), taf()));
        };
        QVERIFY2(dauer("Orientalischer Tanz Kinder Duo").contains("bis 2:15"), qPrintable(dauer("Orientalischer Tanz Kinder Duo")));
        QVERIFY2(!dauer("Orientalischer Tanz Duo").contains("bis 2:15"), qPrintable(dauer("Orientalischer Tanz Duo")));
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    TstTafarten t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_tafarten.moc"

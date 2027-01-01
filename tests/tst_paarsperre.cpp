// Vorläufige Sperre (kern/paarsperre.h): Ein gesperrtes Paar darf in keiner öffentlichen Ausgabe stehen, in keiner
// Stand des Turniers, weder mit Namen noch mit Nummer. Die Plätze der übrigen ändern sich nicht, und nach der
// Rücknahme ist alles wie vorher.
#include "daten/speicher.h"
#include "feed/feed.h"
#include "html/htmlexport.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/errechnetekombination.h"
#include "kern/freigabe.h"
#include "kern/kombiniert.h"
#include "kern/paarsperre.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "server/checkinterminal.h"
#include "server/leitungsdaten.h"
#include "server/monitorfolge.h"
#include "server/webserver.h"
#include "testregelwerk.h"
#include "tvexport/tvexport.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

using namespace tz;

namespace {

constexpr int kNr = 40173;    // kommt sonst nirgends vor
constexpr int kStarter = 3;
const char *const kName = "Zyxgeheim";

int nummer(int starter) { return starter == kStarter ? kNr : 40100 + starter; }

Turnier turnier(int id, const char *art, int paare)
{
    Turnier t;
    t.id = id;
    t.titel = std::string("Hgr. C ") + art;
    t.startgruppe = "Hgr.";
    t.startklasse = "C";
    t.turnierart = art;
    t.turnierform = "OT";
    t.datum = "2027-03-13";
    t.uhrzeit = "10:00";
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.wertungsrichterIds = {1, 2, 3};
    for (int i = 1; i <= paare; ++i) {
        Meldung m;
        m.starterId = i;
        m.startnummer = nummer(i);
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    return t;
}

Veranstaltung veranstaltung(int paare = 9)
{
    Veranstaltung v;
    v.kennung = "tst-sperre";
    v.titel = "Winterpokal";
    v.datumVon = v.datumBis = "2027-03-13";
    v.regelwerk.tso = "2027";
    for (int i = 1; i <= 3; ++i)
        v.wertungsrichter.push_back({i, std::string(1, char('A' + i - 1)), "Richter " + std::to_string(i), {}, ""});
    for (int i = 1; i <= paare; ++i) {
        Starter s;
        s.id = i;
        s.globaleNummer = nummer(i);
        s.partner = {"Paul", i == kStarter ? kName : "Probe" + std::to_string(i), "", ""};
        s.partnerin = {"Paula", i == kStarter ? kName : "Muster" + std::to_string(i), "", ""};
        s.verein = {i == kStarter ? std::string(kName) + " Verein" : "TSC Beispiel", "TBW", "GER"};
        v.starter.push_back(s);
    }
    v.turniere = {turnier(7, "Standard", paare)};
    return v;
}

Runde runde(Rundenart art, const std::vector<int> &nummern, int weiter)
{
    Runde r;
    r.art = art;
    r.startnummern = nummern;
    r.zuQualifizieren = weiter;
    r.wertungen.assign(2, std::vector<std::vector<int>>(nummern.size(), std::vector<int>(3, 0)));
    std::vector<std::vector<int>> gruppen(2);
    for (std::size_t i = 0; i < nummern.size(); ++i)
        gruppen[i % 2].push_back(nummern[i]);
    r.auslosung.gruppen = {gruppen, gruppen};
    r.auslosung.herkunft = Losherkunft::Ausgelost;
    return r;
}

// Vorrunde mit neun Paaren; das Paar bekommt alle Kreuze. Kreuzsummen verschieden bis geteilt.
Runde vorrunde()
{
    std::vector<int> n;
    for (int i = 1; i <= 9; ++i)
        n.push_back(nummer(i));
    std::sort(n.begin(), n.end());
    return runde(Rundenart::Vorrunde, n, 6);
}
void werteVorrunde(Runde &r)
{
    for (auto &tanz : r.wertungen)
        for (std::size_t i = 0; i < r.startnummern.size(); ++i)
            for (std::size_t w = 0; w < 3; ++w)
                tanz[i][w] = r.startnummern[i] == kNr || i < 5 || (i == 5 && w == 0) || (i == 6 && w == 1);
    r.erfassteZettel = {1, 2, 3};
}
Runde endrunde()
{
    return runde(Rundenart::Endrunde, {nummer(1), nummer(2), nummer(4), nummer(5), nummer(6), kNr}, 0);
}
// Das Paar gewinnt, die übrigen in der Reihenfolge ihrer Nummern dahinter.
void werteEndrunde(Runde &r)
{
    for (auto &tanz : r.wertungen)
        for (std::size_t i = 0; i < r.startnummern.size(); ++i)
            for (int &w : tanz[i])
                w = r.startnummern[i] == kNr ? 1 : static_cast<int>(i) + 2;
    r.erfassteZettel = {1, 2, 3};
}

struct Stand {
    const char *name;
    Veranstaltung v;
};
std::vector<Stand> phasen()
{
    std::vector<Stand> l;
    Veranstaltung v = veranstaltung();
    Turnier &t = v.turniere[0];
    l.push_back({"gemeldet", v});
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.beginn = "2027-03-13T10:00:00";
    t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
    t.ablauf.runde = 0;
    t.ablauf.vermerke.push_back({"2027-03-13T10:00:00", "Ausfall", "Nr. 40173 Zyxgeheim"});
    t.runden = {vorrunde()};
    l.push_back({"Vorrunde ausgelost", v});
    t.ablauf.schritt = Ablaufschritt::Wertung;
    werteVorrunde(t.runden[0]);
    l.push_back({"Vorrunde gewertet", v});
    t.runden[0].schnitt = 6;
    t.runden[0].beendet = "2027-03-13T10:30:00";
    t.runden.push_back(endrunde());
    t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
    t.ablauf.runde = 1;
    l.push_back({"Endrunde angelegt", v});
    t.ablauf.schritt = Ablaufschritt::Wertung;
    werteEndrunde(t.runden[1]);
    l.push_back({"Endrunde gewertet", v});
    t.runden[1].beendet = t.ablauf.ende = "2027-03-13T11:00:00";
    t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    t.ablauf.schritt = Ablaufschritt::Turnierende;
    l.push_back({"abgeschlossen", v});
    return l;
}

// Alles, was nach draußen geht, nach Herkunft.
std::map<QString, QByteArray> ausgaben(const Veranstaltung &v)
{
    std::map<QString, QByteArray> a;
    QTemporaryDir ordner;
    HtmlExportOptionen o;
    o.text = true;
    o.ergebnisErstNachAbschluss = false;
    o.phasen.ergebnis = o.phasen.runden = o.phasen.endrundentabelle = {true, true, true};
    o.zeitstempel = QDateTime(QDate(2027, 3, 13), QTime(12, 0));
    for (HtmlSprache s : {HtmlSprache::Deutsch, HtmlSprache::Englisch}) {
        o.sprache = s;
        for (const auto &[name, inhalt] : planeHtmlExport(v, ordner.path(), o).dateien)
            a[QStringLiteral("html%1/").arg(int(s)) + name] = inhalt;
    }
    for (FeedZugang z : {FeedZugang::Oeffentlich, FeedZugang::Regie}) {
        FeedOptionen fo;
        fo.zugang = z;
        for (const FeedDokument &d : feedDokumente(v, fo))
            a[QStringLiteral("feed%1/").arg(int(z)) + d.name()] = QJsonDocument(d.inhalt).toJson();
    }
    for (const auto &[name, inhalt] : planeTvExport(v, ordner.path(), {}).dateien)
        a[QStringLiteral("tv/") + name] = inhalt;
    Monitorauswahl wahl;
    wahl.ausgeschiedene = true;
    a["monitor/auto"] = QJsonDocument(monitorJson(monitorfolge(v, wahl, "2027-03-13T12:00:00"))).toJson();
    for (const Turnier &t : v.turniere)
        wahl.turnierIds.push_back(t.id);
    a["monitor/wahl"] = QJsonDocument(monitorJson(monitorfolge(v, wahl, "2027-03-13T12:00:00"))).toJson();
    a["web/veranstaltung"] = QJsonDocument(oeffentlicheVeranstaltung(v)).toJson();
    for (const Turnier &t : v.turniere)
        a[QStringLiteral("web/ergebnis%1").arg(t.id)] = QJsonDocument(oeffentlichesErgebnis(v, t)).toJson();
    return a;
}

// Ausgaben, in denen das Paar steht.
QStringList verraeter(const std::map<QString, QByteArray> &a)
{
    QStringList l;
    for (const auto &[name, inhalt] : a)
        if (inhalt.contains(kName) || inhalt.contains(QByteArray::number(kNr)) || name.contains(QString::number(kNr)))
            l << name;
    return l;
}

Veranstaltung gesperrt(Veranstaltung v)
{
    findeStarter(v, kStarter)->gesperrt = true;
    return v;
}

std::map<int, std::pair<int, int>> plaetze(const Gesamtergebnis &g)
{
    std::map<int, std::pair<int, int>> m;
    for (const Ergebniszeile &z : g.zeilen)
        m[z.startnummer] = {z.platz.von, z.platz.bis};
    return m;
}

} // namespace

class TstPaarsperre : public QObject {
    Q_OBJECT
private slots:
    void nirgendsOeffentlich()
    {
        std::set<QString> arten;
        for (const Stand &p : phasen()) {
            const QStringList offen = verraeter(ausgaben(p.v));
            QVERIFY2(!offen.isEmpty(), p.name); // sonst prüfte der Test nichts
            for (const QString &x : offen)
                arten.insert(x.section(u'/', 0, 0));
            const QStringList zu = verraeter(ausgaben(gesperrt(p.v)));
            QVERIFY2(zu.isEmpty(), qPrintable(QLatin1String(p.name) + QStringLiteral(": ") + zu.join(u' ')));
        }
        // Jede Art von Ausgabe zeigt das Paar ohne Sperre irgendwann.
        QCOMPARE(arten, (std::set<QString>{"feed0", "feed1", "html0", "html1", "monitor", "tv", "web"}));
    }

    void plaetzeDerUebrigenBleiben()
    {
        for (const Stand &p : phasen()) {
            const Veranstaltung v = gesperrt(p.v);
            const OeffentlicheFassung f(v);
            const Turnier &alle = p.v.turniere[0], &t = f.v().turniere[0];
            QVERIFY(&f.turnier(v.turniere[0]) == &t);
            if (alle.runden.empty())
                continue;
            const Regelwerk &rw = regelnDesTurniers(p.v, alle);
            auto soll = plaetze(gesamtergebnisImTurnier(alle, rw));
            soll.erase(kNr);
            QCOMPARE(plaetze(gesamtergebnisImTurnier(t, rw)), soll);
            const Freigabestand s = freigabestand(alle);
            soll = plaetze(freigegebenerStand(alle, s, rw));
            soll.erase(kNr);
            QCOMPARE(plaetze(freigegebenerStand(t, freigabestand(t), rw)), soll);
            QCOMPARE(endergebnisSteht(t), endergebnisSteht(alle));
        }
        const Stand ende = phasen().back();
        const Veranstaltung v = gesperrt(ende.v);
        const OeffentlicheFassung f(v);
        const Turnier &t = f.v().turniere[0];
        // Der Sieger fehlt, der Zweite bleibt Zweiter; die Tabelle läuft gleichauf mit dem Feld der Runde.
        QCOMPARE(gesamtergebnisImTurnier(t).zeilen.front().platz.von, 2);
        const Endrundenauswertung e = werteEndrundeImTurnier(t, t.runden[1]);
        QVERIFY(e.auswertbar);
        QCOMPARE(e.ergebnis.plaetze.size(), t.runden[1].startnummern.size());
        QCOMPARE(e.ergebnis.plaetze[0].platz, 2.0);
        QCOMPARE(e.wertungen[1].size(), t.runden[1].startnummern.size());
        QCOMPARE(e.wertungen[1][4][2], 6);
        QCOMPARE(ausgeschiedenePaare(t, 0).size(), ausgeschiedenePaare(ende.v.turniere[0], 0).size());
        // Das Web nennt die übrigen wie zuvor.
        QJsonArray soll = oeffentlichesErgebnis(ende.v, ende.v.turniere[0])["starter"].toArray();
        for (qsizetype i = soll.size(); i-- > 0;)
            if (soll[i].toObject()["startnummer"].toInt() == kNr)
                soll.removeAt(i);
        QCOMPARE(soll.size(), 5);
        QCOMPARE(oeffentlichesErgebnis(v, v.turniere[0])["starter"].toArray(), soll);
    }

    void absoluteWertung()
    {
        const auto &regeln = findeRegelwerk(Verband::WDSF, "2027")->regeln;
        std::vector<AjsRegeln> fassungen = regeln.ajsWeitere;
        fassungen.push_back(regeln.ajs);
        for (const AjsRegeln &fassung : fassungen) {
            Veranstaltung v = phasen()[5].v;
            Turnier &t = v.turniere[0];
            const int richter = ajsMitSkating(fassung) ? 3 : 8; // sonst zwei Gruppen
            if (richter == 8)
                t.wertungsrichterIds = {1, 2, 3, 4, 5, 6, 7, 8};
            for (int i = 4; i <= 8; ++i)
                v.wertungsrichter.push_back({i, std::string(1, char('A' + i - 1)), "Richter " + std::to_string(i), {}, ""});
            Runde &r = t.runden[1];
            r.verfahren = Wertungsverfahren::Ajs;
            r.wertungen.clear();
            r.ajs.regeln = fassung;
            r.ajs.kriterien = 1;
            r.ajs.toleranz = 100;
            r.ajs.gruppen = {{1, 2, 3, 4}, {5, 6, 7, 8}};
            if (ajsMitSkating(fassung))
                r.ajs.gruppen = {{1, 2, 3}};
            r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Gruppe};
            // Das Paar steht zuletzt im Feld und gewinnt.
            for (int tanz = 0; tanz < 2; ++tanz)
                for (std::size_t i = 0; i < r.startnummern.size(); ++i)
                    for (int w = 1; w <= richter; ++w)
                        setzeAjsWerte(r.ajs, tanz, r.startnummern[i], w, {r.startnummern[i] == kNr ? 950 : 900 - 50 * static_cast<int>(i)});
            const AjsAuswertung voll = werteAjsRunde(t, r);
            QVERIFY2(voll.auswertbar, voll.fehler.empty() ? fassung.verfahren.c_str() : voll.fehler.front().c_str());
            QCOMPARE(voll.paare.size(), 6u);
            QCOMPARE(voll.paare[voll.rangfolge[0]].startnummer, kNr);

            const Veranstaltung zu = gesperrt(v);
            const OeffentlicheFassung f(zu);
            const AjsAuswertung e = werteAjsRunde(f.v().turniere[0], f.v().turniere[0].runden[1]);
            QCOMPARE(e.paare.size(), 5u);
            QCOMPARE(e.rangfolge.size(), 5u);
            for (std::size_t i = 0; i < 5; ++i) {
                QCOMPARE(e.paare[e.rangfolge[i]].startnummer, voll.paare[voll.rangfolge[i + 1]].startnummer);
                QCOMPARE(e.paare[i].gesamt, voll.paare[i].gesamt);
            }
            auto soll = plaetze(gesamtergebnisImTurnier(t));
            QVERIFY(soll.erase(kNr) == 1);
            QCOMPARE(plaetze(gesamtergebnisImTurnier(f.v().turniere[0])), soll);
            QVERIFY(!verraeter(ausgaben(v)).isEmpty());
            QCOMPARE(verraeter(ausgaben(zu)), QStringList());
        }
    }

    // Eigene Zählung im Teilergebnis (TSO F I 7.1.10.x.2): Auch dort rückt niemand auf.
    void kombiniertesTurnier()
    {
        Veranstaltung v = phasen().back().v;
        Turnier partner = turnier(8, "Standard", 0);
        partner.startklasse = "B";
        partner.titel = "Hgr. B Standard";
        v.turniere.push_back(partner);
        Turnier &t = v.turniere[0];
        t.kombination.mitTurnierIds = {8};
        for (Meldung &m : t.meldungen)
            if (m.starterId % 2 == 1) // auch das Paar
                m.ursprungTurnierId = 8;
        const auto sammle = [](const Veranstaltung &x) {
            std::map<std::pair<int, int>, std::pair<int, int>> m;
            for (const Teilergebnis &te : teilergebnisse(x, x.turniere[0]))
                for (const Teilzeile &z : te.zeilen)
                    m[{te.turnierId, z.startnummer}] = {z.turnier.von, z.turnier.bis};
            return m;
        };
        auto soll = sammle(v);
        QVERIFY(soll.erase({8, kNr}) == 1);
        const Veranstaltung zu = gesperrt(v);
        const OeffentlicheFassung f(zu);
        QCOMPARE(sammle(f.v()), soll);
        QVERIFY(!verraeter(ausgaben(v)).isEmpty());
        QCOMPARE(verraeter(ausgaben(zu)), QStringList());
    }

    void errechneteKombinationen()
    {
        Veranstaltung v = phasen().back().v;
        Turnier latein = v.turniere[0];
        latein.id = 8;
        latein.turnierart = "Latein";
        latein.titel = "Hgr. C Latein";
        v.turniere.push_back(latein);
        QVERIFY(legeErrechneteKombinationAn(v, 7, 8) > 0);
        const auto sammle = [](const Kombinationsergebnis &e) {
            std::map<int, int> m;
            for (const Kombinationszeile &z : e.zeilen)
                m[z.starterId] = z.p.platz.von;
            return m;
        };
        auto soll = sammle(errechneteKombination(v, v.errechneteKombinationen[0]));
        QVERIFY(soll.erase(kStarter) == 1);
        const Veranstaltung zu = gesperrt(v);
        const OeffentlicheFassung f(zu);
        QCOMPARE(sammle(errechneteKombination(f.v(), f.v().errechneteKombinationen[0])), soll);
        QCOMPARE(verraeter(ausgaben(zu)), QStringList());
    }

    // Ohne Sperre kein Kopieren: Die Ausgaben laufen oft.
    void ohneSperreUnveraendert()
    {
        const Veranstaltung v = veranstaltung();
        const OeffentlicheFassung f(v);
        QVERIFY(&f.v() == &v);
        QVERIFY(&f.turnier(v.turniere[0]) == &v.turniere[0]);
    }

    void tanztNichtWeiterUndKommtZurueck()
    {
        Veranstaltung v = phasen()[3].v; // Endrunde angelegt
        Turnier &t = v.turniere[0];
        const QJsonObject vorher = nachJson(v);
        const std::size_t vermerke = t.ablauf.vermerke.size();
        QVERIFY(gleicheSperrenAb(v, t, "2027-03-13T10:40:00").leer());
        QCOMPARE(nachJson(v), vorher);

        findeStarter(v, kStarter)->gesperrt = true;
        Sperrabgleich e = gleicheSperrenAb(v, t, "2027-03-13T10:40:00");
        QCOMPARE(e.herausgenommen, std::vector<int>{kNr});
        QCOMPARE(t.runden[1].ausfaelle.size(), 1u);
        QVERIFY(t.runden[1].ausfaelle[0].sperre);
        for (const auto &gruppe : t.runden[1].auslosung.gruppen[0])
            QVERIFY(std::find(gruppe.begin(), gruppe.end(), kNr) == gruppe.end());
        QVERIFY(t.runden[0].ausfaelle.empty()); // schon getanzt
        QCOMPARE(t.ablauf.vermerke.size(), vermerke + 1);
        QVERIFY(gleicheSperrenAb(v, t, "2027-03-13T10:41:00").leer()); // nur einmal
        {
            Turnier fertig = phasen().back().v.turniere[0]; // kein Feld ändert sich, der Bericht nennt die Sperre trotzdem
            vermerkeSperre(fertig, kNr, true, "2027-03-13T12:00:00");
            QCOMPARE(fertig.ablauf.vermerke.back().text, "Nr. " + std::to_string(kNr) + " vorläufig gesperrt.");
        }

        // Über die Datei: Sperre und Herkunft des Ausfalls bleiben.
        Veranstaltung geladen;
        QTemporaryDir ordner;
        const QString pfad = ordner.filePath("v.json");
        QVERIFY(speichere(v, pfad));
        QVERIFY(lade(pfad, geladen));
        QVERIFY(istGesperrt(geladen, kStarter));
        QVERIFY(hatGesperrte(geladen));
        QVERIFY(geladen.turniere[0].runden[1].ausfaelle[0].sperre);

        findeStarter(geladen, kStarter)->gesperrt = false;
        Turnier &g = geladen.turniere[0];
        e = gleicheSperrenAb(geladen, g, "2027-03-13T11:00:00");
        QCOMPARE(e.wiederDabei, std::vector<int>{kNr});
        QVERIFY(g.runden[1].ausfaelle.empty());
        const Turnier alt = phasen()[3].v.turniere[0];
        QCOMPARE(g.runden[1].auslosung.gruppen, alt.runden[1].auslosung.gruppen);
        QCOMPARE(g.runden[0].wertungen, alt.runden[0].wertungen);
        QCOMPARE(g.runden[1].startnummern, alt.runden[1].startnummern);
    }

    // Tanz in einer Vorrunde weggelassen (WDSF Rules E.8.1.1), vor oder während der Sperre.
    void weggelassenerTanz()
    {
        const auto ohneTanz = [](Turnier &t) { return lasseTanzWeg(t, 0, "Tango", "Chair"); };
        Veranstaltung v = phasen()[1].v; // Vorrunde ausgelost
        Turnier &t = v.turniere[0];
        t.zulassung = "WDSF Open";
        t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
        // Je Tanz andere Gruppen: Das Paar muss in jedem Tanz an seine Stelle zurück.
        const auto gruppen = t.runden[0].auslosung.gruppen[0];
        t.runden[0].auslosung.gruppen = {gruppen, {gruppen[1], gruppen[0]}, gruppen, {gruppen[1], gruppen[0]}, gruppen};
        const auto ersterTanz = t.runden[0].wertungen[0]; // assign() darf nicht auf ein eigenes Element zeigen
        t.runden[0].wertungen.assign(5, ersterTanz);
        const Veranstaltung anfang = v;
        QCOMPARE(ohneTanz(t), std::string());
        QCOMPARE(effektiveTaenze(t, t.runden[0]).size(), 4u);
        const auto soll = t.runden[0].auslosung.gruppen;
        QCOMPARE(soll.size(), 4u);
        for (const bool erstSperren : {false, true}) {
            Veranstaltung x = anfang;
            Turnier &u = x.turniere[0];
            if (!erstSperren)
                QCOMPARE(ohneTanz(u), std::string());
            findeStarter(x, kStarter)->gesperrt = true;
            QCOMPARE(verraeter(ausgaben(x)), QStringList());
            QCOMPARE(gleicheSperrenAb(x, u, "x").herausgenommen, std::vector<int>{kNr});
            if (erstSperren)
                QCOMPARE(ohneTanz(u), std::string());
            QVERIFY(auslosungPasst(u, u.runden[0]));
            QCOMPARE(verraeter(ausgaben(x)), QStringList());
            findeStarter(x, kStarter)->gesperrt = false;
            QCOMPARE(gleicheSperrenAb(x, u, "x").wiederDabei, std::vector<int>{kNr});
            QCOMPARE(u.runden[0].auslosung.gruppen, soll);
        }
        // Gewertet, dann gesperrt: Die Kreuzsummen der übrigen kommen aus den vier getanzten Tänzen.
        werteVorrunde(t.runden[0]);
        t.ablauf.schritt = Ablaufschritt::Wertung;
        const Veranstaltung zu = gesperrt(v);
        const OeffentlicheFassung f(zu);
        auto plaetzeSoll = plaetze(gesamtergebnisImTurnier(t));
        QVERIFY(plaetzeSoll.erase(kNr) == 1);
        QCOMPARE(plaetze(gesamtergebnisImTurnier(f.v().turniere[0])), plaetzeSoll);
        QVERIFY(!verraeter(ausgaben(v)).isEmpty());
        QCOMPARE(verraeter(ausgaben(zu)), QStringList());
    }

    // Duell-Finale der WDSF: Der Gegner tanzt allein, nach der Rücknahme stehen alle Begegnungen wie gelost.
    void duellfinale()
    {
        Veranstaltung v = phasen()[3].v;
        Turnier &t = v.turniere[0];
        t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
        Runde &r = t.runden[1];
        r.verfahren = Wertungsverfahren::Ajs;
        r.wertungen.clear();
        r.ajs.regeln = findeRegelwerk(Verband::WDSF, "2027")->regeln.ajs;
        r.ajs.tanzarten.assign(5, AjsTanzart::Gruppe);
        r.duell = true;
        loseDuelle(t, r, 7, "2027-03-13T10:35:00");
        QVERIFY(duelleGelost(t, r));
        const auto gelost = r.auslosung.gruppen;
        findeStarter(v, kStarter)->gesperrt = true;
        QCOMPARE(verraeter(ausgaben(v)), QStringList()); // auch bevor abgeglichen ist
        QCOMPARE(gleicheSperrenAb(v, t, "x").herausgenommen, std::vector<int>{kNr});
        QVERIFY(duelleGelost(t, t.runden[1]));
        QCOMPARE(verraeter(ausgaben(v)), QStringList());
        findeStarter(v, kStarter)->gesperrt = false;
        QCOMPARE(gleicheSperrenAb(v, t, "x").wiederDabei, std::vector<int>{kNr});
        QCOMPARE(t.runden[1].auslosung.gruppen, gelost);
    }

    void relegationOhneGesperrte()
    {
        Veranstaltung v = phasen().back().v;
        v.turniere[0].relegation = {nummer(1), kNr};
        const Veranstaltung zu = gesperrt(v);
        const OeffentlicheFassung f(zu);
        QCOMPARE(f.v().turniere[0].relegation, std::vector<int>{nummer(1)});
    }

    void andereAusfaelleUndBegonneneRundenBleiben()
    {
        // Ein Rückzug aus anderem Grund endet nicht mit der Sperre.
        Veranstaltung v = phasen()[3].v;
        Turnier &t = v.turniere[0];
        zieheVorRundeZurueck(t, 1, kNr, true, 0);
        findeStarter(v, kStarter)->gesperrt = true;
        QVERIFY(gleicheSperrenAb(v, t, "x").leer());
        findeStarter(v, kStarter)->gesperrt = false;
        QVERIFY(gleicheSperrenAb(v, t, "x").leer());
        QCOMPARE(t.runden[1].ausfaelle.size(), 1u);

        // In die laufende und in fertige Runden greift die Sperre nicht ein.
        for (int i : {2, 4, 5}) {
            Veranstaltung x = gesperrt(phasen()[static_cast<std::size_t>(i)].v);
            const QJsonObject vorher = nachJson(x);
            QVERIFY(gleicheSperrenAb(x, x.turniere[0], "x").leer());
            QCOMPARE(nachJson(x), vorher);
        }
        // Während der Sperre begonnen: bleibt draußen.
        Veranstaltung y = gesperrt(phasen()[3].v);
        gleicheSperrenAb(y, y.turniere[0], "x");
        y.turniere[0].ablauf.schritt = Ablaufschritt::Wertung;
        findeStarter(y, kStarter)->gesperrt = false;
        QVERIFY(gleicheSperrenAb(y, y.turniere[0], "x").leer());
        QCOMPARE(y.turniere[0].runden[1].ausfaelle.size(), 1u);
    }

    void terminalKenntIhnNicht()
    {
        Veranstaltung v = veranstaltung();
        const Terminaleinstellung e;
        const QString nr = QString::number(kNr);
        QCOMPARE(terminalSuche(v, "2027-03-13", e, nr)["art"].toString(), QStringLiteral("paar"));
        v = gesperrt(v);
        QCOMPARE(terminalSuche(v, "2027-03-13", e, nr)["art"].toString(), QStringLiteral("keine"));
        QVERIFY(terminalPaar(v, "2027-03-13", e, kStarter).isEmpty());
    }

    void dieselbePersonNochEinmal()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(weitereStarterDerPersonen(v, kStarter).empty());
        Starter solo;
        solo.id = 50;
        solo.art = StarterArt::Einzel;
        solo.partner = findeStarter(v, kStarter)->partnerin;
        v.starter.push_back(solo);
        QCOMPARE(weitereStarterDerPersonen(v, kStarter), std::vector<int>{50});
        QCOMPARE(weitereStarterDerPersonen(v, 50), std::vector<int>{kStarter});
    }
};

QTEST_GUILESS_MAIN(TstPaarsperre)
#include "tst_paarsperre.moc"

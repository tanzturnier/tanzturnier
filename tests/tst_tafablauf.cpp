// Discofox nach regelwerk/taf-2027.json (docs/wettbewerbsarten/taf-discofox.md, Schritt 3): Tänze je Runde,
// Rundenstärken, Disqualifikation nach L.3.5, Redance, ein einziges Paar, Zettel und Veröffentlichung.
// Erwartete Werte sind von Hand gerechnet. Namen ERFUNDEN.
#include "daten/speicher.h"
#include "druck/druck.h"
#include "feed/feed.h"
#include "html/htmlexport.h"
#include "kern/ablauf.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/zeitplan.h"
#include "testregelwerk.h"

#include <QDir>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <map>
#include <numeric>

using namespace tz;

namespace {

const std::string kJetzt = "2027-03-06T12:00:00";
using Taenze = std::vector<std::string>;

std::vector<int> bereich(int von, int bis)
{
    std::vector<int> n(static_cast<std::size_t>(bis - von + 1));
    std::iota(n.begin(), n.end(), von);
    return n;
}

Veranstaltung veranstaltung(int paare, int wr = 5, const std::string &form = "GM")
{
    Veranstaltung v;
    v.kennung = "test";
    v.titel = "Probe";
    v.datumVon = v.datumBis = "2027-03-06";
    Turnier t = vorlageTurnier(v, &tso());
    v.turniere.push_back(t);
    if (!wechsleVerband(v, v.turniere[0], true))
        qFatal("kein TAF-Regelwerk");
    Turnier &x = v.turniere[0];
    x.turnierform = form;
    x.startgruppe = "Erwachsene";
    x.startklasse = "A";
    for (int i = 1; i <= wr; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        w.name = "Richter " + w.kennung;
        v.wertungsrichter.push_back(w);
        x.wertungsrichterIds.push_back(i);
    }
    for (int i = 1; i <= paare; ++i) {
        Starter s;
        s.id = i;
        s.partner.vorname = s.partnerin.vorname = "Probe";
        s.partner.nachname = "Erste" + std::to_string(i);
        s.partnerin.nachname = "Zweite" + std::to_string(i);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        x.meldungen.push_back(m);
    }
    return v;
}

const Regelwerk &regeln()
{
    static const Veranstaltung v = veranstaltung(2);
    return regelnDesTurniers(v, v.turniere[0]);
}

Turnier beginne(int paare, int wr = 5)
{
    Turnier t = veranstaltung(paare, wr).turniere[0];
    std::string f;
    beginneTurnier(t, kJetzt);
    if (!legeErsteRundeAn(t, false, regeln(), &f))
        qFatal("%s", f.c_str());
    return t;
}

void erfasst(const Turnier &t, Runde &r)
{
    r.erfassteZettel = t.wertungsrichterIds;
    r.zettelstandBekannt = true;
}

// Kreuzsummen je Startnummer über alle Tänze der Runde; nicht genannt = 0.
void kreuze(Turnier &t, std::map<int, int> summen)
{
    Runde &r = t.runden.back();
    for (std::size_t s = 0; s < r.startnummern.size(); ++s) {
        int rest = summen[r.startnummern[s]];
        for (auto &tanz : r.wertungen)
            for (int &w : tanz[s])
                w = rest-- > 0 ? 1 : 0;
    }
    erfasst(t, r);
}

// Je Tanz eine Reihenfolge, bei allen Wertungsrichtern gleich.
void plaetze(Turnier &t, const std::vector<std::vector<int>> &folgen)
{
    Runde &r = t.runden.back();
    for (std::size_t ti = 0; ti < r.wertungen.size(); ++ti) {
        const auto &folge = folgen[std::min(ti, folgen.size() - 1)];
        for (std::size_t s = 0; s < r.startnummern.size(); ++s)
            for (int &w : r.wertungen[ti][s])
                w = static_cast<int>(std::find(folge.begin(), folge.end(), r.startnummern[s]) - folge.begin()) + 1;
    }
    erfasst(t, r);
}

std::map<int, int> alle(int von, int bis, int summe)
{
    std::map<int, int> m;
    for (int i = von; i <= bis; ++i)
        m[i] = summe;
    return m;
}

bool weiter(Turnier &t, int anzahl, std::string *f)
{
    const int ri = static_cast<int>(t.runden.size()) - 1;
    return legeNaechsteRundeAn(t, ri, anzahl, zielFuerSchnitt(t, ri, anzahl, regeln()), regeln(), f);
}

Platzbereich platz(const Turnier &t, int nr)
{
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, regeln()).zeilen)
        if (z.startnummer == nr)
            return z.platz;
    return {};
}
QString text(const Platzbereich &p) { return p.ohnePlatz() ? QStringLiteral("ohne") : QStringLiteral("%1–%2").arg(p.von).arg(p.bis); }
#define PLATZ(t, nr, v, b) QVERIFY2(platz(t, nr) == (Platzbereich{v, b}), qPrintable(QStringLiteral("Nr. %1: %2").arg(nr).arg(text(platz(t, nr)))))

void disqualifiziere(Turnier &t, int ri, int nr, bool nachher)
{
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    r.ausfaelle.push_back({nr, nachher ? static_cast<int>(effektiveTaenze(t, r).size()) : 0, Ausfallart::Disqualifikation, {}, "Test"});
}

// Endrunde mit sechs Paaren in der Reihenfolge 1 bis 6.
Turnier endrunde()
{
    Turnier t = beginne(6);
    plaetze(t, {bereich(1, 6)});
    return t;
}

Veranstaltung mit(Turnier t, int paare)
{
    Veranstaltung v = veranstaltung(paare);
    v.turniere[0] = std::move(t);
    return v;
}

QString allerText(const Dokument &d)
{
    QString s = d.titel + u'\n' + d.regelwerk + u'\n' + d.fehler;
    for (const auto &angaben : {d.angabenLinks, d.angabenRechts})
        for (const auto &[name, wert] : angaben)
            s += u'\n' + name + u'|' + wert;
    for (const Abschnitt &x : d.abschnitte) {
        s += u'\n' + x.ueberschrift + u'\n' + x.kopfzeilen.join(u'\n') + u'\n';
        for (const Zeile &z : x.zeilen)
            s += u'\n' + z.zellen.join(u'|');
        s += u'\n' + x.hinweise.join(u'\n');
    }
    return s;
}

Dokument druck(const Veranstaltung &v, Liste l, int ri, DruckSprache sprache = DruckSprache::Deutsch)
{
    Druckauftrag a;
    a.liste = l;
    a.turnierIndex = 0;
    a.rundenIndex = ri;
    a.sprache = sprache;
    return erzeuge(v, a);
}

QString seiten(const Veranstaltung &v, const HtmlExportOptionen &e)
{
    QTemporaryDir o;
    QString alles;
    if (!exportiereHtml(v, o.path(), e).ok)
        return alles;
    for (const QFileInfo &i : QDir(o.path()).entryInfoList({QStringLiteral("*.html")}, QDir::Files)) {
        QFile d(i.filePath());
        if (d.open(QIODevice::ReadOnly))
            alles += QString::fromUtf8(d.readAll());
    }
    return alles;
}

} // namespace

class TstTafAblauf : public QObject
{
    Q_OBJECT

private slots:
    // 20 Paare, 5 WR: nach jeder Runde speichern, laden, drucken, weiterführen.
    void ganzesTurnier()
    {
        Veranstaltung v = mit(beginne(20), 20);
        std::string f;
        const auto sichern = [&] {
            const QJsonObject o = nachJson(v);
            Veranstaltung w;
            QString fehler;
            QVERIFY2(ausJson(o, w, &fehler), qPrintable(fehler));
            QCOMPARE(nachJson(w), o);
            v = w;
            for (int l = 0; l <= static_cast<int>(Liste::Vorstellungsliste); ++l)
                for (int ri = 0; ri < static_cast<int>(v.turniere[0].runden.size()); ++ri)
                    for (const DruckSprache s : {DruckSprache::Deutsch, DruckSprache::Englisch})
                        druck(v, static_cast<Liste>(l), ri, s);
        };
        const auto t = [&]() -> Turnier & { return v.turniere[0]; };
        QCOMPARE(effektiveTaenze(t(), t().runden[0]), (Taenze{"Slow", "Quick"}));
        QCOMPARE(t().runden[0].zuQualifizieren, 12);
        auto k = alle(1, 6, 10);
        k.merge(alle(7, 13, 6));
        k.merge(alle(14, 20, 3));
        kreuze(t(), k);
        sichern();
        QVERIFY2(legeHoffnungsrundeAn(t(), 0, 6, 6, regeln(), &f), f.c_str());
        QCOMPARE(effektiveTaenze(t(), t().runden[1]), (Taenze{"Slow"}));
        QCOMPARE(t().runden[1].wertungen.size(), std::size_t(1));
        kreuze(t(), {{7, 5}, {8, 5}, {9, 5}, {10, 4}, {11, 4}, {14, 4}, {12, 2}, {13, 1}});
        sichern();
        QVERIFY2(weiter(t(), 6, &f), f.c_str());
        QCOMPARE(t().runden[2].startnummern, (std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 14}));
        QCOMPARE(effektiveTaenze(t(), t().runden[2]), (Taenze{"Quick"}));
        QCOMPARE(t().runden[2].zuQualifizieren, 6);
        kreuze(t(), {{1, 5}, {2, 5}, {3, 5}, {7, 4}, {14, 4}, {4, 3}, {5, 2}, {6, 1}, {8, 1}});
        sichern();
        QVERIFY2(weiter(t(), 6, &f), f.c_str());
        QCOMPARE(t().runden[3].art, Rundenart::Endrunde);
        QCOMPARE(effektiveTaenze(t(), t().runden[3]), (Taenze{"Slow", "Quick"}));
        plaetze(t(), {{14, 1, 2, 3, 4, 7}});
        sichern();
        PLATZ(t(), 14, 1, 1);
        PLATZ(t(), 7, 6, 6);
        PLATZ(t(), 5, 7, 7);
        PLATZ(t(), 6, 8, 9);
        PLATZ(t(), 9, 10, 12);
        PLATZ(t(), 12, 13, 13); // Hoffnungsrunde: nur deren Kreuze
        PLATZ(t(), 13, 14, 14);
        PLATZ(t(), 15, 15, 20);
        QVERIFY2(gesamtergebnisImTurnier(t(), regeln()).hinweise.empty(), "Hinweise");
    }

    // Fallen in der Hoffnungsrunde alle aus, tanzen die direkt Qualifizierten allein weiter.
    void hoffnungsrundeGanzAusgefallen()
    {
        std::string f;
        Turnier t = beginne(10);
        auto k = alle(1, 5, 10);
        k.merge(alle(6, 10, 3));
        kreuze(t, k);
        QVERIFY2(legeHoffnungsrundeAn(t, 0, 5, 1, regeln(), &f), f.c_str());
        for (int nr = 6; nr <= 10; ++nr)
            t.runden[1].ausfaelle.push_back({nr, 0, Ausfallart::Verletzung, true, {}, {}});
        const Schnittanalyse a = schnittanalyse(t, 1, regeln());
        QCOMPARE(a.optionen.size(), std::size_t(1));
        QCOMPARE(a.optionen[0].paare, 0);
        for (const Qualifikationszeile &z : qualifikationszeilen(t, 1, 0, regeln()))
            QVERIFY(z.lage != Qualifikationszeile::Lage::Weiter);
        QVERIFY(!weiter(t, 1, &f));
        QVERIFY2(weiter(t, 0, &f), f.c_str());
        QCOMPARE(t.runden.back().startnummern, (std::vector<int>{1, 2, 3, 4, 5}));
        QCOMPARE(t.runden.back().art, Rundenart::Endrunde);
        QVERIFY(!folgerundeWeichtAb(t, 1, 0, regeln()));
    }

    // Zwischenrunden im Wechsel, zuerst Quick (F.2.5); eine Hoffnungsrunde dazwischen zählt nicht mit.
    void tanzwechsel()
    {
        Turnier t = beginne(60, 3);
        std::string f;
        QCOMPARE(t.runden[0].zuQualifizieren, 48);
        kreuze(t, alle(1, 48, 6));
        QVERIFY2(weiter(t, 48, &f), f.c_str());
        kreuze(t, alle(1, 24, 3));
        QVERIFY2(weiter(t, 24, &f), f.c_str());
        kreuze(t, alle(1, 12, 3));
        QVERIFY2(weiter(t, 12, &f), f.c_str());
        kreuze(t, alle(1, 6, 3));
        QVERIFY2(weiter(t, 6, &f), f.c_str());
        std::vector<Taenze> ist;
        for (const Runde &r : t.runden)
            ist.push_back(effektiveTaenze(t, r));
        QCOMPARE(ist, (std::vector<Taenze>{{"Slow", "Quick"}, {"Quick"}, {"Slow"}, {"Quick"}, {"Slow", "Quick"}}));

        // Der Zeitplan plant dieselben Tänze und Dauern, bevor eine Runde angelegt ist.
        const Veranstaltung v = veranstaltung(60, 3);
        std::vector<Taenze> plan;
        for (const Planrunde &p : planrunden(v, v.turniere[0]))
            plan.push_back(p.taenze);
        QCOMPARE(plan, ist);
    }

    void vorschlag_data()
    {
        QTest::addColumn<int>("paare");
        QTest::addColumn<int>("kreuze"); // 0: gleich die Endrunde
        for (const auto &[p, k] : std::map<int, int>{{2, 0}, {8, 0}, {9, 6}, {14, 6}, {15, 12}, {27, 12}, {28, 24}, {52, 24}, {53, 48}, {100, 48}})
            QTest::newRow(qPrintable(QStringLiteral("%1 Paare").arg(p))) << p << k;
    }
    void vorschlag()
    {
        QFETCH(int, paare);
        QFETCH(int, kreuze);
        const Turnier t = beginne(paare, 3);
        QCOMPARE(t.runden[0].zuQualifizieren, kreuze);
        QCOMPARE(t.runden[0].art == Rundenart::Endrunde, kreuze == 0);
    }

    // L.3.2 a: Was in der angestrebten Stärke liegt, ist ohne Begründung möglich; der Rest nur mit.
    void schnitte()
    {
        Turnier t = beginne(20);
        auto k = alle(1, 11, 10);
        k.merge(alle(12, 13, 5));  // genau die Hälfte: keine Majorität, nur Hinweis (TAF-A1)
        k.merge(alle(14, 16, 2));
        kreuze(t, k);
        const Schnittanalyse a = schnittanalyse(t, 0, regeln());
        std::map<int, Zulaessigkeit> z;
        std::string hinweis11, hinweis13;
        for (const Schnittoption &o : a.optionen) {
            z[o.paare] = o.zulaessigkeit;
            (o.paare == 11 ? hinweis11 : o.paare == 13 ? hinweis13 : hinweis11) += o.paare == 11 || o.paare == 13 ? o.begruendung : "";
        }
        QVERIFY(z.count(11) && z.count(13) && z.count(16));
        QVERIFY(z[11] != Zulaessigkeit::Turnierleitung && z[13] != Zulaessigkeit::Turnierleitung);
        QCOMPARE(z[16], Zulaessigkeit::Turnierleitung);
        QVERIFY2(hinweis13.find("12, 13") != std::string::npos, hinweis13.c_str());
        QVERIFY2(hinweis11.find("Nr.") == std::string::npos, hinweis11.c_str());
        QVERIFY(a.vorschlag >= 0);
    }

    // Beispiel aus L.3.5: 12 im Semifinale, der 9. wird disqualifiziert.
    void disqualifikationInDerZwischenrunde()
    {
        Turnier t = beginne(20);
        std::string f;
        auto k = alle(1, 12, 10);
        for (int i = 13; i <= 20; ++i)
            k[i] = 21 - i;
        kreuze(t, k);
        QVERIFY2(weiter(t, 12, &f), f.c_str());
        // Die Summen reichen bei einem Tanz bis 5: 7. und 8., 9., 10. und 11., 12. unterscheiden sich.
        kreuze(t, {{1, 5}, {2, 5}, {3, 5}, {4, 5}, {5, 5}, {6, 5}, {7, 4}, {8, 4}, {9, 3}, {10, 2}, {11, 1}, {12, 0}});
        QVERIFY2(weiter(t, 6, &f), f.c_str());
        plaetze(t, {bereich(1, 6)});
        PLATZ(t, 10, 10, 10);
        disqualifiziere(t, 1, 9, true);
        QVERIFY(platz(t, 9).ohnePlatz());
        PLATZ(t, 8, 7, 8);
        PLATZ(t, 10, 9, 9);
        PLATZ(t, 11, 10, 10);
        PLATZ(t, 12, 11, 11); // Platz 12 wird nicht vergeben …
        PLATZ(t, 13, 13, 13); // … und die Vorrunde bleibt
        PLATZ(t, 20, 20, 20);
        // Die Liste der Ausgeschiedenen (Aushang, Ergebnisliste) nennt dieselben Plätze.
        const auto aus = ausgeschiedenePaare(t, 0);
        QCOMPARE(aus.size(), std::size_t(8));
        for (const AusgeschiedenesPaar &p : aus)
            QCOMPARE(p.platzVon, platz(t, p.startnummer).von);
    }

    // Sieger disqualifiziert: Redance zwischen 2 und 3, die übrigen rücken nach (L.3.5).
    void redance()
    {
        Turnier t = endrunde();
        QVERIFY(!stichrundeUmPlatzEins(t, regeln()).moeglich);
        disqualifiziere(t, 0, 1, true);
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, regeln());
        QVERIFY2(a.moeglich, a.grund.c_str());
        QVERIFY(a.siegerDisqualifiziert);
        QCOMPARE(a.startnummern, (std::vector<int>{2, 3}));
        std::string f;
        QVERIFY2(legeStichrundeAn(t, a, kJetzt, "Supervisor", regeln(), &f), f.c_str());
        QCOMPARE(taenzeDerStichrunde(t, t.stichrunden[0]), (Taenze{"Slow", "Quick"}));
        QVERIFY(stichrundeUmPlatzEinsOffen(t));
        QVERIFY(!stichrundeUmPlatzEins(t, regeln()).moeglich);
        for (auto &tanz : t.stichrunden[0].wertungen)
            tanz = {std::vector<int>(5, 2), std::vector<int>(5, 1)};
        t.stichrunden[0].erfassteZettel = t.wertungsrichterIds;
        QVERIFY(!stichrundeUmPlatzEinsOffen(t));
        PLATZ(t, 3, 1, 1);
        PLATZ(t, 2, 2, 2);
        PLATZ(t, 4, 3, 3);
        PLATZ(t, 6, 5, 5);
        QVERIFY(platz(t, 1).ohnePlatz());

        // Speichern, laden, drucken, Webseite.
        Veranstaltung v = mit(t, 6), w;
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        QVERIFY(w.turniere[0].stichrunden[0].siegerDisqualifiziert);
        QCOMPARE(nachJson(w), nachJson(v));
        const QString bericht = allerText(druck(v, Liste::Turnierbericht, 0));
        QVERIFY2(bericht.contains(QStringLiteral("disqualifiziert")), qPrintable(bericht));
        QVERIFY2(allerText(druck(v, Liste::Ergebnisliste, 0)).contains(QStringLiteral("der letzte Platz der Runde wird nicht vergeben")), "Hinweis fehlt");

        // Disqualifikation zurückgenommen: Der Redance zählt nicht mehr.
        t.runden[0].ausfaelle.clear();
        QVERIFY(stichrundeUeberholt(t, t.stichrunden[0]));
        PLATZ(t, 1, 1, 1);
        PLATZ(t, 2, 2, 2);
    }

    // Kein Redance, wenn ein anderer als der Sieger disqualifiziert wird oder der Sieger schon vorher ausschied.
    void keinRedance()
    {
        Turnier t = endrunde();
        disqualifiziere(t, 0, 2, true);
        QVERIFY(!stichrundeUmPlatzEins(t, regeln()).moeglich);
        PLATZ(t, 3, 2, 2);
        PLATZ(t, 6, 5, 5);
        // Bei zwei Paaren bleibt nach der Disqualifikation des Siegers eines: Es hat gewonnen.
        t = beginne(2);
        plaetze(t, {{1, 2}});
        disqualifiziere(t, 0, 1, true);
        QVERIFY(!stichrundeUmPlatzEins(t, regeln()).moeglich);
        PLATZ(t, 2, 1, 1);
    }

    // Geteilter Zweiter: alle Zweiten tanzen mit (Annahme TAF-A13).
    void redanceGeteilterZweiter()
    {
        Turnier t = beginne(6, 4);
        // Zwei Wertungsrichter so, zwei andersherum: Nr. 2 und 3 stehen in beiden Tänzen gleich.
        for (auto &tanz : t.runden[0].wertungen)
            tanz = {{1, 1, 1, 1}, {2, 2, 3, 3}, {3, 3, 2, 2}, {4, 4, 4, 4}, {5, 5, 5, 5}, {6, 6, 6, 6}};
        erfasst(t, t.runden[0]);
        PLATZ(t, 2, 2, 3);
        disqualifiziere(t, 0, 1, true);
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, regeln());
        QVERIFY(a.moeglich);
        QCOMPARE(a.startnummern, (std::vector<int>{2, 3})); // aufgerückt: geteilter Erster, gewöhnliche Stichrunde
    }

    // Gleichstand auf Platz 1: Die Stichrunde muss sein (L.3.3).
    void stichrunde()
    {
        Turnier t = beginne(3, 4);
        for (auto &tanz : t.runden[0].wertungen)
            tanz = {{1, 1, 2, 2}, {2, 2, 1, 1}, {3, 3, 3, 3}};
        erfasst(t, t.runden[0]);
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, regeln());
        QVERIFY(a.moeglich && !a.siegerDisqualifiziert);
        QCOMPARE(a.startnummern, (std::vector<int>{1, 2}));
    }

    // F.2.8.4: Bleibt am Turniertag nur ein Paar, tanzt es trotzdem.
    void einPaar()
    {
        Veranstaltung v = veranstaltung(2);
        Turnier &t = v.turniere[0];
        t.meldungen[1].anwesenheit = Anwesenheit::FehltEntschuldigt;
        QCOMPARE(mindestpaareAmTurniertag(t, regeln()), 1);
        std::string f;
        beginneTurnier(t, kJetzt);
        QVERIFY2(legeErsteRundeAn(t, false, regeln(), &f), f.c_str());
        QCOMPARE(t.runden[0].art, Rundenart::Endrunde);
        plaetze(t, {{1}});
        PLATZ(t, 1, 1, 1);
        QVERIFY(!stichrundeUmPlatzEins(t, regeln()).moeglich);
        QVERIFY(allerText(druck(v, Liste::Ergebnisliste, 0)).contains(QStringLiteral("Erste1")));
        // Von Anfang an nur eine Meldung: kein Turnier (ab zwei startenden Paaren).
        const Veranstaltung w = veranstaltung(1);
        QCOMPARE(mindestpaareAmTurniertag(w.turniere[0], regeln()), 2);
        QCOMPARE(mindestpaareAmTurniertag(t, tso()), 2);
    }

    // Zettel der Endrunde mit den Kriterien (F.2.7), Kreuzzettel ohne; Musik an der Auslosung.
    void zettel()
    {
        const Veranstaltung v = mit(endrunde(), 6);
        const Dokument d = druck(v, Liste::Wertungsrichterzettel, 0);
        QVERIFY(!d.zettel.isEmpty());
        QCOMPARE(d.zettel.front().taenze.size(), 4);
        QCOMPARE(d.zettel.front().taenze.front(), QStringLiteral("Technik (max. 10)"));
        QVERIFY(d.zettel.front().taenze.last().contains(QStringLiteral("Platz")));
        QVERIFY(druck(v, Liste::Wertungsrichterzettel, 0, DruckSprache::Englisch).zettel.front().taenze.front().startsWith(QStringLiteral("Technique")));
        Turnier t = beginne(20);
        const Dokument kreuzzettel = druck(mit(t, 20), Liste::Wertungsrichterzettel, 0);
        for (const QString &s : kreuzzettel.zettel.front().taenze)
            QVERIFY2(!s.contains(QStringLiteral("max.")), qPrintable(s));
        QCOMPARE(musikangabe(t, t.runden[0], regeln()), std::string("Slow 80–110, Quick 110–136 Schläge/min, je 1:30 min; auf Wunsch Präsentationsrunde 1:00 min alle zusammen (Quick)"));
    }

    // Einzelwertungen bleiben ab Werk ungenannt (F.2.7), im Regie-Feed und auf Wunsch sind sie da.
    void veroeffentlichung()
    {
        Turnier t = endrunde();
        t.runden[0].beendet = kJetzt;
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        t.ablauf.ende = kJetzt;
        const Veranstaltung v = mit(t, 6);
        HtmlExportOptionen e;
        const QString ohne = seiten(v, e);
        QVERIFY(ohne.contains(QStringLiteral("Erste1")));
        e.wertungenAuchGegenRegel = true;
        const QString mitWertung = seiten(v, e);
        QVERIFY(mitWertung.size() > ohne.size());
        QVERIFY(mitWertung.contains(QStringLiteral("Wertungstabelle")));
        QVERIFY(!ohne.contains(QStringLiteral("Wertungstabelle")));
        const auto marken = [&](FeedZugang z) {
            FeedOptionen o;
            o.zugang = z;
            int n = 0;
            for (const FeedDokument &d : feedDokumente(v, o))
                n += QJsonDocument(d.inhalt).toJson().contains("\"marks\"");
            return n;
        };
        QCOMPARE(marken(FeedZugang::Oeffentlich), 0);
        QVERIFY(marken(FeedZugang::Regie) > 0);
    }

    // K.8: 10 Paare nach der Vorrunde: 5 im Großen, 5 im Kleinen Finale, dessen Sieger tanzt auch das Große (+1).
    void kleinesUndGrossesFinale()
    {
        Turnier t = beginne(10);
        std::map<int, int> k;
        for (int i = 1; i <= 10; ++i)
            k[i] = 11 - i;
        kreuze(t, k);
        const Finalangebot a = finalangebot(t, 0, regeln());
        QVERIFY(a.vorgesehen);
        QCOMPARE(a.vorschlag, 5);
        QCOMPARE(a.starter, 10);
        std::string f;
        QVERIFY2(legeFinaleAn(t, 0, 5, regeln(), &f), f.c_str());
        QCOMPARE(t.runden.size(), std::size_t(3));
        QCOMPARE(t.runden[1].startnummern, bereich(6, 10));
        QCOMPARE(t.runden[2].startnummern, bereich(1, 5));
        QCOMPARE(effektiveTaenze(t, t.runden[1]), (Taenze{"Slow", "Quick"}));
        QVERIFY(folgtKleinesFinale(t, 0));
        QVERIFY(!folgerundeWeichtAb(t, 0, t.runden[0].schnitt, regeln()));
        QVERIFY(ausgeschiedenePaare(t, 0).empty());

        const auto werte = [&](int ri, std::vector<int> folge) {
            Runde &r = t.runden[static_cast<std::size_t>(ri)];
            r.wertungen.assign(2, std::vector<std::vector<int>>(r.startnummern.size(), std::vector<int>(5, 0)));
            for (auto &tanz : r.wertungen)
                for (std::size_t s = 0; s < r.startnummern.size(); ++s)
                    for (int &w : tanz[s])
                        w = static_cast<int>(std::find(folge.begin(), folge.end(), r.startnummern[s]) - folge.begin()) + 1;
            erfasst(t, r);
        };
        werte(1, {8, 6, 7, 9, 10});
        QVERIFY(siegerFehltImGrossenFinale(t, 1));
        // Gegenprüfung zu R2-TL-1: Bis zum „Weiter“ fehlt der Sieger im Großen Finale; das ist keine Korrektur, also keine Warnung.
        t.runden[1].beendet.clear();
        QCOMPARE(folgefeldWarnung(t, 1, regeln()), std::string());
        t.runden[1].beendet = kJetzt;
        QVERIFY(!folgefeldWarnung(t, 1, regeln()).empty());
        trageSiegerInsGrosseFinale(t, 1, kJetzt);
        QVERIFY(!siegerFehltImGrossenFinale(t, 1));
        QCOMPARE(t.runden[2].startnummern, (std::vector<int>{1, 2, 3, 4, 5, 8}));
        QVERIFY(!folgerundeWeichtAb(t, 0, t.runden[0].schnitt, regeln()));
        // Der Sieger des Kleinen Finales wird Dritter im Großen; dahinter rücken die übrigen des Kleinen auf Platz 7 bis 10.
        werte(2, {1, 2, 8, 3, 4, 5});
        QCOMPARE(platz(t, 8), (Platzbereich{3, 3}));
        QCOMPARE(platz(t, 5), (Platzbereich{6, 6}));
        QCOMPARE(platz(t, 6), (Platzbereich{7, 7}));
        QCOMPARE(platz(t, 10), (Platzbereich{10, 10}));

        // Speichern und laden
        Veranstaltung v = mit(t, 10), w;
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        QVERIFY(w.turniere[0].runden[1].siegerWeiter);
        QCOMPARE(nachJson(w), nachJson(v));

        // Korrektur im Kleinen Finale: Der neue Sieger tanzt, die alten Wertungen des Großen sind weg.
        werte(1, {6, 8, 7, 9, 10});
        QVERIFY(siegerFehltImGrossenFinale(t, 1));
        trageSiegerInsGrosseFinale(t, 1, kJetzt);
        QCOMPARE(t.runden[2].startnummern, bereich(1, 6));
        QCOMPARE(erfassteWertungen(t.runden[2]), 0);
        QVERIFY(nimmFinaleZurueck(t, 0, kJetzt));
        QCOMPARE(t.runden.size(), std::size_t(1));
    }
    void finaltabelle()
    {
        const std::map<int, int> soll{{9, 5}, {11, 5}, {12, 5}, {13, 6}, {15, 6}, {16, 0}};
        for (const auto &[paare, gross] : soll) {
            Turnier t = beginne(paare);
            std::map<int, int> k;
            for (int i = 1; i <= 10; ++i)
                k[i] = 11 - i;
            kreuze(t, k);
            QCOMPARE(finalangebot(t, 0, regeln()).vorschlag, gross);
        }
    }

    // K.6, L.3.4: Vier Paare gleich um zwei Plätze; ein Redance reiht sie, auch auf den Plätzen der Ausgeschiedenen.
    void redanceAmKreuzschnitt()
    {
        Turnier t = beginne(12);
        std::map<int, int> k = alle(1, 4, 10);
        for (int i = 5; i <= 8; ++i)
            k[i] = 5;
        k[9] = k[10] = 2;
        kreuze(t, k);
        t.runden[0].zuQualifizieren = 6;
        QCOMPARE(kreuzgrenzen(t, t.runden[0]), (std::vector<int>{4, 8, 10, 12}));
        const Stichrundenanlass a = redanceAmSchnitt(t, 0, 6, regeln());
        QVERIFY2(a.moeglich, a.grund.c_str());
        QCOMPARE(a.startnummern, bereich(5, 8));
        QCOMPARE(a.freiePlaetze, 2);
        QVERIFY(!redanceAmSchnitt(t, 0, 8, regeln()).moeglich);
        std::string f;
        QVERIFY2(legeStichrundeAn(t, a, kJetzt, "Supervisor", regeln(), &f), f.c_str());
        QCOMPARE(redanceIndex(t, 0), 0);
        QVERIFY(reihungNachRedance(t, t.runden[0]).empty()); // noch nicht gewertet
        Stichrunde &s = t.stichrunden[0];
        const std::vector<int> folge{7, 5, 8, 6};
        for (auto &tanz : s.wertungen)
            for (std::size_t i = 0; i < s.startnummern.size(); ++i)
                for (int &w : tanz[i])
                    w = static_cast<int>(std::find(folge.begin(), folge.end(), s.startnummern[i]) - folge.begin()) + 1;
        QCOMPARE(kreuzgrenzen(t, t.runden[0]), (std::vector<int>{4, 5, 6, 7, 8, 10, 12}));
        QVERIFY2(weiter(t, 6, &f), f.c_str());
        QCOMPARE(t.runden[1].startnummern, (std::vector<int>{1, 2, 3, 4, 5, 7}));
        plaetze(t, {{1, 2, 3, 4, 5, 7}});
        QCOMPARE(platz(t, 8), (Platzbereich{7, 7}));
        QCOMPARE(platz(t, 6), (Platzbereich{8, 8}));
        QCOMPARE(platz(t, 9), (Platzbereich{9, 10}));
        // Nach einer Korrektur der Kreuze zählt der Redance nicht mehr.
        k[5] = 6;
        Turnier x = t;
        x.runden.resize(1);
        kreuze(x, k);
        QVERIFY(stichrundeUeberholt(x, x.stichrunden[0]));
        QCOMPARE(kreuzgrenzen(x, x.runden[0]), (std::vector<int>{4, 5, 8, 10, 12}));
    }

    // L.3.3: Endet die Stichrunde um Platz 1 gleich, folgt eine weitere. L.3.5 auch, wenn ihr Sieger disqualifiziert wird.
    void stichrundeNochmal()
    {
        Turnier t = beginne(4);
        plaetze(t, {{1, 2, 3, 4}, {2, 1, 3, 4}});
        for (int i = 0; i < 2; ++i) {
            const Stichrundenanlass a = stichrundeUmPlatzEins(t, regeln());
            QVERIFY2(a.moeglich, a.grund.c_str());
            QCOMPARE(a.startnummern, (std::vector<int>{1, 2}));
            QCOMPARE(a.wiederholung, i);
            QVERIFY(legeStichrundeAn(t, a, kJetzt, "Regelwerk", regeln()));
            QVERIFY(!stichrundeUmPlatzEins(t, regeln()).moeglich); // erst werten
            Stichrunde &s = t.stichrunden.back();
            for (std::size_t tanz = 0; tanz < 2; ++tanz) // erst je Tanz ein anderer Sieger, beim zweiten Mal immer Nr. 2
                for (int &w : s.wertungen[tanz][0])
                    w = i == 0 && tanz == 0 ? 1 : 2;
            for (std::size_t tanz = 0; tanz < 2; ++tanz)
                for (int &w : s.wertungen[tanz][1])
                    w = i == 0 && tanz == 0 ? 2 : 1;
        }
        QVERIFY(!stichrundeUmPlatzEins(t, regeln()).moeglich);
        QCOMPARE(platz(t, 2), (Platzbereich{1, 1}));
        QCOMPARE(platz(t, 1), (Platzbereich{2, 2}));
        disqualifiziere(t, 0, 2, true);
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, regeln());
        QVERIFY2(a.moeglich, a.grund.c_str());
        QVERIFY(a.siegerDisqualifiziert);
        QCOMPARE(a.startnummern, (std::vector<int>{1, 3}));
    }

    void dateifehler_data()
    {
        QTest::addColumn<QByteArray>("alt");
        QTest::addColumn<QByteArray>("neu");
        QTest::addColumn<QString>("stelle");
        QTest::newRow("Tanz fremd") << QByteArray("\"taenze\": [\"Slow\"]") << QByteArray("\"taenze\": [\"Samba\"]") << QStringLiteral("taenze");
        QTest::newRow("Tanz doppelt") << QByteArray("\"taenze\": [\"Slow\"]") << QByteArray("\"taenze\": [\"Slow\", \"Slow\"]") << QStringLiteral("taenze");
        QTest::newRow("Wechsel ohne Wechsel") << QByteArray("[[\"Quick\"], [\"Slow\"]]") << QByteArray("[[\"Quick\"]]") << QStringLiteral("taenzeImWechsel");
        QTest::newRow("Dauer verdreht") << QByteArray("\"tanzdauer\": {\"von\": 90, \"bis\": 90}") << QByteArray("\"tanzdauer\": {\"von\": 90, \"bis\": 60}") << QStringLiteral("tanzdauer");
        QTest::newRow("Stärke verdreht") << QByteArray("[12, 10, 14]") << QByteArray("[12, 14, 10]") << QStringLiteral("staerken");
        QTest::newRow("Höchstwert 0") << QByteArray("\"hoechstwert\": 10") << QByteArray("\"hoechstwert\": 0") << QStringLiteral("hoechstwert");
        QTest::newRow("Tempo verdreht") << QByteArray("\"von\": 80, \"bis\": 110") << QByteArray("\"von\": 180, \"bis\": 110") << QStringLiteral("tempo");
    }
    void dateifehler()
    {
        QFETCH(QByteArray, alt);
        QFETCH(QByteArray, neu);
        QFETCH(QString, stelle);
        QFile d(QStringLiteral(TZ_REGELWERK_ORDNER "/taf-2027.json"));
        QVERIFY(d.open(QIODevice::ReadOnly));
        QByteArray roh = d.readAll();
        QVERIFY(roh.contains(alt));
        roh.replace(alt, neu);
        Regelwerk r;
        QString fehler;
        QVERIFY(!ladeRegelwerk(roh, r, &fehler));
        QVERIFY2(fehler.contains(stelle), qPrintable(fehler));
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    TstTafAblauf t;
    return QTest::qExec(&t, argc, argv);
}
#include "tst_tafablauf.moc"

// Auslosung und Startfolge als HTML (auslosungstext.h). Alle Daten sind erfunden.
#include "testregelwerk.h"
#include "auslosungstext.h"
#include "namenstext.h"
#include "sprache.h"
#include "kern/stammdaten.h"

#include <QtTest>

using namespace tz;

namespace {

const Auslosungstext::Stil kStil{QStringLiteral("17pt"), QStringLiteral("#888"), QStringLiteral("#f00")};

Veranstaltung veranstaltung()
{
    Veranstaltung v;
    for (int i = 0; i < 2; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = wrKennung(i);
        w.name = i ? "Robin Test" : "Alex Probe";
        v.wertungsrichter.push_back(w);
    }
    Turnier t;
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.wertungsrichterIds = {1};
    for (int i = 0; i < 2; ++i) {
        Starter s;
        s.id = i + 1;
        s.art = StarterArt::Team;
        s.teamname = i ? "Team <B>" : "Team A";
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = 11 + i;
        t.meldungen.push_back(m);
    }
    Runde r;
    r.startnummern = {11, 12};
    t.runden.push_back(r);
    v.turniere.push_back(t);
    return v;
}

} // namespace

class TstAuslosungstext : public QObject {
    Q_OBJECT
private slots:
    void cleanup() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void kleineHelfer()
    {
        QCOMPARE(nummernText({3, 1, 2}, QStringLiteral("; ")), QStringLiteral("3; 1; 2"));
        QCOMPARE(gruppenzahl({}), 0);
        QCOMPARE(gruppenzahl({{{1}, {2}}, {{1}, {2}, {3}}}), 3);
    }

    void gruppenNebeneinander()
    {
        const Veranstaltung v = veranstaltung();
        Runde r;
        r.auslosung.gruppen = {{{12, 3}, {7}}, {{3}, {7, 12}}};
        const Auslosungstext a(v, v.turniere[0], kStil);
        const auto zelle = [](const char *x) { return QStringLiteral("<td style='padding:3px 24px 3px 0'>%1</td>").arg(QString::fromUtf8(x)); };
        QCOMPARE(a.auslosung(r),
                 QStringLiteral("<div style='font-size:17pt'><table cellspacing='0'><tr>") + zelle("") + zelle("<span style='color:#888'>Gruppe 1</span>")
                     + zelle("<span style='color:#888'>Gruppe 2</span>") + QStringLiteral("</tr><tr>") + zelle("<b>Langsamer Walzer</b>") + zelle("3&nbsp; 12")
                     + zelle("7") + QStringLiteral("</tr><tr>") + zelle("<b>Tango</b>") + zelle("3") + zelle("7&nbsp; 12") + QStringLiteral("</tr></table></div>"));
    }

    // Mehr als vier Gruppen stehen untereinander, der Tanz nur in der ersten Zeile.
    void gruppenUntereinander()
    {
        const Veranstaltung v = veranstaltung();
        Runde r;
        r.auslosung.gruppen = {{{1}, {2}, {3}, {4}}};
        const Auslosungstext a(v, v.turniere[0], kStil);
        QCOMPARE(a.auslosung(r).count(QStringLiteral("<tr>")), 2);
        r.auslosung.gruppen[0].push_back({5});
        const QString html = a.auslosung(r);
        QCOMPARE(html.count(QStringLiteral("<tr>")), 5);
        QCOMPARE(html.count(QStringLiteral("Langsamer Walzer")), 1);
    }

    void battles()
    {
        const Veranstaltung v = veranstaltung();
        Runde r;
        QVERIFY(Auslosungstext::begegnungen(r).isEmpty());
        r.begegnungen = true;
        r.auslosung.gruppen = {{{1, 2}, {3}}};
        QCOMPARE(Auslosungstext::begegnungen(r), (QStringList{QStringLiteral("Battle 1: 1 gegen 2"), QStringLiteral("Battle 2: 3 (Freilos)")}));
        QCOMPARE(Auslosungstext(v, v.turniere[0], kStil).auslosung(r),
                 QStringLiteral("<div style='font-size:17pt'>Battle 1: 1 gegen 2<br>Battle 2: 3 (Freilos)</div>"));
    }

    void folgeMitNamen()
    {
        const Veranstaltung v = veranstaltung();
        const QString html = Auslosungstext(v, v.turniere[0], kStil).startfolge({12, 99});
        QVERIFY(html.contains(QStringLiteral("<span style='color:#888'>1.</span>")) && html.contains(QStringLiteral("<b>12</b>")));
        QVERIFY(html.contains(QStringLiteral("Team &lt;B&gt;")) && !html.contains(QStringLiteral("<B>")));
        QVERIFY(html.contains(QStringLiteral("<b>99</b></td><td style='padding:2px 16px 2px 0'></td></tr>"))); // nicht (mehr) gemeldet
    }

    void vortraegeMitGruppen()
    {
        Veranstaltung v = veranstaltung();
        Runde &r = v.turniere[0].runden[0];
        r.einzelvortrag = true;
        const Auslosungstext a(v, v.turniere[0], kStil);
        const auto name = [](int id) { return QStringLiteral("WR%1").arg(id); };
        QCOMPARE(a.vortraege(r, name), QString());
        r.auslosung.herkunft = Losherkunft::Extern;
        r.auslosung.gruppen = {{{12}, {11}}, {{12}, {11}}};
        QCOMPARE(a.vortraege(r, name), a.startfolge({12, 11}));
        r.startnummern = {11, 12, 13};
        QCOMPARE(a.vortraege(r, name), QStringLiteral("<p style='color:#f00'><b>Die Startfolge passt nicht mehr zum Starterfeld – bitte neu auslosen oder festlegen.</b></p>"));
        r.startnummern = {11, 12};
        Wrgruppe g;
        g.name = "TQ";
        g.wertungsrichterIds = {1, 2};
        r.wrGruppen = {g, Wrgruppe{}};
        const QString html = a.vortraege(r, name);
        QVERIFY2(html.startsWith(a.startfolge({12, 11})) && html.contains(QStringLiteral("WR-Gruppe „TQ“")) && html.contains(QStringLiteral(": WR1, WR2<br>")), qPrintable(html));
        QVERIFY(html.endsWith(QStringLiteral(": noch nicht gelost</p>")));
    }

    // Zwei Solotänze nebeneinander, der dritte darunter.
    void dreiSolotaenze()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.taenze = {"Langsamer Walzer", "Tango", "Quickstep"};
        Runde &r = t.runden[0];
        r.phasentyp = Phasentyp::Platzierung;
        r.solotaenze = t.taenze;
        r.auslosung.herkunft = Losherkunft::Extern;
        r.auslosung.jeTanz = true;
        r.auslosung.gruppen = {{{12}, {11}}, {{11}, {12}}, {{12}, {11}}};
        const Auslosungstext a(v, t, kStil);
        const auto spalte = [&](const char *tanz, const std::vector<int> &folge) {
            return QStringLiteral("<td valign='top' style='padding:6px 32px 0 0'><b>%1 (solo)</b>%2</td>").arg(QString::fromUtf8(tanz), a.startfolge(folge));
        };
        QCOMPARE(a.solofolgen(r), QStringLiteral("<table cellspacing='0'><tr>") + spalte("Langsamer Walzer", {12, 11}) + spalte("Tango", {11, 12})
                                      + QStringLiteral("</tr><tr>") + spalte("Quickstep", {12, 11}) + QStringLiteral("</tr></table>"));
    }

    // Was die Rundenseite zeigt: Gruppen, Startfolge oder Tanzfolge, und was nicht mehr passt.
    void ganzeRunde()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        Runde &r = t.runden[0];
        r.phasentyp = Phasentyp::Auswahl;
        t.ablauf.runde = 0;
        const Auslosungstext a(v, t, kStil);
        const auto name = [](int id) { return QStringLiteral("WR%1").arg(id); };
        const QString veraltet = QStringLiteral("<p style='color:#f00'><b>Passt nicht mehr zum Starterfeld – bitte neu auslosen oder unter „Sonderfall …“ eingeben.</b></p>");
        const QString folge = QStringLiteral("<p style='color:#f00'><b>Die Startfolge passt nicht mehr zum Starterfeld – bitte neu auslosen oder festlegen.</b></p>");
        QCOMPARE(a.runde(1, name), QString());
        r.auslosung.herkunft = Losherkunft::Extern;
        r.auslosung.jeTanz = true;
        r.auslosung.gruppen = {{{12}, {11}}, {{11}, {12}}};
        QCOMPARE(a.runde(1, name), a.auslosung(r));
        r.startnummern = {11, 12, 13};
        QCOMPARE(a.runde(1, name), veraltet + a.auslosung(r));
        r.einzelvortrag = true;
        QCOMPARE(a.runde(1, name), a.vortraege(r, name));
        r.einzelvortrag = false;
        r.startnummern = {11, 12};
        // Finale: die Tänze in ihrer Folge, erst mit Solotänzen auch die Startfolge.
        r.phasentyp = Phasentyp::Platzierung;
        QCOMPARE(a.runde(1, name), QStringLiteral("<div style='font-size:17pt'>1. Langsamer Walzer<br>2. Tango</div>"));
        r.solotaenze = {"Tango"};
        const QString solo = a.runde(1, name);
        QVERIFY2(solo.startsWith(QStringLiteral("<div style='font-size:17pt'>1. Langsamer Walzer (Gruppe)<br>2. Tango (solo)<br>3. Tango (Gruppe)</div>")), qPrintable(solo));
        QVERIFY2(solo.endsWith(a.solofolgen(r)) && solo.contains(QStringLiteral("Tango (solo)</b>")), qPrintable(solo));
        r.startnummern = {11, 12, 13};
        QVERIFY(a.runde(1, name).endsWith(folge));
    }

    void gemischtePaare()
    {
        Veranstaltung v = veranstaltung();
        Turnier anderes;
        Runde r;
        Partnerzuteilung p, q;
        p.startnummer = 11;
        p.partner = 21;
        p.gruppe = q.gruppe = 1;
        p.gewertet = true;
        q.startnummer = 12;
        q.partner = 21;
        q.gewertet = false;
        r.partner = {{p}};
        const Auslosungstext a(v, v.turniere[0], kStil);
        QVERIFY(a.partner(anderes, r).contains(QStringLiteral(">11 + 21<")));
        QVERIFY(!a.partner(anderes, r).contains(u'*'));
        r.partner[0].push_back(q);
        const QString html = a.partner(anderes, r);
        QVERIFY(html.contains(QStringLiteral("11 + 21,   12 + 21*")) && html.endsWith(QStringLiteral("<p>* weiterer Durchgang, wird nicht gewertet</p>")));
    }

    void wertungsrichterDerRunde()
    {
        const Veranstaltung v = veranstaltung();
        const Turnier &t = v.turniere[0];
        QCOMPARE(richterAnzeige(v, &t, &t.runden[0], 1), QStringLiteral("A Alex Probe"));
        QCOMPARE(richterAnzeige(v, &t, &t.runden[0], 2), QStringLiteral("B Robin Test")); // nicht in der Runde
        QCOMPARE(richterAnzeige(v, nullptr, nullptr, 1), QStringLiteral("A Alex Probe"));
        QCOMPARE(richterAnzeige(v, &t, &t.runden[0], 42), QStringLiteral("?"));
        QCOMPARE(kennungText({nullptr}, 0), QStringLiteral("A"));
    }
};

QTEST_GUILESS_MAIN(TstAuslosungstext)
#include "tst_auslosungstext.moc"

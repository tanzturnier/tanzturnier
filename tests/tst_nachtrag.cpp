// Paar kommt nach der Auslosung dazu (src/kern/nachtrag.*). Alle Daten sind erfunden.
#include "testregelwerk.h"
#include "kern/ablauf.h"
#include "kern/auslosung.h"
#include "kern/checkin.h"
#include "kern/nachtrag.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/zeitplan.h"

#include <QtTest>

#include <algorithm>
#include <set>

using namespace tz;

namespace {

constexpr const char *kJetzt = "2026-12-29T14:00:00";

void neuerStarter(Veranstaltung &v)
{
    Starter s;
    s.id = static_cast<int>(v.starter.size()) + 1;
    s.partner = {"Max", "Muster" + std::to_string(s.id), {}, {}};
    s.partnerin = {"Erika", "Probe" + std::to_string(s.id), {}, {}};
    v.starter.push_back(s);
}

// Ein Turnier, `paare` anwesend, erste Runde angelegt und in `gruppen` Gruppen gelost (0 = nicht gelost).
Veranstaltung ausgelost(int paare, int gruppen, Losart art = Losart::JeTanz, const char *zulassung = "")
{
    Veranstaltung v;
    v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
    Turnier t;
    t.id = 1;
    t.titel = "Hgr. C Latein";
    t.taenze = {"SB", "CC", "RB", "JV"};
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    t.zulassung = zulassung;
    t.losart = art;
    v.turniere.push_back(t);
    for (int i = 0; i < paare; ++i) {
        neuerStarter(v);
        melde(v, v.turniere[0], v.starter.back().id).anwesenheit = Anwesenheit::Anwesend;
    }
    Turnier &x = v.turniere[0];
    if (!legeErsteRundeAn(x, true))
        qFatal("erste Runde fehlt");
    x.ablauf.zustand = Ablaufzustand::Laeuft;
    x.ablauf.schritt = Ablaufschritt::Rundenermittlung;
    x.ablauf.runde = 0;
    if (gruppen > 0)
        loseRunde(x, x.runden[0], art, gruppen, 7, kJetzt);
    return v;
}

int meldeNach(Veranstaltung &v)
{
    neuerStarter(v);
    return meldeNachImCheckin(v, 0, v.starter.back().id, nullptr, kJetzt);
}

Auslosung ohne(Auslosung a, int nr)
{
    for (auto &tanz : a)
        for (auto &g : tanz)
            std::erase(g, nr);
    return a;
}

bool gleichGross(const Auslosung &a)
{
    return std::all_of(a.begin(), a.end(), [](const auto &tanz) {
        const auto [min, max] = std::minmax_element(tanz.begin(), tanz.end(), [](const auto &x, const auto &y) { return x.size() < y.size(); });
        return max->size() - min->size() <= 1;
    });
}

bool hinweis(const Veranstaltung &v, const char *text)
{
    const auto l = startwarnungen(v, v.turniere[0], Ablaufkontext{});
    return std::any_of(l.begin(), l.end(), [&](const Startwarnung &w) {
        return w.thema == Startwarnung::Thema::Nachtrag && w.text.find(text) != std::string::npos;
    });
}

} // namespace

class TstNachtrag : public QObject {
    Q_OBJECT
private slots:
    void ablaufUndCheckinNennenDasPaar()
    {
        Veranstaltung v = ausgelost(20, 3);
        QVERIFY(fehltInErsterRunde(v, v.turniere[0]).empty());
        const int nr = meldeNach(v);
        QCOMPARE(fehltInErsterRunde(v, v.turniere[0]), (std::vector<int>{nr}));
        QVERIFY(hinweis(v, "Max Muster21"));
        QVERIFY(hinweis(v, "In die Runde aufnehmen"));
        const std::string c = checkinRundenhinweis(v, v.turniere[0], 21, "Hgr. C Latein");
        QVERIFY(c.find("Hgr. C Latein") != std::string::npos && c.find("Nr. " + std::to_string(nr)) != std::string::npos);
        QVERIFY(checkinRundenhinweis(v, v.turniere[0], 1, "").empty());
        // Sobald gewertet ist, bleibt es still; die Runde läuft dann ohne das Paar.
        v.turniere[0].runden[0].wertungen[0][0][0] = 1;
        QVERIFY(fehltInErsterRunde(v, v.turniere[0]).empty() && !hinweis(v, "Nr."));
    }

    // Auch ein gemeldetes Paar, das erst nach der Auslosung eingecheckt wird.
    void verspaeteterCheckin()
    {
        Veranstaltung v = ausgelost(20, 3);
        neuerStarter(v);
        const int nr = melde(v, v.turniere[0], 21).startnummer;
        QVERIFY(fehltInErsterRunde(v, v.turniere[0]).empty()); // noch offen
        QVERIFY(checkeEin(v, 0, 21, Anwesenheit::Anwesend, kJetzt).empty());
        QCOMPARE(fehltInErsterRunde(v, v.turniere[0]), (std::vector<int>{nr}));
    }

    // TSO F I 6.5.3.1: gleich große Gruppen, je Tanz gelost; die anderen behalten ihre.
    void anderenBehaltenIhreGruppen()
    {
        std::set<std::string> verteilungen;
        for (std::uint64_t startwert = 1; startwert <= 20; ++startwert) {
            Veranstaltung v = ausgelost(21, 3); // drei gleich große Gruppen: das Los entscheidet
            Turnier &t = v.turniere[0];
            const Rundenauslosung vorher = t.runden[0].auslosung;
            const int nr = meldeNach(v);
            QCOMPARE(trageInErsteRundeNach(v, t, {nr}, startwert, kJetzt), std::string());
            const Runde &r = t.runden[0];
            QVERIFY(auslosungPasst(t, r) && gleichGross(r.auslosung.gruppen));
            QCOMPARE(ohne(r.auslosung.gruppen, nr), vorher.gruppen);
            QCOMPARE(r.auslosung.zeitpunkt, vorher.zeitpunkt);
            QVERIFY(r.nachgerueckt.empty());
            QCOMPARE(r.wertungen[0].size(), std::size_t(22));
            QVERIFY(fehltInErsterRunde(v, t).empty() && !hinweis(v, "Nr."));
            QCOMPARE(t.ablauf.vermerke.back().art, std::string("Auslosung"));
            verteilungen.insert(gruppenDesStarters(t, r, nr));
        }
        QVERIFY(verteilungen.size() > 5);
        // Nur eine kleinste Gruppe: dorthin
        Veranstaltung v = ausgelost(20, 3);
        const int nr = meldeNach(v);
        QCOMPARE(trageInErsteRundeNach(v, v.turniere[0], {nr}, 1, kJetzt), std::string());
        for (const auto &tanz : v.turniere[0].runden[0].auslosung.gruppen)
            QVERIFY(std::count(tanz[2].begin(), tanz[2].end(), nr) == 1);
    }

    void eineEinteilungFuerAlleTaenze()
    {
        for (std::uint64_t startwert = 1; startwert <= 10; ++startwert) {
            Veranstaltung v = ausgelost(21, 3, Losart::AlleTaenzeGleich);
            const int nr = meldeNach(v);
            QCOMPARE(trageInErsteRundeNach(v, v.turniere[0], {nr}, startwert, kJetzt), std::string());
            const auto &g = v.turniere[0].runden[0].auslosung.gruppen;
            QVERIFY(std::all_of(g.begin(), g.end(), [&](const auto &tanz) { return tanz == g.front(); }));
        }
    }

    void mehrereZugleich()
    {
        Veranstaltung v = ausgelost(20, 3);
        const std::vector<int> neu{meldeNach(v), meldeNach(v), meldeNach(v)};
        QCOMPARE(fehltInErsterRunde(v, v.turniere[0]), neu);
        QCOMPARE(trageInErsteRundeNach(v, v.turniere[0], neu, 3, kJetzt), std::string());
        QVERIFY(auslosungPasst(v.turniere[0], v.turniere[0].runden[0]) && gleichGross(v.turniere[0].runden[0].auslosung.gruppen));
    }

    void nochNichtGelost()
    {
        Veranstaltung v = ausgelost(20, 0);
        const int nr = meldeNach(v);
        QVERIFY(hinweis(v, "schon angelegten"));
        QCOMPARE(trageInErsteRundeNach(v, v.turniere[0], {nr}, 1, kJetzt), std::string());
        QCOMPARE(v.turniere[0].runden[0].startnummern.size(), std::size_t(21));
        QVERIFY(!hatAuslosung(v.turniere[0].runden[0]));
    }

    // TSO F I 6.5.4.6: 24 Paare → 12, 25 Paare → 18. Eine Vorgabe von Hand bleibt.
    void kreuzvorgabeZiehtMit()
    {
        Veranstaltung v = ausgelost(24, 3);
        Runde &r = v.turniere[0].runden[0];
        const int nr = meldeNach(v);
        const int soll = kreuzvorgabeErsteRunde(25, regelnDesTurniers(v, v.turniere[0]));
        QVERIFY(soll != r.zuQualifizieren);
        Veranstaltung vonHand = v;
        vonHand.turniere[0].runden[0].zuQualifizieren = 14;
        QCOMPARE(trageInErsteRundeNach(v, v.turniere[0], {nr}, 1, kJetzt), std::string());
        QCOMPARE(v.turniere[0].runden[0].zuQualifizieren, soll);
        QCOMPARE(trageInErsteRundeNach(vonHand, vonHand.turniere[0], {nr}, 1, kJetzt), std::string());
        QCOMPARE(vonHand.turniere[0].runden[0].zuQualifizieren, 14);
    }

    // Bis sechs Paare beginnt es anders: neu anlegen, nichts ändern.
    void andereErsteRunde()
    {
        Veranstaltung v = ausgelost(6, 0);
        const int nr = meldeNach(v);
        const auto vorher = v.turniere[0].runden[0].startnummern;
        QVERIFY(!trageInErsteRundeNach(v, v.turniere[0], {nr}, 1, kJetzt).empty());
        QCOMPARE(v.turniere[0].runden[0].startnummern, vorher);
        QVERIFY(hinweis(v, "‹ Zurück"));
    }

    // TSO F I 6.5.1.5: Mit dem ersten Tanz ist der Start erfolgt.
    void laufendeRunde()
    {
        Veranstaltung v = ausgelost(20, 3);
        Turnier &t = v.turniere[0];
        t.datum = "2026-12-29";
        Zeitplanposition p;
        p.id = 1;
        p.turnierId = t.id;
        p.runde = "vorrunde";
        v.zeitplan.tage = {{t.datum, 1, "10:00", {p}}};
        const int nr = meldeNach(v);
        QVERIFY(nachtragHindernis(v, t, {nr}).empty());
        QVERIFY(meldeRundenstart(v, t.id, 0, -1, kJetzt));
        QVERIFY(!nachtragHindernis(v, t, {nr}).empty());
        QVERIFY(hinweis(v, "Start zurücknehmen"));
    }

    // WDSF: feste Gruppen nach Startnummer. Hinten anfügen geht, dazwischen nicht.
    void festeGruppen()
    {
        Veranstaltung v = ausgelost(20, 3, Losart::FesteGruppen, "WDSF Open");
        Turnier &t = v.turniere[0];
        const int nr = meldeNach(v);
        Veranstaltung w = v;
        QCOMPARE(trageInErsteRundeNach(v, t, {nr}, 1, kJetzt), std::string());
        QCOMPARE(t.runden[0].auslosung.gruppen, tz::festeGruppen(t.runden[0].startnummern, 4, 3));
        Turnier &u = w.turniere[0];
        for (Meldung &m : u.meldungen)
            if (m.startnummer == nr)
                m.startnummer = -1;
        for (Meldung &m : u.meldungen) // alle anderen rücken hoch, der Nachtrag bekommt die kleinste Nummer
            m.startnummer = m.startnummer < 0 ? 1 : m.startnummer + 100;
        for (int &n : u.runden[0].startnummern)
            n += 100;
        for (auto &tanz : u.runden[0].auslosung.gruppen)
            for (auto &g : tanz)
                for (int &n : g)
                    n += 100;
        QVERIFY(!nachtragHindernis(w, u, {1}).empty());
    }

    // Vor der Runde Zurückgezogene bleiben draußen.
    void zurueckgezogeneBleibenDraussen()
    {
        Veranstaltung v = ausgelost(20, 3);
        Turnier &t = v.turniere[0];
        const int weg = t.runden[0].startnummern[4];
        zieheVorRundeZurueck(t, 0, weg, true, 0);
        const Auslosung vorher = t.runden[0].auslosung.gruppen;
        const int nr = meldeNach(v);
        QCOMPARE(trageInErsteRundeNach(v, t, {nr}, 1, kJetzt), std::string());
        QCOMPARE(ohne(t.runden[0].auslosung.gruppen, nr), vorher);
        QVERIFY(auslosungPasst(t, t.runden[0]));
    }
};

QTEST_APPLESS_MAIN(TstNachtrag)
#include "tst_nachtrag.moc"

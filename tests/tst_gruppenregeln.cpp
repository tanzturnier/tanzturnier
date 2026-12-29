// Formation (Teil G) und JMC (Teil I) nach TSO 2027: Regeln neben dem Rundenablauf,
// die in der Regeldatei je Wettbewerbsart stehen. Werte aus der TSO von Hand.
// Personen und Vereine ERFUNDEN.
#include "daten/speicher.h"
#include "kern/ablauf.h"
#include "kern/aufstellung.h"
#include "kern/auswertung.h"
#include "kern/eingabemaske.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/kombiniert.h"
#include "kern/personalplan.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stichrunde.h"
#include "testregelwerk.h"

#include <QtTest>

using namespace tz;

namespace {

const Regelwerk &regeln() { return tso("2027"); }

Veranstaltung veranstaltung(const std::string &art, const std::string &form, const std::string &gruppe, const std::string &klasse, int starter, int wr)
{
    Veranstaltung v;
    v.titel = "Erfundener Tag";
    v.datumVon = v.datumBis = "2027-03-06";
    v.regelwerk.tso = "2027";
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = art;
    t.turnierform = form;
    t.turnierart = art.find("Formation") == 0 && art != "FormationJMC" ? "Latein" : art == "Solo-Formation" ? "Latein" : "JMC";
    t.startgruppe = gruppe;
    t.startklasse = klasse;
    t.datum = "2027-03-06";
    t.taenze = {"Vortrag"};
    for (int i = 1; i <= wr; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        w.name = "Kim Probe" + std::to_string(i);
        w.verein.name = "WR-Verein " + std::to_string(i);
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
    }
    for (int i = 1; i <= starter; ++i) {
        Starter s;
        s.id = i;
        s.art = StarterArt::Team;
        s.teamname = "Team " + std::to_string(i);
        s.verein.name = "Verein " + std::to_string(i);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    v.turniere = {t};
    return v;
}

QString hinweise(const Veranstaltung &v)
{
    QStringList l;
    Ablaufkontext k;
    k.wettbewerbsart = regeln().wettbewerbsart(v.turniere[0].wettbewerbsart);
    for (const Starthinweis &h : starthinweise(v, v.turniere[0], k))
        l << QString::fromStdString(h.text);
    return l.join(u'\n');
}

QString gericht(const Veranstaltung &v)
{
    QStringList l;
    for (const Pruefhinweis &h : pruefeWertungsgericht(wertungsgerichtslage(v, v.turniere[0], 1)))
        l << (h.schwere == Pruefhinweis::Schwere::Fehler ? "F: " : "W: ") + QString::fromStdString(h.text);
    return l.join(u'\n');
}

QString planung(const Veranstaltung &v, int id)
{
    QStringList l;
    for (const auto &g : Personalplan(v).pruefe(v.turniere[0], Planrolle::Wertungsrichter, id).befunde)
        l << QString::fromStdString(g.text);
    return l.join(u'\n');
}

void kreuze(Runde &r, const std::vector<int> &summen)
{
    for (std::size_t s = 0; s < summen.size(); ++s)
        for (std::size_t w = 0; w < r.wertungen[0][s].size(); ++w)
            r.wertungen[0][s][w] = static_cast<int>(w) < summen[s] ? 1 : 0;
}

void plaetze(Runde &r)
{
    for (std::size_t s = 0; s < r.startnummern.size(); ++s)
        for (int &w : r.wertungen[0][s])
            w = static_cast<int>(s) + 1;
}

const Schnittoption *option(const Schnittanalyse &a, int paare)
{
    for (const Schnittoption &o : a.optionen)
        if (o.paare == paare)
            return &o;
    return nullptr;
}

Platzbereich platz(const Turnier &t, int nr)
{
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, regeln()).zeilen)
        if (z.startnummer == nr)
            return z.platz;
    return {};
}

} // namespace

class TstGruppenregeln : public QObject
{
    Q_OBJECT

private slots:
    // D 8.1.9: acht Wertungsrichter in der 1. Bundesliga und bei Aufstiegsturnieren dorthin.
    void passendeTurnierform()
    {
        for (const char *art : {"Formation", "Solo-Formation"}) {
            QVERIFY(hinweise(veranstaltung(art, "LT", "Hauptgruppe", "1. Bundesliga", 6, 6)).contains(QStringLiteral("8 statt 6")));
            QVERIFY(!hinweise(veranstaltung(art, "LT1", "Hauptgruppe", "1. Bundesliga", 6, 8)).contains(QStringLiteral("statt")));
            QVERIFY(!hinweise(veranstaltung(art, "LT", "Hauptgruppe", "2. Bundesliga Nord", 6, 6)).contains(QStringLiteral("statt")));
            QVERIFY(hinweise(veranstaltung(art, "AT", "Hauptgruppe", "2. Bundesliga Nord", 6, 6)).contains(QStringLiteral("8 statt 6")));
            QVERIFY(!hinweise(veranstaltung(art, "AT", "Hauptgruppe", "Regionalliga", 6, 6)).contains(QStringLiteral("statt")));
        }
    }

    // G I 11.13.2, G II 61.13.2: Bundesligen und DM ohne Wertungsrichter der teilnehmenden Vereine; I 31.1: Trainer.
    void wertungsrichterDerVereine()
    {
        const auto mit = [](const char *art, const char *form, const char *klasse) {
            Veranstaltung v = veranstaltung(art, form, "Hauptgruppe", klasse, 6, 7);
            v.wertungsrichter[2].verein.name = "Verein 4";
            return v;
        };
        for (const auto &[art, form, klasse] : {std::tuple{"Formation", "LT1", "1. Bundesliga"}, {"Formation", "LT", "2. Bundesliga West"},
                                                {"Formation", "DM", ""}, {"Solo-Formation", "LT", "2. Bundesliga"}}) {
            const Veranstaltung v = mit(art, form, klasse);
            QVERIFY2(gericht(v).contains(QStringLiteral("F: Wertungsrichter C hat die Lizenz für Verein 4")), qPrintable(gericht(v)));
            QCOMPARE(Personalplan(v).pruefe(v.turniere[0], Planrolle::Wertungsrichter, 3).stufe(), Eignungsstufe::Nein);
        }
        for (const auto &[art, form, klasse] : {std::tuple{"Formation", "LT", "Regionalliga"}, {"FormationJMC", "LT", "1. Bundesliga"}})
            QVERIFY(!gericht(mit(art, form, klasse)).contains(QStringLiteral("hat die Lizenz für")));
        Veranstaltung v = mit("FormationJMC", "LT", "Regionalliga");
        v.starter[1].trainer = "Alex Muster und Kim Probe1";
        QVERIFY2(gericht(v).contains(QStringLiteral("W: Wertungsrichter A ist in den Stammdaten Trainer von")), qPrintable(gericht(v)));
        QVERIFY(gericht(v).contains(QStringLiteral("I 31.1")));
        QVERIFY(planung(v, 1).contains(QStringLiteral("Trainer")));
        QVERIFY(!planung(v, 2).contains(QStringLiteral("Trainer")));
        v.starter[1].trainer = "Kim Probe11"; // anderer Name
        QVERIFY(!gericht(v).contains(QStringLiteral("Trainer")));
        v.starter[1].trainer = "Alex Muster und Kim Probe1";
        v.turniere[0].meldungen[1].status = Meldestatus::Abgemeldet;
        QVERIFY(!gericht(v).contains(QStringLiteral("Trainer")));
    }

    // G I 17.4: 6 und 4 sind der Regelfall der DM, andere Zahlen entscheidet die Turnierleitung.
    void meisterschaftAndereZahl()
    {
        for (const char *art : {"Formation", "Solo-Formation"}) {
            Turnier t = veranstaltung(art, "DM", "Hauptgruppe", "", 8, 10).turniere[0];
            std::string f;
            QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
            kreuze(t.runden[0], {10, 10, 10, 10, 8, 7, 3, 2});
            Schnittanalyse a = schnittanalyse(t, 0, regeln());
            QCOMPARE(option(a, 6)->zulaessigkeit, Zulaessigkeit::Pflicht);
            QCOMPARE(option(a, 5)->zulaessigkeit, Zulaessigkeit::Turnierleitung);
            QCOMPARE(option(a, 4)->zulaessigkeit, Zulaessigkeit::Turnierleitung); // die Hälfte von acht
            QCOMPARE(option(a, 7)->zulaessigkeit, Zulaessigkeit::Unzulaessig);
            QVERIFY2(legeNaechsteRundeAn(t, 0, 6, zielFuerSchnitt(t, 0, 6, regeln()), regeln(), &f), f.c_str());
            kreuze(t.runden[1], {10, 9, 8, 7, 4, 2});
            a = schnittanalyse(t, 1, regeln());
            QCOMPARE(option(a, 4)->zulaessigkeit, Zulaessigkeit::Pflicht);
            QCOMPARE(option(a, 3)->zulaessigkeit, Zulaessigkeit::Turnierleitung);
            QCOMPARE(option(a, 5)->zulaessigkeit, Zulaessigkeit::Turnierleitung);
            QCOMPARE(option(a, 2)->zulaessigkeit, Zulaessigkeit::Unzulaessig);
        }
    }

    // G I 2.1: höchstens 50 % gleichgeschlechtliche Paare. Beweisbar ist nur die halbe Differenz.
    void gleichgeschlechtlichePaare()
    {
        const auto pruefe = [](const char *art, const char *klasse, int damen, int herren) {
            Veranstaltung v = veranstaltung(art, "LT", "Hauptgruppe", klasse, 1, 6);
            Starter &s = v.starter[0];
            std::vector<std::string> aktive;
            for (int i = 0; i < damen + herren; ++i) {
                Aktiver a;
                a.person = {"Kim", "Probe" + std::to_string(i), "", ""};
                a.nationalitaet = "GER";
                a.geschlecht = i < damen ? "w" : "m";
                s.aufstellung.push_back(a);
                aktive.push_back(aktivenschluessel(a));
            }
            QStringList l;
            for (const std::string &x : pruefeAufstellung(v.turniere[0], regeln(), s, aktive))
                l << QString::fromStdString(x);
            return l.join(u'\n').contains(QStringLiteral("gleichgeschlechtlich"));
        };
        QVERIFY(!pruefe("Formation", "Regionalliga", 12, 4)); // 4 von 8
        QVERIFY(pruefe("Formation", "Regionalliga", 14, 2));  // 6 von 8
        QVERIFY(pruefe("Formation", "2. Bundesliga Süd", 2, 14));
        QVERIFY(!pruefe("Formation", "1. Bundesliga", 14, 2)); // dort nennt G I 2.1 keine Grenze
        QVERIFY(!pruefe("FormationJMC", "Regionalliga", 14, 2));
    }

    // G I 20.1: Platzziffern gibt es im Ligaturnier, nicht bei DM, Aufstieg und Einladung.
    void platzziffernNurInDerLiga()
    {
        for (const char *art : {"Formation", "Solo-Formation"})
            for (const auto &[form, erwartet] : {std::pair{"LT", true}, {"LT1", true}, {"EL", false}, {"AT", false}, {"DM", false}}) {
                Turnier t = veranstaltung(art, form, "Hauptgruppe", "Regionalliga", 4, 6).turniere[0];
                std::string f;
                QVERIFY2(legeErsteRundeAn(t, false, regeln(), &f) || legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
                if (t.runden[0].art != Rundenart::Endrunde) {
                    kreuze(t.runden[0], {6, 6, 6, 6});
                    QVERIFY2(legeNaechsteRundeAn(t, 0, 4, zielFuerSchnitt(t, 0, 4, regeln()), regeln(), &f), f.c_str());
                }
                plaetze(t.runden.back());
                QVERIFY2(!platzziffern(t, regeln()).empty() == erwartet, form);
            }
    }

    // I 21.3, 24.5, 25.5: Zwei Startplätze nach erreichten Runden; Gleiche tanzen, das Ergebnis der DM bleibt.
    void relegation()
    {
        std::string f;
        Veranstaltung v = veranstaltung("FormationJMC", "DM", "Hauptgruppe", "", 12, 5);
        Turnier &t = v.turniere[0];
        QVERIFY(relegationsregel(t, regeln()));
        QVERIFY(!meisterschaftsplaetzeMoeglich(t, regeln()));
        QVERIFY(hinweise(v).contains(QStringLiteral("Relegation")));
        t.startgruppe = "Jugend";
        QVERIFY(!relegationsregel(t, regeln()));
        t.startgruppe = "Hauptgruppe";
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        kreuze(t.runden[0], {5, 5, 5, 5, 5, 5, 2, 2, 2, 1, 1, 0});
        QVERIFY2(legeNaechsteRundeAn(t, 0, 6, zielFuerSchnitt(t, 0, 6, regeln()), regeln(), &f), f.c_str());
        QVERIFY(!stichrundeZurMeisterschaft(t, regeln()).moeglich); // niemand angegeben
        t.relegation = {3, 5, 7, 9};
        QVERIFY(!hinweise(v).contains(QStringLiteral("Relegation")));
        QVERIFY(!stichrundeZurMeisterschaft(t, regeln()).moeglich); // Endrunde fehlt
        plaetze(t.runden[1]);
        QVERIFY(!stichrundeZurMeisterschaft(t, regeln()).moeglich); // 3 und 5 in der Endrunde: eindeutig
        QVERIFY2(relegationsstand(t, regeln()).find("3, 5") != std::string::npos, relegationsstand(t, regeln()).c_str());
        t.relegation = {3, 7, 9, 12}; // drei schieden in der Vorrunde aus
        const Stichrundenanlass a = stichrundeZurMeisterschaft(t, regeln());
        QVERIFY2(a.moeglich, a.grund.c_str());
        QCOMPARE(a.zweck, Stichrundenzweck::Relegation);
        QCOMPARE(a.startnummern, (std::vector<int>{7, 9, 12}));
        QCOMPARE(a.freiePlaetze, 1);
        QVERIFY(relegationsstand(t, regeln()).empty());
        const Platzbereich vorher = platz(t, 12);
        QVERIFY2(legeStichrundeAn(t, a, "2027-03-06T21:00:00", "TL", regeln(), &f), f.c_str());
        QVERIFY(t.ablauf.vermerke.back().text.find("TSO I 21.3") != std::string::npos);
        t.stichrunden[0].wertungen = {{{3, 3, 3, 3, 3}, {2, 2, 2, 2, 2}, {1, 1, 1, 1, 1}}};
        QCOMPARE(werteStichrundeImTurnier(t, t.stichrunden[0], regeln()).ergebnis.berechtigt, (std::vector<int>{12}));
        QVERIFY(relegationsstand(t, regeln()).find("3, 12") != std::string::npos);
        QCOMPARE(platz(t, 12), vorher);
        QVERIFY(!stichrundeUeberholt(t, t.stichrunden[0]));
        // Speichern und Laden
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        QCOMPARE(w.turniere[0].relegation, t.relegation);
        QCOMPARE(w.turniere[0].stichrunden[0].zweck, Stichrundenzweck::Relegation);
        t.relegation = {3, 5, 7}; // nachträglich geändert: passt nicht mehr
        QVERIFY(stichrundeUeberholt(t, t.stichrunden[0]));
        t.relegation.clear();
        t.stichrunden.clear();
        QVERIFY(!turnierNachJson(t).contains(QStringLiteral("relegation")));
    }

    // Innerhalb der Endrunde zählt der Platz, auch wenn beide dieselbe Runde erreicht haben.
    void relegationInDerEndrunde()
    {
        std::string f;
        Turnier t = veranstaltung("FormationJMC", "DM", "Hauptgruppe", "", 12, 5).turniere[0];
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        kreuze(t.runden[0], {5, 5, 5, 5, 5, 5, 2, 2, 2, 1, 1, 0});
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, zielFuerSchnitt(t, 0, 6, regeln()), regeln(), &f));
        plaetze(t.runden[1]);
        t.relegation = {6, 4, 5, 8};
        QVERIFY(!stichrundeZurMeisterschaft(t, regeln()).moeglich);
        QVERIFY(relegationsstand(t, regeln()).find("4, 5") != std::string::npos);
    }

    // I 22.4: Abgebrochene tanzen nicht mit, stehen aber vor allen, die früher ausschieden.
    void relegationMitAbbruch()
    {
        std::string f;
        Turnier t = veranstaltung("FormationJMC", "DM", "Hauptgruppe", "", 12, 5).turniere[0];
        QVERIFY(legeErsteRundeAn(t, true, regeln(), &f));
        kreuze(t.runden[0], {5, 5, 5, 5, 5, 5, 2, 2, 2, 1, 1, 0});
        t.runden[0].ausfaelle.push_back({7, 0, Ausfallart::Aufgabe, true, "", {}});
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, zielFuerSchnitt(t, 0, 6, regeln()), regeln(), &f));
        plaetze(t.runden[1]);
        t.relegation = {3, 7, 9};
        QVERIFY(!stichrundeZurMeisterschaft(t, regeln()).moeglich);
        QVERIFY(relegationsstand(t, regeln()).find("3, 9 ") != std::string::npos);
        t.relegation = {7, 9};
        QVERIFY(relegationsstand(t, regeln()).find("gleich") == std::string::npos);
        t.runden[0].ausfaelle.push_back({8, 0, Ausfallart::Aufgabe, true, "", {}});
        t.relegation = {3, 7, 8};
        const std::string stand = relegationsstand(t, regeln());
        QVERIFY2(stand.find("Nr. 3 (") != std::string::npos && stand.find("weiter mehrere gleich") != std::string::npos, stand.c_str());
    }

    // I 19.2, G I 17.2: offene Endrunde auch bei der DM; F I 6.7.5 gilt nur für Paare.
    void offeneWertung()
    {
        for (const char *art : {"Formation", "FormationJMC", "SmallGroup"})
            QVERIFY2(offeneWertungErlaubt(veranstaltung(art, "DM", "Hauptgruppe", "", 6, 7).turniere[0], regeln()), art);
        QVERIFY(!offeneWertungErlaubt(veranstaltung("Einzel", "DM", "Hauptgruppe", "S", 6, 7).turniere[0], regeln()));
    }

    // I 12.2 und I 57: was zusammen getanzt werden darf.
    void kombination()
    {
        const auto urteil = [](const char *art, const char *g1, const char *k1, const char *g2, const char *k2, const char *art2 = nullptr) {
            Veranstaltung v = veranstaltung(art, art == std::string("FormationJMC") ? "LT" : "OT", g1, k1, 3, 5);
            Turnier b = v.turniere[0];
            b.id = 2;
            b.startgruppe = g2;
            b.startklasse = k2;
            if (art2)
                b.wettbewerbsart = art2;
            v.turniere.push_back(b);
            const Kombinationspruefung p = pruefeKombination(v, v.turniere[0], v.turniere[1]);
            return std::pair{p.urteil, QString::fromStdString(p.zeile)};
        };
        const auto ja = Kombinationsurteil::Zulaessig, nein = Kombinationsurteil::Unzulaessig;
        auto x = urteil("FormationJMC", "Kinder", "Landesliga", "Jugend", "Landesliga");
        QCOMPARE(x.first, ja);
        QVERIFY2(x.second.contains(QStringLiteral("I 12.3")), qPrintable(x.second));
        QCOMPARE(urteil("FormationJMC", "Hauptgruppe", "Verbandsliga", "Jugend", "Verbandsliga").first, ja);
        x = urteil("FormationJMC", "Kinder", "Landesliga", "Hauptgruppe", "Landesliga");
        QCOMPARE(x.first, nein);
        QVERIFY2(x.second.contains(QStringLiteral("Kinder/Jugend, Jugend/Hauptgruppe")) && x.second.contains(QStringLiteral("I 12.2")), qPrintable(x.second));
        QCOMPARE(urteil("FormationJMC", "Hauptgruppe", "Oberliga", "Jugend", "Oberliga").first, nein);
        QCOMPARE(urteil("FormationJMC", "Hauptgruppe", "Landesliga", "Hauptgruppe", "Verbandsliga").first, nein);
        QCOMPARE(urteil("Solo", "Junioren I", "A", "Junioren II", "A").first, ja);
        QCOMPARE(urteil("Duo", "Hauptgruppe", "A", "Hauptgruppe", "B").first, ja);
        QCOMPARE(urteil("Duo", "Hauptgruppe", "A", "Junioren II", "B").first, nein);
        x = urteil("SoloMaennlich", "Hauptgruppe", "A", "Hauptgruppe", "A", "SoloWeiblich");
        QCOMPARE(x.first, ja);
        QVERIFY(x.second.contains(QStringLiteral("I 52.5")));
        QCOMPARE(urteil("SmallGroup", "Hauptgruppe", "", "Jugend", "").first, Kombinationsurteil::NichtPruefbar);
    }

    // I 5: Startgruppen, Ligen und Höchstzahlen; I 54.5.4: mindestens drei.
    void starterzahlen()
    {
        const Wettbewerbsart *w = regeln().wettbewerbsart("FormationJMC");
        for (const char *gruppe : {"Kinder", "Jugend", "Hauptgruppe II"}) {
            QVERIFY(w->klasseZulaessig(gruppe, "Landesliga") && w->klasseZulaessig(gruppe, "Verbandsliga"));
            QVERIFY(!w->klasseZulaessig(gruppe, "Oberliga"));
        }
        for (const std::string &k : w->startklassen)
            QVERIFY(w->klasseZulaessig("Hauptgruppe", k));
        const auto h = [](const char *art, const char *form, const char *gruppe, const char *klasse, int n) {
            return hinweise(veranstaltung(art, form, gruppe, klasse, n, 5));
        };
        QVERIFY(!h("FormationJMC", "LT", "Kinder", "Landesliga", 15).contains(QStringLiteral("höchstens")));
        QVERIFY(h("FormationJMC", "LT", "Kinder", "Landesliga", 16).contains(QStringLiteral("höchstens 15")));
        QVERIFY(h("FormationJMC", "LT", "Hauptgruppe", "Regionalliga", 13).contains(QStringLiteral("höchstens 12")));
        QVERIFY(h("FormationJMC", "LT", "Hauptgruppe", "1. Bundesliga", 11).contains(QStringLiteral("höchstens 10")));
        QVERIFY(h("Solo", "OT", "Junioren I", "B", 2).contains(QStringLiteral("mindestens 3")));
        QVERIFY(!h("Solo", "OT", "Junioren I", "B", 3).contains(QStringLiteral("mindestens 3")));
        QVERIFY(!h("Solo", "DM", "Junioren I", "A", 2).contains(QStringLiteral("mindestens 3")));
        Veranstaltung v = veranstaltung("Solo", "OT", "Junioren I", "B", 5, 5);
        Turnier b = v.turniere[0];
        b.id = 2;
        b.startgruppe = "Junioren II";
        b.meldungen.clear();
        v.turniere[0].kombination.mitTurnierIds = {2};
        for (Meldung &m : v.turniere[0].meldungen)
            m.ursprungTurnierId = m.startnummer <= 3 ? 1 : 2;
        v.turniere.push_back(b);
        QVERIFY(hinweise(v).contains(QStringLiteral("Junioren II B: 2 am Start")));
        QVERIFY(!hinweise(v).contains(QStringLiteral("Junioren I B: ")));
    }

    // I 54.2.1, 54.3.1: DM und Qualifikationsturniere nur in der Startklasse A.
    void startklassenDerMeisterschaft()
    {
        for (const char *art : {"Solo", "SoloMaennlich", "SoloWeiblich", "Duo"}) {
            const Wettbewerbsart *w = regeln().wettbewerbsart(art);
            QVERIFY(w->turnierform("DM") && w->turnierform("QT"));
            QVERIFY(w->turnierform("DM")->klassen.size() == 1 && w->turnierform("QT")->klassen.size() == 1);
        }
        QVERIFY(hinweise(veranstaltung("Duo", "DM", "Hauptgruppe", "B", 6, 7)).contains(QStringLiteral("für die Turnierform DM")));
        QVERIFY(!hinweise(veranstaltung("Duo", "DM", "Hauptgruppe", "A", 6, 7)).contains(QStringLiteral("für die Turnierform DM")));
    }

    // D 8.1.3.1: Qualifikationsturnier der Formationen JMC mit sieben, mindestens fünf Wertungsrichtern.
    void qualifikationsturnier()
    {
        const Turnierform *f = regeln().wettbewerbsart("FormationJMC")->turnierform("QT");
        QVERIFY(f);
        QCOMPARE(f->wertungsrichterSoll, 7);
        QCOMPARE(f->wertungsrichterMin, 5);
        Turnier t = veranstaltung("FormationJMC", "QT", "Hauptgruppe", "Regionalliga", 9, 7).turniere[0];
        std::string x;
        QVERIFY2(legeErsteRundeAn(t, true, regeln(), &x), x.c_str());
        QVERIFY(qualifikationsregel(t, regeln()));
    }

    // Hinweistexte nennen die Fundstelle der eigenen Wettbewerbsart.
    void fundstellenDerArt()
    {
        const auto text = [](const char *art) {
            return mitStarterbezeichnung("Kreuze (TSO F I 6.7.3)", starterbezeichnung(veranstaltung(art, "DM", "Hauptgruppe", "", 6, 7).turniere[0], regeln()), false);
        };
        QCOMPARE(text("FormationJMC"), std::string("Kreuze (TSO I 19.3)"));
        QCOMPARE(text("Duo"), std::string("Kreuze (TSO I 61.1)"));
        QCOMPARE(text("Formation"), std::string("Kreuze (TSO G I 17.3)"));
        QCOMPARE(text("Solo-Formation"), std::string("Kreuze (TSO G II 67.3)"));
    }
};

QTEST_GUILESS_MAIN(TstGruppenregeln)
#include "tst_gruppenregeln.moc"

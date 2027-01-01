// Veranstaltung prüfen (src/kern/veranstaltungspruefung.*, docs/veranstaltung-pruefen.md):
// je Befund ein Fall, dazu die Gegenprobe ohne Befund. Turniere und Personen ERFUNDEN.
#include "testregelwerk.h"
#include "kern/kombiniert.h"
#include "kern/stammdaten.h"
#include "kern/veranstaltungspruefung.h"
#include "kern/zeitplan.h"

#include <QtTest>

#include <algorithm>

using namespace tz;

namespace {

const std::string kTag = "2027-03-13";
constexpr auto F = Befundschwere::Fehler;
constexpr auto H = Befundschwere::Hinweis;

void melde(Veranstaltung &v, Turnier &t, StarterArt art, int nummer)
{
    Starter s;
    s.id = static_cast<int>(v.starter.size()) + 1;
    s.art = art;
    const std::string n = std::to_string(s.id);
    if (art == StarterArt::Team) {
        s.teamname = "Team " + n;
    } else {
        s.partner = {"Anton", "Probe " + n, "", ""};
        if (art == StarterArt::Paar)
            s.partnerin = {"Berta", "Muster " + n, "", ""};
    }
    s.verein.name = "TC Beispiel";
    v.starter.push_back(s);
    Meldung m;
    m.starterId = s.id;
    m.startnummer = nummer;
    t.meldungen.push_back(m);
}

Turnier turnier(Veranstaltung &v, int id, const std::string &art = "Einzel", StarterArt starter = StarterArt::Paar)
{
    Turnier t;
    t.id = id;
    t.titel = "Turnier " + std::to_string(id);
    t.wettbewerbsart = art;
    t.turnierform = "OT";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "A";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
    t.datum = kTag;
    t.uhrzeit = id == 1 ? "10:00" : "15:00";
    t.flaecheId = 1;
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    t.rollen.turnierleiterId = 1;
    t.rollen.beisitzerIds = {2};
    for (int n = 1; n <= 7; ++n)
        melde(v, t, starter, (id - 1) * 20 + n);
    return t;
}

// Zwei Paarturniere, an denen nichts auszusetzen ist.
Veranstaltung sauber()
{
    Veranstaltung v;
    v.datumVon = kTag;
    v.datumBis = "2027-03-14";
    v.regelwerk.tso = "2027";
    v.flaechen.push_back({1, "A", "Parkett", 20, 14, "", 0});
    v.flaechen.push_back({2, "B", "Parkett", 20, 14, "", 0});
    for (int i = 0; i < 10; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = std::string(1, static_cast<char>('A' + i));
        w.name = "Richter " + std::to_string(i + 1);
        w.verein = {"TSC Probe " + std::to_string(i + 1), "LTV " + std::to_string(i + 1), "GER"};
        w.verbandsId = "DE" + std::to_string(100200300 + i);
        w.esvLizenzen = {{"WR-S-Std", "WR-S-Lat"}, "2027-03-01", 2027, false};
        v.wertungsrichter.push_back(w);
    }
    for (int i = 0; i < 3; ++i) {
        Funktionaer f;
        f.id = i + 1;
        f.name = "Leitung " + std::to_string(i + 1);
        f.verbandsId = "DE" + std::to_string(300200100 + i);
        f.esvLizenzen = {{"TL", "TL-JMC"}, "2027-03-01", 2027, false};
        v.funktionaere.push_back(f);
    }
    for (int id : {1, 2}) {
        Turnier t = turnier(v, id);
        v.turniere.push_back(t);
    }
    return v;
}

QString alle(const Veranstaltungspruefung &e)
{
    QStringList l;
    for (const Veranstaltungsbefund &b : e.befunde)
        l << QStringLiteral("%1 %2 [%3] %4").arg(b.schwere == F ? "F" : "H").arg(b.turnierId).arg(QString::fromStdString(b.wer), QString::fromStdString(b.text));
    return l.join(QLatin1Char('\n'));
}

int zahl(const Veranstaltungspruefung &e, const std::string &teil)
{
    return static_cast<int>(std::count_if(e.befunde.begin(), e.befunde.end(), [&](const auto &b) { return b.text.find(teil) != std::string::npos; }));
}

const Veranstaltungsbefund *befund(const Veranstaltungspruefung &e, const std::string &teil)
{
    const auto i = std::find_if(e.befunde.begin(), e.befunde.end(), [&](const auto &b) { return b.text.find(teil) != std::string::npos; });
    return i == e.befunde.end() ? nullptr : &*i;
}

} // namespace

// Genau dieser eine Befund, mit Schwere, Turnier und Stelle.
#define NUR(v, teil, schwere_, turnier_, stelle_)                                                                                                             \
    do {                                                                                                                                                      \
        const Veranstaltungspruefung e_ = pruefeVeranstaltung(v);                                                                                             \
        QVERIFY2(e_.befunde.size() == 1 && befund(e_, teil), qPrintable(alle(e_)));                                                                           \
        QVERIFY(e_.befunde[0].schwere == (schwere_));                                                                                                         \
        QCOMPARE(e_.befunde[0].turnierId, turnier_);                                                                                                          \
        QVERIFY(e_.befunde[0].stelle == (stelle_));                                                                                                           \
    } while (false)

class TstVeranstaltungspruefung : public QObject {
    Q_OBJECT
private slots:
    void ohneBefund()
    {
        const Veranstaltung v = sauber();
        const Veranstaltungspruefung e = pruefeVeranstaltung(v);
        QVERIFY2(e.befunde.empty(), qPrintable(alle(e)));
        QCOMPARE(e.turniere, 2);
        QCOMPARE(static_cast<int>(e.umfang.size()), kPruefbereiche);
        QCOMPARE(e.bereich(Pruefbereich::Termin).geprueft, 2);
        QCOMPARE(e.bereich(Pruefbereich::Starter).geprueft, 14);
        QCOMPARE(e.bereich(Pruefbereich::Einsaetze).geprueft, 14); // 5 Wertungsrichter, 2 Leitende, je Turnier
        QCOMPARE(e.bereich(Pruefbereich::Zeitplan).geprueft, 0);
        QVERIFY(!e.bereich(Pruefbereich::Zeitplan).nichtGeprueft.empty());
        QVERIFY(!e.bereich(Pruefbereich::Startgeld).nichtGeprueft.empty());
        QVERIFY(!e.bereich(Pruefbereich::Zulassung).nichtGeprueft.empty()); // keine Startbuchdaten
        QVERIFY(pruefeVeranstaltung(Veranstaltung{}).befunde.empty());
    }

    void artDerStarter()
    {
        // Alle passen nicht: das Turnier ist falsch angelegt.
        Veranstaltung v = sauber();
        v.turniere[1].meldungen.clear();
        for (int n = 21; n <= 27; ++n)
            melde(v, v.turniere[1], StarterArt::Einzel, n);
        NUR(v, "Paarturnier, aber alle Meldungen sind als Solo", F, 2, Pruefstelle::Turnierdaten);
        // Eine einzelne falsche Meldung.
        v = sauber();
        melde(v, v.turniere[0], StarterArt::Einzel, 15);
        NUR(v, "Paarturnier, aber als Solo eingetragen: Nr. 15.", F, 1, Pruefstelle::Startliste);
        // Umgekehrt: Paare im Solo.
        v = sauber();
        v.turniere[1].wettbewerbsart = "SoloStdLat";
        const auto e = pruefeVeranstaltung(v);
        QVERIFY2(befund(e, "Soloturnier, aber alle Meldungen sind als Paar"), qPrintable(alle(e)));
        // Ein richtiges Solo.
        v = sauber();
        v.turniere[1] = turnier(v, 2, "SoloStdLat", StarterArt::Einzel);
        QVERIFY2(!befund(pruefeVeranstaltung(v), "eingetragen"), qPrintable(alle(pruefeVeranstaltung(v))));
    }

    void doppelte()
    {
        Veranstaltung v = sauber();
        v.turniere[0].meldungen[1].startnummer = 1;
        NUR(v, "Startnummer 1 ist 2-mal vergeben.", F, 1, Pruefstelle::Startliste);
        v = sauber();
        v.turniere[0].meldungen[1].startnummer = 0;
        NUR(v, "fehlt die Startnummer", F, 1, Pruefstelle::Startliste);
        // Gleiche Namen ohne Nummer des Verbands: wahrscheinlich, nicht sicher.
        v = sauber();
        v.starter[1].partner = v.starter[0].partner;
        v.starter[1].partnerin = v.starter[0].partnerin;
        NUR(v, "ist doppelt gemeldet: Nr. 1, 2.", H, 1, Pruefstelle::Startliste);
        for (int i : {0, 1}) {
            v.starter[static_cast<size_t>(i)].partner.dtvId = "DE1";
            v.starter[static_cast<size_t>(i)].partnerin.dtvId = "DE2";
        }
        NUR(v, "ist doppelt gemeldet: Nr. 1, 2.", F, 1, Pruefstelle::Startliste);
        // Verschiedene Nummern: zwei Paare mit gleichem Namen.
        v.starter[1].partner.dtvId = "DE3";
        v.starter[1].partnerin.dtvId = "DE4";
        QVERIFY(pruefeVeranstaltung(v).befunde.empty());
        // Eine Person mit zwei Partnern; nur der Name und ein anderer Verein genügt nicht.
        v = sauber();
        v.starter[1].partner = v.starter[0].partner;
        NUR(v, "ist in zwei Meldungen eingetragen: Nr. 1, 2.", H, 1, Pruefstelle::Startliste);
        v.starter[1].verein.name = "TSC Anderswo";
        QVERIFY(pruefeVeranstaltung(v).befunde.empty());
        // Abgemeldete zählen nicht.
        v = sauber();
        v.turniere[0].meldungen[1].startnummer = 1;
        v.turniere[0].meldungen[1].status = Meldestatus::Abgemeldet;
        QVERIFY2(pruefeVeranstaltung(v).befunde.empty(), qPrintable(alle(pruefeVeranstaltung(v))));
        // Dasselbe Paar zweimal in der Starterliste, in verschiedenen Turnieren.
        v = sauber();
        v.starter[7].partner = v.starter[0].partner;
        v.starter[7].partnerin = v.starter[0].partnerin;
        NUR(v, "steht zweimal in der Starterliste", H, 0, Pruefstelle::Starter);
        QCOMPARE(pruefeVeranstaltung(v).befunde[0].id, 8);
    }

    void termine()
    {
        Veranstaltung v = sauber();
        v.turniere[0].datum = "2027-03-20";
        NUR(v, "Datum 20.03.2027 liegt außerhalb der Veranstaltung (13.03.2027 bis 14.03.2027).", F, 1, Pruefstelle::Turnierdaten);
        v.turniere[0].datum = "2027-03-14";
        QVERIFY(pruefeVeranstaltung(v).befunde.empty());
        v.turniere[0].datum.clear();
        QVERIFY(befund(pruefeVeranstaltung(v), "Datum fehlt."));
        v = sauber();
        v.turniere[0].uhrzeit.clear();
        NUR(v, "Uhrzeit fehlt", H, 1, Pruefstelle::Turnierdaten);
        v = sauber();
        v.turniere[0].flaecheId = 0;
        NUR(v, "Fläche fehlt.", H, 1, Pruefstelle::Turnierdaten);
        v.flaechen.pop_back(); // mit einer Fläche gibt es nichts zu verwechseln
        QVERIFY(pruefeVeranstaltung(v).befunde.empty());
        v = sauber();
        v.datumBis = "2027-03-01";
        NUR(v, "endet am 01.03.2027", F, 0, Pruefstelle::Veranstaltung);
        v = sauber();
        v.turniere[0].turnierNummer = v.turniere[1].turnierNummer = "4711";
        NUR(v, "Turniernummer 4711 steht auch bei „Turnier 1“.", F, 2, Pruefstelle::Turnierdaten);
    }

    void regelwerk()
    {
        Veranstaltung v = sauber();
        v.turniere[0].taenze.pop_back();
        NUR(v, "Tänze weichen vom Regelwerk ab", H, 1, Pruefstelle::Turnierdaten);
        v = sauber();
        v.turniere[0].taenze.clear();
        NUR(v, "Keine Tänze festgelegt.", F, 1, Pruefstelle::Turnierdaten);
        v = sauber();
        v.regelwerk.tso = "2026";
        NUR(v, "am 13.03.2027 gilt die TSO 2027.", H, 0, Pruefstelle::Veranstaltung);
    }

    void gericht()
    {
        Veranstaltung v = sauber();
        v.turniere[0].wertungsrichterIds = {1, 2};
        NUR(v, "mindestens drei Wertungsrichter", F, 1, Pruefstelle::Wertungsrichter);
        v = sauber();
        v.turniere[0].rollen.turnierleiterId = 0;
        NUR(v, "Kein Turnierleiter benannt.", F, 1, Pruefstelle::Turnierleitung);
        v = sauber();
        v.turniere[0].wertungsrichterIds = {1, 2, 3, 4};
        QVERIFY(zahl(pruefeVeranstaltung(v), "Wertungsrichter") > 0);
    }

    void einsaetze()
    {
        // Zeitplan: beide Turniere gleichzeitig auf zwei Flächen, dasselbe Gericht.
        Veranstaltung v = sauber();
        v.turniere[1].uhrzeit = "10:00";
        v.turniere[1].flaecheId = 2;
        v.turniere[1].rollen = {3, {}, {}, 0, {}};
        v.turniere[1].rollen.beisitzerIds = {2};
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(planeTurnierEin(v, 2, kTag, 2));
        const auto e = pruefeVeranstaltung(v);
        const auto *b = befund(e, "Gleichzeitig bei „Turnier 2“ eingeteilt");
        QVERIFY2(b, qPrintable(alle(e)));
        // Fünf Wertungsrichter in einer Zeile (Fehler), der Beisitzer als Hinweis, jede Begegnung einmal.
        QCOMPARE(b->wer, std::string("Richter 1, Richter 2, Richter 3, Richter 4, Richter 5"));
        QVERIFY(b->schwere == F && b->stelle == Pruefstelle::Wertungsrichter);
        QCOMPARE(zahl(e, "leichzeitig bei"), 2);
        QCOMPARE(e.fehler(), 1);
        // Ohne Zeitplan geschätzt: ein Hinweis nur auf verschiedenen Flächen.
        v = sauber();
        v.turniere[1].uhrzeit = "10:00";
        QCOMPARE(zahl(pruefeVeranstaltung(v), "leichzeitig bei"), 0);
        v.turniere[1].flaecheId = 2;
        QVERIFY(befund(pruefeVeranstaltung(v), "Vermutlich gleichzeitig bei")->schwere == H);
        // Lizenz und Verfügbarkeit.
        v = sauber();
        v.wertungsrichter[0].esvLizenzen.lizenzen = {"WR-C"};
        auto x = pruefeVeranstaltung(v);
        QCOMPARE(x.fehler(), 2); // in beiden Turnieren
        QCOMPARE(x.befunde[0].wer, std::string("Richter 1"));
        v = sauber();
        v.wertungsrichter[0].esvLizenzen = {};
        NUR(v, "Lizenz ist noch nicht geklärt", H, 0, Pruefstelle::Personalplanung);
        v = sauber();
        v.wertungsrichter[0].verfuegbar = {{kTag, true, "", ""}};
        QCOMPARE(zahl(pruefeVeranstaltung(v), "nicht verfügbar"), 2);
    }

    void zeitplan()
    {
        Veranstaltung v = sauber();
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        NUR(v, "Steht nicht im Zeitplan", H, 2, Pruefstelle::Zeitplan);
        QVERIFY(planeTurnierEin(v, 2, "2027-03-14", 1));
        NUR(v, "Im Zeitplan am 14.03.2027, im Turnier steht der 13.03.2027.", H, 2, Pruefstelle::Zeitplan);
        QVERIFY(pruefeVeranstaltung(v).befunde[0].id > 0);
        // Ein Paar in beiden Turnieren zur selben Zeit.
        v = sauber();
        v.turniere[1].uhrzeit = "10:00";
        v.turniere[1].wertungsrichterIds = {6, 7, 8, 9, 10};
        v.turniere[1].rollen = {3, {2}, {}, 0, {}};
        v.turniere[0].rollen.beisitzerIds = {1};
        v.turniere[1].meldungen[0].starterId = 1;
        v.turniere[1].meldungen[0].startnummer = 1;
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(planeTurnierEin(v, 2, kTag, 2));
        const auto e = pruefeVeranstaltung(v);
        QCOMPARE(zahl(e, "in beiden gemeldet: Nr. 1."), 1);
        // Weniger Meldungen als beim Planen: Runden zu viel. Danach mehr: Runden fehlen.
        v = sauber();
        for (int n = 8; n <= 20; ++n)
            melde(v, v.turniere[0], StarterArt::Paar, n + 100);
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(planeTurnierEin(v, 2, kTag, 1));
        v.turniere[0].meldungen.resize(3);
        QVERIFY2(befund(pruefeVeranstaltung(v), "nach den Meldungen von heute nicht gibt"), qPrintable(alle(pruefeVeranstaltung(v))));
    }

    void startgeld()
    {
        Veranstaltung v = sauber();
        Turnier drittes = turnier(v, 3);
        drittes.uhrzeit = "19:00";
        v.turniere.push_back(drittes);
        v.turniere[0].startgeld = v.turniere[1].startgeld = 1000;
        NUR(v, "Kein Startgeld eingetragen", H, 3, Pruefstelle::Startgeld);
        v.turniere[1].startgeld = 0; // die meisten ohne: Absicht
        QVERIFY2(pruefeVeranstaltung(v).befunde.empty(), qPrintable(alle(pruefeVeranstaltung(v))));
        // Je Verband: Das WDSF-Turnier ohne Startgeld fällt neben DTV-Turnieren nicht auf.
        v.turniere[1].startgeld = 1000;
        v.turniere[2].turnierform = "WDSF Open";
        QCOMPARE(zahl(pruefeVeranstaltung(v), "Startgeld"), 0);
    }

    // C 14.1: Kinder, Junioren und Jugend höchstens 15 € je Turnier und 30 € je Turniertag. Befund RW-7 vom 2026-12-31.
    void startgeldobergrenze()
    {
        Veranstaltung v = sauber();
        Turnier drittes = turnier(v, 3);
        drittes.uhrzeit = "19:00";
        v.turniere.push_back(drittes);
        for (Turnier &t : v.turniere) {
            t.startgruppe = "Jugend";
            t.startgeld = 1500;
        }
        QCOMPARE(zahl(pruefeVeranstaltung(v), "C 14"), 0);
        v.turniere[1].startgeld = 1600;
        QCOMPARE(zahl(pruefeVeranstaltung(v), "höchstens 15,00 € je Turnier (TSO C 14.1)"), 1);
        v.turniere[1].startgeld = 1500;
        // Ein Paar in allen drei Turnieren: 45 € am Tag; befreit im dritten: 30 €
        for (Turnier *t : {&v.turniere[1], &v.turniere[2]})
            t->meldungen[0].starterId = v.turniere[0].meldungen[0].starterId;
        QCOMPARE(zahl(pruefeVeranstaltung(v), "mehr als 30,00 € Startgeld je Turniertag (TSO C 14.1), Zahl der Betroffenen: 1"), 1);
        v.turniere[2].meldungen[0].gebuehr.art = Gebuehrart::Befreit;
        QCOMPARE(zahl(pruefeVeranstaltung(v), "C 14"), 0);
        // Gemeinsam getanzt zählt das Startgeld des Ursprungsturniers, hier keines. Befund KW3-2 vom 1.1.2027.
        v.turniere[2].meldungen[0].gebuehr.art = Gebuehrart::Vorgabe;
        v.turniere[2].startgeld = 0;
        QCOMPARE(zahl(pruefeVeranstaltung(v), "C 14"), 0);
        Turnier viertes = turnier(v, 4);
        viertes.uhrzeit = "20:00";
        viertes.startgruppe = "Jugend";
        viertes.startgeld = 1500;
        viertes.meldungen.clear();
        viertes.kombination.mitTurnierIds = {v.turniere[2].id};
        for (Meldung m : std::exchange(v.turniere[2].meldungen, {})) {
            m.ursprungTurnierId = v.turniere[2].id;
            viertes.meldungen.push_back(m);
        }
        v.turniere.push_back(viertes);
        QCOMPARE(zahl(pruefeVeranstaltung(v), "C 14"), 0);
        v.turniere[2].startgeld = 1500;
        QCOMPARE(zahl(pruefeVeranstaltung(v), "mehr als 30,00 € Startgeld je Turniertag"), 1);
    }

    void ausgelassen()
    {
        // Begonnene und ausgefallene Turniere prüft niemand mehr.
        Veranstaltung v = sauber();
        for (Turnier &t : v.turniere)
            t.taenze.clear();
        v.turniere[0].ablauf.zustand = Ablaufzustand::Ausgefallen;
        v.turniere[1].runden.push_back({});
        const auto e = pruefeVeranstaltung(v);
        QVERIFY(e.befunde.empty() && e.turniere == 0 && e.begonnen == 1 && e.ausgefallen == 1);
    }

    // Kennt das Regelwerk die Wettbewerbsart nicht, darf die Prüfung das nicht als geprüft ausgeben.
    void unbekannteWettbewerbsart()
    {
        Veranstaltung v = sauber();
        v.turniere[0].wettbewerbsart = "Solo Erfunden";
        const auto e = pruefeVeranstaltung(v);
        QVERIFY2(befund(e, "kennt das Regelwerk nicht") && befund(e, "alle Meldungen sind als Paar eingetragen"), qPrintable(alle(e)));
        QCOMPARE(e.fehler(), 0); // nur am Namen erkannt: ein Hinweis
        v.turniere[0].wettbewerbsart = "Erfunden";
        const auto ohne = pruefeVeranstaltung(v);
        QVERIFY2(befund(ohne, "ob Solo, Paar oder Team") && zahl(ohne, "eingetragen") == 0, qPrintable(alle(ohne)));
        v = sauber();
        v.turniere[0].turnierform = "Erfunden";
        NUR(v, "die Zahl der Wertungsrichter ist nicht geprüft", H, 1, Pruefstelle::Turnierdaten);
    }

    void paarAufZweiFlaechenOhneZeitplan()
    {
        Veranstaltung v = sauber();
        v.turniere[1].uhrzeit = "10:00";
        v.turniere[1].flaecheId = 2;
        v.turniere[1].wertungsrichterIds = {6, 7, 8, 9, 10};
        v.turniere[1].rollen.turnierleiterId = 3;
        v.turniere[1].rollen.beisitzerIds = {};
        v.turniere[1].meldungen[0].starterId = v.turniere[0].meldungen[2].starterId;
        const auto e = pruefeVeranstaltung(v);
        const auto *b = befund(e, "in beiden gemeldet: Nr. 3.");
        QVERIFY2(b && b->schwere == H && b->turnierId == 1, qPrintable(alle(e)));
        v.turniere[1].flaecheId = 1; // dieselbe Fläche: vermutlich im Wechsel
        QCOMPARE(zahl(pruefeVeranstaltung(v), "in beiden gemeldet"), 0);
        v.turniere[1].flaecheId = 2;
        v.turniere[1].uhrzeit = "15:00";
        QCOMPARE(zahl(pruefeVeranstaltung(v), "in beiden gemeldet"), 0);
    }

    void meldestandDerEsv()
    {
        Veranstaltung v = sauber();
        v.esv.veranstaltung = 4711;
        v.esv.status = 1;
        NUR(v, "noch nicht final", H, 0, Pruefstelle::Veranstaltung);
        v.esv.status = 2;
        QVERIFY(pruefeVeranstaltung(v).befunde.empty());
    }

    // Wochen vorher fehlt überall dasselbe: eine Zeile zur Veranstaltung, und der eine echte Fehler bleibt sichtbar.
    void sammelzeilen()
    {
        Veranstaltung v = sauber();
        for (int id = 3; id <= 5; ++id) {
            Turnier t = turnier(v, id);
            v.turniere.push_back(t);
        }
        for (int i = 0; i < 4; ++i) {
            v.turniere[static_cast<size_t>(i)].wertungsrichterIds.clear();
            v.turniere[static_cast<size_t>(i)].rollen = {};
            v.turniere[static_cast<size_t>(i)].meldungen.clear();
        }
        v.turniere[4].datum = "2027-04-01";
        const auto e = pruefeVeranstaltung(v);
        QVERIFY2(e.befunde.size() == 5 && befund(e, "In 4 von 5 Turnieren weniger als drei Wertungsrichter") && befund(e, "In 4 von 5 Turnieren kein Turnierleiter")
                     && befund(e, "In 4 von 5 Turnieren weniger als zwei Meldungen") && befund(e, "In 4 von 5 Turnieren kein Beisitzer"),
                 qPrintable(alle(e)));
        QCOMPARE(befund(e, "außerhalb der Veranstaltung")->turnierId, 5);
        QCOMPARE(e.fehler(), 4);
        // In der Minderheit bleibt es beim Turnier.
        v.turniere[0] = v.turniere[1] = v.turniere[4];
        v.turniere[0].id = 1;
        v.turniere[1].id = 2;
        QCOMPARE(zahl(pruefeVeranstaltung(v), "Turnieren"), 0);
    }

    // Die Mindestzahl steht je Turnierform in der Regeldatei; bei DM und RLT hilft keine Genehmigung.
    void mindestzahlDerWertungsrichter()
    {
        Veranstaltung v = sauber();
        v.turniere[0].turnierform = "RLT";
        // Ein Befund zur Zahl, nicht zwei; ebenso bei einer geraden Zahl.
        const auto zurZahl = [](const Veranstaltungspruefung &e) { return zahl(e, "vorgesehen") + zahl(e, "erade Zahl von"); };
        for (const auto &ids : {std::vector<int>{1, 2, 3, 4, 5}, std::vector<int>{1, 2, 3, 4, 5, 6}}) {
            v.turniere[0].wertungsrichterIds = ids;
            const auto rlt = pruefeVeranstaltung(v);
            const auto *x = befund(rlt, "vorgesehen sind 7");
            QVERIFY2(x && x->schwere == F && x->stelle == Pruefstelle::Wertungsrichter && zurZahl(rlt) == 1, qPrintable(alle(rlt)));
        }
        // Formation: ungerade unzulässig, vier nur mit Genehmigung.
        v = sauber();
        Turnier liga = turnier(v, 3, "Formation", StarterArt::Team);
        liga.turnierform = "LT";
        v.turniere = {liga};
        auto formation = pruefeVeranstaltung(v);
        const auto *b = befund(formation, "ungerade Zahl ist nicht zulässig");
        QVERIFY2(b && b->schwere == F && zurZahl(formation) == 1, qPrintable(alle(formation)));
        v.turniere[0].wertungsrichterIds = {1, 2, 3, 4};
        formation = pruefeVeranstaltung(v);
        b = befund(formation, "D 8.1.9");
        QVERIFY2(b && b->schwere == F && b->stelle == Pruefstelle::Turnierfenster && zurZahl(formation) == 1, qPrintable(alle(formation)));

        v = sauber();
        v.regelwerk.wdsf = "2027";
        Turnier &t = v.turniere[0];
        t.zulassung = "WDSF";
        t.turnierform = "WDSF WM";
        t.startgruppe = "Adult";
        t.startklasse.clear();
        const auto wm = pruefeVeranstaltung(v);
        b = befund(wm, "mindestens 7");
        QVERIFY2(b && b->schwere == F && zahl(wm, "Nur 5 Wertungsrichter") == 1, qPrintable(alle(wm)));
        b = befund(wm, "Keine Chairperson benannt.");
        QVERIFY2(b && b->schwere == F && zahl(wm, "Kein Turnierleiter") == 0 && zahl(wm, "Kein Beisitzer") == 0, qPrintable(alle(wm)));
        QVERIFY(!wm.bereich(Pruefbereich::Gericht).nichtGeprueft.empty()); // Länder
        t.rollen.chairmanId = 3;
        t.rollen.protokollIds = {3};
        const auto beides = pruefeVeranstaltung(v);
        b = befund(beides, "Chairperson und Protokollführer");
        QVERIFY2(b && b->schwere == F && zahl(beides, "Keine Chairperson") == 0, qPrintable(alle(beides)));
    }

    // Zu wenige Wertungsrichter verdecken nicht, dass die vorhandenen nicht werten dürfen.
    void zuWenigeVerdeckenNichts()
    {
        Veranstaltung v = sauber();
        v.turniere[0].wertungsrichterIds = {1, 2};
        v.wertungsrichter[1].verein.name = v.wertungsrichter[0].verein.name;
        const auto e = pruefeVeranstaltung(v);
        QVERIFY2(befund(e, "mindestens drei") && befund(e, "D 8.3.3") && zahl(e, "Gerade Zahl") == 0, qPrintable(alle(e)));
    }

    // Silvester: Die Veranstaltung rechnet nach der Fassung des ersten Tags, am 1.1. gilt schon die nächste.
    // Befund V-6 vom 2026-12-31.
    void fassungAmTurniertag()
    {
        Veranstaltung v = sauber();
        v.datumVon = v.turniere[0].datum = "2026-12-31";
        v.datumBis = v.turniere[1].datum = "2027-01-01";
        v.regelwerk.tso = "2026";
        const std::string text = "Am Turniertag gilt die TSO 2027, eingestellt ist die TSO 2026.";
        const Veranstaltungspruefung e = pruefeVeranstaltung(v);
        QVERIFY2(zahl(e, "Am Turniertag gilt") == 1 && befund(e, text), qPrintable(alle(e)));
        QCOMPARE(befund(e, text)->turnierId, 2);
        QVERIFY(befund(e, text)->schwere == H);
        v.regelwerk.tso = "2027"; // dann fällt der erste Tag auf, nicht das Turnier am zweiten
        const Veranstaltungspruefung n = pruefeVeranstaltung(v);
        QVERIFY2(zahl(n, "Am Turniertag gilt") == 0 && zahl(n, "am 31.12.2026 gilt die TSO 2026") == 1, qPrintable(alle(n)));
    }

    // Turnierleiter und Beisitzer in einer Person: nach der TSO erlaubt (D 4.4), also kein Befund, auch nicht neben einem
    // zweiten Beisitzer. Rückmeldung aus der Praxis vom 2027-01-01. Chairperson und Protokoll bei der WDSF bleiben ein Fehler.
    void leitungInEinerPerson()
    {
        Veranstaltung v = sauber();
        const int leiter = v.turniere[0].rollen.turnierleiterId;
        for (const std::vector<int> &beisitzer : {std::vector<int>{leiter}, std::vector<int>{leiter, 2}}) {
            v.turniere[0].rollen.beisitzerIds = beisitzer;
            const Veranstaltungspruefung e = pruefeVeranstaltung(v);
            QVERIFY2(e.befunde.empty(), qPrintable(alle(e)));
        }
        Turnier &t = v.turniere[0];
        t.zulassung = "WDSF";
        t.rollen.chairmanId = 3;
        t.rollen.protokollIds = {3};
        const Veranstaltungspruefung w = pruefeVeranstaltung(v);
        QVERIFY2(befund(w, "C.2.5") && befund(w, "C.2.5")->schwere == F, qPrintable(alle(w)));
    }

    // Wertet in einem, leitet im anderen: ein Fehler, gleich in welcher Reihenfolge die Turniere stehen.
    void gleichzeitigUnabhaengigVonDerReihenfolge()
    {
        for (const bool getauscht : {false, true}) {
            Veranstaltung v = sauber();
            v.funktionaere[2].name = v.wertungsrichter[0].name;
            v.funktionaere[2].verbandsId = v.wertungsrichter[0].verbandsId;
            Turnier &a = v.turniere[getauscht ? 1 : 0], &b = v.turniere[getauscht ? 0 : 1];
            a.uhrzeit = b.uhrzeit = "10:00";
            a.flaecheId = 1;
            b.flaecheId = 2;
            b.wertungsrichterIds = {6, 7, 8, 9, 10};
            b.rollen.turnierleiterId = 3;
            b.rollen.beisitzerIds.clear();
            QVERIFY(planeTurnierEin(v, 1, kTag, v.turniere[0].flaecheId));
            QVERIFY(planeTurnierEin(v, 2, kTag, v.turniere[1].flaecheId));
            const auto e = pruefeVeranstaltung(v);
            const auto *g = befund(e, "Gleichzeitig bei");
            QVERIFY2(g && g->schwere == F, qPrintable(alle(e)));
        }
    }

    void ohneUhrzeitNichtGeprueft()
    {
        Veranstaltung v = sauber();
        v.turniere[0].uhrzeit.clear();
        v.turniere[1].uhrzeit.clear();
        QVERIFY(!pruefeVeranstaltung(v).bereich(Pruefbereich::Einsaetze).nichtGeprueft.empty());
        QVERIFY(pruefeVeranstaltung(sauber()).bereich(Pruefbereich::Einsaetze).nichtGeprueft.empty());
    }

    // TSO D 11.10: auch wer in einem Team tanzt; ein ausgefallenes Turnier zählt nicht.
    void wertungsrichterTanzt()
    {
        Veranstaltung v = sauber();
        Turnier t = turnier(v, 3, "Formation", StarterArt::Team);
        Aktiver a;
        a.person = {"Richter", "1", v.wertungsrichter[0].verbandsId, ""};
        a.startet = true;
        findeStarter(v, t.meldungen[0].starterId)->aufstellung.push_back(a);
        t.wertungsrichterIds = {6, 7, 8, 9, 10};
        v.turniere.push_back(t);
        QVERIFY2(zahl(pruefeVeranstaltung(v), "D 11.10") == 2, qPrintable(alle(pruefeVeranstaltung(v)))); // Turnier 1 und 2
        v.turniere[2].ablauf.zustand = Ablaufzustand::Ausgefallen;
        QCOMPARE(zahl(pruefeVeranstaltung(v), "D 11.10"), 0);
        // Ebenso ein Paar: Das prüft die Prüfung vor dem Start am Namen.
        v.turniere[2].meldungen[0].starterId = 0;
        Starter s;
        s.id = 900;
        s.partner = {"Richter", "1", "", ""};
        s.partnerin = {"Berta", "Muster", "", ""};
        v.starter.push_back(s);
        v.turniere[2].meldungen[0].starterId = 900;
        QCOMPARE(zahl(pruefeVeranstaltung(v), "D 11.10"), 0);
    }

    // Breitensportwettbewerbe laufen nicht nach der TSO (Anhang 8): Lizenz und Vereinsregel nur als Hinweis.
    void breitensport()
    {
        Veranstaltung v = sauber();
        v.turniere[0].turnierform = "BSW";
        v.wertungsrichter[0].esvLizenzen.lizenzen = {"WR-F1"};
        v.wertungsrichter[1].verein.name = v.wertungsrichter[2].verein.name = v.wertungsrichter[3].verein.name;
        v.turniere.pop_back();
        const auto e = pruefeVeranstaltung(v);
        QVERIFY2(e.fehler() == 0 && zahl(e, "TSO") == 0, qPrintable(alle(e)));
        QVERIFY2(zahl(e, "3 Wertungsrichter aus") == 1 && zahl(e, "wertet schon jemand") == 0 && zahl(e, "im Breitensport nur empfohlen") == 1, qPrintable(alle(e)));
    }

    void unzulaessigKombiniert()
    {
        Veranstaltung v = sauber();
        v.turniere[0].startklasse = "C";
        v.turniere[1].startklasse = "D";
        QCOMPARE(kombiniere(v, 1, 2, "Beauftragter", "2027-03-01"), std::string());
        auto e = pruefeVeranstaltung(v);
        const auto *b = befund(e, "nicht zulässig");
        QVERIFY2(b && b->schwere == F, qPrintable(alle(e)));
        v.turniere[1].datum = "2027-03-14";
        e = pruefeVeranstaltung(v);
        b = befund(e, "an einem anderen Tag");
        QVERIFY2(b && b->turnierId == 2 && b->schwere == F, qPrintable(alle(e)));
    }

    void kombination()
    {
        // Das mitgeführte Turnier hat eigene Meldungen und ein eigenes Gericht nicht mehr.
        Veranstaltung v = sauber();
        v.turniere[1].startklasse = "B";
        QCOMPARE(kombiniere(v, 1, 2, "Beauftragter", "2027-03-01"), std::string());
        const auto e = pruefeVeranstaltung(v);
        for (const auto &b : e.befunde)
            QVERIFY2(b.turnierId != 2, qPrintable(alle(e)));
        QCOMPARE(zahl(e, "zulässig ("), 0); // das Urteil „zulässig“ ist kein Befund
    }

    // Gegenprüfung zu KW3-2 (N2): schon bei nur zwei Turnieren, und neben „bei den meisten anderen“ nicht doppelt.
    void kombinationMitStartgeldNurInEinem()
    {
        Veranstaltung v = sauber();
        v.turniere[1].startklasse = "B";
        v.turniere[0].startgeld = 1000;
        QCOMPARE(zahl(pruefeVeranstaltung(v), "Gemeinsam getanzt"), 0);
        QCOMPARE(kombiniere(v, 1, 2, "Beauftragter", "2027-03-01"), std::string());
        NUR(v, "Gemeinsam getanzt, aber nur für", H, 2, Pruefstelle::Startgeld);
        Turnier drittes = turnier(v, 3);
        drittes.uhrzeit = "19:00";
        drittes.startgeld = 1000;
        v.turniere.push_back(drittes);
        QCOMPARE(zahl(pruefeVeranstaltung(v), "Gemeinsam getanzt"), 1);
        QCOMPARE(zahl(pruefeVeranstaltung(v), "Kein Startgeld eingetragen"), 0);
        v.turniere[1].startgeld = 1000;
        QCOMPARE(zahl(pruefeVeranstaltung(v), "Gemeinsam getanzt"), 0);
    }
};

QTEST_GUILESS_MAIN(TstVeranstaltungspruefung)
#include "tst_veranstaltungspruefung.moc"

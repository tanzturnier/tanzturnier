// Tests für den geführten Ablauf (src/kern/ablauf.*) und den Auswertungsweg
// im Turnier (src/kern/auswertung.*). Alle Daten sind erfunden.

#include "testregelwerk.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/checkin.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <QtTest>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using namespace tz;

namespace {

// Veranstaltung mit Turnierleiter, Beisitzer, fünf Wertungsrichtern und
// `paare` Paaren in einem Turnier mit zwei Tänzen.
Veranstaltung veranstaltung(int paare)
{
    Veranstaltung v;
    v.titel = "Testball";
    v.funktionaere.push_back({1, "Turnierleiter", "Erika Muster", {}, {}});
    v.funktionaere.push_back({2, "Beisitzer", "Max Probe", {}, {}});
    for (int i = 0; i < 5; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = wrKennung(i);
        w.name = "WR " + w.kennung;
        w.verein.name = "Verein " + std::to_string(i + 1);
        v.wertungsrichter.push_back(w);
    }
    Turnier t;
    t.id = 1;
    t.titel = "Hgr. D Standard";
    t.taenze = {"LW", "TG"};
    t.rollen.turnierleiterId = 1;
    t.rollen.beisitzerIds = {2};
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    for (int i = 0; i < paare; ++i) {
        Starter s;
        s.id = i + 1;
        s.partner.vorname = "Paul" + std::to_string(i);
        s.partnerin.vorname = "Paula" + std::to_string(i);
        s.verein.name = "TSC Erfunden " + std::to_string(i % 3);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = 100 + i;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(t);
    return v;
}

// Kreuze: jeder WR kreuzt in jedem Tanz die ersten `kreuzeJeWr` Starter der Runde.
void kreuze(Turnier &t, int ri, int kreuzeJeWr)
{
    Runde &r = t.runden[static_cast<size_t>(ri)];
    for (auto &tanz : r.wertungen)
        for (size_t s = 0; s < tanz.size(); ++s)
            for (auto &x : tanz[s])
                x = static_cast<int>(s) < kreuzeJeWr ? 1 : 0;
}

// Endrunde: Starter s bekommt von allen WR in allen Tänzen Platz s+1.
void plaetze(Turnier &t, int ri)
{
    Runde &r = t.runden[static_cast<size_t>(ri)];
    for (auto &tanz : r.wertungen)
        for (size_t s = 0; s < tanz.size(); ++s)
            for (auto &x : tanz[s])
                x = static_cast<int>(s) + 1;
}

void auslosen(Runde &r, int taenze)
{
    r.auslosung.herkunft = Losherkunft::Extern;
    r.auslosung.gruppen.assign(static_cast<size_t>(taenze), {r.startnummern});
}

bool enthaelt(const std::vector<std::string> &l, const char *teil)
{
    return std::any_of(l.begin(), l.end(), [teil](const std::string &s) { return s.find(teil) != std::string::npos; });
}

} // namespace

class TstAuswertung : public QObject
{
    Q_OBJECT

private slots:
    // Angetreten ist, wer zum ersten Tanz die Fläche betritt (F I 6.5.1.5, Entscheidung des Nutzers 2026-12-30): Wer in der
    // direkten Endrunde ganz fehlt, ist nie gestartet. Nach dem ersten Tanz gilt F I 6.7.5 (schlechteste Wertung);
    // nur die Disqualifikation lässt den Platz unbesetzt (F4 „bleibt Letzter“, C 19.1).
    void endrundeGanzAusgefallenVsDisqualifiziert()
    {
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        Runde &r = t.runden[0];
        // 100→1, 101→2, 103→3, 104→4; 102 (Index 2) fällt ganz aus.
        const int platz[] = {1, 2, 5, 3, 4};
        for (auto &tanz : r.wertungen)
            for (size_t s = 0; s < tanz.size(); ++s)
                for (auto &x : tanz[s])
                    x = platz[s];
        r.ausfaelle.push_back({102, 0, Ausfallart::NichtAngetreten, false, ""});
        Gesamtergebnis g = gesamtergebnisImTurnier(t);
        auto zeileVon = [](const Gesamtergebnis &g, int nr) {
            for (const auto &z : g.zeilen)
                if (z.startnummer == nr)
                    return z;
            return Ergebniszeile{};
        };
        QCOMPARE(zeileVon(g, 102).startnummer, 0);
        QCOMPARE(g.zeilen.size(), size_t(4));
        QCOMPARE(zeileVon(g, 104).platz, (Platzbereich{4, 4}));
        QCOMPARE(zeileVon(g, 100).geschlagen, 3);
        r.ausfaelle.front().abTanz = 1; // den ersten Tanz hat es getanzt
        g = gesamtergebnisImTurnier(t);
        QCOMPARE(zeileVon(g, 102).status, Ergebnisstatus::Platziert);
        QCOMPARE(zeileVon(g, 102).platz.von, 5);
        QCOMPARE(zeileVon(g, 100).geschlagen, 4);
        r.ausfaelle.front().abTanz = 0;
        r.ausfaelle.front().art = Ausfallart::Disqualifikation;
        r.ausfaelle.front().begruendung = "erfunden";
        g = gesamtergebnisImTurnier(t);
        QCOMPARE(zeileVon(g, 102).status, Ergebnisstatus::Disqualifiziert);
        QVERIFY(zeileVon(g, 102).platz.ohnePlatz());
        QCOMPARE(zeileVon(g, 104).platz.von, 4);
        QCOMPARE(zeileVon(g, 100).geschlagen, 3);
    }

    // 5a: Disqualifiziertes Paar der Endrunde steht in der Anzeige hinter den
    // platzierten Paaren; deren Plätze bleiben (C 19.1, Lücke).
    void endrundenAnzeigefolgeDisqualifiziertHinten()
    {
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        Runde &r = t.runden[0];
        const int platz[] = {1, 2, 5, 3, 4};
        for (auto &tanz : r.wertungen)
            for (size_t s = 0; s < tanz.size(); ++s)
                for (auto &x : tanz[s])
                    x = platz[s];
        // Paar 100 (Platz 1 nach Wertung) wird nach der Endrunde disqualifiziert.
        r.ausfaelle.push_back({100, 2, Ausfallart::Disqualifikation, false, "erfunden"}); // nach der Endrunde
        const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "nicht auswertbar" : e.fehler.front().c_str());
        QCOMPARE(e.ergebnis.plaetze.size(), size_t(5));
        const auto folge = endrundenAnzeigefolge(t, r, e.ergebnis.plaetze);
        QCOMPARE(folge.size(), size_t(5));
        QCOMPARE(r.startnummern[folge.back()], 100);
        for (size_t k = 0; k + 2 < folge.size(); ++k)
            QVERIFY(e.ergebnis.plaetze[folge[k]].platz <= e.ergebnis.plaetze[folge[k + 1]].platz);
        // Plätze der anderen unverändert: kein Aufrücken, Platz 1 bleibt frei.
        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        QVERIFY(!g.zeilen.empty());
        QCOMPARE(g.zeilen.back().startnummer, 100);
        QCOMPARE(g.zeilen.back().status, Ergebnisstatus::Disqualifiziert);
        QCOMPARE(g.zeilen.front().platz.von, 2);
    }

    // F1 (TSO D 8.1.8): drei statt fünf Wertungsrichter beim OT sperren den
    // Start, bis die Genehmigung mit „wer/wann“ bestätigt ist.
    void wertungsrichterzahlSperrtStart()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        t.turnierform = "OT";
        t.wertungsrichterIds = {1, 2, 3};
        Wettbewerbsart w;
        w.name = "Einzel";
        w.turnierformen.push_back({"OT", "Offenes Turnier", 3, 5, {5}, true});
        w.turnierformen.push_back({"EL", "Einladungsturnier", 3, 5, {5, 3}, true});
        Ablaufkontext k;
        k.sollWertungsrichter = 5;
        k.wettbewerbsart = &w;
        QCOMPARE(wertungsrichterzahlImTurnier(v, t, k).status, WrZahl::GenehmigungNoetig);
        QVERIFY(weiterGesperrt(v, t, k).find("D 8.1.8") != std::string::npos);
        // Haken ohne „wer/wann“ genügt nicht.
        t.ablauf.abweichungGenehmigt = true;
        QVERIFY(!weiterGesperrt(v, t, k).empty());
        bestaetigeGenehmigungWrZahl(t, "2026-12-19T09:00:00", "LTV-Sportwart, 18.12.2026", "2027");
        QCOMPARE(weiterGesperrt(v, t, k), std::string());
        QCOMPARE(t.ablauf.vermerke.back().art, std::string("Wertungsgericht"));
        QVERIFY(t.ablauf.vermerke.back().text.find("LTV-Sportwart") != std::string::npos);
        widerrufeGenehmigungWrZahl(t, "2026-12-19T09:05:00");
        QVERIFY(!weiterGesperrt(v, t, k).empty());
        // Fünf beim OT, drei beim Einladungsturnier: ohne Genehmigung zulässig.
        t.wertungsrichterIds = {1, 2, 3, 4, 5};
        QCOMPARE(weiterGesperrt(v, t, k), std::string());
        t.wertungsrichterIds = {1, 2, 3};
        t.turnierform = "EL";
        QCOMPARE(weiterGesperrt(v, t, k), std::string());
    }

    // F2: Ersatzwertungsrichter ab der nächsten Runde, gewertete Runden behalten ihr Wertungsgericht.
    void ersatzwertungsrichterAbNaechsterRunde()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 6);
        QVERIFY(turnierHatBegonnen(t));
        QVERIFY(!setzeErsatzwertungsrichter(t, 9, 6)); // nicht im Wertungsgericht
        QVERIFY(!setzeErsatzwertungsrichter(t, 3, 4)); // schon im Wertungsgericht
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 6));
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 2, 6, 4, 5}));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{1, 2, 3, 4, 5}));
        // Regel je Lage (Fassung 2026 wie 2027).
        QCOMPARE(pruefeWertungsrichterErsatz(turnierHatBegonnen(t), false, "2026").regel, Ersatzregel::OhneChairperson);
        // Die Folgerunde wertet das neue Gericht; Spalten, Zettel und Auswertung passen dazu.
        t.runden[0].schnitt = 6;
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{1, 2, 3, 4, 5}));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{1, 2, 6, 4, 5}));
        plaetze(t, 1);
        QVERIFY(werteEndrundeImTurnier(t, t.runden[1]).auswertbar);
        QCOMPARE(zettelzustand(t, t.runden[1], 6), Zettelzustand::Fertig);
        QCOMPARE(zettelzustand(t, t.runden[1], 3), Zettelzustand::Offen); // C gehört nicht mehr dazu
        QCOMPARE(ehemaligeWertungsrichter(t), (std::vector<int>{3}));
        // Zweiter Ersatz nach der Endrunde: beide gewerteten Runden bleiben, wie sie sind.
        QVERIFY(setzeErsatzwertungsrichter(t, 1, 7));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{1, 2, 3, 4, 5}));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{1, 2, 6, 4, 5}));
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{7, 2, 6, 4, 5}));
        QVERIFY(werteEndrundeImTurnier(t, t.runden[1]).auswertbar);
        QCOMPARE(ehemaligeWertungsrichter(t), (std::vector<int>{1, 3}));
        // Folgerunde neu angelegt: wieder das Wertungsgericht des Turniers.
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{7, 2, 6, 4, 5}));
    }

    // Ohne Ersatz ausgefallen, später rückt doch jemand ein: Das Gericht ist wieder vollzählig, an derselben Stelle.
    void ersatzRuecktNachAusfallEin()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 6);
        QVERIFY(nimmWertungsrichterHeraus(t, 3));
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        t.ablauf.runde = 1;
        const std::vector<int> offen{3}, voll{1, 2, 3, 4, 5}, ohne{1, 2, 4, 5};
        QVERIFY(ausgefalleneOhneErsatz(t, 0).empty()); // dort hat er gewertet
        QCOMPARE(ausgefalleneOhneErsatz(t, 1), offen);
        QCOMPARE(ausgefalleneOhneErsatz(t), offen);
        QVERIFY(!setzeErsatzwertungsrichter(t, 3, 3) && !setzeErsatzwertungsrichter(t, 3, 4) && !setzeErsatzwertungsrichter(t, 9, 6));
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 6, "Kim Muster"));
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 2, 6, 4, 5}));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), voll);
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), t.wertungsrichterIds);
        QVERIFY(ausgefalleneOhneErsatz(t).empty() && wertungsrichterErsetzt(t, 3));
        QVERIFY(!setzeErsatzwertungsrichter(t, 3, 7)); // für ihn wertet schon jemand
        plaetze(t, 1);
        QVERIFY(werteEndrundeImTurnier(t, t.runden[1]).auswertbar);
        t.runden[1].wertungen.clear();
        t.runden[1].erfassteZettel.clear();
        normalisiere(t);
        // Einzeln zurück: erst ist er wieder ausgefallen, dann wieder dabei.
        QVERIFY(nimmGerichtswechselZurueck(v, t, "2027-03-01T20:00:00", "Irrtum", "Kim Muster"));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), ohne);
        QCOMPARE(ausgefalleneOhneErsatz(t), offen);
        QVERIFY(nimmGerichtswechselZurueck(v, t, "2027-03-01T20:00:00", "Irrtum"));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), voll);
        QVERIFY(ausgefalleneOhneErsatz(t).empty());
        // Fällt auch der Ersatz aus, fehlt nur er.
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 6) && nimmWertungsrichterHeraus(t, 6));
        QCOMPARE(ausgefalleneOhneErsatz(t), (std::vector<int>{6}));
    }

    void zweiAusfaelleUndEinRueckkehrer()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 6);
        QVERIFY(nimmWertungsrichterHeraus(t, 2) && nimmWertungsrichterHeraus(t, 3));
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 4, 5}));
        Turnier u = t;
        QVERIFY(setzeErsatzwertungsrichter(u, 2, 6) && setzeErsatzwertungsrichter(u, 3, 7));
        QCOMPARE(u.wertungsrichterIds, (std::vector<int>{1, 6, 7, 4, 5})); // Spalten bleiben, wo sie waren
        // Zwei fehlen, einer davon kommt für den anderen zurück: Ein Platz bleibt offen und lässt sich füllen.
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 2));
        QCOMPARE(ausgefalleneOhneErsatz(t), (std::vector<int>{3}));
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 6));
        QCOMPARE(t.wertungsrichterIds.size(), size_t(5));
        QVERIFY(ausgefalleneOhneErsatz(t).empty());
        for (int i = 0; i < 4; ++i)
            QVERIFY(nimmGerichtswechselZurueck(v, t, "2027-03-01T20:00:00", "Irrtum"));
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 2, 3, 4, 5}));
        // Er wird für einen Anwesenden getauscht: Auch dann fehlt weiter einer.
        QVERIFY(nimmWertungsrichterHeraus(t, 2) && setzeErsatzwertungsrichter(t, 4, 2));
        QCOMPARE(ausgefalleneOhneErsatz(t), (std::vector<int>{4}));
        QVERIFY(setzeErsatzwertungsrichter(t, 4, 6));
        QCOMPARE(t.wertungsrichterIds.size(), size_t(5));
    }

    // Nach „Zurück“ in die Vorrunde steht die Endrunde schon da, ist aber nicht begonnen.
    void ersatzGiltFuerAngelegteNichtBegonneneRunde()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 6);
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 0;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.runden[1].wertungsrichterIds = t.wertungsrichterIds; // eigene Liste, etwa aus einer älteren Datei
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 6));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{1, 2, 3, 4, 5}));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{1, 2, 6, 4, 5}));
        // In der laufenden, noch leeren Endrunde (Wechsel in der Pause): schon ab dieser Runde.
        t.ablauf.runde = 1;
        QCOMPARE(gerichtswechselAbRunde(t), 1);
        QVERIFY(setzeErsatzwertungsrichter(t, 4, 7));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{1, 2, 3, 4, 5}));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{1, 2, 6, 7, 5}));
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 2, 6, 7, 5}));
        plaetze(t, 1);
        Runde &r = t.runden[1];
        for (size_t d = 0; d < 2; ++d)
            for (size_t j = 0; j < 5; ++j) {
                const bool a = (d * 5 + j) % 2 == 0;
                r.wertungen[d][0][j] = a ? 1 : 2;
                r.wertungen[d][1][j] = a ? 2 : 1;
            }
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, tso("2027"));
        QVERIFY(a.moeglich);
        QVERIFY(legeStichrundeAn(t, a, "2027-03-01T20:00:00", "Veranstalter", tso("2027")));
        QCOMPARE(richterDerStichrunde(t, t.stichrunden[0]), (std::vector<int>{1, 2, 6, 7, 5}));
        // Ersatz nach der Endrunde: gilt für die angesetzte, noch leere Stichrunde, nicht für die Endrunde.
        QCOMPARE(gerichtswechselAbRunde(t), 2);
        QVERIFY(setzeErsatzwertungsrichter(t, 5, 8));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{1, 2, 6, 7, 5}));
        QCOMPARE(richterDerStichrunde(t, t.stichrunden[0]), (std::vector<int>{1, 2, 6, 7, 8}));
        t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
        auto hat = [&](const char *text) {
            const auto h = schrittHinweise(v, t, {}, "2027-03-01T20:10:00");
            return std::any_of(h.begin(), h.end(), [&](const std::string &x) { return x.find(text) != std::string::npos; });
        };
        QVERIFY(weiterGesperrt(v, t, {}).find("noch nicht gewertet") != std::string::npos);
        QVERIFY(!hat("Platz 1 ist geteilt")); // der Stand steht nur einmal
        for (auto &tanz : t.stichrunden[0].wertungen)
            for (std::size_t s = 0; s < 2; ++s)
                for (int &x : tanz[s])
                    x = static_cast<int>(s) + 1;
        QVERIFY(hat("durch Stichrunde entschieden") && !hat("angesetzt"));
        // Gewertet: die Stichrunde behält ihr Gericht.
        QVERIFY(setzeErsatzwertungsrichter(t, 8, 9));
        QCOMPARE(richterDerStichrunde(t, t.stichrunden[0]), (std::vector<int>{1, 2, 6, 7, 8}));
    }

    // BC3-4: Fällt er mitten in der Stichrunde aus, wird sie mit den übrigen zu Ende gewertet statt hängen zu bleiben.
    void ausfallInDerStichrunde()
    {
        for (const int ersatz : {0, 6}) {
            Veranstaltung v = veranstaltung(6);
            Turnier &t = v.turniere[0];
            QVERIFY(legeErsteRundeAn(t, false));
            plaetze(t, 0);
            for (size_t d = 0; d < t.runden[0].wertungen.size(); ++d)
                for (size_t j = 0; j < 5; ++j) {
                    const bool a = (d * 5 + j) % 2 == 0;
                    t.runden[0].wertungen[d][0][j] = a ? 1 : 2;
                    t.runden[0].wertungen[d][1][j] = a ? 2 : 1;
                }
            const Regelwerk &rw = regelnDesTurniers(v, t);
            const Stichrundenanlass a = stichrundeUmPlatzEins(t, rw);
            QVERIFY2(a.moeglich, a.grund.c_str());
            QVERIFY(legeStichrundeAn(t, a, "2027-03-01T20:00:00", "Veranstalter", rw));
            Stichrunde &s = t.stichrunden[0];
            QCOMPARE(stichrundeOhneWertungsrichter(t, 2), -1); // noch nichts gewertet: das neue Gericht übernimmt sie
            s.wertungen[0] = {{1, 2, 1, 1, 1}, {2, 1, 2, 2, 2}};
            QCOMPARE(stichrundeOhneWertungsrichter(t, 2), 0);
            QVERIFY(ersatz ? setzeErsatzwertungsrichter(t, 2, ersatz) : nimmWertungsrichterHeraus(t, 2));
            QCOMPARE(richterDerStichrunde(t, s), (std::vector<int>{1, 3, 4, 5}));
            QCOMPARE(s.wertungen[0][0], (std::vector<int>{1, 1, 1, 1}));
            QVERIFY(!werteStichrundeImTurnier(t, s, rw).vollstaendig);
            for (std::size_t d = 1; d < s.wertungen.size(); ++d)
                s.wertungen[d] = {{1, 1, 1, 1}, {2, 2, 2, 2}};
            QVERIFY(werteStichrundeImTurnier(t, s, rw).auswertbar);
            QVERIFY(gerichtswechselRuecknahmeGesperrt(t).find("schon etwas erfasst") != std::string::npos);
            QVERIFY(nimmWertungsrichterHeraus(t, 3)); // fertig gewertet: seine Wertungen bleiben
            QCOMPARE(richterDerStichrunde(t, s), (std::vector<int>{1, 3, 4, 5}));
        }
    }

    // Ausfall in der Pause: Die angelegte Endrunde wartet nicht auf den Zettel des Ausgefallenen.
    void ausfallInDerPauseGiltAbDerAngelegtenRunde()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 6);
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 1;
        for (Ablaufschritt s : {Ablaufschritt::Rundenermittlung, Ablaufschritt::Wertung}) {
            Turnier x = t;
            x.ablauf.schritt = s;
            QCOMPARE(gerichtswechselAbRunde(x), 1);
            setzeWertungsrichter(x, {1, 2, 4});
            QCOMPARE(effektiveWertungsrichter(x, x.runden[0]), (std::vector<int>{1, 2, 3, 4, 5}));
            QCOMPARE(effektiveWertungsrichter(x, x.runden[1]), (std::vector<int>{1, 2, 4}));
            plaetze(x, 1);
            QVERIFY(werteEndrundeImTurnier(x, x.runden[1]).auswertbar);
        }
        // Ein einziger Platz oder Lift genügt: Die Runde wird mit ihrem Gericht zu Ende gewertet.
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.runden[1].wertungen[0][0][0] = 1;
        QCOMPARE(gerichtswechselAbRunde(t), 2);
        setzeWertungsrichter(t, {1, 2, 4});
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{1, 2, 3, 4, 5}));
        QCOMPARE(t.runden[1].wertungen[0][0], (std::vector<int>{1, 0, 0, 0, 0}));
        // Eingabe wieder gelöscht: Die leere Runde lässt sich auf das Turniergericht zurückholen.
        t.runden[1].wertungen[0][0][0] = 0;
        setzeWertungsrichter(t, t.wertungsrichterIds);
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{1, 2, 3, 4, 5}));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{1, 2, 4}));
    }

    // Drei Paare teilen Platz 1: Endplatz ist der Mittelwert 2,0, der Bereich beginnt trotzdem bei 1.
    void dreiPaareTeilenPlatzEins()
    {
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        t.taenze = {"LW", "TG", "QU"};
        QVERIFY(legeErsteRundeAn(t, false));
        const int platz[3][5] = {{1, 2, 3, 4, 5}, {2, 3, 1, 4, 5}, {3, 1, 2, 4, 5}};
        Runde &r = t.runden[0];
        for (size_t d = 0; d < 3; ++d)
            for (size_t s = 0; s < 5; ++s)
                r.wertungen[d][s].assign(5, platz[d][s]);
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 0;
        t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
        const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
        for (size_t s = 0; s < 3; ++s)
            QCOMPARE(e.ergebnis.plaetze[s].platz, 2.0);
        auto h = [&] { return schrittHinweise(v, t, {}, "2027-03-01T20:10:00"); };
        // Der offene Gleichstand hält „Weiter“ auf, bis jemand entschieden hat.
        QCOMPARE(weiterHindernis(v, t, {}).art, Hindernisart::Wartet);
        QVERIFY(weiterGesperrt(v, t, {}).find("Stichrunde noch nicht entschieden") != std::string::npos);
        t.ablauf.platzGeteilt = stichrundeUmPlatzEins(t, regelnDesTurniers(v, t)).startnummern;
        QCOMPARE(weiterGesperrt(v, t, {}), std::string());
        QVERIFY(enthaelt(h(), "Platz 1 bleibt geteilt") && !enthaelt(h(), "Mindestens ein Platz"));
        const Regelwerk &rw = regelnDesTurniers(v, t);
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, rw);
        QCOMPARE(a.startnummern.size(), size_t(3));
        QVERIFY(legeStichrundeAn(t, a, "2027-03-01T20:00:00", "Veranstalter", rw));
        QVERIFY(t.ablauf.platzGeteilt.empty()); // die Ansetzung ersetzt die Entscheidung
        QVERIFY(weiterGesperrt(v, t, {}).find("noch nicht gewertet") != std::string::npos);
        for (auto &tanz : t.stichrunden[0].wertungen)
            for (size_t s = 0; s < 3; ++s)
                tanz[s].assign(5, static_cast<int>(s) + 1);
        QVERIFY(enthaelt(h(), "durch Stichrunde entschieden"));
        QCOMPARE(weiterGesperrt(v, t, {}), std::string());
        // Gegenprobe: drei auf Platz 2 bis 4 (Mittelwert 3,0) teilen nicht Platz 1.
        t.stichrunden.clear();
        for (size_t d = 0; d < 3; ++d) {
            r.wertungen[d][3].assign(5, 1);
            r.wertungen[d][4].assign(5, 5);
            for (size_t s = 0; s < 3; ++s)
                r.wertungen[d][s].assign(5, platz[d][s] + 1);
        }
        QVERIFY(!enthaelt(h(), "Platz 1 ist geteilt") && enthaelt(h(), "Mindestens ein Platz"));
    }

    // „Wertungsrichter fällt aus“: weiter mit den übrigen ab der nächsten Runde.
    void ausfallOhneErsatzAbNaechsterRunde()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 6);
        setzeWertungsrichter(t, {1, 2, 4});
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{1, 2, 3, 4, 5}));
        QCOMPARE(t.runden[0].wertungen[0][0], (std::vector<int>{1, 1, 1, 1, 1}));
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{1, 2, 4}));
        QCOMPARE(t.runden[1].wertungen[0][0].size(), size_t(3));
        plaetze(t, 1);
        QVERIFY(werteEndrundeImTurnier(t, t.runden[1]).auswertbar);
    }

    // Weiterwerten mit den übrigen nur, wenn mindestens drei bleiben (D 8.1.5).
    void weiterwertenNurMitDreiWertungsrichtern()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        QVERIFY(!nimmWertungsrichterHeraus(t, 9)); // nicht im Wertungsgericht
        QVERIFY(nimmWertungsrichterHeraus(t, 5));  // vier: gerade, aber möglich
        QVERIFY(nimmWertungsrichterHeraus(t, 4));
        QVERIFY(!nimmWertungsrichterHeraus(t, 3)); // 3 minus 1
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 2, 3}));
        QCOMPARE(t.ablauf.gerichtswechsel.size(), size_t(2));
    }

    // Ausfall und Ersatz zurücknehmen, solange mit dem geänderten Gericht nichts erfasst ist.
    void gerichtswechselZuruecknehmen()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        const std::vector<int> alle{1, 2, 3, 4, 5};
        QVERIFY(!letzterGerichtswechsel(t) && !gerichtswechselRuecknahmeGesperrt(t).empty() && !nimmGerichtswechselZurueck(v, t, "x", "Irrtum"));
        QVERIFY(legeErsteRundeAn(t, false));
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.runde = 0;
        kreuze(t, 0, 6);
        const auto wertungen = t.runden[0].wertungen;
        // Während der Vorrunde gemeldet, gilt ab der Endrunde; zurück vor und nach dem Anlegen.
        QVERIFY(nimmWertungsrichterHeraus(t, 1));
        QVERIFY(gerichtswechselRuecknahmeGesperrt(t).empty());
        QVERIFY(!nimmGerichtswechselZurueck(v, t, "2027-03-01T20:00:00", " ")); // Begründung ist Pflicht
        QVERIFY(t.wertungsrichterIds != alle && t.ablauf.vermerke.empty());
        QVERIFY(nimmGerichtswechselZurueck(v, t, "2027-03-01T20:00:00", "Irrtum"));
        QCOMPARE(t.wertungsrichterIds, alle);
        QCOMPARE(t.ablauf.vermerke.back().art, std::string("Wertungsgericht"));
        QVERIFY(t.ablauf.vermerke.back().text.find("Ausfall von Wertungsrichter") == 0);
        QVERIFY(t.ablauf.vermerke.back().text.ends_with("gilt wieder. Begründung: Irrtum"));
        QVERIFY(nimmWertungsrichterHeraus(t, 1));
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        t.ablauf.runde = 1;
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 6, "Bernd Ahlers")); // zweiter Wechsel, einzeln rückwärts
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{2, 6, 4, 5}));
        QVERIFY(wertungsrichterErsetzt(t, 3) && !wertungsrichterErsetzt(t, 1) && !wertungsrichterErsetzt(t, 6)); // ersetzt, ausgefallen, dabei
        QVERIFY(!nimmGerichtswechselZurueck(v, t, "2027-03-01T20:01:00", "Irrtum")); // Chairperson hat eingesetzt: wer nimmt zurück?
        QVERIFY(nimmGerichtswechselZurueck(v, t, "2027-03-01T20:01:00", "Irrtum", "Kim Muster"));
        QVERIFY(t.ablauf.vermerke.back().text.find("Ersatz von Wertungsrichter") == 0);
        QVERIFY(t.ablauf.vermerke.back().text.ends_with("Entschieden von: Kim Muster. Begründung: Irrtum"));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{2, 3, 4, 5}));
        // Mit dem geänderten Gericht erfasst: gesperrt mit Grund, nach dem Löschen wieder frei.
        t.runden[1].wertungen[0][0][0] = 1;
        const Turnier vorher = t;
        QVERIFY(gerichtswechselRuecknahmeGesperrt(t).find("schon etwas erfasst (" + rundenName(t, 1)) != std::string::npos);
        QVERIFY(!nimmGerichtswechselZurueck(v, t, "2027-03-01T20:02:00", "Irrtum"));
        QVERIFY(t.wertungsrichterIds == vorher.wertungsrichterIds && t.runden[1].wertungen == vorher.runden[1].wertungen);
        t.runden[1].wertungen[0][0][0] = 0;
        QVERIFY(nimmGerichtswechselZurueck(v, t, "2027-03-01T20:03:00", "Irrtum"));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), alle);
        QCOMPARE(t.runden[1].wertungen[0][0].size(), size_t(5));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), alle);
        QVERIFY(t.runden[0].wertungen == wertungen);
        QVERIFY(!letzterGerichtswechsel(t));
        // Anders geändertes Gericht: der alte Wechsel passt nicht mehr und wird nicht angeboten.
        QVERIFY(setzeErsatzwertungsrichter(t, 1, 6));
        setzeWertungsrichter(t, {1, 2, 3});
        QVERIFY(!letzterGerichtswechsel(t));
        // Wer aus der Liste gelöscht ist, kommt nicht über die Rücknahme zurück.
        setzeWertungsrichter(t, alle);
        t.ablauf.gerichtswechsel.clear();
        t.runden.clear();
        QVERIFY(nimmWertungsrichterHeraus(t, 1));
        QVERIFY(!entferneWertungsrichter(v, 1) && letzterGerichtswechsel(t)); // erst zurücknehmen
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QVERIFY(entferneWertungsrichter(v, 1) && !letzterGerichtswechsel(t));
    }

    // Gericht A, B, C; Vorrunde gewertet; Z ersetzt C für die leere Endrunde: Z lässt sich nicht aus der Liste löschen.
    void eingesetzterErsatzNichtLoeschbar()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        setzeWertungsrichter(t, {1, 2, 3});
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 6);
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.runde = 1;
        const auto liste = v.wertungsrichter.size();
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 4));
        QVERIFY(wertungsrichterEntfernenGesperrt(v, 4).find("den Wechsel zurücknehmen") != std::string::npos);
        QVERIFY(!entferneWertungsrichter(v, 4));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{1, 2, 4}));
        QVERIFY(letzterGerichtswechsel(t) && v.wertungsrichter.size() == liste);
        QVERIFY(wertungsrichterEntfernenGesperrt(v, 1).find("schon Wertungen erfasst") != std::string::npos);
        // Nach der Rücknahme gehört er zu keinem Gericht mehr.
        QVERIFY(nimmGerichtswechselZurueck(v, t, "2027-03-01T20:00:00", "Irrtum"));
        QVERIFY(wertungsrichterEntfernenGesperrt(v, 4).empty());
        QVERIFY(entferneWertungsrichter(v, 4));
        // Begonnen, ohne Wertung und ohne Wechsel: das Gericht bleibt vollständig; nach dem Turnier frei.
        t.runden.clear();
        QVERIFY(legeErsteRundeAn(t, false));
        t.ablauf.runde = 0;
        QVERIFY(turnierHatBegonnen(t) && !wertungsrichterHatGewertet(v, 2));
        QVERIFY(wertungsrichterEntfernenGesperrt(v, 2).find("des laufenden Turniers") != std::string::npos);
        QVERIFY(!entferneWertungsrichter(v, 2));
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QVERIFY(entferneWertungsrichter(v, 2));
    }

    // Wechsel vor Turnierbeginn: Alle, die in ihm stehen, bleiben bis zur Rücknahme in der Liste.
    void gemerkterWechselVorBeginnSperrt()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        setzeWertungsrichter(t, {1, 2, 3});
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 4));
        QVERIFY(letzterGerichtswechsel(t) && !turnierHatBegonnen(t));
        for (int id : {1, 2, 3, 4})
            QVERIFY2(wertungsrichterEntfernenGesperrt(v, id).find("den Wechsel zurücknehmen") != std::string::npos, std::to_string(id).c_str());
        QVERIFY(wertungsrichterEntfernenGesperrt(v, 5).empty());
        // Läuft das Turnier, gilt das nur für die beiden Getauschten; die übrigen gehören zum Gericht.
        QVERIFY(legeErsteRundeAn(t, false));
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        QVERIFY(letzterGerichtswechsel(t) && turnierHatBegonnen(t));
        for (int id : {1, 2})
            QVERIFY(wertungsrichterEntfernenGesperrt(v, id).find("des laufenden Turniers") != std::string::npos);
        for (int id : {3, 4})
            QVERIFY(wertungsrichterEntfernenGesperrt(v, id).find("den Wechsel zurücknehmen") != std::string::npos);
    }

    // Turnier nach mitgelieferter Fassung mit `n` Wertungsrichtern, sonst vollständig.
    static Veranstaltung mitGericht(const std::string &fassung, const std::string &art, const std::string &form, int n)
    {
        Veranstaltung v = veranstaltung(8);
        v.regelwerk.tso = fassung;
        for (int i = 5; i < 14; ++i) {
            Wertungsrichter w = v.wertungsrichter[0];
            w.id = i + 1;
            w.kennung = wrKennung(i);
            w.name = "WR " + w.kennung;
            w.verein.name = "Verein " + std::to_string(i + 1);
            v.wertungsrichter.push_back(w);
        }
        Turnier &t = v.turniere[0];
        t.wettbewerbsart = art;
        t.turnierform = form;
        t.wertungsrichterIds.clear();
        for (int i = 1; i <= n; ++i)
            t.wertungsrichterIds.push_back(i);
        return v;
    }
    static Ablaufkontext kontextVon(const Veranstaltung &v)
    {
        const Turnier &t = v.turniere[0];
        Ablaufkontext k;
        k.wettbewerbsart = regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart);
        k.sollWertungsrichter = k.wettbewerbsart ? k.wettbewerbsart->sollWertungsrichter(t.turnierform) : 0;
        return k;
    }
    static std::string gesperrt(const Veranstaltung &v) { return weiterGesperrt(v, v.turniere[0], kontextVon(v)); }
    static std::string hinweise(const Veranstaltung &v)
    {
        std::string s;
        for (const Starthinweis &h : starthinweise(v, v.turniere[0], kontextVon(v)))
            if (h.thema == Startthema::Wertungsgericht)
                s += (h.schwere == Pruefhinweis::Schwere::Fehler ? "F " : "H ") + h.text + "\n";
        return s;
    }

    void wertungsrichterzahlOhneGenehmigung_data()
    {
        QTest::addColumn<QString>("fassung");
        QTest::addColumn<QString>("art");
        QTest::addColumn<QString>("form");
        QTest::addColumn<int>("anzahl");
        QTest::addColumn<bool>("frei");
        const auto z = [](const char *fassung, const char *art, const char *form, int n, bool frei) {
            QTest::addRow("%s %s %s %d", fassung, art, form, n) << fassung << art << form << n << frei;
        };
        for (const char *f : {"2026", "2027"}) {
            for (const char *form : {"DM", "DC"}) {
                z(f, "Einzel", form, 9, true);
                z(f, "Einzel", form, 8, false);
                z(f, "Einzel", form, 7, false);
                z(f, "Einzel", form, 5, false);
                z(f, "Einzel", form, 11, true); // D 8.1.7: mehr ist nur ein Hinweis
            }
            z(f, "Einzel", "RLT", 7, true);
            z(f, "Einzel", "RLT", 5, false);
            z(f, "Einzel", "RLT", 9, true);
            z(f, "Einzel", "LM", 5, true);
        }
        z("2027", "SoloStdLat", "DM", 7, true);
        z("2027", "SoloStdLat", "DM", 5, false);
    }
    // TSO D 8.1.1, 8.1.2: Von dieser Zahl befreit keine Genehmigung (D 8.1.8 nennt nur 8.1.3 bis 8.1.5).
    void wertungsrichterzahlOhneGenehmigung()
    {
        QFETCH(QString, fassung);
        QFETCH(QString, art);
        QFETCH(QString, form);
        QFETCH(int, anzahl);
        QFETCH(bool, frei);
        Veranstaltung v = mitGericht(fassung.toStdString(), art.toStdString(), form.toStdString(), anzahl);
        QVERIFY(kontextVon(v).wettbewerbsart && kontextVon(v).wettbewerbsart->turnierform(form.toStdString()));
        const std::string s = gesperrt(v), h = hinweise(v);
        QVERIFY2(s.empty() == frei, s.c_str());
        QVERIFY2(h.find("D 8.1.8") == std::string::npos, h.c_str());
        if (frei)
            return;
        QVERIFY2(h.empty(), h.c_str()); // steht schon in der Sperre
        // Eine eingetragene Genehmigung ändert daran nichts.
        bestaetigeGenehmigungWrZahl(v.turniere[0], "2027-01-10T09:00:00", "LTV-Sportwart, 09.01.2027", fassung.toStdString());
        QVERIFY(!gesperrt(v).empty());
    }

    // TSO D 8.1.9 (docs/wettbewerbsarten/formation.md): gerade Zahl, eine andere gerade nur mit Genehmigung.
    void wertungsrichterzahlFormation_data()
    {
        QTest::addColumn<QString>("fassung");
        QTest::addColumn<QString>("art");
        for (const auto &[f, a] : {std::pair{"2026", "Formation"}, std::pair{"2027", "Formation"}, std::pair{"2027", "Solo-Formation"}})
            QTest::addRow("%s %s", f, a) << f << a;
    }
    void wertungsrichterzahlFormation()
    {
        QFETCH(QString, fassung);
        QFETCH(QString, art);
        const std::string f = fassung.toStdString(), a = art.toStdString();
        QCOMPARE(gesperrt(mitGericht(f, a, "LT", 6)), std::string());
        for (const auto &[form, n] : {std::pair{"LT", 5}, std::pair{"LT", 7}, std::pair{"LT1", 7}, std::pair{"DM", 9}, std::pair{"DM", 11}}) {
            Veranstaltung v = mitGericht(f, a, form, n);
            QVERIFY2(!gesperrt(v).empty(), form);
            QVERIFY2(gesperrt(v).find("D 8.1.8") == std::string::npos, gesperrt(v).c_str());
            QVERIFY2(hinweise(v).empty(), hinweise(v).c_str());
            bestaetigeGenehmigungWrZahl(v.turniere[0], "2027-01-10T09:00:00", "LTV-Sportwart, 09.01.2027", f);
            QVERIFY2(!gesperrt(v).empty(), form);
        }
        for (const auto &[form, n] : {std::pair{"LT", 4}, std::pair{"LT", 8}, std::pair{"DM", 8}, std::pair{"LT1", 6}}) {
            Veranstaltung v = mitGericht(f, a, form, n);
            QVERIFY2(gesperrt(v).find("D 8.1.9") != std::string::npos, gesperrt(v).c_str());
            QVERIFY2(hinweise(v).empty(), hinweise(v).c_str());
            Turnier &t = v.turniere[0];
            bestaetigeGenehmigungWrZahl(t, "2027-01-10T09:00:00", "LTV-Sportwart, 09.01.2027", f);
            QCOMPARE(gesperrt(v), std::string());
            QVERIFY(t.ablauf.vermerke.back().text.find("D 8.1.9") != std::string::npos);
        }
        // Die Genehmigung gilt nur für die Zahl, für die sie erteilt ist.
        Veranstaltung v = mitGericht(f, a, "LT1", 6);
        bestaetigeGenehmigungWrZahl(v.turniere[0], "2027-01-10T09:00:00", "LTV-Sportwart, 09.01.2027", f);
        v.turniere[0].wertungsrichterIds.resize(4);
        QVERIFY(!gesperrt(v).empty());
        // Jazz/Modern/Contemporary ist ungerade geregelt.
        if (f == "2027") {
            QCOMPARE(gesperrt(mitGericht(f, "FormationJMC", "LT", 5)), std::string());
            QVERIFY(gesperrt(mitGericht(f, "FormationJMC", "LT", 3)).find("D 8.1.8") != std::string::npos);
        }
    }

    // Gesperrt wird bis zum Check-in und nur, solange nichts gewertet ist: Bis dahin lässt sich das Gericht ändern.
    void wertungsrichterzahlNachDerPruefung()
    {
        for (const auto &[art, form, vorher, n] : {std::tuple{"Einzel", "DM", 9, 7}, std::tuple{"Formation", "LT", 6, 5},
                                                   std::tuple{"Formation", "LT", 6, 4}, std::tuple{"Einzel", "OT", 5, 3}, std::tuple{"Einzel", "OT", 5, 2}}) {
            Veranstaltung v = mitGericht("2027", art, form, vorher);
            Turnier &t = v.turniere[0];
            beginneTurnier(t, "2027-01-10T09:00:00");
            QCOMPARE(t.ablauf.schritt, Ablaufschritt::Checkin);
            const std::string frei = gesperrt(v);
            QVERIFY2(frei.find("Wertungsrichter") == std::string::npos, frei.c_str());
            // Im Check-in geändert.
            t.wertungsrichterIds.resize(n);
            QVERIFY2(gesperrt(v).find("Wertungsrichter") != std::string::npos, gesperrt(v).c_str());
            QVERIFY(wrZahlHindernis(v, t, kontextVon(v)));
            if (n < 3)
                continue;
            // Mit angelegter Runde ohne Wertung zurück in die Prüfung: weiter gesperrt.
            t.runden.emplace_back();
            t.ablauf.schritt = Ablaufschritt::Pruefung;
            QVERIFY(!gesperrt(v).empty());
            // Vor der ersten Runde hält sie nicht mehr auf, steht aber im roten Kasten, und der Beginn wird einmal vermerkt.
            t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
            t.ablauf.runde = 0;
            QVERIFY(gesperrt(v).find("vorgesehen") == std::string::npos);
            const auto w = startwarnungen(v, t, kontextVon(v));
            QVERIFY(w.size() == 1 && w[0].schwere == Pruefhinweis::Schwere::Fehler && w[0].text.find("vorgesehen sind") != std::string::npos);
            // In der Wertung ohne ersten Zettel ebenso; ein Vermerk entsteht erst mit einer Wertung.
            t.ablauf.schritt = Ablaufschritt::Wertung;
            QCOMPARE(startwarnungen(v, t, kontextVon(v)).size(), std::size_t(1));
            const std::size_t bisher = t.ablauf.vermerke.size();
            vermerkeAbweichendeWrZahl(v, t, kontextVon(v), "2027-01-10T10:00:00");
            QCOMPARE(t.ablauf.vermerke.size(), bisher);
        }
    }

    // Der Vermerk nennt das Gericht der ersten Runde, einmal; auch die gerade Zahl und die Mindestzahl der WDSF.
    void vermerkZurWertungsrichterzahl()
    {
        for (const auto &[art, form, n, wort] :
             {std::tuple{"Einzel", "DM", 7, "vorgesehen sind 9"}, std::tuple{"Einzel", "OT", 4, "Gerade Zahl"}, std::tuple{"Einzel", "DM", 10, "Gerade Zahl"},
              std::tuple{"Einzel", "OT", 5, ""}, std::tuple{"Einzel", "BSW", 4, ""}, std::tuple{"Einzel", "WDSF WM", 5, "mindestens 7"},
              std::tuple{"Einzel", "WDSF World Open", 5, ""}}) {
            const bool wdsf = std::string(form).starts_with("WDSF");
            Veranstaltung v = mitGericht("2027", art, wdsf ? "OT" : form, n);
            Turnier &t = v.turniere[0];
            if (wdsf) {
                v.regelwerk.wdsf = "2027";
                t.zulassung = "WDSF";
                t.turnierform = form;
            }
            t.ablauf.schritt = Ablaufschritt::Wertung;
            t.runden.emplace_back();
            t.runden[0].erfassteZettel.push_back({});
            setzeWertungsrichter(t, t.wertungsrichterIds);
            t.runden[0].wertungsrichterIds = t.wertungsrichterIds;
            t.wertungsrichterIds.pop_back(); // später ausgefallen: zählt hier nicht
            for (int i = 0; i < 2; ++i)
                vermerkeAbweichendeWrZahl(v, t, kontextVon(v), "2027-01-10T10:00:00");
            const auto &l = t.ablauf.vermerke;
            QCOMPARE(l.size(), std::size_t(*wort ? 1 : 0));
            if (*wort)
                QVERIFY2(l[0].art == "Wertungsgericht" && l[0].text.find(wort) != std::string::npos, l[0].text.c_str());
        }
    }

    // Auch was vor dem Start nur eine Warnung ist, steht im Turnierbericht: zu viele Wertungsrichter und zwei aus einem
    // Landesverband, wo jeder aus einem anderen kommen muss (D 8.1.7, D 8.3.1). Befund BC-05 vom 2026-12-31.
    void vermerkZuWarnungenBeimGericht()
    {
        for (const auto &[form, n, gleicherLtv, wort] :
             {std::tuple{"OT", 7, false, "Erste Runde mit abweichender Zahl gewertet. Mehr Wertungsrichter (7)"}, std::tuple{"DM", 9, true, "D 8.3.1"},
              std::tuple{"DM", 9, false, ""}, std::tuple{"OT", 5, true, ""}}) {
            Veranstaltung v = mitGericht("2027", "Einzel", form, n);
            for (Wertungsrichter &w : v.wertungsrichter)
                w.verein.ltv = gleicherLtv && w.id == 2 ? "LTV 1" : "LTV " + std::to_string(w.id);
            Turnier &t = v.turniere[0];
            t.ablauf.schritt = Ablaufschritt::Wertung;
            t.runden.emplace_back();
            t.runden[0].erfassteZettel.push_back({});
            t.runden[0].wertungsrichterIds = t.wertungsrichterIds;
            for (int i = 0; i < 2; ++i)
                vermerkeAbweichendeWrZahl(v, t, kontextVon(v), "2027-01-10T10:00:00");
            const auto &l = t.ablauf.vermerke;
            QCOMPARE(l.size(), std::size_t(*wort ? 1 : 0));
            if (*wort)
                QVERIFY2(l[0].art == "Wertungsgericht" && l[0].text.find(wort) != std::string::npos, l[0].text.c_str());
        }
    }

    // Ein Verstoß gegen die Befangenheit in der ersten Runde bleibt im Turnierbericht, auch wenn der Wertungsrichter danach
    // ersetzt wird und das heutige Gericht passt. Befund BC-09 vom 2026-12-31.
    void befangenheitBleibtNachErsatzVermerkt()
    {
        for (const auto &[art, wort] : {std::pair{0, "Zwei Wertungsrichter aus Verein Gleich"}, std::pair{1, "tanzt am selben Tag aktiv"}, std::pair{2, ""}}) {
            Veranstaltung v = mitGericht("2027", "Einzel", "OT", 5);
            if (art == 0)
                v.wertungsrichter[0].verein.name = v.wertungsrichter[1].verein.name = v.starter[0].verein.name = "Verein Gleich";
            else if (art == 1)
                v.starter[0].partner = {"WR", "B", "", ""};
            Turnier &t = v.turniere[0];
            t.ablauf.schritt = Ablaufschritt::Wertung;
            t.ablauf.runde = 0;
            t.runden.emplace_back();
            t.runden[0].erfassteZettel.push_back({});
            t.runden[0].wertungsrichterIds = t.wertungsrichterIds;
            QCOMPARE(abschlusslageImTurnier(v, t, {}).wertungsgerichtFehler.size(), std::size_t(*wort ? 1 : 0));
            for (int i = 0; i < 2; ++i)
                vermerkeAbweichendeWrZahl(v, t, kontextVon(v), "2027-01-10T10:00:00");
            QVERIFY(setzeErsatzwertungsrichter(t, 2, 9));
            QVERIFY(abschlusslageImTurnier(v, t, {}).wertungsgerichtFehler.empty());
            const auto &l = t.ablauf.vermerke;
            QCOMPARE(l.size(), std::size_t(*wort ? 1 : 0));
            if (*wort)
                QVERIFY2(l[0].art == "Wertungsgericht" && l[0].text.find(wort) != std::string::npos, l[0].text.c_str());
        }
    }

    // Weiterwerten nach einem Ausfall ist erlaubt: Die gerade Zahl ist am Turnierende ein Hinweis, der den Ausfall nennt, kein
    // offener Punkt. War das Gericht von Anfang an falsch, bleibt es ein Fehler. Befund TL-3 vom 2026-12-31.
    void vermerkterAusfallIstAmEndeKeinFehler()
    {
        for (const int n : {5, 6}) {
            Veranstaltung v = mitGericht("2027", "Einzel", "OT", n);
            Turnier &t = v.turniere[0];
            QVERIFY(legeErsteRundeAn(t, false));
            kreuze(t, 0, 6);
            t.ablauf.runde = 0;
            t.ablauf.zustand = Ablaufzustand::Laeuft;
            t.ablauf.schritt = Ablaufschritt::Wertung;
            QVERIFY(nimmWertungsrichterHeraus(t, 3));
            if (n == 6)
                QVERIFY(nimmWertungsrichterHeraus(t, 4));
            t.ablauf.schritt = Ablaufschritt::Turnierende;
            const Abschlusslage l = abschlusslageImTurnier(v, t, kontextVon(v).abschluss);
            const auto h = schrittHinweise(v, t, kontextVon(v), "2027-01-10T18:00:00");
            QCOMPARE(l.wertungsgerichtFehler.size(), std::size_t(n == 6 ? 1 : 0));
            QCOMPARE(l.wertungsgerichtHinweise.size(), std::size_t(n == 6 ? 0 : 1));
            QCOMPARE(enthaelt(h, "Gerade Zahl von Wertungsrichtern (4)"), n == 5);
            QCOMPARE(enthaelt(h, "Ausfall (Wertungsrichter C)"), n == 5);
            for (const Abschlusspunkt &p : offeneAbschlusspunkte(l))
                QVERIFY2(n == 6 || p.text.find("Gerade Zahl") == std::string::npos, p.text.c_str());
        }
    }

    // D 8.1.4.1: beim Internationalen Turnier mindestens zwei ausländische Wertungsrichter. Befund BC-06 vom 2026-12-31.
    void auslaendischeWertungsrichter()
    {
        for (const char *fassung : {"2026", "2027"})
            for (const auto &[form, nationen, wort] :
                 {std::tuple{"IT", std::vector<const char *>{"GER", "GER", "GER", "Deutschland", "deu"}, "Ausländische Wertungsrichter: 0, vorgeschrieben sind mindestens 2"},
                  std::tuple{"IT", std::vector<const char *>{"GER", "GER", "GER", "GER", "AUT"}, "Ausländische Wertungsrichter: 1"},
                  std::tuple{"IT", std::vector<const char *>{"GER", "GER", "GER", "ITA", "AUT"}, ""},
                  std::tuple{"IT", std::vector<const char *>{"GER", "GER", "GER", "AUT", ""}, "Ohne Angabe der Nation: E."},
                  std::tuple{"OT", std::vector<const char *>{"GER", "GER", "GER", "GER", "GER"}, ""}}) {
                Veranstaltung v = mitGericht(fassung, "Einzel", form, 5);
                for (std::size_t i = 0; i < nationen.size(); ++i)
                    v.wertungsrichter[i].verein.nation = nationen[i];
                const std::string h = hinweise(v);
                QVERIFY2(*wort ? h.find(wort) != std::string::npos : h.find("Ausländische") == std::string::npos, h.c_str());
                QVERIFY2(h.find("F Ausländische") == std::string::npos, h.c_str());
            }
        Veranstaltung v = mitGericht("2027", "Einzel", "IT", 5);
        v.wertungsrichter[0].verein.ltv = "TBW"; // ein Landesverband ohne Nation ist im Inland
        QVERIFY2(hinweise(v).find("Ohne Angabe der Nation: B, C, D, E.") != std::string::npos, hinweise(v).c_str());
    }

    // Auslandsanteil (D 8.1.4.1) und Landesverbände (D 8.3.1) nach einem Ersatz: Rückfrage und Vermerk, aber nur, wenn erst der
    // Ersatz es auslöst; vor und nach Turnierbeginn. Befunde R2-BC-3 und R2-BC-4.
    void ersatzGegenLandesverbandUndAuslandsanteil()
    {
        for (const bool begonnen : {false, true}) {
            Veranstaltung v = mitGericht("2027", "Einzel", "IT", 5);
            const char *nationen[] = {"GER", "GER", "GER", "ITA", "AUT"};
            for (std::size_t i = 0; i < v.wertungsrichter.size(); ++i)
                v.wertungsrichter[i].verein.nation = i < 5 ? nationen[i] : i == 6 ? "FRA" : "GER";
            Turnier &t = v.turniere[0];
            if (begonnen) {
                QVERIFY(legeErsteRundeAn(t, false));
                t.ablauf.zustand = Ablaufzustand::Laeuft;
                t.ablauf.runde = 0;
            }
            const auto l = verstoesseNachErsatz(v, t, kontextVon(v), 5, 6);
            QCOMPARE(l.size(), std::size_t(1));
            QVERIFY2(l[0].find("Ausländische Wertungsrichter: 1, vorgeschrieben sind mindestens 2 (TSO D 8.1.4.1)") != std::string::npos, l[0].c_str());
            QVERIFY(verstoesseNachErsatz(v, t, kontextVon(v), 5, 7).empty()); // Ausland für Ausland
            QVERIFY(verstoesseNachErsatz(v, t, kontextVon(v), 1, 6).empty());
            QVERIFY(setzeErsatzwertungsrichter(t, 5, 6));
            QVERIFY(verstoesseNachErsatz(v, t, kontextVon(v), 1, 8).empty()); // fehlte schon vorher: nicht noch einmal fragen
        }
        Veranstaltung v = mitGericht("2027", "Einzel", "DM", 7);
        const char *ltv[] = {"TBW", "LTVB", "HTV", "TNW", "NTV", "SLT", "TRP", "TBW", "TSH"};
        for (std::size_t i = 0; i < 9; ++i)
            v.wertungsrichter[i].verein.ltv = ltv[i];
        const auto l = verstoesseNachErsatz(v, v.turniere[0], kontextVon(v), 2, 8);
        QCOMPARE(l.size(), std::size_t(1));
        QVERIFY2(l[0].find("A, H kommen alle aus dem Landesverband TBW") != std::string::npos, l[0].c_str());
        QVERIFY(verstoesseNachErsatz(v, v.turniere[0], kontextVon(v), 2, 9).empty());
    }

    // Auch ohne Ersatz steht der fehlende Auslandsanteil der ersten Runde im Turnierbericht, wie der Landesverband. Befund R2-BC-4.
    void auslandsanteilImTurnierbericht()
    {
        Veranstaltung v = mitGericht("2027", "Einzel", "IT", 5);
        for (Wertungsrichter &w : v.wertungsrichter)
            w.verein.nation = "GER";
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 6);
        vermerkeAbweichendeWrZahl(v, t, kontextVon(v), "2027-01-10T10:00:00");
        QCOMPARE(t.ablauf.vermerke.size(), std::size_t(1));
        QVERIFY(t.ablauf.vermerke[0].text.find("Ausländische Wertungsrichter: 0") != std::string::npos);
    }

    // D 11.10: Verschiedene Nummern sind verschiedene Menschen, auch bei gleichem Namen. Befund R3-GV-1.
    void namensvetterTanzt()
    {
        for (const auto &[wr, paar, tanzt] : {std::tuple{"DE1", "DE2", false}, std::tuple{"DE1", "DE1", true}, std::tuple{"", "DE2", true},
                                              std::tuple{"DE1", "", true}}) {
            Veranstaltung v = mitGericht("2027", "Einzel", "OT", 5);
            v.wertungsrichter[0].verbandsId = wr;
            v.starter[0].partner = {"WR", "A", paar, ""};
            QCOMPARE(hinweise(v).find("Wertungsrichter A tanzt") != std::string::npos, tanzt);
            // Tanzen beide Namensvettern, zählt der mit der passenden Nummer.
            v.starter[1].partner = {"WR", "A", "DE1", ""};
            QVERIFY(hinweise(v).find("Wertungsrichter A tanzt") != std::string::npos);
        }
    }

    // D 11.10: Gleiche Nummer ist derselbe Mensch, auch wenn der Name anders geschrieben ist. Befund R4-BC-3.
    void gleicheNummerAndererName()
    {
        const auto tanzt = [](const char *wrDtv, const char *wrWdsf, const char *paarDtv, const char *paarWdsf) {
            Veranstaltung v = mitGericht("2027", "Einzel", "OT", 5);
            v.wertungsrichter[0].name = "Hans-Peter Muster";
            v.wertungsrichter[0].verbandsId = wrDtv;
            v.wertungsrichter[0].wdsfId = wrWdsf;
            v.starter[0].partner = {"Hans Peter", "Muster", paarDtv, paarWdsf};
            return hinweise(v).find("Wertungsrichter A tanzt") != std::string::npos;
        };
        QVERIFY(tanzt("DE100000050", "", "DE100000050", ""));
        QVERIFY(tanzt("", "10000050", "", "10000050"));
        QVERIFY(!tanzt("DE100000050", "", "DE100000051", ""));
        QVERIFY(!tanzt("", "", "", "")); // keine Nummer ist keine gleiche Nummer
        QVERIFY(!tanzt("DE100000050", "", "", "10000050"));
        // Zwei Wertungsrichter gleichen Namens: Genannt wird nur, wer die Nummer des Aktiven trägt.
        Veranstaltung v = mitGericht("2027", "Einzel", "OT", 5);
        v.wertungsrichter[0].name = v.wertungsrichter[1].name = "Hans-Peter Muster";
        v.wertungsrichter[0].verbandsId = "DE100000050";
        v.wertungsrichter[1].verbandsId = "DE100000051";
        v.starter[0].partner = {"Hans Peter", "Muster", "DE100000050", ""};
        QVERIFY(hinweise(v).find("Wertungsrichter A tanzt") != std::string::npos);
        QVERIFY(hinweise(v).find("Wertungsrichter B tanzt") == std::string::npos);
    }

    // Erkennt die Mehrheit Lift, ist die Disqualifikation Pflicht (F I 6.7.2): Bleibt sie aus, steht das in der Abschlussliste
    // und nach „Trotzdem abschließen“ im Turnierbericht. Befund BC3-2.
    void liftMehrheitOhneDisqualifikation()
    {
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        plaetze(t, 0);
        const auto offen = [&] { return enthaelt(offenePunkteImTurnier(v, t, {}), "Nr. 100: Die Mehrheit der Wertungsrichter erkannte Lift"); };
        t.runden[0].lifts = {{100, "LW", 1}, {100, "LW", 2}};
        QVERIFY(!offen());
        t.runden[0].lifts.push_back({100, "LW", 3});
        QVERIFY(offen());
        Turnier trotzdem = t;
        QVERIFY(schliesseTurnierTrotzdemAb(trotzdem, "2027-01-10T18:00:00", "erfunden", offenePunkteImTurnier(v, t, {})));
        QVERIFY(trotzdem.ablauf.vermerke.back().text.find("Nr. 100: Die Mehrheit") != std::string::npos);
        t.runden[0].ausfaelle.push_back({100, 0, Ausfallart::Disqualifikation, false, "Lift"});
        QVERIFY(!offen());
    }

    // Dasselbe in der Vorrunde: Die Pflicht gilt in jeder Runde. Hinweis vor dem Anlegen der nächsten Runde und offener
    // Punkt am Turnierende; die Kreuze bleiben (Annahme F6). Befund R5-BC-1.
    void liftMehrheitInDerVorrunde()
    {
        Veranstaltung v = veranstaltung(12);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 6);
        t.ablauf.runde = 0;
        t.ablauf.schritt = Ablaufschritt::Qualifikation;
        const auto offen = [&] { return enthaelt(offenePunkteImTurnier(v, t, {}), "Nr. 100: Die Mehrheit der Wertungsrichter erkannte Lift"); };
        const auto hinweis = [&] { return enthaelt(schrittHinweise(v, t, kontextVon(v), {}), "Nr. 100, LW: Mehrheit der Wertungsrichter erkennt Lift"); };
        const auto vorher = qualifizierte(t, 0, regelnDesTurniers(v, t));
        // Zwei von fünf, ein Lift in einem anderen Tanz und einer von außerhalb des Gerichts: keine Mehrheit.
        t.runden[0].lifts = {{100, "LW", 1}, {100, "LW", 2}, {100, "TG", 3}, {100, "LW", 99}};
        QVERIFY(!offen() && !hinweis());
        t.runden[0].lifts.push_back({100, "LW", 3});
        QVERIFY(offen());
        QVERIFY(hinweis());
        QCOMPARE(qualifizierte(t, 0, regelnDesTurniers(v, t)), vorher);
        t.runden[0].ausfaelle.push_back({100, 0, Ausfallart::Disqualifikation, false, "Lift"});
        QVERIFY(!offen() && !hinweis());
    }

    // Getanzt und gewertet: Die Auslosung bleibt, auch wenn man zurückblättert. Befund R5-TL-1.
    void gewerteteRundeBehaeltAuslosung()
    {
        Veranstaltung v = veranstaltung(12);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        Runde &r = t.runden[0];
        QVERIFY(!auslosungSteht(r)); // noch nichts gelost
        auslosen(r, static_cast<int>(r.wertungen.size()));
        QVERIFY(!auslosungSteht(r)); // gelost, noch nicht getanzt: neu losen bleibt möglich
        kreuze(t, 0, 6);
        QVERIFY(auslosungSteht(r));
    }

    // Turnierleiter und Beisitzer dürfen dieselbe Person sein (TSO D 4.4): kein Hinweis vor dem Start, kein offener
    // Punkt, der Abschluss nennt es als erledigt. Rückmeldung aus der Praxis vom 2027-01-01, nimmt UX-1 vom 2026-12-31 zurück.
    void leitungInEinerPerson()
    {
        Veranstaltung v = mitGericht("2027", "Einzel", "OT", 5);
        Turnier &t = v.turniere[0];
        const auto hinweis = [&] {
            for (const Starthinweis &h : starthinweise(v, t, kontextVon(v)))
                if (h.thema == Startthema::Turnierleitung)
                    return true;
            return false;
        };
        const auto offen = [&] {
            for (const Abschlusspunkt &p : offeneAbschlusspunkte(abschlusslageImTurnier(v, t, {})))
                if (p.aktion == Abschlussaktion::Turnierleitung)
                    return true;
            return false;
        };
        const auto erledigt = [&](const char *text) { return enthaelt(erledigteAbschlusspunkte(abschlusslageImTurnier(v, t, {})), text); };
        const char *const zugleich = "Turnierleiter ist zugleich Beisitzer (TSO D 4.4)", *const benannt = "Beisitzer benannt";
        QVERIFY(!hinweis() && !offen() && erledigt(benannt) && !erledigt(zugleich));
        t.rollen.beisitzerIds = {1};
        QVERIFY(!hinweis());
        QVERIFY(!offen());
        QVERIFY(erledigt(zugleich) && !erledigt(benannt));
        t.rollen.beisitzerIds = {1, 2}; // ein zweiter ist da
        QVERIFY(!hinweis() && !offen() && erledigt(benannt) && !erledigt(zugleich));
        t.rollen.beisitzerIds.clear(); // gar keiner benannt: das bleibt ein Hinweis und ein offener Punkt
        QVERIFY(hinweis() && offen());
    }

    // Unter drei geht es auch nach dem Check-in nicht weiter, solange nichts gewertet ist.
    void unterDreiNachDemCheckin()
    {
        Veranstaltung v = mitGericht("2027", "Einzel", "DM", 9);
        Turnier &t = v.turniere[0];
        t.runden.emplace_back();
        t.runden[0].taenze = t.taenze;
        t.wertungsrichterIds.resize(2);
        t.ablauf.runde = 0;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        for (const Ablaufschritt s : {Ablaufschritt::Rundenermittlung, Ablaufschritt::Wertung}) {
            t.ablauf.schritt = s;
            QCOMPARE(gesperrt(v), std::string("Es braucht mindestens drei Wertungsrichter."));
        }
        t.runden[0].erfassteZettel.push_back({});
        QVERIFY(gesperrt(v) != "Es braucht mindestens drei Wertungsrichter.");
    }

    // Ein Turnier, in dem schon gewertet ist, bleibt nach dem Update nicht hängen.
    void wertungsrichterzahlImBestand()
    {
        for (const auto &[art, form, n] : {std::tuple{"Einzel", "DM", 7}, std::tuple{"Formation", "LT", 5}, std::tuple{"Formation", "LT", 4},
                                           std::tuple{"Einzel", "OT", 3}}) {
            Veranstaltung v = mitGericht("2027", art, form, n);
            Turnier &t = v.turniere[0];
            QVERIFY(!gesperrt(v).empty());
            t.ablauf.zustand = Ablaufzustand::Laeuft;
            t.runden.emplace_back();
            t.runden.back().beendet = "2027-01-10T10:00:00";
            t.runden.back().erfassteZettel = {1};
            QVERIFY(wertungsgerichtGesperrt(t));
            QCOMPARE(gesperrt(v), std::string());
            QVERIFY2(hinweise(v).find("F Wertungsgericht: ") == 0, hinweise(v).c_str());
            QCOMPARE(startwarnungen(v, t, kontextVon(v)).front().schwere, Pruefhinweis::Schwere::Fehler);
            // Ein Ersatz ändert die Zahl nicht und fragt deshalb nicht danach; am Ende hält sie nicht auf.
            QVERIFY(verstoesseNachErsatz(v, t, kontextVon(v), 1, 14).empty());
            QVERIFY(abschlusslageImTurnier(v, t, {}).wertungsgerichtFehler.empty());
        }
        // Genehmigung aus einer Datei ohne Zahl: Für drei beim Offenen Turnier gilt sie weiter, für eine ungerade
        // Zahl bei Formationen und bei der DM befreit sie nicht (zwei gleich große Gruppen, D 8.1.9; D 8.1.1).
        for (const auto &[art, form, n, frei] : {std::tuple{"Einzel", "OT", 3, true}, std::tuple{"Formation", "LT", 5, false},
                                                 std::tuple{"Formation", "LT", 4, false}, std::tuple{"Einzel", "DM", 7, false}}) {
            Veranstaltung v = mitGericht("2027", art, form, n);
            v.turniere[0].ablauf.abweichungGenehmigt = true;
            v.turniere[0].ablauf.genehmigungDurch = "LTV-Sportwart, 09.01.2027";
            QVERIFY2(gesperrt(v).empty() == frei, form);
        }
    }

    // WDSF: TSO D 11.10 gilt nicht; es bleibt ein Hinweis auf die Befangenheit (Rules C.4.5).
    void wertungsrichterTanztBeiWdsf()
    {
        Veranstaltung v = mitGericht("2027", "Einzel", "OT", 5);
        v.regelwerk.wdsf = "2027";
        v.starter[0].partner = {"WR", "A", "", ""};
        Turnier &t = v.turniere[0];
        QVERIFY(hinweise(v).find("F Wertungsgericht: Wertungsrichter A tanzt") == 0);
        t.zulassung = "WDSF";
        t.turnierform = "WDSF Open";
        const std::string h = hinweise(v);
        QVERIFY2(h.find("TSO") == std::string::npos && h.find("H Wertungsrichter A tanzt") == 0, h.c_str());
        QVERIFY2(h.find("C.4.5") != std::string::npos, h.c_str());
        QVERIFY(abschlusslageImTurnier(v, t, {}).wertungsgerichtFehler.empty());
        // Wertet dieselbe Person am selben Tag ein DTV-Turnier, gilt D 11.10 dort weiter.
        Turnier dtv = t;
        dtv.id = 2;
        dtv.zulassung.clear();
        dtv.turnierform = "OT";
        dtv.meldungen.clear();
        v.turniere.push_back(dtv);
        const auto l = pruefeWertungsgericht(wertungsgerichtslage(v, v.turniere[1], 5));
        QVERIFY(l.size() == 1 && l[0].schwere == Pruefhinweis::Schwere::Fehler && l[0].text.find("D 11.10") != std::string::npos);
    }

    // Verstöße des Wertungsgerichts im Klartext: vor dem Einsetzen und am Turnierende.
    void verstossImWertungsgerichtImKlartext()
    {
        Veranstaltung v = veranstaltung(4);
        Turnier &t = v.turniere[0];
        for (int id : {6, 7}) {
            Wertungsrichter w = v.wertungsrichter[id == 6 ? 0 : 1];
            w.id = id;
            w.kennung = wrKennung(id - 1);
            w.verein.name = id == 6 ? "TSC Erfunden 1" : "Verein 9";
            v.wertungsrichter.push_back(w);
        }
        v.wertungsrichter[0].verein.name = "TSC Erfunden 1";
        QVERIFY(verstoesseNachErsatz(v, t, {}, 3, 7).empty());
        QVERIFY(verstoesseNachErsatz(v, t, {}, 9, 7).empty()); // Ersatz nicht möglich
        const auto l = verstoesseNachErsatz(v, t, {}, 3, 6);
        QCOMPARE(l.size(), size_t(1));
        QVERIFY(l[0].find("Wertungsgericht: Zwei Wertungsrichter aus TSC Erfunden 1") == 0 && l[0].find("D 8.3.3") != std::string::npos);
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 2, 3, 4, 5})); // nur geprüft

        QVERIFY(setzeErsatzwertungsrichter(t, 3, 6));
        QVERIFY(legeErsteRundeAn(t, false));
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        t.ablauf.runde = 0;
        // Ohne gewertete Runde wäre das Gericht noch zu ändern, danach nicht mehr.
        QVERIFY(weiterHindernis(v, t, {}).text.find("erst korrigieren") != std::string::npos);
        plaetze(t, 0);
        const Hindernis h = weiterHindernis(v, t, {});
        QCOMPARE(h.art, Hindernisart::Blockiert);
        QVERIFY(h.text.find("nicht mehr korrigierbar") != std::string::npos && h.text.find("erst korrigieren") == std::string::npos);
        const auto offen = offenePunkteImTurnier(v, t, {});
        QVERIFY(std::count(offen.begin(), offen.end(), l[0]) == 1);
        QVERIFY(schliesseTurnierTrotzdemAb(t, "2026-12-19T16:00:00", "geklärt", offen));
        QVERIFY(t.ablauf.vermerke.back().text.find(l[0]) != std::string::npos); // derselbe Text im Turnierbericht
    }

    // Eingabefehler der Endrunde nennen den Wertungsrichter mit Kennung, nicht mit Spaltennummer.
    void eingabefehlerMitKennung()
    {
        Veranstaltung v = veranstaltung(4);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        plaetze(t, 0);
        t.runden[0].wertungen[1][0][2] = 2;
        const Abschlusslage l = abschlusslageImTurnier(v, t, {});
        QCOMPARE(l.runden[0].pruefhinweise.size(), size_t(1));
        QVERIFY2(l.runden[0].pruefhinweise[0].find("Zettel C, TG") == 0, l.runden[0].pruefhinweise[0].c_str());
    }

    // Pausenhinweis mit ansagbarer Uhrzeit, auch über Mitternacht; vorgeschriebener Schnitt ohne Teilerhinweis.
    void pausenhinweisMitUhrzeit()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 6);
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        t.ablauf.runde = 1;
        t.runden[0].beendet = "2026-12-19T23:55:10";
        QVERIFY(!pausenvorgabe(t, 0, regelnDesTurniers(v, t)).pflicht);
        const int pause = pausenvorgabe(t, 0, regelnDesTurniers(v, t)).minuten;
        QVERIFY(pause >= 5 && pause < 60);
        const std::string uhr = std::string("Empfohlen ab 00:") + std::string(pause - 5 < 10 ? "0" : "") + std::to_string(pause - 5) + " Uhr";
        auto h = schrittHinweise(v, t, {}, "2026-12-19T23:56:00");
        QVERIFY(std::any_of(h.begin(), h.end(), [&](const std::string &x) { return x.find(uhr) != std::string::npos; }));
        h = schrittHinweise(v, t, {}, "2026-12-20T01:00:00");
        QVERIFY(std::none_of(h.begin(), h.end(), [](const std::string &x) { return x.find("Frühestens") != std::string::npos || x.find("Empfohlen") != std::string::npos; }));
    }

    // F7a: Zuständigkeit bei Gleichstand um Platz 1 je Fassung.
    // Stichrunde um Platz 1 (Anhang 2 Regel 11, F7a) und zur Meisterschaft (F I 6.5.6).
    // Prüfrunde 2026-12-31, SK-1: Teilt sich ein Disqualifizierter seinen Platz mit anderen, behalten diese den besseren Platz.
    // Sein Platz am Ende des geteilten Bereichs bleibt frei (TSO C 19.1), wie in den Kreuzrunden.
    void gleichstandMitDisqualifiziertem()
    {
        Veranstaltung v = veranstaltung(3);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        plaetze(t, 0);
        const auto gleich = [&](std::size_t a, std::size_t b) { // Startnummern-Indizes, auch Regel 11 trennt sie nicht
            Runde &r = t.runden[0];
            const int p = static_cast<int>(std::min(a, b)) + 1;
            for (std::size_t d = 0; d < 2; ++d)
                for (std::size_t j = 0; j < 5; ++j) {
                    const bool vorn = (d * 5 + j) % 2 == 0;
                    r.wertungen[d][a][j] = vorn ? p : p + 1;
                    r.wertungen[d][b][j] = vorn ? p + 1 : p;
                }
        };
        const auto platz = [](const Gesamtergebnis &g, int nr) {
            for (const Ergebniszeile &z : g.zeilen)
                if (z.startnummer == nr)
                    return z.platz;
            return Platzbereich{-1, -1};
        };
        const auto disqualifiziert = [&](Turnier k, int nr) {
            k.runden[0].ausfaelle.push_back({nr, 2, Ausfallart::Disqualifikation, {}, "erfunden"}); // nach dem letzten Tanz
            return k;
        };
        // 100 und 101 auf 1.–2.: Wer übrig ist, ist Erster.
        gleich(0, 1);
        QCOMPARE(platz(gesamtergebnisImTurnier(t), 100), (Platzbereich{1, 2}));
        Gesamtergebnis g = gesamtergebnisImTurnier(disqualifiziert(t, 100));
        QVERIFY(platz(g, 100).ohnePlatz());
        QCOMPARE(platz(g, 101), (Platzbereich{1, 1}));
        QCOMPARE(platz(g, 102), (Platzbereich{3, 3}));

        // Mit getanzter Stichrunde: 101 gewinnt.
        std::string f;
        QVERIFY(legeStichrundeAn(t, stichrundeUmPlatzEins(t, tso("2027")), "2027-03-01T20:00:00", "Veranstalter", tso("2027"), &f));
        for (auto &tanz : t.stichrunden[0].wertungen) {
            std::fill(tanz[0].begin(), tanz[0].end(), 2);
            std::fill(tanz[1].begin(), tanz[1].end(), 1);
        }
        QCOMPARE(platz(gesamtergebnisImTurnier(t), 101), (Platzbereich{1, 1}));
        const Turnier verlierer = disqualifiziert(t, 100), sieger = disqualifiziert(t, 101);
        g = gesamtergebnisImTurnier(verlierer); // danach der Verlierer disqualifiziert: 101 bleibt Erster
        QCOMPARE(platz(g, 101), (Platzbereich{1, 1}));
        QVERIFY(!stichrundeUeberholt(verlierer, verlierer.stichrunden[0]));
        g = gesamtergebnisImTurnier(sieger); // danach die Siegerin: 100 bleibt Zweiter, Platz 1 frei
        QCOMPARE(platz(g, 100), (Platzbereich{2, 2}));

        // Zwei auf 2.–3., einer disqualifiziert: Der andere ist Zweiter.
        t.stichrunden.clear();
        plaetze(t, 0);
        gleich(1, 2);
        QCOMPARE(platz(gesamtergebnisImTurnier(t), 102), (Platzbereich{2, 3}));
        g = gesamtergebnisImTurnier(disqualifiziert(t, 101));
        QCOMPARE(platz(g, 100), (Platzbereich{1, 1}));
        QCOMPARE(platz(g, 102), (Platzbereich{2, 2}));
    }

    void stichrundenImTurnier()
    {
        Veranstaltung v = veranstaltung(3);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        Runde &r = t.runden[0];
        QCOMPARE(r.art, Rundenart::Endrunde);
        plaetze(t, 0);
        // Nr. 100 und 101 wechseln sich auf 1 und 2 ab: auch Regel 11 trennt sie nicht.
        for (size_t d = 0; d < 2; ++d)
            for (size_t j = 0; j < 5; ++j) {
                const bool a = (d * 5 + j) % 2 == 0;
                r.wertungen[d][0][j] = a ? 1 : 2;
                r.wertungen[d][1][j] = a ? 2 : 1;
            }
        Gesamtergebnis g = gesamtergebnisImTurnier(t);
        QCOMPARE(g.zeilen[0].platz, (Platzbereich{1, 2}));

        // WDSF: keine Stichrunde vorgesehen.
        if (const Regelwerk *w = findeRegelwerk(Verband::WDSF, neuesteFassung(Verband::WDSF))) {
            const Stichrundenanlass aw = stichrundeUmPlatzEins(t, *w);
            QVERIFY(!aw.moeglich);
            QVERIFY(aw.grund.find("keine Stichrunde") != std::string::npos);
            QVERIFY(gleichstandPlatzEinsHinweis(*w).find("keine Stichrunde") != std::string::npos);
        }
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, tso("2027"));
        QVERIFY(a.moeglich);
        QCOMPARE(a.startnummern, (std::vector<int>{100, 101}));
        QCOMPARE(a.platz, (Platzbereich{1, 2}));
        QCOMPARE(zustaendigFuerPlatzEins(tso("2027")), std::string("Veranstalter"));
        QCOMPARE(zustaendigFuerPlatzEins(tso("2026")), std::string("Turnierleiter"));
        std::string fehler;
        QVERIFY(!legeStichrundeAn(t, a, "2027-03-01T20:00:00", "", tso("2027"), &fehler));
        QVERIFY(fehler.find("Veranstalter") != std::string::npos);
        QVERIFY(legeStichrundeAn(t, a, "2027-03-01T20:00:00", "Veranstalter", tso("2027"), &fehler));
        QCOMPARE(t.stichrunden.size(), size_t(1));
        QVERIFY(t.ablauf.vermerke.back().text.find("Anhang 2 Regel 11") != std::string::npos);
        QVERIFY(!stichrundeUmPlatzEins(t, tso("2027")).moeglich); // schon angesetzt
        Stichrunde &s = t.stichrunden[0];
        QCOMPARE(s.taenze, t.taenze);
        QCOMPARE(s.wertungen.size(), size_t(2));
        // Noch ohne Wertung: Platz bleibt geteilt, die Stichrunde ist offen.
        QVERIFY(!stichrundeUnvollstaendig(t, s, tso("2027")).empty());
        QCOMPARE(gesamtergebnisImTurnier(t).zeilen[0].platz, (Platzbereich{1, 2}));
        // Doppelte Plätze werden abgewiesen.
        for (auto &tanz : s.wertungen)
            for (auto &x : tanz[0])
                x = 1;
        for (auto &tanz : s.wertungen)
            for (auto &x : tanz[1])
                x = 1;
        QVERIFY(!werteStichrundeImTurnier(t, s, tso("2027")).fehler.empty());
        // Endergebnis vor der Stichrunde abgegeben (docs/anforderungen-dtv.md 1.6.2)
        QVERIFY(!erneuterUploadNoetig(t, tso("2027"))); // noch nichts abgegeben
        t.ablauf.esvStichrunden = ausgewerteteStichrunden(t, tso("2027"));
        QCOMPARE(t.ablauf.esvStichrunden, 0);
        QVERIFY(!erneuterUploadNoetig(t, tso("2027")));
        // Nr. 101 gewinnt die Stichrunde: nur Platz 1 und 2 ändern sich.
        for (auto &tanz : s.wertungen)
            for (auto &x : tanz[0])
                x = 2;
        QVERIFY(stichrundeUnvollstaendig(t, s, tso("2027")).empty());
        QVERIFY(erneuterUploadNoetig(t, tso("2027")));
        t.ablauf.esvStichrunden = 1; // noch einmal hochgeladen
        QVERIFY(!erneuterUploadNoetig(t, tso("2027")));
        g = gesamtergebnisImTurnier(t);
        QCOMPARE(g.zeilen[0].startnummer, 101);
        QCOMPARE(g.zeilen[0].platz, (Platzbereich{1, 1}));
        QVERIFY(g.zeilen[0].nachStichrunde);
        QCOMPARE(g.zeilen[0].geschlagen, 2);
        QCOMPARE(g.zeilen[1].startnummer, 100);
        QCOMPARE(g.zeilen[1].platz, (Platzbereich{2, 2}));
        QCOMPARE(g.zeilen[2].platz, (Platzbereich{3, 3}));
        QVERIFY(!g.zeilen[2].nachStichrunde);
        QVERIFY(gesamtergebnisOhneStichrunden(t).zeilen[0].platz == (Platzbereich{1, 2}));
        QVERIFY(stichrundenText(t, s, tso("2027")).find("1. Nr. 101, 2. Nr. 100") != std::string::npos);
        // Korrektur der Endrunde: jetzt stehen Nr. 100 und 102 gleich. Die getanzte
        // Stichrunde (100 gegen 101) darf darüber nichts entscheiden.
        {
            Turnier k = t;
            for (auto &tanz : k.runden[0].wertungen)
                std::swap(tanz[1], tanz[2]);
            const Gesamtergebnis neu = gesamtergebnisImTurnier(k);
            QCOMPARE(neu.zeilen[0].platz, (Platzbereich{1, 2}));
            QCOMPARE(neu.zeilen[1].platz, (Platzbereich{1, 2}));
            QVERIFY(!neu.zeilen[0].nachStichrunde && !neu.zeilen[1].nachStichrunde);
            QVERIFY(stichrundeUeberholt(k, k.stichrunden[0]) && !stichrundeUeberholt(t, t.stichrunden[0]));
            QVERIFY(stichrundenText(k, k.stichrunden[0], tso("2027")).empty());
            QVERIFY(stichrundeUnvollstaendig(k, k.stichrunden[0], tso("2027")).find("passt nicht mehr") != std::string::npos);
            QVERIFY(!stichrundeUmPlatzEins(k, tso("2027")).moeglich);
            QVERIFY(entferneStichrunde(k, 0, "2027-03-01T20:05:00", "Test"));
            QCOMPARE(stichrundeUmPlatzEins(k, tso("2027")).startnummern, (std::vector<int>{100, 102}));
        }
        // Gleichstand auch in der Stichrunde: der Platz bleibt geteilt.
        for (size_t d = 0; d < 2; ++d)
            for (size_t j = 0; j < 5; ++j) {
                const bool x = (d * 5 + j) % 2 == 0;
                s.wertungen[d][0][j] = x ? 1 : 2;
                s.wertungen[d][1][j] = x ? 2 : 1;
            }
        g = gesamtergebnisImTurnier(t);
        QCOMPARE(g.zeilen[0].platz, (Platzbereich{1, 2}));
        QVERIFY(stichrundenText(t, s, tso("2027")).find("geteilt") != std::string::npos);
        // Meisterschafts-Stichrunde ändert keine Plätze (6.5.6.4).
        s.zweck = Stichrundenzweck::Meisterschaft;
        for (auto &tanz : s.wertungen)
            for (auto &x : tanz[0])
                x = 2;
        for (auto &tanz : s.wertungen)
            for (auto &x : tanz[1])
                x = 1;
        QCOMPARE(gesamtergebnisImTurnier(t).zeilen[0].platz, (Platzbereich{1, 2}));
        QVERIFY(stichrundenText(t, s, tso("2027")).find("Berechtigt") != std::string::npos);
        QVERIFY(entferneStichrunde(t, 0, "2027-03-01T20:10:00", "Test"));
        QVERIFY(t.stichrunden.empty());
    }

    // F I 6.5.6.1: Pflicht ist die Stichrunde nur unter Paaren, die nicht weitertanzen, und nur bei Qualifikationen.
    // Rundenseite, Hinweis nach der Runde, Anlass und Abschluss zählen gleich, auch nach einer Disqualifikation: Der
    // freie Platz zählt mit (Annahme F4). Befunde SK-2, SK-3 vom 2026-12-31.
    void stichrundeZurMeisterschaftZaehltGleich()
    {
        struct Fall {
            const char *name;
            std::vector<int> summen;
            int plaetze, disqualifiziert;
            std::vector<int> stichrunde;
        };
        const std::vector<Fall> faelle{
            {"Gleiche tanzen beide weiter", {10, 9, 8, 8, 7, 6, 4, 3, 2, 1, 1, 1}, 3, 0, {}},
            {"Gleiche ausgeschieden", {10, 9, 8, 7, 6, 5, 4, 4, 3, 2, 1, 0}, 7, 0, {106, 107}},
            {"Gleichstand nicht am letzten Platz", {10, 9, 8, 7, 6, 5, 4, 4, 3, 2, 1, 0}, 9, 0, {}},
            {"keine Qualifikation", {10, 9, 8, 7, 6, 5, 4, 4, 3, 2, 1, 0}, 0, 0, {}},
            {"Platz 7 frei, 9 und 10 gleich", {10, 9, 8, 8, 7, 6, 5, 4, 3, 3, 1, 0}, 8, 106, {}},
            {"Platz 7 frei, 8 und 9 gleich", {10, 9, 8, 8, 7, 6, 5, 4, 4, 2, 1, 0}, 8, 106, {107, 108}},
        };
        for (const Fall &f : faelle) {
            Veranstaltung v = veranstaltung(12);
            Turnier &t = v.turniere[0];
            const Regelwerk &rw = regelnDesTurniers(v, t);
            QVERIFY(legeErsteRundeAn(t, false));
            for (std::size_t s = 0; s < f.summen.size(); ++s)
                for (int k = 0; k < 10; ++k)
                    t.runden[0].wertungen[static_cast<size_t>(k / 5)][s][static_cast<size_t>(k % 5)] = k < f.summen[s] ? 1 : 0;
            if (f.disqualifiziert)
                t.runden[0].ausfaelle.push_back({f.disqualifiziert, 2, Ausfallart::Disqualifikation, false, "Grund"});
            t.meisterschaftsplaetze = f.plaetze;
            t.ablauf.zustand = Ablaufzustand::Laeuft;
            t.ablauf.schritt = Ablaufschritt::Qualifikation;
            t.ablauf.runde = 0;
            t.runden[0].schnitt = 6;
            const bool noetig = !f.stichrunde.empty();
            const auto stand = [&](const char *wann) {
                const Stichrundenanlass a = stichrundeZurMeisterschaft(t, rw);
                QVERIFY2(stichrundeNachRunde(t, 0, 6, rw) == f.stichrunde, qPrintable(QStringLiteral("%1, %2").arg(f.name, wann)));
                QVERIFY2(a.moeglich == noetig && a.startnummern == f.stichrunde, qPrintable(QStringLiteral("%1, %2: Anlass").arg(f.name, wann)));
                QVERIFY2(abschlusslageImTurnier(v, t, {}).stichrundenOffen == (noetig ? 1 : 0), qPrintable(QStringLiteral("%1, %2: Abschluss").arg(f.name, wann)));
            };
            stand("nach der Vorrunde");
            QVERIFY2(enthaelt(schrittHinweise(v, t, {}, "2027-03-01T20:00:00"), "Stichrunde wegen Gleichstand") == noetig, f.name);
            t.runden[0].schnitt = 0; // noch nicht gewählt: Es gilt der Vorschlag
            QVERIFY2(stichrundeZurMeisterschaft(t, rw).moeglich == noetig, f.name);
            t.runden[0].schnitt = 6;
            QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
            plaetze(t, 1);
            t.ablauf.runde = 1;
            t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
            stand("nach der Endrunde");
        }
    }

    // F I 6.5.6.1: Fällt nach der Stichrunde einer der Gleichen weg oder ändern sich die Kreuze, sagt sie nicht mehr,
    // wer berechtigt ist: „Weiter“ wartet, der Bericht nennt niemanden als berechtigt, der Abschluss führt sie als offen.
    void meisterschaftsstichrundeUeberholt()
    {
        Veranstaltung v = veranstaltung(9);
        Turnier &t = v.turniere[0];
        const Regelwerk &rw = regelnDesTurniers(v, t);
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 6);
        t.runden[0].wertungen[0][6][0] = t.runden[0].wertungen[0][7][0] = t.runden[0].wertungen[0][8][0] = 1; // 106 bis 108 gleich
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        plaetze(t, 1);
        t.meisterschaftsplaetze = 8;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
        t.ablauf.runde = 1;
        const Stichrundenanlass a = stichrundeZurMeisterschaft(t, rw);
        QVERIFY2(a.moeglich, a.grund.c_str());
        QCOMPARE(a.startnummern, (std::vector<int>{106, 107, 108}));
        QCOMPARE(a.freiePlaetze, 2);
        std::string f;
        QVERIFY2(legeStichrundeAn(t, a, "2027-03-01T20:00:00", "TL", rw, &f), f.c_str());
        Stichrunde &s = t.stichrunden[0];
        s.wertungen.assign(s.taenze.size(), {std::vector<int>(5, 1), std::vector<int>(5, 2), std::vector<int>(5, 3)});
        QVERIFY(!stichrundeUeberholt(t, s));
        QVERIFY(stichrundenText(t, s, rw).find("Berechtigt: ") != std::string::npos);
        QCOMPARE(weiterHindernis(v, t, {}).art, Hindernisart::Keins);
        QCOMPARE(abschlusslageImTurnier(v, t, {}).stichrundenOffen, 0);

        const auto pruefe = [&](Turnier &k) {
            QVERIFY(stichrundeUeberholt(k, k.stichrunden[0]));
            QVERIFY(stichrundenText(k, k.stichrunden[0], rw).empty());
            const Hindernis h = weiterHindernis(v, k, {});
            QCOMPARE(h.art, Hindernisart::Wartet);
            QVERIFY(h.text.find("passt nicht mehr") != std::string::npos);
            QCOMPARE(abschlusslageImTurnier(v, k, {}).stichrundenOffen, 1);
            QVERIFY(stichrundeZurMeisterschaft(k, rw).grund.find("erst entfernt") != std::string::npos);
        };
        Turnier dq = t; // Nr. 106 nach der Stichrunde disqualifiziert: 107 und 108 sind ohnehin berechtigt
        dq.runden[0].ausfaelle.push_back({106, 1, Ausfallart::Disqualifikation, false, "Grund"});
        pruefe(dq);
        QVERIFY(entferneStichrunde(dq, 0, "2027-03-01T20:05:00", "Disqualifikation"));
        QVERIFY(!stichrundeZurMeisterschaft(dq, rw).moeglich);
        QCOMPARE(weiterHindernis(v, dq, {}).art, Hindernisart::Keins);

        // BC3-3: Nur die nicht berechtigte Nr. 108 ist disqualifiziert, die getanzte Reihung der übrigen gilt weiter.
        Turnier letzter = t;
        letzter.runden[0].ausfaelle.push_back({108, 1, Ausfallart::Disqualifikation, false, "Grund"});
        QVERIFY(!stichrundeUeberholt(letzter, letzter.stichrunden[0]));
        QVERIFY(stichrundenText(letzter, letzter.stichrunden[0], rw).find("Berechtigt: ") != std::string::npos);
        QCOMPARE(weiterHindernis(v, letzter, {}).art, Hindernisart::Keins);
        {   // ein freier Platz für drei, wie im Befund: Nr. 106 bleibt berechtigt
            Turnier einer = t;
            einer.stichrunden.clear();
            einer.meisterschaftsplaetze = 7;
            const Stichrundenanlass e = stichrundeZurMeisterschaft(einer, rw);
            QCOMPARE(e.freiePlaetze, 1);
            QVERIFY2(legeStichrundeAn(einer, e, "2027-03-01T20:00:00", "TL", rw, &f), f.c_str());
            einer.stichrunden[0].wertungen = s.wertungen;
            einer.runden[0].ausfaelle.push_back({108, 1, Ausfallart::Disqualifikation, false, "Grund"});
            QVERIFY(!stichrundeUeberholt(einer, einer.stichrunden[0]));
            QCOMPARE(stichrundenBericht(einer, einer.stichrunden[0], rw).berechtigt, std::vector<int>{106});
            einer.meisterschaftsplaetze = 8; // andere Zahl berechtigter Plätze: neu zu entscheiden
            QVERIFY(stichrundeUeberholt(einer, einer.stichrunden[0]));
        }

        Turnier korrigiert = t; // Nr. 106 hatte ein Kreuz weniger und ist jetzt allein Neunter
        korrigiert.runden[0].wertungen[0][6][0] = 0;
        pruefe(korrigiert);
    }

    void gleichstandPlatzEinsJeFassung()
    {
        QVERIFY(gleichstandPlatzEinsHinweis("2027").find("Veranstalter entscheidet") != std::string::npos);
        QVERIFY(gleichstandPlatzEinsHinweis("2027").find("Anhang 2 Regel 11") != std::string::npos);
        QVERIFY(gleichstandPlatzEinsVermerk("2027").find("Veranstalter") != std::string::npos);
        QVERIFY(gleichstandPlatzEinsHinweis("2026").find("Turnierleiter") != std::string::npos);
        QVERIFY(gleichstandPlatzEinsVermerk("2026").find("Turnierleiter") != std::string::npos);
    }

    // Fundstellen je Fassung in der Abschlussliste und den Schnittbegründungen.
    void fundstellenNachFassung()
    {
        for (const std::string fassung : {"2026", "2027"}) {
            Veranstaltung v = veranstaltung(8);
            v.regelwerk.tso = fassung;
            Turnier &t = v.turniere[0];
            QVERIFY(legeErsteRundeAn(t, false));
            kreuze(t, 0, 7); // Gleichstand am Teiler → Begründungen mit Turnierbericht
            std::string alles;
            for (const auto &o : offenePunkteImTurnier(v, t, Abschlussangaben{}))
                alles += o + "\n";
            for (const auto &o : schnittanalyse(t, 0, regelnDesTurniers(v, t)).optionen)
                alles += o.begruendung + "\n";
            if (fassung == "2026") {
                for (const char *nr : {"C 16.3.2", "C 16.6.1", "C 16.2.2", "6.5.6"})
                    QVERIFY2(alles.find(nr) == std::string::npos, nr);
                QVERIFY(alles.find("C 16.3.1") != std::string::npos);
                QVERIFY(alles.find("TSO C 16.2)") != std::string::npos);
            } else {
                QVERIFY(alles.find("C 16.3.2") != std::string::npos);
                QVERIFY(alles.find("C 16.6.1") != std::string::npos);
            }
        }
    }

    // F I 10.2: Schrittvermerke, Wirkung und Prüfung (10.1.4, 10.2.3).
    void schrittbegrenzung()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        QCOMPARE(t.runden[0].art, Rundenart::Vorrunde);
        kreuze(t, 0, 6);
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        plaetze(t, 1);
        setzeSchrittvermerk(t.runden[0], 101, false);
        setzeSchrittvermerk(t.runden[0], 101, false); // ersetzt, nicht doppelt
        QCOMPARE(t.runden[0].schrittvermerke.size(), size_t(1));
        QCOMPARE(verwarnungDisqualifikationImTurnier(t, 101), 1);
        QVERIFY(pruefeSchrittbegrenzung(t).empty());
        setzeSchrittvermerk(t.runden[1], 101, false); // zweite Verwarnung
        auto h = pruefeSchrittbegrenzung(t);
        QCOMPARE(h.size(), size_t(1));
        QVERIFY(h[0].text.find("10.2.3") != std::string::npos);
        setzeSchrittvermerk(t.runden[1], 101, true);   // Disqualifikation
        QVERIFY(pruefeSchrittbegrenzung(t).empty());
        QCOMPARE(verwarnungDisqualifikationImTurnier(t, 101), 2);
        const auto dq = disqualifizierte(t);
        QCOMPARE(std::count(dq.begin(), dq.end(), 101), std::ptrdiff_t(1));
        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        for (const auto &z : g.zeilen)
            if (z.startnummer == 101)
                QCOMPARE(z.status, Ergebnisstatus::Disqualifiziert);
        // gewöhnliche Disqualifikation → 3
        t.runden[0].ausfaelle.push_back({106, 0, Ausfallart::Disqualifikation, false, "erfunden"});
        QCOMPARE(verwarnungDisqualifikationImTurnier(t, 106), 3);
        QCOMPARE(verwarnungDisqualifikationImTurnier(t, 100), 0);
        // 10.1.4: ohne Vorrunde/General Look keine Schrittkontrolle
        QVERIFY(schrittkontrolleMoeglich(7, false));
        QVERIFY(!schrittkontrolleMoeglich(5, false));
        QVERIFY(schrittkontrolleMoeglich(5, true));
        Veranstaltung w = veranstaltung(5);
        Turnier &u = w.turniere[0];
        QVERIFY(legeErsteRundeAn(u, false));
        setzeSchrittvermerk(u.runden[0], 100, false);
        h = pruefeSchrittbegrenzung(u);
        QCOMPARE(h.size(), size_t(1));
        QVERIFY(h[0].text.find("10.1.4") != std::string::npos);
    }

    // D 2.2: Turnierleiter/Beisitzer nach Turnierbeginn nicht auswechseln.
    void leitungswechselNachBeginn()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(!turnierHatBegonnen(t));
        QVERIFY(legeErsteRundeAn(t, false));
        QVERIFY(!turnierHatBegonnen(t)); // Runde angelegt, noch kein Tanz
        kreuze(t, 0, 6);
        QVERIFY(turnierHatBegonnen(t));
        Rollen neu = t.rollen;
        QVERIFY(pruefeLeitungswechsel(t.rollen, neu, true).empty());
        neu.turnierleiterId = 2;
        QCOMPARE(pruefeLeitungswechsel(t.rollen, neu, true).size(), size_t(1));
        QVERIFY(pruefeLeitungswechsel(t.rollen, neu, false).empty());
        neu = t.rollen;
        neu.beisitzerIds = {1};
        QCOMPARE(pruefeLeitungswechsel(t.rollen, neu, true).size(), size_t(1));
        neu.beisitzerIds = {2};
        QVERIFY(pruefeLeitungswechsel(t.rollen, neu, true).empty());
        // Chairperson: nachträglich benennen ist frei, austauschen oder entfernen braucht einen Vermerk.
        neu.chairmanId = 1;
        QVERIFY(pruefeLeitungswechsel(t.rollen, neu, true).empty());
        Rollen ohne = neu;
        ohne.chairmanId = 0;
        QCOMPARE(pruefeLeitungswechsel(neu, ohne, true).size(), size_t(1));
        QVERIFY(pruefeLeitungswechsel(neu, ohne, false).empty());
        QVERIFY(pruefeLeitungswechsel(neu, ohne, true).front().text.find("D 2.2") == std::string::npos);
    }

    // F I 6.6: Warnung über aus dem Turnier zu nehmende Paare.
    void sonderstartWarnung()
    {
        Veranstaltung v = veranstaltung(4);
        Turnier &c = v.turniere[0];
        c.startgruppe = "Hgr.";
        c.turnierart = "Standard";
        c.startklasse = "C";
        c.datum = "2026-12-19";
        Turnier d = c;
        d.id = 2;
        d.startklasse = "D";
        d.ablauf = Turnierablauf{};
        // Paar 1 steht in D regulär und in C als mittanzender Sieger.
        c.meldungen[0].sonderstart = Sonderstart::MittanzenderSieger;
        v.turniere.push_back(d); // ungültig: c
        Turnier &hoch = v.turniere[0];
        Turnier &tief = v.turniere[1];
        QVERIFY(!turnierHatBegonnen(tief));
        hoch.ablauf.schritt = Ablaufschritt::Pruefung;
        QVERIFY(enthaelt(schrittHinweise(v, hoch, {}, "2026-12-19T09:00:00"), "dort aus dem Turnier nehmen"));
        tief.ablauf.schritt = Ablaufschritt::Pruefung;
        QVERIFY(enthaelt(schrittHinweise(v, tief, {}, "2026-12-19T09:00:00"), "hier aus dem Turnier nehmen"));
        // Anderer Tag: keine Warnung.
        tief.datum = "2026-12-20";
        QVERIFY(!enthaelt(schrittHinweise(v, hoch, {}, "2026-12-19T09:00:00"), "aus dem Turnier nehmen"));
        tief.datum = "2026-12-19";
        // Ist das niedrigere Turnier schon begonnen, bleibt das Paar dort (Sieger steht im Ergebnis).
        beginneTurnier(tief, "2026-12-19T08:00:00");
        QVERIFY(!enthaelt(schrittHinweise(v, hoch, {}, "2026-12-19T09:00:00"), "dort aus dem Turnier nehmen"));
    }

    // F I 6.5.1.4 / 6.5.5: Pause.
    void pausenvorgabe2027()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        t.turnierform = "OT";
        QCOMPARE(pausenvorgabe(t, 0).minuten, 10);
        QVERIFY(!pausenvorgabe(t, 0).pflicht);
        t.turnierform = "DM";
        QVERIFY(pausenvorgabe(t, 0).pflicht);
        Veranstaltung w = veranstaltung(4);
        Turnier &u = w.turniere[0];
        Runde gl;
        gl.art = Rundenart::Vorrunde;
        gl.startnummern = {100, 101, 102, 103};
        u.runden.push_back(gl);
        QVERIFY(istGeneralLook(u.runden[0]));
        QCOMPARE(pausenvorgabe(u, 0).minuten, 5);
        QVERIFY(pausenvorgabe(u, 0).pflicht);
    }

    void siebenPaareVonPruefungBisEnde()
    {
        Veranstaltung v = veranstaltung(7);
        Turnier &t = v.turniere[0];
        Ablaufkontext k;
        k.sollWertungsrichter = 5;
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Pruefung);
        QCOMPARE(weiterGesperrt(v, t, k), std::string());
        beginneTurnier(t, "2026-12-19T13:55:00");
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Laeuft);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Checkin);
        QVERIFY(!weiterGesperrt(v, t, k).empty()); // niemand anwesend
        for (auto &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        QCOMPARE(weiterGesperrt(v, t, k), std::string());
        QVERIFY(legeErsteRundeAn(t, true));
        QCOMPARE(t.runden.size(), size_t(1));
        QCOMPARE(t.runden[0].art, Rundenart::Vorrunde);
        QCOMPARE(t.runden[0].zuQualifizieren, 6);
        schrittWeiter(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Rundenermittlung);
        QCOMPARE(t.ablauf.runde, 0);
        QCOMPARE(weiterGesperrt(v, t, k), std::string("Es liegt keine Auslosung vor."));
        auslosen(t.runden[0], 2);
        QCOMPARE(weiterGesperrt(v, t, k), std::string());
        schrittWeiter(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Wertung);
        kreuze(t, 0, 6);
        QVERIFY(!weiterGesperrt(v, t, k).empty()); // Zettel nicht als erfasst markiert
        for (int id : t.wertungsrichterIds)
            setzeZettelErfasst(t.runden[0], id, true);
        QCOMPARE(weiterGesperrt(v, t, k), std::string());
        {
            Runde ab = t.runden[0];
            const int wr = t.wertungsrichterIds[0];
            QCOMPARE(zettelzustand(t, ab, wr), Zettelzustand::Fertig);
            ab.wertungen[0][0][0] = 0;
            QCOMPARE(zettelzustand(t, ab, wr), Zettelzustand::Abweichend);
            std::swap(t.runden[0], ab);
            QCOMPARE(weiterHindernis(v, t, k).stand, std::string("5 von 5 Zetteln erfasst · 1 davon mit abweichender Kreuzzahl"));
            QVERIFY(weiterGesperrt(v, t, k).empty());
            std::swap(t.runden[0], ab);
            setzeZettelErfasst(ab, wr, false);
            QCOMPARE(zettelzustand(t, ab, wr), Zettelzustand::Offen);
        }
        schrittWeiter(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Qualifikation);
        QVERIFY(!weiterGesperrt(v, t, k).empty()); // Paarzahl nicht gewählt
        t.runden[0].schnitt = 6;
        QCOMPARE(zielFuerSchnitt(t, 0, 6), Rundenart::Endrunde);
        QCOMPARE(weiterGesperrt(v, t, k), std::string());
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        QCOMPARE(t.runden[1].startnummern, (std::vector<int>{100, 101, 102, 103, 104, 105}));
        QVERIFY(!folgerundeWeichtAb(t, 0, 6, regelnDesTurniers(v, t)));
        t.runden[0].beendet = "2026-12-19T14:20:00";
        schrittWeiter(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Rundenermittlung);
        QCOMPARE(t.ablauf.runde, 1);
        QVERIFY(enthaelt(schrittHinweise(v, t, k, "2026-12-19T14:24:00"), "Pause"));
        QVERIFY(!enthaelt(schrittHinweise(v, t, k, "2026-12-19T14:31:00"), "Pause"));
        QCOMPARE(minutenSeitRundenende(t, 0, "2026-12-19T14:24:00"), 4);
        QCOMPARE(weiterGesperrt(v, t, k), std::string()); // Endrunde ohne Auslosung
        schrittWeiter(t);
        QVERIFY(!weiterGesperrt(v, t, k).empty());
        plaetze(t, 1);
        QCOMPARE(weiterGesperrt(v, t, k), std::string());
        {
            // Zettelstand der Endrunde folgt aus den Plätzen, ohne Vermerk.
            Runde &er = t.runden[1];
            QVERIFY(er.erfassteZettel.empty());
            QCOMPARE(weiterHindernis(v, t, k).stand, std::string("5 von 5 Zetteln erfasst"));
            const int wr = t.wertungsrichterIds[1];
            er.wertungen[0][2][1] = 0;
            setzeZettelErfasst(er, wr, true); // ein Vermerk ersetzt den fehlenden Platz nicht
            QCOMPARE(zettelzustand(t, er, wr), Zettelzustand::Offen);
            QCOMPARE(weiterHindernis(v, t, k).art, Hindernisart::Wartet);
            QCOMPARE(weiterGesperrt(v, t, k), std::string("4 von 5 Zetteln erfasst – 1 fehlt noch."));
            // Lift und Ausfall gelten als eingegeben; die übrigen Plätze müssen dann ohne sie lückenlos sein.
            er.lifts.push_back({er.startnummern[2], effektiveTaenze(t, er)[0], wr});
            QCOMPARE(zettelzustand(t, er, wr), Zettelzustand::Fehlerhaft); // 1, 2, 4, 5, 6
            for (size_t s = 3; s < 6; ++s)
                --er.wertungen[0][s][1];
            QCOMPARE(zettelzustand(t, er, wr), Zettelzustand::Fertig);
            er.lifts.clear();
            er.ausfaelle.push_back({er.startnummern[2], 0});
            for (auto &tanz : er.wertungen)
                for (size_t s = 3; &tanz != &er.wertungen[0] && s < 6; ++s)
                    --tanz[s][1];
            QCOMPARE(zettelzustand(t, er, wr), Zettelzustand::Fertig);
            for (auto &tanz : er.wertungen)
                for (size_t s = 3; s < 6; ++s)
                    ++tanz[s][1];
            er.ausfaelle.clear();
            er.erfassteZettel.clear();
            er.wertungen[0][2][1] = 2; // doppelter Platz: ausgefüllt, aber fehlerhaft und gesperrt
            QCOMPARE(zettelzustand(t, er, wr), Zettelzustand::Fehlerhaft);
            QVERIFY(!zettelErfasst(t, er, wr));
            QCOMPARE(zettelmaengel(t, er, wr).size(), size_t(1));
            QCOMPARE(zettelmaengel(t, er, wr)[0].doppelt, std::vector<int>{2});
            QCOMPARE(zettelmaengel(t, er, wr)[0].fehlt, std::vector<int>{3});
            QVERIFY(zettelmaengel(t, er, t.wertungsrichterIds[0]).empty());
            const std::string tanz0 = effektiveTaenze(t, er)[0], tanz1 = effektiveTaenze(t, er)[1];
            const std::string kennung = findeWertungsrichter(v, wr)->kennung;
            QVERIFY(!kennung.empty());
            QCOMPARE(weiterHindernis(v, t, k).art, Hindernisart::Blockiert);
            QCOMPARE(weiterGesperrt(v, t, k), "4 von 5 Zetteln erfasst. Zettel " + kennung + ", " + tanz0
                                                  + " – Platz 2 doppelt, Platz 3 fehlt.");
            // Ein offenes Feld in einem anderen Tanz verdeckt den Fehler nicht; im selben Tanz ist er noch keiner.
            const int alt = std::exchange(er.wertungen[1][0][1], 0);
            QCOMPARE(zettelzustand(t, er, wr), Zettelzustand::Fehlerhaft);
            QCOMPARE(weiterHindernis(v, t, k).art, Hindernisart::Wartet);
            QVERIFY(weiterGesperrt(v, t, k).find("Platz 2 doppelt") != std::string::npos);
            er.wertungen[1][0][1] = er.wertungen[1][1][1]; // zweite Stelle: nur noch Orte
            QCOMPARE(weiterGesperrt(v, t, k), "4 von 5 Zetteln erfasst. Plätze doppelt oder fehlend auf Zettel " + kennung + " ("
                                                  + tanz0 + ", " + tanz1 + ").");
            er.wertungen[1][0][1] = alt;
            er.wertungen[0][0][1] = 0;
            QCOMPARE(zettelzustand(t, er, wr), Zettelzustand::Offen);
            er.wertungen[0][0][1] = 1;
            er.wertungen[0][2][1] = 3;
            QCOMPARE(weiterGesperrt(v, t, k), std::string());
            // Ausfall und Lift zählen als schlechteste Wertung, die übrigen lückenlos ab 1.
            const int letztes = static_cast<int>(er.startnummern.size()) - 1;
            er.ausfaelle.push_back({er.startnummern[static_cast<size_t>(letztes)], 0});
            QVERIFY(zettelmaengel(t, er, wr).empty());
            er.ausfaelle.back().startnummer = er.startnummern[0];
            QCOMPARE(platzmaengelText(zettelmaengel(t, er, wr).front()), std::string("Platz 6 außerhalb 1..5, Platz 1 fehlt"));
            er.ausfaelle.clear();
            er.lifts.push_back({er.startnummern[0], tanz0, wr});
            QCOMPARE(zettelmaengel(t, er, wr).size(), size_t(1));
            er.lifts[0].startnummer = er.startnummern[static_cast<size_t>(letztes)];
            QVERIFY(zettelmaengel(t, er, wr).empty());
            er.lifts.clear();
            QCOMPARE(weiterGesperrt(v, t, k), std::string());
        }
        schrittWeiter(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Endrundenergebnis);
        schrittWeiter(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Turnierende);
        // Zurück ist reine Navigation
        schrittZurueck(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Endrundenergebnis);
        schrittZurueck(t);
        schrittZurueck(t);
        schrittZurueck(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Qualifikation);
        QCOMPARE(t.ablauf.runde, 0);
        QCOMPARE(t.runden.size(), size_t(2));
        schliesseTurnierAb(t, "2026-12-19T15:00:00");
        QCOMPARE(turnierstand(t).zustand, Turnierzustand::Abgeschlossen);
        t.ablauf.esvErstellt = t.ablauf.berichtErstellt = t.ablauf.ergebnislisteErstellt = true;
        oeffneTurnierWieder(t, "2026-12-19T15:05:00", "Tippfehler");
        // Nach der Korrektur gelten die alten Unterlagen nicht mehr.
        QVERIFY(!t.ablauf.esvErstellt && !t.ablauf.berichtErstellt && !t.ablauf.ergebnislisteErstellt);
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Laeuft);
        QCOMPARE(t.ablauf.vermerke.back().art, std::string("Korrektur"));
    }

    void startwarnungenVorDemBeginn()
    {
        using Thema = Startwarnung::Thema;
        using Schwere = Pruefhinweis::Schwere;
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        if (t.datum.empty())
            t.datum = "2026-12-19";
        for (std::size_t i = 0; i < v.wertungsrichter.size(); ++i)
            v.wertungsrichter[i].verein.name = "WR-Verein " + std::to_string(i);
        const Ablaufkontext k;
        // WR-Check-in nicht genutzt: nur ein ruhiger Hinweis
        auto w = startwarnungen(v, t, k);
        QCOMPARE(w.size(), std::size_t(1));
        QCOMPARE(w[0].thema, Thema::Anwesenheit);
        QCOMPARE(w[0].schwere, Schwere::Warnung);
        // Vier von fünf da: der fehlende wird rot genannt, der Start bleibt möglich
        for (std::size_t i = 1; i < t.wertungsrichterIds.size(); ++i)
            QVERIFY(checkeWrEin(v, t.wertungsrichterIds[i], t.datum, WrAnwesenheit::Anwesend).empty());
        w = startwarnungen(v, t, k);
        QCOMPARE(w.size(), std::size_t(1));
        QCOMPARE(w[0].schwere, Schwere::Fehler);
        QVERIFY(w[0].text.find(findeWertungsrichter(v, t.wertungsrichterIds[0])->name) != std::string::npos);
        QCOMPARE(weiterHindernis(v, t, k).art, Hindernisart::Keins);
        QVERIFY(checkeWrEin(v, t.wertungsrichterIds[0], t.datum, WrAnwesenheit::Anwesend).empty());
        QVERIFY(startwarnungen(v, t, k).empty());
        // Zwei aus einem Verein: ohne startendes Paar des Vereins zulässig, sonst rot (TSO D 8.3.3)
        v.wertungsrichter[0].verein.name = v.wertungsrichter[1].verein.name = "Doppelverein";
        QVERIFY(startwarnungen(v, t, k).empty());
        v.starter[0].verein.name = "Doppelverein";
        w = startwarnungen(v, t, k);
        QCOMPARE(w.size(), std::size_t(1));
        QCOMPARE(w[0].thema, Thema::Wertungsgericht);
        QVERIFY(w[0].text.find("D 8.3.3") != std::string::npos);
        QVERIFY(enthaelt(schrittHinweise(v, t, k, {}), "D 8.3.3")); // gleicher Text, Oberfläche zeigt ihn einmal
        // Nach dem Check-in ist der Kasten nicht mehr zuständig
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        QVERIFY(startwarnungen(v, t, k).empty());
    }

    // WDSF-Zertifizierung 1.3: Vor dem Start fällt auf, dass die Chairperson noch kein Kennwort gesetzt hat.
    void wdsfKennwortHinweisVorDemStart()
    {
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        const auto hinweise = [&] {
            const auto w = startwarnungen(v, t, Ablaufkontext{});
            return std::count_if(w.begin(), w.end(), [](const Startwarnung &x) { return x.thema == Startwarnung::Thema::Chairperson; });
        };
        QCOMPARE(hinweise(), 0); // DTV
        t.zulassung = "WDSF Open";
        QCOMPARE(hinweise(), 1);
        v.chairKennwort.wert = "00";
        QCOMPARE(hinweise(), 0);
    }

    void hindernisartAusDerQuelle()
    {
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        Ablaufkontext k;
        QCOMPARE(weiterHindernis(v, t, k).art, Hindernisart::Keins);
        QCOMPARE(weiterHindernis(v, t, k).stand, std::string("Wertungsrichter, Tänze und Turnierleiter sind festgelegt"));
        t.rollen.turnierleiterId = 0;
        QCOMPARE(weiterHindernis(v, t, k).art, Hindernisart::Wartet); // Eingabe fehlt, kein Fehler
        QCOMPARE(weiterHindernis(v, t, k).stand, std::string());      // was fehlt, steht im Grund
        t.rollen.turnierleiterId = 1;
        const auto wr = t.wertungsrichterIds;
        t.wertungsrichterIds = {wr.front()};
        QCOMPARE(weiterHindernis(v, t, k).art, Hindernisart::Blockiert); // Regelverstoß
        t.wertungsrichterIds = wr;
        beginneTurnier(t, "2026-12-19T13:55:00");
        const Hindernis h = weiterHindernis(v, t, k); // niemand anwesend: normaler Wartezustand mit Zahl
        QCOMPARE(h.art, Hindernisart::Wartet);
        QVERIFY(h.text.find("0 von 5 Paaren anwesend") != std::string::npos);
        t.meldungen[0].anwesenheit = Anwesenheit::Anwesend;
        t.meldungen[1].anwesenheit = Anwesenheit::Anwesend;
        QCOMPARE(weiterHindernis(v, t, k).art, Hindernisart::Keins);
        QCOMPARE(weiterHindernis(v, t, k).stand, std::string("2 von 5 Paaren anwesend, 3 offen"));

        // B19 Turnierende: fehlende Unterlagen sind Restarbeit (Wartet), ein Fehler im
        // Wertungsgericht sperrt (Blockiert).
        Veranstaltung ve = veranstaltung(4);
        Turnier &te = ve.turniere[0];
        te.ablauf.schritt = Ablaufschritt::Turnierende;
        te.ablauf.zustand = Ablaufzustand::Laeuft;
        const auto punkte = offeneAbschlusspunkte(abschlusslageImTurnier(ve, te, Abschlussangaben{}));
        QVERIFY(!punkte.empty());
        const bool fehler = std::any_of(punkte.begin(), punkte.end(), [](const Abschlusspunkt &p) { return p.fehler; });
        const Hindernis he = weiterHindernis(ve, te, k);
        QCOMPARE(he.art, fehler ? Hindernisart::Blockiert : Hindernisart::Wartet);
        QVERIFY(he.text.find("vor dem Abschluss offen") != std::string::npos);
        if (fehler) {
            QVERIFY(he.text.find("Fehler") != std::string::npos);
        } else {
            QCOMPARE(he.text, he.stand);
        }
        Abschlusslage nurUnterlagen;
        nurUnterlagen.runden = {{"Endrunde", true, true, {}, true, true, true}};
        nurUnterlagen.turnierleiterBenannt = nurUnterlagen.beisitzerBenannt = true;
        for (const Abschlusspunkt &p : offeneAbschlusspunkte(nurUnterlagen))
            QVERIFY2(!p.fehler, p.text.c_str());
        nurUnterlagen.turnierleiterBenannt = nurUnterlagen.beisitzerBenannt = false; // fehlende Rolle: immer mit Weg dorthin
        const auto ohneRollen = offeneAbschlusspunkte(nurUnterlagen);
        QCOMPARE(std::count_if(ohneRollen.begin(), ohneRollen.end(), [](const Abschlusspunkt &p) {
            return p.text.find("nicht benannt") != std::string::npos && p.aktion == Abschlussaktion::Turnierleitung;
        }), 2);
        nurUnterlagen.turnierleiterBenannt = nurUnterlagen.beisitzerBenannt = true;
        nurUnterlagen.wertungsgerichtFehler = {"Kennung A doppelt"};
        const auto mitFehler = offeneAbschlusspunkte(nurUnterlagen);
        QVERIFY(std::any_of(mitFehler.begin(), mitFehler.end(), [](const Abschlusspunkt &p) {
            return p.fehler && p.aktion == Abschlussaktion::Wertungsgericht;
        }));
    }

    void abschlussTrotzOffenerPunkteNurMitBegruendung()
    {
        Veranstaltung v = veranstaltung(4);
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        const auto offen = offenePunkteImTurnier(v, t, Abschlussangaben{});
        QVERIFY(!offen.empty());
        t.ablauf.bestaetigtePunkte = offen; // ein alter Haken erledigt nichts mehr
        QCOMPARE(offenePunkteImTurnier(v, t, Abschlussangaben{}).size(), offen.size());
        QVERIFY(!weiterGesperrt(v, t, {}).empty());
        QVERIFY(!schliesseTurnierTrotzdemAb(t, "2026-12-19T16:00:00", "  \n", offen));
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Laeuft);
        QVERIFY(schliesseTurnierTrotzdemAb(t, "2026-12-19T16:00:00", " Unterlagen nachgereicht ", offen));
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Abgeschlossen);
        QCOMPARE(t.ablauf.vermerke.back().art, std::string("Abschluss"));
        QVERIFY(t.ablauf.vermerke.back().text.find("Begründung: Unterlagen nachgereicht") != std::string::npos);
        QVERIFY(t.ablauf.vermerke.back().text.find(offen.front()) != std::string::npos);
        const auto punkte = offeneAbschlusspunkte(abschlusslageImTurnier(v, t, Abschlussangaben{}));
        QVERIFY(std::any_of(punkte.begin(), punkte.end(),
                            [](const Abschlusspunkt &p) { return p.aktion == Abschlussaktion::Ergebnisliste; }));
    }

    void pruefungSperrtOhneTurnierleiter()
    {
        Veranstaltung v = veranstaltung(4);
        v.turniere[0].rollen.turnierleiterId = 0;
        QCOMPARE(weiterGesperrt(v, v.turniere[0], {}), std::string("Kein Turnierleiter benannt."));
        v.turniere[0].rollen.turnierleiterId = 1;
        v.turniere[0].wertungsrichterIds = {1, 2};
        QVERIFY(!weiterGesperrt(v, v.turniere[0], {}).empty());
    }

    // WDSF: Die Chairperson leitet; Turnierleiter und Beisitzer sind freiwillig, auch am Turnierende.
    void leitungBeiWdsf()
    {
        Veranstaltung v = mitGericht("2027", "Einzel", "OT", 5);
        v.regelwerk.wdsf = "2027";
        Turnier &t = v.turniere[0];
        t.zulassung = "WDSF";
        t.turnierform = "WDSF Open";
        t.rollen = {};
        QCOMPARE(gesperrt(v), std::string("Keine Chairperson benannt."));
        const auto offen = [&](const std::string &wort) {
            const auto l = offenePunkteImTurnier(v, t, Abschlussangaben{});
            return std::any_of(l.begin(), l.end(), [&](const std::string &x) { return x.find(wort) != std::string::npos; });
        };
        QVERIFY(offen("Chairperson nicht benannt"));
        t.rollen.chairmanId = v.funktionaere.front().id;
        QCOMPARE(gesperrt(v), std::string());
        QVERIFY(!offen("nicht benannt"));
        for (const Starthinweis &h : starthinweise(v, t, kontextVon(v)))
            QVERIFY2(h.text.find("Beisitzer") == std::string::npos, h.text.c_str());
    }

    // WDSF: unter der Mindestzahl der Turnierform ein roter Hinweis, keine Sperre.
    void wertungsrichterzahlBeiWdsf()
    {
        for (const auto &[form, n, anfang] : {std::tuple{"WDSF WM", 5, "F Wertungsgericht: Nur 5"}, std::tuple{"WDSF WM", 4, "F Wertungsgericht: Nur 4"},
                                              std::tuple{"WDSF Open", 3, "F Wertungsgericht: Nur 3"}, std::tuple{"WDSF Open", 5, ""},
                                              std::tuple{"WDSF World Open", 5, "H Nur 5"}, std::tuple{"WDSF Super Grand Prix", 7, "H Nur 7"}}) {
            Veranstaltung v = mitGericht("2027", "Einzel", "OT", n);
            v.regelwerk.wdsf = "2027";
            Turnier &t = v.turniere[0];
            t.zulassung = "WDSF";
            t.turnierform = form;
            t.rollen.chairmanId = v.funktionaere.front().id;
            QCOMPARE(gesperrt(v), std::string());
            const std::string h = hinweise(v);
            QVERIFY2(*anfang ? h.find(anfang) == 0 : h.find("Nur ") == std::string::npos, (form + (": " + h)).c_str());
            QVERIFY2(h.find("Gerade Zahl") == std::string::npos, h.c_str());
            for (const std::string &x : abschlusslageImTurnier(v, t, {}).wertungsgerichtFehler)
                QVERIFY2(x.find("mindestens") == std::string::npos, x.c_str());
        }
        // Auch ohne Turnierform im Kontext: das Turnierfenster reicht das Regelwerk der Veranstaltung herein.
        Veranstaltung v = mitGericht("2027", "Einzel", "OT", 5);
        v.regelwerk.wdsf = "2027";
        v.turniere[0].zulassung = "WDSF";
        v.turniere[0].turnierform = "WDSF WM";
        const auto l = starthinweise(v, v.turniere[0], {});
        QVERIFY(std::any_of(l.begin(), l.end(), [](const Starthinweis &x) { return x.text.find("mindestens 7") != std::string::npos; }));
    }

    // Breitensport (Anhang 8 I.1): nicht nach der TSO, deshalb nur Hinweise ohne ihre Fundstellen.
    void wertungsgerichtImBreitensport()
    {
        Veranstaltung v = mitGericht("2027", "Einzel", "BSW", 4);
        v.wertungsrichter[1].verein.name = v.wertungsrichter[0].verein.name;
        v.starter[0].partner = {"WR", "A", "", ""};
        const std::string h = hinweise(v);
        QCOMPARE(gesperrt(v), std::string());
        QVERIFY2(h.find("TSO") == std::string::npos && h.find("D 8.") == std::string::npos && h.find("F ") != 0 && h.find("\nF ") == std::string::npos, h.c_str());
        for (const char *x : {"Gerade Zahl", "2 Wertungsrichter aus", "A tanzt am selben Tag selbst"})
            QVERIFY2(h.find(x) != std::string::npos, h.c_str());
        QVERIFY(abschlusslageImTurnier(v, v.turniere[0], {}).wertungsgerichtFehler.empty());
        v.turniere[0].wertungsrichterIds.resize(2); // drei bleiben nötig
        QVERIFY(!gesperrt(v).empty());
    }

    // TSO D 11.10: Auch wer in der Startaufstellung eines Teams steht, tanzt an diesem Tag.
    void wertungsrichterTanztImTeam()
    {
        Veranstaltung v = mitGericht("2027", "Einzel", "OT", 5);
        Starter team;
        team.id = 900;
        team.art = StarterArt::Team;
        Aktiver a;
        a.person = {"WR", "A", "", ""};
        a.startet = false;
        team.aufstellung.push_back(a);
        v.starter.push_back(team);
        Turnier liga = v.turniere[0];
        liga.id = 2;
        liga.wettbewerbsart = "Formation";
        liga.turnierform = "LT";
        liga.wertungsrichterIds.clear();
        liga.meldungen.resize(1);
        liga.meldungen[0].starterId = 900;
        v.turniere.push_back(liga);
        QVERIFY2(hinweise(v).find("D 11.10") == std::string::npos, hinweise(v).c_str());
        v.starter.back().aufstellung[0].startet = true;
        QVERIFY2(hinweise(v).find("F Wertungsgericht: Wertungsrichter A tanzt am selben Tag aktiv (TSO D 11.10)") == 0, hinweise(v).c_str());
        QCOMPARE(gesperrt(v), std::string());
        QCOMPARE(abschlusslageImTurnier(v, v.turniere[0], {}).wertungsgerichtFehler.size(), std::size_t(1));
    }

    void nurAnwesendeInErsteRunde()
    {
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        t.meldungen[0].anwesenheit = Anwesenheit::Anwesend;
        t.meldungen[1].anwesenheit = Anwesenheit::Anwesend;
        t.meldungen[2].anwesenheit = Anwesenheit::FehltEntschuldigt;
        QCOMPARE(nummernErsteRunde(t, true), (std::vector<int>{100, 101}));
        QCOMPARE(nummernErsteRunde(t, false), (std::vector<int>{100, 101, 103, 104}));
        QVERIFY(legeErsteRundeAn(t, true));
        QCOMPARE(t.runden[0].art, Rundenart::Endrunde);
    }

    void endrundeMitAusfallUndLift()
    {
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        Runde &r = t.runden[0];
        QCOMPARE(r.art, Rundenart::Endrunde);
        plaetze(t, 0);
        // Nr. 104 (überall Platz 5) gibt ab dem zweiten Tanz auf: dort Platz 5.
        r.ausfaelle.push_back({104, 1, Ausfallart::Aufgabe, false, ""});
        Endrundenauswertung e = werteEndrundeImTurnier(t, r);
        QVERIFY(e.auswertbar);
        QCOMPARE(e.ergebnis.plaetze[4].platz, 5.0);
        // Lift von WR 1 bei Nr. 100 im LW zählt wie Platz 5 – dann ist Platz 5 doppelt.
        r.lifts.push_back({100, "LW", 1});
        e = werteEndrundeImTurnier(t, r);
        QVERIFY(!e.auswertbar);
        r.wertungen[0][4][0] = 1;
        e = werteEndrundeImTurnier(t, r);
        QVERIFY(e.auswertbar);
        QVERIFY(e.hinweise.empty()); // ein Lift ist keine Mehrheit
        r.lifts.push_back({100, "LW", 2});
        r.lifts.push_back({100, "LW", 3});
        r.wertungen[0][4][1] = 1;
        r.wertungen[0][4][2] = 1;
        e = werteEndrundeImTurnier(t, r);
        QVERIFY(enthaelt(e.hinweise, "Lift"));
    }

    void kreuzsummenEingabe()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        Runde &r = t.runden[0];
        r.eingabeart = Eingabeart::Kreuzsumme;
        normalisiere(t);
        QVERIFY(!kreuzrundeUnvollstaendig(t, r).empty());
        r.kreuzsummen = {10, 9, 8, 7, 6, 5, 4, 3};
        QCOMPARE(kreuzrundeUnvollstaendig(t, r), std::string());
        const auto q = qualifizierte(t, 0);
        QVERIFY(!q.empty());
        QCOMPARE(q.front(), 100);
    }

    void nachrueckenBietetNaechstplatzierteAn()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        // Starter 0..5 von allen gekreuzt, 6 und 7 gleich (je 2 WR)
        Runde &r = t.runden[0];
        for (auto &tanz : r.wertungen)
            for (size_t s = 0; s < tanz.size(); ++s)
                for (size_t w = 0; w < tanz[s].size(); ++w)
                    tanz[s][w] = s < 6 ? 1 : (w < 2 ? 1 : 0);
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        QVERIFY(nachrueckKandidaten(t, 1).empty()); // DTV: Der Platz bleibt frei (F5)
        const std::string form = std::exchange(t.turnierform, "WDSF World Open");
        QCOMPARE(nachrueckKandidaten(t, 1), (std::vector<int>{106, 107}));
        t.turnierform = form;
        t.runden[1].wertungen[0][5][0] = 6; // vor dem Nachrücken eingetragen
        rueckeNach(t, 1, {107});
        QCOMPARE(t.runden[1].startnummern.size(), size_t(7));
        QCOMPARE(t.runden[1].startnummern.back(), 107);
        QCOMPARE(t.runden[1].wertungen[0].size(), size_t(7));
        QCOMPARE(t.runden[1].wertungen[0][5][0], 6);
        QCOMPARE(t.runden[1].wertungen[0][6][0], 0);
    }

    void wdsfRueckzugVerhindertNachruecken()
    {
        Veranstaltung v = veranstaltung(3);
        Turnier &t = v.turniere[0];
        t.turnierform = "WDSF World Open";
        Runde vorher;
        vorher.art = Rundenart::Zwischenrunde;
        vorher.startnummern = {100, 101, 102};
        vorher.kreuzsummen = {3, 2, 1};
        vorher.ausfaelle.push_back({101, 0, Ausfallart::Aufgabe, false, ""});
        t.runden.push_back(vorher);
        Runde folge;
        folge.art = Rundenart::Endrunde;
        folge.startnummern = {100};
        t.runden.push_back(folge);

        QVERIFY(nachrueckKandidaten(t, 1).empty());
    }

    void wdsfAufrueckenSkatetOhneDisqualifiziertesPaar()
    {
        Veranstaltung v = veranstaltung(3);
        Turnier &t = v.turniere[0];
        t.turnierform = "WDSF World Open";
        Runde r;
        r.art = Rundenart::Endrunde;
        r.startnummern = {100, 101, 102};
        r.wertungen.assign(2, TanzWertungen(3, std::vector<int>(5)));
        for (auto &tanz : r.wertungen)
            for (std::size_t s = 0; s < tanz.size(); ++s)
                for (int &platz : tanz[s])
                    platz = static_cast<int>(s) + 1;
        r.ausfaelle.push_back({101, 0, Ausfallart::Disqualifikation, false, "Test"});
        t.runden.push_back(r);

        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf != nullptr);
        Regelwerk hb14 = *wdsf;
        hb14.regeln.schalter.dqPlatzEndrunde = "aufruecken";
        const Gesamtergebnis g = gesamtergebnisImTurnier(t, hb14);
        QCOMPARE(g.zeilen.size(), std::size_t(3));
        QCOMPARE(g.zeilen[0].startnummer, 100);
        QCOMPARE(g.zeilen[0].platz, (Platzbereich{1, 1}));
        QCOMPARE(g.zeilen[1].startnummer, 102);
        QCOMPARE(g.zeilen[1].platz, (Platzbereich{2, 2}));
        QCOMPARE(g.zeilen[2].startnummer, 101);
        QCOMPARE(g.zeilen[2].status, Ergebnisstatus::Disqualifiziert);
        QVERIFY(g.zeilen[2].platz.ohnePlatz());
    }

    // Prüfrunde 2, SK-1: Der Gleichstand am Finalschnitt umfasst alle neun Paare. Finale mit 0 geht nicht, mit 9 lässt das
    // Regelwerk nicht zu; ohne weitere Runde stünde das Turnier.
    void wdsfGleichstandOhneMoeglichesFinale()
    {
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf != nullptr);
        for (const char *form : {"WDSF Open", "WDSF WM"}) {
            const auto mitKreuzen = [&](const std::vector<std::vector<int>> &gewaehlt, int paare) {
                Veranstaltung v = veranstaltung(paare);
                Turnier t = v.turniere[0];
                t.turnierform = form;
                t.zulassung = "WDSF";
                t.taenze = {"LW"};
                t.wertungsrichterIds = {1, 2, 3};
                Runde r;
                r.art = Rundenart::Vorrunde;
                r.zuQualifizieren = 6;
                for (int i = 0; i < paare; ++i)
                    r.startnummern.push_back(100 + i);
                r.wertungen.assign(1, TanzWertungen(static_cast<std::size_t>(paare), std::vector<int>(3)));
                for (std::size_t w = 0; w < 3; ++w)
                    for (int i : gewaehlt[w])
                        r.wertungen[0][static_cast<std::size_t>(i - 1)][w] = 1;
                t.runden.push_back(r);
                return t;
            };
            Turnier t = mitKreuzen({{1, 2, 3, 4, 5, 6}, {4, 5, 6, 7, 8, 9}, {1, 2, 3, 7, 8, 9}}, 9);
            const Schnittanalyse a = schnittanalyse(t, 0, *wdsf);
            QCOMPARE(a.optionen.size(), std::size_t(1));
            QCOMPARE(a.optionen[0].paare, 9);
            QVERIFY(a.optionen[0].ziel == Rundenziel::Zwischenrunde);
            QVERIFY(a.optionen[0].zulaessigkeit == Zulaessigkeit::Turnierleitung);
            QCOMPARE(a.vorschlag, -1); // keine stille Wahl
            std::string fehler;
            QVERIFY(!legeNaechsteRundeAn(t, 0, 9, Rundenart::Endrunde, *wdsf, &fehler));
            QVERIFY2(fehler.find("TSO") == std::string::npos && fehler.find("trennt") == std::string::npos, fehler.c_str());
            fehler.clear();
            QVERIFY2(legeNaechsteRundeAn(t, 0, 9, Rundenart::Zwischenrunde, *wdsf, &fehler), fehler.c_str());
            QCOMPARE(t.runden.size(), std::size_t(2));
            QCOMPARE(t.runden[1].startnummern.size(), std::size_t(9));
            QCOMPARE(t.runden[1].zuQualifizieren, 6);

            // Bleibt eine Zahl fürs Finale, gibt es den Ausweg nicht: fünf klar vorn, vier gleich dahinter.
            const Turnier u = mitKreuzen({{1, 2, 3, 4, 5, 6}, {1, 2, 3, 4, 5, 7}, {1, 2, 3, 4, 5, 8}}, 9);
            const Schnittanalyse b = schnittanalyse(u, 0, *wdsf);
            QCOMPARE(b.optionen.size(), std::size_t(2));
            for (const Schnittoption &o : b.optionen)
                QVERIFY(o.ziel == Rundenziel::Endrunde && (o.paare == 5 || o.paare == 8));
        }
        // Auch wo es andere Optionen gibt, nennt eine zu große Zahl keine Regel der TSO.
        Schnittanalyse zuGross;
        zuGross.basis.moeglicheSchnitte = {5, 9};
        zuGross.optionen.push_back({5, Rundenziel::Endrunde, Zulaessigkeit::Turnierleitung, {}});
        const auto gruende = pruefeSchnittwahl(zuGross, 9, Rundenziel::Endrunde);
        QVERIFY(gruende.size() == 1 && gruende[0].find("TSO") == std::string::npos);
    }

    // Prüfrunde 2, SK-2 (TSO F I 6.7.5): Zwei von drei Paaren treten zur Stichrunde nicht an und stehen gemeinsam auf dem
    // letzten Platz, aber nur, wenn ihr Ausfall vermerkt ist. Gleiche Plätze ohne Vermerk bleiben ein Eingabefehler.
    void stichrundeMitZweiAusfaellen()
    {
        Veranstaltung v = veranstaltung(3);
        Turnier &t = v.turniere[0];
        t.turnierform = "OT";
        t.taenze = {"LW"};
        t.wertungsrichterIds = {1, 2, 3};
        QVERIFY(legeErsteRundeAn(t, false));
        t.runden[0].wertungen = {{{1, 3, 2}, {2, 1, 3}, {3, 2, 1}}};
        const Regelwerk &r = tso("2027");
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, r);
        QVERIFY(a.moeglich);
        QCOMPARE(a.startnummern.size(), std::size_t(3));
        QVERIFY(legeStichrundeAn(t, a, "2027-03-01T20:00:00", "Veranstalter", r));
        Stichrunde &s = t.stichrunden[0];

        s.wertungen = {{{1, 1, 1}, {3, 2, 2}, {3, 3, 3}}}; // ein Zettel mit zweimal der 3
        QVERIFY(!werteStichrundeImTurnier(t, s, r).fehler.empty());
        s.wertungen = {{{1, 1, 1}, {3, 3, 3}, {3, 3, 3}}}; // alle Zettel, aber niemand ist als ausgefallen vermerkt
        QVERIFY(!werteStichrundeImTurnier(t, s, r).fehler.empty());
        QVERIFY(stichrundenausfallSaetze(t, s).empty());
        s.ausfaelle = {{102, 0, Ausfallart::NichtAngetreten, false, {}, {}}}; // nur einer vermerkt: Nr. 101 braucht Platz 2
        QVERIFY(!werteStichrundeImTurnier(t, s, r).fehler.empty());

        s.ausfaelle.push_back({101, 0, Ausfallart::NichtAngetreten, false, {}, {}});
        const Stichrundenauswertung w = werteStichrundeImTurnier(t, s, r);
        QVERIFY2(w.fehler.empty(), w.fehler.empty() ? "" : w.fehler.front().c_str());
        for (const std::string &h : w.ergebnis.hinweise)
            QVERIFY2(h.find("mehrfach") == std::string::npos, h.c_str());
        QVERIFY(stichrundeUnvollstaendig(t, s, r).empty());
        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        QCOMPARE(g.zeilen[0].startnummer, 100);
        QCOMPARE(g.zeilen[0].platz, (Platzbereich{1, 1}));
        QCOMPARE(g.zeilen[1].platz, (Platzbereich{2, 3}));
        QCOMPARE(g.zeilen[2].platz, (Platzbereich{2, 3}));
        QCOMPARE(stichrundenausfallSaetze(t, s).size(), std::size_t(2));
        s.wertungen[0][0][2] = 2; // Ausfall steht fest, der dritte Zettel hat keinen Platz 1
        QVERIFY(!werteStichrundeImTurnier(t, s, r).fehler.empty());
        s.wertungen[0] = {{1, 1, 1}, {2, 3, 3}, {3, 3, 3}}; // ein Ausgefallener steht nicht auf dem letzten Platz
        QVERIFY(!werteStichrundeImTurnier(t, s, r).fehler.empty());
    }

    // Prüfrunde 2, SK-2: Wer nicht ausfiel, rückt in der Reihenfolge des Wertungsrichters auf.
    void ausfallInStichrundeRuecktAuf()
    {
        // Spalten: vollständig; die Reihenfolge andersherum; halb eingegeben; ein doppelter Platz.
        TanzWertungen w = {{1, 4, 0, 2}, {2, 3, 1, 1}, {3, 2, 3, 2}, {4, 1, 0, 4}};
        for (std::size_t j = 0; j < 4; ++j)
            setzeAusgefalleneAnsEnde(w, j, {1});
        QCOMPARE(w, (TanzWertungen{{1, 3, 0, 1}, {4, 4, 4, 4}, {2, 2, 2, 1}, {3, 1, 0, 3}}));
        for (std::size_t j = 0; j < 4; ++j)
            setzeAusgefalleneAnsEnde(w, j, {0, 1}); // danach fällt auch das erste Paar aus
        QCOMPARE(w[0], (std::vector<int>{4, 4, 4, 4}));
        QCOMPARE(w[2], (std::vector<int>{1, 2, 2, 1}));
        QCOMPARE(w[3], (std::vector<int>{2, 1, 0, 2}));
    }

    // Prüfrunde 2, SK-2: Der Wertungsrichter hat das fehlende Paar leer gelassen und den Platz freigehalten.
    void ausfallInStichrundeLeeresFeld()
    {
        TanzWertungen w = {{1, 1}, {0, 0}, {3, 2}};
        for (std::size_t j = 0; j < 2; ++j)
            setzeAusgefalleneAnsEnde(w, j, {1});
        QCOMPARE(w, (TanzWertungen{{1, 1}, {3, 3}, {2, 2}}));
    }

    // Prüfrunde 2, WC-1: „WDSF“ in der Zulassung stellt Form, Art und Tänze auf das Regelwerk der WDSF um und zurück.
    void zulassungBestimmtRegelwerk()
    {
        Veranstaltung v;
        Turnier t = vorlageTurnier(v, &tso("2027"));
        const Turnier vorher = t;
        QVERIFY(!passeAnZulassung(v, t)); // DTV bleibt DTV
        QCOMPARE(t.turnierform, vorher.turnierform);
        t.zulassung = "offen, nur WDSF-Paare"; // nur am Anfang zählt es
        QVERIFY(!passeAnZulassung(v, t));
        t.zulassung = "WDSF";
        QVERIFY(passeAnZulassung(v, t));
        QCOMPARE(t.turnierform, std::string("WDSF Open"));
        const Wettbewerbsart *w = regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart);
        QVERIFY(w && w->turnierform(t.turnierform));
        QVERIFY(std::find(w->startgruppen.begin(), w->startgruppen.end(), t.startgruppe) != w->startgruppen.end());
        QVERIFY(!passeAnZulassung(v, t)); // passt schon
        t.zulassung.clear();
        QVERIFY(passeAnZulassung(v, t));
        QCOMPARE(t.turnierform, std::string("OT"));
        QVERIFY(verbandDesTurniers(t) == Verband::DTV);
        t.zulassung = "WDSF";
        t.runden.push_back({});
        QVERIFY(!passeAnZulassung(v, t)); // begonnen
        QCOMPARE(t.turnierform, std::string("OT"));
    }

    // Weniger Paare angetreten, als weiterkommen sollen: Die Runde lässt sich trotzdem abschließen, alle Anwesenden kommen weiter.
    void wdsfSchnittMitAbwesenden()
    {
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf != nullptr);
        const struct { int paare, abwesend, vorgabe, schnitt; } faelle[] = {{8, 3, 6, 5}, {13, 2, 12, 11}, {20, 8, 12, 12}, {20, 9, 12, 11}};
        for (const auto &f : faelle) {
            Veranstaltung v = veranstaltung(f.paare);
            Turnier &t = v.turniere[0];
            t.turnierform = "WDSF World Open";
            Runde r;
            r.art = Rundenart::Zwischenrunde;
            r.zuQualifizieren = f.vorgabe;
            r.eingabeart = Eingabeart::Kreuzsumme;
            for (int i = 0; i < f.paare; ++i) {
                r.startnummern.push_back(100 + i);
                r.kreuzsummen.push_back(i < f.abwesend ? -1 : 100 - i);
                if (i < f.abwesend)
                    r.ausfaelle.push_back({100 + i, 0, Ausfallart::NichtAngetreten, false, "", {}});
            }
            t.runden.push_back(r);
            const Schnittanalyse a = schnittanalyse(t, 0, *wdsf);
            QCOMPARE(a.vorschlag, 0);
            QCOMPARE(a.optionen[0].paare, f.schnitt);
            for (const Qualifikationszeile &z : qualifikationszeilen(t, 0, f.schnitt, *wdsf))
                QVERIFY(!z.gleichstandAmSchnitt);
        }
    }

    // WDSF: Ein disqualifiziertes Paar ist Letzter der Endrunde, gleich wann die Entscheidung fiel; die anderen rücken auf.
    void wdsfDisqualifikationInDerEndrunde()
    {
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf != nullptr);
        for (int abTanz : {0, 1, 2}) { // 2 = nach der Runde, alle Tänze gewertet
            Veranstaltung v = veranstaltung(6);
            Turnier &t = v.turniere[0];
            t.turnierform = "WDSF World Open";
            Runde r;
            r.art = Rundenart::Endrunde;
            r.startnummern = {100, 101, 102, 103, 104, 105};
            r.wertungen.assign(2, TanzWertungen(6, std::vector<int>(5)));
            for (int d = 0; d < 2; ++d)
                for (std::size_t s = 0; s < 6; ++s)
                    for (int &platz : r.wertungen[static_cast<std::size_t>(d)][s])
                        platz = abTanz <= d ? (s == 0 ? 0 : static_cast<int>(s)) : static_cast<int>(s) + 1;
            r.ausfaelle.push_back({100, abTanz, Ausfallart::Disqualifikation, false, "Test", {}});
            t.runden.push_back(r);
            const Gesamtergebnis g = gesamtergebnisImTurnier(t, *wdsf);
            QCOMPARE(g.zeilen.size(), std::size_t(6));
            for (int i = 0; i < 5; ++i) {
                QCOMPARE(g.zeilen[static_cast<std::size_t>(i)].startnummer, 101 + i);
                QCOMPARE(g.zeilen[static_cast<std::size_t>(i)].platz, (Platzbereich{i + 1, i + 1}));
            }
            QCOMPARE(g.zeilen[5].startnummer, 100);
            QCOMPARE(g.zeilen[5].platz, (Platzbereich{6, 6}));
            QCOMPARE(g.zeilen[5].status, Ergebnisstatus::Disqualifiziert);
        }
    }

    // Testqualität Runde 3: Ein Paar, das mitten im Feld nachrückt, verschiebt die schon eingetragenen Kreuze der anderen nicht.
    void nachrueckenMittenImFeld()
    {
        Veranstaltung v = veranstaltung(4);
        Turnier &t = v.turniere[0];
        Runde r;
        r.art = Rundenart::Zwischenrunde;
        r.zuQualifizieren = 2;
        r.startnummern = {100, 102, 103};
        t.runden = {r};
        normalisiere(t);
        for (auto &tanz : t.runden[0].wertungen)
            for (std::size_t i = 0; i < 3; ++i)
                tanz[i][i] = 1; // 100 von A, 102 von B, 103 von C
        Turnier s = t;
        s.runden[0].eingabeart = Eingabeart::Kreuzsumme;
        s.runden[0].kreuzsummen = {3, 7, 5};
        rueckeNach(t, 0, {101});
        QCOMPARE(t.runden[0].startnummern, (std::vector<int>{100, 101, 102, 103}));
        for (const auto &tanz : t.runden[0].wertungen)
            QCOMPARE(tanz, (std::vector<std::vector<int>>{{1, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 1, 0, 0, 0}, {0, 0, 1, 0, 0}}));
        rueckeNach(s, 0, {101});
        QCOMPARE(s.runden[0].kreuzsummen, (std::vector<int>{3, -1, 7, 5}));
    }

    // Ebenso: Kreuze ohne Zettelstand (Import) gelten nur als fertig, wenn jeder Wertungsrichter in jedem Tanz genau die Vorgabe hat.
    void kreuzeOhneZettelstandGenau()
    {
        Veranstaltung v = veranstaltung(4);
        Turnier &t = v.turniere[0];
        Runde r;
        r.art = Rundenart::Vorrunde;
        r.zuQualifizieren = 2;
        r.startnummern = {100, 101, 102, 103};
        t.runden = {r};
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Offen;
        normalisiere(t);
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        for (auto &tanz : t.runden[0].wertungen)
            tanz = {std::vector<int>(5, 1), std::vector<int>(5, 1), std::vector<int>(5, 0), std::vector<int>(5, 0)};
        Runde &x = t.runden[0];
        x.zettelstandBekannt = false;
        QVERIFY(kreuzeOhneZettelstand(t, 0));
        QVERIFY(kreuzabweichungen(t, x, 1).empty());
        x.wertungen[1][2][0] = 1; // ein Kreuz zu viel
        QVERIFY(!kreuzeOhneZettelstand(t, 0));
        QCOMPARE(kreuzabweichungen(t, x, 1).size(), std::size_t(1));
        x.wertungen[1][2][0] = x.wertungen[1][0][0] = 0; // eins zu wenig
        QVERIFY(!kreuzeOhneZettelstand(t, 0));
        QCOMPARE(kreuzabweichungen(t, x, 1).size(), std::size_t(1));
    }

    // Ebenso: Wer sich trotz Rückzug während der Runde qualifiziert, steht in der nächsten als zurückgezogen (WDSF HB 1.22).
    void wdsfRueckzugGehtInDieFolgerunde()
    {
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf != nullptr);
        for (const auto &[form, art, uebernommen] : {std::tuple{"WDSF World Open", Ausfallart::Verletzung, true}, std::tuple{"WDSF World Open", Ausfallart::Aufgabe, true},
                                                     std::tuple{"OT", Ausfallart::Verletzung, false}}) {
            Veranstaltung v = veranstaltung(9);
            Turnier &t = v.turniere[0];
            t.turnierform = form;
            Runde r;
            r.art = Rundenart::Vorrunde;
            r.zuQualifizieren = 6;
            r.eingabeart = Eingabeart::Kreuzsumme;
            for (int nr = 100; nr < 109; ++nr)
                r.startnummern.push_back(nr);
            r.kreuzsummen = {10, 10, 10, 10, 10, 9, 1, 0, 0};
            r.ausfaelle.push_back({105, 1, art, true, "erfunden", {}});
            t.runden = {r};
            normalisiere(t);
            std::string f;
            QVERIFY2(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde, uebernommen ? *wdsf : regelnDesTurniers(v, t), &f), f.c_str());
            const Runde &folge = t.runden[1];
            if (!uebernommen) {
                QVERIFY(folge.ausfaelle.empty());
                continue;
            }
            QVERIFY(std::count(folge.startnummern.begin(), folge.startnummern.end(), 105) == 1);
            QCOMPARE(folge.ausfaelle.size(), std::size_t(1));
            QCOMPARE(folge.ausfaelle[0].startnummer, 105);
            QCOMPARE(folge.ausfaelle[0].abTanz, 0);
            QCOMPARE(int(folge.ausfaelle[0].art), int(art));
            QVERIFY(folge.ausfaelle[0].entschuldigt);
        }
    }

    // WDSF HB 1.22: Der Zurückgezogene steht hinter einem Paar, das mit null Kreuzen getanzt hat.
    void wdsfRueckzugHinterNullKreuzen()
    {
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf != nullptr);
        Veranstaltung v = veranstaltung(4);
        Turnier &t = v.turniere[0];
        t.turnierform = "WDSF World Open";
        Runde vorrunde; // alle vier haben hier getanzt, der Rückzug kommt danach
        vorrunde.art = Rundenart::Vorrunde;
        vorrunde.startnummern = {100, 101, 102, 103};
        t.runden.push_back(vorrunde);
        Runde r;
        r.art = Rundenart::Zwischenrunde;
        r.zuQualifizieren = 2;
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.startnummern = {100, 101, 102, 103};
        r.kreuzsummen = {-1, 0, 10, 10};
        r.ausfaelle.push_back({100, 0, Ausfallart::Verletzung, false, "", {}});
        t.runden.push_back(r);
        Runde folge;
        folge.art = Rundenart::Endrunde;
        folge.startnummern = {102, 103};
        t.runden.push_back(folge);
        const auto aus = ausgeschiedenePaare(t, 1);
        QCOMPARE(aus.size(), std::size_t(2));
        QCOMPARE(aus[0].startnummer, 101);
        QCOMPARE(aus[0].platzVon, 3);
        QCOMPARE(aus[1].startnummer, 100);
        QCOMPARE(aus[1].platzVon, 4);
        QCOMPARE(aus[1].kreuze, 0);
    }

    // Kreuzsummen nach einem übernommenen Rückzug: Die Wertungsrichter vergeben alle Kreuze, eine fehlende Summe fällt auf.
    void wdsfUebernommenerRueckzugUndSumme()
    {
        Veranstaltung v = veranstaltung(4);
        Turnier &t = v.turniere[0];
        t.turnierform = "WDSF World Open";
        Runde r;
        r.art = Rundenart::Zwischenrunde;
        r.zuQualifizieren = 2;
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.startnummern = {100, 101, 102, 103};
        r.ausfaelle.push_back({100, 1, Ausfallart::Verletzung, false, "", {}});
        t.runden = {r, r};
        t.runden[1].ausfaelle[0].abTanz = 0;
        t.runden[1].kreuzsummen = {-1, 0, 10, 10}; // 5 Wertungsrichter × 2 Tänze × 2 Kreuze
        QVERIFY(!kreuzsummenkontrolle(t, t.runden[1]).weichtAb);
        t.runden[1].kreuzsummen = {-1, 0, 10, 9};
        QVERIFY(kreuzsummenkontrolle(t, t.runden[1]).weichtAb);
    }

    // Wer in der Vorgängerrunde nicht antrat, rückt nicht nach.
    void nichtAngetreteneRueckenNichtNach()
    {
        Veranstaltung v = veranstaltung(4);
        Turnier &t = v.turniere[0];
        Runde r;
        r.art = Rundenart::Zwischenrunde;
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.startnummern = {100, 101, 102, 103};
        r.kreuzsummen = {5, 5, -1, 0};
        r.ausfaelle.push_back({102, 0, Ausfallart::NichtAngetreten, false, "", {}});
        t.runden.push_back(r);
        Runde folge;
        folge.art = Rundenart::Endrunde;
        folge.startnummern = {100, 101};
        t.runden.push_back(folge);
        QVERIFY(nachrueckKandidaten(t, 1).empty()); // DTV: niemand rückt nach (F5)
        t.runden[0].ausfaelle.push_back({103, 0, Ausfallart::NichtAngetreten, false, "", {}});
        QVERIFY(nachrueckKandidaten(t, 1).empty());
    }

    void alteDateiSetztAnLetzterRundeAn()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 4);
        QVERIFY(begrenzeSchritt(t));
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Wertung);
        QCOMPARE(t.ablauf.runde, 0);
        QCOMPARE(weiterGesperrt(v, t, {}), std::string()); // vorhandene Kreuze gelten
        t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
        t.ablauf.runde = 5;
        QVERIFY(begrenzeSchritt(t));
        QCOMPARE(t.ablauf.runde, 0);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Wertung);
        t.runden.clear();
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Qualifikation;
        QVERIFY(begrenzeSchritt(t));
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Checkin);
    }

    // Prüfrunde 2026-12-31, R2-UX-1: Im Reiter „Runden“ begonnen, gilt das Turnier nach der letzten Wertung nicht als abgeschlossen.
    void rundeOhneTurnierBeginnenLaeuft()
    {
        Veranstaltung v = veranstaltung(4);
        Turnier &t = v.turniere[0];
        Runde r;
        r.art = Rundenart::Endrunde;
        r.startnummern = {100, 101, 102, 103};
        r.wertungen.assign(2, {{1, 1, 1, 1, 1}, {2, 2, 2, 2, 2}, {3, 3, 3, 3, 3}, {4, 4, 4, 4, 4}});
        t.runden = {r};
        const Turnier alt = t;
        QCOMPARE(turnierstand(t).zustand, Turnierzustand::Abgeschlossen); // ältere Datei ohne Angabe: bleibt, wie sie war
        beginneMitRunde(t, 0);
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Laeuft);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Rundenermittlung);
        QVERIFY(turnierstand(t).zustand != Turnierzustand::Abgeschlossen);
        // Wird die ältere Datei im Ablauf weitergeführt, ist sie auch erst mit dem Turnierende fertig.
        t = alt;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        schrittWeiter(t);
        QVERIFY(turnierstand(t).zustand != Turnierzustand::Abgeschlossen);
        // Ein Abschluss bleibt.
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        beginneMitRunde(t, 0);
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Abgeschlossen);
    }

    // Prüfrunde 2026-12-31, R2-UX-1: Ein getanztes Turnier, auf den freien Seiten nachgetragen (kein Check-in, keine Auslosung,
    // kein bestätigter Zettel), kommt im geführten Ablauf bis zum Turnierende, vor und zurück.
    void nachtragBisZumTurnierende_data()
    {
        QTest::addColumn<QString>("art");
        QTest::addColumn<QString>("form");
        QTest::addColumn<int>("paare");
        QTest::addColumn<int>("wr");
        QTest::addColumn<bool>("ajs");
        QTest::newRow("DTV Einzel") << "Einzel" << "OT" << 9 << 5 << false;
        QTest::newRow("DTV Formation") << "Formation" << "LT" << 8 << 5 << false;
        QTest::newRow("WDSF Einzel") << "Einzel" << "WDSF Open" << 9 << 7 << false;
        QTest::newRow("WDSF Einzel AJS") << "Einzel" << "WDSF World Open" << 9 << 12 << true;
        QTest::newRow("WDSF Formation") << "Formation" << "WDSF WM" << 8 << 10 << true;
    }
    void nachtragBisZumTurnierende()
    {
        QFETCH(QString, art);
        QFETCH(QString, form);
        QFETCH(int, paare);
        QFETCH(int, wr);
        QFETCH(bool, ajs);
        Veranstaltung v = veranstaltung(paare);
        v.datumVon = v.datumBis = "2027-02-06";
        Turnier &t = v.turniere[0];
        t.datum = "2027-02-06";
        t.wettbewerbsart = art.toStdString();
        t.turnierform = form.toStdString();
        const bool formation = art == "Formation";
        t.startgruppe = form.startsWith("WDSF") && !formation ? "Adult" : "Hauptgruppe";
        t.startklasse = formation ? "Regionalliga" : "B";
        t.turnierart = "Latein";
        t.taenze = formation ? std::vector<std::string>{"Vortrag"} : std::vector<std::string>{"Samba", "Rumba"};
        t.wertungsrichterIds.clear();
        v.wertungsrichter.clear();
        for (int i = 1; i <= wr; ++i) {
            v.wertungsrichter.push_back({i, wrKennung(i - 1), "WR " + wrKennung(i - 1)});
            t.wertungsrichterIds.push_back(i);
        }
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Offen;
        const Regelwerk &rw = regelnDesTurniers(v, t);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, rw, &f), f.c_str());
        beginneMitRunde(t, 0);
        QCOMPARE(istAjsRunde(t.runden[0]), ajs);
        for (int ri = 0;; ++ri) {
            QVERIFY(ri < 4);
            Runde &r = t.runden.at(static_cast<std::size_t>(ri));
            normalisiere(t);
            const bool ende = istPlatzierungsrunde(r);
            if (istAjsRunde(r)) {
                r.ajs.toleranz = 100;
                for (int d = 0; d < static_cast<int>(effektiveTaenze(t, r).size()); ++d)
                    for (std::size_t p = 0; p < r.startnummern.size(); ++p)
                        for (int id : effektiveWertungsrichter(t, r)) {
                            const int wert = 900 - 50 * static_cast<int>(p);
                            setzeAjsWerte(r.ajs, d, r.startnummern[p], id, std::vector<int>(ajsSpalten(r.ajs, d).size(), wert));
                        }
            } else {
                for (auto &tanz : r.wertungen)
                    for (std::size_t p = 0; p < tanz.size(); ++p)
                        tanz[p].assign(tanz[p].size(), ende ? static_cast<int>(p) + 1 : static_cast<int>(p) < r.zuQualifizieren);
            }
            if (ajs)
                for (const std::string &x : werteAjsRunde(t, r).fehler)
                    QFAIL(x.c_str());
            if (ri + 1 < static_cast<int>(t.runden.size()))
                continue; // Kleines und Großes Finale entstehen zusammen
            if (ende)
                break;
            const int weiter = !ajs ? r.zuQualifizieren : formation && ri == 0 ? 8 : 6; // WDSF-Formation: alle acht in die zweite Runde
            const Rundenart ziel = zielFuerSchnitt(t, ri, weiter, rw);
            QVERIFY2(ajs ? legeFolgerundeNachAjsAn(t, ri, weiter, ziel, rw, &f) : legeNaechsteRundeAn(t, ri, weiter, ziel, rw, &f), f.c_str());
            beginneMitRunde(t, ri + 1);
            QCOMPARE(t.ablauf.runde, ri + 1); // vorher blieb der Ablauf an der ersten Runde stehen
        }
        QVERIFY(t.runden.size() > 1);
        const auto bisZumEnde = [&](const char *lauf) {
            for (int i = 0; i < 20 && t.ablauf.schritt != Ablaufschritt::Turnierende; ++i) {
                const std::string h = weiterGesperrt(v, t, {});
                QVERIFY2(h.empty(), qPrintable(QStringLiteral("%1, Schritt %2, Runde %3: %4").arg(QLatin1String(lauf)).arg(int(t.ablauf.schritt)).arg(t.ablauf.runde).arg(QString::fromStdString(h))));
                schrittWeiter(t);
                begrenzeSchritt(t);
            }
            QCOMPARE(t.ablauf.schritt, Ablaufschritt::Turnierende);
            QVERIFY(endergebnisFuerUnterlagen(t));
        };
        bisZumEnde("vorwärts");
        if (QTest::currentTestFailed() || ajs) // AJS-Auswahlrunden führt der Dialog der Runde weiter
            return;
        while (t.ablauf.schritt != Ablaufschritt::Checkin) {
            schrittZurueck(t);
            begrenzeSchritt(t);
        }
        bisZumEnde("nach „Zurück“");
    }

    // Ältere Datei ohne Ablaufangabe: „Weiter“ macht aus „unbestimmt“ „läuft“. Auf dem Rückweg gelten ihre Kreuze trotzdem.
    void altdateiNachWeiterUndZurueck()
    {
        Veranstaltung v = veranstaltung(9);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        Runde &r = t.runden[0];
        const auto weiterFrei = [&] { return weiterGesperrt(v, t, {}); };
        for (auto &tanz : r.wertungen)
            for (std::size_t p = 0; p < tanz.size(); ++p)
                tanz[p].assign(tanz[p].size(), static_cast<int>(p) < r.zuQualifizieren);
        QVERIFY(begrenzeSchritt(t));
        QCOMPARE(weiterFrei(), std::string());
        schrittWeiter(t);
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Laeuft);
        schrittZurueck(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Wertung);
        QCOMPARE(weiterFrei(), std::string());
        // Abweichende Kreuzzahl: im alten Zustand angenommen und beendet, also auch hier.
        r.wertungen[0][0][0] = 0;
        r.beendet = "2026-12-19T12:00:00";
        QCOMPARE(weiterFrei(), std::string());
        // In einer neuen Runde fehlen Zettel wirklich: angefangen, einer bestätigt, alle zurückgenommen.
        r.beendet.clear();
        QVERIFY(weiterFrei().find("Zetteln erfasst") != std::string::npos);
        r.wertungen[0][0][0] = 1;
        r.erfassteZettel = {1};
        QVERIFY(weiterFrei().find("1 von 5 Zetteln erfasst") != std::string::npos);
        r.erfassteZettel.clear();
        r.zettelstandBekannt = true;
        QVERIFY(weiterFrei().find("0 von 5 Zetteln erfasst") != std::string::npos);
    }

    // Zurückgenommene Zettel fehlen auch in einer beendeten Runde, deren Zettelstand noch nicht vermerkt war (älterer Stand).
    void zurueckgenommeneZettelFehlen()
    {
        Veranstaltung v = veranstaltung(9);
        Turnier &t = v.turniere[0];
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        QVERIFY(legeErsteRundeAn(t, true));
        beginneMitRunde(t, 0);
        t.ablauf.schritt = Ablaufschritt::Wertung;
        Runde &r = t.runden[0];
        for (auto &tanz : r.wertungen)
            for (std::size_t p = 0; p < tanz.size(); ++p)
                tanz[p].assign(tanz[p].size(), static_cast<int>(p) < r.zuQualifizieren);
        r.erfassteZettel = t.wertungsrichterIds;
        r.beendet = "2026-12-19T12:00:00";
        QCOMPARE(weiterGesperrt(v, t, {}), std::string());
        for (int id : t.wertungsrichterIds)
            setzeZettelErfasst(r, id, false);
        QVERIFY(weiterGesperrt(v, t, {}).find("0 von 5 Zetteln erfasst") != std::string::npos);
    }

    // Ohne benutzten Check-in sperrt die fehlende Losung nicht, die Oberfläche fragt aber nach: bis zur ersten Wertung.
    void losungOhneCheckinWirdGenannt()
    {
        Veranstaltung v = veranstaltung(9);
        Turnier &t = v.turniere[0];
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Offen;
        t.meldungen.back().anwesenheit = Anwesenheit::FehltEntschuldigt; // nur Fehlende vermerkt: ebenso
        QVERIFY(legeErsteRundeAn(t, false));
        beginneMitRunde(t, 0);
        Runde &r = t.runden[0];
        QCOMPARE(weiterGesperrt(v, t, {}), std::string());
        QCOMPARE(losungOhneCheckinOffen(t, r), std::string("Es liegt keine Auslosung vor."));
        Runde vortrag; // DTV-Formation
        vortrag.art = Rundenart::Endrunde;
        vortrag.startnummern = r.startnummern;
        vortrag.einzelvortrag = true;
        QCOMPARE(losungOhneCheckinOffen(t, vortrag), std::string("Die Startfolge ist noch nicht gelost."));
        auslosen(r, 2);
        QCOMPARE(losungOhneCheckinOffen(t, r), std::string());
        r.wrGruppen.resize(2);
        QCOMPARE(losungOhneCheckinOffen(t, r), std::string("Die WR-Gruppen sind noch nicht gelost."));
        r.wertungen[0][0][0] = 1; // gewertet, also getanzt
        QCOMPARE(losungOhneCheckinOffen(t, r), std::string());
        r.wertungen[0][0][0] = 0;
        t.meldungen[0].anwesenheit = Anwesenheit::Anwesend; // mit Check-in sperrt es
        QCOMPARE(losungOhneCheckinOffen(t, r), std::string());
        QVERIFY(!weiterGesperrt(v, t, {}).empty());
    }

    // Vor dem Tanzen bleibt die Auslosung Pflicht, sobald jemand eingecheckt ist.
    void auslosungBleibtPflicht()
    {
        Veranstaltung v = veranstaltung(9);
        Turnier &t = v.turniere[0];
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        QVERIFY(legeErsteRundeAn(t, true));
        beginneMitRunde(t, 0);
        QVERIFY(weiterGesperrt(v, t, {}).find("keine Auslosung") != std::string::npos);
    }

    // Runden ohne „Turnier beginnen“ angelegt (Import, Reiter der Runden): „Zurück“ führt trotzdem bis zum Anfang.
    void zurueckBisZumAnfangOhneBegonnenenAblauf()
    {
        Veranstaltung v = veranstaltung(6);
        Turnier &t = v.turniere[0];
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Offen;
        QVERIFY(legeErsteRundeAn(t, false));
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Unbestimmt);
        const auto zurueck = [&] { // wie AblaufSeite: nach jedem Schritt begrenzen
            schrittZurueck(t);
            begrenzeSchritt(t);
            return t.ablauf.schritt;
        };
        QVERIFY(begrenzeSchritt(t));
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Wertung);
        QCOMPARE(zurueck(), Ablaufschritt::Rundenermittlung);
        QCOMPARE(zurueck(), Ablaufschritt::Checkin);
        // Niemand als anwesend vermerkt: vorwärts geht es mit der vorhandenen Runde.
        QVERIFY(rundenOhneCheckin(t));
        QCOMPARE(weiterGesperrt(v, t, {}), std::string());
        QCOMPARE(zurueck(), Ablaufschritt::Pruefung);
        QCOMPARE(t.runden.size(), size_t(1));
        // Ist jemand vermerkt, gilt die Anwesenheit wieder.
        t.ablauf.schritt = Ablaufschritt::Checkin;
        t.meldungen[0].anwesenheit = Anwesenheit::Anwesend;
        QVERIFY(!rundenOhneCheckin(t));
        QVERIFY(!weiterGesperrt(v, t, {}).empty());
    }

    void fruehererBeginnWirdAngezeigt()
    {
        Veranstaltung v = veranstaltung(4);
        Turnier &t = v.turniere[0];
        t.datum = "2026-12-19";
        t.uhrzeit = "14:00";
        beginneTurnier(t, "2026-12-19T13:40:00");
        QVERIFY(enthaelt(schrittHinweise(v, t, {}, "2026-12-19T13:40:00"), "angesetzten Zeit"));
        QVERIFY(!enthaelt(schrittHinweise(v, t, {}, "2026-12-19T14:01:00"), "angesetzten Zeit"));
        // Prüfrunde 2026-12-31, WC-4: Bei der WDSF entscheidet die Chairperson.
        QVERIFY(enthaelt(schrittHinweise(v, t, {}, "2026-12-19T13:40:00"), "Entscheidung des Turnierleiters"));
        t.zulassung = "WDSF";
        QVERIFY(enthaelt(schrittHinweise(v, t, {}, "2026-12-19T13:40:00"), "Entscheidung der Chairperson"));
        QVERIFY(!enthaelt(schrittHinweise(v, t, {}, "2026-12-19T13:40:00"), "Entscheidung des Turnierleiters"));
    }

    void hoffnungsrundeUndGesetztePaare()
    {
        // VR 10 Paare (100–109) → Hoffnungsrunde der 4 nicht Qualifizierten
        // (106–109) → ER mit den 6 Qualifizierten, 106 aus der Hoffnungsrunde
        // und dem gesetzten Paar 200.
        Veranstaltung v = veranstaltung(10);
        Turnier &t = v.turniere[0];
        Meldung gesetzt;
        gesetzt.starterId = 99;
        gesetzt.startnummer = 200;
        t.meldungen.push_back(gesetzt);
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.startnummern = {100, 101, 102, 103, 104, 105, 106, 107, 108, 109};
        vr.zuQualifizieren = 6;
        Runde hr;
        hr.art = Rundenart::Zwischenrunde;
        hr.startnummern = {106, 107, 108, 109};
        hr.zuQualifizieren = 1;
        Runde er;
        er.art = Rundenart::Endrunde;
        er.startnummern = {100, 101, 102, 103, 104, 105, 106, 200};
        t.runden = {vr, hr, er};
        normalisiere(t);
        for (size_t ri = 0; ri < 2; ++ri)
            for (auto &tanz : t.runden[ri].wertungen)
                for (size_t s = 0; s < tanz.size(); ++s)
                    for (size_t w = 0; w < tanz[s].size(); ++w)
                        tanz[s][w] = w < tanz.size() - s ? 1 : 0;
        {
            // Nur die Hoffnungsrunde angelegt: die Besten fehlen noch.
            Turnier halb = t;
            halb.runden.resize(2);
            QVERIFY(folgerundeOhneBeste(halb, 0));
            QVERIFY(!folgerundeOhneBeste(t, 0));
            QVERIFY(!folgerundeOhneBeste(t, 2));
            // Gewöhnliche Folgerunde, auch wenn das beste Paar verzichtet.
            halb.runden[1].startnummern = {101, 102, 103, 104, 105, 106};
            QVERIFY(!folgerundeOhneBeste(halb, 0));
        }
        QVERIFY(!istHoffnungsrunde(t, 0));
        QVERIFY(istHoffnungsrunde(t, 1));
        QCOMPARE(rundenName(t, 1), std::string("Hoffnungsrunde"));
        QCOMPARE(rundenName(t, 2), std::string("Endrunde"));
        QVERIFY(ausgeschiedenePaare(t, 0).empty()); // alle tanzen weiter (HR oder ER)
        const auto aus = ausgeschiedenePaare(t, 1);
        QCOMPARE(aus.size(), size_t(3));
        QCOMPARE(aus[0].startnummer, 107);
        QCOMPARE(aus[0].platzVon, 9); // 8 Paare in der Endrunde
        QCOMPARE(aus[2].startnummer, 109);
        QCOMPARE(aus[2].platzVon, 11);
        plaetze(t, 2);
        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        QCOMPARE(g.zeilen.size(), size_t(11));
        QCOMPARE(g.zeilen[7].startnummer, 200);
        QCOMPARE(g.zeilen[8].startnummer, 107);
        QCOMPARE(g.zeilen[8].platz.von, 9);
        QCOMPARE(g.zeilen[10].platz.von, 11);
    }

    // Anzeige der Qualifikation: geteilte Plätze, Ausgang und Gleichstand am Teiler.
    void qualifikationszeilenTeilenPlaetze()
    {
        using Lage = Qualifikationszeile::Lage;
        Veranstaltung v = veranstaltung(9);
        Turnier &t = v.turniere[0];
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.eingabeart = Eingabeart::Kreuzsumme;
        for (int i = 0; i < 9; ++i)
            vr.startnummern.push_back(100 + i);
        vr.zuQualifizieren = 6;
        t.runden = {vr};
        normalisiere(t);
        t.runden[0].kreuzsummen = {20, 20, 18, 15, 12, 9, 9, 3, 3};
        const Regelwerk &regeln = regelnDesTurniers(v, t);
        auto platz = [](const Qualifikationszeile &z) { return platzText(z.platz); };

        const auto offen = qualifikationszeilen(t, 0, 0, regeln);
        QCOMPARE(offen.size(), size_t(9));
        QVERIFY(std::all_of(offen.begin(), offen.end(), [](const auto &z) { return z.lage == Lage::Offen; }));

        const auto sieben = qualifikationszeilen(t, 0, 7, regeln);
        QCOMPARE(platz(sieben[0]), std::string("1.–2."));
        QCOMPARE(platz(sieben[1]), std::string("1.–2."));
        QCOMPARE(platz(sieben[2]), std::string("3."));
        QCOMPARE(platz(sieben[5]), std::string("6.–7."));
        QCOMPARE(platz(sieben[8]), std::string("8.–9."));
        QVERIFY(sieben[6].lage == Lage::Weiter && sieben[7].lage == Lage::Ausgeschieden);
        for (size_t i = 0; i < sieben.size(); ++i)
            QCOMPARE(sieben[i].gleichstandAmSchnitt, i == 5 || i == 6); // Teiler 6 liegt zwischen 6. und 7.
        QCOMPARE(sieben[5].gleichstehende, 2);

        // Schnitt darunter: die Gleichstehenden scheiden gemeinsam aus.
        const auto fuenf = qualifikationszeilen(t, 0, 5, regeln);
        QVERIFY(fuenf[4].lage == Lage::Weiter && !fuenf[4].gleichstandAmSchnitt);
        QVERIFY(fuenf[5].lage == Lage::Ausgeschieden && fuenf[5].gleichstandAmSchnitt);
        QCOMPARE(platz(fuenf[5]), std::string("6.–7."));

        // Dieselben Plätze wie Druck und HTML nach dem Anlegen der Folgerunde.
        Runde er;
        er.art = Rundenart::Endrunde;
        er.startnummern = feldDerFolgerunde(t, 0, 7, regeln);
        t.runden.push_back(er);
        for (const AusgeschiedenesPaar &p : ausgeschiedenePaare(t, 0))
            QVERIFY(std::any_of(sieben.begin(), sieben.end(), [&](const auto &z) {
                return z.startnummer == p.startnummer && z.platz == (Platzbereich{p.platzVon, p.platzBis});
            }));
        QVERIFY(qualifikationszeilen(t, 1, 3, regeln).empty()); // Endrunde
    }

    // Direkte Endrunde: Wer die Fläche nie betreten hat, hat keinen Platz; die übrigen stehen lückenlos ab 1.
    void direkteEndrundeOhneAngetretene_data()
    {
        QTest::addColumn<QString>("form");
        QTest::addColumn<QString>("art");
        QTest::addColumn<QList<int>>("weg");
        QTest::addColumn<int>("ab");
        QTest::addColumn<bool>("bleibt");
        QTest::newRow("DTV, eines fehlt") << "OT" << "" << QList<int>{101} << 0 << false;
        QTest::newRow("DTV, zwei fehlen") << "OT" << "" << QList<int>{100, 103} << 0 << false;
        QTest::newRow("DTV, eines übrig") << "OT" << "" << QList<int>{100, 101, 102, 103} << 0 << false;
        QTest::newRow("DTV Solo, zwei übrig") << "OT" << "SoloStdLat" << QList<int>{100, 101, 104} << 0 << false;
        QTest::newRow("WDSF, zwei fehlen") << "WDSF Open" << "" << QList<int>{100, 103} << 0 << false;
        QTest::newRow("nach einem Tanz") << "OT" << "" << QList<int>{104} << 1 << true;
        QTest::newRow("DTV, im ersten Tanz abgebrochen") << "OT" << "" << QList<int>{-104} << 0 << true;
        QTest::newRow("WDSF, im ersten Tanz abgebrochen") << "WDSF Open" << "" << QList<int>{-104} << 0 << true;
        QTest::newRow("Formation, nicht angetreten") << "BL" << "Formation" << QList<int>{104} << 0 << false;
        QTest::newRow("Formation, abgebrochen") << "BL" << "Formation" << QList<int>{-104} << 0 << true;
        QTest::newRow("JMC Solo weiblich, nicht angetreten") << "OT" << "SoloWeiblich" << QList<int>{104} << 0 << false;
        QTest::newRow("JMC Solo weiblich, abgebrochen") << "OT" << "SoloWeiblich" << QList<int>{-104} << 0 << true;
    }
    void direkteEndrundeOhneAngetretene()
    {
        QFETCH(QString, form);
        QFETCH(QString, art);
        QFETCH(QList<int>, weg);
        QFETCH(int, ab);
        QFETCH(bool, bleibt);
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        t.turnierform = form.toStdString();
        QVERIFY(legeErsteRundeAn(t, false));
        t.wettbewerbsart = art.toStdString();
        if (art == "SoloWeiblich")
            t.turnierart = "JMC";
        Runde &r = t.runden[0];
        plaetze(t, 0); // wie abgegeben, mit allen fünf
        for (int &nr : weg) { // negativ: Verletzung auf der Fläche
            r.ausfaelle.push_back({std::abs(nr), ab, nr < 0 ? Ausfallart::Verletzung : Ausfallart::NichtAngetreten, true, ""});
            nr = std::abs(nr);
        }
        const Regelwerk regeln = regelnDesTurniers(v, t);
        const Gesamtergebnis g = gesamtergebnisImTurnier(t, regeln);
        const size_t uebrig = bleibt ? 5 : 5 - static_cast<size_t>(weg.size());
        QCOMPARE(g.zeilen.size(), uebrig);
        for (size_t i = 0; i < uebrig; ++i) {
            QCOMPARE(g.zeilen[i].platz, (Platzbereich{static_cast<int>(i) + 1, static_cast<int>(i) + 1}));
            QCOMPARE(g.zeilen[i].geschlagen, static_cast<int>(uebrig - i) - 1);
            QCOMPARE(weg.contains(g.zeilen[i].startnummer), bleibt && weg.contains(g.zeilen[i].startnummer));
        }
        const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
        QVERIFY(e.auswertbar && e.ergebnis.plaetze.size() == 5 && e.wertungen[0].size() == 5);
        QCOMPARE(endrundenAnzeigefolge(t, r, e.ergebnis.plaetze).size(), uebrig);
        for (size_t i = 0; i < 5; ++i) {
            const bool nie = !bleibt && weg.contains(r.startnummern[i]);
            QCOMPARE(nieGestartet(t, r.startnummern[i]), nie);
            QCOMPARE(e.ergebnis.plaetze[i].platz == 0, nie);
            QCOMPARE(e.wertungen[0][i][0] == 0, nie);
        }
        if (!bleibt) { // eine Disqualifikation kommt dazu: Das Aufrücken rechnet ebenfalls ohne die Fehlenden
            const int dq = g.zeilen.back().startnummer;
            r.ausfaelle.push_back({dq, 1, Ausfallart::Disqualifikation, false, "erfunden"});
            const Gesamtergebnis mit = gesamtergebnisImTurnier(t, regeln);
            QCOMPARE(mit.zeilen.size(), uebrig);
            QVERIFY(std::none_of(mit.zeilen.begin(), mit.zeilen.end(), [&](const Ergebniszeile &z) { return weg.contains(z.startnummer); }));
            if (form.startsWith("WDSF"))
                QCOMPARE(mit.zeilen.front().platz, (Platzbereich{1, 1}));
        }
    }

    // Wer früher getanzt hat und zur Endrunde nicht antritt, behält seinen Platz (F I 6.7.5).
    void spaeterAusgefallenBehaeltPlatz()
    {
        Veranstaltung v = veranstaltung(10);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 6);
        QVERIFY(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde));
        plaetze(t, 1);
        for (auto &tanz : t.runden[1].wertungen) // die übrigen fünf bekommen die Plätze 1 bis 5
            for (size_t s = 0; s < tanz.size(); ++s)
                std::fill(tanz[s].begin(), tanz[s].end(), s == 0 ? 0 : static_cast<int>(s));
        QCOMPARE(t.runden[1].startnummern.front(), 100);
        t.runden[1].ausfaelle.push_back({100, 0, Ausfallart::NichtAngetreten, false, ""});
        QVERIFY(!nieGestartet(t, 100));
        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        QCOMPARE(g.zeilen.size(), size_t(10));
        const auto z = std::find_if(g.zeilen.begin(), g.zeilen.end(), [](const Ergebniszeile &x) { return x.startnummer == 100; });
        QCOMPARE(z->platz, (Platzbereich{6, 6}));
    }

    // Erst nach der Kreuzerfassung bemerkt: Das Paar verschwindet ersatzlos, Kreuzvorgabe und Teiler bleiben.
    void nachDerVorrundeErsatzlosGestrichen_data()
    {
        QTest::addColumn<QString>("form");
        QTest::newRow("DTV") << "OT";
        QTest::newRow("WDSF") << "WDSF Open";
    }
    void nachDerVorrundeErsatzlosGestrichen()
    {
        QFETCH(QString, form);
        Veranstaltung v = veranstaltung(14);
        Turnier &t = v.turniere[0];
        t.turnierform = form.toStdString();
        const Regelwerk regeln = regelnDesTurniers(v, t);
        QVERIFY(legeErsteRundeAn(t, false));
        const int vorgabe = t.runden[0].zuQualifizieren;
        kreuze(t, 0, vorgabe);
        const auto vorher = t.runden[0].wertungen;
        const int schnitt = schnittanalyse(t, 0, regeln).vorschlag;
        QCOMPARE(gestartetePaare(t, t.runden[0]), 14);
        QCOMPARE(trageNichtAngetreteneNach(t, 0, {113}, true), (std::vector<int>{113}));
        QVERIFY(nieGestartet(t, 113) && t.runden[0].wertungen == vorher);
        QCOMPARE(t.runden[0].zuQualifizieren, vorgabe);
        QCOMPARE(schnittanalyse(t, 0, regeln).vorschlag, schnitt);
        QCOMPARE(gestartetePaare(t, t.runden[0]), 13);
        QVERIFY(legeNaechsteRundeAn(t, 0, vorgabe, Rundenart::Endrunde));
        plaetze(t, 1);
        const Gesamtergebnis g = gesamtergebnisImTurnier(t, regeln);
        QCOMPARE(g.zeilen.size(), size_t(13));
        QCOMPARE(g.zeilen.back().platz.bis, 13);
        QCOMPARE(g.zeilen.front().geschlagen, 12);
        QVERIFY(std::none_of(g.zeilen.begin(), g.zeilen.end(), [](const Ergebniszeile &z) { return z.startnummer == 113; }));
        // zurücknehmbar, solange die nächste Runde nicht angelegt ist
        t.runden.pop_back();
        QCOMPARE(trageNichtAngetreteneNach(t, 0, {}, true), (std::vector<int>{113}));
        QVERIFY(!nieGestartet(t, 113) && t.runden[0].ausfaelle.empty());
        QCOMPARE(gestartetePaare(t, t.runden[0]), 14);
    }

    // Am Ende der Runde bemerkt: Aufgestellte Paare haben nicht getanzt (Wunsch aus der Praxis, 2026-12-26).
    void nichtAngetreteneNachDerRundeAustragen()
    {
        Veranstaltung v = veranstaltung(10);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        QVERIFY(ohneJedesKreuz(t.runden[0]).empty()); // vor der Wertung kein Verdacht
        kreuze(t, 0, 6);
        QCOMPARE(ohneJedesKreuz(t.runden[0]), (std::vector<int>{106, 107, 108, 109}));
        t.runden[0].schnitt = 6;
        QCOMPARE(gesamtergebnisImTurnier(t).zeilen.size(), size_t(10));
        // 107 und 109 haben nicht getanzt: kein Platz, nicht geschlagen, der Schnitt bleibt.
        QCOMPARE(trageNichtAngetreteneNach(t, 0, {107, 109}, true), (std::vector<int>{107, 109}));
        QCOMPARE(t.runden[0].schnitt, 6);
        QVERIFY(nieGestartet(t, 107) && !nieGestartet(t, 108));
        QCOMPARE(ohneJedesKreuz(t.runden[0]), (std::vector<int>{106, 108}));
        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        QCOMPARE(g.zeilen.size(), size_t(8));
        for (const Ergebniszeile &z : g.zeilen) {
            QVERIFY(z.startnummer != 107 && z.startnummer != 109);
            if (z.startnummer == 108)
                QCOMPARE(z.platz, (Platzbereich{7, 8}));
        }
        for (const Qualifikationszeile &z : qualifikationszeilen(t, 0, 6, regelnDesTurniers(v, t))) {
            QCOMPARE(z.lage == Qualifikationszeile::Lage::NichtAngetreten, z.startnummer == 107 || z.startnummer == 109);
            QCOMPARE(z.platz.ohnePlatz(), z.startnummer == 107 || z.startnummer == 109);
        }
        // Zurücknehmen, dann ein Paar mit Kreuzen austragen: der Schnitt wird neu vorgeschlagen.
        QCOMPARE(trageNichtAngetreteneNach(t, 0, {107, 100}, false), (std::vector<int>{100, 109}));
        QCOMPARE(t.runden[0].schnitt, 0);
        QVERIFY(!nieGestartet(t, 109) && nieGestartet(t, 100));
        for (const Rundenausfall &a : t.runden[0].ausfaelle)
            QCOMPARE(a.entschuldigt, a.startnummer == 107); // vorhandener Vermerk bleibt, wie er war
        // Eine Disqualifikation bleibt unberührt.
        t.runden[0].ausfaelle.push_back({101, 0, Ausfallart::Disqualifikation, false, "erfunden", {}});
        QVERIFY(!nachtragAenderbar(t.runden[0], 101));
        QCOMPARE(trageNichtAngetreteneNach(t, 0, {101}, false), (std::vector<int>{100, 107}));
        QCOMPARE(t.runden[0].ausfaelle.size(), size_t(1));
    }

    // Wer eine Runde getanzt hat und erst zur nächsten fehlt, bleibt platziert.
    void nichtAngetretenErstInDerZweitenRundeBleibtPlatziert()
    {
        Veranstaltung v = veranstaltung(14);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        kreuze(t, 0, 10);
        QVERIFY(legeNaechsteRundeAn(t, 0, 10, Rundenart::Zwischenrunde));
        kreuze(t, 1, 6);
        QCOMPARE(trageNichtAngetreteneNach(t, 1, {109}, false), (std::vector<int>{109}));
        QVERIFY(!nieGestartet(t, 109));
        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        QCOMPARE(g.zeilen.size(), size_t(14));
        const auto z = std::find_if(g.zeilen.begin(), g.zeilen.end(), [](const Ergebniszeile &x) { return x.startnummer == 109; });
        QCOMPARE(z->platz, (Platzbereich{7, 10})); // F I 6.7.4: kein Kreuz, gleichauf mit den Paaren ohne Kreuz
    }

    void ausfallLaesstTurnierAusfallen()
    {
        Veranstaltung v = veranstaltung(1);
        Turnier &t = v.turniere[0];
        lasseTurnierAusfallen(t, "2026-12-19T12:00:00", "zu wenige Paare");
        QCOMPARE(turnierstand(t).zustand, Turnierzustand::Ausgefallen);
        QCOMPARE(weiterGesperrt(v, t, {}), std::string("Das Turnier fällt aus."));
        const size_t vermerkt = t.ablauf.vermerke.size();
        nimmAusfallZurueck(t, "2026-12-19T12:05:00", "falsches Turnier");
        QVERIFY(turnierstand(t).zustand != Turnierzustand::Ausgefallen);
        QCOMPARE(t.ablauf.vermerke.size(), vermerkt + 1);
        QVERIFY(t.ablauf.vermerke.back().text.find("falsches Turnier") != std::string::npos);
    }

    // Der Check-in öffnet oft Stunden vor dem ersten Tanz: Beginn für Bericht und ESV ist die erste Runde.
    // Befund UX-2 vom 2026-12-31.
    void beginnMitDerErstenRunde()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        beginneTurnier(t, "2026-12-19T08:00:00");
        QCOMPARE(t.ablauf.beginn, std::string());
        QCOMPARE(turnierstand(t).zustand, Turnierzustand::Laeuft);
        QVERIFY(legeErsteRundeAn(t, false));
        schrittWeiter(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Rundenermittlung);
        QCOMPARE(t.ablauf.beginn, std::string());
        beginneErsteRunde(t, "2026-12-19T14:30:00");
        schrittWeiter(t);
        QCOMPARE(t.ablauf.beginn, std::string("2026-12-19T14:30:00"));
        schrittZurueck(t); // Auslosung ansehen: der Beginn bleibt
        beginneErsteRunde(t, "2026-12-19T14:40:00");
        QCOMPARE(t.ablauf.beginn, std::string("2026-12-19T14:30:00"));
        Turnier spaeter = t; // spätere Runden setzen keinen Beginn
        spaeter.ablauf.beginn.clear();
        spaeter.ablauf.runde = 1;
        beginneErsteRunde(spaeter, "2026-12-19T15:00:00");
        QCOMPARE(spaeter.ablauf.beginn, std::string());
        QVERIFY(storniereRunde(t, "2026-12-19T14:45:00")); // ohne Wertung storniert: noch nichts getanzt
        QCOMPARE(t.ablauf.beginn, std::string());
    }

    void fehlstartZuruecknehmen()
    {
        Veranstaltung v = veranstaltung(1);
        Turnier &t = v.turniere[0];
        t.runden.clear();
        beginneTurnier(t, "2026-12-19T12:00:00");
        QCOMPARE(turnierstand(t).zustand, Turnierzustand::Laeuft);
        schrittZurueck(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Pruefung);
        QCOMPARE(turnierstand(t).zustand, Turnierzustand::NichtBegonnen);
        QVERIFY(t.ablauf.beginn.empty());
        // Ausgefallen bleibt beim Blättern ausgefallen.
        beginneTurnier(t, "2026-12-19T12:00:00");
        lasseTurnierAusfallen(t, "2026-12-19T12:01:00", "");
        schrittZurueck(t);
        QCOMPARE(turnierstand(t).zustand, Turnierzustand::Ausgefallen);
        // Abgeschlossen: Zurück bleibt stehen, erst „wieder öffnen“ gibt die Schritte frei.
        nimmAusfallZurueck(t, "2026-12-19T12:02:00", "");
        schliesseTurnierAb(t, "2026-12-19T13:00:00");
        schrittZurueck(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Turnierende);
        oeffneTurnierWieder(t, "2026-12-19T13:05:00", "Zahlendreher");
        schrittZurueck(t);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Endrundenergebnis);
    }
};

QTEST_APPLESS_MAIN(TstAuswertung)
#include "tst_auswertung.moc"

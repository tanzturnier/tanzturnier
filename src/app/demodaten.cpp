#include "demodaten.h"

#include "kern/ablauf.h"
#include "kern/auslosung.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <vector>

namespace tz {

namespace {

constexpr int kPaare = 9;

Veranstaltung rahmen()
{
    Veranstaltung v;
    v.titel = "Herbstpokal Musterstadt 2026";
    v.datumVon = "2026-12-19";
    v.datumBis = "2026-12-19";
    v.turnierstaette = {"Sporthalle am Lindenpark", "Lindenallee 12", "12345", "Musterstadt"};
    v.veranstalter.name = "TSC Blau-Gold Musterstadt";
    v.veranstalter.ltv = "LTV Beispiel";
    v.ausrichter = v.veranstalter;
    v.startnummernModus = StartnummernModus::Einheitlich;
    Flaeche flaeche;
    flaeche.id = 1;
    flaeche.kuerzel = "A";
    flaeche.belag = "Parkett";
    flaeche.laenge = 18;
    flaeche.breite = 14;
    flaeche.halle = "Große Halle";
    v.flaechen.push_back(flaeche);
    return v;
}

void legeOffizielleAn(Veranstaltung &v)
{
    const char *const offizielle[][3] = {{"Turnierleiter", "Gerd Sommerfeld", "TSC Rheinufer"},
                                         {"Beisitzer", "Karin Wendt", "Tanzclub Südstadt"},
                                         {"Protokoll", "Bernd Ahlers", "TSC Blau-Gold Musterstadt"}};
    for (int i = 0; i < 3; ++i) {
        Funktionaer f;
        f.id = i + 1;
        f.funktion = offizielle[i][0];
        f.name = offizielle[i][1];
        f.verein.name = offizielle[i][2];
        f.verein.nation = "GER";
        v.funktionaere.push_back(f);
    }
}

Turnier erstesTurnier()
{
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "C";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
    t.datum = "2026-12-19";
    t.uhrzeit = "10:00";
    t.zulassung = "offen";
    t.flaecheId = 1;
    t.rollen.turnierleiterId = 1;
    t.rollen.beisitzerIds = {2};
    t.rollen.protokollIds = {3};
    return t;
}

// Zentrale Liste: sieben Wertungsrichter, fünf davon in Turnier 1.
void legeWertungsrichterAn(Veranstaltung &v, Turnier &t)
{
    const char *const wr[][2] = {{"Petra Lindner", "Tanzclub Südstadt"},
                                 {"Holger Brandt", "TSC Rheinufer"},
                                 {"Sabine Ostermann", "TC Grün-Weiß Talheim"},
                                 {"Frank Weidemann", "Tanzsportgemeinschaft Waldrand"},
                                 {"Ulrike Haas", "Club Tanzkreis Bergdorf"},
                                 {"Martin Kühl", "TSC Rheinufer"},
                                 {"Doris Albers", "Tanzclub Südstadt"}};
    for (int i = 0; i < 7; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = wrKennung(i);
        w.name = wr[i][0];
        w.verein.name = wr[i][1];
        v.wertungsrichter.push_back(w);
        if (i < 5)
            t.wertungsrichterIds.push_back(w.id);
    }
}

int neuerStarter(Veranstaltung &v, const char *const *p)
{
    Starter s;
    s.id = naechsteId(v.starter);
    s.partner.vorname = p[0];
    s.partner.nachname = p[1];
    s.partnerin.vorname = p[2];
    s.partnerin.nachname = p[3];
    s.verein.name = p[4];
    s.globaleNummer = 10 + s.id;
    v.starter.push_back(s);
    return s.id;
}

// Neun Paare; alle tanzen die Vorrunde, die ersten sechs die Endrunde.
void meldePaare(Veranstaltung &v, Turnier &t, Runde &vorrunde, Runde &endrunde)
{
    const char *const paare[][5] = {
        {"Lukas", "Berger", "Mia", "Vogt", "TSC Blau-Gold Musterstadt"},
        {"Jonas", "Keller", "Lea", "Hartmann", "TC Rot-Weiß Beispielhausen"},
        {"Felix", "Brandner", "Sophie", "Lorenz", "Tanzsportclub Am See"},
        {"David", "Sommer", "Emma", "Kraus", "TSC Blau-Gold Musterstadt"},
        {"Tim", "Albrecht", "Hannah", "Peters", "Grün-Gold-Club Nordheim"},
        {"Paul", "Winter", "Clara", "Engel", "TC Rot-Weiß Beispielhausen"},
        {"Moritz", "Frank", "Lina", "Schuster", "Tanzsportclub Am See"},
        {"Niklas", "Roth", "Ida", "Baumann", "Grün-Gold-Club Nordheim"},
        {"Erik", "Seidel", "Nora", "Fuchs", "TSC Blau-Gold Musterstadt"}};
    for (int i = 0; i < kPaare; ++i) {
        Meldung m;
        m.starterId = neuerStarter(v, paare[i]);
        m.startnummer = 10 + m.starterId;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
        vorrunde.startnummern.push_back(m.startnummer);
        if (i < 6)
            endrunde.startnummern.push_back(m.startnummer);
    }
}

// Vorrunde: jeder Wertungsrichter setzt je Tanz genau 6 Kreuze. Meist für
// Nr. 11–16; in einigen Fällen tauscht er eines davon gegen Nr. 17–19.
// So kommen Nr. 11–16 mit deutlichem Abstand weiter.
void werteVorrunde(Runde &vorrunde)
{
    vorrunde.wertungen.assign(5, TanzWertungen(kPaare, std::vector<int>(5, 0)));
    for (int d = 0; d < 5; ++d)
        for (int w = 0; w < 5; ++w) {
            auto &tanz = vorrunde.wertungen[static_cast<size_t>(d)];
            for (int i = 0; i < 6; ++i)
                tanz[static_cast<size_t>(i)][static_cast<size_t>(w)] = 1;
            if ((w + d) % 3 == 0) {
                tanz[static_cast<size_t>((w + 2 * d) % 6)][static_cast<size_t>(w)] = 0;
                tanz[static_cast<size_t>(6 + (2 * w + d) % 3)][static_cast<size_t>(w)] = 1;
            }
        }
}

void werteEndrunde(Runde &r)
{
    // Zielreihenfolge je Tanz (Index ins Starterfeld). Nr. 12 und 13 kommen
    // auf dieselbe Summe; Regel 10 gibt Nr. 13 den zweiten Platz.
    const int ziel[5][6] = {{1, 0, 2, 3, 4, 5},
                            {0, 2, 1, 3, 4, 5},
                            {0, 2, 1, 3, 5, 4},
                            {0, 2, 1, 4, 3, 5},
                            {0, 3, 4, 1, 2, 5}};
    // Drei Wertungsrichter je Tanz werten genau so, zwei vertauschen je ein
    // benachbartes Paar – so gibt es echte Mehrheiten statt Einstimmigkeit.
    r.wertungen.assign(5, TanzWertungen(6, std::vector<int>(5, 0)));
    for (int d = 0; d < 5; ++d) {
        for (int w = 0; w < 5; ++w) {
            int folge[6];
            std::copy(std::begin(ziel[d]), std::end(ziel[d]), folge);
            if (w == d % 5)
                std::swap(folge[d % 5], folge[d % 5 + 1]);
            if (w == (d + 2) % 5)
                std::swap(folge[(d + 3) % 5], folge[(d + 3) % 5 + 1]);
            for (int platz = 0; platz < 6; ++platz)
                r.wertungen[static_cast<size_t>(d)][static_cast<size_t>(folge[platz])][static_cast<size_t>(w)] = platz + 1;
        }
    }
}

// Turnier 2: Nr. 11 und 12 starten auch hier (dieselbe Nummer), dazu drei
// weitere Paare. Drei Wertungsrichter aus der zentralen Liste, noch keine Runde.
Turnier zweitesTurnier(Veranstaltung &v)
{
    Turnier b;
    b.id = 2;
    b.wettbewerbsart = "Einzel";
    b.turnierform = "OT";
    b.startgruppe = "Hauptgruppe";
    b.startklasse = "B";
    b.turnierart = "Standard";
    b.taenze = v.turniere.front().taenze;
    b.datum = "2026-12-19";
    b.uhrzeit = "14:30";
    b.flaecheId = 1;
    b.wertungsrichterIds = {1, 6, 7};
    b.rollen.turnierleiterId = 1;
    const char *const weitere[][5] = {{"Jan", "Wolff", "Marie", "Kaiser", "TC Rot-Weiß Beispielhausen"},
                                      {"Ben", "Arnold", "Lotta", "Graf", "Tanzsportclub Am See"},
                                      {"Max", "Pohl", "Frieda", "Busch", "Grün-Gold-Club Nordheim"}};
    for (int id : {1, 2}) {
        Meldung m;
        m.starterId = id;
        m.startnummer = 10 + id;
        b.meldungen.push_back(m);
    }
    for (const auto &p : weitere) {
        Meldung m;
        m.starterId = neuerStarter(v, p);
        m.startnummer = 10 + m.starterId;
        b.meldungen.push_back(m);
    }
    return b;
}

} // namespace

Veranstaltung demoVeranstaltung()
{
    Veranstaltung v = rahmen();
    legeOffizielleAn(v);
    Turnier t = erstesTurnier();
    legeWertungsrichterAn(v, t);
    Runde vorrunde, endrunde;
    vorrunde.art = Rundenart::Vorrunde;
    vorrunde.zuQualifizieren = 6;
    endrunde.art = Rundenart::Endrunde;
    meldePaare(v, t, vorrunde, endrunde);
    werteVorrunde(vorrunde);
    werteEndrunde(endrunde);
    t.runden = {vorrunde, endrunde};
    v.turniere.push_back(t);
    v.turniere.push_back(zweitesTurnier(v));
    return v;
}

Veranstaltung druckDemo()
{
    Veranstaltung v = demoVeranstaltung();
    Turnier &t = v.turniere[0];
    Runde &vr = t.runden[0];
    vr.auslosung.gruppen = loseGruppen(vr.startnummern, static_cast<int>(effektiveTaenze(t, vr).size()), 2, 42);
    vr.auslosung.herkunft = Losherkunft::Ausgelost;
    vr.auslosung.startwert = 42;
    vr.auslosung.zeitpunkt = "2026-12-19T09:40:00";
    // Erfundene Kennungen für die Beispiel-Ausdrucke: Turnierkürzel
    // (Wasserzeichen), Turniernummer und Verbands-IDs (Kennzeile der WR-Zettel),
    // zweibuchstabige WR-Kürzel wie veranstaltungsweit vergeben.
    t.kuerzel = "HC";
    t.turnierNummer = "990001";
    for (std::size_t i = 0; i < v.wertungsrichter.size(); ++i) {
        Wertungsrichter &w = v.wertungsrichter[i];
        w.kennung = std::string(1, char('A' + i)) + std::string(1, char('M' + i));
        w.verbandsId = "WR-" + std::to_string(90001 + i);
    }
    Panel p;
    p.id = 1;
    p.name = "Panel Vormittag";
    for (std::size_t i = 0; i < v.wertungsrichter.size() && i < 5; ++i)
        p.wertungsrichterIds.push_back(v.wertungsrichter[i].id);
    v.panels.push_back(p);
    return v;
}

} // namespace tz

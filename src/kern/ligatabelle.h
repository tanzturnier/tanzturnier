// Ligatabelle (Rangliste) einer Saison über mehrere Ligaturniere: Summe der
// Platzziffern, bei Gleichstand Skating mit den Ligaturnieren als Tänzen (Regeln 10
// und 11). Zuerst für JMC-Formationen (TSO 2027 I 23.1, Beschluss 139). Welche
// Turniere eine Rangliste haben und nach welchen Zahlen, steht in der Regeldatei
// (Ablauf → „rangliste“); eine weitere Formationsart braucht dort nur den Eintrag.
//
// Die Ligaturniere liegen in verschiedenen Veranstaltungsdateien. Die Zusammenstellung
// hält deshalb je Turnier, was sie zum Rechnen braucht (Platzziffern, Wertungen für
// Regel 11), und kommt später ohne die fremden Dateien aus.
//
// Auslegungen L-A1 ff.: docs/wettbewerbsarten/jmc.md, Abschnitt 9.
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <optional>
#include <string>
#include <vector>

namespace tz {

enum class Ligastatus { Offen, Ertanzt, Abbruch, Disqualifiziert, NichtAngetreten };
// Woher die Wertungen für Regel 11 stammen (I 23.1.3).
enum class Ligawertung {
    Keine,       // unbekannt (von Hand ergänztes Turnier): Regel 11 ist damit nicht rechenbar
    Finale,      // Plätze der Endrunde
    Kreuze,      // Kreuz = Kreuzvorgabe der Runde, kein Kreuz = Zahl der Starter der Runde
    LetzterPlatz // disqualifiziert oder nicht angetreten: jeder Wertungsrichter wie der letzte Platz
};

struct Ligateilnehmer {
    int startnummer = 0;
    std::string name, verein;
    std::string teamId;      // Mannschafts-ID der ESV, leer = unbekannt
    int formationId = 0;     // Zeile der Tabelle; 0 = zählt nicht mit
    bool vonHand = false;    // Zuordnung von Hand gewählt, bleibt beim Neueinlesen
    Ligastatus status = Ligastatus::Offen;
    int zehntel = 0;         // Platzziffer × 10 (35 = 3,5); im Handturnier bei NichtAngetreten gerechnet
    Ligawertung wertung = Ligawertung::Keine;
    std::vector<int> wertungen; // je Wertungsrichter (und Tanz) ein Platz
    bool platzierungsrunde = false; // Kreuze der Vorrunde, obwohl danach die Platzierungsrunde getanzt wurde
};

struct Ligaturnier {
    std::string titel, datum, ort; // Datum ISO 8601
    std::string startgruppe, liga;
    std::string turnierNummer;     // ESV
    std::string regelwerk;         // „TSO 2027“
    std::string datei;             // leer = von Hand ergänzt
    int turnierId = 0;             // in der Datei
    int gestartet = 0;             // angetretene Formationen
    std::vector<Ligateilnehmer> teilnehmer;
    bool vonHand() const { return datei.empty(); }
};

struct Ligaformation {
    int id = 0;
    std::string name, verein, teamId;
    bool vonHand = false;       // selbst angelegt: bleibt auch ohne Turnier stehen
    bool ausserWertung = false; // steht nicht in der Tabelle (z. B. aus der Liga zurückgezogen)
};

struct Ligaregeln {
    int turniereVon = 0, turniereBis = 0;
    int nichtAngetretenZuschlag = 0;
    int abstiegAbNichtAntritten = 0;
    std::string abstiegFundstelle;
    std::vector<std::string> fundstellen;
    std::string regelwerk; // „TSO 2027“
};

struct Ligazusammenstellung {
    std::string titel;
    Ligaregeln regeln;
    std::vector<Ligaformation> formationen;
    std::vector<Ligaturnier> turniere;
};

// --- Turniere einlesen --------------------------------------------------------

// Zahlen für die Rangliste aus dem Ablauf des Turniers; leer = dafür gibt es keine
// Rangliste. Ein Turnier mit älterer Regelrevision nimmt die angemeldete Fassung.
std::optional<Ligaregeln> ligaregelnImTurnier(const Veranstaltung &v, const Turnier &t);
// Für eine Tabelle, die mit einem Turnier von Hand beginnt: JMC-Ligaturnier an diesem Tag.
std::optional<Ligaregeln> ligaregelnJmc(const std::string &datum);
// Warum ein Ligaturnier (ligaregelnImTurnier) noch nicht eingelesen werden kann; leer = es geht.
std::string ligaturnierHindernis(const Veranstaltung &v, const Turnier &t);
// Nur wenn beides passt. `datei` kommt unverändert ins Ergebnis.
Ligaturnier leseLigaturnier(const Veranstaltung &v, const Turnier &t, const std::string &datei);

// --- Zusammenstellung bearbeiten -------------------------------------------------

// Fügt ein Turnier an, ordnet die Formationen zu und sortiert nach Datum. Leer = gut,
// sonst der Grund (schon enthalten).
std::string fuegeLigaturnierHinzu(Ligazusammenstellung &z, Ligaturnier t);
// Ersetzt ein eingelesenes Turnier; Zuordnungen von Hand bleiben.
void aktualisiereLigaturnier(Ligazusammenstellung &z, std::size_t turnier, Ligaturnier neu);
void entferneLigaturnier(Ligazusammenstellung &z, std::size_t turnier);
// Mannschafts-ID, sonst Name und Verein (ohne Groß/klein, Leerzeichen); nur Teilnehmer ohne Zeile und
// ohne Handzuordnung. Zwei verschiedene IDs sind nie dieselbe Formation.
void ordneFormationenZu(Ligazusammenstellung &z);
inline constexpr int kNeueFormation = -1;
// Zuordnung von Hand: Formation, kNeueFormation oder 0 (zählt nicht mit). Leer = gut; sonst der
// Grund (die Formation steht in diesem Turnier schon bei einem anderen Teilnehmer).
std::string setzeLigazuordnung(Ligazusammenstellung &z, std::size_t turnier, std::size_t teilnehmer, int formationId);
int neueLigaformation(Ligazusammenstellung &z, const std::string &name, const std::string &verein);
// Handturnier: „3“, „3,5“, „n“ (nicht angetreten), leer = offen. Leer = gut, sonst der Grund.
std::string setzeLigaplatzziffer(Ligazusammenstellung &z, std::size_t turnier, int formationId, const std::string &text);

const Ligaformation *findeLigaformation(const Ligazusammenstellung &z, int id);
std::string ligaturnierName(const Ligaturnier &t); // Titel, sonst Ort

// Namen vergleichen: klein, ohne Leerzeichen, auch Umlaute. Auch für die Serienwertung.
std::string vergleichsform(const std::string &s);

// --- Auswerten --------------------------------------------------------------------

struct Ligazelle {
    Ligastatus status = Ligastatus::Offen;
    int zehntel = 0;
    bool nichtGemeldet = false; // steht nicht in der Startliste, zählt als nicht angetreten
};
struct Ligazeile {
    int formationId = 0;
    std::vector<Ligazelle> zellen; // je Turnier
    int summe = 0;                 // Zehntel
    Platzbereich platz;            // ohne Platz, solange eine Platzziffer fehlt
    int regel = 9;                 // 9, 10, 11
    bool offen = false;            // Regel 11 nötig, aber Wertungen fehlen: der Bereich ist keine Entscheidung
    std::string begruendung;       // nur bei Gleichstand der Summe
};
// Ein Gleichstand zum Nachlesen: Überschrift und je Schritt eine Zeile.
struct Ligagleichstand {
    std::string titel;
    std::vector<std::string> schritte;
};
struct Ligatabelle {
    std::vector<Ligazeile> zeilen; // bester Platz zuerst
    std::vector<Ligagleichstand> gleichstaende;
    std::vector<std::string> hinweise;
    bool vollstaendig = false;     // alle Platzziffern da
};
Ligatabelle werteLiga(const Ligazusammenstellung &z);

// „3“, „3,5“, „11 n“ (nicht angetreten), „8 D“, „7 A“ (abgebrochen), „–“ (offen).
std::string ligazellenText(const Ligazelle &c);

} // namespace tz

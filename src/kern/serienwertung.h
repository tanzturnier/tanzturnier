// Serienwertung der Turnierserien Senioren Gold Cup und Senioren Diamond Cup über mehrere
// Veranstaltungen (TSO 2027 F I 4.12.5 bis 4.12.7, 4.13.2, Punkte nach F I 9.1): Punkte je
// Platz, die Hälfte der Qualifikationsturniere zählt, das Abschlussturnier doppelt. Tabelle,
// Faktoren und Startgruppen stehen in der Regeldatei (`regeln.turnierserien`).
//
// Aufbau wie bei der Ligatabelle (kern/ligatabelle.h): Die Turniere liegen in verschiedenen
// Veranstaltungsdateien, die Zusammenstellung hält je Turnier die Plätze und kommt später ohne
// die fremden Dateien aus.
//
// Auslegungen SW-1 ff.: docs/wettbewerbsarten/senioren-serien.md.
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <optional>
#include <string>
#include <vector>

namespace tz {

enum class Serienstatus {
    Platziert,
    Disqualifiziert, // teilgenommen, ohne Platz und ohne Punkte
    NichtAngetreten  // gemeldet, nicht teilgenommen
};

struct Serienteilnehmer {
    int startnummer = 0;
    std::string name, verein;
    std::string starterId;  // Starter-ID der ESV, leer = unbekannt
    int paarId = 0;         // Zeile der Wertung; 0 = zählt nicht mit
    bool vonHand = false;   // Zuordnung von Hand gewählt, bleibt beim Neueinlesen
    Serienstatus status = Serienstatus::Platziert;
    int platz = 0;          // bei Platzgleichheit der bessere Platz (F I 9.1.1)
};

struct Serienturnier {
    std::string titel, datum, ort; // Datum ISO 8601
    std::string startgruppe;
    std::string turnierNummer;     // ESV
    std::string regelwerk;         // „TSO 2027“
    std::string datei;             // leer = von Hand ergänzt
    int turnierId = 0;             // in der Datei
    bool abschluss = false;        // Abschlussturnier statt Qualifikation
    std::vector<Serienteilnehmer> teilnehmer;
    bool vonHand() const { return datei.empty(); }
};

struct Serienpaar {
    int id = 0;
    std::string name, verein, starterId;
    bool vonHand = false;       // selbst angelegt: bleibt auch ohne Turnier stehen
    bool ausserWertung = false; // steht nicht in der Wertung
};

struct Serienzusammenstellung {
    std::string titel;
    std::string startgruppe;   // „Senioren Gold“, „Senioren Diamond“; leer = noch kein Turnier
    Serienregeln regeln;       // Abbild aus der Regeldatei
    std::string regelwerk;     // „TSO 2027“
    int qualifikationen = 0;   // Zahl der Qualifikationsturniere der Serie (legt die Sportkommission fest, F I 4.12.2)
    std::vector<Serienpaar> paare;
    std::vector<Serienturnier> turniere;
};

// --- Turniere einlesen --------------------------------------------------------

// Regeln der Serie, zu der das Turnier nach seiner Startgruppe gehört; leer = zu keiner.
// Ein Turnier mit älterer Regelrevision nimmt die angemeldete Fassung.
std::optional<Serienregeln> serienregelnImTurnier(const Veranstaltung &v, const Turnier &t);
// Regeln am Tag `datum`, für eine Wertung, die mit einem Turnier von Hand beginnt.
std::optional<Serienregeln> serienregelnAm(const std::string &datum, std::string *regelwerk = nullptr);
// Warum das Turnier noch nicht eingelesen werden kann; leer = es geht.
std::string serienturnierHindernis(const Veranstaltung &v, const Turnier &t);
// Nur wenn beides passt. `datei` kommt unverändert ins Ergebnis.
Serienturnier leseSerienturnier(const Veranstaltung &v, const Turnier &t, const std::string &datei);

// --- Zusammenstellung bearbeiten -------------------------------------------------

// Fügt ein Turnier an, ordnet die Paare zu und sortiert nach Datum. Leer = gut, sonst der Grund
// (schon enthalten, andere Serie, zweites Abschlussturnier); dann bleibt `z` unverändert.
std::string fuegeSerienturnierHinzu(Serienzusammenstellung &z, Serienturnier t);
// Ersetzt ein eingelesenes Turnier; Zuordnungen von Hand und „Abschluss“ bleiben.
void aktualisiereSerienturnier(Serienzusammenstellung &z, std::size_t turnier, Serienturnier neu);
void entferneSerienturnier(Serienzusammenstellung &z, std::size_t turnier);
// Macht das Turnier zum Abschlussturnier (das bisherige wird Qualifikation) oder nimmt es zurück.
void setzeAbschlussturnier(Serienzusammenstellung &z, std::size_t turnier, bool abschluss);
inline constexpr int kNeuesSerienpaar = -1;
// Zuordnung von Hand: Paar, kNeuesSerienpaar oder 0 (zählt nicht mit). Leer = gut, sonst der Grund.
std::string setzeSerienzuordnung(Serienzusammenstellung &z, std::size_t turnier, std::size_t teilnehmer, int paarId);
int neuesSerienpaar(Serienzusammenstellung &z, const std::string &name, const std::string &verein);
// Handturnier: „3“ (auch „3.“ und die Anzeige „3. / 72“), „D“ disqualifiziert, leer = nicht dabei.
// Leer = gut, sonst der Grund.
std::string setzeSerienplatz(Serienzusammenstellung &z, std::size_t turnier, int paarId, const std::string &text);

const Serienpaar *findeSerienpaar(const Serienzusammenstellung &z, int id);
std::string serienturnierName(const Serienturnier &t); // Ort, sonst Titel

// --- Auswerten --------------------------------------------------------------------

struct Serienzelle {
    bool teilgenommen = false;
    Serienstatus status = Serienstatus::NichtAngetreten;
    int platz = 0;
    int punkte = 0;          // beim Abschluss schon doppelt
    bool gestrichen = false; // schlechtere Wertung, zählt nicht (F I 4.12.6)
};
struct Serienzeile {
    int paarId = 0;
    std::vector<Serienzelle> zellen; // je Turnier
    int summe = 0;
    Platzbereich platz;              // gleiche Punkte = geteilter Platz
};
struct Serienwertung {
    std::vector<Serienzeile> zeilen; // bester Platz zuerst
    std::vector<std::string> hinweise;
    int gewertet = 0;        // so viele Qualifikationsturniere zählen höchstens
    bool endgueltig = false; // alle Qualifikationen und der Abschluss da
};
Serienwertung werteSerie(const Serienzusammenstellung &z);

// Punkte für einen Platz (F I 9.1), ohne Verdopplung.
int serienpunkte(const Serienregeln &r, int platz);
// „3. / 72“, gestrichen „(3. / 72)“, „D / 0“, leer = nicht teilgenommen.
std::string serienzellenText(const Serienzelle &c);

} // namespace tz

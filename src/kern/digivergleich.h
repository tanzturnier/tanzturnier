// Vergleich der digital abgegebenen Wertungsbögen mit den gültigen Wertungen
// (docs/digitale-wertung.md, „Abgleich der digitalen Wertung“).
//
// Beantwortet je Runde: Gilt noch, was der Wertungsrichter zuletzt am Gerät
// abgegeben hat? Rein rechnend; die Abgaben und Ereignisse liefert der
// Digi-Dienst aus Protokoll und Ablage (DigiDienst::vergleichsdaten), gedruckt
// wird in druck/digilisten.h.
#pragma once

#include "kern/modell.h"

#include <optional>
#include <string>
#include <vector>

namespace tz {

// Eine Wertung in der Schreibweise des Modells. Kreuzrunde: wert 1/0, Endrunde:
// Platz (0 = leer), AJS: Hundertstel, -1 = leer, je nach Tanz und Verfahren dazu wert2 bis wert4.
struct DigiWert {
    int wert = 0;
    int wert2 = -1;
    bool lift = false;
    int wert3 = -1, wert4 = -1; // AJS 24 im Solotanz, Vorträge mit mehr als zwei Kriterien
    int wert5 = -1;
    bool operator==(const DigiWert &) const = default;
};

struct DigiZelle {
    int tanz = 0; // Index in den Tänzen der Runde
    int startnummer = 0;
    DigiWert alt, neu;
};

// Abgesendeter Bogen, Form wie server/digidienst.h (DigiBogen).
struct DigiAbgabe {
    int runde = 0, wertungsrichterId = 0;
    int tanz = -1; // AJS: ein Bogen je Tanz; -1 = ganze Runde
    long long ms = 0; // ms seit Epoche
    bool uebernommen = true;
    std::vector<int> startnummern;
    std::vector<std::string> taenze;
    std::vector<std::vector<int>> werte, werte2, lifts;
    std::vector<std::vector<int>> punkte = {}; // je Wertungsgebiet (Formation); nicht Teil der Wertung in der Runde
    long long nr = 0;     // laufende Nummer im Protokoll; ordnet auch bei verstellter Uhr, 0 = unbekannt
};

struct DigiEreignis {
    enum class Art {
        Entsperrt,      // zur Korrektur am Gerät geöffnet
        Handaenderung,  // Wertung eines abgegebenen Bogens am Turnierrechner geändert
    } art = Art::Entsperrt;
    int runde = 0, wertungsrichterId = 0, tanz = -1;
    long long ms = 0;
    std::string wer, grund;
    bool beimLaden = false; // Handaenderung: erst beim Öffnen der Datei bemerkt, der Zeitpunkt ist der des Bemerkens
    std::vector<DigiZelle> zellen; // Handaenderung
    long long nr = 0;     // wie DigiAbgabe::nr
};

// Alles zu einem Turnier, was der Digi-Dienst weiß; jeweils in zeitlicher Folge.
struct DigiVergleichsdaten {
    std::vector<DigiAbgabe> abgaben;
    std::vector<DigiEreignis> ereignisse;
    bool protokollOk = true;
    std::string pruefung;     // Ergebnis der Kettenprüfung in Worten
    int ausErsetztenRunden = 0; // abgegebene Bögen stornierter oder neu angelegter Runden, nicht in `abgaben`
};

enum class Bogenvergleich {
    Gleich,
    Abweichend,
    Papier,            // ohne digitale Abgabe erfasst, das Protokoll ist lückenlos
    KeineDigiDaten,    // Runde digital gewertet, auf diesem Rechner liegt dazu keine Abgabe
    Teilweise,         // Startnummern der Runde nach der Abgabe geändert; die gemeinsamen stimmen überein
    Ausgefallen,       // absolute Wertung: Wertungsrichter ausgefallen, bleibt aber in seiner Gruppe
    NichtUebernommen,  // abgegeben, gewertet wird die Eingabe am Turnierrechner
    NichtVergleichbar, // Tänze der Runde oder Art der Eingabe nach der Abgabe geändert
    KorrekturOffen,    // entsperrt, neue Abgabe fehlt noch
    WertungFehlt,      // abgegeben, in der Runde steht keine Wertung
    NichtImGericht,    // abgegeben, wertet in dieser Runde nicht mehr
    Offen,             // weder Abgabe noch Wertung
};

struct DigiAbweichung {
    DigiZelle zelle; // alt = zuletzt abgegeben, neu = gültig
    // Letzte festgehaltene Änderung dieser Wertung; ms = 0: nichts festgehalten (Stand vor dieser Fassung).
    long long ms = 0;
    std::string wer, grund;
    bool beimLaden = false;
    // Am Turnierrechner erfasst, nachdem der Bogen zur Korrektur geöffnet war. ms, wer und grund gehören dann zum
    // Öffnen; wer danach wann erfasst hat, ist nicht festgehalten.
    bool nachEntsperren = false;
};

struct DigiBogenstand {
    int wertungsrichterId = 0;
    int tanz = -1; // AJS, sonst -1
    Bogenvergleich stand = Bogenvergleich::Offen;
    std::vector<DigiAbweichung> abweichungen;
    // Geändertes Starterfeld: Startnummern des Bogens, die nicht mehr in der Runde sind, und umgekehrt.
    std::vector<int> nurAufBogen, nurInRunde;
    bool verglichen() const { return stand == Bogenvergleich::Gleich || stand == Bogenvergleich::Abweichend; }
};

// Bogen zur Korrektur am Gerät geöffnet.
struct DigiKorrektur {
    int wertungsrichterId = 0, tanz = -1;
    long long entsperrt = 0, erneut = 0; // ms; erneut 0 = keine neue Abgabe
    std::string wer, grund;
    std::vector<DigiZelle> zellen; // Unterschied der beiden Abgaben
    bool punkteGeaendert = false;
};

struct DigiRundenvergleich {
    int runde = 0;
    std::vector<DigiBogenstand> boegen;
    std::vector<DigiKorrektur> korrekturen;
    // Änderungen am Turnierrechner, die nicht mehr gelten: zurückgesetzt oder durch eine neue Abgabe überholt.
    std::vector<DigiEreignis> zurueckgenommen;
    int anzahl(Bogenvergleich b) const;
    int verglichen() const { return anzahl(Bogenvergleich::Gleich) + anzahl(Bogenvergleich::Abweichend); }
    int abweichungen() const;
};

// Unterschiede zwischen dem Bogen und der Runde (alt = Bogen, neu = Runde) auf den gemeinsamen
// Startnummern. Voraussetzung: Tänze gleich, Wertungsrichter in der Runde.
std::vector<DigiZelle> bogenGegenRunde(const Turnier &t, const Runde &r, const DigiAbgabe &b);
// Abgegebener Wert in einem Tanz der Runde; leer: Startnummer oder Tanz nicht auf dem Bogen.
std::optional<DigiWert> bogenwert(const DigiAbgabe &b, int tanz, int startnummer);
// Passt der Bogen in Tänzen und Verfahren zur Runde, und wertet sein Wertungsrichter dort?
bool bogenVergleichbar(const Turnier &t, const Runde &r, const DigiAbgabe &b);
// Steht für den Wertungsrichter überhaupt etwas in der Runde (AJS: im Tanz)?
bool wertungVorhanden(const Turnier &t, const Runde &r, int wertungsrichterId, int tanz = -1);

// Alle angelegten Runden des Turniers.
std::vector<DigiRundenvergleich> vergleicheDigital(const Turnier &t, const DigiVergleichsdaten &d);

} // namespace tz

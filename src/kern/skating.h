// Auswertung von Endrunden nach dem Majoritäts-/Skatingsystem.
//
// Regeln 5–8: Platzierung in einem einzelnen Tanz.
// Regel 9:    Gesamtergebnis über die Summe der Tanzplätze.
// Regel 10:   Gleichstand in der Summe – wer hat den umstrittenen Platz (und
//             besser) häufiger gewonnen, bei Gleichheit kleinere Summe dieser
//             Plätze.
// Regel 11:   Weiter Gleichstand – alle Wertungen aller Tänze der betroffenen
//             Paare wie ein einziger Tanz.
//
// Starter werden überall über ihren Index (0..n-1) angesprochen.
#pragma once

#include <string>
#include <vector>

namespace tz {

// wertungen[starter][wertungsrichter] = Platz 1..n
using TanzWertungen = std::vector<std::vector<int>>;

// Platz je Starter. Geteilte Plätze erhalten den Mittelwert (zwei Paare auf
// Platz 2 und 3 → je 2,5); das ist für Mittelwerte aufeinanderfolgender ganzer
// Zahlen in double exakt darstellbar.
std::vector<double> werteTanz(const TanzWertungen &wertungen);

struct Endplatz {
    double summe = 0;   // Regel 9: Summe der Tanzplätze
    // Endplatz. Trennt auch Regel 11 nicht, steht hier der Mittelwert der
    // betroffenen Plätze und `geteilt` ist gesetzt; die TSO überlässt die
    // Entscheidung dann dem Veranstalter (Stichrunde oder geteilter Platz).
    double platz = 0;
    int regel = 9;      // 9, 10 oder 11: welche Regel den Platz entschieden hat
    bool geteilt = false;
};

struct Endergebnis {
    std::vector<std::vector<double>> tanzplaetze; // [tanz][starter]
    std::vector<Endplatz> plaetze;                // [starter]
};

// Ein Schritt der Regeln 10 und 11 zum Nachlesen: was für wen gezählt wurde und wer
// danach vorn liegt. Regel 10 hat eine Spalte, Regel 11 alle bis zur Entscheidung
// (keine: ohne Wertungen oder keine Mehrheit).
struct Skatingschritt {
    struct Spalte {
        int platz = 0;             // „platz und besser“
        std::vector<int> anzahl;   // je Starter wie `starter`
        std::vector<double> summe;
    };
    int regel = 10;
    int platz = 0;                 // umstrittener Platz
    std::vector<int> starter;
    std::vector<Spalte> spalten;
    std::vector<int> sieger;       // mehrere: nicht getrennt
};

// Regeln 9–11 auf einer fertigen Platztabelle: tanzplaetze[tanz][starter].
// `wertungen` ([tanz][starter][wertungsrichter]) wird nur für Regel 11
// gebraucht; fehlt es, bleiben Paare, die Regel 10 nicht trennt, gleichauf.
std::vector<Endplatz> werteSumme(const std::vector<std::vector<double>> &tanzplaetze,
                                 const std::vector<TanzWertungen> &wertungen,
                                 std::vector<Skatingschritt> *schritte = nullptr);

// wertungen[tanz][starter][wertungsrichter]
Endergebnis werteEndrunde(const std::vector<TanzWertungen> &wertungen);

// Prüft eine Endrunden-Eingabe: jeder Wertungsrichter muss in jedem Tanz jeden
// Platz 1..n genau einmal vergeben. Liefert eine leere Liste, wenn alles passt,
// sonst lesbare Hinweise ("Tanz 2, WR 3: Platz 4 doppelt").
std::vector<std::string> pruefeEndrunde(const std::vector<TanzWertungen> &wertungen);

} // namespace tz

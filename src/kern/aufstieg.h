// GILT BIS 31.12.2026 (Fassung 2026 der TSO; Fundstellen unten nach dieser
// Fassung). Ab 01.01.2027 berechnet die ESV Aufstiegsplätze und -punkte nach
// dem Upload (TSO 2027 E 8.3.1, E 8.3.3); dieser Kern wird bewusst nicht auf
// die Fassung 2027 umgebaut (u. a. 7.1.6: 1 Startpunkt, 2 Punkte je
// geschlagenem Paar bei DM/DC/RLT/LM/RM, Höchstwerte 40/20; Anhang 5 Kinder
// bis Jugend mit neuen Werten). Siehe docs/tso-2027-abgleich.md.
//
// Aufstiegspunkte und -platzierungen nach DTV-TSO F Teil I 7.1, 7.2 und Teil C
// 19.1; die Tabelle der Plätze und Punkte (Anhang 5, je Wettkampfjahr von der
// Sportkommission festgelegt, 7.2.2) kommt als Daten (regelwerk/dtv-aufstieg.json),
// nicht aus dem Code.
//
// - 7.1.1: nur bei Turnieren I. Ordnung.
// - 7.1.2: geteilte Plätze zählen mit dem besseren Platz.
// - 7.1.5: je geschlagenem, nicht platzgleichem Paar ein Punkt, höchstens 20;
//   in den Sonderklassen (S) keine Punkte.
// - C 19.1: disqualifizierte Paare zählen nicht als geschlagen und erhalten
//   weder Punkte noch Platzierung.
// - Anhang 5: Zelle "7 x 1-6 / 100" = 7 Platzierungen unter den Plätzen 1 bis 6
//   und 100 Punkte für den Aufstieg in die genannte Klasse (Lesart am Quelltext
//   der Seite geprüft: Zahlen stehen in getrennten Absätzen).
//
// Nicht abgedeckt (Bericht): mittanzende Sieger in der höheren Klasse (7.1.3,
// 7.1.5 Satz 3), kombinierte Turniere (TSO 2027 F I 7.1.10; Plätze je
// Ursprungsturnier in kern/kombiniert.h, Punkte nicht), Doppelstart (7.1.4).
#pragma once

#include "kern/gesamtergebnis.h"

#include <optional>
#include <string>
#include <vector>

namespace tz {

struct Aufstiegsregel {
    std::string startgruppe;
    std::string turnierart;
    std::string inKlasse;  // Zielklasse wie in Anhang 5 ("Aufstieg in Klasse")
    int platzierungen = 0; // so viele Platzierungen …
    int bisPlatz = 0;      // … unter den Plätzen 1 bis bisPlatz
    int punkte = 0;
};

struct Aufstiegstabelle {
    std::string stand;
    std::string gueltigBis;                       // ISO 8601, leer = unbegrenzt (Datei: "gueltigBis")
    std::string fassung;                          // TSO-Fassung der Tabelle ("2026"); ab 2027 rechnet die ESV
    std::vector<std::string> klassenfolge;        // aufsteigend, z. B. E, D, C, B, A, S
    std::vector<std::string> klassenOhnePunkte;   // 7.1.5: Sonderklassen
    int punkteHoechstens = 20;                    // 7.1.5
    std::vector<Aufstiegsregel> regeln;
    // Turnierrang je Turnierform (F I 4.x): Kürzel wie dtv-tso-<fassung>.json.
    std::vector<std::string> ersterOrdnung;
    std::vector<std::string> zweiterOrdnung;

    // 1 = I. Ordnung, 2 = II. Ordnung, 0 = unbekannt.
    int turnierrang(const std::string &turnierform) const;

    // Nächsthöhere Klasse, "" wenn keine.
    std::string naechsteKlasse(const std::string &klasse) const;
    // Regel für den Aufstieg aus `startklasse`; nullptr, wenn die Tabelle keine hat.
    const Aufstiegsregel *regel(const std::string &startgruppe, const std::string &turnierart,
                                const std::string &startklasse) const;
};

struct Aufstiegsturnier {
    std::string startgruppe;
    std::string turnierart;
    std::string startklasse;
    bool ersterOrdnung = true; // 7.1.1, Turnierrang laut F I 4.x
};

struct Aufstiegseingabe {
    int startnummer = 0;
    Platzbereich platz;               // ohne Platz = disqualifiziert/nicht gewertet
    bool disqualifiziert = false;
    // Bisheriger Stand aus dem Startbuch (vor diesem Turnier); fehlt er, ist
    // „Aufstieg erreicht" nicht berechenbar.
    std::optional<int> bisherigePunkte;
    std::optional<int> bisherigePlatzierungen;
};

enum class Dreiwert { Nein, Ja, Unbekannt };

struct Aufstiegszeile {
    int startnummer = 0;
    Platzbereich platz;
    int punkte = 0;
    bool platzierung = false;
    Dreiwert aufstieg = Dreiwert::Unbekannt;
    std::string hinweis;
};

// Schlüssel der Tabelle für eine Startgruppen-Bezeichnung des Modells:
// "Hauptgruppe", "Hgr.", "HGR", "Sen. II", "Senioren II", "Jun. I", "Kin.",
// "Kinder I/II" … → Bezeichnung wie in Anhang 5 ("Hauptgruppe", "Senioren II",
// "Junioren I", "Kinder"). Unbekannt → "" (dann nicht berechenbar, nie geraten).
std::string aufstiegsStartgruppe(const std::string &startgruppe);
// "Std", "Standard", "Lat", "Latein" → "Standard"/"Latein", sonst "".
std::string aufstiegsTurnierart(const std::string &turnierart);

// Eine Zeile je Eingabe, in derselben Reihenfolge.
std::vector<Aufstiegszeile> berechneAufstieg(const Aufstiegsturnier &turnier,
                                             const std::vector<Aufstiegseingabe> &paare,
                                             const Aufstiegstabelle &tabelle);

// Sind Punkte und Platzierungen eines Startbuchstands schon an der Grenze einer
// Aufstiegsregel (beides nötig, wie in berechneAufstieg)? Unbekannt, wenn ein
// Wert fehlt (< 0) oder die Grenze keine Bedingung enthält.
Dreiwert aufstiegsgrenzeErreicht(int punkte, int platzierungen, int grenzePunkte, int grenzePlatzierungen);

// Bequemlichkeit: Eingaben aus einem Gesamtergebnis (ohne Startbuchwerte).
std::vector<Aufstiegseingabe> aufstiegseingaben(const Gesamtergebnis &ergebnis);

} // namespace tz

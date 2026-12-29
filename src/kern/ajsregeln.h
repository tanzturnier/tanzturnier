// Regeldaten der absoluten Wertung (WDSF AJS) als eigenständig versionierter
// Block (Nutzerangabe 2026-12-20: das AJS ändert sich wie die TSO immer wieder).
//
// Alles, was sich zwischen AJS-Fassungen ändern kann, steht hier und kommt aus
// der Regeldatei (Block regeln.ajs, Schema: docs/regelwerk-format.md). Das
// Rechenverfahren dahinter ist Code und trägt eine Kennung mit Version
// (`verfahren`, z. B. "ajs-3", kern/ajs.h). Eine Regeldatei mit unbekannter
// Verfahrenskennung lehnt der Lader ab – es wird nie stillschweigend mit einem
// anderen Verfahren gerechnet.
//
// Eine Kopie dieses Blocks wird beim Ansetzen einer AJS-Runde in der Runde
// gespeichert (AjsRunde::regeln): die Runde bleibt so nachrechenbar, auch wenn
// später eine neue Fassung erscheint.
//
// Einheiten: Wertungen in Hundertsteln (8,75 = 875), Toleranzen in Hundertsteln
// (1,2 = 120), Ergebnisse und Gewichte in Tausendsteln (1 = 1000).
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace tz {

struct AjsKomponentenregel {
    std::string kuerzel;  // "TQ"
    std::string name;     // "Technical Qualities"
    int gewicht = 1000;   // Tausendstel (1000 = Gewicht 1)
    int gruppe = 0;       // Index in AjsRegeln::gruppen: welche WR-Gruppe sie wertet
    int wert = 0;         // im Solotanz: erster (0) oder zweiter (1) Wert des WR; bei "ajs-skating@1" der Index 0..3
    int zusammen = 0;     // nur "ajs-skating@1": bei zwei Kriterien im Gruppentanz zählt sie zum ersten (0) oder zweiten (1)
    // Beschriftete Stufen statt Zahlen (2026-12-30): Name und Hundertstel, etwa A = 400, X = 50 (TAF E.1.6). Steht eine
    // Stufe auf 0, darf der Wert fehlen („kein Buchstabe“). Leer = Zahl nach wertMin/wertMax/schritt.
    std::vector<std::pair<std::string, int>> stufen;
    int hoechstens = 0;   // nur "einstufung@1" mit Punkten: Höchstwert dieses Kriteriums (Hundertstel), 0 = wertMax
};

// Wo AJS nach der Fassung gilt: Turnierformen (Kürzel der Regeldatei) und
// Rundentypen ("viertelfinale", "halbfinale", "finale").
// Seit 2026-12-20 (Chairperson's Handbook 4.2) zusätzlich je Eintrag:
//  - toleranz: Vorgabe je Rundentyp (Hundertstel), im Dialog vorbelegt;
//    eine Abweichung bleibt wählbar und wird im Ausdruck vermerkt.
//  - festlegung "chairperson": keine Vorgabe, die Chairperson legt Toleranz
//    (und Wertungsrichterzahl) fest – ausdrückliche Wahl, Vermerk im Ausdruck.
//  - ermessen: AJS nur nach Ermessen (Cups) – wählbar, nicht vorgesehen.
// Alle drei Felder sind optional (alte Dateien und gespeicherte Runden).
struct AjsGeltung {
    std::vector<std::string> formen;
    std::vector<std::string> runden;
    std::string kommentar;
    std::vector<std::pair<std::string, int>> toleranz; // Rundentyp → Hundertstel
    std::string festlegung;                             // "" oder "chairperson"
    bool ermessen = false;
    std::vector<std::pair<std::string, int>> kriterien; // nur "ajs-skating@1": Rundentyp → Kriterien im Gruppentanz (1, 2, 4)
};

struct AjsRegeln {
    bool vorhanden = false;          // Block in der Regeldatei vorhanden
    std::string fassung;             // AJS-Fassung, z. B. "3.0"
    std::string verfahren;           // Kennung des Rechenverfahrens, z. B. "ajs-3"
    std::string quelle;
    std::vector<AjsKomponentenregel> komponenten;
    std::vector<std::string> gruppen; // Anzeigenamen der WR-Gruppen, z. B. "TQ+PS", "MM+CP"
    int wertMin = 100;               // Hundertstel
    int wertMax = 1000;
    int schritt = 25;
    std::vector<int> toleranzen;     // zulässige Toleranzen (Hundertstel)
    int toleranzVorgabe = 0;         // allgemeine Vorgabe, wenn die Geltung keine nennt; 0 = wählen (Pflicht)
    bool grenzenEinschliessen = true; // m − T ≤ w ≤ m + T
    std::string rueckfall = "mittelAlle"; // kein Wert im Fenster → Mittel aller Werte der Gruppe
    int nachkommastellen = 3;        // Rundung des Komponentenwerts
    std::string rundung = "halbVonNullWeg";
    std::string gleichstand = "geteilt";
    std::string abzug = "tanz";      // Abzug der Chairperson je Paar und Tanz ("keiner" = nicht vorgesehen)
    std::string fehlendeWertung = "ausgefallenMarkieren";
    std::vector<int> wertungsrichter; // zulässige WR-Zahlen, z. B. 8, 10, 12
    bool gruppenGleichGross = true;
    int werteJeWrGruppe = 1;         // Werte je WR, Paar und Tanz im Gruppentanz
    int werteJeWrSolo = 2;           // … im Solotanz
    std::vector<AjsGeltung> geltung;
    std::vector<std::string> startgruppen; // leer = alle
    std::vector<std::string> wettbewerbsarten; // leer = alle mit dem Ablauf „implizit“ (Solo und Synchro: nur Skating)
    std::vector<std::string> finaleTanzfolge; // "gruppe" / "solo" je Tanz des Finales
    // Jeder WR gibt in jeder Runde werteJeWrSolo Werte je Vortrag (Formation zwei: TQ und MM
    // oder TS und CP; ShowDance vier, Hip Hop fünf, Team Match eine Note). Gerechnet wie ein Solotanz, heißt aber nirgends „Solo“.
    bool immerZweiWerte = false;
    // Nur "ajs-skating@1": Eine gerade Zahl von Wertungsrichtern gibt einen Hinweis, keine Sperre.
    bool ungeradeWertungsrichter = false;
    // nur "einstufung@1" mit Punkten (TAF D.9.2): Klasse und ab wie viel Prozent der möglichen Punkte, beste zuerst.
    std::vector<std::pair<std::string, int>> klassenAbProzent;
    int buchstabenJeWr = 0; // nur "buchstaben@1": so oft gibt ein Wertungsrichter A, B, C und D je; Abweichung ist ein Hinweis, 0 = frei
};

} // namespace tz

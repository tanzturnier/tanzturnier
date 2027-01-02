// Ablaufplan: der Rundenablauf einer Wettbewerbsart als Graph mit festem
// Layout (2026-12-21; arc42 Bausteinsicht „Ablaufplan“, ADR-21).
//
// Zweck: Turnierleitung und wer eine Regeldatei prüft (neue TSO-Fassung,
// Formation, eigene Fassung) sieht den Ablauf so, wie die Engine ihn liest –
// erzeugt aus den Ablaufdaten (kern/ablaufdefinition.h), nie von Hand gepflegt.
// Schema 1 zeigt den impliziten Ablauf „einzel“ (impliziteAblaufdaten).
//
// Knoten: Planung (falls vorhanden, sonst „Beginn“), Phasen, Entscheidungen
// der Turnierleitung, Ende (Gesamtergebnis). Kanten wie die Graphprüfung in
// pruefeAblaufdaten: Einstieg aus `start`, sonst aus den Planungsfolgen der
// Rundentabelle (erstes Glied Einstieg, Folgeglieder Kanten), sonst die erste
// Phase; `weiter` je Phase; Entscheidung mit Optionen → Kanten zu den Optionen,
// ohne Optionen ist sie die Schnittentscheidung ohne Ausgang (A10.6, Blatt).
// Selbstkanten (auch über eine Option) werden zur Markierung „wiederholbar“.
// Jede Platzierungsphase führt zum Ende.
//
// Layout (deterministisch, gleiche Anordnung auf Bildschirm und Papier):
// Längster-Pfad-Schichtung von oben nach unten, Kanten über mehrere Ebenen mit
// Spurpunkten je übersprungener Ebene, Reihenfolge je Ebene nach Knotenindex
// und Schwerpunkt der Vorgänger (stabile Sortierung), Platzierungsphasen mit
// `anschliessendAn` direkt rechts neben ihrer Bezugsphase. Geometrie in mm mit
// festen Kastenbreiten und Zeilenhöhen; die Zeichnung (druck/ablaufplan.cpp)
// passt nur noch die Schrift in die Kästen ein.
//
// Texte: feste Texte gehen durch `Planoptionen::uebersetze` (Schlüssel = deutsche
// Vorlage mit %1…), danach durch die Starterbezeichnung (mitStarterbezeichnung).
// Phasennamen aus der Datei englisch über englischerRundenname bzw. eine kleine
// eigene Tabelle (Planoptionen::englisch). Sperrgründe bleiben wie geliefert
// (Feldpfad: Grund, deutsch).
// Ohne Qt.
#pragma once

#include "kern/engine.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace tz {

enum class Planknotenart {
    Planung,      // Planungsbaustein (Einstieg nach Starterzahl)
    Beginn,       // ohne Planung: Feld aller Starter
    Phase,
    Entscheidung, // Entscheidung der Turnierleitung (bzw. `durch`)
    Ende,         // Gesamtergebnis
    Spur,         // Hilfspunkt einer Kante über mehrere Ebenen (nicht gezeichnet)
};

struct Planknoten {
    std::string id;                 // "planung", "beginn", "phase:<id>", "entscheidung:<phase>:<n>", "ende", "spur:<n>"
    Planknotenart art = Planknotenart::Phase;
    Phasentyp typ = Phasentyp::Auswahl; // nur Phase
    std::string phase;              // Phase: ihre id; Entscheidung: Phase davor (leer = Einstieg)
    std::string titel;
    std::vector<std::string> zeilen;    // Detailzeilen (Typ, Wertung, Bausteine, Platzbereich …)
    std::string wertung;            // Name des Wertungsschemas
    std::vector<std::string> bausteine; // Kennungen@Version, die der Knoten nennt
    bool wiederholbar = false;
    int hoechstens = 0;
    bool hoechstensAusRegeln = false;
    std::string wiederholung;       // Text der Markierung „wiederholbar“, leer = keine
    // Entscheidung:
    std::string durch;
    std::vector<std::string> optionen; // Phasen-ids
    bool begruendungPflicht = false;
    bool offen = false;             // "status": "offen" an Phase bzw. offener Wert
    // Raster und Geometrie (mm, oben links 0,0; x/y = linke obere Ecke):
    int ebene = 0;
    int spalte = 0;
    double x = 0, y = 0, breite = 0, hoehe = 0;
};

struct Planpunkt {
    double x = 0, y = 0;
};

struct Plankante {
    int von = -1, nach = -1;        // Indizes in Ablaufplan::knoten (nie Spur)
    std::vector<std::string> beschriftung; // Zeilen (Bedingung, Feld, Zusatz)
    std::string feld;               // "alle", "gewaehlte", "uebrige", leer
    bool entscheidung = false;      // aus einer Entscheidung der Turnierleitung: gestrichelt
    bool planung = false;           // aus der Rundentabelle der Planung
    bool ruecklauf = false;         // führt nach oben (Kreis; die Prüfung lässt keine zu)
    std::vector<int> spur;          // Spurknoten über die übersprungenen Ebenen
    std::vector<Planpunkt> weg;     // Linienzug (mm), letzter Punkt = Pfeilspitze
    Planpunkt beschriftungsmitte;   // Mitte der Beschriftung (mm)
    double beschriftungsbreite = 0, beschriftungshoehe = 0; // geschätzt (mm)
};

struct Legendeneintrag {
    std::string art;  // "auswahl", "platzierung", "sichtung", "entscheidung", "kante-entscheidung", "wiederholbar", "planung"
    std::string text;
};

struct Ablaufplan {
    std::string titel;              // „Ablaufplan“
    std::string art;                // Wettbewerbsart (leer: ohne Angabe)
    std::string ablauf;             // Name des Ablaufs
    std::vector<std::string> turnierformen; // Turnierformen, für die der Ablauf gilt (leer = alle)
    std::vector<std::string> startgruppen;  // nur für diese Startgruppen (leer = alle)
    bool implizit = false;          // Schema 1 (aus den Regeln abgeleitet)
    std::string kopf;               // Zeile „Wettbewerbsart … · Ablauf …“ in der Sprache
    std::vector<std::string> sperrgruende; // leer = startbar und ausführbar
    std::string sperrtitel;         // „Gesperrt – kann nicht gestartet werden“ in der Sprache
    std::vector<Planknoten> knoten;
    std::vector<Plankante> kanten;
    std::vector<std::string> zusatz;    // Stichrunden, Platzbereiche, Pflichtschritte, offene Punkte
    std::vector<Legendeneintrag> legende;
    std::string fehler;             // kein Ablauf (Art unbekannt …); dann keine Knoten
    int ebenen = 0;
    double breite = 0, hoehe = 0;   // Zeichenfläche des Graphen (mm, ohne Legende)

    int knotenIndex(const std::string &id) const
    {
        for (std::size_t i = 0; i < knoten.size(); ++i)
            if (knoten[i].id == id)
                return static_cast<int>(i);
        return -1;
    }
};

struct Planoptionen {
    // Übersetzt einen festen deutschen Text bzw. eine Vorlage mit %1 … (vor dem
    // Einsetzen). Leer = deutsch.
    std::function<std::string(const std::string &)> uebersetze;
    bool englisch = false;          // Phasennamen englisch
    Starterbezeichnung bezeichnung; // „Paar/Paare“ → Bezeichnung der Art
};

// Maße des Layouts (mm), für Zeichnung und Tests.
inline constexpr double kPlanKastenBreite = 62;
inline constexpr double kPlanTitelHoehe = 5.2;
inline constexpr double kPlanZeilenHoehe = 3.7;
inline constexpr double kPlanRand = 6;
inline constexpr double kPlanLegendenHoehe = 14;

// Graph und Layout einer Ablaufdefinition (ohne Sperrgründe). `regeln` darf
// nullptr sein (dann ohne Höchstzahl aus regeln.runden).
Ablaufplan baueAblaufplan(const Ablaufdaten &d, const Ablaufdefinition &a, const Regelwerk *regeln,
                          const Planoptionen &o);

// Abläufe einer Wettbewerbsart: je verschiedenem Ablauf ein Eintrag mit den
// Turnierformen, für die er gilt (leer = Vorgabe `ablauf`, alle übrigen Formen).
struct Ablaufvariante {
    std::string art;
    std::string ablauf;
    std::vector<std::string> turnierformen;
    std::vector<std::string> startgruppen; // nur diese (ablaufJeStartgruppe, Cups), leer = alle
    // Turnierserie mit eigenen Turnierformen (Senioren Gold Cup, Senioren Diamond Cup; F I 4.12, 4.13). Sie steht auch
    // dann eigens in der Liste, wenn sie den gewöhnlichen Ablauf der Art tanzt.
    bool cup = false;
};
std::vector<Ablaufvariante> ablaufvarianten(const Regelwerk &r);

// Übersicht (2026-12-27): alle Abläufe einer Fassung mit Runden, zulässigen
// Wertungen und Folgerunden, in der Reihenfolge der Datei.
struct Uebersichtsfolge {
    std::vector<std::string> wertungen; // nur nach diesen Wertungen (Namen), leer = immer
    std::vector<std::string> ziele;     // Namen der möglichen nächsten Runden, leer = Schnitt nicht eindeutig
    std::string durch;                  // Entscheidung: zuständige Stelle, sonst leer
};
struct Uebersichtsrunde {
    std::string id;
    std::string name;
    Phasentyp typ = Phasentyp::Auswahl;
    bool wiederholbar = false;
    std::vector<Wertungsangebot> wertungen; // Vorgabe zuerst; leer = ohne Wertung
    std::vector<Uebersichtsfolge> danach;   // leer = Ende
};
struct Ablaufuebersicht {
    Ablaufvariante variante;
    std::vector<Uebersichtsrunde> runden;
    bool gesperrt = false; // nach diesem Ablauf kann kein Turnier beginnen
    // Absolute Wertung ist vorgesehen: ab diesem Rundentyp („Halbfinale“, leer = nein), für diese
    // Startgruppen, mit so vielen Solotänzen im Finale.
    std::string ajsAb;
    std::vector<std::string> ajsStartgruppen;
    int ajsSolotaenze = 0;
};
std::vector<Ablaufuebersicht> ablaufuebersicht(const Regelwerk &r);

// Plan eines Ablaufs einer Art (Regelwerks-/Fassungsansicht, ohne Turnier).
// Sperrgründe wie ablaufDesTurniers: Art offen, Ablauf nicht startbar (mit
// seinen Gründen), nichtAusfuehrbar. Starterbezeichnung der Art, wenn
// `o.bezeichnung` Standard ist.
Ablaufplan ablaufplanDerArt(const Regelwerk &r, const std::string &art, const std::string &ablauf, Planoptionen o);
// Plan des Ablaufs eines Turniers (ablaufDesTurniers, starterbezeichnung).
Ablaufplan ablaufplanDesTurniers(const Turnier &t, const Regelwerk &r, Planoptionen o);

// Alle Texte eines Plans (Kopf, Knoten, Kanten, Zusatz, Legende) für Tests
// und Textabzüge; Sperrgründe nur mit `mitSperrgruenden`.
std::vector<std::string> plantexte(const Ablaufplan &p, bool mitSperrgruenden = false);

} // namespace tz

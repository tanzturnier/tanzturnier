// Rechenbausteine mit Kennung@Version (Regel-Engine-Entwurf 2.5/2.8, Schritt 1,
// 2026-12-21; arc42 ADR-21).
//
// Eine Runde hat vier getrennte Facetten (Entwurf 2.1): Erfassung (was gibt ein
// WR ein), Auswertung (wie wird daraus Rang oder Platz), Auswahl (wer kommt
// weiter) und Platzierung (welche Plätze vergibt sie). Schritt 1 baut davon,
// was der Kern heute braucht:
//  - Erfassung: aus den gespeicherten Feldern der Runde (`erfassungsart`).
//  - Auswertung: Katalog der Rechenbausteine mit fester Kennung. Der Startbestand
//    sind dünne Hüllen über den vorhandenen Funktionen; die Rechnung selbst
//    bleibt, wo sie ist (kern/skating, kern/auswertung, kern/ajs):
//      kreuzsumme@1  Kreuzsumme je Starter (F I 6.8.1)
//      skating@1     Endrunde, Mehrtanz nach Anhang 2 Regeln 1–11
//      majoritaet@1  ein Tanz bzw. Vortrag nach Anhang 2 Regeln 5–8
//      ajs-3         Absolute Wertung (WDSF), Altname ohne „@“, Version 1 der Familie „ajs“
//      ajs-skating@1 Absolute Wertung, ausgewertet mit Kreuzen und Skating (WDSF, onScaleSkating)
//  - Auswahl und Platzierung folgen mit der Engine (Schritt 5).
//
// Unbekannte Kennung: findeAuswertung liefert nullptr. Es gibt keinen Rückfall auf
// einen anderen Baustein; die Runde wird nicht gerechnet (werteRunde: Fehler).
// Die Kennung einer Runde bestimmt nur diese Datei aus Wertungsverfahren und
// Rundenart. Vergleiche damit außerhalb von kern/verfahren* zählt die statische
// Prüfung in tests/tst_verfahren; die Zahl darf nur sinken (Entwurf 5.1).
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"
#include "kern/skating.h"

#include <string>
#include <vector>

namespace tz {

// Was ein Wertungsrichter je Starter und Tanz eingibt.
enum class Erfassungsart {
    Kreuze,   // 1/0 je Starter (Vor-/Zwischenrunde)
    Plaetze,  // Platz 1..n je Starter (Endrunde, Stichrunde)
    AjsWerte, // Punkte je Komponente (AjsRunde)
};

struct Erfassungsschema {
    Erfassungsart art = Erfassungsart::Kreuze;
    int werteJeWr = 1; // AJS: 1 im Gruppentanz, 2 im Solotanz
};

// Ergebnis eines Auswertungsbausteins: Rangschlüssel (Richtung im Ergebnis) oder Platz.
enum class Ergebnisart { Rangschluessel, Platz };

struct Rundenergebniszeile {
    int startnummer = 0;
    // Ergebnisart::Rangschluessel: Kreuzsumme bzw. AJS-Gesamtpunkte in Tausendsteln,
    // ohne Abzug für `letzter` (der Aufrufer entscheidet, wie er ihn einreiht);
    // Richtung: Rundenergebnis::richtung.
    int rangschluessel = 0;
    // Ergebnisart::Platz: Wert für Rundenteilnahme::endplaetze, wie bisher je Verfahren
    // (Skating: Endplatz, geteilt = Mittelwert; AJS: oberer Platz des Bereichs).
    double endplatz = 0;
    bool letzter = false; // AJS: Rückzug vor der Runde oder Disqualifikation
};

struct Rundenergebnis {
    std::string kennung;                    // Baustein, der gerechnet hat (oder fehlt)
    Ergebnisart art = Ergebnisart::Rangschluessel;
    // Schritt 3: Richtung des Rangschlüssels. Kreuzsumme und AJS: höher ist
    // besser; künftig Ziffernsumme: niedriger ist besser.
    Rangrichtung richtung = Rangrichtung::HoeherBesser;
    bool vollstaendig = false;              // alle Eingaben gemacht
    bool auswertbar = false;                // Ergebnis darf verwendet werden
    bool liegtVor = false;                  // Wertungen liegen vor (Rang Ausgeschiedener)
    std::vector<std::string> fehler;        // blockierend
    std::vector<std::string> hinweise;
    std::vector<Rundenergebniszeile> starter; // Reihenfolge wie Runde::startnummern
};

struct Auswertungsbaustein {
    const char *kennung = "";     // "skating@1"; Altname "ajs-3"
    const char *familie = "";     // "skating"
    int version = 0;
    const char *bezeichnung = ""; // für Bericht und Fehlermeldungen
    const char *grundlage = "";   // Regel, die der Baustein umsetzt (Text, keine Fassung)
    Erfassungsschema erfassung;
    // Leer = vollständig, sonst der Grund.
    std::string (*unvollstaendig)(const Turnier &, const Runde &) = nullptr;
    Rundenergebnis (*werte)(const Turnier &, const Runde &) = nullptr;
    // Nur Platzbausteine: reine Rechnung auf einer Platztabelle [tanz][starter][wr]
    // ohne Runde (Stichrunde); sonst nullptr.
    Endergebnis (*werteTabelle)(const std::vector<TanzWertungen> &) = nullptr;
};

// Kennungen des Startbestands.
inline constexpr const char *kKreuzsumme = "kreuzsumme@1";
inline constexpr const char *kSkating = "skating@1";
inline constexpr const char *kMajoritaet = "majoritaet@1";
inline constexpr const char *kAjs3 = "ajs-3";
inline constexpr const char *kAjs24 = "ajs-skating@1";
inline constexpr const char *kNotensumme = "notensumme@1";
inline constexpr const char *kBuchstaben = "buchstaben@1"; // Vorrunde der Battles (TAF E.1.6)
inline constexpr const char *kEinstufung = "einstufung@1"; // Sichtung (TAF F.2.8.10)

// --- Katalog (Registry) ------------------------------------------------------
const std::vector<Auswertungsbaustein> &auswertungsbausteine();
// Genau diese Kennung, sonst nullptr (kein Rückfall, keine Ergänzung der Version).
const Auswertungsbaustein *findeAuswertung(const std::string &kennung);
// Meldung für eine Kennung ohne Baustein in diesem Programmstand.
std::string bausteinFehlt(const std::string &kennung);
// Kennung aus `regeln.verfahren` der Regeldatei (Schema 1: "kreuze", "skating",
// "keine") → Baustein; "keine" und Unbekanntes → nullptr.
const Auswertungsbaustein *auswertungAusRegeldatei(const std::string &verfahren);

// --- Facetten einer Runde ----------------------------------------------------
// Erfassung aus den gespeicherten Feldern: AJS-Runde → AjsWerte, Endrunde →
// Plätze, sonst Kreuze.
Erfassungsart erfassungsart(const Runde &r);
// Kennung des Auswertungsbausteins der Runde: Kreuze → kreuzsumme@1, Plätze →
// skating@1, AJS → Verfahren aus dem gespeicherten AJS-Block. Ein AJS-Block ohne
// Verfahrensangabe gilt als ajs-3, wie werteAjs ihn bisher behandelt (es prüft
// die Daten selbst und rechnet ohne lesbare Regeldaten nicht).
std::string auswertungskennung(const Runde &r);
// Baustein der Runde; nullptr = in diesem Programmstand nicht umgesetzt oder
// passt nicht zur Erfassung der Runde (kein Rückfall).
const Auswertungsbaustein *auswertungDerRunde(const Runde &r);
// Wertet die Runde mit ihrem Baustein. Fehlt er: nicht auswertbar, mit Fehler.
Rundenergebnis werteRunde(const Turnier &t, const Runde &r);
// Kennung der Erfassungsart im Geräteprotokoll und in Ausgaben: "kreuze",
// "plaetze", "ajs".
const char *erfassungsartKennung(Erfassungsart a);

// --- Phase der Runde (Schritt 3, 2026-12-21; Entwurf 2.3/2.7) ---------------
// `Runde::phase`, `phasentyp`, `plaetze`, `feldAus` werden seit Schritt 6 in der
// Veranstaltungsdatei (Format 3) gespeichert, aber nur, wenn gesetzt. Leer gilt
// die Ableitung aus Rundenart und Lage, die genau den bisherigen Stand ergibt;
// Altdateien (Format 1/2) bekommen phase/phasentyp beim Laden aus dieser
// Ableitung (kern/phasenstand.h; nicht die offene letzte Runde), plaetze/feldAus
// bleiben leer.
// Abgeleitete Kennungen (Altdaten, Entwurf 4.4; wie der Ablauf „einzel“ in
// Entwurf 3.1): "endrunde" (Platzierung), "sichtung" (General Look),
// "vorrunde", "zwischenrunde" (Auswahl); dazu "hoffnungsrunde" (Auswahl, aus
// dem Starterfeld erkannt, im Ablauf „einzel“ nicht enthalten).
// Sichtung zählt bei istAuswahlrunde mit (wie bisher der General Look).
Phasentyp phasentypDerRunde(const Runde &r);
// Brücke für Altcode, der eine Rundenart statt einer Phase wählt (Oberfläche,
// geplante Runden, Aufrufer von legeNaechsteRundeAn; Schritt 5): Endrunde →
// Platzierung, sonst Auswahl. Umgekehrt die Rundenart einer neuen Runde mit
// diesem Phasentyp (Sichtung: Vorrunde, wie der General Look geführt wird).
Phasentyp phasentypDerArt(Rundenart a);
Rundenart rundenartDesTyps(Phasentyp typ, bool ersteRunde);
std::string phaseDerRunde(const Turnier &t, int rundenIndex);
// Index der (letzten) Runde mit dieser Phasenkennung, -1 = keine.
int rundeDerPhase(const Turnier &t, const std::string &kennung);
// Index der Runde, aus der das Feld von `rundenIndex` kommt (Runde::feldAus,
// sonst die Runde davor; -1 für die erste Runde).
int feldquelle(const Turnier &t, int rundenIndex);
// Trägt Platzvorgabe und Feldherkunft der Runde in die Rundenteilnahme ein
// (Indizes wie in `t.runden`; die Liste muss mit Runde 0 beginnen).
void uebernehmePhase(Rundenteilnahme &x, const Turnier &t, int rundenIndex);

// --- Platzierung: welche Runde vergibt die Endplätze (Schritt 2/3) ----------
// Antwort auf „Welche Plätze, wer ist ausgeschieden, ist es die letzte Runde?“
// (Entwurf 5.1). Aus der Phase der Runde (phasentypDerRunde); ohne Angabe wie
// bisher aus Rundenart::Endrunde, unabhängig von der Erfassung (auch eine
// AJS-Endrunde ist Platzierungsrunde).
//  - Platzierungsrunde: vergibt Endplätze (einen Platzbereich); nach ihr wird
//    niemand mehr ausgewählt. Parallele Platzierungsphasen (Großes/Kleines
//    Finale) sind möglich, jede mit eigenem Platzbereich (Runde::plaetze).
//  - Auswahlrunde: jede andere Runde; nach ihr wird entschieden, wer
//    weiterkommt (Kreuzrunde, AJS-Vor-/Zwischenrunde, General Look).
bool istPlatzierungsrunde(const Runde &r);
inline bool istAuswahlrunde(const Runde &r) { return !istPlatzierungsrunde(r); }
// Index der Platzierungsrunde, die Platz 1 vergibt: die letzte mit
// `plaetze.ab == 1`, sonst die letzte ohne Platzvorgabe, sonst die letzte
// Platzierungsrunde; -1 = keine. Ohne Vorgaben: die letzte Platzierungsrunde.
int indexDerPlatzierungsrunde(const Turnier &t);
// Zählt der Platz aus dieser Runde zur Endrunde (Siegerehrung, Medaillen, Urkunden)? Die Runde um Platz 1 und
// das Battle um Platz 3 (TAF E.1.7.4), nicht das Kleine Finale.
bool gehoertZurEndrunde(const Turnier &t, int ri);
// Diese Runde, nullptr = keine.
const Runde *platzierungsrunde(const Turnier &t);
// Die zuletzt angelegte Runde ist eine Platzierungsrunde: das Turnier steht in
// oder nach seiner letzten Runde.
bool platzierungErreicht(const Turnier &t);
// Dazu ist die letzte Runde mit ihrem Baustein auswertbar (werteRunde), und
// ebenso jede Platzierungsrunde mit Platzvorgabe direkt davor (parallele
// Phasen): die Endplätze stehen.
bool platzierungAusgewertet(const Turnier &t);

// --- Majorität eines Tanzes (Anhang 2 Regeln 5–8) ---------------------------
// Reine Rechnung, gleich werteTanz (kern/skating.h).
std::vector<double> werteMajoritaet(const TanzWertungen &wertungen);

} // namespace tz

// Phase und Schnappschuss einer Runde für die Veranstaltungsdatei
// (Regel-Engine-Entwurf 4.2/4.4, Schritt 6, 2026-12-21; arc42 8.2a).
//
// Format 3 speichert je Runde `phase`, `phasentyp`, `plaetze`, `feldAus` und
// `schnappschuss` (kern/schnappschuss.h), aber nur, was gesetzt ist; leer heißt
// wie bisher „aus Rundenart und Lage abgeleitet“ (kern/verfahren.h).
//
// Altdateien (Format 1/2) ergänzt der Lader nach dem Auflösen der Regelfassung
// (`ergaenzePhasenstand`):
//  - `phase`, `phasentyp`: die heutige Ableitung (phaseDerRunde,
//    phasentypDerRunde), also genau die bisherige Bedeutung, kein Raten.
//  - `plaetze`, `feldAus`: bleiben leer. Leer ist die heutige Ableitung
//    (anschließend an alle späteren Runden, Feld aus der Runde davor); ein
//    gesetzter Wert würde z. B. bei Altdateien mit zwei Endrunden anders rechnen.
//  - `schnappschuss`: aus dem Regelwerk des Turniers (schnappschussAusRegelwerk),
//    gekennzeichnet als abgeleitet.
//  - Ausnahme: Die letzte Runde eines Turniers bleibt ganz leer, außer sie ist
//    eine Platzierungsrunde. Sie ist noch offen; ihre Ableitung hängt an
//    Vorgabe und Starterfeld (Sichtung) und an der Folgerunde (Hoffnungsrunde)
//    und würde festgehalten beim Weiterarbeiten anders rechnen.
//  Grenze: Nimmt der Ablauf Runden zurück (spätere Runden gelöscht), ist die
//  wieder offene Runde schon festgehalten. Das Zurücknehmen müsste ihre Felder
//  leeren (Engine/Ablauf, Schritt 5).
// Runden, die im laufenden Programm angelegt werden, tragen die Felder erst,
// wenn die Engine (Schritt 5) sie setzt; bis dahin bleiben sie leer.
#pragma once

#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <string>

namespace tz {

// Schnappschuss der Runde `ri` aus dem Regelwerk `r`:
//  - Auswertung aus der Runde selbst (auswertungskennung, maßgeblich wie in
//    werteRunde), mit den Parametern des passenden Wertungsschemas;
//  - Ablauf des Turniers (ablaufDesTurniers, kern/engine.h), Planung (und Wertungswahl)
//    des Ablaufs; aus der Phase der Runde Startfolge, Auswahl, Platzierung der
//    Ausgeschiedenen; Gleichstandsbausteine des Wertungsschemas.
// Aufgenommen wird nur, was in diesem Programmstand als Baustein der passenden
// Facette umgesetzt ist (nie eine Kennung, die der Lader ablehnen würde, z. B.
// ein unlesbarer AJS-Block „ajs-4“). Fehlt das Regelwerk oder kennt der Ablauf
// die Phase nicht (z. B. „hoffnungsrunde“), bleibt es bei dem, was die Runde
// selbst hergibt. `abgeleitet` ist gesetzt.
Rundenschnappschuss schnappschussAusRegelwerk(const Turnier &t, int ri, const Regelwerk &r);

// Altdatei: ergänzt phase, phasentyp und schnappschuss jeder Runde, deren Feld
// leer ist (siehe oben). Verlangt die aufgelöste Regelfassung der Veranstaltung.
void ergaenzePhasenstand(Veranstaltung &v);

// Kanonischer Text des Schnappschusses (Fingerabdruck, z. B. Digi-Freigabe);
// leer bei leerem Schnappschuss.
std::string schnappschussText(const Rundenschnappschuss &s);

} // namespace tz

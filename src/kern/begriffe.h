// Englische Fachbegriffe des Tanzsports (DRK-07, WDSF): Tänze, Startgruppen,
// Turnierarten, Rundennamen und Rollen. Eine gemeinsame Tabelle für alle
// englischen Ausgaben (Druck, später auch der HTML-Export), damit derselbe
// deutsche Begriff überall gleich übersetzt wird. Quellen der Wortwahl:
// docs/anforderungen-wdsf.md, docs/wdsf-regeln-abgleich.md (Rundennamen
// „first round, re-dance, … semi final, final“, Rollen „Adjudicator“,
// „Chairperson“, „Scrutineer“) und der HTML-Export. Eigene Wahl, in den
// beiden Dokumenten nicht belegt: Tanznamen und -kürzel (W, T, V, F, Q,
// S, C, R, P, J, im internationalen Tanzsport üblich), Startgruppen
// (Juvenile, Junior, Youth, Adult, Senior), „Dance-off“ für die Stichrunde.
//
// Ohne Qt: reine std::string-Schnittstelle (UTF-8).
#pragma once

#include <string>

namespace tz {

// Englischer Fachbegriff zum deutschen (Tanz, Startgruppe, Turnierart,
// Rundenname, Rolle); leer, wenn der Begriff nicht in der Tabelle steht.
// Groß-/Kleinschreibung und Abkürzungen wie im Bestand ("Hgr.", "Sen. II").
std::string englischerBegriff(const std::string &deutsch);

// Deutsches Kurzzeichen eines Tanzes (LW, TG, WW, SF, QS, SB, CC, RB, PD, JV);
// leer bei unbekanntem Tanz.
std::string tanzkuerzel(const std::string &tanz);

// Englisches Kurzzeichen eines Tanzes (W, T, V, F, Q, S, C, R, P, J);
// leer bei unbekanntem Tanz.
std::string englischesTanzkuerzel(const std::string &tanz);

// Turnierbezeichnung wortweise ins Englische, nur Startgruppen und
// Turnierarten ("Hgr. II D Latein" → "Adult II D Latin", "Sen. I C Standard"
// → "Senior I C Standard"). Alle übrigen Wörter (Klassen, Eigennamen, frei
// erfasste Titel) bleiben stehen.
std::string englischeBezeichnung(const std::string &deutsch);

// Rundenname ins Englische: "Vorrunde" → "First round", "Endrunde" → "Final",
// "Hoffnungsrunde" → "Re-dance", "2. Zwischenrunde" → "Intermediate round 2";
// `vorEndrunde`: die Zwischenrunde ist die letzte vor der Endrunde →
// "Semi-final". Unbekannt: unverändert.
std::string englischerRundenname(const std::string &deutsch, bool vorEndrunde = false);

} // namespace tz

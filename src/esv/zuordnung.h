// Zuordnung unserer Begriffe zu den Schlüsseln der ESV – an EINER Stelle.
//
// Schlüssel laut Schlüsselverzeichnis der Doku (2.0.0-wip, Anhang)
// und laut common.json des Schemas (Enums `tanz`, `startgruppe`, `startklasse`,
// `wettbewerbsart`, `ltv-schluessel`, `rundentyp`, `wertungstyp`,
// `ergebnis-teilnahmetyp`, `ergebnis-meldungstyp`, `ergebnis-verwarnung-
// disqualifikation`). Tabellen und Begründungen: zuordnung.cpp.
#pragma once

#include "kern/modell.h"

#include <QJsonValue>
#include <QString>

#include <optional>
#include <string>

namespace tz::esv {

// Tanzkürzel (LW, TG, WW, SF, QU, SB, CC, RB, PD, JV …); leer = unbekannt.
QString tanzKuerzel(const std::string &tanz);
// Der eine Vortrag bei Formation und JMC heißt bei der ESV nach der Turnierart: STD, LAT, JMC, JAZZ. Sonst wie oben.
QString tanzKuerzel(const std::string &tanz, const std::string &turnierart);
// Startgruppe nach Enum `startgruppe` (z. B. "Hgr." → "Hgr"); leer = keine
// einzelne bekannte Gruppe (auch kombinierte wie "Jug./Hgr.").
QString startgruppe(const std::string &s);
// Startklasse nach Enum `startklasse` (BSW, D, C, B, A, S, PD); leer = unbekannt.
QString startklasse(const std::string &s);
// Wettbewerbsart nach Enum `wettbewerbsart`; leer = unbekannt. Leer im Modell
// gilt als "Einzel" (Vorgabe für Paarturniere).
QString wettbewerbsart(const std::string &s);
// Wie oben, dazu „Formation“ in Standard oder Latein: FormationStdLat.
QString wettbewerbsart(const std::string &s, const std::string &turnierart, bool wdsf = false);
// Solo oder Synchro Duo in Standard/Latein (TSO F III; intern „SoloStdLat“,
// „Synchro Duo“)? Aus der ESV gibt sie den Schlüssel vor (Turnier::esvWettbewerbsart);
// sonst Solo/Duo wie bei JMC. Die Disziplin steht in der Turnierart; Wertungstyp K/P wie Einzel.
bool istSoloDuoStdLat(const std::string &wettbewerbsart, const std::string &turnierart);
// Landesverband nach Enum `ltv-schluessel`; leer = unbekannt/kein LTV.
QString landesverband(const std::string &s);

// Wertungstyp einer Runde (K/P bei Einzel, FK/FP Formation Std/Lat, JK/JP
// JMC-Wettbewerbe). Leer = nicht abbildbar (Mannschaft: Mannschaftspunkte M).
QString wertungstyp(const QString &wettbewerbsart, Rundenart art);
bool istPlatzwertung(const QString &typ); // P, FP, JP

// Rundenschlüssel: Endrunde "F", sonst laufende Nummer 1…9 als Zahl (die
// Schlüssel 1–9 sind im Schema-Enum Zahlen, nur 1A/1B/R/F/FA/FB/PSR/RSR
// Zeichenketten). `nummer` = 1 für die erste Kreuzrunde. Ungültig (null) bei
// mehr als 9 Kreuzrunden.
QJsonValue rundenschluessel(Rundenart art, int nummer);

// Formation, Small Group: Wettbewerbe mit Teams, A- und B-Finale (FA, FB) und Stichrunden (PSR).
bool istGruppenwettbewerb(const QString &wettbewerbsart);

// Teilnahmestatus 1 (teilgenommen), 2 (fehlt entschuldigt), 3 (fehlt
// unentschuldigt); leer = nicht bestimmbar (Anwesenheit offen und in keiner Runde).
std::optional<int> teilnahmestatus(const Meldung &m, bool inEinerRunde);
// Meldungstyp 1 (regulär), 2 (Nachmeldung), 3 (Nachmeldung mittanzender
// Sieger), 4 (Nachmeldung Aufsteiger) aus Meldung::sonderstart (F I 6.6).
int meldungstyp(const Meldung &m);
// vd nur aus „disqualifiziert“: 0 ohne, 3 gewöhnliche Disqualifikation. Die
// Ergebnisdatei nimmt verwarnungDisqualifikationImTurnier (kern/auswertung.h),
// das auch 1/2 (Schrittbegrenzung, F I 10.2) liefert.
int verwarnungDisqualifikation(bool disqualifiziert);

// Eingetragene Sterne (Meldung::gesetztFuerRunde): 0, 1 (Einstieg in Runde 2) oder 2 (Runde 3).
int sterneVon(const Meldung &m);

} // namespace tz::esv

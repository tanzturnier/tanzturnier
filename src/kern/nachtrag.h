// Paare, die nach dem Anlegen der ersten Runde dazukommen (Nachmeldung oder verspäteter Check-in):
// Sie gelten als anwesend, stehen aber nicht in Runde::startnummern und in keiner Gruppe. Hier wird
// das erkannt, benannt und auf Wunsch behoben, ohne die anderen Gruppen anzufassen.
//
// Regeln (docs/tso-2027-abgleich.md, „Nachtrag in eine ausgeloste erste Runde“):
// - Nutzerentscheidung 2026-12-29: Wer dazukommt, tanzt in jedem Tanz in der letzten Gruppe mit. Es wird
//   nicht neu gelost; liegt die Gruppe dann über der Höchstzahl der Fläche, warnt das Programm nur.
// - TSO F I 6.5.4.6: Die Kreuzvorgabe hängt an der Zahl der Paare und zieht mit. Beginnt das Turnier
//   mit einem Paar mehr mit einer anderen Runde, wird neu angelegt statt nachgetragen.
// - TSO F I 6.5.1.5: Der Start ist mit dem ersten Tanz erfolgt. In eine laufende Runde kommt niemand mehr.
#pragma once

#include "kern/modell.h"

#include <string>
#include <vector>

namespace tz {

// Anwesende Starter, die in der ersten Runde fehlen, aufsteigend. Leer, sobald etwas gewertet ist,
// und für Paare mit Freilos oder Sternchen, die erst später einsteigen.
std::vector<int> fehltInErsterRunde(const Veranstaltung &v, const Turnier &t);

// --- Nachmeldung ohne Freigabe der ESV (ESV-Zertifizierung 2015, 5.1; Nutzerentscheidung 2026-12-30) ---
// Zu von Hand angelegten DTV-Turnieren gibt es keine Freigabe der ESV. Eine Nachmeldung ist dort möglich, zählt aber
// erst nach der Bestätigung durch die Turnierleitung; vorher geht das Turnier nicht weiter. Mittanzende Sieger und
// Aufsteiger brauchen keine (F I 6.6), ebenso Turniere von WDSF und TAF.
void merkeNachmeldung(const Turnier &t, Meldung &m);
// Wer jetzt noch von Hand gemeldet wird, ist nachgemeldet: nach der Auslosung, beim DTV schon nach dem Turnierbeginn.
bool meldungIstNachmeldung(const Turnier &t);
// Status, Vermerk im Turnierbericht und merkeNachmeldung.
void kennzeichneNachmeldung(Turnier &t, Meldung &m, const std::string &jetzt);
// Von Hand zu `t` melden, mit Kennzeichen, falls es schon eine Nachmeldung ist; kombiniert im führenden Turnier.
// nullptr: abgelehnt, `grund` nennt den Weg.
Meldung *meldeVonHand(Veranstaltung &v, Turnier &t, int starterId, const std::string &jetzt, std::string *grund);
// Startnummern der noch nicht bestätigten Nachmeldungen, aufsteigend; Abgemeldete zählen nicht.
std::vector<int> offeneNachmeldungen(const Turnier &t);
// Bestätigt alle offenen, je Paar mit einem Vermerk im Turnierbericht.
void bestaetigeNachmeldungen(Turnier &t, const std::string &jetzt);

// Warum sich die Nummern nicht in die Runde aufnehmen lassen; leer = möglich.
std::string nachtragHindernis(const Veranstaltung &v, const Turnier &t, const std::vector<int> &nummern);
// Kreuzvorgabe nach der Aufnahme. Eine von Hand geänderte Vorgabe bleibt.
int kreuzvorgabeMitNachtrag(const Veranstaltung &v, const Turnier &t, const std::vector<int> &nummern);

// Warnung, wenn die letzte Gruppe mit diesen Nummern über der Höchstzahl der Fläche liegt; leer = nein. Sperrt nicht.
std::string hoechstzahlWarnung(const Veranstaltung &v, const Turnier &t, const std::vector<int> &nummern);

// Nimmt die Nummern in die erste Runde auf, in die letzte Gruppe jedes Tanzes, und vermerkt es; alle anderen behalten ihre Gruppen.
// Eine überschrittene Höchstzahl und wer die Aufnahme zugelassen hat (leer = nicht genannt), stehen mit im Vermerk.
// Leer = erledigt, sonst der Grund (dann ist nichts geändert).
std::string trageInErsteRundeNach(const Veranstaltung &v, Turnier &t, const std::vector<int> &nummern, const std::string &jetzt,
                                  const std::string &zugelassenVon = {});

// "LW Gruppe 2, TG Gruppe 1" bzw. "Gruppe 2 in allen Tänzen"; leer ohne Auslosung.
std::string gruppenDesStarters(const Turnier &t, const Runde &r, int startnummer);

// Je Zeile ein Satz für den Ablauf: wer fehlt, zuletzt der nächste Schritt. Leer = niemand fehlt.
// Bleibt auch nach der ersten Wertung stehen (R4-GV-1): dann für anwesende Paare, die in keiner Runde stehen.
std::vector<std::string> nachtragHinweise(const Veranstaltung &v, const Turnier &t);
// Paare der angelegten, noch nicht begonnenen ersten Runde sind gesperrt, und ohne sie hätte die Runde eine andere Art oder
// Kreuzvorgabe (TSO F I 6.5.4.6): was abweicht und der nächste Schritt. Leer = passt.
std::string sperrHinweisErsteRunde(const Veranstaltung &v, const Turnier &t);
// Die Hinweise von nachtragHinweise für den Helfer am Check-in, zu einem Starter; leer = nichts zu sagen.
std::string checkinRundenhinweis(const Veranstaltung &v, const Turnier &t, int starterId, const std::string &titel);

} // namespace tz

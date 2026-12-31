// Zugeloste Partner (Jack & Jill, TAF F.4): Leader und Follower sind zwei Turniere derselben Veranstaltung mit
// getrennter Wertung und tanzen zusammen. Je Tanz bekommt jeder einen anderen Partner; sind auf einer Seite weniger,
// tanzen dort einige mehrfach, gewertet wird ihr erster Durchgang. Im Finale tanzt jeder mit jedem.
// Partner aus früheren Runden werden gemieden, soweit das Feld es hergibt (Annahme TAF-A39).
// Welche Wettbewerbsart die andere Seite ist, steht in der Regeldatei („partner“).
#pragma once

#include "kern/modell.h"

#include <cstdint>
#include <string>
#include <vector>

namespace tz {

struct Regelwerk;

// Verlangt die Wettbewerbsart zugeloste Partner?
bool mitPartnerlosung(const Turnier &t, const Regelwerk &regeln);
// Index des Turniers der anderen Seite: gleiche Startgruppe, Startklasse und Form; -1 = keines.
int partnerturnier(const Veranstaltung &v, int turnierIndex, const Regelwerk &regeln);
// Leer = die Runde kann gelost werden; sonst der Grund.
std::string partnerlosungHindernis(const Veranstaltung &v, int turnierIndex, int rundenIndex, const Regelwerk &regeln);
// Liegen für die Runde oder die Runde, die drüben zugleich getanzt wird, schon Wertungen vor? Dann bleibt die Losung.
// Die Nummern der beiden Runden können verschieden sein: Eine Seite hat mitunter eine Zwischenrunde mehr.
bool partnerrundeGewertet(const Veranstaltung &v, int turnierIndex, int rundenIndex, const Regelwerk &regeln);
// Lost die Partner der Runde für beide Turniere (Runde::partner) und bildet daraus deren Gruppen (höchstens `jeGruppe`
// Paare gleichzeitig). Rückgabe wie partnerlosungHindernis.
std::string losePartner(Veranstaltung &v, int turnierIndex, int rundenIndex, int jeGruppe, std::uint64_t startwert,
                        const std::string &zeitpunkt, const Regelwerk &regeln);
// Passt die Losung noch zu den Antretenden beider Runden?
bool partnerlosungPasst(const Veranstaltung &v, int turnierIndex, int rundenIndex, const Regelwerk &regeln);

} // namespace tz

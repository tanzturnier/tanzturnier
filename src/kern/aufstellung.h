// Aufstellung von Formationen und Gruppen (docs/anforderungen-dtv.md 1.2.7,
// 1.6.1, 2.10 bis 2.10.2; additiv 2026-12-26).
//
// Die Aktiven stehen am Starter (`Starter::aufstellung`). Für die erste Runde
// gilt das Kennzeichen `startet` aus der Startliste, bis jemand es ändert. Jede
// spätere Runde übernimmt die Aufstellung der Runde davor, bis sie geändert wird.
#pragma once

#include "kern/ablaufdefinition.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <string>
#include <vector>

namespace tz {

// Wettbewerbsart mit Aufstellung: Formation, Solo-Formation, Formation JMC, Small Group.
bool hatAufstellung(const Turnier &t);

std::string aktivenschluessel(const Aktiver &a); // DTV-Nummer, sonst der Name
// „Muster, Erika / GER (w)“ (2.10.2)
std::string aktiverText(const Aktiver &a);
// Sortierschlüssel nach DIN 5007, Variante 2: ä = ae, ö = oe, ü = ue, ß = ss; ohne Groß und klein, ohne Akzente.
std::string din5007(const std::string &text);
// Alle Aktiven in dieser Reihenfolge (Nachname, dann Vorname), Geschlechter nicht getrennt.
std::vector<const Aktiver *> sortierteAktive(const Starter &s);

// Schlüssel der Startenden in Runde `runde` (0 = erste, auch bevor es sie gibt).
std::vector<std::string> startende(const Turnier &t, int runde, const Starter &s);
// Setzt sie. Solange es keine Runde gibt, am Starter (Vorgabe der ersten Runde), sonst an der Runde.
void setzeStartende(Veranstaltung &v, Turnier &t, int runde, int starterId, const std::vector<std::string> &aktive);

// Mindestanteil einer Staatsangehörigkeit für dieses Turnier (TSO 2027 G I 11.12, G II 61.12); nullptr = keiner.
const Staatsangehoerigkeitsregel *staatsangehoerigkeitsregel(const Turnier &t, const Regelwerk &regeln);
// Verstöße gegen Mindest-, Höchst- und Ausländerzahl der ESV und gegen den Mindestanteil des Regelwerks;
// leer = in Ordnung oder keine Grenzen bekannt. Formation Standard/Latein zählt Herren und Damen getrennt,
// sonst alle zusammen. Ohne Nationalität zählt niemand als deutsch, das wird gesondert gemeldet.
std::vector<std::string> pruefeAufstellung(const Turnier &t, const Regelwerk &regeln, const Starter &s, const std::vector<std::string> &aktive);
// Je Team mit Verstoß eine Zeile „Nr. 3 Name: …“, für alle Antretenden vor Runde `runde`.
std::vector<std::string> aufstellungshinweise(const Veranstaltung &v, const Turnier &t, int runde);

// Alle, die in mindestens einer Runde getanzt haben, in der das Team antrat (1.6.1); sortiert.
std::vector<const Aktiver *> eingesetzteAktive(const Turnier &t, const Starter &s, int startnummer);

} // namespace tz

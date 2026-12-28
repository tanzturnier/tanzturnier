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

#include <optional>
#include <string>
#include <vector>

namespace tz {

// Wettbewerbsart mit Aufstellung: Formation, Solo-Formation, Formation JMC, Small Group.
bool hatAufstellung(const Turnier &t);

std::string aktivenschluessel(const Aktiver &a); // DTV-Nummer, von Hand auch MIN, sonst der Name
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

// Aktive von Hand eintragen, berichtigen und entfernen (additiv 2026-12-28). Nicht bei Teams, deren Aktive die
// ESV geliefert hat: Dort darf nur antreten, wer im Portal aufgestellt ist (TSO G I 11.4, G II 61.4).
bool aktiveBearbeitbar(const Starter &s);
struct Aktivenaenderung {
    int starterId = 0;
    std::string alt;            // Schlüssel; leer = neu eintragen
    std::optional<Aktiver> neu; // leer = entfernen
};
enum class Aktivenfehler { Keiner, NichtBearbeitbar, NameFehlt, Doppelt, Unbekannt, HatGetanzt };
// Ändert sich dabei der Schlüssel, ziehen die Aufstellungen der Runden mit. Wer in einer Runde aufgestellt ist, lässt sich nicht entfernen.
Aktivenfehler aendereAktive(Veranstaltung &v, const Aktivenaenderung &a);

// Setzt die Aufstellung einer Runde, ohne spätere zu verändern: Folgt schon eine Runde, die sie übernommen hat, behält
// die ihren Stand. War dort niemand aufgestellt, übernimmt sie den neuen.
void berichtigeStartende(Veranstaltung &v, Turnier &t, int runde, int starterId, const std::vector<std::string> &aktive);

// Mindestanteil oder Mindestzahl einer Staatsangehörigkeit für dieses Turnier (TSO 2027 G I 11.12, G II 61.12; WDSF F.1.2); nullptr = keiner.
const Staatsangehoerigkeitsregel *staatsangehoerigkeitsregel(const Turnier &t, const Regelwerk &regeln);
// Fehlende Angabe der Aktiven, Verstöße gegen Mindest-, Höchst- und Ausländerzahl der ESV und gegen den
// Mindestanteil des Regelwerks; leer = in Ordnung. Ohne Zahlen der ESV gilt die Teamgröße des Regelwerks
// (TSO G I 2.1, G II 52.1, I 2.2; WDSF F.1.1), bei Paaren als Gesamtzahl, weil gleichgeschlechtliche Paare möglich sind. Formation Standard/Latein zählt Herren und Damen getrennt,
// sonst alle zusammen. Ohne Nationalität zählt niemand als deutsch, das wird gesondert gemeldet.
std::vector<std::string> pruefeAufstellung(const Turnier &t, const Regelwerk &regeln, const Starter &s, const std::vector<std::string> &aktive);
// Wer in Runde `runde` tanzt und in der ersten Runde des Teams nicht dabei war, aus allen Runden bis dahin zusammen
// (Ersatz nach TSO G I 2.2, 11.11; WDSF F.1.3).
int ersatzeinsaetze(const Turnier &t, const Starter &s, int startnummer, int runde);
// Alles für ein Team vor Runde `runde`: pruefeAufstellung, die Zahl der Ersatzleute und wer im selben Turnier schon
// in einem anderen Team tanzt (WDSF F.1.1; erkannt an DTV-ID oder MIN, ohne Nummer am Namen).
std::vector<std::string> aufstellungsbefund(const Veranstaltung &v, const Turnier &t, const Regelwerk &regeln, const Starter &s, int startnummer, int runde);
// Je Team mit Verstoß eine Zeile „Nr. 3 Name: …“, für alle Antretenden vor Runde `runde`.
std::vector<std::string> aufstellungshinweise(const Veranstaltung &v, const Turnier &t, int runde);

// Wer in welchen Runden getanzt hat (Index in Turnier::runden); sortiert wie das Formblatt. Runden, zu denen das Team
// nicht angetreten ist, zählen nicht.
struct Einsatz {
    const Aktiver *aktiver = nullptr;
    std::vector<int> runden;
};
std::vector<int> getanzteRunden(const Turnier &t, int startnummer);
std::vector<Einsatz> einsaetze(const Turnier &t, const Starter &s, int startnummer);
// Alle, die in mindestens einer dieser Runden getanzt haben (1.6.1); sortiert.
std::vector<const Aktiver *> eingesetzteAktive(const Turnier &t, const Starter &s, int startnummer);

} // namespace tz

// Aufstellung von Formationen und Gruppen (docs/anforderungen-dtv.md 1.2.7,
// 1.6.1, 2.10 bis 2.10.2; additiv 2026-12-26).
//
// Die Aktiven stehen am Starter (`Starter::aufstellung`). Für die erste Runde
// gilt das Kennzeichen `startet` aus der Startliste, bis jemand es ändert. Jede
// spätere Runde übernimmt die Aufstellung der Runde davor, bis sie geändert wird.
//
// Wer Ersatz ist, wird in der ersten Runde des Teams gemeldet und gilt für das ganze
// Turnier (`Turnier::ersatzleute`). In den Folgerunden darf nur tanzen, wer in der
// ersten Runde getanzt hat oder als Ersatz gemeldet ist (F-A21 in docs/wettbewerbsarten/formation.md).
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
// Dieselbe Person? Gleiche Nummer; der Name zählt nur, wenn keine Nummer zum Vergleich da ist.
bool gleichePerson(const Person &a, const Person &b);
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

// Mehrplatz: Was an einem Team geändert wurde, damit ein anderer Rechner es nachtragen kann. Die Aktiven stehen am Starter und
// reisen deshalb nicht mit dem Turnier; den ganzen Starter zu ersetzen, verlöre dort inzwischen Geändertes.
struct Aktivenwechsel {
    std::vector<std::string> frueher; // bisherige Schlüssel, ältester zuerst; leer = neu eingetragen
    std::string jetzt;                // leer = entfernt
    bool neu = false;                 // neu eingetragen und danach noch berichtigt (dann steht in `frueher` der erste Eintrag)
};
struct Teamaenderung {
    std::vector<Aktivenwechsel> aktive;
    bool startende = false; // auch, wer vor der ersten Runde aufgestellt ist (Aktiver::startet)
    // Nur mit `startende`: wer vor jeder dieser Änderungen aufgestellt war (Schlüssel). Steht dort inzwischen eine andere Auswahl,
    // bleibt sie, und die Rückgabe nennt es. Leer = ohne Vergleich setzen (jemand hat beide gesehen und entschieden, Prüfliste).
    std::vector<std::vector<std::string>> vorher;
    bool leer() const { return aktive.empty() && !startende; }
};
void merkeAenderung(Teamaenderung &t, const Aktivenaenderung &a);
void merkeAenderung(Teamaenderung &t, const Teamaenderung &spaeter);
// Trägt sie ein; `von` ist das Team mit dem neuen Stand. Mehrmals anwendbar. Rückgabe: was sich nicht eintragen ließ. Wer dort
// inzwischen entfernt oder anders berichtigt wurde, wird nicht noch einmal angelegt.
std::vector<std::string> uebernimmTeamaenderung(Veranstaltung &v, const Starter &von, const Teamaenderung &a);

// Steht sie in `v` so, wie sie gemeint war?
bool teamaenderungWirkt(const Veranstaltung &v, const Starter &von, const Teamaenderung &a);
// Schlüssel derer, die vor der ersten Runde aufgestellt sind (Aktiver::startet).
std::vector<std::string> aufgestellte(const Starter &s);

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
// Gibt es in dieser Art Ersatzleute? Nur dann gibt es die Meldung und ihre Prüfung. Führt das Regelwerk die Art
// nicht (ältere eingebettete Fassung, eigene Regeln), haben Formationen Ersatz, nur ohne Höchstzahl.
bool hatErsatz(const Turnier &t, const Regelwerk &regeln);
// Die Runde bis `runde`, in der das Team zuerst mit erfasster Aufstellung getanzt hat; ohne eine solche `runde` selbst.
int stammrunde(const Turnier &t, const Starter &s, int startnummer, int runde);
// Tanzt das Team in Runde `runde` genau so wie in seiner Runde davor? Nein, wenn niemand aufgestellt ist oder es keine davor gibt.
bool unveraendert(const Turnier &t, const Starter &s, int startnummer, int runde);
// Als Ersatz gemeldete Aktive eines Teams (Schlüssel).
std::vector<std::string> ersatzleute(const Turnier &t, int starterId);
void meldeErsatz(Turnier &t, const Starter &s, const std::vector<std::string> &aktive);
// Wer in Runde `runde` tanzen darf: in der Stammrunde alle, danach deren Startende und die Ersatzleute.
std::vector<std::string> einsetzbare(const Turnier &t, const Regelwerk &regeln, const Starter &s, int startnummer, int runde);
// Wer in Runde `runde` tanzt und in der ersten Runde des Teams nicht dabei war, aus allen Runden bis dahin zusammen
// (Ersatz nach TSO G I 2.2, 11.11; WDSF F.1.3).
int ersatzeinsaetze(const Turnier &t, const Starter &s, int startnummer, int runde);
// Alles für ein Team vor Runde `runde`: pruefeAufstellung, Zahl und Meldung der Ersatzleute und wer im selben Turnier schon
// in einem anderen Team tanzt (WDSF F.1.1; erkannt an DTV-ID oder MIN, ohne Nummer am Namen). Eine unverändert
// übernommene Aufstellung ist schon geprüft und bekommt keinen Befund mehr.
std::vector<std::string> aufstellungsbefund(const Veranstaltung &v, const Turnier &t, const Regelwerk &regeln, const Starter &s, int startnummer, int runde);
// Je Team mit Verstoß eine Zeile „Nr. 3 Name: …“, für alle Antretenden vor Runde `runde`.
std::vector<std::string> aufstellungshinweise(const Veranstaltung &v, const Turnier &t, int runde);

// --- Digitale Startaufstellung der ESV (additiv 2026-12-28; docs/schnittstelle-esv.md 9.5c) ---
// Ein Zusatz: Die Aufstellung lässt sich weiter vor jeder Runde und dazwischen von Hand ändern.

// Kürzel der Runde für die ESV, je Turnier eindeutig: VR, ZR1, ZR2, HR, KF, ER; leer = die Runde gibt es noch nicht.
std::string aufstellungskuerzel(const Turnier &t, int runde);
// Womit die ESV nach der Aufstellung eines Teams gefragt wird; turnier 0 = für dieses Team geht es nicht digital.
// Im kombinierten Turnier zählt das Turnier, zu dem das Team gemeldet ist.
struct Aufstellungsanfrage {
    int turnier = 0, mannschaft = 0, startkarte = 0;
};
// `auchOhneKennzeichen`: auch bei Turnieren und Teams aus der ESV, die sie nicht als digital gemeldet hat, etwa weil die
// Startliste davor geladen wurde. Dann sagt erst die Antwort, ob es eine Aufstellung gibt.
Aufstellungsanfrage aufstellungsanfrage(const Veranstaltung &v, const Turnier &t, int starterId, bool auchOhneKennzeichen = false);
// Mindestens ein gemeldetes Team dieses Turniers hat eine digitale Aufstellung.
bool hatDigitaleAufstellung(const Veranstaltung &v, const Turnier &t, bool auchOhneKennzeichen = false);

const DigitaleAufstellung *rundenabruf(const Turnier &t, int runde, int starterId);
const DigitaleAufstellung *letzteAufstellung(const Turnier &t, int starterId);
// Merkt eine Antwort: verbindliche an der Runde, gelieferte Aufstellungen zusätzlich als letzten Stand des Teams.
void merkeAbruf(Turnier &t, int runde, const DigitaleAufstellung &a);
// Schlüssel der Aktiven im Einsatz. Leer mit Grund, wenn niemand im Einsatz ist oder jemand nicht in der Liste des Teams steht.
std::vector<std::string> aktiveImEinsatz(const Starter &s, const DigitaleAufstellung &a, std::string *grund = nullptr);
// Schlüssel der Ersatzleute laut ESV, soweit sie in der Liste des Teams stehen.
std::vector<std::string> aktiveAlsErsatz(const Starter &s, const DigitaleAufstellung &a);
// ESV nicht erreicht: Soll der letzte bekannte Stand gelten? Ja, wenn niemand aufgestellt ist oder er neuer ist als der
// zuletzt übernommene; sonst bleibt die Aufstellung, wie sie ist.
bool letzterStandGilt(const Turnier &t, int runde, const Starter &s);
// Tanzt in der Runde genau, wer im Abruf für sie im Einsatz steht? false auch ohne Abruf.
bool entsprichtAbruf(const Turnier &t, int runde, const Starter &s);
// Version der Startkarte, die dem Turnier vorliegt und geprüft ist: die des ersten Ladens, außer jemand hat eine neuere bestätigt.
int vorliegendeStartkarte(const Turnier &t, const Starter &s);
// Jemand hat die Startkarte des Teams geprüft: ab jetzt gilt die Version der zuletzt geladenen Startliste.
void bestaetigeStartkarte(Turnier &t, const Starter &s);
// Die Schnittstelle ist noch in der Erprobung und freiwillig: Ein fehlender oder gescheiterter Abruf bleibt ohne Folgen,
// also kein Warnzeichen, keine Rückfrage vor dem Start, kein Vermerk und keine geänderte Aufstellung. Er steht nur im
// Kasten der ESV. Auf false setzen, sobald sie verbindlich ist.
inline constexpr bool kDigitaleAufstellungErprobung = true;
// Was vor der Runde zur digitalen Aufstellung noch offen ist; leer = nichts, auch wenn von Hand aufgestellt wurde.
std::string digitalerBefund(const Veranstaltung &v, const Turnier &t, int starterId, int runde);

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

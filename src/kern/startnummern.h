// Startnummern: Reichweite, freie Nummern und die Vergabe an alle Gemeldeten.
//
// Reichweite (StartnummernModus):
// - Einheitlich: Ein Starter trägt in allen Turnieren dieselbe Nummer.
// - JeTag: dieselbe Nummer in allen Turnieren eines Tages; an anderen Tagen darf
//   sie jemand anders tragen.
// - JeTurnier: jedes Turnier nummeriert für sich.
// Paare, Einzelstarter und Teams (StarterArt) haben getrennte Nummernkreise: Nr. 5
// darf es als Paar und als Solist geben. Innerhalb eines Turniers bleibt jede
// Nummer eindeutig.
//
// WDSF: In WDSF-Turnieren sind Startnummern zwei- bis dreistellig (Rules D.4.5). Maßgeblich
// ist die Meldung zu einem WDSF-Turnier; eine WDSF-Kennung der Person sagt darüber nichts.
#pragma once

#include "modell.h"
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace tz {

inline constexpr int kWdsfStartnummerVon = 10;
inline constexpr int kWdsfStartnummerBis = 999;
inline constexpr int kDreistelligVon = 100;
inline constexpr int kDreistelligBis = 999;
inline constexpr int kStartnummerMax = 99999;

// Tag eines Turniers für die Nummern: sein Datum, ohne Datum der erste Tag der Veranstaltung.
std::string nummerntag(const Veranstaltung &v, const Turnier &t);
// Gilt eine in `a` vergebene Nummer auch in `b`? Bei JeTurnier nur für dasselbe Turnier.
bool gleicherNummernkreis(const Veranstaltung &v, const Turnier &a, const Turnier &b);
// Ist der Starter zu einem WDSF-Turnier gemeldet (nicht abgemeldet), dessen Nummern auch in `t` gelten?
bool tanztWdsfTurnier(const Veranstaltung &v, const Turnier &t, int starterId);

// Darf `starterId` im Turnier die Nummer `nummer` tragen? `art`, wenn der
// Starter noch nicht in der zentralen Liste steht oder seine Art wechseln soll.
bool startnummerFrei(const Veranstaltung &v, const Turnier &t, int nummer, int starterId,
                     std::optional<StarterArt> art = std::nullopt);
// Behielten bei einem Wechsel der Starterart alle Nummern des Starters ihre Eindeutigkeit?
bool starterartMoeglich(const Veranstaltung &v, int starterId, StarterArt art);
// Nummer, die der Starter im Turnier bekäme: die in der Reichweite schon vergebene, sonst die
// nächste freie seines Nummernkreises; für WDSF-Turniere, solange möglich, 10 bis 999.
int naechsteStartnummer(const Veranstaltung &v, const Turnier &t, int starterId);
// Freie Nummer von 10 bis 999 für den Starter, gültig in der ganzen Reichweite des Turniers; 0 = keine frei.
int freieWdsfNummer(const Veranstaltung &v, const Turnier &t, int starterId);
// Vergäbe eine Meldung zum Turnier eine neue Nummer (in der Reichweite noch keine, oder sie ist dort nicht frei)?
bool brauchtNeueNummer(const Veranstaltung &v, const Turnier &t, int starterId);

// Meldet den Starter zum Turnier (falls noch nicht gemeldet) und vergibt die
// Startnummer. Liefert die Meldung. Bei einem Partner eines kombinierten Turniers
// steht sie im führenden; gibt es den Starter dort schon, ist es diese Meldung
// (vorher kombinationSperrtMeldung fragen, kern/kombiniert.h).
Meldung &melde(Veranstaltung &v, Turnier &t, int starterId);
// Setzt die Nummer einer Meldung (in allen Turnieren der Reichweite, einheitlich
// auch als globale Nummer) und zieht die Runden samt Wertungen, Ausfällen und
// Vermerken nach. false, wenn die Nummer nicht frei ist.
// Nur in den Runden und Stichrunden eines Turniers, nicht an der Meldung.
void ersetzeInRunden(Turnier &t, int alt, int neu);
bool setzeStartnummer(Veranstaltung &v, Turnier &t, int starterId, int nummer);
// Setzt mehrere Nummern zugleich (Starter → neue Nummer), auch im Tausch oder in
// einer Kette. Wessen Nummer dabei nicht frei wird, der behält seine alte.
// Liefert die Starter mit neuer Nummer.
std::set<int> setzeStartnummern(Veranstaltung &v, Turnier &t, std::map<int, int> ziele);
// Nimmt die Meldung zurück; Startnummer verschwindet auch aus den Runden.
void entferneMeldung(Turnier &t, int starterId);
// Wie entferneMeldung; je Turniertag bleibt die Nummer am Starter gemerkt, damit
// er sie beim Ummelden behält, solange sie frei ist.
bool meldeAb(Veranstaltung &v, Turnier &t, int starterId);
// Gleicht die Nummern der Starter an ihre Meldungen an (vor dem Umstellen auf
// einheitlich). Nummern nicht gemeldeter Starter entfallen, wenn sie vergeben sind.
void uebernimmStarternummern(Veranstaltung &v);

// Erfüllen die vorhandenen Meldungen den Modus (ein Starter hat in der Reichweite
// eine Nummer, keine Nummer gehört dort zwei Startern derselben Art)?
bool nummernPassenZu(const Veranstaltung &v, StartnummernModus modus);
bool einheitlichMoeglich(const Veranstaltung &v);
// Trägt der Starter in diesem Turnier eine Nummer außerhalb 10 bis 999, obwohl er dort für die WDSF gemeldet ist?
bool wdsfNummerUnzulaessig(const Veranstaltung &v, const Turnier &t, int starterId);
// Hinweis, wenn in einem WDSF-Turnier Nummern außerhalb 10 bis 999 vergeben sind; sonst leer.
std::string wdsfNummernHinweis(const Veranstaltung &v, const Turnier &t);
// Hinweis, wenn ein Starter dieses Turniers in der Reichweite noch eine andere Nummer trägt oder seine
// Nummer dort auch einem anderen Starter derselben Art gehört (etwa nach dem Verlegen auf einen
// anderen Tag oder dem Wechsel der Reichweite); sonst leer.
std::string nummernkonfliktHinweis(const Veranstaltung &v, const Turnier &t);
// Hat der Starter in der Reichweite des Turniers eine Nummer, die bei der Vergabe an alle bleibt
// (anwesend vermerkt oder Turnier mit angelegter Runde)?
bool nummerStehtFest(const Veranstaltung &v, const Turnier &t, int starterId);

// --- Vergabe an alle Gemeldeten ---------------------------------------------
struct Nummernbereich {
    int anzahl = 0;
    int von = 0, bis = 0; // kleinste und größte neu vergebene Nummer; 0 = alle behalten ihre
};
struct Nummernkreisergebnis {
    std::string tag;     // nur JeTag
    int turnier = -1;    // nur JeTurnier: Index
    StarterArt art = StarterArt::Paar; // nicht bei JeTurnier
    Nummernbereich wdsf;    // Starter, die ein WDSF-Turnier tanzen
    Nummernbereich uebrige;
    int behalten = 0;       // davon mit bisheriger Nummer (eingecheckt oder Turnier begonnen)
};
struct Nummernvergabe {
    std::string fehler; // nicht leer: nichts geändert
    std::vector<Nummernkreisergebnis> kreise;
};
// Nummeriert alle gemeldeten Starter neu, in der Reihenfolge der zentralen Liste
// und getrennt nach Nummernkreisen. Mit Veranstaltung::startnummernWdsfZuerst
// (Einheitlich, JeTag) bekommen zuerst die Starter mit WDSF-Turnier die Nummern
// 10 bis 999, alle übrigen des Kreises danach Nummern ab startnummernUebrigeAb.
// Ein Kreis ohne WDSF-Turnier zählt ab 1. Mit startnummernDreistellig beginnt die Zählung
// (auch die der WDSF-Starter) bei 100, wenn dort für alle Platz bis 999 ist. Wer anwesend vermerkt ist oder in einem
// Turnier mit angelegter Runde steht, behält seine Nummer. Widersprechen sich solche
// Nummern (ein Starter hat zwei, oder zwei Starter derselben Art haben dieselbe),
// wird nichts geändert und `fehler` nennt die Starter.
Nummernvergabe vergebeStartnummern(Veranstaltung &v);

} // namespace tz

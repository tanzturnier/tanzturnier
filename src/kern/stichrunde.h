// Stichrunden im Turnier (2026-12-19): Anlass erkennen, anlegen, erfassen,
// auswerten und ins Gesamtergebnis einarbeiten. Reine Funktionen, keine Oberfläche.
//
// Drei Anlässe mit verschiedener Wirkung:
// - Meisterschaft (TSO F I 6.5.6): Platzgleichheit in Vor-/Zwischenrunden über
//   den letzten zur Meisterschaft berechtigenden Platz. Pflicht, alle
//   Turniertänze (6.5.6.2), Gleichstand nach Skating bleibt geteilt (6.5.6.3).
//   Der vor der Stichrunde geteilte Platz bleibt im Ergebnis stehen (6.5.6.4);
//   die Stichrunde entscheidet nur die Berechtigung.
// - Platz eins (Anhang 2 Regel 11): Gleichstand um Platz 1 auch nach Regel 11.
//   Wer über Stichrunde oder geteilten Platz entscheidet, steht in der
//   Regeldatei (regeln.zustaendig.gleichstandPlatzEins; Annahme F7a).
//   Ändert nur die strittigen Plätze.
//   Annahmen (Regel 11 sagt dazu nichts): es tanzen alle auf Platz 1
//   gleichstehenden Paare, in allen Turniertänzen (wie 6.5.6.2); bleibt auch
//   in der Stichrunde Gleichstand, bleibt der Platz geteilt (wie 6.5.6.3).
// - Qualifikation (JMC, TSO I 17.8 und 21.3; Ablaufregel „qualifikation“): Geht die Grenze
//   der berechtigten Plätze durch die in einer Runde Ausgeschiedenen, tanzen diese alle eine
//   Platzierungsrunde; ihr Ergebnis ersetzt die Plätze nach Kreuzen. Ein Gleichstand über die
//   Grenze in der Endrunde ist eine gewöhnliche Stichrunde um diesen Platz (PlatzEins).
//
// Formation: Die Wertungsrichter werden für jede Stichrunde neu in Gruppen gelost, und bei
// Gleichstand entscheiden die unteren (G I 18.1, 19.3).
//
// Ob ein Regelwerk Stichrunden kennt, sagt regeln.verfahren.stichrunde
// ("skating" = ja, "keine" = nicht vorgesehen).
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace tz {

struct Stichrundenanlass {
    bool moeglich = false;
    Stichrundenzweck zweck = Stichrundenzweck::PlatzEins;
    int nachRunde = -1;
    std::vector<int> startnummern;  // aufsteigend
    Platzbereich platz;             // umstrittener Platzbereich
    int freiePlaetze = 0;
    int wiederholung = 0;           // > 0: die Stichrunde davor endete gleich
    bool siegerDisqualifiziert = false; // Redance der Nächsten, kein Gleichstand (TAF L.3.5)
    std::string grund;              // warum nicht möglich (leer, wenn möglich)
};

// Um welche Plätze sieht das Regelwerk Stichrunden vor? {1, 1} beim Einzel,
// {0, 0} = keine. Mit eigenem Ablauf (Schema 2) nach dessen `stichrunde` und der
// Turnierform, z. B. DM Formation Platz 1 und 2, Aufstiegsturnier Platz 1 bis 4
// (TSO G I 15.4).
Platzbereich stichrundenplaetze(const Turnier &t, const Regelwerk &regeln);
// "Stichrunde um Platz 2" bzw. "Stichrunde zur Meisterschaftsqualifikation".
std::string stichrundenName(const Stichrunde &s);

// Gleichstand um einen dieser Plätze in der ausgewerteten Endrunde? Der beste
// geteilte Platz zuerst; schon angesetzte Stichrunden zählen als erledigt.
// (Beim Einzel ist das der Gleichstand um Platz 1 nach Skating, daher der Name.)
Stichrundenanlass stichrundeUmPlatzEins(const Turnier &t, const Regelwerk &regeln);
// Der Gleichstand des Anlasses bleibt nach Entscheidung geteilt (Turnierablauf::platzGeteilt).
bool bleibtGeteilt(const Turnier &t, const Stichrundenanlass &a);
// Redance am Schnitt (Stichrundenregel „schnitt“; TAF K.6, L.3.4): Stehen nach Kreuzrunde `ri` um den Platz `grenze`
// Paare mit gleich vielen Kreuzen? Sie werden platziert, getanzt oder auf dem Papier; die Reihenfolge entscheidet, wer
// weiterkommt, und die Plätze der anderen (reihungNachRedance). Kann, muss nicht.
Stichrundenanlass redanceAmSchnitt(const Turnier &t, int ri, int grenze, const Regelwerk &regeln);
// Battle: Vor der K.-o.-Runde aus der Setzliste entscheidet bei Gleichstand ein Redance (TAF E.1.6 Nr. 3), denn der Setzplatz
// bestimmt den Gegner. Leer = nichts offen bis Platz `grenze`, sonst der Grund: noch nicht angesetzt oder nicht ausgewertet.
// Verzichtet die Turnierleitung, braucht es Runde::schnittBegruendung (legeFolgerundeNachAjsAn, additiv 2026-12-31).
std::string redanceOffen(const Turnier &t, int ri, int grenze, const Regelwerk &regeln);
// Der Redance am Schnitt nach Runde `ri` in Turnier::stichrunden, -1 = keiner.
int redanceIndex(const Turnier &t, int ri);
// Rang je Startnummer aus den gewerteten Redances am Schnitt der Runde (`r` aus `t.runden`); leer = keine.
std::map<int, int> reihungNachRedance(const Turnier &t, const Runde &r);
// Gleichstand über den letzten Meisterschaftsplatz (Turnier::meisterschaftsplaetze)?
// Je nach Regelwerk eine Stichrunde (F I 6.5.6) oder die Platzierungsrunde nach I 21.3 (`zweck`).
Stichrundenanlass stichrundeZurMeisterschaft(const Turnier &t, const Regelwerk &regeln);
// Wer nach Runde `ri` eine Stichrunde nach F I 6.5.6.1 tanzen muss, wenn `weiter` Paare in die nächste Runde
// kommen; leer = niemand. Dieselbe Zählung wie stichrundeZurMeisterschaft und der Abschluss.
std::vector<int> stichrundeNachRunde(const Turnier &t, int ri, int weiter, const Regelwerk &regeln);
// Regel des Ablaufs für Qualifikationsturniere, „meisterschaft“ oder „qualifikation“;
// nullptr = in dieser Turnierform keine.
const Stichrundenregel *qualifikationsregel(const Turnier &t, const Regelwerk &regeln);
// Relegation bei der Deutschen Meisterschaft (I 21.3, 24.5, 25.5)? nullptr = in diesem Turnier keine.
// Wer sie tanzt, steht in Turnier::relegation; stichrundeZurMeisterschaft liefert dann ihren Anlass.
const Stichrundenregel *relegationsregel(const Turnier &t, const Regelwerk &regeln);
// Wer die Startplätze hat, in einem Satz; leer, solange es nicht feststeht.
std::string relegationsstand(const Turnier &t, const Regelwerk &regeln);
// Kann das Turnier Plätze zu einer Meisterschaft vergeben? JMC: laut Ablauf (I 21.3); sonst Meisterschaften
// (F I 6.5.6.1, regeln.doppelstart.meisterschaftsformen).
bool meisterschaftsplaetzeMoeglich(const Turnier &t, const Regelwerk &regeln);

// Index der Stichrunde dieses Zwecks in Turnier::stichrunden, -1 = keine.
int stichrundeIndex(const Turnier &t, Stichrundenzweck zweck);

// Ist die Stichrunde um Platz 1 eine Entscheidung (Einzel, Diamond Cup: TSO Anhang 2 Regel 11) und keine Vorschrift des
// Ablaufs (Formation G I 15.4; TAF L.3.3, dort wird sie bis zur Entscheidung wiederholt)?
bool stichrundeNachWahl(const Turnier &t, const Regelwerk &regeln);

// Wer entscheidet über die Stichrunde um Platz 1 („Veranstalter“, „Turnierleiter“, „Chairperson“).
std::string zustaendigFuerPlatzEins(const Regelwerk &regeln);

// Legt die Stichrunde an (leere Wertungen je Tanz, Paar und Wertungsrichter
// des Turniers) und vermerkt sie für den Turnierbericht. `durch`: wer
// entschieden hat (Pflicht bei Platz eins). false mit Grund in `fehler`.
// `startwert`: Zufall für das Los der WR-Gruppen (nur Formation).
bool legeStichrundeAn(Turnier &t, const Stichrundenanlass &anlass, const std::string &jetzt, const std::string &durch,
                      const Regelwerk &regeln, std::string *fehler = nullptr, std::uint64_t startwert = 1);
// Eine Stichrunde, deren Feld nach einer Korrektur des Ergebnisses nicht
// mehr genau die Gleichplatzierten sind. Sie zählt nicht und gehört entfernt.
bool stichrundeUeberholt(const Turnier &t, const Stichrunde &s);
// Eine angesetzte Stichrunde, die Plätze ändert, ist noch nicht entschieden, und der
// Gleichstand besteht noch: das Endergebnis liegt nicht vor.
bool stichrundeUmPlatzEinsOffen(const Turnier &t);
// Warum das Endergebnis wegen einer Stichrunde noch nicht feststeht: angesetzt und nicht ausgewertet, oder der Sieger
// ist disqualifiziert und die beiden Nächsten tanzen noch. Leer = nichts offen. Ein Grund für Siegerehrungsliste und
// Tablet (additiv 2026-12-31).
std::string stichrundeHaeltErgebnisAuf(const Turnier &t, const Regelwerk &regeln);
// Entfernt die Stichrunde `index` (Vermerk mit Grund).
bool entferneStichrunde(Turnier &t, int index, const std::string &jetzt, const std::string &grund);

const std::vector<std::string> &taenzeDerStichrunde(const Turnier &t, const Stichrunde &s);
const std::vector<int> &richterDerStichrunde(const Turnier &t, const Stichrunde &s);

// Ausgefallene Paare (F I 6.7.5) stehen in Stichrunde::ausfaelle. Jeder Wertungsrichter gibt ihnen die schlechteste
// Wertung n, mehreren gemeinsam (wie in der Endrunde, Annahme F3); die übrigen haben die Plätze 1..m je einmal.
// Indizes der im Tanz ausgefallenen Paare, aufsteigend.
std::vector<int> ausgefallenImTanz(const Stichrunde &s, std::size_t tanz);
// Setzt `aus` beim Wertungsrichter (Spalte) auf den letzten Platz. Die übrigen rücken in der Reihenfolge auf, in der er sie
// gesetzt hat: Der Ausfall ändert nichts daran, wen er vor wem sah. Leere Felder bleiben leer.
void setzeAusgefalleneAnsEnde(std::vector<std::vector<int>> &tanz, std::size_t richter, const std::vector<int> &aus);
// Stimmt der Zettel dieses Wertungsrichters (Spalte) in diesem Tanz?
bool stichrundenplaetzeStimmen(const Stichrunde &s, std::size_t tanz, std::size_t richter);
// Je ausgefallenem Paar ein Satz für Turnierbericht, Druck und Dialog.
std::vector<std::string> stichrundenausfallSaetze(const Turnier &t, const Stichrunde &s);

struct Stichrundenauswertung {
    bool vollstaendig = false;          // jedes Feld eingegeben
    std::vector<std::string> fehler;    // blockierend (doppelte/fehlende Plätze)
    bool auswertbar = false;
    Stichrundenergebnis ergebnis;       // nur wenn auswertbar
};
// Zahl der vollständig ausgewerteten Stichrunden.
int ausgewerteteStichrunden(const Turnier &t, const Regelwerk &regeln);
// Wurde seit dem abgegebenen Endergebnis eine Stichrunde getanzt? Dann muss es noch einmal
// hochgeladen werden (docs/anforderungen-dtv.md 1.6.2).
bool erneuterUploadNoetig(const Turnier &t, const Regelwerk &regeln);
Stichrundenauswertung werteStichrundeImTurnier(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln);
// Leer = vollständig und auswertbar, sonst der Grund.
std::string stichrundeUnvollstaendig(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln);

// Arbeitet ausgewertete Stichrunden um einen Platz und zur Qualifikation ins Gesamtergebnis ein: nur die
// strittigen Plätze ändern sich (Ergebniszeile::nachStichrunde), geschlagene
// Teilnehmende werden neu gezählt. Meisterschafts-Stichrunden ändern keine Plätze.
void wendeStichrundenAn(Gesamtergebnis &g, const Turnier &t);

// Ergebnis einer ausgewerteten Stichrunde als Daten: daraus setzen
// stichrundenText (deutsch) und der Druck (über seine Begriffstabelle, auch
// englisch) denselben Satz zusammen, ohne Sprache im Kern.
struct Stichrundenbericht {
    bool vorhanden = false;                      // false: noch nicht auswertbar
    Stichrundenzweck zweck = Stichrundenzweck::Meisterschaft;
    // Rang je Startnummer, bester zuerst; bei PlatzEins schon als Platz im
    // Turnier (Bereich umgerechnet), sonst Rang innerhalb der Stichrunde.
    std::vector<std::pair<Platzbereich, int>> reihe;
    bool platzEinsGeteilt = false;               // PlatzEins: auch nach der Stichrunde gleich
    bool nochEine = false;                       // dann folgt eine weitere (Stichrundenregel::wiederholen), der Platz bleibt nicht geteilt
    std::vector<int> berechtigt;                 // Meisterschaft
    std::vector<int> weiterGeteilt;              // Meisterschaft, 6.5.6.3
    Platzbereich imErgebnis;                     // Meisterschaft: geteilter Platz bleibt stehen
    std::string fundstelleGeteilt;               // "TSO F I 6.5.6.3" je Fassung
};
Stichrundenbericht stichrundenBericht(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln);

// Ergebnis in einem Satz für Turnierbericht, Druck und HTML; leer ohne Ergebnis.
// Deutsch; der Druck setzt den Satz aus stichrundenBericht selbst zusammen.
std::string stichrundenText(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln);

} // namespace tz

// Vortragswettbewerbe mit ganzen Gruppen (Formation, Solo-Formation), additiv
// 2026-12-24. Was hier rechnet, wird allein vom Ablauf der Regeldatei
// eingeschaltet (kern/ablaufdefinition.h, Schema 2) und steht dann an der Runde
// (Runde::einzelvortrag, wrGruppen, gleichstandGruppe, bezeichnung). Der Kern
// fragt nirgends nach dem Namen der Wettbewerbsart.
//
// Regeln: DTV-TSO 2027 Teil G I (Formation) und G II (Solo-Formation),
// Fundstellen an den Funktionen. Annahmen F-A1 ff.: docs/wettbewerbsarten/formation.md, Abschnitt 10.
#pragma once

#include "kern/ablaufdefinition.h"
#include "kern/gesamtergebnis.h"
#include "kern/modell.h"
#include "kern/qualifikation.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace tz {

struct Regelwerk;
struct Endrundenauswertung;
struct AjsAuswertung;

// --- Auswahl mit Mehrheit der Kreuze (kreuzmehrheit@1) -------------------------

// Kreuze je Wertungsrichter für ein Feld von `starter` in dieser Phase:
// jeForm (z. B. DM 6 bzw. 4, G I 17.4), sonst fest oder Anteil mit Rundung
// (zwei Drittel, G I 17.3). Immer kleiner als das Feld. 0 = die Phase nennt
// keine eigene Vorgabe (Art „tabelle“ oder keine).
// Art „stufen“ (Solo/Duo, I 60.5.1): `teiler` ist die Zahl, die weiterkommen
// sollte. Sind durch Gleichstand mehr dabei, geht es mit ihm weiter (I 60.5.2).
int kreuzvorgabeDerPhase(const Phase &p, int starter, const std::string &turnierform, int teiler = 0);

// Führt die Auswahlphase der Runde das Weiterkommen über die Mehrheit
// (kreuzmehrheit@1)? Beim Einzel (Schema 1, implizit) immer nullptr.
const Phase *mehrheitsphase(const Turnier &t, int rundenIndex, const Regelwerk &regeln);

// Phase, deren Feld die Engine aus den Kreuzen bestimmt: kreuzmehrheit@1 oder
// kreuzschnitt@1. Beim Einzel immer nullptr.
const Phase *kreuzphase(const Turnier &t, int rundenIndex, const Regelwerk &regeln);

// Bis zu dieser Starterzahl kommen in der Phase alle weiter (I 17.9); 0 = keine solche Regel.
int alleWeiterBis(const Phase &p);

// Zahl der Starter, die von mehr als der Hälfte der Wertungsrichter ein Kreuz
// haben (4 von 6, 5 von 8, 6 von 10; G I 15.3.2).
int starterMitMehrheit(const Turnier &t, const Runde &r);

// Bewertung aller möglichen Schnitte nach kreuzmehrheit@1. Pflicht ist die
// Zahl der Starter mit Mehrheit; sind es weniger als der Mindestanteil oder die
// Mindestzahl, der nächste mögliche Schnitt nach Kreuzsumme; sind es mehr als
// die Höchstzahl, der größte mögliche Schnitt darunter. Jede andere Zahl ist
// Entscheidung der Turnierleitung (D 4.5.3) mit Begründung, außer sie verletzt
// Mindest- oder Höchstzahl.
Schnittanalyse mehrheitsschnitte(const Turnier &t, int rundenIndex, const Phase &p, const Regelwerk &regeln);

// Wie viele nach Kreuzsumme weiterkommen dürfen: mit „majoritaet“: „pflicht“ nur, wer mehr als die Hälfte der möglichen
// Kreuze hat (TAF L.3.2 b); sonst, und wenn das auf weniger als zwei zutrifft, alle.
int hoechstensMitMajoritaet(const Turnier &t, int ri, const Phase &p);

// Vorgegebene Zahl der Weiterkommenden (zielzahl@1, Diamond Cup, TSO F I 4.12.3): Phase der Runde, sonst nullptr.
// Anders als bei kreuzphase gilt das Feld des Einzels: Wer einen Tanz auslässt, kommt mit seinen Kreuzen weiter.
const Phase *zielzahlphase(const Turnier &t, int ri, const Regelwerk &regeln);
// So viele von `n` Startern sollen nach der Phase weiterkommen („weiter“, ohne Angabe alle).
int zielzahlBei(const Phase &p, int n);
// „weiter“ mit allen Gleichstehenden; wären es mehr als „hoechstens“, die größte Zahl darunter, bei der alle Gleichen
// zusammenbleiben (TSO F I 6.5.4.4). Gezählt werden die Kreuze nach wertungskreuze (Parameter „runden“).
Schnittanalyse zielzahlschnitte(const Turnier &t, int ri, const Phase &p, const Regelwerk &regeln);
// Zahl aus den Parametern eines Bausteins, 0 = nicht angegeben.
int zahlParameter(const Bausteinbezug &b, const char *name);
// Runde `ri`, angelegt für die Phase: Zielzahl und die früheren Runden, deren Kreuze mitzählen.
void setzeZielangaben(Runde &r, const Phase &p, int ri);

// Schnitt nach Kreuzsumme für Solo und Duo (kreuzschnitt@1, I 60.5): Teiler ist
// die Kreuzvorgabe der Runde, Gleichstehende am Teiler kommen mit weiter.
// Endrunde mit 6; Gleichstand bis Platz 7: mit 7 (nach einer Zwischenrunde
// Pflicht, nach der Vorrunde möglich); bis Platz 8 oder weiter: größter Schnitt
// bis 6, wenn das die Hälfte ist oder die Ausnahme gilt, sonst Zwischenrunde.
// Führt der Teiler `anzahl` ohne Gleichstand in die Endrunde (für die Vorschau)?
bool kreuzschnittZurEndrunde(const Phase &p, int anzahl);
// Nach einer angelegten Hoffnungsrunde: `rest` (die noch geplanten Runden) an sie
// anpassen. Der Plan kennt sie nicht; oft tanzen danach mehr als geplant, und eine
// Zwischenrunde kommt dazu. `endrunde`: letzte Runde des ganzen Plans.
void passeRestplanAn(const Turnier &t, std::vector<GeplanteRunde> &rest, GeplanteRunde endrunde, const Regelwerk &regeln);
// rundenstaerke@1: so viele, wie Kreuze verlangt waren; bei Gleichstand der nächste Schnitt im Spielraum der
// angestrebten Rundenstärke. Alles darin ist zulässig, alles andere entscheidet die Turnierleitung mit Begründung.
Schnittanalyse staerkeschnitte(const Turnier &t, int rundenIndex, const Phase &p);
Schnittanalyse kreuzschnitte(const Turnier &t, int rundenIndex, const Phase &p, const Regelwerk &regeln);

// Hoffnungsrunde (aufsteiger@1; Phase::hoffnungsrunde). Vor ihr legt die Turnierleitung zwei
// Zahlen fest: direkt Qualifizierte (Runde::direktWeiter) und Aufsteiger (Runde::zuQualifizieren
// der Hoffnungsrunde). Geschnitten wird beide Male nur zwischen verschiedenen Kreuzsummen.
// Schnitte der Hoffnungsrunde, gezählt in Aufsteigern (ab 1); das Ziel richtet sich nach allen
// Startern der nächsten Runde (Parameter `endrunde`, bei Gleichstand `endrundeBeiGleichstand`).
Schnittanalyse aufsteigerschnitte(const Turnier &t, int rundenIndex, const Phase &p);
// Schnitte der Runde vor einer angelegten Hoffnungsrunde: Zahl der direkt Qualifizierten, frei gewählt.
Schnittanalyse direktschnitte(const Turnier &t, int rundenIndex);
// Zahlen, bei denen zwischen den aktiven Startern der Runde kein Gleichstand geteilt wird (aufsteigend).
std::vector<int> kreuzgrenzen(const Turnier &t, const Runde &r);

// Starter der Runde, die weiter tanzen dürfen: ohne Ausfälle dieser Runde
// (Abbruch: letzter Platz der Runde, G I 20.4) und ohne Disqualifizierte.
std::vector<int> aktiveStarter(const Turnier &t, const Runde &r);
// Die ersten `anzahl` davon nach Kreuzsumme, aufsteigend nach Startnummer.
std::vector<int> mehrheitsfeld(const Turnier &t, const Runde &r, int anzahl);

// --- Auswahl nach der absoluten Wertung (punkteschnitt@1, WDSF F.7) ---------------

// Phase der Runde, wenn sie mit punkteschnitt@1 auswählt; sonst nullptr.
const Phase *punkteschnittphase(const Turnier &t, int rundenIndex, const Regelwerk &regeln);
// Vorschlag für die Zahl der Weiterkommenden: bis „alleBis“ Starter alle, sonst
// der Anteil „vorschlagAnteil“ (kaufmännisch gerundet), höchstens „hoechstens“.
int punkteschnittVorschlag(const Phase &p, int starter);
// Leer = zulässig. Sonst der Grund: weniger als der Mindestanteil (F.7.3), mehr
// als die Höchstzahl (F.7.4; bei Gleichstand an der Grenze hoechstensBeiGleichstand).
std::string punkteschnittHindernis(const Phase &p, const AjsAuswertung &e, int anzahl);

// „Mindestens die Hälfte“ und die Höchstzahl schließen sich aus (Gleichstand oder zu großes Feld, WDSF F.7.3/F.7.4,
// Synchro 14.5/14.6, Q 14.3/14.5): Das Programm wählt nicht, die Chairperson entscheidet vor Ort mit Begründung
// (Entscheidung 30.12.2026). Leer, solange die Regel irgendeine Zahl zulässt.
struct Punkteschnittabwaegung {
    int zuWenige = 0;  // größte mögliche Zahl bis zur Höchstzahl; 0 = keine
    int zuViele = 0;   // kleinste mögliche Zahl ab der Hälfte; 0 = keine
    int mindest = 0;   // die Hälfte
    int hoechstens = 0;
    std::string grund; // Lage mit Regelstelle
    bool noetig() const { return zuWenige > 0 || zuViele > 0; }
};
Punkteschnittabwaegung punkteschnittAbwaegung(const Phase &p, const AjsAuswertung &e);

// Was bei `anzahl` angesetzten Weiterkommenden nach Gleichstand an der Grenze
// zulässig ist. Regel ist „alle Gleichstehenden weiter“ (E.8.1.2); beim Schnitt
// ins Finale geht auch „keines“, und wenn alle zusammen mehr als sieben wären,
// nur das (F.7.4). 0 = diese Möglichkeit gibt es nicht.
struct Punkteschnittwahl {
    int alle = 0;          // Zahl mit allen Gleichstehenden; ohne Gleichstand = anzahl
    int ohne = 0;          // Zahl ohne sie, nur ins Finale
    std::string hindernis; // warum eine der beiden Zahlen ausscheidet
    Punkteschnittabwaegung abwaegung; // statt alle/ohne, wenn die Regel gar keine Zahl zulässt
};
// Nur für Runden mit punkteschnittphase().
Punkteschnittwahl punkteschnittWahl(const Turnier &t, int rundenIndex, int anzahl, const Regelwerk &regeln);

// --- Startfolge und WR-Gruppen (vor jeder Runde gelost, G I 15.2, 18.1) --------

// Lost die Startfolge: Gruppen zu je einem Starter, gleich für alle Tänze.
// Runde::folgeNachNummer: nicht gelost, sondern nach Startnummern, in der ersten
// Runde aufsteigend, danach abwechselnd ab- und aufsteigend (I 17.2, 60.4.1).
void loseStartfolge(Turnier &t, int rundenIndex, std::uint64_t startwert, const std::string &zeitpunkt);
// Paarungen einer K.-o.-Runde (Runde::begegnungen): nach einer Runde mit Setzliste 1–16, 9–8, 5–12, 13–4 usw.
// (TAF E.1.6), danach die Sieger benachbarter Paarungen. Gleiche Setzplätze reiht das Los (`startwert`).
void setzeBegegnungen(Turnier &t, int rundenIndex, std::uint64_t startwert, const std::string &zeitpunkt);
// Reihenfolge der Setzplätze im Turnierbaum mit 2, 4, 8 oder 16 Plätzen, je zwei bilden eine Paarung.
std::vector<int> turnierbaum(int plaetze);
// Setzplatz je Startnummer aus der Runde vor dem K.-o. (geteilte Plätze gleich); leer, wenn es keine gibt.
std::map<int, int> setzplaetze(const Turnier &t, int rundenIndex);
// Sieger einer Paarung: mehr als die Hälfte aller Wertungsrichter; wer allein übrig ist, gewinnt. 0 = noch offen.
int siegerDerBegegnung(const Turnier &t, const Runde &r, const std::vector<int> &paarung);
// Alle Sieger, nach Startnummer; auch, wer kampflos gewinnt.
std::vector<int> siegerDerBegegnungen(const Turnier &t, const Runde &r);
// Leer = jede Paarung ist entschieden. Sonst die erste offene.
std::string offeneBegegnung(const Turnier &t, const Runde &r);
Schnittanalyse begegnungsschnitte(const Turnier &t, int rundenIndex, const Phase &p);
// Steht die Folge fest, ohne dass jemand lost (nach Startnummern, Turnierbaum)?
inline bool folgeStehtFest(const Runde &r) { return r.folgeNachNummer || r.begegnungen; }
// Wird statt einzelner Tänze ein Vortrag gezeigt (Formation, JMC …)?
bool istVortragswettbewerb(const Turnier &t);
// Startfolge ohne Losung durch das Programm: von Hand gezogen, sortiert oder aus der
// vorigen Runde. false, wenn `folge` nicht jede antretende Startnummer genau einmal nennt.
bool setzeStartfolge(Turnier &t, int rundenIndex, const std::vector<int> &folge, const std::string &zeitpunkt);
// Startfolge der Runde, aus der das Feld kommt, rückwärts; nur die Antretenden dieser Runde.
// Leer in der ersten Runde und wenn dort keine Startfolge vorliegt.
std::vector<int> umgekehrteStartfolge(const Turnier &t, int rundenIndex);
// Startnummern in Startfolge (leer ohne passende Auslosung).
std::vector<int> startfolge(const Turnier &t, const Runde &r);
// Verteilt das Wertungsgericht der Runde gleichmäßig auf ihre WR-Gruppen, bei
// absoluter Wertung auf die Gruppen des AJS (TQ+MM, TS+CP).
void loseWrGruppen(Turnier &t, int rundenIndex, std::uint64_t startwert);
// Verteilt `wr` gelost und reihum auf die Gruppen (auch für Stichrunden, kern/stichrunde).
void verteileWrGruppen(std::vector<Wrgruppe> &gruppen, const std::vector<int> &wr, std::uint64_t startwert);
// Leer = die Runde hat keine WR-Gruppen oder jede ist gelost und passt zum
// Wertungsgericht (jeder genau einmal, gleich groß). Sonst der Grund.
std::string wrGruppenHindernis(const Turnier &t, const Runde &r);
// Warum `gleichstandGruppe` einen Gleichstand nicht entscheiden kann, sonst leer. Anders als beim Losen müssen die
// Gruppen nicht gleich groß sein: Fehlt nach einem Ausfall ein oberer Wertungsrichter, entscheiden die vollzähligen
// unteren weiter (G I 19.3). Fehlt einer von ihnen, bleibt der Platz geteilt (Annahme F-A29), auch wenn zugleich ein
// oberer fehlt.
std::string gleichstandGruppeHindernis(const Turnier &t, const Runde &r);
// Nach neuer Losung oder Einteilung von Hand sind die Gruppen der Runde wieder vollzählig, wer vorher ausfiel, zählt nicht mehr.
void vergissGruppenluecken(Turnier &t, int rundenIndex);
// WR-Gruppe eines Wertungsrichters in der Runde; nullptr = keine.
const Wrgruppe *wrGruppe(const Runde &r, int wertungsrichterId);
// "TQ/MM" zu den Gebieten einer Gruppe.
std::string gebieteText(const Wrgruppe &g);

// --- Gleichstand nach dem Majoritätssystem (untere-wr@1, G I 19.3) --------------
// Annahme F-A2: Unter den gleichstehenden Startern entscheidet die Majorität
// (Anhang 2 Regeln 5–8), gerechnet nur mit den Wertungen der Gruppe
// Runde::gleichstandGruppe. Bleibt auch das gleich, ist der Platz geteilt.
// Ändert Plätze und Tanzplätze, nennt jede Entscheidung in `hinweise`.
void loeseGleichstandMitGruppe(Endrundenauswertung &e, const Turnier &t, const Runde &r);

// --- Platzziffern eines Ligaturniers (G I 20 / G II 70) -------------------------

enum class Platzzifferart { Ertanzt, Abbruch, Disqualifiziert, NichtAngetreten };
struct Platzziffer {
    int startnummer = 0;
    int zehntel = 0;       // 35 = 3,5 (geteilter Platz 3.–4.)
    std::string grund;     // leer = ertanzter Platz
    Platzzifferart art = Platzzifferart::Ertanzt;
    bool operator==(const Platzziffer &) const = default;
};
std::string platzzifferText(int zehntel); // "3", "3,5"
// Leer, wenn der Ablauf keine Platzziffern vorsieht oder das Ergebnis noch
// nicht feststeht. Nicht angetretene Meldungen am Ende.
// `nur`: im kombinierten Turnier die Startnummern eines der Turniere, für sich gezählt (I 12.1); leer = alle.
std::vector<Platzziffer> platzziffern(const Turnier &t, const Regelwerk &regeln, const std::vector<int> &nur = {});

} // namespace tz

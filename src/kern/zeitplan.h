// Zeitplan: Runden aller Turniere je Tag und Fläche mit berechneten Dauern und
// Uhrzeiten, am Turniertag Prognose und Verspätung (Konzept: docs/zeitplan.md).
// Reines C++ ohne Oberfläche; `jetzt` kommt immer als Parameter (ISO 8601,
// Ortszeit). Nicht zu verwechseln mit kern/ablaufplan.h (Rundenablauf als Graph).
//
// Gespeichert wird nur, was der Nutzer festlegt (Reihenfolge, Übersteuerungen,
// „nicht vor“), dazu veröffentlichte Zeiten und Ist-Zeiten. Paare, Gruppen und
// Dauern folgen bei jeder Rechnung aus den Turnieren; eine geänderte Meldung
// wirkt daher sofort und kann die Reihenfolge nicht verändern.
#pragma once

#include "kern/ablaufdefinition.h"
#include "kern/modell.h"

#include <optional>
#include <string>
#include <vector>

namespace tz {

enum class Turnierzustand; // kern/stammdaten.h

// --- Runden eines Turniers ---------------------------------------------------

// Eine Runde, wie der Zeitplan sie sieht: angelegt (mit echten Werten) oder
// noch geplant (rundenplanDesTurniers).
struct Planrunde {
    // Feste Kennung nach der Lage im Turnier: "vorrunde" (auch General Look),
    // "zwischenrunde-1", "zwischenrunde-2", …, "hoffnungsrunde", "endrunde",
    // weitere Platzierungsphasen mit ihrer Phasenkennung. Fällt eine
    // Zwischenrunde weg, bleibt „endrunde“ dieselbe Position.
    std::string kennung;
    Rundenart art = Rundenart::Endrunde;
    bool generalLook = false;
    int paare = 0;
    int gruppen = 0;                 // aus Paaren und Paaren je Gruppe
    bool vorFinale = false;          // Auswahlrunde unmittelbar vor der Endrunde (WDSF: mindestens zwei Heats)
    bool ajs = false;                // absolute Wertung, auch voraussichtlich: kleinere Heats (WDSF HB 4.2)
    std::vector<int> gruppenJeTanz;  // aus der Auslosung; leer = noch nicht ausgelost
    std::vector<std::string> taenze;
    bool einzelvortrag = false;      // jeder Starter tanzt allein: eine „Gruppe“ je Starter
    int tanzdauer = 0;               // Sekunden Musik je Tanz laut Regeldatei (Phase::tanzdauerBis), 0 = keine Angabe
    int rundenIndex = -1;            // in Turnier::runden; -1 = noch nicht angelegt
    bool erwartet = false;           // gerechnet mit Turnier::erwartetePaare, noch nicht mit Meldungen
    bool vorlaeufig = false;         // weder Meldungen noch erwartete Zahl: `paare` ist nur eine Rechengröße, nicht anzeigen
    std::vector<Phase::Durchgang> durchgaenge; // Regeldatei, ohne die nur auf Wunsch getanzten
    int gruppengroesse = 0;                    // daraus: höchstens so viele zugleich, 0 = keine Vorgabe
};
// Gezählt werden die Gemeldeten, nach dem Schritt Check-in die Anwesenden, ab
// der ersten Runde die echten Runden. Sind noch keine zwei Paare gemeldet, gilt
// die erwartete Zahl des Turniers (rechnetMitErwarteten), ohne sie das kleinste Feld, für das das
// Regelwerk Runden kennt (Planrunde::vorlaeufig): So steht das Turnier mit seiner Anfangszeit schon
// im ersten Plan. Leer: ausgefallenes oder in einem anderen geführtes Turnier (Kombination), nach dem
// Check-in zu wenige Paare, keine Rundentabelle im Regelwerk.
std::vector<Planrunde> planrunden(const Veranstaltung &v, const Turnier &t);
bool rechnetMitErwarteten(const Turnier &t);
// Anzeigename zur Kennung, "1. Zwischenrunde"; Schreibweise wie rundenName.
std::string planrundenName(const std::string &kennung, bool generalLook = false);
// Dasselbe im Turnier: Bei der WDSF heißen die letzten Zwischenrunden wie in rundenName
// „Halbfinale“ und „Viertelfinale“.
std::string planrundenName(const Veranstaltung &v, const Turnier &t, const std::string &kennung, bool generalLook = false);

// Runden für die Reiter des Turnierfensters: angelegte und noch geplante in Tanzfolge, je mit
// Stand. Abgeschlossen = beendet oder vor der laufenden, Laeuft = hier steht der Ablauf,
// NichtBegonnen = kommt noch (auch geplant), Ausgefallen = nicht mehr getanzt. Leer, solange
// keine Runde angelegt ist: Vorher ändert der Check-in die Folge noch.
struct Rundenstation {
    std::string kennung;  // Planrunde::kennung; leer, wenn der Plan die Runde nicht kennt
    bool generalLook = false;
    int paare = 0;        // geplante Runde: voraussichtlich
    int rundenIndex = -1; // in Turnier::runden (gleich der Stelle in der Liste); -1 = noch nicht angelegt
    Turnierzustand zustand{}; // NichtBegonnen
};
std::vector<Rundenstation> rundenstationen(const Veranstaltung &v, const Turnier &t);

// Vorgaben der Veranstaltung mit den Abweichungen des Turniers. Paare je Gruppe:
// Turnier vor Fläche (Flaeche::maxPaare) vor Veranstaltung; eine Position kann
// das noch einmal für ihre Runde übersteuern (Zeitplanposition::paareJeGruppe).
// Ohne `flaecheId` gilt die Fläche des Turniers.
Zeitvorgaben zeitvorgabenDesTurniers(const Veranstaltung &v, const Turnier &t);
Zeitvorgaben zeitvorgabenDesTurniers(const Veranstaltung &v, const Turnier &t, int flaecheId);

// Lateintanz nach Name oder Kürzel; alles andere zählt als Standard.
bool istLateintanz(const std::string &tanz);
// Folgen in den Tänzen Standard und Latein aufeinander (Kombination)? Dann
// steckt in der Dauer der ungeteilten Runde die Umziehpause.
bool hatSektionswechsel(const std::vector<std::string> &taenze);
// Pause zwischen zwei Runden nach dem Regelwerk, in Minuten. WDSF Rules E.9.1:
// 30 statt 20 vor dem Finale bei WM, Kontinentalmeisterschaft und Grand Slam.
struct Rundenpause {
    int minuten = 0;
    bool pflicht = false;
};
Rundenpause pauseZwischen(const Veranstaltung &v, const Turnier &t, const Planrunde &vorher, const Planrunde &naechste);

// --- Berechnung ----------------------------------------------------------------

// Dauer einer ganzen Runde in Sekunden: Tänze × Gruppen × Faktor, auf ganze
// Minuten aufgerundet, plus Zuschlag. `faktor` in Sekunden je Tanz und Gruppe.
int rundendauer(int taenze, int gruppen, int faktor, int zuschlag);
// Dauer eines Tanzblocks einer aufgeteilten Runde, sekundengenau: gerundet
// wird nur die Anzeige, sonst entstünde je Tanz eine eigene Aufrundung.
int tanzdauer(int gruppen, int faktor, int zuschlag);

struct Planzeit {
    int positionId = 0;
    int paare = 0;             // nur Runde und Tanz
    int gruppen = 0;           // nur Runde und Tanz (Runde: größte Zahl aller Tänze)
    std::vector<std::string> taenze; // Runde: alle, Tanz: der eine
    bool generalLook = false;
    bool erwartet = false;     // Paare geschätzt (Planrunde::erwartet)
    bool vorlaeufig = false;   // Paare unbekannt (Planrunde::vorlaeufig)
    int dauer = 0;             // Sekunden
    std::string start, ende;   // ISO 8601 mit Sekunden; leer, wenn der Tag keinen Beginn hat
    // Die Runde (der Tanz) kommt nach dem heutigen Stand nicht mehr vor; die
    // Position bleibt stehen und zählt 0 Minuten, bis der Nutzer entscheidet.
    bool ohneRunde = false;
    bool aufteilungVorgeschlagen = false; // ab Zeitvorgaben::aufteilenAbGruppen
};
// Pause zwischen zwei aufeinanderfolgenden Runden desselben Turniers unter der
// Vorgabe des Regelwerks (pausenvorgabe). Negativ: Überschneidung oder falsche
// Reihenfolge. Über alle Tage und Flächen geprüft.
struct Pausenwarnung {
    int positionId = 0;   // erste Position der späteren Runde
    int vorherigeId = 0;  // letzte Position der Runde davor
    int istMinuten = 0;   // abgerundet
    int sollMinuten = 0;
    bool pflicht = false;
    bool operator==(const Pausenwarnung &) const = default;
};
struct Zeitplanrechnung {
    std::vector<Planzeit> zeiten; // Reihenfolge wie im Zeitplan
    std::vector<Pausenwarnung> warnungen;
    const Planzeit *zeit(int positionId) const;
};
// Geplante Zeiten ohne Ist-Zeiten: fortlaufend ab dem Beginn des Tages,
// „nicht vor“ schiebt nach hinten.
Zeitplanrechnung berechneZeitplan(const Veranstaltung &v);

// Vorschlag für die Zahl der Gruppen beim Auslosen einer angelegten Runde: wie
// im Zeitplan (Gruppen von Hand, Paare je Gruppe der Runde, des Turniers, der Fläche).
int gruppenvorschlag(const Veranstaltung &v, const Turnier &t, int rundenIndex);
// Gruppen einer Runde mit `paare` Paaren ohne Eintrag im Zeitplan. Bei der WDSF begrenzen Fläche
// und Turnierform die Paare je Heat (Rules B.3.5), und das Halbfinale hat mindestens zwei Heats
// (E.8.1.4). Eine Vorgabe am Turnier (Zeitvorgaben) gilt unverändert.
int gruppenzahlDerRunde(const Veranstaltung &v, const Turnier &t, int flaecheId, int paare, bool vorFinale, bool ajs = false);
// Weicht `gruppen` in der Runde davon ab? Hinweis für die Chairperson, leer = nein.
std::string heathinweis(const Veranstaltung &v, const Turnier &t, int rundenIndex, int gruppen);

// --- Planen ----------------------------------------------------------------------

Zeitplanposition *findePosition(Zeitplan &z, int positionId);
const Zeitplanposition *findePosition(const Zeitplan &z, int positionId);
// Plan der Fläche an dem Tag, bei Bedarf neu angelegt. Verweis gilt bis zur
// nächsten Änderung von `Zeitplan::tage`.
Zeitplantag &zeitplantag(Zeitplan &z, const std::string &tag, int flaecheId);
// Nächste freie Positions-ID.
int naechstePositionId(const Zeitplan &z);

// Vorrat: Runden und Siegerehrung des Turniers, die noch nicht im Zeitplan
// stehen (id = 0).
std::vector<Zeitplanposition> positionenDesTurniers(const Veranstaltung &v, int turnierId);
// Hängt alle Runden und die Siegerehrung an den Tag an, zwischen den Runden je
// einen freien Block „Pause“ nach der Vorgabe des Regelwerks. Die Uhrzeit des
// Turniers wird Beginn eines neuen Tages, sonst „nicht vor“ der ersten Runde.
// false, wenn das Turnier schon (teilweise) eingeplant ist oder keine Runden hat.
bool planeTurnierEin(Veranstaltung &v, int turnierId, const std::string &tag, int flaecheId);
// Runde in je einen Block pro Tanz teilen und zurück. Nicht mehr nach dem Start
// der Runde. Eine übersteuerte Dauer wird verteilt bzw. zusammengezählt.
bool teileJeTanz(Veranstaltung &v, int positionId);
bool fasseTaenzeZusammen(Veranstaltung &v, int positionId);

// Unterschied zwischen dem Plan und den heutigen Runden eines eingeplanten
// Turniers, als Vorschlag; geändert wird erst mit uebernimmAbweichung.
struct Planabweichung {
    enum class Art { Fehlt, Entfallen } art = Art::Fehlt;
    int turnierId = 0;
    std::string runde;      // Kennung; leer bei entfallener Siegerehrung
    int tanz = -1;          // ≥ 0: einzelner Tanz einer aufgeteilten Runde
    int positionId = 0;     // Entfallen: diese Position
    int nachPositionId = 0; // Fehlt: dahinter einfügen; 0 = vor die erste des Turniers
    bool operator==(const Planabweichung &) const = default;
};
std::vector<Planabweichung> pruefeZeitplan(const Veranstaltung &v);
// false, wenn die Abweichung nicht mehr besteht.
bool uebernimmAbweichung(Veranstaltung &v, const Planabweichung &a);

// Begonnen oder beendet: Die Position bleibt an ihrer Stelle.
bool istFest(const Veranstaltung &v, int positionId);
// Alle Positionen des Turniers samt der freien Blöcke, die zwischen zweien
// davon liegen, ohne dass ein anderes Turnier dazwischen steht (seine Pausen).
std::vector<int> positionenMitPausen(const Zeitplan &z, int turnierId);
// Verschiebt Positionen vor `vorId` (0 = ans Ende) in den Plan des Tags und der
// Fläche; untereinander behalten sie ihre Reihenfolge. false, wenn eine davon
// fest ist oder dahinter noch eine feste stünde. Prüft sonst nichts, siehe
// `neuerVerstoss`.
bool verschiebePositionen(Veranstaltung &v, const std::vector<int> &ids, const std::string &tag, int flaecheId, int vorId);
// Neue Position einfügen (die ID wird vergeben). 0, wenn dahinter eine feste stünde.
int fuegePositionEin(Veranstaltung &v, Zeitplanposition p, const std::string &tag, int flaecheId, int vorId);
// Aus dem Plan nehmen; feste bleiben. Rückgabe: Zahl der entfernten.
int entfernePositionen(Veranstaltung &v, const std::vector<int> &ids);

// Verstoß, der das Ablegen verhindert: Runde (oder Siegerehrung) vor dem Ende
// der Runde davor, auch auf einer anderen Fläche; Pflichtpause unterschritten.
struct Planverstoss {
    enum class Art { Pause, Reihenfolge } art = Art::Reihenfolge; // aufsteigend schwer
    int turnierId = 0;
    std::string runde;   // die spätere Runde; leer = Siegerehrung
    int positionId = 0;  // erste Position der späteren Runde
    int vorherigeId = 0; // letzte Position der Runde davor
    int istMinuten = 0, sollMinuten = 0; // nur Pause
};
std::vector<Planverstoss> planverstoesse(const Veranstaltung &v);
// Erster Verstoß, den `nachher` gegenüber `vorher` neu oder schwerer hat. Ein
// schon bestehender hindert nicht, sonst ließe sich ein Plan nicht reparieren.
std::optional<Planverstoss> neuerVerstoss(const Veranstaltung &vorher, const Veranstaltung &nachher);

// Zwei Runden verschiedener Turniere zur selben Zeit auf verschiedenen Flächen,
// bei denen dieselben Wertungsrichter oder Paare gebraucht werden. Bei noch
// nicht angelegten Runden zählen alle Gemeldeten.
struct Planueberschneidung {
    int positionA = 0, positionB = 0;
    std::vector<int> wertungsrichterIds, starterIds;
};
std::vector<Planueberschneidung> pruefeUeberschneidungen(const Veranstaltung &v);

// true, wenn die geplanten Zeiten nicht mehr den veröffentlichten entsprechen.
bool abweichendVomVeroeffentlichten(const Veranstaltung &v);
// Friert die berechneten Zeiten ein; die Verspätung misst gegen diesen Stand.
void veroeffentlicheZeitplan(Veranstaltung &v, const std::string &jetzt);

// Verweise auf gelöschte Turniere und Flächen auflösen (kern/stammdaten.h).
void entferneTurnierAusZeitplan(Veranstaltung &v, int turnierId);
void entferneFlaecheAusZeitplan(Veranstaltung &v, int flaecheId);

// --- Turniertag --------------------------------------------------------------------

// Ist-Zeit der Position; nullptr, wenn es sie (noch) nicht geben kann, z. B.
// weil die Runde nicht angelegt ist.
const Istzeit *istzeitDerPosition(const Veranstaltung &v, int positionId);
// Startsignal. Der laufende Block der Fläche endet damit, aber nur in der
// Rechnung: geschrieben wird allein die gestartete Position, weil der Vorgänger
// zu einem Turnier gehören kann, das ein anderer Rechner führt. false: Runde
// noch nicht angelegt, schon gestartet oder `jetzt` nicht lesbar.
bool startePosition(Veranstaltung &v, int positionId, const std::string &jetzt, bool geschaetzt = false);
bool beendePosition(Veranstaltung &v, int positionId, const std::string &jetzt);
// Versehentlichen Start (samt Ende) zurücknehmen.
bool nimmStartZurueck(Veranstaltung &v, int positionId);

// Grund (deutsch), warum sich die Position jetzt nicht als gestartet melden
// lässt; leer = möglich. Gemeldet wird nur am Tag der Position, nach Mitternacht
// bis 6 Uhr, damit Proben vor dem Turnier keine Ist-Zeiten hinterlassen.
std::string startHindernis(const Veranstaltung &v, int positionId, const std::string &jetzt);
// Position, die ein Startsignal der angelegten Runde meint (bei Aufteilung der
// Block des Tanzes, ohne Tanz der erste); `rundenIndex` -1 = Siegerehrung.
// 0 = nicht eingeplant.
int positionDerRunde(const Veranstaltung &v, int turnierId, int rundenIndex, int tanz = -1);
// Startsignal aus dem Ablauf (Freigabe an die Wertungsrichter, bei AJS je
// Tanz). true, wenn dadurch ein Block begonnen hat; ein zweites Signal für
// dieselbe Runde ändert nichts.
bool meldeRundenstart(Veranstaltung &v, int turnierId, int rundenIndex, int tanz, const std::string &jetzt);

struct Prognosezeit {
    enum class Stand { Beendet, Laeuft, Kommt };
    int positionId = 0;
    Stand stand = Stand::Kommt;
    // Beendet: Ist-Zeiten, leer = unbekannt (übersprungen). Laeuft und
    // Kommt: voraussichtlich.
    std::string start, ende;
    // Beendete Runde ohne Startsignal: Beginn = Rundenende minus geplante Dauer,
    // nicht vor dem Ende des Blocks davor. Gerechnet, nicht gespeichert.
    bool geschaetzt = false;
};
struct Flaechenverspaetung {
    int flaecheId = 0;
    // false: nicht veröffentlicht, kein Block mehr offen oder nicht der Tag.
    bool bekannt = false;
    int minuten = 0;     // abgerundet (zur Null hin); negativ = vor dem Plan
    int ueberzogen = 0;  // davon Überziehung des laufenden Blocks
    int positionId = 0;  // laufender, sonst nächster Block
};
struct Zeitplanprognose {
    std::vector<Prognosezeit> zeiten;
    std::vector<Flaechenverspaetung> flaechen; // je Fläche des Tages
    const Prognosezeit *zeit(int positionId) const;
};
// Ist-Zeiten, wo vorhanden; der laufende Block endet frühestens jetzt, alles
// Folgende schließt an, frühestens „nicht vor“ bzw. bei der ersten Runde eines
// Turniers zur veröffentlichten Zeit. Tanzblöcke laufen nach ihrer Dauer von
// selbst weiter. Freie Blöcke schrumpfen bei Verspätung bis zur Mindestdauer.
Zeitplanprognose berechnePrognose(const Veranstaltung &v, const std::string &tag, const std::string &jetzt);

} // namespace tz

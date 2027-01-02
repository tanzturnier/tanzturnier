// Ein Auswertungsweg für ein Turnier im Modell: aus den gespeicherten Runden
// (mit getrennt gespeicherten Ausfällen und Lift-Wertungen) die effektiven
// Wertungen, Endrundenergebnis, Schnittbewertung, Gesamtergebnis,
// Aufstieg, Wertungsgerichtsprüfung und die Abschlusslage. Oberfläche
// (Turnierfenster, freie Seiten) und Druck rufen nur diese Funktionen, damit
// alle dasselbe Ergebnis zeigen.
#pragma once

#include "kern/regelfassung.h"
#include "kern/regelwerk.h"

#include "kern/abschluss.h"
#include "kern/aufstieg.h"
#include "kern/gesamtergebnis.h"
#include "kern/modell.h"
#include "kern/qualifikation.h"
#include "kern/skating.h"
#include "kern/sonderfaelle.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace tz {

// --- Endrunde -----------------------------------------------------------------

struct Endrundenauswertung {
    std::vector<TanzWertungen> wertungen; // effektiv: Lift = schlechteste Wertung, Ausfälle eingetragen
    bool vollstaendig = false;            // alle Felder eingegeben (Lift/Ausfall zählen als eingegeben)
    std::vector<std::string> fehler;      // blockierend: doppelte/fehlende Plätze (mit Ausfällen geprüft)
    std::vector<std::string> hinweise;    // z. B. Lift-Mehrheit → Disqualifikation Pflicht (F I 6.7.2)
    std::vector<int> liftMehrheit;        // Startnummern, bei denen die Mehrheit Lift erkannte
    bool auswertbar = false;              // vollständig und fehlerfrei
    Endergebnis ergebnis;                 // nur wenn auswertbar
};
Endrundenauswertung werteEndrundeImTurnier(const Turnier &t, const Runde &r);

// Ist das Feld (Tanz d, Starter s, Spalte w) durch Ausfall oder Lift belegt?
bool feldDurchAusfall(const Runde &r, int tanz, int starter);
bool feldIstLift(const Turnier &t, const Runde &r, int tanz, int starter, int spalte);

// --- Zettel je Wertungsrichter ------------------------------------------------

// Kreuzrunde: vollständig ist der als erfasst vermerkte Zettel (ob ein leeres
// Feld „kein Kreuz“ heißt, weiß nur, wer eingibt); Abweichend = vermerkt, aber
// in einem Tanz nicht so viele Kreuze wie verlangt. Platzierungsrunde: folgt
// aus den Plätzen (jedes Feld mit Platz, Lift oder Ausfall), derselbe Maßstab
// wie Endrundenauswertung::vollstaendig; ein Vermerk ist nicht nötig.
// Fehlerhaft (nur Platzierungsrunde) = ein fertig ausgefüllter Tanz hat doppelte
// oder fehlende Plätze, auch wenn andere Tänze noch offen sind. Solch ein Zettel
// zählt nicht als erfasst.
enum class Zettelzustand { Offen, Fertig, Abweichend, Fehlerhaft };
Zettelzustand zettelzustand(const Turnier &t, const Runde &r, int wertungsrichterId);
inline bool zettelErfasst(const Turnier &t, const Runde &r, int wertungsrichterId)
{
    const Zettelzustand z = zettelzustand(t, r, wertungsrichterId);
    return z == Zettelzustand::Fertig || z == Zettelzustand::Abweichend;
}
// Platzierungsrunde: ganz ausgefüllte Tänze des Zettels mit doppelten oder fehlenden
// Plätzen (Ausfälle und Lifts ausgenommen, wie pruefeEndrundeMitAusfaellen).
struct Zettelmangel : Platzmaengel {
    int tanz = 0;
};
std::vector<Zettelmangel> zettelmaengel(const Turnier &t, const Runde &r, int wertungsrichterId);
// Kreuzrunde mit Einzelkreuzen: Tänze, in denen der Zettel nicht so viele Kreuze hat wie
// verlangt (gezählt wie in der Auswertung, ohne Ausfälle).
struct Kreuzabweichung {
    int tanz = 0;
    int kreuze = 0;
};
// Alle Kreuzsummen der Runde gegen Wertungsrichter × Tänze × Kreuze. Mit Ausfällen fehlen zu Recht Kreuze, dann fällt
// nur ein Zuviel auf. `weichtAb` erst, wenn alle Paare eingegeben sind.
struct Summenkontrolle {
    int summe = 0;
    int soll = 0;
    bool weichtAb = false;
};
Summenkontrolle kreuzsummenkontrolle(const Turnier &t, const Runde &r);
std::vector<Kreuzabweichung> kreuzabweichungen(const Turnier &t, const Runde &r, int wertungsrichterId);
// Alle Zettel der Runde: „Zettel C, Tango – Platz 3 doppelt, Platz 4 fehlt“; bei mehreren
// Stellen nur, wo sie sind. Leer ohne Mängel.
std::string zettelmaengelText(const Veranstaltung &v, const Turnier &t, const Runde &r);

// --- Kreuzrunde ---------------------------------------------------------------

// Sind alle Eingaben der Kreuzrunde gemacht? Einzelkreuze: jeder Zettel der
// Runde als erfasst markiert; Kreuzsumme: jede Summe eingegeben (≥ 0).
// Leer = vollständig, sonst der Grund.
std::string kreuzrundeUnvollstaendig(const Turnier &t, const Runde &r);
// Kreuze der Runde `ri` ohne Zettelstand, die als vollständig gelten: aus der Zeit vor dem geführten Ablauf oder auf der Seite
// „Runden“ eingegeben. Nur wenn die Runde beendet ist, eine weitere folgt oder beim Nachtrag ohne Check-in
// jeder in jedem Tanz genau die Vorgabe gegeben hat.
bool kreuzeOhneZettelstand(const Turnier &t, int ri);

// Rahmen für analysiereSchnitte, inklusive gleichstandAmTeilerVorher
// (6.5.4.3: die Runde hat mehr Paare als der Teiler der Runde davor).
Schnittrahmen schnittrahmen(const Turnier &t, int rundenIndex);
// `regeln`: Endrundengröße, Gleichstandsregeln, freie Auswahl (6.5.4.5) und
// Fundstellen der Begründungen (regelnDesTurniers).
Schnittanalyse schnittanalyse(const Turnier &t, int rundenIndex, const Regelwerk &regeln);
// Kreuzvorgabe unter der Hälfte der Paare (TSO F I 6.5.4.1)? Hinweis schon beim Festlegen, leer = nein.
std::string kreuzvorgabeHinweis(const Turnier &t, int rundenIndex, const Regelwerk &regeln);
// Einstufung einer gewählten Paarzahl (Index in analyse.optionen oder -1).
int schnittoption(const Schnittanalyse &a, int paare);
// Braucht die Wahl `paare` eine Begründung des Turnierleiters im Bericht?
bool schnittBrauchtBegruendung(const Schnittanalyse &a, int paare);

// --- Gesamtergebnis und Aufstieg ---------------------------------------------

// Startnummern mit Disqualifikation in irgendeiner Runde.
std::vector<int> disqualifizierte(const Turnier &t);
// Anzeigefolge der Paare einer Endrunde (Indizes in r.startnummern) für
// Druck, Oberfläche und HTML: nach Endplatz, bei Gleichheit nach Startnummer;
// disqualifizierte Paare (C 19.1, Status D) hinter allen übrigen. Die Plätze
// der anderen ändern sich nicht (der frei gewordene Platz bleibt unbesetzt).
// Plätze vor dieser Endrunde: 0 bei der, die Platz 1 vergibt; beim Kleinen Finale
// die Zahl der Plätze des Großen (Rechnung in der Runde beginnt immer bei 1).
int plaetzeVorDerEndrunde(const Turnier &t, const Runde &r);
// Platz der Paare, für die Runde `ri` die letzte war, wie im Gesamtergebnis `g` (nach einer
// Disqualifikation aufgerückt, WDSF); ohne Eintrag gilt der Platz der Skating-Tabelle.
std::map<int, Platzbereich> plaetzeImGesamt(const Gesamtergebnis &g, int ri);
// Platzfeld: "3.", "6. D" (disqualifiziert als Letzter der Runde, WDSF) oder "D" (ohne Platz, TSO C 19.1).
std::string platzMitStatus(const Ergebniszeile &z);
// Stellen der Paare in Anzeigefolge: nach Platz, Disqualifizierte hinten; wer nie auf der Fläche stand, fehlt.
std::vector<std::size_t> endrundenAnzeigefolge(const Turnier &t, const Runde &r, const std::vector<Endplatz> &plaetze);
// Alle Ausfälle des Turniers mit Rundenindex (für Bericht und Abschluss).
std::vector<Ausfall> alleAusfaelle(const Turnier &t);
// Gesamtergebnis über alle Runden (setzeGesamtergebnis); Endrunde nur, wenn
// auswertbar, sonst nur die Kreuzrunden. Wer nie gestartet ist (nieGestartet), steht nicht darin.
// Ausgewertete Stichrunden um Platz 1 sind eingearbeitet (kern/stichrunde.h).
// Platz Disqualifizierter nach regeln.schalter.dqPlatzEndrunde (2026-12-20):
// „letzter“ wie bisher (TSO C 19.1, Endrunde nach kern/annahmen.h),
// „letzterDerRunde“ (WDSF: letzter Platz der Runde), „aufruecken“ (WDSF HB 1.4).
// Ohne Regelwerk: WDSF-Turniere nach der WDSF-Fassung zum Turnierdatum
// (fassungFuerDatum), DTV-Turniere wie bisher.
Gesamtergebnis gesamtergebnisImTurnier(const Turnier &t);
Gesamtergebnis gesamtergebnisImTurnier(const Turnier &t, const Regelwerk &regeln);
// Dasselbe ohne Stichrunden (Anlass einer Stichrunde erkennen).
Gesamtergebnis gesamtergebnisOhneStichrunden(const Turnier &t);
Gesamtergebnis gesamtergebnisOhneStichrunden(const Turnier &t, const Regelwerk *regeln);

// 1/2 = I./II. Ordnung; aus Turnier::ablauf.turnierrang oder der Tabelle; 0 = unbekannt.
int turnierrangImTurnier(const Turnier &t, const Aufstiegstabelle &tab);
// Aufstieg je Paar des Gesamtergebnisses (Reihenfolge wie dessen Zeilen),
// ohne Startbuchstand; Startgruppe/Turnierart über die Zuordnung
// auf die Schlüssel der Tabelle.
// `ohneAufstieg`: Startnummern ohne Aufstiegswertung (Equality-Paare, TSO 2027
// Anhang 8): keine Punkte, keine Platzierung, kein Aufstieg. Für die anderen
// zählen sie als geschlagene Paare mit (wie mittanzende ausländische Paare, AP1.4).
std::vector<Aufstiegszeile> aufstiegImTurnier(const Turnier &t, const Gesamtergebnis &g,
                                             const Aufstiegstabelle &tab,
                                              const std::vector<int> &ohneAufstieg = {});

// --- Wertungsgericht, Klassen, Tänze -----------------------------------------

// Zwei gleich große Gruppen, also eine gerade Zahl von Wertungsrichtern:
// Formation und Solo-Formation (TSO D 8.1.9), jedes Turnier mit einer
// AJS-Runde. Gilt auch, wenn die Regelfassung die Wettbewerbsart nicht kennt
// (Formation in den Fassungen 2026).
bool geradeWertungsrichterzahlVorgesehen(const Turnier &t);

// Lage für pruefeWertungsgericht: Soll aus dem Regelwerk, Vereine der
// startenden Paare, Personen, die am selben Tag tanzen (11.10).
// Darf hier niemand werten, der seine Lizenz für einen teilnehmenden Verein nutzt (G I 11.13.2)? Fundstelle, sonst leer.
std::string vereinsneutral(const Turnier &t, const Regelwerk &regeln);
// Steht der Name in den Stammdaten des Teams als Trainer?
bool istTrainer(const Starter &team, const std::string &name);
Wertungsgerichtslage wertungsgerichtslage(const Veranstaltung &v, const Turnier &t, int sollAnzahl);

// --- Abschluss -----------------------------------------------------------------

// Kreuzrunde: Starter und Tänze, in denen mehr als die Hälfte des Gerichts „L“ wertet (F I 6.7.2).
struct Liftmehrheit {
    int startnummer = 0;
    std::string tanz;
};
std::vector<Liftmehrheit> liftMehrheitInKreuzrunde(const Turnier &t, const Runde &r);

struct Abschlussangaben {
    int sollAnzahlWertungsrichter = 0;
    bool aufstiegBerechnen = false;       // Veranstaltung::aufstiegBerechnen
    bool aufstiegstabelleGeladen = false;
    bool datensicherung = true; // automatisches Speichern läuft
};
// Hochladen zur WDSF: Abdruck des Ergebnisses, um nach einer Korrektur an das erneute Senden zu erinnern.
std::string ergebnisAbdruck(const Turnier &t);
void merkeWdsfUpload(Turnier &t, bool vollstaendig);
Abschlusslage abschlusslageImTurnier(const Veranstaltung &v, const Turnier &t, const Abschlussangaben &angaben);
// Offene Punkte vor dem Abschluss (alle; ein Haken erledigt keinen Punkt).
std::vector<std::string> offenePunkteImTurnier(const Veranstaltung &v, const Turnier &t,
                                              const Abschlussangaben &angaben);

// --- TSO 2027: Schrittbegrenzung, Leitung, Pause ------------------------------

// Schrittvermerk (F I 10.2) setzen; ersetzt einen vorhandenen Vermerk desselben
// Paares in dieser Runde (je Runde höchstens einer).
void setzeSchrittvermerk(Runde &r, int startnummer, bool disqualifikation);
void entferneSchrittvermerk(Runde &r, int startnummer);
// ESV-Feld vd: 0 ohne, 1 Verwarnung wegen Schrittbegrenzung, 2 Disqualifikation
// wegen Schrittbegrenzung, 3 gewöhnliche Disqualifikation (Teil C 19), auch die wegen Trickbegrenzung (G I 8.3.1).
// Disqualifikation geht vor Verwarnung; die wegen Schrittbegrenzung vor der
// gewöhnlichen, wenn beides vermerkt ist.
int verwarnungDisqualifikationImTurnier(const Turnier &t, int startnummer);
// Verwarnung wegen Schrittbegrenzung, die der Starter in der Turnierart von `t` schon hat (additiv 2026-12-26;
// docs/anforderungen-dtv.md 1.2.5, 2.5): in diesem oder einem anderen Turnier der Veranstaltung oder laut Startliste
// der ESV. Die Runde `ohneRunde` von `t` zählt nicht mit (-1: alle). Leer = keine, sonst wo sie steht.
std::string schrittverwarnungVorhanden(const Veranstaltung &v, const Turnier &t, int startnummer, int ohneRunde = -1);
// F I 10.1.4: Eine Schrittkontrolle setzt voraus, dass dem Finale eine
// Vorrunde oder ein General Look vorausgeht. `paareErsteRunde` > 6 heißt
// Vorrunde; bis 6 Paare nur mit General Look.
bool schrittkontrolleMoeglich(int paareErsteRunde, bool generalLook);
// Prüft die Schrittvermerke des Turniers: Vermerk ohne vorausgehende Runde
// (10.1.4), mehr als ein Vermerk je Paar und Runde, zweite Verwarnung ohne
// Disqualifikation (10.2.3).
// Deutsch; der Druck nimmt die Daten aus schritthinweise.
std::vector<Pruefhinweis> pruefeSchrittbegrenzung(const Turnier &t, const Regelwerk &regeln);
// Dieselben Befunde als Daten, ohne Sprache.
struct Schritthinweis {
    enum class Art {
        MehrereVermerke,   // mehr als ein Schrittvermerk je Paar und Runde
        OhneVorrunde,      // Vermerk ohne vorausgehende Vorrunde oder General Look (10.1.4)
        ZweiteVerwarnung,  // zweite Verwarnung ohne Disqualifikation (10.2.3)
    };
    Art art = Art::MehrereVermerke;
    Pruefhinweis::Schwere schwere = Pruefhinweis::Schwere::Fehler;
    int startnummer = 0;     // nicht bei OhneVorrunde
    int rundenIndex = -1;    // nur bei MehrereVermerke
    std::string fundstelle;  // nur bei ZweiteVerwarnung ("TSO F I 10.2.3" je Fassung)
};
std::vector<Schritthinweis> schritthinweise(const Turnier &t, const Regelwerk &regeln);

// Hat das Turnier begonnen? Laut Glossar mit dem ersten Tanz der ersten
// Runde: es gibt Runden und der Ablauf steht bei/hinter der Wertung, eine
// Runde ist beendet oder es sind Wertungen eingegeben.
bool turnierHatBegonnen(const Turnier &t);
// D 2.2: Turnierleiter und Beisitzer dürfen während des Turniers einer
// Startklasse nicht ausgewechselt werden. Fehler, wenn sich nach Beginn
// (`begonnen`) Turnierleiter oder Beisitzer gegenüber `vorher` ändern.
std::vector<Pruefhinweis> pruefeLeitungswechsel(const Rollen &vorher, const Rollen &nachher, bool begonnen, Verband verband = Verband::DTV);

// Vom DTV vergebene Turniere (C 5.1: DM, DC, RLT – Bundesliga und JMC sind
// keine Einzelturnierformen des Programms).
bool vomDtvVergeben(const std::string &turnierform);
// Vom DTV-Präsidium ausgeschrieben (C 5.1): dazu Bundesligen und JMC-Regionalmeisterschaften nach
// der Regeldatei. Dort kommt jeder Wertungsrichter aus einem anderen LTV (D 8.3.1).
bool vomPraesidiumAusgeschrieben(const Turnier &t, const Regelwerk &regeln);
// General Look: Vorrunde mit höchstens 6 Paaren ohne Kreuzvorgabe.
bool istGeneralLook(const Runde &r);
// Pause nach der Runde `ri` (F I 6.5.1.4, 6.5.5): nach General Look 5 Minuten
// (Pflicht); sonst 10 Minuten, Pflicht nur bei vom DTV vergebenen Turnieren,
// sonst Empfehlung. WDSF: vor dem Finale der Titelturniere und Grand Slams 30 Minuten (CR E.9.1),
// beim ShowDance zwischen allen Runden (H.17.5).
struct Pausenvorgabe {
    int minuten = 0;
    bool pflicht = false;
    bool nachGeneralLook = false; // Pause nach einem General Look (eigene Fundstelle)
    std::string fundstelle;       // eigene Fundstelle der längeren Pause; leer = die des Regelwerks
};
// Werte aus den Pausenregeln des Regelwerks (Minuten, nach General Look,
// Pflicht für alle oder nur die vergebenen Turnierformen). Die Runde danach entscheidet mit, wenn sie angelegt ist.
Pausenvorgabe pausenvorgabe(const Turnier &t, int ri, const Regelwerk &regeln);
// Dasselbe vor dem Turnier, wenn die Runde erst geplant ist (Zeitplan); `naechste`: Art der Runde danach.
struct GeplanteRunde; // kern/rundenablauf.h
Pausenvorgabe pausenvorgabe(const Turnier &t, const GeplanteRunde &runde, const Regelwerk &regeln, std::optional<Rundenart> naechste = {});

} // namespace tz

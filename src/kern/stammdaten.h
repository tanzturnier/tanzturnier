// Hilfsfunktionen auf dem Datenmodell: Nachschlagen über IDs, effektive
// Tänze/Wertungsrichter einer Runde, Startnummern, Kennungen und das
// Mitführen der Wertungen, wenn sich Tänze oder Wertungsrichter ändern.
#pragma once

#include "modell.h"
#include "regelwerk.h"
#include "startnummern.h"

#include <string>
#include <vector>

namespace tz {

enum class Verband; // kern/regelfassung.h

// Nächste freie ID einer Liste mit Feld `id` (größte + 1, mindestens 1).
template <typename T>
int naechsteId(const std::vector<T> &liste)
{
    int n = 0;
    for (const auto &e : liste)
        n = e.id > n ? e.id : n;
    return n + 1;
}

Starter *findeStarter(Veranstaltung &v, int id);
const Starter *findeStarter(const Veranstaltung &v, int id);
Wertungsrichter *findeWertungsrichter(Veranstaltung &v, int id);
const Wertungsrichter *findeWertungsrichter(const Veranstaltung &v, int id);
const Funktionaer *findeFunktionaer(const Veranstaltung &v, int id);
const Flaeche *findeFlaeche(const Veranstaltung &v, int id);

Meldung *findeMeldung(Turnier &t, int startnummer);
const Meldung *findeMeldung(const Turnier &t, int startnummer);
Meldung *meldungVon(Turnier &t, int starterId);
const Meldung *meldungVon(const Turnier &t, int starterId);
// Starter hinter einer Startnummer des Turniers oder nullptr.
const Starter *starterMitNummer(const Veranstaltung &v, const Turnier &t, int startnummer);

// Tänze und Wertungsrichter, die in der Runde gelten (eigene Liste oder die
// des Turniers).
const std::vector<std::string> &effektiveTaenze(const Turnier &t, const Runde &r);
const std::vector<int> &effektiveWertungsrichter(const Turnier &t, const Runde &r);

// "Vorname Nachname / Vorname Nachname", Einzel nur eine Person, Team der
// Teamname (sonst die Personen).
std::string anzeigename(const Starter &s);

// Startet in einer Runde: nicht abgemeldet, nicht als fehlend vermerkt.
bool startet(const Meldung &m);

// --- Löschen aus den zentralen Listen (mit allen Verweisen) -----------------
// false und unverändert, wenn ihn ein Turnier nicht mehr hergibt (teilnahmeGesperrt).
bool entferneStarter(Veranstaltung &v, int id);
void entferneFunktionaer(Veranstaltung &v, int id);
void entferneFlaeche(Veranstaltung &v, int id);
// Anzahl der Turniere, die auf der Fläche stattfinden.
int turniereAufFlaeche(const Veranstaltung &v, int flaecheId);

// --- Turniere ---------------------------------------------------------------

// Kopie des Turniers direkt dahinter: neue ID, Titel mit „(Kopie)“, ohne
// Runden. Mit Meldungen: gleiche Starter und Startnummern, Anwesenheit offen,
// ungesetzt. Liefert den Index der Kopie oder -1.
// Breitensportwettbewerb (Turnierform BSW, z. B. Hobbyliga): läuft nach den Abläufen der TSO, kommt nie aus
// der ESV und geht nicht dorthin; ohne Aufstiegspunkte und Startbuch.
bool istBreitensportwettbewerb(const Turnier &t);
// Die Kopie eines Turniers aus der ESV gilt als von Hand angelegt (ohne Turniernummer).
int dupliziereTurnier(Veranstaltung &v, int index, bool mitMeldungen);

// Nachmeldung zu einem Turnier aus der ESV nur, wenn sie dort erlaubt ist
// (additiv 2026-12-26, docs/anforderungen-dtv.md 5.1). Leer = zulässig, sonst
// der Grund. Mittanzende Sieger und Aufsteiger sind keine Nachmeldungen.
std::string nachmeldungGesperrt(const Turnier &t, Sonderstart art = Sonderstart::Keine);
// Dazu die Sperre beim kombinierten Partner (kombinationSperrtMeldung); jeder Weg, der einen Starter meldet, fragt hier.
std::string nachmeldungGesperrt(const Veranstaltung &v, const Turnier &t, int starterId, Sonderstart art = Sonderstart::Keine);
// Verschiebt das Turnier um `schritte` Plätze; liefert den neuen Index (oder
// den alten, wenn es nicht geht).
int verschiebeTurnier(Veranstaltung &v, int index, int schritte);
// Stabil nach Datum und Uhrzeit; Turniere ohne Datum ans Ende.
void sortiereTurniereNachBeginn(Veranstaltung &v);
void entferneTurnier(Veranstaltung &v, int index);

// Zustand eines Turniers für die Turnierwahl.
enum class Turnierzustand { NichtBegonnen, Laeuft, Abgeschlossen, Ausgefallen };
// Anzeigetext des Zustands ("noch nicht begonnen", "läuft", …).
const char *zustandText(Turnierzustand z);
struct Turnierstand {
    Turnierzustand zustand = Turnierzustand::NichtBegonnen;
    // Kurzstand: laufend die aktuelle Runde mit Paarzahl („VR: 36“, „2. ZwR: 12“,
    // „ER: 6“); noch nicht begonnen die Anwesenheit („20 von 21 anw.“), sobald
    // jemand als anwesend vermerkt ist; sonst leer.
    std::string kurz;
    // Nur aus anzeigestand: Das Endergebnis liegt vor, das Turnierende ist noch
    // nicht gesetzt. zustand ist dann Abgeschlossen, das Wort dafür „fertig“.
    bool endeOffen = false;
    // Nur aus anzeigestand(v, t): Über den geteilten Platz ist noch nicht entschieden (Stichrunde
    // möglich). Das Turnier läuft dann noch.
    bool gleichstandOffen = false;
};
// „fertig“, solange das Turnierende offen ist, sonst zustandText. „abgeschlossen“
// heißt damit überall: Turnierende gesetzt, freigegeben, gesperrt.
const char *standText(const Turnierstand &st);
// Ist Turnier::ablauf.zustand gesetzt, gilt er (ausgefallen, abgeschlossen;
// „läuft“ auch bei fertiger Endrunde, bis das Turnierende gesetzt ist).
// Sonst: abgeschlossen = letzte Runde ist eine vollständig gewertete Endrunde.
Turnierstand turnierstand(const Turnier &t);
// Das Endergebnis liegt vor: Endrunde vollständig und fehlerfrei gewertet
// (platzierungAusgewertet), keine Stichrunde um Platz 1 offen.
bool endergebnisSteht(const Turnier &t);
// Stand für Listen und Übersichten (Navigation, Turniermenü, Turniertabelle):
// Mit dem Endergebnis ist ein Turnier fertig und zählt als erledigt, auch wenn
// das Turnierende noch nicht gesetzt ist (endeOffen); der Kurzstand sagt dann
// „Turnierende offen“, bei Gleichstand ohne Stichrunde „Platz 1 geteilt“.
// Alles mit Folgen (Freigabe an Digis, Saalmonitor, Videoausgabe, Tablet der
// Turnierleitung, Korrektursperre) fragt weiter turnierstand bzw. ablauf.zustand.
// Der HTML-Export richtet sich nach dem Schritt des Ablaufs (docs/html-export.md).
Turnierstand anzeigestand(const Turnier &t);
// Ebenso; ein mitgeführtes Turnier einer Kombination zeigt den Stand des
// führenden, Kurzstand „kombiniert“.
Turnierstand anzeigestand(const Veranstaltung &v, const Turnier &t);
// Endergebnis im Sinne von Unterlagen und ESV: abgeschlossen, oder im Schritt
// Turnierende mit feststehendem Ergebnis (die Unterlagen entstehen vor dem Abschluss).
bool endergebnisFuerUnterlagen(const Turnier &t);
// Turnier-Indizes nach Veranstaltungstagen (ISO-Datum, "" = ohne Datum am
// Ende), je Tag in Ablaufreihenfolge (Uhrzeit, sonst Position).
std::vector<std::pair<std::string, std::vector<int>>> turniereNachTagen(const Veranstaltung &v);

// Gruppe der Turnierliste in der Seitenleiste. Schlüssel: „laeuft“, „naechste“,
// „erledigt“ oder ein ISO-Tag ("" = ohne Datum).
struct Turniergruppe {
    std::string schluessel;
    std::vector<int> turniere;
    bool operator==(const Turniergruppe &) const = default;
};
// Turniertag: Es geht los, also ist das erste Paar eingecheckt oder ein Turnier
// hat begonnen (läuft oder abgeschlossen).
bool istTurniertag(const Veranstaltung &v);
// Wie anzeigestand(t).zustand; ein mitgeführtes Turnier einer Kombination hat
// den Stand des führenden.
Turnierzustand zustandImAblauf(const Veranstaltung &v, const Turnier &t);
// `heute` (ISO), falls es dort Turniere gibt; sonst der erste Tag mit
// laufendem, dann der erste mit offenem Turnier, sonst der letzte.
std::string aktuellerTag(const Veranstaltung &v, const std::string &heute);
// Vorbereitung: eine Gruppe je Tag. Turniertag: vom aktuellerTag() die
// laufenden, die nächsten und die erledigten Turniere (samt ausgefallenen),
// danach die übrigen Tage mit allem, auch dort schon Begonnenem. Leere Gruppen fehlen.
std::vector<Turniergruppe> turniergruppen(const Veranstaltung &v, const std::string &heute);

// --- Panels -----------------------------------------------------------------
Panel *findePanel(Veranstaltung &v, int id);
const Panel *findePanel(const Veranstaltung &v, int id);
void entfernePanel(Veranstaltung &v, int id);
// Setzt die Wertungsrichter des Turniers auf die des Panels (Reihenfolge der
// zentralen Liste; unbekannte IDs fallen weg). false bei unbekanntem Panel.
// Nach Turnierbeginn (turnierHatBegonnen) wird das Wertungsgericht nicht mehr als Ganzes
// getauscht (TSO D 8.2): false, wenn das Panel die Zuteilung ändern würde. Ein einzelner
// Ersatz bleibt Entscheidung der Chairperson (pruefeWertungsrichterErsatz).
bool wendePanelAn(const Veranstaltung &v, Turnier &t, int panelId);

// --- Wertungsrichter --------------------------------------------------------

// A … Z, AA, AB, … (wie Tabellenspalten); index ab 0.
std::string wrKennung(int index);
// Neuer Eintrag mit nächster ID und erster freier Kennung (noch nicht in der Liste).
Wertungsrichter neuerWertungsrichter(const Veranstaltung &v);
// Vergibt die Kennungen der zentralen Liste fortlaufend in ihrer Reihenfolge.
void vergebeKennungen(Veranstaltung &v);
// Neues Turnier mit Vorbelegung aus dem Regelwerk (noch nicht eingefügt):
// Hauptgruppe D Standard mit den Tänzen der Klasse.
Turnier vorlageTurnier(const Veranstaltung &v, const Regelwerk *regelwerk);
// Was es in der Wettbewerbsart nicht gibt, bekommt den ersten Wert ihrer Listen
// (Formation: Liga statt Startklasse). Nur vor der ersten Runde aufrufen.
void passeAnWettbewerbsart(Turnier &t, const Wettbewerbsart &w);
// Kann das Turnier den Verband wechseln? Leer = ja, sonst der Grund. `vonAussen`: ESV oder WDSF nennen den Verband selbst,
// dann hindert die Herkunft aus der ESV nicht.
std::string verbandswechselHindernis(const Veranstaltung &v, const Turnier &t, bool vonAussen = false);
// Darf die Zulassung `neu` lauten? Leer = ja. Stünde „WDSF“ neu am Anfang oder fiele weg, wechselte der Verband: sonst der Grund,
// warum das nicht mehr geht.
std::string zulassungHindernis(const Veranstaltung &v, const Turnier &t, const std::string &neu);
// Stellt das Turnier auf den TAF um (`taf`) oder zurück auf DTV/WDSF und legt beim
// ersten TAF-Turnier der Veranstaltung die Fassung fest. false, wenn es nicht geht
// oder kein Regelwerk des TAF geladen ist; dann bleibt alles unverändert.
bool wechsleVerband(Veranstaltung &v, Turnier &t, bool taf);
// Die Zulassung nennt die WDSF, die Turnierform nicht (oder umgekehrt): stellt die Angaben auf das Regelwerk des Verbands
// um, den die Zulassung nennt. false, wenn nichts anzupassen ist oder es nicht mehr geht; dann bleibt alles unverändert.
bool passeAnZulassung(const Veranstaltung &v, Turnier &t);
// Ein neu eingefügtes Turnier gehört zum TAF, wenn alle anderen dazugehören.
void uebernimmVerband(Veranstaltung &v, Turnier &neu);
// Sperre abgeschlossener Turniere für alle Wege außerhalb des Turnierfensters (Turnierseite, Startliste,
// Starterseite, Check-in): Leer = änderbar, sonst der Grund. Kombiniert gilt auch der Abschluss des führenden
// Turniers. Korrigiert wird nur nach „Korrektur: Turnier wieder öffnen …“ mit Begründung (additiv 2026-12-31).
std::string aenderungGesperrt(const Veranstaltung &v, const Turnier &t);
// Letzte Runde, in der der Starter steht und die begonnen hat (gestartet, gewertet, beendet oder eine spätere hat es);
// -1 = keine. Eine nur angelegte oder ausgeloste Runde zählt nicht.
int begonneneRundeMit(const Turnier &t, int starterId);
// Darf der Starter noch aus dem Turnier genommen oder abgemeldet werden? Leer = ja. Gesperrt mit dem Abschluss und sobald
// er in einer begonnenen Runde steht; dann bleibt „Ausfall / Disqualifikation“ mit Vermerk (additiv 2026-12-31).
std::string teilnahmeGesperrt(const Veranstaltung &v, const Turnier &t, int starterId);
// Ebenso für die Anwesenheit `neu`: „anwesend“ und die Rücknahme von „fehlt“ gehen auch nach Beginn der Runde.
std::string anwesenheitGesperrt(const Veranstaltung &v, const Turnier &t, int starterId, Anwesenheit neu);
// Andere Regelwerksfassung für die Turniere des Verbands: Leer = möglich, sonst der Grund. Ein abgeschlossenes Turnier
// rechnete sonst nachträglich nach anderen Regeln (additiv 2026-12-31).
std::string fassungswechselGesperrt(const Veranstaltung &v, Verband verband);
// Stellt um; es gilt der angemeldete Stand. Begonnene Turniere bekommen einen Vermerk, ihre Unterlagen sind veraltet.
// false und unverändert, wenn gesperrt.
bool wechsleFassung(Veranstaltung &v, Verband verband, const std::string &kennung, const std::string &jetzt);
// Ist in einer Runde oder Stichrunde schon etwas gewertet? Dann steht die Turnierart fest.
bool turnierGewertet(const Turnier &t);
// Leer = die Tänze lassen sich so ändern, ohne Wertungen zu löschen oder zu entwerten. Sonst der Grund.
std::string taenzeGesperrt(const Turnier &t, const std::vector<std::string> &neu);
// Setzt die Tänze des Turniers; vorhandene Wertungen der Runden, die die
// Turnierliste erben, wandern mit ihrem Tanz mit. false und unverändert bei taenzeGesperrt.
bool setzeTaenze(Turnier &t, const std::vector<std::string> &neu);
// Tänze nach Wahl der Turnierart vorbelegen. Tanzt die Klasse nur eine Auswahl
// (E: ein Tanz), bleibt eine passende Wahl stehen, ebenso alles, sobald Runden
// angelegt sind; sonst ist die Vorbelegung leer und der Tanz zu wählen.
void belegeTaenzeVor(Turnier &t, const Wettbewerbsart &w);
// Setzt die Startklasse. Die Tänze folgen, wenn die neue Klasse andere tanzt als
// die bisherige (D, E), nur ohne Runden und nur, wenn sie der bisherigen Klasse
// oder der ganzen Turnierart entsprachen; eine eigene Auswahl bleibt.
void wechsleStartklasse(Turnier &t, const Wettbewerbsart *w, const std::string &klasse);

// Welches Wertungsgericht hat eine Runde?
// - Ist in ihr etwas erfasst (Kreuz, Platz, Lift, AJS-Wert, Kreuzsumme, abgesendeter
//   Digi-Bogen, Zettelvermerk) oder ist sie beendet, behält sie ihr Gericht unveränderlich
//   (Runde::wertungsrichterIds, sobald das des Turniers wechselt); ebenso die Runden vor
//   der laufenden.
// - Jede andere angelegte Runde, auch die laufende, folgt dem Turniergericht.
// Für Stichrunden gilt dasselbe. Alle Wege laufen über setzeWertungsrichter.
bool rundeGewertet(const Runde &r);
bool stichrundeGewertet(const Stichrunde &s);
// Erste Runde (Index), für die ein Wechsel des Wertungsgerichts jetzt gilt;
// Turnierablauf::runde = laufende Runde, größer = erst eine spätere.
int gerichtswechselAbRunde(const Turnier &t);
// Mit dem bisherigen Gericht aufgerufen, holt es nur Runden zurück, die noch ein eigenes
// führen, obwohl in ihnen nichts (mehr) erfasst ist.
void setzeWertungsrichter(Turnier &t, const std::vector<int> &neu);
// Zuteilung in den Turnierdaten (Ankreuzen): nur, solange in keiner Runde etwas
// erfasst ist (Korrektur einer falschen Zuteilung). Danach false, nichts ändert
// sich; Ausfall und Ersatz laufen über den Ablauf (setzeErsatzwertungsrichter).
bool wertungsgerichtGesperrt(const Turnier &t);
bool aendereZuteilung(Turnier &t, const std::vector<int> &neu);
// WR-Gruppe nach einem Wechsel des Wertungsgerichts: Wer an derselben Stelle
// ersetzt wird, gibt seinen Platz weiter; wer ersatzlos entfällt, verlässt sie.
std::vector<int> gruppeImNeuenGericht(const std::vector<int> &gruppe, const std::vector<int> &alt, const std::vector<int> &neu);
// Wertungsrichter, die nur noch in früheren Runden oder Stichrunden stehen
// (nach Ersatz oder Ausfall nicht mehr im Wertungsgericht des Turniers).
std::vector<int> ehemaligeWertungsrichter(const Turnier &t);
// Für `id` ist ein anderer eingesetzt, ob nach einem Ausfall oder im Tausch: „ersetzt“ statt „ausgefallen“.
bool wertungsrichterErsetzt(const Turnier &t, int id);
// Ohne Ersatz ausgefallen und deshalb in Runde `ri` ohne Wertung (-1: Stand nach dem letzten Wechsel). Bei WDSF-Turnieren
// bleiben sie gemeldet, und jemand kann noch für sie einrücken (setzeErsatzwertungsrichter).
std::vector<int> ausgefalleneOhneErsatz(const Turnier &t, int ri = -1);
// `ids` mit `id` an der Stelle, die `id` in `vorher` hatte.
std::vector<int> wiederEingefuegt(std::vector<int> ids, const std::vector<int> &vorher, int id);
// Nach einem Wechsel zwischen Kreuzen und absoluter Wertung stehen Ausgefallene im Wertungsgericht oder nicht mehr. Passt
// vorher/nachher aller Wechsel an das heutige an, damit jeder einzeln zurücknehmbar bleibt.
void stimmeGerichtswechselAb(Turnier &t);
// Kopiert die Wertungsrichter-Zuteilung eines Turniers in andere (Indizes).
// Zielturniere, die schon begonnen haben, behalten ihr Wertungsgericht.
void kopiereWertungsrichter(Veranstaltung &v, int vonTurnier, const std::vector<int> &nachTurnieren);
// Steht er im Wertungsgericht einer Runde oder Stichrunde, in der schon etwas erfasst ist?
bool wertungsrichterHatGewertet(const Veranstaltung &v, int id);
// Kennung, Name, Verein, Landesverband oder Nation geändert: Vermerk „alt → neu“ in jedem begonnenen
// Turnier, in dem er eingesetzt ist oder war (die Angaben entscheiden über TSO D 8.3.3).
void vermerkeWertungsrichterangaben(Veranstaltung &v, const Wertungsrichter &alt, const Wertungsrichter &neu, const std::string &jetzt);
// Leer = darf aus der Liste entfernt werden, sonst der Grund mit dem Weg: hat gewertet, gehört zum
// Wertungsgericht eines begonnenen, nicht abgeschlossenen Turniers oder zu einem gemerkten Gerichtswechsel.
std::string wertungsrichterEntfernenGesperrt(const Veranstaltung &v, int id);
// Entfernt einen Wertungsrichter aus der zentralen Liste und allen Zuteilungen;
// false (nichts geändert), wenn das gesperrt ist.
bool entferneWertungsrichter(Veranstaltung &v, int id);

// Sprache der Wertungsgeräte, "de" oder "en".
// Bis zur Anmeldung: Englisch, sobald die Veranstaltung ein WDSF-Turnier hat, sonst Deutsch.
std::string grundsprache(const Veranstaltung &v);
// Aus der Nation (WDSF-/ISO-Code oder Name): Deutsch für Deutschland,
// Österreich, die Schweiz und Liechtenstein, sonst Englisch; leer ohne Nation.
std::string spracheDerNation(const std::string &nation);
// Steht die Nation (Code oder Name) für Deutschland?
bool istDeutschland(const std::string &nation);
// Hinterlegte Sprache, sonst nach der Nation; ohne Nation Deutsch bei
// eingetragenem Landesverband, sonst die Grundsprache der Veranstaltung.
std::string spracheDesWertungsrichters(const Veranstaltung &v, const Wertungsrichter &w);

// Bringt alle Wertungsfelder auf effektive Tänze × Starter × Wertungsrichter.
void normalisiere(Turnier &t);
void normalisiere(Veranstaltung &v);
// true, wenn keine Wertung von 0 verschieden ist (auch: leer).
bool ohneWertungen(const Runde &r);
// Getanzt und gewertet: Die Auslosung bleibt. Bei Formationen entscheiden die gelosten WR-Gruppen über Plätze (R5-TL-1).
bool auslosungSteht(const Runde &r);
// Zahl der erfassten Einzelwertungen der Runde: Kreuze/Plätze ungleich 0,
// eingetragene Kreuzsummen und AJS-Einträge (für Rückfragen vor dem Löschen).
int erfassteWertungen(const Runde &r);

} // namespace tz

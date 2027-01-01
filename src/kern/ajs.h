// Absolute Wertung der WDSF (AJS) – Verfahren "ajs-3" (2026-12-20).
// Reine Funktionen, keine Oberfläche, ganzzahlig (keine Gleitkommavergleiche).
//
// Rechenregel (docs/wdsf-ajs-berechnung.md, Abschnitt 3, „richtige Regel“ nach
// Entscheidung des Nutzers vom 2026-12-19 zu A1):
//  - WR in Gruppen (Daten: regeln.gruppen, z. B. TQ+PS / MM+CP), je Runde fest.
//  - Je Paar, Tanz und Komponente: Median m der Werte der zuständigen WR,
//    Werte außerhalb m ± T streichen (Grenzen zählen mit, Daten), Rest mitteln,
//    auf Tausendstel runden (halb von der Null weg). Kein Wert im Fenster →
//    Mittel aller Werte der Gruppe. Das Fenster liegt um den EIGENEN Median
//    jedes Paares (der Fehler der QF/SF-Vorlage ab Startplatz 7 wird nicht
//    nachgebildet).
//  - Tanz = Σ Komponente × Gewicht − Abzug; Gesamt = Σ Tänze.
//  - Gleichstand: geteilter Platz (Annahme AJS-A2, kern/annahmen.h).
//
// Versionierung: Die Fassung (Daten) steht in AjsRegeln, das Verfahren (Code)
// hat eine Kennung. Eine spätere Fassung mit geänderter Rechnung bekommt ein
// neues Verfahren ("ajs-4") neben diesem; werteAjs verzweigt nach der Kennung
// und meldet eine unbekannte als „nicht umgesetzt“.
//
// Zweites Verfahren "ajs-skating@1" („AJS 24“, docs/wdsf-ajs24.md, seit 2026-12-29):
// keine Toleranz, kein Mittelwert, eine Gruppe mit allen WR. Jeder Wert wird zum
// Kreuz (Auswahlrunde) oder Platz (Finale, dann Skating). Rechnung in kern/ajs24.cpp
// auf kern/ajsskating.h; werteAjs verzweigt dorthin.
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <map>
#include <string>
#include <vector>

namespace tz {

// Verfahrenskennungen, hinter denen hier Code steht.
bool ajsVerfahrenUmgesetzt(const std::string &kennung);
std::vector<std::string> ajsVerfahrenListe();

// --- Ein- und Ausgabe von Zahlen -----------------------------------------
// Tastatureingabe einer Wertung → Hundertstel. "875" → 875, "8,75"/"8.75" → 875,
// "9" → 900, "10" → 1000, "85" → 850 (Annahme AJS-A7). -1 bei Formfehler.
int ajsWertAusEingabe(const std::string &eingabe);
std::string ajsWertText(int hundertstel);       // "8,75"
std::string ajsPunkteText(int tausendstel);     // "34,726"
std::string ajsToleranzText(int hundertstel);   // "1,2"
// Leer = zulässig (Wertebereich und Schrittweite der Fassung), sonst Grund.
// `spalte` (Index wie ajsSpalten): eine Spalte mit beschrifteten Stufen nimmt und zeigt deren Namen („A“, „X“, „–“).
std::string pruefeAjsWert(int hundertstel, const AjsRegeln &regeln, int spalte = -1);
// Hat die Spalte beschriftete Stufen statt Zahlen?
bool ajsStufenspalte(const AjsRegeln &regeln, int spalte);
// Fehlt hier ein verlangter Wert? Ein Buchstabe darf fehlen (Stufe 0).
bool ajsWertFehlt(int hundertstel, const AjsRegeln &regeln, int spalte);
// Dasselbe in der Schrittweite der Fassung: bei 0,1 „8,7“ statt „8,70“, und
// "100" ist 10,0 statt 1,00.
std::string ajsWertText(int hundertstel, const AjsRegeln &regeln, int spalte = -1);
int ajsWertAusEingabe(const std::string &eingabe, const AjsRegeln &regeln, int spalte = -1);

// --- Verfahren mit Skating (AJS 24) --------------------------------------
// Punkte werden zu Kreuzen und Plätzen: keine Toleranz, keine Punktsumme.
bool ajsMitSkating(const AjsRegeln &regeln);
// Notensumme (WDSF Team Match): Noten je Auftritt addiert, die kleinste Summe gewinnt; keine Toleranz.
bool ajsNotensumme(const AjsRegeln &regeln);
// Punkte und Buchstaben (buchstaben@1, TAF E.1.6): je WR Punkte und für die Besten ein Buchstabe. Rang nach der
// Buchstabensumme, dann der Zahl der Buchstaben, dann der Punktsumme.
bool ajsBuchstaben(const AjsRegeln &regeln);
// So oft gibt ein Wertungsrichter A, B, C und D bei so vielen Startern: ein Viertel der Setzliste (4 bei 16, 2 bei 8,
// 1 bei 4), höchstens AjsRegeln::buchstabenJeWr. 0 = nicht vorgesehen.
int ajsBuchstabenJeWr(const AjsRegeln &regeln, int starter);
// Einstufung in Klassen (einstufung@1, TAF F.2.8.10): die höchste Klasse, für die mehr als die Hälfte der WR ist.
bool ajsEinstufung(const AjsRegeln &regeln);
// Sichtung (TAF F.2.8.10): Das Ergebnis ist je Starter eine Klasse. Es gibt keine Plätze, keinen Sieger und keine Medaillen.
bool istSichtung(const Turnier &t);
// Klasse je Startnummer; leer, solange nicht auswertbar.
std::map<int, std::string> sichtungsklassen(const Turnier &t);
// Zeilen einer Sichtung für die Ausgabe: beste Klasse zuerst, darin nach Startnummer. Die Reihenfolge des Rechenwerts
// verriete sonst eine Platzierung (TAF D.9.2). Andere Turniere bleiben, wie sie sind.
Gesamtergebnis nachKlassen(const Turnier &t, Gesamtergebnis g);
// Ohne Toleranz, WR-Gruppen und Abzug: Notensumme, Buchstaben, Einstufung.
bool ajsOhneToleranz(const AjsRegeln &regeln);
// Absolute Wertung mit Punkten statt Kreuzen und Plätzen (AJS 3.0, nicht AJS 24)?
bool istAjsPunkterunde(const Runde &r);
// Was ein WR je Paar in einem Tanz einträgt: ein Wert je Spalte, Reihenfolge wie
// AjsEintrag::wert1 bis wert4. Bei AJS 3.0 die Werte der `gruppe`, im
// Gruppentanz einer für alle ihre Komponenten.
struct AjsSpalte {
    std::string kuerzel; // "TQ", zusammengefasst "TQ+PS"
    std::string name;    // "Technical Qualities, Partnering Skills"
};
std::vector<AjsSpalte> ajsSpalten(const AjsRunde &a, int tanz, int gruppe = 0);
// Spalte, unter der eine Komponente der Fassung in diesem Tanz steht (0 bis 3).
int ajsSpalteDerKomponente(const AjsRunde &a, int tanz, const AjsKomponentenregel &k);
// Zahl der Kriterien im Gruppentanz, die gewählt werden kann (nur mit Skating).
std::vector<int> ajsKriterienwahl(const AjsRegeln &regeln);
// Vorgabe nach Turnierform und Rundentyp.
int ajsKriterienvorgabe(const AjsRegeln &regeln, const std::string &turnierform, const std::string &rundentyp);
// Unklare Werte eines Zettels: im Finale ein doppelt vergebener Wert, in der
// Auswahlrunde ein Gleichstand an der Grenze, den der WR auflösen muss.
struct AjsUnklar {
    int wertungsrichterId = 0;
    int tanz = 0;
    int spalte = 0;
    bool doppelt = false;          // Finale; sonst Gleichstand an der Grenze
    int wert = 0;                  // Hundertstel
    std::vector<int> startnummern; // die Paare mit diesem Wert
    int zuWaehlen = 0;             // so viele davon bekommen ein Kreuz
};
// `wertungsrichterId` 0 und `tanz` -1: alle.
std::vector<AjsUnklar> ajsUnklareWerte(const Turnier &t, const Runde &r, int wertungsrichterId = 0, int tanz = -1);
// „TQ+PS: 9,1 steht bei 12 und 15“, ohne Wertungsrichter und Tanz.
std::string ajsUnklarText(const AjsRunde &a, const AjsUnklar &u);

// --- Geltung -------------------------------------------------------------
// Rundentyp aus der Paarzahl (Annahme AJS-A8): ≤ 6 "finale", ≤ 12 "halbfinale",
// ≤ 24 "viertelfinale", sonst "vorrunde"; Endrunde immer "finale".
std::string ajsRundentyp(int paare, bool endrunde);
// Rundentyp der Runde `ri` im Turnier (Annahme AJS-A8, erweitert 2026-12-20
// nach Chairperson's Handbook 4.2: höchstens 6 Paare je Heat, bei Gleichstand
// ausnahmsweise 7): in einer Folgerunde (ri > 0) gelten 25–28 Paare als
// Viertelfinale und 13–14 als Halbfinale, wenn die Geltung der Turnierform
// diesen Rundentyp enthält (Halbfinale nur, wenn sie kein Viertelfinale
// kennt oder die Runde davor höchstens 28 Paare hatte). Kennt die Geltung kein
// Viertelfinale (World Open), gelten auch 15–24 Paare als Halbfinale, wenn nach
// der Vorgabe das Finale folgt (Fehlermeldung vom 2026-12-31).
// Erste Runde im Paartanz: Halbfinale nur bis 12 Paare und nur, wenn das Finale
// folgt, sonst "vorrunde" (Rules E.8.1.1); eigene Arten nach der Paarzahl.
std::string ajsRundentypImTurnier(const AjsRegeln &g, const Turnier &t, int ri);
// Toleranz nach der Geltung (HB 4.2): Vorgabe in Hundertsteln (0 = keine),
// `chairperson` = legt die Chairperson fest, `ermessen` = AJS nach Ermessen.
struct AjsToleranzvorgabe {
    bool geltung = false;     // Turnierform und Rundentyp stehen in der Geltung
    int hundertstel = 0;
    bool chairperson = false;
    bool ermessen = false;
};
AjsToleranzvorgabe ajsToleranzvorgabe(const AjsRegeln &g, const std::string &turnierform, const std::string &rundentyp);
struct AjsGeltungspruefung {
    bool vorhanden = false;   // Regelwerk hat einen AJS-Block mit umgesetztem Verfahren
    bool vorgesehen = false;  // Fassung sieht AJS für Turnierform/Startgruppe/Runde vor
    std::string text;         // Hinweis für die Oberfläche
};
AjsGeltungspruefung ajsVorgesehen(const Regelwerk &regeln, const Turnier &t, int paare, bool endrunde);
// AJS-Block, der für das Turnier gilt: regeln.ajs, bei einem eigenen Ablauf
// (Schema 2) allein der Block seiner Wertung (wertungen.<name>.ajs.regeln);
// ohne solchen Block `vorhanden = false` – nie die Komponenten einer anderen Art.
// `ri` ≥ 0: nur, wenn die Phase dieser Runde die absolute Wertung zulässt.
const AjsRegeln &ajsRegelnFuer(const Regelwerk &regeln, const Turnier &t, int ri = -1);
// Die genannte Fassung aus demselben Regelwerk: die Vorgabe oder eine der weiteren
// (regeln.ajsWeitere, z. B. AJS 3.0 neben AJS 24); leer = Vorgabe. Fehlt sie: `vorhanden = false`.
const AjsRegeln &ajsRegelnDerFassung(const Regelwerk &regeln, const Turnier &t, int ri, const std::string &fassung);
// Wählbare Fassungen, Vorgabe zuerst.
std::vector<std::string> ajsFassungen(const Regelwerk &regeln, const Turnier &t, int ri);
// Wie oben für Runde `ri` (Rundentyp nach ajsRundentypImTurnier).
AjsGeltungspruefung ajsVorgesehen(const Regelwerk &regeln, const Turnier &t, int ri);
// Prüfung beim Anlegen (2026-12-20): Sieht die Fassung AJS für Turnierform und
// Startgruppe vor (auch nach Ermessen) und ist die Zahl der Wertungsrichter des
// Turniers nicht AJS-tauglich (ajs.wertungsrichter), ein Warntext; sonst leer.
std::string ajsWertungsrichterHinweis(const Regelwerk &regeln, const Turnier &t);

// --- Festlegung der Runde ------------------------------------------------
// Vorbelegung beim Anlegen: Turnierform, Startgruppe und Rundentyp laut Regelwerk.
void belegeAjsVor(Turnier &t, int ri, const Regelwerk &regeln);
// Stellt die Runde `ri` auf AJS um (Kopie des AJS-Blocks, Tanzarten, Gruppen
// abwechselnd vorgeschlagen, Toleranz = Vorgabe der Fassung oder offen).
// Nur, solange keine Wertungen erfasst sind. false mit Grund in `fehler`.
// `fassung`: eine aus ajsFassungen; wechselt auch zwischen zwei AJS-Fassungen. Leer = Vorgabe.
bool stelleRundeAufAjsUm(Turnier &t, int ri, const Regelwerk &regeln, std::string *fehler = nullptr, const std::string &fassung = {});
// Zurück auf Kreuze/Skating (nur ohne AJS-Wertungen).
// `zugelassen`: Der Ablauf erlaubt es auch bei eigenem AJS-Block (geprüft in
// stelleRundeAufWertungUm, kern/engine.h).
bool stelleRundeAufKreuzeUm(Turnier &t, int ri, std::string *fehler = nullptr, bool zugelassen = false);
// Vorschlag: WR abwechselnd auf die Gruppen verteilen (A, B, A, B …).
std::vector<std::vector<int>> schlageAjsGruppenVor(const std::vector<int> &wertungsrichterIds, int gruppen);
// Gruppen nach einem Wechsel des Wertungsgerichts von `alt` zu `neu`: Ein Ersatz
// übernimmt den Platz; passen die Gruppen dann nicht mehr, ein neuer Vorschlag.
std::vector<std::vector<int>> ajsGruppenImGericht(const std::vector<std::vector<int>> &gruppen, const std::vector<int> &alt,
                                                  const std::vector<int> &neu);
// Blockierende Mängel der Festlegung (Toleranz, Gruppen, WR-Zahl); leer = in Ordnung.
std::vector<std::string> pruefeAjsFestlegung(const Turnier &t, const Runde &r);
bool istAjsRunde(const Runde &r);
AjsTanzart ajsTanzart(const Runde &r, int tanz);
// Als „Solo“ auszuweisen? Nicht bei Vorträgen, die immer zwei Werte haben.
bool istAjsSolotanz(const Runde &r, int tanz);
// Index der Gruppe eines WR in der Runde, -1 = keiner Gruppe zugeordnet.
int ajsGruppeVon(const AjsRunde &a, int wertungsrichterId);
// Komponenten, die die Gruppe wertet, als Text ("TQ + PS").
std::string ajsKomponentenDerGruppe(const AjsRegeln &regeln, int gruppe, AjsTanzart art);

// --- Erfassung -----------------------------------------------------------
const AjsEintrag *ajsWertung(const AjsRunde &a, int tanz, int startnummer, int wertungsrichterId);
void setzeAjsWertung(AjsRunde &a, int tanz, int startnummer, int wertungsrichterId, int wert1, int wert2 = -1);
// Der Abzug der Chairperson ist überall ausgeblendet (Vorgabe vom 2027-01-01): Kein Regelwerk und keine Zertifizierung
// kennt ihn, nur die Schnittstelle der WDSF (`reduction`). Rechnung, Datei und Schnittstelle können ihn weiter.
inline constexpr bool kAjsAbzugSichtbar = false;
int ajsAbzug(const AjsRunde &a, int tanz, int startnummer);
void setzeAjsWerte(AjsRunde &a, int tanz, int startnummer, int wertungsrichterId, const std::vector<int> &werte);
// Wert der Spalte 0 bis 3, -1 = offen (auch ohne Eintrag).
int ajsWert(const AjsEintrag *e, int spalte);
void setzeAjsAbzug(AjsRunde &a, int tanz, int startnummer, int tausendstel, const std::string &grund = {});
void setzeAjsAusgefallen(AjsRunde &a, int wertungsrichterId, bool ausgefallen);
bool ajsAusgefallen(const AjsRunde &a, int wertungsrichterId);
// Stand eines Zettels (Wertungsrichter und Tanz), gezählt in Werten wie bei der
// Auswertung: Solotanz zwei je Paar, ausgefallene Paare ab ihrem Tanz keine.
// soll 0: nichts zu werten (Wertungsrichter ausgefallen oder ohne Gruppe, alle Paare ausgefallen).
struct AjsZettelstand {
    int ist = 0, soll = 0;
    bool vollstaendig() const { return ist >= soll; }
};
AjsZettelstand ajsZettelstand(const Turnier &t, const Runde &r, int wertungsrichterId, int tanz);
// Zettel der Runde (je Wertungsrichter und Tanz einer): vollständige und verlangte.
AjsZettelstand ajsZettelstandDerRunde(const Turnier &t, const Runde &r);
// Wertungen, die während einer Bearbeitung von `ziel` (begonnen mit dem Stand
// `beginn`) in `aktuell` dazukamen oder sich änderten (Digi-Bögen), nach `ziel`
// übernehmen. Was in `ziel` selbst geändert wurde, bleibt.
void uebernehmeAjsWertungen(AjsRunde &ziel, const AjsRunde &beginn, const AjsRunde &aktuell);

// --- Auswertung ----------------------------------------------------------
struct AjsKomponentenergebnis {
    std::string kuerzel;
    std::vector<int> wertungsrichterIds;  // zuständige, nicht ausgefallene WR
    std::vector<int> werte;               // Hundertstel, gleiche Reihenfolge
    std::vector<bool> gestrichen;         // außerhalb des Fensters
    int median2 = 0;                      // Median in halben Hundertsteln (2 × Hundertstel)
    bool rueckfall = false;               // kein Wert im Fenster → Mittel aller
    int ergebnis = 0;                     // Tausendstel, gerundet; mit Skating das Mittel der Werte, nur zur Anzeige
    std::vector<int> stimmen;             // nur mit Skating: Kreuz (1/0) oder Platz je WR
};
struct AjsTanzergebnis {
    AjsTanzart art = AjsTanzart::Gruppe;
    std::vector<AjsKomponentenergebnis> komponenten;
    int abzug = 0;                        // Tausendstel
    int summe = 0;                        // Tausendstel, nach Abzug; mit Skating Kreuze des Tanzes (Finale: 0)
    double tanzplatz = 0;                 // nur Finale mit Skating, Regeln 5 bis 8
};
struct AjsPaarergebnis {
    int startnummer = 0;
    std::vector<AjsTanzergebnis> taenze;
    std::string klasse;                   // nur einstufung@1
    int buchstaben = 0, punktsumme = 0, redance = 0;   // nur buchstaben@1: Zahl der Buchstaben, Summe der Punkte (Hundertstel), Platz im Redance
    int gesamt = 0;                       // Tausendstel; mit Skating Kreuzsumme (Finale: 0)
    Platzbereich platz;
    Endplatz skating;                     // nur Finale mit Skating: Summe der Tanzplätze, Platz, Regel
    // Rückzug/Ausfall/Disqualifikation (Runde::ausfaelle, HB 1.22, 1.2/1.11):
    int gewertetBis = -1;                 // Tänze vor diesem Index zählen; -1 = alle
    bool letzter = false;                 // Rückzug vor der Runde oder disqualifiziert: letzter Platz der Runde
    bool disqualifiziert = false;
    bool nichtAngetreten = false;         // vor der Runde zurückgezogen: zählt nicht zu den Startern der Runde
};
// Womit gerechnet wurde: Punktsumme (AJS 3.0), Kreuze oder Plätze (mit Skating).
enum class AjsErgebnisart { Punkte, Kreuze, Plaetze };
struct AjsAuswertung {
    AjsErgebnisart art = AjsErgebnisart::Punkte;
    bool niedrigerBesser = false;         // Notensumme: die kleinste Summe liegt vorn
    bool vollstaendig = false;            // alle Wertungen da (oder WR ausgefallen)
    bool auswertbar = false;              // vollständig und ohne Fehler
    std::vector<std::string> fehler;      // blockierend
    std::vector<std::string> hinweise;    // Vermerke (ausgefallene WR, Rückfall …)
    std::vector<AjsPaarergebnis> paare;   // Reihenfolge wie die Startnummern
    std::vector<std::size_t> rangfolge;   // Indizes in `paare`, bester zuerst
};

// Reine Rechnung auf den Daten einer AJS-Runde (ohne Turnier).
// `ausfaelle` (Runde::ausfaelle, HB 1.22): ab `abTanz` werden keine Wertungen
// verlangt und keine gezählt (Tanzergebnis 0); abTanz 0 (Rückzug vor/zwischen
// den Runden) und Disqualifikation: letzter Platz der Runde (mehrere teilen ihn);
// Rückzug mitten in der Runde: Platz nach den bis dahin erhaltenen Punkten.
// `verlangt`: nur mit Skating, Kreuze je WR und Wert einer Auswahlrunde; -1 = Finale.
AjsAuswertung werteAjs(const AjsRunde &a, const std::vector<int> &startnummern, int anzahlTaenze,
                       const std::vector<Rundenausfall> &ausfaelle = {}, int verlangt = -1);
// Ergebnis des Paars in dieser Runde als Text: Gesamtpunkte oder Kreuzsumme, im
// Finale mit Skating leer (dort zählt nur der Platz).
std::string ajsErgebnisText(const AjsAuswertung &e, const AjsPaarergebnis &p);
// Ergebnis eines Tanzes als Text: Punkte, Kreuze oder Tanzplatz ("1,5"); leer, wenn der Tanz nicht gewertet ist.
std::string ajsTanzText(const AjsAuswertung &e, const AjsTanzergebnis &tanz);
// Wie oben für Runde `r` des Turniers (Tänze aus effektiveTaenze, Ausfälle der Runde).
AjsAuswertung werteAjsRunde(const Turnier &t, const Runde &r);
// Reihenfolge bei gleichem Rangschlüssel: Buchstaben, deren Zahl und Punktsumme (TAF E.1.6), Redance, Setzliste.
std::map<int, int> feinrangDerRunde(const Turnier &t, const Runde &r);
// Stand nach den ersten `taenze` Tänzen, nur mit den Paaren, deren Wertungen bis
// dahin vollständig sind (Kiss and Cry: der aktuelle Platz unter den schon
// gewerteten). `vollstaendig` = alle Paare der Runde sind dabei. Nicht
// `auswertbar`, solange kein Paar fertig ist oder die Festlegung Mängel hat.
AjsAuswertung ajsZwischenstand(const Turnier &t, const Runde &r, int taenze);
// Plätze nach den Punkten im Tanz `tanz` allein, je Startnummer, unter den Paaren aus ajsZwischenstand. Wer in dem
// Tanz keine Wertung hat oder als Letzter geführt wird, fehlt. Hat die Runde nur einen Tanz, gilt ihr Platz.
// Leer, wenn die Runde keine Punkte vergibt (Skating).
std::map<int, Platzbereich> ajsPlaetzeImTanz(const Turnier &t, const Runde &r, int tanz);

// Auswahl der Weiterkommenden: `anzahl` vom Turnierleiter vorgegeben. Stehen
// an der Grenze mehrere Paare gleich, kommen nach WDSF alle weiter (HB 3.11,
// Rules E.8.1.2, Annahme AJS-A2). Nur beim Schnitt ins Finale (`zumFinale`)
// darf die Chairperson stattdessen „keines“ wählen; dann beide Möglichkeiten.
struct AjsAuswahl {
    std::vector<int> sicher;              // Startnummern sicher weiter
    std::vector<int> grenzGleich;         // an der Grenze gleichstehend
    bool gleichstandAnGrenze = false;
    int mitAllen = 0;                     // Paarzahl, wenn alle Gleichstehenden weiterkommen
    int ohne = 0;                         // Paarzahl, wenn keiner von ihnen weiterkommt (nur zumFinale wählbar)
    int vorschlag = 0;                    // Vorgabe: mitAllen
    bool wahl = false;                    // Chairperson entscheidet (nur Schnitt ins Finale mit Gleichstand)
    std::string hinweis;
};
AjsAuswahl ajsWeiterkommende(const AjsAuswertung &e, int anzahl, bool zumFinale = false);
// Reicht der Gleichstand an der vorgegebenen Grenze (zuQualifizieren) bis zum letzten Paar? Nur dann scheidet niemand aus.
bool ajsAlleGleichstehend(const Runde &r, const AjsAuswertung &e, bool zumFinale);

// Legt nach der AJS-Runde `ri` die nächste Runde mit den besten `anzahl`
// Paaren an (anzahl = mitAllen; ohne nur beim Schnitt ins Finale).
// Die neue Runde ist wieder AJS (Fassung und Gruppen übernommen, Toleranz nach
// der Vorgabe des neuen Rundentyps). Ein zurückgezogenes Paar, das sich mit
// seinen Punkten qualifiziert, steht mit Rückzug vor der Runde in der neuen
// Runde (Letzter, niemand rückt nach, HB 1.22). false mit Grund in `fehler`.
// `option`: Phase, die die Turnierleitung bei einer Entscheidung des Ablaufs
// gewählt hat (nur über legeNaechsteRundeNachEntscheidungAn, kern/ablauf.h);
// leer und Entscheidung nötig = abgelehnt (keine stille Wahl, Schritt 8).
bool legeFolgerundeNachAjsAn(Turnier &t, int ri, int anzahl, Rundenart art, const Regelwerk &regeln,
                             std::string *fehler = nullptr, const std::string &option = {});

// Vermerk für Ausdrucke und Turnierbericht: Fassung, Verfahren, Toleranz,
// Gruppen, Ausfälle, Abzüge, Regelwerksfassung.
// `begruendungen` false: ohne die Freitexte zu Disqualifikation und Abzug. So stehen sie in allem, was aushängt oder an
// Wertungsrichter geht; die Gründe gehören in den Turnierbericht (additiv 2026-12-31).
std::vector<std::string> ajsVermerke(const Turnier &t, const Runde &r, const std::vector<Wertungsrichter> &richter, bool begruendungen = true);

} // namespace tz

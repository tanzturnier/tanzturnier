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
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"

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
std::string pruefeAjsWert(int hundertstel, const AjsRegeln &regeln);

// --- Geltung -------------------------------------------------------------
// Rundentyp aus der Paarzahl (Annahme AJS-A8): ≤ 6 "finale", ≤ 12 "halbfinale",
// ≤ 24 "viertelfinale", sonst "vorrunde"; Endrunde immer "finale".
std::string ajsRundentyp(int paare, bool endrunde);
// Rundentyp der Runde `ri` im Turnier (Annahme AJS-A8, erweitert 2026-12-20
// nach Chairperson's Handbook 4.2: höchstens 6 Paare je Heat, bei Gleichstand
// ausnahmsweise 7): in einer Folgerunde (ri > 0) gelten 25–28 Paare als
// Viertelfinale und 13–14 als Halbfinale, wenn die Geltung der Turnierform
// diesen Rundentyp enthält (Halbfinale nur, wenn sie kein Viertelfinale
// kennt oder die Runde davor höchstens 28 Paare hatte).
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
bool stelleRundeAufAjsUm(Turnier &t, int ri, const Regelwerk &regeln, std::string *fehler = nullptr);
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
int ajsAbzug(const AjsRunde &a, int tanz, int startnummer);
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
    int ergebnis = 0;                     // Tausendstel, gerundet
};
struct AjsTanzergebnis {
    AjsTanzart art = AjsTanzart::Gruppe;
    std::vector<AjsKomponentenergebnis> komponenten;
    int abzug = 0;                        // Tausendstel
    int summe = 0;                        // Tausendstel, nach Abzug
};
struct AjsPaarergebnis {
    int startnummer = 0;
    std::vector<AjsTanzergebnis> taenze;
    int gesamt = 0;                       // Tausendstel
    Platzbereich platz;
    // Rückzug/Ausfall/Disqualifikation (Runde::ausfaelle, HB 1.22, 1.2/1.11):
    int gewertetBis = -1;                 // Tänze vor diesem Index zählen; -1 = alle
    bool letzter = false;                 // Rückzug vor der Runde oder disqualifiziert: letzter Platz der Runde
    bool disqualifiziert = false;
};
struct AjsAuswertung {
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
AjsAuswertung werteAjs(const AjsRunde &a, const std::vector<int> &startnummern, int anzahlTaenze,
                       const std::vector<Rundenausfall> &ausfaelle = {});
// Wie oben für Runde `r` des Turniers (Tänze aus effektiveTaenze, Ausfälle der Runde).
AjsAuswertung werteAjsRunde(const Turnier &t, const Runde &r);
// Stand nach den ersten `taenze` Tänzen, nur mit den Paaren, deren Wertungen bis
// dahin vollständig sind (Kiss and Cry: der aktuelle Platz unter den schon
// gewerteten). `vollstaendig` = alle Paare der Runde sind dabei. Nicht
// `auswertbar`, solange kein Paar fertig ist oder die Festlegung Mängel hat.
AjsAuswertung ajsZwischenstand(const Turnier &t, const Runde &r, int taenze);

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
std::vector<std::string> ajsVermerke(const Turnier &t, const Runde &r, const std::vector<Wertungsrichter> &richter);

} // namespace tz

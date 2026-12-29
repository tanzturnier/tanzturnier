// Regel-Engine (Regel-Engine-Entwurf 2.8, Schritt 5, 2026-12-21; arc42 ADR-21).
//
// Führt einen Ablauf aus der Regeldatei (kern/ablaufdefinition.h) aus: Welche
// Phase kommt als Nächstes, mit welchem Feld (alle, gewählte, übrige), mit
// welchem Platzbereich, oder braucht es eine Entscheidung der Turnierleitung?
//
// Drei Ebenen:
//  1. Reine Graph-Auswertung (ersterSchritt/naechsterSchritt auf einer
//     Ablaufdefinition): Übergänge mit Bedingungen aus der festen Menge
//     (Entwurf 2.4), erster Treffer gilt, Ziel „entscheidung“ mit Optionen.
//     Kein Turnier, keine Bausteine; die Lage (Ausgang, Zahlen) kommt von außen.
//  2. Ausführbare Bausteine: Planung (Einstieg) und Auswahl (Ausgang, Gewählte,
//     Übrige) mit Kennung@Version. Einzel ist gekapselt (Entwurf 2.6):
//     einzel-tso-runden@1/wdsf-open-runden@1 und einzel-tso-schnitt@1 rufen die
//     heutigen Funktionen unverändert. Tests können eigene Bausteine anmelden.
//  3. Turnier-Anbindung: Ablauf des Turniers (Art, Turnierform), Sperre für
//     Abläufe, die nicht startbar sind oder die die Engine nicht ausführen kann
//     (kein Rückfall auf Einzel), nächster Schritt nach einer Runde, Phase neuer
//     Runden, Beispielrechnungen.
//
// Auflösung Turnier → Ablauf (ablaufDesTurniers):
//  - Regelwerk ohne Ablaufdaten (im Code gebaut, Platzhalter „fehlt“) oder
//    Schema 1 (implizit): Ablauf „einzel“ für jede Wettbewerbsart (Entwurf 2.6;
//    das ist die Bedeutung von Schema 1, kein Rückfall).
//  - Schema 2: Art genau nach Turnier::wettbewerbsart, dann ablaufFuer(turnierform).
//    Leerer Artname (Schritt 8): hat die Datei genau eine Art, diese; sonst die
//    Art „Einzel“ (kArtOhneAngabe), falls vorhanden; sonst gesperrt mit Grund.
//    Das ist der einzige Artname, den der Kern kennt: Bedeutung eines Turniers
//    ohne Art seit jeher, kein Rückfall. Unbekannte Art, kein Ablauf, Ablauf
//    nicht startbar oder nicht ausführbar: gesperrt mit Grund.
// Ohne Qt; der Kern fragt weiter nie nach Fassung oder Name der Wettbewerbsart.
#pragma once

#include "kern/ablaufdefinition.h"
#include "kern/modell.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tz {

struct Regelwerk;

// --- 1. Graph-Auswertung -----------------------------------------------------

enum class Schrittart {
    Phase,        // eine oder mehrere (parallele) Zielphasen
    Entscheidung, // die Turnierleitung (bzw. `durch`) wählt eine Option
    Ende,         // Platzierungsphase: nach ihr kommt keine Runde
    Fehler,       // kein Übergang trifft zu, Phase unbekannt, Baustein fehlt …
};

struct Schrittziel {
    std::string phase;          // Phasen-id
    std::string name;           // Anzeigename der Phase
    Phasentyp typ = Phasentyp::Auswahl;
    std::string feld;           // "alle", "gewaehlte", "uebrige"
    Platzvorgabe plaetze;       // nur Platzierung (Phase::plaetzeAb / anschliessendAn)
    // Platzbereich, wenn die Feldgröße bekannt ist (0 = unbekannt). „ab“: ab
    // bis ab+n−1; „anschliessendAn“ eine Phase desselben Schritts: direkt danach.
    int platzVon = 0;
    int platzBis = 0;
    std::vector<int> starter;   // Startnummern des Felds (nur Turnier-Anbindung)
};

struct Engineschritt {
    Schrittart art = Schrittart::Fehler;
    std::string phase;              // Phase, nach der entschieden wird (leer = Einstieg)
    std::string ausgang;            // Ausgang des Auswahl- bzw. Planungsbausteins
    std::vector<Schrittziel> ziele; // Schrittart::Phase
    std::optional<Bausteinbezug> uebrige; // Platzierung derer, die hier enden (Übergang)
    // Schrittart::Entscheidung:
    std::string durch;              // Rolle oder Schlüssel aus regeln.zustaendig
    std::vector<std::string> optionen;
    bool begruendungPflicht = false;
    // Ziel nach Wahl der Turnierleitung (Graphlage::wunsch) statt nach den
    // Bedingungen; vermerkt, nicht verboten (TSO D 4.5: Entscheidung des TL).
    bool abweichung = false;
    std::string fehler;             // Schrittart::Fehler
};

// Lage für die Bedingungen (Entwurf 2.4). -1 = unbekannt: eine Zahlbedingung
// auf einem unbekannten Wert trifft nicht zu.
struct Graphlage {
    std::string ausgang;
    int starter = -1;
    int gewaehlt = -1;
    int uebrige = -1;
    std::vector<std::pair<std::string, int>> getanzt; // Phase → Zahl der getanzten Runden (einschließlich der aktuellen)
    std::string turnierform;
    std::string wertung; // Wertung der gerade getanzten Runde (Name des Schemas)
    // Gewählte Option einer Entscheidung (Phasen-id). Gilt nur, wenn der
    // getroffene Übergang eine Entscheidung mit dieser Option ist.
    std::string option;
    // Typ der Zielphase nach Wahl der Turnierleitung (heute: Rundenart, die die
    // Oberfläche bzw. der Aufrufer wählt). Weicht das Ergebnis ab, gilt der
    // erste Übergang der Phase, dessen Ziel diesen Typ hat (auch eine Option
    // einer Entscheidung); `abweichung` ist dann gesetzt.
    std::optional<Phasentyp> wunsch;
};

bool bedingungTrifftZu(const Bedingung &b, const Graphlage &lage);
// Einstieg: `start` des Ablaufs, ohne `start` die erste Phase (Feld „alle“).
Engineschritt ersterSchritt(const Ablaufdefinition &a, const Graphlage &lage);
// Nach einer Runde der Phase `phase`: Platzierung → Ende, sonst `weiter`.
Engineschritt naechsterSchritt(const Ablaufdefinition &a, const std::string &phase, const Graphlage &lage);

// --- 2. Ausführbare Bausteine ------------------------------------------------

struct Einstiegslage {
    const Turnier *turnier = nullptr;
    const Regelwerk *regeln = nullptr;
    int paare = 0;     // Paare im Turnier (Tabelle; mit Sternchen einschließlich der gesetzten)
    int gesetzte = 0;  // davon nicht auf der Fläche (WDSF-Freilose, Sternchen)
    bool manuell = false; // manuelle Kreuzvorgabe (WDSF ohne Tabelle)
    const Bausteinbezug *bezug = nullptr;
};

struct Planungsbaustein {
    std::string kennung;
    // Ausgang des Einstiegs (Bedingung „ausgang“ in `start`), z. B. "vorrunde",
    // "endrunde"; leer = kein Einstieg möglich: ersterSchritt meldet einen
    // Fehler statt dem „sonst“-Zweig zu folgen (Review-Fund 4).
    std::string (*einstieg)(const Einstiegslage &) = nullptr;
};

struct Auswahllage {
    const Turnier *turnier = nullptr;
    const Regelwerk *regeln = nullptr;
    int runde = -1;    // Index in Turnier::runden
    int paare = 0;     // gewählte Zahl der Weiterkommenden; 0 = noch nicht gewählt (Vorschlag)
    const Phase *phase = nullptr;
    const Bausteinbezug *bezug = nullptr;
};

struct Auswahl {
    std::string ausgang;          // benannter Ausgang; leer = keiner
    std::vector<int> gewaehlte;   // Startnummern (aufsteigend), leer = unbekannt
    std::vector<int> uebrige;     // Starter der Runde, die nicht gewählt sind
    std::string fehler;           // nicht auswählbar (blockierend)
};

struct Auswahlbaustein {
    std::string kennung;
    Auswahl (*waehle)(const Auswahllage &) = nullptr;
};

const Planungsbaustein *findePlanungsbaustein(const std::string &kennung);
const Auswahlbaustein *findeAuswahlbaustein(const std::string &kennung);
// Für Tests: meldet einen Baustein im Katalog (kern/ablaufdefinition.h) und zur
// Ausführung an. Gleiche Kennung ersetzt die Ausführung, nicht den Katalogeintrag.
void meldeBausteinAn(const Bausteinbeschreibung &b, const Planungsbaustein &p);
void meldeBausteinAn(const Bausteinbeschreibung &b, const Auswahlbaustein &a);

// --- 3. Turnier-Anbindung ----------------------------------------------------

// Wettbewerbsart eines Turniers ohne Artangabe in einer Datei mit mehreren Arten.
inline constexpr const char *kArtOhneAngabe = "Einzel";

struct Ablaufbezug {
    std::shared_ptr<const Ablaufdaten> daten;
    const Artablauf *art = nullptr;          // nullptr: implizit ohne Angaben zur Art
    const Ablaufdefinition *ablauf = nullptr;
    // Rundenführung des Einzels: Schema 1, ohne Ablaufdaten oder ein Ablauf der
    // Datei mit „fuehrung“: „einzel“ (Ablaufdefinition::einzelfuehrung).
    bool implizit = false;
    // Leer = startbar und von der Engine ausführbar. Sonst Feldpfad: Grund.
    std::vector<std::string> sperrgruende;
    bool ausfuehrbar() const { return ablauf && sperrgruende.empty(); }
};

// `pruefen` = false: ohne nichtAusfuehrbar (nur Nachschlagen der Phase; billiger,
// Sperrgründe sind dann unvollständig).
Ablaufbezug ablaufDesTurniers(const Turnier &t, const Regelwerk &regeln, bool pruefen = true);
// Gründe, warum die Engine einen startbaren Ablauf nicht ausführen kann
// (Baustein ohne Ausführung, Wertung mit anderer Erfassung oder Auswertung als
// der geführte Ablauf anlegt, Kreuzvorgabe außer „tabelle“, Planungsfolgen).
// Dazu gelesene, aber nicht ausgeführte Angaben, die vom Kernverhalten
// abweichen (Review-Fund 1): Wertungsschema rang, bekanntgabe, sonderfaelle,
// jeBegegnung, gleichstand; Phase bekanntgabe, ausgeschiedene,
// Startfolge-Parameter; stichrunde passend zu regeln.verfahren.stichrunde
// (daher `regeln`). Fehlt eine Angabe, gilt das Kernverhalten; nur
// `sonderfaelle` heißt fehlend „keine“. Jeder Grund nennt den Feldpfad.
std::vector<std::string> nichtAusfuehrbar(const Ablaufdaten &d, const Ablaufdefinition &a, const Regelwerk &regeln);
// Geltung der absoluten Wertung (regeln.ajs.geltung, ohne Ermessen), die für alle Turnierformen
// dieses Ablaufs gilt; mit `runde` nur, wenn sie diesen Rundentyp nennt. Gilt der Ablauf auch für
// nicht genannte Turnierformen oder gibt es keine solche Geltung: nullptr.
const AjsGeltung *ajsGeltungDesAblaufs(const Ablaufdaten &d, const Ablaufdefinition &a, const Regelwerk &regeln,
                                       const std::string &runde = {});
// Leer = das Turnier kann nach seinem Ablauf beginnen; sonst eine Meldung mit
// den Sperrgründen (für weiterHindernis und legeErsteRundeAn).
std::string ablaufsperre(const Turnier &t, const Regelwerk &regeln);

// Bezeichnung der Starter (Schritt 8, Entwurf 5.3): `bezeichnungen` der
// Wettbewerbsart des Turniers (Schema 2), sonst „Paar“/„Paare“ wie bisher
// (Schema 1, implizit, ohne Angabe, Art nicht auflösbar). Gleich „Paar/Paare“
// gilt als Standard: Ausgaben bleiben dann unverändert (bytegleich).
struct Starterbezeichnung {
    std::string einzahl = "Paar";
    std::string mehrzahl = "Paare";
    std::string einzahlEnglisch;  // leer = deutsches Wort
    std::string mehrzahlEnglisch;
    // Fundstellen der Art statt der festen „F I …“ (Wettbewerbsart::fundstellenErsatz).
    std::vector<std::pair<std::string, std::string>> fundstellenErsatz;
    // Nur „Paare/Paaren“ ersetzen: für fertige Sätze des Kerns, in denen die
    // Einzahl mit Artikel stehen kann („das Paar“).
    bool nurMehrzahl = false;
    // Turnier des TAF: feste Sätze verlieren die Fundstellen der TSO, „Turnierleiter“ heißt „Supervisor“.
    bool taf = false;
    bool eigeneWoerter() const { return einzahl != "Paar" || mehrzahl != "Paare" || !fundstellenErsatz.empty(); }
    bool standard() const { return !eigeneWoerter() && !taf; }
};
// Aus der Regeldatei; Formationen heißen auch dann so, wenn die Fassung sie nicht kennt.
Starterbezeichnung starterbezeichnung(const Turnier &t, const Regelwerk &regeln);
// Zentrale Ersetzung in festen Texten (Druck, HTML, Monitor, App): ganze Wörter
// „Paar“, „Paares“ → Einzahl, „Paare“, „Paaren“ → Mehrzahl; englisch „couple“,
// „Couple“, „couples“, „Couples“ → englische Bezeichnung (Großschreibung wie
// im Text; ohne englische Angabe das deutsche Wort). Teile zusammengesetzter
// Wörter („Tanzpaar“, „Paarlauf“) und „paar“ klein bleiben. Bei Standard
// unverändert. Grenze: Artikel und Genus passen sich nicht an („ein Paar“ →
// „ein Formation“); Texte mit Artikel brauchen eigene Fassungen.
// Zuvor treten die Fundstellen der Art an die Stelle der festen (fundstellenErsatz).
std::string mitStarterbezeichnung(const std::string &text, const Starterbezeichnung &b, bool englisch);
// Satz ohne Fundstellen der TSO und mit „Supervisor“ (Starterbezeichnung::taf). Klammern
// mit einem Platzhalter (%1) bleiben stehen, sonst passten die Werte nicht mehr.
std::string ohneTso(const std::string &text);
std::string mitFundstellen(const std::string &text, const std::vector<std::pair<std::string, std::string>> &ersatz);

// Phase der Runde im Ablauf: Runde::phase, sonst die Ableitung (phaseDerRunde).
// Implizit kennt „einzel“ keine Hoffnungsrunde: sie gilt als „zwischenrunde“.
std::string phaseImAblauf(const Turnier &t, int rundenIndex, const Ablaufbezug &b);

// Die Phase, wie sie mit der Wertung der Runde läuft: die Vorgabe oder die
// Alternative, deren Erfassung zur Runde passt (in einer Phase hat jede zulässige
// Wertung eine andere Erfassung, nichtAusfuehrbar). Der Verweis gilt so lange wie `p`.
const Phase &phaseMitWertung(const Phase &p, const Ablaufdaten &d, const Runde &r);

// Zulässige Wertungen einer Runde aus dem Ablauf, Vorgabe zuerst (2026-12-27).
struct Wertungsangebot {
    std::string name;       // Schlüssel in „wertungen“
    std::string erfassung;  // "kreuze", "plaetze", "ajsWerte"
    std::string auswertung; // Bausteinkennung
};
std::vector<Wertungsangebot> zulaessigeWertungen(const Turnier &t, int ri, const Regelwerk &regeln);
// Wertung, mit der die Runde läuft (Name des Schemas); leer = Phase unbekannt.
std::string wertungDerRunde(const Turnier &t, int ri, const Regelwerk &regeln);
// Stellt die Runde auf eine andere zulässige Wertung um, solange nichts erfasst ist.
// Im eigenen Ablauf folgen Kreuzvorgabe, WR-Gruppen und Rechenbaustein der Wertung.
bool stelleRundeAufWertungUm(Turnier &t, int ri, const std::string &wertung, const Regelwerk &regeln,
                             std::string *fehler = nullptr);

struct Einstiegsangaben {
    int paare = 0;
    int gesetzte = 0;
    bool manuell = false;
    std::string option; // gewählte Phase, wenn der Einstieg eine Entscheidung verlangt
};
// Einstieg des Turniers: Ausgang des Planungsbausteins, dann `start`.
Engineschritt ersterSchritt(const Turnier &t, const Regelwerk &regeln, const Einstiegsangaben &e);

struct Schrittanfrage {
    int runde = -1;     // Runde, nach der es weitergeht
    int paare = 0;      // gewählte Zahl der Weiterkommenden; 0 = Vorschlag des Bausteins
    std::optional<Phasentyp> wunsch; // Typ der Zielphase nach Wahl des Aufrufers
    std::string option; // gewählte Option einer Entscheidung
};
// Nächster Schritt nach Runde `a.runde`: Auswahlbaustein der Phase (Ausgang,
// Gewählte, Übrige), dann `weiter`. Ziele mit Startnummern und Platzbereich.
Engineschritt naechsterSchritt(const Turnier &t, const Regelwerk &regeln, const Schrittanfrage &a);
// Nach der letzten Runde mit ihrem gewählten Schnitt (Runde::schnitt).
Engineschritt naechsterSchritt(const Turnier &t, const Regelwerk &regeln);

// Setzt Phase, Phasentyp, Platzvorgabe und Feldherkunft einer neuen Runde aus
// dem Ziel. `ausRunde` < 0: erste Runde (keine Feldherkunft).
void setzePhase(Runde &r, const Schrittziel &z, int ausRunde);
// Angaben des Ablaufs, die an der Runde stehen (Schema 2, kern/formation.h):
// Anzeigename der Phase, Rechenbaustein, Einzelvortrag (Startfolge
// folge-gelost-je-runde@1), WR-Gruppen (noch ungelost) und die Gruppe für den
// Gleichstand. Beim impliziten Ablauf unverändert leer. Nach setzePhase aufrufen.
// `wertung`: Name einer zulässigen Wertung der Phase, leer = Vorgabe.
void setzeRundenangaben(Runde &r, const Turnier &t, const Regelwerk &regeln, const std::string &wertung = {});
// Tänze einer Phase („taenze“, „taenzeImWechsel“) bei ihrer `wiederholung`-ten Runde (ab 0), beschränkt auf die
// Tänze des Turniers. Leer = alle Tänze des Turniers, wie Runde::taenze.
std::vector<std::string> taenzeDerPhase(const Turnier &t, const Phase &p, int wiederholung);
// Dasselbe für die Runde mit dem Index `ri` (auch noch nicht angelegt) in der Phase `phase`.
std::vector<std::string> taenzeImAblauf(const Turnier &t, int ri, const std::string &phase, const Regelwerk &regeln);
// Kriterien („kriterien“ des Wertungsschemas) der Endrunde bzw. der Phase einer Runde; leer = keine.
std::vector<Wertungskriterium> wertungskriterien(const Turnier &t, const Runde &r, const Regelwerk &regeln);
// Musik einer Runde: „Slow 80–110, Quick 110–136 Schläge/min, je 1:30“; leer ohne Angaben in der Regeldatei.
std::string musikangabe(const Turnier &t, const Runde &r, const Regelwerk &regeln);
// Mindestzahl der Starter einer Phase (mindestStarter, ohne Angabe 2).
int mindestStarter(const Phase &p);
// Hält den Bausteinschnappschuss der fertig angelegten Runde `ri` fest
// (schnappschussAusRegelwerk, kern/phasenstand.h, mit `abgeleitet = false`).
// Nach belegeAjsVor aufrufen: die Auswertung folgt der Erfassung der Runde.
void halteSchnappschussFest(Turnier &t, int ri, const Regelwerk &regeln);
// Rücknahme: Die Runde ist wieder offen (spätere Runden gelöscht) oder ihre
// Vorgabe bzw. ihr Starterfeld hat sich geändert. Phase, Phasentyp und
// Schnappschuss werden geleert und gelten wieder als abgeleitet (Schritt 6:
// leer = phaseDerRunde/phasentypDerRunde, Format 3 schreibt sie nicht).
// Platzvorgabe und Feldherkunft bleiben (sie hängen nicht an der Vorgabe).
void gibPhaseFrei(Runde &r);
// Rücknahme nach Vorgabe (spätere Runden gelöscht, Schritt 8): true, wenn die
// Phase der Runde `ri` vom Ablauf einer Schema-2-Datei gesetzt wurde (Phase
// vorhanden, Schnappschuss festgehalten, nicht abgeleitet). Dann bleibt sie;
// der implizite Ablauf (Schema 1) leitet wie bisher neu ab.
bool phaseVomAblaufGesetzt(const Turnier &t, int ri, const Regelwerk &regeln);

// Führt die Beispielrechnungen der startbaren Abläufe aus (Entwurf 4.5):
// legt die Runden über den geführten Ablauf an (legeErsteRundeAn,
// legeNaechsteRundeAn), trägt die Wertungen ein und vergleicht Folge, Felder
// und Plätze. Rückgabe: Abweichungen mit Feldpfad (leer = alle stimmen).
// Abläufe, die nicht startbar sind, werden übersprungen.
std::vector<Ablaufmeldung> fuehreBeispieleAus(const Regelwerk &regeln);

} // namespace tz

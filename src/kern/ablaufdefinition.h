// Ablaufdefinitionen der Regeldatei (Regel-Engine-Entwurf 2.2–2.6, Schritt 4,
// 2026-12-21; arc42 ADR-21).
//
// Was hier steht, sind Daten: Wertungsschemata, Abläufe aus Phasen mit
// Übergängen, Angaben je Wettbewerbsart und Beispielrechnungen. Gerechnet wird
// in Bausteinen mit Kennung@Version (Auswertung: kern/verfahren.h; Planung,
// Auswahl, Platzierung, Startfolge und Gleichstand: Bausteinkatalog unten). Die
// Engine, die einen Ablauf ausführt, ist kern/engine.h (Schritt 5); Einzel läuft
// dort über die gekapselten Bausteine wie bisher.
//
// Herkunft:
//  - Schema 2: aus der Regeldatei (Lesen in src/daten/regelwerkdatei.cpp).
//  - Schema 1: implizit (`impliziteAblaufdaten`): Ablauf „einzel“ aus den
//    gekapselten Einzel-Bausteinen (Entwurf 2.6). Die Datei bleibt unverändert,
//    ihre Prüfsumme auch.
//
// Prüfung (`pruefeAblaufdaten`): Verweise, Bausteinkatalog, Facetten,
// Bedingungen, Graph (Start, Ziele, Erreichbarkeit, Ende, Kreise, Platzbereiche),
// `bausteine.erfordert`, Status „offen“ und Beispielrechnungen (nur Form;
// ausgeführt werden sie mit fuehreBeispieleAus in kern/engine.h). Jede Meldung
// nennt den Feldpfad.
// Ohne Qt; der Kern fragt weiter nie nach Fassung oder Name der Wettbewerbsart.
#pragma once

#include <algorithm>
#include "kern/ajsregeln.h"

#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tz {

struct Regelwerk;

// --- Bausteinkatalog ---------------------------------------------------------

// Facette, für die ein Baustein rechnet (Entwurf 2.1/2.5).
enum class Facette { Auswertung, Planung, Auswahl, Platzierung, Startfolge, Gleichstand };
const char *facettenName(Facette f); // "Auswertung", …

// Parameter eines Bausteins (Entwurf 2.5: „Jeder Baustein beschreibt im Code
// seine Parameter (Name, Typ, Bereich). Der Lader prüft dagegen.“).
enum class Parametertyp {
    Zahl,        // ganze Zahl in [min, max]
    Text,        // einer der Werte in `erlaubt`
    ZahlOderText,// ganze Zahl in [min, max] oder einer der Werte in `erlaubt`
    Bruch,       // [zaehler, nenner], 0 < zaehler ≤ nenner
    Liste,       // Liste; Inhalt prüft der Baustein (z. B. rundentabelle@1)
};

struct Parameterregel {
    std::string name;
    Parametertyp typ = Parametertyp::Zahl;
    int min = 0;
    int max = 0;
    std::vector<std::string> erlaubt;
};

struct Bausteinbeschreibung {
    std::string kennung;  // "einzel-tso-schnitt@1"
    Facette facette = Facette::Auswertung;
    // true: in diesem Programmstand vorhanden (Auswertung: findeAuswertung,
    // sonst gekapselte Funktionen laut Entwurf 2.5). false: im Entwurf
    // vorgesehen, aber noch nicht gebaut – nur unter „status: offen“ zulässig.
    bool umgesetzt = false;
    std::string herkunft; // Herkunft im Code bzw. „neu“ (Bericht, Meldungen)
    std::vector<Parameterregel> parameter;
    // Benannte Ausgänge, die der Baustein liefert (Bedingung `ausgang`, 2.4).
    // Leer = keine (Bedingung `ausgang` dann unzulässig).
    std::vector<std::string> ausgaenge;
};

// std::deque: Zeiger aus findeBaustein bleiben gültig, auch wenn ein Test den
// Katalog ergänzt (Review-Fund 10).
// Kennungen, nach denen der Kern selbst fragt (kern/formation.h, kern/engine.cpp).
inline constexpr const char *kKreuzmehrheit = "kreuzmehrheit@1";
inline constexpr const char *kAufsteiger = "aufsteiger@1"; // Auswahl der Hoffnungsrunde (Phase::hoffnungsrunde)
inline constexpr const char *kPunkteschnitt = "punkteschnitt@1";
inline constexpr const char *kFolgeJeRunde = "folge-gelost-je-runde@1";
inline constexpr const char *kFolgeAufAb = "folge-auf-absteigend@1"; // JMC, TSO I 17.2, 60.4.1
inline constexpr const char *kKreuzschnitt = "kreuzschnitt@1";       // JMC Solo/Duo, TSO I 60.5
inline constexpr const char *kZielzahl = "zielzahl@1";              // feste Zahl der Weiterkommenden, auch aus mehreren Runden (Diamond Cup, TSO F I 4.12.3)
inline constexpr const char *kRundenstaerke = "rundenstaerke@1";     // angestrebte Rundenstärken mit Spielraum (TAF L.3.2 a)
inline constexpr const char *kBegegnung = "begegnung@1"; // K.-o.: je Paarung kommt weiter, wer die Majorität aller WR hat (TAF E.1.7.4)
inline constexpr const char *kSetzliste = "setzliste@1"; // Startfolge: Paarungen nach Setzliste bzw. Turnierbaum
inline constexpr const char *kUntereWr = "untere-wr@1";
// Parameter von rundenstaerke@1: angestrebte Größe der nächsten Runde und ihr Spielraum, aufsteigend.
struct Rundenstaerke {
    int ziel = 0, mindestens = 0, hoechstens = 0;
};
struct Bausteinbezug;
std::vector<Rundenstaerke> rundenstaerken(const Bausteinbezug &b); // leer = fehlt oder falsch aufgebaut
int endrundengroesse(const Bausteinbezug &b);                      // Parameter „endrunde“, 0 = fehlt
const std::deque<Bausteinbeschreibung> &bausteinkatalog();
// Genau diese Kennung, sonst nullptr (kein Rückfall, keine Ergänzung der Version).
const Bausteinbeschreibung *findeBaustein(const std::string &kennung);
// Nur für Tests (über meldeBausteinAn in kern/engine.h): ergänzt den Katalog um
// einen Baustein, den es nur im Test gibt. Vorhandene Kennung: keine Änderung.
// Zeiger aus findeBaustein bleiben gültig (Anfügen an eine std::deque).
void ergaenzeBausteinkatalog(const Bausteinbeschreibung &b);

// --- Bausteine in der Datei --------------------------------------------------

// Verweis auf einen Baustein: Kennung, Parameter, Status. In der Datei als Text
// („kreuzsumme@1“) oder Objekt ({"baustein", "parameter", "status", "durch",
// "einheit", …}). Ein Objekt nur mit "status": "offen" ist ein offener Wert
// ohne Baustein (kennung leer).
struct Bausteinbezug {
    std::string kennung;
    // Name → kanonisches JSON des Werts (der Kern parst es erst in der Engine).
    std::vector<std::pair<std::string, std::string>> parameter;
    std::vector<std::string> offeneParameter; // Parameter mit "status": "offen"
    bool offen = false;   // "status": "offen" am Verweis selbst
    std::string durch;    // Rolle oder Schlüssel aus regeln.zustaendig (optional)
    std::string einheit;  // z. B. Startfolge je "mannschaft" (optional)
    std::string kommentar;
    std::vector<std::string> fundstellen;
};

// --- Bedingungen und Übergänge (Entwurf 2.4) ---------------------------------

// Zahl mit {ab}, {bis}, {gleich}; -1 = nicht angegeben.
struct Zahlbedingung {
    int ab = -1;
    int bis = -1;
    int gleich = -1;
    bool gesetzt() const { return ab >= 0 || bis >= 0 || gleich >= 0; }
};

struct Bedingung {
    bool sonst = false;                     // {"sonst": true}
    std::string ausgang;                    // Name aus dem Auswahl- bzw. Planungsbaustein
    Zahlbedingung starter, gewaehlt, uebrige;
    std::string getanztPhase;               // getanzt: {phase, ab|bis}
    Zahlbedingung getanzt;
    std::vector<std::string> turnierformen; // Kürzel
    // Wertung, mit der die Runde getanzt wurde (Name aus der Phase, 2026-12-27).
    // Nur nach einer Runde, nicht beim Einstieg.
    std::vector<std::string> wertungen;
};

struct Ziel {
    std::string ziel;                 // Phasen-id oder "entscheidung"
    std::string feld;                 // "alle", "gewaehlte", "uebrige" (nicht bei entscheidung)
    // Nur bei ziel == "entscheidung":
    std::string durch;                // Rolle oder Schlüssel aus regeln.zustaendig
    std::vector<std::string> optionen;// Phasen, zwischen denen entschieden wird (Kanten im Graphen)
    bool begruendungPflicht = false;
};

inline constexpr const char *kZielEntscheidung = "entscheidung";

struct Uebergang {
    Bedingung wenn;
    std::vector<Ziel> ziele;
    std::optional<Bausteinbezug> uebrige; // Platz derer, die hier enden (Facette Platzierung)
    std::string kommentar;
};

// --- Phase (Entwurf 2.3) -----------------------------------------------------

enum class Phasentyp { Sichtung, Auswahl, Platzierung };
const char *phasentypName(Phasentyp t); // "sichtung", "auswahl", "platzierung"

struct Kreuzvorgabe {
    std::string art;          // "" (keine), "tabelle", "anteil", "fest", "stufen"
    int zaehler = 0;          // anteil
    int nenner = 0;
    std::string rundung;      // anteil: "ab", "auf", "kaufmaennisch"; leer = nicht angegeben
    bool rundungOffen = false;
    int hoechstens = 0;       // anteil: 0 = ohne
    int fest = 0;             // fest
    // stufen (additiv 2026-12-26): {bis Starterzahl, Kreuze}, aufsteigend; bis 0 = darüber hinaus.
    std::vector<std::pair<int, int>> stufen;
    bool haelfteregel = true; // stufen: nie weniger als die Hälfte des Felds (I 60.5.1); „haelfteregel“: false = genau die Stufe
    std::vector<std::pair<std::string, int>> jeForm; // Turnierform → feste Kreuzvorgabe
    bool offen = false;
};

struct Phase {
    std::string id;
    std::string name;
    Phasentyp typ = Phasentyp::Auswahl;
    std::string wertung;      // Name eines Wertungsschemas (nicht bei sichtung); Vorgabe
    // Weitere zulässige Wertungen („weitereWertungen“, 2026-12-27): je Eintrag die
    // Phase, wie sie mit dieser Wertung läuft (`wertung`, gegebenenfalls eigene
    // `auswahl` und `kreuzvorgabe`, sonst gleich). Nachschlagen: phaseMitWertung.
    std::vector<Phase> alternativen;
    std::string bekanntgabe;  // überschreibt die des Wertungsschemas (optional)
    bool wiederholbar = false;
    int hoechstens = 0;       // Höchstzahl der Wiederholungen (wiederholbar)
    bool hoechstensAusRegeln = false; // "hoechstens": "ausRegeln" (regeln.runden.zwischenrundenHoechstens)
    std::optional<Bausteinbezug> startfolge;
    Kreuzvorgabe kreuzvorgabe;
    std::optional<Bausteinbezug> auswahl;
    std::vector<Uebergang> weiter;
    // Phase der Hoffnungsrunde, die die Turnierleitung nach dieser Auswahl einschieben KANN („hoffnungsrunde“,
    // 2026-12-29); leer = keine. Ihr Feld sind die Übrigen, danach tanzen direkt Qualifizierte und Aufsteiger zusammen.
    std::string hoffnungsrunde;
    // Kleines und Großes Finale („finalaufteilung“, 2026-12-29): nach dieser Auswahl KANN die Turnierleitung alle übrigen
    // Starter auf zwei Platzierungsphasen verteilen. Niemand scheidet aus; der Sieger des Kleinen Finales tanzt im
    // Großen als Letzter noch einmal mit („+1“). `grosses`: {Starter der Runde, davon direkt im Großen Finale}.
    struct Finalaufteilung {
        std::string kleinesFinale, grossesFinale; // Phasen; leer = nicht vorgesehen
        std::vector<std::pair<int, int>> grosses;
        bool vorgesehen() const { return !kleinesFinale.empty(); }
    };
    Finalaufteilung finalaufteilung;
    // Tänze dieser Phase (additiv 2026-12-29): „taenze“ immer dieselben (ein Eintrag), „taenzeImWechsel“ je
    // Wiederholung der nächste Eintrag, danach wieder der erste. Leer = alle Tänze des Turniers.
    std::vector<std::vector<std::string>> taenzeImWechsel;
    int tanzdauerVon = 0, tanzdauerBis = 0; // „tanzdauer“: Sekunden Musik je Tanz; 0 = nicht angegeben
    // Durchgänge („durchgaenge“, 2026-12-29): mehrere Auftritte in einer Runde mit einer gemeinsamen Wertung, etwa 0:30
    // alle zusammen, 1:00 in Gruppen, 0:30 alle (TAF E.3.8.4). `starter`: höchstens so viele zugleich, 0 = alle;
    // `kann`: nur auf Wunsch der Turnierleitung, zählt nicht zur Dauer. Die Rechnung ändert sich dadurch nicht.
    struct Durchgang {
        std::string name;
        int dauer = 0; // Sekunden
        int starter = 0;
        bool kann = false;
        std::vector<std::string> taenze; // leer = wie die Runde
    };
    std::vector<Durchgang> durchgaenge;
    int gruppengroesse() const; // kleinste Starterzahl der festen Durchgänge, 0 = keine Vorgabe
    int plaetzeAb = 0;            // platzierung: {"ab": n}
    std::string anschliessendAn;  // platzierung: {"anschliessendAn": "<phase>"}
    std::optional<Bausteinbezug> ausgeschiedene;
    int mindestStarter = 0;
    int hoechstensStarter = 0;
    bool offen = false;           // "status": "offen" an der Phase
    std::string kommentar;
    std::vector<std::string> fundstellen;
};

// Lässt an der fertig gelesenen Phase eine weitere Wertung zu. `auswahl` ersetzt den
// Auswahlbaustein samt Kreuzvorgabe; ohne ihn gelten die der Phase.
void lasseWertungZu(Phase &p, const std::string &wertung, const std::optional<Bausteinbezug> &auswahl = std::nullopt,
                    const Kreuzvorgabe &kreuzvorgabe = {});
// Die Phase und ihre Alternativen, Vorgabe zuerst.
std::vector<const Phase *> phasenvarianten(const Phase &p);

struct Stichrundenregel {
    // "platzEins", "" = nach Platzbereich; "meisterschaft" (F I 6.5.6: nur Gleichstand, Ergebnis bleibt),
    // "qualifikation" (I 17.8, 21.3: auch in der Endrunde und als Platzierungsrunde, Ergebnis ändert sich),
    // "relegation" (I 21.3, 24.5, 25.5: die gemeldeten Relegationsteilnehmer um `berechtigt` Startplätze, Ergebnis bleibt).
    // "siegerDisqualifiziert", "schnitt" (TAF L.3.5, K.6: Redance).
    std::string zweck;
    std::vector<std::string> turnierformen; // leer = alle
    std::vector<std::string> startgruppen;  // leer = alle (additiv 2026-12-29)
    int platzVon = 0;
    int platzBis = 0;
    bool wiederholen = false;               // "platzEins": endet sie gleich, folgt eine weitere (TAF L.3.3)
    std::vector<int> berechtigt;            // übliche Zahl berechtigter Plätze (I 11.2.4, 54.2.3), nur Vorschlag
    std::vector<std::string> fundstellen;   // additiv 2026-12-29
    Bausteinbezug baustein;                 // Facette Gleichstand
    std::string kommentar;
};

struct Pflichtschritt {
    std::string id;     // "stellprobe"
    std::string vor;    // "ersteRunde" oder Phasen-id
    std::string fehlen; // Folge bei Fehlen: "disqualifikation", "hinweis"
    std::string kommentar;
};

// Sonderfälle der Platzziffern (Entwurf 3.2).
struct Platzziffern {
    bool vorhanden = false;
    std::vector<std::string> turnierformen; // nur dort (G I 20.1: Ligaturniere); leer = alle (additiv 2026-12-29)
    int nichtAngetretenZuschlag = 0;
    std::string abbruch; // "letzterDerRunde"
    std::string dq;      // "letzterDesTurniers", "letzterDerRunde"
};

// Rangliste (Ligatabelle) über die Ligaturniere dieses Ablaufs (kern/ligatabelle.h, additiv 2026-12-27).
struct Ranglistenregel {
    bool vorhanden = false;
    int turniereVon = 0, turniereBis = 0;
    std::string gleichstand;      // "skating": Regeln 10 und 11, die Ligaturniere als Tänze
    std::string vorrundenwertung; // "kreuzvorgabe": Regel 11 mit Kreuzen Ausgeschiedener (I 23.1.3)
    int abstiegAbNichtAntritten = 0; // 0 = keine Regel
    std::string abstiegFundstelle;
    std::vector<std::string> fundstellen;
};

// Ein offener Ablaufwert auf Ebene des Ablaufs (z. B. "begegnungen").
struct OffenerPunkt {
    std::string feld;
    std::string kommentar;
};

struct Ablaufdefinition {
    std::string name;                      // Schlüssel in "ablaeufe"
    std::vector<Uebergang> start;          // Einstieg; leer = erste Phase bzw. Planung
    std::optional<Bausteinbezug> planung;  // Facette Planung
    // Phasenfolgen der Planung rundentabelle@1 (je Tabellenzeile `folge`), aus
    // planung.parameter.tabelle gelesen; Kanten und Einstiege im Graphen.
    std::vector<std::vector<std::string>> planungsfolgen;
    // Je Tabellenzeile (gleiche Reihenfolge wie planungsfolgen): Starterbereich
    // {von, bis} (bis 0 = unbegrenzt) und je Folgeglied die Zielgröße
    // `starter` (0 = ohne). Nur für die Anzeige (Ablaufplan, kern/ablaufplan.h).
    std::vector<std::pair<int, int>> planungsbereiche;
    std::vector<std::vector<int>> planungsstarter;
    std::optional<Bausteinbezug> wertungswahl; // Planung: Wertung je Runde (ajs-geltung@1)
    std::vector<Phase> phasen;
    std::vector<Stichrundenregel> stichrunde;
    Platzziffern platzziffern;
    Ranglistenregel rangliste;
    std::vector<Pflichtschritt> pflichtschritte;
    int pauseMinuten = -1;                 // pausen.zwischenRundenMinuten; -1 = regeln.pausen
    int pauseNachPflichtschritt = -1;      // pausen.nachStellprobeMinuten
    std::vector<OffenerPunkt> offenePunkte;
    bool offen = false;                    // "status": "offen" am Ablauf
    std::string kommentar;
    std::vector<std::string> fundstellen;
    // Ergebnis der Prüfung (pruefeAblaufdaten):
    bool startbar = false;
    std::vector<std::string> sperrgruende; // warum nicht startbar (Feldpfad: Grund)
    // Ablauf „einzel“ aus den Werten von regeln.runden (impliziteAblaufdaten),
    // auch in einer Schema-2-Datei für Arten ohne eigenen Ablauf.
    bool implizit = false;
    // „fuehrung“: „einzel“ (2026-12-27): Der Ablauf steht in der Datei, die Runden
    // führt der Kern wie im Einzel (Rundentabelle, Freilose, Sternchenpaare, freie
    // Wahl des Schnitts, keine Rückfrage). Beim impliziten Ablauf immer gesetzt.
    bool einzelfuehrung = false;

    const Phase *phase(const std::string &id) const
    {
        for (const auto &p : phasen)
            if (p.id == id)
                return &p;
        return nullptr;
    }
};

// --- Wertungsschema (Entwurf 2.2, 3.2–3.4) -----------------------------------

struct WrGruppen {
    std::vector<std::string> namen;
    std::vector<std::vector<std::string>> gebiete; // je Gruppe die Wertungsgebiete
    bool gleichGross = false;
    std::string losung; // "jeRunde", "einmal"
    bool offen = false;
};

struct AjsKomponentenvorgabe {
    std::string kuerzel;
    int gewicht = 1000; // Tausendstel
};

// AJS-Angaben eines Wertungsschemas (z. B. ShowDance, Entwurf 3.4).
struct AjsVorgabe {
    bool vorhanden = false;
    std::vector<AjsKomponentenvorgabe> komponenten;
    std::vector<std::string> gruppen;
    std::vector<int> wertungsrichter;
    int toleranz = 0;            // Hundertstel; 0 = nicht angegeben
    bool toleranzOffen = false;
    bool rundungOffen = false;
    // Vollständiger Block nur für diese Wertung („regeln“, Form wie regeln.ajs):
    // andere Komponenten, Geltung und Toleranzen als im Einzel (WDSF-Formation).
    AjsRegeln regeln;
};

// Wertungskriterium mit Höchstwert (TAF F.2.7), Gedächtnisstütze auf dem Papierzettel der Platzierungsrunde.
struct Wertungskriterium {
    std::string name;
    int hoechstwert = 0;
};

struct Wertungsschema {
    std::string name;                 // Schlüssel in "wertungen"
    std::string erfassung;            // "kreuze", "plaetze", "punkte", "ziffern", "ajsWerte"; leer bei offen
    bool erfassungOffen = false;
    int werteJeWr = 1;
    std::vector<int> werteInHalben;   // ziffern
    bool gleicheErlaubt = false;      // ziffern
    std::string einheit;              // "tanz", "vortrag"
    bool jeBegegnung = false;
    std::optional<Bausteinbezug> auswertung; // Facette Auswertung; offen ohne Kennung möglich
    std::string rang;                 // "hoeherBesser", "niedrigerBesser"
    std::string bekanntgabe;          // "geschlossen", "offen", "offenJeTanz", "wahl"
    std::vector<std::string> sonderfaelle; // "lift", "ausfall"
    std::optional<WrGruppen> wrGruppen;
    std::vector<std::string> gebiete; // Wertungsgebiete, in denen jeder Wertungsrichter punktet (JMC; additiv 2026-12-26)
    std::vector<Wertungskriterium> kriterien; // Hilfszeilen auf dem Zettel; erfasst werden sie nicht (additiv 2026-12-29)
    std::vector<Bausteinbezug> gleichstand; // Facette Gleichstand, Reihenfolge der Schritte
    std::string aggregationUeber;     // "teilstarter"
    std::string aggregationArt;       // "summe"
    AjsVorgabe ajs;
    bool implizit = false;            // aus Schema 1 ergänzt (ergaenzeImplizitenAblauf)
    bool offen = false;
    std::string kommentar;
    std::vector<std::string> fundstellen;
};

// --- Angaben je Wettbewerbsart (Entwurf 2.2) --------------------------------

// Mindestanteil einer Staatsangehörigkeit unter den Startenden (TSO 2027 G I 11.12,
// G II 61.12; additiv 2026-12-27) oder Mindestzahl (WDSF F.1.2; additiv 2026-12-28).
// Betroffen: Startklasse oder Turnierform genannt; ist beides leer, jedes Turnier.
struct Staatsangehoerigkeitsregel {
    std::string nation;           // Code wie Aktiver::nationalitaet, z. B. "GER"; leer = Land des Teams
    int mindestanteilProzent = 0; // 0 = kein Anteil verlangt
    int mindestanzahl = 0;        // 0 = keine Zahl verlangt
    std::vector<std::string> startklassen;
    std::vector<std::string> turnierformen;
    std::string fundstelle;
};

// Höchstanteil gleichgeschlechtlicher Paare in einer Formation (TSO G I 2.1, additiv 2026-12-29).
struct Paarzusammensetzung {
    int hoechstanteilProzent = -1; // -1 = keine Regel
    std::vector<std::string> startklassen;
    std::string fundstelle;
};

// Begrenzung der Figuren in Formationen (TSO G I 8.3, 8.3.1; kern/trickbegrenzung.h).
struct Trickregel {
    std::vector<std::string> startklassen; // Ligen mit Einschränkung; leer = keine Regel
    std::string fundstelle;
};

struct Teilnehmerangabe {
    std::string art;     // "paar", "einzel", "duo", "gruppe", "mannschaft"
    std::string einheit; // Einheit der Mitglieder, z. B. "paar", "person"; leer = keine Mitglieder
    int startendMin = 0;
    int startendMax = 0;
    int ersatzMax = 0;
    Staatsangehoerigkeitsregel staatsangehoerigkeit;
    Paarzusammensetzung gleichgeschlechtlich;
    std::string nurEinTeam; // Fundstelle: niemand darf im selben Turnier in zwei Teams tanzen (WDSF F.1.1); leer = keine Regel
};

struct Esvangabe {
    std::string wettbewerbsart;
    std::vector<std::pair<std::string, std::string>> wertungstyp; // Phasentyp → Kürzel
    std::string stichrunde;
};

// Eigener Ablauf für eine Startgruppe in bestimmten Turnierformen (Senioren Diamond Cup, TSO F I 4.12.3).
struct Gruppenablauf {
    std::string startgruppe;
    std::vector<std::string> turnierformen;
    std::string ablauf;
};

struct Artablauf {
    std::string art;              // Name der Wettbewerbsart (Regelwerk::wettbewerbsarten[i].name)
    Teilnehmerangabe teilnehmer;
    std::string bezeichnungStarter;          // "Paar"; leer = wie bisher
    std::string partner; // Wettbewerbsart der zugelosten Partner (Jack & Jill, kern/partnerlosung.h); leer = keine
    std::string bezeichnungStarterMehrzahl;  // "Paare"
    std::string bezeichnungStarterEnglisch;          // "couple"; leer = deutsches Wort (Schritt 8)
    std::string bezeichnungStarterMehrzahlEnglisch;  // "couples"
    std::string ablauf;                      // Vorgabe
    std::vector<std::pair<std::string, std::string>> ablaufJeForm; // Turnierform → Ablauf
    std::vector<Gruppenablauf> ablaufJeStartgruppe;                // geht ablaufJeForm und ablauf vor
    bool wrGerade = false;                   // wertungsrichter.gerade
    Trickregel trickbegrenzung;
    Esvangabe esv;
    bool implizit = false;                   // ohne „ablauf“: läuft wie in Schema 1 (Ablauf „einzel“)
    bool offen = false;                      // "status": "offen" an der Art
    std::vector<std::string> fundstellen;
    // Ergebnis der Prüfung: Art startbar (alle ihre Abläufe startbar, selbst nicht offen).
    bool startbar = false;

    // Ablauf für eine Turnierform und Startgruppe: ablaufJeStartgruppe, ablaufJeForm, sonst ablauf (leer = keiner).
    std::string ablaufFuer(const std::string &turnierform, const std::string &startgruppe = {}) const
    {
        for (const Gruppenablauf &g : ablaufJeStartgruppe)
            if (!startgruppe.empty() && g.startgruppe == startgruppe
                && std::find(g.turnierformen.begin(), g.turnierformen.end(), turnierform) != g.turnierformen.end())
                return g.ablauf;
        for (const auto &[f, a] : ablaufJeForm)
            if (f == turnierform)
                return a;
        return ablauf;
    }
};

// --- Beispielrechnungen (Entwurf 4.5) ----------------------------------------
// Eingabe → erwartetes Ergebnis je Ablauf. pruefeAblaufdaten prüft die Form
// (Verweise, Abmessungen); fuehreBeispieleAus (kern/engine.h) rechnet sie über
// den geführten Ablauf nach (Schritt 5).

struct Beispielrunde {
    std::string phase;
    std::string wertung;        // gewählte Wertung, leer = Vorgabe der Phase
    std::vector<int> starter;   // leer = alle des Beispiels
    // Wertungen [tanz][starter][wr] wie Runde::wertungen (Kreuze 0/1, Plätze,
    // Ziffern in Halben). Leer bei sichtung.
    std::vector<std::vector<std::vector<int>>> wertungen;
    int toleranz = 0;           // absolute Wertung: Hundertstel; je WR stehen dann zwei Werte nebeneinander
    std::string entscheidung;   // gewählte Option, wenn die Phase eine Entscheidung verlangt
    std::string kommentar;
};

struct Beispielplatz {
    int startnummer = 0;
    double platz = 0; // geteilt = Mittelwert, wie Rundenteilnahme::endplaetze
};

struct Beispielrechnung {
    std::string name;
    std::string ablauf;
    std::string wettbewerbsart; // optional
    std::string turnierform;    // optional
    std::string startgruppe;    // optional
    std::vector<int> starter;
    int wertungsrichter = 0;
    std::vector<Beispielrunde> runden;
    std::vector<std::string> erwarteteFolge;   // Phasen in der Reihenfolge, die die Engine wählen muss
    std::vector<Beispielplatz> erwartetePlaetze;
    std::string kommentar;
};

// --- Gesamtheit --------------------------------------------------------------

struct Ablaufdaten {
    bool implizit = false;                 // aus Schema 1 abgeleitet (Entwurf 2.6)
    std::vector<std::string> erfordert;    // bausteine.erfordert (Schema 2)
    std::vector<Wertungsschema> wertungen;
    std::vector<Ablaufdefinition> ablaeufe;
    std::vector<Artablauf> arten;          // je Wettbewerbsart, gleiche Reihenfolge
    std::vector<Beispielrechnung> beispiele;

    const Wertungsschema *wertung(const std::string &n) const
    {
        for (const auto &w : wertungen)
            if (w.name == n)
                return &w;
        return nullptr;
    }
    const Ablaufdefinition *ablaufdefinition(const std::string &n) const
    {
        for (const auto &a : ablaeufe)
            if (a.name == n)
                return &a;
        return nullptr;
    }
    const Artablauf *art(const std::string &n) const
    {
        for (const auto &a : arten)
            if (a.art == n)
                return &a;
        return nullptr;
    }
};

// Meldung der Prüfung: Feldpfad wie in der Datei („ablaeufe.einzel.phasen[1].weiter[0].ziele[0].ziel“).
struct Ablaufmeldung {
    std::string pfad;
    std::string text;
};

// Implizite Ablaufdaten einer Schema-1-Datei (Entwurf 2.6): Wertungen
// „kreuze“/„plaetze-skating“ (bei regeln.ajs zusätzlich „ajs“ und
// Wertungswahl ajs-geltung@1), Ablauf „einzel“ mit Planung einzel-tso-runden@1
// (wdsf-open-runden@1, wenn regeln.runden.wdsfOpen Zeilen hat), Auswahl
// einzel-tso-schnitt@1, Stichrunde nach regeln.verfahren.stichrunde; jede Art
// nutzt „einzel“. Liest nur Werte aus `r`, keine Fassung.
Ablaufdaten impliziteAblaufdaten(const Regelwerk &r);

// Schema 2: Arten mit „ablauf“: „implizit“ laufen wie in Schema 1. Ergänzt dafür
// Wertungen und Ablauf „einzel“ aus regeln.* und trägt ihn bei diesen Arten ein.
// Führt die Datei selbst schon solche Namen, bleibt „implizit“ stehen und die
// Prüfung meldet es.
inline constexpr const char *kAblaufImplizit = "implizit";
void ergaenzeImplizitenAblauf(Regelwerk &r);

// Prüft r.ablaeufe gegen Katalog, Regelwerk und Graphregeln und setzt
// `startbar`/`sperrgruende` je Ablauf und `startbar` je Art. Rückgabe: Fehler
// (leer = gültig). Status „offen“ ist kein Fehler, sperrt aber den Start.
std::vector<Ablaufmeldung> pruefeAblaufdaten(Regelwerk &r);

} // namespace tz

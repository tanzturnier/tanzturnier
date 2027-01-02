// Datenmodell des Fachkerns. Reines C++, keine Oberfläche, keine Dateien.
//
// Aufbau wie im Turnierbüro üblich: Die Veranstaltung führt zentrale Listen
// (Starter, Wertungsrichter, Offizielle, Flächen, Panels) und die Turniere.
// Ein Turnier verweist über stabile Ganzzahl-IDs auf diese Listen: Meldungen
// verbinden Starter mit Turnieren (n:m), die Wertungsrichter werden je Turnier
// aus der zentralen Liste zugeteilt. IDs sind innerhalb der Veranstaltung
// eindeutig, beginnen bei 1; 0 heißt „keiner“.
//
// Runden sprechen ihre Teilnehmer über die Startnummer der Meldung im Turnier
// an; die Wertungsrichter einer Runde sind die Spalten ihrer Wertungen in der
// Reihenfolge von `effektiveWertungsrichter` (siehe stammdaten.h).
#pragma once

#include "kern/ablaufdefinition.h"
#include "kern/ajsregeln.h"
#include "kern/layout.h"
#include "kern/schnappschuss.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace tz {

// Geldbeträge in ganzen Cent (nie Gleitkomma). Gleicher Typ wie qint64.
using Cent = std::int64_t;

struct Person {
    std::string vorname;
    std::string nachname;
    std::string dtvId;  // optional, Verbands-ID
    std::string wdsfId; // optional
};

struct Verein {
    std::string name;
    std::string ltv;    // Landesverband, z. B. "TBW"
    std::string nation; // z. B. "GER"
};

enum class StarterArt { Paar, Einzel, Team };

// Stand des Startbuchs eines Starters in einer Turnierart, so wie er aus einer
// Quelle vorliegt (z. B. Startliste des Verbandsportals). Das Programm schreibt
// ihn nicht fort; -1 = Wert nicht geliefert.
struct Startbuchstand {
    std::string turnierart;     // "Standard", "Latein"
    std::string startgruppe;
    std::string startklasse;    // "D", "C", …; leer = nicht geliefert
    int punkte = -1;
    int platzierungen = -1;
    int zielPunkte = -1;        // Aufstiegsgrenze laut Quelle
    int zielPlatzierungen = -1;
    int platzierungBis = 0;     // Platzierung = Platz 1 bis hier laut Quelle; 0 = nicht geliefert
    std::string quelle;         // woher, z. B. "Startliste Verbandsportal"
    std::string stand;          // ISO 8601, Stand der Quelle
    // Verwarnung wegen Schrittbegrenzung aus einer früheren Veranstaltung laut
    // Quelle (additiv 2026-12-26); eigene Verwarnungen stehen in Runde::schrittvermerke.
    bool verwarnungSchritt = false;
    bool operator==(const Startbuchstand &) const = default;
};

// Zulassung eines Starters (additiv 2026-12-21). Regulaer = gewöhnlicher
// Verbandsstarter. DvetEquality = Equality-Paar (zwei Frauen oder zwei Männer,
// beide Mitglied im DVET), startberechtigt nur im Pilot nach TSO 2027
// Anhang 8: ohne Aufstiegswertung, Zulassung nur als Hinweis (kern/equality.h).
enum class Startzulassung { Regulaer, DvetEquality };

// Aktiver einer Formation oder Gruppe laut Startliste (additiv 2026-12-26).
struct Aktiver {
    Person person;
    std::string geschlecht;    // "m", "w"; leer = nicht geliefert
    std::string nationalitaet; // z. B. "GER"; leer = nicht geliefert
    bool startet = false;      // gehört zur Startaufstellung
    bool vonHand = false;      // im Programm eingetragen oder von der WDSF, nicht aus der ESV (additiv 2026-12-28)
};

// Eintrag der zentralen Starterliste: ein Paar (Partner + Partnerin), ein
// Einzeltänzer/Solist (nur `partner`) oder ein Team/eine Formation
// (`teamname`, Personen optional).
struct Starter {
    int id = 0;
    StarterArt art = StarterArt::Paar;
    Person partner;
    Person partnerin;
    std::string teamname;
    std::string kurzname;     // von Hand: steht statt der erzeugten Kurzformen, kern/namensform.h (additiv 2026-12-29)
    std::string trainer;      // nur Team: Trainer/in, frei (additiv 2026-12-24)
    std::string musikthema;   // nur Team: Titel der Choreografie/Musik
    Verein verein;
    int globaleNummer = 0; // 0 = keine
    std::string paarId;    // optionale Paar-/Team-ID des Verbands (ESV: Starter-ID), nicht die der WDSF
    // Startbuch je Turnierart, wie geliefert (Check-in-Kontrolle, additiv 2026-12-20).
    std::vector<Startbuchstand> startbuch;
    // Equality-Paar über den DVET (additiv 2026-12-21; Datei: "zulassung": "dvet-equality").
    Startzulassung zulassung = Startzulassung::Regulaer;
    // Stammdaten kommen aus der Startliste der ESV (additiv 2026-12-26).
    bool ausEsv = false;
    // Nur Team (additiv 2026-12-26): Aktive und Grenzen der Aufstellung laut Startliste, -1 = keine.
    std::vector<Aktiver> aufstellung;
    int aufstellungMin = -1, aufstellungMax = -1, aufstellungAusland = -1;
    // Paarkennung („rls-…“) oder Team-ID bei der WDSF (additiv 2026-12-28). Eigenes Feld, weil ein Starter
    // eines WDSF-Turniers in Deutschland auch eine Starter-ID der ESV hat (`paarId`).
    std::string wdsfKennung;
    // Digitale Startaufstellung der ESV (additiv 2026-12-28, kern/aufstellung.h). `startkarte`: Version der Startkarte
    // beim ersten Laden; ein neuer Abruf ändert sie nie. `startkarteEsv`: Version laut zuletzt geladener Startliste.
    // -1 = nicht geliefert, 0 = die ESV nennt keine. Es gilt vorliegendeStartkarte.
    int startkarte = -1, startkarteEsv = -1;
    // Vorläufig gesperrt: nirgends öffentlich zu sehen und tanzt nicht weiter (additiv 2026-12-29, kern/paarsperre.h).
    bool gesperrt = false;
};

enum class Meldestatus { Regulaer, Nachgemeldet, Abgemeldet };
enum class Anwesenheit { Offen, Anwesend, FehltEntschuldigt, FehltUnentschuldigt };
// Start in einer anderen Klasse/Gruppe nach F I 6.6: Sieger tanzt in der
// nächsthöheren Klasse mit, Aufsteiger startet nach Aufstieg im selben
// Turniertag (C 16.3.4). Keine = gewöhnliche Meldung.
enum class Sonderstart { Keine, MittanzenderSieger, Aufsteiger };
// Aufstieg durch Beschluss (TSO 2027 F I 7.2.4): LM A Plätze 1–3, LM D/C/B
// Endrundenteilnehmer (Beschluss des LTV), DC Hgr A Plätze 1–3 (Pflicht).
// Die TSO verlangt keine Angaben zum Beschluss; `bemerkung` ist frei.
struct AufstiegDurchBeschluss {
    bool erfasst = false;
    std::string bemerkung; // optional, z. B. „Beschluss LTV-Präsidium“
    std::string erfasstUm; // ISO 8601
};

// Startgeld einer Meldung (additiv 2026-12-20): Vorgabe des Turniers (mit
// Nachmeldezuschlag bei Meldestatus Nachgemeldet), befreit oder ein
// abweichender fester Betrag (ersetzt Vorgabe und Zuschlag).
enum class Gebuehrart { Vorgabe, Befreit, Abweichend };
struct Meldungsgebuehr {
    Gebuehrart art = Gebuehrart::Vorgabe;
    Cent betrag = 0; // nur bei Abweichend
};

// Starter ↔ Turnier.
struct Meldung {
    int starterId = 0;
    int startnummer = 0;
    Meldestatus status = Meldestatus::Regulaer;
    Anwesenheit anwesenheit = Anwesenheit::Offen;
    int gesetztFuerRunde = 0; // 0 = ungesetzt, n = gesetzt für Runde n
    std::string meldedatum;   // ISO 8601, optional
    // Nachmeldung als mittanzender Sieger / Aufsteiger (F I 6.6, C 16.3.4;
    // ESV meldungsTyp 3/4). Additiv, Vorgabe Keine.
    Sonderstart sonderstart = Sonderstart::Keine;
    // Zeitpunkt des Eincheckens (ISO 8601), leer = nie bzw. nicht anwesend (additiv 2026-12-20).
    std::string eingechecktUm;
    Meldungsgebuehr gebuehr; // Startgeld (additiv 2026-12-20), Vorgabe = Turnier
    // Aufstieg durch Beschluss (TSO 2027 D 5.5.6, F I 7.2.4; ESV aufstieg = 2).
    // Zulässigkeit, Setzen und Rücknahme nur über kern/beschluss.h (additiv 2026-12-20).
    AufstiegDurchBeschluss beschluss;
    // Kombiniertes Turnier (TSO F I 6.1/6.2, 7.1.10; additiv 2026-12-21): die
    // Meldung steht im führenden Turnier, gehört aber zum Ursprungsturnier mit
    // dieser ID (Teilergebnis, ESV). 0 = gehört zu diesem Turnier.
    int ursprungTurnierId = 0;
    // Platz in der Weltrangliste der WDSF, 0 = keiner bekannt (additiv 2026-12-24).
    // Grundlage der Freilose; Stand der Rangliste: Turnier::weltranglisteStand.
    int weltranglistenplatz = 0;
    // Kennung des Teilnehmers bei der WDSF, 0 = keine (additiv 2026-12-25). Gilt nur
    // zusammen mit Turnier::wdsfZuordnung.wettbewerb; gebraucht zum Hochladen.
    int wdsfTeilnehmer = 0;
    // Aus der Startliste der ESV (additiv 2026-12-26). Fehlt sie dort später, nimmt
    // der nächste Abruf sie heraus; von Hand Gemeldetes bleibt stehen.
    bool ausEsv = false;
    // Nachmeldung ohne Freigabe der ESV (additiv 2026-12-30, kern/nachtrag.h): Die Turnierleitung muss sie noch
    // bestätigen, vorher geht das Turnier nicht weiter. Die Bestätigung steht im Turnierbericht.
    bool nachmeldungOffen = false;
    // Die Abmeldung kam aus der ESV und darf von dort zurückgenommen werden (additiv 2027-01-01).
    bool abmeldungAusEsv = false;
};

// Offizieller eines Wettbewerbs bei der WDSF: Die Wertungen nennen seine Kennung,
// nicht die MIN. Genau eine der beiden IDs des Programms ist gesetzt.
struct WdsfOffizielleneintrag {
    int id = 0; // Kennung des Offiziellen bei der WDSF, gilt nur in diesem Wettbewerb
    int wertungsrichterId = 0;
    int funktionaerId = 0; // z. B. Chairperson (Abzüge der absoluten Wertung)
    bool operator==(const WdsfOffizielleneintrag &) const = default;
};
// Zuordnung zum Wettbewerb der WDSF, gefüllt bei der Übernahme (wdsf/wdsfimport.h,
// additiv 2026-12-25). `wettbewerb` hält fest, zu welchem Wettbewerb die Kennungen
// gehören: Ändert jemand die WDSF-Nummer des Turniers, passen sie nicht mehr.
struct WdsfZuordnung {
    int wettbewerb = 0; // 0 = nichts zugeordnet
    std::vector<WdsfOffizielleneintrag> offizielle;
    bool operator==(const WdsfZuordnung &) const = default;
};

// Was die ESV beim letzten Abruf zur DTV-ID einer Person geführt hat (additiv
// 2026-12-24, Datei: "esvLizenzen"). `abgerufen` leer: nie abgefragt. Ein
// Abbild vom Tag des Abrufs, keine Aussage über heute; es verfällt, sobald die
// DTV-ID geändert wird.
inline constexpr const char *kLizenzquelleZwe = "ZWE"; // Export des ZWE-Portals (esv/zweimport.h)
struct EsvLizenzstand {
    std::vector<std::string> lizenzen;
    std::string abgerufen; // ISO-Datum des Abrufs
    int jahr = 0;          // Lizenzjahr der Abfrage
    bool unbekannt = false; // die ESV kennt die DTV-ID nicht
    std::string quelle;     // leer = Abruf bei der ESV, sonst kLizenzquelleZwe; `abgerufen` ist dann der Tag des Einlesens
    bool operator==(const EsvLizenzstand &) const = default;
};

// Dasselbe für die WDSF (additiv 2026-12-26, Datei: "wdsfLizenzen"), Werte in der
// Schreibweise der WDSF. Der Stand gilt nur für `min`: Trägt die Person inzwischen
// eine andere MIN, ist er hinfällig (app/wdsflizenzen.h, wdsfStandGilt).
struct WdsfLizenzeintrag {
    std::string art, status, division; // „Adjudicator“, „Active“, „General“; ohne Status: aus dem Bestand
    std::string gueltigBis, ranglisteGesperrtBis, meisterschaftGesperrtBis; // ISO-Datum oder leer
    bool operator==(const WdsfLizenzeintrag &) const = default;
};
struct WdsfLizenzstand {
    int min = 0;
    std::vector<WdsfLizenzeintrag> lizenzen;
    std::string abgerufen;  // ISO-Datum des Abrufs bzw. des Bestands
    bool unbekannt = false; // die WDSF kennt die MIN nicht
    bool operator==(const WdsfLizenzstand &) const = default;
};

// Wann jemand an einem Tag der Veranstaltung kann (Personalplanung, additiv 2026-12-26,
// kern/personalplan.h). Höchstens ein Eintrag je Tag; ohne Eintrag ist nichts angegeben.
struct Verfuegbarkeit {
    std::string tag;       // ISO 8601, "2026-12-19"
    bool abwesend = false; // kann an dem Tag nicht (auch: ausgefallen)
    std::string von, bis;  // "HH:MM"; leer = ab Beginn bzw. bis zum Ende; `bis` vor `von` = nach Mitternacht
    bool operator==(const Verfuegbarkeit &) const = default;
};

struct Wertungsrichter {
    int id = 0;
    std::string kennung; // "A" … "Z", "AA" …
    std::string name;
    Verein verein;
    std::string verbandsId; // DTV-ID (Personen-ID der ESV, z. B. „DE100000001“)
    EsvLizenzstand esvLizenzen;
    std::string wdsfId;     // WDSF-MIN; additiv 2026-12-24 (Datei: "wdsfId"). Ältere Dateien aus dem
                            // WDSF-Abruf tragen die MIN noch in verbandsId (kern/regelfassung.h, verbandsnummer).
    WdsfLizenzstand wdsfLizenzen;
    // Sprache am Wertungsgerät: "de", "en"; leer = nach der Nation
    // (kern/stammdaten.h, spracheDesWertungsrichters). Additiv 2026-12-24.
    std::string sprache;
    bool ausEsv = false; // Name und Verein aus der ESV (additiv 2026-12-26)
    std::vector<Verfuegbarkeit> verfuegbar; // additiv 2026-12-26
};

// Turnierleitung und Offizielle. `funktion` ist frei (z. B. aus dem Import
// „Turnierleiter“); die Rollen je Turnier stehen in `Turnier::rollen`.
struct Funktionaer {
    int id = 0;
    std::string funktion;
    std::string name;
    Verein verein;
    std::string verbandsId; // DTV-ID
    std::string wdsfId;     // WDSF-MIN, additiv 2026-12-24
    EsvLizenzstand esvLizenzen;
    WdsfLizenzstand wdsfLizenzen;
    bool ausEsv = false; // Name und Verein aus der ESV (additiv 2026-12-26)
    std::vector<Verfuegbarkeit> verfuegbar; // additiv 2026-12-26
};

struct Flaeche {
    int id = 0;
    std::string kuerzel;
    std::string belag;
    double laenge = 0; // Meter
    double breite = 0;
    std::string halle;
    // So viele Paare tanzen im Normalfall höchstens zugleich (Zeitplan, additiv
    // 2026-12-24); 0 = nicht festgelegt. Je Turnier und Runde übersteuerbar.
    int maxPaare = 0;
};

// Benanntes Wertungsgericht.
struct Panel {
    int id = 0;
    std::string name;
    std::vector<int> wertungsrichterIds;
};

enum class Rundenart { Vorrunde, Zwischenrunde, Endrunde };

// Art eines Ausfalls (F I 6.7.4/6.7.5, Teil C 19). Auch von sonderfaelle.h genutzt.
enum class Ausfallart {
    NichtAngetreten,  // zur Runde oder zu einem Tanz nicht erschienen
    Aufgabe,          // bricht den Tanz vorzeitig ab / tanzt nicht weiter
    Verletzung,       // wie Aufgabe; eigener Wert nur für den Vermerk
    Disqualifikation, // Teil C 19
};

// Ausfall eines Paares in einer Runde. Gespeichert getrennt von den
// Wertungen und erst bei der Auswertung angewandt (kern/auswertung.h), damit
// eine Korrektur umkehrbar bleibt.
struct Rundenausfall {
    int startnummer = 0;
    int abTanz = 0;            // Index des ersten betroffenen Tanzes (0 = ganze Runde)
    Ausfallart art = Ausfallart::NichtAngetreten;
    bool entschuldigt = false; // nur NichtAngetreten
    std::string begruendung;   // Pflicht bei Disqualifikation (C 19.2)
    std::vector<int> gruppen;  // je Tanz die Gruppe, aus der ein Rückzug das Paar genommen hat (-1 = keine)
    bool sperre = false;       // wegen vorläufiger Sperre; endet mit ihr (additiv 2026-12-29, kern/paarsperre.h)
};

// In die Runde nachgerückt; `fuer` = zurückgezogenes Paar, dessen Platz in der Auslosung er übernimmt (0 = keins).
struct Nachruecker {
    int startnummer = 0;
    int fuer = 0;
    bool operator==(const Nachruecker &) const = default;
};

// Wertung „L“ (Lift) eines Wertungsrichters (F I 6.7.2). In der Endrunde zählt sie als schlechteste
// Wertung, in Vor- und Zwischenrunden (vom Digi) bleiben die Kreuze, wie sie sind (annahmen.h, F6).
struct Liftwertung {
    int startnummer = 0;
    std::string tanz;
    int wertungsrichterId = 0;
};

// Vermerk der Kontrollkommission zur Schrittbegrenzung (F I 10.2), je Paar
// und Runde höchstens einer. Die Ermahnung (10.2.1) steht nur im Protokoll
// der Kontrollkommission und wird hier nicht geführt.
struct Schrittvermerk {
    int startnummer = 0;
    bool disqualifikation = false; // false = Verwarnung (10.2.2), true = Disqualifikation (10.2.3/10.2.4)
};

// Verstoß einer Formation gegen die Trickbegrenzung (TSO G I 8.3.1), je Runde
// höchstens einer (kern/trickbegrenzung.h; additiv 2026-12-27).
struct Trickvermerk {
    int startnummer = 0;
    bool disqualifikation = false; // false = Verwarnung durch die Turnierleitung
};

// Verwarnung („Warning“) nach einem Regelverstoß, TAF H.9; Turnierbericht, ohne Einfluss auf die Wertung (additiv 2026-12-29).
struct Verwarnung {
    int startnummer = 0;
    std::string grund;
};

// Eingabe einer Kreuzrunde: Einzelkreuze je Wertungsrichter (wie der Zettel)
// oder nur die Kreuzsumme je Paar.
enum class Eingabeart { Einzelkreuze, Kreuzsumme };
// Maske und Reihenfolge der Eingabe von Hand (docs/eingabemasken.md).
// Zettel: nach der Runde, ein Zettel je Wertungsrichter mit allen Tänzen (bei Kreuzsumme: eine Summe je Paar).
// Tanz / TanzOffen: nach jedem Tanz alle Wertungsrichter; offen = Paar für Paar, wie angesagt (nur Platzierungsrunde).
// Summenzettel (nur Kreuzsumme): die Kreuzsummen, die auf dem Zettel jedes Wertungsrichters stehen.
enum class Eingabemaske { Zettel, Tanz, TanzOffen, Summenzettel };
enum class Eingabeweg { Papier, Digital };

// Woher die Auslosung einer Runde stammt.
enum class Losherkunft { Keine, Ausgelost, VonHand, Extern };
// Wie die Gruppen gelost werden (additiv 2026-12-26, WDSF-Zertifizierung 5.1 bis 5.3):
// je Tanz neu (TSO F I 6.5.3), eine Auslosung für alle Tänze, feste Gruppen nach Startnummer.
enum class Losart { JeTanz, AlleTaenzeGleich, FesteGruppen };

// Gespeicherte Auslosung einer Runde: gruppen[tanz][gruppe] = Startnummern in
// Reihenfolge. Eine Startreihenfolge (Einzelauftritte, Formationen) ist eine
// Einteilung in Gruppen zu je einer Startnummer: gruppen[tanz][position] = {nr}.
// Wird nie stillschweigend neu erzeugt; passt sie nicht mehr zum Starterfeld
// der Runde, bleibt sie stehen und wird als unpassend angezeigt.
struct Rundenauslosung {
    Losherkunft herkunft = Losherkunft::Keine;
    std::vector<std::vector<std::vector<int>>> gruppen;
    bool jeTanz = true;      // false: eine Einteilung für alle Tänze
    int startwert = 0;       // nur bei Ausgelost
    std::string zeitpunkt;   // ISO 8601, "2026-12-19T14:03:00"
};

// --- Absolute Wertung (WDSF AJS, additiv 2026-12-20, kern/ajs.h) ---------
// Wertungsverfahren einer Runde: Kreuze/Skating wie bisher oder AJS.
enum class Wertungsverfahren { Kreuze, Ajs };
enum class AjsTanzart { Gruppe, Solo };

// Wertung eines WR für ein Paar in einem Tanz, Werte in Hundertsteln (-1 = offen).
// Gruppentanz: nur wert1 (zählt für beide Komponenten seiner Gruppe);
// Solotanz: wert1 und wert2 (z. B. TQ und PS).
// Verfahren "ajs-skating@1": so viele Werte, wie der Tanz Kriterien hat (1, 2 oder 4),
// Reihenfolge wie ajsSpalten (kern/ajs.h). Vorträge anderer Disziplinen: bis zu fünf Werte
// (`immerZweiWerte`, werteJeWrSolo).
struct AjsEintrag {
    int tanz = 0;
    int startnummer = 0;
    int wertungsrichterId = 0;
    int wert1 = -1;
    int wert2 = -1;
    int wert3 = -1;
    int wert4 = -1;
    int wert5 = -1; // WDSF Hip Hop Choreography: fünf Kriterien (additiv 2026-12-29)
};
inline constexpr int kAjsWerteHoechstens = 5;

// Abzug der Chairperson je Paar und Tanz (Tausendstel Punkte, Annahme AJS-A4).
struct AjsAbzug {
    int tanz = 0;
    int startnummer = 0;
    int tausendstel = 0;
    std::string grund;
};

// Daten einer AJS-Runde. `regeln` ist die beim Ansetzen verwendete Kopie des
// AJS-Blocks der Regeldatei (Fassung, Verfahren, Komponenten …).
struct AjsRunde {
    AjsRegeln regeln;
    std::string regelwerk;                 // Anzeigename der Regelwerksfassung beim Ansetzen
    // Gespeicherter Regelblock, den dieses Programm nicht lesen kann (z. B. unbekanntes
    // Verfahren „ajs-4“): unverändert als JSON-Text, damit Speichern nichts verliert.
    std::string regelnUnlesbar;
    int toleranz = 0;                      // Hundertstel; 0 = noch nicht gewählt
    int kriterien = 0;                     // nur "ajs-skating@1": Kriterien je Gruppentanz (1, 2, 4), Solotänze haben 4
    std::vector<std::vector<int>> gruppen; // je WR-Gruppe die Wertungsrichter-IDs
    std::vector<AjsTanzart> tanzarten;     // je Tanz; leer = alles Gruppentänze
    std::vector<int> ausgefallen;          // WR-IDs, für diese Runde ausdrücklich ausgefallen
    std::vector<AjsEintrag> wertungen;
    std::vector<AjsAbzug> abzuege;
};

// --- Zeitplan (docs/zeitplan.md, additiv 2026-12-24, kern/zeitplan.h) ------
// Ist-Zeiten eines Blocks (ISO 8601). Runde und Siegerehrung führen sie am
// Turnier, damit sie mit dem Turnierteil durchs Netz gehen; nur freie Blöcke
// führen sie an der Zeitplanposition.
struct Istzeit {
    std::string start;
    std::string ende;        // leer = läuft oder durch den Start des nächsten Blocks beendet
    bool geschaetzt = false; // Start nachträglich geschätzt, kein Signal
    bool operator==(const Istzeit &) const = default;
};

// Zeitvorgaben der Veranstaltung. Alle Dauern in ganzen Sekunden (2,2 min =
// 132 s), damit beim Aufrunden auf Minuten keine Gleitkommafehler entstehen.
struct Zeitvorgaben {
    // Sekunden je Tanz und Gruppe
    int faktorErsteRunde = 120;
    int faktorZwischenrunde = 120;
    int faktorEndrunde = 150;
    int faktorGeneralLook = 90;
    int paareJeGruppe = 8;         // gilt, wenn die Fläche nichts festlegt
    int zuschlagVorstellung = 180; // fest, nur in der ersten Runde eines Turniers
    int siegerehrung = 600;
    int aufteilenAbGruppen = 10;   // Aufteilung je Tanz vorschlagen; 0 = nie
    int umziehpause = 1200;        // Kombination: zwischen Standard und Latein einer Runde
    bool operator==(const Zeitvorgaben &) const = default;
};
// Abweichungen je Turnier; leer = Vorgabe der Veranstaltung.
struct ZeitvorgabenTurnier {
    std::optional<int> faktorErsteRunde, faktorZwischenrunde, faktorEndrunde, faktorGeneralLook;
    std::optional<int> paareJeGruppe, zuschlagVorstellung, siegerehrung, aufteilenAbGruppen, umziehpause;
    bool operator==(const ZeitvorgabenTurnier &) const = default;
};

enum class Positionsart { Runde, Tanz, Siegerehrung, FreierBlock };

// Eine Position im Zeitplan. Paare, Gruppen und Dauer werden immer gerechnet
// (berechneZeitplan) und nie gespeichert; hier steht nur, was der Nutzer festlegt.
struct Zeitplanposition {
    int id = 0;                      // eindeutig im Zeitplan
    Positionsart art = Positionsart::Runde;
    int turnierId = 0;               // 0 bei FreierBlock
    std::string runde;               // Kennung der Runde (Planrunde::kennung), nur Runde und Tanz
    int tanz = -1;                   // Index des Tanzes, nur Tanz
    std::string titel;               // nur FreierBlock
    std::vector<std::string> taenze; // geplante Tänze; leer = Tänze des Turniers
    int gruppen = 0;                 // Übersteuerung; 0 = berechnet
    int paareJeGruppe = 0;           // nur diese Runde: höchstens so viele Paare zugleich; 0 = Vorgabe
    int dauer = -1;                  // Übersteuerung in Sekunden, bei FreierBlock die Dauer; -1 = berechnet
    std::string nichtVor;            // "HH:MM" am Tag der Position; leer = ohne
    std::string veroeffentlicht;     // eingefrorener Beginn, ISO 8601; leer = nicht veröffentlicht
    // nur FreierBlock
    bool startetVonSelbst = false;   // beginnt nach dem Vorgänger
    bool endetVonSelbst = false;     // endet nach der Dauer
    int mindestdauer = -1;           // Sekunden; so weit darf die Prognose kürzen, -1 = gar nicht
    Istzeit ist;
    bool operator==(const Zeitplanposition &) const = default;
};
// Plan einer Fläche an einem Tag; die Positionen stehen in Ablaufreihenfolge.
struct Zeitplantag {
    std::string tag;    // ISO 8601, "2026-12-19"
    int flaecheId = 0;  // 0 = ohne Fläche
    std::string beginn; // "HH:MM"; leer = noch nicht festgelegt (keine Uhrzeiten)
    std::vector<Zeitplanposition> positionen;
    bool operator==(const Zeitplantag &) const = default;
};
// Freie Zeile auf den Zeitplan-Displays, z. B. „Eintanzen Fläche B ab 14 Uhr“.
struct Zeitplanhinweis {
    std::string text;
    std::string textEn; // englisch, leer = `text` auch dort
    std::string bis;    // ISO 8601, ab dann nicht mehr; leer = ohne Ende
    bool operator==(const Zeitplanhinweis &) const = default;
};
struct Zeitplan {
    Zeitvorgaben vorgaben;
    std::vector<Zeitplantag> tage;
    std::vector<Zeitplanhinweis> hinweise;
    std::string veroeffentlichtUm; // ISO 8601; leer = Entwurf
    bool operator==(const Zeitplan &) const = default;
};

// Phase einer Runde (Regel-Engine-Entwurf 2.3/2.7, Schritt 3, 2026-12-21).
// In der Veranstaltungsdatei ab Format 3 (Schritt 6): leer bzw. ohne Phasentyp
// (Phasentyp aus kern/ablaufdefinition.h) = wie bisher aus Rundenart und Lage
// abgeleitet (kern/verfahren.h).
// Platzbereich einer Platzierungsphase: ab einem festen Platz oder anschließend
// an die Plätze einer anderen Phase (Kennung). Leer = anschließend an alle
// späteren Runden (bisher; Einzel hat genau eine Platzierungsphase).
struct Platzvorgabe {
    int ab = 0;
    std::string anschliessendAn;
    bool leer() const { return ab <= 0 && anschliessendAn.empty(); }
};
// Herkunft des Starterfelds: Runde (Index) und Liste. runde < 0 = Gewählte der
// Runde davor (bisher). Nicht dabei: zusätzlich Gesetzte, Sternchen, Nachrücker.
enum class Feldliste { Gewaehlte, Uebrige };
struct Feldherkunft {
    int runde = -1;
    Feldliste liste = Feldliste::Gewaehlte;
};

// WR-Gruppe einer Runde (Formation, TSO G I 18.1: „untere“ und „obere“
// Wertungsrichter, vor jeder Runde neu gelost). Ohne IDs: noch nicht gelost.
struct Wrgruppe {
    std::string name;                    // "untere"
    std::vector<std::string> gebiete;    // "TQ", "MM"
    std::vector<int> wertungsrichterIds;
    bool operator==(const Wrgruppe &) const = default;
};

// Eingabe nach jedem Tanz: Zettel eines Wertungsrichters für einen Tanz, der übernommen ist.
struct Tanzzettel {
    int wertungsrichterId = 0;
    std::string tanz;
    bool operator==(const Tanzzettel &) const = default;
};
// Kreuzsumme eines Paares auf dem Zettel eines Wertungsrichters (Eingabemaske::Summenzettel).
struct Zettelsumme {
    int wertungsrichterId = 0;
    int startnummer = 0;
    int summe = 0;
    bool operator==(const Zettelsumme &) const = default;
};

// Wertungen einer Runde: wertungen[tanz][starter][wertungsrichter].
// Die Reihenfolge der Starter ist die von `startnummern`, die der Tänze und
// Wertungsrichter die der effektiven Listen der Runde.
// Vor-/Zwischenrunde: 1 = Kreuz, 0 = kein Kreuz.
// Endrunde: Platz 1..n, 0 = noch nicht eingegeben.
// Wer aus einem Team in einer Runde tanzt; Schlüssel nach aktivenschluessel() (kern/aufstellung.h).
struct Rundenaufstellung {
    int starterId = 0;
    std::vector<std::string> aktive;
};

// Antwort der ESV auf den Abruf einer Startaufstellung (additiv 2026-12-28, kern/aufstellung.h).
enum class Abrufstand {
    Vorschau,         // nur angesehen, bei der ESV nicht als gelesen vermerkt
    Uebernommen,      // für die Runde gelesen und übernommen
    KeineAufstellung, // 404: es gilt der Papierausdruck
    Konflikt,         // 409 oder nicht zuzuordnen: nichts übernommen, mit dem Team reden
    Veraltet,         // ESV nicht erreicht: es gilt der letzte bekannte Stand
};
struct DigitaleAufstellung {
    int starterId = 0;
    Abrufstand stand = Abrufstand::Vorschau;
    std::string kuerzel;    // Runde, wie sie der ESV gemeldet wurde („VR“); leer = Vorschau
    int startkarte = -1;    // aktuelle Version laut Antwort, nur zur Anzeige
    int version = 0;        // Version der Aufstellung; 0 = keine geliefert
    std::string erstelltAm; // ISO 8601, wie geliefert
    std::string abgerufen;  // ISO 8601
    std::string meldung;    // Wortlaut bei KeineAufstellung, Konflikt und Veraltet
    std::vector<std::string> einsatz, ersatz; // DTV-Nummern
};

// Zugeloster Partner in einem Tanz (Jack & Jill, kern/partnerlosung.h). `partner` ist die Startnummer im Turnier der
// anderen Seite; `gewertet` = false: weiterer Durchgang dessen, der hier mehrfach tanzt.
struct Partnerzuteilung {
    int startnummer = 0;
    int partner = 0;
    int gruppe = 0; // Gruppe bzw. Durchgang im Finale, ab 1
    bool gewertet = true;
};

struct Runde {
    Rundenart art = Rundenart::Endrunde;
    std::vector<int> startnummern;
    std::vector<std::vector<std::vector<int>>> wertungen;
    int zuQualifizieren = 0; // nur Vor-/Zwischenrunde
    std::vector<std::string> taenze;   // leer = wie Turnier
    std::string tanzwahlVon;           // wer entschieden hat, dass hier ein Tanz wegfällt (lasseTanzWeg, additiv 2026-12-29)
    std::vector<int> wertungsrichterIds; // leer = wie Turnier
    Eingabeweg eingabe = Eingabeweg::Papier;
    Rundenauslosung auslosung;
    // --- Turnierablauf (additiv) ---
    Eingabeart eingabeart = Eingabeart::Einzelkreuze;
    std::vector<int> kreuzsummen;        // nur Eingabeart::Kreuzsumme; je Starter wie `startnummern`, -1 = offen
    std::vector<int> erfassteZettel;     // Wertungsrichter-IDs, deren Zettel vollständig eingegeben ist
    // Davon am Gerät abgegeben (additiv 2026-12-30): Bei DTV-Turnieren ändert sie niemand mehr von Hand
    // (wertungGesperrt). Zurücknehmen des Zettels oder „Korrektur“ nimmt den Wertungsrichter heraus.
    std::vector<int> digitalAbgegeben;
    std::vector<Rundenausfall> ausfaelle;
    std::vector<Liftwertung> lifts;      // Endrunde: Papier und Digi; davor nur vom Digi
    std::vector<Schrittvermerk> schrittvermerke; // F I 10.2, je Paar höchstens einer
    std::vector<Verwarnung> verwarnungen;       // TAF H.9 (additiv 2026-12-29)
    std::vector<Trickvermerk> trickvermerke;     // G I 8.3.1 (Formation, additiv 2026-12-27)
    // Entscheidung über die nächste Runde (nur Kreuzrunden): gewählte Paarzahl
    // (0 = noch nicht entschieden) und Begründung des Turnierleiters, wenn die
    // TSO die Entscheidung ihm überlässt oder er vom Vorschlag abweicht.
    int schnitt = 0;
    std::string schnittBegruendung;
    std::vector<Nachruecker> nachgerueckt;
    int zielzahl = 0;                    // Starter für die nächste Runde, wo sie nicht der Kreuzvorgabe entspricht (zielzahl@1): 0 = wie zuQualifizieren, -1 = alle; lesen mit zielDerRunde
    std::vector<int> kreuzeAusRunden;    // Rundenindex: Die Kreuze dieser früheren Runden zählen für Auswahl und Rang mit (kern/rundenablauf.h, wertungskreuze)
    std::vector<int> feldBehalten;       // Feld nach der Runde davor, trotz dem diese Runde so geblieben ist („Runde behalten“)
    int schnittVorschlag = 0;            // Vorschlag bei dieser Wahl (0 = unbekannt); weicht er später ab, wurde korrigiert
    std::string beendet;                 // ISO 8601, Zeitpunkt des Rundenendes (Pausenhinweis)
    // --- Absolute Wertung (additiv 2026-12-20) ---
    Wertungsverfahren verfahren = Wertungsverfahren::Kreuze;
    AjsRunde ajs;                        // nur Wertungsverfahren::Ajs
    // Bei teilweise importierten Kreuzen kann die Liste der vollständigen
    // Zettel bewusst leer sein. Bei Altständen kann der Zettelstand fehlen.
    bool zettelstandBekannt = false;
    // --- Phase (Regel-Engine Schritt 3, 2026-12-21; gespeichert ab Format 3, Schritt 6) ---
    std::string phase;                   // Kennung im Ablauf; leer = abgeleitet (phaseDerRunde)
    std::optional<Phasentyp> phasentyp;  // leer = abgeleitet (phasentypDerRunde)
    Platzvorgabe plaetze;                // nur Platzierung
    Feldherkunft feldAus;
    // Nur an der Hoffnungsrunde (additiv 2026-12-29, Dateiformat 4): Startnummern, die aus der Runde davor direkt
    // weitergekommen sind und an ihr vorbeigehen. Die Runde danach tanzen sie zusammen mit den Aufsteigern.
    std::vector<int> direktWeiter;
    // Nur am Kleinen Finale (additiv 2026-12-29, Phase::finalaufteilung): Wer es gewinnt, tanzt in der Runde danach,
    // dem Großen Finale, als Letzter noch einmal mit. Bis zur Auswertung stehen dort nur die direkt Qualifizierten.
    bool siegerWeiter = false;
    // Verwendete Bausteine (Schritt 6, Entwurf 4.2; kern/schnappschuss.h). Leer = nicht festgehalten.
    Rundenschnappschuss schnappschuss;
    // --- Vortragswettbewerbe, z. B. Formation (additiv 2026-12-24) ---
    // Gesetzt vom Ablauf der Regeldatei (kern/engine, setzeRundenangaben); beim
    // Einzel immer leer.
    std::string bezeichnung;             // Anzeigename der Phase („Großes Finale“); leer = nach Rundenart
    std::string auswertung;              // Rechenbaustein („majoritaet@1“); leer = nach Erfassung
    bool einzelvortrag = false;          // Startfolge je Runde gelost, ein Starter je Auftritt
    bool folgeNachNummer = false;        // Startfolge nach Startnummern statt gelost: Runde 1 auf-, 2 absteigend usw. (JMC, additiv 2026-12-26)
    // Begegnungen im K.-o. (setzliste@1, additiv 2026-12-30): Die Gruppen der Auslosung sind Paarungen in der Reihenfolge
    // des Turnierbaums, je Paarung gibt ein Wertungsrichter ein Kreuz. Eine Gruppe mit einem Starter ist ein Freilos.
    bool begegnungen = false;
    std::vector<std::vector<Partnerzuteilung>> partner; // je Tanz; leer = keine zugelosten Partner (additiv 2026-12-30)
    std::vector<std::string> gebiete;    // Wertungsgebiete aller Wertungsrichter (JMC, additiv 2026-12-26); mit WR-Gruppen stehen sie dort
    std::vector<Wrgruppe> wrGruppen;
    std::string gleichstandGruppe;       // WR-Gruppe, die bei Gleichstand entscheidet (untere-wr@1)
    // Zeitplan (additiv 2026-12-24): ein Eintrag für die ganze Runde, bei einer
    // je Tanz aufgeteilten Runde einer je Tanz. Schreiben nur über kern/zeitplan.h.
    std::vector<Istzeit> istzeiten;
    // --- Eingabemasken (additiv 2026-12-25) ---
    Eingabemaske maske = Eingabemaske::Zettel;
    // Kreuzrunde: übernommene Tanzzettel. Sind es alle Tänze, steht der Wertungsrichter in `erfassteZettel` und hier nichts mehr.
    std::vector<Tanzzettel> erfassteTanzzettel;
    std::vector<Zettelsumme> zettelsummen; // nur Summenzettel; `kreuzsummen` folgt daraus (kern/eingabemaske.h)
    // Formation, Gruppe (additiv 2026-12-26): Aufstellung dieser Runde, wenn sie geändert wurde (kern/aufstellung.h).
    std::vector<Rundenaufstellung> aufstellungen;
    std::vector<DigitaleAufstellung> digitaleAufstellungen; // verbindliche Abrufe für diese Runde, je Team der letzte
    // Finale mit Solotänzen unter Skating (additiv 2026-12-26, kern/solofinale.h): Namen der Solotänze; nach jedem folgt derselbe Tanz in der Gruppe.
    std::vector<std::string> solotaenze;
    // Duell-Finale der absoluten Wertung (additiv 2026-12-29, kern/solofinale.h): je Tanz drei Gruppen zu zwei Paaren in `auslosung`, jeder einmal gegen jeden.
    bool duell = false;
    // Laufzeit, nicht gespeichert: nur in der öffentlichen Fassung gesetzt, dieselbe Runde mit den gesperrten
    // Startern (kern/paarsperre.h). Die Auswertungen rechnen damit.
    const Runde *voll = nullptr;
};

// Wozu eine Stichrunde getanzt wird.
enum class Stichrundenzweck {
    Meisterschaft, // F I 6.5.6: Gleichstand über den letzten zur Meisterschaft berechtigenden Platz
    PlatzEins,     // Anhang 2 Regel 11: Gleichstand um Platz 1 nach Skating (Entscheidung laut Regeldatei)
    Relegation,    // I 21.3, 24.5, 25.5: Platzierungsrunde der Relegationsteilnehmer bei der DM; das Ergebnis bleibt (additiv 2026-12-29)
    Qualifikation, // I 21.3: Platzierungsrunde aller Ausgeschiedenen einer Runde, durch die die Qualifikationsgrenze geht (additiv 2026-12-29)
    Schnitt,       // Kreuzgleichstand über die Zahl der Weiterkommenden (Redance oder Paper-Redance, TAF K.6, L.3.4)
};

// Stichrunde: nur die betroffenen Paare, Plätze wie in der Endrunde, Auswertung
// mit dem Skating (kern/stichrunde.h). Steht nicht in `Turnier::runden`, damit
// Rundenfolge und Platzvergabe der Runden unberührt bleiben.
struct Stichrunde {
    int nachRunde = 0;                   // Index der Runde, deren Gleichstand sie auflöst
    std::vector<int> startnummern;
    int freiePlaetze = 0;                // Meisterschaft: noch berechtigte Plätze; PlatzEins: 1
    std::vector<std::vector<std::vector<int>>> wertungen; // [tanz][starter][wr], Plätze wie Endrunde
    // --- additiv (2026-12-19) ---
    Stichrundenzweck zweck = Stichrundenzweck::Meisterschaft;
    int platzVon = 0, platzBis = 0;      // umstrittener Platzbereich vor der Stichrunde
    std::vector<std::string> taenze;     // leer = Tänze des Turniers
    std::vector<int> wertungsrichterIds; // leer = Wertungsgericht des Turniers
    std::vector<int> erfassteZettel;     // Wertungsrichter-IDs mit vollständig eingegebenem Zettel
    std::string angesetzt;               // ISO 8601
    std::string angesetztDurch;          // wer entschieden hat (Veranstalter, Turnierleiter, Chairperson)
    // --- additiv (2026-12-29): Wertungsrichter nach Gruppen wie in der Endrunde (Formation, G I 18.1, 19.3) ---
    std::vector<Wrgruppe> wrGruppen;     // für diese Stichrunde neu gelost
    std::string gleichstandGruppe;       // entscheidet bei Gleichstand; leer = geteilt
    bool siegerDisqualifiziert = false;  // PlatzEins ohne Gleichstand: Redance nach Disqualifikation des Siegers (additiv 2026-12-29)
    int wiederholung = 0;                // PlatzEins: 1 = zweite Stichrunde, weil die erste gleich endete (additiv 2026-12-29)
    // Nicht angetreten oder abgebrochen: ab `abTanz` in `wertungen` von allen Wertungsrichtern der letzte Platz, mehrere
    // gemeinsam (F I 6.7.5). Benutzt werden startnummer, abTanz und art (additiv 2026-12-31).
    std::vector<Rundenausfall> ausfaelle;
};
// Ändert die Stichrunde Plätze im Ergebnis? Die nach F I 6.5.6 (6.5.6.4) und die Relegation (I 21.3) tun es nicht.
inline bool aendertPlaetze(const Stichrunde &s)
{
    return s.zweck != Stichrundenzweck::Meisterschaft && s.zweck != Stichrundenzweck::Relegation && s.zweck != Stichrundenzweck::Schnitt;
}

struct Rollen {
    int turnierleiterId = 0;
    std::vector<int> beisitzerIds;
    std::vector<int> protokollIds; // der erste führt das Protokoll (mehrere seit 2026-12-26)
    int chairmanId = 0;
    std::vector<int> musikIds; // Musik/DJ (additiv 2026-12-26)
};

// Zustand im geführten Ablauf. `Unbestimmt` (alte Dateien, freie Seiten):
// wie bisher aus den Runden abgeleitet (turnierstand).
enum class Ablaufzustand { Unbestimmt, NichtBegonnen, Laeuft, Abgeschlossen, Ausgefallen };

// Schritte des geführten Ablaufs im Turnierfenster.
enum class Ablaufschritt {
    Pruefung,          // Prüfung vor dem Start
    Checkin,           // Anwesenheit, Nachmeldung, Abmeldung
    Rundenermittlung,  // nächste Runde festlegen, Auslosung
    Wertung,           // Wertungen der aktuellen Runde erfassen
    Qualifikation,     // Schnitt der Kreuzrunde
    Endrundenergebnis,
    Turnierende,
};

// Vermerk für den Turnierbericht: Entscheidung, Begründung, Leitungswechsel.
struct Vermerk {
    std::string zeitpunkt; // ISO 8601
    std::string art;       // "Schnitt", "Turnierleitung", "Wertungsgericht", "Abschluss", …
    std::string text;
};

// Ausfall oder Ersatz eines Wertungsrichters im Ablauf (additiv 2026-12-25), gemerkt für die
// Rücknahme (kern/ablauf.h, nimmGerichtswechselZurueck). Reihenfolge = Eingabe.
struct Gerichtswechsel {
    int altId = 0;
    int neuId = 0;   // 0 = ohne Ersatz
    int abRunde = 0; // Index der ersten Runde, für die der Wechsel gilt
    std::vector<int> vorher, nachher; // Wertungsgericht des Turniers
    // Gruppen der schon angelegten Runden ab abRunde vor dem Wechsel (AJS bzw. WR-Gruppen, nur die Ids).
    struct Gruppen {
        int runde = 0;
        std::vector<std::vector<int>> ajs, wr;
        bool operator==(const Gruppen &) const = default;
    };
    std::vector<Gruppen> gruppen;
    std::string entschiedenVon; // Ersatz nach Turnierbeginn: Chairperson oder ohne sie, wer entschieden hat; sonst leer
    // In der damals laufenden Runde gestrichene Wertungen, für die Rücknahme (runde -1: nichts gestrichen).
    struct Gestrichen {
        int runde = -1;
        std::vector<int> wertungsrichterIds;    // Gericht der Runde vorher
        std::vector<int> startnummern;
        std::vector<std::vector<int>> werte;    // [Tanz][Paar]
        std::vector<std::string> liftTanz;      // Lifts, dazu gleich lang:
        std::vector<int> liftPaar;
        std::vector<int> kreuzsummen;           // nur Eingabeart::Kreuzsumme: die geleerten Summen
        std::vector<int> wrGruppen;             // Indizes der Gruppen, in denen er stand
        bool erfasst = false;
        bool ajs = false;                       // absolute Wertung: nur als ausgefallen markiert
        bool operator==(const Gestrichen &) const = default;
    } gestrichen;
    bool operator==(const Gerichtswechsel &) const = default;
};

struct Turnierablauf {
    Ablaufzustand zustand = Ablaufzustand::Unbestimmt;
    Ablaufschritt schritt = Ablaufschritt::Pruefung;
    int runde = -1;               // Index der Runde, an der der Ablauf steht (-1 = keine)
    std::string beginn;           // ISO 8601
    std::string ende;
    int zuschauer = 0;
    std::string vorkommnisse;     // besondere Vorkommnisse (Turnierbericht, C 16.3.2)
    std::string turnierrang;      // "I", "II" oder leer = aus dem Regelwerk nach Turnierform
    bool abweichungGenehmigt = false; // D 8.1.8: abweichende WR-Zahl genehmigt
    std::string genehmigungDurch;     // D 8.1.8: wer hat wann genehmigt (Freitext)
    int genehmigteZahl = 0;           // für so viele Wertungsrichter; 0 = Datei von vor dem 29.12.2026
    // D 7.2 verlangt Unterschriften nur bei papierhafter Durchführung. Vorgabe: Unterlagen
    // gehen in die ESV, Turnierleiter und Beisitzer signieren dort digital.
    bool papierhaft = false;
    bool unterschrieben = false;  // D 7.2: Unterlagen unterschrieben (wirkt nur bei papierhaft)
    bool zettelZurEinsendung = false; // C 16.6.1
    bool berichtErstellt = false;  // Turnierbericht in der Vorschau erzeugt (C 16.3.2)
    // Endergebnis zuletzt abgegeben, als so viele Stichrunden ausgewertet waren; -1 = noch keins (additiv 2026-12-26).
    int esvStichrunden = -1;
    bool esvErstellt = false;      // ESV-Ergebnisdatei gespeichert (Upload, digitale Signatur TL/BS in der ESV, D 7.2)
    // Beide additiv 2027-01-01. Angenommen: die ESV hat das Ergebnis angenommen, gilt nur mit esvErstellt.
    bool esvAngenommen = false;
    std::string wdsfHochgeladen; // Abdruck des zur WDSF hochgeladenen Ergebnisses, „offen“ = unvollständig
    // Nur im Speicher: Das Ergebnis hat sich geändert, die ESV-Dateien der mitgetanzten Turniere gelten nicht mehr
    // (setzePartnermerkerZurueck, kern/kombiniert.h).
    bool partnerVeraltet = false;
    bool ergebnislisteErstellt = false;
    std::vector<std::string> bestaetigtePunkte; // veraltet: früher abgehakte Abschlusspunkte; nur noch gelesen/geschrieben, wirkt nicht mehr
    std::vector<Vermerk> vermerke;
    std::vector<Gerichtswechsel> gerichtswechsel;
    // Gleichstand um den ersten Platz: für genau diese Startnummern bleibt er geteilt (keine Stichrunde).
    // Ändert eine Korrektur den Gleichstand, passt die Liste nicht mehr und die Entscheidung ist neu fällig.
    std::vector<int> platzGeteilt;
    std::vector<int> ajsAusgefallen; // absolute Wertung: für den Rest des Turniers ausgefallen (bleibt in seiner Gruppe)
};

// Kombiniertes Turnier (TSO F I 6.1/6.2; additiv 2026-12-21): steht nur am
// führenden Turnier, in dem gemeinsam getanzt wird. Die Meldungen der
// Partnerturniere wandern dorthin (Meldung::ursprungTurnierId); die
// Gegenrichtung wird abgeleitet (kern/kombiniert.h), damit jedes Turnier für
// sich (Netzabgleich) widerspruchsfrei ist.
struct Kombination {
    std::vector<int> mitTurnierIds; // Partnerturniere (TSO: genau eines, F I 6.2.3)
    std::string genehmigtVon;       // F I 6.2.7: wer genehmigt hat (Name, Funktion)
    std::string genehmigtAm;        // frei, z. B. "2027-03-14 09:30"
    bool gesetzt() const { return !mitTurnierIds.empty(); }
};

// Errechnete Kombination (TSO F I 6.8.3.2; kern/errechnetekombination.h, additiv
// 2026-12-27): Verweis auf ein Standard- und ein Lateinturnier. Das Ergebnis steht
// nicht in der Datei, es wird immer aus den beiden Turnieren gerechnet.
struct ErrechneteKombination {
    int id = 0;
    std::string titel; // leer = aus dem Standardturnier gebildet
    int standardId = 0;
    int lateinId = 0;
};

struct Turnier {
    int id = 0;
    std::string titel;
    // "TAF" oder leer: dann sagen Turnierform und Zulassung, ob DTV oder WDSF. Nie selbst
    // auswerten, sondern verbandDesTurniers fragen (kern/regelfassung.h). Additiv 2026-12-29.
    std::string verband;
    std::string wettbewerbsart; // "Einzel", "Formation", …; beim TAF die Disziplin ("Discofox")
    std::string turnierform;    // "OT", "LM", …
    std::string startgruppe;    // "Hgr.", "Jug.", …
    std::string startklasse;    // "D", "C", …
    std::string turnierart;     // "Standard", "Latein", …
    std::vector<std::string> taenze;
    std::string datum;       // ISO 8601, Beginn
    std::string uhrzeit;     // "HH:MM"
    std::string turnierNummer; // Verbands-Turniernummer (DTV, ESV); nicht die Nummer bei der WDSF
    // Nummer des Wettbewerbs bei der WDSF (additiv 2026-12-24). Ein WDSF-Turnier in
    // Deutschland hat beide Nummern. Lesen über wdsfWettbewerbsnummer (wdsf/wdsfimport.h).
    std::string wdsfNummer;
    WdsfZuordnung wdsfZuordnung; // Kennungen der Offiziellen, dazu Meldung::wdsfTeilnehmer (additiv 2026-12-25)
    std::string weltranglisteStand; // ISO-Datum der Rangliste hinter Meldung::weltranglistenplatz, leer = keine (additiv 2026-12-24)
    std::string kuerzel;
    std::string zulassung;   // z. B. "DTV offen"
    int flaecheId = 0;
    std::vector<Meldung> meldungen;
    std::vector<int> wertungsrichterIds; // Reihenfolge = Spalten der Wertung
    Rollen rollen;
    std::vector<Runde> runden;
    Losart losart = Losart::JeTanz; // Auswahl für das nächste Auslosen; es gilt losartDerRunde (kern/auslosung.h)
    bool losartGewaehlt = false;     // ausdrücklich gewählt, geht der Vorgabe des Regelwerks vor (additiv 2026-12-29)
    // --- Turnierablauf (additiv) ---
    Turnierablauf ablauf;
    std::vector<Stichrunde> stichrunden;
    std::vector<int> relegation;   // Startnummern, die bei dieser DM die Relegation tanzen (I 24.5, 25.5; additiv 2026-12-29)
    int meisterschaftsplaetze = 0; // zur Meisterschaft berechtigte Plätze (F I 6.5.6.1, I 11.2.4, 54.2.3); 0 = keine Qualifikation
    // Startgeld (additiv 2026-12-20): Gebühr je Meldung und Zuschlag für
    // Nachmeldungen; 0 = kein Startgeld (alte Dateien).
    Cent startgeld = 0;
    Cent nachmeldezuschlag = 0;
    Kombination kombination; // kombiniertes Turnier, nur am führenden Turnier (additiv 2026-12-21)
    // Zeitplan (additiv 2026-12-24)
    ZeitvorgabenTurnier zeitvorgaben;
    // So viele Paare erwartet der Veranstalter; nur für den Zeitplan und nur, bis zwei Paare
    // gemeldet sind (kern/zeitplan.h, planrunden). 0 = keine Angabe, dann vorläufig das kleinste Feld. Additiv 2026-12-27.
    int erwartetePaare = 0;
    Istzeit siegerehrungIst;
    // Aus der Veranstaltungsschnittstelle der ESV angelegt (additiv 2026-12-26).
    bool ausEsv = false;
    bool esvNachmeldung = false; // Nachmeldungen laut Startliste der ESV erlaubt
    std::string esvRanglistenId; // Rangliste zum Turnier laut ESV, z. B. „Hgr-Std“ (additiv 2026-12-30)
    // Wettbewerbsart, wie die ESV sie bei Solo und Duo Standard/Latein nennt („SoloMaennlich“ …); intern heißen sie
    // „SoloStdLat“ und „Synchro Duo“. Geht unverändert an die ESV zurück (additiv 2027-01-01).
    std::string esvWettbewerbsart;
    // Abgeschlossen mit einem Programmstand vor dem 30.12.2026: Hinter einem in Vor- oder Zwischenrunde Disqualifizierten
    // rückten die Paare auf. Das Ergebnis ist ausgehängt und gemeldet und bleibt so, bis das Turnier wieder geöffnet wird
    // (Entscheidung vom 2026-12-31). In der Datei steht das Gegenteil: "dqPlatzFrei" fehlt.
    bool dqAufruecken = false;
    std::vector<int> trickProbe; // Starter-Ids mit Verwarnung wegen Trickbegrenzung aus der Probe (G I 8.3.1, additiv 2026-12-27)
    // Nur WDSF-Turniere: Starter mit Startsperre laut ESV. Sie sind nicht gemeldet; die Liste verhindert, dass
    // die Startliste der WDSF sie wieder hereinbringt (additiv 2026-12-28).
    std::vector<Starter> esvGesperrt;
    // Digitale Startaufstellung (additiv 2026-12-28): laut Startliste der ESV möglich; je Team die letzte
    // gelieferte Aufstellung, auch aus einer Vorschau, für den Fall ohne Netz.
    bool digitaleAufstellung = false;
    std::vector<DigitaleAufstellung> letzteAufstellungen;
    // Neuere Startkarten, die jemand für dieses Turnier als geprüft bestätigt hat. Am Turnier, damit es auch vom
    // Arbeitsplatz aus geht (Starterdaten sind dort gesperrt).
    struct Startkarte {
        int starterId = 0, version = 0;
    };
    std::vector<Startkarte> startkarten;
    // Formation, Gruppe (additiv 2026-12-28): je Team, wer als Ersatz gemeldet ist, einmal für das ganze Turnier (kern/aufstellung.h).
    std::vector<Rundenaufstellung> ersatzleute;
    // Videovorlage dieses Turniers (additiv 2026-12-29): leer = die der Veranstaltung, "-" = Auslieferungszustand.
    std::string videovorlage;
    const Turnier *voll = nullptr; // Laufzeit, nicht gespeichert: wie Runde::voll
};

// Ohne Titel hieße ein Solo oder Synchro Duo Standard/Latein wie das Paarturnier
// derselben Klasse; deshalb steht die Art davor („Solo Jugend A Latein“). Sonst leer.
inline std::string artzusatz(const Turnier &t, const char *danach = "")
{
    return t.wettbewerbsart == "SoloStdLat" ? std::string("Solo") + danach
           : t.wettbewerbsart == "Synchro Duo" ? std::string("Synchro Duo") + danach
                                                 : std::string();
}

// Turnierart im Turniernamen. In der TAF gibt es je Turnierart mehrere Wettbewerbe derselben Klasse („Breaking Solo Girl“,
// „Breaking Solo Boy“); dort steht deshalb die Wettbewerbsart, die die Turnierart fast immer schon nennt.
inline std::string artImNamen(const Turnier &t)
{
    // Klasse E: ein Turnier je Tanz (TSO F I 3.2). Ohne den Tanz hießen alle derselben Startgruppe gleich.
    if (t.verband != "TAF" && t.startklasse == "E" && t.taenze.size() == 1)
        return t.taenze.front();
    if (t.verband != "TAF" || t.wettbewerbsart.empty())
        return t.turnierart;
    return t.wettbewerbsart.find(t.turnierart) != std::string::npos ? t.wettbewerbsart : t.wettbewerbsart + " " + t.turnierart;
}

struct Turnierstaette {
    std::string name;
    std::string anschrift;
    std::string plz;
    std::string ort;
};

// Reichweite einer Startnummer (kern/startnummern.h): die ganze Veranstaltung,
// ein Turnier oder ein Turniertag (JeTag additiv 2026-12-25).
enum class StartnummernModus { Einheitlich, JeTurnier, JeTag };

// Urkundendruck: komplett oder nur Textfelder „auf Vordruck“ (Abstände in mm).
struct Urkundeneinstellung {
    bool aufVordruck = false;
    double obenMm = 90;     // Abstand des ersten Textfelds vom oberen Blattrand
    double linksMm = 25;
    double rechtsMm = 25;
    std::string bildPfad;   // optional: eigenes Hintergrundbild/Logo (vom Nutzer gewählt)
};

// Check-in (Einstellungen je Veranstaltung).
enum class Nachmeldemodus { NichtErlauben, DirektEinchecken, NurEintragen };
struct Checkineinstellung {
    Nachmeldemodus nachmeldung = Nachmeldemodus::DirektEinchecken;
    bool entschuldigteEinchecken = false; // ein als entschuldigt vermerktes Paar doch einchecken
    // Geheimnis der Veranstaltung für den Zusatz der gedruckten Codes (checkin.h);
    // leer in alten Dateien, bis jemand Codes druckt oder ein Terminal koppelt.
    std::string codeSchluessel;
};

// Anwesenheit eines Wertungsrichters an einem Turniertag (Check-in, additiv
// 2026-12-20). Fehlt ein Eintrag, ist der Wertungsrichter an dem Tag offen.
enum class WrAnwesenheit { Offen, Anwesend, Abgemeldet };
struct WrCheckin {
    int wertungsrichterId = 0;
    std::string tag;            // ISO 8601, "2026-12-19"
    WrAnwesenheit zustand = WrAnwesenheit::Offen;
    std::string seit;           // ISO 8601, nur bei Anwesend
};

// Regelwerksfassungen einer Veranstaltung (kern/regelfassung.h). Leer = aus dem
// Datum abgeleitet (alte Dateien); beim Anlegen und Laden vorbelegt.
struct Regelwerksfassung {
    std::string tso;  // Kennung der DTV-Fassung, z. B. "2026", "2027"
    std::string wdsf; // Kennung der WDSF-Fassung, z. B. "2027"
    std::string taf;  // Kennung der TAF-Fassung; gespeichert nur mit einem TAF-Turnier (additiv 2026-12-29)
    // Reproduzierbarkeit: SHA-256 des kanonischen JSON der verwendeten Fassung,
    // bei eigenen Fassungen zusätzlich der vollständige Inhalt (eingebettet).
    std::string tsoPruefsumme;
    std::string wdsfPruefsumme;
    std::string tafPruefsumme;
    // Eingebetteter Inhalt (kanonisches JSON). Hat der Lader die Einbettung
    // abgelehnt (neueres Schema, unbekanntes Verfahren …), steht hier das
    // Objekt aus der Datei unverändert (kompaktes JSON); es wird samt
    // Kennzeichen und Prüfsumme so zurückgeschrieben, bis die Fassung bewusst
    // gewechselt wird (Regel-Engine-Entwurf 4.5, Muster „unverändert zurück“).
    std::string tsoInhalt;
    std::string wdsfInhalt;
    std::string tafInhalt;
    // Kennzeichen `<k>Mitgeliefert` wie in der Datei gelesen (ungeprüft); nur
    // zum unveränderten Zurückschreiben einer nicht geladenen Einbettung.
    // Ob es gilt, entscheidet der Lader (Regelwerk::mitgeliefertStand).
    bool tsoMitgeliefert = false;
    bool wdsfMitgeliefert = false;
    bool tafMitgeliefert = false;
    // Laufzeit, nicht gespeichert: eingebettete Fassung beim Laden abgelehnt
    // (Meldung des Laders); die Oberfläche zeigt das beim Öffnen an.
    std::string tsoEinbettungFehler;
    std::string wdsfEinbettungFehler;
    std::string tafEinbettungFehler;
    // Laufzeit, nicht gespeichert: Einbettung geladen, aber Auffälligkeit
    // (gespeicherte Prüfsumme passt nicht zum Inhalt, Kennzeichen
    // „mitgeliefert“ ohne installierte mitgelieferte Fassung). Hinweis beim Öffnen.
    std::string tsoEinbettungHinweis;
    std::string wdsfEinbettungHinweis;
    std::string tafEinbettungHinweis;
};

// Startgeld-Buchung (additiv 2026-12-20). Je STARTER, nicht je Meldung: Ein
// Paar zahlt am Check-in einmal für alle seine Meldungen; Buchungen hängen so
// nicht an der Sperre eines Turniers (Mehrplatz). Buchungen werden nie
// geändert oder gelöscht; eine Rücknahme ist eine Gegenbuchung mit negativem
// Betrag, die in `ruecknahmeVon` die Kennung der zurückgenommenen nennt.
enum class Zahlart { Bar, Ueberweisung, Sonstige };
struct Zahlung {
    std::string kennung;      // eindeutig in der Veranstaltung (z. B. UUID)
    int starterId = 0;
    Cent betrag = 0;          // > 0 Zahlung, < 0 nur als Rücknahme
    Zahlart art = Zahlart::Bar;
    std::string zeitpunkt;    // ISO 8601
    std::string rechner;      // Name des kassierenden Rechners
    std::string benutzer;     // angemeldeter Benutzer des Rechners
    std::string ruecknahmeVon; // Kennung der zurückgenommenen Buchung, sonst leer
    std::string vermerk;      // frei, optional
};

// Kennung einer mitgelieferten Videovorlage: Sie liegt im Programm, in der Datei steht nur dieser Verweis
// (app/videosaetze.h, additiv 2026-12-29).
inline constexpr char kVideosatz[] = "satz:";
inline bool istVideosatz(const std::string &kennung) { return kennung.rfind(kVideosatz, 0) == 0; }

// Eine Videovorlage, wie sie in der Veranstaltungsdatei steht.
struct Videovorlagedaten {
    std::string kennung;
    std::string name;
    std::string inhalt; // JSON der Vorlage (videovorlage.h)
    bool operator==(const Videovorlagedaten &) const = default;
};

// Was der Anwender von einem Vorschlag des KI-Assistenten übernommen oder zurückgenommen hat
// (additiv 2026-12-27, ADR-37). Der Assistent selbst schreibt nie in die Veranstaltung.
struct Assistenteintrag {
    std::string zeitpunkt; // ISO 8601
    std::string bereich;   // "Videoeinblendungen", "Vorbereitung"
    std::string aktion;    // "übernommen", "zurückgenommen"
    std::string text;      // was, deutsch
    bool operator==(const Assistenteintrag &) const = default;
};

// Woher die Veranstaltung in der ESV stammt und wie aktuell ihre Startliste ist
// (additiv 2026-12-26, esv/esvimport.h).
struct EsvStand {
    int veranstaltung = 0; // ID der Veranstaltung in der ESV; 0 = nicht aus der ESV
    int status = -1;       // Meldestand: 0 nicht begonnen, 1 nicht final, 2 final; -1 = nicht geliefert
    std::string geladen;   // ISO 8601, letzter Abruf der Startliste
    bool operator==(const EsvStand &) const = default;
};

// Live-Dienst HeatDraw (additiv 2027-01-02, docs/heatdraw.md). `eventId` ist zufällig und vertraulich: Alle Installationen
// teilen sich ein Token, wer sie kennt, könnte die Veranstaltung überschreiben. Sie steht deshalb in keiner Ausgabe.
struct HeatdrawZuordnung {
    std::string fuer;    // Veranstaltung::kennung, für die das gilt; eine Kopie hat eine neue und bekommt eine eigene eventId.
                         // Leer: noch nichts entschieden, es gilt die Vorgabe des Programms (an)
    std::string eventId; // UUID
    bool an = false;
    bool test = false;       // als Testveranstaltung senden; gehört fest zur eventId
    bool offizielle = false; // auch die Einsätze der Offiziellen
    bool operator==(const HeatdrawZuordnung &) const = default;
};

// Mehrplatzbetrieb: welche Stände der Hauptrechner von wem angenommen oder an wen vergeben hat (app/netzbetrieb.h).
// Steht in der Datei, damit auch eine Kopie oder Sicherung davon weiß: Fehlt ein bestätigter Stand hier, ist die Datei älter.
struct Netzstand {
    std::uint64_t amtszeit = 0; // der letzten Bereitstellung
    std::map<int, std::map<std::string, std::string>> staende; // Turnier -> Rechnerkennung -> Prüfsumme des letzten Stands, von dort geschickt mit „/Auftragsnummer“
    std::map<std::string, std::string> checkins; // Rechnerkennung -> „Amtszeit/Auftragsnummer“ der letzten von dort gebuchten Check-in-Buchung
    std::map<std::string, std::string> teams;    // ebenso für die letzte von dort übernommene Aufstellung
    bool operator==(const Netzstand &) const = default;
};

struct Veranstaltung {
    // Stabile Veranstaltungskennung (UUID) für den Mehrplatzbetrieb; leer =
    // noch keine (alte Datei, wird beim nächsten Speichern vergeben).
    std::string kennung;
    std::string titel;
    std::string datumVon; // ISO 8601, "2026-12-19"
    std::string datumBis;
    Regelwerksfassung regelwerk; // maßgebliche Fassungen (ADR 2026-12-19)
    Turnierstaette turnierstaette;
    Verein veranstalter;
    Verein ausrichter;
    StartnummernModus startnummernModus = StartnummernModus::Einheitlich;
    // Große Veranstaltungen (additiv 2026-12-25): dreistellige Nummern nur an Starter,
    // die ein WDSF-Turnier tanzen; alle übrigen ab `startnummernUebrigeAb`.
    bool startnummernWdsfZuerst = false;
    int startnummernUebrigeAb = 1000;
    // Zählung bei 100 statt bei 1 (WDSF: 10) beginnen, solange der Nummernkreis in 100 bis 999
    // passt (additiv 2026-12-29).
    bool startnummernDreistellig = false;
    // Aufstiegspunkte und Platzierungen berechnen und anzeigen. Vorgabe aus:
    // ab 2027 rechnet der Verband sie nach dem Upload (Nutzer, 2026-12-19).
    bool aufstiegBerechnen = false;
    Urkundeneinstellung urkunden;
    // Designer (kern/layout.h, additiv 2026-12-20): Layout-Profile für
    // Urkunden und Startnummern, ihre eingebetteten Bilder und das je Art
    // gewählte Profil (Kennung; leer = Urkunde: feste Ausgabe, Startnummer:
    // Standardvorlage; feste Startnummern-Vorlagen siehe kern/layout.h).
    std::vector<Layout> layouts;
    std::vector<LayoutBild> layoutBilder;
    std::string urkundenLayout;
    std::string startnummernLayout;
    // Bild in der Werbefläche der WDSF-Startnummern (Kennung in layoutBilder;
    // leer = Kopfzeile als Text). Additiv 2026-12-25.
    std::string startnummernWerbebild;
    // Videovorlagen (app/videovorlage.h, additiv 2026-12-24): eigene Gestaltung
    // der Einblendungen samt Bildern und Schriften und die gewählte Vorlage
    // (Kennung; leer = Auslieferungszustand). Für den Kern nur Text.
    std::vector<Videovorlagedaten> videovorlagen;
    std::string videovorlage;
    std::vector<Assistenteintrag> assistentProtokoll; // durch Assistent vorgeschlagen (additiv 2026-12-27)
    Checkineinstellung checkin;
    std::vector<WrCheckin> wrCheckin; // Wertungsrichter je Tag (additiv 2026-12-20)
    std::vector<Starter> starter;
    std::vector<Wertungsrichter> wertungsrichter;
    std::vector<Funktionaer> funktionaere;
    std::vector<Flaeche> flaechen;
    std::vector<Panel> panels;
    std::vector<Turnier> turniere;
    std::vector<ErrechneteKombination> errechneteKombinationen; // additiv 2026-12-27
    std::vector<Zahlung> zahlungen; // Startgeld-Buchungen (additiv 2026-12-20)
    EsvStand esv;                   // additiv 2026-12-26
    HeatdrawZuordnung heatdraw;     // additiv 2027-01-02
    // Kennwort der Chairperson, nur gesalzen und gestreckt (daten/chairkennwort.h; WDSF-Zertifizierung
    // 1.1 bis 1.3): Bei WDSF-Turnieren öffnet nur es abgeschlossene Wertungen. Additiv 2026-12-26.
    struct ChairKennwort {
        std::string salz, wert; // hexadezimal; leer = nicht gesetzt
        int durchlaeufe = 0;
    } chairKennwort;
    Netzstand netz;                 // Mehrplatz (additiv 2026-12-30)
    bool alteZaehlung = false;      // Laufzeit: Datei eines Programmstands, der nicht Angetretene noch mitzählte (Feld „zaehlung“ fehlt)
    Zeitplan zeitplan;              // Zeitplan je Tag und Fläche (additiv 2026-12-24, kern/zeitplan.h)
    const Veranstaltung *voll = nullptr; // Laufzeit, nicht gespeichert: wie Runde::voll
};

} // namespace tz

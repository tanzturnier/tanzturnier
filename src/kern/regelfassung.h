// Regelwerksfassungen (ADR „Regelwerksfassung je Veranstaltung“ und
// „Regelwerk als Daten, Verfahren als Code“, 2026-12-19).
//
// Jede Veranstaltung läuft nach einer Fassung der DTV-TSO und einer Fassung
// der WDSF Competition Rules (Veranstaltung::regelwerk). Beim Anlegen bestimmt
// das Datum die Vorgabe; danach gilt die gespeicherte Fassung, nicht das Datum.
//
// Der Katalog ergibt sich aus den geladenen Regeldateien (regelwerk/*.json als
// mitgelieferte Ressourcen, eigene Fassungen aus dem Benutzerordner,
// eingebettete Fassungen aus Veranstaltungsdateien); der Ladecode in
// src/daten meldet sie hier an. Der Kern fragt nie nach einer Kennung, sondern
// liest die Werte aus dem Regelwerk des Turniers (regelnDesTurniers).
//
// Neue Fassung: Regeldatei nach docs/regelwerk-format.md anlegen; Code ist nur
// nötig, wenn ein neues Rechenverfahren (Kennung) hinzukommt.
#pragma once

#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <array>
#include <string>
#include <vector>

namespace tz {

// TAF = The Actiondance Federation Germany e.V. (docs/wettbewerbsarten/taf-discofox.md).
//
// Drei Verbände: „nicht WDSF“ heißt nicht „DTV“. Was aus der TSO kommt oder die
// ESV betrifft, fragt nach DTV; was nur die WDSF kennt, nach WDSF. Die Prüfung
// tst_taf::keineFrageNachNichtWdsf hält die Schreibweise fest.
enum class Verband { DTV, WDSF, TAF };
inline constexpr std::array<Verband, 3> kVerbaende{Verband::DTV, Verband::WDSF, Verband::TAF};

const char *verbandKennung(Verband v);           // "DTV", "WDSF", "TAF"
bool verbandAusKennung(const std::string &s, Verband &v);

// Felder eines Verbands in Regelwerksfassung: v.regelwerk.*fassungsfelder(Verband::TAF).inhalt
struct Fassungsfelder {
    const char *schluessel; // Anfang der Feldnamen in der Datei: "tso", "wdsf", "taf"
    std::string Regelwerksfassung::*kennung;
    std::string Regelwerksfassung::*pruefsumme;
    std::string Regelwerksfassung::*inhalt;
    bool Regelwerksfassung::*mitgeliefert;
    std::string Regelwerksfassung::*einbettungFehler;
    std::string Regelwerksfassung::*einbettungHinweis;
};
const Fassungsfelder &fassungsfelder(Verband v);

struct Regelfassung {
    Verband verband = Verband::DTV;
    std::string kennung;    // "2026", "2027"
    std::string name;       // Anzeige, z. B. "TSO 2027"
    std::string gueltigAb;  // ISO 8601, leer = unbegrenzt
    std::string gueltigBis; // ISO 8601, leer = unbegrenzt
    Regelherkunft herkunft = Regelherkunft::Mitgeliefert;
    std::string basiertAuf;
};

// --- Katalog (vom Ladecode gefüllt) -----------------------------------------
// Threads: Geändert wird der Katalog nur im Thread der Oberfläche; dort darf er
// ohne Weiteres gelesen werden. Ein Arbeits-Thread hält beim Rechnen eine
// Regelkataloglesung (planeHtmlExport tut das selbst), so lange wartet jede
// Änderung. Verweise auf Regelwerke gelten dort nur bis zu ihrem Ende.
class Regelkataloglesung {
public:
    Regelkataloglesung();
    ~Regelkataloglesung();
    Regelkataloglesung(const Regelkataloglesung &) = delete;
    Regelkataloglesung &operator=(const Regelkataloglesung &) = delete;
};
// Fasst mehrere Änderungen zusammen (Entfernen und Neueinlesen): Kein anderer
// Thread sieht den Zustand dazwischen. Darf geschachtelt werden.
class Regelkatalogaenderung {
public:
    Regelkatalogaenderung();
    ~Regelkatalogaenderung();
    Regelkatalogaenderung(const Regelkatalogaenderung &) = delete;
    Regelkatalogaenderung &operator=(const Regelkatalogaenderung &) = delete;
};

// Meldet ein geprüftes Regelwerk an. Mitgelieferte und eigene Fassungen
// ersetzen eine gleichnamige gleicher Herkunft; eingebettete werden über ihre
// Prüfsumme gefunden und erscheinen nicht im Katalog. false: eine eigene
// Fassung würde eine mitgelieferte überdecken (abgelehnt).
bool registriereRegelwerk(Regelwerk r, std::string *fehler = nullptr);
// Entfernt alle Fassungen der Herkunft (z. B. vor dem Neueinlesen eigener).
void entferneRegelwerke(Regelherkunft herkunft);
// Alle angemeldeten Fassungen (ohne eingebettete), je Verband nach gültigAb.
std::vector<const Regelwerk *> angemeldeteRegelwerke();

// Alle bekannten Fassungen, je Verband aufsteigend nach gültigAb.
std::vector<Regelfassung> regelfassungen();
// Angemeldetes Regelwerk; mit `pruefsumme` bevorzugt die exakt gleiche
// Fassung (auch eingebettete). nullptr = nicht geladen.
const Regelwerk *findeRegelwerk(Verband verband, const std::string &kennung, const std::string &pruefsumme = {});
bool fassungBekannt(Verband verband, const std::string &kennung);
// Neueste Fassung des Verbands (nach gültigAb, nur mitgelieferte).
std::string neuesteFassung(Verband verband);
// Fassung, die am `datum` (ISO 8601) gilt (nur mitgelieferte); leer/ungültig: die neueste.
// Nutzervorgabe (2026-12-19): „solange es kein aktuelles Regelwerk gibt, gilt
// immer das letzte vorhandene“. Passt keine Fassung zum Datum, gilt
//  - nach dem Ende der jüngsten Fassung: die jüngste (ein `gueltigBis` lässt
//    eine Veranstaltung nie ohne Regelwerk),
//  - in einer Lücke zwischen zwei Fassungen: die letzte, die vor dem Datum begann,
//  - vor der ältesten: die älteste.
// `ersatz` und `hinweis` kennzeichnen diese Fälle (ruhiger Hinweis, kein Sperrgrund).
struct Fassungswahl {
    std::string kennung;  // leer = keine mitgelieferte Fassung des Verbands
    bool ersatz = false;  // keine Fassung deckt das Datum ab
    std::string hinweis;  // Text für die Oberfläche, leer ohne Ersatz
};
Fassungswahl waehleFassungFuerDatum(Verband verband, const std::string &datum);
// Kennungen sind freie Zeichenketten ("2027", "2027-07"); maßgeblich für die
// Auswahl ist allein gültigAb (tagesgenau), mehrere Fassungen je Jahr sind
// erlaubt. Gleiches gültigAb zweier mitgelieferter Fassungen lehnt
// registriereRegelwerk ab. Warnungen für überlappende Gültigkeit (gültigBis
// nach dem Beginn der nächsten; dort gilt die spätere), leer = keine.
std::vector<std::string> pruefeFassungsfolge();
std::string fassungFuerDatum(Verband verband, const std::string &datum);
// Anzeigename ("TSO 2027"); unbekannt: die Kennung.
std::string fassungsName(Verband verband, const std::string &kennung);

// Datum, aus dem die Vorgabe abgeleitet wird: erster Veranstaltungstag, sonst
// das früheste Turnierdatum, sonst leer.
std::string bezugsdatum(const Veranstaltung &v);
// Leere Fassungen aus dem Bezugsdatum vorbelegen (Anlegen, alte Dateien, Import).
void belegeRegelwerkVor(Veranstaltung &v);
// Gespeicherte Fassung der Veranstaltung (leer: aus dem Datum abgeleitet).
std::string tsoFassung(const Veranstaltung &v);
std::string wdsfFassung(const Veranstaltung &v);
std::string fassungDerVeranstaltung(const Veranstaltung &v, Verband verband);
// Verbände, deren Fassung zur Veranstaltung gehört: DTV und WDSF immer, TAF nur
// mit einem TAF-Turnier. Alle anderen Dateien bleiben so, wie sie ohne TAF waren.
std::vector<Verband> verbaendeDerVeranstaltung(const Veranstaltung &v);
// Liegen die beiden Daten in verschiedenen TSO-Fassungen?
bool fassungsgrenze(const std::string &datumAlt, const std::string &datumNeu);

// Verband eines Turniers: TAF, wenn es so gekennzeichnet ist (Turnier::verband);
// WDSF, wenn Turnierform oder Zulassung mit „WDSF“ beginnen; sonst DTV.
Verband verbandDesTurniers(const Turnier &t);
// Geht das Ergebnis an die ESV des DTV? DTV-Turniere und aus der ESV geladene WDSF-Turniere (dann an beide
// Verbände), nicht der Breitensport. Sagt nichts über die TSO: Die gilt nur beim DTV.
bool meldetAnEsv(const Turnier &t);
// Wie der Verband die Leitung nennt: „Turnierleiter“, beim TAF „Supervisor“ (J.1).
// Beide stehen in Rollen::turnierleiterId.
std::string leiterbezeichnung(const Turnier &t);
// Gehört zur Leitung ein Beisitzer? Nur nach der TSO.
bool beisitzerVorgesehen(const Turnier &t);
// Ist als Beisitzer nur der Turnierleiter eingetragen? Dann ist die Leitung in einer Hand.
bool nurTurnierleiterAlsBeisitzer(const Turnier &t);
// Nummer der Person beim Verband des Turniers: bei einem WDSF-Turnier die MIN,
// bei einem TAF-Turnier keine, sonst die DTV-ID. Fehlt sie, die jeweils andere (ältere Dateien führen nur
// ein Feld; ausländische Wertungsrichter haben oft nur die MIN).
std::string verbandsnummer(const Wertungsrichter &w, const Turnier &t);
std::string verbandsnummer(const Funktionaer &f, const Turnier &t);
struct TurnierRegelwerk {
    Verband verband = Verband::DTV;
    std::string fassung; // Kennung
    std::string name;    // Anzeige
};
TurnierRegelwerk regelwerkDesTurniers(const Veranstaltung &v, const Turnier &t);
// Regelwerk für die Rechenregeln eines Turniers: eingebettete Fassung (über die
// gespeicherte Prüfsumme), sonst die angemeldete gleicher Kennung. Ist keine
// geladen, ein Platzhalter mit `fehlt = true` und leeren Regeldaten – nie
// stillschweigend eine andere Fassung (regelwerkFehlt liefert die Meldung).
// Hat die Wettbewerbsart eigene Regeln (`regeln` an der Art, z. B. Solo nach TSO
// F III), stehen in `regeln` die der Art; alles andere ist gleich.
const Regelwerk &regelnDesTurniers(const Veranstaltung &v, const Turnier &t);
const Regelwerk &regelnDerVeranstaltung(const Veranstaltung &v, Verband verband);
// Meldung, wenn das Regelwerk des Turniers nicht geladen ist; sonst leer.
std::string regelwerkFehlt(const Veranstaltung &v, const Turnier &t);
// Zeile für Fußzeile/Bericht: „nach TSO 2027“ bzw. bei eigenen Fassungen
// „nach angepasstem Regelwerk <Name> (Basis TSO 2027)“. Beim TAF „ausgewertet mit
// Regeldatei <Name>“: „nach TAF Reglement“ dürfen sich nur genehmigte Turniere
// nennen (I.1), und ob eine Genehmigung vorliegt, weiß das Programm nicht.
std::string regelwerkVermerk(const Veranstaltung &v, const Turnier &t);
std::string regelwerkVermerk(const Regelwerk &r);
// Ohne „nach“: „TSO 2027“ bzw. „angepasstes Regelwerk <Name> (Basis TSO 2027)“.
std::string regelwerkAnzeige(const Regelwerk &r);
// Läuft das Turnier nach einer mitgelieferten Fassung?
bool mitgelieferteFassung(const Veranstaltung &v, const Turnier &t);

// Abweichung zwischen gespeichertem und installiertem Stand einer Fassung
// beim Öffnen (Regel-Engine-Entwurf 4.4, arc42 8.2a). Nur Daten; Rückfrage
// und Hinweis zeigt die Oberfläche.
enum class Standabweichung {
    NurTexte,           // gespeicherter Stand liegt vor, Rechengrundlage gleich (nur kommentar/hinweis geändert)
    GespeicherterStand, // gespeicherter Stand liegt vor (eingebettet), Rechengrundlage verschieden: Rückfrage
    StandFehlt,         // nur Prüfsumme gespeichert (Altdatei) oder Einbettung abgelehnt: installierte gilt, Hinweis
};
struct Regelstandabweichung {
    Verband verband = Verband::DTV;
    std::string kennung;
    std::string name;                         // Anzeigename der installierten Fassung
    Standabweichung art = Standabweichung::StandFehlt;
    const Regelwerk *gespeichert = nullptr;   // nur bei NurTexte/GespeicherterStand
    const Regelwerk *installiert = nullptr;
    std::string einbettungFehler;             // Meldung des Laders, falls die Einbettung abgelehnt wurde
};
// Je Verband, dessen gespeicherte Prüfsumme nicht zur installierten Fassung
// gleicher Kennung passt. Leer: alles gleich, nichts gespeichert oder Fassung
// nicht installiert (dann bleibt es beim Platzhalter bzw. der eingebetteten).
std::vector<Regelstandabweichung> pruefeRegelstand(const Veranstaltung &v);

// Dateiname der mitgelieferten Regeldaten: "dtv-tso-2027.json", "wdsf-2027.json", "taf-2027.json".
std::string regelwerkDatei(Verband verband, const std::string &kennung);

} // namespace tz

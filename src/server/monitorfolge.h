// Bildschirmfolge des Saalmonitors (Rotation): Welche Listen ein Bildschirm im
// Saal, Foyer oder in der Umkleide ohne Bedienung reihum zeigt. Reine
// Funktion ohne HTTP; der Webserver liefert das Ergebnis unter /api/monitor.
//
// Schutz vor vorzeitiger Veröffentlichung (docs/saalmonitor.md):
// - Qualifizierte/Ausgeschiedene nur, wenn die Entscheidung feststeht (die
//   Folgerunde ist angelegt), nie für eine Endrunde.
// - Ergebnis nur bei Ablaufzustand „abgeschlossen“ und vollständig,
//   fehlerfrei auswertbarer Endrunde (Kreuze/Skating).
// - Ablaufzustand „unbestimmt“ (alte Dateien): über turnierstand(); laufende
//   Turniere ohne geführten Ablauf zeigen nichts.
// - Die Bildschirme enthalten nur Anzeigetexte und Startnummern: keine
//   Wertungen, Kreuzsummen, Verbands-IDs oder Daten nicht gezeigter Turniere.
#pragma once

#include "kern/kombiniert.h"
#include "kern/modell.h"

#include <QJsonObject>
#include <QString>
#include <QUrlQuery>

#include <string>
#include <vector>

namespace tz {

enum class Bildschirmart { Titel, Auslosung, Qualifizierte, Ausgeschiedene, Ergebnis, Startliste, Zeitplan };

// Kennung im JSON ("titel", "auslosung", …).
const char *bildschirmartKennung(Bildschirmart a);

struct Monitorauswahl {
    std::vector<int> turnierIds; // leer = Automatik (Turniere des Tages)
    int flaecheId = 0;           // nur Automatik; 0 = alle Flächen
    bool titel = true;
    bool auslosung = true;
    bool qualifizierte = true;
    bool ausgeschiedene = false;
    bool ergebnis = true;
    bool startliste = true;      // nur bei ausdrücklicher Turnierwahl
    bool zeitplan = false;       // nächste Blöcke des veröffentlichten Zeitplans, je Fläche ein Bildschirm
    bool englisch = false;       // Rundennamen im Zeitplan; den Rest übersetzt antwortsprache.h
    // Anzeigedauer in Sekunden je Art.
    int dauerTitel = 8;
    int dauerAuslosung = 15;
    int dauerQualifizierte = 15;
    int dauerAusgeschiedene = 12;
    int dauerErgebnis = 15;
    int dauerStartliste = 12;
    int dauerZeitplan = 15;
    int zeilen = 0; // Zeilen je Bildschirm; Raster: zeilen × kNummernJeZeile. 0 = Vorgabe (kZeilenRaster, kZeilenNamen)
    int letzteAbgeschlossene = 3; // Automatik: höchstens so viele abgeschlossene Turniere
};

// Vorgaben: Startnummernraster und Zeitplan; Listen mit Namen in großer Schrift, sonst verkleinert sie der Browser.
inline constexpr int kZeilenRaster = 12;
inline constexpr int kZeilenNamen = 8;

// Startnummern je Rasterzeile; begrenzt, wie viele Nummern ein Bildschirm trägt.
inline constexpr int kNummernJeZeile = 8;

struct Monitorgruppe {
    std::string name; // "Gruppe 1"
    std::vector<int> nummern;
};

struct Monitorzeile {
    std::string platz; // nur Ergebnis ("1.", "7.–9."), sonst leer
    int startnummer = 0;
    std::string name;
    std::string verein;
};

struct Monitorblock { // Zeitplan
    std::string zeit;    // "15:30"
    std::string turnier; // leer bei freien Blöcken
    std::string text;
    bool laeuft = false;
};

struct Bildschirm {
    Bildschirmart art = Bildschirmart::Titel;
    int dauer = 10; // Sekunden
    std::string turnier; // Turniertitel (leer beim Titelbildschirm)
    std::string ueberschrift;
    std::string untertitel;
    std::vector<Monitorgruppe> gruppen; // Auslosung
    std::vector<int> nummern;           // Qualifizierte
    std::vector<Monitorzeile> zeilen;   // Ausgeschiedene, Ergebnis, Startliste
    std::vector<Monitorblock> bloecke;  // Zeitplan
    int teil = 1;   // Seite innerhalb der Liste (geteilte Listen)
    int teile = 1;
    bool englisch = false; // Turnier nach WDSF: eigene Sprache (R2-MOD-3)
};

struct Monitorfolge {
    std::string titel; // Veranstaltungstitel (auch für die leere Tafel)
    std::vector<Bildschirm> bildschirme;
};

// Anzeigetitel wie im Turnierfenster: eigener Titel (ohne vorangestelltes
// Turnierdatum „TT.MM.“), sonst Startgruppe, -klasse und Turnierart, sonst
// „Turnier <id>“. Auch für Digi-Kopf, Digi-Verwaltung und Digi-Protokoll.
std::string turnierTitel(const Turnier &t);
// R2-MT-14: Heißt ein Turnier anderer Turnierform sonst genauso, steht die Turnierform dahinter.
std::string turnierTitel(const Veranstaltung &v, const Turnier &t);

// Platz im eigenen Turnier eines kombinierten Turniers, mit „D“ bei
// Disqualifikation wie `platzMitStatus`.
std::string teilplatzText(const Gesamtergebnis &g, const Teilzeile &z);

// Ergebnisse je Turnier, wenn sie alle Starter von `g` enthalten; sonst leer
// (nicht kombiniert oder ein Partnerturnier fehlt in der Datei).
std::vector<Teilergebnis> vollstaendigeTeilergebnisse(const Veranstaltung &v, const Turnier &t, const Gesamtergebnis &g);
// Letzte Runde ist eine vollständig und fehlerfrei auswertbare Endrunde.
bool endrundeAuswertbar(const Turnier &t);
// Ablaufzustand „abgeschlossen“ (alte Dateien: über turnierstand).
bool turnierAbgeschlossen(const Turnier &t);
// Darf das Ergebnis öffentlich erscheinen? Ablaufzustand „abgeschlossen“
// (alte Dateien über turnierstand) und auswertbare Endrunde. Gilt für die
// Rotation und für /api/turnier/<id>/ergebnis.
bool ergebnisFreigegeben(const Turnier &t);

// `jetzt`: ISO-Zeit; das Datum gilt für die Automatik, die Uhrzeit für den Zeitplan.
Monitorfolge monitorfolge(const Veranstaltung &v, const Monitorauswahl &auswahl, const std::string &jetzt);

// Parameter von /api/monitor: turniere=1,2,3, flaeche=<id>,
// listen=auslosung,qualifizierte,ausgeschiedene,ergebnis,titel[,startliste,zeitplan],
// zeilen=<n>. Ungültiges fällt still auf die Vorgabe zurück, Werte werden begrenzt.
Monitorauswahl monitorauswahlAus(const QUrlQuery &q);

// JSON der Folge ohne Version: {"titel": …, "bildschirme": […]}.
QJsonObject monitorJson(const Monitorfolge &f);
// Stabile Kennung über den Inhalt (SHA-256 der kompakten JSON-Form, gekürzt).
// Ohne die Blöcke des Zeitplans: Ihre Zeiten rücken jede Minute weiter, die
// Rotation soll deswegen nicht von vorn beginnen.
QString monitorVersion(const Monitorfolge &f);

} // namespace tz

// Druck von Listen: Katalog aller Druckstücke je Veranstaltung, Turnier und
// Runde, ihre Erzeugung als Dokument und das Zeichnen auf Drucker oder PDF.
//
// Zwei Schritte, damit Inhalt und Darstellung getrennt prüfbar sind:
//   1. Aus Veranstaltung + Druckauftrag ein `Dokument` bauen (reine Daten:
//      Kopfzeilen, Abschnitte mit Spalten und Zeilen, Hinweise). Ob eine Liste
//      gedruckt werden kann, sagt `Dokument::fehler` – dieselbe Prüfung nutzt
//      die Verfügbarkeit im Druckdialog.
//   2. Das Dokument mit `drucke` auf ein QPagedPaintDevice zeichnen – dieselbe
//      Funktion arbeitet auf QPrinter (Drucker, Vorschau) und QPdfWriter.
//      A4 hoch oder quer, Kopf (Veranstaltung, Turnier, Runde) und Fuß (Seite
//      x von y, Druckzeit) auf jeder Seite, Seitenumbruch mit wiederholtem
//      Tabellenkopf.
//
// Auslosungen werden hier nie erzeugt: Listen, die Gruppen brauchen, nehmen
// die in der Runde gespeicherte Auslosung (Runde::auslosung).
#pragma once

#include "kern/ablaufplan.h"
#include "kern/digivergleich.h"
#include "kern/regelwerk.h"

#include "kern/modell.h"

#include <algorithm>
#include <vector>

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QPair>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QStringList>

#include <memory>
#include <optional>
#include <vector>

class QPagedPaintDevice;
class QPaintDevice;
class QPainter;

namespace tz {

// Überschrift des Abschnitts „Regelgrundlage“ im Turnierbericht (Regel-Engine
// Schritt 8: Fassung, Revision, Ablauf, Bausteine je Runde). Der Vergleichslauf
// klammert genau diesen Abschnitt aus (Byte-Referenz von vor Schritt 8).
inline constexpr const char *kAbschnittRegelgrundlage = "Regelgrundlage";

// Sprache der gedruckten Texte: ausdrückliche Druckoption, unabhängig
// von der Oberflächensprache. Deutsch ist die Vorgabe; die deutsche Ausgabe
// ist dieselbe wie ohne Sprachwahl. Englisch übersetzt feste Texte, Tänze,
// Startgruppen, Turnierarten und Rundennamen (siehe kern/begriffe.h) und
// schreibt Datum und Zahlen englisch. Erfasste Daten (Namen, Vereine,
// Vermerke) bleiben wie erfasst; in Turniertiteln werden nur Startgruppen
// und Turnierarten übersetzt. Fehlermeldungen
// (`Dokument::fehler`) und Listennamen im Katalog bleiben deutsch, weil sie in
// der Oberfläche erscheinen.
enum class DruckSprache { Deutsch, Englisch };

struct Spalte {
    QString titel;
    double breite = 1;                // relativ zu den anderen Spalten
    bool rechtsbuendig = false;       // Zahlen rechts, Text links
    bool zentriert = false;
};

// Hervorhebung einer einzelnen Zelle (Wertungsabweichungen).
struct Zellstil {
    int ton = 0;                      // 0 ohne, 1 hellgrau, 2 grau, 3 schwarz mit weißer Schrift
    bool fett = false;
    bool durchgestrichen = false;
};

struct Zeile {
    QStringList zellen;
    bool hervorheben = false;         // fett, z. B. entscheidende Werte
    bool trenner = false;             // Zwischenzeile über die ganze Breite (erste Zelle), z. B. „Gruppe 2“
    bool linieDavor = false;          // waagerechte Linie über der Zeile (Tabellen mit Spaltenlinien)
    QHash<int, Zellstil> stile;       // je Spaltenindex; fehlt: normale Zelle
};

struct Abschnitt {
    QString ueberschrift;             // leer: keine Überschrift
    QStringList kopfzeilen;           // Textzeilen zwischen Überschrift und Tabelle
    QList<Spalte> spalten;            // leer: keine Tabelle
    QList<QPair<QString, int>> spaltengruppen; // zweite Kopfzeile darüber: Titel und Zahl der Spalten (leer: keine)
    QList<Zeile> zeilen;
    QStringList hinweise;             // Fußnoten unter der Tabelle
    QStringList unterschriften;       // je Eintrag eine Unterschriftslinie mit Beschriftung
    // Am Gerät geleistete Unterschrift über der ersten Linie: Striche x0,y0,x1,y1 … im Feld 1000 × 300.
    std::vector<std::vector<int>> unterschriftStriche;
    bool zusammenhalten = false;      // passt er noch auf eine Seite, nicht umbrechen
    bool neueSeite = false;           // beginnt immer auf einer neuen Seite
    bool vollstaendig = false;        // Text der Tabelle nie kürzen: Zeilen beliebig hoch, notfalls über mehrere Seiten
    bool gitter = false;              // Zellen umrandet (Formular zum Ausfüllen)
    bool spaltenlinien = false;       // feine graue Linien zwischen den Spalten, unten abgeschlossen (Wertungstabellen)
    bool schnittlinie = false;        // danach gestrichelte Linie über das Blatt (Streifen zum Abschneiden)
    double zeilenFaktor = 1.0;        // Zeilenhöhe relativ zur normalen (Formulare: höher)
    double hoechstBreiteMm = 0;       // > 0: Tabelle höchstens so breit (schmale Tabellen nicht strecken)
    bool gross = false;               // Überschrift sehr groß (Deckblatt)
    // Gesetzt: Ablaufplan als Zeichnung nach den Kopfzeilen, auf die Breite und
    // den Rest der Seite eingepasst (ablaufplan.cpp, zeichneAblaufplan).
    std::shared_ptr<const Ablaufplan> ablaufplan;
};

// Frei gesetztes Feld (Urkunden, Startnummern): Lage in mm ab der linken
// oberen Blattecke, ohne Kopf und Fuß der Listen.
// Maße für Ziffern, die einzeln auf Höhe und Breite gesetzt werden (Startnummern
// nach WDSF): Umriss jeder Ziffer in mm, unabhängig von der Schrift am Rechner.
struct Ziffernmass {
    double hoehe = 0;                 // 0: Feld ohne Ziffernmaß
    double breite = 0;                // Sollbreite der 8; die übrigen im Verhältnis der Schrift
    double breiteMin = 0, breiteMax = 0;
    double schmalMin = 0;             // Mindestbreite für 1 und 7
    double abstand = 0, abstandMin = 0;
};

struct FreiesFeld {
    double x = 0, y = 0, b = 0, h = 0; // mm
    QString text;
    double punkt = 12;                // Schriftgröße; 0 = so groß, wie das Feld erlaubt
    bool fett = false;
    int ausrichtung = 0x0084;         // Qt::AlignHCenter | Qt::AlignVCenter
    bool linie = false;               // statt Text eine Linie an der Unterkante (Unterschrift, Schnittkante)
    bool rahmen = false;              // Rechteck um das Feld
    // Gesetzt: quadratische Modulmatrix (QR-Code, true = dunkel), füllt das
    // Feld; der Erzeuger liegt außerhalb von `druck` und wird hineingereicht.
    std::vector<std::vector<bool>> module;
    // Gesetzt: Strichcode (Code 128, kern/strichcode.h), Module von links nach
    // rechts (true = Strich) über die ganze Feldbreite und -höhe.
    std::vector<bool> striche;
    // Designer-Layouts (additiv 2026-12-20); Vorgaben = bisherige Darstellung.
    QString schrift;                  // leer: Helvetica
    bool kursiv = false;
    QString farbe;                    // "#RRGGBB"; leer: schwarz
    double strichMm = 0;              // Linie/Rahmen; 0: 0,25 bzw. 0,4 mm
    bool strecke = false;             // Linie von der linken oberen zur rechten unteren Feldecke
    QByteArray bild;                  // Bilddaten (PNG/JPEG), seitentreu ins Feld eingepasst
    // Gesetzt (hoehe > 0): Text aus Ziffern nach Maß, mittig im Feld; zu lange
    // Nummern werden erst im Abstand, dann in der Breite gestaucht.
    Ziffernmass ziffern;
    bool bildFuellt = false;          // Bild füllt das Feld ganz (Hintergrund einer Blatthälfte)
};

struct FreieSeite {
    QList<FreiesFeld> felder;
    QString bildPfad;                 // Hintergrundbild über das ganze Blatt (optional)
    QByteArray bildDaten;             // dasselbe aus eingebetteten Daten (Layout-Hintergrund)
};

// Wertungsrichterzettel als Formular: ein Wertungsrichter, Blöcke mit festem Raster
// aus `zettelFelder` Startnummern (passt das Feld nicht auf ein Blatt, weitere Zettel mit
// fortlaufender Seite), je Tanz eine Zeile zum Eintragen.
constexpr int zettelFelder = 15;
constexpr int rjsFelder = 14; // Spalten des DTV-Zettels „Formationen Standard/Latein RJS“

// Aufteilung der Wertungszettel einer Runde. Druck und Eingabe am Bildschirm (ablaufseite, ZettelTabelle) fragen beide hier,
// sonst landet beim Abtippen ein Kreuz im falschen Tanz. Es zählt das ganze Feld der Runde, auch wer nicht antritt:
// Ein Ausfall nach dem Druck darf die Eingabe nicht umstellen.
struct Zettelaufteilung {
    bool alleTaenze = false; // ein Zettel mit allen Tänzen, in Blöcken zu zettelFelder; sonst je Tanz ein Zettel mit allen Nummern
    int jeZettel = 1;        // Startnummern je Zettel
    int nummern = 0;         // Startnummern der Runde
    int taenze = 0;
    // So viele Startnummern stehen untereinander, bevor auf dem Papier der nächste Tanz kommt.
    int block() const { return alleTaenze ? zettelFelder : std::max(nummern, 1); }
};
// `nachGruppen`: Druckeinstellung „erst nach Gruppe“; wechseln die Gruppen je Tanz, hat jeder Tanz seinen Zettel.
Zettelaufteilung zettelaufteilung(const Turnier &t, const Runde &r, bool nachGruppen = false);
// Startnummern in der gedruckten Folge: Startfolge, sobald sie gelost ist, sonst aufsteigend.
std::vector<int> zettelfolge(const Turnier &t, const Runde &r);

struct WrZettel {
    QString kennzeile;                // "<Turniernummer> # <Rundenkürzel> # <Verbands-ID>", fehlende Teile leer
    QString datum, ort, klasse, runde;
    int seite = 1;                    // 1, 2 … je Wertungsrichter
    QStringList nummern;              // in Blöcken zu zettelFelder untereinander; übrige Felder bleiben leer
    // Nur „erst nach Gruppe“ sortiert: Felder, vor denen eine neue Gruppe beginnt (dicke
    // senkrechte Linie). 0: die Gruppe wechselt genau zwischen zwei Seiten.
    QList<int> gruppenwechsel;
    QStringList taenze;               // ausgeschrieben, je Tanz eine Zeile
    QString kuerzel, name;            // Wertungsrichter
    int paare = 0;                    // Paare der Runde (alle Seiten)
    // Gesetzt bei abweichender Starterbezeichnung (Schritt 8): fertiger Text
    // statt „%1 Paare“ im Fußkasten; leer = wie bisher.
    QString paareText;
    int position = 0;                 // Aufstellung an Pos. (Reihenfolge im Wertungsgericht, ab 1)
    QString vorgabe;                  // Kreuzrunde: "6 Kreuze"; Endrunde: leer
    QString hinweis;                  // klein links über dem Rahmen (z. B. „Ausgefüllt aus den erfassten Wertungen“)
    QString ohne;                     // „ohne Nr. 105“: nicht Angetretene; links über dem Rahmen, wenn es in die Zeile passt
    // Kreuzrunde: unter jedem Block eine Zeile „Summe“ für die Kreuze je Paar.
    bool summenzeile = false;
    // Ausgefüllter Zettel: eintraege[tanz][feld] („X“, „-“ oder Platz), summen[feld]
    // in der Summenzeile. Leer: Formular zum Ausfüllen.
    QList<QStringList> eintraege;
    QStringList summen;
    // Formation (RJS, TSO D 12.2, G I 17.5), additiv 2026-12-27: gesetzt = Zettel in der
    // Form des DTV-Formulars, je Gebiet („TQ“, „Technical Quality“) eine Zeile für die
    // Punkte, darunter Summe und „Kreuz / Platz“ (eintraege[0]).
    QList<QPair<QString, QString>> gebiete;
    QString standort;                 // „UNTEN“ / „OBEN“
    QString liga, bereich, turnierart; // „2. Bundesliga“, „Süd“, „Latein“
};

// Leere Wertungsrichterzettel einer Runde: wer darauf steht. Die Erfassung muss die Zeilen des Papiers kennen.
struct Zettelrunde {
    int turnierId = 0, runde = 0;     // Turnier::id, Index in Turnier::runden
    std::vector<int> startnummern;    // wie Runde::startnummern
    std::vector<int> ohne;            // davon nicht gedruckt, aufsteigend
};

struct Dokument {
    QString liste;                    // "Startliste", "Ergebnisliste", …
    QString kennung;                  // "startliste", … (Dateiname)
    QString veranstaltung;            // Titel der Veranstaltung
    QString datum;                    // schon formatiert, "19.12.2026"
    QString ort;                      // Turnierstätte, Ort
    QString turnier;                  // Turnierbezeichnung (leer bei veranstaltungsweiten Listen)
    QString runde;                    // "Vorrunde", "1. Zwischenrunde", … (leer: keine)
    // Name der Liste im Seitenkopf, wenn er nicht `liste` lauten soll
    // („Wertungen der Vorrunde“, „Rundenauslosung für die Endrunde“).
    QString titel;
    QString regelwerk;                // "nach TSO 2027" in der Fußzeile (leer: veranstaltungsweite Listen)
    bool querformat = false;
    bool ohneKopf = false;            // ohne Seitenkopf und Angaben (Streifen je Paar)
    QString druckzeit;                // leer: beim Zeichnen die aktuelle Zeit
    QList<Abschnitt> abschnitte;
    QString fehler;                   // gesetzt: Liste kann nicht gedruckt werden
    QString warnung;                  // nur in der Vorschau, nie auf dem Blatt: nennt gesperrte Paare
    // Gesetzt: Blätter mit frei gesetzten Feldern statt Abschnitten (A4,
    // Ausrichtung nach `querformat`, ohne Ränder, Kopf und Fuß).
    QList<FreieSeite> freieSeiten;
    // Turnierkürzel grau im Kopf der Wertungsrichterzettel (leer: keins); Listen zeigen es nicht.
    QString wasserzeichen;
    // Angaben unter dem Kopf der ersten Seite: links/rechts je
    // „Bezeichnung“, „Wert“; `angabenZusatz` als Kurzzeile rechts darunter.
    QList<QPair<QString, QString>> angabenLinks, angabenRechts;
    QString angabenZusatz;
    // Gesetzt: Wertungsrichterzettel statt Abschnitten (ohne Listenkopf, mit Fuß).
    QList<WrZettel> zettel;
    std::optional<Zettelrunde> zettelrunde;
    int zettelJeBlatt = 1;            // 1–5 Zettel untereinander je Blatt (so viele, wie ganz darauf passen)
    // Sprache der Texte; auch Kopf, Fuß und Zettelbeschriftung beim Zeichnen.
    DruckSprache sprache = DruckSprache::Deutsch;
    // Freie Seiten in eigener Blattgröße (Layout, mm, schon ausgerichtet);
    // 0: A4 nach `querformat`.
    double seiteBreiteMm = 0, seiteHoeheMm = 0;
    bool grosseSchrift = false; // Tabellen größer gesetzt: Moderationsunterlagen (R2-MT-9)
};

enum class Liste {
    // Turnier
    Startliste,
    KorrigierteStartliste,
    Ergebnisliste,
    Wertungstabelle,                  // Endrunde mit Skating-Tabelle
    // Runde
    Wertungsrichterzettel,
    AuslosungGruppen,
    AuslosungPaare,
    QualifiziertePaare,
    AusgeschiedenePaare,
    Wertungen,                        // Kreuzrunde: Kreuze je WR; Endrunde: Wertungstabelle; AJS: Punkte wie AjsErgebnis
    NationenVereine,
    // Veranstaltung
    Wertungsrichterliste,
    WertungsrichterPanels,
    Offizielle,
    WertungsrichterEinsatzplan,
    EinsatzplanTurnierleitung,
    GesamteStartliste,
    Programm,
    BlankoEndrundentabelle,
    // Turnierunterlagen (am Ende angehängt, damit gespeicherte Auswahlen gültig bleiben)
    Turnierbericht,
    StartlisteMitErgebnis,
    WertungstabelleGesamt,
    Qualifikationsuebersicht,
    Deckblatt,
    Urkunden,                         // Vorgabe: alle platzierten Paare
    Startnummern,                     // Vorgabe: alle Startnummern des Turniers, A5 quer
    // Stichrunden (kern/stichrunde.h); Druckauftrag::rundenIndex = Index in Turnier::stichrunden (-1 = letzte)
    StichrundenZettel,                // Wertungsrichterzettel der Stichrunde (Plätze)
    Stichrundenwertung,               // Wertungen und Ergebnis der Stichrunde
    // Absolute Wertung (WDSF AJS, kern/ajs.h); Druckauftrag::rundenIndex = Index in
    // Turnier::runden (-1 oder keine AJS-Runde = letzte AJS-Runde des Turniers)
    AjsZettel,                        // Wertungsrichterzettel AJS (je WR seine Komponenten)
    AjsErgebnis,                      // Ergebnisliste mit Komponenten- und Tanzergebnissen
    AjsEinzelwertungen,               // Einzelwertungen aller WR (nur Turnierleitung)
    // Check-in (kern/checkin.h): je Tag Paare und Wertungsrichter mit Code für den
    // Handscanner; Druckauftrag::turnierIndex >= 0: nur der Tag dieses Turniers,
    // sonst alle Tage (je Tag neue Seite)
    CheckinCodes,
    // Moderation und Siegerehrung (moderationslisten.cpp)
    Siegerehrungsliste,               // Turnier: Endrundenplätze in Reihenfolge der Siegerehrung
    Vorstellungsliste,                // Runde: Paare zur Vorstellung, ohne Wertungen und Plätze
    Medaillenspiegel,                 // Veranstaltung: Plätze 1–3 je Verein (LTV, Nation)
    // Startgeld (startgeldlisten.cpp, 2026-12-20)
    StartgeldAbrechnung,              // Veranstaltung: Soll/bezahlt/offen je Turnier, Kasse, offene Starter, Journal
    // Zeitplan (kern/zeitplan.h, 2026-12-24)
    Zeitplan,                         // Veranstaltung: je Tag und Fläche alle Positionen, Stand Entwurf/veröffentlicht
    // Wertungsunterlagen (wertungslisten.cpp, 2026-12-25)
    IndividuelleWertungen,            // Turnier: je Paar ein Streifen mit allen Wertungen
    VorlaeufigeWertungstabelle,       // Turnier: Wertungsrichter × Startnummern, Vor- und Zwischenrunden
    WertungstabelleSkating,           // Turnier: Tanzplätze, Regel 10 und 11 der Endrunde (nicht bei AJS)
    ErgebnisNachLtv,                  // Turnier: Ergebnis gruppiert nach Landestanzsportverband
    Startbuchpunkte,                  // Turnier: Punkte, Platzierung und Aufstieg fürs Startbuch (kern/startbuchpunkte.h)
    AusgefuellteZettel,               // Runde: Wertungsrichterzettel mit den erfassten Wertungen
    WdsfTurnierbericht,               // Turnier: Competition Report (immer englisch)
    OffizielleDesTurniers,            // Turnier: Leitung und Wertungsrichter mit Funktion, Buchstabe, Land
    WdsfPruefsummen,                  // Turnier: Vereinbarung der Prüfsummen je Wertungsrichter, dreifach (immer englisch)
    ErrechneteKombinationen,          // Veranstaltung: Kombination aus Standard und Latein errechnet (kombinationslisten.cpp, 2026-12-27)
    AjsAbweichungen,                  // Turnier: Abweichungen je Wertungsrichter, vertraulich für die Chairperson
                                      // (abweichungslisten.cpp, kern/ajsabweichung.h, 2026-12-29)
    Platzabweichungen,                // Turnier: dasselbe für Endrunden mit Plätzen, vertraulich (kern/platzabweichung.h)
    DigiAbgleich,                     // Turnier: digital abgegebene gegen gültige Wertungen (nur Turnierleitung; digilisten.cpp, braucht Druckauftrag::digi)
    Partnerliste,                     // Runde: zugeloste Partner je Tanz (Jack & Jill, kern/partnerlosung.h)
};

enum class Ebene { Veranstaltung, Turnier, Runde };
enum class Ausrichtung { Vorgabe, Hoch, Quer };

struct Listeneintrag {
    Liste liste;
    QString kennung;                  // ASCII, Dateiname der Beispiel-PDFs
    QString name;
    Ebene ebene;
    bool quer;                        // Vorgabe der Ausrichtung
};

// Alle Druckstücke in Menü-/Dialogreihenfolge.
const QList<Listeneintrag> &listenkatalog();
const Listeneintrag &eintrag(Liste liste);
QList<Liste> listenDerEbene(Ebene ebene);
QString listenName(Liste liste);

struct Druckauftrag {
    Liste liste = Liste::Startliste;
    int turnierIndex = 0;             // Index in Veranstaltung::turniere (Veranstaltungslisten: egal)
    int rundenIndex = -1;             // Index in Turnier::runden; -1 = keine Runde
    Ausrichtung ausrichtung = Ausrichtung::Vorgabe;
    int zettelJeBlatt = 1;            // Wertungsrichterzettel: 1–5 desselben Wertungsrichters je Blatt
    DruckSprache sprache = DruckSprache::Deutsch;
    // Siegerehrungsliste: false (Vorgabe) vom letzten Endrundenplatz zu Platz 1, true von Platz 1 abwärts.
    bool siegerehrungAbPlatzEins = false;
    // Wertungsrichterzettel einer Kreuzrunde: erst nach Gruppe, dann nach Startnummer (WDSF-Zertifizierung 3.8).
    bool nachGruppen = false;
    // Abgleich der digitalen Wertung: Abgaben und Verlauf aus dem Digi-Dienst des Moduls `server`, den `druck`
    // nicht kennt. Leer: auf diesem Rechner liegt nichts vor.
    std::shared_ptr<const DigiVergleichsdaten> digi;
};

// Runden zur Auswahl: angelegte Runden, dahinter die nach dem Rundenvorschlag
// noch geplanten. Geplante tragen Indizes ab runden.size().
struct Rundeneintrag {
    int index = 0;
    QString name;                     // "Vorrunde", "1. Zwischenrunde", "Endrunde"
    bool geplant = false;
    int paare = 0;
};
// `tsoFassung`: Regelwerksfassung für die geplanten Runden (leer = neueste).
std::vector<Rundeneintrag> rundenEintraege(const Turnier &t, const Regelwerk &regeln);
// Name der Runde `index` im Turnier ("1. Zwischenrunde"), leer bei ungültigem Index.
QString rundenBezeichnung(const Turnier &t, int index, const Regelwerk &regeln);
QString turnierBezeichnung(const Turnier &t);

// Erzeugen. Kann die Liste nicht gedruckt werden, ist `Dokument::fehler`
// gesetzt (lesbarer Grund).
Dokument erzeuge(const Veranstaltung &v, const Druckauftrag &auftrag);
// Leer, wenn die Liste für den Auftrag verfügbar ist, sonst der Grund.
// Gleichbedeutend mit erzeuge(...).fehler.
QString nichtVerfuegbar(const Veranstaltung &v, const Druckauftrag &auftrag);

// Bequemlichkeit für die bisherigen Aufrufe.
Dokument startliste(const Veranstaltung &v, int turnierIndex, DruckSprache sprache = DruckSprache::Deutsch);
Dokument ergebnisliste(const Veranstaltung &v, int turnierIndex, DruckSprache sprache = DruckSprache::Deutsch);
Dokument wertungstabelle(const Veranstaltung &v, int turnierIndex, DruckSprache sprache = DruckSprache::Deutsch);

// Ligatabelle über mehrere Veranstaltungen (ligatabelle.cpp, kern/ligatabelle.h); nicht im Katalog.
struct Ligazusammenstellung;
Dokument ligatabelle(const Ligazusammenstellung &z, DruckSprache sprache = DruckSprache::Deutsch);
// Serienwertung der Senioren-Cups (serienwertung.cpp, kern/serienwertung.h); nicht im Katalog.
struct Serienzusammenstellung;
Dokument serienwertung(const Serienzusammenstellung &z, DruckSprache sprache = DruckSprache::Deutsch);

// --- Turnierunterlagen (unterlagen.cpp) ---------------------------------------

Dokument turnierbericht(const Veranstaltung &v, int turnierIndex, DruckSprache sprache = DruckSprache::Deutsch);
Dokument startlisteMitErgebnis(const Veranstaltung &v, int turnierIndex,
                               DruckSprache sprache = DruckSprache::Deutsch);
Dokument wertungstabelleGesamt(const Veranstaltung &v, int turnierIndex,
                               DruckSprache sprache = DruckSprache::Deutsch);
Dokument qualifikationsuebersicht(const Veranstaltung &v, int turnierIndex,
                                  DruckSprache sprache = DruckSprache::Deutsch);
Dokument deckblatt(const Veranstaltung &v, int turnierIndex, DruckSprache sprache = DruckSprache::Deutsch);
// Unterlagenpaket nach dem Turnier: Deckblatt, Turnierbericht, Ergebnisliste,
// Startliste mit Ergebnis, Wertungstabelle gesamt, Qualifikationsübersicht –
// soweit verfügbar (Dokumente mit Fehler entfallen).
QList<Dokument> unterlagenpaket(const Veranstaltung &v, int turnierIndex,
                                DruckSprache sprache = DruckSprache::Deutsch);

// Check-in-Liste mit Codes (checkinliste.cpp): Name, Verein, Startnummern und
// Code 128 ("TZ-S-<id>", "TZ-W-<id>") je Paar und Wertungsrichter des Tages.
Dokument checkinListeMitCodes(const Veranstaltung &v, const std::string &tag,
                              DruckSprache sprache = DruckSprache::Deutsch);

// --- Moderation und Siegerehrung (moderationslisten.cpp) --------------

// Siegerehrungsliste: die platzierten Paare der Endrunde mit Platz,
// Startnummer, Namen, Verein und Vermerk (mittanzender Sieger, Aufsteiger,
// Aufstieg durch Beschluss – nur aus erfassten Daten). Reihenfolge der
// Siegerehrung: vom letzten Endrundenplatz zu Platz 1, mit `abPlatzEins`
// umgekehrt. Nur, wenn das Endergebnis feststeht (dieselbe Prüfung wie die
// Ergebnisliste; eine angesetzte Stichrunde um Platz 1 muss ausgewertet sein).
// Disqualifizierte Paare stehen nicht auf der Liste.
Dokument siegerehrungsliste(const Veranstaltung &v, int turnierIndex, bool abPlatzEins = false,
                            DruckSprache sprache = DruckSprache::Deutsch);
// Vorstellungsliste einer angelegten Runde: Paare in Aufruf- bzw.
// Startnummernreihenfolge (kern/vorstellung.h, wie die Tablet-Seite) mit
// Namen, Verein, LTV und Nation; ohne Wertungen und Plätze.
Dokument vorstellungsliste(const Veranstaltung &v, int turnierIndex, int rundenIndex,
                           DruckSprache sprache = DruckSprache::Deutsch);
// Errechnete Kombination (TSO F I 6.8.3.2, kern/errechnetekombination.h): beide
// Plätze, bereinigte Plätze und Summe. `kombination` = ErrechneteKombination::id,
// 0 = alle, je eine auf neuer Seite (Liste::ErrechneteKombinationen). `siegerehrung`:
// nur Platz und Paar, vom letzten Platz zu Platz 1. Fehler, solange keine ein Ergebnis hat.
Dokument errechneteKombinationsliste(const Veranstaltung &v, int kombination = 0, bool siegerehrung = false,
                                     DruckSprache sprache = DruckSprache::Deutsch);
// Medaillenspiegel der Veranstaltung: Plätze 1, 2, 3 je Verein (dazu je LTV
// und Nation, wenn erfasst), sortiert nach Gold, Silber, Bronze. Nur
// abgeschlossene Turniere mit feststehendem Endergebnis; geteilte Plätze
// zählen für jedes Paar (zwei Paare auf Platz 3 = zwei Bronze). Fußnote:
// eingeflossene und nicht berücksichtigte Turniere.
Dokument medaillenspiegel(const Veranstaltung &v, DruckSprache sprache = DruckSprache::Deutsch);

// --- Startnummern und Urkunden (urkunden.cpp) ---------------------------------

struct Startnummernauftrag {
    int turnierIndex = -1;            // -1: alle Starter der Veranstaltung (nicht bei Nummern je Turnier)
    std::string tag;                  // nur bei turnierIndex -1: Turniere dieses Tages (ISO 8601); leer = alle
    bool a5 = true;                   // A5 quer, zwei je A4-Blatt; sonst A4 quer
    QString kopf;                     // kleine Kopfzeile, z. B. Veranstaltung
    QString fuss;                     // kleine Fußzeile, z. B. Sponsor
    enum class Auswahl { Alle, NurAnwesende, Bereich, Einzeln };
    Auswahl auswahl = Auswahl::Alle;
    int von = 0, bis = 0;             // Bereich
    int nummer = 0;                   // Einzeln (Nachdruck)
    int kopien = 1;                   // je Nummer so oft (Check-in: Kopienzahl wählbar)
    DruckSprache sprache = DruckSprache::Deutsch;
    // Vorlage (kNummerStandard, kNummerWdsf … in kern/layout.h) oder Layout
    // (Designer): leer = Wahl der Veranstaltung (Veranstaltung::startnummernLayout,
    // dort leer = kNummerStandard), kFesteAusgabe = Nummer formatfüllend.
    // Mit Vorlage oder Layout im Format A5 quer und `a5`: zwei je A4-Blatt
    // hoch, sonst einzeln auf einem Blatt in der Größe der Karte. Karten mit
    // Werbefläche: eine je A4-Blatt; in der Fläche steht das Werbebild der
    // Veranstaltung, ohne Bild die Kopfzeile.
    QString layout;
};
// Wert für Startnummern-/Urkundenauftrag::layout: feste Ausgabe ohne Layout.
inline const QString kFesteAusgabe = QStringLiteral("-");
// Je Startnummer genau ein Blatt (bzw. eine A5-Hälfte); die Nummer so groß wie möglich.
// Gilt eine Nummer nur an einem Tag oder tragen sie zwei Starter verschiedener Art, stehen
// Tag bzw. „Paar“, „Einzel“, „Team“ in der Fußzeile, damit niemand das falsche Blatt bekommt.
Dokument startnummern(const Veranstaltung &v, const Startnummernauftrag &a);
// Die Startnummern, die der Auftrag drucken würde: je Turnier aufsteigend ohne Doppel, veranstaltungsweit
// nach Tag (Nummern je Turniertag), Starterart und Nummer, eine je Starter.
std::vector<int> startnummernFuer(const Veranstaltung &v, const Startnummernauftrag &a);
// Nummern des Auftrags, die eine WDSF-Vorlage nicht zulässt (Rule D.4.5: zwei
// bis drei Ziffern); leer bei anderen Vorlagen.
std::vector<int> nummernAusserhalbWdsf(const Veranstaltung &v, const Startnummernauftrag &a);

struct Urkundenauftrag {
    int turnierIndex = 0;
    enum class Auswahl { Alle, Endrunde, Plaetze, Einzeln };
    Auswahl auswahl = Auswahl::Alle;
    int von = 1, bis = 3;             // Plätze von–bis
    int startnummer = 0;              // Einzeln
    // Darstellung: Vorgabe aus Veranstaltung::urkunden; hier überschreibbar.
    bool eigeneDarstellung = false;
    Urkundeneinstellung darstellung;
    DruckSprache sprache = DruckSprache::Deutsch;
    // Layout (Designer): leer = Veranstaltung::urkundenLayout, kFesteAusgabe = ohne.
    QString layout;
    // 1: eine Urkunde je Paar; 2: zweimal dasselbe Blatt (beide Namen, {name}
    // = Paar), eines je Person. Einzelstarter und Teams bekommen immer eine.
    int jePaar = 1;
    // > 0: Urkunden der errechneten Kombination mit dieser ID (turnierIndex gilt dann nicht);
    // Datum und Turnierleiter vom späteren der beiden Turniere, `startnummer` aus dem Standardturnier.
    int kombination = 0;
};
// Eine A4-Seite (hoch) je Paar: komplett auf weißem Papier (optional mit
// eigenem Hintergrundbild) oder nur die Textfelder auf einem Vordruck.
Dokument urkunden(const Veranstaltung &v, const Urkundenauftrag &a);

// --- Layouts aus dem Designer (layout.cpp) -------------------------------------
// Platzhalter in Layout-Texten: {name} … Ein Durchgang von links nach rechts;
// eingesetzte Werte werden nicht noch einmal durchsucht (ein Vereinsname
// „{platz}“ bleibt so stehen). Unbekannte Platzhalter bleiben stehen, „{{“
// und „}}“ ergeben eine einzelne Klammer.
QString ersetzePlatzhalter(const QString &vorlage, const QHash<QString, QString> &werte);
// Platzhalter einer Layoutart mit Beschreibung (für den Designer), Reihenfolge fest.
QList<QPair<QString, QString>> layoutPlatzhalter(LayoutArt art);
// Beispielwerte für die Vorschau im Designer.
QHash<QString, QString> beispielWerte(LayoutArt art, DruckSprache sprache);
// Werte für eine Urkunde: Paar mit der Startnummer im Turnier (Ergebnis der
// Endrunde, sonst ohne Platz); person 0 = Paar, 1 = Partner, 2 = Partnerin.
QHash<QString, QString> urkundenWerte(const Veranstaltung &v, int turnierIndex, int startnummer, int person,
                                      DruckSprache sprache);
// Werte für eine Startnummer (turnierIndex < 0: veranstaltungsweit; dort kann eine Nummer einem Paar
// und einem Solisten gehören, `starterId` sagt, wem).
QHash<QString, QString> startnummernWerte(const Veranstaltung &v, int turnierIndex, int nummer, const QString &kopf,
                                          const QString &fuss, DruckSprache sprache, int starterId = 0);
// Ein Blatt nach Layout. Feste Texte (`uebersetzbar`) in der Sprache;
// Hintergrund nur, wenn er mitgedruckt wird oder `mitHintergrund` (Designer).
FreieSeite layoutSeite(const Layout &l, const std::vector<LayoutBild> &bilder, const QHash<QString, QString> &werte,
                       DruckSprache sprache, bool mitHintergrund = false);
// Standardlayouts: bilden die feste Ausgabe ab (gleiche Felder, Lagen und
// Größen; Test „Standardlayout = feste Ausgabe“). Ausgangspunkt im Designer.
Layout standardUrkundenLayout(const Urkundeneinstellung &e);
Layout standardStartnummernLayout(bool a5, bool mitKopf = true, bool mitFuss = false);
// Bilddatei für ein Layout einlesen: auf höchstens `kante` Bildpunkte an der
// langen Seite verkleinert, als JPEG (ohne Transparenz) bzw. PNG, Kennung =
// SHA-256. false bei unlesbarer Datei.
bool layoutBildAusDatei(const QString &pfad, LayoutBild &bild, QString *fehler = nullptr, int kante = 2000);

// Zeichnen.
struct Druckstatistik {
    int seiten = 0;                   // alle Dokumente zusammen
    int tabellenkoepfe = 0;           // gezeichnete Tabellenköpfe (auch wiederholte)
    QList<int> seitenJeDokument;
    int gekuerzteZahlen = 0;          // mit „…“ gekürzte Zellen in Zahlenspalten (soll immer 0 sein)
    int gekuerzteTexte = 0;           // gekürzte Zellen in Textspalten (Paar, Verein)
    int wasserzeichen = 0;            // gezeichnete Wasserzeichen
    int zettel = 0;                   // gezeichnete Wertungsrichterzettel
    int ohneNummern = 0;              // davon mit „ohne Nr. …“ über dem Rahmen
};
// Ein oder mehrere Dokumente als ein Auftrag, jedes beginnt auf neuer Seite
// mit eigener Ausrichtung und eigener Seitenzählung. Liefert die Seitenzahl
// oder -1, wenn ein Dokument einen Fehler trägt oder nichts gezeichnet wurde.
int drucke(const Dokument &dokument, QPagedPaintDevice &geraet, Druckstatistik *statistik = nullptr);
int drucke(const QList<Dokument> &dokumente, QPagedPaintDevice &geraet, Druckstatistik *statistik = nullptr);
// Ein frei gesetztes Feld so, wie es gedruckt wird (`mm` = Gerätepunkte je
// Millimeter); der Designer zeichnet damit seine Objekte.
void zeichneFreiesFeld(QPainter &p, const FreiesFeld &f, double mm, QPaintDevice &geraet);

// Deutsche Texte, für die beim englischen Erzeugen keine Übersetzung in der
// Begriffstabelle (uebersetzung.cpp) stand, seit dem letzten Leeren (Test).
QStringList fehlendeDruckuebersetzungen();
void leereFehlendeDruckuebersetzungen();

// Als PDF speichern. Liefert die Seitenzahl oder -1.
int speicherePdf(const Dokument &dokument, const QString &pfad, QString *fehler = nullptr);
int speicherePdf(const QList<Dokument> &dokumente, const QString &pfad, QString *fehler = nullptr);


// --- Ablaufplan (ablaufplan.cpp, 2026-12-21) -----------------------------------
// Rundenablauf einer Wettbewerbsart als Zeichnung (kern/ablaufplan.h). Eine
// Zeichenfunktion für Bildschirm, Druck/PDF und PNG. Kein Katalogeintrag:
// eigene Erzeuger, gedruckt nur über die Vorschau.

// Zeichenfläche in mm einschließlich Legende (leer ohne Knoten).
QSizeF ablaufplanGroesse(const Ablaufplan &p);
// Zeichnet den Plan in `ziel` (Seitenverhältnis gewahrt, oben, waagerecht mittig).
void zeichneAblaufplan(QPainter &p, const Ablaufplan &plan, const QRectF &ziel);
// Planoptionen mit den Texten der Drucksprache (Begriffstabelle „Ablaufplan|…“).
Planoptionen planoptionen(DruckSprache s);
// Ablaufplan einer Art und eines Ablaufs einer Fassung (Regelwerksansicht).
Dokument ablaufplanDokument(const Regelwerk &r, const std::string &art, const std::string &ablauf,
                            DruckSprache sprache = DruckSprache::Deutsch);
// Ablaufplan des Turniers (dessen Art, Turnierform und Starterbezeichnung).
Dokument ablaufplanDokument(const Veranstaltung &v, int turnierIndex, DruckSprache sprache = DruckSprache::Deutsch);

// --- Startgeld (startgeldlisten.cpp, 2026-12-20) -----------------------------
// Rechnung aus kern/startgeld.h; keine Unterschriftslinie. Beträge in der
// Drucksprache (Deutsch „1.234,50 €“, Englisch „€1,234.50“).

// Quittung je Starter (ein Paar zahlt für alle Meldungen): Meldungen mit Soll,
// alle Buchungen mit Datum, Zahlart, Betrag, Kassiert von (Rechner/Benutzer)
// und Kennung, Rücknahmen sichtbar, bezahlt und offen. Kein Katalogeintrag
// (braucht den Starter); Fehler, wenn der Starter fehlt oder weder Soll noch
// Buchung hat.
Dokument startgeldquittung(const Veranstaltung &v, int starterId, DruckSprache sprache = DruckSprache::Deutsch);
// Abrechnung der Veranstaltung (Liste::StartgeldAbrechnung): je Turnier Soll,
// bezahlt, offen; Gesamtsummen; Kasse je Zahlart; offene Starter;
// Überzahlungen; mit `mitJournal` alle Buchungen chronologisch. Immer
// druckbar (ohne Startgeld Nullsummen mit Hinweis). Der Katalog druckt sie mit Journal.
Dokument startgeldabrechnung(const Veranstaltung &v, bool mitJournal = true,
                             DruckSprache sprache = DruckSprache::Deutsch);

} // namespace tz

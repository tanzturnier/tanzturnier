// Videovorlagen: eigene Gestaltung der Einblendungen (ADR-29).
//
// Der Auslieferungszustand ist die feste Zeichnung in videozeichnen.cpp. Eine
// Vorlage ändert daran zweierlei:
//   Stil   – Farben, Schrift und Logo aller Einblendungen;
//   Layout – je Einblendung eine Liste von Elementen (hinten → vorn): Fläche,
//            Text mit Platzhaltern, Bild, Flagge, Logo und der „Baustein“, das ist
//            die mitgelieferte Zeichnung dieser Einblendung an frei wählbarer
//            Stelle und Größe. Ohne Baustein besteht die Einblendung nur aus
//            eigenen Elementen.
// Welche Einblendungen es gibt und was in ihnen steht, legt weiter das Programm
// fest (baueVideoszene); die Vorlage bestimmt nur das Aussehen.
//
// Lage und Größe im Raster 1920 × 1080. Bewegung je Element als Folge von
// Stützpunkten (Keyframes); die einfachen Bewegungen (wischen, schieben,
// einblenden) sind fertige Folgen davon.
//
// Datei: *.tzvideo, JSON mit eingebetteten Bildern und Schriften (Base64).
// Vorlagen gehören zur Veranstaltung und wandern mit ihrer Datei.
#pragma once

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QRectF>
#include <QString>
#include <QStringList>

#include <memory>

namespace tz {

// Aus videoszene.h, videogestaltung.h und dem Kern; die Dateien kommen am Ende dazu.
enum class Videobild;
enum class Videoform;
struct Videoszene;
struct Videogestaltung;
struct Veranstaltung;

enum class Elementart { Baustein, Flaeche, Text, Bild, Flagge, Logo };
enum class Bewegungsart { Keine, Wischen, Schieben, Einblenden, Frei };
// Wischen: von dieser Kante aus deckt es auf; Schieben: von dort kommt es.
enum class Richtung { Links, Rechts, Oben, Unten, Mitte };
enum class Kurve { Linear, WeichAus, WeichEin, Weich };
enum class Zeigebedingung { Immer, WennGefuellt, WennLeer };
enum class Einpassen { Ganz, Fuellen, Strecken };

// Zustand eines Elements zu einem Zeitpunkt seines Auftritts.
struct Vorlagenkeyframe {
    double ms = 0;         // seit Beginn des Auftritts
    double dx = 0, dy = 0; // Versatz im Raster
    double deckkraft = 1;  // 0 … 1, zusätzlich zur Deckkraft des Elements
    double aufgedeckt = 1; // 0 … 1, Anteil, der von `richtung` aus sichtbar ist
    Kurve kurve = Kurve::WeichAus; // Weg vom vorigen Stützpunkt hierher
    bool operator==(const Vorlagenkeyframe &) const = default;
};

// Feste Farbe oder eine Farbe des Stils: "balkenVon", "balkenBis", "akzent",
// "text", "dunkel" (abgedunkelter Balken) oder "platz" (Gold, Silber, Bronze,
// Blau nach dem Platz der Szene oder der Zeile).
struct Vorlagenfarbe {
    QString stil;
    QColor farbe = QColor(255, 255, 255);
    bool operator==(const Vorlagenfarbe &) const = default;
};

struct Vorlagenelement {
    Elementart art = Elementart::Flaeche;
    QString name; // im Editor; leer = nach der Art
    QRectF feld = QRectF(96, 860, 600, 120);
    QString gruppe;  // gleiche Kennung = im Editor gemeinsam gewählt und verschoben; das Zeichnen kennt sie nicht
    QString fassung; // gleiche Kennung = dasselbe Teil für zwei Fälle (mit und ohne Flagge): Der Editor ändert beide
    double deckkraft = 1; // unter 1: nur über NDI, OMT oder SDI mit Key und Fill sauber
    // Fläche
    Vorlagenfarbe farbe{QStringLiteral("balkenVon"), {}};
    bool verlauf = false;
    Vorlagenfarbe farbeBis{QStringLiteral("balkenBis"), {}};
    bool verlaufSenkrecht = false;
    double radius = 0; // runde Ecken glätten die Kante und brauchen deshalb den Alphakanal
    // Text
    QString text;        // mit Platzhaltern wie {titel}
    QString schrift;     // leer = Schrift des Stils
    double groesse = 48; // Bildpunkte im Raster
    double kleinste = 28; // bis hierhin wird verkleinert, danach gekürzt
    bool fett = true, kursiv = false, versalien = false;
    bool zweizeilig = false; // passt der Text nicht, in zwei Zeilen statt kleiner
    int ausrichtung = 0;     // 0 links, 1 Mitte, 2 rechts
    // Text nur aus {werte} oder {spalten}: > 0 = keine Spalte breiter als das; die Spalten stehen dann nach `ausrichtung` im Feld.
    double spaltenbreite = 0;
    Vorlagenfarbe textfarbe{QStringLiteral("text"), {}};
    // Bild
    QString bild; // Kennung in Videovorlage::bilder
    Einpassen einpassen = Einpassen::Ganz;
    bool alsVideo = false; // Hintergrundvideo statt `bild`; setzt nur das Steuerfenster, steht in keiner Datei
    // Nur zeigen, wenn der Platzhalter `bedingungFeld` gefüllt bzw. leer ist.
    Zeigebedingung bedingung = Zeigebedingung::Immer;
    QString bedingungFeld;
    // Einmal je Zeile der Liste (Platzhalter {links}, {mitte} …), versetzt um den Zeilenabstand des Layouts.
    bool jeZeile = false;
    // Einmal, unter der letzten Zeile (Legende einer Liste): versetzt, als wäre es die nächste Zeile.
    bool nachZeilen = false;
    // Fläche: > 0 = sie wird so schmal, wie die Texte in ihr es zulassen, aber nicht schmaler als das.
    // Das Feld ist dann die größte Breite; die linke Kante bleibt stehen.
    double mindestbreite = 0;
    // Teile mit derselben Kennung halten zusammen, wenn eine solche Fläche schmaler wird: Ihre Texte bestimmen die
    // Breite (statt der Texte, die in ihr liegen), alles ohne Text und ohne `mindestbreite` rückt nach, etwa das Logo.
    QString folgt;
    // Auftritt; der Abgang läuft dieselbe Bewegung schnell rückwärts.
    Bewegungsart bewegung = Bewegungsart::Wischen;
    Richtung richtung = Richtung::Links;
    double verzoegerung = 0, dauer = 350; // ms
    QList<Vorlagenkeyframe> keyframes;    // nur bei Bewegungsart::Frei
    bool operator==(const Vorlagenelement &) const = default;
};

struct Vorlagenlayout {
    QList<Vorlagenelement> elemente; // hinten → vorn
    // Elemente „je Zeile“: Versatz von Zeile zu Zeile, Umbruch in eine neue
    // Spalte oder Reihe nach `umbruchNach` Zeilen (0 = nie), Abstand der Auftritte.
    double zeileDx = 0, zeileDy = 90;
    int umbruchNach = 0;
    double umbruchDx = 0, umbruchDy = 0;
    double zeilentakt = 80;
    bool zeilenVonHinten = false; // die letzte Zeile tritt zuerst auf (Podest: der Sieger zuletzt)
    bool operator==(const Vorlagenlayout &) const = default;
    bool hatBaustein() const;
};

struct Vorlagenstil {
    QColor balkenVon = QColor(18, 40, 86);
    QColor balkenBis = QColor(36, 84, 160);
    QColor akzent = QColor(232, 176, 32);
    QColor text = QColor(255, 255, 255);
    QColor silber = QColor(200, 206, 214);
    QColor bronze = QColor(205, 137, 80);
    QString schrift;                           // leer = Inter
    QString logo;                              // Bildkennung, leer = Logo aus dem Steuerfenster
    QColor logoplatte = QColor(255, 255, 255); // durchsichtig = keine Platte
    bool operator==(const Vorlagenstil &) const = default;
};

struct Vorlagenbild {
    QString kennung; // SHA-256 (hex) der Daten
    QString typ;     // "png" oder "jpg"
    QByteArray daten;
    bool operator==(const Vorlagenbild &) const = default;
};

struct Vorlagenschrift {
    QString name; // Dateiname, nur zur Anzeige
    QByteArray daten; // TrueType oder OpenType
    bool operator==(const Vorlagenschrift &) const = default;
};

struct Videovorlage {
    QString kennung; // eindeutig in der Veranstaltung
    QString name;
    Vorlagenstil stil;
    QMap<int, Vorlagenlayout> layouts; // Schlüssel: Videobild; fehlt = Auslieferungszustand
    QList<Vorlagenbild> bilder;
    QList<Vorlagenschrift> schriften;
    bool operator==(const Videovorlage &) const = default;
};

inline constexpr int kVideovorlageFormat = 1;
inline constexpr char kVideovorlageEndung[] = "tzvideo";

// Kennung der Einblendung in Dateien und in der Fernsteuerung („paar“, „kissandcry“ …).
QString videobildKennung(Videobild b);
Videobild videobildAusKennung(const QString &k, bool *ok = nullptr);
// Alle Einblendungen in der Reihenfolge des Steuerfensters, ohne „Nichts“.
QList<Videobild> alleVideobilder();
Videoform videoformVon(Videobild b);

// --- Datei -------------------------------------------------------------------
QJsonObject vorlageNachJson(const Videovorlage &v);
bool vorlageAusJson(const QJsonObject &o, Videovorlage &v, QString *fehler = nullptr);
QByteArray vorlageAlsText(const Videovorlage &v, bool lesbar = false);
bool vorlageAusText(const QByteArray &text, Videovorlage &v, QString *fehler = nullptr);
bool speichereVideovorlage(const Videovorlage &v, const QString &pfad, QString *fehler = nullptr);
bool ladeVideovorlage(const QString &pfad, Videovorlage &v, QString *fehler = nullptr);
// Einzelne Teile in der Form der Datei (videoformat.h prüft sie streng, das Laden hier ist nachsichtig).
QJsonObject elementNachJson(const Vorlagenelement &e);
Vorlagenelement elementAusJson(const QJsonObject &o);
QJsonObject videolayoutNachJson(const Vorlagenlayout &l);
Vorlagenlayout videolayoutAusJson(const QJsonObject &o);
QJsonObject stilNachJson(const Vorlagenstil &s);
Vorlagenstil stilAusJson(const QJsonObject &o);
// Erlaubte Wörter eines Schlüssels: "art", "bewegung", "richtung", "kurve", "nur", "einpassen", "ausrichtung".
QStringList vorlagenwoerter(const QString &schluessel);
// Ordner der Vorlagendateien (Dokumente/Tanzturnier/Videovorlagen), wird angelegt.
QString videovorlagenOrdner();
QString neueVorlagenkennung();
// `basis`, mit Zahl dahinter, wenn eine der Vorlagen oder ein mitgelieferter Satz schon so heißt.
QString freierVorlagenname(const QString &basis, const QList<Videovorlage> &vorlagen);

// --- Veranstaltung ------------------------------------------------------------
QList<Videovorlage> videovorlagenDer(const Veranstaltung &v);
// Gewählte Vorlage der Veranstaltung, angemeldet; nullptr = Auslieferungszustand.
std::shared_ptr<const Videovorlage> gewaehlteVideovorlage(const Veranstaltung &v);
// Schreibt Vorlagen und Wahl in die Veranstaltung; true = es hat sich etwas geändert.
bool setzeVideovorlagen(Veranstaltung &v, const QList<Videovorlage> &vorlagen, const QString &gewaehlt);

// --- Bilder und Schriften -----------------------------------------------------
// Macht Bilder und Schriften der Vorlage dem Zeichnen bekannt (nur im Hauptfaden).
void meldeVorlageAn(const Videovorlage &v);
// Bild einer angemeldeten Vorlage; die Kennung ist die Prüfsumme, gilt also für alle Vorlagen.
// Schriftfamilien, die eine eingebettete Schriftdatei mitbringt.
QStringList vorlagenschriftFamilien(const Vorlagenschrift &schrift);
// `quelle`: Vorlage, aus der das Bild neu entsteht, wenn der Speicher es schon verdrängt hat.
QImage vorlagenbild(const QString &kennung, const Videovorlage *quelle = nullptr);
// Nimmt eine Bilddatei in die Vorlage auf und liefert ihre Kennung ("" bei Fehler).
QString nimmBildAuf(Videovorlage &v, const QString &pfad, QString *fehler = nullptr);
// Nimmt eine Schriftdatei auf und liefert die Schriftfamilie ("" bei Fehler).
QString nimmSchriftAuf(Videovorlage &v, const QString &pfad, QString *fehler = nullptr);
// Dasselbe aus Daten im Speicher (`typ`: "png" oder "jpg", passend zu den Daten).
QString nimmBildAuf(Videovorlage &v, const QByteArray &daten, const QString &typ, const QImage &bild);
// Nur Bilder, auf die Stil oder Layouts verweisen.
void entferneUnbenutzteBilder(Videovorlage &v);

// --- Anwenden ------------------------------------------------------------------
// Farben, Schrift und Logo des Stils über die Gestaltung des Steuerfensters.
Videogestaltung mitStil(Videogestaltung g, const Videovorlage *v);

// Die stehenden Teile am Rand (Tafel mit Tanz und Runde oben links, kleine Uhr oben rechts)
// sind keine Einblendungen zum Senden; ihre Layouts liegen unter diesen Schlüsseln.
inline constexpr Videobild kRandTafel = static_cast<Videobild>(1000), kRandUhr = static_cast<Videobild>(1001);
// Layout für alles, was nur Startnummern zeigt (Videoform::Nummern): die Einteilung ohne Namen und große Felder.
// Geht dem Layout der Einblendung vor, das für Zeilen gebaut ist.
inline constexpr Videobild kStartnummern = static_cast<Videobild>(1002);
bool istRandstueck(Videobild b);
// Alles, wofür eine Vorlage ein Layout haben kann: die Einblendungen, die Startnummern und die Randstücke.
QList<Videobild> vorlagenEinblendungen();
QString einblendungsname(Videobild b);
// Szene, aus der ein Randstück seine Elemente füllt ({titel}, {untertitel} oder die Uhrzeit);
// Form `Leer`, wenn die Vorlage der Szene dafür kein Layout hat.
Videoszene randszene(const Videoszene &s, Videobild stueck);
// Farbe eines Elements, wie sie mit dem Stil in `g` gezeichnet wird (videozeichnen.cpp).
QColor vorlagenfarbeAls(const Vorlagenfarbe &f, const Videogestaltung &g, int rang);
// Trifft die Bedingung des Elements zu? `logo`: Es gibt ein Logo (Bedingung „logo“).
bool elementGezeigt(const Vorlagenelement &e, const Videoszene &s, int zeile, bool logo);
// Szene mit ihrer Vorlage versehen (nur, wenn sie für diese Einblendung ein Layout hat).
Videoszene mitVorlage(Videoszene s, const std::shared_ptr<const Videovorlage> &v);
// Hat „Tanz“ dasselbe Layout wie die Tafel oben links (Sätze der Verbände), wird das Bild zu dieser Tafel: Mit und
// ohne „Tanz stehen lassen“ steht sie genau einmal da. Überdecken sich zwei verschiedene Layouts, weicht die Tafel.
Videoszene tanzAlsTafel(Videoszene s);
// `untertitel` ohne den Teil mit dem Länderkürzel, für Layouts, die {nation} daneben zeigen.
QString ohneLand(const QString &untertitel, const Videoszene &s);
// Vollflächiges Hintergrundbild: abschaltbar, außer auf den offiziellen Blättern (hintergrundbildFest).
bool hintergrundbildFest(Videobild b);
bool hatHintergrundbild(const Videovorlage &v); // ohne die offiziellen Blätter
Videovorlage ohneHintergrundbild(Videovorlage v);
// An seiner Stelle läuft Videogestaltung::videobild, solange es eins gibt (hintergrundvideo.h).
Videovorlage mitHintergrundvideo(Videovorlage v);
bool zeigtHintergrundvideo(const Videoszene &s);
// Eigenes Layout der Szene oder nullptr.
const Vorlagenlayout *layoutDer(const Videoszene &s);
// Zeigt die Vorlage bei dieser Einblendung Zahlen je Tanz? Ohne eigenes Layout tut es die mitgelieferte Tabelle.
bool zeigtTanzspalten(const Videovorlage *v, Videobild b);

// --- Platzhalter ---------------------------------------------------------------
struct Platzhalter {
    QString name;         // ohne Klammern
    QString beschreibung; // für den Editor
};
// `zeile`: auch die Platzhalter einer Listenzeile.
QList<Platzhalter> vorlagenPlatzhalter(bool zeile);
// Setzt die Platzhalter ein; `zeile` < 0 = keine Listenzeile.
QString fuellePlatzhalter(const QString &text, const Videoszene &s, int zeile = -1);
// Zahl der Wiederholungen für Elemente „je Zeile“ (Listenzeilen oder Nummern).
int vorlagenzeilen(const Videoszene &s);
// Versatz der Zeile `i` (ab 0) für Elemente „je Zeile“.
QPointF vorlagenversatz(const Vorlagenlayout &l, int i);
// Name eines Platzhalters, wie ihn der Editor zeigt („Startnummer“ statt „kennung“), passend zur Einblendung.
QString platzhalterKlarname(const QString &name, Videobild b);
// Text mit Platzhaltern für den Editor und zurück; Unbekanntes bleibt stehen.
QString mitKlarnamen(const QString &text, Videobild b);
QString ohneKlarnamen(const QString &text, Videobild b);
// Feld eines Elements, wie es in `s` wirklich gezeichnet wird (`mindestbreite`, `folgt`); ohne den Versatz der Zeilen.
QRectF gezeichnetesFeld(const Videoszene &s, const Vorlagenlayout &l, const Vorlagenelement &e, const Videogestaltung &basis);

// --- Bewegung ------------------------------------------------------------------
// Stützpunkte des Auftritts; die einfachen Bewegungen werden dazu ausgeschrieben.
QList<Vorlagenkeyframe> bewegungAlsKeyframes(const Vorlagenelement &e);
// Zustand zum Zeitpunkt `ms` des Auftritts.
Vorlagenkeyframe elementzustand(const Vorlagenelement &e, double ms);
// Ende des Auftritts in ms (ohne Baustein).
double elementdauer(const Vorlagenelement &e);
// Blendet ein Element des Layouts über die Deckkraft ein?
bool layoutBlendet(const Vorlagenlayout &l);

// --- Vorgaben für den Editor ----------------------------------------------------
QString elementartName(Elementart a);
Vorlagenelement neuesElement(Elementart a);
// Layout nur aus dem Baustein: sieht aus wie der Auslieferungszustand.
Vorlagenlayout bausteinlayout();
// Die Elemente `welche` samt den Fassungen für den anderen Fall (mit und ohne Flagge).
QList<int> mitFassungen(const Vorlagenlayout &l, QList<int> welche);
// Einfaches Layout aus eigenen Elementen für die Form dieser Einblendung, zum Weiterbauen.
Vorlagenlayout elementlayout(Videobild b);
// Beispielszene für den Editor: aus der Demo, sonst von Hand gefüllt.
// `zeilen` > 0: so viele Zeilen (Liste, Podest, Punkte, Nummern), um volle und knappe Tafeln zu sehen.
Videoszene videoBeispielszene(Videobild b, bool langeNamen = false, int zeilen = 0);

// --- Prüfen --------------------------------------------------------------------
// Enthält das stehende Bild halbdurchsichtige Bildpunkte? Dann trennt eine
// Key-Farbe nicht sauber; es braucht NDI, OMT oder SDI mit Key und Fill.
bool videoBrauchtAlpha(const Videoszene &s, const Videogestaltung &g);
// Was an der Vorlage dieser Szene nicht stimmt und der Bediener wissen muss: fehlende
// Schrift, fehlendes Bild, leeres Layout, Zeilen außerhalb des Bilds, sehr langer Auftritt.
QStringList vorlagenmaengel(const Videoszene &s);
// Schriften, die nicht in der Vorlage stecken: Ein anderer Rechner muss sie selbst haben.
QStringList nichtMitgegebeneSchriften(const Videovorlage &v);
// Zeigt das Layout der Szene {uhrzeit} oder {datum}? Dann muss das Bild mit der Uhr neu entstehen.
bool vorlageZeigtUhrzeit(const Videoszene &s);
// Vorlagen der Veranstaltung, die diese Programmfassung nicht lesen kann (bleiben erhalten).
int unlesbareVideovorlagen(const Veranstaltung &v);
// Längste Zeiten einer Bewegung; darüber wartete die nächste Einblendung zu lange.
inline constexpr double kVorlageBewegungMax = 5000, kVorlageStuetzpunktMax = 10000, kVorlageZeilentaktMax = 500;
// Elemente, die über den Sicherheitsrand (5 %) hinausragen, mit Namen.
QStringList elementeAusserhalb(const Vorlagenlayout &l);

} // namespace tz

#include "videogestaltung.h"
#include "videoszene.h"

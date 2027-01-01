// Videoausgabe: Einblendungen für Livestream und Saalbild direkt aus dem
// Turnierbüro (Menü „Turnier → Videoausgabe …“). Ein Steuerfenster wählt, was
// gezeigt wird; ein randloses Ausgabefenster zeigt es auf einem zweiten
// Bildschirm (HDMI/SDI-Wandler, Bildmischer) oder als Fenster für die
// Fensteraufnahme der Streaming-Software. Hintergrund: Schwarz, Key-Farbe
// (Chroma-Key im Bildmischer) oder ein Bild.
//
// Aufbau in drei Schichten, damit sich der Inhalt ohne Fenster prüfen lässt:
//   baueVideoszene   – Modell + Auswahl → Texte der Einblendung (kein Zeichnen)
//   zeichneVideoszene – Texte → Bild (QPainter, beliebige Größe)
//   VideoAusgabe / VideoSteuerung – Fenster
//
// Auswahl und Sendung sind getrennt: Blättern und Schreiben ändern nie, was zu
// sehen ist. Ein Knopf oder seine Taste blendet ein und wieder aus. Im
// Vorschau-Modus legen sie die Einblendung erst in die Vorschau, und
// „Auf Sendung“ übernimmt sie in die Ausgabe.
//
// Nichts wird vorzeitig gezeigt: Qualifizierte/Ausgeschiedene erst, wenn die
// nächste Runde angelegt ist; Ergebnis und Siegerehrung erst, wenn die Endrunde
// vollständig und fehlerfrei ausgewertet ist. Sonst bleibt die Einblendung
// leer und `Videoszene::hinweis` nennt den Grund.
#pragma once

#include "kern/modell.h"
#include "hintergrundvideo.h"
#include "videovorlage.h"

#include <QBasicTimer>
#include <QColor>
#include <QDateTime>
#include <QDialog>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QList>
#include <QMap>
#include <QPointer>
#include <QRect>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTime>
#include <QWidget>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QFrame;
class QGridLayout;
class QGroupBox;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPainter;
class QPushButton;
class QShortcut;
class QSpinBox;
class QTimeEdit;
class QTimer;

namespace tz {

class VideoFernsteuerung;
struct Automatikplan;
struct Automatikschritt;

enum class Videobild {
    Nichts,          // nur Hintergrund (Kamerabild bleibt frei)
    Tanz,            // Bauchbinde: Turnier, Runde, aktueller Tanz
    Paar,            // Bauchbinde: Startnummer, Namen, Verein
    Offizieller,     // Bauchbinde: Turnierleitung oder Wertungsrichter
    Einteilung,      // Gruppe der Rundenauslosung mit Startnummern
    Qualifizierte,   // Startnummern für die nächste Runde
    Ausgeschiedene,  // in dieser Runde ausgeschiedene Paare
    Ergebnis,        // Ergebnisliste, seitenweise
    Wertung,         // Endrunde: Plätze je Tanz und Summe
    Siegerehrung,    // ein Platz groß
    Pause,           // Pausentafel
    Infotext,        // freie Bauchbinde, zwei Zeilen
    Uhr,             // Uhrzeit oben rechts
    Eroeffnung,      // Titeltafel: Veranstaltung, Turnier, Ort
    Wertungsgericht, // alle Wertungsrichter der Runde
    Zwischenstand,   // laufende Endrunde: Plätze der schon gewerteten Tänze
    Podest,          // die ersten drei nebeneinander
    Zeitplan,        // laufender und nächste Blöcke der Fläche, seitenweise
    AlsNaechstes,    // Bauchbinde: Zeit und nächster Block der Fläche
    KissAndCry,      // absolute Wertung: Punkte eines Paars im gewählten Tanz, schrittweise
    Tanzpunkte,      // Ergebnis nach Tanz: Plätze aller Paare im gewählten Tanz, absolute Wertung mit Kategorien
};

QString videobildName(Videobild b);
// Ändert sich mit der Uhr: Zeiten nach der Prognose des Zeitplans.
inline bool ausZeitplan(Videobild b) { return b == Videobild::Zeitplan || b == Videobild::AlsNaechstes; }
// Ist die Uhrzeit auf der Pausentafel erreicht? Über Mitternacht: höchstens zwölf Stunden voraus.
inline bool pauseVorbei(const QTime &bis, const QTime &jetzt)
{
    return bis.isValid() && (jetzt.secsTo(bis) + 86400 - 1) % 86400 >= 43200;
}
// Zeigt das Bild, wer gewonnen hat? Dann braucht die Fernsteuerung die Freigabe.
inline bool verraetErgebnis(Videobild b)
{
    return b == Videobild::Ergebnis || b == Videobild::Wertung || b == Videobild::Siegerehrung || b == Videobild::Podest;
}

// Was gezeigt werden soll. Indizes beziehen sich auf die Veranstaltung.
struct Videowahl {
    Videobild bild = Videobild::Nichts;
    int turnier = -1;      // Index in Veranstaltung::turniere
    int runde = -1;        // Index in Turnier::runden
    int tanz = 0;          // Index in den Tänzen der Runde
    int gruppe = 0;        // Index der Gruppe der Auslosung
    int startnummer = 0;   // Paar
    int offizieller = 0;   // > 0: Funktionär-ID, < 0: -Wertungsrichter-ID
    int platz = 0;         // Siegerehrung: Index der Ergebniszeile
    int seite = 0;         // Listen: Seite; Kiss and Cry: so viele Felder sind aufgedeckt
    QString text1, text2;  // Infotext
    QTime pauseBis;        // Pause: „Weiter um …“, ungültig = ohne Zeit
    QString pauseMit;      // Pause: was danach kommt, darf leer sein
    QDateTime jetzt;       // Zeitplan und Pause: Uhrzeit dazu, ungültig = jetzt
    bool namen = false;    // Einteilung: Paare mit Namen statt Startnummern und nächster Gruppe
    bool tanzspalten = true; // Wertung, Zwischenstand: Die Vorlage zeigt Zahlen je Tanz (videovorlage.h, zeigtTanzspalten)
};

inline constexpr int kNeutralerPlatz = 99; // Platz ohne Medaillenfarbe (Zwischenstand)
inline constexpr int kOhnePlatz = -1; // disqualifiziert oder ohne Platz

struct Videozeile {
    QString links;  // Platz oder Startnummer
    QString mitte;  // Name
    QString rechts; // Verein
    QString rechtsUnten; // Bundesland oder Ländercode
    int rang = 0;   // Platz für die Medaillenfarbe; 0 = `links` ist kein Platz, kOhnePlatz = graues Feld
    QString flagge; // Kennung für flaggenbild(), "" = keine
    QString kuerzel; // Liste mit Zahlen: Nation neben der Flagge („GER“), weil `rechts` dort fehlt
    bool hervor = false; // Liste: hervorgehoben (wer eben getanzt hat)
    QStringList mitteKurz; // kürzere Fassungen des Namens, längste zuerst
    QString nummer;        // Startnummer, auch wenn links der Platz steht
    QString nation;        // Ländercode („GER“), leer ohne Land
    QStringList werte;     // je Eintrag in Videoszene::spalten, statt `rechts`; leer = `rechts` über die Spalten
    bool operator==(const Videozeile &) const = default;
};

enum class Videoform { Leer, Bauchbinde, Liste, Nummern, Tafel, Uhr, Podest, Punkte };

// Vorlage, nach der die Szene gezeichnet wird (videovorlage.h); leer = Auslieferungszustand.
// Gleich ist, was gleich aussieht: derselbe Zeiger oder derselbe Inhalt.
struct Vorlagenzeiger {
    std::shared_ptr<const Videovorlage> p;
    bool operator==(const Vorlagenzeiger &o) const;
};

struct Videoszene {
    Videoform form = Videoform::Leer;
    QString kennung;          // Bauchbinde: Feld links (Startnummer, Platz)
    QString titel;            // Hauptzeile bzw. Kopfzeile
    QStringList titelKurz;    // Bauchbinde: kürzere Fassungen des Namens, längste zuerst
    QString oberzeile;        // Bauchbinde: schmale Zeile über dem Balken (Turnier und Runde)
    QString untertitel;       // zweite Zeile
    QStringList untertitelKurz; // Fassungen ohne ganze Teile, ausführlichste zuerst (Bauchbinde, Kopf im Grafiksatz)
    bool untertitelOhneLogo = false; // `untertitel` nur ohne Logo; mit Logo gilt die erste kürzere Fassung
    QString hervorgehoben;    // Tafel: Zeile zwischen Titel und Untertitel („Weiter um 15:30 Uhr“)
    QString flagge;           // Bauchbinde: Kennung für flaggenbild(), "" = keine
    // Liste; bei Punkte die Felder: links Kürzel (leer = Ergebnisfeld), mitte Name,
    // rechts Wert (leer = noch verdeckt), rechtsUnten Zusatz, rang Platz.
    QList<Videozeile> zeilen;
    // Steht unabhängig vom Bild, weicht aber großen Tafeln: oben links der Tanz
    // („Tango“, „Endrunde · Tanz 2 von 5“, leer = keine), oben rechts die kleine Uhr.
    QString ecke1, ecke2;
    bool zusatzuhr = false;
    QStringList spalten;      // Liste mit Zahlen: Spaltenköpfe, sonst leer
    QString legende;          // Liste: schmale Zeile unter der letzten („TQ Technical Quality · …“)
    bool summenspalte = false; // die letzte Spalte ist die Summe
    int rang = 0;             // Siegerehrung: Platz für die Medaillenfarbe
    bool sieger = false;      // Siegerehrung, Platz 1: größere Bauchbinde, Lichtstreif beim Auftritt
    QString herkunftHinweis;  // nicht erkannte Nation/LTV (nur für die Steuerung)
    QStringList nummern;      // Nummernraster
    QString danachTitel;      // Nummernraster: wer als Nächstes tanzt („Danach: Tango, Gruppe 1 / 2“), leer = niemand
    QStringList danach;       // … und die Startnummern dazu
    bool kopfImLayout = false; // Nummernraster: Turnier und Runde zeigt das Layout, darunter nur Schrift ohne Kacheln (setzt das Zeichnen)
    int seiten = 1;           // Listen: Anzahl Seiten
    QString hinweis;          // warum nichts gezeigt wird (nur für die Steuerung)
    // Für eigene Vorlagen: welche Einblendung es ist, weitere Platzhalter
    // („turnier“, „runde“, „tanz“, „veranstaltung“) und die Vorlage selbst. Sie
    // reist mit der Szene, damit ein neues Layout erst mit dem nächsten Bild auf Sendung geht.
    Videobild bild = Videobild::Nichts;
    QMap<QString, QString> felder;
    // Dieselben Angaben für die Tafel am Rand: Sie gehört zu ihrem eigenen Turnier, nicht zur Einblendung daneben.
    QMap<QString, QString> randfelder;
    Vorlagenzeiger vorlage;
    bool operator==(const Videoszene &) const = default;
};

inline constexpr int kVideoZeilenJeSeite = 8;
// Bis zu so vielen Paaren erscheinen Qualifizierte, Battles und auf Wunsch die Einteilung
// (Videowahl::namen) mit Namen (seitenweise), darüber als Nummernraster.
inline constexpr int kVideoNamenHoechstens = 24;
// Startnummern je Seite, damit die Ziffern lesbar bleiben; neben der nächsten Gruppe („Danach“) so viele je Feld.
inline constexpr int kVideoNummernJeSeite = 96;
inline constexpr int kVideoNummernGeteilt = 48;

// Texte in der Sendesprache des gewählten Turniers (videoEnglisch), die Hinweise für den
// Bediener (`hinweis`, `herkunftHinweis`) immer in der Sprache der Oberfläche.
Videoszene baueVideoszene(const Veranstaltung &v, const Videowahl &w);
// Ist die Sendesprache dieses Turniers Englisch, egal wie die Oberfläche steht? Bei der WDSF.
bool videoEnglisch(const Turnier &t);
// Anzeigename des Starters mit der Startnummer im Turnier ("" wenn unbekannt).
QString videoStarterName(const Veranstaltung &v, const Turnier &t, int startnummer);
// Rundenname für Zuschauer: wie rundenName(), Runden aus den Übrigen heißen „Kleines Finale“.
QString videoRundenName(const Veranstaltung &v, const Turnier &t, int runde);
// Wie viele Gruppen, Battles oder Durchgänge (Jack & Jill, Finale) sich bei der Einteilung wählen lassen, mindestens 1.
int videoGruppen(const Turnier &t, const Runde &r);
// Finale mit zugelosten Partnern: Jeder tanzt mit jedem, statt Gruppen gibt es Durchgänge.
bool videoDurchgaenge(const Runde &r);
// Zweite Zeile der Tafel oben links: „Endrunde · Tanz 2 von 5“, bei nur einem Tanz die Runde.
QString videoRundeTanz(const Veranstaltung &v, const Turnier &t, int runde, int tanz);
// Turniertitel; ohne Titel aus Startgruppe, Klasse und Art.
QString videoTurnierName(const Turnier &t);
// Dasselbe für das, was alle auf der Fläche angeht: Gemeinsam getanzt (führendes Turnier) nennt es alle Klassen.
QString videoKlassenName(const Veranstaltung &v, const Turnier &t);
// Letzte Runde ist eine Endrunde, vollständig ausgewertet, und keine angesetzte
// Stichrunde um Platz 1 steht noch aus. Gemeinsam getanzte Turniere (F I 6): das führende entscheidet für beide.
bool videoErgebnisSteht(const Veranstaltung &v, const Turnier &t);
// Kommt diese Endrunde nach Plätzen hinter einer anderen (Kleines Finale)?
bool videoNachrangig(const Turnier &t, int runde);
// Wie videoErgebnisSteht; das Kleine Finale steht schon, wenn es selbst gewertet ist.
bool videoWertungSteht(const Turnier &t, int runde);
// Endrunde mit einem Vortrag und offen gezeigten Plätzen (DTV-Formation)?
bool videoOffenePlaetze(const Runde &r);
// Zwischenstand nach dem letzten Auftritt? Dann zeigt er die Wertung und braucht deren Freigabe.
bool videoIstEndstand(const Veranstaltung &v, const Videowahl &w);
// Platz 1 ist geteilt und die angesetzte Stichrunde noch nicht ausgewertet?
bool videoStichrundeOffen(const Veranstaltung &v, const Turnier &t);

enum class Videohintergrund { Schwarz, Keyfarbe, Bild, Durchsichtig };

struct Videogestaltung {
    Videohintergrund hintergrund = Videohintergrund::Keyfarbe;
    // Magenta statt Grün: Ein grüner Key stanzt das Grün aus Flaggen (Italien, Sachsen …).
    QColor keyfarbe = QColor(255, 0, 255);
    QString bildPfad;
    QColor balkenVon = QColor(18, 40, 86);
    QColor balkenBis = QColor(36, 84, 160);
    QColor akzent = QColor(232, 176, 32);
    QColor text = QColor(255, 255, 255);
    QString logoPfad;       // Logo auf weißer Platte in Köpfen, Tafeln und Bauchbinden; leer = keins
    // Aus der Vorlage (videovorlage.h): Schrift der Einblendungen (leer = Inter),
    // Farben für Platz 2 und 3, Logo aus der Vorlage (Bildkennung, geht logoPfad vor),
    // Farbe der Platte unter dem Logo (durchsichtig = keine Platte).
    QString schrift;
    QColor silber = QColor(200, 206, 214);
    QColor bronze = QColor(205, 137, 80);
    QString logoBild;
    QColor logoplatte = QColor(255, 255, 255);
    // Gewählte Vorlage; ihre Layouts kommen über mitVorlage() in die Szene, ihr Stil über mitStil().
    std::shared_ptr<const Videovorlage> vorlage;
    bool bewegung = true;   // Ein- und Ausblenden animiert
    bool uhrZusatz = false; // kleine Uhr oben rechts zu jeder Einblendung
    // Hintergrundvideo der Vorlage. Wer zeichnet, holt sich vor jedem Bild einmal `videobild`, damit alle
    // Streifen dasselbe zeigen. Ohne `videobild` steht das Bild der Vorlage.
    std::shared_ptr<const Videoquelle> video;
    QImage videobild;
};

// Zeichnet Hintergrund und Einblendung in `flaeche` (gedacht für 16:9).
void zeichneVideoszene(QPainter &p, const QRect &flaeche, const Videoszene &s, const Videogestaltung &g);

// Bauchbinde, wie sie neben Kennung, Flagge und Logo Platz hat (für die Prüfungen);
// Größen in Bildpunkten bei 1920 × 1080.
struct Videobinde {
    QStringList namen; // eine oder zwei Zeilen
    QString untertitel;
    int namensgroesse = 0, untergroesse = 0;
    double logobreite = 0;
};
Videobinde videoBinde(const Videoszene &s, const Videogestaltung &g);

// Übergang von einer Szene zur nächsten, `ms` nach seinem Beginn. Bewegt nur
// deckende Flächen (Aufdecken, Schieben), damit der Key sauber trennt. Ab
// videouebergangDauer() gleich zeichneVideoszene(nach).
double videouebergangDauer(const Videoszene &von, const Videoszene &nach);
// Bis hierhin baut sich das Bild auf; danach kommt nur noch Zierde (Lichtstreif).
double videoaufbauDauer(const Videoszene &von, const Videoszene &nach);
// Stand abgelöster Auftritte in `von`, in ms seit ihrem Beginn; < 0 = das Stück stand fertig.
struct Videostand {
    double bild = -1, tafel = -1, uhr = -1; // Einblendung, Tafel am Rand, kleine Uhr
    bool gesetzt() const { return bild >= 0 || tafel >= 0 || uhr >= 0; }
};
// `stand`: Auftritte in `von`, die unterbrochen wurden; sie gehen von dort aus ab oder laufen weiter.
void zeichneVideouebergang(QPainter &p, const QRect &flaeche, const Videoszene &von, const Videoszene &nach, double ms,
                           const Videogestaltung &g, const Videostand &stand = {});

// Bewegungsablauf: was steht, was sich gerade bewegt und was danach kommt. Die
// Zeit (ms, beliebiger Anfang) kommt von außen: im Fenster die Uhr, im
// Bildgeber (videosignal.h) die Bildnummer.
class Videoablauf {
public:
    // Wechselt zu `s`. Baut sich noch ein Bild auf, folgt `s` danach. Wegnehmen
    // mitten im Aufbau schneidet sofort; steht nur Tafel oder Uhr aus eigenen
    // Elementen auf Sendung, geht sie sofort von ihrem Stand aus ab. true = es bewegt sich jetzt etwas.
    bool zeige(const Videoszene &s, bool bewegt, double jetzt);
    // Vor jedem Bild; true = es ist neu zu zeichnen (Bewegung läuft oder endet gerade).
    bool weiter(double jetzt);
    bool laeuft() const { return m_laeuft; }
    // Steht ein Hintergrundvideo im Bild? Dann ist auch ohne Bewegung neu zu zeichnen.
    bool zeigtVideo() const { return zeigtHintergrundvideo(m_szene) || (m_laeuft && zeigtHintergrundvideo(m_von)); }
    const Videoszene &szene() const { return m_szene; }
    void male(QPainter &p, const QRect &flaeche, const Videogestaltung &g, double jetzt) const;

private:
    void beginne(const Videoszene &s, double jetzt, const Videostand &stand = {});
    Videostand staende(const Videoszene &naechste, double jetzt) const;
    double dauer(bool nurAufbau) const;
    bool raeumtNoch(double jetzt) const;
    Videoszene m_szene; // Ziel; steht, solange keine Bewegung läuft
    Videoszene m_von;
    std::optional<Videoszene> m_danach;
    double m_seit = 0;
    Videostand m_stand;      // Auftritte in m_von, die abgelöst wurden
    double m_wartetSeit = 0; // seit wann m_danach wartet
    bool m_laeuft = false;
};

// Hilfslinien für die Vorschau: 3,5 % (weiß) und 5 % (gelb) Rand.
void zeichneSicherheitsraender(QPainter &p, const QRectF &flaeche);
// Testbild zum Einmessen: Farbbalken, Graukeil, Schwarz- und Weißpegel, Key-Feld
// (durchsichtig), Sicherheitsränder und ein Balken, der je Bild einen Schritt
// wandert. `text` nennt Weg und Format.
void zeichneTestbild(QPainter &p, const QRect &flaeche, qint64 bildNummer, double bilderJeSekunde, const QString &text,
                     const Videogestaltung &g);

// Beispielbilder aller Einblendungen der Demo-Veranstaltung als PNG (1920×1080)
// in `ordner`; liefert die Zahl der Fehler. Für `--video-beispiele ORDNER`.
int schreibeVideoBeispiele(const QString &ordner, QStringList *bericht = nullptr);
// Umschalten und Rückfall prüfen und beide Zeichenwege in echten Fenstern messen
// (Zeichenzeit, ausgelassene Bilder), 1920×1080 und 3840×2160. Für `--video-messen`.
QStringList messeVideowege(int *fehler);
// Ein Tanzname im Spaltenkopf: höchstens zwei Zeilen, mehr passt nicht hinein.
QStringList spaltenkopfZeilen(const QString &tanz);
// Texte, die das Zeichnen seit dem letzten Aufruf mit „…“ gekürzt hat, ungekürzt; für Prüfungen.
QStringList nimmGekuerzteTexte();

// Was das stehende Bild an Flächen und Texten eigener Elemente enthält, hinten → vorn (Raster
// 1920 × 1080), für die Prüfung einer Vorlage (videoformat.h). Der Baustein steht nicht darin.
struct Zeichenteil {
    const Vorlagenelement *element = nullptr; // im Layout der Vorlage
    int zeile = -1;
    bool text = false;
    QRectF feld; // bei Text nur so breit wie die Schrift, aber so hoch wie das Feld
    QColor farbe, farbeBis; // Fläche: Verlauf; Text: nur `farbe`
    bool senkrecht = false;
    QString inhalt;
    int groesse = 0; // gezeichnete Schriftgröße
    bool gekuerzt = false;
};
QList<Zeichenteil> zeichenliste(const Videoszene &s, const Videogestaltung &g);
// Nimmt Befehle als JSON-Zeilen an und bedient damit das Steuerfenster ohne
// Anzeige (videopruefstand.cpp). Für `--video-pruefstand`, genutzt von tests/behave.
int starteVideoPruefstand();
// Für den Selbsttest (Teil „videofolge“): was sich nur am Steuerfenster und am gezeichneten Bild prüfen lässt.
void videoOberflaechentest(const std::function<void(bool, const QString &)> &pruefe);
// Dasselbe Fenster, bedient mit Maus und Tastatur auf Bildpunkten (videobedienprobe.cpp).
// Für `--video-bedienen SOCKEL`, gesteuert von werkzeuge/video-bedienen.py.
int starteVideoBedienung(const QString &sockel);

// Womit das Ausgabefenster arbeitet. Gezeichnet wird auf beiden Wegen vom
// selben Code in dieselben Bildpunkte; „Grafikkarte“ zeigt die Bilder über
// videogpu.h im Takt des Bildschirms (ADR-24).
enum class Zeichenweg { Prozessor, Grafikkarte };

// Zeitpunkte und Zeichenzeiten der Bilder einer Messung.
struct Videomessung {
    QList<qint64> fertigNs;
    QList<qint64> zeichnenNs;
};

class VideoGpuflaeche;
class VideoSignalzeile;
class Wachhalter;

// Zeichenfläche; als Vorschau im Steuerfenster und als Ausgabefenster.
class VideoAusgabe : public QWidget {
    Q_OBJECT
public:
    explicit VideoAusgabe(QWidget *eltern = nullptr);
    // Wechselt zu `s`, mit Bewegung, wenn setzeBewegt() und die Gestaltung es
    // vorsehen. Baut sich noch ein Bild auf, folgt `s` danach; Wegnehmen
    // schneidet dann sofort.
    void zeige(const Videoszene &s, const Videogestaltung &g);
    void setzeBewegt(bool an) { m_bewegt = an; }
    bool laeuft() const { return m_ablauf.laeuft(); }
    const Videoszene &szene() const { return m_ablauf.szene(); }
    // Sicherheitsränder über dem Bild (nur für Vorschauen).
    void setzeHilfslinien(bool an) { m_hilfslinien = an; update(); }
    // Testbild statt der Einblendungen, solange `text` nicht leer ist.
    void setzeTestbild(const QString &text);
    // Wechselt sofort, auch mitten in einer Bewegung; Bild und Warteschlange
    // bleiben. Geht die Grafikkarte nicht, bleibt der Prozessor, `grund` sagt, warum.
    bool setzeZeichenweg(Zeichenweg w, QString *grund = nullptr);
    Zeichenweg zeichenweg() const { return m_flaeche ? Zeichenweg::Grafikkarte : Zeichenweg::Prozessor; }
    VideoGpuflaeche *gpuflaeche() const { return m_flaeche; }
    void setzeMessung(Videomessung *m) { m_messung = m; }

    // Fragt vor dem Schließen (Esc, X); ohne Funktion wird nicht gefragt.
    std::function<bool()> darfSchliessen;
    // Längste Zeichenzeit der letzten Bewegungen in ms (klingt ab), 0 = noch keine.
    double zeichnenMs() const { return m_zeichnenMs; }

signals:
    void geschlossen();
    // Die Grafikkarte ist ausgefallen, der Prozessor hat übernommen.
    void zeichenwegGefallen(const QString &grund);

protected:
    bool event(QEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    void timerEvent(QTimerEvent *e) override;

private:
    void takte();                // Bildtakt nach dem Stand des Ablaufs an- oder abstellen
    bool zeigtVideo() const { return m_gestaltung.video && m_testbild.isEmpty() && m_ablauf.zeigtVideo(); }
    void schalteWeiter();        // Bewegung zu Ende? Nächste aus der Warteschlange?
    double jetzt() const { return static_cast<double>(m_zeit.nsecsElapsed()) / 1e6; }
    void fordereBild();          // auf dem gewählten Weg neu zeichnen
    void male(QPainter &p);      // ganze Fläche, in Fensterpunkten

    Videoablauf m_ablauf;
    Videogestaltung m_gestaltung;
    bool m_bewegt = false;
    bool m_hilfslinien = false;
    QString m_testbild;
    quint64 m_videonummer = 0; // zuletzt gezeichnetes Bild des Hintergrundvideos
    QBasicTimer m_takt;  // Bildtakt beim Prozessor; bei der Grafikkarte gibt ihn der Bildwechsel, außer es läuft nur das Video
    QBasicTimer m_wacht; // überwacht die Grafikkarte
    QElapsedTimer m_zeit;
    QWidget *m_rahmen = nullptr;          // bettet m_flaeche ein und besitzt sie
    VideoGpuflaeche *m_flaeche = nullptr; // nullptr = Prozessor
    Videomessung *m_messung = nullptr;
    double m_zeichnenMs = 0;
};

class VideoSteuerung : public QDialog {
    Q_OBJECT
public:
    explicit VideoSteuerung(const Veranstaltung &v, QWidget *eltern = nullptr);
    ~VideoSteuerung() override;

    void setzeTurnier(int turnier);
    // Nach Änderungen am Modell: Auswahllisten und Bild neu aufbauen.
    void aktualisiere();
    // Legt `bild` in die Vorschau (bzw. leert sie, wenn es schon dort liegt).
    // Das Sendebild ändert sich dadurch nicht.
    void schalte(Videobild bild);
    // Knopf oder Taste der Einblendung. Mit Vorschau-Modus wie schalte(), sonst gleich auf
    // Sendung und beim zweiten Mal wieder weg; ist inzwischen z. B. ein anderes Paar
    // gewählt, wechselt sie dorthin.
    void druecke(Videobild bild);
    // Mit Vorschau-Modus geht alles erst in die Vorschau und mit „Auf Sendung“ hinaus. Speichert nichts.
    void setzeVorschaumodus(bool an);
    bool vorschaumodus() const { return m_vorschauAn; }
    // Warum `bild` mit der jetzigen Auswahl nichts zu zeigen hätte; leer = verfügbar.
    QString fehltFuer(Videobild bild) const;
    // Wie schalte(), leert die Vorschau aber nie.
    void waehle(Videobild bild);
    // Feld "runde", "tanz", "gruppe", "paar", "offizieller", "platz" oder "seite"
    // um `d` weiterstellen; false = unbekanntes Feld.
    bool blaettere(const QString &feld, int d);
    void setzeInfotext(const QString &zeile1, const QString &zeile2);
    // Pausentafel: Ende (ungültig = ohne Zeit) und was danach kommt.
    void setzePause(const QTime &bis, const QString &mit);
    // Bauchbinden nach `sekunden` ausblenden, 0 = stehen lassen. Die
    // Siegerehrung bleibt immer stehen. Speichert nichts.
    void setzeAutoAus(int sekunden);
    // Kiss and Cry: nächstes Feld nach `sekunden` von selbst aufdecken, 0 = von Hand.
    void setzeAufdecken(int sekunden);
    // Einteilung mit Namen statt Startnummern; gilt ab dem nächsten „Auf Sendung“.
    void setzeEinteilungNamen(bool an);
    // Mehrseitige Listen auf Sendung von selbst weiterblättern, im Kreis.
    enum class Blaettern { Nie, Wertungsgericht, Alle };
    void setzeBlaettern(Blaettern was, int sekunden);
    // Vollflächiges Hintergrundbild der Vorlage: zeigen, weglassen oder durch das Video `pfad` ersetzen
    // (leer = das bisherige). Auf den offiziellen Blättern bleibt das Bild immer.
    enum class Vorlagengrund { Bild, Ohne, Video };
    void setzeVorlagengrund(Vorlagengrund was, const QString &pfad = {});
    // Gewählt, aber noch kein Bild und kein Fehler (Prüfstand).
    bool videoLaedt() const { return m_gestaltung.video && m_gestaltung.video->nummer() == 0; }
    // Wurde genau das, was für `bild` gewählt ist, zuletzt gesendet?
    bool zuletztGesendet(Videobild bild) const;
    // Automatik: blendet nach dem Ablauf von selbst ein und aus (videoautomatik.h). Beginnt bei
    // jedem Öffnen ausgeschaltet. Wer von Hand sendet oder ausblendet, schaltet sie damit aus.
    void setzeAutomatik(bool an);
    bool automatikAn() const { return m_automatik; }
    // Paare der nächsten Runde erst so lange, nachdem sie angelegt ist: Der Saal erfährt es zuerst.
    void setzeAutomatikWartezeit(int minuten);
    void spuleAutomatik(int sekunden); // Prüfstand: Uhr vorstellen
    // Vorschau auf Sendung geben; false, wenn dort nichts Zeigbares liegt.
    bool sende();
    // Wie sende(), fragt aber vor dem ersten Ergebnisbild eines Turniers nach,
    // wenn die Ausgabe läuft. „Jetzt zeigen“ gibt das Ergebnis zugleich frei.
    bool sendeMitRueckfrage();
    // Sendebild leeren (nur Hintergrund); `grund` erscheint im Steuerfenster.
    void nimmWeg(const QString &grund = QString());
    Videowahl wahl() const { return m_wahl; }             // Vorschau
    const Videoszene &szene() const { return m_szene; }   // Vorschau
    // Freigabe des Ergebnisses im gewählten Turnier. Ohne sie sendet die
    // Fernsteuerung nichts, was das Ergebnis verrät, und sendeMitRueckfrage()
    // fragt nach. Die Stufe Siegerehrung gibt nur die Plätze einzeln frei; ist
    // Platz 1 gezeigt, gilt sie für alles. Gilt nur für den Ergebnisstand bei der
    // Freigabe; jede Korrektur hebt sie auf.
    enum class Freigabe { Gesperrt, Siegerehrung, Alles };
    Freigabe freigabe() const;
    void setzeFreigabe(Freigabe f);
    // Darf `bild` ohne Rückfrage hinaus? Zwischenstand und Ergebnis nach Tanz haben je Tanz eine eigene Freigabe.
    bool freigegeben(Videobild bild) const;
    bool ergebnisFreigegeben() const { return freigabe() == Freigabe::Alles; }
    void setzeErgebnisFreigabe(bool an) { setzeFreigabe(an ? Freigabe::Alles : Freigabe::Gesperrt); }
    Videowahl sendewahl() const { return m_sendewahl; }
    const Videoszene &sendeszene() const { return m_sendeszene; }
    VideoAusgabe *ausgabe() const { return m_ausgabe; }
    // Ausgabefenster auf dem gewählten Bildschirm öffnen bzw. alle Ausgaben
    // beenden, ohne Rückfrage. Die erste Ausgabe beginnt leer: Was vorher geprobt
    // wurde, geht nicht von selbst hinaus.
    void setzeAusgabeAktiv(bool an);
    // Läuft irgendein Weg: Bildschirm, NDI, OMT, SDI oder Key/Fill?
    bool ausgabeAktiv() const;
    bool ausgabeBewegt() const; // auf dem Bildschirm läuft gerade ein Auftritt oder Abgang
    // Signalweg "sdi", "ndi", "omt", "browser" oder "schirme" starten; false mit Grund, wenn es nicht geht.
    bool starteWeg(const QString &weg, QString *grund);
    bool eckeAn() const { return !m_ecke1.isEmpty(); }
    QString ecke() const { return m_ecke1; }
    // Farben und Logo wechseln auf Sendung erst mit dem nächsten Bild.
    Videogestaltung sendegestaltung() const;
    // Stehende Tafel mit Tanz und Runde; folgt jeder gesendeten Tanz-Einblendung.
    void schalteEcke(bool an);
    // Fragt nach, wenn etwas auf Sendung ist. false = Bediener will weiterlaufen lassen.
    bool darfEnden();
    // --- Bedienseite im Browser (videofernsteuerung.h) ---
    // Bild der Vorschau oder der Sendung, wie es im Steuerfenster steht, und seine
    // Nummer: Sie ändert sich mit jedem neuen Bild.
    QImage fernbild(bool sendung, const QSize &groesse) const;
    qint64 fernnummer(bool sendung) const;
    // Auswahllisten samt gewähltem Eintrag; bei "gruppe" und "seite" nur Wert und Anzahl.
    struct Fernliste {
        QString feld, name;
        QStringList eintraege;
        int gewaehlt = -1, anzahl = 0;
    };
    QList<Fernliste> fernlisten() const;
    bool waehleEintrag(const QString &feld, int nr);
    bool waehleStartnummer(int nr); // legt das Paar in die Vorschau; false = nicht in dieser Runde
    // Zum gezeigten Bild passendes Feld für Strg+Pfeiltasten.
    QString blaetterfeld() const;
    const QStringList &rotHinweise() const { return m_rotHinweise; }
    const QStringList &gelbHinweise() const { return m_gelbHinweise; }
    bool testbildAn() const { return m_testbild; }
    // Muss vor dem Senden der Vorschau jemand das Ergebnis freigeben? Text der Frage und
    // eine Marke für genau diesen Stand; leer, wenn nichts zu fragen ist.
    struct Rueckfrage {
        QString titel, text, zusatz, marke;
    };
    Rueckfrage rueckfrage() const;
    // Freigeben und senden, wonach gefragt wurde; false, wenn sich seither etwas geändert hat.
    bool gibFreiUndSende(const QString &marke);
    // Von der Fernsteuerung abgelehnter Befehl, damit es der Bediener auch hier sieht.
    void meldeFernbefehl(const QString &grund);
    // Zur laufenden Runde des laufenden Turniers; false, wenn nichts läuft.
    bool zurLaufendenRunde();
    // Was gerade getanzt wird, wenn etwas anderes gewählt ist; sonst leer.
    QString laeuftAnderes() const;
    // Vorlagen (videovorlage.h): die der Veranstaltung und die gewählte, "" = Auslieferungszustand.
    const QList<Videovorlage> &vorlagen() const { return m_vorlagen; }
    QString vorlagenkennung() const { return m_vorlagenkennung; }
    // Übernimmt Vorlagen und Wahl und schreibt sie über `speichereVorlagen` in die Veranstaltung.
    void setzeVorlagen(const QList<Videovorlage> &vorlagen, const QString &gewaehlt);
    void waehleVorlage(const QString &kennung);
    // Vorlage nur für das gewählte Turnier: "" = wie die Veranstaltung, "-" = Auslieferungszustand.
    void waehleTurniervorlage(const QString &kennung);
    // Was beim gewählten Turnier gilt, "" = Auslieferungszustand.
    QString geltendeVorlage() const { return geltendeVorlage(turnier()); }
    QString geltendeVorlage(const Turnier *t) const;
    // Nimmt eine Vorlagendatei (*.tzvideo) dazu und wählt sie.
    bool ladeVorlagendatei(const QString &pfad, QString *fehler = nullptr);
    void oeffneVorlageneditor(const QString &kennung = {}); // leer = die gewählte
    bool editorOffen() const { return m_editor; }
    // Ergebnis des Editors einarbeiten: nur, was sich gegenüber `anfang` geändert hat.
    void uebernimmVorlagen(const QList<Videovorlage> &anfang, const QList<Videovorlage> &ergebnis, const QString &gewaehlt);
    // Vom Hauptfenster gesetzt. Fehlt sie (Arbeitsplatz „nur Ansicht“), gilt die Wahl
    // nur an diesem Rechner und nur, bis sich die Vorlagen der Veranstaltung ändern.
    std::function<void(const QList<Videovorlage> &, const QString &)> speichereVorlagen;
    // Ebenso für die Vorlage eines Turniers (Stelle in Veranstaltung::turniere). Fehlt sie, ist die Wahl gesperrt.
    std::function<void(int, const QString &)> speichereTurniervorlage;
    // Braucht das Bild in der Vorschau oder auf Sendung einen Weg mit Alphakanal?
    bool vorschauBrauchtAlpha() const;
    bool sendungBrauchtAlpha() const;
    // Zeichenweg des Ausgabefensters, auch bei laufender Ausgabe. Speichert die Wahl.
    void setzeZeichenweg(Zeichenweg w);
    Zeichenweg zeichenweg() const { return m_zeichenweg; }
    const QString &zeichenhinweis() const { return m_zeichenhinweis; }

protected:
    // Esc schließt das Steuerfenster nicht (die Ausgabe liefe sonst mit zu).
    void keyPressEvent(QKeyEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    // Mausrad über Auswahl- und Zahlenfeldern verstellt nichts, es rollt die Spalte.
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    static QString nurHierText(); // Warnung, wo Vorlagen nicht gespeichert werden
    QLabel *m_nurHier = nullptr;

    // Tag- und Flächenfilter vor der Turnierliste. Es stehen nur Flächen zur
    // Wahl, auf denen am gewählten Tag getanzt wird: die Liste ist nie leer.
    void fuelleFilter();
    bool passtZumFilter(const Turnier &t) const;
    void hebeFilterAuf();
    void filterGeaendert();
    void fuelleTurniere();
    void fuelleRunden();
    void fuelleAbhaengige();
    void fuellePaare(); // Reihenfolge hängt bei Solotänzen am Tanz
    void uebernehmeAuswahl();
    void zeichneNeu();
    void zeigeSendung();
    // Nach Änderungen am Modell: Sendebild nachführen oder wegnehmen.
    void pruefeSendung();
    void uhrTakt();
    void zeigeHinweise();
    void meldeZeichenwegGefallen(const QString &grund);
    void starteAutoAus();
    void leereSendung(const QString &grund = QString()); // wie nimmWeg(), ohne die Automatik zu beenden
    void planeAutomatik();
    void automatikTakt();
    void zeigeAutomatisch(const Automatikschritt &s);
    void beendeAutomatikVonHand();
    qint64 automatikzeit() const { return m_automatikUhr.elapsed() + m_automatikVor; }
    bool m_automatik = false;
    std::unique_ptr<Automatikplan> m_automatikplan;
    QTimer *m_automatikTakt = nullptr;
    QElapsedTimer m_automatikUhr;
    qint64 m_automatikVor = 0;
    qint64 m_automatikBis = -1;     // so lange steht das jetzige Bild, -1 = keins von der Automatik
    qint64 m_automatikRuhe = 0;     // vorher kommt nichts, die Lage hat sich eben geändert
    qint64 m_automatikWieder = 0;   // nächste wiederkehrende Einblendung
    qint64 m_automatikPlan = 0;     // nächster Blick auf Uhrzeit und Zeitplan
    QHash<qint64, qint64> m_automatikGesehen; // Turnier und Runde oder Ergebnis → seit wann bekannt
    QSet<QString> m_automatikErgebnisse; // schon gezeigte Ergebnisseiten
    int m_automatikBlock = 0;       // Ergebnisseiten seit der letzten Pause
    QList<int> m_automatikGezeigt;  // Schritte, die einmal kommen und schon zu sehen waren
    int m_automatikReihe = 0;       // Stelle unter den wiederkehrenden
    int m_automatikWarten = 2;      // Minuten
    QString m_automatikhinweis;     // von Hand beendet
    QCheckBox *m_automatikAn = nullptr;
    void setzeEcke(bool an);
    // Szene samt stehender Tafel und kleiner Uhr, wie sie hinausgeht.
    Videoszene mitRand(Videoszene s) const;
    QString eckeVeraltet() const; // Hinweis, wenn inzwischen etwas anderes läuft
    QString m_ecke1, m_ecke2;
    int m_eckeTurnierId = 0, m_eckeRunde = -1;
    void starteBlaettern();
    void blaettereWeiter();
    void deckeAuf(); // Kiss and Cry auf Sendung: nächstes Feld
    void setzeFernsteuerung(bool an);
    void zeigeFernadressen();
    void zeigeFernseite();
    // Stand der Plätze, für den eine Freigabe von `bild` gilt.
    QString freigabestand(Videobild bild) const;
    void fuelleBildschirme();
    void schirmWeg(QScreen *s);
    void schirmDa();
    void beginneErsteAusgabe();
    void ausgabeGeaendert();
    void setzeTestbild(bool an);
    void ziffer(const QString &z);
    // ◀ ▶ und Strg+Pfeil: ohne Vorschau-Modus wechselt die laufende Einblendung gleich mit.
    void blaettereAmSchirm(const QString &feld, int d);
    void ordneMonitore();          // Bilder und Knöpfe nach dem Vorschau-Modus
    void beschrifteKnoepfe();      // Name und Taste, verfügbar oder nicht
    void setzeSeite(int seite);    // ohne neu zu zeichnen
    void nimmTastenfokus();        // weg aus Listen und Feldern
    void waehleTasten();
    QHash<int, QShortcut *> m_tasten; // Videobild → Kürzel
    QList<QShortcut *> m_blaettertasten;
    bool m_vorschauAn = false;
    QString m_tastenhinweis;       // warum die gedrückte Taste nichts zeigt
    QGridLayout *m_monitore = nullptr;
    QHBoxLayout *m_vorschauzeile = nullptr, *m_sendezeile = nullptr;
    QList<QWidget *> m_nurVorschau;
    QGroupBox *m_knopfkasten = nullptr;
    QCheckBox *m_linien = nullptr;
    void merkeFarben();
    QString listenstand(Videobild bild) const { return listenstand(bild, m_wahl); }
    QString listenstand(Videobild bild, Videowahl w) const; // Inhalt aller Seiten zum Vergleichen
    QString tanzstand() const; // Turnier, Runde, Tanz und Plätze
    QString zwischenstand() const { return listenstand(Videobild::Zwischenstand); }
    // Zeigt das Bild nur ein nachrangiges Finale (Kleines Finale)? Das hat seine eigene Freigabe.
    bool nurNachrangig(Videobild bild) const;
    // Darf der Platz nach offener Wertung für `w` hinaus? Fragt nie die Vorschau.
    bool platzFrei(const Videowahl &w) const;
    bool offenePlaetze(Videobild bild) const; // Kiss and Cry mit Plätzen statt Punkten: verrät das Ergebnis
    // Ergebnis nach Tanz im Skatingsystem: Freigabe für genau diesen Tanz.
    bool nurDieserTanz(Videobild bild) const;
    int freigabeSchluessel(int turnier) const;
    void pruefeFreigaben();
    // Runde, an der der Ablauf des gewählten Turniers steht, wenn eine andere gewählt ist; sonst -1.
    int andereLaufendeRunde() const;
    // Laufendes Turnier, wenn das gewählte nicht läuft; sonst -1.
    int anderesLaufendesTurnier() const;
    void seiteZurueck();
    void schritt(QComboBox *box, int d);
    void ladeEinstellungen();
    void speichereEinstellungen() const;
    void ladeVorlagen();   // aus der Veranstaltung, wenn sie sich dort geändert haben
    void setzeVorlagenzeiger();
    // Vorlage, die bei `t` gilt; `bisher` bleibt, wenn der Inhalt derselbe ist.
    std::shared_ptr<const Videovorlage> vorlagenzeiger(const Turnier *t, const std::shared_ptr<const Videovorlage> &bisher) const;
    void fuelleVorlagen();
    void fuelleTurniervorlage();
    bool kenntVorlage(const QString &kennung) const;
    Videogestaltung vorschaugestaltung() const; // mit dem Stil der Vorlage
    Videoszene vorschauszene() const;           // mit Rand und Layout der Vorlage
    Videoszene sendungsszene() const;
    QList<Videovorlage> m_vorlagen;
    QString m_vorlagenkennung;
    std::vector<Videovorlagedaten> m_vorlagenStand; // Stand der Veranstaltung beim Laden
    std::string m_vorlagenWahlStand;
    bool m_vorlagenGeladen = false;
    QPointer<QDialog> m_editor; // offener Vorlageneditor
    QComboBox *m_vorlagenwahl = nullptr;
    QComboBox *m_turniervorlage = nullptr;
    QStringList m_turniervorlageFuer; // Turnier, seine Vorlage und der Vorschlag, wie zuletzt gezeigt
    QPushButton *m_vorschlag = nullptr; // „Vorschlag: DTV“
    QList<QWidget *> m_stilknoepfe; // Farben und Logo: aus, solange eine Vorlage sie bestimmt
    mutable Videoszene m_alphaSzene[2];
    mutable bool m_alpha[2] = {false, false};
    bool brauchtAlpha(int platz, const Videoszene &s, const Videogestaltung &g) const;
    const Turnier *turnier() const;
    const Runde *runde() const;

    const Veranstaltung &m_v;
    Videowahl m_wahl;
    Videoszene m_szene;
    Videowahl m_sendewahl;
    Videoszene m_sendeszene;
    Videowahl m_letzteSendung;  // bleibt nach dem Ausblenden stehen
    int m_autoSekunden = 0;     // 0 = Bauchbinden bleiben stehen
    int m_aufdeckSekunden = 0;  // Kiss and Cry, 0 = von Hand
    Blaettern m_blaetternWas = Blaettern::Wertungsgericht;
    int m_blaetterSekunden = 8;
    Vorlagengrund m_vorlagengrund = Vorlagengrund::Bild;
    QString m_videopfad;
    std::vector<std::unique_ptr<Hintergrundvideo>> m_videos; // das gewählte und, solange es auf Sendung ist, das vorige
    void stelleVideoBereit();
    void raeumeVideos();
    const Hintergrundvideo *gewaehltesVideo() const;
    QList<int> m_punkteFuer;    // Turnier, Runde, Tanz, Startnummer, zu denen der Schritt gehört
    int m_sendeturnierId = 0;   // Turnier::id; der Index kann sich verschieben
    QString m_sendehinweis;     // warum das Sendebild weggenommen wurde
    int m_sendestarterId = 0;   // Paar auf Sendung; die Startnummer kann neu vergeben werden
    int m_listenTurnier = -1;   // Turnier und Runde, zu denen die Auswahllisten gehören
    int m_listenRunde = -1;
    struct Freigabestand {
        QString stand;
        Freigabe stufe = Freigabe::Gesperrt;
    };
    QHash<int, Freigabestand> m_freigegeben; // freigabeSchluessel() → Stand bei der Freigabe
    QHash<int, QString> m_erloschen;  // freigabeSchluessel() → Hinweis, bis neu freigegeben ist
    QHash<int, QString> m_teilFrei;     // freigabeSchluessel() → freigegebene Wertung des Kleinen Finales
    QHash<int, QString> m_zwischenFrei; // freigabeSchluessel() → freigegebener Zwischenstand
    QSet<QString> m_tanzFrei;           // tanzstand() der freigegebenen Ergebnisse nach Tanz
    QHash<int, int> m_platzJeTurnier; // Siegerehrung: wo die Reihe steht
    QString m_freigabehinweis;  // warum etwas nicht gesendet wurde
    QString m_fernhinweis;      // abgelehnter Befehl der Fernsteuerung
    QString m_schirmhinweis;    // Ausgabebildschirm verschwunden
    QString m_ausgabeschirm;    // schirmKennung() des Vollbilds, leer = Fenster
    QString m_ziffern;          // getippte Startnummer
    bool m_testbild = false;
    Videogestaltung m_gestaltung;
    Videogestaltung m_gesendet; // Farben und Logo des Bilds auf Sendung
    Zeichenweg m_zeichenweg = Zeichenweg::Prozessor;
    QString m_zeichenhinweis;   // warum die Grafikkarte nicht (mehr) genutzt wird
    bool m_fuellt = false;

    QFormLayout *m_form;
    QHBoxLayout *m_filterZeile;
    QComboBox *m_tagFilter, *m_flaechenFilter; // Eintrag 0 = alle
    QComboBox *m_turnier, *m_runde, *m_tanz, *m_paar, *m_offizieller, *m_platz, *m_bildschirm, *m_hintergrund, *m_zeichenmit, *m_freigabe;
    QSpinBox *m_gruppe, *m_seite;
    QLineEdit *m_text1, *m_text2;
    QButtonGroup *m_bilder;
    QPushButton *m_start, *m_farbe, *m_bildwahl, *m_senden, *m_weg, *m_zumTurnier, *m_zurRunde, *m_hinweisWeg, *m_testknopf;
    QList<VideoSignalzeile *> m_signale;
    QTimer *m_ziffernfrist;
    QStringList m_rotHinweise, m_gelbHinweise;
    mutable Videoszene m_fernszene[2];
    mutable Videogestaltung m_ferngestaltung[2];
    mutable qint64 m_fernnummer[2] = {0, 0};
    std::unique_ptr<Wachhalter> m_wach;
    QFrame *m_sendekasten = nullptr;
    QLabel *m_hinweis, *m_sendetitel;
    VideoAusgabe *m_vorschau, *m_sendung;
    QPointer<VideoAusgabe> m_ausgabe;
    VideoFernsteuerung *m_fern = nullptr;
    QCheckBox *m_fernAn, *m_fernNetz, *m_fernFreigabe, *m_pauseAn, *m_autoAn, *m_aufdeckAn, *m_eckeAn, *m_namenAn;
    QTimeEdit *m_pauseBis;
    QComboBox *m_pauseMit;
    QSpinBox *m_autoSek, *m_aufdeckSek;
    QTimer *m_autoAus, *m_aufdecken, *m_blaettern;
    QComboBox *m_blaetternWahl = nullptr;
    QSpinBox *m_blaetterSek = nullptr;
    QComboBox *m_grundwahl = nullptr;
    QPushButton *m_videowahl = nullptr;
    QPushButton *m_fernAdressen, *m_fernSeite;
    QLabel *m_fernStand;
    QTimer *m_uhrTakt;
    int m_planMinute = -1; // Minute, zu der der Zeitplan zuletzt gerechnet ist
    QWidget *m_linkeSpalte, *m_linkerBereich;
};

} // namespace tz

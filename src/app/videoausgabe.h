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
// Nichts wird vorzeitig gezeigt: Qualifizierte/Ausgeschiedene erst, wenn die
// nächste Runde feststeht; Ergebnis und Siegerehrung erst, wenn die Endrunde
// vollständig und fehlerfrei ausgewertet ist. Sonst bleibt die Einblendung
// leer und `Videoszene::hinweis` nennt den Grund.
#pragma once

#include "kern/modell.h"

#include <QColor>
#include <QDialog>
#include <QList>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QWidget>

class QButtonGroup;
class QComboBox;
class QLabel;
class QLineEdit;
class QPainter;
class QPushButton;
class QSpinBox;
class QTimer;

namespace tz {

enum class Videobild {
    Nichts,          // nur Hintergrund (Kamerabild bleibt frei)
    Tanz,            // Bauchbinde: Turnier, Runde, aktueller Tanz
    Paar,            // Bauchbinde: Startnummer, Namen, Verein
    Offizieller,     // Bauchbinde: Turnierleitung oder Wertungsrichter
    Einteilung,      // Gruppe der Rundenauslosung mit Startnummern
    Qualifizierte,   // Startnummern für die nächste Runde
    Ausgeschiedene,  // in dieser Runde ausgeschiedene Paare
    Ergebnis,        // Ergebnisliste, seitenweise
    Siegerehrung,    // ein Platz groß
    Pause,           // Pausentafel
    Infotext,        // freie Bauchbinde, zwei Zeilen
    Uhr,             // Uhrzeit oben rechts
};

QString videobildName(Videobild b);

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
    int seite = 0;         // Ergebnis: Seite
    QString text1, text2;  // Infotext
};

struct Videozeile {
    QString links;  // Platz oder Startnummer
    QString mitte;  // Name
    QString rechts; // Verein
};

enum class Videoform { Leer, Bauchbinde, Liste, Nummern, Tafel, Uhr };

struct Videoszene {
    Videoform form = Videoform::Leer;
    QString kennung;          // Bauchbinde: Feld links (Startnummer, Platz)
    QString titel;            // Hauptzeile bzw. Kopfzeile
    QString untertitel;       // zweite Zeile
    QList<Videozeile> zeilen; // Liste
    QStringList nummern;      // Nummernraster
    int seiten = 1;           // Ergebnis: Anzahl Seiten
    QString hinweis;          // warum nichts gezeigt wird (nur für die Steuerung)
};

inline constexpr int kVideoZeilenJeSeite = 8;

Videoszene baueVideoszene(const Veranstaltung &v, const Videowahl &w);
// Anzeigename des Starters mit der Startnummer im Turnier ("" wenn unbekannt).
QString videoStarterName(const Veranstaltung &v, const Turnier &t, int startnummer);
// Turniertitel; ohne Titel aus Startgruppe, Klasse und Art.
QString videoTurnierName(const Turnier &t);
// Letzte Runde ist eine Endrunde und werteEndrundeImTurnier(...).auswertbar.
bool videoErgebnisSteht(const Turnier &t);

enum class Videohintergrund { Schwarz, Keyfarbe, Bild };

struct Videogestaltung {
    Videohintergrund hintergrund = Videohintergrund::Keyfarbe;
    QColor keyfarbe = QColor(0, 177, 64);
    QString bildPfad;
    QColor balkenVon = QColor(18, 40, 86);
    QColor balkenBis = QColor(36, 84, 160);
    QColor akzent = QColor(232, 176, 32);
    QColor text = QColor(255, 255, 255);
    bool uhrZusatz = false; // kleine Uhr oben rechts zu jeder Einblendung
};

// Zeichnet Hintergrund und Einblendung in `flaeche` (gedacht für 16:9).
void zeichneVideoszene(QPainter &p, const QRect &flaeche, const Videoszene &s, const Videogestaltung &g);

// Beispielbilder aller Einblendungen der Demo-Veranstaltung als PNG (1920×1080)
// in `ordner`; liefert die Zahl der Fehler. Für `--video-beispiele ORDNER`.
int schreibeVideoBeispiele(const QString &ordner, QStringList *bericht = nullptr);

// Zeichenfläche; als Vorschau im Steuerfenster und als Ausgabefenster.
class VideoAusgabe : public QWidget {
    Q_OBJECT
public:
    explicit VideoAusgabe(QWidget *eltern = nullptr);
    void zeige(const Videoszene &s, const Videogestaltung &g);
    const Videoszene &szene() const { return m_szene; }

signals:
    void geschlossen();

protected:
    void paintEvent(QPaintEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void closeEvent(QCloseEvent *e) override;

private:
    Videoszene m_szene;
    Videogestaltung m_gestaltung;
};

class VideoSteuerung : public QDialog {
    Q_OBJECT
public:
    explicit VideoSteuerung(const Veranstaltung &v, QWidget *eltern = nullptr);
    ~VideoSteuerung() override;

    void setzeTurnier(int turnier);
    // Nach Änderungen am Modell: Auswahllisten und Bild neu aufbauen.
    void aktualisiere();
    // Zeigt `bild` (bzw. blendet es aus, wenn es schon gezeigt wird).
    void schalte(Videobild bild);
    Videowahl wahl() const { return m_wahl; }
    const Videoszene &szene() const { return m_szene; }
    VideoAusgabe *ausgabe() const { return m_ausgabe; }
    // Ausgabefenster auf dem gewählten Bildschirm öffnen bzw. schließen.
    void setzeAusgabeAktiv(bool an);
    bool ausgabeAktiv() const { return m_ausgabe != nullptr; }

protected:
    // Esc schließt das Steuerfenster nicht (die Ausgabe liefe sonst mit zu).
    void keyPressEvent(QKeyEvent *e) override;

private:
    void fuelleTurniere();
    void fuelleRunden();
    void fuelleAbhaengige();
    void uebernehmeAuswahl();
    void zeichneNeu();
    void schritt(QComboBox *box, int d);
    void ladeEinstellungen();
    void speichereEinstellungen() const;
    const Turnier *turnier() const;
    const Runde *runde() const;

    const Veranstaltung &m_v;
    Videowahl m_wahl;
    Videoszene m_szene;
    Videogestaltung m_gestaltung;
    bool m_fuellt = false;

    QComboBox *m_turnier, *m_runde, *m_tanz, *m_paar, *m_offizieller, *m_platz, *m_bildschirm, *m_hintergrund;
    QSpinBox *m_gruppe, *m_seite;
    QLineEdit *m_text1, *m_text2;
    QButtonGroup *m_bilder;
    QPushButton *m_start, *m_farbe, *m_bildwahl;
    QLabel *m_hinweis;
    VideoAusgabe *m_vorschau;
    QPointer<VideoAusgabe> m_ausgabe;
    QTimer *m_uhrTakt;
};

} // namespace tz

#pragma once

// Zentrale Farbtabelle der Desktop-Oberfläche (nicht für Druck, PDF, HTML-Export,
// Web-Seiten oder Videoeinblendungen – dort ist Papier weiß, das ist Inhalt).
//
// Grundsatz: Qt zeichnet mit dem nativen Stil des Systems („macos“, „windows11“);
// eigene Farben gibt es nur für Statusbedeutungen. Jede Rolle hat einen Hell- und
// einen Dunkelwert; neutrale Flächen und Ränder werden aus der Systempalette
// gemischt, Akzente kommen aus QPalette::Accent. Ändert sich das Farbschema des
// Systems, setzt Farbschema::instanz() die Widget-Rollen neu und meldet
// geaendert(), damit Fenster ihr Stylesheet neu erzeugen.

#include <QColor>
#include <QIcon>
#include <QObject>
#include <QString>

class QLabel;
class QWidget;

class QScrollArea;

class QAbstractButton;

namespace tz {

enum class Farbrolle {
    Keine,     // neutral: Systemtext, neutrale Fläche/Rand
    Fehler,    // Warnung, Fehler, gesperrt
    Erfolg,    // erledigt, verbunden
    Wartet,    // Achtung, wartet, ausgefallen
    Hinweis,   // ruhiger Hinweis
    Aktiv,     // Info, läuft (Textfarbe; Streifen nehmen akzentfarbe())
    Gedaempft, // gedämpfter Text
};

// true, wenn die Oberfläche dunkel ist (Farbschema, sonst Helligkeit der Palette).
bool dunkelModus();

// Text-/Zeichenfarbe der Rolle (Keine = Systemtext).
QColor farbe(Farbrolle r);
// Dezenter Kastenhintergrund der Rolle (Keine = neutrale Fläche).
QColor flaechenfarbe(Farbrolle r);
// Rand der Rolle (Keine = neutraler Rand).
QColor randfarbe(Farbrolle r);
// Akzentfarbe des Systems: nur für Streifen, Rahmen, Füllungen, nicht als Text.
QColor akzentfarbe();
// Füllung und Schrift der Hauptaktion (Knopf mit der Eigenschaft „hauptaktion“): Akzentfarbe,
// so weit abgedunkelt, dass weiße Schrift 4,5:1 erreicht; helle Akzente bekommen dunkle Schrift.
struct Knopffarben {
    QColor flaeche, schrift;
};
Knopffarben hauptaktionsfarben(const QColor &akzent);
// WCAG-Kontrast zweier deckender Farben, 1 … 21.
double kontrast(const QColor &a, const QColor &b);
// Knopf als Hauptaktion auszeichnen (Stylesheet hauptStil im Hauptfenster).
void setzeHauptaktion(QWidget *knopf, bool an);
// Farbe der Rolle mit Deckkraft, für Zellhintergründe in Tabellen.
QColor markierung(Farbrolle r, int alpha);
// Akzent mit Deckkraft (Auswahlkreuze in Tabellen).
QColor akzentMarkierung(int alpha);
// „#rrggbb“ der Rolle, für HTML in Beschriftungen (Rich Text).
QString htmlFarbe(Farbrolle r);
// Farbiger Punkt als Symbol (statt gefärbter Knopfschrift); hohl = Ring.
QIcon farbpunkt(Farbrolle r, bool hohl = false);
// Drucker als Symbol vor dem Text, an jedem Knopf, der etwas druckt oder dessen Vorschau
// öffnet (docs/design-system.md, Buttons). Systemsymbol, sonst selbst gezeichnet.
void setzeDrucksymbol(QAbstractButton *knopf);
// Auge: nur ansehen. Steht in der Spalte „Unterlagen“ neben dem Drucker.
void setzeVorschausymbol(QAbstractButton *knopf);
// Zeichen vor dem Zustandswort in der Statuszeile (Zustandsmodell im Design-System).
// schluessel = Eigenschaft „zustand“ des Kastens; unbekannt = leer.
QString statuszeichen(const QString &schluessel);

// Textfarbe einer Beschriftung über die Tabelle (Stylesheet nur am QLabel, nie
// an Knöpfen). Rolle Keine entfernt Farbe und Fettdruck wieder.
void setzeTextrolle(QWidget *w, Farbrolle r, bool fett = false);
// Hinweisband: Fläche und Text der Rolle, waagerechter Innenabstand in px.
void setzeBandrolle(QWidget *w, Farbrolle r, bool fett, int abstand);

// Mac-Muster: ein Dialog, der zu genau einem Fenster gehört, erscheint auf
// macOS als Sheet an diesem Fenster (fenstermodal). Auf Windows/Linux bleibt
// er unverändert anwendungsmodal. Vor exec()/open() aufrufen; braucht ein Elternteil.
void alsSheet(QWidget *dialog);

// Rollbereich um lange Dialogseiten, damit die Knöpfe auch auf kleinen
// Bildschirmen (1366 x 768 bei 125 %) erreichbar bleiben. Senkrecht nur bei Bedarf.
// `ganzOeffnen`: Der Dialog darum öffnet so hoch wie der ganze Inhalt und wächst mit ihm, soweit der
// Bildschirm reicht (fenstergroesse.cpp); gerollt wird erst, wenn er nicht reicht.
inline constexpr char kGanzOeffnen[] = "ganzOeffnen";
QScrollArea *rollbar(QWidget *inhalt, bool ganzOeffnen = false);
// Hinweistext, dessen Länge niemand kennt (etwa eine Zeile je Paar): so hoch wie der Text, ab gut sechs Zeilen rollt er.
// So bleiben die Knöpfe daneben im Fenster. Folgt dem Text auch beim Ein- und Ausblenden.
QScrollArea *rollbarerHinweis(QLabel *text);

// Verweise auf das Menü „Datei“: heißt auf dem Mac „Ablage“.
QString mitMenuenamen(QString text);

// Wacht über das Farbschema des Systems.
class Farbschema : public QObject {
    Q_OBJECT
public:
    static Farbschema *instanz();
    // Einmal nach dem Anlegen der QApplication: wertet die Testvariable
    // TANZTURNIER_FARBSCHEMA (hell/dunkel) aus und beginnt zu wachen.
    static void einrichten();

signals:
    void geaendert();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    explicit Farbschema(QObject *eltern);
    void planen();
    void anwenden();
    bool m_geplant = false;
};

} // namespace tz

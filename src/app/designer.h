// Urkunden- und Startnummerndesigner (additiv 2026-12-20).
//
// Bearbeitet die Layout-Profile einer Art (Urkunde oder Startnummer) auf einer
// Kopie: frei platzierbare Objekte (Text mit Platzhaltern, Bild, Linie,
// Rahmen) ziehen und in der Größe ändern, Eigenschaften rechts, 5-mm-Raster
// mit Einrasten, Ebene vor/zurück, Rückgängig (QUndoStack), Zoom, Vorschau
// der Platzhalter mit Beispieldaten oder echten Daten eines Turniers.
// Profile: neu (aus der festen Ausgabe), kopieren, umbenennen, löschen, als
// Vorlage speichern / aus Vorlage laden (.json im Benutzerordner).
// Testdruck nur über die Druckvorschau. „Übernehmen“ liefert die Profile an
// den Aufrufer, der sie in die Veranstaltung schreibt (Abbrechen verwirft).
#pragma once

#include "druck/druck.h"

#include <QDialog>
#include <QHash>
#include <QImage>

#include <functional>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFontComboBox;
class QGraphicsScene;
class QGraphicsView;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QUndoStack;

namespace tz {

class LayoutDesigner : public QDialog {
    Q_OBJECT
public:
    // `kennung`: anfangs gezeigtes Profil (leer: das erste der Art).
    LayoutDesigner(const Veranstaltung &v, LayoutArt art, const std::string &kennung, QWidget *eltern = nullptr);
    ~LayoutDesigner() override;

    // Ergebnis (nach Übernehmen): alle Layouts der Veranstaltung, Bilder, gezeigtes Profil.
    const std::vector<Layout> &layouts() const { return m_layouts; }
    const std::vector<LayoutBild> &bilder() const { return m_bilder; }
    std::string gewaehlt() const { return m_kennung; }

    // Bedienung ohne Maus (Selbsttest) und für die Objekte der Szene.
    const Layout *aktuell() const;
    int auswahl() const { return m_auswahl; }
    void waehle(int index);
    void fuegeEin(LayoutObjektArt art);
    bool fuegeBildEin(const QString &pfad);
    bool setzeHintergrund(const QString &pfad);
    void loescheAuswahl();
    void ebene(int richtung);            // +1 nach vorn, -1 nach hinten
    void verschiebe(int index, double x, double y);
    void setzeGroesse(int index, double b, double h);
    void setzeText(const QString &text);
    void setzeRaster(bool an);
    bool raster() const { return m_raster; }
    void neuesProfil();
    void kopiereProfil();
    void benenneUm(const QString &name);
    void loescheProfil();
    bool speichereVorlage(const QString &pfad, QString *fehler = nullptr);
    bool ladeVorlage(const QString &pfad, QString *fehler = nullptr);
    void zeigeProfil(const std::string &kennung);
    Dokument testdruck() const;
    void passeEin();                     // ganze Seite zeigen
    QUndoStack *verlauf() const { return m_verlauf; }
    QGraphicsView *ansicht() const { return m_ansicht; }
    QComboBox *vorschauDaten() const { return m_daten; }
    QListWidget *profilliste() const { return m_profile; }

    // Für die Objekte der Szene.
    FreiesFeld feldFuer(int index) const; // Feld relativ zur linken oberen Objektecke
    double rasterMm() const { return 5.0; }
    QImage bildFuer(const std::string &kennung) const;

    // Ordner der Vorlagen (Benutzerordner, Dokumente/Tanzturnier/Layouts).
    static QString vorlagenOrdner();
    void reject() override;              // fragt, wenn noch nicht Übernommenes verloren ginge

private:
    struct Zustand {
        std::vector<Layout> layouts;
        std::string kennung;
        int auswahl = -1;
    };
    class Befehl;
    friend class Befehl;
    struct Aufbau;

    Layout *aktuellBearbeitbar(std::vector<Layout> &layouts) const;
    void aendere(const QString &text, const std::function<void(Layout &)> &f, const QString &schluessel = {});
    void aendereZustand(const QString &text, const std::function<void(Zustand &)> &f);
    void setzeZustand(const Zustand &z);
    Zustand zustand() const;
    void baueSzene();
    void fuelleProfile();
    void ladeEigenschaften();
    QHash<QString, QString> werte() const;
    DruckSprache sprache() const;
    std::string eindeutigerName(const std::string &basis) const;
    void zoome(double faktor);
    bool eventFilter(QObject *o, QEvent *e) override;

    const Veranstaltung &m_v;
    LayoutArt m_art;
    std::vector<Layout> m_layouts;
    std::vector<LayoutBild> m_bilder;
    std::string m_kennung;
    int m_auswahl = -1;
    bool m_raster = true;
    bool m_laden = false;
    mutable QHash<QString, QImage> m_bildCache;

    QUndoStack *m_verlauf;
    QGraphicsScene *m_szene;
    QGraphicsView *m_ansicht;
    QListWidget *m_profile;
    QComboBox *m_daten, *m_sprache;
    QCheckBox *m_rasterWahl, *m_rasterDruck;
    QLabel *m_status;
    // Seite
    QComboBox *m_format;
    QCheckBox *m_quer, *m_hgDrucken;
    QDoubleSpinBox *m_breite, *m_hoehe;
    QLabel *m_hgInfo;
    // Objekt
    QStackedWidget *m_eigenschaften;
    QDoubleSpinBox *m_x, *m_y, *m_b, *m_h;
    QPlainTextEdit *m_text;
    QComboBox *m_platzhalter;
    QFontComboBox *m_schrift;
    QDoubleSpinBox *m_punkt, *m_strich;
    QCheckBox *m_fett, *m_kursiv;
    QComboBox *m_waagrecht, *m_senkrecht;
    QLineEdit *m_farbe;
    QWidget *m_textTeil, *m_strichTeil, *m_bildTeil;
};

} // namespace tz

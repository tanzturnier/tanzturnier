// Editor für Videovorlagen (videovorlage.h, ADR-29).
//
// Bearbeitet die Vorlagen einer Veranstaltung auf einer Kopie: Stil (Farben,
// Schrift, Logo) und je Einblendung ein eigenes Layout aus frei gesetzten
// Elementen. Die Zeichenfläche zeigt die Einblendung mit Beispieldaten, wie sie
// hinausgeht; Elemente lassen sich dort ziehen und in der Größe ändern.
// „Übernehmen“ liefert Vorlagen und Wahl an den Aufrufer (Abbrechen verwirft).
// Der Auslieferungszustand selbst ist nicht änderbar; „Neu“ legt eine Vorlage an,
// die genauso aussieht.
#pragma once

#include "videovorlage.h"

#include <QDialog>
#include <optional>

#include <functional>
#include <memory>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFontComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSlider;
class QSpinBox;
class QTabWidget;
class QTableWidget;
class QTimer;
class QUndoStack;

namespace tz {

class VideoEditorFlaeche;
class Farbwahl;

class VideoEditor : public QDialog {
    Q_OBJECT
public:
    // `gewaehlt`: anfangs gezeigte Vorlage ("" = Auslieferungszustand). `basis`:
    // Gestaltung des Steuerfensters (Key-Farbe, Farben ohne Vorlage).
    VideoEditor(const QList<Videovorlage> &vorlagen, const QString &gewaehlt, const Videogestaltung &basis, QWidget *eltern = nullptr);
    ~VideoEditor() override;

    // Ergebnis nach „Übernehmen“: alle Vorlagen und die zuletzt gezeigte ("" = Auslieferungszustand).
    const QList<Videovorlage> &vorlagen() const { return m_z.vorlagen; }
    QString gewaehlt() const { return m_z.kennung; }
    // Vorlagen beim Öffnen: Der Aufrufer übernimmt nur, was sich seither geändert hat.
    const QList<Videovorlage> &anfangsvorlagen() const { return m_anfang.vorlagen; }

    // Bedienung ohne Maus (Selbsttest) und für die Zeichenfläche.
    const Videovorlage *aktuell() const;
    const Vorlagenlayout *layout() const; // eigenes Layout der gezeigten Einblendung oder nullptr
    Videobild einblendung() const { return m_bild; }
    int auswahl() const { return m_z.auswahl; }
    void zeigeEinblendung(Videobild b);
    void zeigeVorlage(const QString &kennung);
    void neueVorlage();
    void kopiereVorlage();
    void loescheVorlage();
    void benenneUm(const QString &name);
    bool ladeDatei(const QString &pfad, QString *fehler = nullptr);
    bool speichereDatei(const QString &pfad, QString *fehler = nullptr) const;
    // Eigenes Layout beginnen: nur der Baustein (sieht aus wie bisher) oder aus Elementen nachgebaut.
    void beginneLayout(bool ausElementen);
    void entferneLayout(); // zurück zum Auslieferungszustand dieser Einblendung
    void fuegeEin(Elementart art);
    bool fuegeBildEin(const QString &pfad, QString *fehler = nullptr);
    void loescheAuswahl();
    // Das gewählte Element noch einmal, leicht versetzt.
    void dupliziere();
    // Zwischenablage des Editors: Elemente wandern so auch in andere Einblendungen und Vorlagen.
    void kopiere();
    void fuegeKopieEin();
    bool hatKopie() const { return m_ablage.has_value(); }
    // Layout einer anderen Einblendung dieser Vorlage hierher übernehmen.
    void uebernimmLayoutVon(Videobild quelle);
    // Beispieldaten: Zahl der Zeilen (0 = wie in der Demo), Tafel und kleine Uhr dazu.
    void setzeBeispielzeilen(int zeilen);
    void zeigeRandstuecke(bool an);
    void ebene(int richtung); // +1 nach vorn, -1 nach hinten
    void waehle(int index);
    void setzeFeld(int index, const QRectF &feld);
    void aendereElement(const QString &text, const std::function<void(Vorlagenelement &)> &f, const QString &schluessel = {});
    // Für Änderungen, die erst nach dem laufenden Ereignis greifen: Ziel ist das Element von damals.
    void aendereElementBei(const QString &kennung, Videobild bild, int index, const QString &text,
                           const std::function<void(Vorlagenelement &)> &f);
    void aendereLayout(const QString &text, const std::function<void(Vorlagenlayout &)> &f, const QString &schluessel = {});
    void aendereStil(const QString &text, const std::function<void(Vorlagenstil &)> &f, const QString &schluessel = {});
    bool setzeLogo(const QString &pfad, QString *fehler = nullptr);
    bool ladeSchrift(const QString &pfad, QString *fehler = nullptr);
    // Einfache Bewegung der Auswahl in Stützpunkte ausschreiben, die sich frei ändern lassen.
    void bewegungFrei();
    QUndoStack *verlauf() const { return m_verlauf; }
    // Gezeigte Einblendung mit der Vorlage, `ms` nach Beginn des Auftritts (negativ = steht).
    QImage bild(const QSize &groesse, double ms = -1) const;
    // Hinweise unter der Zeichenfläche (Alphakanal, Sicherheitsrand).
    QString hinweise() const;

    // Für die Zeichenfläche: Ziehen fasst viele Schritte zu einem Rückgängig zusammen.
    void beginneZiehen();
    void zieheFeld(const QRectF &feld);
    void beendeZiehen();
    Videoszene szene() const;          // Beispielszene mit der gezeigten Vorlage
    Videogestaltung gestaltung() const; // mit dem Stil der gezeigten Vorlage
    bool hilfslinien() const;
    int hintergrund() const; // 0 Schachbrett, 1 Key-Farbe, 2 Schwarz, 3 Hell
    double spielzeit() const { return m_spielzeit; }
    static QString vorlagenOrdner() { return videovorlagenOrdner(); }

    void reject() override; // fragt, wenn Änderungen verloren gingen

private:
    struct Zustand {
        QList<Videovorlage> vorlagen;
        QString kennung; // gezeigte Vorlage, "" = Auslieferungszustand
        int auswahl = -1;
        Videobild bild{}; // gezeigte Einblendung: Rückgängig springt dorthin, wo geändert wurde
        bool operator==(const Zustand &) const = default;
    };
    class Befehl;
    friend class Befehl;

    Videovorlage *bearbeitbar(Zustand &z) const;
    Vorlagenlayout *layoutIn(Zustand &z) const;
    void aendere(const QString &text, const std::function<void(Zustand &)> &f, const QString &schluessel = {});
    void setzeZustand(const Zustand &z);
    void zustandGeaendert();
    void fuelleVorlagen();
    void fuelleEinblendungen();
    void fuelleElemente();
    void ladeEigenschaften();
    void baueLinks(QWidget *w);
    QWidget *baueElementseite();
    QWidget *baueBewegungsseite();
    QWidget *baueLayoutseite();
    QWidget *baueStilseite();
    void spiele();
    QString eindeutigerName(const QString &basis) const;

    std::optional<Vorlagenelement> m_ablage;
    std::optional<Vorlagenschrift> m_ablageSchrift; // ebenso seine eingebettete Schrift
    std::optional<Vorlagenbild> m_ablageBild; // Bild des kopierten Elements, falls die Zielvorlage es nicht hat
    Zustand m_z;
    Zustand m_anfang;
    Zustand m_vorZiehen;
    bool m_zieht = false;
    Videobild m_bild;
    Videogestaltung m_basis;
    mutable std::shared_ptr<const Videovorlage> m_zeiger; // Abbild der gezeigten Vorlage für das Zeichnen
    mutable bool m_zeigerAlt = true;
    bool m_laden = false;
    double m_spielzeit = -1; // ms seit Beginn des Abspielens, -1 = steht

    QUndoStack *m_verlauf;
    VideoEditorFlaeche *m_flaeche;
    QListWidget *m_vorlagenliste, *m_bilderliste, *m_elementliste;
    QTabWidget *m_reiter;
    QLabel *m_hinweis, *m_layoutstand, *m_keinElement;
    QCheckBox *m_linien = nullptr, *m_lang = nullptr, *m_rand = nullptr;
    QSpinBox *m_beispielzeilen = nullptr;
    QComboBox *m_layoutquelle = nullptr;
    QPushButton *m_einfuegen = nullptr;
    QComboBox *m_hgWahl;
    QSlider *m_zeit;
    QPushButton *m_abspielen;
    QTimer *m_takt;
    QList<QWidget *> m_nurEigene;  // nur mit einer eigenen Vorlage bedienbar
    QList<QWidget *> m_nurLayout;  // nur mit eigenem Layout
    QList<QWidget *> m_nurElement; // nur mit gewähltem Element
    // Element
    QWidget *m_elementseite, *m_elementkasten;
    QLineEdit *m_name, *m_text;
    QDoubleSpinBox *m_x, *m_y, *m_b, *m_h, *m_radius, *m_groesse, *m_kleinste;
    QDoubleSpinBox *m_mindestbreite = nullptr, *m_spaltenbreite = nullptr;
    QSpinBox *m_deckkraft;
    Farbwahl *m_farbe, *m_farbeBis, *m_textfarbe;
    QCheckBox *m_mitVerlauf, *m_senkrecht, *m_fett, *m_kursiv, *m_versalien, *m_zweizeilig, *m_jeZeile, *m_nachZeilen;
    QComboBox *m_platzhalter, *m_ausrichtung, *m_einpassen, *m_bedingung, *m_bedingungFeld;
    QFontComboBox *m_schrift;
    QCheckBox *m_stilschrift;
    QPushButton *m_bildwahl;
    QList<QWidget *> m_fuerFlaeche, m_fuerText, m_fuerBild, m_nichtBaustein;
    // Bewegung
    QComboBox *m_bewegung, *m_richtung;
    QDoubleSpinBox *m_verzoegerung, *m_dauer;
    QTableWidget *m_keyframes;
    QPushButton *m_frei, *m_kfPlus, *m_kfMinus;
    // Layout
    QDoubleSpinBox *m_zeileDx, *m_zeileDy, *m_umbruchDx, *m_umbruchDy, *m_zeilentakt;
    QSpinBox *m_umbruchNach;
    QCheckBox *m_vonHinten;
    QPushButton *m_mitBaustein, *m_ausElementen, *m_ohneLayout;
    // Stil
    QList<std::pair<QPushButton *, QColor Vorlagenstil::*>> m_stilfarben;
    QFontComboBox *m_stilSchrift;
    QCheckBox *m_stilInter, *m_ohnePlatte;
    QLabel *m_logoInfo;
};

// Bedient den Editor ohne Anzeige und prüft Datei, Zeichnen und Rückgängig;
// liefert die Zahl der Fehler. Teil von `--video-beispiele`.
int pruefeVideoEditor(const QString &ordner, QStringList *bericht);

} // namespace tz

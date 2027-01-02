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
#include <QSet>
#include <optional>

#include <functional>
#include <memory>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFontComboBox;
class QFormLayout;
class QLabel;
class QLayout;
class QLineEdit;
class QListWidget;
class QMenu;
class QPushButton;
class QSlider;
class QSpinBox;
class QTabWidget;
class QTableWidget;
class QTimer;
class QToolButton;
class QUndoStack;
class QVBoxLayout;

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
    const Videovorlage *aktuell() const; // die gezeigte eigene Vorlage; nullptr = nicht zu ändern
    // Auch mitgelieferte Sätze (videosaetze.h); nullptr = Auslieferungszustand.
    const Videovorlage *gezeigt() const;
    const Vorlagenlayout *layout() const; // eigenes Layout der gezeigten Einblendung oder nullptr
    Videobild einblendung() const { return m_bild; }
    int auswahl() const { return m_z.auswahl; }
    void zeigeEinblendung(Videobild b);
    void zeigeVorlage(const QString &kennung);
    void neueVorlage(const QString &name = {});
    void kopiereVorlage();
    void loescheVorlage();
    void benenneUm(const QString &name);
    bool ladeDatei(const QString &pfad, QString *fehler = nullptr);
    void nimmVorlageAuf(Videovorlage v, const QString &ersatzname); // als neue Vorlage, gleich gewählt
    void leseOrdner(const QString &ordner); // fertige Grafiken, mit Rückfrage zur Zuordnung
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
    // Mehrere Elemente gemeinsam: `haupt` zeigt seine Eigenschaften, die übrigen gehen beim Verschieben mit.
    void waehleMehrere(const QList<int> &indizes, int haupt = -1);
    QList<int> gewaehlte() const; // aufsteigend
    QList<int> gruppeVon(int index) const; // alle Elemente seiner Gruppe, ohne Gruppe nur es selbst
    void gruppiere();
    void loeseGruppe();
    // Zerlegt die mitgelieferte Einblendung an Ort und Stelle in ihre Teile; eigene Elemente bleiben.
    void zerlege();
    // Aus dem Menü: neues Element an einem freien Platz, die Einblendung bekommt bei Bedarf erst ihr Layout.
    void fuegeNeuEin(Elementart art, bool mitHintergrund = false);
    // Rahmen der Auswahl, wie er zu sehen ist: beim Baustein und bei Gruppen um den Inhalt.
    QRectF rahmen() const;
    QRectF rahmenVon(int index) const;
    bool proportional() const; // Baustein und Gruppen behalten beim Größerziehen ihr Seitenverhältnis
    bool istBild() const; // die Auswahl ist ein Bild
    bool istZuSehen(int index) const; // trifft seine Bedingung auf die Beispieldaten zu?
    void setzeRahmen(const QRectF &r);
    void verschiebe(const QPointF &d);
    void setzeFeld(int index, const QRectF &feld);
    void setzeSchriftgroesse(double v);
    QRectF gezeigtesFeld(int index) const; // wie im Bild, ohne den Versatz der Zeilen
    void aendereElement(const QString &text, const std::function<void(Vorlagenelement &)> &f, const QString &schluessel = {},
                       bool nurDieses = false);
    // Bewegung: gilt für alle gewählten Elemente.
    void aendereAuswahl(const QString &text, const std::function<void(Vorlagenelement &)> &f, const QString &schluessel = {});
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
    void zieheRahmen(const QRectF &r);
    QRectF bausteinInhalt() const; // sichtbarer Teil der mitgelieferten Einblendung im Raster
    void zeigeStand(); // Wiedergabe beenden, das fertige Bild zeigen
    void bearbeiteText(); // Textfeld der Auswahl, alles markiert
    void setzeText(Vorlagenelement &e, const QString &text) const; // räumt einen Namen weg, der nicht mehr passt
    void beendeZiehen();
    Videoszene szene() const;          // Beispielszene mit der gezeigten Vorlage
    Videogestaltung gestaltung() const; // mit dem Stil der gezeigten Vorlage
    bool hilfslinien() const;
    int hintergrund() const; // 0 Schachbrett, 1 Key-Farbe, 2 Schwarz, 3 Hell
    double spielzeit() const { return m_spielzeit; }
    static QString vorlagenOrdner() { return videovorlagenOrdner(); }

protected:
    void keyPressEvent(QKeyEvent *e) override; // Eingabetaste schließt den Editor nicht

public:
    void reject() override; // fragt, wenn Änderungen verloren gingen

private:
    struct Zustand {
        QList<Videovorlage> vorlagen;
        QString kennung; // gezeigte Vorlage, "" = Auslieferungszustand
        int auswahl = -1;
        QSet<int> mit; // weitere gewählte Elemente
        Videobild bild{}; // gezeigte Einblendung: Rückgängig springt dorthin, wo geändert wurde
        bool operator==(const Zustand &) const = default;
    };
    struct Anleitung { // der nächste Schritt über dem Bild
        QString text, knopf;
        std::function<void()> tut;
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
    void ladeAnleitung();
    void legeVorlageAn(); // fragt nach dem Namen
    QWidget *baueMitte();
    QLayout *baueAnleitung();
    void baueWiedergabe();
    void baueAnsichtswahl();
    QLayout *baueAnsichtszeile();
    int baueReiter();
    QLayout *baueUnten();
    void spieleWeiter();
    QLayout *baueVorlagenknoepfe();
    void frageNamen();
    void frageDatei();
    void frageSpeicherort();
    void frageBild();
    void baueBilderliste(QVBoxLayout *l);
    void baueElementliste(QVBoxLayout *l);
    QLayout *baueElementknoepfe();
    QMenu *baueEinfuegemenue(QToolButton *plus);
    void baueLagefelder(QFormLayout *f);
    void baueFlaechenfelder(QFormLayout *f);
    void baueTextfelder(QFormLayout *f);
    void baueSchriftfelder(QFormLayout *f);
    void baueTextanordnung(QFormLayout *f);
    void baueBildfelder(QFormLayout *f);
    void baueWeitereFelder(QFormLayout *f);
    void baueBedingungsfelder(QFormLayout *f);
    void baueZeilenfelder(QFormLayout *f);
    void frageAnderesBild();
    void setzePlatzhalterEin(int i);
    void baueStuetzpunkte(QVBoxLayout *aussen);
    QList<Vorlagenkeyframe> gezeigteStuetzpunkte() const;
    void baueLayoutquelle(QVBoxLayout *aussen);
    void baueZeilenkasten(QVBoxLayout *aussen);
    void baueStilfarbe(QFormLayout *f, const QString &text, QColor Vorlagenstil::*feld);
    void baueStilschrift(QFormLayout *f);
    void baueStillogo(QFormLayout *f);
    void ladeBedienbarkeit(const Vorlagenlayout *l, const Vorlagenelement *e);
    void ladeLayoutquellen();
    void ladeErklaerungen(const Vorlagenlayout *l, const Vorlagenelement *e);
    void ladePlatzhalter(const Videoszene &bsp, bool mitZeilen, const Vorlagenelement *e);
    void ladeElement(const Vorlagenelement &e, bool mitZeilen);
    void ladeTextfelder(const Vorlagenelement &e);
    void zeigeElementfelder(const Vorlagenelement &e, const Videoszene &bsp, bool mitZeilen);
    void ladeBewegung(const Vorlagenelement &e, bool mehrere);
    void ladeStuetzpunkte(const Vorlagenelement &e);
    void ladeZeilenabstand(const Vorlagenlayout &l);
    void ladeStil();
    Anleitung anleitungZurVorlage();
    Anleitung anleitungZumElement(const Vorlagenelement &e);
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
    QRectF m_rahmenVorZiehen;
    QSet<int> m_sichtbar; // Elemente, deren Bedingung auf die Beispieldaten zutrifft
    int m_zeilenzahl = 0; // Zeilen der Beispieldaten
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
    QLabel *m_textZeigt = nullptr;
    QLabel *m_anleitung = nullptr;
    QPushButton *m_anleitungKnopf = nullptr;
    std::function<void()> m_anleitungTut;
    QString m_meldung; // einmalige Rückmeldung unter dem Bild, bis zur nächsten Änderung
    mutable QRectF m_inhalt; // Zwischenspeicher von bausteinInhalt()
    mutable bool m_inhaltAlt = true;
    QToolButton *m_mehr = nullptr;
    QList<QWidget *> m_fuerMehr; // nur unter „Weitere Einstellungen“
    QWidget *m_zeilenkasten = nullptr, *m_quellkasten = nullptr;
    QLabel *m_ausElementenText = nullptr, *m_mitBausteinText = nullptr, *m_ohneLayoutText = nullptr;
    QPushButton *m_kopie = nullptr;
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

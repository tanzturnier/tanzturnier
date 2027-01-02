// Auswahldialoge für Startnummern und Urkunden. Beide führen nur in die
// Vorschau (gedruckt wird dort). Die Urkundendarstellung (Vordruck-Abstände,
// Hintergrundbild) wird je Veranstaltung gespeichert, ebenso die im Designer
// (designer.h) bearbeiteten Layouts und das gewählte Layout.
//
// Sprache der Ausdrucke: eine Druckoption für alle Druckwege,
// unabhängig von der Oberflächensprache, gespeichert in den Einstellungen des
// Rechners (wie die übrigen Druckvorgaben, die nicht zur Veranstaltung
// gehören). Gewählt wird sie im Dialog „Listen drucken“, in den beiden
// Optionsdialogen und in „Druckeinstellungen“; die übrigen Druckwege
// übernehmen die zuletzt gewählte. Ebenso Zettel je Blatt, Reihenfolge der
// Zettel, Siegerehrung und Drucker. Exemplare merkt sich das Programm nicht.
#pragma once

#include "druck/druck.h"

#include <QDialog>

#include <functional>

class QHBoxLayout;
class QCheckBox;
class QPushButton;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPrinter;
class QRadioButton;
class QSpinBox;

namespace tz {

// Gespeicherte Sprache der Ausdrucke (Vorgabe Deutsch) und Ändern.
DruckSprache druckSprache();
void setzeDruckSprache(DruckSprache s);
// Übrige Vorgaben für alle Druckwege, je Rechner gespeichert.
struct Druckvorgaben {
    int zettelJeBlatt = 1; // 1–5
    bool nachGruppen = false;
    bool siegerehrungAbPlatzEins = false;
    QString drucker;       // leer: Standarddrucker des Systems
};
Druckvorgaben druckvorgaben();
void setzeDruckvorgaben(const Druckvorgaben &d);
// Gespeicherten Drucker voreinstellen; gibt es ihn nicht (mehr), bleibt der des Systems.
void stelleDruckerEin(QPrinter &p);
// Druckauftrag mit der gespeicherten Sprache und den Vorgaben.
Druckauftrag druckauftrag(Liste liste, int turnier, int runde = -1);
// Auswahlfeld „Deutsch / English“, steht auf der gespeicherten Sprache und
// speichert jede Änderung.
QComboBox *druckSpracheAuswahl(QWidget *eltern);
// Ebenso für die Vorgaben; Werte in currentData() (int, bool, bool).
QComboBox *zettelJeBlattAuswahl(QWidget *eltern);
QComboBox *zettelReihenfolgeAuswahl(QWidget *eltern);
QComboBox *siegerehrungAuswahl(QWidget *eltern);

// „Druckeinstellungen“: alle Vorgaben an einer Stelle, jede Änderung gilt sofort.
class DruckeinstellungenDialog : public QDialog {
    Q_OBJECT
public:
    explicit DruckeinstellungenDialog(QWidget *eltern = nullptr);
    QComboBox *drucker() const { return m_drucker; }
    QComboBox *zettelJeBlatt() const { return m_zettel; }
    QComboBox *reihenfolge() const { return m_reihenfolge; }
    QComboBox *siegerehrung() const { return m_siegerehrung; }

private:
    QComboBox *m_drucker, *m_zettel, *m_reihenfolge, *m_siegerehrung;
};

// Für den Selbsttest: ersetzt exec() der Optionsdialoge (true = angenommen).
std::function<bool(QDialog &)> &druckoptionenAbfangen();
// exec() oder der Ersatz; true, wenn angenommen.
bool fuehreAus(QDialog &d);

// Auswahl des Layouts (feste Ausgabe oder ein Profil) mit „Designer …“.
// Hält die im Designer übernommenen Profile, bis der Aufrufer sie mit
// `uebernimm` in die Veranstaltung schreibt.
class LayoutWahl : public QWidget {
    Q_OBJECT
public:
    LayoutWahl(const Veranstaltung &v, LayoutArt art, QWidget *eltern = nullptr);
    // kFesteAusgabe, eine Startnummern-Vorlage (kern/layout.h) oder die Kennung
    // des gewählten Profils.
    QString kennung() const;
    // Schreibt die im Designer übernommenen Profile und, wenn `mitWahl`, das
    // gewählte Layout in `v`. true: `v` wurde geändert.
    bool uebernimm(Veranstaltung &v, bool mitWahl) const;
    void oeffneDesigner();
    QComboBox *auswahl() const { return m_auswahl; }
    std::function<void()> beiAenderung;

private:
    void fuelle(const std::string &wahl);
    const Veranstaltung &m_v;
    LayoutArt m_art;
    std::vector<Layout> m_layouts;
    std::vector<LayoutBild> m_bilder;
    bool m_geaendert = false;
    QComboBox *m_auswahl;
};

class StartnummernDialog : public QDialog {
    Q_OBJECT
public:
    // turnier = -1: alle Starter der Veranstaltung (einheitliche Nummern).
    StartnummernDialog(const Veranstaltung &v, int turnier, QWidget *eltern = nullptr);
    Startnummernauftrag auftrag() const;
    // Layouts und gewähltes Layout in die Veranstaltung (auch nach Abbrechen
    // die im Designer übernommenen Profile). true: geändert.
    // Das Werbebild nur, wenn angenommen.
    bool uebernimm(Veranstaltung &v, bool angenommen) const;
    // Bilddatei für die Werbefläche; leer = entfernen. false: nicht lesbar.
    bool setzeWerbebild(const QString &pfad);
    // Für den Selbsttest
    LayoutWahl *layoutWahl() const { return m_layout; }
    QComboBox *turnierWahl() const { return m_turnier; }
    QComboBox *auswahl() const { return m_auswahl; }
    QRadioButton *a4() const { return m_a4; }
    QSpinBox *nummer() const { return m_nummer; }
    QComboBox *sprache() const { return m_sprache; }

private:
    void fuelleTurnierwahl(int turnier);
    QHBoxLayout *baueBildzeile();
    std::vector<const Turnier *> gewaehlteTurniere() const;
    void stelleVorlageEin();
    QString druckumfang(const Veranstaltung &v, int blaetter, const std::vector<const Turnier *> &turniere) const;
    void aktualisiere();
    const Veranstaltung &m_v;
    QComboBox *m_turnier, *m_auswahl, *m_sprache;
    QRadioButton *m_a5, *m_a4;
    QLineEdit *m_kopf, *m_fuss;
    QSpinBox *m_von, *m_bis, *m_nummer;
    QLabel *m_info;
    LayoutWahl *m_layout;
    QLabel *m_kopfText;
    QPushButton *m_bildWahl, *m_bildWeg;
    LayoutBild m_werbebild; // Kennung leer: kein Bild
};

class UrkundenDialog : public QDialog {
    Q_OBJECT
public:
    // `kombination` > 0: Urkunden der errechneten Kombination mit dieser ID, `turnier` gilt dann nicht.
    UrkundenDialog(const Veranstaltung &v, int turnier, QWidget *eltern = nullptr, int kombination = 0);
    Urkundenauftrag auftrag() const;
    // Darstellung zum Speichern in Veranstaltung::urkunden.
    Urkundeneinstellung darstellung() const;
    // Darstellung (nur angenommen), Layouts und gewähltes Layout in die
    // Veranstaltung; die im Designer übernommenen Profile auch nach
    // Abbrechen. true: geändert.
    bool uebernimm(Veranstaltung &v, bool angenommen) const;
    // Für den Selbsttest
    LayoutWahl *layoutWahl() const { return m_layout; }
    QComboBox *jePaar() const { return m_jePaar; }
    QComboBox *auswahl() const { return m_auswahl; }
    QRadioButton *vordruck() const { return m_vordruck; }
    QComboBox *sprache() const { return m_sprache; }

private:
    QHBoxLayout *baueMasse();
    QHBoxLayout *baueBildzeile();
    void aktualisiere();
    const Veranstaltung &m_v;
    int m_turnierIndex, m_kombination;
    QComboBox *m_auswahl, *m_sprache, *m_jePaar;
    LayoutWahl *m_layout;
    QSpinBox *m_von, *m_bis, *m_nr;
    QRadioButton *m_komplett, *m_vordruck;
    QDoubleSpinBox *m_oben, *m_links, *m_rechts;
    QLineEdit *m_bild;
    QLabel *m_info;
};

} // namespace tz

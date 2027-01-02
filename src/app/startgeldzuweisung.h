// „Startgelder festlegen“: Gebühr und Nachmeldezuschlag einmal eintippen und auf viele
// Turniere verteilen. Zugewiesen wird zuerst nur vorgemerkt; die Tabelle zeigt je Turnier
// vorher → nachher. Erst „Übernehmen“ schreibt in die Veranstaltung (kern/startgeld.h,
// setzeStartgelder), mit Rückfrage, wenn Beträge ersetzt werden oder sich das Soll schon
// bezahlter Paare ändert. Zurücknehmen geht, bis eine andere Veranstaltung geöffnet wird.
//
// Nur am Hauptrechner oder Einzelplatz. Turniere, die ein anderer Rechner bearbeitet,
// bleiben unverändert. Ohne seiten.h, damit tst_startgeldzuweisung den Dialog allein baut.
#pragma once

#include "kern/startgeld.h"

#include <QDialog>
#include <QStringList>

#include <functional>
#include <map>
#include <optional>
#include <vector>

class QCheckBox;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QTableWidgetItem;

namespace tz {

class Umbruchzeile;

struct Regelwerk;

// Übernommene Zuweisungen dieser Sitzung, die jüngste hinten.
using Startgeldverlauf = std::vector<std::vector<Startgeldaenderung>>;

struct Startgeldumgebung {
    const Regelwerk *regelwerk = nullptr;                      // Reihenfolge der Klassen und Gruppen, darf fehlen
    std::function<QString(const Turnier &, int index)> titel;  // Name wie in den übrigen Listen
    std::function<QString(int turnierId)> gesperrtBei;         // Rechner, der das Turnier gerade bearbeitet
    std::function<void()> uebernommen;                         // geschrieben: speichern, verteilen, Ansicht nachziehen
};

class StartgeldzuweisungDialog : public QDialog {
    Q_OBJECT
public:
    StartgeldzuweisungDialog(Veranstaltung &v, Startgeldverlauf &verlauf, Startgeldumgebung umgebung,
                             QWidget *eltern = nullptr);

    // Stand der Veranstaltung oder Sperren haben sich geändert: Auswahl und Vormerkungen bleiben.
    void aktualisiere();
    // Merkt die eingetippten Beträge für die angekreuzten Turniere vor; leeres Feld = unverändert.
    bool weiseZu();
    void entferneVormerkungen(); // der angekreuzten Turniere, ohne Auswahl alle
    bool uebernimm();            // false: nichts vorgemerkt oder in der Rückfrage abgebrochen
    bool nimmZurueck();          // die letzte Übernahme
    void reject() override;

    std::vector<Startgeldaenderung> vorgemerkt() const; // in Turnierreihenfolge
    void waehle(int turnierId, bool an);

    // Tests: ersetzt die Rückfrage (Text → ja/nein).
    std::function<bool(const QString &text)> rueckfrage;
    QTableWidget *tabelle() const { return m_tabelle; }
    QComboBox *filter(int i) const { return m_filter[static_cast<std::size_t>(i)]; } // Reihenfolge wie Filterart
    QCheckBox *nurOhne() const { return m_nurOhne; }
    QCheckBox *alle() const { return m_alle; }
    QLineEdit *suche() const { return m_suche; }
    QLineEdit *startgeldFeld() const;
    QLineEdit *zuschlagFeld() const;
    QPushButton *zuweisenKnopf() const { return m_zuweisen; }
    QPushButton *uebernehmenKnopf() const { return m_uebernehmen; }
    QPushButton *zuruecknehmenKnopf() const { return m_zurueck; }
    QLabel *stand() const { return m_stand; }
    QLabel *meldung() const { return m_meldung; }

    enum Filterart { NachVerband, NachWettbewerbsart, NachGruppe, NachKlasse, NachTurnierart };
    enum Spalte { SpTurnier, SpBeginn, SpMeldungen, SpStartgeld, SpZuschlag, SpHinweis };

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    struct Zeile {
        bool gewaehlt = false;
        std::optional<Startgeldsatz> neu; // vorgemerkt
        Startgeldsatz gesehen;            // Stand, den die Tabelle zeigt
        bool fremdGeaendert = false;      // unter der Vormerkung von anderer Stelle geändert
    };
    Umbruchzeile *baueFilter();
    void baueTabelle();
    QComboBox *baueBetragsfeld(const QString &text, const QString &name, Umbruchzeile *betraege);
    Umbruchzeile *baueBetraege();
    QWidget *baueTexte();
    QHBoxLayout *baueKnopfzeile();
    void verbinde();
    void gleicheKnopfhoehenAn();
    void fuelleFilter();
    void fuelleBetraege();
    void filtere();
    QStringList zeilenhinweise(const Turnier &t, const Zeile &z, const QString &bei, const Startgeldfolgen &folgen) const;
    void fuelleZeile(int r, int index, const Zeile &z, const QString &bei, int meldungen, const Startgeldfolgen &folgen);
    QString standtext(std::size_t vorgemerkt, const Startgeldfolgen &folgen) const;
    void fuelle();
    static QString differenz(const Startgeldfolgen &f);
    bool betragOffen() const;
    void zeigeKnoepfe();
    void auswahlGeaendert(QTableWidgetItem *item);
    void melde(const QString &text, const char *art);
    bool frage(const QString &text);
    bool passt(const Turnier &t, int index) const;
    QString name(int turnierId) const;
    QString ausgelassen(const Startgeldergebnis &e) const;
    int angekreuzt() const;

    Veranstaltung &m_v;
    Startgeldverlauf &m_verlauf;
    Startgeldumgebung m_u;
    std::map<int, Zeile> m_zeilen; // Turnier-ID
    bool m_fuellt = false;
    QLineEdit *m_suche;
    std::vector<QComboBox *> m_filter;
    QCheckBox *m_nurOhne, *m_alle;
    QTableWidget *m_tabelle;
    QComboBox *m_startgeld, *m_zuschlag;
    QPushButton *m_zuweisen, *m_entfernen, *m_zurueck, *m_schliessen, *m_uebernehmen;
    QLabel *m_stand, *m_meldung, *m_leer;
};

} // namespace tz

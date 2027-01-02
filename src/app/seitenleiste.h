// Seitenleiste des Hauptfensters: Kopf, Filter und Liste der Turniere, geöffnete
// Turnierfenster, Starter und Stammdaten. Sie sagt nur, was gewählt wurde; die
// Seite wechselt das Hauptfenster. Mit nativem Rahmen (nativ/nativrahmen.h)
// bleiben die Qt-Bäume das Modell, der Rahmen zeigt sie an.
#pragma once

#include "kern/stammdaten.h"
#include "seitenart.h"
#include "turnierfilter.h"

#include <QHash>
#include <QObject>

#include <optional>
#include <vector>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QSplitter;
class QTreeWidget;
class QTreeWidgetItem;
class QVBoxLayout;
class QWidget;

namespace tz {

class NativRahmen;
struct Leisteninhalt;
struct Leistenzeile;

class Seitenleiste final : public QObject {
    Q_OBJECT
public:
    Seitenleiste(const Veranstaltung &v, QObject *eltern);

    QWidget *widget() const { return m_leiste; }
    void setzeTeiler(QSplitter *teiler) { m_teiler = teiler; } // passt die Breite der Leiste an die Namen an
    void verbindeRahmen(NativRahmen *rahmen);

    struct Wahl {
        Seitenart art;
        int turnier; // Index oder -1
    };
    // Die gezeigte Seite; ohne Wert, solange nichts gewählt ist.
    std::optional<Wahl> wahl() const;
    int turnier() const; // Index des gewählten Turniers oder -1

    // Baut die Listen neu auf und wählt die Seite. nutzer = false: Änderung aus dem Netz, Filter und Rollstand bleiben.
    void baue(Seitenart art, int turnier, bool nutzer);
    // Wählt einen vorhandenen Eintrag; ein Filter, der ihn verdeckt, wird aufgehoben.
    void waehle(Seitenart art, int turnier);
    void zeigeTurnierzeile(int turnier); // hebt den Filter auf, wenn er das Turnier verdeckt
    void meldeWahl();                    // gezeigte Seite neu laden

    void neueVeranstaltung(); // vergisst, was auf- und zugeklappt war
    void rolleNachOben();
    void setzeKopf(const QString &name); // Name der Veranstaltung, leer = Programmname
    // Turnier gestartet, beendet, Zeit geändert oder Tag gewählt: Turniere in die passende Gruppe setzen.
    // Die Seite rechts und ihre Eingabe bleiben unberührt.
    void gruppiereNeu();
    void aktualisiereZeilen();
    void passeBreiteAn(); // Turniernamen der Liste ungekürzt, soweit das Fenster es hergibt

    struct OffenesFenster {
        int turnier; // Index oder -1
        QString titel, stand;
    };
    void setzeOffeneFenster(const QList<OffenesFenster> &fenster);
    // Menü „Turnier öffnen“: Tage mit ihren Turnieren, Zustand und Kurzstand.
    void fuelleOeffnenMenue(QMenu *menue);

    QTreeWidget *turnierNavigation() const { return m_turnierNav; }
    QListWidget *offeneTurniere() const { return m_offeneListe; }
    QLineEdit *turnierFilter() const { return m_filter; }
    QComboBox *tagFilter() const { return m_tagFilter; }
    QComboBox *flaechenFilter() const { return m_flaechenFilter; }
    QLabel *kopf() const { return m_marke; }

signals:
    void seiteGewaehlt(tz::Seitenart art, int turnier);
    void turnierGewuenscht(int turnier); // im eigenen Fenster
    void fensterGewuenscht(int zeile);   // geöffnetes Turnierfenster nach vorn
    void videoGewuenscht();
    void gefiltert(const tz::Turnierfilter &filter, const QString &text); // gewählter Tag und gewählte Fläche

private:
    QTreeWidget *richteBaumEin(const QString &name, QTreeWidget *b);
    void baueStammdaten();
    void baueFilter(QVBoxLayout *layout);
    void baueTurniere(QVBoxLayout *layout);
    void baueOffeneListe(QVBoxLayout *layout);
    void baueOeffnenKnopf(QVBoxLayout *layout);

    QTreeWidgetItem *fuelle(Seitenart art, int turnier);
    QTreeWidgetItem *fuelleSeiten(Seitenart art);
    QTreeWidgetItem *fuelleStammdaten(Seitenart art, QTreeWidgetItem *auswahl);
    QTreeWidgetItem *fuelleTurniere(Seitenart art, int turnier);
    void fuelleFilter(); // Auswahl für Tag und Fläche aus der Veranstaltung
    std::vector<Turniergruppe> aktuelleGruppen() const;
    Turnierfilter gewaehlterFilter() const;
    void filtere();
    void hebeFilterAuf(); // Text, Tag und Fläche zurücksetzen
    void passeHoeheAn();
    void baumGewaehlt(QTreeWidget *baum);

    void spiegele();
    Leisteninhalt inhalt() const;
    Leistenzeile leistenzeile(const QTreeWidgetItem *i) const;
    void waehleImRahmen(const QString &id);
    void klappeImRahmen(const QString &id, bool offen);

    const Veranstaltung &m_v;
    QSplitter *m_teiler = nullptr;
    NativRahmen *m_rahmen = nullptr;
    bool m_spiegelnGeplant = false;

    QWidget *m_leiste = nullptr;
    QLabel *m_marke = nullptr; // Kopf: Name der Veranstaltung
    QLabel *m_turnierKopf = nullptr;
    QLineEdit *m_filter = nullptr;
    QComboBox *m_tagFilter = nullptr;        // Daten: ISO-Tag, leer = alle Tage
    QComboBox *m_flaechenFilter = nullptr;   // Daten: Flächen-ID, -1 = alle Flächen
    QTreeWidget *m_navigation = nullptr;     // Starter, Stammdaten
    QTreeWidget *m_turnierNav = nullptr;     // Turniere
    QTreeWidgetItem *m_stammdaten = nullptr; // klappbare Gruppe in m_navigation
    QListWidget *m_offeneListe = nullptr;
    QLabel *m_offenKopf = nullptr;
    // Eintrag der gezeigten Seite. Ein Klick auf einen Gruppenkopf leert die
    // Auswahl des Baums; Seite und Sperrbereich hängen deshalb nur hieran.
    QTreeWidgetItem *m_gewaehlt = nullptr;
    std::vector<Turniergruppe> m_gruppen; // Stand der Turnierliste
    QHash<QString, bool> m_klappwunsch;   // Gruppenschlüssel -> vom Nutzer auf/zu
};

} // namespace tz

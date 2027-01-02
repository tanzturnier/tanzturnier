// Was die Eingabemaske „alle Wertungsrichter nebeneinander“ zeigt (tanzmaske.h): Spalten, Zellen, Ausrechnung, Zwischenstand
// je Zettel und der Satz unter der Tabelle. Ohne Oberfläche.
#pragma once

#include "kern/eingabemaske.h"
#include "kern/modell.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <utility>
#include <vector>

namespace tz {

enum class Maskenart { Kreuze, Plaetze, Summen };
Maskenart maskenart(const Runde &r);

// Ohne Lifts und Ausfälle. `starter` und `spalte` (Wertungsrichter) wie in Runde::wertungen.
bool platzDoppelt(const Turnier &t, const Runde &r, int tanz, int starter, int spalte);

// Zeile → Index in startnummern: wie gedruckt wird, also in der Startfolge, sobald sie gelost ist.
std::vector<int> maskenfolge(const Turnier &t, const Runde &r);

// Womit die Erfassung beginnt: ein angefangener Zettel geht vor, auch wenn davor noch einer fehlt (R4-PF-1).
struct Maskenanfang {
    int tanz = 0;
    int spalte = -1; // des angefangenen Zettels, -1 = keiner
};
Maskenanfang maskenanfang(const Turnier &t, const Runde &r);

class Maskeninhalt {
    Q_DECLARE_TR_FUNCTIONS(tz::Tanzmaske)
public:
    Maskeninhalt(const Veranstaltung &v, const Turnier &t, const Runde &r, int tanz);

    QStringList spalten() const;
    QString kennungen() const; // Anfangsbuchstaben der Wertungsrichter
    // Ausrechnung nur, wo sie auch entscheidet: Mit WR-Gruppen löst eine Gruppe den Gleichstand (Formation).
    bool rechnen() const;
    int hoechstwert() const; // größter Platz bzw. größte Summe
    bool spalteFertig(int spalte) const;
    int kreuze(int spalte) const; // im gewählten Tanz
    bool ausgefallen(int starter) const;
    QString zelle(int starter, int spalte, bool strich) const; // `strich`: ausdrücklich „kein Kreuz“ getippt
    bool doppelt(int starter, int spalte) const;
    // Spalten hinter den Wertungsrichtern: Kreuze, Kreuzsumme oder je Platz die Mehrheit, dann Platz und Summe
    QStringList rechnung(int starter) const;

    struct Spaltenstand {
        QString text; // Spaltenkopf
        bool falsch = false;
    };
    Spaltenstand spaltenstand(int spalte) const;

    struct Stand {
        QString text;
        bool stimmt = false; // die Eingabetaste übernimmt aus jedem Feld
    };
    // `nichtDa`: Warnung zu Kreuzen bei Abwesenden; `zweifel`: sonst etwas am Zettel fraglich; `geaendert`: seit er offen ist.
    Stand stand(int spalte, const QString &nichtDa, bool zweifel, bool geaendert) const;
    QString voriger(int spalte) const; // Beschriftung der Knöpfe
    QString naechster(int spalte) const;
    bool hatVorigen(int spalte) const;

private:
    int wertung(int starter, int spalte) const;
    int summe(int spalte) const; // auf einem Summenzettel
    int spaltensumme(int spalte) const;
    void rechne() const; // erst, wenn jemand fragt
    QString mehrheit(int starter, int platz) const;
    Stand kreuzstand(int spalte, const QString &nichtDa, bool zweifel, bool geaendert) const;
    Stand summenstand(int spalte, const QString &nichtDa, bool zweifel) const;
    Stand platzstand() const;

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Runde &m_r;
    int m_tanz;
    Maskenart m_art;
    const std::vector<int> &m_ids;
    int m_nt;
    mutable Tanzrechnung m_rechnung;
    mutable std::vector<double> m_summen; // Tanzplätze aller fertigen Tänze
};

} // namespace tz

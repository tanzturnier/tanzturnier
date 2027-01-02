// Sperrbereiche der Seiten im Netz (2026-12-21, mehrplatz.md §6/§7): welcher Bereich zur
// gezeigten Seite gehört, Anfordern bei der ersten Eingabe, Hinweis über der Seite.
#pragma once

#include "fensterzugang.h"
#include "seitensperre.h"

#include <QObject>

class QLabel;
class QStackedWidget;

namespace tz {

class StarterSeite;

class Seitenbereiche final : public QObject {
public:
    struct Seiten {
        QStackedWidget *stapel;
        QWidget *veranstaltung, *flaechen, *turniere, *turnier, *startliste, *runden, *ergebnis, *uebersicht;
        StarterSeite *starter;
    };
    Seitenbereiche(const Fensterzugang &fenster, const Seiten &seiten, std::function<int()> turnierInLeiste);

    QLabel *baueHinweis(); // Zeile über der Seite
    QLabel *hinweis() const { return m_hinweis; }
    void aktualisiereHinweis();

    QString gezeigt() const; // Bereich der gezeigten Seite; leer = ohne Sperre
    const QString &gehalten() const { return m_sperre.bereich(); }
    bool haelt() const;      // gehalten() ist erteilt und hier bearbeitbar
    bool eingabe(QWidget *w, bool anfordern); // true = Eingabe schlucken
    void beantwortet(const QString &bereich, bool erteilt, const QString &bei, bool melden);
    void seiteGewechselt();
    void gibAb() { m_sperre.gibAb(); }

private:
    Netzbetrieb *betrieb() const; // nullptr, solange der Mehrplatzbetrieb aus ist
    bool bearbeitbar(const QString &bereich) const;
    Seitenlage lage(const Netzbetrieb *nb, const QString &bereich) const;
    Seitensperre::Wege sperrwege();

    Fensterzugang m_f;
    Seiten m_s;
    std::function<int()> m_turnierInLeiste;
    Seitensperre m_sperre;
    QLabel *m_hinweis = nullptr;
};

} // namespace tz

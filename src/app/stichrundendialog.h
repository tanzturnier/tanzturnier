// Erfassung einer Stichrunde (kern/stichrunde.h): je Wertungsrichter die
// Plätze je Tanz und Paar, getippt wie ein Zettel der Endrunde (ZettelTabelle): Ziffer springt weiter,
// Eingabe am Ende geht zum nächsten Wertungsrichter. Arbeitet auf einer Kopie, bis „Übernehmen“.
// Geöffnet über fuehreAus() (druckoptionen.h), damit der Selbsttest ersetzen kann.
#pragma once

#include "kern/modell.h"

#include <QDialog>

#include <functional>

class QComboBox;
class QLabel;
class QPushButton;

namespace tz {

struct Regelwerk;
class ZettelTabelle;

class StichrundenDialog : public QDialog
{
    Q_OBJECT
public:
    StichrundenDialog(const Veranstaltung &v, const Turnier &t, const Stichrunde &s, const Regelwerk &regeln,
                      QWidget *eltern = nullptr);
    const Stichrunde &stichrunde() const { return m_s; }
    // Selbsttest und Tastatur: Platz für Wertungsrichter (Index), Tanz, Paar (Index); 0 löscht.
    void setzePlatz(int richter, int tanz, int paar, int platz);
    int richterZahl() const;
    ZettelTabelle *zettel() const { return m_tabelle; }
    QComboBox *richterwahl() const { return m_wr; }
    // Speichert jeden Platz sofort in der Veranstaltung, wie beim Wertungszettel.
    void setzeSofortspeicher(std::function<void(const Stichrunde &)> f) { m_speichere = std::move(f); }
    bool geaendert() const { return m_geaendert; }

private:
    void fuelle();
    void zeigeStand();
    void zettelEnde();            // vollständig und ohne doppelte Plätze: nächster offener Zettel, sonst zum Fehler
    bool zettelStimmt(int richter, int *tanz = nullptr) const; // je Tanz jeder Platz genau einmal

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Regelwerk &m_regeln;
    Stichrunde m_s;
    QComboBox *m_wr = nullptr;
    ZettelTabelle *m_tabelle = nullptr;
    QPushButton *m_ok = nullptr;
    QLabel *m_stand = nullptr;
    bool m_fuellt = false;
    bool m_geaendert = false;
    std::function<void(const Stichrunde &)> m_speichere;
};

} // namespace tz

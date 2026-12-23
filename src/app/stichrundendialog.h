// Erfassung einer Stichrunde (kern/stichrunde.h): je Wertungsrichter die
// Plätze je Tanz und Paar. Arbeitet auf einer Kopie; übernommen wird erst mit OK.
// Geöffnet über fuehreAus() (druckoptionen.h), damit der Selbsttest ersetzen kann.
#pragma once

#include "kern/modell.h"

#include <QDialog>

class QComboBox;
class QLabel;
class QTableWidget;

namespace tz {

struct Regelwerk;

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

private:
    void fuelle();
    void zeigeStand();

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Regelwerk &m_regeln;
    Stichrunde m_s;
    QComboBox *m_wr = nullptr;
    QTableWidget *m_tabelle = nullptr;
    QLabel *m_stand = nullptr;
    bool m_fuellt = false;
};

} // namespace tz

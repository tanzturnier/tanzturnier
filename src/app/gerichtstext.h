// Ausfall und Ersatz eines Wertungsrichters in Worten: ab wann der Wechsel gilt, was zuletzt geändert wurde und was mit
// weniger Wertungsrichtern anders ist. Ohne Fenster, damit es sich allein prüfen lässt.
#pragma once

#include "kern/modell.h"

#include <QCoreApplication>
#include <QString>

namespace tz {

class Gerichtstext {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    // Das Turnier muss in einer Runde stehen.
    Gerichtstext(const Veranstaltung &v, const Turnier &t);

    QString wechsel(bool auchLaufende = false) const; // ab wann er gilt
    QString zuletzt() const;                          // letzter Ausfall oder Ersatz; leer = keiner
    // Was mit `rest` statt `soll` Wertungsrichtern anders ist; leer = auch so vorgesehen.
    QString weiterOhne(int rest, int soll) const;
    // Was geschieht, wenn er auch in der laufenden Runde gestrichen wird.
    QString streichung(int wertungsrichterId) const;

private:
    QString name(int id) const;

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Runde *m_r;
};

// Nach der laufenden Runde folgt keine mehr.
bool letzteRunde(const Turnier &t);

} // namespace tz

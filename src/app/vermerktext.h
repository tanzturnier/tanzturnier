// Vermerke zu einer Runde in Worten. Ohne Fenster, damit es sich allein prüfen lässt.
#pragma once

#include "kern/modell.h"

#include <QCoreApplication>
#include <QStringList>

namespace tz {

class Vermerktext {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    // Liste unter der Wertung: Ausfälle, Schritt-, Trickbegrenzung und Verwarnungen, in dieser Folge. Das Zurücknehmen zählt nach ihr.
    static QStringList wertung(const Turnier &t, const Runde &r);
    // Liste vor der Runde: wer gesperrt oder zurückgezogen ist und wer nachrückt.
    static QStringList antritt(const Runde &r);
};

} // namespace tz

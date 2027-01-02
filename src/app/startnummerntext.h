// Vorschau der Startnummernvergabe (startnummerndialog.h) in Worten, ohne Oberfläche.
#pragma once

#include "kern/stammdaten.h"

#include <QCoreApplication>
#include <QString>

namespace tz {

class Startnummerntext {
    Q_DECLARE_TR_FUNCTIONS(tz::StartnummernvergabeDialog)
public:
    // `v`: Veranstaltung nach der Vergabe, `e` deren Ergebnis. Je Nummernkreis eine Zeile.
    static QString vorschau(const Veranstaltung &v, const Nummernvergabe &e);
    // Nummern in WDSF-Turnieren außerhalb des zulässigen Bereichs; leer = alles in Ordnung.
    static QString wdsfWarnung(const Veranstaltung &v);

private:
    static QString bereich(const Nummernbereich &b);
    static QString zeile(const Veranstaltung &v, const Nummernkreisergebnis &k);
};

} // namespace tz

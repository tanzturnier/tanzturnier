// Welche Seite das Hauptfenster zeigt, unabhängig von Baum und Index, um sie nach einem Wechsel
// des Modells (Stand vom Hauptrechner, Turnier gelöscht) wiederzufinden. Ohne Oberfläche.
#pragma once

#include "kern/modell.h"
#include "seitenart.h"

#include <QList>

namespace tz {

struct Seitenwahl {
    Seitenart art = Seitenart::Uebersicht;
    int turnierId = 0;
    int index = -1; // Turnier
};

Seitenwahl seitenwahlFuer(const Veranstaltung &v, Seitenart art, int turnier);
// Dieselbe Seite im neuen Modell. Turnier weg: Übersicht, und `turnierWeg` wird wahr;
// ohne Turniere statt der Übersicht die Veranstaltung.
Seitenwahl wiedergefunden(const Veranstaltung &v, Seitenwahl w, bool *turnierWeg);
// Unter dem gemerkten Index steht jetzt ein anderes Turnier oder keines: Die Seite schriebe sonst in ein anderes.
bool turnierVerschoben(const Veranstaltung &v, const Seitenwahl &w);

QList<int> turnierIds(const Veranstaltung &v);

} // namespace tz

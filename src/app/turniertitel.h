// Anzeigenamen der Turniere in Listen, Köpfen und der Seitenleiste, ohne Oberfläche.
#pragma once

#include "kern/modell.h"

#include <QString>

namespace tz {

// Anzeigename: Titel oder aus Startgruppe/Klasse/Art gebildet.
QString anzeigeTitel(const Turnier &t, int index);
// Dazu bei WDSF-Turnieren die Turnierform aus dem Regelwerk, wenn der Titel sie nicht
// schon nennt: „Adult Standard (WDSF World Open)“.
QString anzeigeTitelMitForm(const Veranstaltung &v, const Turnier &t, int index);
// Name in der Seitenleiste: ohne jedes „TT.MM.“ am Titelanfang, der Tag steht in der Gruppe.
QString turnierNavigationsTitel(const Turnier &t, int index);
// Worin der Filter der Seitenleiste sucht: Name, Turniernummer und WDSF-Nummer.
QString turnierSuchtext(const Turnier &t, int index);

} // namespace tz

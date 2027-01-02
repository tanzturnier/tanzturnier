#pragma once

#include <QString>

namespace tz {

// Programmweites Stylesheet (vom Hauptfenster gesetzt), aus der Farbtabelle (systemfarben.h)
// erzeugt und bei jedem Wechsel des Farbschemas neu gesetzt. Nur Beschriftungen,
// Listen und Kästen. Knöpfe zeichnet der native Stil; Ausnahmen sind die Zettelwahl
// und die eine Hauptaktion eines Schritts (setzeHauptaktion).
QString programmstil();

} // namespace tz

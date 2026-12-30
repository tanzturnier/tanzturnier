// Das Mausrad rollt die Liste oder Seite, statt unbemerkt ein Feld darin zu verstellen:
// Auswahl-, Zahlen-, Datums- und Uhrzeitfelder in einem Rollbereich oder einer Tabelle nehmen es nicht an.
#pragma once

#include <QObject>

class QEvent;
class QWidget;

namespace tz {

// Für einzelne Felder (installEventFilter), auch außerhalb eines Rollbereichs.
class Radsperre final : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *o, QEvent *e) override;
};

// Gilt für das ganze Programm, auch für später angelegte Felder; einmal nach QApplication.
void richteRadsperreEin();

} // namespace tz

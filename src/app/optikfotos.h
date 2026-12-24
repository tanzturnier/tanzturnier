// Bildschirmfotos der echten Fenster für die Sichtprüfung der Systemoptik.
#pragma once

#include <QString>

namespace tz {

class Hauptfenster;

// Schaltet durch die wichtigsten Seiten und fotografiert jeweils den ganzen
// Bildschirm (nicht QWidget::grab(): dort fehlen Titelleiste, Menü und
// Systemmaterial). Rückgabe 0 = alle Bilder geschrieben.
int schreibeOptikFotos(Hauptfenster &fenster, const QString &ordner);

} // namespace tz

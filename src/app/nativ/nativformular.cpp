#include "nativformular.h"

// Systeme ohne eigene Umsetzung: Qt-Felder bleiben.
tz::NativFormular *tz::NativFormular::erzeuge(QWidget *)
{
    return nullptr;
}

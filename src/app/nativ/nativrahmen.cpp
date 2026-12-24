#include "nativrahmen.h"

// Systeme ohne eigenen Rahmen: Qt-Navigation bleibt.
tz::NativRahmen *tz::NativRahmen::erzeuge(QMainWindow *)
{
    return nullptr;
}

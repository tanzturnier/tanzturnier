// Kennschlüssel (Software-Token) des Programms für die ESV, beim Bau eingebaut aus
// TANZTURNIER_ESV_TOKEN (cmake/Baugeheimnis.cmake, docs/schnittstelle-esv.md 9.2).
#pragma once

#include <QString>

namespace tz {

QString eingebauterEsvToken(); // leer: Bau ohne Kennschlüssel, er wird im Zugangsdialog eingetragen

} // namespace tz

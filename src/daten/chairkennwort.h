// Kennwort der Chairperson (WDSF-Zertifizierung 1.1 bis 1.3). In der Veranstaltung steht nur
// PBKDF2-HMAC-SHA256 mit eigenem Salz, nie das Kennwort.
#pragma once

#include "kern/modell.h"

#include <QString>

namespace tz {

inline constexpr int kChairMindestlaenge = 6;

bool hatChairKennwort(const Veranstaltung &v);
// false: kürzer als kChairMindestlaenge, nichts geändert.
bool setzeChairKennwort(Veranstaltung &v, const QString &kennwort);
bool pruefeChairKennwort(const Veranstaltung &v, const QString &kennwort);

} // namespace tz

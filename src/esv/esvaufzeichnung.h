// Welche Antworten der ESV aufgezeichnet werden (abgleich/antwortaufzeichnung.h,
// docs/schnittstelle-esv.md 9.2a).
//
// Nie abgelegt werden die Zugangsdaten sowie die beiden Listen, die das Programm
// sonst nur verschlüsselt hält (esvbestand.h): alle Lizenzträger und alle Starter
// einer Wettbewerbsart. Von ihnen bleibt nur eine Fehlerantwort.
#pragma once

#include <QString>

namespace tz {

QString esvAntwortOrdner();

// Darf die Antwort auf diesen Pfad (ohne „/api/v1“) mit diesem HTTP-Code abgelegt werden?
bool esvAntwortAufzeichenbar(const QString &pfad, int httpCode);

} // namespace tz

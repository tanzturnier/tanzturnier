// Prüfstand für die Zertifizierung durch DTV und WDSF (tests/behave/zertifizierung).
#pragma once

namespace tz {

// --zertifizierung-pruefstand: bedient das echte Hauptfenster mit JSON-Zeilen von der
// Standardeingabe und antwortet mit je einer JSON-Zeile. ESV und WDSF sind dabei die
// Nachbauten esv_testserver und wdsf_testserver; Zugangsdaten bleiben im Speicher.
int starteZertifizierungspruefstand();

} // namespace tz

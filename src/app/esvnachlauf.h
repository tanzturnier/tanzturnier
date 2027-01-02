// Merker rund um die ESV-Dateien, ohne Oberfläche: Endzeit vor dem Dialog, und was danach am
// Turnier festzuhalten ist. Jede Funktion meldet, ob sie die Veranstaltung geändert hat.
#pragma once

#include "kern/modell.h"

#include <QDateTime>

namespace tz {

// Um welches Turnier es im Dialog geht; IDs, weil sich die Liste währenddessen ändern kann.
struct EsvVorgang {
    int turnierId = 0;        // dessen Unterlagen: bei der Ergebnisdatei das führende Turnier
    int endzeitId = 0;        // dort wurde die Endzeit vorläufig eingetragen; 0 = nirgends
    bool endergebnis = false; // feststehendes Ergebnis, kein Zwischenstand und kein Ausfall
};

// Mit feststehendem Ergebnis im Schritt Turnierende ist die Datei das Endergebnis und
// braucht eine Endzeit; ohne Speichern oder Senden bleibt sie offen (nimmEndzeitZurueck).
EsvVorgang beginneEsvVorgang(Veranstaltung &v, int turnier, bool ausfall, const QDateTime &jetzt);
void nimmEndzeitZurueck(Veranstaltung &v, const EsvVorgang &e);

bool vermerkeAusfallmeldung(Veranstaltung &v, const EsvVorgang &e);
bool vermerkeStichrunden(Veranstaltung &v, const EsvVorgang &e);
// Ob die ESV den zuletzt abgegebenen Stand angenommen hat; eine nur gespeicherte Datei gilt nicht als angenommen.
bool vermerkeAnnahme(Veranstaltung &v, int turnier, bool angenommen);
// Merker für die Abschlussliste: Ergebnisdatei liegt bereit (Upload und Signatur in der ESV).
bool vermerkeErgebnisdatei(Veranstaltung &v, int turnier);

} // namespace tz

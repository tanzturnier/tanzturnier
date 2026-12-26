// Wertungsrichter aus dem Export des ZWE-Portals (Datei *.zwex) übernehmen
// (docs/schnittstelle-esv.md Abschnitt 9.9).
//
// Die Datei ist eine JSON-Liste von Personen mit denselben Feldern wie die
// Lizenzträger der ESV; gelesen wird sie deshalb mit deren Leser (esvjson.h).
// Kein Netz, keine Oberfläche.
#pragma once

#include "kern/modell.h"

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QStringList>

#include <functional>
#include <vector>

namespace tz {

struct ZweImportbericht {
    int neu = 0;          // dazugekommen
    int aktualisiert = 0; // standen schon in der Liste, Angaben ergänzt oder geändert
    int unveraendert = 0;
    std::vector<int> personen; // IDs aller Personen der Datei in der Veranstaltung, für den Abgleich mit der ESV
    QStringList hinweise;
    QString fehler; // nicht leer: nichts übernommen
};

// Der Export nennt kein Lizenzjahr. Die Dateinamen des Portals beginnen mit einem Datum
// („20260702-1262-…_Export.zwex“); sein Jahr gilt, ohne ein solches Datum `ersatz`.
int zweLizenzjahr(const QString &dateiname, int ersatz);

// Übernimmt alle Personen der Datei in die Liste der Wertungsrichter, neue mit der nächsten
// freien Kennung. Wiedererkannt wird an der DTV-ID, ohne sie am Namen; niemand wird entfernt.
// Stammdaten aus der ESV bleiben stehen, ebenso Lizenzen, die sie für dasselbe oder ein späteres Jahr nannte.
// `istLand`: Ist der Text ein Ländername? Bei Personen aus dem Ausland steht im Export das Land
// als Verein; übernommen gälten zwei Niederländer als Richter desselben Vereins (TSO D 8.3.3).
ZweImportbericht uebernimmZwe(Veranstaltung &v, const QByteArray &datei, int lizenzjahr, const QDateTime &jetzt,
                              const std::function<bool(const QString &)> &istLand = {});

} // namespace tz

// Flaggen für die Videoeinblendungen: Länder (WDSF) und deutsche Bundesländer
// (DTV). Bilder als Ressource, Herkunft in assets/flaggen/README.md.
#pragma once

#include "kern/modell.h"

#include <QImage>
#include <QString>

namespace tz {

// Kennungen "land/GER" oder "ltv/TBW"; leer = keine Flagge bekannt.
//
// WDSF-Turnier: Flagge der Nation; ist nur ein deutscher Landesverband
// erfasst, die deutsche. DTV-Turnier: Flagge des Bundeslands; Gäste aus dem
// Ausland zeigen ihre Nation. Ohne erkennbare Angabe keine Flagge, nie geraten.
QString flaggeFuer(const Verein &verein, const Turnier &t);

// Ländercode der WDSF-Liste ("GER"); versteht auch "DE"/"DEU". Leer = unbekannt.
QString laenderkennung(const std::string &nation);
// Schlüssel des Landesverbands ("TBW"); versteht auch Bundesländer und
// ausgeschriebene Verbandsnamen ("Bayern", "LTV Bayern"). Leer = unbekannt.
QString bundeslandkennung(const std::string &ltv);

// Bild zur Kennung, zwischengespeichert; leer, wenn es keins gibt.
QImage flaggenbild(const QString &kennung);

} // namespace tz

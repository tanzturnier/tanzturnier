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
// erfasst, die deutsche. DTV-Turnier: Flagge des Bundeslands; wer keinen
// Landesverband hat und aus dem Ausland kommt, zeigt seine Nation. Ohne erkennbare Angabe keine Flagge, nie geraten.
QString flaggeFuer(const Verein &verein, const Turnier &t);

// Beschriftung zur Flagge: Ländercode ("ITA") oder Name des Bundeslands.
QString flaggentext(const QString &kennung);
// Eingetragene, aber nicht erkannte Nation bzw. LTV, wenn deshalb keine Flagge
// erscheint; sonst leer. Für den Hinweis im Steuerfenster.
QString unbekannteHerkunft(const Verein &verein, const Turnier &t);

// Ländercode der WDSF-Liste ("GER"); versteht auch ISO-Codes ("CHE") und
// Ländernamen deutsch und englisch. Leer = unbekannt.
QString laenderkennung(const std::string &nation);
// Ländername zur Kennung in der Sprache der Oberfläche: "BEL" → „Belgien“ bzw.
// „Belgium“; unbekannte Kennungen unverändert.
QString laendername(const QString &kennung);
// Schlüssel des Landesverbands ("TBW"); versteht auch Bundesländer und
// ausgeschriebene Verbandsnamen ("Bayern", "LTV Bayern"). Leer = unbekannt.
QString bundeslandkennung(const std::string &ltv);

// Bild zur Kennung, zwischengespeichert; leer, wenn es keins gibt.
QImage flaggenbild(const QString &kennung);

} // namespace tz

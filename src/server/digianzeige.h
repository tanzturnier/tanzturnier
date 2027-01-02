// Stand der digitalen Wertung für den Turnierrechner und die Startseite der Digis: Sind alle Bögen da, was fällt auf,
// welche Runden gibt es, wo darf sich jemand anmelden. Nur Abfragen des Stands, ohne Dienst und Netz.
#pragma once

#include "server/digidaten.h"

#include <QJsonArray>
#include <QJsonObject>

#include <vector>

namespace tz::digi {

// Siehe DigiDienst::rundenstand.
DigiRundenstand rundenstand(const DigiStand &s, int turnierId, int rundenIndex);
// Kreuz- und Endrunden aller Turniere mit Freigabestand (Verwaltungsseite).
QJsonArray rundenUebersicht(const DigiStand &s);
// Bogen eines Wertungsrichters im Gerätestatus: fertig, abgesendet, übernommen, Prüfsummen.
void ergaenzeBogenstatus(QJsonObject &o, const DigiStand &s, const DigiFreigabe &f, int wertungsrichterId);
// Die Freigabe im Gerätestatus, ohne Wertungsrichter und Uhr.
QJsonObject freigabestatus(const Veranstaltung &v, const DigiFreigabe &f);

// Turniere mit freigegebenen PINs, die noch nicht abgeschlossen oder
// ausgefallen sind; `wertungsrichterId` 0 = alle.
std::vector<const Turnier *> pinfreieTurniere(const DigiStand &s, int wertungsrichterId = 0);
// [{id, name, flaeche}]
QJsonArray offeneTurniere(const DigiStand &s);
// Siehe DigiDienst::bereit.
bool bereit(const DigiStand &s, int wertungsrichterId);

} // namespace tz::digi

// Eine Runde (AJS: einen Tanz) für die Digis freigeben: neue Freigabe bilden, bisherige ablösen und die vorhandenen
// Bögen mitnehmen. Ändert nur den Stand; was ins Protokoll gehört, kommt als Liste zurück.
#pragma once

#include "server/digidaten.h"

#include <QJsonObject>
#include <QList>
#include <QString>

#include <set>

namespace tz::digi {

struct Protokolleintrag {
    QString art;
    QString text;
    QJsonObject daten;
};

// Freigabe der Runde, wie sie jetzt ist; die Kennung vergibt der Dienst. Die Runde muss es geben.
DigiFreigabe neueFreigabe(const Veranstaltung &v, int turnierId, int rundenIndex, int tanz);

struct Abloesung {
    QString schonFrei;         // Kennung, wenn genau das schon passend freigegeben ist
    std::set<int> geaendert;   // AJS-Tänze mit geänderter Festlegung: ihre Bögen gelten nicht mehr
    QList<Protokolleintrag> eintraege;
};
// Nimmt nicht mehr passende Freigaben der Runde (Runde geändert, anderes Verfahren) heraus.
Abloesung loeseAb(DigiStand &s, const DigiFreigabe &neu);
// Bögen derselben Runde (bei AJS desselben Tanzes) behalten, solange sie
// zum Fingerabdruck passen; offene Bögen wachsen mit, der Rest entfällt.
QList<Protokolleintrag> uebernimmBoegen(DigiStand &s, const DigiFreigabe &neu, const std::set<int> &geaenderteTaenze);
Protokolleintrag freigabeEintrag(const Veranstaltung &v, const DigiFreigabe &neu);

} // namespace tz::digi

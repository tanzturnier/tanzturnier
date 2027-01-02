// Abgleich der abgegebenen Bögen mit den gültigen Wertungen, ohne Dienst: Was wurde am Turnierrechner geändert,
// welche Bögen gehören zu einer ersetzten Runde, und die Daten für den Ausdruck (kern/digivergleich.h).
#pragma once

#include "kern/digivergleich.h"
#include "server/digidaten.h"
#include "server/digifreigabe.h"

#include <QJsonObject>
#include <QList>
#include <QString>

#include <map>
#include <utility>

namespace tz::digi {

// Gültige Werte, soweit sie seit der Abgabe schon einmal geändert und festgehalten wurden: (Tanz, Startnummer).
using Handstand = std::map<std::pair<int, int>, DigiWert>;
using Handstaende = std::map<DigiSchluessel, Handstand>;

Handstaende handstaendeAus(const QList<QJsonObject> &protokoll);

// Runde storniert oder durch eine neue an derselben Stelle ersetzt: Ihre Bögen gehören nicht zur neuen Runde, und
// der Wertungsrichter muss dort neu abgeben können. Die Werte bleiben im Protokoll (`absendung`).
QList<Protokolleintrag> trenneErsetzteRunden(DigiStand &s, Handstaende &hand, const Veranstaltung &neu);

// Siehe DigiDienst::pruefeHandaenderungen; hält die neuen Unterschiede in `hand` fest.
struct Handpruefung {
    QString wer;
    QString begruendung;
    bool beimLaden = false;
};
QList<Protokolleintrag> handaenderungen(const DigiStand &s, Handstaende &hand, const Veranstaltung &v, const Handpruefung &p);

// Ohne die Prüfung der Protokollkette.
DigiVergleichsdaten vergleichsdaten(const DigiStand &s, const QList<QJsonObject> &protokoll, int turnierId);

} // namespace tz::digi

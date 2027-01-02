// Was ein Digi von seinen freigegebenen Runden erfährt: Auftrag, Auslosung, eigener Bogen und die eine Runde, die es
// zeigt. Bildet nur JSON aus dem Stand, ohne Dienst und Netz. Felder: docs/digitale-wertung.md.
#pragma once

#include "server/digidaten.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

#include <functional>
#include <optional>

namespace tz::digi {

// Laufende Musikuhr eines AJS-Tanzes.
struct Uhrstand {
    qint64 restMs = 0;
    qint64 dauerMs = 0;
};
using Uhrabfrage = std::function<std::optional<Uhrstand>(const DigiFreigabe &)>;

// Eine freigegebene Runde (AJS: ein Tanz) mit dem Bogen dieses Wertungsrichters.
QJsonObject rundeFuerGeraet(const DigiStand &s, const DigiFreigabe &f, int wertungsrichterId, const Uhrabfrage &uhr);
// Alle Runden des Wertungsrichters. `geraet`: Kennung des fragenden Geräts.
QJsonArray rundenFuerGeraet(const DigiStand &s, int wertungsrichterId, const QString &geraet, const Uhrabfrage &uhr);
// WDSF 7.23: Prüfsummen aller abgegebenen Runden, auch nach einem Gerätetausch und nach dem Ende der Freigabe.
QJsonArray wdsfPruefsummen(const DigiStand &s, int wertungsrichterId);
// Siehe DigiDienst::vorgabe.
QString vorgabe(const DigiStand &s, int wertungsrichterId);

} // namespace tz::digi

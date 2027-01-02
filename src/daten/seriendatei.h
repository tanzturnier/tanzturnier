// Serienwertung als Datei (*.serie, JSON). Enthält alles zum Rechnen; die Pfade der
// Veranstaltungsdateien dienen nur dem Neueinlesen.
#pragma once

#include "kern/serienwertung.h"

#include <QJsonObject>
#include <QString>

namespace tz {

inline constexpr int kSerienFormat = 1;

QJsonObject serieNachJson(const Serienzusammenstellung &z);
// Abgelehnt (`z` unverändert): keine Seriendatei, neueres Format, widersprüchliche Angaben.
bool serieAusJson(const QJsonObject &o, Serienzusammenstellung &z, QString *fehler = nullptr);

bool speichereSerie(const Serienzusammenstellung &z, const QString &pfad, QString *fehler = nullptr);
bool ladeSerie(const QString &pfad, Serienzusammenstellung &z, QString *fehler = nullptr);

} // namespace tz

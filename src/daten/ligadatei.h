// Zusammenstellung einer Ligatabelle als Datei (*.liga, JSON). Enthält alles zum
// Rechnen; die Pfade der Veranstaltungsdateien dienen nur dem Neueinlesen.
#pragma once

#include "kern/ligatabelle.h"

#include <QJsonObject>
#include <QString>

namespace tz {

inline constexpr int kLigaFormat = 1;

QJsonObject ligaNachJson(const Ligazusammenstellung &z);
// Abgelehnt (`z` unverändert): keine Ligadatei, neueres Format, unbekannter Zustand.
bool ligaAusJson(const QJsonObject &o, Ligazusammenstellung &z, QString *fehler = nullptr);

bool speichereLiga(const Ligazusammenstellung &z, const QString &pfad, QString *fehler = nullptr);
bool ladeLiga(const QString &pfad, Ligazusammenstellung &z, QString *fehler = nullptr);

} // namespace tz

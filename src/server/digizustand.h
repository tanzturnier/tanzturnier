// Freigaben und Bögen in der Begleitdatei `<name>.digi` (digiablage.cpp): lesen und schreiben, ohne Datei und Dienst.
#pragma once

#include "server/digidaten.h"
#include "server/digiprotokoll.h"
#include "server/summenschutz.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include <vector>

namespace tz::digi {

QJsonObject freigabeAlsJson(const DigiFreigabe &f);
DigiFreigabe freigabeAus(const QJsonValue &v); // ohne Kennung unbrauchbar
QJsonObject bogenAlsJson(const DigiBogen &b);
// false: Die Werte passen nicht zu Tänzen × Startnummern; Anzeige und Eintragen griffen sonst ungeprüft zu.
bool leseBogen(const QJsonValue &v, DigiBogen *b);

// WDSF 7.23: Prüfsummen nie im Klartext, je Wertungsrichter mit seiner PIN verschlüsselt. Ohne
// PIN (nicht mehr in der Veranstaltung) kann sie niemand abrufen, dann entfallen sie.
// `schluessel`: schon abgeleitete, damit nicht jedes Speichern neu ableitet.
QJsonArray verschluesselteSummen(const DigiStand &s, const QHash<int, QString> &pins, QHash<int, Summenschluessel> &schluessel);
// Trägt die Summen in die Bögen ein. Liefert die Wertungsrichter, deren Block nicht zur PIN passt oder verändert wurde.
std::vector<int> leseSummen(const QJsonArray &summen, const QHash<int, QString> &pins, DigiStand &s, QHash<int, Summenschluessel> &schluessel);

// Protokollkette samt Anker aus dem Zustand prüfen, bevor angehängt wird. Eine beim Absturz abgerissene
// letzte Zeile ist kein Befund (wird abgetrennt und vermerkt).
DigiProtokollPruefung pruefeProtokolldatei(const QString &pfad, const QJsonObject &anker);

} // namespace tz::digi

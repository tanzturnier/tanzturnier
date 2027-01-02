// Namen von Runden und Wertungsrichtern in Protokoll und Meldungen der digitalen Wertung und auf den Geräten.
#pragma once

#include "kern/modell.h"

#include <QJsonObject>
#include <QString>

#include <string>

namespace tz::digi {

// Englischer Tanzname, unbekannte Tänze unverändert.
QString tanzEnglisch(const std::string &tanz);
// Turnier und Runde deutsch und englisch; das Gerät wählt seine Sprache selbst.
void setzeNamen(QJsonObject &o, const Veranstaltung &v, const Turnier &t, int rundenIndex);
// „A Anna“
QString wrText(const Veranstaltung &v, int wertungsrichterId);
// {id, kennung, name, sprache}
QJsonObject wrJson(const Veranstaltung &v, int wertungsrichterId);
// „Hgr. C Standard · Vorrunde“
QString rundenText(const Veranstaltung &v, int turnierId, int rundenIndex);
// Angaben zur Runde, mit denen Protokolleinträge beginnen.
QJsonObject rundenDaten(const Veranstaltung &v, int turnierId, int rundenIndex, const QString &freigabeId);

} // namespace tz::digi

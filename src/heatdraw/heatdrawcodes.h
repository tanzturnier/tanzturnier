// Codes der HeatDraw-Schnittstelle (docs/heatdraw.md): Tänze und Disziplinen. Die Listen dort sind offen;
// was sie nicht kennen, bekommt einen aus dem Namen gebildeten Code und seinen Namen dazu.
#pragma once

#include "kern/modell.h"

#include <QJsonArray>
#include <QString>
#include <QStringList>

#include <string>
#include <vector>

namespace tz {

struct HeatdrawTanz {
    QString code;
    QString de, en; // nur, wenn der Code nicht in der Liste steht
};

// „Cha-Cha-Cha“ → „cha_cha_cha“; passt immer zum Muster ^[a-z][a-z0-9_]{0,39}$.
QString heatdrawSchluessel(const QString &name);
// In der Reihenfolge der Tänze; kein Code kommt zweimal vor.
std::vector<HeatdrawTanz> heatdrawTaenze(const std::vector<std::string> &taenze);
QJsonArray heatdrawTanzliste(const std::vector<HeatdrawTanz> &taenze);
// Mindestens eine; zwei bei Kombinationen aus Standard und Latein.
QStringList heatdrawDisziplinen(const Turnier &t);

} // namespace tz

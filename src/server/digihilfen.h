// Kleine Helfer der Digi-Dateien (digi*.cpp); nicht außerhalb von src/server einbinden.
#pragma once

#include "kern/modell.h"
#include "server/digidaten.h"

#include <QJsonArray>
#include <QJsonValue>
#include <QString>

#include <algorithm>
#include <string>
#include <vector>

namespace tz::digi {

inline QString q(const std::string &s) { return QString::fromStdString(s); }

inline const Turnier *findeTurnier(const Veranstaltung &v, int id)
{
    for (const Turnier &t : v.turniere)
        if (t.id == id)
            return &t;
    return nullptr;
}

inline Turnier *findeTurnier(Veranstaltung &v, int id) { return const_cast<Turnier *>(findeTurnier(std::as_const(v), id)); }

inline const Runde *findeRunde(const Veranstaltung &v, int turnierId, int index, const Turnier **turnier = nullptr)
{
    const Turnier *t = findeTurnier(v, turnierId);
    if (turnier)
        *turnier = t;
    if (!t || index < 0 || index >= static_cast<int>(t->runden.size()))
        return nullptr;
    return &t->runden[static_cast<std::size_t>(index)];
}

inline const Runde *findeRunde(const Veranstaltung &v, const DigiFreigabe &f, const Turnier **turnier = nullptr)
{
    return findeRunde(v, f.turnierId, f.rundenIndex, turnier);
}

// Stelle in der Liste, -1 = fehlt.
inline int spalte(const std::vector<int> &ids, int id)
{
    const auto it = std::find(ids.begin(), ids.end(), id);
    return it == ids.end() ? -1 : static_cast<int>(it - ids.begin());
}

inline QJsonArray alsJson(const std::vector<int> &v)
{
    QJsonArray a;
    for (int x : v)
        a.append(x);
    return a;
}

inline QJsonArray alsJson(const std::vector<std::vector<int>> &v)
{
    QJsonArray a;
    for (const auto &zeile : v)
        a.append(alsJson(zeile));
    return a;
}

inline QJsonArray alsJson(const std::vector<std::string> &v)
{
    QJsonArray a;
    for (const auto &x : v)
        a.append(q(x));
    return a;
}

inline DigiAntwort fehlerAntwort(int status, const char *code, const QString &text)
{
    return {status, QJsonObject{{"fehler", QString::fromLatin1(code)}, {"text", text}}};
}

} // namespace tz::digi

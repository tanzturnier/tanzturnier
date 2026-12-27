// Prüft Eingaben eines Werkzeugs gegen sein Eingabeschema (Teil von JSON Schema 2020-12):
// type, enum, minimum, maximum, minLength, maxLength, minItems, maxItems, items, properties,
// required, additionalProperties: false. Mehr verwenden die Werkzeuge nicht.
#pragma once

#include <QJsonObject>
#include <QString>

namespace tz::assistent {

// Leer = passt; sonst ein Satz mit der Stelle („einblendung: unbekannter Wert …“).
QString schemafehler(const QJsonObject &schema, const QJsonValue &wert, const QString &pfad = QString());

} // namespace tz::assistent

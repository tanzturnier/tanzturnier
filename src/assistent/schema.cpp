#include "assistent/schema.h"

#include <QJsonArray>
#include <QStringList>

#include <cmath>

namespace tz::assistent {

namespace {

bool istArt(const QJsonValue &w, const QString &art)
{
    if (art == QLatin1String("string")) return w.isString();
    if (art == QLatin1String("boolean")) return w.isBool();
    if (art == QLatin1String("object")) return w.isObject();
    if (art == QLatin1String("array")) return w.isArray();
    if (art == QLatin1String("number")) return w.isDouble() && std::isfinite(w.toDouble());
    if (art == QLatin1String("integer")) return w.isDouble() && std::floor(w.toDouble()) == w.toDouble() && std::abs(w.toDouble()) < 1e15;
    return false;
}

QString artname(const QString &art)
{
    if (art == QLatin1String("string")) return QStringLiteral("ein Text");
    if (art == QLatin1String("boolean")) return QStringLiteral("true oder false");
    if (art == QLatin1String("object")) return QStringLiteral("ein Objekt");
    if (art == QLatin1String("array")) return QStringLiteral("eine Liste");
    if (art == QLatin1String("integer")) return QStringLiteral("eine ganze Zahl");
    return QStringLiteral("eine Zahl");
}

} // namespace

namespace {

QString zahlfehler(const QJsonObject &schema, double wert, const QString &ort)
{
    if (schema.contains("minimum") && wert < schema["minimum"].toDouble())
        return QStringLiteral("%1: mindestens %2.").arg(ort).arg(schema["minimum"].toDouble());
    if (schema.contains("maximum") && wert > schema["maximum"].toDouble())
        return QStringLiteral("%1: höchstens %2.").arg(ort).arg(schema["maximum"].toDouble());
    return {};
}

QString textfehler(const QJsonObject &schema, qsizetype laenge, const QString &ort)
{
    if (schema.contains("minLength") && laenge < schema["minLength"].toInt())
        return QStringLiteral("%1: mindestens %2 Zeichen.").arg(ort).arg(schema["minLength"].toInt());
    if (schema.contains("maxLength") && laenge > schema["maxLength"].toInt())
        return QStringLiteral("%1: höchstens %2 Zeichen.").arg(ort).arg(schema["maxLength"].toInt());
    return {};
}

QString listenfehler(const QJsonObject &schema, const QJsonArray &a, const QString &pfad, const QString &ort)
{
    if (schema.contains("minItems") && a.size() < schema["minItems"].toInt())
        return QStringLiteral("%1: mindestens %2 Einträge.").arg(ort).arg(schema["minItems"].toInt());
    if (schema.contains("maxItems") && a.size() > schema["maxItems"].toInt())
        return QStringLiteral("%1: höchstens %2 Einträge.").arg(ort).arg(schema["maxItems"].toInt());
    if (const QJsonObject je = schema["items"].toObject(); !je.isEmpty())
        for (qsizetype i = 0; i < a.size(); ++i)
            if (const QString f = schemafehler(je, a.at(i), QStringLiteral("%1[%2]").arg(pfad).arg(i)); !f.isEmpty())
                return f;
    return {};
}

QString objektfehler(const QJsonObject &schema, const QJsonObject &o, const QString &pfad)
{
    const auto unter = [&pfad](const QString &n) { return pfad.isEmpty() ? n : pfad + QLatin1Char('.') + n; };
    const QJsonObject felder = schema["properties"].toObject();
    for (const QJsonValue &p : schema["required"].toArray())
        if (!o.contains(p.toString()))
            return QStringLiteral("%1 fehlt.").arg(unter(p.toString()));
    for (auto it = o.constBegin(); it != o.constEnd(); ++it) {
        if (!felder.contains(it.key())) {
            if (schema["additionalProperties"].isBool() && !schema["additionalProperties"].toBool())
                return QStringLiteral("%1: unbekanntes Feld. Bekannt: %2.").arg(unter(it.key().left(60)), felder.keys().join(QStringLiteral(", ")));
            continue;
        }
        if (const QString f = schemafehler(felder[it.key()].toObject(), it.value(), unter(it.key())); !f.isEmpty())
            return f;
    }
    return {};
}

} // namespace

QString schemafehler(const QJsonObject &schema, const QJsonValue &wert, const QString &pfad)
{
    const QString ort = pfad.isEmpty() ? QStringLiteral("Eingabe") : pfad;
    if (const QString art = schema["type"].toString(); !art.isEmpty() && !istArt(wert, art))
        return QStringLiteral("%1: erwartet wird %2.").arg(ort, artname(art));
    if (const QJsonArray erlaubt = schema["enum"].toArray(); !erlaubt.isEmpty() && !erlaubt.contains(wert)) {
        QStringList namen;
        for (const QJsonValue &e : erlaubt)
            namen << e.toVariant().toString();
        return QStringLiteral("%1: unbekannter Wert. Erlaubt: %2.").arg(ort, namen.join(QStringLiteral(", ")));
    }
    if (wert.isDouble())
        return zahlfehler(schema, wert.toDouble(), ort);
    if (wert.isString())
        return textfehler(schema, wert.toString().size(), ort);
    if (wert.isArray())
        return listenfehler(schema, wert.toArray(), pfad, ort);
    return wert.isObject() ? objektfehler(schema, wert.toObject(), pfad) : QString();
}

} // namespace tz::assistent

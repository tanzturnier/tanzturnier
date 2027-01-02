#include "heatdrawschema.h"

#include <QDate>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>

namespace tz {

namespace {

// Von Hand aus der Beschreibung der Schnittstelle (Fassung 0.3.0), nur was ein Sender schickt. Ob der Auszug noch zur
// Vorlage passt, prüft tst_heatdraw mit TZ_HEATDRAW_OPENAPI (docs/heatdraw.md).
const char kSchemata[] = R"json({
"SenderId":{"type":"string","pattern":"^[A-Za-z0-9._-]{1,64}$"},
"Version":{"type":"integer","minimum":1},
"LocalizedText":{"type":"object","minProperties":1,"propertyNames":{"pattern":"^[a-z]{2,3}(-[A-Za-z0-9]{2,8})*$"},
 "additionalProperties":{"type":"string","minLength":1,"maxLength":500}},
"Code":{"type":"string","pattern":"^[a-z][a-z0-9_]{0,39}$"},
"RoundCode":{"type":"string","pattern":"^[A-Za-z0-9]{1,8}$"},
"Nation":{"type":"string","pattern":"^[A-Z]{3}$"},
"Irm":{"type":"string","enum":["DNS","DNF","DSQ"]},
"NationalId":{"type":"object","required":["federation","number"],"properties":{
 "federation":{"type":"string","pattern":"^[A-Z0-9-]{2,16}$"},"number":{"type":"string","minLength":1,"maxLength":32}}},
"Floor":{"type":"object","required":["floorId","name"],"properties":{"floorId":{"$ref":"#/SenderId"},
 "name":{"type":"string","minLength":1,"maxLength":80},"hall":{"type":"string","maxLength":80}}},
"Event":{"type":"object","required":["version","name","startDate","endDate","timeZone","floors"],"properties":{
 "version":{"$ref":"#/Version"},"name":{"type":"string","minLength":1,"maxLength":200},"venue":{"type":"string","maxLength":200},
 "city":{"type":"string","maxLength":120},"nation":{"$ref":"#/Nation"},"organizer":{"type":"string","maxLength":200},
 "startDate":{"type":"string","format":"date"},"endDate":{"type":"string","format":"date"},"timeZone":{"type":"string","maxLength":64},
 "floors":{"type":"array","maxItems":50,"items":{"$ref":"#/Floor"}},"test":{"type":"boolean"},
 "officials":{"type":"array","maxItems":500,"items":{"$ref":"#/Official"}}}},
"Official":{"type":"object","required":["officialId"],"properties":{"officialId":{"$ref":"#/SenderId"},
 "wdsfMin":{"type":"string","minLength":1,"maxLength":32},"nationalId":{"$ref":"#/NationalId"}}},
"CompetitionOfficial":{"type":"object","required":["officialId","role"],"properties":{"officialId":{"$ref":"#/SenderId"},
 "role":{"$ref":"#/Code"},"letter":{"type":"string","minLength":1,"maxLength":3}}},
"Person":{"type":"object","properties":{"name":{"type":"string","maxLength":120},"wdsfMin":{"type":"string","minLength":1,"maxLength":32},
 "nationalId":{"$ref":"#/NationalId"}}},
"Entry":{"type":"object","required":["entryId","kind","displayName","status","persons"],"properties":{"entryId":{"$ref":"#/SenderId"},
 "startNumber":{"type":"integer","minimum":1},"kind":{"type":"string","enum":["couple","single","team"]},
 "displayName":{"type":"string","minLength":1,"maxLength":200},"club":{"type":"string","maxLength":200},"nation":{"$ref":"#/Nation"},
 "status":{"type":"string","enum":["registered","present","excused","no_show","withdrawn","disqualified"]},
 "persons":{"type":"array","minItems":1,"maxItems":60,"items":{"$ref":"#/Person"}}}},
"Competition":{"type":"object","required":["version","title","date","disciplines","entries"],"properties":{"version":{"$ref":"#/Version"},
 "title":{"type":"string","minLength":1,"maxLength":200},"date":{"type":"string","format":"date"},
 "disciplines":{"type":"array","minItems":1,"maxItems":10,"items":{"$ref":"#/Code"}},
 "entries":{"type":"array","maxItems":2000,"items":{"$ref":"#/Entry"}},
 "officials":{"type":"array","maxItems":100,"items":{"$ref":"#/CompetitionOfficial"}}}},
"RoundDance":{"type":"object","required":["code"],"properties":{"code":{"$ref":"#/Code"},"name":{"$ref":"#/LocalizedText"}}},
"Heat":{"type":"object","required":["number","entryIds"],"properties":{"dance":{"$ref":"#/Code"},"number":{"type":"integer","minimum":1},
 "floorId":{"$ref":"#/SenderId"},"entryIds":{"type":"array","minItems":1,"uniqueItems":true,"items":{"$ref":"#/SenderId"}}}},
"RoundCurrent":{"type":"object","required":["dance","heats"],"properties":{"dance":{"$ref":"#/Code"},
 "heats":{"type":"array","minItems":1,"uniqueItems":true,"items":{"type":"integer","minimum":1}}}},
"RoundEntry":{"type":"object","required":["entryId"],"properties":{"entryId":{"$ref":"#/SenderId"},
 "outcome":{"type":"string","enum":["advanced","redance","eliminated"]},"rank":{"type":"integer","minimum":1},
 "rankTo":{"type":"integer","minimum":1},"irm":{"$ref":"#/Irm"}}},
"Round":{"type":"object","required":["version","status","code","kind","sequence","dances","entries","heats"],"properties":{
 "version":{"$ref":"#/Version"},"status":{"type":"string","enum":["start_list","live","official"]},"code":{"$ref":"#/RoundCode"},
 "kind":{"$ref":"#/Code"},"sequence":{"type":"integer","minimum":1},"name":{"$ref":"#/LocalizedText"},
 "dances":{"type":"array","maxItems":30,"items":{"$ref":"#/RoundDance"}},"entries":{"type":"array","items":{"$ref":"#/RoundEntry"}},
 "heats":{"type":"array","items":{"$ref":"#/Heat"}},"current":{"$ref":"#/RoundCurrent"}}},
"ResultEntry":{"type":"object","required":["entryId"],"properties":{"entryId":{"$ref":"#/SenderId"},"rank":{"type":"integer","minimum":1},
 "rankTo":{"type":"integer","minimum":1},"irm":{"$ref":"#/Irm"},"score":{"type":"number"},"promotionPoints":{"type":"integer","minimum":0},
 "placement":{"type":"boolean"},"promoted":{"type":"boolean"},"promotedTo":{"type":"string","maxLength":40}}},
"Result":{"type":"object","required":["version","status","entries"],"properties":{"version":{"$ref":"#/Version"},
 "status":{"type":"string","enum":["live","official"]},"entries":{"type":"array","items":{"$ref":"#/ResultEntry"}}}},
"ScheduleItem":{"type":"object","required":["itemId","kind","state","plannedStart"],"properties":{"itemId":{"$ref":"#/SenderId"},
 "kind":{"$ref":"#/Code"},"state":{"type":"string","enum":["upcoming","running","finished"]},"floorId":{"$ref":"#/SenderId"},
 "competitionId":{"$ref":"#/SenderId"},"roundId":{"$ref":"#/SenderId"},"roundCode":{"$ref":"#/RoundCode"},
 "dances":{"type":"array","minItems":1,"items":{"$ref":"#/Code"}},"heats":{"type":"array","minItems":1,"items":{"type":"integer","minimum":1}},
 "officialIds":{"type":"array","minItems":1,"maxItems":500,"uniqueItems":true,"items":{"$ref":"#/SenderId"}},
 "plannedStart":{"type":"string","format":"date-time"},"expectedMinutes":{"type":"integer","minimum":0},
 "estimatedStart":{"type":"string","format":"date-time"},"actualStart":{"type":"string","format":"date-time"},
 "actualEnd":{"type":"string","format":"date-time"},"text":{"$ref":"#/LocalizedText"}}},
"Schedule":{"type":"object","required":["version","items"],"properties":{"version":{"$ref":"#/Version"},
 "items":{"type":"array","maxItems":5000,"items":{"$ref":"#/ScheduleItem"}}}}
})json";

bool passt(const QJsonValue &w, const QString &typ)
{
    return typ.isEmpty() || (typ == QLatin1String("string") && w.isString()) || (typ == QLatin1String("boolean") && w.isBool())
           || (typ == QLatin1String("array") && w.isArray()) || (typ == QLatin1String("object") && w.isObject())
           || (typ == QLatin1String("number") && w.isDouble())
           || (typ == QLatin1String("integer") && w.isDouble() && w.toDouble() == static_cast<double>(w.toInteger()));
}

} // namespace

HeatdrawSchema::HeatdrawSchema() : m_schemata(QJsonDocument::fromJson(kSchemata).object()) {}

QString HeatdrawSchema::pruefe(const QJsonValue &dokument, const QString &name) const
{
    if (!m_schemata.contains(name))
        return QStringLiteral("Schema fehlt: ") + name;
    return pruefe(dokument, m_schemata[name].toObject(), {});
}

QString HeatdrawSchema::pruefe(const QJsonValue &w, const QJsonObject &s, const QString &wo) const
{
    static const QSet<QString> bekannt{"$ref", "type", "enum", "pattern", "format", "minimum", "minLength", "maxLength", "minItems", "maxItems",
                                       "uniqueItems", "items", "required", "properties", "additionalProperties", "propertyNames", "minProperties",
                                       "description", "examples", "example", "x-known-values", "title"};
    for (const QString &k : s.keys())
        if (!bekannt.contains(k))
            return wo + QStringLiteral(": Prüfer kennt ") + k + QStringLiteral(" nicht");
    if (const QString r = s["$ref"].toString(); !r.isEmpty())
        return pruefe(w, m_schemata[r.section(u'/', -1)].toObject(), wo);
    const QString typ = s["type"].toString();
    if (!passt(w, typ))
        return wo + QStringLiteral(": kein ") + typ;
    if (s.contains("enum") && !s["enum"].toArray().contains(w))
        return wo + QStringLiteral(": Wert nicht vorgesehen");
    if (s.contains("minimum") && w.toDouble() < s["minimum"].toDouble())
        return wo + QStringLiteral(": zu klein");
    if (w.isString())
        return pruefeText(w.toString(), s, wo);
    if (w.isArray())
        return pruefeListe(w.toArray(), s, wo);
    return w.isObject() ? pruefeObjekt(w.toObject(), s, wo) : QString();
}

QString HeatdrawSchema::pruefeText(const QString &t, const QJsonObject &s, const QString &wo) const
{
    static const QRegularExpression abstand(QStringLiteral("T.*(Z|[+-]\\d\\d:\\d\\d)$"));
    if (t.size() < s["minLength"].toInt(0) || t.size() > s["maxLength"].toInt(1 << 30))
        return wo + QStringLiteral(": Länge");
    if (s.contains("pattern") && !QRegularExpression(s["pattern"].toString()).match(t).hasMatch())
        return wo + QStringLiteral(": Muster verletzt");
    const QString format = s["format"].toString();
    if (format == QLatin1String("date") && !QDate::fromString(t, Qt::ISODate).isValid())
        return wo + QStringLiteral(": kein Datum");
    if (format == QLatin1String("date-time") && !(QDateTime::fromString(t, Qt::ISODate).isValid() && abstand.match(t).hasMatch()))
        return wo + QStringLiteral(": keine Zeit mit Abstand");
    return {};
}

QString HeatdrawSchema::pruefeListe(const QJsonArray &a, const QJsonObject &s, const QString &wo) const
{
    if (a.size() < s["minItems"].toInt(0) || a.size() > s["maxItems"].toInt(1 << 30))
        return wo + QStringLiteral(": Anzahl");
    for (int i = 0; i < a.size(); ++i) {
        if (s["uniqueItems"].toBool())
            for (int j = 0; j < i; ++j)
                if (a[i] == a[j])
                    return wo + QStringLiteral(": doppelt");
        if (const QString e = pruefe(a[i], s["items"].toObject(), wo + u'/' + QString::number(i)); !e.isEmpty())
            return e;
    }
    return {};
}

QString HeatdrawSchema::pruefeObjekt(const QJsonObject &o, const QJsonObject &s, const QString &wo) const
{
    const QJsonObject felder = s["properties"].toObject();
    if (o.size() < s["minProperties"].toInt(0))
        return wo + QStringLiteral(": leer");
    for (const auto &x : s["required"].toArray())
        if (!o.contains(x.toString()))
            return wo + QStringLiteral(": fehlt ") + x.toString();
    for (auto it = o.begin(); it != o.end(); ++it) {
        const QString hier = wo + u'/' + it.key();
        if (s.contains("propertyNames"))
            if (const QString e = pruefe(it.key(), s["propertyNames"].toObject(), hier); !e.isEmpty())
                return e;
        if (!felder.contains(it.key()) && !s["additionalProperties"].isObject())
            return hier + QStringLiteral(": nicht im Schema");
        const QJsonObject x = felder.contains(it.key()) ? felder[it.key()].toObject() : s["additionalProperties"].toObject();
        if (const QString e = pruefe(it.value(), x, hier); !e.isEmpty())
            return e;
    }
    return {};
}

} // namespace tz

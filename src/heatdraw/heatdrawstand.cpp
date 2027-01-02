#include "heatdrawstand.h"

#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

namespace tz {

HeatdrawStand HeatdrawStand::lies(const QByteArray &json, const QString &eventId)
{
    HeatdrawStand s(eventId);
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    if (o["eventId"].toString() != eventId)
        return s;
    const QJsonObject dokumente = o["dokumente"].toObject();
    for (auto it = dokumente.begin(); it != dokumente.end(); ++it)
        if (const QJsonObject e = it.value().toObject(); e["version"].toInteger() > 0)
            s.m_eintraege[it.key()] = {e["version"].toInteger(), e["pruefsumme"].toString().toLatin1()};
    s.m_zuletzt = QDateTime::fromString(o["zuletzt"].toString(), Qt::ISODate);
    return s;
}

QByteArray HeatdrawStand::alsJson() const
{
    QJsonObject dokumente;
    for (auto it = m_eintraege.begin(); it != m_eintraege.end(); ++it)
        dokumente[it.key()] = QJsonObject{{"version", it->version}, {"pruefsumme", QString::fromLatin1(it->pruefsumme)}};
    QJsonObject o{{"eventId", m_eventId}, {"dokumente", dokumente}};
    if (m_zuletzt.isValid())
        o["zuletzt"] = m_zuletzt.toString(Qt::ISODate);
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

qint64 HeatdrawStand::fuehreFort(const QString &pfad, const QByteArray &pruefsumme)
{
    Eintrag &e = m_eintraege[pfad];
    if (e.pruefsumme != pruefsumme) {
        ++e.version;
        e.pruefsumme = pruefsumme;
    }
    return e.version;
}

void HeatdrawStand::hebeUeber(const QString &pfad, qint64 aktuelle)
{
    Eintrag &e = m_eintraege[pfad];
    e.version = std::max(e.version, aktuelle) + 1;
}

QStringList HeatdrawStand::veroeffentlicht() const
{
    QStringList l;
    for (auto it = m_eintraege.begin(); it != m_eintraege.end(); ++it)
        if (!it->pruefsumme.isEmpty())
            l << it.key();
    return l;
}

void HeatdrawStand::zurueckgezogen(const QString &pfad) { m_eintraege[pfad].pruefsumme.clear(); }

} // namespace tz

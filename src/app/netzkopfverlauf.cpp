#include "netzkopfverlauf.h"

#include "netzablage.h"
#include "netzteile.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace tz {

using namespace netzteile;

void Kopfverlauf::lade(const QString &veranstaltung, const QString &pfad)
{
    if (m_veranstaltung == veranstaltung)
        return;
    m_veranstaltung = veranstaltung;
    m_bereiche.clear();
    m_bereitstellung.clear();
    if (QFileInfo(pfad).lastModified().daysTo(QDateTime::currentDateTime()) > 7)
        return;
    const QJsonObject o = liesObjekt(pfad), bereiche = o.value(QStringLiteral("bereiche")).toObject();
    m_bereitstellung = o.value(QStringLiteral("bereitstellung")).toString();
    for (auto it = bereiche.begin(); it != bereiche.end(); ++it) {
        Empfangsverlauf::Empfangen e{it.value().toObject().value(QStringLiteral("stand")).toObject(), {}};
        for (const QJsonValue &w : it.value().toObject().value(QStringLiteral("verlauf")).toArray())
            e.verlauf << w.toString();
        m_bereiche.insert(it.key(), e);
    }
}

bool Kopfverlauf::schreibe(const QString &pfad, QString *fehler) const
{
    QJsonObject bereiche;
    for (auto it = m_bereiche.cbegin(); it != m_bereiche.cend(); ++it)
        if (!it->verlauf.isEmpty())
            bereiche.insert(it.key(), QJsonObject{{QStringLiteral("stand"), it->teil}, {QStringLiteral("verlauf"), QJsonArray::fromStringList(it->verlauf)}});
    if (bereiche.isEmpty()) { // noch nie geändert: nichts zu vergleichen
        QFile::remove(pfad);
        return true;
    }
    QDir().mkpath(QFileInfo(pfad).path());
    return schreibeGeschuetzt(pfad, kompakt(QJsonObject{{QStringLiteral("bereitstellung"), m_bereitstellung}, {QStringLiteral("bereiche"), bereiche}}), fehler);
}

void Kopfverlauf::merke(const Ausschnitt &a)
{
    Empfangsverlauf::Empfangen &e = m_bereiche[a.bereich];
    e.verlauf.append(kurzsumme(e.teil));
    e.teil = a.teil;
    if (e.verlauf.size() > 500)
        e.verlauf.removeFirst();
}

bool Kopfverlauf::vergleiche(const QString &bereitstellung, const QList<Ausschnitt> &heute, const Sichern &sichere)
{
    const bool gewechselt = !m_bereitstellung.isEmpty() && m_bereitstellung != bereitstellung;
    bool neu = m_bereitstellung != bereitstellung;
    for (const Ausschnitt &a : heute) {
        const auto e = m_bereiche.find(a.bereich);
        if (e == m_bereiche.end()) {
            m_bereiche.insert(a.bereich, {a.teil, {}});
            continue;
        }
        if (a.teil == e->teil)
            continue;
        neu = true;
        const qsizetype stelle = gewechselt ? e->verlauf.indexOf(kurzsumme(a.teil)) : -1;
        if (stelle < 0) {
            merke(a);
            continue;
        }
        if (!sichere(a.bereich, e->teil))
            continue;
        e->verlauf = e->verlauf.first(stelle);
        e->teil = a.teil;
    }
    m_bereitstellung = bereitstellung;
    return neu;
}

bool Kopfverlauf::merkeBestaetigt(const QString &veranstaltung, const QString &bereitstellung, const Ausschnitt &a)
{
    const auto e = m_bereiche.constFind(a.bereich);
    if (e == m_bereiche.cend() || m_veranstaltung != veranstaltung || m_bereitstellung != bereitstellung)
        return false;
    if (a.teil == e->teil || e->verlauf.contains(kurzsumme(a.teil)))
        return false;
    merke(a);
    return true;
}

void Kopfverlauf::vergiss()
{
    m_bereiche.clear();
    m_veranstaltung.clear();
}

} // namespace tz

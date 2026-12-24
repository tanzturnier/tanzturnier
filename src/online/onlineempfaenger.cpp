#include "onlineempfaenger.h"

#include <QDate>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>

namespace tz {

QString pruefeOnlinePlan(const QJsonObject &o)
{
    if (o["version"].toInt() != 1)
        return QStringLiteral("version unbekannt");
    if (o["veranstaltung"].toObject()["kennung"].toString().isEmpty())
        return QStringLiteral("veranstaltung.kennung fehlt");
    if (!o["bloecke"].isArray())
        return QStringLiteral("bloecke fehlt");
    QSet<QString> kennungen;
    for (const auto &w : o["bloecke"].toArray()) {
        const QJsonObject b = w.toObject();
        const QString k = b["kennung"].toString();
        if (k.isEmpty() || kennungen.contains(k))
            return QStringLiteral("kennung fehlt oder doppelt: %1").arg(k);
        kennungen.insert(k);
        if (!QDate::fromString(b["tag"].toString(), Qt::ISODate).isValid())
            return QStringLiteral("Block %1: tag ungültig").arg(k);
        if (b["text"].toString().isEmpty() || b["dauer"].toInt(-1) < 0)
            return QStringLiteral("Block %1: text oder dauer fehlt").arg(k);
        if (!QStringList{"kommt", "laeuft", "beendet"}.contains(b["stand"].toString()))
            return QStringLiteral("Block %1: stand unbekannt").arg(k);
        for (const char *f : {"geplant", "nichtVor", "istBeginn", "istEnde"})
            if (b.contains(QLatin1String(f))) {
                const QDateTime d = QDateTime::fromString(b[QLatin1String(f)].toString(), Qt::ISODate);
                if (!d.isValid() || d.timeSpec() == Qt::LocalTime)
                    return QStringLiteral("Block %1: %2 ohne gültige Zeit mit Zeitzone").arg(k, QLatin1String(f));
            }
    }
    return {};
}

OnlineEmpfaenger::OnlineEmpfaenger(const QByteArray &schluessel, const QString &veranstaltung) : m_schluessel(schluessel)
{
    using Status = HttpStatus;
    const auto fehler = [](Status s, const QString &t) { return HttpAntwort(QJsonObject{{"fehler", t}}, s); };
    const QString pfad = QStringLiteral("/api/turnierprogramm/zeitplan");
    const auto abweisen = [this](const HttpAnfrage &a) {
        ++anfragen;
        return antworteMit > 0 ? antworteMit : a.value("Authorization") != "Bearer " + m_schluessel ? 401 : 0;
    };
    m_http.route(pfad, HttpMethode::Get, [=](const HttpAnfrage &a) {
        if (const int s = abweisen(a))
            return fehler(static_cast<Status>(s), QStringLiteral("abgewiesen"));
        return HttpAntwort(QJsonObject{{"veranstaltung", veranstaltung}});
    });
    m_http.route(pfad, HttpMethode::Put, [=, this](const HttpAnfrage &a) {
        if (const int s = abweisen(a))
            return fehler(static_cast<Status>(s), QStringLiteral("abgewiesen"));
        const QJsonObject o = QJsonDocument::fromJson(a.body()).object();
        if (const QString g = pruefeOnlinePlan(o); !g.isEmpty())
            return fehler(Status::UnprocessableEntity, g);
        stand = o;
        ++angenommen;
        if (neuerStand)
            neuerStand();
        return HttpAntwort(Status::NoContent);
    });
}

bool OnlineEmpfaenger::starte(quint16 port)
{
    return m_http.oeffne(QHostAddress::LocalHost, port);
}

} // namespace tz

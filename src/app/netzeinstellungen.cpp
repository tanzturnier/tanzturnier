#include "netzeinstellungen.h"

#include <QDir>
#include <QFile>
#include <QHostInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

namespace tz {

namespace {

QJsonObject hashAlsJson(const QHash<QString, QString> &h)
{
    QJsonObject o;
    for (auto it = h.constBegin(); it != h.constEnd(); ++it)
        o.insert(it.key(), it.value());
    return o;
}

QHash<QString, QString> hashAusJson(const QJsonObject &o)
{
    QHash<QString, QString> h;
    for (auto it = o.constBegin(); it != o.constEnd(); ++it)
        h.insert(it.key(), it.value().toString());
    return h;
}

} // namespace

QString Netzeinstellungen::standardOrdner()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

Netzeinstellungen Netzeinstellungen::laden(const QString &ordner)
{
    Netzeinstellungen e;
    e.datenOrdner = ordner;
    QFile f(QDir(ordner).filePath(QStringLiteral("netz.json")));
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        e.rechnerKennung = o.value(QStringLiteral("rechnerKennung")).toString();
        e.rechnerName = o.value(QStringLiteral("rechnerName")).toString();
        if (const int p = o.value(QStringLiteral("ankuendigungsPort")).toInt(); p > 0 && p < 65536)
            e.ankuendigungsPort = static_cast<quint16>(p);
        if (const int p = o.value(QStringLiteral("dienstPort")).toInt(); p > 0 && p < 65536)
            e.dienstPort = static_cast<quint16>(p);
        e.angeheftet = hashAusJson(o.value(QStringLiteral("angeheftet")).toObject());
        e.kopplungscodes = hashAusJson(o.value(QStringLiteral("kopplungscodes")).toObject());
        const QJsonObject a = o.value(QStringLiteral("amtszeiten")).toObject();
        for (auto it = a.constBegin(); it != a.constEnd(); ++it)
            e.amtszeiten.insert(it.key(), static_cast<quint64>(it.value().toDouble()));
        const QJsonObject l = o.value(QStringLiteral("letzteKopplung")).toObject();
        e.letzteVeranstaltung = l.value(QStringLiteral("veranstaltung")).toString();
        e.letzteVeranstaltungName = l.value(QStringLiteral("name")).toString();
        e.letzteAdresse = l.value(QStringLiteral("adresse")).toString();
        e.letzterPort = static_cast<quint16>(l.value(QStringLiteral("port")).toInt());
        e.vonSelbstBereitstellen = o.value(QStringLiteral("vonSelbstBereitstellen")).toBool(true);
        e.kopplungscodeVerlangen = o.value(QStringLiteral("kopplungscodeVerlangen")).toBool(false);
        const QJsonObject tr = o.value(QStringLiteral("turnierRechner")).toObject();
        for (auto it = tr.constBegin(); it != tr.constEnd(); ++it)
            for (const QJsonValue &w : it.value().toArray())
                e.turnierRechner[it.key()] << w.toString();
        const QJsonObject sp = o.value(QStringLiteral("turniersperren")).toObject();
        for (auto it = sp.constBegin(); it != sp.constEnd(); ++it)
            e.turniersperren.insert(it.key(), it.value().toObject());
    }
    if (e.rechnerKennung.isEmpty())
        e.rechnerKennung = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (e.rechnerName.trimmed().isEmpty()) {
        QString n = QHostInfo::localHostName();
        if (n.endsWith(QLatin1String(".local")))
            n.chop(6);
        e.rechnerName = n.isEmpty() ? QStringLiteral("Rechner") : n;
    }
    return e;
}

bool Netzeinstellungen::speichern(QString *fehler) const
{
    if (!QDir().mkpath(datenOrdner)) {
        if (fehler)
            *fehler = QStringLiteral("Ordner %1 lässt sich nicht anlegen").arg(datenOrdner);
        return false;
    }
    const QString pfad = QDir(datenOrdner).filePath(QStringLiteral("netz.json"));
    // Vorhandene Werte (z. B. Ports, Name) bleiben, wenn sie nur für diesen
    // Lauf über Programmschalter überschrieben sind.
    QJsonObject o;
    {
        QFile alt(pfad);
        if (alt.open(QIODevice::ReadOnly))
            o = QJsonDocument::fromJson(alt.readAll()).object();
    }
    o[QStringLiteral("format")] = 1;
    o[QStringLiteral("rechnerKennung")] = neueKennung.isEmpty() ? rechnerKennung : neueKennung;
    if (!o.contains(QStringLiteral("rechnerName")))
        o[QStringLiteral("rechnerName")] = rechnerName;
    o[QStringLiteral("angeheftet")] = hashAlsJson(angeheftet);
    o[QStringLiteral("kopplungscodes")] = hashAlsJson(kopplungscodes);
    o[QStringLiteral("vonSelbstBereitstellen")] = vonSelbstBereitstellen;
    o[QStringLiteral("kopplungscodeVerlangen")] = kopplungscodeVerlangen;
    QJsonObject rechner, sperren;
    for (auto it = turnierRechner.constBegin(); it != turnierRechner.constEnd(); ++it)
        rechner.insert(it.key(), QJsonArray::fromStringList(it.value()));
    for (auto it = turniersperren.constBegin(); it != turniersperren.constEnd(); ++it)
        sperren.insert(it.key(), it.value());
    o[QStringLiteral("turnierRechner")] = rechner;
    o[QStringLiteral("turniersperren")] = sperren;
    QJsonObject a;
    for (auto it = amtszeiten.constBegin(); it != amtszeiten.constEnd(); ++it)
        a.insert(it.key(), static_cast<double>(it.value()));
    o[QStringLiteral("amtszeiten")] = a;
    o[QStringLiteral("letzteKopplung")] = QJsonObject{{QStringLiteral("veranstaltung"), letzteVeranstaltung},
                                                      {QStringLiteral("name"), letzteVeranstaltungName},
                                                      {QStringLiteral("adresse"), letzteAdresse},
                                                      {QStringLiteral("port"), letzterPort}};
    QSaveFile f(pfad);
    if (!f.open(QIODevice::WriteOnly)) {
        if (fehler)
            *fehler = f.errorString();
        return false;
    }
    f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (fehler)
            *fehler = f.errorString();
        return false;
    }
    // Enthält am Hauptrechner Kopplungscodes: nur für den Eigentümer.
    QFile::setPermissions(pfad, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return true;
}

Netzeinstellungen Netzeinstellungen::ausArgumenten(const QStringList &argumente)
{
    auto wert = [&argumente](const char *name) -> QString {
        const qsizetype i = argumente.indexOf(QString::fromLatin1(name));
        return i >= 0 && i + 1 < argumente.size() ? argumente.at(i + 1) : QString();
    };
    QString ordner = wert("--netz-datenordner");
    if (ordner.isEmpty())
        ordner = standardOrdner();
    Netzeinstellungen e = laden(ordner);
    if (const int p = wert("--netz-port-ankuendigung").toInt(); p > 0 && p < 65536)
        e.ankuendigungsPort = static_cast<quint16>(p);
    if (const int p = wert("--netz-port-dienst").toInt(); p > 0 && p < 65536)
        e.dienstPort = static_cast<quint16>(p);
    if (const QString n = wert("--netz-rechnername"); !n.isEmpty())
        e.rechnerName = n;
    return e;
}

} // namespace tz

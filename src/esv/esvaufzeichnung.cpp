#include "esvaufzeichnung.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace tz {

namespace {
const QString kZeitmuster = QStringLiteral("yyyy-MM-dd_HHmmss-zzz");
}

QString esvAntwortOrdner()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/esv/antworten");
}

bool esvAntwortAufzeichenbar(const QString &pfad, int httpCode)
{
    if (httpCode <= 0) // keine Antwort
        return false;
    const bool gesamtliste = pfad == QLatin1String("/funktionaere") || pfad.startsWith(QLatin1String("/funktionaere/"))
                             || pfad.startsWith(QLatin1String("/startliste/wettbewerbsart/"));
    return !gesamtliste || httpCode >= 400;
}

QString esvAntwortDateiname(const QString &pfad, int httpCode, const QByteArray &inhalt, const QDateTime &zeit)
{
    static const QRegularExpression fremd(QStringLiteral("[^A-Za-z0-9]+"));
    QString name = pfad;
    name.replace(fremd, QStringLiteral("-"));
    name = name.mid(name.startsWith(QLatin1Char('-')) ? 1 : 0, 80);
    const QByteArray anfang = inhalt.left(64).trimmed();
    const bool json = anfang.startsWith('{') || anfang.startsWith('[');
    return QStringLiteral("%1_%2_%3.%4").arg(zeit.toLocalTime().toString(kZeitmuster), name).arg(httpCode).arg(json ? QStringLiteral("json") : QStringLiteral("txt"));
}

bool schreibeEsvAntwort(const QString &ordner, const QString &pfad, int httpCode, const QByteArray &inhalt, const QDateTime &zeit)
{
    if (ordner.isEmpty() || !esvAntwortAufzeichenbar(pfad, httpCode) || !QDir().mkpath(ordner))
        return false;
    QFile::setPermissions(ordner, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    loescheAbgelaufeneEsvAntworten(ordner, zeit);
    QSaveFile f(QDir(ordner).filePath(esvAntwortDateiname(pfad, httpCode, inhalt, zeit)));
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return f.write(inhalt) == inhalt.size() && f.commit();
}

int loescheAbgelaufeneEsvAntworten(const QString &ordner, const QDateTime &jetzt)
{
    // Nur eigene Dateien; der Zeitpunkt steht im Namen, damit Öffnen und Speichern die Frist nicht verlängert.
    static const QRegularExpression eigene(QStringLiteral(R"(^(\d{4}-\d{2}-\d{2}_\d{6}-\d{3})_[A-Za-z0-9-]*_\d{3}\.(json|txt)$)"));
    int geloescht = 0;
    if (ordner.isEmpty())
        return 0;
    const QDir d(ordner);
    for (const QString &name : d.entryList(QDir::Files | QDir::Hidden)) {
        const auto m = eigene.match(name);
        const QDateTime zeit = m.hasMatch() ? QDateTime::fromString(m.captured(1), kZeitmuster) : QDateTime();
        // Aus der Zukunft: Uhr verstellt; die Datei liefe sonst nie ab.
        if (zeit.isValid() && (zeit.addDays(kEsvAntwortTage) <= jetzt || zeit > jetzt.addDays(1)))
            geloescht += QFile::remove(d.filePath(name));
    }
    return geloescht;
}

} // namespace tz

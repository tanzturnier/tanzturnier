#include "antwortaufzeichnung.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QStandardPaths>

namespace tz {

namespace {
const QString kZeitmuster = QStringLiteral("yyyy-MM-dd_HHmmss-zzz");
}

QString antwortOrdner(const QString &schnittstelle)
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QLatin1Char('/') + schnittstelle + QStringLiteral("/antworten");
}

QString antwortDateiname(const QString &was, int httpCode, const QByteArray &inhalt, const QDateTime &zeit)
{
    static const QRegularExpression fremd(QStringLiteral("[^A-Za-z0-9]+"));
    QString name = was;
    name.replace(fremd, QStringLiteral("-"));
    name = name.mid(name.startsWith(QLatin1Char('-')) ? 1 : 0, 80);
    const QByteArray anfang = inhalt.left(64).trimmed();
    const bool json = anfang.startsWith('{') || anfang.startsWith('[');
    return QStringLiteral("%1_%2_%3.%4").arg(zeit.toLocalTime().toString(kZeitmuster), name).arg(httpCode).arg(json ? QStringLiteral("json") : QStringLiteral("txt"));
}

bool schreibeAntwort(const QString &ordner, const QString &was, int httpCode, const QByteArray &inhalt, const QDateTime &zeit)
{
    if (ordner.isEmpty() || !QDir().mkpath(ordner))
        return false;
    QFile::setPermissions(ordner, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    static QHash<QString, QDateTime> geraeumt;
    if (const QDateTime zuletzt = geraeumt.value(ordner); !zuletzt.isValid() || zeit < zuletzt || zuletzt.secsTo(zeit) >= 3600) {
        loescheAbgelaufeneAntworten(ordner, zeit);
        geraeumt.insert(ordner, zeit);
    }
    // Zwei Antworten in derselben Millisekunde: die zweite rückt weiter.
    for (int ms = 0; ms < 1000; ++ms) {
        QFile f(QDir(ordner).filePath(antwortDateiname(was, httpCode, inhalt, zeit.addMSecs(ms))));
        if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly, QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
            if (f.exists())
                continue;
            return false;
        }
        const bool ok = f.write(inhalt) == inhalt.size() && f.flush();
        f.close();
        if (!ok)
            f.remove(); // Datenträger voll: keine halbe Antwort
        return ok;
    }
    return false;
}

int loescheAbgelaufeneAntworten(const QString &ordner, const QDateTime &jetzt)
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
        if (zeit.isValid() && (zeit.addDays(kAntwortTage) <= jetzt || zeit > jetzt.addDays(1)))
            geloescht += QFile::remove(d.filePath(name));
    }
    return geloescht;
}

void verdeckeGeheimnis(QByteArray &inhalt, const QString &geheim)
{
    if (geheim.isEmpty())
        return;
    const auto prozent = [](const QByteArray &bytes) {
        QString t;
        for (const char c : bytes)
            t += QStringLiteral("%%1").arg(static_cast<uchar>(c), 2, 16, QLatin1Char('0'));
        return t;
    };
    // Gesucht wird in den Bytes (Latin-1 hin und zurück ist verlustfrei), der übrige Wortlaut bleibt unberührt.
    QString muster;
    for (const char32_t c : geheim.toUcs4()) {
        const QByteArray bytes = QString::fromUcs4(&c, 1).toUtf8();
        const QString roh = QRegularExpression::escape(QString::fromLatin1(bytes));
        if (c < 0x80 && QChar(static_cast<char16_t>(c)).isLetterOrNumber())
            muster += roh;
        else
            muster += QStringLiteral("(?:\\\\?%1|(?i:\\\\u%2|%3))").arg(roh, QString::number(c, 16).rightJustified(4, QLatin1Char('0')), prozent(bytes));
    }
    inhalt = QString::fromLatin1(inhalt).replace(QRegularExpression(muster), QStringLiteral("***")).toLatin1();
}

} // namespace tz

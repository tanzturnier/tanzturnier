#include "assistent/ort.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace tz::assistent {

namespace {

constexpr int kHaltGiltS = 600;
QString haltdatei() { return ordner() + QStringLiteral("/halt"); }

} // namespace

QString ordner()
{
    QString o = qEnvironmentVariable("TANZTURNIER_ASSISTENT_ORT");
    if (o.isEmpty()) {
#if defined(Q_OS_WIN)
        o = QDir::homePath() + QStringLiteral("/AppData/Local/Tanzturnier/Assistent");
#elif defined(Q_OS_MACOS)
        o = QDir::homePath() + QStringLiteral("/Library/Caches/Tanzturnier-Assistent");
#else
        o = QDir::homePath() + QStringLiteral("/.cache/tanzturnier-assistent");
#endif
    }
    if (!QFileInfo::exists(o))
        QDir().mkpath(o);
#ifndef Q_OS_WIN
    QFile::setPermissions(o, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
#endif
    return o;
}

QString sockelname()
{
#ifdef Q_OS_WIN
    // Pipes haben einen Namensraum für alle Konten; der Heimordner macht den Namen eigen.
    return QStringLiteral("tanzturnier-assistent-")
        + QString::fromLatin1(QCryptographicHash::hash(ordner().toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
#else
    return ordner() + QStringLiteral("/sockel");
#endif
}

void halteBrueckenAn()
{
    QFile f(haltdatei());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write("Update\n");
}

bool brueckenAngehalten()
{
    const QFileInfo f(haltdatei());
    return f.exists() && f.lastModified().secsTo(QDateTime::currentDateTime()) < kHaltGiltS;
}

void gibBrueckenFrei() { QFile::remove(haltdatei()); }

} // namespace tz::assistent

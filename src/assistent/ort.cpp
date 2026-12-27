#include "assistent/ort.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUuid>

namespace tz::assistent {

namespace {

constexpr int kHaltGiltS = 600;
QString haltdatei() { return ordner() + QStringLiteral("/halt"); }

} // namespace

QString standardordner()
{
#if defined(Q_OS_WIN)
    return QDir::homePath() + QStringLiteral("/AppData/Local/Tanzturnier/Assistent");
#elif defined(Q_OS_MACOS)
    return QDir::homePath() + QStringLiteral("/Library/Caches/Tanzturnier-Assistent");
#else
    return QDir::homePath() + QStringLiteral("/.cache/tanzturnier-assistent");
#endif
}

QString ordner()
{
    const QString test = qEnvironmentVariable("TANZTURNIER_ASSISTENT_ORT");
    const QString o = test.isEmpty() ? standardordner() : test;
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
    // Pipes haben einen Namensraum für alle Konten. Ein zufälliger Name, den nur dieses Konto lesen
    // kann: Sonst könnte ein anderes die Pipe zuerst anlegen und sich als Tanzturnier ausgeben.
    QFile f(ordner() + QStringLiteral("/pipe"));
    const auto lies = [&f] {
        const QString n = f.open(QIODevice::ReadOnly) ? QString::fromLatin1(f.read(64)).trimmed() : QString();
        f.close();
        return n;
    };
    QString n = lies();
    if (n.size() < 32) {
        f.remove();
        if (f.open(QIODevice::WriteOnly | QIODevice::NewOnly))
            f.write(QUuid::createUuid().toString(QUuid::Id128).toLatin1());
        f.close();
        n = lies(); // auch wenn ein zweiter Prozess schneller war
    }
    return QStringLiteral("tanzturnier-assistent-") + n;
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

#include "assistenteinrichtung.h"

#include "assistent/bruecke.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace tz::einrichtung {

namespace {

const QString kName = QStringLiteral("tanzturnier");
const QString kServer = QStringLiteral("mcpServers");

QJsonObject server(const QString &programm)
{
    return {{"command", QDir::toNativeSeparators(programm)}, {"args", QJsonArray{QLatin1String(assistent::kSchalter)}}};
}

// false = da, aber kein lesbares JSON-Objekt.
bool lies(const QString &datei, QJsonObject &o, QByteArray *roh = nullptr)
{
    o = {};
    QFile f(datei);
    if (!f.exists())
        return true;
    if (!f.open(QIODevice::ReadOnly))
        return false;
    QByteArray b = f.readAll();
    if (roh)
        *roh = b;
    if (b.startsWith("\xEF\xBB\xBF"))
        b.remove(0, 3);
    if (b.trimmed().isEmpty())
        return true;
    QJsonParseError e;
    const QJsonDocument d = QJsonDocument::fromJson(b, &e);
    if (e.error != QJsonParseError::NoError || !d.isObject() || (d.object().contains(kServer) && !d.object().value(kServer).isObject()))
        return false;
    o = d.object();
    return true;
}

bool schreibe(const QString &datei, const QJsonObject &o, const QByteArray &vorher, QString *kopie, QString *fehler)
{
    const auto nein = [fehler](const QString &grund) {
        if (fehler)
            *fehler = grund;
        return false;
    };
    if (kopie)
        kopie->clear();
    if (!vorher.isEmpty()) {
        // Die älteste Kopie bleibt: Sie zeigt den Stand vor Tanzturnier.
        QString k = datei + QStringLiteral(".vor-tanzturnier");
        if (QFile::exists(k))
            k = datei + QStringLiteral(".vorher");
        QSaveFile s(k);
        // Dort können Schlüssel anderer Programme stehen: Rechte vor dem ersten Zeichen.
        if (!s.open(QIODevice::WriteOnly) || !s.setPermissions(QFile::permissions(datei)) || s.write(vorher) != vorher.size() || !s.commit())
            return nein(QCoreApplication::translate("Einrichtung", "Die Einstellungsdatei von Claude ließ sich nicht sichern: %1").arg(s.errorString()));
        if (kopie)
            *kopie = k;
    }
    QSaveFile s(datei);
    s.setDirectWriteFallback(false);
    if (!s.open(QIODevice::WriteOnly) || s.write(QJsonDocument(o).toJson()) < 0 || !s.commit())
        return nein(QCoreApplication::translate("Einrichtung", "Die Einstellungsdatei von Claude ließ sich nicht schreiben: %1").arg(s.errorString()));
    return true;
}

} // namespace

Programmort programmort()
{
    Programmort o{QCoreApplication::applicationFilePath(), {}};
#ifdef Q_OS_LINUX
    if (const QString a = qEnvironmentVariable("APPIMAGE"); !a.isEmpty()) {
        o.pfad = a;
        if (a.contains(QLatin1String("/Downloads/")) || a.startsWith(QDir::tempPath()))
            o.hinweis = QCoreApplication::translate("Einrichtung", "Tanzturnier liegt noch im Ordner „Downloads“. Verschieben Sie die Datei zuerst an einen festen Ort, sonst findet das KI-Programm sie später nicht mehr.");
    }
#endif
#ifdef Q_OS_MACOS
    if (o.pfad.startsWith(QLatin1String("/Volumes/")) || o.pfad.contains(QLatin1String("/AppTranslocation/")) || o.pfad.contains(QLatin1String("/Downloads/")))
        o.hinweis = QCoreApplication::translate("Einrichtung", "Tanzturnier liegt noch nicht im Ordner „Programme“. Verschieben Sie es zuerst dorthin und starten Sie es neu, sonst findet das KI-Programm es später nicht mehr.");
#endif
    return o;
}

QStringList claudeDateien()
{
    const QString name = QStringLiteral("/claude_desktop_config.json");
    if (qEnvironmentVariableIsSet("TANZTURNIER_ASSISTENT_CLAUDE")) {
        const QString o = qEnvironmentVariable("TANZTURNIER_ASSISTENT_CLAUDE");
        return QDir(o).exists() ? QStringList{o + name} : QStringList();
    }
    QStringList ordner;
#if defined(Q_OS_MACOS)
    ordner << QDir::homePath() + QStringLiteral("/Library/Application Support/Claude");
#elif defined(Q_OS_WIN)
    ordner << QDir::fromNativeSeparators(qEnvironmentVariable("APPDATA")) + QStringLiteral("/Claude");
    // Als Store-Paket installiert sieht Claude statt %APPDATA% einen eigenen Ordner.
    const QDir pakete(QDir::fromNativeSeparators(qEnvironmentVariable("LOCALAPPDATA")) + QStringLiteral("/Packages"));
    for (const QString &p : pakete.entryList({QStringLiteral("Claude_*")}, QDir::Dirs))
        ordner << pakete.filePath(p) + QStringLiteral("/LocalCache/Roaming/Claude");
#else
    ordner << QDir::homePath() + QStringLiteral("/.config/Claude");
#endif
    QStringList da;
    for (const QString &o : std::as_const(ordner))
        if (QDir(o).exists())
            da << o + name;
    return da;
}

Eintrag eintrag(const QString &datei, const QString &programm)
{
    QJsonObject o;
    if (!lies(datei, o))
        return Eintrag::Unlesbar;
    const QJsonValue e = o.value(kServer).toObject().value(kName);
    if (!e.isObject())
        return Eintrag::Fehlt;
    return e.toObject().value(QStringLiteral("command")) == server(programm).value(QStringLiteral("command")) ? Eintrag::Vorhanden : Eintrag::AndererOrt;
}

bool trageEin(const QString &datei, const QString &programm, QString *kopie, QString *fehler)
{
    QJsonObject o;
    QByteArray roh;
    if (!lies(datei, o, &roh)) {
        if (fehler)
            *fehler = QCoreApplication::translate("Einrichtung", "Die Einstellungsdatei von Claude ist nicht lesbar und wurde nicht verändert:\n%1").arg(QDir::toNativeSeparators(datei));
        return false;
    }
    QJsonObject s = o.value(kServer).toObject();
    s[kName] = server(programm);
    o[kServer] = s;
    return schreibe(datei, o, roh, kopie, fehler);
}

bool entferne(const QString &datei, QString *fehler)
{
    QJsonObject o;
    QByteArray roh;
    if (!lies(datei, o, &roh)) {
        if (fehler)
            *fehler = QCoreApplication::translate("Einrichtung", "Die Einstellungsdatei von Claude ist nicht lesbar und wurde nicht verändert:\n%1").arg(QDir::toNativeSeparators(datei));
        return false;
    }
    QJsonObject s = o.value(kServer).toObject();
    if (!s.contains(kName))
        return true;
    s.remove(kName);
    o[kServer] = s;
    if (!schreibe(datei, o, roh, nullptr, fehler))
        return false;
    // Ohne Eintrag braucht es die Kopien nicht mehr; sie enthielten Schlüssel anderer Programme.
    QFile::remove(datei + QStringLiteral(".vor-tanzturnier"));
    QFile::remove(datei + QStringLiteral(".vorher"));
    return true;
}

QString eintragstext(const QString &programm)
{
    return QString::fromUtf8(QJsonDocument(QJsonObject{{kServer, QJsonObject{{kName, server(programm)}}}}).toJson()).trimmed();
}

QString claudeCodeBefehl(const QString &programm)
{
    QString p = QDir::toNativeSeparators(programm);
#ifdef Q_OS_WIN
    p = QLatin1Char('"') + p + QLatin1Char('"');
#else
    p = QLatin1Char('\'') + p.replace(QLatin1Char('\''), QLatin1String("'\\''")) + QLatin1Char('\'');
#endif
    return QStringLiteral("claude mcp add --scope user %1 -- %2 %3").arg(kName, p, QLatin1String(assistent::kSchalter));
}

} // namespace tz::einrichtung

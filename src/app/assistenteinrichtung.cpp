#include "assistenteinrichtung.h"

#include "assistent/bruecke.h"
#include "assistent/tomleintrag.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <filesystem>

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

// `ziel` weicht nur bei einer Verknüpfung von `datei` ab. Die Kopie liegt neben der Verknüpfung.
bool schreibe(const QString &datei, const QString &ziel, const QByteArray &neu, const QByteArray &vorher, bool sichern, const QString &wem, QString *kopie, QString *fehler)
{
    const auto nein = [fehler](const QString &grund) {
        if (fehler)
            *fehler = grund;
        return false;
    };
    if (kopie)
        kopie->clear();
    if (sichern) {
        // Die älteste Kopie bleibt: Sie zeigt den Stand vor Tanzturnier.
        QString k = datei + QStringLiteral(".vor-tanzturnier");
        if (QFile::exists(k))
            k = datei + QStringLiteral(".vorher");
        QSaveFile s(k);
        // Dort können Schlüssel anderer Programme stehen: Rechte vor dem ersten Zeichen.
        if (!s.open(QIODevice::WriteOnly) || !s.setPermissions(QFile::permissions(datei)) || s.write(vorher) != vorher.size() || !s.commit())
            return nein(QCoreApplication::translate("Einrichtung", "Die Einstellungsdatei von %1 ließ sich nicht sichern: %2").arg(wem, s.errorString()));
        if (kopie)
            *kopie = k;
    }
    QSaveFile s(ziel);
    s.setDirectWriteFallback(false);
    if (!s.open(QIODevice::WriteOnly) || s.write(neu) != neu.size() || !s.commit())
        return nein(QCoreApplication::translate("Einrichtung", "Die Einstellungsdatei von %1 ließ sich nicht schreiben: %2").arg(wem, s.errorString()));
    return true;
}

// Ohne Eintrag braucht es die Kopien nicht mehr; sie enthielten Schlüssel anderer Programme.
void loescheKopien(const QString &datei)
{
    QFile::remove(datei + QStringLiteral(".vor-tanzturnier"));
    QFile::remove(datei + QStringLiteral(".vorher"));
}

struct Tomldatei {
    bool da = false, lesbar = false;
    QString ziel; // hinter einer Verknüpfung die echte Datei
    QByteArray inhalt;
};

Tomldatei liesToml(const QString &datei)
{
    Tomldatei t;
    const QFileInfo i(datei);
    t.ziel = datei;
    if (i.isSymLink()) {
        t.da = true;
        t.ziel = i.canonicalFilePath(); // leer, wenn sie ins Leere zeigt
    } else if (!i.exists()) {
        t.lesbar = true;
        return t;
    }
    t.da = true;
    QFile f(t.ziel);
    if (t.ziel.isEmpty() || !QFileInfo(t.ziel).isFile() || !f.open(QIODevice::ReadOnly))
        return t;
    t.inhalt = f.readAll();
    t.lesbar = f.error() == QFileDevice::NoError;
    return t;
}

// Warum sich die Datei nicht ändern lässt, leer = geht. Vor der Kopie zu fragen: Dann bleibt der Ordner, wie er war.
QString hindernis(const Tomldatei &t, const QString &datei)
{
    const QString name = QDir::toNativeSeparators(datei);
    if (!t.lesbar)
        return QCoreApplication::translate("Einrichtung", "Die Einstellungsdatei von ChatGPT ist nicht lesbar und wurde nicht verändert:\n%1").arg(name);
    if (!QFileInfo(QFileInfo(datei).path()).isDir())
        return QCoreApplication::translate("Einrichtung", "Den Ordner für die Einstellungen von ChatGPT gibt es nicht. Installieren Sie die ChatGPT-App und starten Sie sie einmal:\n%1").arg(name);
    if (!t.da)
        return {};
    if (!QFileInfo(t.ziel).isWritable() || !(QFile::permissions(t.ziel) & QFileDevice::WriteOwner))
        return QCoreApplication::translate("Einrichtung", "Die Einstellungsdatei von ChatGPT ist schreibgeschützt und wurde nicht verändert. Heben Sie den Schreibschutz auf und versuchen Sie es noch einmal:\n%1").arg(name);
    // Das Ersetzen einer Datei mit zweitem Namen trennte beide, und der andere bliebe alt.
    std::error_code e;
    if (const auto namen = std::filesystem::hard_link_count(QFileInfo(t.ziel).filesystemAbsoluteFilePath(), e); !e && namen > 1)
        return QCoreApplication::translate("Einrichtung", "Die Einstellungsdatei von ChatGPT ist mit einer zweiten Datei fest verknüpft. Tanzturnier hat sie deshalb nicht verändert:\n%1").arg(name);
    return {};
}

QString unsicher(const Tomldatei &t, const QString &datei, const QString &programm)
{
    const QString name = QDir::toNativeSeparators(datei);
    return assistent::tomlStand(t.inhalt, programm) == assistent::Tomlstand::Unlesbar
        ? QCoreApplication::translate("Einrichtung", "Die Einstellungsdatei von ChatGPT enthält einen Schreibfehler und wurde nicht verändert. Lassen Sie sie von jemandem prüfen, der sich damit auskennt:\n%1").arg(name)
        : QCoreApplication::translate("Einrichtung", "Die Einstellungsdatei von ChatGPT ist so geschrieben, dass Tanzturnier sie nicht sicher ändern kann. Sie wurde nicht verändert:\n%1").arg(name);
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
    return schreibe(datei, datei, QJsonDocument(o).toJson(), roh, !roh.isEmpty(), QStringLiteral("Claude"), kopie, fehler);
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
    if (!schreibe(datei, datei, QJsonDocument(o).toJson(), roh, !roh.isEmpty(), QStringLiteral("Claude"), nullptr, fehler))
        return false;
    loescheKopien(datei);
    return true;
}

QStringList chatgptDateien()
{
    const QString name = QStringLiteral("/config.toml");
    if (qEnvironmentVariableIsSet("TANZTURNIER_ASSISTENT_CHATGPT")) {
        const QString o = qEnvironmentVariable("TANZTURNIER_ASSISTENT_CHATGPT");
        return QDir(o).exists() ? QStringList{o + name} : QStringList();
    }
    // Die Anleitung von OpenAI nennt CODEX_HOME für das Terminalprogramm und die Erweiterungen, für die
    // App unter Windows aber fest %USERPROFILE%\.codex. Deshalb beide, falls beide da sind.
    QStringList ordner{QDir::homePath() + QStringLiteral("/.codex")};
    if (const QString o = qEnvironmentVariable("CODEX_HOME"); !o.isEmpty() && QDir(o).isAbsolute())
        ordner.prepend(QDir::cleanPath(QDir::fromNativeSeparators(o)));
    QStringList da, echt;
    for (const QString &o : std::as_const(ordner)) {
        const QString e = QFileInfo(o).canonicalFilePath();
        if (!QDir(o).exists() || echt.contains(e))
            continue;
        echt << e;
        da << o + name;
    }
    return da;
}

Eintrag chatgptEintrag(const QString &datei, const QString &programm)
{
    const Tomldatei t = liesToml(datei);
    if (!t.lesbar)
        return Eintrag::Unlesbar;
    switch (assistent::tomlStand(t.inhalt, QDir::toNativeSeparators(programm))) {
    case assistent::Tomlstand::Fehlt: return Eintrag::Fehlt;
    case assistent::Tomlstand::Vorhanden: return Eintrag::Vorhanden;
    case assistent::Tomlstand::Anders: return Eintrag::AndererOrt;
    case assistent::Tomlstand::Fremdform: return Eintrag::Fremdform;
    case assistent::Tomlstand::Unlesbar: break;
    }
    return Eintrag::Unlesbar;
}

bool trageEinChatgpt(const QString &datei, const QString &programm, QString *kopie, QString *fehler)
{
    if (kopie)
        kopie->clear();
    const QString p = QDir::toNativeSeparators(programm);
    const Tomldatei t = liesToml(datei);
    QString grund = hindernis(t, datei);
    const auto neu = grund.isEmpty() ? assistent::tomlEintragen(t.inhalt, p) : std::nullopt;
    if (grund.isEmpty() && !neu)
        grund = unsicher(t, datei, p);
    if (!grund.isEmpty()) {
        if (fehler)
            *fehler = grund;
        return false;
    }
    if (t.da && *neu == t.inhalt)
        return true;
    // Steht nur unser Eintrag darin, gab es die Datei vorher nicht: nichts zu sichern.
    const auto ohne = assistent::tomlAustragen(t.inhalt);
    const bool nurWir = !t.inhalt.isEmpty() && ohne && ohne->isEmpty();
    return schreibe(datei, t.ziel, *neu, t.inhalt, t.da && !nurWir, QStringLiteral("ChatGPT"), kopie, fehler);
}

bool entferneChatgpt(const QString &datei, QString *fehler)
{
    const Tomldatei t = liesToml(datei);
    if (!t.da)
        return true;
    const auto neu = t.lesbar ? assistent::tomlAustragen(t.inhalt) : std::nullopt;
    if (neu && *neu == t.inhalt)
        return true;
    QString grund = hindernis(t, datei);
    if (grund.isEmpty() && !neu)
        grund = unsicher(t, datei, {});
    if (!grund.isEmpty()) {
        if (fehler)
            *fehler = grund;
        return false;
    }
    // Leer und ohne Kopie: Die Datei hat Tanzturnier angelegt.
    if (neu->isEmpty() && t.ziel == datei && !QFile::exists(datei + QStringLiteral(".vor-tanzturnier"))) {
        QFile f(datei);
        if (!f.remove()) {
            if (fehler)
                *fehler = QCoreApplication::translate("Einrichtung", "Die Einstellungsdatei von %1 ließ sich nicht schreiben: %2").arg(QStringLiteral("ChatGPT"), f.errorString());
            return false;
        }
        return true;
    }
    if (!schreibe(datei, t.ziel, *neu, t.inhalt, true, QStringLiteral("ChatGPT"), nullptr, fehler))
        return false;
    loescheKopien(datei);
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

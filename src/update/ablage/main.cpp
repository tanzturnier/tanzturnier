// Paket nach download.tanzturnier.app hochladen und als Update freigeben
// (docs/updates.md). Aufruf durch paket/mac/paket.sh, paket/linux/paket.sh, paket/windows/*.ps1
// und mobil/android/paket.sh:
//
//   paketablage --system mac --version 26.1225.1827 DATEI
//
// Zugang aus der Umgebung oder aus .env im Projektordner:
//   TANZTURNIER_FTP_HOST, _BENUTZER, _KENNWORT, TANZTURNIER_UPDATE_SCHLUESSEL
//   TANZTURNIER_FTP_ORDNER       Unterordner auf dem Server, z. B. „test“ zum Erproben (Vorgabe: keiner)
//   TANZTURNIER_UPDATE_HINWEISE  Änderungen, erscheinen in der Rückfrage des Programms
//   TANZTURNIER_HOCHLADEN=0      nicht hochladen
// Ein Paket mit nicht eingecheckten Änderungen geht nur in einen Unterordner (Erproben).
// Ohne FTP-Angaben: Hinweis und Rückgabewert 0, der Bau gilt.
//
// Neben <system>/aktuell.json entsteht <system>/<version>.json und bleibt liegen: So kann ein
// Rechner auch eine ältere Version holen, wenn sein Hauptrechner sie vorgibt (ADR-34).
//
// Reihenfolge: Paket unter vorläufigem Namen, umbenennen, über HTTPS zurücklesen
// und vergleichen, erst dann das Verzeichnis. Bis dahin sieht kein Programm die neue Version.
//
// Übertragen wird mit dem Programm curl (in macOS und Windows enthalten), immer
// verschlüsselt (FTPS). Das Kennwort geht über die Standardeingabe, nie als Argument.
#include "update/update.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDateTime>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>

#include <cstdio>

using namespace tz;

namespace {

int abbruch(const QString &t)
{
    std::fprintf(stderr, "Hochladen: %s\n", qPrintable(t));
    return 1;
}
void sag(const QString &t)
{
    std::printf("Hochladen: %s\n", qPrintable(t));
    std::fflush(stdout);
}

// Gleiche Schreibweise wie in src/lizenz/CMakeLists.txt; die letzte Zeile gilt.
QString wert(const QString &name, const QString &vorgabe = {})
{
    if (qEnvironmentVariableIsSet(name.toLatin1().constData()))
        return qEnvironmentVariable(name.toLatin1().constData());
    QFile f(QStringLiteral(TZ_QUELLE "/.env"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return vorgabe;
    static const QRegularExpression zeile(QStringLiteral("^\\s*(?:export\\s+)?(\\w+)\\s*=\\s*(.*?)\\s*$"));
    QString r = vorgabe;
    for (const QByteArray &z : f.readAll().split('\n')) {
        const auto m = zeile.match(QString::fromUtf8(z));
        if (!m.hasMatch() || m.captured(1) != name)
            continue;
        QString w = m.captured(2);
        if (w.size() >= 2 && (w.startsWith(QLatin1Char('"')) || w.startsWith(QLatin1Char('\''))) && w.endsWith(w.front()))
            w = w.mid(1, w.size() - 2);
        r = w;
    }
    return r;
}

struct Ftp {
    QString host, benutzer, kennwort;

    // Lädt `quelle` nach `ziel` (Pfad unter dem FTP-Ordner), sichtbar erst nach dem Umbenennen.
    bool lade(const QString &quelle, const QString &ziel, QString *fehler) const
    {
        const QString name = ziel.section(QLatin1Char('/'), -1), teil = name + QStringLiteral(".teil");
        const QString ordner = ziel.contains(QLatin1Char('/')) ? ziel.section(QLatin1Char('/'), 0, -2) + QLatin1Char('/') : QString();
        const auto maskiert = [](QString s) { return s.replace(QLatin1Char('\\'), QLatin1String("\\\\")).replace(QLatin1Char('"'), QLatin1String("\\\"")); };
        QProcess p;
        p.setProcessChannelMode(QProcess::MergedChannels);
        p.start(QStringLiteral("curl"),
                {QStringLiteral("--config"), QStringLiteral("-"), QStringLiteral("--silent"), QStringLiteral("--show-error"),
                 QStringLiteral("--ssl-reqd"), QStringLiteral("--ftp-create-dirs"), QStringLiteral("--connect-timeout"), QStringLiteral("20"),
                 QStringLiteral("--speed-limit"), QStringLiteral("1000"), QStringLiteral("--speed-time"), QStringLiteral("60"),
                 QStringLiteral("--upload-file"), quelle, QStringLiteral("--quote"), QStringLiteral("-RNFR ") + teil,
                 QStringLiteral("--quote"), QStringLiteral("-RNTO ") + name,
                 QStringLiteral("ftp://%1/%2%3").arg(host, ordner, teil)});
        if (!p.waitForStarted()) {
            *fehler = QStringLiteral("curl nicht gefunden");
            return false;
        }
        p.write(QStringLiteral("user = \"%1:%2\"\n").arg(maskiert(benutzer), maskiert(kennwort)).toUtf8());
        p.closeWriteChannel();
        p.waitForFinished(-1);
        if (p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0)
            return true;
        *fehler = QStringLiteral("%1: %2").arg(name, QString::fromLocal8Bit(p.readAll()).trimmed());
        return false;
    }
};

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCommandLineParser k;
    k.addOptions({{QStringLiteral("system"), QStringLiteral("Ordner auf dem Server, z. B. mac, windows-x64"), QStringLiteral("system")},
                  {QStringLiteral("version"), QStringLiteral("Versionsnummer des Pakets"), QStringLiteral("version")}});
    k.addPositionalArgument(QStringLiteral("datei"), QStringLiteral("DMG, Installer oder APK"));
    k.process(app);
    const QString system = k.value(QStringLiteral("system")).toLower(), version = k.value(QStringLiteral("version"));
    const QString datei = k.positionalArguments().value(0);

    const Ftp ftp{wert(QStringLiteral("TANZTURNIER_FTP_HOST")), wert(QStringLiteral("TANZTURNIER_FTP_BENUTZER")),
                  wert(QStringLiteral("TANZTURNIER_FTP_KENNWORT"))};
    if (wert(QStringLiteral("TANZTURNIER_HOCHLADEN")) == QLatin1String("0")) {
        sag(QStringLiteral("abgeschaltet (TANZTURNIER_HOCHLADEN=0)."));
        return 0;
    }
    if (ftp.host.isEmpty() || ftp.benutzer.isEmpty() || ftp.kennwort.isEmpty()) {
        sag(QStringLiteral("keine FTP-Daten in .env, das Paket bleibt nur auf diesem Rechner."));
        return 0;
    }
    static const QRegularExpression systeme(QStringLiteral("^(mac|mac-intel|windows-x64|windows-arm64|linux-deb|linux-rpm|linux-appimage|android|ios)$"));
    static const QRegularExpression dateiname(QStringLiteral("^[A-Za-z0-9_-][A-Za-z0-9._-]*$"));
    const QString name = QFileInfo(datei).fileName();
    if (!systeme.match(system).hasMatch() || !neuereVersion(version, QStringLiteral("0")) || !dateiname.match(name).hasMatch())
        return abbruch(QStringLiteral("System, Version oder Dateiname fehlt oder ist ungültig."));
#ifdef TZ_GEAENDERT
    // Es trüge die Nummer des letzten Commits: Es überschriebe dessen Paket, und
    // wer das schon hat, bekäme es nie als Update angeboten.
    if (wert(QStringLiteral("TANZTURNIER_FTP_ORDNER")).isEmpty())
        return abbruch(QStringLiteral("Der Quellstand enthielt beim Bau nicht eingecheckte Änderungen. Erst einchecken, dann neu bauen. "
                                      "Das Paket liegt nur auf diesem Rechner."));
#endif
    const QByteArray schluessel = QByteArray::fromHex(wert(QStringLiteral("TANZTURNIER_UPDATE_SCHLUESSEL")).toLatin1());
    if (schluessel.size() != 32)
        return abbruch(QStringLiteral("TANZTURNIER_UPDATE_SCHLUESSEL fehlt (64 Hexziffern)."));

    QFile f(datei);
    QCryptographicHash summe(QCryptographicHash::Sha256);
    if (!f.open(QIODevice::ReadOnly) || !summe.addData(&f))
        return abbruch(QStringLiteral("%1 ist nicht lesbar.").arg(datei));
    QJsonObject o{{QStringLiteral("programm"), QStringLiteral("tanzturnier")},
                  {QStringLiteral("system"), system},
                  {QStringLiteral("version"), version},
                  {QStringLiteral("datei"), name},
                  {QStringLiteral("groesse"), double(f.size())},
                  {QStringLiteral("sha256"), QString::fromLatin1(summe.result().toHex())},
                  {QStringLiteral("datum"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
                  {QStringLiteral("hinweise"), wert(QStringLiteral("TANZTURNIER_UPDATE_HINWEISE"))}};
    f.close();
    const QByteArray huelle = unterschreibeVerzeichnis(QJsonDocument(o).toJson(QJsonDocument::Compact), schluessel);
    QString ordner = wert(QStringLiteral("TANZTURNIER_FTP_ORDNER"));
    if (!ordner.isEmpty())
        ordner += QLatin1Char('/');
    qputenv("TANZTURNIER_UPDATE_URL", (Updatedienst::downloadSeite().toString() + ordner).toUtf8());
    const QUrl quelle = Updatedienst::verzeichnisUrl(system);
    // So liest es das ausgelieferte Programm. Deckt auch einen falschen Schlüssel auf.
    const Updateauskunft auskunft = Updatedienst::lies(huelle, quelle, system, QStringLiteral("0"));
    if (auskunft.art != Updateauskunft::Art::Neu)
        return abbruch(QStringLiteral("Der Schlüssel in .env passt nicht zu dem im Programm (src/update/update.cpp). %1").arg(auskunft.fehler));

    // Nie eine neuere Version durch eine ältere ersetzen.
    Updatedienst dienst;
    QEventLoop warte;
    Updateauskunft dort;
    QObject::connect(&dienst, &Updatedienst::geprueft, &warte, [&](const Updateauskunft &a) {
        dort = a;
        warte.quit();
    });
    QCoreApplication::setApplicationVersion(version);
    dienst.pruefe(system);
    if (dienst.beschaeftigt())
        warte.exec();
    if (dort.art == Updateauskunft::Art::Neu)
        return abbruch(QStringLiteral("Auf dem Server liegt schon die neuere Version %1.").arg(dort.angebot.version));
    if (dort.art == Updateauskunft::Art::Fehler)
        return abbruch(dort.fehler);

    QString fehler;
    sag(QStringLiteral("%1 (%2 MB) …").arg(name).arg(double(QFileInfo(datei).size()) / 1e6, 0, 'f', 1));
    const QString ziel = ordner + system + QLatin1Char('/');
    if (!ftp.lade(QFileInfo(datei).absoluteFilePath(), ziel + name, &fehler))
        return abbruch(fehler);

    // Zurücklesen auf dem Weg der Anwender.
    QString gelesen;
    QObject::connect(&dienst, &Updatedienst::geladen, &warte, [&](const QString &p) { gelesen = p; warte.quit(); });
    QObject::connect(&dienst, &Updatedienst::fehlgeschlagen, &warte, [&](const QString &t) { fehler = t; warte.quit(); });
    dienst.lade(auskunft.angebot);
    if (dienst.beschaeftigt())
        warte.exec();
    if (gelesen.isEmpty())
        return abbruch(QStringLiteral("Gegenprobe %1 gescheitert: %2").arg(auskunft.angebot.url.toString(), fehler));

    // Dasselbe Verzeichnis zweimal: unter der Version bleibt es liegen, damit ein Rechner auch
    // später genau diese Version holen kann (ADR-34), und als aktuell.json.
    QTemporaryDir t;
    QFile v(t.filePath(QStringLiteral("aktuell.json")));
    if (!v.open(QIODevice::WriteOnly) || v.write(huelle) != huelle.size())
        return abbruch(v.errorString());
    v.close();
    for (const QString &als : {version + QStringLiteral(".json"), QStringLiteral("aktuell.json")})
        if (!ftp.lade(v.fileName(), ziel + als, &fehler))
            return abbruch(fehler);
    // Download-Seite (paket/web): klein, geht bei jedem Mal mit.
    for (const char *s : {".htaccess", "logo.png", "impressum.html", "datenschutz.html", "index.html"})
        if (!ftp.lade(QStringLiteral(TZ_QUELLE "/paket/web/") + QLatin1String(s), ordner + QLatin1String(s), &fehler))
            return abbruch(fehler);
    sag(QStringLiteral("Version %1 für %2 ist freigegeben.").arg(version, system));
    sag(QStringLiteral("Seite zum Weitergeben: %1").arg(Updatedienst::downloadSeite().toString() + ordner));
    sag(QStringLiteral("Datei direkt:          %1").arg(auskunft.angebot.url.toString()));
    return 0;
}

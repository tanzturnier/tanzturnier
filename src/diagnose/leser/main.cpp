// Fehlerberichte öffnen (docs/diagnose.md). Läuft nur beim Entwickler, kommt in kein Paket.
#include "diagnose/bericht.h"
#include "diagnose/versiegelung.h"
#include "diagnose/zip.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QTextStream>
#include <QUrlQuery>

using namespace tz;

namespace {

QTextStream aus(stdout), fehler(stderr);

int ende(const QString &grund)
{
    fehler << grund << Qt::endl;
    return 1;
}

QString ablage() { return qEnvironmentVariable("TANZTURNIER_BERICHT_ABLAGE", QDir::homePath() + QStringLiteral("/.config/tanzturnier")); }
QString privatdatei() { return ablage() + QStringLiteral("/berichte.schluessel"); }
QString zugangsdatei() { return ablage() + QStringLiteral("/berichte.zugang"); }

QByteArray liesHex(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed() : QByteArray();
}

bool schreibePrivat(const QString &pfad, const QByteArray &inhalt)
{
    QFile f(pfad);
    if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly, QFile::ReadOwner | QFile::WriteOwner))
        return false;
    return f.write(inhalt + '\n') == inhalt.size() + 1;
}

int legeAn()
{
    if (QFile::exists(privatdatei()))
        return ende(QStringLiteral("Es gibt schon einen Schlüssel: %1\nMit einem neuen wären alte Berichte nicht mehr lesbar.").arg(privatdatei()));
    QFile o(qEnvironmentVariable("TANZTURNIER_SCHLUESSELDATEI", QStringLiteral(TZ_SCHLUESSELDATEI)));
    if (!o.open(QIODevice::ReadWrite))
        return ende(o.fileName() + QStringLiteral(": ") + o.errorString());
    for (const QByteArray &z : o.readAll().split('\n'))
        if (!z.trimmed().isEmpty() && !z.startsWith('#'))
            return ende(QStringLiteral("%1 enthält schon einen Schlüssel. Den privaten dazu von dem Rechner holen, auf dem er angelegt wurde.")
                            .arg(o.fileName()));
    const Schluesselpaar p = neuesSchluesselpaar();
    QByteArray zugang(24, '\0');
    QRandomGenerator::system()->generate(zugang.begin(), zugang.end());
    zugang = zugang.toHex();
    QDir().mkpath(ablage());
    if (p.privat.isEmpty() || !schreibePrivat(privatdatei(), p.privat.toHex()))
        return ende(QStringLiteral("Der private Schlüssel ließ sich nicht speichern: %1").arg(privatdatei()));
    if (!QFile::exists(zugangsdatei()) && !schreibePrivat(zugangsdatei(), zugang))
        return ende(QStringLiteral("Nicht beschreibbar: %1").arg(zugangsdatei()));
    if (o.write(p.oeffentlich.toHex() + '\n') < 0)
        return ende(o.fileName() + QStringLiteral(": ") + o.errorString());
    aus << "Privater Schlüssel:    " << privatdatei() << "\n    Sichern, zum Beispiel im Passwortspeicher. Nie ins Repository.\n"
        << "Öffentlicher Schlüssel: " << o.fileName() << "\n    Einchecken; ab dem nächsten Bau senden die Programme Berichte.\n"
        << "Zugang zum Server:     " << zugangsdatei() << "\n    Für konfig.php auf dem Server (docs/diagnose.md), dort als Prüfsumme:\n    "
        << QCryptographicHash::hash(liesHex(zugangsdatei()), QCryptographicHash::Sha256).toHex() << Qt::endl;
    return 0;
}

// Protokolle anderer Rechner stecken selbst verschlossen im Bericht.
int entpacke(const QByteArray &datei, const QString &ziel, const QByteArray &privat, int tiefe = 0)
{
    const auto g = entsiegele(datei, privat);
    const QByteArray zip = g ? g->inhalt : datei.startsWith("PK") ? datei : QByteArray();
    if (zip.isEmpty())
        return ende(QStringLiteral("Der Bericht passt nicht zu diesem Schlüssel oder ist beschädigt."));
    const Dateiliste l = entpackeZip(zip);
    if (l.isEmpty())
        return ende(QStringLiteral("Der Bericht ist beschädigt."));
    const QString wurzel = QDir::cleanPath(QFileInfo(ziel).absoluteFilePath());
    for (const auto &[name, inhalt] : l) {
        const QString pfad = QDir::cleanPath(wurzel + QLatin1Char('/') + name);
        if (!pfad.startsWith(wurzel + QLatin1Char('/')))
            return ende(QStringLiteral("Unzulässiger Name im Bericht: %1").arg(name));
        if (name.endsWith(berichtsendung()) && tiefe < 2) {
            if (entpacke(inhalt, pfad.chopped(berichtsendung().size()), privat, tiefe + 1) == 0)
                continue;
        }
        QDir().mkpath(QFileInfo(pfad).path());
        QFile f(pfad);
        if (!f.open(QIODevice::WriteOnly) || f.write(inhalt) != inhalt.size())
            return ende(pfad + QStringLiteral(": ") + f.errorString());
    }
    if (!tiefe)
        aus << "Entpackt nach " << wurzel << Qt::endl;
    return 0;
}

QByteArray hole(const QUrl &basis, const QString &was, const QString &wert, QString *grund, int n = 1, int *anzahl = nullptr)
{
    QUrl u = basis;
    QUrlQuery q;
    q.addQueryItem(was, wert);
    q.addQueryItem(QStringLiteral("n"), QString::number(n));
    u.setQuery(q);
    QNetworkRequest r(u);
    r.setRawHeader("X-Zugang", liesHex(zugangsdatei()));
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy); // Zugang nirgends sonst hin
    r.setTransferTimeout(60'000);
    QNetworkAccessManager m;
    QNetworkReply *a = m.get(r);
    QEventLoop e;
    QObject::connect(a, &QNetworkReply::finished, &e, &QEventLoop::quit);
    e.exec();
    const int s = a->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (s != 200)
        *grund = s == 403 ? QStringLiteral("Der Server nimmt den Zugang nicht an (%1).").arg(zugangsdatei())
                          : s ? QStringLiteral("Der Server antwortet mit %1.").arg(s) : a->errorString();
    if (anzahl)
        *anzahl = a->rawHeader("X-Anzahl").toInt();
    return s == 200 ? a->readAll() : QByteArray();
}

// Ein Bericht ohne Inhalt, um Server und Schlüssel vor dem Ernstfall zu prüfen.
int probe(const QUrl &server, const QByteArray &privat)
{
    if (privat.size() != 32)
        return ende(QStringLiteral("Kein privater Schlüssel unter %1").arg(privatdatei()));
    setzeBerichtSchluessel(oeffentlicherSchluessel(privat));
    Bericht b;
    b.art = QStringLiteral("probe");
    b.version = QStringLiteral("berichtleser");
    b.nimm(QStringLiteral("probe.txt"), "Probebericht\n");
    QNetworkRequest r(server);
    r.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
    r.setTransferTimeout(30'000);
    QNetworkAccessManager m;
    QNetworkReply *a = m.put(r, verschlossen(b));
    QEventLoop e;
    QObject::connect(a, &QNetworkReply::finished, &e, &QEventLoop::quit);
    e.exec();
    const QByteArray antwort = a->readAll();
    if (a->error() != QNetworkReply::NoError || !antwort.contains("tzbericht"))
        return ende(QStringLiteral("Nicht angenommen: %1 %2").arg(a->errorString(), QString::fromUtf8(antwort.left(300))));
    aus << b.nummer << Qt::endl;
    return 0;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCommandLineParser p;
    p.setApplicationDescription(QStringLiteral("Öffnet Fehlerberichte von Tanzturnier (docs/diagnose.md)."));
    p.addHelpOption();
    const QCommandLineOption anlegen(QStringLiteral("schluessel-anlegen"), QStringLiteral("Schlüsselpaar und Zugang zum Server anlegen (einmalig)"));
    const QCommandLineOption liste(QStringLiteral("liste"), QStringLiteral("Berichte auf dem Server, neueste zuerst"));
    const QCommandLineOption holen(QStringLiteral("holen"), QStringLiteral("Bericht vom Server holen und öffnen"), QStringLiteral("NUMMER"));
    const QCommandLineOption nach(QStringLiteral("nach"), QStringLiteral("Zielordner (Vorgabe: ./berichte/<NUMMER>)"), QStringLiteral("ORDNER"));
    const QCommandLineOption probebericht(QStringLiteral("probe"), QStringLiteral("Probebericht an den Server schicken, gibt dessen Nummer aus"));
    p.addOptions({anlegen, liste, holen, nach, probebericht});
    p.addPositionalArgument(QStringLiteral("DATEI"), QStringLiteral("Bericht als Datei (.tzbericht)"));
    p.process(app);

    if (p.isSet(anlegen))
        return legeAn();
    const QUrl server(qEnvironmentVariable("TANZTURNIER_BERICHT_URL", QStringLiteral("https://download.tanzturnier.app/berichte/")));
    QString grund;
    if (p.isSet(liste)) {
        const QByteArray a = hole(server, QStringLiteral("liste"), QStringLiteral("1"), &grund);
        if (!grund.isEmpty())
            return ende(grund);
        const QJsonArray berichte = QJsonDocument::fromJson(a).object()[QStringLiteral("tzberichte")].toArray();
        for (const QJsonValue &v : berichte)
            aus << v[QStringLiteral("nummer")].toString() << "  " << v[QStringLiteral("empfangen")].toString() << "  "
                << v[QStringLiteral("art")].toString().leftJustified(9) << v[QStringLiteral("version")].toString().leftJustified(14)
                << v[QStringLiteral("system")].toString() << '\n';
        aus << berichte.size() << " Berichte" << Qt::endl;
        return 0;
    }
    const QByteArray privat = QByteArray::fromHex(liesHex(privatdatei()));
    if (p.isSet(probebericht))
        return probe(server, privat);
    QByteArray datei;
    QString nummer;
    int anzahl = 0;
    if (p.isSet(holen)) {
        nummer = berichtsnummerAus(p.value(holen));
        if (nummer.isEmpty())
            return ende(QStringLiteral("Eine Nummer sieht so aus: KMT-427"));
        datei = hole(server, QStringLiteral("nummer"), nummer, &grund, 1, &anzahl);
        if (!grund.isEmpty())
            return ende(grund);
    } else if (!p.positionalArguments().isEmpty()) {
        QFile f(p.positionalArguments().constFirst());
        if (!f.open(QIODevice::ReadOnly))
            return ende(f.fileName() + QStringLiteral(": ") + f.errorString());
        datei = f.readAll();
        nummer = berichtsnummerAus(siegelkopf(datei)[QStringLiteral("nummer")].toString());
        if (nummer.isEmpty())
            nummer = QFileInfo(f).completeBaseName();
    } else {
        p.showHelp(1);
    }
    if (privat.size() != 32 && !datei.startsWith("PK"))
        return ende(QStringLiteral("Kein privater Schlüssel unter %1").arg(privatdatei()));
    const QString ziel = p.isSet(nach) ? p.value(nach) : QStringLiteral("berichte/") + nummer;
    int code = entpacke(datei, ziel, privat);
    // Nummern sind kurz und können doppelt vorkommen, auch absichtlich. Dann alle zeigen.
    if (anzahl > 1)
        aus << anzahl << " Berichte tragen diese Nummer, der neueste zuerst." << Qt::endl;
    for (int n = 2; n <= anzahl; ++n) {
        const QByteArray d = hole(server, QStringLiteral("nummer"), nummer, &grund, n);
        code |= grund.isEmpty() ? entpacke(d, QStringLiteral("%1-%2").arg(ziel).arg(n), privat) : ende(grund);
    }
    return code;
}

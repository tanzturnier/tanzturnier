#include "diagnose/flugschreiber.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QRecursiveMutex>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>

#include <memory>

namespace tz {

namespace {

constexpr int kAlteDateien = 2;     // je Kanal neben der laufenden
constexpr int kLaeufeBehalten = 15;
constexpr int kTageBehalten = 14;
constexpr auto kSperre = "laeuft.lock";

struct Kanal {
    std::unique_ptr<QFile> datei;
    QString letzte; // gleiche Meldungen in Folge nur zählen
    int wiederholt = 0;
};

struct Zustand {
    QRecursiveMutex sperre;
    QString basis, lauf;
    QHash<QString, std::shared_ptr<Kanal>> kanaele;
    QList<Flugschreiber::Abbruch> abbrueche;
    std::unique_ptr<QLockFile> laeuft;
    QtMessageHandler vorher = nullptr;
    qint64 grenze = 3 * 1024 * 1024;
};

Zustand &z()
{
    static auto *zustand = new Zustand; // nie zerstört: Meldungen kommen auch beim Beenden noch
    return *zustand;
}

thread_local bool t_schreibt = false; // eine Meldung aus dem Schreiben selbst nicht wieder schreiben

QString jetzt() { return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")); }

bool schreibeDatei(const QString &pfad, const QByteArray &inhalt)
{
    QFile f(pfad);
    return f.open(QIODevice::WriteOnly) && f.write(inhalt) == inhalt.size();
}

void zeile(Kanal &k, const QString &text)
{
    k.datei->write((jetzt() + QStringLiteral("  ") + text).toUtf8() + '\n');
    k.datei->flush();
}

void drehe(Kanal &k)
{
    const QString pfad = k.datei->fileName();
    const auto alt = [&](int n) { return pfad.chopped(4) + QStringLiteral(".%1.log").arg(n); };
    k.datei->close();
    QFile::remove(alt(kAlteDateien));
    for (int n = kAlteDateien - 1; n >= 1; --n)
        QFile::rename(alt(n), alt(n + 1));
    QFile::rename(pfad, alt(1));
    k.datei->open(QIODevice::WriteOnly | QIODevice::Append);
}

void meldung(QtMsgType typ, const QMessageLogContext &kontext, const QString &text)
{
    if (!t_schreibt) {
        const char *art = typ == QtWarningMsg ? "WARNUNG: " : typ == QtCriticalMsg ? "FEHLER: " : typ == QtFatalMsg ? "ABBRUCH: " : "";
        Flugschreiber::vermerke(QString::fromLatin1(art) + text);
    }
    if (const auto vorher = z().vorher)
        vorher(typ, kontext, text);
}

// Läuft das Programm zu diesem Ordner noch? Die Sperrdatei eines beendeten
// Programms lässt sich übernehmen.
bool nochAktiv(const QString &ordner)
{
    if (!QFile::exists(ordner + QLatin1Char('/') + QLatin1String(kSperre)))
        return false;
    QLockFile l(ordner + QLatin1Char('/') + QLatin1String(kSperre));
    l.setStaleLockTime(0);
    return !l.tryLock(0);
}

QString inhalt(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.read(200)).trimmed() : QString();
}

void raeumeAuf(const QString &basis)
{
    int n = 0;
    const QDateTime alt = QDateTime::currentDateTime().addDays(-kTageBehalten);
    for (const QString &o : Flugschreiber::laeufe(basis)) {
        ++n;
        if ((n >= kLaeufeBehalten || QFileInfo(o).lastModified() < alt) && !nochAktiv(o))
            QDir(o).removeRecursively();
    }
}

} // namespace

QString ohneGeheimes(QString text)
{
    static const QRegularExpression wert(
        QStringLiteral("\\b(\\w*(?:pin|token|kennwort|passwort|password|schl(?:ü|ue)ssel|geheimnis|secret|bearer|kopplungscode))"
                       "(\"?\\s*[=:]\\s*|\\s+(?=[\\w-]*\\d))(\"[^\"]*\"|[^\\s,;\"]+)"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression zugang(QStringLiteral("(\\w+://)[^/\\s@]+@"));
    static const QRegularExpression marke(QStringLiteral("([#&?][ts]=)[A-Za-z0-9]+"));
    text.replace(wert, QStringLiteral("\\1\\2***")).replace(zugang, QStringLiteral("\\1***@")).replace(marke, QStringLiteral("\\1***"));
    static const QString heim = QDir::homePath();
    if (heim.size() > 3) {
        text.replace(heim, QStringLiteral("~"));
        text.replace(QDir::toNativeSeparators(heim), QStringLiteral("~"));
    }
    return text;
}

QString Flugschreiber::standardBasis()
{
    return qEnvironmentVariable("TANZTURNIER_DIAGNOSE",
                                QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/diagnose"));
}

QStringList Flugschreiber::laeufe(const QString &basis)
{
    const QDir d(basis + QStringLiteral("/laeufe"));
    QStringList aus;
    for (const QString &n : d.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed)) // Name beginnt mit der Zeit
        aus << d.filePath(n);
    return aus;
}

bool Flugschreiber::starte(const QString &basis, const QString &version)
{
    const QMutexLocker halte(&z().sperre);
    if (laeuft())
        return true;
    z().abbrueche.clear();
    for (const QString &o : laeufe(basis)) {
        if (QFile::exists(o + QLatin1Char('/') + QLatin1String(kEnde)) || nochAktiv(o))
            continue;
        z().abbrueche << Abbruch{o, inhalt(o + QLatin1Char('/') + QLatin1String(kGemeldet))};
        schreibeDatei(o + QLatin1Char('/') + QLatin1String(kEnde), "unerwartet\n"); // nur einmal melden
    }
    raeumeAuf(basis);
    const QString lauf = basis + QStringLiteral("/laeufe/%1-%2").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz")))
                                     .arg(QCoreApplication::applicationPid());
    if (!QDir().mkpath(lauf))
        return false;
    // Protokolle enthalten Namen aus dem Turnier: nur für den angemeldeten Benutzer.
    QFile::setPermissions(basis, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    z().laeuft = std::make_unique<QLockFile>(lauf + QLatin1Char('/') + QLatin1String(kSperre));
    z().laeuft->setStaleLockTime(0);
    z().laeuft->tryLock(0);
    const QJsonObject kopf{{QStringLiteral("version"), version},
                           {QStringLiteral("qt"), QString::fromLatin1(qVersion())},
                           {QStringLiteral("system"), QSysInfo::prettyProductName()},
                           {QStringLiteral("kern"), QSysInfo::kernelType() + QLatin1Char(' ') + QSysInfo::kernelVersion()},
                           {QStringLiteral("prozessor"), QSysInfo::currentCpuArchitecture()},
                           {QStringLiteral("gebautFuer"), QSysInfo::buildAbi()},
                           {QStringLiteral("start"), QDateTime::currentDateTime().toString(Qt::ISODateWithMs)},
                           {QStringLiteral("pid"), QCoreApplication::applicationPid()}};
    if (!schreibeDatei(lauf + QStringLiteral("/lauf.json"), QJsonDocument(kopf).toJson()))
        return false;
    z().basis = basis;
    z().lauf = lauf;
    z().vorher = qInstallMessageHandler(meldung);
    vermerke(QStringLiteral("Programmstart %1, %2, Qt %3").arg(version, QSysInfo::prettyProductName(), QString::fromLatin1(qVersion())));
    for (const Abbruch &a : std::as_const(z().abbrueche))
        vermerke(QStringLiteral("Früherer Lauf %1 endete unerwartet, Bericht: %2")
                     .arg(QFileInfo(a.ordner).fileName(), a.nummer.isEmpty() ? QStringLiteral("keiner (Rechner ausgeschaltet?)") : a.nummer));
    return true;
}

void Flugschreiber::beende()
{
    const QMutexLocker halte(&z().sperre);
    if (!laeuft())
        return;
    vermerke(QStringLiteral("Programmende"));
    if (qInstallMessageHandler(z().vorher) != meldung)
        z().vorher = nullptr; // hatte inzwischen jemand anderes übernommen
    schreibeDatei(z().lauf + QLatin1Char('/') + QLatin1String(kEnde), "geordnet\n");
    z().kanaele.clear();
    z().laeuft.reset();
    z().lauf.clear();
}

bool Flugschreiber::laeuft() { return !z().lauf.isEmpty(); }
QString Flugschreiber::basis() { return z().basis.isEmpty() ? standardBasis() : z().basis; }
QString Flugschreiber::lauf() { return z().lauf; }
void Flugschreiber::setzeKanalgrenze(qint64 bytes) { z().grenze = bytes; }

QList<Flugschreiber::Abbruch> Flugschreiber::abbrueche()
{
    const QMutexLocker halte(&z().sperre);
    return std::exchange(z().abbrueche, {});
}

void Flugschreiber::vermerke(const QString &kanal, const QString &text)
{
    if (t_schreibt)
        return;
    const QMutexLocker halte(&z().sperre);
    if (z().lauf.isEmpty())
        return;
    t_schreibt = true;
    std::shared_ptr<Kanal> &k = z().kanaele[kanal];
    if (!k) {
        k = std::make_shared<Kanal>();
        k->datei = std::make_unique<QFile>(z().lauf + QLatin1Char('/') + kanal + QStringLiteral(".log"));
        k->datei->open(QIODevice::WriteOnly | QIODevice::Append);
    }
    if (k->datei->isOpen()) {
        QString sauber = ohneGeheimes(text.left(4000));
        sauber.replace(QLatin1Char('\n'), QStringLiteral(" ⏎ "));
        if (sauber == k->letzte) {
            ++k->wiederholt;
        } else {
            if (k->wiederholt)
                zeile(*k, QStringLiteral("(vorige Meldung noch %1-mal)").arg(k->wiederholt));
            k->wiederholt = 0;
            k->letzte = sauber;
            if (k->datei->size() > z().grenze)
                drehe(*k);
            zeile(*k, sauber);
        }
    }
    t_schreibt = false;
}

} // namespace tz

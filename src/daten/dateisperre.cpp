#include "dateisperre.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QSet>
#include <QSysInfo>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#endif

namespace tz {

namespace {

QSet<QString> &eigene() // Sperren dieses Prozesses
{
    static QSet<QString> s;
    return s;
}

// Sicher beendet? Im Zweifel nein.
bool prozessBeendet(qint64 prozess)
{
#ifdef Q_OS_WIN
    const HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, DWORD(prozess));
    if (!p)
        return GetLastError() == ERROR_INVALID_PARAMETER; // so meldet Windows eine unbekannte Nummer
    const bool beendet = WaitForSingleObject(p, 0) == WAIT_OBJECT_0;
    CloseHandle(p);
    return beendet;
#else
    return prozess > 0 && kill(pid_t(prozess), 0) != 0 && errno == ESRCH;
#endif
}

QByteArray summe(const QByteArray &daten)
{
    return QCryptographicHash::hash(daten, QCryptographicHash::Sha256);
}

} // namespace

Dateisperre::Dateisperre() = default;

Dateisperre::~Dateisperre()
{
    gib();
}

QString Dateisperre::sperrdatei(const QString &pfad)
{
    // Verknüpfungen auflösen, sonst hätte dieselbe Datei zwei Sperren.
    const QFileInfo f(pfad);
    QString echt = f.canonicalFilePath();
    if (echt.isEmpty()) { // gibt es noch nicht
        const QString ordner = f.absoluteDir().canonicalPath();
        echt = (ordner.isEmpty() ? f.absolutePath() : ordner) + QLatin1Char('/') + f.fileName();
    }
    return echt + QStringLiteral(".sperre");
}

bool Dateisperre::gehoertZu(const QString &pfad) const
{
    return !m_datei.isEmpty() && m_datei == sperrdatei(pfad);
}

void Dateisperre::gib()
{
    if (m_sperre)
        eigene().remove(m_datei);
    m_sperre.reset(); // löscht die Sperrdatei
    m_datei.clear();
}

Dateisperre::Ergebnis Dateisperre::nimm(const QString &pfad, bool uebernehmen)
{
    const QString datei = sperrdatei(pfad);
    if (m_sperre && m_datei == datei)
        return Ergebnis::Gesperrt;
    gib();
    m_rechner.clear();
    if (eigene().contains(datei))
        return Ergebnis::HierOffen;
    auto sperre = std::make_unique<QLockFile>(datei);
    sperre->setStaleLockTime(0); // nie nach Zeit: Eine Veranstaltung ist den ganzen Tag offen
    // Beendete Prozesse dieses Rechners räumt tryLock() selbst ab.
    bool ok = sperre->tryLock(0);
    if (!ok && sperre->error() == QLockFile::LockFailedError) {
        qint64 prozess = 0;
        QString rechner, programm;
        const bool lesbar = sperre->getLockInfo(&prozess, &rechner, &programm);
        const bool hier = rechner.isEmpty() || rechner == QSysInfo::machineHostName();
        // Überbleibsel, die QLockFile nicht erkennt: leere Datei nach einem Stromausfall, oder das
        // abgestürzte Programm hatte dieselbe Prozessnummer wie dieses. Auch den Eintrag eines beendeten
        // Programms räumt es nicht ab, wenn der Datenträger voll ist: Es braucht dafür eine Hilfsdatei. Hält doch noch jemand die
        // Datei, scheitert das Entfernen (flock, unter Windows das offene Handle).
        const bool rest = !lesbar || (hier && (prozess == QCoreApplication::applicationPid() || prozessBeendet(prozess)));
        if (!hier && lesbar && !uebernehmen) {
            m_rechner = rechner;
            return Ergebnis::AndererRechner;
        }
        if (rest || !hier)
            ok = sperre->removeStaleLockFile() && sperre->tryLock(0);
        if (!ok && sperre->error() == QLockFile::LockFailedError)
            return Ergebnis::HierOffen;
    }
    m_datei = datei;
    if (!ok)
        return Ergebnis::OhneSperre;
    m_sperre = std::move(sperre);
    eigene().insert(datei);
    return Ergebnis::Gesperrt;
}

bool Dateisperre::belegt(const QString &pfad)
{
    if (!QFileInfo::exists(sperrdatei(pfad)))
        return false;
    Dateisperre s;
    const Ergebnis e = s.nimm(pfad);
    return e == Ergebnis::HierOffen || e == Ergebnis::AndererRechner;
}

Dateistand dateistandNach(const QString &pfad, const QByteArray &geschrieben)
{
    const QFileInfo f(pfad);
    return {true, geschrieben.size(), f.lastModified(), summe(geschrieben)};
}

Dateistand dateistand(const QString &pfad)
{
    const QFileInfo f(pfad);
    const QDateTime zeit = f.lastModified(); // vor dem Lesen: Ändert sich die Datei dabei, fällt es später auf
    QFile datei(pfad);
    if (!datei.open(QIODevice::ReadOnly))
        return {};
    const QByteArray daten = datei.readAll();
    return {true, daten.size(), zeit, summe(daten)};
}

Dateivergleich vergleicheDatei(Dateistand &stand, const QString &pfad, QString *fehler)
{
    const QFileInfo f(pfad);
    if (!stand.bekannt || !f.exists())
        return Dateivergleich::Unveraendert;
    if (f.size() == stand.groesse && f.lastModified() == stand.zeit)
        return Dateivergleich::Unveraendert;
    QFile datei(pfad);
    if (!datei.open(QIODevice::ReadOnly)) {
        if (fehler)
            *fehler = datei.errorString();
        return Dateivergleich::Unlesbar;
    }
    const QDateTime zeit = f.lastModified();
    if (summe(datei.readAll()) != stand.pruefsumme)
        return Dateivergleich::Fremd;
    stand.zeit = zeit;
    return Dateivergleich::Unveraendert;
}

} // namespace tz

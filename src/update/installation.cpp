#include "update.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryFile>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace tz {

namespace {

#ifdef Q_OS_MACOS
// Pfade kommen nur als Argumente hinein, nie in den Text des Skripts.
constexpr char kSkript[] = R"SH(#!/bin/sh
# Von Tanzturnier erzeugt (src/update/installation.cpp).
case "$1" in
vorbereiten) # DMG NEU
    set -e
    dmg=$2; neu=$3
    punkt=$(mktemp -d /tmp/tanzturnier-dmg-XXXXXX)
    trap 'hdiutil detach "$punkt" -force >/dev/null 2>&1; rmdir "$punkt" 2>/dev/null' EXIT
    hdiutil attach -nobrowse -readonly -noautoopen -mountpoint "$punkt" "$dmg" >/dev/null
    rm -rf "$neu"
    ditto "$punkt/Tanzturnier.app" "$neu"
    codesign --verify --deep --strict "$neu"
    test -x "$neu/Contents/MacOS/tanzturnier"
    ;;
tauschen) # PROZESS ZIEL NEU DOWNLOADORDNER SKRIPT
    prozess=$2; ziel=$3; neu=$4; ordner=$5
    i=0
    while kill -0 "$prozess" 2>/dev/null; do
        i=$((i + 1))
        if [ $i -gt 300 ]; then rm -rf "$neu"; exit 1; fi # nach 60 s aufgeben, nichts geändert
        sleep 0.2
    done
    alt="$ziel.alt-$prozess"
    if mv "$ziel" "$alt"; then
        if mv "$neu" "$ziel"; then rm -rf "$alt"; else mv "$alt" "$ziel"; fi
    fi
    rm -rf "$neu"
    case "$ordner" in */tanzturnier-update-*) rm -rf "$ordner" ;; esac
    [ -n "$TANZTURNIER_UPDATE_OHNE_START" ] || open "$ziel"
    rm -f "$0"
    ;;
esac
)SH";
constexpr char kEndung[] = ".sh";
#else
// Nur ASCII (Windows PowerShell 5.1). Der Installer fragt nach Administratorrechten,
// das Skript selbst laeuft ohne: Das Programm startet danach mit normalen Rechten.
constexpr char kSkript[] = R"PS(param([int]$Prozess, [string]$Installer, [string]$Ziel)
$exe = Join-Path $Ziel 'tanzturnier.exe'
# Auch ein zweites offenes Fenster desselben Programms sperrt die Dateien.
$ende = (Get-Date).AddSeconds(60)
do {
    $offen = @(Get-Process -Name 'tanzturnier' -ErrorAction SilentlyContinue | Where-Object { $_.Id -eq $Prozess -or $_.Path -eq $exe })
    if ($offen.Count) { Start-Sleep -Milliseconds 300 }
} while ($offen.Count -and (Get-Date) -lt $ende)
if (-not $offen.Count) {
    # /D muss zuletzt und ohne Anfuehrungszeichen stehen (NSIS).
    try { Start-Process -FilePath $Installer -ArgumentList '/S', "/D=$Ziel" -Verb RunAs -Wait } catch { }
}
if (Test-Path -LiteralPath $exe) {
    if (-not $offen.Count) { Start-Process -FilePath $exe -WorkingDirectory $Ziel }
    $ordner = Split-Path -Parent $Installer
    if ((Split-Path -Leaf $ordner) -like 'tanzturnier-update-*') { Remove-Item -LiteralPath $ordner -Recurse -Force -ErrorAction SilentlyContinue }
} else {
    Start-Process -FilePath $Installer   # still gescheitert: sichtbar wiederholen
}
Remove-Item -LiteralPath $PSCommandPath -Force -ErrorAction SilentlyContinue
)PS";
constexpr char kEndung[] = ".ps1";
#endif

} // namespace

Updateinstallation::Updateinstallation(QObject *eltern) : QObject(eltern) {}

Updateinstallation::~Updateinstallation()
{
    if (m_vorbereitung) {
        m_vorbereitung->disconnect(this);
        m_vorbereitung->kill();
        m_vorbereitung->waitForFinished(2000);
    }
    if (m_uebergeben)
        return;
    if (!m_neu.isEmpty())
        QDir(m_neu).removeRecursively();
    if (!m_skript.isEmpty())
        QFile::remove(m_skript);
}

QString Updateinstallation::ort()
{
    QDir d(QCoreApplication::applicationDirPath());
#ifdef Q_OS_MACOS
    d.cdUp(); // Contents
    d.cdUp(); // Tanzturnier.app
#endif
    return d.absolutePath();
}

bool Updateinstallation::ausPaket()
{
#ifdef TANZTURNIER_PAKET
    return true;
#else
    return false;
#endif
}

bool Updateinstallation::moeglich(QString *grund)
{
    if (ausPaket())
        return moeglich(ort(), grund);
    // Entwicklungsbau: nie den Bauordner überschreiben.
    if (grund)
        *grund = tr("Dieses Programm stammt nicht aus einem Paket und lässt sich deshalb nicht von selbst aktualisieren.");
    return false;
}

bool Updateinstallation::moeglich(const QString &ort, QString *grund)
{
    QString g;
#if defined(Q_OS_MACOS)
    if (!ort.endsWith(QLatin1String(".app")))
        g = tr("Dieses Programm stammt nicht aus einem Paket und lässt sich deshalb nicht von selbst aktualisieren.");
    else if (ort.contains(QLatin1String("/AppTranslocation/")) || ort.startsWith(QLatin1String("/Volumes/")))
        g = tr("Bitte Tanzturnier zuerst in den Ordner „Programme“ ziehen und von dort starten.");
    else if (!QFileInfo(QFileInfo(ort).absolutePath()).isWritable())
        g = tr("Der Ordner, in dem Tanzturnier liegt, ist für diesen Benutzer schreibgeschützt.");
#elif defined(Q_OS_WIN)
    if (!QFileInfo::exists(ort + QStringLiteral("/Uninstall.exe")))
        g = tr("Tanzturnier wurde auf diesem Rechner nicht mit dem Installer eingerichtet.");
#else
    Q_UNUSED(ort)
    g = tr("Unter Linux gibt es kein selbsttätiges Update.");
#endif
    if (grund)
        *grund = g;
    return g.isEmpty();
}

bool Updateinstallation::schreibeSkript(QString *fehler)
{
    QTemporaryFile f(QDir::tempPath() + QStringLiteral("/tanzturnier-tausch-XXXXXX") + QLatin1String(kEndung));
    f.setAutoRemove(false);
    if (!f.open() || f.write(kSkript) != qint64(sizeof kSkript - 1) || !f.flush()) {
        *fehler = tr("Das Update lässt sich nicht vorbereiten: %1").arg(f.errorString());
        return false;
    }
    m_skript = f.fileName();
    return true;
}

void Updateinstallation::bereiteVor(const QString &paket, const QString &ziel)
{
    m_paket = paket;
    m_ort = ziel.isEmpty() ? ort() : ziel;
    QString fehler;
    if (!schreibeSkript(&fehler)) {
        emit fehlgeschlagen(fehler);
        return;
    }
#ifdef Q_OS_MACOS
    m_neu = QFileInfo(m_ort).absolutePath() + QStringLiteral("/.Tanzturnier-neu.app");
    auto *p = new QProcess(this);
    m_vorbereitung = p;
    p->setProcessChannelMode(QProcess::MergedChannels);
    connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus art) {
        p->deleteLater();
        m_vorbereitung = nullptr;
        if (art == QProcess::NormalExit && code == 0) {
            emit bereit();
            return;
        }
        qWarning("Update vorbereiten: Code %d, %s", code, p->readAll().trimmed().constData());
        emit fehlgeschlagen(tr("Das Update lässt sich nicht entpacken. Die installierte Version bleibt unverändert."));
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return; // alles andere endet in finished
        p->deleteLater();
        m_vorbereitung = nullptr;
        emit fehlgeschlagen(tr("Das Update lässt sich nicht vorbereiten: %1").arg(p->errorString()));
    });
    p->start(QStringLiteral("/bin/sh"), {m_skript, QStringLiteral("vorbereiten"), m_paket, m_neu});
#else
    emit bereit(); // Windows: alles Weitere macht der Installer
#endif
}

bool Updateinstallation::starteTausch(QString *fehler, qint64 prozess)
{
    const QString pid = QString::number(prozess ? prozess : QCoreApplication::applicationPid());
    QProcess p;
    // Nicht im Programmordner stehen: Windows könnte ihn sonst nicht ersetzen.
    p.setWorkingDirectory(QDir::tempPath());
#ifdef Q_OS_WIN
    p.setProgram(QStandardPaths::findExecutable(QStringLiteral("powershell.exe")));
    p.setArguments({QStringLiteral("-NoProfile"), QStringLiteral("-ExecutionPolicy"), QStringLiteral("Bypass"),
                    QStringLiteral("-WindowStyle"), QStringLiteral("Hidden"), QStringLiteral("-File"),
                    QDir::toNativeSeparators(m_skript), QStringLiteral("-Prozess"), pid, QStringLiteral("-Installer"),
                    QDir::toNativeSeparators(m_paket), QStringLiteral("-Ziel"), QDir::toNativeSeparators(m_ort)});
    p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) { a->flags |= CREATE_NO_WINDOW; });
#else
    p.setProgram(QStringLiteral("/bin/sh"));
    p.setArguments({m_skript, QStringLiteral("tauschen"), pid, m_ort, m_neu, QFileInfo(m_paket).absolutePath()});
#endif
    p.setStandardInputFile(QProcess::nullDevice());
    p.setStandardOutputFile(QProcess::nullDevice());
    p.setStandardErrorFile(QProcess::nullDevice());
    if (!p.startDetached()) {
        if (fehler)
            *fehler = tr("Das Update lässt sich nicht starten: %1").arg(p.errorString());
        return false;
    }
    m_uebergeben = true;
    return true;
}

} // namespace tz

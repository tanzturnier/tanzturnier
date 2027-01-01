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

#ifndef Q_OS_WIN
// macOS; unter Linux nur für tst_update übersetzt. Pfade und Texte kommen nur als Argumente
// hinein, nie in den Text des Skripts. Geprüft wird, ob die Signatur zum Inhalt passt, nicht
// wer signiert hat: Sonst ließe sich nicht von ad hoc auf „Developer ID“ wechseln. Woher das
// Paket stammt, belegt die Unterschrift des Verzeichnisses (update.h).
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
tauschen) # PROZESS ZIEL NEU DMG TITEL TEXT
    prozess=$2; ziel=$3; neu=$4; dmg=$5; titel=$6; text=$7
    ordner=$(dirname "$dmg")
    i=0
    while kill -0 "$prozess" 2>/dev/null; do
        i=$((i + 1))
        if [ $i -gt 300 ]; then rm -rf "$neu"; exit 1; fi # nach 60 s aufgeben, nichts geändert
        sleep 0.2
    done
    alt="$ziel.alt-$prozess"
    getauscht=
    if [ ! -e "$ziel" ]; then # lief aus der DMG und lag noch nicht unter „Programme“
        mv "$neu" "$ziel" && getauscht=1
    elif mv "$ziel" "$alt"; then
        if mv "$neu" "$ziel"; then getauscht=1; rm -rf "$alt"; else mv "$alt" "$ziel"; fi
    fi
    rm -rf "$neu"
    if [ -z "$getauscht" ]; then # Paket aufheben, damit es von Hand weitergeht
        mkdir -p "$HOME/Downloads" && mv -f "$dmg" "$HOME/Downloads/" && dmg="$HOME/Downloads/$(basename "$dmg")"
    fi
    if [ -n "$getauscht" ] || [ "$(dirname "$dmg")" != "$ordner" ]; then
        case "$ordner" in */tanzturnier-update-*) rm -rf "$ordner" ;; esac
    fi
    # Erst das Programm: Nachts klickt niemand die Meldung weg.
    [ -n "$TANZTURNIER_UPDATE_OHNE_START" ] || [ ! -e "$ziel" ] || open "$ziel"
    rm -f "$0"
    if [ -z "$getauscht" ] && [ -z "$TANZTURNIER_UPDATE_OHNE_START" ]; then
        open -R "$dmg"
        osascript -e 'on run a' -e 'activate' -e 'display alert (item 1 of a) message (item 2 of a) as warning' -e 'end run' "$titel" "$text"
    fi
    ;;
esac
)SH";
constexpr char kEndung[] = ".sh";
#else
// Nur ASCII (Windows PowerShell 5.1). Der Installer fragt nach Administratorrechten,
// das Skript selbst laeuft ohne: Das Programm startet danach mit normalen Rechten.
#endif
// Auch auf anderen Systemen vorhanden, damit der Test es pruefen kann.
constexpr char kWindowsSkript[] = R"PS(param([int]$Prozess, [string]$Installer, [string]$Ziel, [string]$Titel, [string]$Text)
$exe = Join-Path $Ziel 'tanzturnier.exe'
# Auch ein zweites offenes Fenster desselben Programms sperrt die Dateien.
$ende = (Get-Date).AddSeconds(60)
do {
    $offen = @(Get-Process -Name 'tanzturnier' -ErrorAction SilentlyContinue | Where-Object { $_.Id -eq $Prozess -or $_.Path -eq $exe })
    if ($offen.Count) { Start-Sleep -Milliseconds 300 }
} while ($offen.Count -and (Get-Date) -lt $ende)
if (-not $offen.Count) {
    # /D muss zuletzt und ohne Anfuehrungszeichen stehen (NSIS).
    $gut = $false
    try { $gut = (Start-Process -FilePath $Installer -ArgumentList '/S', "/D=$Ziel" -Verb RunAs -Wait -PassThru).ExitCode -eq 0 } catch { }
    # Abgelehnt oder gescheitert: nicht wortlos die alte Version starten (R2-VA-2).
    if (-not $gut -and (Test-Path -LiteralPath $exe)) {
        (New-Object -ComObject WScript.Shell).Popup($Text, 0, $Titel, 48) | Out-Null
    }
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
#ifdef Q_OS_WIN
constexpr const char *kSkript = kWindowsSkript;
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

QString Updateinstallation::macZiel(const QString &ort, const QString &programme, QString *grund)
{
    QString g, ziel = ort;
    const auto beschreibbar = [](const QString &ordner) { return QFileInfo(ordner).isDir() && QFileInfo(ordner).isWritable(); };
    if (!ort.endsWith(QLatin1String(".app"))) {
        g = tr("Dieses Programm stammt nicht aus einem Paket und lässt sich deshalb nicht von selbst aktualisieren.");
    } else if (ort.contains(QLatin1String("/AppTranslocation/")) || ort.startsWith(QLatin1String("/Volumes/"))) {
        // Aus der DMG gestartet, oder macOS hält die geladene App in einem Zufallsordner, bis sie
        // jemand im Finder verschiebt. Ersetzen lässt sie sich dort nicht, unter „Programme“ schon.
        ziel = programme + QStringLiteral("/Tanzturnier.app");
        if (!beschreibbar(programme))
            g = tr("Tanzturnier läuft nicht aus dem Ordner „Programme“, und dieser Benutzer darf dort nichts ändern. "
                   "Bitte mit einem Administratorkonto Tanzturnier in den Ordner „Programme“ ziehen und von dort starten.");
    } else if (!beschreibbar(QFileInfo(ort).absolutePath())) {
        g = tr("Tanzturnier liegt im Ordner „%1“. Dieser Benutzer darf dort nichts ändern, deshalb lässt sich das Update nur "
               "herunterladen. Installieren muss es ein Benutzer mit Administratorrechten.")
                .arg(QFileInfo(ort).absolutePath());
    }
    if (grund)
        *grund = g;
    return g.isEmpty() ? ziel : QString();
}

QString Updateinstallation::macAnleitung()
{
    return tr("So geht es weiter:\n1. Tanzturnier beenden.\n2. Das Paket öffnen.\n3. Darin Tanzturnier auf „Programme“ ziehen und "
              "„Ersetzen“ wählen.\n4. Tanzturnier ab jetzt im Ordner „Programme“ starten, nicht im geöffneten Paket.");
}

QString Updateinstallation::ziel()
{
#ifdef Q_OS_MACOS
    return macZiel(ort(), QStringLiteral("/Applications"), nullptr);
#else
    return ort();
#endif
}

QByteArray Updateinstallation::skript() { return QByteArray(kSkript); }
QByteArray Updateinstallation::windowsSkript() { return QByteArray(kWindowsSkript); }

bool Updateinstallation::moeglich(const QString &ort, QString *grund)
{
    QString g;
#if defined(Q_OS_MACOS)
    macZiel(ort, QStringLiteral("/Applications"), &g);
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
    if (!f.open() || f.write(skript()) != skript().size() || !f.flush()) {
        *fehler = tr("Das Update lässt sich nicht vorbereiten: %1").arg(f.errorString());
        return false;
    }
    m_skript = f.fileName();
    return true;
}

void Updateinstallation::bereiteVor(const QString &paket, const QString &ziel)
{
    m_paket = paket;
    m_ort = ziel.isEmpty() ? Updateinstallation::ziel() : ziel;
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
                    QDir::toNativeSeparators(m_paket), QStringLiteral("-Ziel"), QDir::toNativeSeparators(m_ort),
                    QStringLiteral("-Titel"), tr("Update nicht installiert"), QStringLiteral("-Text"),
                    tr("Das Update wurde nicht installiert: Die Rückfrage von Windows wurde abgelehnt oder die Installation ist gescheitert. "
                       "Tanzturnier startet in der bisherigen Version.")});
    p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) { a->flags |= CREATE_NO_WINDOW; });
#else
    p.setProgram(QStringLiteral("/bin/sh"));
    p.setArguments({m_skript, QStringLiteral("tauschen"), pid, m_ort, m_neu, m_paket, tr("Update nicht installiert"),
                    tr("macOS hat den Austausch des Programms nicht zugelassen, die bisherige Version bleibt.") + QLatin1Char(' ')
                        + tr("Das Paket liegt im Ordner „Downloads“.") + QStringLiteral("\n\n") + macAnleitung()});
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

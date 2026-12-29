# Installiert die Entwicklungs-Abhaengigkeiten fuer Tanzturnier unter Windows.
# UNGETESTET: auf macOS geschrieben, unter Windows noch nie gelaufen.
# Bewusst nur ASCII (Windows PowerShell 5.1 liest Dateien ohne BOM nicht als UTF-8).
#
# Was installiert wird - alles direkt vom Hersteller, nichts liegt im Projekt:
#   1. Visual Studio 2022 Build Tools mit C++ (ueber winget, Quelle Microsoft)
#   2. CMake (ueber winget, Quelle Kitware)
#   2b. NSIS fuer den Installer (ueber winget, Quelle NSIS-Projekt)
#   2c. Git fuer die Versionsnummer (ueber winget, Quelle Git-Projekt)
#   2d. clang fuer die OMT-Bibliotheken im Paket (ueber winget, Quelle LLVM-Projekt)
#   3. Qt: der Online-Installer der Qt Company wird von download.qt.io geladen, seine
#      Signatur geprueft und dann GESTARTET. Die Auswahl der Bausteine und die Anmeldung
#      mit dem Qt-Konto machst du selbst im Installer (siehe Liste, die das Skript ausgibt).
#      OpenSSL 3 kommt ebenfalls ueber den Qt-Installer (Tools > OpenSSL Toolkit).
#   4. libcurl mit libssh2 fuer das Hochladen (SFTP/FTPES): vcpkg (Quelle Microsoft,
#      github.com/microsoft/vcpkg) nach C:\vcpkg bzw. %VCPKG_ROOT%, dann
#      vcpkg install curl[ssh,ssl]:<triplet>. Optional - ohne baut das
#      Projekt ohne Hochladen.
#      Liegt in C:\Qt schon eine Installation (z. B. das ARM64-Kit), startet das Skript
#      stattdessen C:\Qt\MaintenanceTool.exe: der Online-Installer verweigert einen
#      Ordner, in dem schon Qt liegt.
# Lizenzbedingungen bestaetigst du selbst in winget bzw. im jeweiligen Installer;
# das Skript nimmt nichts stillschweigend an. Was schon da ist, wird uebersprungen.
#
# Aufruf (PowerShell):
#   powershell -ExecutionPolicy Bypass -File <Pfad>\paket\windows\abhaengigkeiten.ps1
# Optional:
#   -NurPruefen        nichts installieren, nur zeigen, was fehlt
#   -Architektur ARM64   Vorgabe: x64, auch auf Windows fuer ARM
[CmdletBinding()]
param(
    [ValidateSet('x64', 'ARM64')][string]$Architektur = 'x64',
    [switch]$NurPruefen
)
$ErrorActionPreference = 'Continue'
function Titel([string]$t) { Write-Host ''; Write-Host "==== $t ====" -ForegroundColor Cyan }

$os = Get-CimInstance Win32_OperatingSystem
# Schreibweise vereinheitlichen: CMake unterscheidet -A arm64 und -A ARM64 (Bauordner)
if ($Architektur -eq 'ARM64') { $Architektur = 'ARM64' } elseif ($Architektur -eq 'x64') { $Architektur = 'x64' }
if ($Architektur -eq 'ARM64') {
    $QtKit = 'msvc*_arm64'; $VsKomp = 'Microsoft.VisualStudio.Component.VC.Tools.ARM64'
    $SslName = 'Win_arm64'; $QtDatei = 'qt-online-installer-windows-arm64-online.exe'; $QtKitName = 'MSVC 2022 ARM64'
} else {
    $QtKit = 'msvc*_64'; $VsKomp = 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64'
    $SslName = 'Win_x64'; $QtDatei = 'qt-online-installer-windows-x64-online.exe'; $QtKitName = 'MSVC 2022 64-bit'
}
Write-Host ("Windows: {0} (Build {1}, {2}) - Zielarchitektur {3}" -f $os.Caption, $os.BuildNumber, $os.OSArchitecture, $Architektur)

$winget = (Get-Command winget -ErrorAction SilentlyContinue).Source
if (-not $winget) {
    Write-Host 'winget fehlt. Bitte "App-Installer" aus dem Microsoft Store installieren und neu starten.' -ForegroundColor Yellow
}

# ---------- 1. Visual Studio Build Tools mit C++ ----------
Titel '1. Visual Studio C++-Werkzeuge'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsPfad = $null
if (Test-Path $vswhere) { $vsPfad = & $vswhere -latest -products * -requires $VsKomp -property installationPath }
if ($vsPfad) { Write-Host "vorhanden: $vsPfad" -ForegroundColor Green }
elseif ($NurPruefen) { Write-Host "FEHLT (Baustein $VsKomp)" -ForegroundColor Yellow }
elseif ($winget) {
    Write-Host 'Installiere Visual Studio 2022 Build Tools (mehrere GB, dauert). Windows fragt nach Administratorrechten.'
    $zusatz = "--passive --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended --add $VsKomp"
    & $winget install --exact --id Microsoft.VisualStudio.2022.BuildTools --source winget --override $zusatz
    Write-Host "winget-Exitcode: $LASTEXITCODE"
}

# ---------- 2. CMake ----------
Titel '2. CMake'
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) { $cmake = @("$env:ProgramFiles\CMake\bin\cmake.exe", 'C:\Qt\Tools\CMake_64\bin\cmake.exe') | Where-Object { Test-Path $_ } | Select-Object -First 1 }
if ($cmake) { Write-Host ("vorhanden: {0} ({1})" -f $cmake, (& $cmake --version | Select-Object -First 1)) -ForegroundColor Green }
elseif ($NurPruefen) { Write-Host 'FEHLT' -ForegroundColor Yellow }
elseif ($winget) {
    & $winget install --exact --id Kitware.CMake --source winget
    Write-Host "winget-Exitcode: $LASTEXITCODE"
}

# ---------- 2b. NSIS ----------
Titel '2b. NSIS (Installer)'
$nsis = (Get-Command makensis -ErrorAction SilentlyContinue).Source
if (-not $nsis) { $nsis = @("${env:ProgramFiles(x86)}\NSIS\makensis.exe", "$env:ProgramFiles\NSIS\makensis.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1 }
if ($nsis) { Write-Host "vorhanden: $nsis" -ForegroundColor Green }
elseif ($NurPruefen) { Write-Host 'FEHLT' -ForegroundColor Yellow }
elseif ($winget) {
    & $winget install --exact --id NSIS.NSIS --source winget
    Write-Host "winget-Exitcode: $LASTEXITCODE"
}

# ---------- 2c. Git ----------
Titel '2c. Git (Versionsnummer)'
$git = (Get-Command git -ErrorAction SilentlyContinue).Source
if ($git) { Write-Host "vorhanden: $git" -ForegroundColor Green }
elseif ($NurPruefen) { Write-Host 'FEHLT' -ForegroundColor Yellow }
elseif ($winget) {
    & $winget install --exact --id Git.Git --source winget
    Write-Host "winget-Exitcode: $LASTEXITCODE"
}

# ---------- 2d. clang ----------
Titel '2d. clang (OMT-Bibliotheken im Paket)'
$clang = @((Get-Command clang++ -ErrorAction SilentlyContinue).Source, "$env:ProgramFiles\LLVM\bin\clang++.exe")
if ($vsPfad) { $clang += Join-Path $vsPfad 'VC\Tools\Llvm\x64\bin\clang++.exe' }
$clang = $clang | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if ($clang) { Write-Host "vorhanden: $clang" -ForegroundColor Green }
elseif ($NurPruefen) { Write-Host 'FEHLT (nur fuer bauen.ps1, dort geht auch -OhneOmt)' -ForegroundColor Yellow }
elseif ($winget) {
    & $winget install --exact --id LLVM.LLVM --source winget
    Write-Host "winget-Exitcode: $LASTEXITCODE"
}

# ---------- 3. Qt und OpenSSL ----------
Titel '3. Qt und OpenSSL 3'
$qt = Get-ChildItem 'C:\Qt' -Directory -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -match '^6\.\d+\.\d+$' } | Sort-Object { [version]$_.Name } -Descending |
    ForEach-Object { Get-ChildItem $_.FullName -Directory -Filter $QtKit } | Select-Object -First 1 -ExpandProperty FullName
$qtFehlt = @()
if ($qt) {
    Write-Host "Qt vorhanden: $qt" -ForegroundColor Green
    foreach ($m in @('Qt6WebSockets', 'Qt6Multimedia')) {
        if (-not (Test-Path (Join-Path $qt "bin\$m.dll"))) { $qtFehlt += $m }
    }
} else { $qtFehlt += "Qt-Kit $QtKitName" }
# Dieselben Orte wie in erstbau.ps1: Qt-Tools oder Installer von slproweb.com (winget ShiningLight.OpenSSL.Dev)
$sslKand = if ($Architektur -eq 'ARM64') { @("C:\Qt\Tools\OpenSSLv3\$SslName", "$env:ProgramFiles\OpenSSL-Win64-ARM", 'C:\OpenSSL-Win64-ARM') }
           else { @("C:\Qt\Tools\OpenSSLv3\$SslName", "$env:ProgramFiles\OpenSSL-Win64", 'C:\OpenSSL-Win64') }
$ssl = $sslKand | Where-Object { Test-Path (Join-Path $_ 'include\openssl\ssl.h') } | Select-Object -First 1
if ($ssl) { Write-Host "OpenSSL vorhanden: $ssl" -ForegroundColor Green }
else { $qtFehlt += 'OpenSSL Toolkit' }

if ($qtFehlt.Count -eq 0) { Write-Host 'Qt und OpenSSL vollstaendig.' -ForegroundColor Green }
else {
    Write-Host ('Es fehlt: ' + ($qtFehlt -join ', ')) -ForegroundColor Yellow
    Write-Host ''
    # Bestehende Qt-Installation: Bausteine kommen ueber das Wartungsprogramm dazu
    $wartung = 'C:\Qt\MaintenanceTool.exe'
    $hatQt = Test-Path $wartung
    if ($hatQt) {
        # Vorhandene Qt-Versionen (beliebiges Kit), damit das neue Kit zur selben Version kommt
        $vorh = Get-ChildItem 'C:\Qt' -Directory -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -match '^6\.\d+\.\d+$' } | Sort-Object { [version]$_.Name } -Descending |
            Select-Object -ExpandProperty Name
        Write-Host 'In C:\Qt liegt schon eine Qt-Installation. Der Online-Installer lehnt diesen Ordner ab;'
        Write-Host 'deshalb startet gleich das Qt-Wartungsprogramm (MaintenanceTool).'
        Write-Host 'Dort: anmelden > "Komponenten hinzufuegen oder entfernen" und ankreuzen:'
        if ($vorh) { Write-Host ("  (vorhandene Qt-Version: {0} - das neue Kit am besten in derselben Version)" -f ($vorh -join ', ')) }
        Write-Host "  [x] Qt > Qt $(if ($vorh) { @($vorh)[0] } else { '6.x' }) > $QtKitName"
    } else {
        Write-Host 'Im Qt-Installer bitte auswaehlen (Installationsordner C:\Qt lassen):'
        Write-Host "  [x] Qt > Qt 6.x (neueste 6.8 oder neuer) > $QtKitName"
    }
    Write-Host '  [x] Qt > Qt 6.x > Additional Libraries > Qt WebSockets'
    Write-Host '  [x] Qt > Qt 6.x > Additional Libraries > Qt Multimedia'
    Write-Host '  [x] Build Tools / Tools > OpenSSL Toolkit (Version 3)'
    Write-Host '  (CMake und Ninja unter Tools sind nicht noetig, schaden aber nicht.)'
    if ($hatQt) {
        Write-Host "Fehlt `"$QtKitName`" in der Liste: rechts den Filter auf `"Archive`" stellen und neu laden."
        Write-Host 'Hilft das nicht: Online-Installer der Zielarchitektur in einen ANDEREN Ordner installieren'
        Write-Host '(z. B. C:\Qt-x64) und erstbau.ps1 dann mit -QtRoot und -OpenSslRoot auf diesen Ordner starten.'
    } else {
        Write-Host 'Bei "Custom Installation" bleiben; die Anmeldung mit dem Qt-Konto machst du im Installer.'
    }
    if ((-not $NurPruefen) -and $hatQt) {
        $sig = Get-AuthenticodeSignature $wartung
        $wer = $sig.SignerCertificate.Subject
        Write-Host ''
        Write-Host "Signatur MaintenanceTool: $($sig.Status) - $wer"
        if ($sig.Status -eq 'Valid' -and $wer -match 'Qt Company') {
            Write-Host 'Starte das Qt-Wartungsprogramm. Das Skript wartet, bis es geschlossen ist.'
            Start-Process -FilePath $wartung -Wait
        } else {
            Write-Host 'Signatur NICHT wie erwartet (gueltig und von der Qt Company) - Wartungsprogramm wird NICHT gestartet.' -ForegroundColor Red
            Write-Host "Bitte $wartung selbst pruefen und starten."
        }
    } elseif (-not $NurPruefen) {
        $ziel = Join-Path $env:TEMP $QtDatei
        $url = "https://download.qt.io/official_releases/online_installers/$QtDatei"
        Write-Host ''
        Write-Host "Lade $url"
        try {
            [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
            Invoke-WebRequest -Uri $url -OutFile $ziel -UseBasicParsing
            $sig = Get-AuthenticodeSignature $ziel
            $wer = $sig.SignerCertificate.Subject
            Write-Host "Signatur: $($sig.Status) - $wer"
            if ($sig.Status -eq 'Valid' -and $wer -match 'Qt Company') {
                Write-Host 'Starte den Qt-Installer. Das Skript wartet, bis er geschlossen ist.'
                Start-Process -FilePath $ziel -Wait
            } else {
                Write-Host 'Signatur NICHT wie erwartet (gueltig und von der Qt Company) - Installer wird NICHT gestartet.' -ForegroundColor Red
                Write-Host "Datei liegt unter $ziel; bitte von https://www.qt.io/download-qt-installer selbst laden."
            }
        } catch {
            Write-Host "Herunterladen fehlgeschlagen: $($_.Exception.Message)" -ForegroundColor Red
            Write-Host 'Bitte den Installer von https://www.qt.io/download-qt-installer selbst laden.'
        }
    }
}

# ---------- 4. libcurl (Hochladen) ----------
Titel '4. libcurl mit SFTP/FTPS (vcpkg, optional)'
$Triplet = if ($Architektur -eq 'ARM64') { 'arm64-windows' } else { 'x64-windows' }
$VcpkgRoot = if ($env:VCPKG_ROOT) { $env:VCPKG_ROOT } else { 'C:\vcpkg' }
$CurlKopf = Join-Path $VcpkgRoot "installed\$Triplet\include\curl\curl.h"
if (Test-Path $CurlKopf) { Write-Host "vorhanden: $VcpkgRoot\installed\$Triplet" -ForegroundColor Green }
elseif ($NurPruefen) { Write-Host "FEHLT ($CurlKopf) - ohne wird ohne Hochladen gebaut" -ForegroundColor Yellow }
else {
    $git = (Get-Command git -ErrorAction SilentlyContinue).Source
    if (-not (Test-Path (Join-Path $VcpkgRoot 'vcpkg.exe'))) {
        if (-not $git) {
            Write-Host 'git fehlt (winget install --exact --id Git.Git). vcpkg wird nicht eingerichtet.' -ForegroundColor Yellow
        } else {
            Write-Host "Richte vcpkg in $VcpkgRoot ein (Quelle: github.com/microsoft/vcpkg)."
            & $git clone https://github.com/microsoft/vcpkg $VcpkgRoot
            & (Join-Path $VcpkgRoot 'bootstrap-vcpkg.bat') -disableMetrics
        }
    }
    $vcpkg = Join-Path $VcpkgRoot 'vcpkg.exe'
    if (Test-Path $vcpkg) {
        Write-Host "Baue curl mit libssh2 fuer $Triplet (dauert einige Minuten)."
        & $vcpkg install "curl[ssh,ssl]:$Triplet"
        Write-Host "vcpkg-Exitcode: $LASTEXITCODE"
    }
}

Titel 'Weiter'
Write-Host 'Danach in einer NEUEN PowerShell (damit der Suchpfad stimmt):'
Write-Host "  powershell -ExecutionPolicy Bypass -File `"$PSScriptRoot\erstbau.ps1`" -Architektur $Architektur"
Write-Host 'erstbau.ps1 prueft alle Voraussetzungen noch einmal und sagt genau, was noch fehlt.'

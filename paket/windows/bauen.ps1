# Baut Tanzturnier unter Windows und packt ein ZIP mit allen nötigen DLLs.
# Läuft bei jedem Paketbau in GitHub Actions (.github/workflows/paket.yml).
#
# Voraussetzungen:
#   - Visual Studio 2022 (Workload "Desktopentwicklung mit C++") ODER MinGW aus dem Qt-Installer
#   - Qt >= 6.8 (Kit msvc2022_64 bzw. mingw_64) mit den Modulen
#     Qt Core/Gui/Widgets/PrintSupport/Network sowie den Zusatzmodulen
#     "Qt WebSockets"
#   - CMake >= 3.21 und Ninja (beides auch im Qt-Installer unter "Tools" oder per winget)
#   - Git im Suchpfad (Versionsnummer = Zeitpunkt des Commits)
#   - fuer das Hochladen (SFTP/FTPES): libcurl mit libssh2 aus vcpkg,
#     vcpkg install curl[ssh,ssl]:x64-windows  (nur zum MSVC-Kit passend;
#     ohne -CurlRoot bzw. VCPKG_ROOT wird ohne Hochladen gebaut)
#   - fuer OMT (paket\omt\bauen.ps1): Visual Studio 2022 und clang (winget install LLVM.LLVM
#     oder der Baustein "C++-Clang-Compiler fuer Windows"); das .NET SDK laedt das Skript selbst
#
# Aufruf (PowerShell, im Projektordner):
#   .\paket\windows\bauen.ps1 -QtRoot C:\Qt\6.8.3\msvc2022_64
#   .\paket\windows\bauen.ps1 -QtRoot C:\Qt\6.8.3\mingw_64 -Kit mingw
#   .\paket\windows\bauen.ps1 -QtRoot ... -OhneTests        # nur bauen und packen
#   .\paket\windows\bauen.ps1 -QtRoot ... -OhneOmt          # ohne libomt und libvmx (braucht dann kein clang)
#   .\paket\windows\bauen.ps1 -QtRoot ... -CurlRoot C:\vcpkg\installed\x64-windows
# Erzeugt immer ZIP und Installer; dafuer muss NSIS (makensis.exe) installiert sein.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$QtRoot,
    [ValidateSet('msvc', 'mingw')][string]$Kit = 'msvc',
    [switch]$OhneTests,
    [switch]$OhneOmt,
    [string]$CurlRoot = $(if ($env:VCPKG_ROOT) { Join-Path $env:VCPKG_ROOT 'installed\x64-windows' } else { 'C:\vcpkg\installed\x64-windows' }),
    [switch]$Installer   # ohne Wirkung, der Installer wird immer erzeugt (fuer alte Aufrufe)
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'laufzeit.ps1')

$Wurzel = Resolve-Path (Join-Path $PSScriptRoot '..\..')
Set-Location $Wurzel
$env:QT_ROOT = $QtRoot
# Qt-DLLs müssen für ctest und windeployqt im Suchpfad liegen.
$env:PATH = "$QtRoot\bin;$env:PATH"
$MitCurl = ($Kit -eq 'msvc') -and (Test-Path (Join-Path $CurlRoot 'include\curl\curl.h'))
if ($MitCurl) { $env:PATH = "$(Join-Path $CurlRoot 'bin');$env:PATH" }
else { Write-Warning "libcurl (SFTP/FTPES) nicht unter $CurlRoot - es wird OHNE Hochladen gebaut." }

if ($Kit -eq 'msvc') {
    $Preset = 'windows'          # Visual Studio 2022, mehrere Konfigurationen
    $Konfig = 'Release'
    $BinDir = Join-Path $Wurzel 'build\windows'
    $Exe = Join-Path $BinDir 'src\app\Release\tanzturnier.exe'
} else {
    $Preset = 'windows-mingw'    # Ninja + MinGW (g++ muss im PATH sein, z. B. C:\Qt\Tools\mingw1310_64\bin)
    $Konfig = $null
    $BinDir = Join-Path $Wurzel 'build\windows-mingw'
    $Exe = Join-Path $BinDir 'src\app\tanzturnier.exe'
}

if ($MitCurl) { cmake --preset $Preset -DTANZTURNIER_PAKET=ON "-DCURL_ROOT=$CurlRoot" -DTANZTURNIER_UPLOAD=ON } else { cmake --preset $Preset -DTANZTURNIER_PAKET=ON }
if ($LASTEXITCODE) { throw 'Konfigurieren fehlgeschlagen' }

# Wie erstbau.ps1: auch die Dateien innerhalb eines Ziels parallel, insgesamt hoechstens so viele Compiler wie Kerne.
if ($Konfig) { cmake --build --preset $Preset --config $Konfig --parallel -- /v:minimal /p:UseMultiToolTask=true /p:EnforceProcessCountAcrossBuilds=true } else { cmake --build --preset $Preset }
if ($LASTEXITCODE) { throw 'Bauen fehlgeschlagen' }

if (-not $OhneTests) {
    # Kein 'offscreen': diese Plattform hat unter Windows keine Schriften, Druck- und Layoutpruefungen waeren falsch.
    $env:QT_QPA_PLATFORM = 'windows'
    if ($Konfig) { ctest --preset $Preset -C $Konfig } else { ctest --preset $Preset }
    if ($LASTEXITCODE) { throw 'Tests fehlgeschlagen' }
    # Die Anwendung ist ein GUI-Programm (WIN32): Ausgabe nicht sichtbar, nur der Rückgabewert zählt.
    $Protokoll = Join-Path $BinDir 'selbsttest.txt'
    $p = Start-Process -FilePath $Exe -ArgumentList '--selbsttest', '--protokoll', "`"$Protokoll`"" -Wait -PassThru
    if ($p.ExitCode -ne 0) {
        if (Test-Path $Protokoll) { Get-Content $Protokoll -Tail 60 -Encoding UTF8 }
        throw "Selbsttest fehlgeschlagen (Exitcode $($p.ExitCode))"
    }
    Remove-Item Env:QT_QPA_PLATFORM
}

# Paketordner: Programm + Qt-DLLs + Plugins
$Version = (Select-String -Path (Join-Path $BinDir 'CMakeCache.txt') -Pattern '^CMAKE_PROJECT_VERSION:STATIC=(.*)$').Matches.Groups[1].Value
if (-not $Version) { $Version = 'unbekannt' }
$Name = "tanzturnier-$Version-windows-x64-$Kit"
$Stage = Join-Path $BinDir "paket\$Name"
if (Test-Path (Split-Path $Stage)) { Remove-Item -Recurse -Force (Split-Path $Stage) }
New-Item -ItemType Directory -Force $Stage | Out-Null
Copy-Item $Exe $Stage
Copy-Item (Join-Path (Split-Path $Exe) 'Tanzturnier Check-in.exe') $Stage # startet tanzturnier.exe --checkin
# Zeilennummern fuer Absturzberichte, kommen in kein Paket (docs/diagnose.md)
$Symbole = [IO.Path]::ChangeExtension($Exe, 'pdb')
if ($Kit -eq 'msvc') { Compress-Archive -Path $Symbole, $Exe -DestinationPath (Join-Path $BinDir "$Name-Symbole.zip") -Force }

$Deploy = Join-Path $QtRoot 'bin\windeployqt.exe'
# --no-system-d3d-compiler: Die Videoausgabe (Direct3D 11) nimmt die d3dcompiler_47.dll aus Windows 10/11.
& $Deploy --release --no-translations --no-system-d3d-compiler --no-opengl-sw (Join-Path $Stage 'tanzturnier.exe')
if ($LASTEXITCODE) { throw 'windeployqt fehlgeschlagen' }
# Hintergrundvideo der Videoausgabe: Qt Multimedia mit seinem FFmpeg (LGPL).
foreach ($m in 'multimedia\ffmpegmediaplugin.dll', 'avcodec-*.dll', 'avformat-*.dll', 'avutil-*.dll', 'swscale-*.dll', 'swresample-*.dll') {
    if (-not (Get-ChildItem (Join-Path $Stage $m) -ErrorAction SilentlyContinue)) { throw "$m fehlt im Paket (Qt-Zusatzmodul Qt Multimedia)" }
}
# WinUI-Laufzeit (cmake/WinUI.cmake); ohne sie startet das Programm nicht. MinGW-Bau: keine.
foreach ($w in Get-ChildItem (Join-Path $BinDir 'winui') -Directory -Filter 'laufzeit-*' -ErrorAction SilentlyContinue) {
    Copy-Item (Join-Path $w.FullName '*') $Stage -Recurse -Force
}
Copy-Item (Join-Path $PSScriptRoot 'LIESMICH.txt') $Stage # fuer Anwender
# Lizenztexte fremder Bestandteile (vom Bau neben das Programm gelegt, docs/lizenzen-dritter.md)
Copy-Item (Join-Path (Split-Path $Exe) 'Lizenzen') $Stage -Recurse -Force
# libcurl und Abhaengigkeiten aus vcpkg (Hochladen per SFTP/FTPES); NSIS packt den ganzen Ordner.
if ($MitCurl) {
    foreach ($m in 'libcurl*.dll', 'libssh2*.dll', 'libcrypto*.dll', 'libssl*.dll', 'zlib*.dll', 'libz.dll', 'z.dll', 'nghttp2*.dll') {
        Get-ChildItem (Join-Path $CurlRoot 'bin') -Filter $m -ErrorAction SilentlyContinue | Copy-Item -Destination $Stage -Force
    }
    if (-not (Get-ChildItem $Stage -Filter 'libcurl*.dll')) { throw 'libcurl*.dll fehlt im Paket' }
}
# OMT (Videoausgabe ueber das Netz): laedt das Programm zur Laufzeit aus seinem Ordner.
if (-not $OhneOmt) {
    $Omt = Join-Path $Wurzel 'build\omt'
    & (Join-Path $Wurzel 'paket\omt\bauen.ps1') -Ziel $Omt
    Copy-Item (Join-Path $Omt 'libomt.dll'), (Join-Path $Omt 'libvmx.dll') $Stage
}
# OpenSSL und Microsoft-Laufzeit: auf dem Baurechner meist vorhanden, auf fremden Rechnern nicht.
if (-not (Get-ChildItem $Stage -Filter 'libcrypto-3*.dll')) { Copy-OpenSslDll $Stage (Join-Path $BinDir 'CMakeCache.txt') }
if ($Kit -eq 'msvc') { "Microsoft-Laufzeit: $(Copy-MsvcLaufzeit $Stage 'x64')" }

# Eigene Programme und die selbst gebauten OMT-Bibliotheken; die Dateien von Qt und Microsoft sind schon
# signiert. Wenige Dateien, weil Certum die Signaturen je Monat begrenzt. Ohne Zertifikat geschieht nichts.
$Signieren = Join-Path $PSScriptRoot 'signieren.ps1'
$Eigene = @('tanzturnier.exe', 'Tanzturnier Check-in.exe', 'libomt.dll', 'libvmx.dll' | ForEach-Object { Join-Path $Stage $_ } | Where-Object { Test-Path $_ })
& $Signieren @Eigene

$Zip = Join-Path $BinDir "$Name.zip"
if (Test-Path $Zip) { Remove-Item $Zip }
Compress-Archive -Path $Stage -DestinationPath $Zip
"Paket: $Zip ({0:N1} MB)" -f ((Get-Item $Zip).Length / 1MB)

if ($true) {
    $makensis = (Get-Command makensis -ErrorAction SilentlyContinue).Source
    if (-not $makensis) { $makensis = @("${env:ProgramFiles(x86)}\NSIS\makensis.exe", "$env:ProgramFiles\NSIS\makensis.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1 }
    if (-not $makensis) { throw 'NSIS makensis.exe nicht gefunden (winget install --exact --id NSIS.NSIS).' }
    $InstallerPfad = Join-Path $BinDir "$Name-Installer.exe"
    if (Test-Path $InstallerPfad) { Remove-Item $InstallerPfad }
    $Skript = Join-Path $Wurzel 'paket\windows\tanzturnier.nsi'
    # Uninstall.exe entsteht erst in NSIS, deshalb ruft das NSIS-Skript signieren.ps1 selbst auf.
    $Signatur = if ($env:TANZTURNIER_SIGNATUR) { @("/DSIGNIEREN=$Signieren", "/DPOWERSHELL=$((Get-Process -Id $PID).Path)") } else { @() }
    & $makensis /INPUTCHARSET UTF8 @Signatur "/DAPP_DIR=$Stage" "/DOUT_FILE=$InstallerPfad" $Skript
    if ($LASTEXITCODE) { throw 'NSIS-Installer konnte nicht erzeugt werden' }
    & $Signieren $InstallerPfad
    "Installer: $InstallerPfad ({0:N1} MB)" -f ((Get-Item $InstallerPfad).Length / 1MB)
    # Stehen FTP-Daten in .env: nach download.tanzturnier.app hochladen (docs/updates.md)
    $Ablage = Join-Path $BinDir $(if ($Konfig) { "src\update\$Konfig\paketablage.exe" } else { 'src\update\paketablage.exe' })
    & $Ablage --system windows-x64 --version $Version $InstallerPfad
    if ($LASTEXITCODE) { throw 'Hochladen fehlgeschlagen, der Installer liegt nur auf diesem Rechner' }
}

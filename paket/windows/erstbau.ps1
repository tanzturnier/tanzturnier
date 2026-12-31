# Erster Bau und Pruefung von Tanzturnier unter Windows, mit Protokoll.
# UNGETESTET: auf macOS geschrieben, unter Windows noch nie gelaufen.
# Bewusst nur ASCII (Windows PowerShell 5.1 liest Dateien ohne BOM nicht als UTF-8).
#
# Was das Skript tut:
#   1. Voraussetzungen suchen (CMake, Visual Studio C++, Qt-MSVC-Kit, OpenSSL 3) und melden, was fehlt;
#      libcurl mit SFTP/FTPS (vcpkg) ist optional - ohne wird OHNE Hochladen gebaut
#   2. konfigurieren und bauen - in einem LOKALEN Ordner, nicht auf der Netzfreigabe
#   3. nur mit -MitTests: alle Tests (ctest) und den Selbsttest der Anwendung ausfuehren
#   4. nur mit -MitTests: Start, Arbeitsspeicher und Videoausgabe messen
#   5. alles in  <Quellordner>\build\windows-protokoll\  schreiben (dort liest es der Mac mit)
#   6. lauffaehige Kopie und Installer (NSIS) in <Quellordner>\build\ legen
#   7. wenn alles gruen ist (Tests nur mit -MitTests) und FTP-Daten in .env stehen: Installer nach
#      download.tanzturnier.app hochladen und als Update anbieten (docs/updates.md);
#      abschalten mit  $env:TANZTURNIER_HOCHLADEN = '0'
# Es installiert nichts, aendert nichts am System und bricht nicht beim ersten Fehler ab.
#
# Aufruf (PowerShell):
#   powershell -ExecutionPolicy Bypass -File <Pfad>\paket\windows\erstbau.ps1
# Optional:
#   -QtRoot C:\Qt\6.8.3\msvc2022_64     Qt-Kit, falls nicht automatisch gefunden
#   -OpenSslRoot C:\Qt\Tools\OpenSSLv3\Win_x64
#   -CurlRoot C:\vcpkg\installed\x64-windows   libcurl mit libssh2 (Vorgabe: %VCPKG_ROOT% bzw. C:\vcpkg)
#   -Architektur ARM64                  Vorgabe: x64, auch auf Windows fuer ARM (laeuft dort emuliert);
#                                       ARM64 nur auf ausdruecklichen Wunsch
#   -BauOrdner D:\bau\tanzturnier       Vorgabe: %LOCALAPPDATA%\tanzturnier-bau-x64 bzw. ...-bau (ARM64)
#   -Frisch                             Bauordner vorher leeren
#   -MitTests                           auch pruefen und messen; rote Tests verhindern das Hochladen
[CmdletBinding()]
param(
    [string]$QtRoot = $env:QT_ROOT,
    [string]$OpenSslRoot = $env:OPENSSL_ROOT_DIR,
    [string]$CurlRoot = '',
    [string]$BauOrdner = '',
    [ValidateSet('x64', 'ARM64')][string]$Architektur = 'x64',
    [switch]$Frisch,
    [switch]$MitTests
)
$ErrorActionPreference = 'Continue'

$Quelle = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).ProviderPath
$ProtOrdner = Join-Path $Quelle 'build\windows-protokoll'
New-Item -ItemType Directory -Force $ProtOrdner | Out-Null
$Zeit = Get-Date -Format 'yyyyMMdd-HHmmss'
$Bericht = Join-Path $ProtOrdner "bericht-$Zeit.txt"
$Ergebnis = [ordered]@{}

function Sag([string]$t) { Add-Content -Path $Bericht -Value $t -Encoding UTF8; Write-Host $t }
function Abschnitt([string]$t) { Sag ''; Sag "==== $t ===="; }
# Fortschrittszeile in der Konsole (nicht im Bericht). Ein eigener Runspace zeichnet sie zweimal je
# Sekunde, damit die Uhr auch weiterlaeuft, wenn das Programm minutenlang nichts ausgibt.
$ZeichneFortschritt = {
    param($s)
    while (-not $s.Ende) {
        $zeit = '{0:00}:{1:00}' -f [math]::Floor($s.Uhr.Elapsed.TotalMinutes), $s.Uhr.Elapsed.Seconds
        if ($s.Gesamt -gt 0) {
            $anteil = [math]::Min(1.0, $s.Fertig / $s.Gesamt)
            $voll = [int][math]::Floor($anteil * 25)
            $z = '[{0}{1}] {2,3:N0} %  {3}/{4} {5}' -f ('#' * $voll), ('-' * (25 - $voll)), [math]::Floor($anteil * 100), $s.Fertig, $s.Gesamt, $s.Einheit
        } else { $z = $s.Name }
        if ($s.Dateien -gt 0) { $z += "  $($s.Dateien) Dateien" }
        $z += "  $zeit  $($s.Aktuell)"
        try { $breite = [Console]::WindowWidth - 1 } catch { $breite = 79 }
        if ($breite -lt 20) { $breite = 79 }
        if ($z.Length -gt $breite) { $z = $z.Substring(0, $breite) }
        [Console]::Write("`r" + $z.PadRight($breite))
        Start-Sleep -Milliseconds 500
    }
    try { $breite = [Console]::WindowWidth - 1 } catch { $breite = 79 }
    if ($breite -lt 20) { $breite = 79 }
    [Console]::Write("`r" + (' ' * $breite) + "`r")
}
# Liest aus einer Ausgabezeile von MSBuild, CMake oder ctest den Stand ab.
function Werte-Aus([string]$t, $s) {
    if ($t -match '^\s*(\d+)/(\d+) Test\s+#') { $s.Fertig = [int]$Matches[1]; $s.Gesamt = [int]$Matches[2] }   # ctest
    elseif ($t -match '^\s*Start\s+\d+: (\S+)') { $s.Aktuell = $Matches[1] }
    elseif ($t -match '^\s*(?:\d+>)?(\S+)\.vcxproj -> ') { $s.Fertig++; $s.Aktuell = "$($Matches[1]) fertig" }   # MSBuild: Ziel fertig
    elseif ($t -match '^\s*(?:\d+>)?([\w\-]+\.(?:cpp|cxx|cc|c|rc))\s*$') { $s.Dateien++; $s.Aktuell = $Matches[1] }
    elseif ($t -match 'Automatic MOC for target (\S+)') { $s.Aktuell = "MOC $($Matches[1])" }
    elseif ($t -match '^\s*-- (.+)$') { $s.Aktuell = "CMake: $($Matches[1])" }
}
# Anzahl der Ziele, fuer die MSBuild am Ende "name.vcxproj -> Datei" meldet (auch wenn sie schon aktuell sind).
function Zaehle-Ziele([string]$Ordner) {
    $alle = Join-Path $Ordner 'ALL_BUILD.vcxproj'
    if (-not (Test-Path $alle)) { return 0 }
    $n = 0
    foreach ($m in (Select-String -Path $alle -Pattern '<ProjectReference Include="([^"]+)"')) {
        $datei = $m.Matches[0].Groups[1].Value
        if ((Test-Path $datei) -and -not (Select-String -Path $datei -Pattern '<ConfigurationType>Utility<' -Quiet)) { $n++ }
    }
    return $n
}
# Fuehrt ein Programm aus, schreibt die ganze Ausgabe in eine eigene Datei und die letzten Zeilen in den Bericht.
# Waehrenddessen steht der Fortschritt in der Konsole; $Gesamt = Anzahl der Ziele, 0 = unbekannt (nur Uhr und Taetigkeit).
function Lauf([string]$Name, [string]$Exe, [string[]]$Arg, [int]$Gesamt = 0, [string]$Einheit = '') {
    $log = Join-Path $ProtOrdner "$Name-$Zeit.log"
    $uhr = [Diagnostics.Stopwatch]::StartNew()
    $stand = [hashtable]::Synchronized(@{ Name = $Name; Gesamt = $Gesamt; Einheit = $Einheit; Fertig = 0; Dateien = 0; Aktuell = ''; Uhr = $uhr; Ende = $false })
    $anzeige = $null
    if (-not [Console]::IsOutputRedirected) {
        $anzeige = [powershell]::Create().AddScript($ZeichneFortschritt).AddArgument($stand)
        $lauf = $anzeige.BeginInvoke()
    }
    try {
        & $Exe @Arg *>&1 | ForEach-Object { Werte-Aus "$_" $stand; $_ } | Out-File $log
        $code = $LASTEXITCODE
    } finally {
        $stand.Ende = $true
        if ($anzeige) { $null = $anzeige.EndInvoke($lauf); $anzeige.Dispose() }
    }
    $uhr.Stop()
    Sag ("{0}: Exitcode {1}, {2:N0} s, Protokoll {3}" -f $Name, $code, $uhr.Elapsed.TotalSeconds, $log)
    Get-Content $log -Tail 25 | ForEach-Object { Sag "    $_" }
    return $code
}

Abschnitt 'System'
$os = Get-CimInstance Win32_OperatingSystem
# Parallels meldet jeden Kern als eigenen Prozessor: ueber alle summieren, nicht nur den ersten nehmen.
$cpu = @(Get-CimInstance Win32_Processor)
Sag ("Windows: {0} (Build {1}, {2})" -f $os.Caption, $os.BuildNumber, $os.OSArchitecture)
Sag ("Prozessor: {0}, {1} Kerne / {2} logische" -f $cpu[0].Name.Trim(), ($cpu | Measure-Object NumberOfCores -Sum).Sum, [Environment]::ProcessorCount)
Sag ("Arbeitsspeicher: {0:N1} GB" -f ($os.TotalVisibleMemorySize / 1MB))
Sag "PowerShell: $($PSVersionTable.PSVersion)"
Sag "Quellordner: $Quelle"

# Zielarchitektur: x64, wenn nichts angegeben ist - dieses Paket laeuft auf allen Rechnern mit Windows 11.
# Schreibweise vereinheitlichen: CMake unterscheidet -A arm64 und -A ARM64 (Bauordner)
if ($Architektur -eq 'ARM64') { $Architektur = 'ARM64' } elseif ($Architektur -eq 'x64') { $Architektur = 'x64' }
if ($Architektur -eq 'ARM64') { $QtKit = 'msvc*_arm64'; $VsKomp = 'Microsoft.VisualStudio.Component.VC.Tools.ARM64'; $SslName = 'Win_arm64' }
else { $QtKit = 'msvc*_64'; $VsKomp = 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64'; $SslName = 'Win_x64' }
Sag "Zielarchitektur: $Architektur (Qt-Kit $QtKit)"
# Je Architektur ein eigener Bauordner: CMake kann die Zielplattform eines Ordners nicht wechseln.
if (-not $BauOrdner) {
    $BauOrdner = Join-Path $env:LOCALAPPDATA $(if ($Architektur -eq 'ARM64') { 'tanzturnier-bau' } else { 'tanzturnier-bau-x64' })
}
Sag "Bauordner:   $BauOrdner"

Abschnitt 'Voraussetzungen'
$fehlt = @()

# CMake: im PATH, im Qt-Installer oder in Visual Studio
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $kand = @('C:\Qt\Tools\CMake_64\bin\cmake.exe', "$env:ProgramFiles\CMake\bin\cmake.exe")
    $cmake = $kand | Where-Object { Test-Path $_ } | Select-Object -First 1
}

# Visual Studio mit C++-Werkzeugen ueber vswhere
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsPfad = $null
if (Test-Path $vswhere) {
    $vsPfad = & $vswhere -latest -products * -requires $VsKomp -property installationPath
    $vsName = & $vswhere -latest -products * -requires $VsKomp -property displayName
    $vsVer = & $vswhere -latest -products * -requires $VsKomp -property installationVersion
}
if ($vsPfad) {
    Sag "Visual Studio: $vsName $vsVer ($vsPfad)"
    if (-not $cmake) {
        $c = Join-Path $vsPfad 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
        if (Test-Path $c) { $cmake = $c }
    }
} else {
    Sag 'Visual Studio: NICHT GEFUNDEN'
    $fehlt += 'Visual Studio 2022 (oder Build Tools) mit Workload "Desktopentwicklung mit C++" (auf ARM zusaetzlich "MSVC ARM64-Buildtools")'
}
if ($cmake) { Sag ("CMake: {0} ({1})" -f $cmake, ((& $cmake --version | Select-Object -First 1))) }
else { Sag 'CMake: NICHT GEFUNDEN'; $fehlt += 'CMake >= 3.21 (winget install Kitware.CMake, oder Qt-Installer > Tools)' }

# Git: die Versionsnummer ist der Zeitpunkt des Commits (cmake/Version.cmake)
$git = (Get-Command git -ErrorAction SilentlyContinue).Source
if ($git) { Sag "Git: $git" }
else { Sag 'Git: NICHT GEFUNDEN'; $fehlt += 'Git fuer die Versionsnummer (winget install --exact --id Git.Git)' }

# Qt: neuestes MSVC-Kit unter C:\Qt
if (-not $QtRoot) {
    $QtRoot = Get-ChildItem 'C:\Qt' -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^6\.\d+\.\d+$' } |
        Sort-Object { [version]$_.Name } -Descending |
        ForEach-Object { Get-ChildItem $_.FullName -Directory -Filter $QtKit } |
        Select-Object -First 1 -ExpandProperty FullName
}
if ($QtRoot -and (Test-Path (Join-Path $QtRoot 'bin\Qt6Core.dll'))) {
    Sag "Qt: $QtRoot"
    foreach ($m in 'Qt6WebSockets', 'Qt6Multimedia', 'Qt6PrintSupport', 'Qt6Test') {
        if (-not (Test-Path (Join-Path $QtRoot "bin\$m.dll"))) {
            Sag "  Modul $m FEHLT"
            $fehlt += "Qt-Modul $m (Qt-Installer/Maintenance Tool: Zusatzbibliotheken 'Qt WebSockets' und 'Qt Multimedia')"
        }
    }
} else {
    Sag 'Qt: NICHT GEFUNDEN (gesucht: C:\Qt\6.x.y\' + $QtKit + ', oder -QtRoot angeben)'
    $fehlt += "Qt >= 6.8, Kit MSVC $Architektur, mit" + '  "Qt WebSockets" und "Qt Multimedia"'
    $QtRoot = $null
}

# NSIS fuer den Installer (wird bei jedem Bau erzeugt)
$makensis = (Get-Command makensis -ErrorAction SilentlyContinue).Source
if (-not $makensis) {
    $makensis = @("${env:ProgramFiles(x86)}\NSIS\makensis.exe", "$env:ProgramFiles\NSIS\makensis.exe") |
        Where-Object { Test-Path $_ } | Select-Object -First 1
}
if ($makensis) { Sag "NSIS: $makensis" }
else { Sag 'NSIS: NICHT GEFUNDEN'; $fehlt += 'NSIS fuer den Installer (winget install --exact --id NSIS.NSIS)' }

# OpenSSL 3 (libcrypto) fuer die verschluesselte Mehrplatz-Verbindung
if (-not $OpenSslRoot) {
    # Nur Kandidaten der Zielarchitektur: ein ARM64-OpenSSL laesst sich nicht in ein x64-Programm linken.
    if ($Architektur -eq 'ARM64') { $kand = @("C:\Qt\Tools\OpenSSLv3\$SslName", "$env:ProgramFiles\OpenSSL-Win64-ARM", 'C:\OpenSSL-Win64-ARM', 'C:\vcpkg\installed\arm64-windows') }
    else { $kand = @("C:\Qt\Tools\OpenSSLv3\$SslName", "$env:ProgramFiles\OpenSSL-Win64", "$env:ProgramFiles\OpenSSL", 'C:\OpenSSL-Win64', 'C:\vcpkg\installed\x64-windows') }
    $OpenSslRoot = $kand | Where-Object { Test-Path (Join-Path $_ 'include\openssl\ssl.h') } | Select-Object -First 1
}
$SslLib = $null
if ($OpenSslRoot -and (Test-Path (Join-Path $OpenSslRoot 'include\openssl\ssl.h'))) {
    Sag "OpenSSL: $OpenSslRoot"
    # libcrypto der Zielarchitektur selbst suchen und CMake direkt geben: beim x64-Bau auf
    # Windows fuer ARM haelt CMake den Prozessor fuer ARM64 und sucht sonst im arm64-Unterordner.
    $sslArch = if ($Architektur -eq 'ARM64') { 'arm64' } else { 'x64' }
    $sslAlt = if ($Architektur -eq 'ARM64') { 'arm64' } else { '64' }
    $SslLib = @("lib\VC\$sslArch\MD\libcrypto.lib", "lib\VC\libcrypto$($sslAlt)MD.lib", "lib\$sslArch\libcrypto.lib", 'lib\libcrypto.lib') |
        ForEach-Object { Join-Path $OpenSslRoot $_ } | Where-Object { Test-Path $_ } | Select-Object -First 1
    if ($SslLib) { Sag "  libcrypto: $SslLib" }
    else {
        Sag '  libcrypto.lib der Zielarchitektur nicht gefunden; vorhanden sind:'
        Get-ChildItem (Join-Path $OpenSslRoot 'lib') -Recurse -Filter 'libcrypto*.lib' -ErrorAction SilentlyContinue |
            Select-Object -First 12 | ForEach-Object { Sag "    $($_.FullName)" }
    }
}
else {
    Sag "OpenSSL 3: NICHT GEFUNDEN (gesucht u. a. C:\Qt\Tools\OpenSSLv3\$SslName, oder -OpenSslRoot angeben)"
    # Zur Fehlersuche: was liegt unter C:\Qt\Tools, und wo gibt es ein openssl\ssl.h?
    Sag '  Inhalt von C:\Qt\Tools:'
    Get-ChildItem 'C:\Qt\Tools' -Directory -ErrorAction SilentlyContinue | ForEach-Object { Sag "    $($_.Name)" }
    Get-ChildItem 'C:\Qt\Tools\OpenSSLv3' -Directory -ErrorAction SilentlyContinue | ForEach-Object { Sag "    OpenSSLv3\$($_.Name)" }
    Get-ChildItem 'C:\Qt', "$env:ProgramFiles", 'C:\vcpkg' -Recurse -Filter 'ssl.h' -ErrorAction SilentlyContinue -Depth 6 |
        Where-Object { $_.FullName -match 'openssl' } | Select-Object -First 8 | ForEach-Object { Sag "    gefunden: $($_.FullName)" }
    $fehlt += 'OpenSSL 3 (Qt-Installer/Maintenance Tool: Tools > "OpenSSL Toolkit")'
    $OpenSslRoot = $null
}

# libcurl mit SFTP (libssh2) und FTPS fuer das Hochladen des Webseiten-Exports.
# Optional: fehlt es, wird ohne Hochladen gebaut (CMake meldet das als Warnung).
$Triplet = if ($Architektur -eq 'ARM64') { 'arm64-windows' } else { 'x64-windows' }
if (-not $CurlRoot) {
    $kand = @()
    if ($env:VCPKG_ROOT) { $kand += (Join-Path $env:VCPKG_ROOT "installed\$Triplet") }
    $kand += "C:\vcpkg\installed\$Triplet"
    $CurlRoot = $kand | Where-Object { Test-Path (Join-Path $_ 'include\curl\curl.h') } | Select-Object -First 1
}
if ($CurlRoot -and (Test-Path (Join-Path $CurlRoot 'include\curl\curl.h'))) { Sag "libcurl: $CurlRoot" }
else {
    Sag "libcurl: NICHT GEFUNDEN - es wird OHNE Hochladen (SFTP/FTPES) gebaut. Nachinstallieren: abhaengigkeiten.ps1 (vcpkg install curl[ssh,ssl]:$Triplet)"
    $CurlRoot = $null
}

if ($fehlt.Count) {
    Abschnitt 'ES FEHLT'
    $fehlt | ForEach-Object { Sag " - $_" }
    Sag ''
    Sag 'Nichts gebaut. Bitte nachinstallieren und das Skript erneut starten.'
    Sag "Bericht: $Bericht"
    exit 2
}

# Laufzeit-Suchpfad: Qt- und OpenSSL-DLLs fuer Tests und Anwendung
$sslBin = Join-Path $OpenSslRoot 'bin'
$env:PATH = "$QtRoot\bin;$sslBin;$env:PATH"
if ($CurlRoot) { $env:PATH = "$(Join-Path $CurlRoot 'bin');$env:PATH" }

Abschnitt 'Konfigurieren'
if ($Frisch -and (Test-Path $BauOrdner)) { Remove-Item -Recurse -Force $BauOrdner }
New-Item -ItemType Directory -Force $BauOrdner | Out-Null
# Ohne -G: CMake nimmt das neueste installierte Visual Studio. -A = Zielarchitektur.
$CmakeArg = @('-S', $Quelle, '-B', $BauOrdner, '-A', $Architektur,
    '-DTANZTURNIER_PAKET=ON', "-DBUILD_TESTING=$(if ($MitTests) { 'ON' } else { 'OFF' })", "-DCMAKE_PREFIX_PATH=$QtRoot", "-DOPENSSL_ROOT_DIR=$OpenSslRoot")
# FindOpenSSL setzt OPENSSL_CRYPTO_LIBRARY unter MSVC aus LIB_EAY_RELEASE/LIB_EAY_DEBUG neu;
# deshalb diese vorbelegen (gebaut wird nur Release, Debug zeigt auf dieselbe Datei).
if ($SslLib) { $CmakeArg += @("-DLIB_EAY_RELEASE=$SslLib", "-DLIB_EAY_DEBUG=$SslLib", "-DOPENSSL_INCLUDE_DIR=$(Join-Path $OpenSslRoot 'include')") }
# Mit gefundenem libcurl ist das Hochladen Pflicht (Konfigurieren scheitert sonst mit klarer Meldung).
if ($CurlRoot) { $CmakeArg += @("-DCURL_ROOT=$CurlRoot", '-DTANZTURNIER_UPLOAD=ON') }
$Ergebnis.Konfigurieren = Lauf 'konfigurieren' $cmake $CmakeArg

if ($Ergebnis.Konfigurieren -eq 0) {
    Abschnitt 'Bauen (Release)'
    # UseMultiToolTask: auch die Dateien innerhalb eines Ziels parallel uebersetzen (sonst laeuft tanzturnier.exe einzeln).
    # EnforceProcessCountAcrossBuilds: insgesamt hoechstens so viele Compiler wie Kerne, sonst reicht der Speicher nicht.
    $Ergebnis.Bauen = Lauf 'bauen' $cmake @('--build', $BauOrdner, '--config', 'Release', '--parallel', '--', '/v:minimal', '/clp:Summary',
        '/p:UseMultiToolTask=true', '/p:EnforceProcessCountAcrossBuilds=true') (Zaehle-Ziele $BauOrdner) 'Ziele'
    # Fehler und Warnungen zusaetzlich gesammelt, damit sie am Mac schnell zu finden sind
    $baulog = Join-Path $ProtOrdner "bauen-$Zeit.log"
    $fehler = Select-String -Path $baulog -Pattern ': (fatal )?error ' | Select-Object -ExpandProperty Line -Unique
    $warn = Select-String -Path $baulog -Pattern ': warning ' | Select-Object -ExpandProperty Line -Unique
    $fehler | Set-Content (Join-Path $ProtOrdner "fehler-$Zeit.txt")
    $warn | Set-Content (Join-Path $ProtOrdner "warnungen-$Zeit.txt")
    Sag ("Fehlerzeilen: {0}, Warnungszeilen: {1}" -f @($fehler).Count, @($warn).Count)
    $fehler | Select-Object -First 40 | ForEach-Object { Sag "    $_" }
}

$Exe = Join-Path $BauOrdner 'src\app\Release\tanzturnier.exe'
if ($MitTests -and ($Ergebnis.Bauen -eq 0)) {
    Abschnitt 'Tests (ctest)'
    # Kein 'offscreen': diese Plattform hat unter Windows keine Schriften, Druck- und Layoutpruefungen waeren falsch.
    $env:QT_QPA_PLATFORM = 'windows'
    $ctest = Join-Path (Split-Path $cmake) 'ctest.exe'
    $Ergebnis.Tests = Lauf 'tests' $ctest @('--test-dir', $BauOrdner, '-C', 'Release', '--output-on-failure', '--timeout', '300') 0 'Tests'

    Abschnitt 'Selbsttest der Anwendung'
    if (Test-Path $Exe) {
        # GUI-Programm: Ausgabe in Dateien umleiten; nach 10 Minuten abbrechen (haengender Dialog).
        $aus = Join-Path $ProtOrdner "selbsttest-$Zeit.log"
        $err = Join-Path $ProtOrdner "selbsttest-fehler-$Zeit.log"
        # --protokoll: das Programm schreibt alle Meldungen selbst in diese Datei
        # (unabhaengig davon, ob die Umleitung bei einem GUI-Programm greift).
        $prot = Join-Path $ProtOrdner "selbsttest-protokoll-$Zeit.txt"
        $uhr = [Diagnostics.Stopwatch]::StartNew()
        $p = Start-Process -FilePath $Exe -ArgumentList @('--selbsttest', '--protokoll', ('"{0}"' -f $prot)) -PassThru -RedirectStandardOutput $aus -RedirectStandardError $err
        $null = $p.Handle   # ohne diesen Zugriff liefert PowerShell 5.1 spaeter keinen ExitCode
        if ($p.WaitForExit(600000)) { $Ergebnis.Selbsttest = $p.ExitCode }
        else { $p.Kill(); $Ergebnis.Selbsttest = 'ABGEBROCHEN nach 10 min (haengt)' }
        $uhr.Stop()
        Sag ("Selbsttest: {0}, {1:N0} s" -f $Ergebnis.Selbsttest, $uhr.Elapsed.TotalSeconds)
        foreach ($f in $aus, $err) { if (Test-Path $f) { Get-Content $f -Tail 15 | ForEach-Object { Sag "    $_" } } }
        if (Test-Path $prot) {
            Sag "Selbsttest-Protokoll $prot (Ende):"
            Get-Content $prot -Tail 40 -Encoding UTF8 | ForEach-Object { Sag "    $_" }
        } else { Sag "Selbsttest-Protokoll fehlt: $prot" }
    } else { Sag "Programm nicht gefunden: $Exe"; $Ergebnis.Selbsttest = 'kein Programm' }
    Remove-Item Env:QT_QPA_PLATFORM

    Abschnitt 'Messung: Start und Leerlauf (sichtbares Fenster, 15 s)'
    if (Test-Path $Exe) {
        $uhr = [Diagnostics.Stopwatch]::StartNew()
        $p = Start-Process -FilePath $Exe -PassThru
        $bereit = $p.WaitForInputIdle(30000)
        $uhr.Stop()
        Sag ("Start bis bedienbar: {0:N1} s (bereit: {1})" -f $uhr.Elapsed.TotalSeconds, $bereit)
        Start-Sleep -Seconds 15
        if (-not $p.HasExited) {
            $p.Refresh()
            Sag ("Arbeitsspeicher im Leerlauf: {0:N0} MB (Working Set), {1:N0} MB (privat)" -f ($p.WorkingSet64 / 1MB), ($p.PrivateMemorySize64 / 1MB))
            Sag ("Prozessorzeit seit Start: {0:N1} s" -f $p.TotalProcessorTime.TotalSeconds)
            $p.CloseMainWindow() | Out-Null
            if (-not $p.WaitForExit(10000)) { $p.Kill(); Sag 'Fenster schloss nicht von selbst (evtl. Rueckfrage) - beendet.' }
        } else { Sag "Programm hat sich sofort beendet (Exitcode $($p.ExitCode))." }
    }
}

# Lauffaehige Kopie in den Projektordner legen: Programm + Qt-DLLs + OpenSSL-DLLs
$ProgOrdner = Join-Path $Quelle "build\windows-programm-$Architektur"
if (($Ergebnis.Bauen -eq 0) -and (Test-Path $Exe)) {
    Abschnitt 'Programm in den Projektordner kopieren'
    # Laeuft das Programm noch aus diesem Ordner, lassen sich Dateien nicht loeschen: dann wird nur ueberschrieben, was geht.
    if (Test-Path $ProgOrdner) { Remove-Item -Recurse -Force $ProgOrdner -ErrorAction SilentlyContinue }
    New-Item -ItemType Directory -Force $ProgOrdner | Out-Null
    Copy-Item $Exe $ProgOrdner -Force -ErrorAction SilentlyContinue
    Copy-Item (Join-Path (Split-Path $Exe) 'Tanzturnier Check-in.exe') $ProgOrdner -Force -ErrorAction SilentlyContinue # startet tanzturnier.exe --checkin
    Copy-Item (Join-Path $PSScriptRoot 'LIESMICH.txt') $ProgOrdner -Force
    if ((Get-Item (Join-Path $ProgOrdner 'tanzturnier.exe')).LastWriteTime -lt (Get-Item $Exe).LastWriteTime) { Sag 'ACHTUNG: tanzturnier.exe im Projektordner ist ALT - das Programm laeuft noch von dort. Bitte schliessen und erstbau.ps1 erneut starten.' }
    $deploy = Join-Path $QtRoot 'bin\windeployqt.exe'
    $Ergebnis.Kopie = Lauf 'windeployqt' $deploy @('--release', '--no-translations', '--no-system-d3d-compiler', '--no-opengl-sw', (Join-Path $ProgOrdner 'tanzturnier.exe'))
    # WinUI-Laufzeit (cmake/WinUI.cmake); ohne sie startet das Programm nicht.
    foreach ($w in Get-ChildItem (Join-Path $BauOrdner 'winui') -Directory -Filter 'laufzeit-*' -ErrorAction SilentlyContinue) {
        Copy-Item (Join-Path $w.FullName '*') $ProgOrdner -Recurse -Force
    }
    Get-ChildItem $sslBin -Filter 'lib*.dll' -ErrorAction SilentlyContinue | Copy-Item -Destination $ProgOrdner
    # libcurl und Abhaengigkeiten aus vcpkg (ueberschreibt gleichnamige OpenSSL-3-DLLs; beide sind OpenSSL 3)
    if ($CurlRoot) {
        # Alle DLLs aus vcpkg\installed\<triplet>\bin: dort liegen nur curl und seine Abhaengigkeiten
        # (libssh2, OpenSSL, zlib1, ggf. nghttp2). Eine Namensliste hatte zlib1.dll verpasst.
        foreach ($m in @('*.dll')) {
            Get-ChildItem (Join-Path $CurlRoot 'bin') -Filter $m -ErrorAction SilentlyContinue | Copy-Item -Destination $ProgOrdner -Force
        }
        foreach ($m in 'libcurl*.dll', 'zlib', 'libssh2*.dll') {
            # zlib heisst je nach vcpkg-Stand zlib1.dll oder libz.dll.
            $namen = if ($m -eq 'zlib') { 'zlib*.dll', 'libz.dll', 'z.dll' } else { $m }
            if (-not ($namen | Where-Object { Test-Path (Join-Path $ProgOrdner $_) })) { Sag "ACHTUNG: $m fehlt im Programmordner - das Programm startet so nicht." }
        }
    }
    # Microsoft-Laufzeit und Gegenprobe OpenSSL: fehlen auf fremden Rechnern, hier faellt das nicht auf.
    . (Join-Path $PSScriptRoot 'laufzeit.ps1')
    $Ergebnis.OpenSSL = 0
    try {
        if (-not (Get-ChildItem $ProgOrdner -Filter 'libcrypto-3*.dll')) { Copy-OpenSslDll $ProgOrdner (Join-Path $BauOrdner 'CMakeCache.txt') }
    } catch {
        $Ergebnis.OpenSSL = 'fehlt'
        Sag "ACHTUNG: $($_.Exception.Message) Ohne libcrypto startet das Programm auf anderen Rechnern nicht."
    }
    try {
        Sag "Microsoft-Laufzeit: $(Copy-MsvcLaufzeit $ProgOrdner $Architektur.ToLower())"
        $Ergebnis.Laufzeit = 0
    } catch {
        $Ergebnis.Laufzeit = 'fehlt'
        Sag "ACHTUNG: $($_.Exception.Message) Auf anderen Rechnern startet das Programm so womoeglich nicht."
    }
    Sag "Programm zum Starten: $ProgOrdner\tanzturnier.exe"

    if ($MitTests) {
    Abschnitt 'Videoausgabe messen'
    # Oeffnet fuer etwa eine halbe Minute Ausgabefenster; Messwerte stehen im Protokoll.
    foreach ($schalter in 'messen', 'signale') {
        $VideoProt = Join-Path (Split-Path $Bericht) "video-$schalter.txt"
        $v = Start-Process (Join-Path $ProgOrdner 'tanzturnier.exe') -ArgumentList "--video-$schalter", '--protokoll', "`"$VideoProt`"" -PassThru -Wait
        Sag "Video-${schalter}: Exit-Code $($v.ExitCode), Protokoll $VideoProt"
        if (Test-Path $VideoProt) { Get-Content $VideoProt -Encoding UTF8 | Where-Object { $_ -match 'FEHLER|ausgelassen|ausgefallen' } | ForEach-Object { Sag "    $_" } }
    }
    }

    if (($Ergebnis.OpenSSL -ne 0) -or ($Ergebnis.Laufzeit -ne 0)) {
        # Ein Installer ohne diese Dateien liefe nur auf diesem Rechner.
        $Ergebnis.Installer = 'nicht gebaut (Laufzeitdateien fehlen)'
        Sag 'Installer wird nicht gebaut, weil Laufzeitdateien fehlen - siehe oben.'
    } else {
    Abschnitt 'Installer (NSIS)'
    $Version = (Select-String -Path (Join-Path $BauOrdner 'CMakeCache.txt') -Pattern '^CMAKE_PROJECT_VERSION:STATIC=(.*)$').Matches.Groups[1].Value
    if (-not $Version) { $Version = 'unbekannt' }
    $InstallerPfad = Join-Path $Quelle "build\tanzturnier-$Version-windows-$Architektur-Installer.exe"
    Get-ChildItem (Join-Path $Quelle 'build') -Filter "tanzturnier-*-windows-$Architektur-Installer.exe" -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
    $nsi = Join-Path $Quelle 'paket\windows\tanzturnier.nsi'
    $Ergebnis.Installer = Lauf 'installer' $makensis @('/INPUTCHARSET', 'UTF8', "/DAPP_DIR=$ProgOrdner", "/DOUT_FILE=$InstallerPfad", $nsi)
    if (($Ergebnis.Installer -eq 0) -and (Test-Path $InstallerPfad)) {
        Sag ("Installer: {0} ({1:N1} MB)" -f $InstallerPfad, ((Get-Item $InstallerPfad).Length / 1MB))
    } elseif ($Ergebnis.Installer -eq 0) { $Ergebnis.Installer = 'fehlt'; Sag 'Installer wurde nicht erzeugt - siehe Protokoll.' }
    }
}

Abschnitt 'Zusammenfassung'
foreach ($k in $Ergebnis.Keys) { Sag ("{0,-14} {1}" -f $k, $Ergebnis[$k]) }
Sag "Programm (Bauordner): $Exe"
if (Test-Path (Join-Path $ProgOrdner 'tanzturnier.exe')) { Sag "Programm (Projekt):   $ProgOrdner\tanzturnier.exe" }
if ($InstallerPfad -and (Test-Path $InstallerPfad)) { Sag "Installer:            $InstallerPfad" }
Sag "Bericht:  $Bericht"
$geprueft = (-not $MitTests) -or (($Ergebnis.Tests -eq 0) -and ($Ergebnis.Selbsttest -eq 0))
$ok = ($Ergebnis.Konfigurieren -eq 0) -and ($Ergebnis.Bauen -eq 0) -and $geprueft -and ($Ergebnis.Installer -eq 0) -and ($Ergebnis.Laufzeit -eq 0) -and ($Ergebnis.OpenSSL -eq 0)
if ($ok) {
    Abschnitt 'Hochladen'
    $ablage = Join-Path $BauOrdner 'src\update\Release\paketablage.exe'
    $hoch = Lauf 'hochladen' $ablage @('--system', "windows-$($Architektur.ToLower())", '--version', $Version, $InstallerPfad)
    if ($hoch -ne 0) { Sag 'GESAMT: gebaut, aber NICHT hochgeladen - siehe oben'; exit 1 }
}
if ($ok -and -not $MitTests) { Sag 'GESAMT: gebaut, ohne Tests (Hochladen: siehe oben)'; exit 0 }
if ($ok) { Sag 'GESAMT: alles gruen'; exit 0 } else { Sag 'GESAMT: nicht alles gruen - siehe oben'; exit 1 }

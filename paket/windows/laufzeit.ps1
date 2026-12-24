# DLLs, die windeployqt nicht mitnimmt (dot-sourced von bauen.ps1 und erstbau.ps1).
# Nur ASCII: Windows PowerShell 5.1 liest Dateien ohne BOM nicht als UTF-8.

# Microsoft-C++-Laufzeit (msvcp140.dll, vcruntime140*.dll) aus dem Redist-Ordner von
# Visual Studio neben die exe legen. Ohne sie startet das Programm nur auf Rechnern, auf
# denen schon jemand das Visual C++ Redistributable installiert hat.
# $Arch: x64 oder arm64. Bricht ab, wenn nichts Vollstaendiges gefunden wird.
function Copy-MsvcLaufzeit([string]$Ziel, [string]$Arch) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vsOrdner = @()
    if (Test-Path $vswhere) { $vsOrdner = @(& $vswhere -products * -property installationPath) }
    # Eine neuere Laufzeit passt zu aelteren Compilern, umgekehrt nicht: hoechste Version nehmen.
    $crt = $vsOrdner | Where-Object { $_ } |
        ForEach-Object { Get-ChildItem (Join-Path $_ 'VC\Redist\MSVC') -Directory -ErrorAction SilentlyContinue } |
        Where-Object { $_.Name -match '^\d+\.\d+\.\d+$' } |
        Sort-Object { [version]$_.Name } -Descending |
        ForEach-Object { Get-ChildItem (Join-Path $_.FullName $Arch) -Directory -Filter 'Microsoft.VC*.CRT' -ErrorAction SilentlyContinue } |
        Select-Object -First 1
    if (-not $crt) {
        throw "Microsoft-Laufzeit ($Arch) nicht gefunden: in Visual Studio fehlt der Ordner VC\Redist\MSVC\<Version>\$Arch\Microsoft.VC*.CRT."
    }
    Copy-Item (Join-Path $crt.FullName '*.dll') $Ziel -Force
    $noetig = @('msvcp140.dll', 'vcruntime140.dll')
    if ($Arch -eq 'x64') { $noetig += 'vcruntime140_1.dll' }
    foreach ($d in $noetig) {
        if (-not (Test-Path (Join-Path $Ziel $d))) { throw "$d fehlt im Paket (gesucht in $($crt.FullName))" }
    }
    # Das beigelegte Setup von windeployqt braucht dann niemand mehr.
    Get-ChildItem $Ziel -Filter 'vc_redist*.exe' -ErrorAction SilentlyContinue | Remove-Item -Force
    return $crt.FullName
}

# libcrypto zu der OpenSSL-Fassung, gegen die CMake gebaut hat (CMakeCache.txt). src/netz
# braucht sie immer, nicht nur fuer das Hochladen mit curl.
function Copy-OpenSslDll([string]$Ziel, [string]$CMakeCache) {
    $treffer = Select-String -Path $CMakeCache -Pattern '^OPENSSL_INCLUDE_DIR:[^=]*=(.+)$' | Select-Object -First 1
    if ($treffer) {
        $bin = Join-Path (Split-Path $treffer.Matches[0].Groups[1].Value) 'bin'
        Get-ChildItem $bin -Filter 'libcrypto-3*.dll' -ErrorAction SilentlyContinue | Copy-Item -Destination $Ziel -Force
        Get-ChildItem $bin -Filter 'libssl-3*.dll' -ErrorAction SilentlyContinue | Copy-Item -Destination $Ziel -Force
    }
    if (-not (Get-ChildItem $Ziel -Filter 'libcrypto-3*.dll')) {
        throw 'libcrypto-3*.dll fehlt im Paket - ohne sie startet das Programm nicht (OpenSSL 3, siehe docs/bauen.md).'
    }
}

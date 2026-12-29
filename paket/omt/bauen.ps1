# Baut libomt.dll und libvmx.dll (Open Media Transport) fuer Windows x64 aus festen
# Quellstaenden (quellen.txt), wie bauen.sh fuer macOS und Linux; Erklaerungen dort.
# Nur ASCII: Windows PowerShell 5.1 liest Dateien ohne BOM nicht als UTF-8.
#
# Aufruf: .\paket\omt\bauen.ps1 -Ziel ORDNER
# Liegt dort schon derselbe Stand, geschieht nichts.
# Voraussetzung: git, Visual Studio 2022 mit C++, clang (LLVM oder der Baustein von
# Visual Studio). Das .NET SDK kommt in einen Hilfsordner, der danach verschwindet.
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Ziel)
$ErrorActionPreference = 'Stop'

New-Item -ItemType Directory -Force $Ziel | Out-Null
$Ziel = (Resolve-Path $Ziel).Path
$Wert = @{}
foreach ($z in Get-Content (Join-Path $PSScriptRoot 'quellen.txt')) {
    if ($z -match '^([\w-]+)\s+(\S+)\s*$') { $Wert[$Matches[1]] = $Matches[2] }
}

$Stand = 'win-x64 ' + ((Get-FileHash (Join-Path $PSScriptRoot 'quellen.txt'), (Join-Path $PSScriptRoot 'ohne_lzcnt.h'), $PSCommandPath -Algorithm SHA256).Hash -join ' ')
$StandDatei = Join-Path $Ziel 'stand.txt'
if ((Test-Path $StandDatei) -and ((Get-Content $StandDatei -TotalCount 1) -eq $Stand) -and
    (Test-Path (Join-Path $Ziel 'libomt.dll')) -and (Test-Path (Join-Path $Ziel 'libvmx.dll'))) {
    Write-Host "OMT: vorhanden in $Ziel"
    return
}

# Fremde Programme werfen in PowerShell keinen Fehler, deshalb hier den Exitcode pruefen.
# Meldungen auf stderr sind unter Windows PowerShell 5.1 sonst selbst ein Fehler.
function Rufe([string]$Programm, [string[]]$Argumente) {
    $alt = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    & $Programm @Argumente | Out-Host
    $code = $LASTEXITCODE
    $ErrorActionPreference = $alt
    if ($code) { throw "OMT: $(Split-Path $Programm -Leaf) endete mit $code" }
}

$Clang = @((Get-Command clang++ -ErrorAction SilentlyContinue).Source, "$env:ProgramFiles\LLVM\bin\clang++.exe")
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (Test-Path $vswhere) {
    $Clang += @(& $vswhere -products * -property installationPath) | ForEach-Object { Join-Path $_ 'VC\Tools\Llvm\x64\bin\clang++.exe' }
}
$Clang = $Clang | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if (-not $Clang) { throw 'OMT: clang++ fehlt (winget install --exact --id LLVM.LLVM). Ohne OMT packen: bauen.ps1 -OhneOmt' }

$Arbeit = Join-Path ([IO.Path]::GetTempPath()) ('omt-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory $Arbeit | Out-Null
$Umgebung = @{}
try {
    foreach ($q in 'libomt', 'libomtnet', 'libvmx') {
        $o = Join-Path $Arbeit $q
        Rufe 'git' @('init', '-q', $o)
        Rufe 'git' @('-C', $o, 'fetch', '-q', '--depth', '1', "https://github.com/openmediatransport/$q", $Wert[$q])
        Rufe 'git' @('-C', $o, '-c', 'advice.detachedHead=false', 'checkout', '-q', 'FETCH_HEAD')
    }

    # --- libvmx: AVX2 nur fuer die Datei, die es braucht (siehe bauen.sh) ---
    $v = Join-Path $Arbeit 'libvmx'
    $flags = @('--target=x86_64-pc-windows-msvc', '-O3', '-std=c++17', '-fdeclspec')
    foreach ($d in 'vmxcodec_x86', 'vmxcodec') {
        Rufe $Clang ($flags + @('-msse4.1', '-include', (Join-Path $PSScriptRoot 'ohne_lzcnt.h'), '-c', "$v\src\$d.cpp", '-o', "$v\$d.obj"))
    }
    Rufe $Clang ($flags + @('-mavx2', '-mbmi', '-mlzcnt', '-c', "$v\src\vmxcodec_avx2.cpp", '-o', "$v\vmxcodec_avx2.obj"))
    Rufe $Clang @('--target=x86_64-pc-windows-msvc', '-shared', "-Wl,/DEF:$v\exports.def",
        "$v\vmxcodec_x86.obj", "$v\vmxcodec.obj", "$v\vmxcodec_avx2.obj", '-o', "$Arbeit\libvmx.dll")

    # --- libomt ---
    $fassung = $Wert['dotnet']
    $archiv = Join-Path $Arbeit 'sdk.zip'
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $ProgressPreference = 'SilentlyContinue' # die Anzeige bremst das Laden unter PowerShell 5.1 stark
    Invoke-WebRequest -UseBasicParsing -OutFile $archiv -Uri "https://builds.dotnet.microsoft.com/dotnet/Sdk/$fassung/dotnet-sdk-$fassung-win-x64.zip"
    if ((Get-FileHash $archiv -Algorithm SHA512).Hash -ne $Wert['win-x64']) { throw 'OMT: Pruefsumme des .NET SDK stimmt nicht' }
    $sdk = Join-Path $Arbeit 'dotnet'
    Expand-Archive $archiv $sdk
    foreach ($p in @{ DOTNET_ROOT = $sdk; DOTNET_CLI_HOME = "$Arbeit\heim"; NUGET_PACKAGES = "$Arbeit\nuget"; DOTNET_CLI_TELEMETRY_OPTOUT = '1'
            DOTNET_NOLOGO = '1'; MSBUILDDISABLENODEREUSE = '1'; DOTNET_CLI_USE_MSBUILD_SERVER = '0' }.GetEnumerator()) {
        $Umgebung[$p.Key] = [Environment]::GetEnvironmentVariable($p.Key)
        [Environment]::SetEnvironmentVariable($p.Key, $p.Value)
    }
    $gemeinsam = @('-c', 'Release', '-v', 'quiet', '-p:UseSharedCompilation=false')
    Rufe "$sdk\dotnet.exe" (@('build', "$Arbeit\libomtnet\libomtnet.csproj", '-f', 'netstandard2.0') + $gemeinsam)
    Rufe "$sdk\dotnet.exe" (@('publish', "$Arbeit\libomt\libomt.csproj", '-r', 'win-x64', '-o', "$Arbeit\aus") + $gemeinsam)

    Copy-Item "$Arbeit\aus\libomt.dll", "$Arbeit\libvmx.dll" $Ziel -Force
    Set-Content $StandDatei $Stand -Encoding ascii
    Write-Host "OMT: libomt.dll und libvmx.dll in $Ziel"
} finally {
    foreach ($n in $Umgebung.Keys) { [Environment]::SetEnvironmentVariable($n, $Umgebung[$n]) }
    Remove-Item -Recurse -Force $Arbeit -ErrorAction SilentlyContinue
}

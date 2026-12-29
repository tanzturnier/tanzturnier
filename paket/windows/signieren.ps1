# Signiert Programmdateien mit dem Zertifikat TANZTURNIER_SIGNATUR (SHA-1-Fingerabdruck im
# Zertifikatspeicher des Benutzers) und prueft das Ergebnis. Ohne die Variable geschieht nichts.
# Aufgerufen von bauen.ps1 und, fuer Uninstall.exe, aus tanzturnier.nsi. Nur ASCII.
param([Parameter(Mandatory = $true, ValueFromRemainingArguments = $true)][string[]]$Datei)
$ErrorActionPreference = 'Stop'
if (-not $env:TANZTURNIER_SIGNATUR) { exit 0 }

$signtool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\signtool.exe" -ErrorAction SilentlyContinue |
    Sort-Object { [version]$_.Directory.Parent.Name } | Select-Object -Last 1 -ExpandProperty FullName
if (-not $signtool) { throw 'signtool.exe nicht gefunden (Windows SDK)' }

# Zeitstempel: Damit gilt die Signatur auch nach Ablauf des Zertifikats. Der Dienst und die
# Schluesselablage in der Cloud antworten nicht immer, deshalb mehrere Versuche.
for ($versuch = 1; ; $versuch++) {
    & $signtool sign /sha1 $env:TANZTURNIER_SIGNATUR /fd sha256 /tr http://time.certum.pl /td sha256 /d Tanzturnier /du https://tanzturnier.app $Datei
    if ($LASTEXITCODE -eq 0) { break }
    if ($versuch -ge 4) { throw "Signieren fehlgeschlagen (signtool: $LASTEXITCODE)" }
    Start-Sleep -Seconds (10 * $versuch)
}
& $signtool verify /pa /tw $Datei
if ($LASTEXITCODE) { throw "Signatur oder Zeitstempel ungueltig (signtool: $LASTEXITCODE)" }
exit 0

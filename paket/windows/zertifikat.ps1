# Macht auf dem Runner ein Zertifikat zum Signieren verfuegbar (GitHub Actions: paket.yml) und
# gibt seinen Fingerabdruck als TANZTURNIER_SIGNATUR an bauen.ps1 weiter (docs/bauen.md). Nur ASCII.
#
#   zertifikat.ps1          Certum: SimplySign Desktop einrichten und anmelden.
#                           Erwartet CERTUM_EMAIL und CERTUM_OTPAUTH.
#   zertifikat.ps1 -Probe   selbst erzeugtes Wegwerfzertifikat, dem nur dieser Rechner vertraut
#
# Certum sieht keine Anmeldung ohne Smartphone vor. Das Skript rechnet den Code selbst aus und
# benutzt den nicht dokumentierten Schalter /autologin. Eine andere Fassung von SimplySign Desktop
# deshalb erst im Probelauf ausprobieren.
param([switch]$Probe)
$ErrorActionPreference = 'Stop'
if (-not $env:GITHUB_ENV) { throw 'nur fuer GitHub Actions' }

if ($Probe) {
    $z = New-SelfSignedCertificate -Type CodeSigningCert -Subject 'CN=Tanzturnier Probesignatur' -CertStoreLocation Cert:\CurrentUser\My -NotAfter (Get-Date).AddDays(1)
    $datei = Join-Path $env:RUNNER_TEMP 'probe.cer'
    Export-Certificate -Cert $z -FilePath $datei | Out-Null
    Import-Certificate -FilePath $datei -CertStoreLocation Cert:\LocalMachine\Root | Out-Null
    "TANZTURNIER_SIGNATUR=$($z.Thumbprint)" >> $env:GITHUB_ENV
    exit 0
}

$Fassung = '9.4.3.90'
$Summe = 'CE2B38EF0124A574BC08E5558726099CAAC79A7C58B8D3D712F629371FE1BCB7'

# --- Einmalcode (RFC 6238) aus der Zeile otpauth://totp/...?secret=...&algorithm=SHA256
$felder = @{}
foreach ($paar in ([uri]"$env:CERTUM_OTPAUTH".Trim()).Query.TrimStart('?') -split '&') {
    $n, $w = $paar -split '=', 2
    $felder[$n.ToLower()] = [uri]::UnescapeDataString("$w")
}
$geheim = "$($felder.secret)".TrimEnd('=').ToUpper()
if (-not $env:CERTUM_EMAIL -or $geheim -notmatch '^[A-Z2-7]{16,}$') { throw 'CERTUM_EMAIL fehlt, oder CERTUM_OTPAUTH ist keine Zeile otpauth://totp/... (docs/bauen.md)' }
"::add-mask::$geheim"
$verfahren = if ($felder.algorithm) { $felder.algorithm.ToUpper() } else { 'SHA1' }
$stellen = if ($felder.digits) { [int]$felder.digits } else { 6 }
$takt = if ($felder.period) { [int]$felder.period } else { 30 }

function Einmalcode([long]$Zaehler) {
    $bits = -join ($geheim.ToCharArray() | ForEach-Object { [Convert]::ToString('ABCDEFGHIJKLMNOPQRSTUVWXYZ234567'.IndexOf($_), 2).PadLeft(5, '0') })
    $schluessel = [byte[]]@(for ($i = 0; $i + 8 -le $bits.Length; $i += 8) { [Convert]::ToByte($bits.Substring($i, 8), 2) })
    $nachricht = [BitConverter]::GetBytes($Zaehler)
    [Array]::Reverse($nachricht)
    $hmac = switch ($verfahren) {
        'SHA1' { [Security.Cryptography.HMACSHA1]::new($schluessel) }
        'SHA256' { [Security.Cryptography.HMACSHA256]::new($schluessel) }
        'SHA512' { [Security.Cryptography.HMACSHA512]::new($schluessel) }
        default { throw "Unbekanntes Verfahren $verfahren" }
    }
    $h = $hmac.ComputeHash($nachricht)
    $o = $h[-1] -band 15
    $zahl = (([long]$h[$o] -band 127) -shl 24) -bor ([long]$h[$o + 1] -shl 16) -bor ([long]$h[$o + 2] -shl 8) -bor [long]$h[$o + 3]
    ($zahl % [long][Math]::Pow(10, $stellen)).ToString().PadLeft($stellen, '0')
}
if ($env:TZ_NUR_CODE) { Einmalcode ([long]$env:TZ_NUR_CODE); exit 0 } # zum Nachrechnen mit den Beispielen aus RFC 6238

# --- SimplySign Desktop, feste Fassung
$msi = Join-Path $env:RUNNER_TEMP 'simplysign.msi'
Invoke-WebRequest "https://files.certum.eu/software/SimplySignDesktop/Windows/$Fassung/SimplySignDesktop-$Fassung-64-bit-en.msi" -OutFile $msi -MaximumRetryCount 3 -RetryIntervalSec 10
if ((Get-FileHash $msi -Algorithm SHA256).Hash -ne $Summe) { throw 'Pruefsumme von SimplySign Desktop stimmt nicht' }
$p = Start-Process msiexec.exe -ArgumentList '/i', "`"$msi`"", '/quiet', '/norestart' -Wait -PassThru
if ($p.ExitCode -notin 0, 3010) { throw "SimplySign Desktop: Installation fehlgeschlagen ($($p.ExitCode))" }
Remove-Item $msi
$programm = Join-Path $env:ProgramFiles 'Certum\SimplySign Desktop\SimplySignDesktop.exe'
# Ohne diese Werte wartet das Programm auf Eingaben, und der Lauf bliebe haengen.
$ort = 'HKCU:\Software\Certum\SimplySign'
New-Item $ort -Force | Out-Null
$werte = @{ ShowLoginDialogOnStart = 0; ShowLoginDialogOnAppRequest = 0; RememberLastUserName = 0; Autostart = 0
    UnregisterCertificatesOnDisconnect = 1; RememberPINinCSP = 1; ForgetPINinCSPonDisconnect = 1 }
foreach ($n in $werte.Keys) { New-ItemProperty $ort -Name $n -Value $werte[$n] -PropertyType DWord -Force | Out-Null }

function Zertifikat {
    Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert |
        Where-Object { $_.HasPrivateKey -and $_.Issuer -match 'Certum' -and $_.NotAfter -gt (Get-Date) } | Sort-Object NotAfter | Select-Object -Last 1
}
$z = $null
$letzter = -1
for ($versuch = 1; $versuch -le 3 -and -not $z; $versuch++) {
    # Certum nimmt jeden Code nur einmal; am Ende seiner Laufzeit kaeme er zu spaet an.
    do {
        Start-Sleep -Milliseconds 500
        $jetzt = [DateTimeOffset]::UtcNow.ToUnixTimeSeconds()
        $zaehler = [long][Math]::Floor($jetzt / $takt)
    } while ($zaehler -eq $letzter -or $takt - $jetzt % $takt -lt 20)
    $letzter = $zaehler
    $code = Einmalcode $zaehler
    "::add-mask::$code"
    "Anmeldung bei Certum, Versuch $versuch"
    Start-Process $programm -ArgumentList '/autologin', $env:CERTUM_EMAIL, $code
    for ($i = 0; $i -lt 45 -and -not $z; $i++) { Start-Sleep 1; $z = Zertifikat }
}
if (-not $z) { throw 'Certum: nach der Anmeldung ist kein gueltiges Zertifikat da. Secrets CERTUM_EMAIL und CERTUM_OTPAUTH und die Laufzeit des Zertifikats pruefen (docs/bauen.md)' }
# Der Name des Inhabers bleibt aus dem oeffentlichen Protokoll.
"Zertifikat bereit, gueltig bis $($z.NotAfter.ToString('yyyy-MM-dd'))"
if ($z.NotAfter -lt (Get-Date).AddDays(30)) { "::warning::Das Zertifikat fuer Windows laeuft am $($z.NotAfter.ToString('yyyy-MM-dd')) ab" }
"TANZTURNIER_SIGNATUR=$($z.Thumbprint)" >> $env:GITHUB_ENV

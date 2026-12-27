<?php
// Empfänger der Fehlerberichte (docs/diagnose.md, „Server“). Eine Datei, keine Datenbank.
//
//   PUT               Bericht annehmen (öffentlich)
//   GET ?liste=1      Übersicht           } nur mit Kopf X-Zugang
//   GET ?nummer=…&n=1 Bericht, neuester zuerst; X-Anzahl nennt, wie viele diese Nummer tragen }
//
// Die Berichte sind verschlossen, der Server kann sie nicht lesen. Er prüft nur Form und
// Größe. „tzbericht“ in jeder Antwort sagt dem Programm, dass wirklich dieser Empfänger
// geantwortet hat und nicht die Anmeldeseite eines WLANs.
declare(strict_types=1);

const HOECHSTENS = 64 * 1024 * 1024;        // je Bericht
const GESAMT = 5 * 1024 * 1024 * 1024;      // alle zusammen
const TAGE = 90;                            // danach gelöscht
const JE_STUNDE = 30;                       // Berichte je Absender
const MENGE_AM_TAG = 150 * 1024 * 1024;      // je Absender; eine Halle hat oft nur eine Adresse
const MAILS_JE_STUNDE = 20;                 // zusammen
const KENNUNG = '/^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}\z/';
const NUMMER = '/^[A-Z]{3}-\d{3}\z/';

function antworte(int $status, array $o): never
{
    http_response_code($status);
    header('Content-Type: application/json');
    header('Cache-Control: no-store');
    echo json_encode(['tzbericht' => 1] + $o, JSON_UNESCAPED_UNICODE);
    exit;
}

/** Klartext-Kopf eines Berichts oder null. */
function kopf(string $datei): ?array
{
    $f = @fopen($datei, 'rb');
    if (!$f) return null;
    $gut = fgets($f, 32) === "TZBERICHT1\n";
    $zeile = $gut ? fgets($f, 8192) : false;
    fclose($f);
    if ($zeile === false || !str_ends_with($zeile, "\n")) return null;
    $k = json_decode($zeile, true);
    return is_array($k) && is_string($k['nummer'] ?? null) && preg_match(NUMMER, $k['nummer'])
        && is_string($k['kennung'] ?? null) && preg_match(KENNUNG, $k['kennung']) ? $k : null;
}

/** Text aus einem fremden Kopf für Liste und Mail: eine kurze Zeile. */
function kurz(array $k, string $feld): string
{
    $t = is_string($k[$feld] ?? null) ? $k[$feld] : '';
    return mb_substr(preg_replace('/[\x00-\x1f\x7f]+/', ' ', mb_scrub($t, 'UTF-8')), 0, 80, 'UTF-8');
}

function berichte(string $ablage): array
{
    $l = glob("$ablage/*.tzbericht") ?: [];
    usort($l, fn($a, $b) => filemtime($b) <=> filemtime($a));
    return $l;
}

/** Der Absender als Prüfwert mit dem Zugang als Geheimnis, damit sich keine Adresse zurückrechnen lässt. */
function absender(array $konfig): string
{
    $ip = @inet_pton($_SERVER['REMOTE_ADDR'] ?? '') ?: '';
    if (strlen($ip) === 16) $ip = substr($ip, 0, 8); // IPv6: ein Anschluss hat viele Adressen
    return substr(hash_hmac('sha256', $ip . date('Ymd'), (string)($konfig['zugang_sha256'] ?? '')), 0, 16);
}

/**
 * Verbucht $menge unter $was; false, wenn damit in $sekunden mehr als $hoechstens zusammenkäme.
 * Räumt zugleich Abgelaufenes weg.
 */
function darf(string $ablage, string $was, int $hoechstens, int $sekunden, int $menge = 1): bool
{
    $f = fopen("$ablage/zaehler.json", 'c+');
    if (!$f || !flock($f, LOCK_EX)) return false;
    $jetzt = time();
    $z = json_decode((string)stream_get_contents($f), true) ?: [];
    foreach ($z as $k => $posten)
        if (!($z[$k] = array_values(array_filter($posten, fn($p) => $p[1] > $jetzt)))) unset($z[$k]);
    $ok = array_sum(array_column($z[$was] ?? [], 0)) + $menge <= $hoechstens;
    if ($ok && $menge) $z[$was][] = [$menge, $jetzt + $sekunden];
    rewind($f);
    ftruncate($f, 0);
    fwrite($f, json_encode($z));
    fclose($f);
    return $ok;
}

$konfig = is_file(__DIR__ . '/konfig.php') ? require __DIR__ . '/konfig.php' : null;
$ablage = is_array($konfig) ? rtrim((string)($konfig['ablage'] ?? ''), '/') : '';
if ($ablage === '' || (!is_dir($ablage) && !@mkdir($ablage, 0700, true)) || !is_writable($ablage))
    antworte(503, ['fehler' => 'nicht eingerichtet']);

foreach (glob("$ablage/{*.tzbericht,*.teil}", GLOB_BRACE) ?: [] as $d)
    if (filemtime($d) < time() - (str_ends_with($d, '.teil') ? 86400 : TAGE * 86400)) @unlink($d);

$wer = absender($konfig);
darf($ablage, 'aufraeumen', 0, 0, 0);
$methode = $_SERVER['REQUEST_METHOD'] ?? '';

if ($methode === 'GET') {
    $soll = strtolower((string)($konfig['zugang_sha256'] ?? ''));
    $ist = hash('sha256', (string)($_SERVER['HTTP_X_ZUGANG'] ?? ''));
    if (strlen($soll) !== 64 || !hash_equals($soll, $ist)) {
        darf($ablage, "zugang:$wer", JE_STUNDE, 3600) || antworte(429, ['fehler' => 'zu oft']);
        antworte(403, ['fehler' => 'kein Zugang']);
    }
    if (isset($_GET['liste'])) {
        $l = [];
        foreach (berichte($ablage) as $d)
            if ($k = kopf($d))
                $l[] = ['nummer' => $k['nummer'], 'empfangen' => date('c', filemtime($d)), 'art' => kurz($k, 'art'),
                        'version' => kurz($k, 'version'), 'system' => kurz($k, 'system'), 'bytes' => filesize($d)];
        antworte(200, ['tzberichte' => $l]);
    }
    $nummer = is_string($_GET['nummer'] ?? null) ? $_GET['nummer'] : '';
    $treffer = preg_match(NUMMER, $nummer)
        ? array_values(array_filter(berichte($ablage), fn($d) => str_starts_with(basename($d), $nummer . '_'))) : [];
    $n = max(1, (int)(is_string($_GET['n'] ?? null) ? $_GET['n'] : 1));
    if ($d = $treffer[$n - 1] ?? null) {
        header('Content-Type: application/octet-stream');
        header('Content-Length: ' . filesize($d));
        header('Cache-Control: no-store');
        header('X-Anzahl: ' . count($treffer));
        readfile($d);
        exit;
    }
    antworte(404, ['fehler' => 'kein solcher Bericht']);
}

if ($methode !== 'PUT') antworte(405, ['fehler' => 'nur PUT und GET']);
if ((int)($_SERVER['CONTENT_LENGTH'] ?? 0) > HOECHSTENS) antworte(413, ['fehler' => 'zu groß']);
if (!darf($ablage, "bericht:$wer", JE_STUNDE, 3600)) antworte(429, ['fehler' => 'zu oft']);
if (array_sum(array_map('filesize', berichte($ablage))) > GESAMT) antworte(507, ['fehler' => 'Ablage voll']);

$teil = "$ablage/" . bin2hex(random_bytes(12)) . '.teil';
$ein = fopen('php://input', 'rb');
$aus = fopen($teil, 'xb');
$n = $ein && $aus ? stream_copy_to_stream($ein, $aus, HOECHSTENS + 1) : false;
$ganz = $aus && fclose($aus) && $n !== false;
if (!$ganz || $n > HOECHSTENS || (isset($_SERVER['CONTENT_LENGTH']) && $n !== (int)$_SERVER['CONTENT_LENGTH'])) {
    @unlink($teil);
    antworte($ganz && $n > HOECHSTENS ? 413 : 500, ['fehler' => 'nicht vollständig']);
}
$k = kopf($teil);
if (!$k) {
    @unlink($teil);
    antworte(400, ['fehler' => 'kein Bericht']);
}
// Derselbe Bericht noch einmal: Die Antwort ging beim ersten Mal unterwegs verloren.
if (glob("$ablage/*_{$k['kennung']}.tzbericht")) {
    @unlink($teil);
    antworte(200, ['nummer' => $k['nummer'], 'doppelt' => true]);
}
if (!darf($ablage, "menge:$wer", MENGE_AM_TAG, 86400, $n)) {
    @unlink($teil);
    antworte(429, ['fehler' => 'zu viel']);
}
chmod($teil, 0600);
if (!rename($teil, "$ablage/{$k['nummer']}_{$k['kennung']}.tzbericht")) antworte(500, ['fehler' => 'nicht gespeichert']);

if (($an = (string)($konfig['mail_an'] ?? '')) !== '' && darf($ablage, 'mail', MAILS_JE_STUNDE, 3600)) {
    $von = (string)($konfig['mail_von'] ?? '');
    @mail($an, "Tanzturnier-Bericht {$k['nummer']} (" . preg_replace('/[^a-z]/', '', kurz($k, 'art')) . ')',
          "Nummer: {$k['nummer']}\nArt: " . kurz($k, 'art') . "\nVersion: " . kurz($k, 'version') . "\nSystem: " . kurz($k, 'system')
          . "\n\nLesen: berichtleser --holen {$k['nummer']}\n",
          $von !== '' ? ['From' => $von, 'Content-Type' => 'text/plain; charset=utf-8'] : ['Content-Type' => 'text/plain; charset=utf-8']);
}
antworte(200, ['nummer' => $k['nummer']]);

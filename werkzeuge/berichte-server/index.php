<?php
// Empfänger der Fehlerberichte (docs/diagnose.md, „Server“). Eine Datei, keine Datenbank.
//
//   PUT               Bericht annehmen (öffentlich)
//   GET ?liste=1      Übersicht           } nur mit Kopf X-Zugang
//   GET ?nummer=…     neuester Bericht    }
//
// Die Berichte sind verschlossen, der Server kann sie nicht lesen. Er prüft nur Form und
// Größe. „tzbericht“ in jeder Antwort sagt dem Programm, dass wirklich dieser Empfänger
// geantwortet hat und nicht die Anmeldeseite eines WLANs.
declare(strict_types=1);

const HOECHSTENS = 64 * 1024 * 1024;        // je Bericht
const GESAMT = 5 * 1024 * 1024 * 1024;      // alle zusammen
const TAGE = 90;                            // danach gelöscht
const JE_STUNDE = 30;                       // Berichte je Absender
const KENNUNG = '/^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/';
const NUMMER = '/^[A-Z]{3}-\d{3}$/';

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

/** Zählt einen Eintrag für diesen Absender; false, wenn es in dieser Stunde zu viele sind. */
function darf(string $ablage, string $art, int $hoechstens): bool
{
    $f = fopen("$ablage/zaehler.json", 'c+');
    if (!$f || !flock($f, LOCK_EX)) return false;
    $jetzt = time();
    $z = json_decode((string)stream_get_contents($f), true) ?: [];
    // Nur ein Hash der Adresse, und nach einer Stunde ist er weg.
    $wer = $art . ':' . substr(hash('sha256', ($_SERVER['REMOTE_ADDR'] ?? '') . date('Ymd')), 0, 16);
    foreach ($z as $k => $zeiten)
        if (!($z[$k] = array_values(array_filter($zeiten, fn($t) => $t > $jetzt - 3600)))) unset($z[$k]);
    $ok = count($z[$wer] ?? []) < $hoechstens;
    if ($ok) $z[$wer][] = $jetzt;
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

$methode = $_SERVER['REQUEST_METHOD'] ?? '';

if ($methode === 'GET') {
    $soll = strtolower((string)($konfig['zugang_sha256'] ?? ''));
    $ist = hash('sha256', (string)($_SERVER['HTTP_X_ZUGANG'] ?? ''));
    if (strlen($soll) !== 64 || !hash_equals($soll, $ist)) {
        darf($ablage, 'zugang', JE_STUNDE) || antworte(429, ['fehler' => 'zu oft']);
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
    if (preg_match(NUMMER, $nummer))
        foreach (berichte($ablage) as $d)
            if (str_starts_with(basename($d), $nummer . '_')) {
                header('Content-Type: application/octet-stream');
                header('Content-Length: ' . filesize($d));
                header('Cache-Control: no-store');
                readfile($d);
                exit;
            }
    antworte(404, ['fehler' => 'kein solcher Bericht']);
}

if ($methode !== 'PUT') antworte(405, ['fehler' => 'nur PUT und GET']);
if ((int)($_SERVER['CONTENT_LENGTH'] ?? 0) > HOECHSTENS) antworte(413, ['fehler' => 'zu groß']);
if (!darf($ablage, 'bericht', JE_STUNDE)) antworte(429, ['fehler' => 'zu oft']);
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
chmod($teil, 0600);
if (!rename($teil, "$ablage/{$k['nummer']}_{$k['kennung']}.tzbericht")) antworte(500, ['fehler' => 'nicht gespeichert']);

if (($an = (string)($konfig['mail_an'] ?? '')) !== '') {
    $von = (string)($konfig['mail_von'] ?? '');
    @mail($an, "Tanzturnier-Bericht {$k['nummer']} (" . preg_replace('/[^a-z]/', '', kurz($k, 'art')) . ')',
          "Nummer: {$k['nummer']}\nArt: " . kurz($k, 'art') . "\nVersion: " . kurz($k, 'version') . "\nSystem: " . kurz($k, 'system')
          . "\n\nLesen: berichtleser --holen {$k['nummer']}\n",
          $von !== '' ? ['From' => $von, 'Content-Type' => 'text/plain; charset=utf-8'] : ['Content-Type' => 'text/plain; charset=utf-8']);
}
antworte(200, ['nummer' => $k['nummer']]);

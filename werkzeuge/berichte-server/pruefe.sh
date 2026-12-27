#!/usr/bin/env bash
# Spielt den Weg eines Berichts durch: Schlüssel anlegen, Bericht senden, auflisten, holen,
# öffnen. Aufruf: pruefe.sh <Ordner mit berichtleser>; braucht PHP und curl.
set -euo pipefail
hier=$(cd "$(dirname "$0")" && pwd)
leser=$(cd "$1" && pwd)/berichtleser
ort=$(mktemp -d)
trap '[ -z "${pid:-}" ] || kill "$pid"; rm -rf "$ort"' EXIT
mkdir -p "$ort/web"
cp "$hier/index.php" "$ort/web/"
port=$((20000 + RANDOM % 20000))
php -S "127.0.0.1:$port" -t "$ort/web" >"$ort/php.log" 2>&1 &
pid=$!
url=http://127.0.0.1:$port/
for _ in $(seq 50); do curl -s -o /dev/null "$url" && break; sleep 0.1; done
code() { curl -s -o "$ort/antwort" -w '%{http_code}' "$@"; }
soll() { [ "$2" = "$3" ] && echo "ok   $1" || { echo "FEHL $1: $2 statt $3"; cat "$ort/antwort"; exit 1; }; }

soll "ohne Einrichtung nimmt er nichts an" "$(code -X PUT --data-binary x "$url")" 503
# Eine eigene Schlüsseldatei: Die des Repositorys bleibt, wie sie ist.
echo '# Probe' >"$ort/oeffentlich.txt"
export TANZTURNIER_SCHLUESSELDATEI=$ort/oeffentlich.txt TANZTURNIER_BERICHT_URL=$url
export TANZTURNIER_BERICHT_ABLAGE=$ort/schluessel
"$leser" --schluessel-anlegen >"$ort/anlegen.txt"
hash=$(grep -oE '\b[0-9a-f]{64}\b' "$ort/anlegen.txt" | tail -1)
wort=$(cat "$ort/schluessel/berichte.zugang")
printf "<?php return ['ablage' => '%s', 'zugang_sha256' => '%s', 'mail_an' => ''];" "$ort/ablage" "$hash" >"$ort/web/konfig.php"
nummer=$("$leser" --probe)
datei=$(ls "$ort"/ablage/*.tzbericht)
soll "Bericht angenommen und nur einmal abgelegt" "$(basename "$datei" | cut -c1-7)" "$nummer"
soll "noch einmal: bekannt" "$(code -X PUT --data-binary "@$datei" "$url")$(grep -c doppelt "$ort/antwort")" 2001
soll "weiter nur einmal abgelegt" "$(ls "$ort/ablage" | grep -c tzbericht)" 1
soll "Unsinn abgelehnt" "$(code -X PUT --data-binary Unsinn "$url")" 400
soll "Pfad als Nummer abgelehnt" "$(printf 'TZBERICHT1\n{"nummer":"../../x","kennung":"a"}\nx' | code -X PUT --data-binary @- "$url")" 400
soll "Liste ohne Zugang" "$(code "$url?liste=1")" 403
soll "Liste mit falschem Zugang" "$(code -H 'X-Zugang: falsch' "$url?liste=1")" 403
soll "Liste mit Zugang" "$(code -H "X-Zugang: $wort" "$url?liste=1")$(grep -c "$nummer" "$ort/antwort")" 2001
soll "fremde Nummer" "$(code -H "X-Zugang: $wort" "$url?nummer=ZZZ-999")" 404
soll "Liste im Leser" "$("$leser" --liste | grep -c "$nummer")" 1
"$leser" --holen "$nummer" --nach "$ort/gelesen" >"$ort/leser.txt"
soll "geholt und geöffnet" "$(grep -rl Probebericht "$ort/gelesen" | wc -l)" 1
# Ein zweiter Bericht mit derselben Nummer verdeckt den ersten nicht.
sed '2s/"kennung":"[0-9a-f]\{8\}/"kennung":"00000000/' "$datei" >"$ort/zweiter"
soll "fremder Bericht mit gleicher Nummer" "$(code -X PUT --data-binary "@$ort/zweiter" "$url")" 200
"$leser" --holen "$nummer" --nach "$ort/beide" >"$ort/leser.txt" 2>&1 || true
soll "beide geholt, der echte lesbar" "$(grep -rl Probebericht "$ort"/beide* | wc -l)" 1
for _ in 1 2 3; do
    { printf 'TZBERICHT1\n{"nummer":"AAA-111","kennung":"%s"}\n' "$(cat /proc/sys/kernel/random/uuid)"; head -c 60000000 /dev/zero; } >"$ort/gross"
    letzter=$(code -X PUT --data-binary "@$ort/gross" "$url")
done
soll "Tagesmenge je Absender" "$letzter" 429
for _ in $(seq 40); do letzter=$(code -X PUT --data-binary Unsinn "$url"); done
soll "zu viele von einem Absender" "$letzter" 429
grep -E 'Warning|Notice|Fatal|Deprecated' "$ort/php.log" && exit 1
echo "Alles in Ordnung."

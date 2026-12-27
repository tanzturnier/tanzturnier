#!/usr/bin/env bash
# Lädt die Pakete aller Systeme mit paketablage hoch (docs/updates.md) und
# vergleicht danach, was der Download-Server ausliefert.
# Für den Job „Hochladen“ in .github/workflows/paket.yml.
#
# Aufruf: paket/ci/hochladen.sh vorbereiten           Image mit Qt und curl bauen, ohne Zugangsdaten
#         paket/ci/hochladen.sh hochladen ORDNER      ORDNER enthält die Pakete und paketablage
# Zugang aus der Umgebung (TANZTURNIER_FTP_*, TANZTURNIER_UPDATE_SCHLUESSEL);
# TANZTURNIER_FTP_ORDNER leer heißt: allen Anwendern als Update anbieten.
set -euo pipefail
IMAGE=tanzturnier-ablage

if [ "${1:-}" = vorbereiten ]; then
    # Dieselbe Distribution wie paket/linux/Dockerfile, dort ist paketablage gebaut.
    docker build -t "$IMAGE" - <<'DOCKER'
FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends libqt6network6 curl ca-certificates \
    && rm -rf /var/lib/apt/lists/*
DOCKER
    exit 0
fi
[ "${1:-}" = hochladen ] && [ -d "${2:-}" ] || { echo "Aufruf: $0 vorbereiten | hochladen ORDNER" >&2; exit 2; }
ORDNER=$(cd "$2" && pwd)

for n in TANZTURNIER_FTP_HOST TANZTURNIER_FTP_BENUTZER TANZTURNIER_FTP_KENNWORT TANZTURNIER_UPDATE_SCHLUESSEL; do
    # paketablage meldet fehlende FTP-Daten nur als Hinweis; hier wäre das ein stiller Ausfall.
    [ -n "${!n:-}" ] || { echo "Fehler: $n fehlt" >&2; exit 1; }
done

# Erst alles prüfen, dann hochladen: je System genau ein Paket, überall dieselbe Version.
SYSTEME=(mac windows-x64 linux-deb linux-rpm linux-appimage android)
declare -A MUSTER=([mac]='*-macos-arm64.dmg' [windows-x64]='*-windows-x64-*Installer.exe'
    [linux-deb]='*_amd64.deb' [linux-rpm]='*.x86_64.rpm' [linux-appimage]='*-x86_64.AppImage' [android]='tanzturnier-digi-*.apk')
declare -A DATEI
VERSION=
for s in "${SYSTEME[@]}"; do
    mapfile -t f < <(find "$ORDNER" -maxdepth 1 -type f -name "${MUSTER[$s]}")
    [ "${#f[@]}" = 1 ] || { echo "Fehler: ${#f[@]} Pakete für $s, erwartet eins" >&2; exit 1; }
    v=$(basename "${f[0]}" | grep -oE '[0-9]{2}\.[0-9]{4}\.[0-9]{4}' | head -1)
    [ "${VERSION:=$v}" = "$v" ] || { echo "Fehler: $s hat Version $v statt $VERSION" >&2; exit 1; }
    DATEI[$s]=$(basename "${f[0]}")
done
[ -n "$VERSION" ] || { echo "Fehler: keine Version im Dateinamen" >&2; exit 1; }
echo "Alle Systeme mit Version $VERSION, Ziel: ${TANZTURNIER_FTP_ORDNER:-alle Anwender}"

chmod +x "$ORDNER/paketablage"
for s in "${SYSTEME[@]}"; do
    # Bricht die Verbindung ab, noch einmal: Sonst hätten nur einige Systeme die neue Version.
    for versuch in 1 2 3; do
        if docker run --rm -v "$ORDNER":/p:ro -e TANZTURNIER_FTP_HOST -e TANZTURNIER_FTP_BENUTZER \
            -e TANZTURNIER_FTP_KENNWORT -e TANZTURNIER_UPDATE_SCHLUESSEL -e TANZTURNIER_FTP_ORDNER \
            "$IMAGE" /p/paketablage --system "$s" --version "$VERSION" "/p/${DATEI[$s]}"; then break; fi
        [ "$versuch" -lt 3 ] || { echo "Fehler: $s nicht hochgeladen" >&2; exit 1; }
        sleep 20
    done
done

# Zurückgelesen und geprüft hat paketablage jedes Paket schon. Hier nur noch, ob am Ende
# alle Systeme dieselbe Version anbieten, ohne die Pakete ein zweites Mal zu laden.
echo "== Angebot auf dem Download-Server"
BASIS=https://download.tanzturnier.app/${TANZTURNIER_FTP_ORDNER:+$TANZTURNIER_FTP_ORDNER/}
for s in "${SYSTEME[@]}"; do
    angaben=$(curl -fsS --retry 3 "$BASIS$s/aktuell.json" | jq -r .daten | base64 -d)
    dort=$(jq -r '[.version, .datei, .sha256] | join(" ")' <<<"$angaben")
    hier="$VERSION ${DATEI[$s]} $(sha256sum "$ORDNER/${DATEI[$s]}" | cut -d' ' -f1)"
    [ "$dort" = "$hier" ] || { echo "Fehler: $s bietet $dort an, erwartet $hier" >&2; exit 1; }
    echo "$s: $VERSION, $BASIS$s/${DATEI[$s]}"
done

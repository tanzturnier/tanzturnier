#!/usr/bin/env bash
# Installiert .deb und .rpm in frischen Containern, startet dort auch das AppImage
# und prüft, dass das Programm mit der Demo Bilder schreibt.
# Für GitHub Actions (.github/workflows/paket.yml), braucht x86-64 und Docker.
#
# Aufruf: paket/ci/linux-starten.sh ORDNER_MIT_PAKETEN
set -euo pipefail
ORDNER=$(cd "$1" && pwd)

# "$start" zeigt auf das Programm; es muss mindestens ein Bild entstehen.
PROBE='export QT_QPA_PLATFORM=offscreen TANZTURNIER_KEIN_NETZ=1
bilder=$(mktemp -d)
timeout 120 "$start" --demo --optikfotos "$bilder"
[ -n "$(find "$bilder" -name "*.png")" ] || { echo "Fehler: keine Bilder" >&2; exit 1; }
echo "gestartet, $(find "$bilder" -name "*.png" | wc -l) Bilder"'

echo "== .deb auf Debian 13"
docker run --rm -v "$ORDNER":/p:ro debian:trixie-slim bash -euo pipefail -c "
    apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq /p/*.deb >/dev/null
    start=tanzturnier; $PROBE"

echo "== .rpm auf Fedora"
docker run --rm -v "$ORDNER":/p:ro fedora:45 bash -euo pipefail -c "
    dnf install -y -q /p/*.rpm >/dev/null
    start=tanzturnier; $PROBE"

echo "== AppImage auf Ubuntu 24.04"
# Nur die Grafikbibliotheken kommen vom System, wie auf jedem Desktop; den Rest bringt das AppImage mit.
docker run --rm -v "$ORDNER":/p:ro ubuntu:24.04 bash -euo pipefail -c "
    apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq libegl1 libgl1 libopengl0 >/dev/null
    start=\$(echo /p/*.AppImage); $PROBE"

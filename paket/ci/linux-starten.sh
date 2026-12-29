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

# OMT: Die mitgelieferten Bibliotheken müssen sich laden lassen. Mit Avahi und IPv6 schickt das
# Programm sich selbst ein Bild; ohne eins von beiden endet die Probe mit einem Hinweis darauf.
# Schlägt trotz beidem etwas fehl, ist das Paket kaputt.
OMT='voll=0
if grep -qs . /proc/net/if_inet6 && command -v dbus-daemon >/dev/null && command -v avahi-daemon >/dev/null; then
    mkdir -p /run/dbus && dbus-daemon --system --fork && avahi-daemon -D --no-chroot --no-drop-root --no-rlimits && voll=1
fi
rc=0; aus=$(TZ_OMT_PAKET=1 timeout 60 "$start" --video-signale omt 2>&1) || rc=$?
echo "$aus" | grep OMT || true
if [ $rc != 0 ] && { [ $voll = 1 ] || ! echo "$aus" | grep -qE "avahi-daemon|IPv6"; }; then echo "Fehler: OMT" >&2; exit 1; fi'

# Hintergrundvideo: spielt das Paket mit seinem FFmpeg eine Datei ab?
VIDEO='TZ_HINTERGRUNDVIDEO=/v/hintergrund.mp4 timeout 60 "$start" --video-signale video'
DATEN=$(cd "$(dirname "$0")/../../tests/behave/daten" && pwd)

# Docker schaltet IPv6 in Containern ab, libomt braucht es.
V6=()
[ ! -e /proc/sys/net/ipv6 ] || V6=(--sysctl net.ipv6.conf.all.disable_ipv6=0)

echo "== .deb auf Debian 13"
docker run --rm ${V6[@]+"${V6[@]}"} -v "$ORDNER":/p:ro -v "$DATEN":/v:ro debian:trixie-slim bash -euo pipefail -c "
    apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq /p/*.deb >/dev/null
    start=tanzturnier; $PROBE
$OMT
$VIDEO"

echo "== .rpm auf Fedora"
docker run --rm ${V6[@]+"${V6[@]}"} -v "$ORDNER":/p:ro -v "$DATEN":/v:ro fedora:45 bash -euo pipefail -c "
    dnf install -y -q /p/*.rpm >/dev/null
    start=tanzturnier; $PROBE
$OMT
$VIDEO"

echo "== AppImage auf Ubuntu 24.04"
# Nur die Grafikbibliotheken kommen vom System, wie auf jedem Desktop; den Rest bringt das AppImage mit.
docker run --rm ${V6[@]+"${V6[@]}"} -v "$ORDNER":/p:ro -v "$DATEN":/v:ro ubuntu:24.04 bash -euo pipefail -c "
    apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq libegl1 libgl1 libopengl0 avahi-daemon >/dev/null
    start=\$(echo /p/*.AppImage); $PROBE
$OMT
$VIDEO"

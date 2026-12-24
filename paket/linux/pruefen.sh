#!/usr/bin/env bash
# Baut und prüft Tanzturnier unter Linux in einem Docker-Container (Debian 13, Qt 6.8).
# Der Quellbaum wird nur lesend eingehängt; Build-Dateien liegen im Docker-Volume
# "tanzturnier-linux-build" (Neuaufruf baut inkrementell).
#
# Aufruf (vom Projektordner):  paket/linux/pruefen.sh [bauen|test|selbsttest|paket|alles]
# Ergebnis des Pakets: build/plattform-linux/tanzturnier-*-linux-*.tar.gz
set -euo pipefail

WURZEL=$(cd "$(dirname "$0")/../.." && pwd)
SCHRITT=${1:-alles}
IMAGE=tanzturnier-linux
VOLUME=tanzturnier-linux-build

docker build -q -t "$IMAGE" -f "$WURZEL/paket/linux/Dockerfile" "$WURZEL/paket/linux" >/dev/null
docker volume inspect "$VOLUME" >/dev/null 2>&1 || docker volume create "$VOLUME" >/dev/null
mkdir -p "$WURZEL/build/plattform-linux"

lauf() {
    docker run --rm -e TANZTURNIER_LIZENZ_GEHEIMNIS -v "$WURZEL":/src:ro -v "$VOLUME":/build \
        -v "$WURZEL/build/plattform-linux":/out "$IMAGE" bash -euo pipefail -c "$1"
}

# TANZTURNIER_UPLOAD=ON: das Paket soll hochladen können; fehlt libcurl mit
# SFTP/FTPS im Container, scheitert das Konfigurieren mit klarer Meldung.
KONF='cmake -S /src -B /build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DTANZTURNIER_UPLOAD=ON >/dev/null'
BAUEN='cmake --build /build -j3'

case "$SCHRITT" in
bauen)      lauf "$KONF; $BAUEN" ;;
test)       lauf "$KONF; $BAUEN; ctest --test-dir /build --output-on-failure" ;;
selbsttest) lauf "$KONF; $BAUEN; /build/src/app/tanzturnier --selbsttest" ;;
paket)      lauf "/src/paket/linux/paket.sh /src /tmp/paketbau /out" ;;
alles)
    lauf "$KONF; $BAUEN; ctest --test-dir /build --output-on-failure; /build/src/app/tanzturnier --selbsttest"
    lauf "/src/paket/linux/paket.sh /src /tmp/paketbau /out"
    ;;
*) echo "Unbekannter Schritt: $SCHRITT" >&2; exit 2 ;;
esac

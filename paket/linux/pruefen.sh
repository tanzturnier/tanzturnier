#!/usr/bin/env bash
# Baut und prüft Tanzturnier unter Linux in einem Docker-Container (Debian 13, Qt 6.8).
# Der Quellbaum wird nur lesend eingehängt; Build-Dateien liegen je Architektur im
# Docker-Volume "tanzturnier-linux-build-<arch>" (Neuaufruf baut inkrementell).
#
# Aufruf (vom Projektordner):
#   paket/linux/pruefen.sh [bauen|test|selbsttest|pruefung|paket|alles] [arm64|amd64]
# „pruefung“ ist test und selbsttest in einem, für GitHub Actions.
# Umgebung: JOBS  Compiler und Tests gleichzeitig (Vorgabe 3 Compiler, Tests einzeln)
# Gibt es den Ordner build/ccache, dient er als Übersetzungsspeicher.
# Ohne zweite Angabe: Architektur dieses Rechners. Die andere läuft emuliert (langsam).
# Ergebnis des Pakets: build/plattform-linux/ (.tar.gz, .deb; für amd64 auch .rpm und AppImage).
# "paket" und "alles" laden die Pakete für amd64 hoch, wenn FTP-Daten in .env stehen
# (docs/updates.md); TANZTURNIER_HOCHLADEN=0 davor baut nur.
set -euo pipefail

WURZEL=$(cd "$(dirname "$0")/../.." && pwd)
SCHRITT=${1:-alles}
case "${2:-$(uname -m)}" in
arm64|aarch64) ARCH=arm64 ;;
amd64|x86_64)  ARCH=amd64 ;;
*) echo "Unbekannte Architektur: ${2:-$(uname -m)} (arm64 oder amd64)" >&2; exit 2 ;;
esac
PLATTFORM=linux/$ARCH
IMAGE=tanzturnier-linux-$ARCH
VOLUME=tanzturnier-linux-build-$ARCH

docker build --platform "$PLATTFORM" -q -t "$IMAGE" -f "$WURZEL/paket/linux/Dockerfile" "$WURZEL/paket" >/dev/null
docker volume inspect "$VOLUME" >/dev/null 2>&1 || docker volume create "$VOLUME" >/dev/null
mkdir -p "$WURZEL/build/plattform-linux"
CCACHE=()
if [ -d "$WURZEL/build/ccache" ]; then
    CCACHE=(-v "$WURZEL/build/ccache":/ccache -e CCACHE_DIR=/ccache -e CMAKE_CXX_COMPILER_LAUNCHER=ccache)
fi

lauf() {
    docker run --rm --platform "$PLATTFORM" -e TANZTURNIER_LIZENZ_GEHEIMNIS -e TANZTURNIER_ESV_TOKEN -e TANZTURNIER_HEATDRAW_TOKEN -e TANZTURNIER_HOCHLADEN \
        -e JOBS ${CCACHE[@]+"${CCACHE[@]}"} \
        -e TANZTURNIER_FTP_ORDNER -e TANZTURNIER_UPDATE_HINWEISE -v "$WURZEL":/src:ro -v "$VOLUME":/build \
        -v "$WURZEL/build/plattform-linux":/out "$IMAGE" bash -euo pipefail -c "$1"
}

# TANZTURNIER_UPLOAD=ON: das Paket soll hochladen können; fehlt libcurl mit
# SFTP/FTPS im Container, scheitert das Konfigurieren mit klarer Meldung.
KONF='cmake -S /src -B /build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DTANZTURNIER_UPLOAD=ON >/dev/null'
BAUEN='cmake --build /build -j${JOBS:-3}'

case "$SCHRITT" in
bauen)      lauf "$KONF; $BAUEN" ;;
test)       lauf "$KONF; $BAUEN; ctest --test-dir /build --output-on-failure" ;;
selbsttest) lauf "$KONF; $BAUEN; /build/src/app/tanzturnier --selbsttest" ;;
pruefung)
    # Eigener Bauordner ohne Optimierung und Debugdaten: übersetzt etwa doppelt so schnell.
    # Ausgeliefert wird daraus nichts, die Pakete baut paket.sh.
    lauf "cmake -S /src -B /build/pruefung -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \\
            -DCMAKE_CXX_FLAGS_RELWITHDEBINFO='-O0 -DNDEBUG' -DTANZTURNIER_UPLOAD=ON >/dev/null
        cmake --build /build/pruefung -j\${JOBS:-3}
        ok=0
        ctest --test-dir /build/pruefung --output-on-failure -j\${JOBS:-1} || ok=1
        # Allein, nicht neben den Tests: Er wartet mit Fristen auf Fenster und Netz.
        /build/pruefung/src/app/tanzturnier --selbsttest > /tmp/selbsttest.log 2>&1 || ok=1
        grep -a FEHLER /tmp/selbsttest.log || true
        tail -3 /tmp/selbsttest.log
        exit \$ok"
    ;;
paket)      lauf "/src/paket/linux/paket.sh /src /build/paket /out" ;;
alles)
    lauf "$KONF; $BAUEN; ctest --test-dir /build --output-on-failure; /build/src/app/tanzturnier --selbsttest"
    lauf "/src/paket/linux/paket.sh /src /build/paket /out"
    ;;
*) echo "Unbekannter Schritt: $SCHRITT" >&2; exit 2 ;;
esac

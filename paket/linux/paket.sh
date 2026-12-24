#!/usr/bin/env bash
# Baut das Linux-Paket: tanzturnier-<version>-linux-<arch>.tar.gz
#
# Inhalt: bin/tanzturnier, lib/ (Qt-Bibliotheken), plugins/ (Qt-Plugins),
# qt.conf und das Startskript "tanzturnier" in der Wurzel. Das Paket braucht
# nur grundlegende Systembibliotheken (siehe docs/bauen.md), kein installiertes Qt.
# Für das Hochladen (SFTP/FTPES) kommen libcurl (mit libssh2, OpenSSL) und
# libsecret vom System, wie OpenSSL für den Mehrplatzbetrieb: libcurl hat viele
# eigene Abhängigkeiten (nghttp2/3, ngtcp2, libpsl, librtmp, LDAP, Kerberos …);
# nur einen Teil mitzunehmen wäre brüchiger als keine. Debian 13: libcurl4t64.
#
# Die Videoausgabe über die Grafikkarte nimmt OpenGL vom System; die nötigen
# Qt-Plugins (xcbglintegrations, wayland-graphics-integration-client) sind dabei.
#
# Läuft auf jedem Linux mit Qt >= 6.8 Entwicklungspaketen (auch den privaten
# Headern, Debian: qt6-base-private-dev), cmake, ninja.
# Gedacht für den Container aus paket/linux/Dockerfile (siehe pruefen.sh).
#
# Aufruf:  paket.sh [Quellordner] [Bauordner] [Zielordner]
set -euo pipefail

QUELLE=$(cd "${1:-$(dirname "$0")/../..}" && pwd)
BAU=${2:-$QUELLE/build/plattform-linux-paket}
ZIEL=${3:-$BAU}
JOBS=${JOBS:-3}   # bewusst klein: C++-Übersetzung braucht ~1,5 GB je Job

mkdir -p "$BAU" "$ZIEL"
BAU=$(cd "$BAU" && pwd)
ZIEL=$(cd "$ZIEL" && pwd)

cmake -S "$QUELLE" -B "$BAU" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DTANZTURNIER_UPLOAD=ON
cmake --build "$BAU" -j"$JOBS"

VERSION=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$BAU/CMakeCache.txt")
VERSION=${VERSION:-unbekannt}
ARCH=$(uname -m)
NAME="tanzturnier-$VERSION-linux-$ARCH"
STAGE="$BAU/stage/$NAME"
rm -rf "$BAU/stage"
mkdir -p "$STAGE"

cmake --install "$BAU" --prefix "$STAGE" --strip

# --- Qt-Bibliotheken und Plugins einsammeln -------------------------------
mkdir -p "$STAGE/lib" "$STAGE/plugins"
QT_PLUGINS=$(qmake6 -query QT_INSTALL_PLUGINS)

# Plugins, die ein Desktop-Programm braucht (Fenstersystem, Druck, Bilder, Schrift).
for p in platforms platformthemes printsupport imageformats iconengines \
         xcbglintegrations generic tls networkinformation wayland-decoration-client \
         wayland-graphics-integration-client wayland-shell-integration; do
    [ -d "$QT_PLUGINS/$p" ] && cp -a "$QT_PLUGINS/$p" "$STAGE/plugins/"
done

# Abhängigkeiten aller Binärdateien (Programm + Plugins) per ldd bestimmen.
# Mitgenommen werden nur Qt und dessen nicht überall vorhandene Hilfsbibliotheken;
# libc, libstdc++, X11/xcb, GL, fontconfig, freetype, harfbuzz usw. bleiben beim System.
MITNEHMEN='/(libQt6[^/]*|libicu[^/]*|libdouble-conversion[^/]*|libpcre2-16[^/]*|libmd4c[^/]*|libb2)\.so'
mapfile -t BINAER < <(find "$STAGE/bin" "$STAGE/plugins" -type f \( -name 'tanzturnier' -o -name '*.so' \))
for b in "${BINAER[@]}"; do
    ldd "$b" 2>/dev/null | awk '/=> \//{print $3}'
done | sort -u | grep -E "$MITNEHMEN" | while read -r lib; do
    # Symlinks auflösen, Datei unter dem SONAME-Namen ablegen
    cp -L "$lib" "$STAGE/lib/$(basename "$lib")"
done
# Zweite Runde: Abhängigkeiten der gerade kopierten Bibliotheken (Qt -> ICU usw.)
for _ in 1 2; do
    for b in "$STAGE"/lib/*.so*; do
        ldd "$b" 2>/dev/null | awk '/=> \//{print $3}'
    done | sort -u | grep -E "$MITNEHMEN" | while read -r lib; do
        [ -e "$STAGE/lib/$(basename "$lib")" ] || cp -L "$lib" "$STAGE/lib/$(basename "$lib")"
    done
done
find "$STAGE/lib" -type f -name '*.so*' -exec strip --strip-unneeded {} + 2>/dev/null || true
find "$STAGE/plugins" -type f -name '*.so' -exec strip --strip-unneeded {} + 2>/dev/null || true

# Programm findet Qt-Bibliotheken über RUNPATH, Plugins über qt.conf.
patchelf --set-rpath '$ORIGIN/../lib' "$STAGE/bin/tanzturnier"
for so in "$STAGE"/plugins/*/*.so; do patchelf --set-rpath '$ORIGIN/../../lib' "$so"; done
for so in "$STAGE"/lib/libQt6*.so*; do patchelf --set-rpath '$ORIGIN' "$so" 2>/dev/null || true; done
printf '[Paths]\nPlugins = ../plugins\n' > "$STAGE/bin/qt.conf"

# Startskript: wählt Wayland oder X11 selbst (Qt-Standard), setzt nichts Fremdes.
cat > "$STAGE/tanzturnier" <<'SKRIPT'
#!/bin/sh
HIER=$(dirname "$(readlink -f "$0")")
exec "$HIER/bin/tanzturnier" "$@"
SKRIPT
chmod +x "$STAGE/tanzturnier"

cp "$QUELLE/README.md" "$STAGE/README.md"

( cd "$BAU/stage" && tar --owner=0 --group=0 -czf "$ZIEL/$NAME.tar.gz" "$NAME" )
echo "Paket: $ZIEL/$NAME.tar.gz ($(du -h "$ZIEL/$NAME.tar.gz" | cut -f1))"

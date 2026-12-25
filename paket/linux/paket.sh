#!/usr/bin/env bash
# Baut die Linux-Pakete: tanzturnier-<version>-linux-<arch>.tar.gz und, wo es
# dpkg gibt, tanzturnier_<version>_<amd64|arm64>.deb (Debian 13, Ubuntu ab 25.04).
# Stehen FTP-Daten in .env, geht das .deb für amd64 danach nach
# download.tanzturnier.app und wird als Update angeboten (docs/updates.md);
# TANZTURNIER_HOCHLADEN=0 baut nur.
#
# Inhalt des .tar.gz: bin/tanzturnier, lib/ (Qt-Bibliotheken), plugins/ (Qt-Plugins),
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

# Ändert sich der Quellstand während des Baus (git pull, Bearbeiten), mischt das
# Programm alten und neuen Code und stürzt ab. Dann kein Paket.
quellstand() {
    local g=(git -c 'safe.directory=*' --no-optional-locks -C "$QUELLE")
    { "${g[@]}" rev-parse HEAD
      "${g[@]}" diff HEAD -- CMakeLists.txt cmake src regelwerk lizenzen; } | sha256sum
}
STAND=$(quellstand)

cmake -S "$QUELLE" -B "$BAU" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
      -DTANZTURNIER_PAKET=ON -DTANZTURNIER_UPLOAD=ON
cmake --build "$BAU" -j"$JOBS"
[ "$(quellstand)" = "$STAND" ] || { echo "Fehler: Der Quellstand hat sich während des Baus geändert. Bitte neu bauen." >&2; exit 1; }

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
# libjpeg ist dabei, weil Debian (libjpeg.so.62) und Ubuntu (libjpeg.so.8) sich unterscheiden.
# libc, libstdc++, X11/xcb, GL, fontconfig, freetype, harfbuzz usw. bleiben beim System.
MITNEHMEN='/(libQt6[^/]*|libicu[^/]*|libdouble-conversion[^/]*|libpcre2-16[^/]*|libmd4c[^/]*|libjpeg|libb2)\.so'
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
# Alle, nicht nur Qt: RUNPATH vererbt sich nicht, libicuuc findet libicudata sonst nur im System.
for so in "$STAGE"/lib/*.so*; do patchelf --set-rpath '$ORIGIN' "$so"; done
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

# --- .deb ------------------------------------------------------------------
# Gleicher Inhalt unter /usr/lib/tanzturnier, dazu Startbefehl, Menüeintrag und
# Symbol. Qt bleibt im Paket: QRhi verlangt genau die Qt-Fassung des Baus.
if ! command -v dpkg-deb >/dev/null || ! command -v dpkg-shlibdeps >/dev/null; then
    echo "Kein .deb: dpkg-dev fehlt."
    exit 0
fi
DEB_ARCH=$(dpkg --print-architecture)
DEB="$ZIEL/tanzturnier_${VERSION}_$DEB_ARCH.deb"
W="$BAU/stage/deb"
P="$W/paket"
mkdir -p "$W/debian" "$P/DEBIAN" "$P/usr/bin" "$P/usr/lib" "$P/usr/share/applications" \
         "$P/usr/share/icons/hicolor/512x512/apps" "$P/usr/share/doc/tanzturnier"
cp -a "$STAGE" "$P/usr/lib/tanzturnier"
rm "$P/usr/lib/tanzturnier/tanzturnier" "$P/usr/lib/tanzturnier/README.md"
ln -s ../lib/tanzturnier/bin/tanzturnier "$P/usr/bin/tanzturnier"
cp "$QUELLE/paket/web/logo.png" "$P/usr/share/icons/hicolor/512x512/apps/tanzturnier.png"
cat > "$P/usr/share/applications/tanzturnier.desktop" <<'EINTRAG'
[Desktop Entry]
Type=Application
Name=Tanzturnier
Comment=Turniersoftware für den Tanzsport
Comment[en]=Dance competition software
Exec=tanzturnier
Icon=tanzturnier
Categories=Office;
StartupWMClass=Tanzturnier
EINTRAG
cat > "$P/usr/share/doc/tanzturnier/copyright" <<'RECHTE'
Tanzturnier steht unter der EUPL 1.2. Die Lizenztexte des Programms und der
mitgelieferten Bestandteile liegen in /usr/lib/tanzturnier/Lizenzen.
RECHTE

# Abhängigkeiten aus den Binärdateien bestimmen. Das GTK-Design ist nur ein
# Vorschlag, sonst zöge das Paket auf jedem System GTK nach.
printf 'Source: tanzturnier\n\nPackage: tanzturnier\nArchitecture: any\n' > "$W/debian/control"
L="$P/usr/lib/tanzturnier"
mapfile -t PFLICHT < <(find "$L/bin/tanzturnier" "$L/lib" "$L/plugins" -type f \
    \( -name tanzturnier -o -name '*.so*' \) -not -path '*/platformthemes/*')
mapfile -t WAHL < <(find "$L/plugins" -type f -path '*/platformthemes/*.so')
# Was im Paket liegt, darf es nicht vom System verlangen: libicu76 etwa gibt es
# nur in Debian 13, damit wäre das Paket unter Ubuntu nicht installierbar.
OHNE=()
while read -r p; do OHNE+=("-x$p"); done < <(
    for b in "$L"/lib/*.so*; do dpkg -S "*/$(basename "$b")" 2>/dev/null || true; done \
        | sed 's/:.*//' | sort -u)
( cd "$W" && dpkg-shlibdeps --ignore-missing-info "${OHNE[@]}" -l"$L/lib" -Tdebian/substvars \
    -dDepends "${PFLICHT[@]}" -dSuggests "${WAHL[@]}" )
feld() { sed -n "s/^shlibs:$1=//p" "$W/debian/substvars"; }
DEPENDS=$(feld Depends)
SUGGESTS=$(feld Suggests)
[ -n "$DEPENDS" ] || { echo "Fehler: Abhängigkeiten des .deb nicht bestimmbar" >&2; exit 1; }
{
    echo "Package: tanzturnier"
    echo "Version: $VERSION"
    echo "Architecture: $DEB_ARCH"
    echo "Maintainer: Tanzturnier (https://tanzturnier.app)"
    echo "Installed-Size: $(du -sk "$P/usr" | cut -f1)"
    # Gedruckt wird in Helvetica/Arial/Liberation Sans (docs/bauen.md).
    echo "Depends: $DEPENDS, fonts-liberation, ca-certificates"
    [ -z "$SUGGESTS" ] || echo "Suggests: $SUGGESTS"
    echo "Section: misc"
    echo "Priority: optional"
    echo "Homepage: https://tanzturnier.app"
    echo "Description: Turniersoftware für den Tanzsport"
    echo " Veranstaltung, Check-in, Wertung, Skating und Druck nach TSO- und WDSF-Regelwerk."
} > "$P/DEBIAN/control"
dpkg-deb --root-owner-group --build "$P" "$DEB" >/dev/null
echo "Paket: $DEB ($(du -h "$DEB" | cut -f1))"

# Das Programm sucht unter Linux nur auf x86-64 nach Updates (updateSystem()).
if [ "$DEB_ARCH" = amd64 ]; then
    "$BAU/src/update/paketablage" --system linux-deb --version "$VERSION" "$DEB"
else
    echo "Hochladen: nur für amd64, das Paket bleibt auf diesem Rechner."
fi

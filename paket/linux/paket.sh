#!/usr/bin/env bash
# Baut die Linux-Pakete: tanzturnier-<version>-linux-<arch>.tar.gz und, wo es
# dpkg gibt, tanzturnier_<version>_<amd64|arm64>.deb (Debian 13, Ubuntu ab 25.04).
# Auf x86-64 dazu tanzturnier-<version>-1.x86_64.rpm (Fedora, openSUSE) und
# tanzturnier-<version>-x86_64.AppImage, wo rpmbuild bzw. mksquashfs da sind.
# Stehen FTP-Daten in .env, gehen .deb, .rpm und AppImage für amd64 danach nach
# download.tanzturnier.app und werden als Update angeboten (docs/updates.md);
# TANZTURNIER_HOCHLADEN=0 baut nur.
#
# Inhalt des .tar.gz: bin/tanzturnier, lib/ (Qt-Bibliotheken), plugins/ (Qt-Plugins),
# qt.conf und das Startskript "tanzturnier" in der Wurzel. Das Paket braucht
# nur grundlegende Systembibliotheken (siehe docs/bauen.md), kein installiertes Qt.
# Für das Hochladen (SFTP/FTPES) kommen libcurl (mit libssh2, OpenSSL) und
# libsecret vom System, wie OpenSSL für den Mehrplatzbetrieb: libcurl hat viele
# eigene Abhängigkeiten (nghttp2/3, ngtcp2, libpsl, librtmp, LDAP, Kerberos …);
# nur einen Teil mitzunehmen wäre brüchiger als keine. Debian 13: libcurl4t64.
# .rpm und AppImage bringen dagegen ein schlankes libcurl mit libssh2 mit
# (Dockerfile): Fedora und openSUSE bauen ihres ohne libssh2.
#
# Die Videoausgabe über die Grafikkarte nimmt OpenGL vom System; die nötigen
# Qt-Plugins (xcbglintegrations, wayland-graphics-integration-client) sind dabei.
#
# libomt und libvmx (Videoausgabe über OMT) liegen neben dem Programm, nur dort findet
# libomt ihre Schwester. Sie kommen aus OMT_ORDNER (Standard /opt/omt, im Container
# fertig; sonst paket/omt/bauen.sh ORDNER). OMT_ORDNER= leer baut ohne.
#
# Das Hintergrundvideo spielt Qt Multimedia mit FFmpeg ab. Es kommt aus FFMPEG_SCHLANK (Standard
# /opt/ffmpeg-schlank, siehe Dockerfile), nicht vom System: Die Fassungen der Distributionen
# passen nicht zueinander, und ihre enthalten GPL-Teile. FFMPEG_SCHLANK= leer baut ohne.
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

OMT_ORDNER=${OMT_ORDNER-/opt/omt}
if [ -n "$OMT_ORDNER" ] && { [ ! -e "$OMT_ORDNER/libomt.so" ] || [ ! -e "$OMT_ORDNER/libvmx.so" ]; }; then
    echo "Fehler: OMT-Bibliotheken fehlen in $OMT_ORDNER. Bauen: paket/omt/bauen.sh $OMT_ORDNER, ohne sie packen: OMT_ORDNER= davor." >&2
    exit 1
fi

FFMPEG_SCHLANK=${FFMPEG_SCHLANK-/opt/ffmpeg-schlank}
FFMPEG_TEILE=(libavcodec.so.61 libavformat.so.61 libavutil.so.59 libswresample.so.5 libswscale.so.8)
if [ -n "$FFMPEG_SCHLANK" ]; then
    for f in "${FFMPEG_TEILE[@]}"; do
        [ -e "$FFMPEG_SCHLANK/lib/$f" ] || { echo "Fehler: $f fehlt in $FFMPEG_SCHLANK/lib (paket/linux/Dockerfile). Ohne Hintergrundvideo packen: FFMPEG_SCHLANK= davor." >&2; exit 1; }
    done
fi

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
[ -z "$OMT_ORDNER" ] || install -m 755 "$OMT_ORDNER/libomt.so" "$OMT_ORDNER/libvmx.so" "$STAGE/bin/"
# Zeilennummern für Absturzberichte, kommen in kein Paket (docs/diagnose.md)
objcopy --only-keep-debug "$BAU/src/app/tanzturnier" "$BAU/$NAME.debug"
gzip -c "$BAU/$NAME.debug" > "$ZIEL/$NAME.debug.gz"
rm "$BAU/$NAME.debug"

# --- Qt-Bibliotheken und Plugins einsammeln -------------------------------
mkdir -p "$STAGE/lib" "$STAGE/plugins"
QT_PLUGINS=$(qmake6 -query QT_INSTALL_PLUGINS)

# Plugins, die ein Desktop-Programm braucht (Fenstersystem, Druck, Bilder, Schrift).
for p in platforms platformthemes printsupport imageformats iconengines \
         xcbglintegrations generic tls networkinformation wayland-decoration-client \
         wayland-graphics-integration-client wayland-shell-integration; do
    [ -d "$QT_PLUGINS/$p" ] && cp -a "$QT_PLUGINS/$p" "$STAGE/plugins/"
done

# Hintergrundvideo: nur das Plugin für FFmpeg, nicht das für GStreamer.
if [ -n "$FFMPEG_SCHLANK" ]; then
    mkdir -p "$STAGE/plugins/multimedia"
    cp "$QT_PLUGINS/multimedia/libffmpegmediaplugin.so" "$STAGE/plugins/multimedia/"
    for f in "${FFMPEG_TEILE[@]}"; do cp -L "$FFMPEG_SCHLANK/lib/$f" "$STAGE/lib/$f"; done
    chmod 755 "$STAGE"/lib/lib{av,sw}*.so.*
fi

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
# Dasselbe Programm, nur für den Check-in.
cat > "$STAGE/tanzturnier-checkin" <<'SKRIPT'
#!/bin/sh
HIER=$(dirname "$(readlink -f "$0")")
exec "$HIER/bin/tanzturnier" --checkin "$@"
SKRIPT
chmod +x "$STAGE/tanzturnier" "$STAGE/tanzturnier-checkin"

cp "$QUELLE/README.md" "$STAGE/README.md"

( cd "$BAU/stage" && tar --owner=0 --group=0 -czf "$ZIEL/$NAME.tar.gz" "$NAME" )
echo "Paket: $ZIEL/$NAME.tar.gz ($(du -h "$ZIEL/$NAME.tar.gz" | cut -f1))"

# --- Verzeichnisbaum für .deb und .rpm --------------------------------------
# Gleicher Inhalt unter /usr/lib/tanzturnier, dazu Startbefehl, Menüeintrag und
# Symbol. Qt bleibt im Paket: QRhi verlangt genau die Qt-Fassung des Baus.
BAUM="$BAU/stage/baum"
mkdir -p "$BAUM/usr/bin" "$BAUM/usr/lib" "$BAUM/usr/share/applications" "$BAUM/usr/share/icons/hicolor/512x512/apps"
cp -a "$STAGE" "$BAUM/usr/lib/tanzturnier"
rm "$BAUM/usr/lib/tanzturnier/tanzturnier" "$BAUM/usr/lib/tanzturnier/README.md"
ln -s ../lib/tanzturnier/bin/tanzturnier "$BAUM/usr/bin/tanzturnier"
ln -s ../lib/tanzturnier/tanzturnier-checkin "$BAUM/usr/bin/tanzturnier-checkin"
cp "$QUELLE/paket/linux/tanzturnier.png" "$BAUM/usr/share/icons/hicolor/512x512/apps/tanzturnier.png"
cat > "$BAUM/usr/share/applications/tanzturnier.desktop" <<'EINTRAG'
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
cat > "$BAUM/usr/share/applications/tanzturnier-checkin.desktop" <<'EINTRAG'
[Desktop Entry]
Type=Application
Name=Tanzturnier Check-in
Comment=Nur Check-in, verbunden mit einer Veranstaltung im Netz
Comment[en]=Check-in only, connected to an event on the network
Exec=tanzturnier-checkin
Icon=tanzturnier
Categories=Office;
StartupWMClass=Tanzturnier
EINTRAG

# Fertige Pakete: „<Ordner auf dem Server> <Datei>“. Hochgeladen wird erst, wenn
# alle da sind, sonst stünden verschiedene Versionen auf der Download-Seite.
FERTIG=()

# --- .deb ------------------------------------------------------------------
bau_deb() {
    local DEB_ARCH DEB W P L DEPENDS SUGGESTS p
    DEB_ARCH=$(dpkg --print-architecture)
    DEB="$ZIEL/tanzturnier_${VERSION}_$DEB_ARCH.deb"
    W="$BAU/stage/deb"
    P="$W/paket"
    mkdir -p "$W/debian" "$P/DEBIAN" "$P/usr"
    cp -a "$BAUM/usr/." "$P/usr/"
    mkdir -p "$P/usr/share/doc/tanzturnier"
    cat > "$P/usr/share/doc/tanzturnier/copyright" <<'RECHTE'
Tanzturnier steht unter der EUPL 1.2. Die Lizenztexte des Programms und der
mitgelieferten Bestandteile liegen in /usr/lib/tanzturnier/Lizenzen.
RECHTE

    # Abhängigkeiten aus den Binärdateien bestimmen. Das GTK-Design ist nur ein
    # Vorschlag, sonst zöge das Paket auf jedem System GTK nach.
    printf 'Source: tanzturnier\n\nPackage: tanzturnier\nArchitecture: any\n' > "$W/debian/control"
    L="$P/usr/lib/tanzturnier"
    mapfile -t PFLICHT < <(find "$L/bin" "$L/lib" "$L/plugins" -type f \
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
    DEPENDS=$(sed -n 's/^shlibs:Depends=//p' "$W/debian/substvars")
    SUGGESTS=$(sed -n 's/^shlibs:Suggests=//p' "$W/debian/substvars")
    [ -n "$DEPENDS" ] || { echo "Fehler: Abhängigkeiten des .deb nicht bestimmbar" >&2; exit 1; }
    {
        echo "Package: tanzturnier"
        echo "Version: $VERSION"
        echo "Architecture: $DEB_ARCH"
        echo "Maintainer: Tanzturnier (https://tanzturnier.app)"
        echo "Installed-Size: $(du -sk "$P/usr" | cut -f1)"
        # Gedruckt wird in Helvetica/Arial/Liberation Sans (docs/bauen.md).
        echo "Depends: $DEPENDS, fonts-liberation, ca-certificates"
        # OMT meldet sich über Avahi im Netz an (libomt lädt libavahi-client selbst).
        [ -z "$OMT_ORDNER" ] || echo "Recommends: avahi-daemon, libavahi-client3"
        [ -z "$SUGGESTS" ] || echo "Suggests: $SUGGESTS"
        echo "Section: misc"
        echo "Priority: optional"
        echo "Homepage: https://tanzturnier.app"
        echo "Description: Turniersoftware für den Tanzsport"
        echo " Veranstaltung, Check-in, Wertung, Skating und Druck nach TSO- und WDSF-Regelwerk."
    } > "$P/DEBIAN/control"
    dpkg-deb --root-owner-group --build "$P" "$DEB" >/dev/null
    echo "Paket: $DEB ($(du -h "$DEB" | cut -f1))"
    FERTIG+=("linux-deb $DEB")
}
if command -v dpkg-deb >/dev/null && command -v dpkg-shlibdeps >/dev/null; then
    bau_deb
else
    echo "Kein .deb: dpkg-dev fehlt."
fi

# --- Gemeinsames für .rpm und AppImage -------------------------------------
CURL_SCHLANK=${CURL_SCHLANK:-/opt/curl-schlank/lib}

# Schlankes libcurl und libssh2 in den lib-Ordner $1 legen.
curl_dazu() {
    cp -L "$CURL_SCHLANK/libcurl.so.4" "$1/libcurl.so.4"
    cp -L "$(ldd "$CURL_SCHLANK/libcurl.so.4" | awk '$1 == "libssh2.so.1" {print $3}')" "$1/libssh2.so.1"
    chmod 755 "$1/libcurl.so.4" "$1/libssh2.so.1"
    strip --strip-unneeded "$1/libcurl.so.4" "$1/libssh2.so.1"
    patchelf --set-rpath '$ORIGIN' "$1/libcurl.so.4" "$1/libssh2.so.1"
}

# Rechtehinweise der Debian-Pakete, aus denen die Dateien $2… stammen, nach $1.
rechte_dazu() {
    local ziel=$1 f p
    shift
    mkdir -p "$ziel"
    for f in "$@"; do dpkg -S "*/$(basename "$f")" 2>/dev/null || true; done | sed 's/:.*//' | sort -u |
        while read -r p; do
            [ ! -e "/usr/share/doc/$p/copyright" ] || cp -L "/usr/share/doc/$p/copyright" "$ziel/$p.txt"
        done
}

# Alle Binärdateien unter $1, ohne das GTK-Design (nur ein Vorschlag, siehe .deb).
binaer() {
    find "$1/bin" "$1/lib" "$1/plugins" -type f \( -name tanzturnier -o -name '*.so*' \) \
        -not -path '*/platformthemes/*'
}

# --- .rpm ------------------------------------------------------------------
# Abhängigkeiten als SONAME (libX11.so.6()(64bit)): Diese Namen verstehen Fedora
# und openSUSE gleich, Paketnamen unterscheiden sich. Selbst bestimmt statt von
# rpmbuild: Das böte sonst das mitgelieferte Qt dem ganzen System an und verlangte
# Symbolfassungen, die nur Debian vergibt.
bau_rpm() {
    local W="$BAU/stage/rpm" RPM="$ZIEL/tanzturnier-$VERSION-1.$ARCH.rpm" L
    mkdir -p "$W/baum"
    cp -a "$BAUM/usr" "$W/baum/"
    L="$W/baum/usr/lib/tanzturnier"
    curl_dazu "$L/lib"
    rechte_dazu "$L/Lizenzen/debian" "$L"/lib/*.so*
    mapfile -t BIN < <(binaer "$L")
    {
        echo "Name: tanzturnier"
        echo "Version: $VERSION"
        echo "Release: 1"
        echo "Summary: Turniersoftware für den Tanzsport"
        echo "License: EUPL-1.2"
        echo "URL: https://tanzturnier.app"
        echo "AutoReqProv: no"
        # Gedruckt wird in Helvetica/Arial/Liberation Sans (docs/bauen.md);
        # das Schriftpaket heißt bei Fedora anders als bei openSUSE.
        echo "Requires: (liberation-sans-fonts or liberation-fonts)"
        echo "Requires: ca-certificates"
        # OMT meldet sich über Avahi im Netz an (libomt lädt libavahi-client selbst).
        [ -z "$OMT_ORDNER" ] || printf 'Recommends: %s\n' avahi 'libavahi-client.so.3()(64bit)'
        for b in "${BIN[@]}"; do objdump -p "$b" | awk '/NEEDED/{print $2}'; done | sort -u |
            while read -r so; do
                case "$so" in ld-linux*) continue ;; esac
                [ -e "$L/lib/$so" ] || echo "Requires: $so()(64bit)"
            done
        # Zu alte Systeme lehnt schon die Installation ab, nicht erst der Start.
        for paar in GLIBC:libc.so.6 GLIBCXX:libstdc++.so.6 OPENSSL:libssl.so.3; do
            f=$(for b in "${BIN[@]}"; do objdump -T "$b" 2>/dev/null; done | grep -v ' CURL_' |
                grep -oE "\(${paar%%:*}_[0-9]+\.[0-9.]+\)" | tr -d '()' | sort -uV | tail -1)
            [ -z "$f" ] || echo "Requires: ${paar#*:}($f)(64bit)"
        done
        echo "%description"
        echo "Veranstaltung, Check-in, Wertung, Skating und Druck nach TSO- und WDSF-Regelwerk."
        echo "%install"
        echo "cp -a '$W/baum/.' '%{buildroot}/'"
        echo "%files"
        echo "%defattr(-,root,root,-)"
        echo "/usr/bin/tanzturnier"
        echo "/usr/bin/tanzturnier-checkin"
        echo "/usr/lib/tanzturnier"
        echo "/usr/share/applications/tanzturnier.desktop"
        echo "/usr/share/applications/tanzturnier-checkin.desktop"
        echo "/usr/share/icons/hicolor/512x512/apps/tanzturnier.png"
    } > "$W/tanzturnier.spec"
    rpmbuild -bb --quiet --target "$ARCH-linux" --define "_topdir $W" --define "_dbpath $W/db" --define "_rpmdir $W/aus" \
        --define "__os_install_post %{nil}" --define "debug_package %{nil}" --define "_build_id_links none" \
        --define "_binary_payload w19.zstdio" "$W/tanzturnier.spec"
    cp "$W/aus/$ARCH/tanzturnier-$VERSION-1.$ARCH.rpm" "$RPM"
    echo "Paket: $RPM ($(du -h "$RPM" | cut -f1))"
    FERTIG+=("linux-rpm $RPM")
}

# --- AppImage ---------------------------------------------------------------
# Kopf (appimage/laufzeit.c) + SquashFS. Bibliotheken, die das .deb vom System
# verlangt, liegen unter ersatz/ und springen nur ein, wo sie fehlen
# (appimage/apprun.c). Grafiktreiber (GL, EGL, DRM) kommen immer vom System.
# glibc und libstdc++ liegen unter grundlage/, für Systeme mit älteren; dann
# startet das Programm über den Lader usr/bin/tanzturnier-lader.
bau_appimage() {
    local W="$BAU/stage/appimage" APP="$ZIEL/tanzturnier-$VERSION-$ARCH.AppImage" D lib so kennung f
    local WARN=(-O2 -Wall -Wextra -s)
    D="$W/AppDir"
    mkdir -p "$D/usr" "$D/ersatz" "$D/grundlage" "$D/schriften"
    cp -a "$BAUM/usr/lib/tanzturnier/." "$D/usr/"
    # Ein Desktop-Programm läuft unter X11; die Treiber für Geräte ohne
    # Fenstersystem zögen nur libinput, tslib und mehr nach.
    rm -rf "$D/usr/plugins/generic"
    rm -f "$D"/usr/plugins/platforms/lib{qeglfs,qlinuxfb,qvkkhrdisplay,qvnc,qminimalegl}.so "$D"/usr/lib/libQt6EglFS*
    curl_dazu "$D/usr/lib"

    mapfile -t BIN < <(binaer "$D/usr")
    for b in "${BIN[@]}"; do ldd "$b" | awk '/=> \//{print $1, $3}'; done | sort -u |
        grep -vE '^(ld-linux[^ ]*|lib(c|m|dl|rt|pthread|resolv|util|stdc\+\+|gcc_s|GL|GLX|GLdispatch|OpenGL|EGL|drm|gbm))\.so' |
        while read -r so lib; do
            [ ! -e "$D/usr/lib/$so" ] || continue
            mkdir -p "$D/ersatz/$so"
            cp -L "$lib" "$D/ersatz/$so/$so"
        done
    # glibc und libstdc++ gehören zusammen und zum Lader, deshalb immer alle.
    for so in libc.so.6 libm.so.6 libdl.so.2 librt.so.1 libpthread.so.0 libresolv.so.2 libutil.so.1 libstdc++.so.6 libgcc_s.so.1; do
        lib=$(ldconfig -p | awk -v so="$so" '$1 == so && !n++ {print $NF}')
        [ -n "$lib" ] || { echo "Fehler: $so für das AppImage nicht gefunden" >&2; exit 1; }
        cp -L "$lib" "$D/grundlage/$so"
    done
    cp -L /lib64/ld-linux-x86-64.so.2 "$D/usr/bin/tanzturnier-lader"
    chmod 755 "$D"/grundlage/* "$D/usr/bin/tanzturnier-lader"
    # libpxbackend sucht libproxy sonst nur in seinem eigenen Ordner.
    find "$D/ersatz" -type f -exec patchelf --remove-rpath {} +

    cp /usr/share/fonts/truetype/liberation/LiberationSans-*.ttf "$D/schriften/"
    cat > "$D/schriften/fonts.conf" <<'SCHRIFT'
<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "fonts.dtd">
<fontconfig>
  <include ignore_missing="yes">/etc/fonts/fonts.conf</include>
  <dir prefix="relative">.</dir>
  <cachedir prefix="xdg">fontconfig</cachedir>
</fontconfig>
SCHRIFT
    rechte_dazu "$D/usr/Lizenzen/debian" "$D"/usr/lib/*.so* "$D"/ersatz/*/* "$D"/grundlage/* "$D"/schriften/*.ttf libsquashfuse.a libzstd.a

    cp "$BAUM/usr/share/applications/tanzturnier.desktop" "$D/"
    cp "$QUELLE/paket/linux/tanzturnier.png" "$D/tanzturnier.png"
    ln -s tanzturnier.png "$D/.DirIcon"
    gcc "${WARN[@]}" -o "$D/AppRun" "$QUELLE/paket/linux/appimage/apprun.c" -ldl

    mksquashfs "$D" "$W/abbild" -noappend -all-root -no-xattrs -comp zstd -Xcompression-level 19 -b 256K \
        -processors "$JOBS" -quiet -no-progress
    kennung="$VERSION-$(sha256sum "$W/abbild" | cut -c1-16)"
    gcc "${WARN[@]}" -DKENNUNG="\"$kennung\"" -o "$W/kopf" "$QUELLE/paket/linux/appimage/laufzeit.c" \
        -Wl,-Bstatic -lsquashfuse -lzstd -Wl,-Bdynamic
    # Diese beiden laufen vor dem Lader, also mit der glibc des Systems.
    for f in "$W/kopf" "$D/AppRun"; do
        so=$(objdump -T "$f" | grep -oE 'GLIBC_[0-9.]+' | sort -uV | tail -1)
        [ "$(printf '%s\nGLIBC_2.34\n' "$so" | sort -V | tail -1)" = GLIBC_2.34 ] ||
            { echo "Fehler: ${f##*/} verlangt $so, das AppImage soll ab glibc 2.34 laufen" >&2; exit 1; }
    done
    # Kennzeichen „AI“, Typ 2: daran erkennen Dateimanager und AppImageLauncher das Format.
    printf 'AI\002' | dd of="$W/kopf" bs=1 seek=8 conv=notrunc status=none
    cat "$W/kopf" "$W/abbild" > "$APP"
    chmod 755 "$APP"
    echo "Paket: $APP ($(du -h "$APP" | cut -f1))"
    FERTIG+=("linux-appimage $APP")
}

# Das Programm sucht unter Linux nur auf x86-64 nach Updates (updateSystem()).
if [ "$ARCH" != x86_64 ]; then
    echo "Kein .rpm, kein AppImage, kein Hochladen: nur für x86-64."
    exit 0
fi
if [ ! -e "$CURL_SCHLANK/libcurl.so.4" ]; then
    echo "Kein .rpm und kein AppImage: schlankes libcurl fehlt (paket/linux/Dockerfile)."
else
    if command -v rpmbuild >/dev/null; then bau_rpm; else echo "Kein .rpm: rpmbuild fehlt."; fi
    if command -v mksquashfs >/dev/null; then bau_appimage; else echo "Kein AppImage: squashfs-tools fehlt."; fi
fi

for f in "${FERTIG[@]}"; do
    "$BAU/src/update/paketablage" --system "${f%% *}" --version "$VERSION" "${f#* }"
done

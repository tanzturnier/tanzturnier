#!/usr/bin/env bash
# Baut das macOS-Paket: Tanzturnier.app (eigenständig, Qt und libcurl eingebettet)
# und eine DMG. Ohne Signierung/Notarisierung. Voraussetzung: Qt (z. B. Homebrew),
# cmake, ninja, curl und libssh2 aus Homebrew (brew install curl libssh2) für das
# Hochladen per SFTP/FTPES – das System-libcurl kann kein SFTP.
#
# Aufruf:  paket/mac/paket.sh [Bauordner]      (Standard: build/plattform-mac-paket)
# Ergebnis: DMG im Bauordner und als Kopie in build/ (neben dem Windows-Installer).
# Umgebung: QT_PREFIX    Qt-Installation (Standard: $(brew --prefix qt))
#           CURL_PREFIX  libcurl mit SFTP/FTPS (Standard: $(brew --prefix curl))
#           PAKET_OMT=0  ohne die OMT-Bibliotheken packen (sonst baut paket/omt/bauen.sh sie, einmal je Stand)
#           PAKET_KOPIE=0  DMG nicht nach build/ kopieren und nicht hochladen (Probebau)
#           TANZTURNIER_HOCHLADEN=0  nicht hochladen
# Stehen FTP-Daten in .env, geht die DMG danach nach download.tanzturnier.app und
# wird als Update angeboten (docs/updates.md).
set -euo pipefail

WURZEL=$(cd "$(dirname "$0")/../.." && pwd)
BAU=${1:-$WURZEL/build/plattform-mac-paket}
QT_PREFIX=${QT_PREFIX:-$(brew --prefix qt)}
CURL_PREFIX=${CURL_PREFIX:-$(brew --prefix curl)}
ARCH=$(uname -m)

cmake -S "$WURZEL" -B "$BAU" -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DBUILD_TESTING=OFF \
      -DTANZTURNIER_PAKET=ON -DTANZTURNIER_UPLOAD=ON -DCURL_ROOT="$CURL_PREFIX" \
      -DCMAKE_DISABLE_FIND_PACKAGE_WrapVulkanHeaders=ON   # Vulkan wird nicht benutzt
cmake --build "$BAU"

VERSION=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$BAU/CMakeCache.txt")
VERSION=${VERSION:-unbekannt}

APP="$BAU/src/app/tanzturnier.app"
[ -d "$APP" ] || { echo "Fehler: $APP nicht gefunden" >&2; exit 1; }

# Zeilennummern für Absturzberichte, kommen nicht ins Paket (docs/diagnose.md). Nur jetzt
# möglich: dsymutil liest die Objektdateien dieses Baus.
SYMBOLE="$BAU/tanzturnier-$VERSION-macos-$ARCH.dSYM"
rm -rf "$SYMBOLE" "$SYMBOLE.zip"
dsymutil "$APP/Contents/MacOS/tanzturnier" -o "$SYMBOLE"
ditto -c -k --keepParent "$SYMBOLE" "$SYMBOLE.zip"

# Frische Kopie, damit der Baum des Entwicklungsbaus unverändert bleibt.
PAKET="$BAU/paket"
rm -rf "$PAKET"
mkdir -p "$PAKET"
cp -R "$APP" "$PAKET/Tanzturnier.app"

# Qt-Frameworks und Plugins einbetten, Pfade auf @executable_path umschreiben.
# macdeployqt kopiert auch die übrigen Bibliotheken außerhalb des Systems mit
# (libcurl, libssh2, OpenSSL, nghttp2/3, ngtcp2, zstd, brotli, …); die Prüfung
# unten stellt sicher, dass kein Verweis auf Homebrew übrig bleibt.
# Keine Entwickler-Signierung. Auf Apple Silicon verlangt
# macOS eine Signatur; die ad-hoc-Signatur unten genügt für den lokalen Start.
#
# Homebrew-Qt ist in Einzelpakete geteilt; macdeployqt findet QtPdf/QtSvg/
# QtVirtualKeyboard nicht und kopiert deren Plugins trotzdem. Das Programm braucht
# sie nicht (kein SVG, keine Bildschirmtastatur); sie werden unten entfernt. Nur
# diese erwarteten Meldungen (je zwei Zeilen) ausblenden, alle anderen bleiben
# sichtbar. Ob im fertigen Bündel wirklich nichts fehlt, prüft das Skript am Ende.
erwartete_meldungen_ausblenden() {
    awk '/^ERROR: Cannot resolve rpath "@rpath\/Qt(Pdf|Svg|VirtualKeyboard|VirtualKeyboardQml)\.framework\// { weg = 1; next }
         weg && /^ERROR:  using / { weg = 0; next }
         { weg = 0; print }'
}
"$QT_PREFIX/bin/macdeployqt" "$PAKET/Tanzturnier.app" -always-overwrite 2>&1 \
    | erwartete_meldungen_ausblenden

CONTENTS="$PAKET/Tanzturnier.app/Contents"
# Alle Mach-O-Dateien des Bündels. Die Binärdateien in den Qt-Frameworks
# (Versions/A/QtGui …) sind nicht ausführbar markiert und müssen mit hinein,
# sonst gelten z. B. QtDBus als unbenutzt und Verweise darin bleiben ungeprüft.
macho_dateien() {
    find "$1" -type f \( -perm -u+x -o -name '*.dylib' -o -path '*.framework/Versions/*' \) \
        -not -path '*/Resources/*' -not -path '*/Headers/*' -not -name '*.plist' -not -name '*.prl'
}
rm -f "$CONTENTS/PlugIns/iconengines/libqsvgicon.dylib" \
      "$CONTENTS/PlugIns/imageformats/libqpdf.dylib" \
      "$CONTENTS/PlugIns/platforminputcontexts/libqtvirtualkeyboardplugin.dylib"
rmdir "$CONTENTS/PlugIns/iconengines" "$CONTENTS/PlugIns/platforminputcontexts" 2>/dev/null || true
# Frameworks, die danach niemand mehr einbindet (Qml/Quick kamen nur über die
# Bildschirmtastatur), entfernen – wiederholen, bis nichts mehr wegfällt.
geaendert=1
while [ "$geaendert" = 1 ]; do
    geaendert=0
    for fw in "$CONTENTS"/Frameworks/Qt*.framework; do
        name=$(basename "$fw" .framework)
        genutzt=0
        while IFS= read -r datei; do
            case "$datei" in "$fw"/*) continue ;; esac
            if otool -L "$datei" 2>/dev/null | tail -n +2 | grep -q "$name.framework/"; then genutzt=1; break; fi
        done < <(macho_dateien "$CONTENTS")
        if [ "$genutzt" = 0 ]; then rm -rf "$fw"; geaendert=1; fi
    done
done

# Suchpfade (LC_RPATH) auf Homebrew entfernen: Das Programm trägt vom Bauen
# "/opt/homebrew/opt/qt/lib"; auf einem Rechner mit Homebrew-Qt lädt es sonst
# Teile von dort neben den eingebetteten (zwei QtCore in einem Prozess).
while IFS= read -r datei; do
    otool -l "$datei" 2>/dev/null | awk '/cmd LC_RPATH/{r=1} r&&/ path /{print $2; r=0}' \
        | { grep -E '^(/opt/homebrew|/usr/local/(opt|Cellar)|/Users/)' || true; } | while IFS= read -r rp; do
            install_name_tool -delete_rpath "$rp" "$datei" 2>/dev/null || true
        done
done < <(macho_dateien "$PAKET/Tanzturnier.app")

# OMT (Videoausgabe über das Netz): lädt das Programm zur Laufzeit aus Frameworks.
if [ "${PAKET_OMT:-1}" != 0 ]; then
    "$WURZEL/paket/omt/bauen.sh" "$WURZEL/build/omt"
    cp "$WURZEL/build/omt/libomt.dylib" "$WURZEL/build/omt/libvmx.dylib" "$CONTENTS/Frameworks/"
fi

# Ad-hoc-Signatur (keine Identität, keine Konten): macht das Bündel nach dem
# Umschreiben der Pfade wieder startfähig.
codesign --force --deep --sign - "$PAKET/Tanzturnier.app"

# Prüfung: keine Verweise mehr auf Homebrew/Qt-Installation.
FEHLER=0
while IFS= read -r datei; do
    if otool -l "$datei" 2>/dev/null | awk '/cmd LC_RPATH/{r=1} r&&/ path /{print $2; r=0}' \
            | grep -E '^(/opt/homebrew|/usr/local/(opt|Cellar)|/Users/)' >/dev/null; then
        echo "Suchpfad (LC_RPATH) auf externe Pfade in: $datei" >&2
        FEHLER=1
    fi
    # Verweise ohne die eigene Kennung (LC_ID_DYLIB) der Bibliothek: die lädt nichts.
    eigen=$(otool -D "$datei" 2>/dev/null | tail -n +2 | head -n 1)
    externe=$(otool -L "$datei" 2>/dev/null | tail -n +2 | awk '{print $1}' \
        | { grep -E '/opt/homebrew|/usr/local/(opt|Cellar)|/Users/' || true; } \
        | { if [ -n "$eigen" ]; then grep -v -x -F "$eigen" || true; else cat; fi; })
    if [ -n "$externe" ]; then
        echo "Verweis auf externe Pfade in: $datei" >&2
        echo "$externe" >&2
        FEHLER=1
    fi
    # Verweise ins Bündel müssen auf eine vorhandene Datei zeigen. Die
    # Swift-Laufzeit gehört zu macOS (/usr/lib/swift, nicht als Datei sichtbar).
    while IFS= read -r verweis; do
        [ "$verweis" != "$eigen" ] || continue
        case "$verweis" in
            @rpath/libswift*) continue ;;
            @rpath/*) ziel=${verweis#@rpath/} ;;
            @executable_path/../Frameworks/*) ziel=${verweis#@executable_path/../Frameworks/} ;;
            *) continue ;;
        esac
        if [ ! -e "$CONTENTS/Frameworks/$ziel" ]; then
            echo "Fehlt im Bündel: $verweis (gebraucht von $datei)" >&2
            FEHLER=1
        fi
    done < <(otool -L "$datei" 2>/dev/null | tail -n +2 | awk '{print $1}')
done < <(macho_dateien "$PAKET/Tanzturnier.app")
[ "$FEHLER" = 0 ] || { echo "Paket unvollständig oder mit Verweisen auf externe Bibliotheken" >&2; exit 1; }
echo "otool: keine Verweise oder Suchpfade auf Homebrew oder Benutzerordner, alle eingebetteten Bibliotheken vorhanden."

# Hochladen: libcurl und libssh2 müssen im Bündel liegen (sonst fehlt SFTP/FTPES).
for bib in libcurl libssh2; do
    ls "$CONTENTS/Frameworks/$bib".*dylib >/dev/null 2>&1 \
        || { echo "Fehler: $bib fehlt im Bündel (Hochladen per SFTP/FTPES)" >&2; exit 1; }
done
echo "Hochladen: libcurl und libssh2 eingebettet."

# Kleine zweite App: startet Tanzturnier mit --checkin.
KENNUNG=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$CONTENTS/Info.plist")
STARTER="$PAKET/Tanzturnier Check-in.app/Contents"
mkdir -p "$STARTER/MacOS" "$STARTER/Resources"
MINDEST=$(/usr/libexec/PlistBuddy -c 'Print :LSMinimumSystemVersion' "$CONTENTS/Info.plist" 2>/dev/null || true)
clang -Os -Wall -Wextra ${MINDEST:+-mmacosx-version-min=$MINDEST} -DTANZTURNIER_KENNUNG="\"$KENNUNG\"" \
    "$WURZEL/paket/mac/checkinstarter.c" -o "$STARTER/MacOS/checkin"
cp "$WURZEL/src/app/assets/tanzturnier.icns" "$STARTER/Resources/"
cat > "$STARTER/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleIdentifier</key><string>$KENNUNG.checkin</string>
    <key>CFBundleName</key><string>Tanzturnier Check-in</string>
    <key>CFBundleExecutable</key><string>checkin</string>
    <key>CFBundleIconFile</key><string>tanzturnier.icns</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>$VERSION</string>
    <key>LSUIElement</key><true/>
</dict>
</plist>
PLIST
plutil -lint -s "$STARTER/Info.plist"
codesign --force --sign - "$PAKET/Tanzturnier Check-in.app"

DMG="$BAU/tanzturnier-$VERSION-macos-$ARCH.dmg"
rm -f "$DMG"
hdiutil create -quiet -volname "Tanzturnier $VERSION" -srcfolder "$PAKET" -ov -format UDZO "$DMG"
echo "App: $PAKET/Tanzturnier.app ($(du -sh "$PAKET/Tanzturnier.app" | cut -f1))"
echo "DMG: $DMG ($(du -h "$DMG" | cut -f1))"

# Wie der Windows-Installer zusätzlich nach build/ legen (ältere DMGs dieser Architektur ersetzen).
if [ "${PAKET_KOPIE:-1}" = 0 ]; then exit 0; fi
rm -f "$WURZEL"/build/tanzturnier-*-macos-"$ARCH".dmg
cp "$DMG" "$WURZEL/build/"
echo "Kopie: $WURZEL/build/$(basename "$DMG")"

if [ "$ARCH" = arm64 ]; then SYSTEM=mac; else SYSTEM=mac-intel; fi
"$BAU/src/update/paketablage" --system "$SYSTEM" --version "$VERSION" "$DMG"

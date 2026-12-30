#!/usr/bin/env bash
# Baut das macOS-Paket: Tanzturnier.app (eigenständig, Qt und libcurl eingebettet)
# und eine DMG. Mit TANZTURNIER_SIGNATUR signiert und von Apple notarisiert, sonst nur
# ad hoc signiert (docs/bauen.md „Signieren und Notarisieren“). Voraussetzung: Qt (z. B. Homebrew),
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
#           TANZTURNIER_SIGNATUR  Zertifikat „Developer ID Application“ (Name oder Fingerabdruck); dann nötig:
#           NOTAR_PROFIL  mit „notarytool store-credentials“ angelegtes Profil, oder
#           NOTAR_P8, NOTAR_KEY_ID, NOTAR_ISSUER_ID  Team-Schlüssel aus App Store Connect (P8: Pfad)
# Stehen FTP-Daten in .env, geht die DMG danach nach download.tanzturnier.app und
# wird als Update angeboten (docs/updates.md).
set -euo pipefail

WURZEL=$(cd "$(dirname "$0")/../.." && pwd)
BAU=${1:-$WURZEL/build/plattform-mac-paket}
QT_PREFIX=${QT_PREFIX:-$(brew --prefix qt)}
CURL_PREFIX=${CURL_PREFIX:-$(brew --prefix curl)}
ARCH=$(uname -m)
SIGNATUR=${TANZTURNIER_SIGNATUR:-}
if [ -n "$SIGNATUR" ]; then # vor dem langen Bau merken, wenn etwas fehlt
    if [ -n "${NOTAR_PROFIL:-}" ]; then
        NOTAR=(--keychain-profile "$NOTAR_PROFIL")
    elif [ -n "${NOTAR_P8:-}" ] && [ -n "${NOTAR_KEY_ID:-}" ] && [ -n "${NOTAR_ISSUER_ID:-}" ]; then
        NOTAR=(--key "$NOTAR_P8" --key-id "$NOTAR_KEY_ID" --issuer "$NOTAR_ISSUER_ID")
    else
        echo "Fehler: TANZTURNIER_SIGNATUR ohne Zugang zur Notarisierung (NOTAR_PROFIL oder NOTAR_P8, NOTAR_KEY_ID, NOTAR_ISSUER_ID)" >&2
        exit 1
    fi
fi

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
# macdeployqt nimmt von den Plattformen nur Cocoa. Mit QT_QPA_PLATFORM=offscreen (Selbsttest
# ohne Fenster) bräche das Programm sonst schon beim Start ab, macOS meldet das als Absturz.
# Vorher hineinlegen, dann schreibt macdeployqt auch hier die Pfade um.
CONTENTS="$PAKET/Tanzturnier.app/Contents"
OFFSCREEN="$CONTENTS/PlugIns/platforms/libqoffscreen.dylib"
QT_PLUGINS=$("$QT_PREFIX/bin/qtpaths" --query QT_INSTALL_PLUGINS)
mkdir -p "$CONTENTS/PlugIns/platforms"
install -m 755 "$QT_PLUGINS/platforms/libqoffscreen.dylib" "$OFFSCREEN"
"$QT_PREFIX/bin/macdeployqt" "$PAKET/Tanzturnier.app" -always-overwrite -executable="$OFFSCREEN" 2>&1 \
    | erwartete_meldungen_ausblenden

for p in cocoa offscreen; do
    [ -f "$CONTENTS/PlugIns/platforms/libq$p.dylib" ] || { echo "Fehler: Plattform-Plugin $p fehlt im Bündel" >&2; exit 1; }
done
# Hintergrundvideo der Videoausgabe: Qt Multimedia, spielt mit AVFoundation ab.
ls "$CONTENTS"/PlugIns/multimedia/*.dylib >/dev/null || { echo "Fehler: Das Plugin von Qt Multimedia fehlt im Bündel (Homebrew: qtmultimedia)" >&2; exit 1; }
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

# Zugriff auf das lokale Netz: macOS fragt den Benutzer und zeigt dabei diesen Satz. Die Dienste
# meldet die Videoausgabe über NDI und OMT an.
plist() { /usr/libexec/PlistBuddy -c "$1" "$CONTENTS/Info.plist"; }
plist 'Add :NSLocalNetworkUsageDescription string Tanzturnier verbindet Rechner, Digis und Anzeigen einer Veranstaltung und teilt Updates im lokalen Netz.'
plist 'Add :NSDocumentsFolderUsageDescription string Tanzturnier speichert die Veranstaltungen im Ordner Dokumente.'
plist 'Add :NSBonjourServices array'
plist 'Add :NSBonjourServices:0 string _ndi._tcp'
plist 'Add :NSBonjourServices:1 string _omt._tcp'

# Signieren, von innen nach außen: Das Umschreiben der Pfade hat alle Signaturen ungültig gemacht,
# und die Notarisierung verlangt für jede Datei die eigene. Ohne Zertifikat ad hoc, das genügt zum
# Starten. Dabei keine Hardened Runtime: Ohne Team lehnte sie die eigenen Bibliotheken ab.
signiere() { codesign --force --timestamp --options runtime --sign "$SIGNATUR" "$@"; }
if [ -n "$SIGNATUR" ]; then
    while IFS= read -r datei; do
        case "$datei" in "$CONTENTS/MacOS/tanzturnier"|*.framework/*) continue ;; esac
        signiere "$datei"
    done < <(macho_dateien "$PAKET/Tanzturnier.app")
    for fw in "$CONTENTS"/Frameworks/*.framework; do signiere "$fw"; done
    signiere --entitlements "$WURZEL/paket/mac/tanzturnier.entitlements" "$PAKET/Tanzturnier.app"
else
    codesign --force --deep --sign - "$PAKET/Tanzturnier.app"
fi
codesign --verify --deep --strict "$PAKET/Tanzturnier.app"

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
if [ -n "$SIGNATUR" ]; then signiere "$PAKET/Tanzturnier Check-in.app"; else codesign --force --sign - "$PAKET/Tanzturnier Check-in.app"; fi

# Ziel zum Hineinziehen. Wer die App im geöffneten Paket startet, kann sie nicht aktualisieren.
ln -s /Applications "$PAKET/Programme"

DMG="$BAU/tanzturnier-$VERSION-macos-$ARCH.dmg"
rm -f "$DMG"
hdiutil create -quiet -volname "Tanzturnier $VERSION" -srcfolder "$PAKET" -ov -format UDZO "$DMG"

# Apple prüft die DMG samt Inhalt, meist in wenigen Minuten. Danach haftet der Nachweis an der
# Datei, und sie öffnet sich auch ohne Internet.
if [ -n "$SIGNATUR" ]; then
    codesign --force --timestamp --sign "$SIGNATUR" "$DMG"
    ANTWORT="$BAU/notarisierung.plist"
    feld() { /usr/libexec/PlistBuddy -c "Print :$1" "$ANTWORT" 2>/dev/null || true; }
    rm -f "$ANTWORT"
    # Auch bei Ablehnung endet notarytool teils mit 0, deshalb zählt der Status.
    xcrun notarytool submit "$DMG" "${NOTAR[@]}" --wait --timeout 40m --output-format plist > "$ANTWORT" || true
    if [ "$(feld status)" != Accepted ]; then
        echo "Fehler: Apple hat das Paket nicht notarisiert (Status: $(feld status))" >&2
        cat "$ANTWORT" >&2
        NUMMER=$(feld id)
        [ -z "$NUMMER" ] || xcrun notarytool log "$NUMMER" "${NOTAR[@]}" >&2 || true
        exit 1
    fi
    xcrun stapler staple "$DMG"
    xcrun stapler validate "$DMG"
    # So urteilt Gatekeeper beim Anwender.
    spctl --assess --type open --context context:primary-signature --verbose=2 "$DMG"
    spctl --assess --type execute --verbose=2 "$PAKET/Tanzturnier.app"
    spctl --assess --type execute --verbose=2 "$PAKET/Tanzturnier Check-in.app"
    echo "Signiert mit „Developer ID“ und notarisiert."
else
    echo "Nur ad hoc signiert: macOS warnt beim ersten Start vor dem Programm (docs/bauen.md)."
fi
echo "App: $PAKET/Tanzturnier.app ($(du -sh "$PAKET/Tanzturnier.app" | cut -f1))"
echo "DMG: $DMG ($(du -h "$DMG" | cut -f1))"

# Wie der Windows-Installer zusätzlich nach build/ legen (ältere DMGs dieser Architektur ersetzen).
if [ "${PAKET_KOPIE:-1}" = 0 ]; then exit 0; fi
rm -f "$WURZEL"/build/tanzturnier-*-macos-"$ARCH".dmg
cp "$DMG" "$WURZEL/build/"
echo "Kopie: $WURZEL/build/$(basename "$DMG")"

if [ "$ARCH" = arm64 ]; then SYSTEM=mac; else SYSTEM=mac-intel; fi
"$BAU/src/update/paketablage" --system "$SYSTEM" --version "$VERSION" "$DMG"

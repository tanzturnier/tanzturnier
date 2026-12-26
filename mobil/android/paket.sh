#!/usr/bin/env bash
# Baut die signierte APK der Digi-App und lädt sie nach download.tanzturnier.app (macOS oder Linux).
#
# Aufruf:   mobil/android/paket.sh
# Ergebnis: build/tanzturnier-digi-<Version>.apk, auf dem Server unter android/
# Umgebung: DIGI_KEYSTORE            Signaturschlüssel (Vorgabe: ~/digi.jks)
#           DIGI_KEYSTORE_PASSWORT   sonst fragt das Skript danach
#           TANZTURNIER_HOCHLADEN=0  nur bauen
#           TANZTURNIER_FTP_ORDNER=test  zum Erproben in den Unterordner test
# FTP-Zugang und Update-Schlüssel stehen in .env (docs/updates.md). Zum Hochladen braucht es außerdem,
# was paket/mac/paket.sh braucht (Qt, cmake, ninja): Hochgeladen wird mit demselben Programm.
set -euo pipefail

WURZEL=$(cd "$(dirname "$0")/../.." && pwd)
BAU=$WURZEL/build/digi-ablage
# SHA-256 des Zertifikats, mit dem die App verteilt wird (neuer Schlüssel seit 2026-12-26). Mit einem anderen Schlüssel nähme kein Gerät das Update an.
ZERTIFIKAT=6fd45f52eed49cda610abdf390a2c30310fc7d371c0d97d59c6947e346f50efc
fehler() { echo "Fehler: $*" >&2; exit 1; }

export DIGI_KEYSTORE=${DIGI_KEYSTORE:-$HOME/digi.jks}
[ -f "$DIGI_KEYSTORE" ] || fehler "Signaturschlüssel $DIGI_KEYSTORE fehlt (docs/digi-app.md, „Signierung Android“)"

# Java und Android SDK an den üblichen Stellen suchen.
if [ -z "${JAVA_HOME:-}" ] && command -v brew >/dev/null; then
    for v in openjdk@21 openjdk@17; do
        j=$(brew --prefix "$v" 2>/dev/null)/libexec/openjdk.jdk/Contents/Home
        if [ -d "$j" ]; then export JAVA_HOME=$j; break; fi
    done
fi
if [ -z "${ANDROID_HOME:-}" ]; then
    for s in "$HOME/Library/Android/sdk" /opt/homebrew/share/android-commandlinetools /usr/local/share/android-commandlinetools; do
        if [ -d "$s" ]; then export ANDROID_HOME=$s; break; fi
    done
fi
[ -n "${ANDROID_HOME:-}" ] || fehler "Android SDK fehlt: brew install --cask android-commandlinetools"

# Die Versionsnummer kommt vom Commit; dieselbe Nummer für zwei verschiedene Stände darf es auf dem Server nicht geben.
if [ -n "$(git -C "$WURZEL" status --porcelain --untracked-files=all -- mobil/android)" ] \
    && [ -z "${TANZTURNIER_FTP_ORDNER:-}" ] && [ "${TANZTURNIER_HOCHLADEN:-1}" != 0 ]; then
    fehler "nicht eingecheckte Änderungen in mobil/android. Erst einchecken, oder nur bauen mit TANZTURNIER_HOCHLADEN=0"
fi

if [ -z "${DIGI_KEYSTORE_PASSWORT:-}" ]; then
    read -r -s -p "Passwort für $DIGI_KEYSTORE: " DIGI_KEYSTORE_PASSWORT
    echo
fi
export DIGI_KEYSTORE_PASSWORT

VERSION=$(cd "$WURZEL" && cmake -P mobil/android/version.cmake 2>&1 | sed -n 's/^VERSION=//p')
[ -n "$VERSION" ] || fehler "Versionsnummer nicht lesbar"

aus=$WURZEL/mobil/android/app/build/outputs/apk/release
rm -rf "$aus"
(cd "$WURZEL/mobil/android" && ./gradlew -PdigiVersion="$VERSION" testReleaseUnitTest assembleRelease)
[ -f "$aus/app-release.apk" ] || fehler "keine signierte APK entstanden"
signierer=$(ls -d "$ANDROID_HOME"/build-tools/*/apksigner | sort -V | tail -1)
"$signierer" verify --print-certs "$aus/app-release.apk" | grep -q "SHA-256 digest: $ZERTIFIKAT" \
    || fehler "Die APK ist nicht mit dem Schlüssel der veröffentlichten App signiert"
APK=$WURZEL/build/tanzturnier-digi-$VERSION.apk
mkdir -p "$WURZEL/build"
rm -f "$WURZEL"/build/tanzturnier-digi-*.apk
cp "$aus/app-release.apk" "$APK"
echo "APK: $APK"

if [ "${TANZTURNIER_HOCHLADEN:-1}" = 0 ]; then exit 0; fi
qt=()
if command -v brew >/dev/null; then qt=(-DCMAKE_PREFIX_PATH="${QT_PREFIX:-$(brew --prefix qt)}"); fi
cmake -S "$WURZEL" -B "$BAU" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DTANZTURNIER_PAKET=ON \
      -DCMAKE_DISABLE_FIND_PACKAGE_WrapVulkanHeaders=ON ${qt[@]+"${qt[@]}"}
cmake --build "$BAU" --target paketablage
"$BAU/src/update/paketablage" --system android --version "$VERSION" "$APK"

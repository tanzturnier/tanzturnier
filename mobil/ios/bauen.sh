#!/bin/bash
# Baut die iOS-App als IPA (nur auf macOS mit Xcode).
#   ./bauen.sh                        unsigniert, zum Signieren mit einem eigenen Werkzeug
#   DIGI_TEAM=ABCDE12345 ./bauen.sh   signiert, Ad-hoc für registrierte Geräte
# Weitere Umgebungsvariablen:
#   DIGI_VERFAHREN    ad-hoc (Vorgabe) oder testflight (IPA zum Hochladen bei Apple)
#   DIGI_PROFIL       Name des Bereitstellungsprofils; leer = Xcode verwaltet die Signierung
#   DIGI_BUNDLE_ID    eigene Kennung statt de.tanzturnier.digi
#   DIGI_FASSUNG      Versionsnummer bei Apple statt der des Commits, etwa 27.1 (TestFlight: Apple prüft jede neue Version)
#   DIGI_BAUNUMMER    fortlaufende Nummer; Vorgabe: Minuten seit 1970
#   DIGI_WLANNAME     1 = WLAN-Namen anzeigen; das Konto braucht dafür die Berechtigung „Access Wi-Fi Information“
#   DIGI_WEBADRESSE   https-Ordner auf dem Spiegelserver; legt install.plist für die Installation per Link dazu (Ad-hoc)
set -euo pipefail
cd "$(dirname "$0")"

# Wie das Hauptprogramm: Zeitpunkt des Commits in UTC+1 (cmake/Version.cmake). Steht auf der Startseite der App.
sekunden=$(($(git log -1 --no-show-signature --format=%ct) + 3600))
fassung=$(date -u -r "$sekunden" +%y.%m%d.%H%M)
kennung=${DIGI_BUNDLE_ID:-de.tanzturnier.digi}
verfahren=${DIGI_VERFAHREN:-ad-hoc}
aus=build
rm -rf "$aus"
mkdir -p "$aus"

# Apple erlaubt nur Zahlen ohne führende Nullen: 26.0109.0805 wird 26.109.805.
IFS=. read -r a b c <<<"$fassung"
apple=${DIGI_FASSUNG:-"$((10#$a)).$((10#$b)).$((10#$c))"}
bau=${DIGI_BAUNUMMER:-$(($(date -u +%s) / 60))}
gemeinsam=(-project Digi.xcodeproj -scheme Digi -configuration Release -destination generic/platform=iOS
    -archivePath "$aus/Digi.xcarchive" MARKETING_VERSION="$apple" CURRENT_PROJECT_VERSION="$bau" DIGI_SOFTWARE="$fassung")
[ -z "${DIGI_WLANNAME:-}" ] || gemeinsam+=(DIGI_WLANNAME=YES CODE_SIGN_ENTITLEMENTS=Digi/WlanName.entitlements)
[ "$kennung" = de.tanzturnier.digi ] || sed -i '' "s/= de\.tanzturnier\.digi;/= $kennung;/" Digi.xcodeproj/project.pbxproj

if [ -z "${DIGI_TEAM:-}" ]; then
    xcodebuild archive "${gemeinsam[@]}" CODE_SIGNING_ALLOWED=NO
    mkdir "$aus/Payload"
    cp -R "$aus/Digi.xcarchive/Products/Applications/Digi.app" "$aus/Payload/"
    (cd "$aus" && zip -qry tanzturnier-digi-unsigniert.ipa Payload && rm -r Payload)
    echo "Fertig, ohne Signatur: $PWD/$aus/tanzturnier-digi-unsigniert.ipa"
    exit
fi

case $verfahren in
    ad-hoc) methode=release-testing ;;
    testflight) methode=app-store-connect ;;
    *) echo "DIGI_VERFAHREN: ad-hoc oder testflight" >&2; exit 1 ;;
esac
signierung=(DEVELOPMENT_TEAM="$DIGI_TEAM")
stil=automatic
profile=
if [ -n "${DIGI_PROFIL:-}" ]; then
    stil=manual
    profile="<key>provisioningProfiles</key><dict><key>$kennung</key><string>$DIGI_PROFIL</string></dict>"
    # Das Archiv bleibt unsigniert, signiert wird erst beim Export mit dem genannten Profil.
    signierung+=(CODE_SIGNING_ALLOWED=NO)
fi
cat >"$aus/export.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>method</key><string>$methode</string>
<key>teamID</key><string>$DIGI_TEAM</string>
<key>signingStyle</key><string>$stil</string>
$profile
</dict></plist>
PLIST
verwalten=()
[ "$stil" = automatic ] && verwalten=(-allowProvisioningUpdates)
xcodebuild archive "${gemeinsam[@]}" "${signierung[@]}" ${verwalten[@]+"${verwalten[@]}"}
xcodebuild -exportArchive -archivePath "$aus/Digi.xcarchive" -exportPath "$aus/export" -exportOptionsPlist "$aus/export.plist" ${verwalten[@]+"${verwalten[@]}"}
mv "$aus"/export/*.ipa "$aus/tanzturnier-digi.ipa"

if [ -n "${DIGI_WEBADRESSE:-}" ] && [ "$verfahren" = ad-hoc ]; then
    cat >"$aus/install.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>items</key><array><dict>
<key>assets</key><array><dict><key>kind</key><string>software-package</string><key>url</key><string>${DIGI_WEBADRESSE%/}/tanzturnier-digi.ipa</string></dict></array>
<key>metadata</key><dict><key>bundle-identifier</key><string>$kennung</string><key>bundle-version</key><string>$apple</string><key>kind</key><string>software</string><key>title</key><string>Digi-Wertung</string></dict>
</dict></array></dict></plist>
PLIST
    echo "Installationslink: itms-services://?action=download-manifest&url=${DIGI_WEBADRESSE%/}/install.plist"
fi
echo "Fertig: $PWD/$aus/tanzturnier-digi.ipa"

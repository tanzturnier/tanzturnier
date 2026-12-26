#!/bin/bash
# Richtet auf dem Runner Zertifikat und Profil ein (GitHub Actions: mobil.yml, testflight.yml).
# Erwartet ZERTIFIKAT, ZERTIFIKAT_PASSWORT und PROFIL; gibt DIGI_TEAM, DIGI_PROFIL und DIGI_BUNDLE_ID weiter.
set -euo pipefail
: "${RUNNER_TEMP:?nur für GitHub Actions}" "${GITHUB_ENV:?}"
umask 077
trap 'rm -f "$RUNNER_TEMP"/z.p12 "$RUNNER_TEMP"/p.mobileprovision "$RUNNER_TEMP"/p.plist' EXIT

kette="$RUNNER_TEMP/digi.keychain-db"
geheim=$(openssl rand -hex 16)
base64 -D <<<"$ZERTIFIKAT" > "$RUNNER_TEMP/z.p12"
base64 -D <<<"$PROFIL" > "$RUNNER_TEMP/p.mobileprovision"
security create-keychain -p "$geheim" "$kette"
security set-keychain-settings -lut 3600 "$kette"
security unlock-keychain -p "$geheim" "$kette"
security import "$RUNNER_TEMP/z.p12" -k "$kette" -P "$ZERTIFIKAT_PASSWORT" -T /usr/bin/codesign
security set-key-partition-list -S apple-tool:,apple: -s -k "$geheim" "$kette" >/dev/null
security list-keychains -d user -s "$kette" login.keychain-db
security cms -D -i "$RUNNER_TEMP/p.mobileprovision" > "$RUNNER_TEMP/p.plist"
lies() { /usr/libexec/PlistBuddy -c "Print $1" "$RUNNER_TEMP/p.plist"; }
for ordner in "$HOME/Library/MobileDevice/Provisioning Profiles" "$HOME/Library/Developer/Xcode/UserData/Provisioning Profiles"; do
  mkdir -p "$ordner"
  cp "$RUNNER_TEMP/p.mobileprovision" "$ordner/$(lies UUID).mobileprovision"
done
kennung=$(lies Entitlements:application-identifier)
{
  echo "DIGI_TEAM=$(lies TeamIdentifier:0)"
  echo "DIGI_PROFIL=$(lies Name)"
  echo "DIGI_BUNDLE_ID=${kennung#*.}"
} >> "$GITHUB_ENV"

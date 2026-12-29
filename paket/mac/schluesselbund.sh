#!/bin/bash
# Richtet auf dem Runner das Zertifikat „Developer ID Application“ ein (GitHub Actions: paket.yml).
# Erwartet ZERTIFIKAT (P12, Base64) und ZERTIFIKAT_PASSWORT, gibt TANZTURNIER_SIGNATUR für
# paket.sh weiter. Eine abgelaufene oder falsche Identität bricht den Lauf ab.
set -euo pipefail
: "${RUNNER_TEMP:?nur für GitHub Actions}" "${GITHUB_ENV:?}" "${ZERTIFIKAT:?}" "${ZERTIFIKAT_PASSWORT:?}"
umask 077
trap 'rm -f "$RUNNER_TEMP/mac.p12"' EXIT

kette="$RUNNER_TEMP/mac.keychain-db"
geheim=$(openssl rand -hex 16)
base64 -D <<<"$ZERTIFIKAT" > "$RUNNER_TEMP/mac.p12"
security create-keychain -p "$geheim" "$kette"
security set-keychain-settings -lut 7200 "$kette"
security unlock-keychain -p "$geheim" "$kette"
security import "$RUNNER_TEMP/mac.p12" -k "$kette" -P "$ZERTIFIKAT_PASSWORT" -T /usr/bin/codesign
security set-key-partition-list -S apple-tool:,apple: -s -k "$geheim" "$kette" >/dev/null
security list-keychains -d user -s "$kette" login.keychain-db

# Der Fingerabdruck statt des Namens: eindeutig, auch wenn zwei Zertifikate gleich heißen.
kennung=$(security find-identity -v -p codesigning "$kette" | awk '/"Developer ID Application: /{print $2; exit}')
[ -n "$kennung" ] || { echo "::error::Kein gültiges Zertifikat „Developer ID Application“ mit privatem Schlüssel in MAC_P12_BASE64 (docs/bauen.md)"; exit 1; }
echo "TANZTURNIER_SIGNATUR=$kennung" >> "$GITHUB_ENV"

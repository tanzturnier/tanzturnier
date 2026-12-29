#!/usr/bin/env bash
# Baut libomt und libvmx (Open Media Transport) für macOS und Linux aus festen
# Quellständen (quellen.txt). Fertige Dateien gibt das Projekt nur für Windows und macOS heraus.
#
# Aufruf:  paket/omt/bauen.sh ZIELORDNER
# Ergebnis: libomt und libvmx (.so bzw. .dylib) im Zielordner. Liegt dort schon derselbe
# Stand, geschieht nichts.
# Voraussetzung: git, curl, clang (macOS: Xcode-Werkzeuge; Linux dazu zlib1g-dev und
# libstdc++). Das .NET SDK lädt das Skript in einen Hilfsordner, der danach verschwindet;
# installiert wird nichts.
set -euo pipefail

HIER=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
ZIEL=$(cd "$1" && pwd)
wert() { awk -v n="$1" '$1 == n {print $2}' "$HIER/quellen.txt"; }
sha() { if command -v sha512sum >/dev/null; then sha512sum "$@"; else shasum -a 512 "$@"; fi; }

case "$(uname -s)-$(uname -m)" in
Linux-x86_64)               RID=linux-x64 ;;
Linux-aarch64|Linux-arm64)  RID=linux-arm64 ;;
Darwin-arm64)               RID=osx-arm64 ;;
Darwin-x86_64)              RID=osx-x64 ;;
*) echo "OMT: $(uname -s) $(uname -m) wird nicht unterstützt" >&2; exit 2 ;;
esac
case "$RID" in osx-*) ENDUNG=dylib ;; *) ENDUNG=so ;; esac

STAND="$RID $(cat "$HIER/quellen.txt" "$HIER/ohne_lzcnt.h" "$HIER/bauen.sh" | sha | cut -c1-32)"
if [ "$(cat "$ZIEL/stand.txt" 2>/dev/null)" = "$STAND" ] && [ -e "$ZIEL/libomt.$ENDUNG" ] && [ -e "$ZIEL/libvmx.$ENDUNG" ]; then
    echo "OMT: vorhanden in $ZIEL"
    exit 0
fi

ARBEIT=$(mktemp -d)
trap 'rm -rf "$ARBEIT"' EXIT

# Der Commit ist zugleich die Prüfsumme des Quelltextes.
for q in libomt libomtnet libvmx; do
    git init -q "$ARBEIT/$q"
    git -C "$ARBEIT/$q" fetch -q --depth 1 "https://github.com/openmediatransport/$q" "$(wert $q)"
    git -C "$ARBEIT/$q" -c advice.detachedHead=false checkout -q FETCH_HEAD
done

# --- libvmx (Bildkompression) ------------------------------------------------
# Anders als upstream gilt AVX2 nur für die Datei, die es braucht: libvmx wählt sie zur
# Laufzeit. Mit AVX2 überall stürzt das Programm auf Prozessoren vor 2013 ab.
V="$ARBEIT/libvmx"
FLAGS=(-O3 -std=c++17 -fdeclspec -fPIC)
[ "$ENDUNG" = so ] || FLAGS+=(-mmacosx-version-min=11.0)
case "$RID" in
*-x64)
    for d in vmxcodec_x86 vmxcodec; do
        clang++ "${FLAGS[@]}" -msse4.1 -include "$HIER/ohne_lzcnt.h" -c "$V/src/$d.cpp" -o "$V/$d.o"
    done
    clang++ "${FLAGS[@]}" -mavx2 -mbmi -mlzcnt -c "$V/src/vmxcodec_avx2.cpp" -o "$V/vmxcodec_avx2.o"
    # avx2 zuletzt: Von mehrfach vorhandenen Hilfsfunktionen nimmt der Linker die erste.
    OBJEKTE=("$V/vmxcodec_x86.o" "$V/vmxcodec.o" "$V/vmxcodec_avx2.o")
    ;;
*)
    for d in vmxcodec_arm vmxcodec; do clang++ "${FLAGS[@]}" -c "$V/src/$d.cpp" -o "$V/$d.o"; done
    OBJEKTE=("$V/vmxcodec_arm.o" "$V/vmxcodec.o")
    ;;
esac
if [ "$ENDUNG" = so ]; then
    clang++ -shared -s "${OBJEKTE[@]}" -pthread -o "$ARBEIT/libvmx.so"
else
    clang++ -dynamiclib -mmacosx-version-min=11.0 -install_name @rpath/libvmx.dylib "${OBJEKTE[@]}" -o "$ARBEIT/libvmx.dylib"
fi

# --- libomt (C#, zu einer gewöhnlichen Bibliothek übersetzt) -------------------
FASSUNG=$(wert dotnet)
ARCHIV="$ARBEIT/sdk.tar.gz"
curl -fsSL --retry 3 -o "$ARCHIV" "https://builds.dotnet.microsoft.com/dotnet/Sdk/$FASSUNG/dotnet-sdk-$FASSUNG-$RID.tar.gz"
[ "$(sha "$ARCHIV" | cut -d' ' -f1)" = "$(wert $RID)" ] || { echo "OMT: Prüfsumme des .NET SDK stimmt nicht" >&2; exit 1; }
mkdir "$ARBEIT/dotnet"
tar -xzf "$ARCHIV" -C "$ARBEIT/dotnet"
rm "$ARCHIV"
export DOTNET_ROOT="$ARBEIT/dotnet" DOTNET_CLI_HOME="$ARBEIT/heim" NUGET_PACKAGES="$ARBEIT/nuget" \
       DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1 DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1 \
       MSBUILDDISABLENODEREUSE=1 DOTNET_CLI_USE_MSBUILD_SERVER=0
mkdir -p "$DOTNET_CLI_HOME"
netz() { "$DOTNET_ROOT/dotnet" "$@" -c Release -v quiet -p:UseSharedCompilation=false; }
netz build "$ARBEIT/libomtnet/libomtnet.csproj" -f netstandard2.0
netz publish "$ARBEIT/libomt/libomt.csproj" -r "$RID" -o "$ARBEIT/aus"
if [ "$ENDUNG" = dylib ]; then
    # libomt lädt libvmx über ihren eigenen Suchpfad, wie in den fertigen Dateien des Projekts.
    install_name_tool -id @rpath/libomt.dylib -add_rpath @loader_path "$ARBEIT/aus/libomt.dylib"
    codesign --force --sign - "$ARBEIT/aus/libomt.dylib" "$ARBEIT/libvmx.dylib"
fi

if [ "$ENDUNG" = so ]; then NAMEN=$(nm -D "$ARBEIT/aus/libomt.so"); else NAMEN=$(nm -gU "$ARBEIT/aus/libomt.dylib"); fi
for a in omt_send_create omt_send omt_receive_create; do
    grep -qE " _?$a(@|\$)" <<<"$NAMEN" || { echo "OMT: $a fehlt in libomt" >&2; exit 1; }
done
install -m 755 "$ARBEIT/aus/libomt.$ENDUNG" "$ARBEIT/libvmx.$ENDUNG" "$ZIEL/"
echo "$STAND" > "$ZIEL/stand.txt"
echo "OMT: libomt und libvmx in $ZIEL"

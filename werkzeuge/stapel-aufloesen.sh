#!/usr/bin/env bash
# Übersetzt den Stapel aus einem Fehlerbericht in Funktionen und Zeilen (docs/diagnose.md).
#   stapel-aufloesen.sh absturz.txt <Symbole>
# Symbole aus dem CI-Lauf derselben Version (Artefakt symbole-…), entpackt: Linux .debug
# (oder .debug.gz), Mac der Ordner .dSYM (nur auf einem Mac). Windows-Berichte enthalten
# absturz.dmp: mit Visual Studio oder WinDbg öffnen und den Ordner mit der .pdb angeben.
set -euo pipefail
[ $# = 2 ] && [ -f "$1" ] && [ -e "$2" ] || { sed -n '2,7s/^# \{0,1\}//p' "$0"; exit 2; }
stapel=$1 symbole=$2
if [ -d "$symbole" ]; then
    dwarf=$(find "$symbole" -path '*/DWARF/*' -type f | head -1)
    basis=$(sed -n 's/.*Ladeadresse \(0x[0-9a-f]*\).*/\1/p' "$stapel" | head -1)
    # „3   tanzturnier   0x0000000104a1b2c4 main + 52“
    while IFS= read -r z; do
        if [[ $z =~ [[:space:]]tanzturnier[[:space:]]+(0x[0-9a-f]+) ]]; then
            atos -o "$dwarf" -l "$basis" "${BASH_REMATCH[1]}"
        else
            echo "$z"
        fi
    done <"$stapel"
    exit
fi
if [[ $symbole == *.gz ]]; then
    tmp=$(mktemp)
    trap 'rm -f "$tmp"' EXIT
    gzip -dc "$symbole" >"$tmp"
    symbole=$tmp
fi
while IFS= read -r z; do
    if [[ $z =~ tanzturnier\(\+(0x[0-9a-f]+)\) ]]; then
        # Der Rückkehrpunkt liegt hinter dem Aufruf, deshalb eins davor nachsehen.
        printf '%s\n' "$(addr2line -Cfipe "$symbole" "$(printf '0x%x' $((BASH_REMATCH[1] - 1)))")"
    else
        echo "$z"
    fi
done <"$stapel"

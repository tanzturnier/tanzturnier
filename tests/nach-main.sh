#!/usr/bin/env bash
# Prüft werkzeuge/nach-main.sh an einem eigenen kleinen Repository; cmake und ctest sind Attrappen.
# Anlass: Mehrere Sitzungen fuhren nach jeder Änderung auf main wieder die ganze Testreihe.
set -euo pipefail
SKRIPT=$(cd "$(dirname "$0")/.." && pwd)/werkzeuge/nach-main.sh
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
export HOME=$T GIT_CONFIG_NOSYSTEM=1 GIT_TERMINAL_PROMPT=0 TZ_BAU=build JOBS=2 PROTOKOLL=$T/protokoll
unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE TZ_GRENZE
git config --global user.name Test
git config --global user.email test@example.org
git config --global init.defaultBranch main

mkdir "$T/bin"
cat >"$T/bin/cmake" <<'A'
#!/bin/sh
echo "bauen" >>"$PROTOKOLL"
# Während des Baus pusht eine andere Sitzung.
if [ -f "$HOME/dazwischen" ]; then
    rm "$HOME/dazwischen"
    cd "$HOME/andere" && git pull -q && echo x >>neu.txt && git add . && git commit -qm dazwischen && git push -q
fi
A
cat >"$T/bin/ctest" <<'A'
#!/bin/sh
echo "ctest $*" >>"$PROTOKOLL"
[ ! -f "$HOME/rot" ]
A
chmod +x "$T/bin/"*
PATH=$T/bin:$PATH

fehler=0
pruefe() { # Beschreibung, Befehl …
    local was=$1
    shift
    if "$@"; then echo "ok      $was"; else echo "FEHLER  $was"; fehler=1; fi
}
lief() { grep -qE -- "$1" "$PROTOKOLL"; }
lief_nicht() { ! lief "$1"; }
mal() { [ "$(grep -cE -- "$2" "$PROTOKOLL" || true)" = "$1" ]; }
auf_main() { git fetch -q && [ "$(git rev-parse HEAD)" = "$(git rev-parse origin/main)" ]; }
nicht_auf_main() { ! auf_main; }
start() { # erwarteter Ausgang, Argumente …
    local soll=$1 ist=0
    shift
    : >"$PROTOKOLL"
    "$SKRIPT" "$@" >"$T/aus" 2>&1 || ist=$?
    [ "$ist" = "$soll" ] || { cat "$T/aus"; return 1; }
}
aufbau() {
    cd "$T"
    rm -rf haupt.git andere eigene rot zugross dazwischen
    git init -q --bare haupt.git
    git clone -q haupt.git andere 2>/dev/null
    cd andere
    DATEI=src/kern/ablauf.cpp
    mkdir -p src/kern src/app docs werkzeuge
    printf '#!/bin/sh\necho "groesse $*" >>"$PROTOKOLL"\n[ ! -f "$HOME/zugross" ]\n' >werkzeuge/codegroesse.py
    chmod +x werkzeuge/codegroesse.py
    seq 1 20 | tee src/kern/ablauf.cpp >src/app/netzteile.cpp
    echo a >docs/a.md
    echo build/ >.gitignore
    git add . && git commit -qm Anfang && git push -q origin main
    git clone -q ../haupt.git ../eigene
    cd ../eigene
    git switch -qc zweig
    mkdir -p build/Testing/Temporary
    touch build/CMakeCache.txt
    # tst_netzbetrieb: zuletzt gescheitert, ctest kennt keine Dauer
    printf 'tst_netzbetrieb 0 0\ntst_schnell 3 0.2\ntst_vergleichslauf 3 48\ntst_tafarten 3 169\n---\ntst_alt\n' >build/Testing/Temporary/CTestCostData.txt
}
eigene() { sed -i.bak "$1" "$DATEI" && rm "$DATEI.bak" && git commit -qam eigene; }
andere() { (cd "$T/andere" && sed -i.bak "$1" "$DATEI" && rm "$DATEI.bak" && git commit -qam andere && git push -q); }

aufbau; eigene '1s/.*/eins/'
pruefe "main unverändert: Ausgang 0" start 0
pruefe "  gepusht" auf_main
pruefe "  schnelle Tests ohne die langsamen" lief '-E \^\(tst_netzbetrieb\|tst_tafarten\|tst_vergleichslauf\)\$'
pruefe "  keine langsamen Tests" lief_nicht ' -R '

aufbau; eigene '1s/.*/eins/'; andere '20s/.*/zwanzig/'
pruefe "dieselbe Datei ohne Konflikt: Ausgang 0" start 0
pruefe "  gepusht" auf_main
pruefe "  dazu die Tests zum Kern" lief '-R .*tst_vergleichslauf'
pruefe "  nicht die ganze Testreihe" lief_nicht 'tst_tafarten.*-R|-R.*tst_tafarten'

aufbau; DATEI=src/app/netzteile.cpp; eigene '1s/.*/eins/'; andere '20s/.*/zwanzig/'
pruefe "gemeinsame Datei des Netzbetriebs: Ausgang 0" start 0
pruefe "  auch der Test seiner Teile" lief '-R .*tst_netzbetrieb\|tst_netzteile'

aufbau; eigene '1s/.*/eins/'; touch "$T/dazwischen"
pruefe "main läuft während des Baus weiter: Ausgang 0" start 0
pruefe "  gepusht" auf_main
pruefe "  zweimal gebaut" mal 2 '^bauen'
pruefe "  schnelle Tests nur einmal" mal 1 ' -E '

aufbau; eigene '1s/.*/eins/'; andere '1s/.*/uno/'
pruefe "Konflikt: Ausgang 3" start 3
pruefe "  nichts gebaut" lief_nicht bauen
pruefe "  offene Zusammenführung wird nicht gepusht" start 2
git checkout -q --ours . && git add . && git commit -qm Zusammenführung
pruefe "  nach dem Auflösen: Ausgang 0" start 0
pruefe "  Tests zur Konfliktdatei nachgeholt" lief '-R .*tst_vergleichslauf'
pruefe "  gepusht" auf_main

aufbau; eigene '1s/.*/eins/'; andere '20s/.*/zwanzig/'; touch "$T/rot"
pruefe "roter Test: Ausgang 1" start 1
pruefe "  nicht gepusht" nicht_auf_main
rm "$T/rot"
pruefe "  danach: Ausgang 0" start 0
pruefe "  Tests zu gemeinsamen Dateien laufen dann noch" lief '-R .*tst_vergleichslauf'

aufbau; eigene '1s/.*/eins/'; touch "$T/zugross"
pruefe "zu große Funktion: Ausgang 1" start 1
pruefe "  gegen main geprüft" lief "^groesse --gegen $(git rev-parse origin/main)"
pruefe "  nicht gepusht" nicht_auf_main

aufbau; eigene '1s/.*/eins/'; echo offen >>docs/a.md
pruefe "Änderung ohne Commit: Ausgang 2" start 2
pruefe "  nicht gepusht" nicht_auf_main

aufbau; echo b >>docs/a.md; git commit -qam Text
pruefe "nur Texte: Ausgang 0" start 0
pruefe "  ohne Bau und Tests" lief_nicht .
pruefe "  gepusht" auf_main

aufbau; eigene '1s/.*/eins/'; rm build/Testing/Temporary/CTestCostData.txt
pruefe "keine Zeiten gemessen: Ausgang 0" start 0
pruefe "  alle Tests" lief_nicht ' -[ER] '

aufbau; eigene '1s/.*/eins/'
pruefe "--nur-pruefen: Ausgang 0" start 0 --nur-pruefen
pruefe "  nicht gepusht" nicht_auf_main

aufbau; eigene '1s/.*/eins/'
printf '#!/bin/sh\nexit 1\n' >"$T/haupt.git/hooks/pre-receive"; chmod +x "$T/haupt.git/hooks/pre-receive"
pruefe "Push ohne Rechte: Ausgang 1 statt Schleife" start 1
pruefe "  nur einmal gebaut" mal 1 '^bauen'

exit $fehler

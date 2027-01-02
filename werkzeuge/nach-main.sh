#!/usr/bin/env bash
# Bringt den fertigen, voll geprüften Zweig nach main, ohne nach jeder Änderung auf main
# wieder die ganze Testreihe zu fahren (CLAUDE.md „Nach main pushen“).
#
#   werkzeuge/nach-main.sh [--nur-pruefen]
#
# 1. holt main und führt es zusammen, 2. baut und prüft die Codegröße (codegroesse.py), 3. lässt die schnellen Tests laufen und dazu die
# langsamen zu Dateien, die beide Seiten geändert haben, 4. pusht. Ist main inzwischen wieder
# weiter, wiederholt es das nur noch mit den Tests zu gemeinsam geänderten Dateien.
# Alle Tests und der Selbsttest laufen danach auf GitHub (Workflow paket, Job „Tests“).
#
# --nur-pruefen  alles außer dem Pushen
# Umgebung: TZ_BAU     Bauordner (Vorgabe build/linux, auf dem Mac build/mac)
#           JOBS       Compiler und Tests gleichzeitig (Vorgabe: Zahl der Kerne)
#           TZ_GRENZE  ab wie vielen Sekunden ein Test als langsam gilt (Vorgabe 5)
# Ende: 0 gepusht oder geprüft, 1 Bau, Test oder Push gescheitert, 2 so nicht startbar, 3 Konflikt
set -euo pipefail

cd "$(git rev-parse --show-toplevel)"
PUSHEN=1
case "${1:-}" in
'') ;;
--nur-pruefen) PUSHEN=0 ;;
*) sed -n '2,/^set /s/^# \{0,1\}//p' "$0"; exit 2 ;;
esac
if [ "$(uname)" = Darwin ]; then VORGABE=build/mac; else VORGABE=build/linux; export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}"; fi
BAU=${TZ_BAU:-$VORGABE}
JOBS=${JOBS:-$(getconf _NPROCESSORS_ONLN)}
GRENZE=${TZ_GRENZE:-5}
# Gemeinsam geänderte Dateien, deren Tests noch ausstehen. Übersteht einen Abbruch durch Konflikt oder roten Test.
OFFEN=$(git rev-parse --git-path nach-main-offen)

sag() { printf '\n== %s\n' "$*"; }
ende() { printf '\n%s\n' "$2" >&2; exit "$1"; }

if [ -n "$(git status --porcelain --untracked-files=no)" ]; then
    ende 2 "Es gibt Änderungen ohne Commit (oder eine offene Zusammenführung). Erst committen."
fi

hole_main() {
    git fetch -q origin main || ende 1 "main ließ sich nicht holen."
    HAUPT=$(git rev-parse FETCH_HEAD)
}

# Nur Texte, die weder das Programm noch ein Test liest: Dafür muss nichts gebaut werden.
nur_texte() {
    ! git diff --name-only "$HAUPT...HEAD" | grep -qvE '^(docs/.*\.md|\.claude/.*|[A-Z]+\.md)$' &&
        ! git diff --name-only "$HAUPT...HEAD" | grep -qE '^docs/(anforderungen|ueber-die-anforderungen|hilfe|nachweise)'
}

# Langsame Tests zu den gemeinsam geänderten Dateien; die schnellen laufen ohnehin alle.
tests_zu() {
    while IFS= read -r datei; do
        case "$datei" in
        *tst_*.cpp) basename "$datei" .cpp ;;
        src/kern/*|src/daten/*|src/html/*|regelwerk/*) printf '%s\n' tst_vergleichslauf tst_tafablauf tst_wdsfarten tst_phasen ;;
        src/druck/*) printf '%s\n' tst_druck tst_vergleichslauf ;;
        src/esv/*) printf '%s\n' tst_vergleichslauf tst_esvwartebalken ;;
        src/server/*) printf '%s\n' tst_digiverbindungen tst_digiablage tst_vergleichslauf ;;
        src/netz/*|src/app/netz*) printf '%s\n' tst_netzverbindung tst_netzbetrieb tst_netzteile ;;
        src/wdsf/*) echo tst_wdsf ;;
        src/http/*) echo tst_http ;;
        src/assistent/*|src/app/assistent*) printf '%s\n' tst_assistent assistent_werkzeuge ;;
        src/diagnose/*) echo tst_diagnose ;;
        src/update/*) echo tst_updatespiegel ;;
        src/app/video*) printf '%s\n' video_vorlagen 'video_signale_.*' ;;
        src/app/*.cpp|src/app/*.h) echo taf_ablauf ;;
        werkzeuge/codegroesse.*) echo codegroesse ;;
        werkzeuge/nach-main.sh) echo nach_main ;;
        esac
    done | sort -u
}

# Dauer aus früheren Läufen in diesem Bauordner; ein Test ohne Messung gilt als schnell.
# Für gescheiterte Tests merkt sich ctest keine Dauer, deshalb stehen die zwei längsten fest da.
langsame() {
    local messung=$BAU/Testing/Temporary/CTestCostData.txt
    if [ -f "$messung" ]; then
        { printf '%s\n' tst_netzbetrieb tst_tafarten
          awk -v g="$GRENZE" '/^---/ { exit } $3 >= g { print $1 }' "$messung"; } | sort -u
    fi
}

als_muster() { paste -sd'|' - | sed 's/^/^(/; s/$/)$/'; }

pruefe() { # 1: auch die schnellen Tests
    local muster aus
    if nur_texte && [ ! -s "$OFFEN" ]; then
        sag "Nur Texte geändert: kein Bau, keine Tests"
        return
    fi
    [ -f "$BAU/CMakeCache.txt" ] || ende 2 "Kein Bauordner $BAU (docs/bauen.md). Anderer Ordner: TZ_BAU=…"
    sag "Bauen ($BAU)"
    cmake --build "$BAU" -j "$JOBS" || ende 1 "Der Bau scheitert. Nichts gepusht."
    sag "Codegröße der geänderten Dateien"
    TZ_BAU=$BAU JOBS=$JOBS werkzeuge/codegroesse.py --gegen "$HAUPT" || ende 1 "Die Prüfung der Codegröße scheitert (docs/codegroesse.md). Nichts gepusht."
    if [ "$1" = 1 ]; then
        sag "Schnelle Tests"
        aus=$(langsame)
        if [ -n "$aus" ]; then
            ctest --test-dir "$BAU" --output-on-failure -j "$JOBS" -E "$(printf '%s\n' "$aus" | als_muster)" || ende 1 "Rote Tests. Nichts gepusht."
        else
            echo "Noch keine Zeiten gemessen, deshalb laufen einmal alle Tests."
            ctest --test-dir "$BAU" --output-on-failure -j "$JOBS" || ende 1 "Rote Tests. Nichts gepusht."
            rm -f "$OFFEN"
            return
        fi
    fi
    if [ -s "$OFFEN" ]; then
        muster=$(tests_zu <"$OFFEN")
        if [ -n "$muster" ]; then
            sag "Tests zu gemeinsam geänderten Dateien"
            ctest --test-dir "$BAU" --output-on-failure -j "$JOBS" -R "$(printf '%s\n' "$muster" | als_muster)" || ende 1 "Rote Tests. Nichts gepusht."
        fi
        rm -f "$OFFEN"
    fi
}

schnelle=1
for versuch in 1 2 3 4 5; do
    hole_main
    if ! git merge-base --is-ancestor "$HAUPT" HEAD; then
        sag "main ist weiter ($(git rev-list --count "HEAD..$HAUPT") Commits), zusammenführen"
        basis=$(git merge-base HEAD "$HAUPT") || ende 2 "Kein gemeinsamer Stand mit main (flacher Klon? git fetch --unshallow)."
        gemeinsam=$(comm -12 <(git diff --name-only --no-renames "$basis" HEAD | sort) <(git diff --name-only --no-renames "$basis" "$HAUPT" | sort))
        if [ -n "$gemeinsam" ]; then
            printf 'Auf beiden Seiten geändert:\n%s\n' "$gemeinsam"
            printf '%s\n' "$gemeinsam" >>"$OFFEN"
        fi
        git merge --no-edit "$HAUPT" ||
            ende 3 "Konflikt: auflösen, committen und dieses Skript noch einmal starten. Die volle Testreihe ist dafür nicht nötig."
    fi
    pruefe "$schnelle"
    schnelle=0
    if [ "$PUSHEN" = 0 ]; then
        sag "Geprüft, nicht gepusht: $(git rev-parse --short HEAD)"
        exit 0
    fi
    sag "Pushen"
    if git push origin HEAD:refs/heads/main; then
        sag "Auf main: $(git rev-parse --short HEAD)"
        echo "Jetzt laufen alle Tests auf GitHub (Workflow paket). Nur der Job „Tests“ zählt; ist er rot, zuerst das beheben."
        exit 0
    fi
    hole_main
    if git merge-base --is-ancestor "$HAUPT" HEAD; then
        ende 1 "Push abgelehnt, obwohl main unverändert ist (Rechte oder Netz?). Nichts gepusht."
    fi
    echo "main ist inzwischen weiter, neuer Versuch ($versuch)."
done
ende 1 "Fünfmal war main schneller. Nichts gepusht, bitte noch einmal starten."

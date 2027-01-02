# Codegröße

`werkzeuge/codegroesse.py` verhindert, dass Funktionen und Klassen weiter wachsen. Regeln für die Arbeit damit stehen in `CLAUDE.md`, „Codegröße“.

## Grenzen

| Was | Grenze | Gemessen mit |
|---|---|---|
| Länge einer Funktion | 80 Zeilen, mit Leerzeilen und Kommentaren | clang-tidy, `readability-function-size` |
| Komplexität einer Funktion | 25 | clang-tidy, `readability-function-cognitive-complexity`, ohne Makros |
| Größe einer Klasse | 1.000 Zeilen in außerhalb ausgeschriebenen Methoden, über alle Dateien | eigene Zählung im Skript |

Nicht geprüft werden `src/extern`, Tests (`tst_*`), Selbsttests, Proben und `demo.*`.

## Altbestand

`werkzeuge/codegroesse.txt` hält fest, was beim Einführen schon größer war, je Zeile: Maß, Datei, Name, Wert.

- Werte dürfen sinken, nicht steigen. Eine Klasse darf für kleine Korrekturen bis 2 % über ihrem Wert liegen; der Wert selbst bleibt.
- Nach dem Verkleinern: `werkzeuge/codegroesse.py --einfrieren`. Das ist freiwillig und hält den Gewinn fest.
- Nach dem Verschieben einer großen Funktion in eine andere Datei ist `--einfrieren` nötig. Das Skript sagt es.
- Angehoben wird nie. Gegen `main` geprüft gilt die Liste von dort, eine angehobene fällt auf.
- Bei einem Konflikt in der Liste: eine Seite nehmen, dann `--einfrieren`.

## Wo geprüft wird

- `werkzeuge/nach-main.sh`: die gegenüber `main` geänderten Dateien, vor dem Push.
- GitHub, Workflow `paket`, Job „Codegröße“: alles. Er läuft auf dem Mac, weil die Liste dort entstand. Ist er rot, bekommen die Anwender das Update trotzdem.
- Von Hand: `werkzeuge/codegroesse.py --gegen origin/main`. Auf dem Mac braucht es `brew install llvm` und einen Ninja-Bauordner, in dem schon gebaut wurde.

Die Werte hängen von System und Hauptversion von clang-tidy ab. Die Liste nennt beides in ihrem Kopf. Stimmt es nicht überein oder fehlt clang-tidy, gibt es nur einen Hinweis, der Push läuft weiter. Nach einem Wechsel der Hauptversion wird die Liste auf einem sauberen `main` gelöscht und mit `--einfrieren` neu angelegt; das entscheidet der Nutzer.

## Aufteilen

Ziel ist Code, der sich ohne Oberfläche testen lässt, nicht bloß eine kleinere Zahl.

1. Fehlen Tests für das heutige Verhalten, kommen sie zuerst.
2. Logik wandert aus den Fenstern nach `src/kern` oder in eine eigene Klasse ohne `QWidget`.
3. Verschieben und Ändern in getrennten Commits.

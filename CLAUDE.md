# Arbeitsregeln

## Befunde aus Review-Runden beheben

Wer Befunde aus einer Review-Runde behebt, schreibt immer automatisch Tests mit, ohne dass es eigens beauftragt wird (Vorgabe des Nutzers, 2026-12-30). Das gilt auch für Subagenten; der Auftrag an sie muss es nennen.

- Zu jedem behobenen Befund gehört ein automatischer Test, der genau diesen Fehler abdeckt.
- Gegenprobe: Der Test muss ohne die Korrektur fehlschlagen und mit ihr bestehen.
- Lässt sich ein Befund nicht automatisch testen, steht das mit Grund im Abschlussbericht.

## Rückmeldungen von anderen Personen

Ändern wir das Verhalten des Programms, weil andere Personen eine Rückmeldung gegeben haben (z. B. Turnierleitungen, Wertungsrichter, Verbände, Vereine), wird das neue Verhalten ebenfalls immer mit Tests abgesichert (Vorgabe des Nutzers, 2026-12-30).

- Der Test beschreibt das gewünschte Verhalten aus der Rückmeldung und schlägt mit dem alten Verhalten fehl.
- Der Test nennt kurz den Anlass, damit später niemand das Verhalten unbemerkt zurückändert. Namen und andere persönliche Angaben der Personen gehören nicht hinein.

## Statistik der Prüfrunden

Nach jeder Review-Runde kommt ihre Zahl der Befunde in `docs/pruefstatistik.md`, ohne dass es eigens beauftragt wird (Vorgabe des Nutzers, 2026-12-31).

- Je Runde eine Zeile: Datum, geprüfter Stand, Zahl der Prüfer, P0 bis P3, davon neu, Bericht.
- Gezählt wird, bevor etwas behoben ist. Was nicht festgehalten wurde, bleibt offen und wird nicht geschätzt.

## Codegröße

Funktionen und Klassen sollen nicht weiter wachsen (Vorgabe des Nutzers, 2027-01-02). `werkzeuge/codegroesse.py` prüft das, auch aus `werkzeuge/nach-main.sh` heraus. Einzelheiten in `docs/codegroesse.md`. Das gilt auch für Subagenten.

- Neue Funktionen: höchstens 80 Zeilen und Komplexität 25. Neue Klassen: höchstens 1.000 Zeilen.
- Was schon größer ist, steht in `werkzeuge/codegroesse.txt` und darf nur schrumpfen. Kommt etwas dazu, wird herausgelöst statt verlängert.
- Herausgelöste Logik gehört dorthin, wo sie ohne Oberfläche testbar ist (`src/kern` oder eine eigene Klasse ohne Fenster), und bekommt einen Test. Bloßes Zerschneiden in private Methoden eines Fensters genügt nur für reinen Aufbau der Oberfläche.
- Verboten sind `NOLINT` gegen diese Prüfung, Werte in der Liste anzuheben und die Grenzen zu lockern. Geht es wirklich nicht anders, entscheidet der Nutzer.

## Nach main pushen

Mehrere Sitzungen arbeiten gleichzeitig. Ist `main` weitergelaufen, fängt die Testreihe deshalb nicht wieder von vorn an (Vorgabe des Nutzers, 2026-12-31).

- Alle Tests und der Selbsttest laufen einmal, wenn die Änderung auf dem eigenen Zweig fertig ist, mit `ctest … -j` gleichzeitig.
- Soll die Änderung nach `main`, dann mit `werkzeuge/nach-main.sh`. Es holt `main`, baut, lässt die schnellen Tests und die zu gemeinsam geänderten Dateien laufen und pusht. Danach nicht noch einmal alles prüfen.
- Bei einem Konflikt: auflösen, committen, das Skript noch einmal starten.
- Alle Tests laufen nach dem Push auf GitHub (Workflow `paket`, Job „Tests“). Ist er rot, wird nichts an die Anwender hochgeladen. Wer gepusht hat, sieht nach und behebt das vor allem anderen. Fehlende Mac-Rechner bei GitHub zählen nicht.
- Das Skript ersetzt keine Freigabe: Ob eine Sitzung nach `main` pushen darf, entscheidet weiter der Nutzer.

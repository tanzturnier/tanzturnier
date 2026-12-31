# Statistik der Prüfrunden

Zahl der Befunde je Prüfrunde. Nach jeder Runde kommt eine Zeile dazu, bei mehreren Durchgängen eine je Durchgang. Gezählt wird, was die Prüfer gemeldet haben, bevor etwas behoben ist; spätere Korrekturen ändern die Zahlen nicht.

## Runden mit P0 bis P3

P0: falsches Ergebnis oder Datenverlust im normalen Ablauf. P1: Turnier blockiert, falsches Ergebnis im Sonderfall, stiller Verlust. P2: stört. P3: Kleinigkeit.

| Runde | Stand | Prüfer | P0 | P1 | P2 | P3 | Summe | davon neu | Bericht |
|---|---|---|---|---|---|---|---|---|---|
| 30.12.2026, Runde 1 | `f6eae90f` | 19 | ? | ? | rund 50 | 56 | ? | ? | `pruefung-2026-12-30.md` |
| 30.12.2026, Runden 2 und 3 | ? | ? | ? | ? | ? | ? | ? | ? | `pruefung-2026-12-30.md` |
| 30.12.2026, unabhängig | `02ec91ca` | 22 | 1 | 19 | 90 | 48 | 158 | ? | `pruefung-unabhaengig-2026-12-30.md` |
| 31.12.2026 | `0d46d65` | 22 | 1 | 12 | 75 | 65 | 153 | 87 | `pruefung-2026-12-31.md` |

Ein Fragezeichen heißt: nicht festgehalten. In der Nacht zum 30.12. wurden P0 und P1 gleich behoben, ihre Zahl steht nirgends. Die 56 P3 und rund 50 P2 der ersten Runde sind die Einträge der damaligen Restliste.

Vergleichbar sind bisher nur die beiden letzten Zeilen. P0 und P1 sanken zusammen von 20 auf 13, alle 13 waren neu, zwei davon Lücken in Korrekturen vom Vortag. Bei den P2 waren 33 neu und 42 ganz oder teilweise bekannt, bei den P3 41 neu und 24 bekannt. Zwischen den beiden Ständen kamen in `src`, `mobil` und `regelwerk` 5.490 Zeilen dazu, 525 entfielen.

P2 und P3 nach Bereich, 31.12.2026:

| Bereich | P2 | P3 |
|---|---|---|
| DTV-Regeln und Turnierablauf | 12 | 13 |
| Erfassung von Papierzetteln | 3 | 2 |
| Ausdrucke, Web, Saalmonitor, ESV | 7 | 7 |
| WDSF | 5 | 4 |
| TAF | 6 | 2 |
| Videoausgabe | 9 | 7 |
| Digitale Wertung | 3 | 4 |
| Check-in | 4 | 3 |
| Fenster und Bedienung | 11 | 10 |
| Mehrplatzbetrieb und Großveranstaltung | 9 | 5 |
| Dateien, Versionen, Installation, Sicherheit | 6 | 8 |

## Frühere Runden mit anderer Skala

Diese Berichte stehen nur noch in der Git-Historie (vor `dff6af8`). Die Stufen lassen sich nicht auf P0 bis P3 umrechnen.

| Runde | Prüfer | blockierend | stört | klein | Summe |
|---|---|---|---|---|---|
| 20.12.2026, Bedienung | 1 | 1 | 12 | 13 | 26 |
| 25.12.2026, Papiererfassung und Abwicklung, Runde 1 | 6 | 3 | 9 | 0 | 12 |
| Runde 2 | 10 | 6 | 6 | 0 | 12 |
| Runde 3 | ? | 3 | 10 | 0 | 13 |
| Runde 4 | 10 | 2 | 11 | 2 | 15 |
| Runde 5 | ? | 1 | 5 | 5 | 11 |
| Runde 6 | ? | 0 | 1 | 4 | 5 |

Zwei Befunde vom 20.12. waren als „Kleinigkeit bis stört“ eingestuft und zählen hier als klein. Am 25.12. wurde nach jeder Runde behoben und derselbe Bereich erneut geprüft: Die blockierenden Befunde gingen ab Runde 2 von sechs auf null zurück.

Nicht enthalten sind die Prüfung des Regelkerns vom 19.12. (`pruefung-regelkern.md`) und die Abgleiche mit TSO, WDSF und TAF, weil sie ihre Befunde nicht nach Schwere zählen.

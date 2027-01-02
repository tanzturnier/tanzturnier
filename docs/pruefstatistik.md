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
| 31.12.2026, Runde 2, dieselben Prüfer | `e245890` | 22 | 1 | 16 | 57 | 81 | 155 | 117 | `pruefung-2026-12-31-runde-2.md` |
| 31.12.2026, Runde 2, neue Prüfer | `e245890` | 6 | 0 | 10 | 44 | 15 | 69 | 69 | `pruefung-2026-12-31-runde-2.md` |
| 1.1.2027, Runde 3, ohne TAF-Prüfer | `3df265a` | 26 von 27 | 0 | 14 | 31 | 37 | 82 | 82 | `pruefung-2027-01-01.md` |
| 1.1.2027, Runde 4, ohne TAF-Prüfer | `afb2bbd4` | 27 | 0 | 2 | 46 | 49 | 97 | 94 | `pruefung-2027-01-01-runde-4.md` |
| 2.1.2027, nur die Korrekturen der Runde 4 | `4af4c4ad` | 4 | 0 | 0 | 1 | 2 | 3 | 3 | `pruefung-2027-01-01-runde-4.md`, Abschnitt 8 |
| 02.01.2027, Umbau Dialoge, Netz und Video gegengelesen (nur alt gegen neu) | `686ea68e`, `13780c54` | 2 | 0 | 0 | 0 | 0 | 0 | 0 | kein eigener Bericht |
| 02.01.2027, Umbau der fünf kleineren großen Klassen gegengelesen (nur alt gegen neu) | `ab694e1a`, `13bf1355`, `82c99e42` | 2 | 0 | 0 | 0 | 1 | 1 | 1 | kein eigener Bericht; P3 ist eine Vorsichtsmaßnahme am Rahmenzeiger des Hauptfensters |
| 2.1.2027, Runde 5, ohne TAF-Prüfer | `470c2c4c` | 27 | 1 | 9 | 62 | 83 | 155 | 91 | `pruefung-2027-01-02-runde-5.md` |

Ein Fragezeichen heißt: nicht festgehalten. In der Nacht zum 30.12. wurden P0 und P1 gleich behoben, ihre Zahl steht nirgends. Die 56 P3 und rund 50 P2 der ersten Runde sind die Einträge der damaligen Restliste.

Nach Runde 3 fanden die letzten Gegenprüfungen weitere Befunde, die hier nicht mitzählen: bei kombinierten Turnieren 0 P1, 3 P2, 3 P3, bei den Zettelmasken 1 P1, 1 P2, 4 P3.

In Runde 3 kannten die Prüfer die offenen P2 und P3 der Runde 2 und meldeten sie nicht noch einmal; P2, P3 und Summe sind deshalb nicht mit den Zeilen davor vergleichbar. Der Prüfer für die Testqualität brach ab, seine Funde fehlen. Zwei P1 sind von P2 hochgestuft, Doppelte zählen einmal. Nicht mitgezählt sind die Funde aus dem festen Ablauf für kombinierte Turniere und aus den Gegenprüfungen.

In Runde 4 stehen die Stufen, die die Prüfer gemeldet haben; ein doppelter Befund zählt einmal. Nach der Gegenprüfung von fünfzehn Fällen sind es 0 P0, 1 P1, 46 P2 und 50 P3: Beide gemeldeten P1 wurden P2, ein P2 wurde P1, ein P2 wurde P3. Bekannte offene Punkte sind wie in Runde 3 nicht noch einmal gemeldet. Nicht mitgezählt ist der ausgeblendete Abzug der Chairperson, den zwei Prüfer meldeten, weil er so gewollt ist. 5 P2 und 3 P3 stammen vom Prüfer für die Testqualität, der in Runde 3 fehlte; die 5 P2 sind Testlücken, keine Fehler im Programm.

In Runde 5 kannten die Prüfer die bekannten Punkte nicht und meldeten sie deshalb mit; P2, P3 und Summe sind nicht mit den Runden 3 und 4 vergleichbar. Vier Befunde meldeten zwei Prüfer, sie zählen einmal. Nach Gegenprüfung und Abgleich sind es 0 P0, 5 P1, 52 P2 und 89 P3, zusammen 146: Vier Befunde sind widerlegt, darunter der P0, fünf weitere sind bewusst so. „Davon neu“ zählt ohne diese neun. Vier Prüfer (Fensterlayout, Fernsehgrafik, UX, Video-Laie) liefen mit einem anderen Modell als in Runde 4. Nicht mitgezählt ist der Fund der Leitung, dass die Szenarien der Zertifizierung auf GitHub nicht laufen.

Zwei Befunde der zweiten Runde vom 31.12. meldeten beide Prüfergruppen, zusammen sind es deshalb 222 statt 224. Als neu gilt, was in keinem früheren Bericht steht.

## Verlauf

Vergleichbar sind die drei Zeilen mit 22 Prüfern: 158, 153 und 155 Befunde. P0 und P1 zusammen gingen von 20 auf 13 zurück und liegen jetzt bei 17. Ein sinkender Trend ist das nicht.

Die Runden 3 und 4 sind untereinander am ehesten vergleichbar: Die Summe stieg von 82 auf 97, ohne die Testqualität auf 89. P0 und P1 zusammen gingen von 14 auf 2 zurück; in den 14 sind Hochstufungen aus Runde 3 enthalten. 63 der 97 Befunde aus Runde 4 sind nach Angabe der Prüfer Folge oder Lücke einer früheren Korrektur, 4 weitere zum Teil.

Von Runde 4 zu Runde 5 sind vor allem P0, P1 und die neuen Befunde vergleichbar: Bestätigte P1 stiegen von 1 auf 5, neue Befunde gingen von 94 auf 91 zurück. Aus früheren Korrekturen stammen 34 der 91, davon 3 der 5 P1.

| Herkunft, Runde 2 vom 31.12. | 22 bisherige | 6 neue |
|---|---|---|
| lag schon im vorigen Stand, nie gemeldet | 89 | 67 |
| schon in einem früheren Bericht | 38 | 0 |
| aus Korrekturen vom 30. und 31.12. (Folge oder Lücke) | 28 | 2 |

Mehr als die Hälfte der Befunde der 22 Prüfer war schon einen Stand früher zu finden. Jeder Prüfer nimmt sich in einem Durchgang andere Fälle vor und bringt ungefähr gleich viele Befunde mit. Die Summe einer Runde misst deshalb vor allem die Zahl der Prüfer. Aussagekräftiger sind die P0 und P1 und der Anteil aus Korrekturen.

In der ersten Runde vom 31.12. waren alle 13 P0 und P1 neu, zwei davon Lücken in Korrekturen vom Vortag. In der zweiten stammen 6 von 17 aus Korrekturen, 1 war bekannt, 10 waren übersehen.

P2 und P3 nach Bereich, 31.12.2026 (22 Prüfer in Runde 1, alle 28 in Runde 2):

| Bereich | P2, Runde 1 | P3, Runde 1 | P2, Runde 2 | P3, Runde 2 |
|---|---|---|---|---|
| DTV-Regeln und Turnierablauf | 12 | 13 | 8 | 13 |
| Erfassung von Papierzetteln | 3 | 2 | 1 | 2 |
| Ausdrucke, Web, Saalmonitor, ESV | 7 | 7 | 28 | 17 |
| WDSF | 5 | 4 | 12 | 14 |
| TAF | 6 | 2 | 4 | 2 |
| Videoausgabe | 9 | 7 | 2 | 11 |
| Digitale Wertung | 3 | 4 | 2 | 4 |
| Check-in | 4 | 3 | 4 | 6 |
| Startgeld | – | – | 8 | 3 |
| Fenster und Bedienung | 11 | 10 | 9 | 8 |
| Mehrplatzbetrieb und Großveranstaltung | 9 | 5 | 2 | 4 |
| Dateien, Versionen, Installation, Sicherheit | 6 | 8 | 9 | 9 |
| Tests | – | – | 10 | 3 |

„Startgeld“ und „Tests“ sind seit Runde 2 eigene Bereiche.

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

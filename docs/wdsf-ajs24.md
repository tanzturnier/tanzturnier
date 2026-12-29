# AJS 24: absolute Wertung mit Skating

Stand: 2026-12-29. **Rechenkern gebaut (`src/kern/ajsskating.*`), im Programm noch nicht wählbar.** Offene Entscheidungen in Abschnitt 6. AJS 3.0 (`docs/wdsf-ajs-berechnung.md`) bleibt daneben unverändert.

## 1 Kurzfassung

- Jeder Wertungsrichter gibt je Tanz ein bis vier Werte in Schritten von 0,1. Keine Toleranz, kein Mittelwert, keine Punktsumme.
- **Jeder Wert ist eine eigene Wertung.** Neun Wertungsrichter mit vier Werten ergeben 36 Wertungen in einem Tanz.
- Auswahlrunde: Aus den Werten werden Kreuze, die Kreuzsumme entscheidet.
- Finale: Aus den Werten werden Plätze. Alle Plätze eines Tanzes gehen gemeinsam durch die Regeln 5 bis 8, danach Regeln 9 bis 11.
- Bei der WDSF-Schnittstelle heißt diese Wertung `onScaleSkating`.

## 2 Quellen

| Quelle | Was sie belegt |
|---|---|
| Vorgabe des Nutzers | Kreuze in Vor- und Zwischenrunden, absolute Wertung ab der 24er oder 12er Runde, ungerade Zahl Wertungsrichter, Abstand 0,1, keine Toleranz, ein bis vier Kriterien, keine doppelten Werte im Finale, Auswahl des Wertungsrichters bei Gleichstand an der Grenze, Kiss and Cry ohne Punktsumme |
| Wiki der WDSF-Schnittstelle, „Scoring methods“ | Die vier Werte eines Wertungsrichters werden zu vier Plätzen je Paar und nach Skating gewertet; Kreuze und `recalls` in Vorrunden; im Einsatz seit 2024 |
| Wiki, „Media Types“ und „API changes“ (2026-12-13) | `recalls`, `marksRequested`: zehn Kreuze verlangt, zwei Paare gleich auf Platz 10, elf kommen weiter |
| Öffentliche Ergebnisse der WDSF, Oktober bis Dezember 2026 | der ganze Rechenweg, Abschnitt 4 |
| Overview WDSF Judging Systems (2026), Competition Rules E.8.5.2 | nur, dass es die absolute Wertung gibt und in welchen Runden; keine Rechenregel, AJS 24 wird nicht genannt |

Ein Dokument der WDSF mit der Rechenregel ist auf ihrer Regelseite nicht zu finden (Suche 2026-12-29).

## 3 Rechenregel

### 3.1 Auswahlrunde

Je Wertungsrichter, Tanz und Wert:

1. Die verlangte Zahl Kreuze geht an die höchsten Werte.
2. Gleiche Werte sind erlaubt. Liegen an der Grenze zwei oder mehr Paare gleich, wählt der Wertungsrichter unter ihnen. Ohne Wahl gibt es keine Kreuze, das Programm rät nicht.
3. Die Kreuze aller Wertungsrichter, Tänze und Werte werden gezählt. Bei gleicher Kreuzsumme an der Grenze gilt dasselbe wie bei jeder WDSF-Kreuzrunde: alle weiter, nur beim Schnitt ins Finale entscheidet die Chairperson (Rules E.8.1.2).

Beispiel, drei Kreuze verlangt: Werte 9,1 / 8,8 / 8,6 / 8,6 / 8,6 / 8,0. Die ersten zwei Paare haben ihr Kreuz, unter den drei Paaren mit 8,6 wählt der Wertungsrichter eines.

### 3.2 Tanz im Finale

Je Wertungsrichter und Wert bekommt der höchste Wert Platz 1. Doppelte Werte sind gesperrt. Majorität ist mehr als die Hälfte aller Wertungen des Tanzes.

Beispiel, Gruppentanz, drei Wertungsrichter, je zwei Werte (TQ und PS zusammen, MM und CP zusammen), sechs Wertungen, Majorität vier:

| Paar | A | B | C | Plätze | 1. | 1.–2. | 1.–3. | Tanzplatz |
|---|---|---|---|---|---|---|---|---|
| 11 | 9,2 / 9,3 | 9,0 / 8,8 | 9,4 / 9,4 | 1 2 2 3 1 1 | 3 | 5 | | 2 |
| 12 | 9,0 / 9,4 | 9,1 / 9,0 | 9,2 / 9,3 | 2 1 1 1 2 2 | 3 | 6 | | 1 |
| 13 | 8,8 / 8,7 | 8,9 / 8,9 | 9,1 / 9,2 | 3 3 3 2 3 3 | – | 1 | 6 | 3 |
| 14 | 8,5 / 8,6 | 8,4 / 8,5 | 8,9 / 8,8 | 4 4 4 4 4 4 | – | – | – | 4 |

Nach Punktsumme läge Paar 11 mit 55,1 vor Paar 12 mit 55,0. Nach AJS 24 gewinnt Paar 12.

### 3.3 Gesamtergebnis

- Regel 9: Summe der Tanzplätze. Ein Gruppentanz zählt so viel wie ein Solotanz.
- Regel 10: wie immer.
- Regel 11: alle Wertungen aller Tänze. Damit auch hier jeder Tanz gleich viel zählt, **gehen die Wertungen eines Gruppentanzes doppelt ein**, wenn das Finale Solotänze hat. Bei fünf Tänzen mit zwei Solotänzen und elf Wertungsrichtern sind das 5 × 44 = 220 Wertungen, Majorität 111.

Ohne die Verdopplung kann ein anderes Paar gewinnen (Beispiel in `tests/tst_ajsskating.cpp`, `regel11Gewicht`).

### 3.4 Gerade Zahl von Wertungen

Mit zwei oder vier Werten je Wertungsrichter ist die Zahl der Wertungen immer gerade, auch bei ungerader Richterzahl. Folge: Gleichstand im Tanz ist möglich, es gibt dann geteilte Plätze (in den geprüften Ergebnissen kam 3,5 vor). Rechnerisch geht deshalb auch eine gerade Richterzahl oder ein Finale nach dem Ausfall eines Wertungsrichters.

## 4 Nachrechnung an echten Ergebnissen

Gelesen wurden die öffentlichen Ergebnisseiten von 13 Wettbewerben mit dieser Wertung (Grand Slam, Weltmeisterschaft Latein und Kombination, Professional Division, World Open). Namen und Werte daraus stehen nicht im Repository.

| Geprüft | Anzahl | Abweichungen |
|---|---|---|
| Werte zu Kreuzen, je Wertungsrichter, Tanz und Wert | 2460 | 0 |
| Werte zu Plätzen im Finale | 2124 | 0 |
| Tanzplätze (Regeln 5 bis 8) | 450 | 0 |
| Endplätze, zugleich amtlicher Rang | 78 | 0 |

Regel 11 kam einmal vor, in einem Finale über zehn Tänze mit vier Solotänzen. Die dort gezeigten Zahlen (180 und 169 bis Platz 4, 337 und 359 bis Platz 5) ergeben sich nur mit doppelt gezählten Gruppentänzen; die Majorität ist 201 von 400. Regel 10 kam im selben Fall vor und trennte nicht.

Was die Ergebnisse sonst zeigen:

- **Zahl der Werte je Runde:** Finale: Solotanz vier, Gruppentanz zwei. Grand Slam und Weltmeisterschaft: 24er Runde beide Werte immer gleich (also ein Kriterium, doppelt gemeldet), 12er Runde zwei Kriterien. World Open: 12er Runde ein Kriterium.
- **Wertungsrichter:** elf bei Grand Slam und Weltmeisterschaft, zehn bei allen fünf World Open und einem Wettbewerb der Professional Division.
- **Doppelte Werte im Finale:** keine.
- **Gleiche Werte an der Grenze:** in 2460 Listen nie. Einen Platz daneben kommen sie in einem Viertel bis zwei Fünfteln der Listen vor. Gemeldet wird also immer ein Wert, der die Wahl des Wertungsrichters schon enthält; ein eigenes Feld für die Wahl hat die Schnittstelle nicht.
- **Gleiche Kreuzsumme an der Grenze:** zehn verlangt, zwei Paare gleich, elf kamen weiter.
- **Tippfehler:** Es stehen Werte wie 0,1, 1,2, 2,2 und 3,3 zwischen Werten um 9. Im Finale kostet das Plätze. Die Eingabe soll davor warnen.
- **Zeitraum:** Oktober und November 2026 liefen beide Verfahren nebeneinander, auch bei World Open. Nach dem 22. November fand sich kein World Open und kein Grand Slam mit AJS 3.0 mehr. Formation und Show Dance blieben bei AJS 3.0.

## 5 Umsetzung

### Gebaut

- `ajsPlaetzeAusWerten`, `ajsGleicheWerte`: Werte zu Plätzen, Sperre doppelter Werte.
- `ajsKreuzeAusWerten`: Werte zu Kreuzen mit Auswahl an der Grenze. Eine Wahl gilt nur, solange sie zu den Werten passt.
- `werteAjsSkating`, `ajsGleichesGewicht`: Finale nach Regeln 5 bis 11 auf dem vorhandenen Skatingkern.
- Schrittweite 0,1 prüft das vorhandene `pruefeAjsWert` mit `schritt` 10.

### Etappen danach

1. Verfahren `ajs-24` im Bausteinkatalog, eigener Regelblock in einer neuen Revision der Regeldatei, Speicherformat (Auswahl an der Grenze, vier Werte je Eintrag). Das Verfahren steht wie bisher in der Runde: Laufende Turniere rechnen nach dem Update wie vorher.
2. Runde auswerten und Folgerunde anlegen, Ausfälle, Gesamtergebnis, Netz.
3. Erfassung am Rechner und auf dem Tablet, Web und App.
4. Zettel, Berichte, HTML, Saalmonitor, Kiss and Cry.
5. Schnittstelle: `onScaleSkating` senden und übernehmen.

Auf `main` kommt es erst als Ganzes, damit nichts Halbfertiges wählbar ist.

## 6 Offene Entscheidungen

| Nr. | Frage | Empfehlung |
|---|---|---|
| 1 | Gleichstand an der Grenze: Wahl als eigene Angabe oder durch Ändern eines Werts um 0,1? | Der Wertungsrichter tippt das Paar an. Für die Meldung an die WDSF muss sich der Wert unterscheiden, deshalb hebt die Wahl den Wert um 0,1, sichtbar am Gerät |
| 2 | Finale mit Solotänzen: Wert ist schon vergeben | Gerät sperrt den Wert und zeigt, wer ihn hat. Frühere Werte desselben Tanzes bleiben änderbar, bis der Tanz abgesendet ist |
| 3 | Kiss and Cry: welche Punkte je Komponente, welcher Platz? | Mittelwert der Wertungsrichter je Komponente, Platz in diesem Tanz unter den bisher gewerteten Paaren |
| 4 | Welche Turnierform hat wie viele Kriterien je Runde? | wie in Abschnitt 4 beobachtet, je Runde änderbar |
| 5 | Ab wann ist AJS 24 Vorgabe? | Turniere ab 1. Januar 2027, AJS 3.0 bleibt wählbar |
| 6 | Gerade Zahl von Wertungsrichtern | Hinweis statt Sperre |
| 7 | Wertebereich | 1,0 bis 10,0 |
| 8 | Abzug der Chairperson | nicht anbieten: Ohne Punktsumme gibt es nichts, wovon er abginge |

Ohne Antwort gilt wie bisher bei WDSF-Turnieren: Ein ausgefallener Wertungsrichter wird für die ganze Runde nicht gezählt, ein disqualifiziertes oder zurückgezogenes Paar steht auf dem letzten Platz, gesetzte Paare stehen ohne Kreuze in der nächsten Runde.

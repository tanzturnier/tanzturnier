# AJS 24: absolute Wertung mit Skating

Stand: 2026-12-29. Vorgabe für WDSF-Turniere ab 1. Januar 2027 (`regelwerk/wdsf-2027.json`, ab Revision 9). AJS 3.0 (`docs/wdsf-ajs-berechnung.md`) rechnet unverändert und bleibt je Runde wählbar. Formation und Show Dance bleiben bei AJS 3.0.

## 1 Kurzfassung

- Jeder Wertungsrichter gibt je Tanz ein bis vier Werte in Schritten von 0,1. Keine Toleranz, kein Mittelwert, keine Punktsumme.
- **Jeder Wert ist eine eigene Wertung.** Neun Wertungsrichter mit vier Werten ergeben 36 Wertungen in einem Tanz.
- Auswahlrunde: Aus den Werten werden Kreuze, die Kreuzsumme entscheidet.
- Finale: Aus den Werten werden Plätze. Alle Plätze eines Tanzes gehen gemeinsam durch die Regeln 5 bis 8, danach Regeln 9 bis 11.
- Bei der WDSF-Schnittstelle heißt diese Wertung `onScaleSkating`.

## 2 Quellen

| Quelle | Was sie belegt |
|---|---|
| Anforderung an das Programm | Kreuze in Vor- und Zwischenrunden, absolute Wertung ab der 24er oder 12er Runde, ungerade Zahl Wertungsrichter, Abstand 0,1, keine Toleranz, ein bis vier Kriterien, keine doppelten Werte im Finale, Auswahl des Wertungsrichters bei Gleichstand an der Grenze, Kiss and Cry ohne Punktsumme |
| Wiki der WDSF-Schnittstelle, „Scoring methods“ | Die vier Werte eines Wertungsrichters werden zu vier Plätzen je Paar und nach Skating gewertet; Kreuze und `recalls` in Vorrunden; im Einsatz seit 2024 |
| Wiki, „Media Types“ und „API changes“ (2026-12-13) | `recalls`, `marksRequested`: zehn Kreuze verlangt, zwei Paare gleich auf Platz 10, elf kommen weiter |
| Öffentliche Ergebnisse der WDSF, Oktober bis Dezember 2026 | der ganze Rechenweg, Abschnitt 4 |
| Overview WDSF Judging Systems (2026), Competition Rules E.8.5.2 | nur, dass es die absolute Wertung gibt und in welchen Runden; keine Rechenregel, AJS 24 wird nicht genannt |

Ein Dokument der WDSF mit der Rechenregel ist auf ihrer Regelseite nicht zu finden (Suche 2026-12-29). Das AJS-Fenster nennt AJS 24 deshalb vorläufig.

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

## 5 Im Programm

### Turnier vorbereiten

- **Zahl der Werte im Gruppentanz:** Grand Slam, Weltmeisterschaft und Kontinentalmeisterschaft: 24er Runde 1, 12er Runde 2, Finale 2. World Open: 24er Runde Kreuze, 12er Runde 1, Finale 2. Ein Solotanz hat immer vier Werte (TQ, MM, PS, CP). In der Festlegung der Runde änderbar, solange noch nichts erfasst ist; eine Abweichung steht im Turnierbericht.
- **Fassung:** ebenfalls in der Festlegung wählbar (AJS 24 oder AJS 3.0), solange noch nichts erfasst ist.
- **Verlangte Kreuze:** in der Auswahlrunde anzugeben. Ohne die Zahl ist die Festlegung unvollständig.
- **Gerade Zahl von Wertungsrichtern:** Hinweis, keine Sperre.
- Alle Wertungsrichter werten alles, eine Einteilung in Gruppen gibt es nicht. Eine Toleranz und einen Abzug der Chairperson auch nicht.

### Erfassen (Rechner, Browser, App)

- Eingabe in Zehnteln von 1,0 bis 10,0.
- **Auswahlrunde:** Liegen Paare an der Grenze gleich, wählt der Wertungsrichter unter ihnen. Der Wert der Gewählten steigt um 0,1; stehen sie schon bei 10,0, sinken die Nichtgewählten. Die übrigen Werte bleiben, wie sie sind. Bis zum Absenden lässt sich die Wahl zurücknehmen. Ohne Wahl gilt der Zettel nicht als vollständig, und das Gerät kann nicht absenden.
- **Finale:** Ein vergebener Wert ist für die anderen Paare gesperrt, die Taste nennt das Paar. Frühere Werte desselben Tanzes bleiben änderbar, bis der Tanz abgesendet ist, auch nach „bestätigen“.
- **Ausreißer:** Liegt ein Wert mindestens 3,0 neben dem Median des Zettels, fragt das Programm nach. Es sperrt nicht.

### Auswerten und zeigen

- Ein ausgefallener Wertungsrichter zählt für die ganze Runde nicht. Ein disqualifiziertes oder vor der Runde zurückgezogenes Paar steht auf dem letzten Platz. Gesetzte Paare stehen ohne Kreuze in der nächsten Runde.
- Hört ein Paar mitten in der Runde auf, zählt, was es bis dahin getanzt hat (Chairperson's Handbook 1.22). In den übrigen Tänzen des Finales bekommt es den letzten Platz, die anderen rücken dort auf. In der Auswahlrunde behalten die übrigen die Kreuze, die ihr fertiger Zettel ergab. War an der Grenze noch zu wählen, stehen nur die noch tanzenden Paare zur Wahl.
- **Kiss and Cry:** Mittel der Wertungsrichter je Komponente und der Platz in diesem Tanz unter den bisher gewerteten Paaren, nach Skating gerechnet. Keine Punktsumme.
- **Listen und HTML:** Auswahlrunde mit Kreuzen, Finale mit Tanzplätzen und deren Summe.
- **Wertungszettel, Tablet der Turnierleitung:** Der Zettel nennt im Solotanz die geloste Startposition. Der Zwischenstand am Tablet zeigt Kreuze (AJS 3.0: Punkte).
- **WDSF-Schnittstelle:** `onScaleSkating`, gesendet und übernommen (`docs/schnittstelle-wdsf.md`).

### Ältere Turniere

Jede Runde trägt eine Kopie ihres AJS-Blocks, die Veranstaltung ihren Regelstand. Ein Turnier, das vor Revision 9 angelegt wurde, rechnet nach einem Update deshalb weiter mit AJS 3.0, auch in noch nicht angelegten Runden. Prüfung: `laufendesTurnierBleibtBeiAjs3` in `tests/tst_ajs24.cpp`.

### Wo steht was

| Aufgabe | Datei |
|---|---|
| Werte zu Plätzen und Kreuzen, Finale nach Skating | `src/kern/ajsskating.*` |
| Runde auswerten, unklare Werte, Wahl an der Grenze, Ausreißer | `src/kern/ajs24.*` |
| Kennung `ajs-skating@1` | `src/kern/verfahren.*` |
| Regelblock, `ajsWeitere` | `docs/regelwerk-format.md` |
| Dialog | `src/app/ajsdialog.*` |
| Gerät | `docs/digitale-wertung.md`, „AJS 24“ |

Eine ältere Fassung der Digi-App zeigt eine Runde nach AJS 24 nicht an, sie wertet nie falsch. Die Geräte brauchen vor dem Turnier die neue App oder den Browser. Ein älteres Programm kennt das Verfahren nicht und wertet solche Runden nicht aus.

## 6 Entschieden

Grundlage sind die Anforderung und, wo sie nichts sagt, die Beobachtungen aus Abschnitt 4.

| Nr. | Frage | Entscheidung |
|---|---|---|
| 1 | Gleichstand an der Grenze | Der Wertungsrichter tippt das Paar an, sein Wert steigt sichtbar um 0,1. Die Meldung an die WDSF kennt kein eigenes Feld für die Wahl |
| 2 | Wert im Finale schon vergeben | gesperrt, mit Startnummer; bis zum Absenden änderbar |
| 3 | Kiss and Cry | Mittel je Komponente, Platz in diesem Tanz |
| 4 | Werte je Turnierform und Runde | wie in Abschnitt 5, je Runde änderbar |
| 5 | Vorgabe | Turniere ab 1. Januar 2027 |
| 6 | Gerade Zahl von Wertungsrichtern | Hinweis |
| 7 | Wertebereich | 1,0 bis 10,0, Rückfrage bei Ausreißern |
| 8 | Abzug der Chairperson | gibt es nicht |

Annahmen ohne Beleg: Super Grand Prix wie World Open; World Cup und Continental Cup wie Weltmeisterschaft, aber nur nach Ermessen des Sports Director.

## 7 Duell-Finale (Schanghai)

Die letzte Station der Grand Slams endet nicht mit Solo- und Gruppentänzen, sondern mit Duellen.

| Quelle | Was sie belegt |
|---|---|
| Competition Rules 2026 und 2027, E.8.2.3 „Dual format“ | Format der letzten Grand-Slam-Station; die Chairperson bereitet den Plan mindestens 30 Minuten vor dem Finale vor. Kein Wort zu Paarung, Heats oder Gruppentänzen. Andere Wettbewerbe dürfen es mit Ankündigung eine Woche vorher nutzen |
| Overview WDSF Judging Systems 2026 | „Final heats are selected in mode DUEL“, absolute Wertung ab Viertelfinale |
| WDSF, 13. Juli 2026, Solotänze der Grand Slams | Die Liste der Solotänze gilt nicht für Schanghai |
| WDSF, 13. Februar 2019, „The Duel format at 2019 WDSF PD Super GrandPrix“ | sechs Paare, zwei zugleich, drei Heats je Tanz, 15 insgesamt; ausgelost, jedes Paar trifft einmal auf jedes andere; Duelle ersetzen Solo- und Gruppentänze |
| Öffentliche Ergebnisse aus Schanghai 2025 und 2026 | elf Wertungsrichter, je Paar und Tanz zwei Werte (TQ und PS, MM und CP), Plätze 1 bis 6 je Tanz nach Regel 5 bis 8, Summe nach Regel 9. Keine gewonnenen Duelle |
| Musiklisten aus Schanghai 2024 und 2026 | drei Titel je Tanz |
| Auskunft aus der Praxis, 29. Dezember 2026 | nur Schanghai, zwei Paare auf der Fläche, gerechnet wie sonst, wohl keine Gruppentänze, AJS 24 |

So ist es gebaut:

- Wählbar unter „Solotänze …“ als „Schanghai (Duell-Finale)“, vorgewählt nach dem Ort der Veranstaltung (Schanghai oder Shanghai). Nur mit absoluter Wertung und genau sechs Paaren, solange nichts erfasst ist.
- Gelost wird, wer in welchem Tanz auf wen trifft und in welcher Reihenfolge die drei Heats tanzen. Den Plan der Chairperson trägt man über „Auslosung eingeben …“ ein; doppelte Begegnungen und mehr als zwei Paare je Heat lehnt das Programm ab.
- Gerechnet wird wie ein Finale nur aus Gruppentänzen. Der Gegner spielt für den Platz keine Rolle.
- Zieht ein Paar vor dem Finale zurück, tanzt sein Gegner in diesem Tanz allein.
- Zeitplan: drei Heats je Tanz.

Annahmen: Die Beschreibung von 2019 gilt weiter. Die Tanzfolge ist die des Turniers, eine eigene für Schanghai ist nicht veröffentlicht. 2023 standen vier Titel je Tanz in der Musikliste, der Grund ist nicht bekannt. Für fünf oder sieben Finalpaare nennt keine Quelle einen Ablauf.

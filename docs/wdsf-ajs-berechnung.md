# WDSF AJS: Rechenregeln aus den gelieferten Excel-Tabellen

Stand: 2026-12-20, **Status: gebaut** (Abschnitt 7). Die Rechenlogik und die Geltungsauswahl sind im Kern umgesetzt; offene fachliche Fragen bleiben ausdrücklich markiert. Ergänzt `docs/wdsf-regeln-abgleich.md` (N2/N3) und R18 in `docs/architektur/arc42.md`.

Das neuere Verfahren mit Skating statt Mittelwerten (AJS 24, `onScaleSkating`) beschreibt `docs/wdsf-ajs24.md`.

> **Wichtigster Befund:** Die Vorlage für Viertel- und Halbfinale hat einen Formelfehler. Ab dem 7. Startplatz prüft sie die Toleranz gegen den Median des 6. Startplatzes. Das Programm verwendet deshalb den eigenen Median je Paar und bildet den Vorlagenfehler nicht nach (Abschnitt 3, Schritt 5a).

## 1 Quelle und Stand

| | Viertel-/Halbfinale | Finale |
|---|---|---|
| Datei | `AJS calculation QF+SF.xlsx` | `AJS calculation Final.xlsx` |
| Titelzeile | „WDSF AJS3.0 Result calculation for QUARTER-FINAL“ bzw. „… SEMI-FINAL“ | „WDSF AJS3.0 Result calculation for FINAL“ |
| Angelegt / zuletzt geändert (Dateieigenschaften) | 2021-04-23 / 2021-05-03 | 2021-04-23 / 2021-05-03 |
| Programm | Microsoft Excel (AppVersion 16.0300) | ebenso |
| Inhalt | leere Vorlage mit Formeln | leere Vorlage mit Formeln |

- Als Ersteller ist eine Privatperson eingetragen, das Feld „Firma“ ist leer. Der Name steht bewusst nicht hier.
- Nirgends steht, dass es sich um eine offizielle WDSF-Rechenhilfe handelt. Es gibt kein Logo, keinen Herausgeber, keine Versionsnummer außer „AJS3.0“ und keinen Gültigkeitszeitraum.
- Das Eingabedatum ist auf 01.01.2021 vorbelegt (Serienzahl 44197).
- Das ausgeblendete Hilfsblatt heißt „Extrablatt“ und hat deutsche Überschriften („Erlaubte Wertungen“, „Toleranzen“, „Rundentyp“).
- Eine Kurzanleitung steht auf dem Blatt „Settings“ (B30–B37). Danach überträgt man die Wertungszettel richterweise und Tanz für Tanz.
- **Gespeicherte Beispielwerte gibt es nicht.** In allen Wertungsfeldern (Dance-Blätter D9:AC20 bzw. D9:O20) stehen 0 Eingaben. Gespeichert sind nur die Ergebnisse der leeren Vorlage (`#VALUE!`, `#DIV/0!`, `100000`, leere Texte).
- Keine Makros (kein `vbaProject.bin`), keine externen Verknüpfungen. Die definierten Namen sind nur Druckbereiche.
- Einordnung: Rules E.8.4.2 b und E.8.5.2 (Fassung 2027) verweisen nur auf „AJS calculation rules“ bzw. das Adjudicators Handbook. Ob die Tabellen diese Regeln 2026/2027 noch vollständig abbilden, ist offen (Abschnitt 4). Laut `docs/schnittstelle-wdsf.md` kennt die WDSF-API zum Beispiel einen Abzug der Chairperson (`reduction`) und Faktoren. In den Tabellen kommt beides nicht vor.

## 2 Aufbau der Dateien

### 2.1 `AJS calculation QF+SF.xlsx`

| Blatt | Aufgabe | Wichtige Bereiche |
|---|---|---|
| Settings | Eingaben zur Runde | C5 Datum, C7 Turniertitel, C10 Rundentyp (Liste: QUARTER-FINAL, SEMI-FINAL), C13 WR-Zahl (Liste 8/10/12), C16:N16 Kennbuchstaben A–L (vorbelegt), C17:N17 Komponentengruppe je WR (Liste: „TQ+PS“, „MM+CP“), C20 Toleranz (Liste), C23:AB23 bis zu 26 Startnummern. O17/Q17 zählen die WR je Gruppe, C18 warnt bei ungleicher Verteilung. |
| Dance 1 … Dance 5 | je ein Tanz (alles Gruppentänze) | Eingabe D9:AC20 (Zeile = WR, Spalte = Startplatz), Auswahlliste aus Extrablatt!A2:A39. Zwischenrechnung AE:ED (je Startplatz 4 Spalten TQ, MM, PS, CP), Median D23:AC24, im Fenster AE25:ED36, Mittel AE38:ED39, Tanzergebnis D26:AC26 (= Zeile 40 der Zwischenrechnung) |
| Extrablatt (ausgeblendet) | Listen | A2:A39 erlaubte Wertungen, C2:C4 WR-Zahlen, C9:C10 Komponentengruppen, C15:C21 Toleranzen, F2:F3 Rundentypen |
| Results | Ergebnis | C8:C33 Startnummer, D:H Tanzergebnisse, I Summe, L Platz, K Sortierschlüssel; ab Zeile 38 nach Platz sortierte Liste („Price presentation“) |

### 2.2 `AJS calculation Final.xlsx`

| Blatt | Aufgabe | Wichtige Bereiche |
|---|---|---|
| Settings | Eingaben zum Finale | C10 WR-Zahl, C13:N13 Kennbuchstaben, C14:N14 Komponentengruppe (K14:N14 mit „MM+CP“ vorbelegt), C17 Toleranz, C20:H20 Startnummern für die Gruppentänze, C21:H21 und C22:H22 Startnummern der beiden Solotänze **in Startreihenfolge** |
| Dance 1 Solo, Dance 4 Solo | Solotänze | Eingabe D9:O20: je Startplatz 2 Spalten „Comp.1“ und „Comp.2“. Zwischenrechnung Q:AN, Median D23:O24, Tanzergebnis D26, F26, …, N26 |
| Dance 2 Group, Dance 3 Group, Dance 5 Group | Gruppentänze | Eingabe D9:I20, Zwischenrechnung K:AH, Median D23:I24, Tanzergebnis D26:I26 |
| Extrablatt (ausgeblendet) | Listen und Zuordnung | wie oben, ohne Rundentyp. I7:N12 ordnet die Soloergebnisse über die Startnummer den Gruppen-Startplätzen zu |
| Results | Ergebnis | C8:C13 Startnummer, D/G Solo über `HLOOKUP`, E/F/H Gruppe, I Summe, L Platz; ab Zeile 19 sortiert |

- Die Tanzfolge ist fest: Solo, Gruppe, Gruppe, Solo, Gruppe. Die Overview 2026 nennt für AJS dagegen Gruppe, Solo, Gruppe, Solo, Gruppe (Abschnitt 4, Frage A6).

## 3 Rechenregeln

Schreibweise:
- WR-Gruppe A = „TQ+PS“, WR-Gruppe B = „MM+CP“.
- `r3(x)` = Runden auf 3 Nachkommastellen, bei genau 5 von der Null weg (Excel-`ROUND`).
- Belege als Blatt!Zelle. Bei QF+SF gilt „Dance 1“ stellvertretend für Dance 1–5, beim Finale „Dance 1 Solo“ bzw. „Dance 2 Group“.

1. **Wertungsrichter.** 8, 10 oder 12 (Extrablatt!C2:C4, Liste in Settings!C13 bzw. Final Settings!C10). Die Zeilen 9–16 sind immer aktiv, 17–18 ab 10 WR, 19–20 bei 12 WR (Dance 1!B17 `=IF(Settings!$C$13>8,…)`, B19 `>10`).
2. **Komponenten und Zuordnung.**
   - Komponenten: TQ, MM, PS, CP (Überschriften Dance 1!AE8:AH8).
   - Jeder WR gehört für die ganze Runde zu genau einer Gruppe, A oder B (Settings!C17:N17, Liste aus Extrablatt!C9:C10). Pro Runde gibt es nur eine Zuordnung, sie wechselt also nicht je Tanz.
   - Beide Gruppen sollen gleich groß sein (4/4, 5/5, 6/6). Bei ungleicher Verteilung warnt die Tabelle nur und rechnet weiter (Settings!C18).
   - Die Zuordnung zu einem Paar läuft über den Vergleich mit dem Gruppentext (Dance 1!AE9 `=IF($C9=$C$23,D9,"")`, AF9 `=IF($C9=$C$24,D9,"")`).
3. **Wertebereich und Schrittweite.** 10 bis 1 in Schritten von 0,25, dazu 0. Das sind 38 Werte; 0,25 bis 0,75 kommen nicht vor (Extrablatt!A2:A39). Erzwungen wird das nur durch eine Auswahlliste auf der Eingabe (Datenprüfung Dance 1!D9:AC20, Final D9:O20 bzw. D9:I20).
4. **Was ein WR je Paar und Tanz abgibt.**
   - Gruppentanz: **ein** Wert. Er zählt bei Gruppe A für TQ und PS, bei Gruppe B für MM und CP (Dance 1!AG9 `=AE9`, AH9 `=AF9`).
   - Solotanz: **zwei** Werte, Comp.1 und Comp.2. Gruppe A gibt damit TQ und PS, Gruppe B MM und CP (Dance 1 Solo!Q9 `=IF($C9=$C$23,D9,"")` für TQ, S9 `=IF($C9=$C$23,E9,"")` für PS, R9/T9 entsprechend für MM/CP).
5. **Median je Komponente.** `m = MEDIAN(Werte der zuständigen WR)`. Bei gerader Anzahl ist das der Mittelwert der beiden mittleren Werte. Belege: Dance 1!D23 `=IF($D$7<>"",MEDIAN(AE9:AE20),"")` für Gruppe A, D24 für Gruppe B; Solo: Dance 1 Solo!D23 (TQ), E23 (PS), D24 (MM), E24 (CP). Im Gruppentanz haben TQ und PS denselben Median (beide aus Zeile 23), ebenso MM und CP (Zeile 24).
   - 5a. **Fehler in der QF+SF-Vorlage:** Die Toleranzformeln der Startplätze 7–26 beziehen sich auf `$I$23`/`$I$24`, also auf den Median von Startplatz 6. Richtig wären die eigenen Spalten J…AC. Beleg: Dance 1!BC25 `=IF(AND(BC9>=$I$23-$G$5,BC9<=$I$23+$G$5),BC9,"")`, ebenso bis EA25/ED25, in allen fünf Dance-Blättern und allen Zeilen 25–36.
     - Die Medianzeilen selbst sind richtig (Dance 1!AA23 `=MEDIAN(DS9:DS20)`).
     - Die Finalvorlage ist nicht betroffen, alle 6 Startplätze verweisen dort auf die eigene Spalte.
     - Folge: Ab 7 Paaren werden Wertungen nach dem Fenster eines fremden Paares gestrichen oder behalten. Ist Startplatz 6 leer, entstehen Fehlerwerte, und die Vorlage nimmt den Rückfall aus Schritt 7.
6. **Toleranzfenster.** Ein Wert `w` zählt, wenn `m − T ≤ w ≤ m + T`; beide Grenzen gehören dazu. Werte außerhalb werden gestrichen, nicht ersetzt. Beleg: Dance 1!AE25 `=IF(AND(AE9>=$D$23-$G$5,AE9<=$D$23+$G$5),AE9,"")`.
   - T wird je Runde aus 0,8 / 1,0 / 1,2 / 1,3 / 1,5 / 1,8 / 2,0 gewählt (Extrablatt!C15:C21; Settings!C20, Final Settings!C17; übernommen nach Dance 1!G5 bzw. Dance 2 Group!F5).
   - Welche Toleranz für welche Runde gilt, steht nicht in den Dateien.
7. **Komponentenwert.** `k = r3(Mittel der Werte im Fenster)`. Liegt kein Wert im Fenster, gilt `k = r3(Mittel aller Werte der Gruppe)`. Beleg: Dance 1!AE38 `=ROUND(AVERAGE(AE25:AE36),3)`, AE39 `=IFERROR(AE38,ROUND(AVERAGE(AE9:AE20),3))`.
   - Der Rückfall greift nur bei gerader WR-Zahl je Gruppe, wenn die beiden mittleren Werte mehr als 2·T auseinanderliegen. Beispiel: 2, 2, 2, 9, 9, 9 bei T = 1 ergibt Median 5,5, kein Wert im Fenster, also k = 5,5.
   - Gerundet wird hier, und nur hier.
   - Bei genau vier Werten im Fenster kann ein Mittel auf ,xxx5 enden, zum Beispiel 8,0625. `ROUND` macht daraus 8,063. Eine Bankers-Rundung (etwa Pythons `round`) ergäbe 8,062 und wäre falsch.
8. **Tanzergebnis.** `Tanz = k_TQ + k_MM + k_PS + k_CP`, jede Komponente mit Gewicht 1, höchstens 40 Punkte. Beleg: Dance 1!AE40 `=AE39+AF39+AG39+AH39`, ausgegeben in D26 `=IF($D$7<>"",AE40,"")`.
   - Gruppentanz: `Tanz = 2·k_A + 2·k_B`.
   - Solotanz: vier eigene Komponentenwerte.
9. **Gruppe und Solo.** Der Unterschied liegt nur in Schritt 4 und 5: im Gruppentanz ein Wert je WR, der für zwei Komponenten zählt; im Solotanz zwei getrennte Werte mit eigenem Median und Fenster. Die Gewichtung ist gleich, ein Solotanz zählt wie ein Gruppentanz.
10. **Summe über die Tänze.** `Gesamt = Summe der 5 Tanzergebnisse`, ohne weitere Rundung (Results!I8 `=IF($C8<>"",SUM(D8:H8),"")`).
    - Im Finale holt die Tabelle die Soloergebnisse über die Startnummer (Results!D8 `=HLOOKUP(C8,Extrablatt!I$8:N$13,4,FALSE)` bzw. G8 mit Zeile 9).
    - Unterschied QF/SF gegenüber Finale: QF/SF hat bis zu 26 Paare und 5 Gruppentänze. Das Finale hat 6 Paare, die Tänze 1 und 4 sind Solotänze. Die Rechenregel ist sonst gleich, ebenso die Listen für WR-Zahl und Toleranz.
11. **Rangbildung.** `Platz = 1 + Anzahl der Paare mit höherer Summe` (Results!L8 `=RANK(I8,I$8:I$33)`, Final `I$8:I$13`, absteigend).
    - Gleiche Summen ergeben denselben Platz, der nächste Platz wird übersprungen (zum Beispiel 5, 5, dann 7).
    - **Eine Gleichstandsregel gibt es nicht.** Der Schlüssel `K = Platz·1000 + Startnummer` (Results!K8) sortiert nur die Ausgabeliste: Bei Gleichstand steht die kleinere Startnummer oben, der Platz bleibt geteilt (Results!A38 `=SMALL(K$8:K$33,A8)`, `VLOOKUP` in C38:J38).
    - Excel vergleicht Gleitkommasummen. Zwei Summen, die rechnerisch gleich sind, können deshalb als ungleich gelten (siehe Abschnitt 6).
12. **Abzüge und Strafen.** Gibt es nicht, weder ein Feld für einen Abzug der Chairperson noch Faktoren.
13. **Fehlende Werte.**
    - Ein leeres Eingabefeld eines aktiven WR geht als **0** in Median und Mittel ein. Grund: Die Formel `=IF($C9=$C$23,D9,"")` gibt bei leerem D9 den Wert 0 zurück.
    - Das ist eine Eigenheit der Formeln, keine erkennbare Regel. Die bedingte Formatierung markiert leere Felder (Dance 1, `ISBLANK(D9)` auf D9:AC20), das Ausfüllen wird also erwartet.
    - Meist streicht das Toleranzfenster die 0, bei sehr kleinen Gruppen oder großer Toleranz aber nicht unbedingt.
    - Ein WR ohne Gruppenzuordnung (leer oder 0 in Settings!C17:N17) zählt gar nicht.
    - Startplätze ohne Startnummer bleiben leer (Dance 1!D7 `=IF(Settings!C23>0,…,"")`).

### 3.1 Rechenbeispiele (synthetisch, aus den Testvektoren)

Finale, 12 WR (A–F Gruppe A, G–L Gruppe B), T = 1,0:

| Fall | Gruppe A | Gruppe B | k_A | k_B | Tanz |
|---|---|---|---|---|---|
| Rundung ,xxx5 (Dance 2, Paar 1) | 8; 8; 8; 8,25; 5; 10 → m = 8, im Fenster 8; 8; 8; 8,25 → 8,0625 | 9; 9,25; 8; 9,5; 9,75; 9 → m = 9,125, 8 gestrichen | 8,063 | 9,300 | 34,726 |
| Rückfall (Dance 3, Paar 2) | 2; 2; 2; 9; 9; 9 → m = 5,5, keiner im Fenster | 8,75; 8,75; 7,5; 7,75; 8,25; 7,5 → m = 8,0, alle im Fenster | 5,500 | 8,083 | 27,166 |

Viertelfinale, 12 WR (A, C, E, G, I, K Gruppe A), T = 1,0, Grenzfall:

| Fall | Gruppe A | Gruppe B | k_A | k_B | Tanz |
|---|---|---|---|---|---|
| Wert genau auf m − T (Dance 3, Paar 1) | 7; 8; 8; 8; 8,5; 10 → m = 8, 7 zählt, 10 gestrichen | 8,75; 7,75; 9,25; 8,75; 8,25; 7,75 → m = 8,5, alle im Fenster | 7,900 | 8,417 | 32,634 |

## 4 Was die Dateien nicht regeln (offene Fragen)

- **A1 Vorlagenfehler – entschieden:** Das Programm verwendet das Toleranzfenster um den eigenen Median. Ergebnisse können deshalb von der fehlerhaften QF+SF-Datei abweichen; ob der WDSF der Vorlagenfehler bekannt ist, bleibt eine fachliche Rückfrage.
- **A2 Aktualität:** Die Dateien sind von 2021 („AJS3.0“). Unklar ist, ob die WDSF heute noch so rechnet. Die API kennt `onScale3` mit `reduction` (Abzug der Chairperson) und seit 2024 `onScaleSkating`. Die Tabellen kennen weder Abzug noch Faktoren. ShowDance (Rules H.16.1) nutzt CP mit Faktor 1,5 und alle 4 Kriterien je WR; das deckt die Vorlage nicht ab.
- **A3 Toleranz je Runde:** Welche der 7 Toleranzen gilt für welche Runde, Turnierart und WR-Zahl? Und wer legt sie fest?
- **A4 Zuordnung der WR zu den Gruppen:** Wer teilt ein, gilt die Einteilung für die ganze Runde (so die Vorlage) oder je Tanz, und wechselt sie zwischen den Runden?
- **A5 Gleichstand:** Die Vorlage teilt den Platz ohne Entscheidungsregel. Unklar ist, ob es eine Regel gibt (zum Beispiel höhere Summe einer Komponente, Ergebnis im Solotanz) und wie bei Gleichstand an der Grenze zur nächsten Runde verfahren wird.
- **A6 Tanzfolge im Finale:** Die Vorlage hat Solo, Gruppe, Gruppe, Solo, Gruppe. Die Overview 2026 nennt bei AJS Gruppe, Solo, Gruppe, Solo, Gruppe. Die Solotänze sollten daher nicht fest an Position 1 und 4 hängen.
- **A7 Auswahl für die nächste Runde:** Wie viele Paare aus VF/HF nach AJS weiterkommen, regelt die Vorlage nicht, ebenso wenig die Gruppen-/Heateinteilung.
- **A8 Platzierung Ausgeschiedener:** Die Rangliste der AJS-Runde gilt vermutlich als Platz der Ausgeschiedenen. Offen ist, wie geteilte Plätze geschrieben werden (zum Beispiel 13.–14.).
- **A9 Übergang von Skating zu AJS:** Wie schließen die AJS-Plätze an die Skating-Vorrunden an (Plätze unterhalb der AJS-Runde aus Kreuzen)? Und wie ist es bei Turnieren mit nur einem AJS-Finale (World Open: AJS ab Halbfinale)?
- **A10 Fehlende Wertung:** Darf eine Wertung fehlen (Ausfall eines WR während der Runde)? Wenn ja: rechnen mit weniger WR (Median über die vorhandenen) statt mit 0?
- **A11 Veröffentlichung:** Rules E.8.6.3 erlaubt, Platz und Punkte nach jedem Finaltanz zu zeigen, aber keine Einzelwertungen. Offen ist, was Ergebnislisten und Export enthalten dürfen (Einzelwertungen nach Turnierende?).
- **A12 Ten Dance / Formation / ShowDance:** Gilt dieselbe Rechnung? Die Vorlage kennt nur 5 Tänze. Für Formation belegt (2026-12-24): 171 von der WDSF veröffentlichte Vorträge aus WM und EM 2022 bis 2025 ergeben mit derselben Rechnung (Fenster um den eigenen Median, drei Nachkommastellen) alle 684 Kategoriewerte und alle Summen; Kategorien TQ, MM, TS, CP, je Wertungsrichter zwei Werte. Quellen und Annahmen: `wettbewerbsarten/formation.md` Abschnitt 11.

## 5 Testvektoren und Nachrechnung

- **Gespeicherte Beispielwerte: keine.** Ein Abgleich mit Werten, die Excel aus echten Eingaben berechnet hat, ist mit diesen Dateien nicht möglich (verglichene Werte: 0).
- Deshalb drei Prüfschritte mit eigenen Skripten (außerhalb des Projekts, `scratchpad/ajs/skripte/`):
  1. **Formelauswerter:** Ein kleiner Auswerter liest die Zellformeln direkt aus dem XML und rechnet sie mit Excel-Regeln für die vorkommenden Funktionen (`IF`, `AND`, `IFERROR`, `ISBLANK`, `MEDIAN`, `AVERAGE`, `ROUND`, `SUM`, `RANK`, `HLOOKUP`, `SMALL`, `CONCATENATE`).
  2. **Gegenprobe des Auswerters an der leeren Vorlage:** Er reproduziert alle gespeicherten Excel-Ergebnisse der unbefüllten Vorlagen, 9 153 Formelzellen (QF+SF) und 2 237 (Finale), ohne Abweichung. Das prüft nur die Leerfälle (Fehlerwerte, leere Texte, 100000) und ist daher ein schwacher Beleg.
  3. **Regel gegen Vorlage:** Eine unabhängige Umsetzung der Regeln aus Abschnitt 3 (ohne Zellbezüge) wird mit dem Auswerter verglichen. Dazu dienen 7 synthetische Szenarien: VF 12 WR/8 Paare, VF 12 WR/26 Paare, HF 10 WR/6 Paare, VF 8 WR/6 Paare, Finale 12/10/8 WR. Jeweils mit Tanzergebnissen, Summen und Plätzen, dazu Sonderfällen (Ausreißer, Rückfall, Grenzwert, Rundung ,xxx5, fehlende Wertung, Gleichstand).
- **Ergebnis Schritt 3:**
  - Regel einschließlich des Vorlagenfehlers (5a): **448 von 448 Werten gleich, größte Abweichung 0.**
  - Regel ohne Vorlagenfehler: in den 5 Szenarien mit höchstens 6 Paaren gleich (252 Werte, Abweichung 0).
  - In den beiden VF-Szenarien mit 8 bzw. 26 Paaren weichen 8 von 56 bzw. 129 von 182 Werten ab, größte Abweichung 11,102 Punkte. Betroffen sind ausschließlich Startplätze ab 7, ihre Summen und dadurch verschobene Plätze.
- **Grenzen des Belegs:** Auswerter und Referenz nutzen dasselbe Verständnis von Excel (`ROUND` von der Null weg, `MEDIAN`, leere Zelle = 0 in `IF`). Ein Lauf in Excel selbst steht aus. Die Dateien sollten nicht mit Office geöffnet werden; das kann der Nutzer übernehmen, Eingaben stehen im JSON.
- Die Testvektoren liegen als JSON außerhalb des Projekts (`scratchpad/ajs/testvektoren.json`). Je Szenario enthalten sie: Einstellungen, Zuordnung, alle Wertungen, `erwartet_vorlage` (Formeln der Vorlage) und `erwartet_regel` (Regel ohne Fehler), alles in Tausendstel Punkten.

Kurzfassung zweier Szenarien (Summen in Punkten):

Halbfinale, 10 WR (A, C, E, G, I Gruppe A), T = 1,2, Paar 2 mit denselben Wertungen wie Paar 1:

| Paar | Summe | Platz |
|---|---|---|
| Paar 1 | 141,008 | 5 |
| Paar 2 | 141,008 | 5 |
| Paar 3 | 143,328 | 4 |
| Paar 4 | 158,026 | 1 |
| Paar 5 | 156,078 | 2 |
| Paar 6 | 145,676 | 3 |

Finale, 12 WR, T = 1,0 (Tanz 1 und 4 solo, Solo-Startfolge abweichend):

| Paar | Tanz 1 (S) | Tanz 2 | Tanz 3 | Tanz 4 (S) | Tanz 5 | Summe | Platz |
|---|---|---|---|---|---|---|---|
| Paar 1 | 34,108 | 34,726 | 28,800 | 27,959 | 37,500 | 163,093 | 3 |
| Paar 2 | 32,071 | 29,000 | 27,166 | 27,392 | 36,550 | 152,179 | 6 |
| Paar 3 | 35,084 | 35,500 | 37,000 | 36,608 | 26,950 | 171,142 | 1 |
| Paar 4 | 28,638 | 37,476 | 37,516 | 36,038 | 30,466 | 170,134 | 2 |
| Paar 5 | 31,604 | 37,066 | 29,000 | 27,492 | 29,834 | 154,996 | 4 |
| Paar 6 | 29,222 | 29,500 | 36,400 | 28,542 | 31,076 | 154,740 | 5 |

Viertelfinale, 12 WR, 26 Paare, T = 1,0: Auswirkung des Vorlagenfehlers auf die ersten 10 Paare:

| Paar | Summe Vorlage | Summe Regel |
|---|---|---|
| Paar 1–6 | gleich | gleich |
| Paar 7 | 149,084 | 152,860 |
| Paar 8 | 164,876 | 157,500 |
| Paar 9 | 155,124 | 149,592 |
| Paar 10 | 144,592 | 142,242 |

## 6 Vorschlag für den Einbau nach ADR-17

### 6.1 In die Regeldatei (Daten)

- `regeln.verfahren`: neue Kennung `"ajs"` für Runden mit absoluter Wertung. Die Rundenart wählt das Verfahren, zum Beispiel `{vorrunde: "kreuze", zwischenrunde: "ajs", endrunde: "ajs"}`.
- Welche Runden nach AJS laufen, als Tabelle „Turnierart × Rundentyp → Verfahren“. Für WDSF: GrandSlam und Meisterschaften ab VF, World Open und Super Grand Prix ab HF (Overview 2026).
- Neuer Block `regeln.ajs`:
  - `komponenten`: Liste mit Kürzel und Gewicht, Standard `TQ 1, MM 1, PS 1, CP 1`. Gewichte ≠ 1 nur für künftige Fälle (zum Beispiel ShowDance CP 1,5).
  - `gruppen`: Paare von Komponenten, die ein WR im Gruppentanz mit einem Wert abdeckt, Standard `[["TQ","PS"],["MM","CP"]]`. Dazu `werteJeWr` je Tanzart: Gruppe 1, Solo 2.
  - `wertungsrichter`: erlaubte Zahlen `[8,10,12]`, `gruppenGleichGross: true`.
  - `werte`: `min 0`, `max 10`, `schritt 0.25`, `ausgeschlossen [0.25,0.5,0.75]` (oder als ausdrückliche Liste).
  - `toleranzen`: erlaubte Werte `[0.8,1,1.2,1.3,1.5,1.8,2]` und, sobald geklärt, Vorgabe je Runde (Frage A3).
  - `fenster`: `grenzenEinschliessen: true`, `rueckfall: "mittelAlle"`.
  - `rundung`: `{stelle: "komponente", nachkommastellen: 3, art: "halbVonNullWeg"}`.
  - `gleichstand`: `"geteilt"` (Vorlage). Weitere Kennungen erst nach Klärung (A5).
  - `fehlendeWertung`: `"null"` (Vorlage) oder `"weglassen"`, nach Klärung (A10).
- Finalformat als Daten: Liste der Tänze mit `art` (Gruppe/Solo) und `kissAndCry`. Die Solos sind nicht fest Tanz 1 und 4 (A6). Dazu eine eigene Startfolge je Solotanz.

### 6.2 Als Code (Verfahren `"ajs"`)

- Reine Funktion im Kern ohne Fassungsvergleich:
  - Eingabe: Wertungen je (WR, Paar, Tanz, Komponente), WR-Gruppenzuordnung, Tanzart, `regeln.ajs`.
  - Ausgabe: Komponentenwert, Median, gestrichene Werte, Tanzergebnis, Summe, Platz.
- **Ganzzahlig rechnen:**
  - Wertungen in Hundertsteln (0,25 = 25), Median in Halb-Hundertsteln.
  - Mittelwert als Bruch, auf Tausendstel nach „halb von der Null weg“ runden.
  - Summen in Tausendsteln.
  - So sind Gleichstände exakt. Excels Gleitkommavergleich in `RANK` kann rechnerisch gleiche Summen trennen, das wäre zu vermeiden.
- Gestrichene Werte und Rückfall je Komponente protokollieren, für Nachvollziehbarkeit und Ergebnisliste.
- Testvektoren aus `testvektoren.json` als Kerntests übernehmen: `erwartet_regel` als Soll; `erwartet_vorlage` nur, falls A1 anders entschieden wird.

### 6.3 Datenmodell

- Neue Wertungsart neben Kreuz und Platz: `AjsWertung {wr, paar, tanz, komponente, wert}`, wobei `wert` ganzzahlig in Hundertsteln ist. Im Gruppentanz gibt es einen Eintrag je WR mit der Komponentengruppe, im Solotanz zwei.
- Je Runde: AJS ja/nein, Toleranz, WR-Gruppenzuordnung (WR → A/B), Tanzliste mit Art.
- Ergebnis je Paar und Runde: Tanzergebnisse, Summe (Tausendstel), Platz. Dazu je Komponente Median, Fenster und Zahl der gestrichenen Werte.
- Das Veranstaltungsformat (JSON) braucht neue Felder. Eine Versionsanhebung des Formats prüfen.

### 6.4 Erfassung

- **Papier:** Je WR ein Zettel mit allen Tänzen als Spalten. Gruppentanz: ein Feld je Startnummer. Solotanz: zwei Felder (TQ/PS bzw. MM/CP) je Startnummer; Einzelvorträge in Startfolge. Die Erfassung folgt dem Zettel: Tanz für Tanz, dann der nächste WR; jeder Wert ist sofort gespeichert.
  - Erfassung wie in der Vorlage richterweise, nur Werte aus der erlaubten Liste.
  - Leere Felder sperren den Abschluss des Tanzes, statt sie als 0 zu zählen.
  - Doppelerfassung bzw. Vier-Augen-Prüfung wie bei Kreuzen.
- **Digi:** Eingabe mit Schieberegler oder Tastenfeld im 0,25-Raster. Der WR sieht nur seine Komponenten. Absenden erst, wenn alle Paare bewertet sind. Fertigmeldung je Tanz wie bisher.

### 6.5 Wertungsrichterzettel

- Kopf: Runde, Tanz, Tanzart, WR-Kennbuchstabe, zugewiesene Komponenten (zum Beispiel „TQ + PS“).
- Raster der erlaubten Werte als Hinweis. Startnummern in Startfolge, bei Solotänzen in Solo-Startfolge.

### 6.6 Ergebnislisten

- Je Tanz: Tanzergebnis je Paar. Bei Bedarf Komponentenwerte (TQ, MM, PS, CP), mit 3 Nachkommastellen.
- Gesamtliste: Summe und Platz, geteilte Plätze kenntlich.
- Einzelwertungen der WR nur in der Turnierleiter-Ansicht bzw. nach Freigabe (Rules E.8.6.3, Frage A11).
- Anzeige nach jedem Finaltanz (Platz und Punkte) als Option.

### 6.7 Export an die WDSF

- API-Art `onScale3`: je WR und Paar die Felder `tq`, `mm`, `ps`, `cp`; `isGroupDance` kennzeichnet zusammengefasste TQ/PS bzw. MM/CP (`docs/schnittstelle-wdsf.md`, Abschnitt 3).
- `maxDeviation` = gewählte Toleranz. Der berechnete Platz wird mitgesendet.
- `reduction` (Abzug der Chairperson) kennt die Vorlage nicht. Feld vorsehen, Rechnung erst nach Klärung (A2).
- Ob die WDSF nachrechnet und bei Abweichung ablehnt, ist offen (siehe `schnittstelle-wdsf.md`). Daher Rundung und Rückfall exakt wie in Abschnitt 3.

## Entscheidungen des Nutzers

- 2026-12-19, zu Frage A1: Umgesetzt wird die **richtige Regel** (Toleranzprüfung jedes Paares gegen den eigenen Median). Der Fehler der Vorlage für Viertel- und Halbfinale ab Startplatz 7 wird nicht nachgebildet. Die Testvektoren `erwartet_regel` sind maßgeblich; `erwartet_vorlage` dient nur dem Nachweis, wo und wie stark die Vorlage abweicht.

## 7 Umsetzung (gebaut 2026-12-20)

Umgesetzt nach Abschnitt 3 mit der richtigen Regel (Toleranz um den eigenen Median). Testvektoren als Kopie in `tests/daten/ajs/testvektoren.json` (erfunden, gekennzeichnet), geprüft gegen `erwartet_regel` in `tests/tst_ajs.cpp`; `nichtWieVorlageAbPaar7` belegt die Abweichung von der Vorlage.

### 7.1 Fassungen: was Daten sind, was Code braucht

- Der Block `regeln.ajs` der Regeldatei trägt eine **eigene Fassung** (`fassung`) und eine **Verfahrenskennung** (`verfahren`). Vorgabe für 2027 ist AJS 24 (`ajs-skating@1`), AJS 3.0 (`ajs-3`) steht unter `ajsWeitere` und bleibt wählbar. Jede AJS-Runde speichert eine Kopie des Blocks; alte Runden rechnen nach ihrer gespeicherten Fassung weiter.
- **Nur Daten** (neue Fassung ohne Programmänderung): Komponenten (Kürzel, Name, Gewicht in Tausendsteln, Gruppe, Wertstelle im Solotanz), Gruppennamen, Wertebereich und Raster, Toleranzliste und Vorgabe, Geltung (Turnierform × Viertelfinale/Halbfinale/Finale), Startgruppen, Finaltanzfolge (Gruppe/Solo), zulässige WR-Zahlen und gleich große Gruppen, Werte je WR im Gruppen- und Solotanz, Abzug ja/nein (`tanz`/`keiner`).
- **Neuer Code** (neue Kennung, z. B. `ajs-4`, als weiterer Zweig in `src/kern/ajs.cpp`, Eintrag in `ajsVerfahrenUmgesetzt`): andere Streich- oder Mittelungsregel (z. B. getrimmtes Mittel), andere Nachkommastellen oder Rundung, Gleichstandsbruch statt geteilter Plätze, Abzug je Komponente oder je Runde, andere Behandlung fehlender Werte. Der Lader lässt für diese Felder heute nur die Werte von `ajs-3` zu, damit eine Datei nichts verspricht, was der Kern nicht rechnet.
- Unbekannte Kennung: Ladefehler „AJS-Verfahren „x“ ist in diesem Programm nicht umgesetzt … Es wird nicht mit einem anderen Verfahren gerechnet.“; in einer gespeicherten Runde: Runde nicht auswertbar mit derselben Meldung.

### 7.2 Annahmen (änderbar, `src/kern/annahmen.h`, Regeldatei `offen`)

| Nr. | Annahme | Stelle |
|---|---|---|
| AJS-A1 | Toleranz wird aus `geltung[].toleranz` für Turnierform × Rundentyp vorbelegt; Abweichung ist wählbar und wird vermerkt. `festlegung: chairperson` bleibt eine Chairperson-Entscheidung | `ajsToleranzvorgabe`, `stelleRundeAufAjsUm`, Dialog |
| AJS-A2 | Punktgleichheit = geteilter Platz; an der Weiterkommensgrenze kommen alle weiter, nur beim Schnitt ins Finale darf die Chairperson „keines“ wählen | `werteAjs`, `ajsWeiterkommende` |
| AJS-A3 | Finaltanzfolge Gruppe, Solo, Gruppe, Solo, Gruppe als Liste in den Daten. Welche Tänze solo sind, sagt seit 2026-12-29 die Liste der Solotänze (`solofinale.taenze`); im Latein tauschen Samba und Cha-Cha-Cha dafür die Plätze. Je Solotanz eine eigene geloste Startfolge (`wettbewerbsarten/wdsf-solo-synchro.md`) | `finaleTanzfolge`, `belegeAjsFinaltaenzeVor`, `loseSolofolgen` |
| AJS-A4 | Abzug der Chairperson je Paar und Tanz, Vorgabe 0, vom Tanzergebnis abgezogen, auf dem Ausdruck vermerkt. Seit 2027-01-01 überall ausgeblendet, weil kein Regelwerk und keine Zertifizierung ihn kennt; Rechnung, Datei und WDSF-Schnittstelle bleiben | `AjsAbzug`, `ajsVermerke`, Schalter `kAjsAbzugSichtbar` |
| AJS-A5 | Fehlende Wertung zählt nicht als 0; Runde erst auswertbar, wenn alles da ist oder der WR für die Runde als ausgefallen markiert ist (dann über die vorhandenen Werte, mit Vermerk). Fällt er ohne Ersatz aus, gilt das auch für die folgenden Runden; die Gruppen bleiben | `werteAjs`, `nimmWertungsrichterHeraus` |
| AJS-A6 | HTML-Export zeigt nur Platz und Punkte, keine Einzelwertungen | `htmlexport.cpp` |
| AJS-A7 | Tastatureingabe ohne Komma („875“ = 8,75; „9“ = 9,00; „85“ = 8,50) | `ajsWertAusEingabe` |
| AJS-A8 | Rundentyp aus Paarzahl und Runde; zusätzlich 25–28 Paare als Viertelfinale bzw. 13–14 als Halbfinale nach Gleichstand an der Grenze; ohne AJS im Viertelfinale (World Open, Super Grand Prix) auch 15–24 Paare als Halbfinale, wenn nach der Vorgabe das Finale folgt (Fehlermeldung vom 2026-12-31); die erste Runde im Paartanz ist nur bis 12 Paare und nur vor dem Finale ein Halbfinale, sonst eine erste Runde mit Kreuzen (Rules E.8.1.1) | `ajsRundentypImTurnier`, `ajsVorgesehen` |
| AJS-A9 | Im Halbfinale/Viertelfinale Ausgeschiedene werden nach Gesamtpunkten platziert | `gesamtergebnisOhneStichrunden` |
| AJS-A10 | Bericht der Wertungsabweichungen: Hinterlegung ab 0,25, 0,50 und 1,00; keine Vorgabe der WDSF bekannt (`docs/wertungsabweichung.md`) | `AjsAbweichungsschwellen` |

### 7.3 Abweichung beim Testvektor Halbfinale

- Der Vektor enthält eine absichtlich leere Wertung (Paar 121, Tanz 2, WR A); die Vorlage rechnet sie als 0. Nach AJS-A5 ist die Runde dann nicht auswertbar (Test prüft die Meldung). Der Test trägt danach 1,00 nach (liegt wie 0 außerhalb des Fensters, gleiches Ergebnis) und vergleicht mit `erwartet_regel`.

### 7.5 Verbleibende fachliche Fragen

- Ob der WDSF den QF/SF-Vorlagenfehler ab Startplatz 7 kennt und welche Rechnung bei bereits mit der Vorlage berechneten Ergebnissen maßgeblich ist.
- Ob die Chairperson-Festlegung beim Super Grand Prix auch die konkrete Toleranz und die WR-Zahl außerhalb der derzeit zulässigen AJS-Zahlen 8/10/12 bestimmen darf.
- Ob mehrere Rückzüge bzw. Disqualifikationen auf dem letzten Platz geteilt werden oder eine andere Rangdarstellung verlangt ist; der Code teilt den letzten Platz.
- Wie „letzter im Tanz“ bei einem unterbrochenen AJS-Solo (HB 1.9) in Punkten auszudrücken ist; ein AJS-Tanzplatz wird nicht separat geführt.
- Ob die AJS-Tanzfolge und die Rechenregeln als „AJS 3.0“ offiziell versioniert sind. Die Unterlagen nennen nur die Version 3.0 des Chairperson-Handbooks; die Kennung 3.0 der Rechentabellen ist nicht als WDSF-Fassung belegt.

### 7.4 Digitale Wertung (gebaut)

Siehe `docs/digitale-wertung.md`, Abschnitt „AJS auf dem Gerät“.

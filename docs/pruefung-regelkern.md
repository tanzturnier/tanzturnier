# Unabhängige Prüfung des Regelkerns (Auswertung)

Stand: 2026-12-19. Prüfer: unabhängiger Helfer, keine Änderung an `src/**` oder `tests/**`.
Ziel: Fehler in der Auswertung finden, bevor ein echtes DTV-Turnier damit gewertet wird.

Maßstab (selbst gelesen, nicht aus `docs/regelwerk-quellen.md` übernommen):
- TSO Anhang 2 „Majoritäts- und Skatingsystem“, Regeln 5–11 mit Beispielen C, K, L, M, N, P: https://tso.turnierprotokoll.de/tso_anh2.htm
- TSO Teil F Teil I 6.5.4, 6.7.4, 6.7.5, 6.8.1–6.8.4: https://tso.turnierprotokoll.de/tso_f.htm

Geprüfter Code-Stand: Arbeitsverzeichnis am 2026-12-19 (nicht committet, andere Helfer bauen parallel um).
Dateien: `src/kern/skating.cpp`, `vorrunde.cpp`, `gesamtergebnis.cpp`, `sonderfaelle.cpp` (Ausfall/Lift),
`rundenablauf.cpp`/`qualifikation.cpp` (nur Stichproben), `auswertung.cpp` (nur Endrunden-Aufbereitung).

## Ergebnis in einem Satz

In der Skating-Auswertung (Regeln 5–11) wurde **keine Abweichung** von der TSO gefunden. 50 000 Zufalls-Endrunden
und die Zahlenbeispiele C, K, L4, M, N und P stimmen überein. Gefunden wurden außerdem:
- zwei Auslegungsfragen bei Sonderfällen; eine davon kann einen Endrundenplatz 1 leer lassen (A1)
- eine Blockade der Endrunde bei Lift zusammen mit einem Ausfall (R3)
- ein Absturz bei inkonsistenter Eingabe (R1)
- eine Falle in einem ungenutzten Feld (R2)

## Funde nach Schwere

### Falsches Ergebnis
- Keine.

### Fragwürdige Auslegung (fachlich entscheiden, kein Rechenfehler)

**A1. Disqualifikation in der Endrunde mit „bleibt Letzter“: Die Plätze der übrigen bleiben stehen, dadurch entstehen Lücken, im Extremfall gibt es keinen 1. Platz.**
- Datei/Funktion: `src/kern/gesamtergebnis.cpp`, `setzeGesamtergebnis`, Z. 76–111. Das D-Paar (`mitDq`) geht in `plaetzeAusEndrunde` ein und wird danach nur ausgeblendet.
- Kleinstes Beispiel: Endrunde 101, 102, 103, 104 mit Endplätzen 2 / 1 / 3 / 4; der Sieger 102 wird disqualifiziert (`endrundeOhneAufruecken = true`, Vorgabe aus `annahmen()`).
- Geliefert: **101 → 2., 103 → 3., 104 → 4., 102 → ohne Platz (D)**. Es gibt also keinen 1. Platz.
- Zweite Ausprägung: Endplätze 2,5 / 1 / 2,5 / 4, Disqualifikation von 103. Geliefert: 101 → **2.–3.**, also ein geteilter Platz mit einem Paar ohne Platz.
- Begründung: Annahme F4 in `annahmen.h` sagt „Plätze der übrigen bleiben wie gerechnet (kein Aufrücken)“; das Verhalten entspricht dem wörtlich. TSO C 19.1 sagt dagegen, das Paar werde behandelt, als hätte es nicht teilgenommen. So rechnet das Programm, wenn der Schalter aus ist: 101 → 1., 103 → 2., 104 → 3.
- Vorschlag: dem Nutzer genau dieses Beispiel vorlegen. Wahrscheinlich war mit „bleibt Letzter“ gemeint: das D-Paar steht unten, und für die übrigen wird *keine Neuauswertung der Wertungen* gemacht. Ein Aufrücken in der Platzliste wäre damit vereinbar.

**A2. Zwei Ausfälle im selben Endrundentanz: Tanzplatz 5,5 statt 6.**
- Datei/Funktion: `src/kern/sonderfaelle.cpp`, `trageAusfallInEndrundeEin` (Z. 38–48), danach `werteTanz`.
- Beispiel: 6 Paare, 5 WR, Paare 5 und 6 fallen in Tanz 1 aus. Die übrigen vier bekommen die Plätze 1–4 je WR, die beiden Ausgefallenen von allen WR die 6.
- Geliefert: Tanzplätze 1, 2, 3, 4, **5,5, 5,5** (geteilter Platz 5.–6.). `pruefeEndrundeMitAusfaellen` meldet nichts.
- Begründung: F I 6.7.5 regelt nur die *Wertung* (schlechteste = 6), das Skating macht daraus zwangsläufig 5,5. Wenn „beide letzter Platz“ (Nutzerentscheidung F3) als *Tanzplatz 6* gemeint war, weicht das Programm ab. In die Summe nach Regel 9 geht 5,5 ein.
- Vorschlag: mit dem Nutzer bestätigen, dass 5,5 gewollt ist (aus meiner Sicht die TSO-treuere Lesart).

### Nur Robustheit

**R3. Lift und Ausfall im selben Endrundentanz (oder zwei Lifts eines WR im selben Tanz) machen die Endrunde „nicht auswertbar“.**
- Datei/Funktion: `src/kern/auswertung.cpp`, `werteEndrundeImTurnier`, Z. 61–69: Lift wird zur Wertung n. Danach prüft `src/kern/sonderfaelle.cpp`, `pruefeEndrundeMitAusfaellen`: Die nicht ausgefallenen Paare müssen genau die Plätze 1..(n − Ausfälle) haben.
- Beispiel 1: 5 Paare, 3 WR. Paar 5 fällt aus (alle WR geben 5). WR 1 erkennt bei Paar 1 einen Lift (→ 5) und gibt den Paaren 2–4 die Plätze 1–3.
  - Geliefert: Fehler „Platz 5 außerhalb 1..4“ und „Platz 4 fehlt“.
  - Folge: `auswertbar = false`, es gibt kein Ergebnis.
- Beispiel 2: zwei Lifts bei einem WR in einem Tanz (4 Paare: WR 1 gibt `4, 4, 1, 2`).
  - Geliefert: Fehler „Platz 3 fehlt“ und „Platz 4 doppelt“.
- Begründung: F I 6.7.2 und 6.7.5 geben in beiden Fällen jedem Betroffenen „die schlechteste Wertung“. Eine doppelte schlechteste Wertung ist also regelkonform (wie beim doppelten Ausfall, Annahme F3).
- Kein falsches Ergebnis, aber eine Endrunde, die sich am Turniertag nicht auswerten lässt. Selten, aber dann ohne Ausweg.
- Vorschlag: Lift-Felder in der Prüfung wie Ausfall-Felder behandeln (je WR: schlechteste Wertung erlaubt, die übrigen Paare 1..m lückenlos).

**R1. Absturz (Speicherzugriffsfehler), wenn ein späterer Tanz weniger Paarzeilen hat als der erste.**
- Datei/Funktion: `src/kern/skating.cpp`, `werteSumme`, Z. 110 (`n` aus `tanzplaetze.front()`) und Z. 114 (`tanzplaetze[t][s]` ohne Größenprüfung).
- Kleinstes Beispiel: `werteEndrunde({ {{1,1,1},{2,2,2}}, {} })` → SEGV (mit AddressSanitizer nachgewiesen).
- Erreichbar über `werteEndrundeImTurnier` (`auswertung.cpp` Z. 85–110), wenn `r.wertungen` je Tanz verschieden viele Zeilen hat: `pruefeEndrundeMitAusfaellen` prüft jeden Tanz mit *dessen eigener* Zeilenzahl und lässt das durch. Ob das Modell solche Daten erzeugen kann (z. B. Import, Paar nachträglich hinzugefügt), habe ich nicht geprüft.
- Vorschlag: in `werteSumme`/`werteEndrunde` gleiche Paarzahl je Tanz verlangen, sonst leeres Ergebnis plus Fehlermeldung; in `werteEndrundeImTurnier` Zeilenzahl je Tanz gegen `r.startnummern.size()` prüfen.

**R2. `Vorrundenergebnis::vorschlag` widerspricht 6.5.4.3.**
- Datei/Funktion: `src/kern/vorrunde.cpp`, Z. 35–38.
- Beispiel: Kreuzsummen 12, 11, 10, 9, 8, 7, 7, 7, 4, … und Teiler 6 → mögliche Schnitte 5 und 8 → `vorschlag = 5` (der nähere Wert). Nach F I 6.5.4.3 kommen bei Platzgleichheit am Teiler aber *alle* Gleichplatzierten weiter, also 8 oder mehr, nie weniger.
- Ausgeführt: `vorschlag = 5`, mögliche Schnitte 1–5 und 8–12.
- Heute folgenlos:
  - `rundenablauf.cpp` Z. 91 nutzt das Feld bewusst nicht; `bestimmeNaechsteRunde` liefert 8.
  - `qualifikation.cpp` Z. 225–235 und `ablauf.cpp` Z. 381 benutzen ein eigenes Feld `Schnittanalyse::vorschlag`.
  - In `src/` liest niemand sonst `Vorrundenergebnis::vorschlag` (geprüft mit grep); nur `tests/tst_vorrunde.cpp` prüft es.
- Vorschlag: Feld entfernen oder auf „kleinster möglicher Schnitt ≥ Teiler“ ändern, damit es niemand später in der Oberfläche anzeigt.

### Ohne Befund geprüft (Code-Durchsicht)
- Gleitkomma: Halbe Plätze sind Mittelwerte aufeinanderfolgender ganzer Zahlen, Summen davon sind in `double` exakt. Die Vergleiche mit `==` (Summen in Regel 9, `plaetzeAusEndrunde`) sind deshalb sicher. Halbe Plätze zählen in Regel 10 korrekt erst beim nächsten ganzen Platz (`<= platz`, wie Beispiel D2: 2½ zählt als „3. und besser“).
- Sortierstabilität: Überall `stable_sort` plus ausdrückliche Gruppenbildung über gleiche Werte. Die Reihenfolge innerhalb von Gleichständen beeinflusst keine Platzzahl, nur die Anzeige (dort nach Startnummer).
- Index Startnummer/Position: In `skating.*` nur Positionen. In `auswertung.cpp` wird über `indexVon`/`r.startnummern` übersetzt; dabei keine Verwechslung gefunden.
- Mehrheit: `wr / 2 + 1` ist für gerade und ungerade WR-Zahlen die absolute Mehrheit (4 WR → 3). Regel 11: `(Tänze × WR) / 2 + 1`, z. B. 25 Wertungen → 13 (wie Beispiel M).
- Leere Runden, ein Paar, fehlende Wertung (0): kein Absturz, sinnvolle Ausgabe (siehe Anhang B7). Ausnahme: R1.
- Ein einzelner Lift in der Endrunde (ohne weiteren Ausfall/Lift im Tanz): Er wird zur schlechtesten Wertung n, die Prüfung meldet nichts. Ausgeführt; die Ausnahmen stehen unter R3.

## Geprüfte Regeln, Fundstellen, Umfang

| Regel | Fundstelle | Prüfung | Fälle | Abweichungen |
|---|---|---|---|---|
| Platz in einem Tanz, Mehrheit, mehrere Mehrheiten, gleiche Mehrheit → Summe → nächste Spalte, Teilung | Anh. 2 Regeln 5–8 (Bsp. C) | eigener Referenzrechner (Python, Brüche, Platz-für-Platz) gegen `werteTanz` | Bsp. C + 181 360 Einzeltänze (2–8 Paare; 3, 4, 5, 6, 7, 9 WR), davon 12 251 mit geteiltem Platz | 0 |
| Summe der Tanzplätze | Regel 9 | ebenso, gegen `werteEndrunde` | 50 000 Endrunden (1–10 Tänze) | 0 |
| Gleichstand: Anzahl und Summe der Plätze „p. und besser“, Platz für Platz | Regel 10 a–e (Bsp. K, L4, D2) | Referenzrechner + Bsp. K/L4 direkt auf `werteSumme` | 14 653 Endrunden mit Regel-10-Entscheidung | 0 |
| Alle Wertungen aller Tänze als ein Tanz, Rückkehr zu Regel 10, Teilung | Regel 11 a–d (Bsp. M, N, P) | Referenzrechner + Originalwertungen M, N, P | 7 453 Endrunden mit Regel 11, 868 mit geteiltem Endplatz | 0 |
| Kreuzsummen, mögliche Schnitte | F I 6.8.1, 6.5.4.3 | Handfälle | 3 | 0 (R2 betrifft nur ein ungenutztes Feld) |
| Wer kommt weiter (Gleichstand am Teiler, Endrunde mit 7) | F I 6.5.4.3/6.5.4.4 | Handfälle, nur auf Plausibilität | 6 | keine offensichtliche |
| Platzbereiche Ausgeschiedener über mehrere Runden, Disqualifikation | F I 6.8.1, C 19.1, Annahme F4 | Handfälle | 4 | A1 (Auslegung) |
| Ausfall in der Endrunde | F I 6.7.5, Annahme F3 | Handfall | 1 | A2 (Auslegung) |
| Lift in der Endrunde | F I 6.7.2 | Handfälle | 3 | R3 (Blockade) |

Zufallserzeugung, insgesamt 50 000 Endrunden mit festen Zufallssamen (wiederholbar):
- 30 000 Endrunden mit gleichverteilten Zufallspermutationen je WR
- 20 000 „gleichstandslastige“ Endrunden: Jeder WR-Zettel entsteht aus einer gemeinsamen Grundreihenfolge mit 0–2 Nachbartauschen

Die Kennzahlen in der Tabelle (Einzeltänze, geteilte Plätze, Regel-10-/Regel-11-Fälle) stammen aus der Serie mit 40 000 Endrunden (20 000 gleichverteilt, 20 000 gleichstandslastig). Die ersten 10 000 Endrunden sind nicht mitgezählt; auch dort gab es 0 Abweichungen.

### Wie stark ist der Beleg?
- **Regeln 5–8: stark.** Der Referenzrechner ist anders aufgebaut (Platz für Platz mit Weitersuchen in derselben Spalte nach Beispiel C, Brucharithmetik) und stimmt in rund 181 000 Tänzen mit dem Projekt überein. Beide treffen Beispiel C, an dem die verbreitete Fehllesart „springe zur Spalte des zu vergebenden Platzes“ scheitern würde.
- **Regeln 9–11: stark.** Ein Punkt der Auslegung entscheidet hier über Plätze; er ist durch den Originaltext belegt.
  - Mein erster Referenzrechner las Regel 10c/11d anders: Nach einem Regel-11-Entscheid sollte der Verlierer erneut nach Regel 10 mit den Paaren verglichen werden, die vorher nach Regel 10 schlechter waren.
  - Mit dieser Lesart wichen in 120 von 10 000 Zufalls-Endrunden (1,2 %) Plätze ab.
  - Kleinstes Beispiel: 3 Paare, 2 Tänze, Tanzplätze A 1/3, B 2/2, C 3/1, alle Summe 4.
    - Regel 10 um Platz 1: A und C haben je einen Tanzsieg, B keinen.
    - Regel 11 entscheidet für A.
    - Projekt: C → 2., B → 3. Die verworfene Lesart: B → 2. (zwei „2. und bessere“ gegen einen).
  - Der Originaltext von Beispiel N (selbst aus dem Seitenquelltext gelesen) entscheidet das ausdrücklich: 36 und 46 sind nach Regel 10 gleich, 56 ist schlechter, und 56 wird „jetzt sofort auf den 4. Platz gesetzt unter der Regel 10“. Erst danach entscheidet Regel 11 zwischen 36 und 46. Damit liegt 46 vor 56, obwohl 56 mehr „3. und bessere“ hat.
  - Das Projekt setzt das so um (`skating.cpp` Z. 177–193): Wer nach Regel 10 zur besten Gruppe gehört, bleibt vor den schlechteren. Regel 11 und die Rückkehr zu Regel 10 (11d) laufen nur innerhalb dieser Gruppe.
  - Mein korrigierter Rechner folgt Beispiel N. Für diesen Teil ist er deshalb an dieselbe Textstelle gebunden wie das Projekt; die Rechnung selbst ist eigenständig.
- Nicht verwendet: Beispiele L1–L3 (dort fehlen die Einzelwertungen für Regel 11). In L3 steht bei Paar 53 die Summe 22, die Einzelplätze ergeben aber 23 (Druckfehler der TSO-Seite, ohne Einfluss).

### Gegenrechnung mit einem fremden Programm (2026-12-26)
Die Endrundenrechnung von Hanno Fellmann (https://github.com/fellmann/tanzen, Stand 02961d3, MIT-Lizenz) ist unabhängig von diesem Projekt entstanden. Verglichen wurden 150 000 Zufalls-Endrunden (2–8 Paare, 3–11 Wertungsrichter, 1–5 Tänze), davon rund 112 000 verschiedene, 15 700 mit Regel 10 und 15 700 mit Regel 11 als höchster Regel.
- Einzeltänze: keine Abweichung. Endplätze: 3 Abweichungen, alle derselbe Fall. Drei oder mehr Paare gehen in Regel 11, ein weiteres mit gleicher Summe war nach Regel 10 schon schlechter. Das fremde Programm vergleicht dieses Paar für den nächsten Platz wieder mit, dieses Projekt nicht.
- Das Lehrbuch von M. Williams (Version 8, August 2024, S. 105, Schritt 9) schreibt ausdrücklich vor, kein anderes Paar dazuzunehmen; ebenso Beispiel N der TSO. Das Projekt rechnet richtig.
- Mit dieser einen Korrektur in einer Kopie des fremden Programms: 360 000 Endrunden (264 000 verschiedene), keine Abweichung.
- Nachgerechnet mit dem korrigierten Stand 5a6f7e2 vom 2026-12-26 (Regel 10/11 dort geändert): 200 000 Endrunden (148 000 verschiedene), keine Abweichung, weder bei Einzeltänzen noch bei Endplätzen.
- Fest im Test: 400 dieser Endrunden und der abweichende Fall (`tst_skatingbuch`). Die TSO-Beispiele aus jenem Projekt waren schon in `tst_skating` enthalten.

## Offene Zweifel an der Regelauslegung
1. **Regel 11, Startspalte.**
   - Projekt und Referenz beginnen bei der Spalte des umstrittenen Platzes.
   - Der Wortlaut 11b/11c stützt das („über alle Tänze eine Majorität an ‚2. und besseren‘“; für andere Plätze „auf entsprechende Weise“). Beispiel M rechnet den Gleichstand um Platz 5 ebenfalls über „5. und bessere“.
   - Ein Start bei Spalte 1 würde abweichen, sobald ein beteiligtes Paar schon in einer Spalte vor dem umstrittenen Platz die Mehrheit hat.
   - Beispiel M entscheidet diese Frage nicht zwingend: 65 und 75 haben auch in Spalte 4 keine Mehrheit (11 bzw. 12 von 25).
   - Ich halte die Umsetzung für richtig, gestützt auf den Wortlaut 11b/11c.
2. **Regel 11d bei teilweiser Trennung durch Regel 10** („A und B nach Regel 10 gleich, C schlechter“): Durch den Wortlaut von Beispiel N geklärt (siehe oben); so ist es umgesetzt.
3. **A1 und A2** (siehe oben): mit dem Nutzer bestätigen.
4. **Regel 11a** nennt auf der TSO-Seite noch „11“ als Mehrheit für vier Tänze (Rest einer alten Fassung). Das Projekt rechnet die Mehrheit allgemein aus, was ich für richtig halte.

## Nicht geprüft
- Nicht gelesen: `tests/` (bis auf eine grep-Suche), `rundenablauf.cpp`, `qualifikation.cpp` und der größte Teil von `sonderfaelle.cpp` (gelesen nur die Ausfall-Funktionen). Das Projekt-CMake habe ich nicht benutzt; die Treiber sind direkt mit clang++ gegen die Kernquellen gebaut, teils mit AddressSanitizer/UBSan.
- `qualifikation.cpp`/`rundenablauf.cpp` nur mit 6 Stichproben (Anhang B6) auf Plausibilität, nicht gegen den vollständigen Wortlaut von 6.5.4.4 (Sonderfälle „kann/muss“, Hälfte-Regel 6.5.4.1, Zahl der Zwischenrunden).
- Stichrunde (`werteStichrunde`, `pruefeStichrunde`) nur durch Code-Durchsicht.
- Kombination (F I 6.8.3), Aufstieg, Auslosung, Stammdaten, Speichern/Laden, ESV-/WDSF-Export, Oberfläche, Druck.
- Ob das Datenmodell inkonsistente Wertungstabellen (R1) tatsächlich erzeugen kann.
- Skating-Code nach dem Prüfzeitpunkt: Wird `skating.cpp` weiter umgebaut, sollten die Fälle aus Anhang A/B als Tests nachgezogen werden.

---

## Anhang A: TSO-Beispiele als Testfälle (Eingabe und erwartetes Ergebnis)

Notation: je Paar die Wertungen der WR A–E, Tänze durch `|` getrennt (LW | TG | WW | SF | QS).

**A1 – Beispiel C (ein Tanz, Regel 7a; zugleich Test für „Spalte 3 vor Spalte 4“)**

| Paar | A B C D E | erwarteter Platz |
|---|---|---|
| 13 | 1 1 1 5 5 | 1 |
| 23 | 2 2 5 1 4 | 2 |
| 33 | 5 5 2 2 2 | 3 |
| 43 | 3 3 4 6 1 | 4 |
| 53 | 4 4 3 3 3 | 5 |
| 63 | 6 6 6 4 6 | 6 |

**A2 – Beispiel M (Regel 11 um Platz 1 und um Platz 5)**
```
25: 1 1 2 5 3 | 1 2 2 3 4 | 1 1 2 2 3 | 2 2 5 1 5 | 2 6 2 6 1
35: 2 2 5 2 5 | 5 3 1 2 2 | 3 2 1 1 2 | 1 1 2 5 2 | 1 5 1 5 2
45: 4 5 3 1 1 | 3 1 3 1 3 | 5 3 3 6 1 | 5 6 3 2 3 | 3 2 4 2 4
55: 3 3 6 3 6 | 4 4 4 4 1 | 2 6 6 3 4 | 3 3 1 3 6 | 5 1 5 1 3
65: 6 6 1 4 4 | 2 5 5 5 5 | 4 4 5 5 6 | 6 4 6 6 4 | 4 4 6 3 6
75: 5 4 4 6 2 | 6 6 6 6 6 | 6 5 4 4 5 | 4 5 4 4 1 | 6 3 3 4 5
```
Erwartete Tanzplätze: 25: 1 1 1½ 2 2 (7½) · 35: 2 2 1½ 1 1 (7½) · 45: 3 3 3 4 4 (17) · 55: 4 4 4 3 3 (18) · 65: 5 5 5½ 6 6 (27½) · 75: 6 6 5½ 5 5 (27½).
Erwartete Endplätze: 35 → 1, 25 → 2 (Regel 11), 45 → 3, 55 → 4, 75 → 5, 65 → 6 (Regel 11).

**A3 – Beispiel N (Regel 11 um Platz 2; der Verlierer bleibt vor dem nach Regel 10 schlechteren Paar)**
```
26: 1 1 2 5 3 | 1 2 2 3 4 | 1 1 1 1 1 | 1 1 2 5 2 | 1 5 1 5 2
36: 2 2 5 2 5 | 5 3 1 2 2 | 2 3 4 5 6 | 5 6 3 2 3 | 3 2 4 2 4
46: 3 3 6 3 6 | 4 4 4 4 1 | 3 4 5 6 2 | 2 2 5 1 5 | 2 6 2 6 1
56: 4 5 3 1 1 | 3 1 3 1 3 | 4 5 6 2 3 | 3 3 1 3 6 | 5 1 5 1 3
66: 6 6 1 4 4 | 2 5 5 5 5 | 5 2 2 3 4 | 4 5 4 4 1 | 6 3 3 4 5
76: 5 4 4 6 2 | 6 6 6 6 6 | 6 6 3 4 5 | 6 4 6 6 4 | 4 4 6 3 6
```
Erwartete Tanzplätze: 26: 1 1 1 1 1 · 36: 2 2 4 4 4 · 46: 4 4 4 2 2 · 56: 3 3 4 3 3 · 66: 5 5 2 5 5 · 76: 6 6 6 6 6 (im WW teilen sich 36/46/56 den Platz 3.–5. = 4).
Erwartete Endplätze: 26 → 1, 36 → 2, 46 → 3, 56 → 4, 66 → 5, 76 → 6.

**A4 – Beispiel P (Regel 11 unter drei Paaren, dann Regel 10 für den nächsten Platz)**
```
27: 2 2 5 2 5 | 1 2 2 3 4 | 1 1 1 1 1 | 3 3 1 3 6 | 2 6 2 6 1
37: 3 3 6 3 6 | 3 1 3 1 3 | 2 3 4 5 6 | 1 1 2 5 2 | 4 4 6 3 6
47: 4 5 3 1 1 | 2 5 5 5 5 | 3 4 5 6 2 | 4 5 4 4 1 | 1 5 1 5 2
57: 1 1 2 5 3 | 4 4 4 4 1 | 4 5 6 2 3 | 5 6 3 2 3 | 6 3 3 4 5
67: 6 6 1 4 4 | 6 6 6 6 6 | 5 2 2 3 4 | 2 2 5 1 5 | 5 1 5 1 4
77: 5 4 4 6 2 | 5 3 1 2 2 | 6 6 3 4 5 | 6 4 6 6 4 | 3 2 4 2 3
```
Erwartete Tanzplätze: 27: 2 1 1 3 2 · 37: 4 3 4 1 6 · 47: 3 5 4 5 1 · 57: 1 4 4 4 5 · 67: 5 6 2 2 4 · 77: 6 2 6 6 3.
Erwartete Endplätze: 27 → 1, 37 → 2 (Regel 11), 47 → 3 (Regel 10), 57 → 4, 67 → 5, 77 → 6.

**A5 – Beispiel K (nur Platztabelle, Regel 10c; Eingabe für `werteSumme`)**
Tanzplätze [Tanz][Paar 20, 30, 40, 50, 60, 70]: `{2,1,6,4,5,3}, {1,2,6,4,3,5}, {5,2,1,4,3,6}, {3,6,1,4,2,5}, {2,6,3,1,4,5}`
Erwartet: 20 → 1, 30 → 2, 40 → 3, 50 → 4, 60 → 5, 70 → 6 (30–60 alle Summe 17, Regel 10).

**A6 – Beispiel L4 (halber Platz in der Summe; ohne Einzelwertungen)**
Tanzplätze [Tanz][Paar 24, 34, 44, 54, 64, 74]: `{1,3,4,6,2,5}, {1,4,3,2,5,6}, {1,3,4,5,6,2}, {1,5,3,6,2,4}, {1,3,4,2,5.5,5.5}`
Erwartet: 24 → 1, 64 → 4 (20½), 54 → 5 (21), 74 → 6 (22½). 34/44 (je 18) bleiben ohne Wertungen nach Regel 10 gleich und erhalten 2,5 (in der TSO entscheidet Regel 11).

## Anhang B: Eigene Handfälle

**B1 – Halbe Plätze in Regel 10** (`werteSumme`, Paare A, B, C, D, zwei Tänze)
Tanzplätze: Tanz 1 `{1.5, 3, 1.5, 4}`, Tanz 2 `{3.5, 2, 3.5, 1}`, alle Summen 5.
Erwartet: D → 1 (einziger Tanzsieg, Regel 10). Um Platz 2: A und C haben je einen Platz 1½ (zählt als „2. und besser“), B hat eine 2; A/C haben die kleinere Summe 1½ < 2. A/C sind nach Regel 10 nicht zu trennen und ohne Wertungen geteilt: A → 2,5, C → 2,5. B → 4.

**B2 – Kreuzrunde** (3 WR, 2 Tänze, 6 Paare; 1 = Kreuz)
```
Tanz 1: P1 1 1 1 | P2 1 1 0 | P3 1 0 1 | P4 0 1 1 | P5 0 0 0 | P6 0 0 0
Tanz 2: P1 1 1 1 | P2 1 1 1 | P3 0 1 0 | P4 1 0 0 | P5 0 0 1 | P6 0 0 0
```
Erwartet: Kreuzsummen 6, 5, 3, 3, 1, 0. Mögliche Schnitte 1, 2, 4, 5, 6. Bei Teiler 3 kommen nach 6.5.4.3 die 4 weiter.

**B3 – Gesamtergebnis über drei Runden**
- Vorrunde 101–108, Kreuze 9, 9, 8, 8, 8, 7, 3, 3
- Zwischenrunde 101–106, Kreuze 6, 6, 5, 5, 2, 2
- Endrunde 101–104, Endplätze 2,5 / 1 / 2,5 / 4

Erwartet: 102 → 1., 101 und 103 → 2.–3., 104 → 4., 105 und 106 → 5.–6., 107 und 108 → 7.–8.
- Mit Disqualifikation von 105 (letzte Runde ZR): 106 → 5., 105 → D am Ende der ZR-Plätze, 107 und 108 → 6.–7.
- Mit Disqualifikation von 103 und Aufrücken: 102 → 1., 101 → 2., 104 → 3., 105/106 → 4.–5., 107/108 → 6.–7.
- Mit Disqualifikation von 103 und „bleibt Letzter“: siehe Fund A1.

**B4 – Zwei Ausfälle im selben Endrundentanz**: siehe Fund A2. Wertungen der übrigen Paare (5 WR):
P1 `1 1 2 1 1`, P2 `2 2 1 2 2`, P3 `3 3 3 4 3`, P4 `4 4 4 3 4`, P5 und P6 ausgefallen ab Tanz 1 → je `6 6 6 6 6`.
Erwartet (geliefert): 1, 2, 3, 4, 5,5, 5,5.

**B5 – Absturz**: `werteEndrunde({ {{1,1,1},{2,2,2}}, {} })` muss sauber abgelehnt werden statt abzustürzen (Fund R1).

**B6 – Wer kommt weiter** (Kreuzsummen, Teiler, Lage → Ergebnis von `bestimmeNaechsteRunde`)
- a: 12 Paare Vorrunde, `12 11 10 9 8 7 7 5 4 3 2 1`, Teiler 6 → Endrunde mit 7
- b: dasselbe nach 1. Zwischenrunde → Endrunde mit 7
- c: nach 1. ZR, `12 11 10 9 8 7 7 7 4 3 2 1` → 8 weiter, Entscheidung Turnierleitung
- d: 24 Paare Vorrunde, Gleichstand auf 12/13, Teiler 12 → Zwischenrunde mit 13
- e: 8 Paare ohne Gleichstand, Teiler 6 → Endrunde mit 6
- f: nach 2. ZR, `12 11 10 9 7 7 7 7 4 3 2 1` → Endrunde mit 4 (Projektlesart „größtmögliche Endrunde bis 6“; gegen den vollen Wortlaut von 6.5.4.4 nicht geprüft)

**B8 – Regel 10/11 mit teilweiser Trennung (Beispiel-N-Lesart)**
3 Paare, 6 WR, 2 Tänze, Wertungen je Paar (WR 1–6):
```
Tanz 1: A 1 1 1 2 1 3 | B 2 3 2 1 3 2 | C 3 2 3 3 2 1
Tanz 2: A 1 3 3 1 1 3 | B 2 2 1 3 3 2 | C 3 1 2 2 2 1
```
Erwartet: Tanzplätze A 1/3, B 2/2, C 3/1, alle Summe 4. Endplätze: A → 1 (Regel 11 gegen C), C → 2, B → 3 (B war nach Regel 10 um Platz 1 schlechter und steht deshalb hinter A und C).

**B9 – Disqualifikation des Siegers mit „bleibt Letzter“**: Endplätze 101–104 = 2 / 1 / 3 / 4, 102 disqualifiziert. Heute geliefert: 101 → 2., 103 → 3., 104 → 4., 102 → D (kein 1. Platz, Fund A1). Das erwartete Ergebnis hängt von der Klärung mit dem Nutzer ab.

**B10 – Lift-Prüfung** (`pruefeEndrundeMitAusfaellen`, Wertungen [Paar][WR] eines Tanzes):
- ein Lift, kein Ausfall: `{4,1,1},{1,2,2},{2,3,3},{3,4,4}` → keine Hinweise (in Ordnung)
- Lift plus Ausfall (Paar 5 ausgefallen): `{5,1,1},{1,2,2},{2,3,3},{3,4,4},{5,5,5}` → heute zwei Fehler; sollte gültig sein (Fund R3)
- zwei Lifts bei WR 1: `{4,1,1},{4,2,2},{1,3,3},{2,4,4}` → heute zwei Fehler; sollte gültig sein, wenn die Lift-Felder bekannt sind (Fund R3)

**B7 – Robustheit ohne Befund**
- ein Paar → Tanz- und Endplatz 1
- keine Tänze → leeres Ergebnis
- Wertung 0 (fehlend) bei 3 WR, `{1,0,1}` / `{2,0,2}` → Plätze 1 und 2
- ungleich lange Zettelzeilen → kein Absturz

## Anhang C: Referenzrechner (zum Nachvollziehen der Zufallstests)

Python, Brüche statt Gleitkomma. `endergebnis(wertungen[tanz][paar][wr])` liefert (Tanzplätze, Endplätze).
Für den Zufallsvergleich: Zufallspermutationen 1..n je WR und Tanz, n ∈ 2..8, WR ∈ {3, 4, 5, 6, 7, 9}, Tänze ∈ {1..5, 10}; Projekt über einen kleinen Treiber um `tz::werteEndrunde` aufrufen und beide Ergebnisse exakt vergleichen.

```python
from fractions import Fraction as F

def anzahl_summe(marks, spalte):
    sel = [m for m in marks if m <= spalte]
    return len(sel), sum(sel)

def bester_ab(marks_of, kandidaten, spalte, maxspalte):
    # Regel 6/7: groessere Mehrheit, dann kleinere Summe, dann naechste Spalte (7b), sonst geteilt (7c)
    gruppe, s = list(kandidaten), spalte
    while len(gruppe) > 1 and s <= maxspalte:
        werte = {c: anzahl_summe(marks_of[c], s) for c in gruppe}
        maxa = max(a for a, _ in werte.values())
        gruppe = [c for c in gruppe if werte[c][0] == maxa]
        mins = min(werte[c][1] for c in gruppe)
        gruppe = [c for c in gruppe if werte[c][1] == mins]
        s += 1
    return gruppe

def platziere(marks_of, paare, erster_platz, maxspalte, mehrheit, nur_erster=False):
    # Regeln 5-8 Platz fuer Platz; nach einer Vergabe in DERSELBEN Spalte weitersuchen (Beispiel C)
    offen, platz, spalte, erg = list(paare), erster_platz, erster_platz, {}
    while offen:
        if spalte > maxspalte:
            for c in offen: erg[c] = F(2 * platz + len(offen) - 1, 2)
            return erg
        kand = [c for c in offen if anzahl_summe(marks_of[c], spalte)[0] >= mehrheit]
        if not kand:
            spalte += 1; continue
        beste = bester_ab(marks_of, kand, spalte, maxspalte)
        for c in beste:
            erg[c] = F(2 * platz + len(beste) - 1, 2); offen.remove(c)
        platz += len(beste)
        if nur_erster: return erg
    return erg

def tanz(w):  # w[paar][wr]
    n = len(w)
    erg = platziere({c: w[c] for c in range(n)}, range(n), 1, n, len(w[0]) // 2 + 1)
    return [erg[c] for c in range(n)]

def endergebnis(wertungen):
    D, n = len(wertungen), len(wertungen[0])
    tp = [tanz(t) for t in wertungen]
    summe = [sum(tp[t][c] for t in range(D)) for c in range(n)]
    alle = {c: [m for t in range(D) for m in wertungen[t][c]] for c in range(n)}
    mehrheit11 = len(alle[0]) // 2 + 1
    end = {}
    def r10(c, p):
        pl = [tp[t][c] for t in range(D) if tp[t][c] <= p]
        return (-len(pl), sum(pl))
    def verteile(rest, p):
        rest = list(rest)
        while rest:
            if len(rest) == 1:
                end[rest[0]] = F(p); return
            bw = min(r10(c, p) for c in rest)
            beste = [c for c in rest if r10(c, p) == bw]
            for c in beste: rest.remove(c)
            if len(beste) == 1:
                end[beste[0]] = F(p); p += 1; continue
            # Regel 11 nur fuer die nach Regel 10 Besten; sie bleiben vor den anderen (Beispiel N)
            verg = platziere(alle, beste, p, n, mehrheit11, nur_erster=True)
            end.update(verg)
            verteile([c for c in beste if c not in verg], p + len(verg))  # 11d: zurueck zu Regel 10
            p += len(beste)
    for s in sorted(set(summe)):
        verteile([c for c in range(n) if summe[c] == s], 1 + sum(1 for c in range(n) if summe[c] < s))
    return tp, [end[c] for c in range(n)]
```

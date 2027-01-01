# Wertungsabweichungen je Wertungsrichter

Bericht für die Chairperson: Hat ein Wertungsrichter bestimmte Paare anders bewertet als die übrigen, besonders Paare der eigenen Nation?

- Absolute Wertung: Druckliste „Wertungsabweichungen AJS (vertraulich)“, Dialog „Listen drucken“, Ebene Turnier. Deutsch und englisch.
- Endrunden mit Plätzen: Druckliste „Wertungsabweichungen Endrunde (vertraulich)“, siehe unten.
- Rechnung: `src/kern/ajsabweichung.*` und `platzabweichung.*`, Druck: `src/druck/abweichungslisten.cpp`, Tests: `tests/tst_ajsabweichung.cpp`, Szenarien: `tests/behave/zertifizierung/ablauf/wertungsabweichungen.feature`.
- Verfügbar, sobald eine AJS-Runde auswertbar ist. Runden ohne Auswertung fehlen und werden genannt.

## Vertraulich

Der Bericht gehört nur der Chairperson. Er ist nicht im Unterlagenpaket, nicht im HTML- und TV-Export, nicht auf Saalmonitor oder Tablet und nicht in der Moderation. Neue Ausgaben dürfen `kern/ajsabweichung.h` und `kern/platzabweichung.h` dort nicht verwenden. Der Test `vertraulich` prüft Unterlagenpaket und HTML-Export.

Kein Kennwort vor dem Öffnen (entschieden am 2026-12-29): Wer am Rechner Listen drucken darf, kann den Bericht öffnen.

Er stellt Abweichungen fest und nennt keinen Grund. Texte sachlich halten, keine Vorwürfe.

## Rechnung bei absoluter Wertung

1. Jede Wertung wird mit dem Median der anderen Wertungsrichter derselben Gruppe verglichen, für dasselbe Paar, denselben Tanz und dieselbe Komponente.
   - Der eigene Wert zählt nicht mit, sonst wäre die Abweichung zu klein.
   - Median statt Mittel: Weicht ein anderer stark ab, erscheint das nur auf dessen Blatt.
   - Weniger als zwei andere in der Gruppe: kein Vergleich.
2. Differenz des Paares: Mittel dieser Abstände über alle Tänze und AJS-Runden. Ein Wert im Gruppentanz zählt doppelt, weil er für beide Komponenten gilt. Bei AJS 24 gibt ein Wertungsrichter je Gruppentanz einen, zwei oder vier Werte ab; zusammen zählen sie so viel wie die vier Werte eines Solotanzes. Gruppen und Toleranz gibt es dort nicht, verglichen wird mit allen anderen.
3. Niveau: Median der Paardifferenzen, je Runde. So viel höher oder tiefer wertet jemand durchgehend. Unter drei vergleichbaren Paaren in einer Runde wird kein Niveau abgezogen.
4. Bereinigte Differenz: Differenz ohne das Niveau. Nur sie wird hinterlegt und gezählt.

Gestrichene Werte (außerhalb der Toleranz) zählen mit, denn gefragt ist, was gewertet wurde. Sie sind durchgestrichen.

Gerechnet wird ganzzahlig, gerundet auf Hundertstel. Die Schwellen gelten für den gerundeten, gedruckten Wert. „Eigene“ minus „Andere“ kann deshalb um 0,01 von „Differenz“ abweichen.

## Annahmen

- Schwellen 0,25 (hellgrau), 0,50 (grau) und 1,00 (schwarz): `AjsAbweichungsschwellen`. Eine Vorgabe der WDSF zu Schwellen oder Aufbau liegt nicht vor.
- Als eigene Nation gilt die am Paar und am Wertungsrichter erfasste Nation, ohne Rücksicht auf Groß- und Kleinschreibung.
- Der Platz ist der Stand nach den ausgewerteten Runden.

## Grenzen

- Wer die Skala weiter ausnutzt als die anderen, liegt vorn im Plus und hinten im Minus. Das ist nicht herausgerechnet; die Zeilen stehen nach Platz, damit man das Muster sieht.
- Bevorzugt jemand mindestens die Hälfte der Paare, geht das im Niveau auf.
- Neben den Differenzen stehen höchstens 14 Wertungsspalten, die letzten Runden zuerst. Frühere Runden sind eingerechnet, ihre Wertungen stehen in „Einzelwertungen AJS“.
- Kreuzrunden gibt es in keinem der beiden Berichte.

## Endrunden mit Plätzen

- Für jede ausgewertete Endrunde mit Plätzen (Skating, Majorität), auch Kleines Finale und Formation. Stichrunden sind nicht enthalten.
- Vergleichswert: Median der Plätze der anderen Wertungsrichter für dasselbe Paar und denselben Tanz. Mit WR-Gruppen (Formation) zählt nur die eigene Gruppe. Mindestens zwei andere.
- Differenz: Mittel über die Tänze in Plätzen, + heißt besser gesetzt als von den anderen.
- Kein Niveau, denn jeder vergibt jeden Platz einmal. Setzt jemand ein Paar weit nach vorn, rücken die überholten Paare bei ihm um einen Platz nach hinten.
- Tänze nach einem Ausfall und Felder mit Lift zählen nicht, weil der Platz dort aus der Regel folgt.
- DTV-Turniere vergleichen den Landesverband (LTV), WDSF-Turniere die Nation.
- Annahme: hinterlegt ab 1,25, 2,00 und 3,00 Plätzen (`Platzabweichungsschwellen`). Die erste Stufe liegt über 1,00, damit ein einmal überholtes Paar nicht auffällt.

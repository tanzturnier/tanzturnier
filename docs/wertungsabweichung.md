# Wertungsabweichungen je Wertungsrichter (AJS)

Bericht für die Chairperson: Hat ein Wertungsrichter bestimmte Paare anders bewertet als die übrigen, besonders Paare der eigenen Nation?

- Druckliste „Wertungsabweichungen AJS (vertraulich)“, Dialog „Listen drucken“, Ebene Turnier. Deutsch und englisch.
- Rechnung: `src/kern/ajsabweichung.*`, Druck: `src/druck/ajsabweichungsliste.cpp`, Tests: `tests/tst_ajsabweichung.cpp`.
- Verfügbar, sobald eine AJS-Runde auswertbar ist. Runden ohne Auswertung fehlen und werden genannt.

## Vertraulich

Der Bericht gehört nur der Chairperson. Er ist nicht im Unterlagenpaket, nicht im HTML- und TV-Export, nicht auf Saalmonitor oder Tablet und nicht in der Moderation. Neue Ausgaben dürfen `kern/ajsabweichung.h` dort nicht verwenden. Der Test `vertraulich` prüft Unterlagenpaket und HTML-Export.

Er stellt Abweichungen fest und nennt keinen Grund. Texte sachlich halten, keine Vorwürfe.

## Rechnung

1. Jede Wertung wird mit dem Median der anderen Wertungsrichter derselben Gruppe verglichen, für dasselbe Paar, denselben Tanz und dieselbe Komponente.
   - Der eigene Wert zählt nicht mit, sonst wäre die Abweichung zu klein.
   - Median statt Mittel: Weicht ein anderer stark ab, erscheint das nur auf dessen Blatt.
   - Weniger als zwei andere in der Gruppe: kein Vergleich.
2. Differenz des Paares: Mittel dieser Abstände über alle Tänze und AJS-Runden. Ein Wert im Gruppentanz zählt doppelt, weil er für beide Komponenten gilt.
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
- Kreuz- und Skating-Runden sind nicht enthalten.

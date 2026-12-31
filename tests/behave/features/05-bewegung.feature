# language: de
Funktionalität: Bewegungen wie in einer Sportübertragung
  Richtwerte: herein 0,3 bis 0,6 Sekunden, hinaus 0,2 bis 0,4 Sekunden.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde

  Szenariogrundriss: Dauer von „<von>“ zu „<nach>“
    Dann dauert der Wechsel von „<von>“ zu „<nach>“ zwischen <min> und <max> ms
    Und er beginnt genau beim alten und endet genau beim neuen Bild
    Und unterwegs ist jeder Bildpunkt ganz deckend oder ganz durchsichtig

    Beispiele:
      | von      | nach     | min | max  |
      | nichts   | Paar     | 300 | 600  |
      | nichts   | Tanz     | 300 | 600  |
      | nichts   | Pause    | 300 | 600  |
      | Paar     | nichts   | 200 | 400  |
      | Ergebnis | nichts   | 200 | 400  |
      | Pause    | nichts   | 200 | 400  |
      | Paar     | Tanz     | 200 | 900  |
      | nichts   | Ergebnis | 500 | 1100 |
      | nichts   | Wertung  | 500 | 1100 |

  Szenario: Von Paar zu Paar bleibt der Balken stehen
    Dann dauert der Wechsel zum nächsten Paar zwischen 200 und 350 ms
    Und unterwegs verschwindet nirgends ein Stück, das vorher und nachher da ist

  Szenario: Beim Wechsel zu einem längeren Namen ist der Balken breit genug, ehe der Name erscheint
    Dann reicht der Balken beim Wechsel zu einem längeren Namen immer über das, was vom Namen zu sehen ist

  Szenario: Die Ergebnisliste baut sich Zeile für Zeile auf
    Dann wächst „Ergebnis“ beim Einblenden stetig

  Szenario: Beim Blättern bleibt die Tafel ohne Schlitz stehen
    Dann bleibt „Ergebnis“ beim Blättern auf Seite 2 und zurück geschlossen

  Szenario: Der Sieger bekommt mehr, der Name steht trotzdem früh
    Dann dauert das Einblenden des Siegers 1000 bis 1600 ms
    Und nach dem Aufbau läuft nur noch der Lichtstreif

  Szenario: Die stehende Tafel klappt auf und zu
    Angenommen die Ausgabe läuft
    Wenn ich die Tafel mit dem Tanz einschalte
    Dann klappt sie in 150 bis 400 ms auf

  Szenario: Wegnehmen wirkt auch mitten in der Bewegung sofort
    Angenommen die Ausgabe läuft
    Wenn ich „Paar“ sende
    Und ich ausblende
    Dann ist die Ausgabe leer und steht still

  Szenario: „Animation aus“ schaltet hart
    Angenommen das Turnier läuft ohne Animationen
    Und die Ausgabe läuft
    Wenn ich „Paar“ sende
    Dann steht das Bild in der Ausgabe sofort

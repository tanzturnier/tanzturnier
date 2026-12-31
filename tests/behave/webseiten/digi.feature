# language: de
Funktionalität: Digitale Wertung im Browser
  Was der Wertungsrichter im Browser sieht und trifft, wenn es keine App ist.

  # Befund WT-3: Die Zahlentasten waren im Querformat 29 bis 45 px hoch.
  Szenariogrundriss: Die Zahlentasten der absoluten Wertung sind groß genug für den Finger
    Angenommen der Testserver der digitalen Wertung mit „<Fassung>“
    Wenn der Wertungsrichter auf dem <Gerät> wertet
    Dann ist jede Zahlentaste mindestens <Höhe> px hoch und <Breite> px breit
    Und passt die Wertungsseite in der Breite

    Beispiele:
      | Fassung | Gerät           | Höhe | Breite |
      | ajs24   | Tablet quer     | 60   | 60     |
      | ajs24   | Tablet hochkant | 60   | 60     |
      | ajs24   | Handy           | 60   | 48     |
      | ajs24   | Handy quer      | 60   | 60     |
      | ajs     | Tablet quer     | 60   | 60     |
      | ajs     | Tablet hochkant | 60   | 60     |
      | ajs     | Handy           | 60   | 48     |
      | ajs     | Handy quer      | 60   | 60     |

  # Befunde WT-1 und WT-2: Ohne Netz stand nur klein „keine Verbindung“, nach dem Absenden „Warten auf die nächste Runde“.
  Szenario: Ohne Verbindung sagt die Seite, dass weiter gewertet werden kann und noch nichts angekommen ist
    Angenommen der Testserver der digitalen Wertung mit „ajs“
    Wenn der Wertungsrichter auf dem Tablet quer wertet
    Dann steht kein Hinweis auf eine fehlende Verbindung da
    Und zählt kein Tipp, der beim Erscheinen des Hinweises schon unterwegs war
    Wenn die Verbindung zum Turnierrechner abreißt
    Dann steht über der Wertung „Weiter werten: Alles wird auf diesem Gerät gespeichert“
    Und verdeckt der Hinweis keine Zahlentaste
    Wenn er alle Werte einträgt und absendet
    Dann steht „Noch nicht übertragen“ da, aber nicht „gibt die nächste Runde frei“
    Und steht „diese Seite nicht schließen“ auf der Seite
    Wenn die Verbindung wieder da ist
    Dann steht kein Hinweis auf eine fehlende Verbindung da
    Und ist die Wertung abgesendet

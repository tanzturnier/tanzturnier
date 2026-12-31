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

  # Befund WT-7: Am Handy waren die Felder 50 bis 61 px breit und lagen ohne Abstand aneinander.
  Szenario: Auf dem Handy liegen die Kreuzfelder weit genug auseinander
    Angenommen der Testserver der digitalen Wertung mit „kreuze“
    Wenn der Wertungsrichter auf dem Handy wertet
    Dann ist jedes Feld „.kachel“ mindestens 70 px breit, 60 px hoch und 4 px vom nächsten entfernt
    Und passt die Wertungsseite in der Breite

  Szenario: Auf dem Handy liegen die Plätze der Endrunde weit genug auseinander
    Angenommen der Testserver der digitalen Wertung mit „endrunde“
    Wenn der Wertungsrichter auf dem Handy wertet
    Dann ist jedes Feld „.platz“ mindestens 70 px breit, 60 px hoch und 4 px vom nächsten entfernt
    Und passt die Wertungsseite in der Breite

  # Rückmeldung aus der Erprobung: Ein Finalplatz musste bis zu dreimal getippt werden. Die Seite baute sich alle 3 s neu auf, auch unter dem Finger.
  Szenario: Ein Tipp zählt auch, wenn die Seite währenddessen den Turnierrechner abfragt
    Angenommen der Testserver der digitalen Wertung mit „endrunde“
    Wenn der Wertungsrichter auf dem Tablet quer wertet
    Und er den Finger auf einen Platz legt und erst nach der nächsten Abfrage hebt
    Dann ist der Platz gesetzt
    Und holt die Seite den aufgeschobenen Aufbau nach

  Szenario: Ist die Runde inzwischen gesperrt, gilt ein Tipp nicht mehr
    Angenommen der Testserver der digitalen Wertung mit „endrunde“
    Wenn der Wertungsrichter auf dem Tablet quer wertet
    Und die Turnierleitung die Runde sperrt, während sein Finger auf einem Platz liegt
    Dann steht kein Platz mehr da

  # Rückmeldung aus der Erprobung: Nach erneuter Anmeldung bei einer abgeschlossenen Runde kam niemand mehr hinaus.
  Szenario: Wer sich nach dem Absenden noch einmal anmeldet, kommt wieder hinaus
    Angenommen der Testserver der digitalen Wertung mit „endrunde“
    Und der Wertungsrichter hat die Endrunde schon abgesendet
    Wenn er sich noch einmal anmeldet
    Dann ist die Wertung abgesendet
    Und führt „Abmelden“ zurück zur PIN

  Szenario: Wer sich anmeldet, bevor eine Runde frei ist, kommt wieder hinaus
    Angenommen der Testserver der digitalen Wertung mit „zu“
    Wenn er sich noch einmal anmeldet
    Dann führt „Abmelden“ zurück zur PIN

  # Befund WT-5: Die Zurück-Taste verließ die Wertung ohne Rückfrage.
  Szenario: Die Zurück-Taste bleibt in der Wertung
    Angenommen der Testserver der digitalen Wertung mit „kreuze“
    Wenn der Wertungsrichter auf dem Tablet quer wertet
    Und er zweimal die Zurück-Taste drückt
    Dann steht die Wertung noch da

  Szenario: Ohne Verbindung fragt der Browser nach, bevor er neu lädt
    Angenommen der Testserver der digitalen Wertung mit „kreuze“
    Wenn der Wertungsrichter auf dem Tablet quer wertet
    Und die Verbindung zum Turnierrechner abreißt
    Dann steht über der Wertung „Weiter werten: Alles wird auf diesem Gerät gespeichert“
    Wenn er neu lädt und die Rückfrage des Browsers verneint
    Dann steht die Wertung noch da

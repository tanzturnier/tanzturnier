# language: de
Funktionalität: Abgleich der digitalen Wertung
  Die Chairperson sieht, ob die gültigen Wertungen dem abgegebenen Bogen entsprechen.

  Grundlage:
    Angenommen ein WDSF-Turnier mit 8 Paaren, dessen Chairperson das Kennwort „Tango-2027“ gesetzt hat
    Und Wertungsrichter A hat seinen Bogen der Vorrunde digital abgegeben

  Szenario: Unverändert übernommen
    Wenn ich den Abgleich der digitalen Wertung drucke
    Dann nennt der Abgleich 1 verglichenen Bogen und keine Abweichung

  Szenario: Am Turnierrechner geändert
    Wenn der Auswerter mit dem Kennwort „Tango-2027“ ein Kreuz der Vorrunde ändert
    Und ich den Abgleich der digitalen Wertung drucke
    Dann nennt der Abgleich 1 Abweichung mit Startnummer 11, altem und neuem Wert und Zeitpunkt

  Szenario: Nach einem Neustart bleibt die Änderung mit Zeitpunkt nachvollziehbar
    Wenn der Auswerter mit dem Kennwort „Tango-2027“ ein Kreuz der Vorrunde ändert
    Und ich den Abgleich der digitalen Wertung drucke
    Und der Turnierrechner neu startet
    Und ich den Abgleich der digitalen Wertung drucke
    Dann nennt der Abgleich 1 Abweichung mit Startnummer 11, altem und neuem Wert und Zeitpunkt

  Szenario: Zur Korrektur geöffnet
    Wenn der Bogen von Wertungsrichter A zur Korrektur geöffnet wird
    Und ich den Abgleich der digitalen Wertung drucke
    Dann nennt der Abgleich die Korrektur mit Name und Begründung und keinen verglichenen Bogen

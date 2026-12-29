# language: de
Funktionalität: G8 Am Check-in stauen sich die Leute

  Szenario: Der Ansturm am Morgen über drei Plätze
    Angenommen der Turniertag im Netz mit 3 Arbeitsplätzen
    Wenn an allen Plätzen zusammen 150 Paare nacheinander einchecken
    Dann sind 95 von 100 Check-ins in höchstens 2 Sekunden bestätigt
    Und am Hauptrechner sind genau diese 150 Paare anwesend

  Szenario: Zwei Plätze checken dasselbe Paar gleichzeitig ein
    Angenommen der Turniertag im Netz mit 3 Arbeitsplätzen
    Wenn zwei Plätze dasselbe Paar im selben Augenblick einchecken
    Dann ist das Paar einmal anwesend und beide Plätze haben eine klare Antwort

  Szenario: Der Check-in läuft, während im Saal ein großes Turnier gewertet wird
    Angenommen der Turniertag im Netz mit 3 Arbeitsplätzen
    Wenn am Hauptrechner ein Turnier bis zur Endrunde läuft und zugleich 30 Paare einchecken
    Dann sind alle 30 Paare am Hauptrechner anwesend, jede Buchung bestätigt

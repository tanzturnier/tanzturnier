# language: de
Funktionalität: G4 Das Hallennetz hat Latenzen und hängt

  Szenario: Mit hoher und schwankender Latenz kommt jeder Check-in genau einmal an
    Angenommen der Turniertag im Netz mit 3 Arbeitsplätzen
    Wenn die Strecken 400 bis 1200 Millisekunden je Richtung brauchen
    Und an jedem Arbeitsplatz 10 Paare eingecheckt werden
    Dann sind alle 30 Paare am Hauptrechner anwesend, jede Buchung bestätigt
    Und alle Arbeitsplätze zeigen denselben Stand wie der Hauptrechner

  Szenario: Das Netz hängt, Verbindungen bleiben offen, es kommt nichts mehr an
    Angenommen der Turniertag im Netz mit 1 Arbeitsplatz
    Wenn die Strecke hängt
    Dann wird die Ampel am Arbeitsplatz spätestens nach 10 Sekunden rot
    Und ein Check-in wird dort abgelehnt, mit dem Hinweis, dass nichts gespeichert wurde
    Wenn die Strecke wieder läuft
    Dann wird die Ampel am Arbeitsplatz spätestens nach 15 Sekunden grün
    Und ein Check-in wird dort bestätigt

  Szenario: Das Netz hängt, während ein Check-in unterwegs ist
    Angenommen der Turniertag im Netz mit 1 Arbeitsplatz
    Wenn die Strecke hängt
    Und sofort 3 Paare am Arbeitsplatz eingecheckt werden
    Dann gilt dort keiner der 3 als gespeichert
    Wenn die Strecke wieder läuft
    Dann stimmen Bestätigung am Arbeitsplatz und Anwesenheit am Hauptrechner für alle 3 überein

  Szenario: Das Kabel ist kurz gezogen, der Hauptrechner arbeitet weiter
    Angenommen der Turniertag im Netz mit 1 Arbeitsplatz
    Wenn das Kabel gezogen ist, während am Hauptrechner 5 Paare einchecken
    Und das Kabel wieder steckt
    Dann wird die Ampel am Arbeitsplatz spätestens nach 15 Sekunden grün
    Und alle Arbeitsplätze zeigen denselben Stand wie der Hauptrechner

  Szenario: Der Hauptrechner friert ein und kommt wieder
    Angenommen der Turniertag im Netz mit 1 Arbeitsplatz
    Wenn der Hauptrechner für 8 Sekunden einfriert
    Dann war die Ampel am Arbeitsplatz rot
    Und wird die Ampel am Arbeitsplatz spätestens nach 15 Sekunden grün
    Und ein Check-in wird dort bestätigt

  Szenario: Der Hauptrechner fällt aus und kommt an derselben Adresse zurück
    Angenommen der Turniertag im Netz mit 1 Arbeitsplatz
    Wenn der Hauptrechner hart ausgeht
    Und der Hauptrechner neu startet und dieselbe Datei öffnet
    Und er die Veranstaltung wieder bereitstellt
    Dann wird die Ampel am Arbeitsplatz spätestens nach 25 Sekunden grün
    Und ein Check-in wird dort bestätigt

  Szenario: Drei Protokollteams führen gleichzeitig je ein Turnier
    Angenommen der Turniertag im Netz mit 3 Arbeitsplätzen
    Wenn jedes Protokollteam an seinem Rechner ein Turnier öffnet
    Dann kann jedes Team sein Turnier führen und sieht die der anderen
    Und ein Turnier, das ein Team führt, öffnet sich an den anderen Rechnern nur zur Ansicht

  Szenario: Ein Protokollteam wertet ohne Netz weiter
    Angenommen der Turniertag im Netz mit 2 Arbeitsplätzen
    Und jedes Protokollteam hat an seinem Rechner ein Turnier geöffnet
    Wenn am ersten Arbeitsplatz das Kabel 40 Sekunden gezogen ist und das Team dort weiterwertet
    Dann bleibt sein Turnier für die anderen Rechner gesperrt
    Wenn das Kabel wieder steckt
    Dann steht sein Turnier am Hauptrechner so wie am Arbeitsplatz
    Und nichts liegt dort als nicht übertragen

  Szenario: Der Rechner eines Protokollteams stürzt ohne Netz ab
    Angenommen der Turniertag im Netz mit 2 Arbeitsplätzen
    Und jedes Protokollteam hat an seinem Rechner ein Turnier geöffnet
    Wenn am ersten Arbeitsplatz das Kabel gezogen ist, das Team weiterwertet und der Rechner hart ausgeht
    Und der Arbeitsplatz neu startet und sich wieder verbindet
    Dann steht sein Turnier am Hauptrechner so, wie es vor dem Absturz gewertet war

  Szenario: Die Turnierleitung gibt das Turnier eines ausgefallenen Rechners frei
    Angenommen der Turniertag im Netz mit 2 Arbeitsplätzen
    Und jedes Protokollteam hat an seinem Rechner ein Turnier geöffnet
    Wenn am ersten Arbeitsplatz das Kabel gezogen ist und das Team weiterwertet
    Und die Turnierleitung das Turnier am Hauptrechner freigibt und der zweite Arbeitsplatz es übernimmt
    Und das Kabel wieder steckt
    Dann führt der zweite Arbeitsplatz das Turnier
    Und die Wertungen des ersten liegen dort zum Nachtragen bereit

  Szenario: Ein Team schließt sein Turnier und öffnet es später wieder
    Angenommen der Turniertag im Netz mit 2 Arbeitsplätzen
    Und jedes Protokollteam hat an seinem Rechner ein Turnier geöffnet
    Wenn das erste Team sein Turnier bis zur Endrunde wertet und das Turnierfenster schließt
    Und das zweite Team sein Turnier weiterführt
    Und das erste Team sein Turnier wieder öffnet
    Dann steht sein Turnier an beiden Rechnern unverändert

  Szenario: Der Hauptrechner fällt aus, während ein Protokollteam wertet
    Angenommen der Turniertag im Netz mit 2 Arbeitsplätzen
    Und jedes Protokollteam hat an seinem Rechner ein Turnier geöffnet
    Und das erste Team hat seine erste Runde ausgelost
    Wenn der Hauptrechner hart ausgeht
    Und das erste Team weiterwertet
    Und der Hauptrechner neu startet und dieselbe Datei öffnet
    Und er die Veranstaltung wieder bereitstellt
    Dann steht sein Turnier am Hauptrechner so wie am Arbeitsplatz
    Und nichts liegt dort als nicht übertragen

  Szenario: Der Hauptrechner lässt einen Rechner keine Turniere führen
    Angenommen der Turniertag im Netz mit 1 Arbeitsplatz
    Wenn der Hauptrechner die Frage nach dem Führen von Turnieren verneint
    Dann öffnet sich ein Turnier dort nur zur Ansicht, mit dem Grund
    Und ein Check-in wird dort bestätigt

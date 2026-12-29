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

  @offen
  Szenario: Drei Protokollteams führen gleichzeitig je ein Turnier
    An einem Arbeitsplatz öffnet sich kein Turnierfenster (Hauptfenster::oeffneTurnierfenster, „nur Ansicht“).
    Angenommen der Turniertag im Netz mit 3 Arbeitsplätzen
    Wenn jedes Protokollteam an seinem Rechner ein Turnier öffnet
    Dann kann jedes Team sein Turnier führen und sieht die der anderen

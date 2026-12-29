# language: de
Funktionalität: Drucken aus jedem Schritt des Ablaufs

  Grundlage:
    Angenommen die Zwischenrunde eines Turniers mit 14 Paaren wird gerade gewertet

  Szenario: Die Auslosung der Vorrunde noch einmal drucken, ohne den Ablauf zu bewegen
    Wenn ich über den Unterlagen „Vorrunde“ wähle
    Und ich dort „Rundenauslosung nach Gruppen“ drucke
    Dann zeigt die Vorschau „Rundenauslosung nach Gruppen“ der Runde „Vorrunde“
    Und der Ablauf steht weiter bei der Wertung der Zwischenrunde

  Szenario: Die Startliste während der Wertung
    Wenn ich über den Unterlagen „Turnier gesamt“ wähle
    Und ich dort „Startliste“ drucke
    Dann zeigt die Vorschau „Startliste“
    Aber „Ergebnisliste“ steht nicht unter den Unterlagen

  Szenario: Ein Turnierbericht als Zwischenstand zählt nicht als erstellt
    Wenn ich über den Unterlagen „Turnier gesamt“ wähle
    Und ich dort „Turnierbericht“ drucke
    Dann zeigt die Vorschau „Turnierbericht“
    Und der Turnierbericht gilt nicht als erstellt

  Szenario: Der Turnierbericht ist mitten im Turnier mit einem Klick da
    Wenn ich unter den Unterlagen auf „Turnierbericht …“ klicke
    Dann zeigt die Vorschau „Turnierbericht“
    Und der Turnierbericht gilt nicht als erstellt
    Und der Ablauf steht weiter bei der Wertung der Zwischenrunde

  Szenario: Nach „Zurück“ ist die verlassene Zwischenrunde nicht wählbar
    Wenn ich mit „Zurück“ bis in die Qualifikation der Vorrunde gehe
    Dann stehen über den Unterlagen „Aktueller Schritt, Turnier gesamt, Vorrunde“ zur Wahl

  Szenario: Druckeinstellungen gelten für die Spalte „Unterlagen“
    Wenn ich in den Druckeinstellungen 2 Zettel je Blatt wähle
    Und ich dort „Wertungsrichterzettel“ drucke
    Dann stehen in der Vorschau 2 Zettel je Blatt

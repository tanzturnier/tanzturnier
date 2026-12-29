# language: de
Funktionalität: Ergebnisdaten für Grafik und Medien
  Eine Grafik liest nur die Dateien im Ordner. Öffentlich steht darin nie mehr, als der Saal weiß.

  Grundlage:
    Angenommen ein Turnier mit 8 Paaren, das Ergebnisdaten öffentlich und vorab für die Regie schreibt

  Szenario: Kreuze der Vorrunde erscheinen mit der Endrunde
    Wenn die Vorrunde fertig gewertet ist
    Dann ist die Vorrunde öffentlich „live“ ohne Wertungen
    Und die Regie hat die Vorrunde „unofficial“ mit Wertungen
    Wenn die Endrunde angelegt ist
    Dann ist die Vorrunde öffentlich „official“ mit Wertungen
    Und öffentlich haben nur die 2 ausgeschiedenen Paare einen Platz

  Szenario: Das Endergebnis erscheint öffentlich erst mit „Turnier abschließen“
    Wenn die Endrunde begonnen hat
    Und die Endrunde fertig gewertet ist, mit Startnummer 14 vorn
    Dann hat sich an den öffentlichen Dateien nichts geändert
    Und die Regie sieht Startnummer 14 vorab auf Platz 1
    Wenn das Turnier abgeschlossen ist
    Dann steht Startnummer 14 öffentlich auf Platz 1

  Szenario: Vorabdaten kommen nicht in den öffentlichen Ordner
    Wenn ich für die Regie einen Ordner im öffentlichen Ordner wähle
    Dann lehnt der Dialog die Ordner ab
    Und im öffentlichen Ordner liegen keine Vorabdaten

  Szenario: Alte Vorabdaten werden nicht mit freigegeben
    Wenn ich die Regie ausschalte und den Ordner darüber als öffentlichen wähle
    Dann lehnt der Dialog die Ordner ab

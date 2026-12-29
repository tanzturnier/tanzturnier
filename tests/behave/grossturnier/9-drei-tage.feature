# language: de
Funktionalität: G9 Drei Tage, drei Säle, die ganze Veranstaltung

  Szenario: Die Veranstaltung hat die Größe eines großen deutschen Festivals
    Angenommen die ganze Veranstaltung am Hauptrechner
    Dann hat sie 3 Tage, 3 Flächen, mindestens 70 Turniere, 1000 Paare und 1400 Starts
    Und jeder Starter hat in allen Turnieren dieselbe Startnummer, keine doppelt
    Und Starter bei der WDSF haben höchstens dreistellige Startnummern

  Szenariogrundriss: Alle Turniere eines Tages laufen bis zur Endrunde
    Angenommen die ganze Veranstaltung am Hauptrechner
    Wenn alle Turniere am Tag <tag> im Testmodus bis zur Endrunde laufen
    Dann steht jedes davon vor der Wertung seiner Endrunde
    Und die gespeicherte Datei enthält denselben Stand

    Beispiele:
      | tag |
      | 1   |
      | 2   |
      | 3   |

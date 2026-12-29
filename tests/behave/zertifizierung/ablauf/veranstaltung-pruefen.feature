# language: de
Funktionalität: Vor dem Turniertag die ganze Veranstaltung prüfen

  Grundlage:
    Angenommen eine Veranstaltung mit einem Paarturnier und einem Solo, alles vollständig

  Szenario: Ohne Fehler steht da, was geprüft wurde
    Wenn ich die Veranstaltung prüfe
    Dann meldet die Prüfung keinen Fehler
    Und die Prüfung nennt als Umfang „2 Turniere“ und „12 Meldungen“
    Und der Zeitplan gilt als nicht geprüft

  Szenario: Solo- und Paarturnier verwechselt
    Angenommen das Solo ist als Paarturnier angelegt
    Wenn ich die Veranstaltung prüfe
    Dann steht beim Solo der Fehler „alle Meldungen sind als Solo eingetragen“
    Wenn ich diesen Befund anklicke
    Dann ist „Turnier, Allgemein“ offen und die Prüfung noch zu sehen
    Und an der Veranstaltung hat sich nichts geändert

  Szenario: Nach der Korrektur ist der Befund weg
    Angenommen das Solo ist als Paarturnier angelegt
    Und ich habe die Veranstaltung geprüft
    Wenn ich die Wettbewerbsart berichtige
    Und ich die Veranstaltung prüfe
    Dann meldet die Prüfung keinen Fehler

  Szenariogrundriss: Fehler, die den Start verhindern oder sich widersprechen
    Angenommen beim Paarturnier <Fall>
    Wenn ich die Veranstaltung prüfe
    Dann steht beim Paarturnier der Fehler „<Befund>“
    Wenn ich diesen Befund anklicke
    Dann ist „<Stelle>“ offen und die Prüfung noch zu sehen

    Beispiele:
      | Fall                                     | Befund                     | Stelle                   |
      | ist eine Startnummer doppelt             | 2-mal vergeben             | Startliste               |
      | fehlt eine Startnummer                   | fehlt die Startnummer      | Startliste               |
      | ist ein Paar zweimal gemeldet            | steht 2-mal                | Startliste               |
      | gibt es nur zwei Wertungsrichter         | drei Wertungsrichter       | Turnier, Wertungsrichter |
      | fehlt der Turnierleiter                  | Kein Turnierleiter         | Turnier, Turnierleitung  |
      | liegt das Datum nach der Veranstaltung   | außerhalb der Veranstaltung | Turnier, Allgemein      |

  Szenario: Ein begonnenes Turnier wird nicht mehr geprüft
    Angenommen beim Paarturnier ist eine Startnummer doppelt
    Und das Paarturnier hat schon begonnen
    Wenn ich die Veranstaltung prüfe
    Dann meldet die Prüfung keinen Fehler
    Und die Prüfung nennt als Umfang „1 Turnier“ und „6 Meldungen“

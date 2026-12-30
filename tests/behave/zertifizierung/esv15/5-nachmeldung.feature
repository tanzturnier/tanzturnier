# language: de
@esv15
Funktionalität: ESV Stufe 2, Fassung 1.6, 5 – Nachmeldungen
  Anforderungen zur ESV-Zertifizierung, 25.03.2015 (docs/anforderungen-esv-2015.md). Die ESV ist nachgebaut.

  @esv15-5.1
  Szenario: Nachmeldung, wo die ESV sie erlaubt, mit Abgleich gegen die Starterliste
    Angenommen eine Veranstaltung aus der ESV
    Wenn ich das Paar „Nirgends“ mit seinen DTV-Nummern zu „Hauptgruppe D Standard“ nachmelde
    Dann ist „Nirgends“ im Turnier „Hauptgruppe D Standard“ nachgemeldet
    Und sein Startbuch kommt aus der Starterliste der ESV

  @esv15-5.1
  Szenario: Keine Nachmeldung ohne Kennzeichen der ESV
    Angenommen eine Veranstaltung aus der ESV
    Wenn ich ein Paar ohne DTV-Nummern zu „Hauptgruppe C Latein“ nachmelde
    Dann lehnt das Programm die Nachmeldung ab

  @esv15-5.1
  Szenario: Ein von Hand angelegtes Turnier lädt kein Ergebnis hoch
    Angenommen der Zugang zur ESV ist eingerichtet
    Und eine von Hand angelegte Veranstaltung mit der Turniernummer 9001
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann ist nichts gesendet
    Und die ESV hat keine Anfrage bekommen

  @esv15-5.1
  Szenario: Zu von Hand angelegten Turnieren zählt eine Nachmeldung erst nach der Bestätigung
    Angenommen eine von Hand angelegte Veranstaltung mit der Turniernummer 9001
    Wenn ich ein Paar ohne DTV-Nummern zu „Hauptgruppe D Standard“ nachmelde
    Und ich das Turnier beginnen will und die Nachmeldung nicht bestätige
    Dann geht das Turnier nicht weiter und die Frage nennt „Neumann“
    Wenn ich die Nachmeldung bestätige
    Dann geht das Turnier weiter
    Und der Turnierbericht vermerkt die Nachmeldung ohne Freigabe der ESV und ihre Bestätigung

  @esv15-5.1 @offen
  Szenario: Zu von Hand angelegten Turnieren gibt es gar keine Nachmeldung
    Mit Bestätigung lässt das Programm sie zu und vermerkt sie im Turnierbericht (Entscheidung vom 2026-12-30). Frage an den DTV.
    Angenommen eine von Hand angelegte Veranstaltung mit der Turniernummer 9001
    Wenn ich ein Paar ohne DTV-Nummern zu „Hauptgruppe D Standard“ nachmelde
    Dann lehnt das Programm die Nachmeldung ab

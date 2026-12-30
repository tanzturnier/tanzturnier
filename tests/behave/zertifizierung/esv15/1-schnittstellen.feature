# language: de
@esv15
Funktionalität: ESV Stufe 2, Fassung 1.6, 1 – Schnittstellen
  Anforderungen zur ESV-Zertifizierung, 25.03.2015 (docs/anforderungen-esv-2015.md). Die ESV ist nachgebaut.

  @esv15-0.1 @gegenstandslos
  Szenario: Ergebnisse von Formationen gehen an die ESV
    Der Entwurf 2.0.0 von 2017 verlangt den Upload. Die neuere Fassung geht vor.
    Angenommen ein gelaufenes Formationsturnier der ESV mit 6 Teams
    Wenn ich das Ergebnis an die ESV sende
    Dann ist das Ergebnis gesendet und die Antwort der ESV wird angezeigt

  @esv15-1.1
  Szenario: Turniere werden über die Veranstaltungsschnittstelle angelegt
    Angenommen eine Veranstaltung aus der ESV
    Dann hat das Turnier „Hauptgruppe D Standard“ die ESV-Nummer 9001
    Und die ESV wurde gefragt: GET /api/v1/turniere/4711

  @esv15-1.2
  Szenario: Jeder Download überschreibt die gespeicherten Daten
    Angenommen eine Veranstaltung aus der ESV
    Und in der ESV heißt „Muster“ jetzt „Mustermann“
    Wenn ich die Startliste aus der ESV aktualisiere
    Dann gibt es im Programm den Nachnamen „Mustermann“
    Und es gibt im Programm keinen Nachnamen „Muster“

  @esv15-1.2
  Szenariogrundriss: Warnung ohne finalen Meldestand, Veranstaltung beginnt <wann>
    Angenommen eine Veranstaltung aus der ESV
    Und die Veranstaltung beginnt in <tage> Tagen und dauert 2 Tage
    Und der gespeicherte Meldestand ist <status>
    Wenn ich die Veranstaltung öffne
    Dann erscheint <warnung> zum Meldestand

    Beispiele:
      | wann            | tage | status | warnung       |
      | morgen          | 1    | 1      | eine Warnung  |
      | heute           | 0    | 1      | eine Warnung  |
      | gestern         | -1   | 1      | eine Warnung  |
      | übermorgen      | 2    | 1      | keine Warnung |
      | heute, final    | 0    | 2      | keine Warnung |

  @esv15-1.2
  Szenario: Ohne finalen Meldestand warnt das Programm beim Turnierstart
    Angenommen eine Veranstaltung aus der ESV
    Und die Veranstaltung beginnt in 0 Tagen und dauert 2 Tage
    Und der gespeicherte Meldestand ist 1
    Wenn ich das Turnier „Hauptgruppe D Standard“ beginne und die Rückfrage verneine
    Dann hat das Programm vor dem Turnierstart auf den fehlenden finalen Meldestand hingewiesen
    Und das Turnier hat nicht begonnen
    Wenn der Meldestand in der ESV auf 2 wechselt
    Und ich die Startliste aus der ESV aktualisiere
    Und ich das Turnier „Hauptgruppe D Standard“ beginne und die Rückfrage verneine
    Dann hat das Turnier begonnen

  @esv15-1.2
  Szenario: Nach dem finalen Stand und dem ersten Turnierbeginn gibt es keinen Download mehr
    Angenommen eine Veranstaltung aus der ESV
    Und der gespeicherte Meldestand ist 2
    Und das Turnier „Hauptgruppe D Standard“ läuft
    Wenn ich die Startliste aus der ESV aktualisiere
    Dann lehnt das Programm ab
    Und die ESV hat keine Anfrage bekommen

  @esv15-1.2
  Szenario: Nach dem finalen Stand lässt sich die Liste bis zum ersten Turnierbeginn neu laden
    So erlaubt es der Entwurf 2.0.0 von 2017. Die neuere Fassung geht vor.
    Angenommen eine Veranstaltung aus der ESV
    Und der gespeicherte Meldestand ist 2
    Und in der ESV heißt „Muster“ jetzt „Mustermann“
    Wenn ich die Startliste aus der ESV aktualisiere
    Dann gibt es im Programm den Nachnamen „Mustermann“

  @esv15-1.2
  Szenario: Auch entschuldigte Starter werden importiert
    Angenommen eine Veranstaltung aus der ESV
    Dann steht „Probe“ im Turnier „Hauptgruppe C Latein“ als abgemeldet

  @esv15-1.2
  Szenario: „Entschuldigt“ im Programm hat Vorrang vor „anwesend“ aus der ESV
    Angenommen eine Veranstaltung aus der ESV
    Und ich melde „Muster“ im Turnier „Hauptgruppe D Standard“ ab
    Wenn ich die Startliste aus der ESV aktualisiere
    Dann steht „Muster“ im Turnier „Hauptgruppe D Standard“ als abgemeldet

  @esv15-1.2
  Szenario: Meldungen mit Startsperre werden beim erneuten Laden entfernt
    Angenommen eine Veranstaltung aus der ESV
    Und die ESV setzt für „Probe“ in Turnier 9001 eine Startsperre
    Wenn ich die Startliste aus der ESV aktualisiere
    Dann ist „Probe“ im Turnier „Hauptgruppe D Standard“ nicht gemeldet

  @esv15-1.2
  Szenario: Die Verwarnung wegen Schrittbegrenzung steht je Turnierart am Paar
    Angenommen die ESV führt für „Muster“ in Standard eine Verwarnung wegen Schrittbegrenzung
    Und eine Veranstaltung aus der ESV
    Dann ist „Muster“ in Standard wegen Schrittbegrenzung verwarnt
    Aber „Muster“ ist in Latein nicht wegen Schrittbegrenzung verwarnt

  @esv15-1.2
  Szenario: Die höhere Startklasse eines Doppelstarters bleibt am Paar
    Angenommen eine Veranstaltung aus der ESV
    Dann hat „Muster“ laut Startbuch in Standard die Klasse D
    Und „Muster“ hat laut Startbuch in Latein die Klasse C

  @esv15-1.3
  Szenario: Sterne aus der DTV-Rangliste setzen
    Bei 20 Paaren sieht die TSO vier Sterne vor (F I 4.2.4.5). Platz 1 der Rangliste ist nicht gemeldet.
    Angenommen ein Ranglistenturnier der ESV mit 20 Paaren, in der Rangliste stehen sie in umgekehrter Reihenfolge
    Wenn ich die Sterne aus der Rangliste übernehme
    Dann haben die Startnummern 17, 18, 19 und 20 einen Stern
    Und der Turnierbericht nennt die Rangliste „Hgr-Std“ und 4 Paare mit einem Stern

  @esv15-1.3
  Szenario: Ein geteilter Ranglistenplatz an der Grenze gibt allen Geteilten einen Stern
    Angenommen ein Ranglistenturnier der ESV mit 20 Paaren, in der Rangliste stehen sie in umgekehrter Reihenfolge
    Und die Startnummern 16 und 17 teilen sich ihren Platz in der Rangliste
    Wenn ich die Sterne aus der Rangliste übernehme
    Dann haben die Startnummern 16, 17, 18, 19 und 20 einen Stern

  @esv15-1.3
  Szenario: Zwei Sterne ab 80 Paaren
    Angenommen ein Ranglistenturnier der ESV mit 80 Paaren, in der Rangliste stehen sie in umgekehrter Reihenfolge
    Wenn ich die Sterne aus der Rangliste übernehme
    Dann haben die Startnummern 73 bis 80 zwei Sterne und die Startnummern 65 bis 72 einen Stern

  @esv15-1.3
  Szenario: In einem gewöhnlichen Turnier gibt es keine Sterne
    Angenommen eine Veranstaltung aus der ESV
    Wenn ich die Sterne aus der Rangliste übernehmen will
    Dann lehnt das Programm ab
    Und nennt es den Grund „Sterne gibt es nur bei Deutschen Meisterschaften und Ranglistenturnieren“

  @esv15-1.4
  Szenario: Lizenzträger lassen sich nur über die vollständige Nummer finden
    Angenommen eine Veranstaltung aus der ESV
    Wenn ich den Lizenzträger „DE100000001“ suche
    Dann zeigt die Suche „Ahorn“

  @esv15-1.4
  Szenario: Lizenzträger kommen mit der Startliste und liegen verschlüsselt auf dem Rechner
    Angenommen eine Veranstaltung aus der ESV
    Dann hat die ESV auch die Anfrage GET /api/v1/funktionaere/2027 bekommen
    Und auf dem Rechner ist kein Name eines Lizenzträgers im Klartext gespeichert

  @esv15-1.5a @gegenstandslos
  Szenario: Ohne eigene Aufstiegsberechnung lädt das Programm keine Aufstiegstabelle
    TSO 2027 E 8.3.1: Aufstiegsplätze und Aufstiegspunkte ermittelt nur noch die ESV. Die neuere Regel geht vor.
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann enthält kein Starter der Ergebnisdatei Punkte oder Platzierungen für den Aufstieg
    Und die ESV wurde nie nach der Aufstiegstabelle gefragt

  @esv15-1.5b
  Szenario: Das Endergebnis geht an die ESV
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann ist das Ergebnis gesendet und die Antwort der ESV wird angezeigt
    Und die ESV hat ein Endergebnis zu Turnier 9001 bekommen
    Und die Tänze stehen in der Reihenfolge des Turniers
    Und Platz 1 hat Startnummer 1 und Platz 6 hat Startnummer 6

  @esv15-1.5b
  Szenario: Lehnt die ESV das Endergebnis ab, steht ihr Grund am Bildschirm
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und das Turnier ist gelaufen und abgeschlossen
    Und die ESV antwortet mit Fehler 604
    Wenn ich das Ergebnis an die ESV sende
    Dann ist nichts gesendet
    Und der Status nennt den Grund der ESV: „Die ESV hält das Ergebnis für unvollständig“

  @esv15-1.6
  Szenario: Ausgefallene Turniere werden gesammelt gemeldet
    Angenommen eine Veranstaltung aus der ESV
    Und das Turnier „Hauptgruppe D Standard“ fällt aus
    Und das Turnier „Hauptgruppe C Latein“ fällt am Folgetag aus
    Wenn ich die ausgefallenen Turniere melde
    Dann nennt das Programm beide Turniere mit ihrem Tag
    Und die ESV hat Ausfallmeldungen zu den Turnieren 9001 und 9002 bekommen
    Und es ist kein Ausfall mehr offen

  @esv15-1.6
  Szenario: Nach dem Endergebnis werden offene Ausfälle desselben Tages angeboten
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und das Turnier „Hauptgruppe C Latein“ fällt aus
    Und das Turnier „Hauptgruppe D Standard“ ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann fragt das Programm nach den ausgefallenen Turnieren
    Und die ESV hat eine Ausfallmeldung zu Turnier 9002 bekommen

  @esv15-1.7 @gegenstandslos
  Szenario: Digitale Wertungszettel gehen nicht an die ESV
    Freiwilliger Punkt, nicht angeboten: Das Schema der Wertungszettel ist nicht veröffentlicht. Die Zettel gibt es als Ausdruck.
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann ist das Ergebnis gesendet und die Antwort der ESV wird angezeigt
    Und die ESV hat nur das Ergebnis bekommen

  @esv15-1.8
  Szenario: Kennwort und Kennschlüssel stehen nicht in den Einstellungen
    Wenn ich den Zugang zur ESV eintrage, prüfe und speichere
    Dann nimmt die ESV die Zugangsdaten an
    Und in den gespeicherten Einstellungen stehen weder Kennwort noch Kennschlüssel

  @esv15-1.9
  Szenario: Vor einem Hoffnungslauf ist der Upload gesperrt
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und die nächste Runde ist ein Hoffnungslauf ohne die Besten der Vorrunde
    Wenn ich das Ergebnis an die ESV sende
    Dann ist nichts gesendet
    Und das Programm nennt als Grund „Hoffnungsrunde“
    Und die ESV hat kein Ergebnis bekommen

  @esv15-1.9
  Szenario: Mit einer gewöhnlichen Folgerunde ist der Upload frei
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und die Vorrunde ist gewertet und die Endrunde angelegt
    Dann ist der Upload nicht gesperrt

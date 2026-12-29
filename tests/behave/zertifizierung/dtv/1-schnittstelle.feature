# language: de
@dtv
Funktionalität: DTV 1 – Datenaustausch mit der ESV
  Zertifizierungsanforderungen Turniersoftware des DTV, Kapitel 1.
  Die ESV ist nachgebaut (esv_testserver); alle Namen sind erfunden.

  @dtv-1.1
  Szenario: Turniere werden über die Veranstaltungsschnittstelle angelegt
    Angenommen eine Veranstaltung aus der ESV
    Dann hat das Turnier „Hauptgruppe D Standard“ die ESV-Nummer 9001
    Und die ESV wurde gefragt: GET /api/v1/turniere/4711

  @dtv-1.1
  Szenario: Ein von Hand angelegtes Turnier bezieht keine Startliste
    Angenommen der Zugang zur ESV ist eingerichtet
    Und eine von Hand angelegte Veranstaltung mit der Turniernummer 9001
    Wenn ich die Startliste aus der ESV aktualisiere
    Dann lehnt das Programm ab
    Und die ESV hat keine Anfrage bekommen

  @dtv-1.1
  Szenario: Ein von Hand angelegtes Turnier lädt kein Ergebnis hoch
    Angenommen der Zugang zur ESV ist eingerichtet
    Und eine von Hand angelegte Veranstaltung mit der Turniernummer 9001
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann ist nichts gesendet
    Und die ESV hat keine Anfrage bekommen

  @dtv-1.1
  Szenario: Die Kopie eines ESV-Turniers gilt als von Hand angelegt
    Angenommen eine Veranstaltung aus der ESV
    Wenn ich das Turnier „Hauptgruppe D Standard“ dupliziere
    Und ich das Ergebnis der Kopie an die ESV sende
    Dann ist nichts gesendet

  @dtv-1.2
  Szenario: Jeder Download überschreibt die gespeicherten Daten
    Angenommen eine Veranstaltung aus der ESV
    Und in der ESV heißt „Muster“ jetzt „Mustermann“
    Wenn ich die Startliste aus der ESV aktualisiere
    Dann gibt es im Programm den Nachnamen „Mustermann“
    Und es gibt im Programm keinen Nachnamen „Muster“

  @dtv-1.2.1
  Szenario: Der Status der Startliste wird gespeichert
    Angenommen eine Veranstaltung aus der ESV
    Dann ist der gespeicherte Meldestand 1
    Wenn der Meldestand in der ESV auf 2 wechselt
    Und ich die Startliste aus der ESV aktualisiere
    Dann ist der gespeicherte Meldestand 2
    Wenn ich die Veranstaltung speichere und wieder öffne
    Dann ist der gespeicherte Meldestand 2

  @dtv-1.2.2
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

  @dtv-1.2.3
  Szenario: Auch entschuldigte Starter werden importiert
    Angenommen eine Veranstaltung aus der ESV
    Dann steht „Probe“ im Turnier „Hauptgruppe C Latein“ als abgemeldet

  @dtv-1.2.3
  Szenario: „Entschuldigt“ im Programm hat Vorrang vor „anwesend“ aus der ESV
    Angenommen eine Veranstaltung aus der ESV
    Und ich melde „Muster“ im Turnier „Hauptgruppe D Standard“ ab
    Wenn ich die Startliste aus der ESV aktualisiere
    Dann steht „Muster“ im Turnier „Hauptgruppe D Standard“ als abgemeldet

  @dtv-1.2.4
  Szenario: Meldungen mit Startsperre werden beim Anlegen entfernt
    Angenommen eine Veranstaltung aus der ESV
    Dann ist „Nirgends“ im Turnier „Hauptgruppe C Latein“ nicht gemeldet

  @dtv-1.2.4
  Szenario: Meldungen mit Startsperre werden beim erneuten Laden entfernt
    Angenommen eine Veranstaltung aus der ESV
    Und die ESV setzt für „Probe“ in Turnier 9001 eine Startsperre
    Wenn ich die Startliste aus der ESV aktualisiere
    Dann ist „Probe“ im Turnier „Hauptgruppe D Standard“ nicht gemeldet

  @dtv-1.2.5
  Szenario: Die Verwarnung wegen Schrittbegrenzung steht je Turnierart am Paar
    Angenommen die ESV führt für „Muster“ in Standard eine Verwarnung wegen Schrittbegrenzung
    Und eine Veranstaltung aus der ESV
    Dann ist „Muster“ in Standard wegen Schrittbegrenzung verwarnt
    Aber „Muster“ ist in Latein nicht wegen Schrittbegrenzung verwarnt

  @dtv-1.2.6
  Szenario: Die höhere Startklasse eines Doppelstarters bleibt am Paar
    Angenommen eine Veranstaltung aus der ESV
    Dann hat „Muster“ laut Startbuch in Standard die Klasse D
    Und „Muster“ hat laut Startbuch in Latein die Klasse C

  @dtv-1.2.9
  Szenario: Stammdaten aus der ESV sind nicht bearbeitbar
    Angenommen eine Veranstaltung aus der ESV
    Dann lassen sich der Name des Starters „Muster“ und die Turniernummer nicht ändern
    Und bei den Wertungsrichtern sind Name und Verein gesperrt

  @dtv-1.2.9
  Szenario: Ohne ESV bleiben die Stammdaten bearbeitbar
    Angenommen eine von Hand angelegte Veranstaltung mit der Turniernummer 9001
    Dann lassen sich der Name des Starters „Muster1“ und die Turniernummer ändern

  @dtv-1.4
  Szenario: Lizenzträger kommen mit der Startliste und liegen verschlüsselt auf dem Rechner
    Angenommen eine Veranstaltung aus der ESV
    Dann hat die ESV auch die Anfrage GET /api/v1/funktionaere/2027 bekommen
    Und auf dem Rechner ist kein Name eines Lizenzträgers im Klartext gespeichert

  @dtv-1.4.1
  Szenario: Lizenzträger lassen sich nur über die vollständige Nummer finden
    Angenommen eine Veranstaltung aus der ESV
    Wenn ich den Lizenzträger „DE100000001“ suche
    Dann zeigt die Suche „Ahorn“

  @dtv-1.4.1
  Szenariogrundriss: Die Suche nach <eingabe> ist nicht möglich
    Angenommen eine Veranstaltung aus der ESV
    Wenn ich den Lizenzträger „<eingabe>“ suche
    Dann zeigt die Suche „vollständige DE-Nummer“
    Und die Suche zeigt nicht „DE100000001“

    Beispiele:
      | eingabe    |
      | Ahorn      |
      | Anna Ahorn |
      | DE1000     |

  @dtv-1.4.2
  Szenariogrundriss: Warnung, wenn <rolle> keine Turnierleiterlizenz hat
    Angenommen eine Veranstaltung aus der ESV
    Und ein Funktionär ohne Turnierleiterlizenz
    Wenn ich diesen Funktionär als <rolle> eintrage
    Dann warnt das Programm vor der fehlenden Turnierleiterlizenz

    Beispiele:
      | rolle         |
      | Turnierleiter |
      | Beisitzer     |
      | Chairperson   |

  @dtv-1.4.2
  Szenario: Mit Turnierleiterlizenz warnt das Programm nicht
    Angenommen eine Veranstaltung aus der ESV
    Und ein Funktionär mit Turnierleiterlizenz
    Wenn ich diesen Funktionär als Turnierleiter eintrage
    Dann warnt das Programm nicht

  @dtv-1.5 @offen
  Szenario: Aufstiegstabelle laden
    Wartet auf den DTV: Ab 2027 ermittelt nur noch die ESV die Aufstiege (TSO E 8.3.1).
    Angenommen eine Veranstaltung aus der ESV
    Dann ist die Aufstiegstabelle geladen

  @dtv-1.6
  Szenariogrundriss: Das Endergebnis geht an die ESV, Schnittstelle <fassung>
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle <fassung>
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann ist das Ergebnis gesendet und die Antwort der ESV wird angezeigt
    Und die ESV hat ein Endergebnis zu Turnier 9001 bekommen
    Und die Tänze stehen in der Reihenfolge des Turniers
    Und Platz 1 hat Startnummer 1 und Platz 6 hat Startnummer 6

    Beispiele:
      | fassung |
      | 1.6.2   |
      | 2.0.0   |

  @dtv-1.6
  Szenario: Lehnt die ESV das Endergebnis ab, steht ihr Grund am Bildschirm
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und das Turnier ist gelaufen und abgeschlossen
    Und die ESV antwortet mit Fehler 604
    Wenn ich das Ergebnis an die ESV sende
    Dann ist nichts gesendet
    Und der Status nennt den Grund der ESV: „Die ESV hält das Ergebnis für unvollständig“

  @dtv-1.7.1
  Szenario: Ein Zwischenergebnis ist nicht als Endergebnis gekennzeichnet
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und die Vorrunde ist gewertet und die Endrunde angelegt
    Wenn ich das Ergebnis an die ESV sende
    Dann ist das Ergebnis gesendet und die Antwort der ESV wird angezeigt
    Und die ESV hat ein Zwischenergebnis zu Turnier 9001 bekommen

  @dtv-1.7.2
  Szenario: Vor einem Hoffnungslauf ist der Upload gesperrt
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und die nächste Runde ist ein Hoffnungslauf ohne die Besten der Vorrunde
    Wenn ich das Ergebnis an die ESV sende
    Dann ist nichts gesendet
    Und das Programm nennt als Grund „Hoffnungsrunde“
    Und die ESV hat kein Ergebnis bekommen

  @dtv-1.6
  Szenario: Ein Ergebnis mit absoluter Wertung geht als Punktsumme an die ESV
    Annahme, bis die ESV den Aufbau bestätigt: Wertungstyp JS, je Starter die Summe über alle Tänze.
    Angenommen der Zugang zur ESV ist eingerichtet
    Und ein gelaufenes Finale einer WDSF-Weltmeisterschaft nach AJS 3.0
    Und das Turnier stammt als Nummer 9001 aus der ESV und ist abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann ist das Ergebnis gesendet und die Antwort der ESV wird angezeigt
    Und jeder Starter hat bei der ESV seine Punktsumme aus der Rechentabelle

  @dtv-1.6
  Szenariogrundriss: Ohne gültige Programmlizenz geht kein Ergebnis an die ESV: Lizenz <lizenz>
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und das Turnier ist gelaufen und abgeschlossen
    Und die Programmlizenz <lizenz>
    Wenn ich das Ergebnis an die ESV sende
    Dann ist nichts gesendet
    Und das Programm verlangt eine Programmlizenz mit dem Modul DTV
    Und die ESV hat keine Anfrage bekommen

    Beispiele:
      | lizenz                          |
      | fehlt                           |
      | hat nur das Modul WDSF          |
      | endet am Tag vor dem Turnier    |
      | beginnt am Tag nach dem Turnier |
      | ist gefälscht                   |

  @dtv-1.6
  Szenario: Die Programmlizenz muss nur am Turniertag gelten
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und das Turnier ist gelaufen und abgeschlossen
    Und die Programmlizenz gilt nur am Turniertag
    Wenn ich das Ergebnis an die ESV sende
    Dann ist das Ergebnis gesendet und die Antwort der ESV wird angezeigt

  @dtv-1.7.2
  Szenario: Mit einer gewöhnlichen Folgerunde ist der Upload frei
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und die Vorrunde ist gewertet und die Endrunde angelegt
    Dann ist der Upload nicht gesperrt

  @dtv-1.8
  Szenario: Ausgefallene Turniere werden gesammelt gemeldet
    Angenommen eine Veranstaltung aus der ESV
    Und das Turnier „Hauptgruppe D Standard“ fällt aus
    Und das Turnier „Hauptgruppe C Latein“ fällt am Folgetag aus
    Wenn ich die ausgefallenen Turniere melde
    Dann nennt das Programm beide Turniere mit ihrem Tag
    Und die ESV hat Ausfallmeldungen zu den Turnieren 9001 und 9002 bekommen
    Und es ist kein Ausfall mehr offen

  @dtv-1.8
  Szenario: Ohne Programmlizenz geht keine Ausfallmeldung an die ESV
    Angenommen eine Veranstaltung aus der ESV
    Und das Turnier „Hauptgruppe D Standard“ fällt aus
    Und die Programmlizenz fehlt
    Wenn ich die ausgefallenen Turniere melde
    Dann verweigert das Programm die Ausfallmeldung ohne Programmlizenz
    Und die ESV hat keine Anfrage bekommen

  @dtv-1.8
  Szenario: Nach dem Endergebnis werden offene Ausfälle desselben Tages angeboten
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und das Turnier „Hauptgruppe C Latein“ fällt aus
    Und das Turnier „Hauptgruppe D Standard“ ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann fragt das Programm nach den ausgefallenen Turnieren
    Und die ESV hat eine Ausfallmeldung zu Turnier 9002 bekommen

  @dtv-1.9.1 @gegenstandslos
  Szenario: Digitale Wertungsrichterzettel werden nicht hochgeladen
    Der Upload (1.9) ist freiwillig. Weil das Programm ihn nicht anbietet, gibt es nichts zu koppeln.
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann hat die ESV keinen Wertungsrichterzettel bekommen

  @dtv-1.10
  Szenario: Kennwort und Kennschlüssel stehen nicht in den Einstellungen
    Wenn ich den Zugang zur ESV eintrage, prüfe und speichere
    Dann nimmt die ESV die Zugangsdaten an
    Und in den gespeicherten Einstellungen stehen weder Kennwort noch Kennschlüssel

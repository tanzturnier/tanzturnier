# language: de
@esv15
Funktionalität: ESV Stufe 2, Fassung 1.6, 2 und 3 – Datenverarbeitung und Ergebnis
  Anforderungen zur ESV-Zertifizierung, 25.03.2015 (docs/anforderungen-esv-2015.md). Die ESV ist nachgebaut.

  @esv15-2.1
  Szenario: Die Turnier-ID wird gespeichert und übertragen
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich die Veranstaltung speichere und wieder öffne
    Und ich das Ergebnis an die ESV sende
    Dann hat die ESV ein Endergebnis zu Turnier 9001 bekommen

  @esv15-2.1
  Szenario: Ein kombiniertes Turnier nennt beide IDs, beide Platzierungen und die ursprüngliche Startgruppe
    Angenommen zwei ESV-Turniere, Jugend D und Hauptgruppe D, kombiniert gelaufen
    Wenn ich das Ergebnis von Turnier 9001 an die ESV sende
    Dann nennt das Ergebnis das kombinierte Turnier 9002
    Und jeder Starter hat einen Platz im Gesamtfeld und einen Platz im eigenen Turnier
    Und jeder Starter ist mit der Startgruppe „Hgr“ gemeldet
    Wenn ich das Ergebnis von Turnier 9002 an die ESV sende
    Dann nennt das Ergebnis das kombinierte Turnier 9001
    Und jeder Starter ist mit der Startgruppe „Jug“ gemeldet

  @esv15-2.2 @offen
  Szenario: Punkte und Platzierungen nur bei Laufzettelpaaren ändern
    Wartet auf den DTV: Aufstiegsdaten führt ab 2027 nur die ESV. Das Startbuch wird nur angezeigt.
    Angenommen eine Veranstaltung aus der ESV
    Dann lassen sich Punkte und Platzierungen eines Laufzettelpaares ändern

  @esv15-2.3 @gegenstandslos
  Szenario: Es gibt keine Ausgabe von Punkten, auch nicht ohne Aufstiegsziel
    Das Programm rechnet keine Aufstiegspunkte, es gibt weder Maske noch Ausgabe.
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann enthält kein Starter der Ergebnisdatei Punkte oder Platzierungen für den Aufstieg

  @esv15-2.4 @offen
  Szenario: BSW-Paare nach dem Aufstieg auf entschuldigt setzen
    Wartet auf den DTV: hängt an der Aufstiegsberechnung.
    Angenommen eine Veranstaltung aus der ESV
    Dann ist ein aufgestiegenes BSW-Paar in dieser Turnierart entschuldigt

  @esv15-2.5
  Szenario: Verwarnung und Disqualifikation wegen Schrittbegrenzung
    Angenommen eine Vorrunde mit 8 Paaren steht zur Wertung an
    Wenn ich Startnummer 13 wegen Schrittbegrenzung verwarne
    Und ich Startnummer 14 wegen Schrittbegrenzung disqualifiziere
    Dann ist für Startnummer 13 eine Verwarnung vermerkt
    Und Startnummer 14 ist disqualifiziert

  @esv15-2.5
  Szenario: Die zweite Verwarnung in derselben Turnierart führt zur Disqualifikation
    Angenommen eine Vorrunde mit 8 Paaren steht zur Wertung an
    Und Startnummer 13 ist in einem anderen Standardturnier der Veranstaltung schon verwarnt
    Wenn ich Startnummer 13 wegen Schrittbegrenzung verwarne und die Rückfrage bejahe
    Dann hat das Programm auf die zweite Verwarnung hingewiesen
    Und Startnummer 13 ist disqualifiziert

  @esv15-2.5
  Szenario: Eine Verwarnung in der anderen Turnierart zählt nicht mit
    Angenommen eine Vorrunde mit 8 Paaren steht zur Wertung an
    Und Startnummer 13 ist in einem Lateinturnier der Veranstaltung schon verwarnt
    Wenn ich Startnummer 13 wegen Schrittbegrenzung verwarne
    Dann ist für Startnummer 13 eine Verwarnung vermerkt

  @esv15-2.6 @offen
  Szenario: Laufzettelpaar im Check-in anzeigen und Aufstiegsdaten bearbeiten
    Wartet auf den DTV: hängt an der Aufstiegsberechnung.
    Angenommen eine Veranstaltung aus der ESV
    Dann zeigt der Check-in das Laufzettelpaar

  @esv15-2.7
  Szenario: Abweichende Klasse laut Startbuch hält den Turnierstart an
    Angenommen eine Veranstaltung aus der ESV
    Und „Probe“ hat laut Startbuch in Standard die Klasse C bekommen
    Wenn ich das Turnier „Hauptgruppe D Standard“ beginne und die Rückfrage verneine
    Dann erscheint die Warnung im vorgegebenen Wortlaut mit „Probe“
    Und das Turnier hat nicht begonnen

  @esv15-2.7
  Szenario: Stimmen die Klassen, beginnt das Turnier ohne Warnung
    Angenommen eine Veranstaltung aus der ESV
    Wenn ich das Turnier „Hauptgruppe D Standard“ beginne und die Rückfrage verneine
    Dann erscheint keine Warnung zum Startbuch
    Und das Turnier hat begonnen

  @esv15-3.1 @esv15-3.2 @gegenstandslos
  Szenario: Paare ohne Ziel und höherklassige Doppelstarter bekommen keine Punkte
    Das Programm vergibt an niemanden Punkte.
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und Startnummer 1 hat laut Startbuch kein Aufstiegsziel
    Und Startnummer 2 startet in Latein in einer höheren Klasse
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann enthält kein Starter der Ergebnisdatei Punkte oder Platzierungen für den Aufstieg
    Und das Startbuch der Starter ist unverändert

  @esv15-3.3 @offen
  Szenario: Punkte, Platzierungen und Aufstieg nach jeder Runde bestimmen und vererben
    Wartet auf den DTV: Ab 2027 ermittelt nur noch die ESV die Aufstiege (TSO E 8.3.1).
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und das Turnier ist gelaufen und abgeschlossen
    Dann hat der Sieger neue Punkte im Startbuch

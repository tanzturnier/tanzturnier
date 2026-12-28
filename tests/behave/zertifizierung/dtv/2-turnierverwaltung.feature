# language: de
@dtv
Funktionalität: DTV 2 – Turnierverwaltung
  Zertifizierungsanforderungen Turniersoftware des DTV, Kapitel 2.

  @dtv-2.1
  Szenario: Die Turnier-ID wird gespeichert und übertragen
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich die Veranstaltung speichere und wieder öffne
    Und ich das Ergebnis an die ESV sende
    Dann hat die ESV ein Endergebnis zu Turnier 9001 bekommen

  @dtv-2.1 @dtv-2.1.1
  Szenario: Ein kombiniertes Turnier nennt beide IDs, beide Platzierungen und die ursprüngliche Startgruppe
    Angenommen zwei ESV-Turniere, Jugend D und Hauptgruppe D, kombiniert gelaufen
    Wenn ich das Ergebnis von Turnier 9001 an die ESV sende
    Dann nennt das Ergebnis das kombinierte Turnier 9002
    Und jeder Starter hat einen Platz im Gesamtfeld und einen Platz im eigenen Turnier
    Und jeder Starter ist mit der Startgruppe „Hgr“ gemeldet
    Wenn ich das Ergebnis von Turnier 9002 an die ESV sende
    Dann nennt das Ergebnis das kombinierte Turnier 9001
    Und jeder Starter ist mit der Startgruppe „Jug“ gemeldet

  @dtv-2.2 @offen
  Szenario: Punkte und Platzierungen nur bei Laufzettelpaaren ändern
    Wartet auf den DTV: Aufstiegsdaten führt ab 2027 nur die ESV. Das Startbuch wird nur angezeigt.
    Angenommen eine Veranstaltung aus der ESV
    Dann lassen sich Punkte und Platzierungen eines Laufzettelpaares ändern

  @dtv-2.3 @gegenstandslos
  Szenario: Es gibt keine Ausgabe von Punkten, auch nicht ohne Aufstiegsziel
    Das Programm rechnet keine Aufstiegspunkte, es gibt weder Maske noch Ausgabe.
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann enthält kein Starter der Ergebnisdatei Punkte oder Platzierungen für den Aufstieg

  @dtv-2.4 @offen
  Szenario: BSW-Paare nach dem Aufstieg auf entschuldigt setzen
    Wartet auf den DTV: hängt an der Aufstiegsberechnung.
    Angenommen eine Veranstaltung aus der ESV
    Dann ist ein aufgestiegenes BSW-Paar in dieser Turnierart entschuldigt

  @dtv-2.5
  Szenario: Verwarnung und Disqualifikation wegen Schrittbegrenzung
    Angenommen eine Vorrunde mit 8 Paaren steht zur Wertung an
    Wenn ich Startnummer 13 wegen Schrittbegrenzung verwarne
    Und ich Startnummer 14 wegen Schrittbegrenzung disqualifiziere
    Dann ist für Startnummer 13 eine Verwarnung vermerkt
    Und Startnummer 14 ist disqualifiziert

  @dtv-2.5
  Szenario: Die zweite Verwarnung in derselben Turnierart führt zur Disqualifikation
    Angenommen eine Vorrunde mit 8 Paaren steht zur Wertung an
    Und Startnummer 13 ist in einem anderen Standardturnier der Veranstaltung schon verwarnt
    Wenn ich Startnummer 13 wegen Schrittbegrenzung verwarne und die Rückfrage bejahe
    Dann hat das Programm auf die zweite Verwarnung hingewiesen
    Und Startnummer 13 ist disqualifiziert

  @dtv-2.5
  Szenario: Eine Verwarnung in der anderen Turnierart zählt nicht mit
    Angenommen eine Vorrunde mit 8 Paaren steht zur Wertung an
    Und Startnummer 13 ist in einem Lateinturnier der Veranstaltung schon verwarnt
    Wenn ich Startnummer 13 wegen Schrittbegrenzung verwarne
    Dann ist für Startnummer 13 eine Verwarnung vermerkt

  @dtv-2.5
  Szenario: Disqualifikation in der Ergebnisdatei
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und das Turnier ist gelaufen, Startnummer 8 wurde in der Vorrunde disqualifiziert
    Wenn ich das Ergebnis an die ESV sende
    Dann ist Startnummer 8 in der Ergebnisdatei disqualifiziert

  @dtv-2.6.1 @offen
  Szenario: Laufzettelpaar im Check-in anzeigen und Aufstiegsdaten bearbeiten
    Wartet auf den DTV: hängt an der Aufstiegsberechnung.
    Angenommen eine Veranstaltung aus der ESV
    Dann zeigt der Check-in das Laufzettelpaar

  @dtv-2.7
  Szenario: Abweichende Klasse laut Startbuch hält den Turnierstart an
    Angenommen eine Veranstaltung aus der ESV
    Und „Probe“ hat laut Startbuch in Standard die Klasse C bekommen
    Wenn ich das Turnier „Hauptgruppe D Standard“ beginne und die Rückfrage verneine
    Dann erscheint die Warnung im vorgegebenen Wortlaut mit „Probe“
    Und das Turnier hat nicht begonnen

  @dtv-2.7
  Szenario: Stimmen die Klassen, beginnt das Turnier ohne Warnung
    Angenommen eine Veranstaltung aus der ESV
    Wenn ich das Turnier „Hauptgruppe D Standard“ beginne und die Rückfrage verneine
    Dann erscheint keine Warnung zum Startbuch
    Und das Turnier hat begonnen

  @dtv-2.8
  Szenariogrundriss: Andere Veranstaltung <wann>
    Angenommen im Veranstaltungsordner liegt „Pfingstturnier“ vom 13.03.2027 bis zum 14.03.2027
    Wenn ich eine Veranstaltung für den <tag> anlege
    Dann erscheint <warnung> vor der anderen Veranstaltung

    Beispiele:
      | wann                | tag        | warnung       |
      | am Folgetag         | 15.03.2027 | eine Warnung  |
      | am Vortag           | 12.03.2027 | eine Warnung  |
      | zwei Tage danach    | 16.03.2027 | keine Warnung |

  @dtv-2.8
  Szenario: Eine mehrtägige Veranstaltung ist eine Datei
    Angenommen eine Veranstaltung aus der ESV
    Und das Turnier „Hauptgruppe C Latein“ ist am Folgetag
    Wenn ich die Veranstaltung speichere und wieder öffne
    Dann hat die Veranstaltung Turniere an 2 Tagen

  @dtv-2.9
  Szenario: Startbuchdaten kommen beim Arbeitsplatz im Netz an
    Angenommen eine gespeicherte Veranstaltung, die ein Arbeitsplatz im Netz mitliest
    Wenn am Hauptrechner für „Muster1“ in Standard 77 Punkte und eine Verwarnung eingetragen werden
    Dann zeigt der Arbeitsplatz für „Muster1“ dieselben Startbuchdaten

  @dtv-2.9 @offen
  Szenario: Startbuchdaten nach jedem Turnier fortschreiben und im Netz verteilen
    Wartet auf den DTV: Verteilt wird, was im Startbuch steht; fortgeschrieben wird es ab 2027 nur in der ESV.
    Angenommen eine Veranstaltung aus der ESV
    Dann sind die Punkte nach dem Turnier an allen Arbeitsplätzen aktuell

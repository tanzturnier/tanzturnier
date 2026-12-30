# language: de
@esv15
Funktionalität: ESV Stufe 2, Fassung 1.6, 4 – Ausdrucke
  Anforderungen zur ESV-Zertifizierung, 25.03.2015 (docs/anforderungen-esv-2015.md). Die ESV ist nachgebaut.

  @esv15-4.1
  Szenario: Korrigierte Startliste
    Angenommen ein Turnier mit 8 Paaren, Startnummer 18 fehlt unentschuldigt
    Wenn ich „Korrigierte Startliste“ drucke
    Dann stehen dort die Startnummern 11 bis 17 als startend
    Und Startnummer 18 steht unter „Nicht startend“

  @esv15-4.1 @offen
  Szenario: Korrigierte Startliste mit Punkten, Platzierungen, fehlendem Rest und „LZ“
    Wartet auf den DTV: Aufstiegsdaten führt ab 2027 nur die ESV.
    Angenommen eine Veranstaltung aus der ESV
    Dann nennt die korrigierte Startliste Punkte und „LZ“

  @esv15-4.2
  Szenario: Ergebnis nach der Runde und nach dem Turnier
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Wenn ich „Ausgeschiedene Paare“ der 1. Runde drucke
    Dann stehen dort die Startnummern 17 und 18 mit dem Platz „7.–8.“
    Wenn ich „Ergebnisliste“ drucke
    Dann steht dort Startnummer 11 mit dem Platz „1.“

  @esv15-4.2 @offen
  Szenario: Ergebnis nach jeder Runde mit Punkten, Platzierung und Aufstieg
    Wartet auf den DTV: Aufstiegsdaten führt ab 2027 nur die ESV.
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Dann nennt die Ergebnisliste die Punkte für den Aufstieg

  @esv15-4.3 @offen
  Szenario: Laufzettel automatisch mit dem Ergebnis drucken
    Wartet auf den DTV: Beispiel-Layout und die Regelung ab 2027 fehlen.
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Dann gibt es Laufzettel zum Drucken

  @esv15-4.4 @offen
  Szenario: Checksummen für Turnierleiter, Beisitzer und Chairperson drucken
    Der Entwurf 2.0.0 von 2017 verbietet den Ausdruck, dem folgt das Programm. Frage an den DTV.
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Dann gibt es einen Zettel mit den Checksummen

  @esv15-4.5
  Szenario: Verwarnung wegen Schrittbegrenzung auf „Qualifizierte Paare“
    Angenommen eine Vorrunde mit 8 Paaren steht zur Wertung an
    Und ich Startnummer 13 wegen Schrittbegrenzung verwarne
    Und die Runde ist gewertet, 6 Paare kommen weiter
    Wenn ich „Qualifizierte Paare“ der 1. Runde drucke
    Dann steht dort ein Hinweis auf die Verwarnung von Startnummer 13 wegen Schrittbegrenzung

  @esv15-4.6
  Szenario: Wertungsrichterzettel mit Turniernummer, Runde, DTV-ID und Kreuzvorgabe
    Angenommen eine Vorrunde mit 8 Paaren steht zur Wertung an
    Wenn ich „Wertungsrichterzettel“ der 1. Runde drucke
    Dann gibt es für jeden der 5 Wertungsrichter einen Zettel
    Und am oberen Rand stehen Turniernummer 9001, die Runde und die DTV-ID des Wertungsrichters
    Und der Zettel nennt die verlangte Zahl der Kreuze

  @esv15-4.7 @esv15-4.8 @gegenstandslos
  Szenario: Listen und Exporte enthalten keine Aufstiegsangaben
    Das Programm rechnet keine Aufstiege, darum gibt es nichts wegzulassen.
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und das Turnier ist gelaufen und abgeschlossen
    Dann nennt weder die Ergebnisliste noch der HTML-Export Aufstiegspunkte

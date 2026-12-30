# language: de
@dtv
Funktionalität: DTV 4 – Ausdrucke
  Zertifizierungsanforderungen Turniersoftware des DTV, Kapitel 4.

  @dtv-4.1
  Szenario: Korrigierte Startliste
    Angenommen ein Turnier mit 8 Paaren, Startnummer 18 fehlt unentschuldigt
    Wenn ich „Korrigierte Startliste“ drucke
    Dann stehen dort die Startnummern 11 bis 17 als startend
    Und Startnummer 18 steht unter „Nicht startend“

  @dtv-4.1
  Szenario: Die korrigierte Startliste kommt ohne Aufstiegsdaten
    TSO 2027 E 8.3.1: Aufstiegsplätze und Aufstiegspunkte ermittelt nur noch die ESV. Die neuere Regel geht vor.
    Angenommen eine Veranstaltung aus der ESV
    Dann nennt die korrigierte Startliste weder Punkte noch „LZ“

  @dtv-4.2
  Szenario: Ergebnis nach der Runde und nach dem Turnier
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Wenn ich „Ausgeschiedene Paare“ der 1. Runde drucke
    Dann stehen dort die Startnummern 17 und 18 mit dem Platz „7.–8.“
    Wenn ich „Ergebnisliste“ drucke
    Dann steht dort Startnummer 11 mit dem Platz „1.“

  @dtv-4.2
  Szenario: Das Ergebnis kommt ohne Aufstiegsdaten
    TSO 2027 E 8.3.1: Aufstiegsplätze und Aufstiegspunkte ermittelt nur noch die ESV. Die neuere Regel geht vor.
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Dann nennt weder die Ergebnisliste noch der HTML-Export Aufstiegspunkte

  @dtv-4.3 @gegenstandslos
  Szenario: Laufzettel entfallen, weil nur die ESV Aufstiegsdaten führt
    TSO 2027 E 8.3.1: Aufstiegsplätze und Aufstiegspunkte ermittelt nur noch die ESV. Die neuere Regel geht vor.
    Angenommen ein ESV-Turnier mit 8 Paaren
    Wenn das Turnier läuft und abgeschlossen wird
    Dann ist das Startbuch der Starter unverändert wie aus der ESV

  @dtv-4.4
  Szenario: Für DTV-Turniere gibt es keinen Prüfsummenzettel
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Dann nennt kein Ausdruck des Turniers eine Prüfsumme

  @dtv-4.5
  Szenario: Verwarnung wegen Schrittbegrenzung auf „Qualifizierte Paare“
    Angenommen eine Vorrunde mit 8 Paaren steht zur Wertung an
    Und ich Startnummer 13 wegen Schrittbegrenzung verwarne
    Und die Runde ist gewertet, 6 Paare kommen weiter
    Wenn ich „Qualifizierte Paare“ der 1. Runde drucke
    Dann steht dort ein Hinweis auf die Verwarnung von Startnummer 13 wegen Schrittbegrenzung

  @dtv-4.6
  Szenario: Wertungsrichterzettel mit Turniernummer, Runde, DTV-ID und Kreuzvorgabe
    Angenommen eine Vorrunde mit 8 Paaren steht zur Wertung an
    Wenn ich „Wertungsrichterzettel“ der 1. Runde drucke
    Dann gibt es für jeden der 5 Wertungsrichter einen Zettel
    Und am oberen Rand stehen Turniernummer 9001, die Runde und die DTV-ID des Wertungsrichters
    Und der Zettel nennt die verlangte Zahl der Kreuze

  @dtv-4.7 @dtv-4.8 @gegenstandslos
  Szenario: Listen und Exporte enthalten keine Aufstiegsangaben
    Das Programm rechnet keine Aufstiege, darum gibt es nichts wegzulassen.
    Angenommen ein ESV-Turnier mit 8 Paaren
    Und das Turnier ist gelaufen und abgeschlossen
    Dann nennt weder die Ergebnisliste noch der HTML-Export Aufstiegspunkte

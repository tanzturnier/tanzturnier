# language: de
@dtv14
Funktionalität: DTV 2014, 3 – Ausdrucke

  @dtv14-3.1
  Szenario: Deckblatt mit Turnierleiter, Beisitzer und Wertungsrichtern
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Wenn ich „Deckblatt“ drucke
    Dann nennt das Deckblatt Turnierleiter, Beisitzer und alle 5 Wertungsrichter

  @dtv14-3.1
  Szenario: Deckblatt mit Chairperson
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Wenn ich „Deckblatt“ drucke
    Dann nennt das Deckblatt die Chairperson

  @dtv14-3.2
  Szenario: Startliste
    Angenommen ein DTV-Turnier mit 8 Paaren
    Wenn ich „Startliste“ drucke
    Dann stehen dort die Startnummern 11 bis 18 mit Namen

  @dtv14-3.3
  Szenario: Qualifizierte Teilnehmer
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Wenn ich „Qualifizierte Paare“ der 1. Runde drucke
    Dann stehen dort die Startnummern 11 bis 16 mit Namen

  @dtv14-3.4
  Szenario: Wertungsrichterzettel mit den Teilnehmern der Runde, Feldern je Tanz und Summe
    Angenommen eine Vorrunde mit 14 Paaren steht zur Wertung an
    Wenn ich „Wertungsrichterzettel“ der 1. Runde drucke
    Dann hat jeder Zettel die Startnummern 11 bis 24, ein leeres Feld je Tanz und eine Zeile für die Summe

  @dtv14-3.5
  Szenario: Rundenauslosung nach Gruppen
    Angenommen eine DTV-Vorrunde mit 24 Paaren steht zur Auslosung
    Wenn ich mit „je Tanz neu“ 3 Gruppen auslose
    Und ich „Rundenauslosung nach Gruppen“ der 1. Runde drucke
    Dann steht dort je Tanz jede Gruppe mit ihren Startnummern

  @dtv14-3.5
  Szenario: Startreihenfolge der Formationen
    Angenommen eine Formationsrunde mit 8 Teams steht zur Auslosung
    Wenn ich die von Hand geloste Startfolge 15, 12, 18, 11, 13, 17, 14, 16 eingebe
    Und ich „Rundenauslosung nach Gruppen“ der 1. Runde drucke
    Dann steht dort die Startfolge 15, 12, 18, 11, 13, 17, 14, 16

  @dtv14-3.6
  Szenario: Ausgeschiedene Teilnehmer mit Plätzen
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Wenn ich „Ausgeschiedene Paare“ der 1. Runde drucke
    Dann stehen dort die Startnummern 17 und 18 mit dem Platz „7.–8.“

  @dtv14-3.6
  Szenario: Ab 2027 vergibt das Programm keine Aufstiegspunkte, die Liste nennt die Plätze
    TSO 2027 E 8.3.1: Aufstiegsplätze und Aufstiegspunkte ermittelt nur noch die ESV. Die neuere Regel geht vor.
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Dann nennt weder die Ergebnisliste noch der HTML-Export Aufstiegspunkte

  @dtv14-3.7
  Szenario: Die Unterlagen zum Turnierbericht
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Dann lässt sich „Turnierbericht“ drucken
    Und lassen sich „Ergebnisliste“, „Korrigierte Startliste“, „Wertungstabelle gesamt“, „Wertungstabelle Endrunde“, „Wertungstabelle Skating“ drucken, jede mit den 6 Startnummern der Endrunde

  @dtv14-3.7
  Szenario: Das berichtigte Programm nennt entschuldigte und unentschuldigte Paare
    Angenommen ein Turnier mit 8 Paaren, Startnummer 17 fehlt entschuldigt und Startnummer 18 unentschuldigt
    Wenn ich „Korrigierte Startliste“ drucke
    Dann steht Startnummer 17 unter „Nicht startend“ als entschuldigt
    Und steht Startnummer 18 unter „Nicht startend“ als unentschuldigt

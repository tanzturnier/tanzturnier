# language: de
@wdsf
Funktionalität: WDSF 2 – Auswertung
  Die Aufgaben stammen aus dem Lehrbuch der WDSF „The Skating System“ (tests/daten/skating).

  @wdsf-2.1 @wdsf-2.2
  Szenario: Regeln 5 bis 8: Alle Einzeltänze des Lehrbuchs ergeben die gedruckten Plätze
    Wenn ich jeden Einzeltanz des Lehrbuchs als Endrunde eingebe
    Dann stimmen alle Plätze mit dem Lehrbuch überein

  @wdsf-2.1 @wdsf-2.2
  Szenario: Regeln 9 bis 11: Alle Endrunden des Lehrbuchs ergeben die gedruckten Gesamtplätze
    Wenn ich jede Endrunde des Lehrbuchs als Turnier eingebe
    Dann stimmen alle Plätze mit dem Lehrbuch überein

  @wdsf-2.1 @offen
  Szenario: Die amtlichen Testfälle der WDSF stimmen
    Die WDSF hat ihre Testfälle für die Zertifizierung noch nicht übergeben.
    Wenn ich die amtlichen Testfälle der WDSF eingebe
    Dann stimmen alle Plätze mit den Testfällen überein

  @wdsf-2.2
  Szenario: Regel 1: In der Vorrunde kreuzt jeder Wertungsrichter die verlangte Zahl der Paare an
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Wenn Wertungsrichter B in einem Tanz 5 statt 6 Paare ankreuzt und absendet
    Dann weist der Turnierrechner die Wertung mit „kreuzzahl“ ab

  @wdsf-2.2
  Szenario: Regeln 2 bis 4: In der Endrunde vergibt jeder Wertungsrichter jeden Platz genau einmal
    Angenommen eine WDSF-Endrunde mit 6 Paaren auf den Geräten
    Wenn Wertungsrichter B den ersten Platz zweimal vergibt und absendet
    Dann weist der Turnierrechner die Wertung mit „plaetze“ ab

  @wdsf-2.3
  Szenario: Sternpaare und Disqualifikation zählen nach den Regeln der WDSF
    Angenommen eine WDSF-Weltmeisterschaft mit 50 Paaren, 4 davon in der Weltrangliste
    Wenn ich die Sternpaare aus der Weltrangliste übernehme
    Und Startnummer 60 in der ersten Runde disqualifiziert wird
    Dann tanzen die Sternpaare die erste Runde nicht mit
    Und Startnummer 60 ist disqualifiziert

  @wdsf-2.3 @offen
  Szenario: Eine Redance lässt sich anlegen
    Nicht gebaut, siehe 5.6: Das Dokument „Competition Management 2025 V2a“ kennt keine Redance mehr.
    Wenn ich nach der ersten Runde eine Redance ansetze
    Dann tanzen nur die nicht qualifizierten Paare

  @wdsf-2.4
  Szenario: Gleich viele Kreuze ergeben denselben Platz
    Angenommen ein gelaufenes WDSF-Turnier mit 9 Paaren
    Dann teilen sich die Startnummern 17 bis 19 den Platz 7
    Und die Plätze 1 bis 6 sind je einmal vergeben

  @wdsf-2.5
  Szenario: Nach jedem Tanz lassen sich alle Einzelkreuze eingeben
    Angenommen ein WDSF-Turnier mit 8 Paaren
    Und die Vorrunde wird ausgelost
    Dann bietet das Programm „Einzelkreuze nach jedem Tanz“ an
    Und jeder Tanz hat für jeden Wertungsrichter und jedes Paar ein eigenes Feld

  @wdsf-2.6
  Szenario: Bei der WDSF gibt es keine Eingabe von Summen
    Angenommen ein WDSF-Turnier mit 8 Paaren
    Und die Vorrunde wird ausgelost
    Dann bietet das Programm nur Eingaben einzelner Kreuze an

  @wdsf-2.6
  Szenario: Zum Vergleich: Beim DTV gibt es die Eingabe von Summen
    Angenommen ein DTV-Turnier mit 8 Paaren
    Und die Vorrunde wird ausgelost
    Dann bietet das Programm auch die Eingabe von Summen an

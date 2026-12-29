# language: de
@wdsf
Funktionalität: WDSF 5 – Turnierablauf

  @wdsf-5.1
  Szenario: Auslosung für jeden Tanz neu
    Angenommen eine WDSF-Vorrunde mit 24 Paaren steht zur Auslosung
    Wenn ich mit „je Tanz neu“ 3 Gruppen auslose
    Dann tanzt in jedem Tanz jedes Paar genau einmal
    Und die Gruppen wechseln von Tanz zu Tanz

  @wdsf-5.2
  Szenario: Auslosung mit denselben Gruppen in allen Tänzen
    Angenommen eine WDSF-Vorrunde mit 24 Paaren steht zur Auslosung
    Wenn ich mit „gleich für alle Tänze“ 3 Gruppen auslose
    Dann tanzt in jedem Tanz jedes Paar genau einmal
    Und die Gruppen sind in allen Tänzen gleich, aber nicht nach Startnummern geordnet

  @wdsf-5.3
  Szenario: Feste Gruppen nach Startnummern
    Angenommen eine WDSF-Vorrunde mit 24 Paaren steht zur Auslosung
    Wenn ich mit festen Gruppen nach Startnummern 3 Gruppen bilde
    Dann stehen in der ersten Gruppe jedes Tanzes die Startnummern 11 bis 18

  @wdsf-5.4
  Szenario: Die Folge der Tänze lässt sich ändern
    Angenommen eine WDSF-Vorrunde mit 8 Paaren steht zur Auslosung
    Wenn ich die Tänze auf „Jive, Samba, Rumba, Paso Doble, Cha-Cha-Cha“ stelle
    Dann tanzt die Runde „Jive, Samba, Rumba, Paso Doble, Cha-Cha-Cha“

  @wdsf-5.12
  Szenario: Die Folge der Tänze lässt sich in der Endrunde ändern
    Angenommen eine WDSF-Vorrunde mit 8 Paaren steht zur Auslosung
    Und die Endrunde ist erreicht
    Wenn ich die Tänze auf „Jive, Samba, Rumba, Paso Doble, Cha-Cha-Cha“ stelle
    Dann tanzt die Runde „Jive, Samba, Rumba, Paso Doble, Cha-Cha-Cha“
    Und die Vorrunde behält ihre Folge

  @wdsf-5.5
  Szenario: Jede Turnierform des Regelwerks 2027 läuft bis zum Ergebnis
    Wenn ich mit jeder Turnierform für Einzelpaare ein Turnier bis zum Ergebnis führe
    Dann hat jedes dieser Turniere einen Sieger

  @wdsf-5.5
  Szenario: Duell-Finale der letzten Grand-Slam-Station
    Angenommen ein Grand Slam in Shanghai steht im Finale mit 6 Paaren
    Wenn ich den vorgeschlagenen Ablauf unter „Solotänze …“ übernehme
    Dann geht es nicht weiter, weil die Duelle fehlen
    Wenn ich die Duelle auslose
    Dann trifft jedes Paar in den fünf Tänzen einmal auf jedes andere
    Und Auslosung und Wertungsrichterzettel nennen die Duelle
    Und das Turnier lässt sich bis zum Ergebnis führen

  @wdsf-5.5 @offen
  Szenario: Rundenfolge sehr großer Felder
    Über 192 Paare (Open) und 280 Paare gibt es keine Tabelle der WDSF, die Rundenfolge ist nur ein Vorschlag.
    Wenn ich ein Turnier mit 300 Paaren führe
    Dann folgt die Rundenfolge einer Tabelle der WDSF

  @wdsf-5.6 @offen
  Szenario: Redance
    Nicht gebaut: „Competition Management 2025 V2a“ enthält keine Redance mehr, der Katalog verlangt sie. Frage an die WDSF.
    Wenn ich nach der ersten Runde eine Redance ansetze
    Dann tanzen nur die nicht qualifizierten Paare

  @wdsf-5.7
  Szenario: Disqualifikation in der Vorrunde
    Angenommen eine WDSF-Vorrunde mit 8 Paaren steht zur Auslosung
    Wenn Startnummer 12 in der Vorrunde disqualifiziert wird und das Turnier zu Ende läuft
    Dann ist Startnummer 12 disqualifiziert
    Und Startnummer 12 tanzt nicht in der Endrunde

  @wdsf-5.8
  Szenario: Sternpaare aus der Weltrangliste
    Angenommen eine WDSF-Weltmeisterschaft mit 50 Paaren, 4 davon in der Weltrangliste
    Wenn ich die Sternpaare aus der Weltrangliste übernehme
    Dann sind die Startnummern 15, 20 und 30 gesetzt
    Aber Startnummer 40 auf Weltranglistenplatz 60 ist nicht gesetzt
    Und die Sternpaare tanzen die erste Runde nicht mit

  @wdsf-5.9
  Szenario: Die Zahl der Kreuze lässt sich einstellen und steht auf dem Zettel
    Angenommen eine WDSF-Vorrunde mit 12 Paaren steht zur Auslosung
    Wenn ich 7 Kreuze verlange
    Und ich „Wertungsrichterzettel“ der 1. Runde auf Englisch drucke
    Dann verlangt jeder Zettel „7 marks“

  @wdsf-5.10
  Szenario: Die Bedienung gibt es auf Englisch
    Angenommen ein WDSF-Turnier mit 8 Paaren
    Wenn ich das Programm auf Englisch stelle
    Dann sind Menüs, Knöpfe und Felder englisch

  @wdsf-5.11
  Szenario: Fehlende Paare entschuldigt oder unentschuldigt
    Angenommen ein WDSF-Turnier mit 8 Paaren
    Und Startnummer 17 fehlt entschuldigt
    Und Startnummer 18 fehlt unentschuldigt
    Wenn die Vorrunde ausgelost wird
    Dann tanzen die Startnummern 11 bis 16

  @wdsf-5.13
  Szenario: Digitale Geräte: Eine Wertung kommt vom Tablet in die Auswertung
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Wenn Wertungsrichter A die Runde am Tablet wertet, unterschreibt und absendet
    Dann stehen seine Kreuze in der Wertungstabelle des Turnierrechners

  @wdsf-5.14
  Szenario: Die Buchstaben der Wertungsrichter kommen von der WDSF
    Wenn ich die Veranstaltung mit einem Turnier von der WDSF hole
    Dann haben die Wertungsrichter dieselben Buchstaben wie bei der WDSF

  @wdsf-5.14 @offen
  Szenario: Je Turnier andere Buchstaben für dieselbe Person
    Ein Buchstabe gilt je Person für die ganze Veranstaltung; eine Abweichung meldet das Programm nur als Hinweis.
    Wenn die WDSF einem Wertungsrichter im zweiten Turnier einen anderen Buchstaben gibt
    Dann führt das Programm ihn dort unter diesem Buchstaben

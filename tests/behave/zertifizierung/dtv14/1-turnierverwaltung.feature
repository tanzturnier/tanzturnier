# language: de
@dtv14
Funktionalität: DTV 2014, 1 – Turnierverwaltung
  Anforderungen zur Zertifizierung von Turniersoftware im DTV, Stand 07.04.2014 (docs/anforderungen-dtv-2014.md).

  @dtv14-1.1
  Szenario: Ein Einzelturnier läuft bis zum Sieger
    Angenommen ein gelaufenes Turnier mit 10 Paaren
    Dann hat das Turnier genau einen Sieger

  @dtv14-1.1
  Szenario: Ein Formationsturnier läuft bis zum Sieger
    Angenommen ein Formationsturnier nach TSO 2027, Turnierform LT, mit 8 Teams
    Wenn ich das Turnier im Regelfall bis zum Ende führe
    Dann wurden die Runden „Vorrunde, Kleines Finale, Großes Finale“ getanzt
    Und hat das Turnier genau einen Sieger

  @dtv14-1.1
  Szenario: JMC-Formationen laufen bis zum Sieger
    Angenommen ein gelaufenes JMC-Formationsturnier der ESV mit 8 Teams
    Dann hat das Turnier genau einen Sieger

  @dtv14-1.1 @offen
  Szenario: Mannschaftswettkämpfe nach TSO
    Nicht gebaut: Die Regeln liegen nicht in prüfbarer Form vor, dazu fehlen die Darstellung in der ESV und Beispieldaten.
    Wenn ich einen Mannschaftswettkampf anlege
    Dann läuft er bis zum Ergebnis

  @dtv14-1.2
  Szenario: Gruppen für jeden Tanz neu gelost
    Angenommen eine DTV-Vorrunde mit 24 Paaren steht zur Auslosung
    Wenn ich mit „je Tanz neu“ 3 Gruppen auslose
    Dann sind in jedem Tanz 3 gleich große Gruppen, und jedes Paar tanzt einmal
    Und die Gruppen sind von Tanz zu Tanz verschieden

  @dtv14-1.2
  Szenario: Gruppen im ersten Tanz gelost, die anderen Tänze gleich
    Angenommen eine DTV-Vorrunde mit 24 Paaren steht zur Auslosung
    Wenn ich mit „gleich für alle Tänze“ 3 Gruppen auslose
    Dann sind in jedem Tanz 3 gleich große Gruppen, und jedes Paar tanzt einmal
    Und die Gruppen sind in allen Tänzen gleich und wirklich gelost

  @dtv14-1.2 @offen
  Szenario: Feste Gruppen nach Startnummern
    Nur bei WDSF-Turnieren wählbar; bei DTV-Turnieren bietet das Programm diese Art nicht an.
    Angenommen eine DTV-Vorrunde mit 24 Paaren steht zur Auslosung
    Wenn ich mit festen Gruppen nach Startnummern 3 Gruppen bilde
    Dann stehen in der ersten Gruppe jedes Tanzes die Startnummern 11 bis 18

  @dtv14-1.3
  Szenario: Das Programm lost die Startreihenfolge
    Angenommen eine Formationsrunde mit 8 Teams steht zur Auslosung
    Wenn ich die Startfolge auslose
    Dann steht jedes der 8 Teams einmal in der Startfolge, nicht nach Nummern geordnet

  @dtv14-1.3
  Szenario: Startreihenfolge von Hand gelost und eingegeben
    Angenommen eine Formationsrunde mit 8 Teams steht zur Auslosung
    Wenn ich die von Hand geloste Startfolge 15, 12, 18, 11, 13, 17, 14, 16 eingebe
    Dann ist die Startfolge 15, 12, 18, 11, 13, 17, 14, 16

  @dtv14-1.3
  Szenario: Startreihenfolge aufsteigend und absteigend nach Startnummern
    Angenommen eine Formationsrunde mit 8 Teams steht zur Auslosung
    Wenn ich die Startfolge aufsteigend festlege
    Dann ist die Startfolge 11, 12, 13, 14, 15, 16, 17, 18
    Wenn ich die Startfolge absteigend festlege
    Dann ist die Startfolge 18, 17, 16, 15, 14, 13, 12, 11

  @dtv14-1.4
  Szenario: Ein Paar wird in der Vorrunde disqualifiziert
    Angenommen eine DTV-Vorrunde mit 8 Paaren steht zur Auslosung
    Wenn Startnummer 12 in der Vorrunde disqualifiziert wird und das Turnier zu Ende läuft
    Dann ist Startnummer 12 disqualifiziert
    Und Startnummer 12 tanzt nicht in der Endrunde

  @dtv14-1.4
  Szenario: Eine Formation wird in der Vorrunde disqualifiziert
    Angenommen eine Formationsrunde mit 8 Teams steht zur Auslosung
    Wenn Team 12 in der Vorrunde disqualifiziert wird
    Dann ist Startnummer 12 disqualifiziert

  @dtv14-1.5
  Szenario: Wer nicht angetreten ist, lässt sich nach der Vorrunde austragen
    Angenommen eine Vorrunde mit 10 Paaren steht zur Wertung an
    Wenn ich nach der gewerteten Vorrunde Startnummer 20 als nicht angetreten austrage
    Dann steht Startnummer 20 nicht im Ergebnis, die übrigen 9 Paare haben einen Platz

  @dtv14-1.6
  Szenario: Ausdrucke sind deutsch
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Wenn ich „Ergebnisliste“ drucke
    Dann steht dort Startnummer 11 mit dem Platz „1.“

  @dtv14-1.6
  Szenariogrundriss: „<Liste>“ gibt es für internationale Turniere auf Englisch
    Angenommen ein gelaufenes WDSF-Turnier mit 8 Paaren
    Wenn ich „<Liste>“ der 1. Runde auf Englisch drucke
    Dann enthält der Ausdruck kein deutsches Wort und nur lateinische Schrift

    Beispiele:
      | Liste                 |
      | Startliste            |
      | Wertungsrichterzettel |
      | Ausgeschiedene Paare  |
      | Ergebnisliste         |

  @dtv14-1.7
  Szenariogrundriss: Gesetzte Paare steigen bei „<Form>“ eine Runde später ein
    Angenommen ein Turnier der Form <Form> mit 24 Paaren, die Startnummern 11 bis 15 sind gesetzt
    Dann tanzen die gesetzten Paare die Vorrunde nicht mit, aber die nächste Runde

    Beispiele:
      | Form |
      | RLT  |
      | DM   |

  @dtv14-1.8
  Szenario: Kreuzvorgabe vorgeschlagen oder frei gewählt, beides steht auf dem Wertungsrichterzettel
    Angenommen eine Vorrunde mit 14 Paaren steht zur Wertung an
    Dann hat das Programm die Zahl der Kreuze nach der Turnierform vorgeschlagen
    Wenn ich 8 Kreuze verlange
    Dann steht auf jedem Wertungsrichterzettel „8 Kreuze“

  @dtv14-1.9
  Szenario: Nicht teilnehmende Paare entschuldigt oder unentschuldigt
    Angenommen ein Turnier mit 8 Paaren, Startnummer 17 fehlt entschuldigt und Startnummer 18 unentschuldigt
    Wenn ich „Korrigierte Startliste“ drucke
    Dann stehen dort die Startnummern 11 bis 16 als startend
    Und steht Startnummer 17 unter „Nicht startend“ als entschuldigt
    Und steht Startnummer 18 unter „Nicht startend“ als unentschuldigt

  @dtv14-1.10
  Szenario: Datensicherung im Lauf des Turniers, auch auf einem zweiten Laufwerk
    Angenommen ein DTV-Turnier mit 8 Paaren
    Und die Veranstaltung ist gespeichert
    Wenn das Turnier bis zur Endrunde läuft und auf ein zweites Laufwerk gesichert wird
    Dann gibt es lesbare Sicherungen
    Und auf dem zweiten Laufwerk liegt eine Sicherung
    Und eine Sicherung lässt sich zurückholen

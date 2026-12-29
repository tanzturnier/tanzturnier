# language: de
@wdsf
Funktionalität: WDSF 3 – Ausdrucke
  Alle Ausdrucke in Englisch.

  @wdsf-3.1
  Szenario: Liste der tanzenden Paare
    Angenommen ein WDSF-Turnier mit 8 Paaren
    Und Startnummer 18 fehlt unentschuldigt
    Wenn ich „Korrigierte Startliste“ auf Englisch drucke
    Dann stehen unter „Starting couples“ die Startnummern 11 bis 17
    Und Startnummer 12 steht mit beiden Namen da

  @wdsf-3.1
  Szenario: Liste der qualifizierten Paare
    Angenommen ein gelaufenes WDSF-Turnier mit 8 Paaren
    Wenn ich „Qualifizierte Paare“ der 1. Runde auf Englisch drucke
    Dann stehen unter „Qualified for the Final“ die Startnummern 11 bis 16

  @wdsf-3.2
  Szenario: Auslosung nach Heat, darin nach Startnummer
    Angenommen eine ausgeloste WDSF-Vorrunde mit 12 Paaren in 2 Gruppen
    Wenn ich „Rundenauslosung nach Gruppen“ der 1. Runde auf Englisch drucke
    Dann steht dort jeder Tanz mit seinen Gruppen, die Startnummern aufsteigend

  @wdsf-3.3
  Szenario: Auslosung nach Paaren mit der Gruppe je Tanz
    Angenommen eine ausgeloste WDSF-Vorrunde mit 12 Paaren in 2 Gruppen
    Wenn ich „Rundenauslosung nach Paaren“ der 1. Runde auf Englisch drucke
    Dann steht dort je Paar die ausgeloste Gruppe in jedem Tanz

  @wdsf-3.4
  Szenario: Wertungen der Runde
    Angenommen ein gelaufenes WDSF-Turnier mit 8 Paaren
    Wenn ich „Wertungen der Runde“ der 1. Runde auf Englisch drucke
    Dann stehen dort die Kreuze jedes Wertungsrichters und die Summe je Paar

  @wdsf-3.4 @wdsf-6.4
  Szenario: Wertungen der Runde bei absoluter Wertung
    Angenommen ein gelaufenes Finale einer WDSF-Weltmeisterschaft nach AJS 3.0
    Wenn ich „Einzelwertungen AJS“ der 1. Runde auf Englisch drucke
    Dann steht dort jeder abgegebene Wert

  @wdsf-3.5
  Szenario: Ausgeschiedene Paare mit Namen und Platz
    Angenommen ein gelaufenes WDSF-Turnier mit 8 Paaren
    Wenn ich „Ausgeschiedene Paare“ der 1. Runde auf Englisch drucke
    Dann stehen dort Startnummer 17 und 18 mit Namen und dem Platz „7–8“

  @wdsf-3.6 @wdsf-3.7
  Szenario: Leere Wertungsrichterzettel mit den tanzenden Paaren, Startnummern aufsteigend
    Angenommen eine ausgeloste WDSF-Vorrunde mit 12 Paaren in 2 Gruppen, Startnummer 22 fehlt
    Wenn ich „Wertungsrichterzettel“ der 1. Runde auf Englisch drucke
    Dann hat jeder Wertungsrichter einen leeren Zettel mit den Startnummern 11 bis 21 in dieser Reihenfolge

  @wdsf-3.8
  Szenario: Wahlweise nach Heat, dann nach Startnummer
    Angenommen eine ausgeloste WDSF-Vorrunde mit 12 Paaren in 2 Gruppen
    Wenn ich den Wertungsrichterzettel der 1. Runde nach Gruppen sortiert drucke
    Dann stehen die Startnummern je Tanz nach Gruppe und darin aufsteigend

  @wdsf-3.9
  Szenariogrundriss: „<Liste>“ erscheint in Englisch und lateinischer Schrift
    Angenommen ein gelaufenes WDSF-Turnier mit 8 Paaren
    Wenn ich „<Liste>“ der 1. Runde auf Englisch drucke
    Dann enthält der Ausdruck kein deutsches Wort und nur lateinische Schrift

    Beispiele:
      | Liste                        |
      | Startliste                   |
      | Korrigierte Startliste       |
      | Rundenauslosung nach Gruppen |
      | Rundenauslosung nach Paaren  |
      | Wertungsrichterzettel        |
      | Wertungen der Runde          |
      | Qualifizierte Paare          |
      | Ausgeschiedene Paare         |
      | Ergebnisliste                |
      | Wertungstabelle gesamt       |
      | Offizielle des Turniers      |
      | WDSF-Prüfsummen              |

  @wdsf-3.10
  Szenario: Offizielle des Turniers
    Angenommen ein WDSF-Turnier mit 8 Paaren
    Wenn ich „Offizielle des Turniers“ auf Englisch drucke
    Dann stehen dort die Chairperson und jeder Wertungsrichter mit Buchstabe, Name und Land

  @wdsf-3.11
  Szenario: Ergebnis der Qualifikationsrunden
    Angenommen ein gelaufenes WDSF-Turnier mit 8 Paaren
    Wenn ich „Qualifikationsübersicht“ auf Englisch drucke
    Dann steht dort je Paar die Summe der Kreuze und ob es weiter ist

  @wdsf-3.12
  Szenario: Endergebnis mit Rechnung und Skatingtabelle
    Angenommen ein gelaufenes WDSF-Turnier mit 8 Paaren
    Wenn ich „Wertungstabelle Endrunde“ der 2. Runde auf Englisch drucke
    Dann steht dort je Tanz die Skatingtabelle mit den Plätzen jedes Wertungsrichters

  @wdsf-3.13
  Szenario: Fehlende und entschuldigte Paare
    Angenommen ein WDSF-Turnier mit 8 Paaren
    Und Startnummer 17 fehlt entschuldigt
    Und Startnummer 18 fehlt unentschuldigt
    Wenn ich „Korrigierte Startliste“ auf Englisch drucke
    Dann steht Startnummer 17 dort als „excused“
    Und Startnummer 18 als „absent without excuse“

  @wdsf-3.14
  Szenario: Scoring Checksum Agreement in drei Ausfertigungen
    Angenommen ein gelaufenes WDSF-Turnier mit 8 Paaren
    Wenn ich „WDSF-Prüfsummen“ auf Englisch drucke
    Dann gibt es je Wertungsrichter 3 Ausfertigungen mit den Prüfsummen aller Runden
    Und jede hat Unterschriftszeilen für Wertungsrichter, Auswerter und Chairperson

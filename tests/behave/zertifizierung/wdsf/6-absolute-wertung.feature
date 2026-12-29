# language: de
@wdsf
Funktionalität: WDSF 6 – Absolute Wertung
  Das Programm rechnet AJS 24 (absolute Wertung mit Skating) und das Absolute Judging System 3.0.

  @wdsf-6.1 @wdsf-6.4
  Szenario: Ein Finale nach AJS 3.0 ergibt die Punkte der Rechentabelle
    Angenommen ein gelaufenes Finale einer WDSF-Weltmeisterschaft nach AJS 3.0
    Dann stimmen Punkte und Plätze mit der Rechentabelle überein
    Und jeder Wertungsrichter hat nur seine Komponentengruppe gewertet

  @wdsf-6.1
  Szenario: Ein Finale nach AJS 24 wird nach Skating gerechnet
    Angenommen ein gelaufenes Finale einer WDSF-Weltmeisterschaft nach AJS 24
    Dann entscheiden die Plätze der einzelnen Werte und nicht die Punktsumme

  @wdsf-6.1 @offen
  Szenario: Judging System 2.1
    Nicht gebaut: Die WDSF wertet inzwischen nach AJS 24.
    Wenn ich ein Finale nach Judging System 2.1 werte
    Dann stimmen die Punkte mit der Rechentabelle der WDSF überein

  @wdsf-6.2 @offen
  Szenario: Datei für das Medienteam der WDSF
    Nicht gebaut; das Format liegt nicht vor.
    Wenn ich die Daten für das Medienteam ausgebe
    Dann entsprechen sie dem Format der WDSF

  @wdsf-6.3
  Szenario: Ergebnisse der WDSF werden eingelesen und mit der eigenen Rechnung verglichen
    Wenn ich die Veranstaltung mit einem Turnier samt Ergebnissen von der WDSF hole
    Dann vergleicht das Programm die Plätze der WDSF mit seinen eigenen

  @wdsf-6.3 @offen
  Szenario: Rücklesen aus der amtlichen WDSF-Software
    Nicht gebaut: Das Programm rechnet AJS 3.0 selbst.
    Wenn ich das Ergebnis der amtlichen WDSF-Software einlese
    Dann stehen dessen Punkte im Turnier

  @wdsf-6.4 @offen
  Szenario: Eine einzelne Komponente je Wertungsrichter
    AJS 3.0 kennt je Wertungsrichter eine Gruppe aus zwei Komponenten; ein Regelwerk mit genau einer liegt nicht vor.
    Wenn ich ein Regelwerk mit einer Komponente je Wertungsrichter verwende
    Dann gibt jeder Wertungsrichter genau einen Wert je Paar ab

  @wdsf-6.5 @offen
  Szenario: Alle Komponenten je Wertungsrichter
    Nicht gebaut; betrifft Judging System 2.1.
    Wenn ich ein Regelwerk mit vier Komponenten je Wertungsrichter verwende
    Dann gibt jeder Wertungsrichter vier Werte je Paar ab

  @wdsf-6.6
  Szenario: Die Komponenten kommen aus der Regeldatei
    Angenommen ein gelaufenes Finale einer WDSF-Weltmeisterschaft nach AJS 3.0
    Dann nennt die Runde die Komponenten „TQ, MM, PS, CP“ der Regeldatei

  @wdsf-6.6 @offen
  Szenario: Ein Regelwerk mit weniger Komponenten
    Ein solches Regelwerk der WDSF liegt nicht vor.
    Wenn ich ein Regelwerk mit zwei Komponenten verwende
    Dann rechnet das Programm mit diesen beiden

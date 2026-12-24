# language: de
Funktionalität: Formations-Weltmeisterschaft mit absoluter Wertung
  Nach jedem Auftritt im Finale wartet die Formation auf ihre Punkte: erst die
  vier Kategorien, dann die Summe, zuletzt der Platz. Der Zuschauer sieht
  danach, wer führt. In den Runden davor bleiben die Punkte verdeckt.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde
    Und die Lage ist „WDSF-Formation“
    Und es ist Runde 3 gewählt

  Szenario: Die Bauchbinde nennt Formation, Nation und Auftritt
    Angenommen es ist Startnummer 3 gewählt
    Wenn ich „Paar“ in die Vorschau lege
    Dann lautet der Titel „TSC Beispielstadt 3 A“
    Und die Zeile darüber enthält „Finale · Formation “
    Und die Flagge beginnt mit „land/“
    Und der Untertitel lautet „POL“

  Szenario: „Tanz“ nennt keine Zahl, bevor sie feststeht
    Angenommen es ist Runde 1 gewählt
    Wenn ich „Tanz“ in die Vorschau lege
    Dann enthält der Untertitel „8 Formationen“
    Und der Untertitel enthält kein „Ziel“

  Szenario: Die Zeile darüber nennt, was zu schlagen ist
    Angenommen es ist die 1. Formation der Startfolge gewählt
    Wenn ich „Paar“ in die Vorschau lege
    Dann enthält die Zeile darüber kein „Führung“
    Angenommen es ist die 4. Formation der Startfolge gewählt
    Wenn ich „Paar“ in die Vorschau lege
    Dann nennt die Zeile darüber die höchste Summe des Zwischenstands

  Szenario: Kiss and Cry deckt die vier Kategorien, die Summe und den Platz auf
    Angenommen es ist die 3. Formation der Startfolge gewählt
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Dann ist kein Punktefeld aufgedeckt
    Und die Zeile darüber enthält „Finale · Formation 3 von 6 · Bisherige Führung: “
    Wenn ich so oft sende, bis alle Felder offen sind
    Dann ist bei jedem Senden genau ein Feld dazugekommen
    Und die Punktefelder heißen „TQ, MM, TS, CP“ und danach „Gesamt, Platz“
    Und der Platz steht mit „von 3“

  Szenario: Bronze gibt es nicht, solange noch jemand tanzt
    Angenommen es ist die 3. Formation der Startfolge gewählt
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Und ich so oft sende, bis alle Felder offen sind
    Dann trägt der Platz auf Sendung keine Medaillenfarbe

  Szenario: Auch lange Teamnamen stehen ganz im Zwischenstand
    Angenommen die Lage ist „WDSF-Formation lange Namen“
    Wenn ich „Zwischenstand“ in die Vorschau lege
    Dann ist im Bild kein Text gekürzt

  Szenario: Wer noch nicht getanzt hat, bekommt keine Punkte
    Angenommen es ist die 4. Formation der Startfolge gewählt
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Dann ist die Vorschau leer

  Szenario: Punkte gibt es nur im Finale
    Angenommen es ist Runde 2 gewählt
    Und es ist Startnummer 2 gewählt
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Dann ist die Vorschau leer
    Und die Vorschau nennt einen Grund
    Wenn ich „Zwischenstand“ in die Vorschau lege
    Dann ist die Vorschau leer

  Szenario: Nach jedem Auftritt steht, wer führt
    Wenn ich „Zwischenstand“ in die Vorschau lege
    Dann lautet der Titel „Stand nach 3 von 6 Formationen“
    Und heißen die Spalten „TQ, MM, TS, CP, Gesamt“
    Und stehen in der Liste die Plätze „1., 2., 3.“
    Und ist nur die 3. Formation der Startfolge hervorgehoben
    Und trägt kein Platz eine Medaillenfarbe
    Und steht unter der Liste „TQ Technical Quality“
    Und nennt jede Zeile die Nation neben der Flagge

  Szenario: Nach dem letzten Auftritt wird der Stand zur Wertung
    Angenommen die Lage ist „WDSF-Formation gewertet“
    Und die Ausgabe läuft
    Wenn ich „Zwischenstand“ in die Vorschau lege
    Dann lautet der Titel „Wertung Finale“
    Und das Ergebnis ist gesperrt
    Wenn ich sende und die Rückfrage ablehne
    Dann ist die Sendung leer
    Wenn ich sende und die Rückfrage bestätige
    Dann ist das Ergebnis ganz freigegeben

  Szenario: Alle dürfen in die zweite Runde
    Angenommen es ist Runde 1 gewählt
    Wenn ich „Qualifizierte“ in die Vorschau lege
    Dann enthält der Untertitel „8 von 8 weiter“
    Und nennen alle Seiten zusammen 8 Formationen mit Namen

  Szenario: Vor dem letzten Auftritt gibt es kein Ergebnis
    Wenn ich „Ergebnis“ in die Vorschau lege
    Dann ist die Vorschau leer
    Wenn ich „Siegerehrung“ in die Vorschau lege
    Dann ist die Vorschau leer

  Szenario: Die Wertung zeigt die Kategorien, das Ergebnis alle acht Plätze
    Angenommen die Lage ist „WDSF-Formation gewertet“
    Wenn ich „Wertung“ in die Vorschau lege
    Dann heißen die Spalten „TQ, MM, TS, CP, Gesamt“
    Und der Untertitel enthält „Höchste Punktzahl gewinnt“
    Und stehen in der Liste die Plätze „1., 2., 3., 4., 5., 6.“
    Und steht unter der Liste „TQ Technical Quality“
    Und nennt jede Zeile die Nation neben der Flagge
    Wenn ich „Ergebnis“ in die Vorschau lege
    Dann stehen in der Liste die Plätze „1., 2., 3., 4., 5., 6., 7., 8.“

  Szenariogrundriss: „<Einblendung>“ hält Rand und kürzt keinen Text
    Angenommen die Lage ist „<Lage>“
    Und es ist die 3. Formation der Startfolge gewählt
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann bleiben im Bild ringsum 5 Prozent frei
    Und jeder Bildpunkt ist ganz deckend oder ganz durchsichtig
    Und im Bild ist kein Text gekürzt

    Beispiele:
      | Lage                    | Einblendung   |
      | WDSF-Formation          | Paar          |
      | WDSF-Formation          | Kiss and Cry  |
      | WDSF-Formation          | Zwischenstand |
      | WDSF-Formation gewertet | Wertung       |
      | WDSF-Formation gewertet | Ergebnis      |
      | WDSF-Formation gewertet | Siegerehrung  |
      | WDSF-Formation gewertet | Podest        |

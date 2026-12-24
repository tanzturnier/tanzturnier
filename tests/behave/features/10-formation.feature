# language: de
Funktionalität: Einblendungen für Formationsturniere
  Eine Formation tanzt allein. Der Zuschauer will wissen, wer jetzt kommt, der
  Wievielte das ist und worum es in dieser Runde geht.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde
    Und die Lage ist „Formation Vorrunde“

  Szenario: Die Formation steht mit Name, Verein, Bundesland und Auftritt
    Angenommen es ist Startnummer 3 gewählt
    Wenn ich „Paar“ in die Vorschau lege
    Dann ist die Vorschau eine Bauchbinde
    Und der Titel lautet „TSC Beispielstadt 3 A“
    Und der Untertitel enthält „Bayern“
    Und die Flagge beginnt mit „ltv/“
    Und die Zeile darüber enthält „Regionalliga Süd Latein · Vorrunde · Formation “

  Szenario: Die Auftritte folgen der gelosten Startfolge
    Wenn ich „Paar“ in die Vorschau lege
    Und ich alle Auftritte durchblättere
    Dann heißen sie der Reihe nach „Formation 1 von 8“ bis „Formation 8 von 8“
    Und die Startfolge nennt dieselbe Reihenfolge

  Szenario: Statt eines Tanzes steht die Runde
    Wenn ich „Tanz“ in die Vorschau lege
    Dann lautet der Titel „Vorrunde“
    Und der Untertitel enthält „8 Formationen“

  Szenario: Vor der Entscheidung bleibt alles verdeckt
    Wenn ich „Qualifizierte“ in die Vorschau lege
    Dann ist die Vorschau leer
    Wenn ich „Ergebnis“ in die Vorschau lege
    Dann ist die Vorschau leer

  Szenario: Qualifiziert ist, wer das Große Finale erreicht
    Angenommen die Lage ist „Formation Finals“
    Und es ist Runde 1 gewählt
    Wenn ich „Qualifizierte“ in die Vorschau lege
    Dann lautet der Titel „Qualifiziert für das Große Finale“
    Und der Untertitel enthält „5 von 8 weiter“
    Und alle Seiten zusammen nennen 5 Formationen mit Namen

  Szenario: Nach dem Kleinen Finale gibt es noch kein Ergebnis
    Angenommen die Lage ist „Formation Finals“
    Und die Lage ist „Formation Kleines Finale gewertet“
    Wenn ich „Ergebnis“ in die Vorschau lege
    Dann ist die Vorschau leer
    Wenn ich „Siegerehrung“ in die Vorschau lege
    Dann ist die Vorschau leer

  Szenario: Das Ergebnis zählt über beide Finals durch
    Angenommen die Lage ist „Formation Finals“
    Und die Lage ist „Formation Kleines Finale gewertet“
    Und die Lage ist „Formation gewertet“
    Wenn ich „Ergebnis“ in die Vorschau lege
    Dann stehen in der Liste die Plätze „1., 2., 3., 4., 5., 6., 7., 8.“

  Szenario: Im Kleinen Finale beginnt die Wertung bei Platz 6
    Angenommen die Lage ist „Formation Finals“
    Und die Lage ist „Formation Kleines Finale gewertet“
    Und die Lage ist „Formation gewertet“
    Und es ist Runde 2 gewählt
    Wenn ich „Wertung“ in die Vorschau lege
    Dann lautet der Titel „Wertung Kleines Finale“
    Und stehen in der Liste die Plätze „6., 7., 8.“
    Und heißen die Spalten „A, B, C, D, E, F“
    Und der Untertitel enthält „die Mehrheit entscheidet“

  Szenariogrundriss: „<Einblendung>“ hält Rand und kürzt keinen Namen
    Angenommen die Lage ist „Formation Finals“
    Und die Lage ist „Formation Kleines Finale gewertet“
    Und die Lage ist „Formation gewertet“
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann bleiben im Bild ringsum 5 Prozent frei
    Und jeder Bildpunkt ist ganz deckend oder ganz durchsichtig
    Und im Bild ist kein Text gekürzt

    Beispiele:
      | Einblendung  |
      | Paar         |
      | Tanz         |
      | Einteilung   |
      | Ergebnis     |
      | Wertung      |
      | Siegerehrung |
      | Podest       |

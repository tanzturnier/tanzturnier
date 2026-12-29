# language: de
Funktionalität: Einblendungen für Formationsturniere
  Eine Formation tanzt allein. Der Zuschauer will wissen, wer jetzt kommt, der
  Wievielte das ist und worum es in dieser Runde geht.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde
    Und die Lage ist „Formation Vorrunde“

  Szenario: Die Formation steht mit Name, Bundesland und Auftritt
    Angenommen es ist Startnummer 3 gewählt
    Wenn ich „Paar“ in die Vorschau lege
    Dann ist die Vorschau eine Bauchbinde
    Und der Titel lautet „TSC Beispielstadt 3 A“
    Und der Untertitel lautet „Bayern“
    Und die Flagge beginnt mit „ltv/“
    Und die Zeile darüber enthält „Regionalliga Süd Latein · Vorrunde · Formation “

  Szenario: Musikthema und Trainer stehen dabei, wenn sie eingetragen sind
    Angenommen es ist Startnummer 3 gewählt
    Wenn ich „Paar“ in die Vorschau lege
    Dann enthält der Untertitel kein „Musik“
    Und der Untertitel enthält kein „Training“
    Wenn die Lage zu „Formation mit Musik und Trainer“ wird
    Dann lautet der Untertitel „Bayern · Musik: Tanz der Beispiele · Training: Alex Beispiel, Kim Muster“
    Und im Bild ist kein Text gekürzt
    Und bleiben im Bild ringsum 5 Prozent frei

  Szenariogrundriss: Neben dem Logo entfallen ganze Teile, nichts wird gekürzt (<Musik>, Logo <Logo>)
    Angenommen es liegt ein Logo im Format <Logo> auf
    Und die Musik heißt „<Musik>“, der Trainer „<Trainer>“
    Und es ist Startnummer 3 gewählt
    Wenn ich „Paar“ in die Vorschau lege
    Dann steht im Bild unter dem Namen „<Zeile>“
    Und im Bild ist kein Text gekürzt
    Und bleiben im Bild ringsum 5 Prozent frei

    Beispiele:
      | Logo | Musik                                                   | Trainer                   | Zeile                                                                    |
      | ohne | Tanz der Beispiele                                      | Alex Beispiel, Kim Muster | Bayern · Musik: Tanz der Beispiele · Training: Alex Beispiel, Kim Muster |
      | 1:1  | Tanz der Beispiele                                      | Alex Beispiel, Kim Muster | Bayern · Musik: Tanz der Beispiele                                       |
      | 3:1  | Tanz der Beispiele                                      | Alex Beispiel, Kim Muster | Bayern · Musik: Tanz der Beispiele                                       |
      | 3:1  | Eine Reise durch vierzig Jahre Filmmusik aus aller Welt | Alex Beispiel, Kim Muster | Bayern · Musik: Eine Reise durch vierzig Jahre Filmmusik aus aller Welt  |
      | ohne | EINE REISE DURCH VIERZIG JAHRE FILMMUSIK AUS ALLER WELT | ALEX BEISPIEL, KIM MUSTER | Bayern · Musik: EINE REISE DURCH VIERZIG JAHRE FILMMUSIK AUS ALLER WELT  |
      | 3:1  | EINE REISE DURCH VIERZIG JAHRE FILMMUSIK AUS ALLER WELT UND ZURÜCK NACH HAUSE | Kim Muster | Bayern                                            |

  Szenariogrundriss: Ein langer Siegername bleibt das Größte im Balken (Logo <Logo>)
    Angenommen es liegt ein Logo im Format <Logo> auf
    Und die Lagen sind „Formation Finals, Formation Kleines Finale gewertet, Formation gewertet, Formation lange Namen“
    Wenn ich „Siegerehrung“ in die Vorschau lege
    Und ich bis zu Platz 1 blättere
    Dann ist der Name mindestens <Groesse> Bildpunkte groß und größer als die Zeile darunter
    Und nimmt das Logo höchstens 300 Bildpunkte ein
    Und im Bild ist kein Text gekürzt
    Und bleiben im Bild ringsum 5 Prozent frei
    Und jeder Bildpunkt ist ganz deckend oder ganz durchsichtig

    Beispiele:
      | Logo | Groesse |
      | ohne | 56      |
      | 1:1  | 50      |
      | 3:1  | 48      |

  Szenario: Auch „Paar“ zeigt lange Teamnamen neben dem Logo groß genug
    Angenommen es liegt ein Logo im Format 3:1 auf
    Und die Lagen sind „Formation lange Namen“
    Und es ist Startnummer 3 gewählt
    Wenn ich „Paar“ in die Vorschau lege
    Dann ist der Name mindestens 44 Bildpunkte groß und größer als die Zeile darunter
    Und im Bild ist kein Text gekürzt

  Szenario: Der eigene Kurzname einer Formation steht in einer Zeile
    Angenommen die Lagen sind „Formation lange Namen, eigene Kurznamen“
    Und es ist Startnummer 3 gewählt
    Wenn ich „Paar“ in die Vorschau lege
    Dann steht im Balken der Name „Blau-Weiß-Rot C“

  Szenariogrundriss: Auf englischer Oberfläche ist „<Einblendung>“ ganz englisch
    Angenommen die Lagen sind „<Lage>“
    Und es ist Runde <Runde> gewählt
    Und es ist die 1. Formation der Startfolge gewählt
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Und die Einblendungen englisch werden
    Dann steht nirgends „couple“, „Runde“, „Finale“, „Formationen“, „Small final“ oder „Status“
    Und steht im Bild „<Text>“
    Und im Bild ist kein Text gekürzt

    Beispiele:
      | Lage                    | Runde | Einblendung   | Text                                       |
      | Formation Vorrunde      | 1     | Paar          | Formation 1 of 8                           |
      | Formation Vorrunde      | 1     | Tanz          | 8 formations                               |
      | Formation Vorrunde      | 1     | Tanz          | Majority of marks qualifies for the A final |
      | Formation Finals        | 2     | Paar          | B final                                    |
      | Formation Finals, Formation Kleines Finale gewertet, Formation gewertet | 3     | Wertung       | A final: marks                             |
      | WDSF-Formation          | 1     | Paar          | Round 1                                    |
      | WDSF-Formation          | 1     | Qualifizierte | Qualified for Round 2                      |
      | WDSF-Formation          | 2     | Qualifizierte | Qualified for the Final                    |
      | WDSF-Formation          | 2     | Ausgeschiedene | Eliminated: Round 2                       |
      | WDSF-Formation          | 3     | Zwischenstand | Standings after 3 of 6 formations          |
      | WDSF-Formation, WDSF-Formation gewertet | 3     | Wertung       | Final: marks                               |

  Szenario: Eine mehrtägige Veranstaltung hat ein englisches Datum
    Angenommen die Veranstaltung dauert zwei Tage
    Wenn ich „Eröffnung“ in die Vorschau lege
    Und die Einblendungen englisch werden
    Dann steht nirgends „ bis “

  Szenario: Die Auftritte folgen der gelosten Startfolge
    Wenn ich „Paar“ in die Vorschau lege
    Und ich alle Auftritte durchblättere
    Dann heißen sie der Reihe nach „Formation 1 von 8“ bis „Formation 8 von 8“
    Und die Startfolge nennt dieselbe Reihenfolge

  Szenario: Statt eines Tanzes steht die Runde
    Wenn ich „Tanz“ in die Vorschau lege
    Dann lautet der Titel „Vorrunde“
    Und der Untertitel enthält „8 Formationen · Mehrheit der Kreuze: Großes Finale“
    Und der Untertitel enthält kein „Ziel“

  Szenario: Vor dem Kleinen Finale steht, um welche Plätze es geht
    Angenommen die Lage ist „Formation Finals“
    Und es ist Runde 2 gewählt
    Wenn ich „Tanz“ in die Vorschau lege
    Dann lautet der Titel „Kleines Finale“
    Und der Untertitel enthält „3 Formationen · um die Plätze 6 bis 8“

  Szenario: Der Verein steht nicht doppelt neben dem Teamnamen
    Wenn ich „Einteilung“ in die Vorschau lege
    Dann nennt keine Zeile rechts „TSC Beispielstadt“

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

  Szenario: Das Kleine Finale zeigt seine Wertung, sobald es gewertet ist
    Angenommen die Lage ist „Formation Finals“
    Und es ist Runde 2 gewählt
    Wenn ich „Wertung“ in die Vorschau lege
    Dann ist die Vorschau leer
    Angenommen die Lage ist „Formation Kleines Finale gewertet“
    Wenn ich „Wertung“ in die Vorschau lege
    Dann lautet der Titel „Wertung Kleines Finale“
    Und stehen in der Liste die Plätze „6., 7., 8.“
    Wenn ich „Zwischenstand“ in die Vorschau lege
    Dann lautet der Titel „Wertung Kleines Finale“
    Angenommen es ist Runde 3 gewählt
    Wenn ich „Wertung“ in die Vorschau lege
    Dann ist die Vorschau leer

  Szenario: Die Freigabe des Kleinen Finales gibt das Große nicht frei
    Angenommen die Lage ist „Formation Finals“
    Und die Lage ist „Formation Kleines Finale gewertet“
    Und es ist Runde 2 gewählt
    Und die Ausgabe läuft
    Wenn ich „Wertung“ in die Vorschau lege
    Und ich sende und die Rückfrage ablehne
    Dann ist die Sendung leer
    Wenn ich sende und die Rückfrage bestätige
    Dann ist auf Sendung „Wertung“
    Wenn die Lage zu „Formation gewertet“ wird
    Dann ist das Ergebnis gesperrt
    Und ist auf Sendung noch „Wertung“
    Wenn ich „Ergebnis“ in die Vorschau lege
    Und ich sende und die Rückfrage ablehne
    Dann ist auf Sendung noch „Wertung“

  Szenario: Die Plätze der Wertungsrichter decken sich Feld für Feld auf
    Angenommen die Lage ist „Formation Finals“
    Und die Lage ist „Formation Kleines Finale gewertet“
    Und es ist Runde 2 gewählt
    Und es ist die 1. Formation der Startfolge gewählt
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Dann ist kein Punktefeld aufgedeckt
    Und die Zeile darüber enthält „Kleines Finale · um die Plätze 6 bis 8 · Formation 1 von 3“
    Wenn ich so oft sende, bis alle Felder offen sind
    Dann ist bei jedem Senden genau ein Feld dazugekommen
    Und die letzten Felder heißen „Wertungsrichter E, Wertungsrichter F, Platz“
    Und der Platz liegt zwischen 6 und 8

  Szenario: Die Wertung einer Formation steht, bevor das Finale zu Ende ist
    Angenommen die Lage ist „Formation Finals“
    Und die Lage ist „Formation Kleines Finale gewertet“
    Und die Lage ist „Formation Großes Finale begonnen“
    Und es ist Runde 3 gewählt
    Und es ist die 2. Formation der Startfolge gewählt
    Und die Ausgabe läuft
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Und ich so oft sende, bis alle Felder offen sind
    Dann sind auf Sendung 6 Felder offen und der Platz verdeckt
    Wenn die Lage zu „Formation gewertet“ wird
    Dann sind auf Sendung 6 Felder offen und der Platz verdeckt
    Wenn ich sende und die Rückfrage bestätige
    Dann sind auf Sendung alle Felder offen

  Szenario: Von selbst aufgedeckt wird der Platz nur mit Freigabe
    Angenommen die Lage ist „Formation Finals“
    Und die Lage ist „Formation Kleines Finale gewertet“
    Und die Lage ist „Formation gewertet“
    Und es ist Runde 3 gewählt
    Und es ist die 1. Formation der Startfolge gewählt
    Und die Ausgabe läuft
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Und ich von selbst alle 1 Sekunden aufdecken lasse
    Und 8500 ms vergehen
    Dann sind auf Sendung 6 Felder offen und der Platz verdeckt

  Szenariogrundriss: Eine zurückgeblätterte Vorschau gibt den Platz nicht frei (Runde <Runde>)
    Angenommen die Lage ist „Formation Finals“
    Und die Lage ist „Formation Kleines Finale gewertet“
    Und die Lage ist „Formation gewertet“
    Und es ist Runde <Runde> gewählt
    Und es ist die 1. Formation der Startfolge gewählt
    Und die Ausgabe läuft
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Und ich 6 Mal sende
    Und ich von selbst alle 1 Sekunden aufdecken lasse
    Und ich 3 Seiten zurückblättere
    Und 2500 ms vergehen
    Dann sind auf Sendung 6 Felder offen und der Platz verdeckt

    Beispiele:
      | Runde |
      | 2     |
      | 3     |

  Szenario: Im Großen Finale braucht der Platz die Freigabe
    Angenommen die Lage ist „Formation Finals“
    Und die Lage ist „Formation Kleines Finale gewertet“
    Und es ist Runde 3 gewählt
    Und es ist die 1. Formation der Startfolge gewählt
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Dann ist die Vorschau leer
    Angenommen die Lage ist „Formation gewertet“
    Und die Ausgabe läuft
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Und ich 7 Mal sende
    Und ich sende und die Rückfrage ablehne
    Dann sind auf Sendung 6 Felder offen und der Platz verdeckt
    Wenn ich sende und die Rückfrage bestätige
    Dann ist nur die Siegerehrung freigegeben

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
    Und der Untertitel enthält „um die Plätze 6 bis 8 · 1 = bester Platz in diesem Finale, die Mehrheit entscheidet“

  Szenariogrundriss: „<Einblendung>“ kürzt auch lange Teamnamen nicht
    Angenommen die Lage ist „Formation Finals“
    Und die Lage ist „Formation Kleines Finale gewertet“
    Und die Lage ist „Formation gewertet“
    Und die Lage ist „Formation lange Namen“
    Und es ist Runde 3 gewählt
    Und es ist die 1. Formation der Startfolge gewählt
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann ist im Bild kein Text gekürzt

    Beispiele:
      | Einblendung  |
      | Paar         |
      | Einteilung   |
      | Wertung      |
      | Kiss and Cry |
      | Ergebnis     |
      | Siegerehrung |
      | Podest       |

  Szenariogrundriss: „<Einblendung>“ hält Rand und kürzt keinen Namen
    Angenommen die Lage ist „Formation Finals“
    Und die Lage ist „Formation Kleines Finale gewertet“
    Und die Lage ist „Formation gewertet“
    Und es ist Runde 2 gewählt
    Und es ist die 1. Formation der Startfolge gewählt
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
      | Kiss and Cry |
      | Siegerehrung |
      | Podest       |

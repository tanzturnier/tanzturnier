# language: de
Funktionalität: Sendesprache je Turnier
  Turniere der WDSF erscheinen englisch, alle übrigen in der Sprache der Oberfläche. Es zählt das Turnier,
  nicht der Grafiksatz. Hinweise an den Bediener bleiben in der Sprache der Oberfläche.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde
    Und es ist Runde 1 gewählt

  Szenariogrundriss: „<Einblendung>“ eines WDSF-Turniers ist englisch
    Angenommen die Turnierform ist „WDSF World Open“
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann steht im Bild „<Text>“
    Und steht nirgends „Runde“, „runde“, „Gruppe“, „Walzer“ oder „Danach“

    Beispiele:
      | Einblendung    | Text                     |
      | Einteilung     | Waltz, Heat 1 / 2        |
      | Einteilung     | Next: Waltz, Heat 2 / 2  |
      | Tanz           | Waltz                    |
      | Qualifizierte  | Qualified for            |
      | Ausgeschiedene | Eliminated               |
      | Pause          | Break                    |

  Szenario: Der Grafiksatz der WDSF ändert die Sprache nicht
    Wenn ich den Grafiksatz „wdsf-open“ wähle
    Und ich „Einteilung“ in die Vorschau lege
    Dann enthält der Titel „Langsamer Walzer, Gruppe 1 / 2“

  Szenario: DTV-Grafiken an einem WDSF-Turnier bleiben englisch
    Angenommen die Turnierform ist „WDSF World Open“
    Wenn ich den Grafiksatz „dtv“ wähle
    Und ich „Einteilung“ in die Vorschau lege
    Dann enthält der Titel „Waltz, Heat 1 / 2“
    Und im Bild ist kein Text gekürzt
    Und hinter den Startnummern ist kein Hintergrundbild

  Szenario: Warum etwas gesperrt ist, liest der Bediener auf Deutsch
    Angenommen die Turnierform ist „WDSF World Open“
    Und es ist Runde 2 gewählt
    Wenn ich „Qualifizierte“ in die Vorschau lege
    Dann ist die Vorschau leer
    Und der Hinweis enthält „Nach der Endrunde gibt es keine Qualifikation“

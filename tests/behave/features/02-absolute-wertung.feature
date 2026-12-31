# language: de
Funktionalität: Einzelwertungen bei absoluter Wertung (AJS), Kiss and Cry
  Nach jedem Tanz erscheinen die Kategorien nacheinander, am Ende Summe und Platz dieses Tanzes.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde
    Und die Lage ist „absolute Wertung“
    Und es ist Tanz 2 gewählt
    Und es ist das 2. Paar der Endrunde gewählt

  Szenario: Kiss and Cry beginnt mit dem Namen, alle Punkte sind verdeckt
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Dann ist kein Punktefeld aufgedeckt
    Und der Titel enthält „ / “

  Szenario: Jedes „Auf Sendung“ deckt genau ein Feld auf, zuletzt den Platz
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Und ich so oft sende, bis alle Felder offen sind
    Dann ist bei jedem Senden genau ein Feld dazugekommen
    Und die letzten Felder heißen „Abzug, Gesamt, Platz“
    Und der Platz steht mit „von 3“
    Und die Kategorien und der Abzug ergeben die Gesamtpunkte

  Szenario: Ohne Vorschau deckt ▶ neben „Seite“ genau ein Feld auf, das nächste Paar beginnt verdeckt
    Angenommen der Vorschau-Modus ist aus
    Wenn ich „Kiss and Cry“ sende
    Dann steht Seite 1 auf Sendung
    Wenn ich neben „seite“ auf ▶ klicke
    Dann steht Seite 2 auf Sendung
    Wenn ich neben „paar“ auf ▶ klicke
    Dann steht Seite 1 auf Sendung
    Und ist das 3. Paar der Endrunde auf dem Sendebild

  Szenario: Wer noch nicht vollständig gewertet ist, bekommt keine Punkte
    Angenommen es ist das 5. Paar der Endrunde gewählt
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Dann ist die Vorschau leer

  Szenario: Geänderte Punkte nehmen die Tafel von der Sendung
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Und ich so oft sende, bis alle Felder offen sind
    Und die Lage wird zu „Punkte korrigiert“
    Dann ist die Sendung leer
    Und das Steuerfenster meldet „Punkte dieses Paars haben sich geändert“

  Szenario: „Ergebnis nach Tanz“ erst, wenn alle Paare gewertet sind
    Wenn ich „Ergebnis nach Tanz“ in die Vorschau lege
    Dann ist die Vorschau leer
    Angenommen es ist Tanz 1 gewählt
    Wenn ich „Ergebnis nach Tanz“ in die Vorschau lege
    Dann ist die Vorschau eine Liste

  # Rückmeldung vom 2026-12-31: Die Einzelwertungen gehören nicht auf diese Tafel.
  Szenario: „Ergebnis nach Tanz“ nennt je Paar nur Platz und Punkte
    Angenommen es ist Tanz 1 gewählt
    Wenn ich „Ergebnis nach Tanz“ in die Vorschau lege
    Dann heißen die Spalten „Punkte“

  Szenario: Nach dem letzten Tanz stehen die Punkte je Tanz und gesamt
    Angenommen die Lage ist „absolute Wertung vollständig“
    Wenn ich „Wertung“ in die Vorschau lege
    Dann ist die Vorschau eine Liste
    Und der Untertitel enthält „Höchste Punktzahl gewinnt“

  Szenario: Neun von zehn Tänzen passen ohne gekürzte Zahl
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde
    Und die Lage ist „absolute Wertung über zehn Tänze“
    Wenn ich „Zwischenstand“ in die Vorschau lege
    Dann hat die Vorschau 2 Seiten
    Und im Bild ist kein Text gekürzt
    Wenn ich eine Seite weiterblättere
    Dann ist im Bild kein Text gekürzt

  # AJS 24: Aus den Punkten werden Plätze, eine Punktsumme gibt es nicht.
  Szenario: AJS 24 zeigt nach jedem Tanz die Punkte je Komponente und den Platz, keine Summe
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde
    Und die Lage ist „AJS 24“
    Und es ist Tanz 2 gewählt
    Und es ist das 2. Paar der Endrunde gewählt
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Dann ist kein Punktefeld aufgedeckt
    Wenn ich so oft sende, bis alle Felder offen sind
    Dann ist bei jedem Senden genau ein Feld dazugekommen
    Und die letzten Felder heißen „Technical Qualities, Movement to Music, Partnering Skills, Choreography and Presentation, Platz“
    Und der Platz steht mit „von 3“

  Szenariogrundriss: Medaillenfarben gibt es erst nach dem letzten Tanz (<Einblendung>)
    Angenommen die Lage ist „absolute Wertung“
    Und es ist Tanz 1 gewählt
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann trägt nur Platz 1 eine Medaillenfarbe

    Beispiele:
      | Einblendung        |
      | Zwischenstand      |
      | Ergebnis nach Tanz |

  # Rückmeldung vom 2026-12-31: Die Tafel zeigt die Plätze des einen Tanzes, nicht mehr den Stand über alle.
  Szenario: Auch nach dem letzten Tanz trägt in „Ergebnis nach Tanz“ nur Platz 1 Gold
    Angenommen die Lage ist „absolute Wertung vollständig“
    Und es ist der letzte Tanz gewählt
    Wenn ich „Ergebnis nach Tanz“ in die Vorschau lege
    Dann trägt nur Platz 1 eine Medaillenfarbe

  Szenario: Auch im Skatingsystem zeigt ein einzelner Tanz keine Medaillen
    Angenommen es ist Tanz 1 gewählt
    Wenn ich „Ergebnis nach Tanz“ in die Vorschau lege
    Dann trägt nur Platz 1 eine Medaillenfarbe

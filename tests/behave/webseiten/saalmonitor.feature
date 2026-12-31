# language: de
Funktionalität: Saalmonitor im Browser
  Was an der Wand steht, muss zur Siegerehrung passen und darf nichts vorwegnehmen.

  Szenariogrundriss: Kombinierte Turniere zeigen überall dieselben Plätze
    Wenn ich am Monitor nur das <Turnier> Turnier öffne
    Dann stehen dort dieselben Plätze wie in der Rotation

    Beispiele:
      | Turnier  |
      | führende |
      | Partner  |

  Szenariogrundriss: Vor der Freigabe steht nirgends ein Ergebnis
    Angenommen im kombinierten Turnier läuft noch die Siegerehrung
    Wenn ich am Monitor nur das <Turnier> Turnier öffne
    Dann steht dort die Startliste und kein Platz
    Und liefert der Server für beide Turniere kein Ergebnis

    Beispiele:
      | Turnier  |
      | führende |
      | Partner  |

  Szenario: Eine Disqualifikation verrät nicht, in welchem Tanz sie geschah
    Angenommen im Turnier mit absoluter Wertung ist ein Paar der Endrunde ab dem zweiten Tanz disqualifiziert
    Wenn ich am Monitor nur das absolut gewertete Turnier öffne
    Dann steht das disqualifizierte Paar mit D ohne Punkte am Ende

  Szenariogrundriss: Lange Listen werden nicht abgeschnitten
    Dann ist in der Rotation am <Gerät> jede Zeile jedes Ergebnisses zu sehen
    Wenn ich am <Gerät> nur das absolut gewertete Turnier öffne
    Dann ist die ganze Tabelle zu sehen

    Beispiele:
      | Gerät            |
      | Monitor          |
      | Monitor hochkant |

  # Prüfrunde 2026-12-31, MP-5: Mit zwölf Zeilen schrumpften die Namen auf 36 von 1080 Bildpunkten.
  Szenario: Namen sind aus dem Saal zu lesen
    Dann sind die Namen in der Rotation am Monitor mindestens 42 Tausendstel der Bildhöhe groß

  Szenariogrundriss: Neben einem WDSF-Turnier steht in der Rotation alles in einer Sprache
    Wenn ich die Rotation mit dem Ergebnis des <Verband>-Turniers ohne Angabe einer Sprache öffne
    Dann sind Überschrift, Zahl der Starter und Spaltenköpfe englisch

    Beispiele:
      | Verband |
      | DTV     |
      | WDSF    |

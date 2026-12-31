# language: de
Funktionalität: Jede Einblendung beantwortet die Frage, die der Zuschauer gerade hat
  Anforderungen des Prüfers für Fernsehgrafik an den Informationsgehalt.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde

  Szenario: Der Tanz nennt Turnier, Runde, Fortschritt und Zahl der Paare
    Wenn ich „Tanz“ in die Vorschau lege
    Dann ist die Vorschau eine Bauchbinde
    Und der Titel lautet „Langsamer Walzer“
    Und der Untertitel lautet „Hauptgruppe C Standard · Endrunde · Tanz 1 von 5 · 6 Paare“

  Szenario: In der Vorrunde steht dabei, wie viele Paare weiterkommen sollen
    Angenommen es ist Runde 1 gewählt
    Wenn ich „Tanz“ in die Vorschau lege
    Dann enthält der Untertitel „9 Paare“
    Und der Untertitel enthält „Ziel: 6 weiter“

  Szenario: Das Paar steht mit Startnummer, Verein, Turnier und Runde
    Wenn ich „Paar“ in die Vorschau lege
    Dann ist die Vorschau eine Bauchbinde
    Und die Zeile darüber lautet „Hauptgruppe C Standard · Endrunde“
    Und der Titel enthält „ / “
    Und die Kennung ist eine Startnummer der Endrunde
    Und der Untertitel ist nicht leer

  Szenariogrundriss: Herkunft als Flagge und in Worten
    Angenommen die Lage ist „<Lage>“
    Wenn ich „Paar“ in die Vorschau lege
    Dann beginnt die Flagge mit „<Flagge>“
    Und der Untertitel enthält „<Text>“
    Wenn ich „Ergebnis“ in die Vorschau lege
    Dann trägt jede Zeile eine Flagge, die mit „<Flagge>“ beginnt

    Beispiele:
      | Lage                             | Flagge | Text   |
      | WDSF-Turnier                     | land/  | ·      |
      | DTV-Turnier mit Landesverbänden  | ltv/   | ·      |

  Szenario: Eine unbekannte Nation wird nicht geraten, sondern dem Bediener gemeldet
    Angenommen die Lage ist „unbekannte Nation“
    Wenn ich „Paar“ in die Vorschau lege
    Dann ist keine Flagge zu sehen
    Und das Steuerfenster meldet „XXX“

  Szenario: Bis 24 Paare erscheinen Qualifizierte mit Namen
    Angenommen es ist Runde 1 gewählt
    Wenn ich „Qualifizierte“ in die Vorschau lege
    Dann ist die Vorschau eine Liste
    Und der Titel lautet „Qualifiziert für die Endrunde“
    Und der Untertitel enthält „6 von 9 weiter“
    Und alle Seiten zusammen nennen 6 Paare mit Namen

  Szenario: 24 Qualifizierte stehen noch mit Namen, auf mehreren Seiten
    Angenommen die Lage ist „24 von 48 Paaren weiter“
    Und es ist Runde 1 gewählt
    Wenn ich „Qualifizierte“ in die Vorschau lege
    Dann ist die Vorschau eine Liste
    Und alle Seiten zusammen nennen 24 Paare mit Namen

  Szenario: Mehr als 24 Qualifizierte stehen als Startnummern
    Angenommen die Lage ist „30 von 48 Paaren weiter“
    Und es ist Runde 1 gewählt
    Wenn ich „Qualifizierte“ in die Vorschau lege
    Dann ist die Vorschau eine Tafel mit 30 Startnummern

  Szenario: Die Einteilung nennt Tanz, Gruppe, alle Startnummern und wer danach tanzt
    Angenommen es ist Runde 1 gewählt
    Wenn ich „Einteilung“ in die Vorschau lege
    Dann ist die Vorschau eine Nummerntafel
    Und der Titel enthält „Gruppe 1 / 2“
    Und danach kommt „Danach: Langsamer Walzer, Gruppe 2 / 2“ mit den Startnummern dieser Gruppe

  Szenario: Nach der letzten Gruppe kommt die erste des nächsten Tanzes
    Angenommen es ist Runde 1 gewählt
    Wenn ich „Einteilung“ in die Vorschau lege
    Und ich eine Gruppe weiterblättere
    Dann enthält der Titel „Gruppe 2 / 2“
    Und danach kommt „Danach: Tango, Gruppe 1 / 2“ mit den Startnummern dieser Gruppe

  Szenario: In der Endrunde ohne Auslosung tanzen alle zusammen
    Angenommen es ist Runde 2 gewählt
    Wenn ich „Einteilung“ in die Vorschau lege
    Dann ist die Vorschau eine Tafel mit 6 Startnummern
    Und der Titel enthält „Gruppe 1 / 1“
    Und danach kommt „Danach: Tango, Gruppe 1 / 1“ mit den Startnummern dieser Gruppe

  Szenario: Nach dem letzten Tanz kommt nichts mehr
    Angenommen es ist Runde 2 gewählt
    Und es ist Tanz 5 gewählt
    Wenn ich „Einteilung“ in die Vorschau lege
    Dann ist die Vorschau eine Tafel mit 6 Startnummern
    Und danach kommt nichts

  Szenario: Auf Wunsch nennt die Einteilung Namen
    Angenommen es ist Runde 1 gewählt
    Und die Einteilung zeigt Namen
    Wenn ich „Einteilung“ in die Vorschau lege
    Dann ist die Vorschau eine Liste
    Und der Titel enthält „Gruppe 1 / 2“
    Und jede Zeile nennt einen Namen

  Szenario: Ausgeschiedene Paare erfahren ihren Platz
    Angenommen es ist Runde 1 gewählt
    Wenn ich „Ausgeschiedene“ in die Vorschau lege
    Dann ist die Vorschau eine Liste
    Und jede Zeile enthält „Platz“

  Szenario: Seite 1 des Ergebnisses ist genau die Endrunde
    Wenn ich „Ergebnis“ in die Vorschau lege
    Dann stehen auf der Seite die Plätze 1 bis 6
    Wenn ich eine Seite weiterblättere
    Dann beginnt die Seite nach Platz 6

  Szenario: Ein geteilter Platz ist als geteilt zu erkennen
    Angenommen die Lage ist „Platz 1 geteilt“
    Wenn ich „Ergebnis“ in die Vorschau lege
    Dann steht in den ersten beiden Zeilen der Platz „1.–2.“

  Szenario: Wer disqualifiziert ist, steht ohne Platz und ohne Zahlen am Ende
    Angenommen die Lage ist „Disqualifikation in der Endrunde“
    Wenn ich „Wertung“ in die Vorschau lege
    Dann hat die letzte Zeile den Platz „–“
    Und die letzte Zeile zeigt „ohne Platz“ und keine Zahlen

  Szenario: Die Wertung zeigt jeden Tanz, die Summe und wie sie zu lesen ist
    Wenn ich „Wertung“ in die Vorschau lege
    Dann heißen die Spalten „Langsamer Walzer, Tango, Wiener Walzer, Slowfox, Quickstep, Summe“
    Und in jeder Zeile ergeben die Tänze die Summe
    Und der Untertitel enthält „Niedrigste Summe gewinnt“

  Szenario: Zehn Tänze stehen ausgeschrieben auf zwei Seiten
    Angenommen die Lage ist „zehn Tänze“
    Wenn ich „Wertung“ in die Vorschau lege
    Dann heißen die Spalten „Langsamer Walzer, Tango, Wiener Walzer, Slowfox, Quickstep, Summe aus 10 Tänzen“
    Wenn ich eine Seite weiterblättere
    Dann heißen die Spalten „Samba, Cha-Cha-Cha, Rumba, Paso Doble, Jive, Summe aus 10 Tänzen“
    Und im Bild ist kein Text gekürzt

  Szenario: Die Punkte aus neun Tänzen heißen nicht wie die der fünf gezeigten
    Angenommen die Lage ist „absolute Wertung über zehn Tänze“
    Wenn ich „Zwischenstand“ in die Vorschau lege
    Dann heißen die Spalten „Langsamer Walzer, Tango, Wiener Walzer, Slowfox, Quickstep, Gesamt aus 9 Tänzen“

  Szenario: Der Zwischenstand zeigt die schon gewerteten Tänze
    Angenommen die Lage ist „letzter Tanz offen“
    Wenn ich „Zwischenstand“ in die Vorschau lege
    Dann lautet der Titel „Zwischenstand nach Tanz 4 von 5“
    Und in jeder Zeile ergeben die Tänze die Summe

  Szenario: Ein Kleines Finale heißt auch so
    Angenommen die Lage ist „Kleines Finale“
    Und es ist Runde 2 gewählt
    Wenn ich „Tanz“ in die Vorschau lege
    Dann enthält der Untertitel „Kleines Finale“
    Wenn ich „Wertung“ in die Vorschau lege
    Dann lautet der Titel „Wertung Kleines Finale“

  Szenario: Beim Sieger steht, was er gewonnen hat
    Wenn ich „Siegerehrung“ in die Vorschau lege
    Und ich bis zu Platz 1 blättere
    Dann lautet die Kennung „1.“
    Und die Zeile darüber lautet „Sieger · Hauptgruppe C Standard“

  Szenario: Das Podest zeigt die ersten drei nebeneinander
    Wenn ich „Podest“ in die Vorschau lege
    Dann ist die Vorschau eine Tafel mit 3 Paaren
    Und der Untertitel lautet „Hauptgruppe C Standard“

  Szenario: Die Eröffnung nennt Veranstaltung, Turnier, Ort und Datum
    Wenn ich „Eröffnung“ in die Vorschau lege
    Dann lautet der Titel „Herbstpokal Musterstadt 2026“
    Und hervorgehoben steht „Hauptgruppe C Standard“
    Und der Untertitel lautet „Musterstadt · 19. Dezember 2026“

  Szenario: Das Wertungsgericht hat eine eigene Tafel
    Wenn ich „Wertungsgericht“ in die Vorschau lege
    Dann lautet der Titel „Wertungsgericht“
    Und alle Seiten zusammen nennen 5 Personen mit Namen

  Szenario: Die Pausentafel sagt, wann und womit es weitergeht
    Angenommen die Pause endet in 600 Sekunden mit „Endrunde Hauptgruppe“
    Wenn ich „Pause“ in die Vorschau lege
    Dann beginnt die hervorgehobene Zeile mit „Weiter um “
    Und der Untertitel lautet „mit Endrunde Hauptgruppe“

  Szenario: Ist die Pause vorbei, ändert sich die Tafel auf Sendung von selbst
    Angenommen die Pause endet in 2 Sekunden mit „Endrunde Hauptgruppe“
    Wenn ich „Pause“ sende
    Dann beginnt auf Sendung die hervorgehobene Zeile mit „Weiter um “
    Wenn 3200 ms vergehen
    Dann beginnt auf Sendung die hervorgehobene Zeile mit „Gleich geht es weiter“

  Szenario: Zeitplan und „Als Nächstes“ kommen aus dem veröffentlichten Zeitplan
    Angenommen die Lage ist „Zeitplan im Entwurf“
    Wenn ich „Zeitplan“ in die Vorschau lege
    Dann ist die Vorschau leer
    Angenommen die Lage ist „Zeitplan veröffentlicht“
    Wenn ich „Zeitplan“ in die Vorschau lege
    Dann ist die Vorschau eine Liste
    Und die erste Zeile beginnt mit „Jetzt“
    Wenn ich „Als Nächstes“ in die Vorschau lege
    Dann ist die Vorschau eine Bauchbinde
    Und die Kennung ist eine Uhrzeit
    Und der Untertitel enthält „Als Nächstes“

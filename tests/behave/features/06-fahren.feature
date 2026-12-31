# language: de
Funktionalität: Eine Person fährt die Einblendungen sicher durch die Livesendung

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde

  Szenario: Was vorher geprobt wurde, geht beim Start nicht hinaus
    Wenn ich „Paar“ sende
    Und ich die Ausgabe starte
    Dann ist die Ausgabe leer
    Und die Sendung ist leer

  Szenariogrundriss: Taste <Taste> blendet „<Einblendung>“ ein und wieder aus
    Angenommen der Vorschau-Modus ist aus
    Wenn ich die Taste <Taste> drücke
    Dann ist auf Sendung „<Einblendung>“
    Wenn ich die Taste <Taste> drücke
    Dann ist die Sendung leer

    Beispiele:
      | Taste    | Einblendung    |
      | T        | Tanz           |
      | P        | Paar           |
      | O        | Offizielle     |
      | E        | Ergebnis       |
      | S        | Siegerehrung   |
      | U        | Uhr            |
      | Shift+P  | Pause          |
      | Shift+E  | Eröffnung      |

  Szenario: Eine eigene Taste bleibt nach dem Schließen des Fensters und ersetzt die alte
    Angenommen „Paar“ liegt auf der Taste F5
    Und der Vorschau-Modus ist aus
    Dann liegt auf der Taste P nichts mehr
    Wenn ich die Taste F5 drücke
    Dann ist auf Sendung „Paar“

  Szenario: Eine andere Einblendung löst die laufende mit einem Druck ab
    Angenommen der Vorschau-Modus ist aus
    Wenn ich die Taste P drücke
    Und ich die Taste T drücke
    Dann ist auf Sendung „Tanz“

  Szenariogrundriss: Ohne Vorschau schaltet ▶ neben „<Feld>“ die laufende Einblendung „<Einblendung>“ weiter
    Angenommen der Vorschau-Modus ist aus
    Wenn ich „<Einblendung>“ sende
    Und ich mir die Sendung merke
    Und ich neben „<Feld>“ auf ▶ klicke
    Dann ist auf Sendung „<Einblendung>“
    Und die Sendung ist eine andere als vorher

    Beispiele:
      | Einblendung | Feld        |
      | Paar        | paar        |
      | Offizielle  | offizieller |
      | Tanz        | tanz        |
      | Ergebnis    | seite       |

  Szenario: ▶ neben einem fremden Feld sendet nichts
    Angenommen der Vorschau-Modus ist aus
    Wenn ich „Offizielle“ sende
    Und ich mir die Sendung merke
    Und ich neben „paar“ auf ▶ klicke
    Dann ist die Sendung dieselbe wie vorher

  Szenario: ▶ blendet nichts ein, wenn nichts auf Sendung ist
    Angenommen der Vorschau-Modus ist aus
    Wenn ich „Paar“ sende
    Und ich ausblende
    Und ich neben „paar“ auf ▶ klicke
    Dann ist die Sendung leer

  Szenario: Mit Vorschau ändert ▶ nur die Vorschau
    Wenn ich „Paar“ sende
    Und ich mir die Sendung merke
    Und ich neben „paar“ auf ▶ klicke
    Dann ist die Sendung dieselbe wie vorher

  Szenario: ▶ neben „Platz“ sendet ein gesperrtes Ergebnis nur nach Rückfrage
    Angenommen der Vorschau-Modus ist aus
    Und die Ausgabe läuft
    Wenn ich die Taste S drücke und die Rückfrage bestätige
    Und ich mir die Sendung merke
    Und das Ergebnis wieder gesperrt ist
    Und ich neben „platz“ auf ▶ klicke und die Rückfrage ablehne
    Dann ist die Sendung dieselbe wie vorher

  Szenario: Ohne Vorschau wechselt eine Auswahl in der Liste erst mit dem Knopf
    Angenommen der Vorschau-Modus ist aus
    Wenn ich die Startnummer des 1. Paars der Endrunde tippe
    Dann ist das 1. Paar der Endrunde auf Sendung
    Wenn ich ein Paar weiterblättere
    Dann ist das 1. Paar der Endrunde auf Sendung
    Wenn ich den Knopf „Auswahl übernehmen“ drücke
    Dann ist auf Sendung „Paar“
    Und das 1. Paar der Endrunde ist nicht mehr auf Sendung

  Szenario: Ohne Vorschau blättert Strg+Pfeil auf Sendung
    Angenommen der Vorschau-Modus ist aus
    Wenn ich die Startnummer des 1. Paars der Endrunde tippe
    Und ich die Taste Ctrl+Right drücke
    Dann ist auf Sendung „Paar“
    Und das 1. Paar der Endrunde ist nicht mehr auf Sendung

  Szenario: Auch ohne Vorschau geht das Ergebnis nur nach Rückfrage hinaus
    Angenommen der Vorschau-Modus ist aus
    Und die Ausgabe läuft
    Wenn ich die Taste P drücke
    Und ich die Taste E drücke und die Rückfrage ablehne
    Dann ist auf Sendung „Paar“
    Wenn ich die Taste P drücke
    Dann ist die Sendung leer
    Wenn ich die Taste E drücke und die Rückfrage bestätige
    Dann ist auf Sendung „Ergebnis“

  Szenario: Was es noch nicht gibt, lässt sich nicht drücken
    Angenommen der Vorschau-Modus ist aus
    Dann ist der Knopf „Infotext“ gesperrt und nennt „Beide Zeilen sind leer“
    Und der Knopf „Kiss and Cry“ ist gesperrt
    Und der Knopf „Paar“ ist frei
    Wenn ich die Taste K drücke
    Dann ist die Sendung leer
    Und das Steuerfenster meldet „„Kiss and Cry“ ist gerade nicht verfügbar“

  Szenariogrundriss: Im Vorschau-Modus legt Taste <Taste> „<Einblendung>“ in die Vorschau und leert sie wieder
    Wenn ich die Taste <Taste> drücke
    Dann liegt „<Einblendung>“ in der Vorschau
    Und die Sendung ist leer
    Wenn ich die Taste <Taste> drücke
    Dann ist die Vorschau leer

    Beispiele:
      | Taste    | Einblendung    |
      | T        | Tanz           |
      | E        | Ergebnis       |
      | Shift+P  | Pause          |

  Szenario: Senden, blättern und ausblenden ohne Maus
    Wenn ich die Taste P drücke
    Und ich die Taste Ctrl+Return drücke
    Dann ist auf Sendung „Paar“
    Wenn ich die Taste Ctrl+Left drücke
    Und ich die Taste Ctrl+Right drücke
    Dann ist auf Sendung „Paar“
    Wenn ich die Taste Ctrl+Shift+Return drücke
    Dann ist die Sendung leer

  Szenario: Eine getippte Startnummer holt das Paar in die Vorschau
    Wenn ich die Startnummer des 3. Paars der Endrunde tippe
    Dann liegt das 3. Paar der Endrunde in der Vorschau
    Und die Sendung ist leer

  Szenario: Bauchbinden verschwinden nach der eingestellten Zeit, die Vorschau bleibt
    Angenommen Bauchbinden blenden nach 1 Sekunde aus
    Wenn ich „Paar“ sende
    Und 600 ms vergehen
    Dann ist auf Sendung „Paar“
    Wenn 900 ms vergehen
    Dann ist die Sendung leer
    Und „Paar“ liegt in der Vorschau

  Szenario: Listen und Siegerehrung bleiben stehen
    Angenommen Bauchbinden blenden nach 1 Sekunde aus
    Wenn ich „Ergebnis“ sende
    Und 1400 ms vergehen
    Dann ist auf Sendung „Ergebnis“
    Wenn ich „Siegerehrung“ sende
    Und 1400 ms vergehen
    Dann ist auf Sendung „Siegerehrung“

  Szenario: Das Testbild kommt nur nach Rückfrage über eine laufende Sendung
    Angenommen die Ausgabe läuft
    Wenn ich „Paar“ sende
    Und ich den Knopf „Testbild“ drücke und die Rückfrage ablehne
    Dann ist das Testbild aus
    Wenn ich den Knopf „Testbild“ drücke und die Rückfrage bestätige
    Dann ist das Testbild an
    Wenn ich ausblende
    Dann ist das Testbild aus

  Szenario: Die laufende Ausgabe schließt nicht ohne Rückfrage
    Angenommen die Ausgabe läuft
    Wenn ich „Paar“ sende
    Und ich das Ausgabefenster schließe und die Rückfrage ablehne
    Dann läuft die Ausgabe
    Und auf Sendung ist „Paar“
    Wenn ich das Ausgabefenster schließe und die Rückfrage bestätige
    Dann läuft die Ausgabe nicht

  @zwei-bildschirme
  Szenario: Ein abgezogener Bildschirm wird gemeldet und läuft danach weiter
    Angenommen die Ausgabe läuft als Vollbild
    Wenn ich „Paar“ sende
    Und der Bildschirm der Ausgabe verschwindet
    Dann liegt die Ausgabe nicht über der Bedienung
    Und das Steuerfenster meldet „Der Bildschirm der Ausgabe ist weg“
    Wenn der Bildschirm der Ausgabe wiederkommt
    Dann ist die Ausgabe wieder zu sehen
    Und auf Sendung ist „Paar“

  Szenario: Eine neue Einblendung beginnt auf Seite 1
    Wenn ich „Ergebnis“ in die Vorschau lege
    Und ich eine Seite weiterblättere
    Und ich „Paar“ in die Vorschau lege
    Und ich „Ergebnis“ in die Vorschau lege
    Dann ist Seite 1 gewählt

  Szenario: Ein anderer Tanz beginnt wieder mit Gruppe 1
    Angenommen es ist Runde 1 gewählt
    Wenn ich „Einteilung“ in die Vorschau lege
    Und ich eine Gruppe weiterblättere
    Und ich einen Tanz weiterblättere
    Dann ist Gruppe 1 gewählt

  Szenario: Eine andere Runde beginnt wieder mit dem ersten Tanz
    Angenommen es ist Runde 1 gewählt
    Und es ist Tanz 3 gewählt
    Wenn ich eine Runde weiterblättere
    Dann ist Tanz 1 gewählt

  Szenario: Die stehende Tafel zählt als „Auf Sendung“
    Angenommen die Ausgabe läuft
    Wenn ich die Tafel mit dem Tanz einschalte
    Dann steht über dem Sendebild „Langsamer Walzer“

  Szenario: Eine veraltete Tafel wird rot gemeldet
    Angenommen die Lage ist „Turnier läuft in der Vorrunde“
    Und die Ausgabe läuft
    Wenn ich die Tafel mit dem Tanz einschalte
    Dann meldet das Steuerfenster rot „Oben links steht noch“

  Szenario: Die Tafel wechselt erst mit dem gesendeten Tanz
    Angenommen die Ausgabe läuft
    Wenn ich die Tafel mit dem Tanz einschalte
    Und ich „Tanz“ in die Vorschau lege
    Und ich einen Tanz weiterblättere
    Dann zeigt die Tafel „Langsamer Walzer“
    Wenn ich sende
    Dann zeigt die Tafel „Tango“

  Szenario: Das Programm weist auf die laufende Runde hin, schaltet aber nicht um
    Angenommen es ist Runde 1 gewählt
    Und die Lage ist „Turnier läuft in der Endrunde“
    Wenn ich „Tanz“ in die Vorschau lege
    Dann ist Runde 1 gewählt
    Und das Steuerfenster meldet „Endrunde“

  Szenario: Das Mausrad verstellt nichts
    Wenn ich „Paar“ in die Vorschau lege
    Und ich das Mausrad über allen Feldern drehe
    Dann ist die Auswahl unverändert

  Szenario: Das Wertungsgericht blättert auf Sendung von selbst und beginnt nach der letzten Seite vorn
    Angenommen die Lage ist „absolute Wertung“
    Wenn ich Listen „wertungsgericht“ alle 1 Sekunden blättern lasse
    Und ich „Wertungsgericht“ sende
    Dann steht auf Sendung Seite 1 von 2
    Wenn 1500 ms vergehen
    Dann steht auf Sendung Seite 2 von 2
    Wenn 1000 ms vergehen
    Dann steht auf Sendung Seite 1 von 2
    Wenn ich ausblende
    Und 1500 ms vergehen
    Dann ist die Sendung leer

  Szenariogrundriss: Andere Listen blättern nur, wenn es so eingestellt ist (<Was>)
    Wenn ich Listen „<Was>“ alle 1 Sekunden blättern lasse
    Und ich „Ergebnis“ sende
    Und 1500 ms vergehen
    Dann steht auf Sendung Seite <Seite> von 2

    Beispiele:
      | Was             | Seite |
      | wertungsgericht | 1     |
      | nie             | 1     |
      | alle            | 2     |

  Szenario: Auch Startnummern auf mehreren Seiten blättern von selbst
    Angenommen die Lage ist „140 von 240 Paaren weiter“
    Und es ist Runde 1 gewählt
    Wenn ich Listen „alle“ alle 1 Sekunden blättern lasse
    Und ich „Qualifizierte“ sende
    Und 1500 ms vergehen
    Dann steht auf Sendung Seite 2 von 2

  Szenario: Eine andere Vorschau bleibt beim Blättern auf Sendung stehen
    Wenn ich Listen „alle“ alle 1 Sekunden blättern lasse
    Und ich „Ergebnis“ sende
    Und ich „Einteilung“ in die Vorschau lege
    Und 1500 ms vergehen
    Dann steht auf Sendung Seite 2 von 2
    Und steht die Vorschau auf Seite 1

  Szenario: Kiss and Cry blendet von selbst aus
    Angenommen die Lage ist „absolute Wertung“
    Und Bauchbinden blenden nach 1 Sekunde aus
    Und es ist das 2. Paar der Endrunde gewählt
    Wenn ich „Kiss and Cry“ sende
    Und 1500 ms vergehen
    Dann ist die Sendung leer

  Szenario: Deckt Kiss and Cry von selbst auf, blendet es erst nach dem letzten Feld aus
    Angenommen die Lage ist „absolute Wertung“
    Und Bauchbinden blenden nach 2 Sekunde aus
    Und es ist das 2. Paar der Endrunde gewählt
    Wenn ich „Kiss and Cry“ in die Vorschau lege
    Und ich von selbst alle 1 Sekunden aufdecken lasse
    Und bis zum letzten Feld gewartet ist
    Dann sind auf Sendung alle Felder offen
    Wenn 2500 ms vergehen
    Dann ist die Sendung leer

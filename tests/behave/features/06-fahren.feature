# language: de
Funktionalität: Eine Person fährt die Einblendungen sicher durch die Livesendung

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde

  Szenario: Was vorher geprobt wurde, geht beim Start nicht hinaus
    Wenn ich „Paar“ sende
    Und ich die Ausgabe starte
    Dann ist die Ausgabe leer
    Und die Sendung ist leer

  Szenariogrundriss: Taste <Taste> legt „<Einblendung>“ in die Vorschau
    Wenn ich die Taste <Taste> drücke
    Dann liegt „<Einblendung>“ in der Vorschau
    Und die Sendung ist leer

    Beispiele:
      | Taste    | Einblendung    |
      | F1       | Tanz           |
      | F2       | Paar           |
      | F3       | Offizielle     |
      | F7       | Ergebnis       |
      | F9       | Siegerehrung   |
      | F10      | Pause          |
      | Shift+F1 | Eröffnung      |
      | Shift+F3 | Zwischenstand  |
      | Shift+F7 | Kiss and Cry   |

  Szenario: Senden, blättern und ausblenden ohne Maus
    Wenn ich die Taste F2 drücke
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

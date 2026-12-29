# language: de
Funktionalität: Einblendungen ohne Bediener
  Fehlt am Turniertag jemand für die Videoausgabe, blendet die Automatik nach dem Ablauf ein.
  Sie zeigt nie mehr, als der Ablauf schon freigegeben hat.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde

  Szenario: Vor dem Beginn und in der Vorrunde
    Angenommen die Lage ist „Ablauf: Check-in“
    Wenn ich die Automatik einschalte
    Und 20 Sekunden vergehen
    Dann war „Infotext“ von selbst zu sehen
    Und stand dabei „Gleich geht es los“ im Bild
    Wenn die Lage zu „Ablauf: Vorrunde wird gewertet“ wird
    Und 60 Sekunden vergehen
    Dann war „Einteilung“ von selbst zu sehen
    Und stand dabei „Vorrunde“ im Bild
    Und war „Qualifizierte“ nicht zu sehen

  Szenario: Das Tanzen bleibt zu sehen
    Angenommen die Lage ist „Ablauf: Vorrunde wird gewertet“
    Wenn ich die Automatik einschalte
    Und 120 Sekunden vergehen
    Und 60 Sekunden vergehen
    Dann war „Einteilung“ nicht zu sehen
    Und war „Infotext“ von selbst zu sehen

  Szenario: Wer weiter ist, erfährt der Saal zuerst
    Angenommen die Lage ist „Ablauf: Qualifikation der Vorrunde“
    Wenn ich die Automatik einschalte
    Und 300 Sekunden vergehen
    Dann war nichts zu sehen
    Wenn die Lage zu „Ablauf: Endrunde angelegt“ wird
    Und 200 Sekunden vergehen
    Dann war „Qualifizierte“ erst nach 119 Sekunden zu sehen

  Szenario: Das Ergebnis erst nach dem Abschluss des Turniers
    Angenommen die Lage ist „Ablauf: Endrunde wird gewertet“
    Wenn ich die Automatik einschalte
    Und 400 Sekunden vergehen
    Dann war „Ergebnis“ nicht zu sehen
    Und war „Wertung“ nicht zu sehen
    Wenn die Lage zu „Ablauf: Endrunde ausgewertet“ wird
    Und 400 Sekunden vergehen
    Dann war nichts zu sehen
    Wenn die Lage zu „Ablauf: Turnier abgeschlossen“ wird
    Und 100 Sekunden vergehen
    Dann war nichts zu sehen
    Wenn 60 Sekunden vergehen
    Dann war „Ergebnis“ von selbst zu sehen

  Szenario: Zurück an einer früheren Runde wird berichtigt, nicht getanzt
    Angenommen die Lage ist „Ablauf: Endrunde wird gewertet“
    Wenn ich die Automatik einschalte
    Und 200 Sekunden vergehen
    Dann war „Qualifizierte“ von selbst zu sehen
    Wenn die Lage zu „Ablauf: zurück an der Vorrunde“ wird
    Und 200 Sekunden vergehen
    Dann war nichts zu sehen
    Wenn die Lage zu „Ablauf: Endrunde angelegt“ wird
    Und 200 Sekunden vergehen
    Dann war „Qualifizierte“ erst nach 119 Sekunden zu sehen

  Szenario: Nach einer Korrektur zählt der neue Abschluss
    Angenommen die Lage ist „Ablauf: nach Korrektur neu abgeschlossen“
    Wenn ich die Automatik einschalte
    Und 200 Sekunden vergehen
    Dann war „Ergebnis“ erst nach 119 Sekunden zu sehen

  Szenario: Ein wieder geöffnetes Turnier hält das laufende nicht auf
    Angenommen die Lage ist „Ablauf: Turnier abgeschlossen“
    Und die Lage ist „Ablauf: wieder geöffnet“
    Und die Lage ist „Ablauf: nächstes Turnier wird gewertet“
    Wenn ich die Automatik einschalte
    Und 200 Sekunden vergehen
    Dann war „Infotext“ von selbst zu sehen
    Und stand dabei „Hauptgruppe B Standard“ im Bild
    Und war „Ergebnis“ nicht zu sehen

  Szenario: Das Ergebnis kommt einmal, auch wenn schon das nächste Turnier läuft
    Angenommen die Lage ist „Ablauf: Turnier abgeschlossen“
    Und die Lage ist „Ablauf: nächstes Turnier wird gewertet“
    Wenn ich die Automatik einschalte
    Und 200 Sekunden vergehen
    Dann war „Ergebnis“ von selbst zu sehen
    Und war „Einteilung“ von selbst zu sehen
    Wenn 300 Sekunden vergehen
    Dann war „Ergebnis“ nicht zu sehen

  Szenario: Ein altes Ergebnis kommt nicht mehr
    Angenommen die Lage ist „Ablauf: vor einer Stunde abgeschlossen“
    Wenn ich die Automatik einschalte
    Und 200 Sekunden vergehen
    Dann war „Ergebnis“ nicht zu sehen

  Szenario: Eine Korrektur nimmt das Ergebnis weg
    Angenommen die Lage ist „Ablauf: Turnier abgeschlossen“
    Wenn ich die Automatik einschalte
    Und 125 Sekunden vergehen
    Dann war „Ergebnis“ von selbst zu sehen
    Wenn die Lage zu „eine Wertung fehlt“ wird
    Und 200 Sekunden vergehen
    Dann war „Ergebnis“ nicht zu sehen

  Szenario: Ohne geführten Ablauf zeigt sie nichts
    Angenommen die Lage ist „nur Vorrunde“
    Wenn ich die Automatik einschalte
    Und 200 Sekunden vergehen
    Dann war „Einteilung“ nicht zu sehen
    Und war „Infotext“ nicht zu sehen

  Szenario: Von Hand geht immer vor
    Angenommen die Lage ist „Ablauf: Vorrunde wird gewertet“
    Wenn ich mir die Auswahl im Steuerfenster merke
    Und ich die Automatik einschalte
    Und 5 Sekunden vergehen
    Dann war „Einteilung“ von selbst zu sehen
    Und die Auswahl im Steuerfenster ist unverändert
    Und die Automatik ist an
    Wenn ich ausblende
    Dann die Automatik ist aus
    Wenn 200 Sekunden vergehen
    Dann war nichts zu sehen

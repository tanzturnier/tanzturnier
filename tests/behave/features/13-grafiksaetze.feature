# language: de
Funktionalität: Grafiksätze der Verbände
  Die Sätze von DTV und WDSF liegen im Programm. Sie ändern das Aussehen, nie den Inhalt und nie eine Sperre.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde

  Szenariogrundriss: Der Satz gilt sofort, in der Veranstaltung steht nur sein Name
    Wenn ich „Paar“ in die Vorschau lege
    Und ich den Grafiksatz „<Satz>“ wähle
    Dann gilt der Grafiksatz „<Satz>“
    Und die Veranstaltung enthält keine Vorlage als Inhalt
    Und das Bild sieht anders aus als im Auslieferungszustand
    Und im Bild ist kein Text gekürzt

    Beispiele:
      | Satz                |
      | dtv                 |
      | wdsf-world-european |
      | wdsf-grandslam      |
      | wdsf-open           |
      | wdsf-pd             |

  Szenario: Ein Turnier hat seinen eigenen Satz, die übrigen behalten den der Veranstaltung
    Wenn ich den Grafiksatz „dtv“ wähle
    Und ich für dieses Turnier den Grafiksatz „wdsf-pd“ wähle
    Dann gilt der Grafiksatz „wdsf-pd“
    Wenn ich zum 2. Turnier wechsle
    Dann gilt der Grafiksatz „dtv“
    Wenn ich zum 1. Turnier wechsle
    Dann gilt der Grafiksatz „wdsf-pd“

  Szenariogrundriss: Der Vorschlag richtet sich nach der Turnierform
    Angenommen die Turnierform ist „<Form>“
    Dann schlägt das Steuerfenster „<Satz>“ vor

    Beispiele:
      | Form            | Satz                                 |
      | OT              | DTV                                  |
      | WDSF Grand Slam | WDSF GrandSlam                       |
      | WDSF WM         | WDSF World and European Championship |
      | WDSF World Open | WDSF Open                            |

  Szenario: Kiss and Cry im Satz der WDSF verrät Gesamtpunkte und Platz erst beim Aufdecken
    Angenommen die Lage ist „absolute Wertung“
    Und es ist Tanz 2 gewählt
    Und es ist das 2. Paar der Endrunde gewählt
    Wenn ich den Grafiksatz „wdsf-world-european“ wähle
    Und ich „Kiss and Cry“ in die Vorschau lege
    Dann erscheinen beim Aufdecken im Bild nacheinander „TQ, MM, PS, CP, Abzug, Gesamt, Platz“

  Szenario: Vor der Freigabe bleibt auch mit Grafiksatz das Ergebnis gesperrt
    Angenommen die Lage ist „eine Wertung fehlt“
    Und es ist Runde 2 gewählt
    Wenn ich den Grafiksatz „dtv“ wähle
    Und ich „Ergebnis“ in die Vorschau lege
    Dann ist die Vorschau leer
    Und sie lässt sich nicht senden

  Szenario: Neben dem Platz steht die Startnummer
    Wenn ich „Ergebnis“ in die Vorschau lege
    Dann trägt jede Zeile ihre Startnummer

  Szenariogrundriss: „<Einblendung>“ trägt Kopf und Zeilen des Satzes „<Satz>“
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „<Einblendung>“ in die Vorschau lege
    Dann zeichnet der Grafiksatz die Einblendung selbst
    Und im Bild ist kein Text gekürzt

    Beispiele:
      | Satz                | Einblendung        |
      | dtv                 | Wertungsgericht    |
      | dtv                 | Wertung            |
      | dtv                 | Podest             |
      | dtv                 | Ergebnis nach Tanz |
      | wdsf-open           | Wertungsgericht    |
      | wdsf-open           | Podest             |
      | wdsf-open           | Ergebnis nach Tanz |
      | wdsf-world-european | Podest             |

  Szenariogrundriss: „Tanz“ steht im Satz „<Satz>“ oben links, mit und ohne „Tanz stehen lassen“ genau einmal
    Angenommen es ist Tanz 2 gewählt
    Und die Ausgabe läuft
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Tanz“ sende
    Dann steht in der Ausgabe nur die Tafel oben links mit „Tango“
    Wenn ich „Tanz stehen lassen“ einschalte
    Und ich „Tanz“ sende
    Dann steht in der Ausgabe nur die Tafel oben links mit „Tango“
    Wenn ich ausblende
    Dann steht in der Ausgabe nur die Tafel oben links mit „Tango“

    Beispiele:
      | Satz      |
      | dtv       |
      | wdsf-open |

  # Rückmeldung vom 2026-12-31: Namen und Funktionen sprangen zwischen den Bauchbinden, Flaggen fehlten in den
  # Tabellen der WDSF oder standen beim DTV hinter dem Verein, und die Flaggen auf dem Podest waren zu klein.
  Szenariogrundriss: Im Satz „<Satz>“ hat alles seinen festen Platz
    Dann beginnen im Satz „<Satz>“ Name und zweite Zeile jeder Bauchbinde an derselben Stelle
    Und steht im Satz „<Satz>“ in jeder Liste die Flagge direkt vor dem Namen

    Beispiele:
      | Satz                |
      | dtv                 |
      | wdsf-world-european |
      | wdsf-grandslam      |
      | wdsf-open           |
      | wdsf-pd             |

  Szenariogrundriss: Im Satz „<Satz>“ stehen Nation und Punkte im Ergebnis nach Tanz wie im Zwischenstand
    Dann liegen im Satz „<Satz>“ Nation und Punkte bei „tanzpunkte“ und „zwischenstand“ an derselben Stelle

    Beispiele:
      | Satz                |
      | wdsf-world-european |
      | wdsf-grandslam      |
      | wdsf-open           |
      | wdsf-pd             |

  Szenariogrundriss: Die Flagge auf dem Podest ist aus der Ferne zu erkennen (<Satz>)
    Angenommen die Lage ist „WDSF-Turnier“
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Podest“ in die Vorschau lege
    Dann ist die Flagge des Siegers im Bild mindestens 200 breit und 140 hoch

    Beispiele:
      | Satz      |
      | dtv       |
      | wdsf-open |

  Szenario: Offizielle nennen das Land einmal und keinen Buchstaben
    Angenommen die Turnierform ist „WDSF World Open“
    Wenn ich den Grafiksatz „wdsf-open“ wähle
    Und ich „Offizielle“ in die Vorschau lege
    Dann nennt bei jedem Offiziellen das Bild sein Land genau einmal
    Und steht bei keinem Wertungsrichter ein Buchstabe

  Szenario: Fehlt bei Offiziellen die Nation, hilft derselbe Verein an anderer Stelle, sonst ein Hinweis
    Angenommen die Turnierform ist „WDSF World Open“
    Und bei den Offiziellen fehlt die Nation, der Ausrichter kommt aus „GER“
    Wenn ich „Offizielle“ in die Vorschau lege
    Und ich zu „Bernd Ahlers“ blättere
    Dann trägt die Vorschau die Flagge „land/GER“
    Angenommen bei den Offiziellen fehlt die Nation, der Ausrichter kommt aus „“
    Dann meldet das Steuerfenster „keine Nation eingetragen“

  Szenariogrundriss: Ohne Hintergrundbild bleibt es nur auf den offiziellen Blättern (<Einblendung>)
    Angenommen es ist Runde <Runde> gewählt
    Wenn ich den Grafiksatz „dtv“ wähle
    Und ich das Hintergrundbild der Vorlage ausschalte
    Und ich „<Einblendung>“ sende
    Dann ist der Hintergrund auf Sendung <wie>

    Beispiele:
      | Einblendung        | Runde | wie     |
      | Ergebnis           | 2     | frei    |
      | Wertung            | 2     | frei    |
      | Wertungsgericht    | 2     | frei    |
      | Ergebnis nach Tanz | 2     | gefüllt |
      | Qualifizierte      | 1     | gefüllt |
      | Ausgeschiedene     | 1     | gefüllt |

  Szenario: Das Hintergrundbild ausschalten ändert nichts, was gerade auf Sendung ist
    Wenn ich den Grafiksatz „dtv“ wähle
    Und ich „Ergebnis“ sende
    Und ich das Hintergrundbild der Vorlage ausschalte
    Dann ist der Hintergrund auf Sendung gefüllt
    Wenn ich sende
    Dann ist der Hintergrund auf Sendung frei

  Szenariogrundriss: Ein Hintergrundvideo läuft hinter allen Tafeln außer den offiziellen Blättern (<Einblendung>)
    Angenommen es ist Runde <Runde> gewählt
    Wenn ich den Grafiksatz „dtv“ wähle
    Und ich das Hintergrundbild der Vorlage durch ein Video ersetze
    Und ich „<Einblendung>“ sende
    Dann <Folge>

    Beispiele:
      | Einblendung        | Runde | Folge                                                |
      | Ergebnis           | 2     | läuft auf Sendung das Hintergrundvideo in Schleife   |
      | Wertungsgericht    | 2     | läuft auf Sendung das Hintergrundvideo in Schleife   |
      | Ergebnis nach Tanz | 2     | steht auf Sendung das Hintergrundbild der Vorlage    |
      | Qualifizierte      | 1     | steht auf Sendung das Hintergrundbild der Vorlage    |

  Szenario: Ein Hintergrundvideo kommt erst mit dem nächsten Bild auf Sendung
    Wenn ich den Grafiksatz „dtv“ wähle
    Und ich „Ergebnis“ sende
    Und ich das Hintergrundbild der Vorlage durch ein Video ersetze
    Dann steht auf Sendung das Hintergrundbild der Vorlage
    Wenn ich sende
    Dann läuft auf Sendung das Hintergrundvideo in Schleife

  Szenario: Lässt sich das Hintergrundvideo nicht abspielen, bleibt das Bild der Vorlage
    Wenn ich den Grafiksatz „dtv“ wähle
    Und ich als Hintergrundvideo eine Datei wähle, die keins ist
    Und ich „Ergebnis“ sende
    Dann steht auf Sendung das Hintergrundbild der Vorlage
    Und meldet das Steuerfenster „läuft nicht, es steht das Bild der Vorlage“

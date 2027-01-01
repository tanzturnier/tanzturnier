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
    Dann erscheinen beim Aufdecken im Bild nacheinander „TQ, MM, PS, CP, Gesamt, Platz“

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

  Szenariogrundriss: Zehn Tänze ohne Tanzspalten stehen nur einmal da (<Satz>)
    Angenommen die Lage ist „zehn Tänze“
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Wertung“ in die Vorschau lege
    Dann hat die Vorschau <Seiten> Seiten
    Und nennt der Titel <Teil> „Tanz 1 bis 5“

    Beispiele:
      | Satz                | Seiten | Teil |
      | dtv                 | 2      | auch |
      | wdsf-world-european | 1      | kein |
      | wdsf-grandslam      | 1      | kein |
      | wdsf-open           | 1      | kein |
      | wdsf-pd             | 1      | kein |

  Szenariogrundriss: Sehr lange Namen kürzt die Siegerehrung wie im Auslieferungszustand (<Satz>)
    Angenommen die Lagen sind „sehr lange Namen, WDSF-Turnier“
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Siegerehrung“ in die Vorschau lege
    Dann ist im Bild kein Text gekürzt

    Beispiele:
      | Satz                |
      | dtv                 |
      | wdsf-world-european |
      | wdsf-grandslam      |
      | wdsf-open           |
      | wdsf-pd             |

  Szenariogrundriss: Startnummern ohne Fläche heben sich auch von hellem Parkett ab (<Satz>)
    Angenommen es ist Runde 1 gewählt
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Einteilung“ in die Vorschau lege
    Dann hat die Schrift über hellem Parkett ringsum mindestens den Kontrast 4,5

    Beispiele:
      | Satz                |
      | dtv                 |
      | wdsf-world-european |
      | wdsf-grandslam      |
      | wdsf-open           |
      | wdsf-pd             |

  Szenariogrundriss: Ausgeschiedene tragen auch im Satz ihren erreichten Platz (<Satz>)
    Angenommen die Lage ist „30 von 48 Paaren weiter“
    Und es ist Runde 1 gewählt
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Ausgeschiedene“ in die Vorschau lege
    Dann steht in jeder Zeile des Satzes genau einmal „Platz 31–48“
    Und im Bild ist kein Text gekürzt

    Beispiele:
      | Satz                |
      | dtv                 |

  Szenariogrundriss: „ohne Platz“ steht im Satz „<Satz>“ in Worten, das Feld davor ist grau („<Einblendung>“)
    Angenommen die Lage ist „Disqualifikation in der Endrunde“
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „<Einblendung>“ in die Vorschau lege
    Dann steht nur in der letzten Zeile des Satzes genau einmal „ohne Platz“
    Und ist das Feld links nur in der letzten Zeile grau
    Und im Bild ist kein Text gekürzt

    Beispiele:
      | Satz                | Einblendung        |
      | dtv                 | Ergebnis           |
      | dtv                 | Wertung            |
      | dtv                 | Ergebnis nach Tanz |

  Szenariogrundriss: Über Paar und Siegerehrung steht im Satz, worum es geht, der Sieger in Gold (<Satz>)
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Paar“ in die Vorschau lege
    Dann steht über dem Balken lesbar „Hauptgruppe C Standard · Endrunde“
    Wenn ich „Siegerehrung“ in die Vorschau lege
    Und ich Platz 6 der Siegerehrung wähle
    Dann steht über dem Balken lesbar „Hauptgruppe C Standard“
    Und ist der Streifen darüber nicht in der Farbe des Siegers
    Wenn ich Platz 1 der Siegerehrung wähle
    Dann steht über dem Balken lesbar „Sieger · Hauptgruppe C Standard“
    Und ist der Streifen darüber in der Farbe des Siegers

    Beispiele:
      | Satz                |
      | dtv                 |

  Szenariogrundriss: Die Tafel „Tanz“ nennt im Satz auch Runde und Fortschritt (<Satz>)
    Angenommen es ist Tanz 2 gewählt
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Tanz“ in die Vorschau lege
    Dann stehen im Bild lesbar die Texte „Tango, Endrunde · Tanz 2 von 5“

    Beispiele:
      | Satz                |
      | dtv                 |

  # Rückmeldung vom 2027-01-01: Maßgebend sind die Beispiele der WDSF. Was dort nicht steht, hatte das Programm
  # hinzugefügt: Streifen, Platz in Worten, graue Felder, zweite Zeilen und Abzug. Nur die Flaggen in den Listen bleiben.
  Szenariogrundriss: Die Bauchbinden der WDSF tragen keinen Streifen darüber (<Satz>)
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Paar“ in die Vorschau lege
    Dann ist über dem Balken nichts
    Wenn ich „Siegerehrung“ in die Vorschau lege
    Und ich Platz 1 der Siegerehrung wähle
    Dann ist über dem Balken nichts

    Beispiele:
      | Satz                |
      | wdsf-world-european |
      | wdsf-grandslam      |
      | wdsf-open           |
      | wdsf-pd             |

  Szenariogrundriss: Die Tafel oben links der WDSF hat nur eine Zeile (<Satz>)
    Angenommen es ist Tanz 2 gewählt
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Tanz“ in die Vorschau lege
    Dann stehen im Bild nur die Texte „Tango“

    Beispiele:
      | Satz                |
      | wdsf-world-european |
      | wdsf-grandslam      |
      | wdsf-open           |
      | wdsf-pd             |

  Szenariogrundriss: Kiss and Cry der WDSF nennt weder Tanz noch Verein noch Abzug (<Satz>)
    Angenommen die Lage ist „absolute Wertung“
    Und es ist Tanz 2 gewählt
    Und es ist das 2. Paar der Endrunde gewählt
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Kiss and Cry“ in die Vorschau lege
    Und ich bis zur letzten Seite blättere
    Dann stehen im Bild außer Name, Startnummer und Platz nur „TQ, MM, PS, CP, 9,300, 9,250, 9,050, 9,000, Gesamt, 36,600, Platz“

    Beispiele:
      | Satz                |
      | wdsf-world-european |
      | wdsf-grandslam      |
      | wdsf-open           |
      | wdsf-pd             |

  Szenariogrundriss: Der Kopf der WDSF-Listen nennt Veranstaltung und Disziplin („<Einblendung>“, <Satz>)
    Angenommen es ist Tanz 2 gewählt
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „<Einblendung>“ in die Vorschau lege
    Dann steht im Kopf der Liste die Veranstaltung, darunter „<Zeile>“
    Und im Bild ist kein Text gekürzt

    Beispiele:
      | Satz                | Einblendung        | Zeile               |
      | wdsf-world-european | Ergebnis nach Tanz | Standard / Tango    |
      | wdsf-grandslam      | Ergebnis nach Tanz | Standard / Tango    |
      | wdsf-open           | Ergebnis nach Tanz | Standard / Tango    |
      | wdsf-pd             | Ergebnis nach Tanz | Standard / Tango    |
      | wdsf-open           | Ergebnis           | Standard / Ergebnis |

  Szenariogrundriss: Ohne Platz steht in den Listen der WDSF nur ein Strich (<Satz>)
    Angenommen die Lage ist „Disqualifikation in der Endrunde“
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Wertung“ in die Vorschau lege
    Dann steht in keiner Zeile des Satzes „ohne Platz“, in der letzten steht „–“
    Und ist das Feld links in keiner Zeile grau

    Beispiele:
      | Satz                |
      | wdsf-world-european |
      | wdsf-grandslam      |
      | wdsf-open           |
      | wdsf-pd             |

  # Nur „Open“: Die übrigen Grafiken der WDSF haben helle Verläufe, auf denen keine Schriftfarbe überall 4,5 erreicht.
  # Eine dunkle Fläche dahinter steht nicht in den Beispielen der WDSF und entfiel am 2027-01-01.
  Szenariogrundriss: Kürzel und Punkte im Kiss and Cry haben genug Kontrast (<Satz>)
    Angenommen die Lage ist „absolute Wertung“
    Und es ist Tanz 2 gewählt
    Und es ist das 2. Paar der Endrunde gewählt
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Kiss and Cry“ in die Vorschau lege
    Und ich bis zur letzten Seite blättere
    Dann stehen im Bild lesbar die Texte „TQ, MM, PS, CP, 9,300, 9,250, 9,050, 9,000, GESAMT, 36,600“

    Beispiele:
      | Satz                |
      | wdsf-open           |

  Szenariogrundriss: Der Zwischenstand im Skatingsystem hat kein leeres Platzfeld (<Satz>)
    Angenommen die Lage ist „letzter Tanz offen“
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Zwischenstand“ in die Vorschau lege
    Dann steht im Feld links jeder Zeile ihre Startnummer
    Und im Bild ist kein Text gekürzt

    Beispiele:
      | Satz                |
      | dtv                 |
      | wdsf-world-european |
      | wdsf-grandslam      |
      | wdsf-open           |
      | wdsf-pd             |

  Szenario: Ohne Land steht am Kopf des DTV nur der Ort, kein leeres Feld daneben
    Angenommen es ist Runde 1 gewählt
    Wenn ich den Grafiksatz „dtv“ wähle
    Und ich „Einteilung“ in die Vorschau lege
    Dann steht neben dem Ort kein Feld für das Land
    Angenommen die Turnierform ist „WDSF World Open“
    Und bei den Offiziellen fehlt die Nation, der Ausrichter kommt aus „GER“
    Dann steht neben dem Ort ein Feld für das Land

  Szenariogrundriss: Die Kopfzeile der Wertung nennt die Seite ganz und lesbar (<Lage>, <Satz>)
    Angenommen die Lage ist „<Lage>“
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Wertung“ in die Vorschau lege
    Dann ist im Bild kein Text gekürzt
    Und die Unterzeile endet mit „<Ende>“ und ist mindestens <Groesse> hoch

    Beispiele:
      | Lage                   | Satz                | Ende                         | Groesse |
      | zehn Tänze             | dtv                 | Seite 1 von 2                | 24      |
      | Vereinsname korrigiert | dtv                 | Niedrigste Summe gewinnt     | 24      |

  Szenariogrundriss: Der Prüfstand zeichnet Übergänge mit dem gewählten Satz (<Einblendung>)
    Wenn ich den Grafiksatz „dtv“ wähle
    Und ich „<Einblendung>“ in die Vorschau lege
    Dann beginnt ihr Auftritt leer und endet beim Standbild des Satzes

    Beispiele:
      | Einblendung |
      | Paar        |
      | Ergebnis    |

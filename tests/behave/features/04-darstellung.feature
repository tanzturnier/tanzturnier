# language: de
Funktionalität: Die Einblendungen sind lesbar und sauber freigestellt
  Gemessen wird an fertigen Bildern, nicht am Zeichencode.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde

  Szenariogrundriss: „<Einblendung>“ hält 5 Prozent Rand und deckt ganz oder gar nicht
    Angenommen es ist Runde <Runde> gewählt
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann bleiben im Bild ringsum 5 Prozent frei
    Und jeder Bildpunkt ist ganz deckend oder ganz durchsichtig
    Und jeder Bildpunkt bleibt auch in 3840×2160 ganz deckend oder ganz durchsichtig

    Beispiele:
      | Einblendung     | Runde |
      | Tanz            | 2     |
      | Paar            | 2     |
      | Offizielle      | 2     |
      | Einteilung      | 1     |
      | Qualifizierte   | 1     |
      | Ausgeschiedene  | 1     |
      | Ergebnis        | 2     |
      | Wertung         | 2     |
      | Siegerehrung    | 2     |
      | Pause           | 2     |
      | Uhr             | 2     |
      | Eröffnung       | 2     |
      | Wertungsgericht | 2     |
      | Podest          | 2     |

  Szenariogrundriss: Harte Kanten zur Key-Farbe in <Breite>×<Höhe>
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann gibt es in <Breite>×<Höhe> keine Mischpunkte mit der Key-Farbe

    Beispiele:
      | Einblendung  | Breite | Höhe |
      | Paar         | 960    | 540  |
      | Paar         | 1280   | 720  |
      | Paar         | 1366   | 768  |
      | Paar         | 1920   | 1080 |
      | Paar         | 2560   | 1440 |
      | Paar         | 3840   | 2160 |
      | Wertung      | 960    | 540  |
      | Wertung      | 1366   | 768  |
      | Wertung      | 3840   | 2160 |
      | Siegerehrung | 1366   | 768  |
      | Podest       | 1366   | 768  |

  Szenariogrundriss: Kontrast der Schrift mindestens 4,5 zu 1
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann hat helle Schrift auf jeder Balkenfarbe mindestens den Kontrast 4,5
    Und die Schrift in den farbigen Feldern links hat mindestens den Kontrast 4,5

    Beispiele:
      | Einblendung |
      | Paar        |
      | Ergebnis    |
      | Wertung     |

  Szenario: Gold, Silber und Bronze gibt es nur für die ersten drei Plätze
    Wenn ich „Ergebnis“ in die Vorschau lege
    Dann ist das Feld von Zeile 1 gold
    Und das Feld von Zeile 2 ist silber
    Und das Feld von Zeile 3 ist bronze
    Und das Feld von Zeile 4 ist blau
    Und das Feld von Zeile 6 ist blau

  Szenario: Eine Startnummer sieht nicht aus wie Platz 1
    Wenn ich „Paar“ in die Vorschau lege
    Dann ist das Feld links nicht gold

  Szenario: Wer keinen Platz hat, bekommt ein graues Feld
    Angenommen die Lage ist „Disqualifikation in der Endrunde“
    Wenn ich „Ergebnis“ in die Vorschau lege
    Und ich bis zur letzten Seite blättere
    Dann ist das Feld der letzten Zeile grau

  Szenario: Zwischen den Zeilen einer Liste scheint kein Kamerabild durch
    Wenn ich „Ergebnis“ in die Vorschau lege
    Dann ist die Tafel von oben bis unten geschlossen

  Szenario: Dreistellige Startnummern bleiben auch bei 30 Kacheln groß genug
    Angenommen die Lage ist „30 von 48 Paaren weiter“
    Und es ist Runde 1 gewählt
    Wenn ich „Qualifizierte“ in die Vorschau lege
    Dann sind die Ziffern im Bild mindestens 28 Punkte hoch
    Und im Bild ist kein Text gekürzt

  Szenariogrundriss: Lange Namen verlieren in „<Einblendung>“ keinen Nachnamen
    Angenommen die Lage ist „lange Namen“
    Und die Lage ist „WDSF-Turnier“
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann ist im Bild höchstens der Verein gekürzt

    Beispiele:
      | Einblendung  |
      | Paar         |
      | Ergebnis     |
      | Wertung      |
      | Siegerehrung |

  Szenariogrundriss: Auch sehr lange Doppelnamen enden in „<Einblendung>“ nicht mit Punkten
    Angenommen die Lage ist „sehr lange Namen“
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann ist im Bild kein Text gekürzt

    Beispiele:
      | Einblendung  |
      | Paar         |
      | Ergebnis     |
      | Wertung      |
      | Siegerehrung |
      | Podest       |

  Szenario: Der eigene Kurzname steht im Balken, wenn der volle Name nicht passt
    Angenommen die Lagen sind „sehr lange Namen, eigene Kurznamen“
    Wenn ich „Paar“ in die Vorschau lege
    Dann steht im Balken der Name „Max und Annemarie“

  Szenario: Passt der volle Name, bleibt der eigene Kurzname weg
    Angenommen die Lage ist „eigene Kurznamen“
    Wenn ich „Paar“ in die Vorschau lege
    Dann steht im Balken der volle Name

  Szenariogrundriss: Der eigene Kurzname passt in „<Einblendung>“
    Angenommen die Lagen sind „sehr lange Namen, eigene Kurznamen“
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann ist im Bild kein Text gekürzt

    Beispiele:
      | Einblendung |
      | Ergebnis    |
      | Wertung     |
      | Podest      |

  Szenariogrundriss: Übliche Turniernamen stehen ungekürzt
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann ist im Bild kein Text gekürzt

    Beispiele:
      | Einblendung     |
      | Tanz            |
      | Paar            |
      | Ergebnis        |
      | Wertung         |
      | Siegerehrung    |
      | Podest          |
      | Wertungsgericht |

  Szenario: Die Bauchbinde sitzt unten und ist nur so breit wie ihr Text
    Wenn ich „Paar“ in die Vorschau lege
    Dann liegt die Grafik im unteren Drittel und lässt höchstens 7 Prozent Rand
    Angenommen der Infotext ist „Kurz“
    Wenn ich „Infotext“ in die Vorschau lege
    Dann ist die Grafik schmaler als die halbe Bildbreite

  Szenario: Ziffern sind gleich breit, die Uhr zappelt nicht
    Dann steht der Doppelpunkt der Uhr um „11:08“ und um „20:11“ an derselben Stelle

  Szenario: Eigene Farben gelten erst mit dem nächsten Senden
    Angenommen das Turnier läuft mit der Balkenfarbe „#701020“
    Wenn ich „Paar“ sende
    Und ich den Knopf „Vorgabe“ drücke
    Dann ist der Balken auf Sendung noch „#701020“
    Wenn ich sende
    Dann ist der Balken auf Sendung nicht mehr „#701020“

  Szenariogrundriss: Auch große Felder bleiben lesbar, jede Nummer steht genau einmal (<Weiter> weiter, Satz „<Satz>“)
    Angenommen die Lage ist „<Weiter> von 240 Paaren weiter“
    Und es ist Runde 1 gewählt
    Wenn ich den Grafiksatz „<Satz>“ wähle
    Und ich „Qualifizierte“ in die Vorschau lege
    Dann stehen <Weiter> Startnummern auf <Seiten> Seiten, die Ziffern mindestens 20 Bildpunkte hoch

    Beispiele:
      | Weiter | Seiten | Satz      |
      | 96     | 1      |           |
      | 97     | 2      |           |
      | 140    | 2      |           |
      | 200    | 3      |           |
      | 200    | 3      | dtv       |
      | 200    | 3      | wdsf-open |

  Szenariogrundriss: In großen Gruppen teilen sich beide Gruppen das Bild nur, wenn sie lesbar bleiben (<Paare> Paare)
    Angenommen die Lage ist „30 von <Paare> Paaren weiter“
    Und die Lage ist „Vorrunde in zwei Gruppen“
    Und es ist Runde 1 gewählt
    Wenn ich „Einteilung“ in die Vorschau lege
    Dann stehen <Gruppe> Startnummern auf <Seiten> Seiten, die Ziffern mindestens 20 Bildpunkte hoch
    Und nennt das Bild <Danach> Startnummern der nächsten Gruppe

    Beispiele:
      | Paare | Gruppe | Seiten | Danach |
      | 96    | 48     | 1      | 48     |
      | 98    | 49     | 1      | 0      |
      | 240   | 120    | 2      | 0      |

  Szenariogrundriss: Das Steuerfenster erklärt die Key-Farbe (<Stelle>)
    Dann sagt die Sprechblase von „<Stelle>“, dass das Videoprogramm die Farbe durchsichtig macht

    Beispiele:
      | Stelle           |
      | videohintergrund |
      | videovorschau    |
      | videosendung     |

  Szenario: Der Farbknopf sagt, wozu die Farbe da ist
    Dann nennt die Sprechblase von „videokeyfarbe“ das Videoprogramm

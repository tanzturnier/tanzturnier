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

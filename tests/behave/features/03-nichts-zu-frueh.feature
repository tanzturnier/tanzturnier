# language: de
Funktionalität: Nichts wird zu früh verraten
  Eine Einblendung vor der Entscheidung oder Freigabe wäre im Fernsehen ein Sendefehler.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde

  Szenariogrundriss: Gesperrt, solange die Entscheidung fehlt
    Angenommen die Lage ist „<Lage>“
    Und es ist Runde <Runde> gewählt
    Wenn ich „<Einblendung>“ in die Vorschau lege
    Dann ist die Vorschau leer
    Und die Vorschau nennt einen Grund
    Und sie lässt sich nicht senden

    Beispiele: Weiterkommen steht erst mit der angelegten nächsten Runde fest
      | Lage                           | Runde | Einblendung    |
      | nur Vorrunde                   | 1     | Qualifizierte  |
      | nur Vorrunde                   | 1     | Ausgeschiedene |
      | nur Vorrunde, Schnitt vorbelegt | 1    | Qualifizierte  |
      | nur Vorrunde, Schnitt vorbelegt | 1    | Ausgeschiedene |
      | nur Hoffnungsrunde angelegt    | 1     | Qualifizierte  |
      | nur Hoffnungsrunde angelegt    | 1     | Ausgeschiedene |

    Beispiele: Das Ergebnis erst nach der vollständigen Endrunde
      | Lage               | Runde | Einblendung  |
      | eine Wertung fehlt | 2     | Ergebnis     |
      | eine Wertung fehlt | 2     | Wertung      |
      | eine Wertung fehlt | 2     | Siegerehrung |
      | eine Wertung fehlt | 2     | Podest       |
      | eine Wertung fehlt | 2     | Zwischenstand |

    Beispiele: Eine offene Stichrunde um Platz 1 hält das Ergebnis zurück
      | Lage             | Runde | Einblendung  |
      | Stichrunde offen | 2     | Ergebnis     |
      | Stichrunde offen | 2     | Wertung      |
      | Stichrunde offen | 2     | Siegerehrung |
      | Stichrunde offen | 2     | Podest       |

  Szenario: Nach der Runde, die auf die Hoffnungsrunde folgt, erscheinen alle Qualifizierten
    Angenommen die Lage ist „Runde nach der Hoffnungsrunde angelegt“
    Und es ist Runde 2 gewählt
    Wenn ich „Qualifizierte“ in die Vorschau lege
    Dann nennen alle Seiten zusammen 7 Paare mit Namen

  Szenario: Nach der gewerteten Stichrunde gibt es genau einen Sieger
    Angenommen die Lage ist „Stichrunde offen“
    Und die Lage ist „Stichrunde gewertet“
    Wenn ich „Siegerehrung“ in die Vorschau lege
    Und ich bis zu Platz 1 blättere
    Dann lautet die Kennung „1.“

  Szenario: Eine Auswahl allein geht nie auf Sendung
    Wenn ich „Paar“ in die Vorschau lege
    Dann ist die Sendung leer
    Wenn ich sende
    Und ich „Tanz“ in die Vorschau lege
    Dann ist auf Sendung noch „Paar“

  Szenario: Das Ergebnis erscheint nach der letzten Wertung nicht von selbst
    Angenommen die Lage ist „eine Wertung fehlt“
    Wenn ich „Ergebnis“ in die Vorschau lege
    Und die Lage wird zu „Wertung nachgetragen“
    Dann ist die Vorschau eine Liste
    Und die Sendung ist leer

  Szenario: Die Siegerehrung beginnt beim letzten Platz der Endrunde
    Wenn ich „Siegerehrung“ in die Vorschau lege
    Dann lautet die Kennung „6.“

  Szenario: Das erste Ergebnisbild geht nur nach Rückfrage hinaus
    Angenommen die Ausgabe läuft
    Wenn ich „Ergebnis“ in die Vorschau lege
    Und ich sende und die Rückfrage ablehne
    Dann ist die Sendung leer
    Und das Ergebnis ist gesperrt
    Wenn ich sende und die Rückfrage bestätige
    Dann ist auf Sendung „Ergebnis“
    Und das Ergebnis ist ganz freigegeben

  Szenario: Die Siegerehrung gibt nur Platz für Platz frei
    Angenommen die Ausgabe läuft
    Wenn ich „Siegerehrung“ in die Vorschau lege
    Und ich sende und die Rückfrage bestätige
    Dann ist nur die Siegerehrung freigegeben
    Wenn ich bis zu Platz 1 blättere
    Und ich sende
    Dann ist das Ergebnis ganz freigegeben

  Szenario: Eine Korrektur nimmt das Ergebnis weg und hebt die Freigabe auf
    Angenommen die Ausgabe läuft
    Wenn ich „Ergebnis“ in die Vorschau lege
    Und ich sende und die Rückfrage bestätige
    Und die Lage wird zu „Ergebnis korrigiert“
    Dann ist die Sendung leer
    Und das Ergebnis ist gesperrt
    Und das Steuerfenster meldet „Von der Sendung genommen“

  Szenario: Ein Schreibfehler im Verein kostet die Freigabe nicht
    Angenommen die Ausgabe läuft
    Und das Ergebnis ist im Steuerfenster freigegeben
    Wenn die Lage zu „Vereinsname korrigiert“ wird
    Dann ist das Ergebnis ganz freigegeben

  Szenario: Eine neue Auslosung nimmt die gezeigte Einteilung weg
    Angenommen es ist Runde 1 gewählt
    Wenn ich „Einteilung“ sende
    Und die Lage wird zu „Vorrunde neu ausgelost“
    Dann ist die Sendung leer

  Szenario: Ein anderes Paar unter derselben Startnummer wird nicht stillschweigend gezeigt
    Angenommen es ist das 1. Paar der Endrunde gewählt
    Wenn ich „Paar“ sende
    Und die Lage wird zu „Startnummern getauscht“
    Dann ist die Sendung leer

  Szenario: Auch vom Stream Deck kommt kein Ergebnis ohne Freigabe
    Angenommen die Ausgabe läuft
    Wenn vom Stream Deck „umschalten/ergebnis“ kommt
    Dann antwortet das Programm mit 409
    Und die Sendung ist leer
    Und die Vorschau ist eine Liste
    Angenommen das Ergebnis ist im Steuerfenster freigegeben
    Wenn vom Stream Deck „umschalten/ergebnis“ kommt
    Dann antwortet das Programm mit 200
    Und auf Sendung ist „Ergebnis“

  Szenario: Der Zwischenstand braucht vom Stream Deck ebenfalls eine Freigabe
    Angenommen die Lage ist „letzter Tanz offen“
    Und die Ausgabe läuft
    Wenn vom Stream Deck „direkt/zwischenstand“ kommt
    Dann antwortet das Programm mit 409
    Und die Sendung ist leer

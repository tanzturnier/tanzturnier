# language: de
Funktionalität: Fernsteuerung mit dem Stream Deck
  Die Befehle laufen als echte HTTP-Anfragen an das Programm.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde
    Und die Ausgabe läuft

  Szenario: Ohne den richtigen Schlüssel geht nichts
    Wenn vom Stream Deck „direkt/paar“ mit falschem Schlüssel kommt
    Dann antwortet das Programm mit 403
    Und die Sendung ist leer

  Szenario: Einblenden und Ausblenden mit derselben Taste
    Wenn vom Stream Deck „umschalten/paar“ kommt
    Dann ist auf Sendung „Paar“
    Wenn vom Stream Deck „umschalten/paar“ kommt
    Dann ist die Sendung leer

  Szenario: Das nächste Paar mit einem Druck, auch nach dem Ausblenden
    Wenn vom Stream Deck „naechstes/paar“ kommt
    Und vom Stream Deck „ausblenden“ kommt
    Und vom Stream Deck „naechstes/paar“ kommt
    Dann ist auf Sendung das 2. Paar der Liste

  Szenario: Die Vorschau ändert die Sendung nicht
    Wenn vom Stream Deck „vorschau/tanz“ kommt
    Dann antwortet das Programm mit 200
    Und die Sendung ist leer
    Und „Tanz“ liegt in der Vorschau

  Szenario: Ohne laufende Ausgabe wird kein Erfolg gemeldet
    Wenn vom Stream Deck „ausgabe/aus“ kommt
    Und vom Stream Deck „direkt/paar“ kommt
    Dann antwortet das Programm mit 409
    Und das Steuerfenster meldet „Die Ausgabe ist nicht gestartet“

  Szenario: Aus der alten Runde wird nicht gesendet
    Angenommen es ist Runde 1 gewählt
    Und die Lage ist „Turnier läuft in der Endrunde“
    Wenn vom Stream Deck „direkt/tanz“ kommt
    Dann antwortet das Programm mit 409
    Wenn vom Stream Deck „laufend“ kommt
    Und vom Stream Deck „direkt/tanz“ kommt
    Dann antwortet das Programm mit 200
    Und auf Sendung ist „Tanz“

  Szenario: Der Status nennt Ausgabe, Vorschau, Sendung und stehende Tafel
    Wenn vom Stream Deck „ecke/an“ kommt
    Und vom Stream Deck „direkt/paar“ kommt
    Und vom Stream Deck „status“ kommt
    Dann nennt die Antwort die laufende Ausgabe, die Tafel „Langsamer Walzer“ und auf Sendung „paar“
    Wenn vom Stream Deck „ecke/aus“ kommt
    Dann nennt die Antwort keine Tafel

  Szenario: Pause vom Pult aus vorbereiten
    Wenn vom Stream Deck „pause?minuten=10“ kommt
    Dann beginnt die hervorgehobene Zeile mit „Weiter um “
    Wenn vom Stream Deck „pause?bis=27:99“ kommt
    Dann antwortet das Programm mit 400

  Szenariogrundriss: Die Adressliste nennt „<Befehl>“
    Dann steht „<Befehl>“ in der Adressliste

    Beispiele:
      | Befehl                    |
      | senden                    |
      | ausblenden                |
      | laufend                   |
      | umschalten/paar           |
      | direkt/kissandcry         |
      | naechstes/platz           |
      | ausgabe/an                |
      | ausgabe/sdi               |
      | ausgabe/ndi               |
      | ausgabe/omt               |
      | ausgabe/browser           |
      | ausgabe/schirme           |
      | ecke/an                   |
      | ecke/aus                  |
      | status                    |

  Szenariogrundriss: Belegte Tasten am Pult behalten ihre Kennung „<Kennung>“
    Wenn vom Stream Deck „vorschau/<Kennung>“ kommt
    Dann antwortet das Programm mit 200
    Und „<Einblendung>“ ist gewählt

    Beispiele:
      | Kennung         | Einblendung        |
      | tanz            | Tanz               |
      | paar            | Paar               |
      | offizielle      | Offizielle         |
      | einteilung      | Einteilung         |
      | qualifizierte   | Qualifizierte      |
      | ausgeschiedene  | Ausgeschiedene     |
      | ergebnis        | Ergebnis           |
      | wertung         | Wertung            |
      | siegerehrung    | Siegerehrung       |
      | pause           | Pause              |
      | infotext        | Infotext           |
      | uhr             | Uhr                |
      | eroeffnung      | Eröffnung          |
      | wertungsgericht | Wertungsgericht    |
      | zwischenstand   | Zwischenstand      |
      | podest          | Podest             |
      | zeitplan        | Zeitplan           |
      | naechstes       | Als Nächstes       |
      | kissandcry      | Kiss and Cry       |
      | tanzpunkte      | Ergebnis nach Tanz |

  Szenario: Key und Fill starten nicht, wenn ein Bildschirm fehlt
    Wenn vom Stream Deck „ausgabe/schirme“ kommt
    Dann antwortet das Programm mit 409
    Und die Antwort nennt einen Grund

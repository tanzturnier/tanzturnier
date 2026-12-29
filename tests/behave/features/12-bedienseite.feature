# language: de
Funktionalität: Bedienung im Browser, getrennt vom Rechner mit der Videoausgabe
  Der Bediener sitzt am Protokollplatz, die Ausgabekarte steht bei der Regie.
  Er sieht Vorschau und Sendebild nur auf der Bedienseite.

  Grundlage:
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde
    Und die Ausgabe läuft

  Szenario: Seite und Bilder gibt es nur mit dem Schlüssel
    Dann liefert die Fernsteuerung „bedienen“ als „text/html“
    Und sie liefert „bild/vorschau“ als „image/png“
    Und sie liefert „bild/sendung“ als „image/png“
    Und mit falschem Schlüssel liefert sie nichts davon

  Szenario: Steuerfenster, Tastenkürzel-Dialog und Bedienseite zeigen dieselben Gruppen
    Dann stehen die Einblendungen überall in diesen Gruppen
      | Gruppe                  | Einblendungen                                                                |
      | Vorstellung             | Eröffnung, Wertungsgericht, Offizielle                                       |
      | Runde                   | Tanz, Paar, Einteilung, Zwischenstand, Qualifizierte, Ausgeschiedene         |
      | Finale und Siegerehrung | Wertung, Ergebnis nach Tanz, Kiss and Cry, Ergebnis, Siegerehrung, Podest        |
      | Rahmen                  | Pause, Zeitplan, Als Nächstes, Infotext, Uhr                                 |
    Und auf 1280 × 720 ist kein Einblendungsknopf seitlich abgeschnitten

  Szenario: Die Bildnummer ändert sich nur mit dem Bild
    Wenn von der Bedienseite „vorschau/paar“ kommt
    Und von der Bedienseite „status“ kommt
    Dann ist die Nummer der Vorschau gleich geblieben
    Wenn von der Bedienseite „weiter/paar“ kommt
    Dann ist die Nummer der Vorschau neu

  Szenario: Gesendet wird nur, was der Bediener vor sich hat
    Wenn von der Bedienseite „vorschau/paar“ kommt
    Und jemand am Steuerfenster „Tanz“ in die Vorschau legt
    Und die Bedienseite das Gesehene sendet
    Dann antwortet das Programm mit 409
    Und die Sendung ist leer
    Wenn die Bedienseite das Gesehene sendet
    Dann antwortet das Programm mit 200
    Und auf Sendung ist „Tanz“

  Szenario: Aus den Listen wählen und eine Startnummer eingeben
    Wenn die Bedienseite in der Liste „paar“ den 3. Eintrag wählt
    Dann steht die Liste „paar“ auf dem 3. Eintrag
    Wenn von der Bedienseite „waehlen/paar?eintrag=99“ kommt
    Dann antwortet das Programm mit 409
    Wenn von der Bedienseite „startnummer?nr=9999“ kommt
    Dann antwortet das Programm mit 409

  Szenario: Ohne Erlaubnis gibt die Bedienseite kein Ergebnis frei
    Wenn von der Bedienseite „vorschau/ergebnis“ kommt
    Dann fragt die Bedienseite nach der Freigabe, bietet sie aber nicht an
    Wenn von der Bedienseite „freigeben?marke=x“ kommt
    Dann antwortet das Programm mit 409
    Und die Sendung ist leer

  Szenario: Mit Erlaubnis geht das Ergebnis nach der Rückfrage hinaus
    Angenommen die Bedienseite darf Ergebnisse freigeben
    Wenn von der Bedienseite „vorschau/ergebnis“ kommt
    Und von der Bedienseite „senden“ kommt
    Dann antwortet das Programm mit 409
    Und die Sendung ist leer
    Wenn die Bedienseite die Rückfrage bejaht
    Dann antwortet das Programm mit 200
    Und auf Sendung ist „Ergebnis“

  Szenario: Die Zusage gilt nur für das gefragte Bild
    Angenommen die Bedienseite darf Ergebnisse freigeben
    Wenn von der Bedienseite „vorschau/siegerehrung“ kommt
    Und jemand am Steuerfenster „Ergebnis“ in die Vorschau legt
    Und die Bedienseite die Rückfrage bejaht
    Dann antwortet das Programm mit 409
    Und die Sendung ist leer

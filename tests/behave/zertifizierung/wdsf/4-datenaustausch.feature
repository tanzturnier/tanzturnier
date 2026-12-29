# language: de
@wdsf
Funktionalität: WDSF 4 – Datenaustausch
  Gegenüber steht die nachgebaute WDSF-API (wdsf_testserver), nie die echte.

  @wdsf-4.1
  Szenario: Das Token wird an der API geprüft
    Wenn ich das Token der WDSF eintrage und prüfe
    Dann nimmt die WDSF das Token an

  @wdsf-4.1
  Szenario: Ein falsches Token wird gemeldet
    Wenn ich ein falsches Token der WDSF eintrage und prüfe
    Dann nimmt die WDSF das Token nicht an

  @wdsf-4.1
  Szenario: Das Ergebnis geht mit allen Runden und Einzelwertungen an die WDSF
    Angenommen ein gelaufenes Turnier, das bei der WDSF gemeldet ist
    Wenn ich das Ergebnis an die WDSF sende
    Dann hat die WDSF für alle 8 Paare Platz, Runden und jede Einzelwertung
    Und ohne Bestätigung ließ sich nichts senden

  @wdsf-4.1
  Szenario: Lehnt die WDSF ein Paar ab, nennt das Programm es und sendet die übrigen
    Angenommen ein gelaufenes Turnier, das bei der WDSF gemeldet ist
    Und die WDSF kennt Startnummer 13 nicht
    Wenn ich das Ergebnis an die WDSF sende
    Dann sind 7 Paare gesendet, und das Programm nennt Startnummer 13

  @wdsf-4.1
  Szenario: Darf das Token nicht schreiben, bleibt das Ergebnis offen
    Angenommen ein gelaufenes Turnier, das bei der WDSF gemeldet ist
    Und das Token darf bei der WDSF nur lesen
    Wenn ich das Ergebnis an die WDSF sende
    Dann ist kein Paar gesendet, und das Programm nennt den Grund

  @wdsf-4.1
  Szenariogrundriss: Ohne gültige Programmlizenz geht kein Ergebnis an die WDSF: Lizenz <lizenz>
    Angenommen ein gelaufenes Turnier, das bei der WDSF gemeldet ist
    Und die Programmlizenz <lizenz>
    Wenn ich das Ergebnis an die WDSF sende
    Dann hat die WDSF keine Änderung bekommen
    Und das Programm verlangt eine Programmlizenz mit dem Modul WDSF

    Beispiele:
      | lizenz                          |
      | fehlt                           |
      | hat nur das Modul DTV           |
      | endet am Tag vor dem Turnier    |
      | beginnt am Tag nach dem Turnier |
      | ist gefälscht                   |

  @wdsf-4.1
  Szenario: Für die WDSF genügt eine Programmlizenz mit dem Modul WDSF
    Angenommen ein gelaufenes Turnier, das bei der WDSF gemeldet ist
    Und die Programmlizenz hat nur das Modul WDSF
    Wenn ich das Ergebnis an die WDSF sende
    Dann hat die WDSF für alle 8 Paare Platz, Runden und jede Einzelwertung

  @wdsf-4.1 @wdsf-4.3
  Szenario: Der Upload steht im Menü des Programms
    Angenommen ein gelaufenes Turnier, das bei der WDSF gemeldet ist
    Dann steht „WDSF: Ergebnisse hochladen …“ im Menü

  @wdsf-4.1
  Szenario: Fehlende Offizielle werden gemeldet, danach geht das Ergebnis mit ihren Kennungen hinaus
    Angenommen ein gelaufenes Turnier, das bei der WDSF gemeldet ist
    Und die WDSF führt nur den ersten Wertungsrichter
    Und die Programmlizenz hat nur das Modul WDSF
    Wenn ich die Offiziellen an die WDSF melde
    Dann führt die WDSF Wertungsgericht und Chairperson mit Buchstabe und MIN, niemanden doppelt
    Wenn ich das Ergebnis an die WDSF sende
    Dann hat die WDSF für alle 8 Paare Platz, Runden und jede Einzelwertung

  @wdsf-4.1
  Szenario: Offizielle herunterladen und hochladen stehen im Menü des Programms
    Angenommen ein gelaufenes Turnier, das bei der WDSF gemeldet ist
    Dann steht „WDSF: Offizielle herunterladen …“ im Menü
    Und steht „WDSF: Offizielle hochladen …“ im Menü

  @wdsf-4.1 @offen
  Szenario: Teilnehmer und Status des Wettbewerbs werden gemeldet
    Im Client vorhanden, aber ohne Bedienung im Programm. Gegen die echte Schnittstelle ist noch nichts erprobt.
    Wenn ich Teilnehmer an die WDSF melde
    Dann führt die WDSF sie im Wettbewerb

  @wdsf-4.2
  Szenario: Ergebnis als HTML
    Angenommen ein gelaufenes WDSF-Turnier mit 8 Paaren
    Wenn ich das Ergebnis auf Englisch als HTML ausgebe
    Dann nennen die Seiten alle 8 Paare mit Platz

  @wdsf-4.3
  Szenario: Fehlende Paare gehen mit ihrem Status an die WDSF
    Angenommen ein gelaufenes Turnier, das bei der WDSF gemeldet ist, Startnummer 17 fehlte entschuldigt und Startnummer 18 unentschuldigt
    Wenn ich das Ergebnis an die WDSF sende
    Dann führt die WDSF Startnummer 17 als „Excused“
    Und die WDSF führt Startnummer 18 als „Noshow“

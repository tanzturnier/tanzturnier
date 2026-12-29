# language: de
Funktionalität: Vertraulicher Bericht über Wertungsabweichungen
  Die Chairperson sieht, ob ein Wertungsrichter Paare anders wertet als die übrigen (docs/wertungsabweichung.md).

  Szenario: Endrunde mit Plätzen, ein Wertungsrichter setzt das Paar seiner Nation vom 5. auf den 1. Platz
    Angenommen ein gelaufenes WDSF-Turnier, in dessen Endrunde Wertungsrichter E Startnummer 15 auf Platz 1 setzt
    Wenn ich „Wertungsabweichungen Endrunde“ drucke
    Dann nennt die Übersicht für Wertungsrichter E 1 auffälliges Paar: Startnummer 15 aus FRA mit „+4,00“
    Und die eigene Nation von Wertungsrichter E steht mit 1 Paar und „+4,00“ da
    Und bei keinem anderen Wertungsrichter ist ein Paar auffällig

  Szenario: Derselbe Bericht auf Englisch
    Angenommen ein gelaufenes WDSF-Turnier, in dessen Endrunde Wertungsrichter E Startnummer 15 auf Platz 1 setzt
    Wenn ich „Wertungsabweichungen Endrunde“ auf Englisch drucke
    Dann nennt die Übersicht für Wertungsrichter E 1 auffälliges Paar: Startnummer 15 aus FRA mit „+4.00“
    Und die eigene Nation von Wertungsrichter E steht mit 1 Paar und „+4.00“ da
    Und bei keinem anderen Wertungsrichter ist ein Paar auffällig

  Szenario: Absolute Wertung, ein Wertungsrichter gibt dem Paar seiner Nation einen Punkt mehr
    Angenommen ein gelaufenes AJS-Finale, in dem Wertungsrichter E Startnummer 15 überall 1,00 Punkte mehr gibt
    Wenn ich „Wertungsabweichungen AJS“ drucke
    Dann nennt die Übersicht für Wertungsrichter E 1 auffälliges Paar: Startnummer 15 aus FRA mit „+1,00“
    Und bei keinem anderen Wertungsrichter ist ein Paar auffällig

  Szenario: Vor der Endrunde gibt es den Bericht nicht
    Angenommen ein WDSF-Turnier mit 8 Paaren
    Dann lässt sich „Wertungsabweichungen Endrunde“ nicht drucken

  Szenario: Der Bericht erscheint nicht in der Veröffentlichung
    Angenommen ein gelaufenes WDSF-Turnier, in dessen Endrunde Wertungsrichter E Startnummer 15 auf Platz 1 setzt
    Wenn ich die Ergebnisse als HTML ausgebe
    Dann erwähnt keine Seite eine Wertungsabweichung

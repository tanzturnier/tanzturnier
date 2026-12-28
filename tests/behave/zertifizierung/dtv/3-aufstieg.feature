# language: de
@dtv
Funktionalität: DTV 3 – Punkte, Platzierungen und Aufstieg
  Zertifizierungsanforderungen Turniersoftware des DTV, Kapitel 3.
  Ab 2027 ermittelt ausschließlich die ESV die Aufstiege (TSO E 8.3.1).

  @dtv-3.1 @dtv-3.2 @gegenstandslos
  Szenario: Paare ohne Ziel und höherklassige Doppelstarter bekommen keine Punkte
    Das Programm vergibt an niemanden Punkte.
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und Startnummer 1 hat laut Startbuch kein Aufstiegsziel
    Und Startnummer 2 startet in Latein in einer höheren Klasse
    Und das Turnier ist gelaufen und abgeschlossen
    Wenn ich das Ergebnis an die ESV sende
    Dann enthält kein Starter der Ergebnisdatei Punkte oder Platzierungen für den Aufstieg
    Und das Startbuch der Starter ist unverändert

  @dtv-3.3 @offen
  Szenario: Punkte, Platzierungen und Aufstieg nach jeder Runde bestimmen und vererben
    Wartet auf den DTV: Ab 2027 ermittelt nur noch die ESV die Aufstiege (TSO E 8.3.1).
    Angenommen ein ESV-Turnier mit 8 Paaren über Schnittstelle 2.0.0
    Und das Turnier ist gelaufen und abgeschlossen
    Dann hat der Sieger neue Punkte im Startbuch

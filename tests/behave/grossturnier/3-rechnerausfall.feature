# language: de
Funktionalität: G3 Der Rechner fällt mittendrin aus

  Szenario: Der Hauptrechner geht ohne Vorwarnung aus und startet neu
    Angenommen der ganze Turniertag am Hauptrechner, eine Vorrunde ist gewertet
    Wenn der Hauptrechner hart ausgeht
    Und der Hauptrechner neu startet und dieselbe Datei öffnet
    Dann ist der gewertete Stand vollständig da
    Und das Turnier läuft an derselben Stelle weiter

  Szenario: Der Strom ist mitten im Speichern weg
    Angenommen der ganze Turniertag am Hauptrechner, eine Vorrunde ist gewertet
    Wenn der Hauptrechner 5-mal zu zufälligen Zeiten während laufender Eingaben ausgeht
    Dann ließ sich die Datei jedes Mal öffnen
    Und es fehlten höchstens die Eingaben der letzten 5 Sekunden

  Szenario: Die Datei ist beschädigt, eine Sicherung hilft
    Angenommen der ganze Turniertag am Hauptrechner, eine Vorrunde ist gewertet
    Wenn der Hauptrechner hart ausgeht
    Und die Veranstaltungsdatei nach dem Ausfall nur noch halb lesbar ist
    Dann meldet das Programm den Schaden, statt eine leere Veranstaltung zu zeigen
    Und die neueste lesbare Sicherung enthält die gewertete Vorrunde

  Szenario: Ein Ersatzrechner übernimmt mit der gesicherten Datei
    Angenommen der Turniertag im Netz mit 1 Arbeitsplatz
    Wenn der Hauptrechner hart ausgeht
    Und ein fremder Ersatzrechner die Datei öffnet und unter derselben Adresse bereitstellt
    Dann nennt der Arbeitsplatz den Grund, warum er dem Ersatzrechner nicht von selbst folgt
    Und nach dem erneuten Verbinden von Hand wird dort ein Check-in bestätigt

  @offen
  Szenario: Ein anderer Rechner übernimmt als Hauptrechner
    Der Wechsel ist im Netzmodul gebaut, in der Oberfläche fehlt „Hauptrechner werden …“ (docs/architektur/mehrplatz.md 3.2).
    Angenommen der Turniertag im Netz mit 3 Arbeitsplätzen
    Wenn der Hauptrechner hart ausgeht
    Und ein Arbeitsplatz zum Hauptrechner ernannt wird
    Dann folgen ihm die übrigen Arbeitsplätze ohne Datenverlust

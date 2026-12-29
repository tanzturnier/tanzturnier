# language: de
Funktionalität: G2 Wertungsrichter fallen aus

  Szenario: Am Morgen meldet sich ein Wertungsrichter für den ganzen Tag krank
    Angenommen der ganze Turniertag am Hauptrechner
    Wenn ein Wertungsrichter mit Einsätzen in mehreren Turnieren des Tages abgemeldet wird
    Dann warnt jedes seiner Turniere vor dem Start mit seinem Namen
    Und die Turniere ohne ihn warnen nicht vor ihm

  Szenario: Ein Wertungsrichter bricht mitten in der laufenden Runde ab und wird ersetzt
    Angenommen ein Turnier mit fünf Wertungsrichtern, dessen Vorrunde halb gewertet ist
    Wenn ein Wertungsrichter ausfällt und der Ersatz einspringt
    Dann sind die Wertungen der übrigen Wertungsrichter unverändert
    Und das Turnier läuft mit dem Ersatz bis zur Endrunde
    Und der Turnierbericht nennt den Ausgefallenen, den Ersatz und wer es entschieden hat

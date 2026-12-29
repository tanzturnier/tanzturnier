# language: de
Funktionalität: G5 Ein Digi macht Zicken

  Szenario: Das Digi sendet denselben Bogen doppelt
    Angenommen eine Vorrunde auf fünf Digis
    Wenn Wertungsrichter B seinen Bogen absendet und das Digi ihn noch zweimal schickt
    Dann zählt der Bogen einmal und unverändert

  Szenario: Das Digi verliert mitten in der Wertung die Verbindung
    Angenommen eine Vorrunde auf fünf Digis
    Wenn Wertungsrichter B einen Tanz wertet und das Digi 5 Sekunden kein Netz hat
    Dann steht sein Zwischenstand nach dem Wiederverbinden noch da
    Und er kann den Bogen absenden

  Szenario: Das Digi ist kaputt, der Wertungsrichter nimmt ein anderes
    Angenommen eine Vorrunde auf fünf Digis
    Wenn Wertungsrichter B einen Tanz wertet und sich danach auf einem Ersatzgerät anmeldet
    Dann steht sein Zwischenstand auf dem Ersatzgerät
    Und das alte Digi kann nichts mehr ändern

  Szenario: Mit träger Verbindung kommt jeder Bogen an
    Angenommen eine Vorrunde auf fünf Digis
    Wenn alle fünf gleichzeitig über eine Strecke mit 800 Millisekunden je Richtung absenden
    Dann liegen fünf vollständige Bögen vor

  Szenario: Der Turnierrechner fällt aus, während die Digis werten
    Angenommen eine Vorrunde auf fünf Digis
    Wenn Wertungsrichter A abgesendet hat und der Turnierrechner danach hart ausgeht und neu startet
    Dann liegt der Bogen von A vor und die anderen können absenden

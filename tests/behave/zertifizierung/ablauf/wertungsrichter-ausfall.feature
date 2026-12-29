# language: de
Funktionalität: Ein Wertungsrichter fällt aus oder wird getauscht

  Szenario: Ohne Chairperson geht der Ersatz mit Warnung und der Angabe, wer entschieden hat
    Angenommen ein laufendes DTV-Turnier ohne Chairperson, Wertungsrichter F steht als Ersatz bereit
    Wenn ich für Wertungsrichter A den Ersatz F einsetze, ohne zu sagen, wer entschieden hat
    Dann warnt der Dialog, dass keine Chairperson benannt ist
    Und das Wertungsgericht ist „A, B, C, D, E“
    Wenn ich für Wertungsrichter A den Ersatz F einsetze, entschieden von „Kim Muster, LTV-Sportwart“
    Dann ist das Wertungsgericht „F, B, C, D, E“
    Und der Turnierbericht nennt „Kim Muster, LTV-Sportwart“ und „keine Chairperson benannt“

  Szenario: Ein DTV-Turnier wertet ohne Ersatz mit weniger Wertungsrichtern weiter
    Angenommen ein laufendes DTV-Turnier ohne Chairperson, Wertungsrichter F steht als Ersatz bereit
    Wenn Wertungsrichter A ohne Ersatz ausfällt
    Dann warnt der Dialog nicht vor einer anderen Zahl bei der WDSF
    Und das Wertungsgericht ist „B, C, D, E“

  Szenario: Wer bei der WDSF ohne Ersatz ausfällt, bleibt dort gemeldet, ohne Wertung
    Angenommen die Endrunde eines WDSF-Turniers steht zur Wertung an, Wertungsrichter H steht als Ersatz bereit
    Wenn Wertungsrichter A ohne Ersatz ausfällt
    Dann schlägt der Dialog zuerst den Ersatz vor und warnt vor einer anderen Zahl bei der WDSF
    Wenn ich die Endrunde werte und das Ergebnis an die WDSF sende
    Dann hat die WDSF in Runde „1“ Wertungen von „A, B, C, D, E, F, G“
    Und die WDSF hat in Runde „F“ Wertungen von „B, C, D, E, F, G“
    Und die Vorschau nennt Wertungsrichter A als ausgefallen und weiter gemeldet

  Szenario: Für einen Ausgefallenen rückt bei der WDSF später jemand ein
    Angenommen die Endrunde eines WDSF-Turniers steht zur Wertung an, Wertungsrichter H steht als Ersatz bereit
    Wenn Wertungsrichter A ohne Ersatz ausfällt
    Und ich für Wertungsrichter A den Ersatz H einsetze, entschieden von „Chairperson“
    Dann ist das Wertungsgericht „H, B, C, D, E, F, G“
    Wenn ich die Endrunde werte und das Ergebnis an die WDSF sende
    Dann hat die WDSF in Runde „F“ Wertungen von „B, C, D, E, F, G, H“
    Und die Vorschau nennt keinen Wertungsrichter als ausgefallen

# language: de
Funktionalität: Zahl der Wertungsrichter vor dem Start

  Szenariogrundriss: Unzulässige Zahl hält den Start auf, auch ohne Weg über eine Genehmigung
    Angenommen ein Turnier „<Art>“ nach TSO <Fassung>, Turnierform <Form>, mit <Zahl> Wertungsrichtern
    Wenn ich das Turnier beginnen will
    Dann bleibt es in der Prüfung mit „<Grund>“
    Und eine Genehmigung lässt sich nicht eintragen
    Wenn ich <Richtig> Wertungsrichter einteile und das Turnier beginnen will
    Dann steht das Turnier im Check-in

    Beispiele: Deutsche Meisterschaft, Deutschland-Cup, Rangliste, DM Solo (D 8.1.1, 8.1.2)
      | Art        | Fassung | Form | Zahl | Grund             | Richtig |
      | Einzel     | 2026    | DM   | 7    | vorgesehen sind 9 | 9       |
      | Einzel     | 2027    | DM   | 8    | vorgesehen sind 9 | 9       |
      | Einzel     | 2027    | DC   | 7    | vorgesehen sind 9 | 9       |
      | Einzel     | 2027    | RLT  | 5    | vorgesehen sind 7 | 7       |
      | SoloStdLat | 2027    | DM   | 5    | vorgesehen sind 7 | 7       |

    Beispiele: Formation mit ungerader Zahl (D 8.1.9)
      | Art            | Fassung | Form | Zahl | Grund         | Richtig |
      | Formation      | 2026    | LT   | 5    | ungerade Zahl | 6       |
      | Formation      | 2027    | LT   | 7    | ungerade Zahl | 6       |
      | Solo-Formation | 2027    | LT   | 5    | ungerade Zahl | 6       |

  Szenariogrundriss: Andere Zahl nur mit bestätigter Genehmigung
    Angenommen ein Turnier „<Art>“ nach TSO 2027, Turnierform <Form>, mit <Zahl> Wertungsrichtern
    Wenn ich das Turnier beginnen will
    Dann bleibt es in der Prüfung mit „<Fundstelle>“
    Wenn ich die Genehmigung „LTV-Sportwart, 12.03.2027“ eintrage und das Turnier beginnen will
    Dann steht das Turnier im Check-in
    Und der Vermerk „Wertungsgericht“ nennt „<Fundstelle>“

    Beispiele:
      | Art            | Form | Zahl | Fundstelle  |
      | Formation      | LT   | 4    | TSO D 8.1.9 |
      | Solo-Formation | LT   | 8    | TSO D 8.1.9 |
      | FormationJMC   | LT   | 3    | TSO D 8.1.8 |
      | Einzel         | OT   | 3    | TSO D 8.1.8 |

  Szenariogrundriss: Im Check-in geändert, bevor gewertet ist
    Angenommen ein Turnier „<Art>“ nach TSO 2027, Turnierform <Form>, mit <Vorher> Wertungsrichtern
    Wenn ich das Turnier beginnen will
    Dann steht das Turnier im Check-in
    Wenn ich <Zahl> Wertungsrichter einteile und das Turnier beginnen will
    Dann bleibt es im Check-in mit „<Grund>“

    Beispiele:
      | Art       | Form | Vorher | Zahl | Grund             |
      | Einzel    | DM   | 9      | 7    | vorgesehen sind 9 |
      | Einzel    | OT   | 5      | 3    | „Zurück“          |
      | Formation | LT   | 6      | 4    | TSO D 8.1.9       |

  Szenario: Eine Genehmigung gilt nur für ihre Zahl
    Angenommen ein Turnier „Formation“ nach TSO 2027, Turnierform LT, mit 4 Wertungsrichtern
    Wenn ich die Genehmigung „LTV-Sportwart, 12.03.2027“ eintrage und das Turnier beginnen will
    Dann steht das Turnier im Check-in
    Wenn ich 8 Wertungsrichter einteile und das Turnier beginnen will
    Dann bleibt es im Check-in mit „TSO D 8.1.9“
    Wenn ich bis zur Prüfung zurückgehe
    Und ich die Genehmigung „LTV-Sportwart, 13.03.2027“ eintrage und das Turnier beginnen will
    Dann steht das Turnier im Check-in

  Szenario: Ein Turnier mit Wertungen bleibt an der Prüfung nicht hängen
    Angenommen ein Turnier „Einzel“ nach TSO 2027, Turnierform DM, mit 9 Wertungsrichtern
    Und es läuft schon mit 7 Wertungsrichtern, die erste Runde ist gewertet
    Wenn ich bis zur Prüfung zurückgehe
    Dann warnt die Prüfung mit „vorgesehen sind 9“
    Wenn ich das Turnier beginnen will
    Dann steht das Turnier im Check-in

  Szenario: Die erste Runde beginnt mit anderer Zahl
    Angenommen ein Turnier „Einzel“ nach TSO 2027, Turnierform DM, mit 9 Wertungsrichtern
    Und es steht mit 7 Wertungsrichtern vor der ersten Runde
    Dann warnt die Prüfung mit „vorgesehen sind 9“
    Wenn ich die erste Runde beginne
    Dann warnt die Prüfung mit „vorgesehen sind 9“
    Und steht kein Vermerk „Wertungsgericht“ da
    Wenn ich die erste Runde werte
    Dann nennt der Vermerk „Wertungsgericht“ auch „vorgesehen sind 9“

  Szenario: Gerade Zahl beim Einzelturnier steht im Turnierbericht
    Angenommen ein Turnier „Einzel“ nach TSO 2027, Turnierform OT, mit 5 Wertungsrichtern
    Und es steht mit 4 Wertungsrichtern vor der ersten Runde
    Wenn ich die erste Runde beginne
    Und ich die erste Runde werte
    Dann nennt der Vermerk „Wertungsgericht“ auch „Gerade Zahl“

  Szenario: Mit zwei Wertungsrichtern beginnt auch die erste Runde nicht
    Angenommen ein Turnier „Einzel“ nach TSO 2027, Turnierform DM, mit 9 Wertungsrichtern
    Und es steht mit 2 Wertungsrichtern vor der ersten Runde
    Wenn ich das Turnier beginnen will
    Dann bleibt es vor der ersten Runde mit „mindestens drei“

  Szenario: Eine früher gespeicherte Genehmigung befreit eine Formation nicht von der geraden Zahl
    Angenommen ein Turnier „Formation“ nach TSO 2027, Turnierform LT, mit 5 Wertungsrichtern
    Und die Datei enthält dafür eine ältere Genehmigung
    Wenn ich das Turnier beginnen will
    Dann bleibt es in der Prüfung mit „ungerade Zahl“

  Szenario: WDSF-Turnier unter der Mindestzahl beginnt mit rotem Hinweis
    Angenommen ein WDSF-Turnier der Form „WDSF WM“ mit 5 Wertungsrichtern
    Dann warnt die Prüfung mit „mindestens 7“
    Wenn ich das Turnier beginnen will
    Dann steht das Turnier im Check-in

  Szenario: WDSF-Turnier braucht eine Chairperson, aber keinen Turnierleiter
    Angenommen ein WDSF-Turnier nur mit Turnierleiter
    Wenn ich das Turnier beginnen will
    Dann bleibt es in der Prüfung mit „Keine Chairperson benannt“
    Wenn nur die Chairperson benannt ist und ich das Turnier beginnen will
    Dann steht das Turnier im Check-in

  Szenario: Breitensportwettbewerb nennt keine Regeln der TSO
    Angenommen ein Turnier „Einzel“ nach TSO 2027, Turnierform BSW, mit 4 Wertungsrichtern
    Dann warnt die Prüfung nicht mit „TSO“
    Und die Hinweise nennen „Gerade Zahl“
    Wenn ich das Turnier beginnen will
    Dann steht das Turnier im Check-in

  Szenario: WDSF-Turnier, Wertungsrichter tanzt selbst
    Angenommen ein WDSF-Turnier, bei dem ein Wertungsrichter selbst tanzt
    Dann warnt die Prüfung nicht mit „TSO“
    Und die Hinweise nennen „C.4.5“
    Wenn ich das Turnier beginnen will
    Dann steht das Turnier im Check-in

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

  Szenario: Ein Turnier mit Runden bleibt an der Prüfung nicht hängen
    Angenommen ein Turnier „Einzel“ nach TSO 2027, Turnierform DM, mit 9 Wertungsrichtern
    Und es läuft schon mit 7 Wertungsrichtern
    Wenn ich bis zur Prüfung zurückgehe
    Dann warnt die Prüfung mit „vorgesehen sind 9“
    Wenn ich das Turnier beginnen will
    Dann steht das Turnier im Check-in

  Szenario: Eine früher gespeicherte Genehmigung einer ungeraden Zahl gilt weiter
    Angenommen ein Turnier „Formation“ nach TSO 2027, Turnierform LT, mit 5 Wertungsrichtern
    Und die Datei enthält dafür eine ältere Genehmigung
    Dann warnt die Prüfung mit „ungerade Zahl“
    Wenn ich das Turnier beginnen will
    Dann steht das Turnier im Check-in

  Szenario: WDSF-Turnier, Wertungsrichter tanzt selbst
    Angenommen ein WDSF-Turnier, bei dem ein Wertungsrichter selbst tanzt
    Dann warnt die Prüfung nicht mit „TSO“
    Und die Hinweise nennen „C.4.5“
    Wenn ich das Turnier beginnen will
    Dann steht das Turnier im Check-in

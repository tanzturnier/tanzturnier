# language: de
Funktionalität: Rundenfolge bei Formationen und Stornieren einer Runde

  Szenariogrundriss: Jedes Formationsturnier beginnt mit der Vorrunde
    Angenommen ein Formationsturnier nach TSO <Fassung>, Turnierform <Form>, mit <Teams> Teams
    Wenn ich das Turnier im Regelfall bis zum Ende führe
    Dann wurden die Runden „<Runden>“ getanzt

    Beispiele: Deutsche Meisterschaft (G I 15.1.1, 17.4)
      | Fassung | Form | Teams | Runden                             |
      | 2026    | DM   | 4     | Vorrunde, Endrunde                 |
      | 2026    | DM   | 6     | Vorrunde, Endrunde                 |
      | 2026    | DM   | 7     | Vorrunde, Zwischenrunde, Endrunde  |
      | 2027    | DM   | 6     | Vorrunde, Endrunde                 |
      | 2027    | DM   | 8     | Vorrunde, Zwischenrunde, Endrunde  |

    Beispiele: Liga und Breitensport (G I 15.3.3)
      | Fassung | Form | Teams | Runden                                  |
      | 2026    | LT   | 5     | Vorrunde, Großes Finale                 |
      | 2027    | LT   | 5     | Vorrunde, Großes Finale                 |
      | 2027    | LT   | 8     | Vorrunde, Kleines Finale, Großes Finale |
      | 2027    | BSW  | 5     | Vorrunde, Großes Finale                 |

    Beispiele: Aufstiegsturnier (G I 14.3)
      | Fassung | Form | Teams | Runden             |
      | 2026    | AT   | 4     | Vorrunde, Endrunde |
      | 2027    | AT   | 4     | Vorrunde, Endrunde |

  Szenariogrundriss: Bei kleinem Feld kann die Turnierleitung auf die Vorrunde verzichten
    Angenommen ein Formationsturnier nach TSO <Fassung>, Turnierform <Form>, mit <Teams> Teams
    Wenn ich als erste Runde „<Finale>“ wähle
    Dann standen „Vorrunde, <Finale>“ zur Wahl
    Und die laufende Runde ist „<Finale>“ mit <Teams> Teams

    Beispiele:
      | Fassung | Form | Teams | Finale        |
      | 2026    | DM   | 6     | Endrunde      |
      | 2027    | DM   | 6     | Endrunde      |
      | 2027    | LT   | 5     | Großes Finale |

  Szenariogrundriss: Ohne Wahl, wo die Vorrunde Pflicht ist
    Angenommen ein Formationsturnier nach TSO 2027, Turnierform <Form>, mit <Teams> Teams
    Wenn ich die erste Runde im Regelfall anlege
    Dann stand nichts zur Wahl
    Und die laufende Runde ist „Vorrunde“ mit <Teams> Teams

    Beispiele:
      | Form | Teams |
      | DM   | 7     |
      | LT   | 6     |
      | AT   | 4     |

  Szenario: Statt der Endrunde doch die Vorrunde
    Angenommen ein Formationsturnier nach TSO 2026, Turnierform DM, mit 6 Teams
    Und ich habe als erste Runde „Endrunde“ gewählt
    Dann ist der Knopf „Runde stornieren …“ zu sehen
    Wenn ich die Runde storniere und die Rückfrage bestätige
    Dann ist keine Runde mehr angelegt und das Turnier steht im Check-in
    Wenn ich als erste Runde „Vorrunde“ wähle
    Dann ist die laufende Runde „Vorrunde“ mit 6 Teams

  Szenario: Storniert wird erst nach der Rückfrage
    Angenommen ein Formationsturnier nach TSO 2027, Turnierform DM, mit 6 Teams
    Und ich habe als erste Runde „Endrunde“ gewählt
    Wenn ich die Runde storniere und die Rückfrage verneine
    Dann nannte die Rückfrage „Storniert wird: Endrunde“
    Und die laufende Runde ist „Endrunde“ mit 6 Teams

  Szenario: Kleines und Großes Finale fallen zusammen weg, die Vorrunde bleibt gewertet
    Angenommen ein Formationsturnier nach TSO 2027, Turnierform LT, mit 8 Teams
    Und die Vorrunde ist gewertet und beide Finale sind angelegt
    Wenn ich die Runde storniere und die Rückfrage bestätige
    Dann ist nur noch die Vorrunde da, mit denselben Wertungen
    Wenn ich mit „Weiter“ die Finale neu anlege
    Dann ist die laufende Runde „Kleines Finale“ mit 3 Teams

  Szenariogrundriss: WDSF-Teams beginnen mit der Vorrunde, wenn das Finale nicht reicht
    Angenommen ein WDSF-Turnier „<Art>“ mit <Teams> Teams
    Wenn ich die erste Runde im Regelfall anlege
    Dann ist die laufende Runde „<Runde>“ mit <Teams> Teams

    Beispiele:
      | Art                      | Teams | Runde    |
      | Synchro Small Team       | 6     | Finale   |
      | Synchro Small Team       | 7     | Vorrunde |
      | Choreographic Small Team | 8     | Finale   |
      | Choreographic Small Team | 9     | Vorrunde |

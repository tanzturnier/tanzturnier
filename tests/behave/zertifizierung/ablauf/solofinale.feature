# language: de
Funktionalität: Finale mit Solotänzen bei der WDSF

  Szenariogrundriss: Welche Tänze im Finale solo getanzt werden
    Angenommen ein WDSF-Turnier der Form „<Form>“, <Gruppe> <Art>, steht im Finale mit 6 Paaren
    Dann lautet die Folge der Auftritte „<Auftritte>“

    Beispiele: Absolute Wertung, kein Gruppentanz nach dem Solo
      | Form            | Gruppe | Art      | Auftritte                                                           |
      | WDSF World Open | Adult  | Latein   | Cha-Cha-Cha, Samba solo, Rumba, Paso Doble solo, Jive               |
      | WDSF World Open | Adult  | Standard | Langsamer Walzer, Tango solo, Wiener Walzer, Slowfox solo, Quickstep |

    Beispiele: Skating, danach derselbe Tanz in der Gruppe
      | Form    | Gruppe | Art      | Auftritte                                                                          |
      | WDSF WM | Youth  | Standard | Langsamer Walzer, Tango solo, Tango, Wiener Walzer, Slowfox solo, Slowfox, Quickstep |
      | WDSF WM | Youth  | Latein   | Cha-Cha-Cha, Samba solo, Samba, Rumba, Paso Doble solo, Paso Doble, Jive           |

  Szenariogrundriss: Ohne geloste Startfolge beginnt das Finale nicht
    Angenommen ein WDSF-Turnier der Form „<Form>“, <Gruppe> Latein, steht im Finale mit 6 Paaren
    Dann geht es nicht weiter, weil die Startfolge der Solotänze fehlt
    Wenn ich die Startfolge auslose
    Dann hat jeder der 2 Solotänze eine eigene Startfolge mit allen Paaren
    Und der Ausdruck der Startfolge nennt je Solotanz die Paare in dieser Reihenfolge
    Und das Turnier lässt sich bis zum Ergebnis führen

    Beispiele:
      | Form            | Gruppe   |
      | WDSF World Open | Adult    |
      | WDSF WM         | Under 21 |

  Szenario: Die Startfolge lässt sich von Hand ändern
    Angenommen ein WDSF-Turnier der Form „WDSF World Open“, Adult Latein, steht im Finale mit 6 Paaren
    Und die Startfolge ist ausgelost
    Wenn ich die Startfolgen „16, 15, 14, 13, 12, 11“ und „12, 11, 14, 13, 16, 15“ festlege
    Dann sind die Startfolgen „16, 15, 14, 13, 12, 11“ und „12, 11, 14, 13, 16, 15“ gespeichert
    Und der Ausdruck der Startfolge nennt je Solotanz die Paare in dieser Reihenfolge
    Und ein Vermerk nennt „Startfolge der Solotänze von Hand festgelegt“

  Szenario: Ein disqualifiziertes Paar fehlt nur in den Solotänzen danach
    Angenommen ein WDSF-Turnier der Form „WDSF World Open“, Adult Latein, steht im Finale mit 6 Paaren
    Und die Startfolgen sind „11, 12, 13, 14, 15, 16“ und „16, 15, 14, 13, 12, 11“
    Und die Wertung läuft
    Wenn Startnummer 13 nach dem zweiten Tanz disqualifiziert wird
    Dann nennt der Ausdruck die Startfolgen „11, 12, 13, 14, 15, 16“ und „16, 15, 14, 12, 11“

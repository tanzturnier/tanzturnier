# language: de
Funktionalität: Tablet der Turnierleitung
  Mit Code gekoppelt, im Stehen bedienbar, auch auf dem Handy.

  Szenario: Ein falscher Code öffnet nichts
    Wenn ich das Tablet der Turnierleitung mit dem Code „FALSCH12“ kopple
    Dann bleibt das Tablet ohne Turniere

  Szenariogrundriss: Das Partnerturnier führt zum gemeinsamen Ergebnis
    Wenn ich das <Gerät> der Turnierleitung mit dem Code „TESTCODE“ kopple
    Und ich die Kachel des Partnerturniers und dann „Ergebnis“ antippe
    Dann zeigt das Tablet je Turnier ein Ergebnis und das gemeinsame
    Und passt die Seite in der Breite

    Beispiele:
      | Gerät  |
      | Tablet |
      | Handy  |

  Szenariogrundriss: Anwesenheit setzen und zurücknehmen
    Wenn ich das <Gerät> der Turnierleitung mit dem Code „TESTCODE“ kopple
    Und ich ein noch nicht begonnenes Turnier mit offener Anwesenheit öffne
    Und ich beim ersten offenen Starter „anwesend“ antippe
    Dann ist er anwesend und einer mehr zählt als anwesend
    Und passt die Startliste in der Breite
    Wenn ich seinen Vermerk antippe und „offen“ wähle
    Dann ist er wieder offen und die Zahl der Anwesenden wie zuvor

    Beispiele:
      | Gerät  |
      | Tablet |
      | Handy  |

  Szenario: Nach der ersten Runde nur noch Anzeige
    Wenn ich das Tablet der Turnierleitung mit dem Code „TESTCODE“ kopple
    Und ich ein laufendes Turnier öffne
    Dann zeigt der Reiter Starter keine Knöpfe zum Setzen und nennt den Grund

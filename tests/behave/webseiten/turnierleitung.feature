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

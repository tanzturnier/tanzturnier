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

  # Prüfrunde 2 vom 31.12.2026. Die Antworten des Servers prüft tests/tst_ausgaben.cpp, hier zählt, was das Tablet daraus zeigt.
  Szenario: Die Übrigen tanzen im Kleinen Finale weiter
    Angenommen der Reiter „zwischenstand“ bekommt eine zweite Runde der Übrigen
    Wenn ich das Handy der Turnierleitung mit dem Code „TESTCODE“ kopple
    Und ich von einem abgeschlossenen Turnier den Reiter „zwischenstand“ öffne
    Dann steht als Überschrift „Qualifiziert für das Große Finale (2)“
    Und steht als Überschrift „Weiter in das Kleine Finale (1)“
    Und steht keine Überschrift mit „Ausgeschieden“

  Szenario: Eine offene Stichrunde steht über dem vorläufigen Ergebnis
    Angenommen der Reiter „ergebnis“ bekommt eine offene Stichrunde
    Wenn ich das Handy der Turnierleitung mit dem Code „TESTCODE“ kopple
    Und ich von einem abgeschlossenen Turnier den Reiter „ergebnis“ öffne
    Dann steht als Warnung „Erst die Stichrunde auswerten.“
    Und steht als Überschrift „Stichrunde um Platz 1“
    Und steht als Überschrift „Vorläufiger Stand“

  Szenario: Die Vorstellung folgt der gewählten Runde, Häkchen gelten je Runde
    Wenn ich das Tablet der Turnierleitung mit dem Code „TESTCODE“ kopple
    Und ich von einem abgeschlossenen Turnier den Reiter „vorstellung“ öffne
    Und ich dort die erste Runde wähle und den ersten Starter abhake
    Dann ist in der ersten Runde ein Starter abgehakt und in der letzten keiner

# language: de
@dtv14
Funktionalität: DTV 2014, 4 – Digitale Wertung
  Die Wertungsseite läuft im echten Browser. Die Apps haben eigene Tests in mobil/.

  @dtv14-4.1
  Szenario: Im Betrieb nach DTV wertet kein Browser
    Auf Geräten des Veranstalters sperrt die App den Bildschirm. Ist der Browserweg abgeschaltet, gibt es daneben keinen ungesperrten Zugang.
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Und Wertungsrichter A ist im Browser angemeldet
    Wenn der Turnierrechner das Werten im Browser abschaltet
    Dann nimmt der Turnierrechner aus dem Browser weder Anmeldung noch Wertung an

  @dtv14-4.2
  Szenario: Der Turnierrechner zeigt den Ladestand, den ein Gerät meldet
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Wenn das Gerät von Wertungsrichter A 37 % Akku meldet
    Dann zeigt der Turnierrechner bei Wertungsrichter A 37 % und bei den anderen keinen Stand

  @dtv14-4.2
  Szenario: Ein fast leerer Akku fällt in der laufenden Runde auf
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Wenn das Gerät von Wertungsrichter A 16 % Akku meldet
    Dann warnt der Turnierrechner nicht vor leeren Akkus
    Wenn das Gerät von Wertungsrichter A 15 % Akku meldet
    Dann warnt der Turnierrechner vor dem leeren Akku von Wertungsrichter A
    Wenn das Gerät von Wertungsrichter A 15 % Akku meldet und lädt
    Dann warnt der Turnierrechner nicht vor leeren Akkus

  @dtv14-4.3
  Szenario: Jedes Kreuz ist ein eigener Tipp
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Wenn Wertungsrichter A die Startnummern 11, 13 und 17 einzeln antippt
    Dann kam mit jedem Tipp genau ein Kreuz dazu
    Und kein Knopf setzt mehrere Kreuze auf einmal

  @dtv14-4.4
  Szenario: Das Gerät fällt mitten im Tanz aus
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Und Wertungsrichter A hat die Startnummern 11, 12 und 13 angekreuzt
    Wenn sein Gerät ausfällt und er sich auf einem anderen anmeldet
    Dann sind dort die Startnummern 11, 12 und 13 angekreuzt

  @dtv14-4.4
  Szenario: Der Turnierrechner fällt aus
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Und Wertungsrichter B hat seine Wertung abgesendet
    Wenn der Turnierrechner ausfällt und neu startet
    Dann ist die Wertung von Wertungsrichter B noch da

  @dtv14-4.5
  Szenario: Die Wertungsseite ist deutsch
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Dann zeigt das Gerät deutsche Texte

  @dtv14-4.5
  Szenario: Die Wertungsseite lässt sich auf Englisch stellen
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Wenn Wertungsrichter A sein Gerät auf Englisch stellt
    Dann zeigt das Gerät englische Texte

  @dtv14-4.6
  Szenario: Zahl der Paare, verlangte und gesetzte Kreuze stehen auf dem Gerät
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Und Wertungsrichter A hat die Startnummern 11, 12 und 13 angekreuzt
    Dann steht auf dem Gerät „8 Paare, 6 weiter“
    Und nennt das Gerät 3 gesetzte von 6 verlangten Kreuzen

  @dtv14-4.7
  Szenario: Ein Paar kommt nach Rundenbeginn
    Angenommen eine DTV-Vorrunde mit 9 Paaren auf den Geräten, Startnummer 19 ist noch nicht da
    Wenn Startnummer 19 doch noch kommt und der Auswerter das Paar in die Runde aufnimmt
    Dann steht Startnummer 19 auf den Geräten aller Wertungsrichter

  @dtv14-4.8
  Szenario: Ohne Unterschrift geht die Runde nicht hinaus
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Wenn Wertungsrichter A alle Tänze am Tablet wertet
    Dann lässt sich die Wertung ohne Unterschrift nicht absenden

  @dtv14-4.8
  Szenario: Nach der Unterschrift nimmt der Turnierrechner vom Gerät nichts Neues an
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Und Wertungsrichter A hat unterschrieben und abgesendet
    Wenn sein Gerät danach andere Kreuze schickt
    Dann weist der Turnierrechner die Wertung mit „abgesendet“ ab
    Und bleibt die Wertung am Turnierrechner unverändert

  @dtv14-4.8
  Szenario: Auch am Turnierrechner lässt sich eine unterschriebene Wertung nicht ändern
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Und Wertungsrichter A hat unterschrieben und abgesendet
    Wenn der Auswerter am Turnierrechner ein Kreuz von Wertungsrichter A ändert
    Dann bleibt die Wertung am Turnierrechner unverändert
    Und das Programm verlangt eine neue Unterschrift des Wertungsrichters

  @dtv14-4.8 @dtv14-4.9
  Szenario: Ein neu unterschriebener Papierzettel ersetzt die Wertung und steht im Turnierbericht
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Und Wertungsrichter A hat unterschrieben und abgesendet
    Wenn der Auswerter mit der Begründung „Gerät defekt, neuer Zettel“ ein Kreuz von Wertungsrichter A ändert
    Dann ist die Wertung geändert
    Und der Turnierbericht vermerkt den neuen Papierzettel mit der Begründung „Gerät defekt, neuer Zettel“

  @dtv14-4.9
  Szenario: Nach einer Korrektur ist eine neue Unterschrift nötig
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Und Wertungsrichter A hat unterschrieben und abgesendet
    Wenn der Bogen von Wertungsrichter A zur Korrektur geöffnet wird
    Dann ist seine Unterschrift gelöscht und das Gerät verlangt eine neue
    Wenn er berichtigt, neu unterschreibt und absendet
    Dann gelten die neuen Kreuze mit der neuen Unterschrift

  @dtv14-4.10
  Szenario: Die digitale Wertung als ausgefüllter Wertungsrichterzettel
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Und Wertungsrichter A hat unterschrieben und abgesendet
    Dann sind auf dem ausgefüllten Zettel von Wertungsrichter A seine Kreuze und Summen

  @dtv14-4.11
  Szenario: Die Unterschrift steht auf dem gedruckten Bogen
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Und Wertungsrichter A hat unterschrieben und abgesendet
    Dann trägt der gedruckte Bogen seine Unterschrift

  @dtv14-4.12
  Szenario: Die Mehrheit erkennt einen Lift
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Wenn 3 von 5 Wertungsrichtern bei Startnummer 12 im Tango einen Lift werten
    Dann weist der Turnierrechner auf 3 von 5 und auf die Pflicht zur Disqualifikation von Startnummer 12 hin

  @dtv14-4.12
  Szenario: Nur eine Minderheit erkennt einen Lift
    Angenommen eine DTV-Vorrunde mit 8 Paaren auf den Geräten
    Wenn 2 von 5 Wertungsrichtern bei Startnummer 12 im Tango einen Lift werten
    Dann nennt der Turnierrechner 2 von 5 bei Startnummer 12, aber keine Pflicht zur Disqualifikation

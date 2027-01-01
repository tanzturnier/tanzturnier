# language: de
@wdsf
Funktionalität: WDSF 7 – Digitale Wertung: Gerät und Bogen
  Die Wertungsseite läuft im echten Browser und wird mit Tipps bedient wie ein Tablet.

  @wdsf-7.1
  Szenario: Das Gerät fällt mitten im Tanz aus
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Und Wertungsrichter A hat die Startnummern 11, 12 und 13 angekreuzt
    Wenn sein Gerät ausfällt und er sich auf einem anderen anmeldet
    Dann sind dort die Startnummern 11, 12 und 13 angekreuzt

  @wdsf-7.1
  Szenario: Der Turnierrechner fällt aus
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Und Wertungsrichter B hat seine Wertung abgesendet
    Wenn der Turnierrechner ausfällt und neu startet
    Dann ist die Wertung von Wertungsrichter B noch da

  @wdsf-7.2
  Szenario: Die Wertungsseite gibt es auf Englisch
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Wenn Wertungsrichter A sein Gerät auf Englisch stellt
    Dann zeigt es Turnier, Runde und Tänze auf Englisch

  @wdsf-7.3 @wdsf-7.4
  Szenario: Ohne Unterschrift geht die Runde nicht hinaus, mit ihr steht sie auf dem Ausdruck
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Wenn Wertungsrichter A alle Tänze am Tablet wertet
    Dann lässt sich die Wertung ohne Unterschrift nicht absenden
    Wenn er unterschreibt und absendet
    Dann trägt der gedruckte Bogen seine Unterschrift

  @wdsf-7.5 @offen
  Szenario: Qualifizierte digitale Signatur
    Nicht gebaut; das Gerät nimmt eine Unterschrift mit dem Finger auf.
    Wenn Wertungsrichter A seine Wertung digital signiert
    Dann lässt sich die Signatur prüfen

  @wdsf-7.6 @wdsf-7.7 @wdsf-7.17
  Szenario: Merkpunkte helfen dem Wertungsrichter und werden nie von selbst zur Wertung
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Wenn Wertungsrichter A Startnummer 14 drei Merkpunkte und Startnummer 15 einen gibt
    Dann zeigt das Gerät bei Startnummer 14 drei und bei Startnummer 15 einen Merkpunkt
    Und keine der beiden ist angekreuzt
    Und kein Merkpunkt ist an den Turnierrechner gegangen

  @wdsf-7.7
  Szenario: Fehlen Kreuze, werden Merkpunkte erst nach Nachfrage zu Kreuzen
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Wenn Wertungsrichter A alle verlangten Kreuze bis auf eines setzt, Startnummer 18 vormerkt und bestätigt
    Dann fragt das Gerät nach Startnummer 18, ohne sie anzukreuzen
    Und erst „Mit Merkpunkten auffüllen“ kreuzt sie an

  @wdsf-7.6 @offen
  Szenario: Hilfskreuze neben den Merkpunkten
    Eine eigene Funktion gibt es nicht; die Merkpunkte aus 7.17 erfüllen denselben Zweck.
    Wenn Wertungsrichter A Startnummer 14 ein Hilfskreuz gibt
    Dann zeigt das Gerät das Hilfskreuz

  @wdsf-7.8 @wdsf-7.9
  Szenario: Je Gruppe eine Seite, darin die Startnummern aufsteigend
    Angenommen eine WDSF-Vorrunde mit 12 Paaren in 2 Gruppen auf den Geräten
    Wenn Wertungsrichter A den ersten Tanz öffnet
    Dann zeigt das Gerät nur die Paare der 1. Gruppe, aufsteigend
    Wenn er zu „Gruppe 2“ geht
    Dann zeigt das Gerät nur die Paare der 2. Gruppe, aufsteigend

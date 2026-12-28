# language: de
@wdsf
Funktionalität: WDSF 7 – Digitale Wertung: Ablauf am Gerät
  Die Wertungsseite läuft im echten Browser und wird mit Tipps bedient wie ein Tablet.

  @wdsf-7.10 @wdsf-7.11
  Szenario: Ein bestätigter Tanz ist fest
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Wenn Wertungsrichter A den ersten Tanz wertet und bestätigt
    Dann zeigt das Gerät den nächsten Tanz
    Und der erste Tanz lässt sich nicht mehr öffnen

  @wdsf-7.11
  Szenario: Auch der Turnierrechner lässt einen bestätigten Tanz nicht mehr ändern
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Wenn Wertungsrichter B einen bestätigten Tanz an der Bedienung vorbei ändert
    Dann weist der Turnierrechner die Wertung mit „tanz_bestaetigt“ ab

  @wdsf-7.12
  Szenario: Bis zur Bestätigung ist jede Änderung frei
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Und Wertungsrichter A hat die Startnummern 11, 12 und 13 angekreuzt
    Wenn er das Kreuz bei Startnummer 12 wegnimmt und Startnummer 18 ankreuzt
    Dann sind dort die Startnummern 11, 13 und 18 angekreuzt

  @wdsf-7.13
  Szenario: Der Weg der Wertung ist für die WDSF beschrieben
    Dann beschreibt „wdsf-system-description.md“ den Abschnitt „Electronic judging (7.13)“

  @wdsf-7.14
  Szenario: Das Gerät nennt Wertungsrichter und Turnier
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Wenn Wertungsrichter A den ersten Tanz öffnet
    Dann nennt der Kopf „Erika Wertung“, „Adult Latein“, „Vorrunde“ und „Samba“

  @wdsf-7.15
  Szenario: Zurück zu einer früheren Gruppe desselben Tanzes
    Angenommen eine WDSF-Vorrunde mit 12 Paaren in 2 Gruppen auf den Geräten
    Wenn Wertungsrichter A den ersten Tanz öffnet
    Und er zu „Gruppe 2“ geht
    Und er zu „Gruppe 1“ geht
    Dann zeigt das Gerät nur die Paare der 1. Gruppe, aufsteigend

  @wdsf-7.16
  Szenario: Zahl der Paare und der Weiterkommenden
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Wenn Wertungsrichter A den ersten Tanz öffnet
    Dann steht auf dem Gerät „8 Paare, 6 weiter“

  @wdsf-7.18
  Szenario: Weiter geht es nur mit der richtigen Zahl der Kreuze
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Und Wertungsrichter A hat die Startnummern 11, 12 und 13 angekreuzt
    Wenn er „Tanz bestätigen“ antippt
    Dann verweigert das Gerät den nächsten Tanz mit „3 von 6 Kreuzen“

  @wdsf-7.19
  Szenario: Ein Platz lässt sich in der Endrunde nicht zweimal vergeben
    Angenommen eine WDSF-Endrunde mit 6 Paaren auf den Geräten
    Wenn Wertungsrichter A Startnummer 11 auf Platz 1 setzt
    Dann ist Platz 1 bei Startnummer 12 nicht mehr wählbar
    Und der Tanz lässt sich noch nicht bestätigen

  @wdsf-7.20
  Szenario: Hören zwei Paare auf zu tanzen, teilen sie sich den letzten Platz
    Angenommen eine WDSF-Endrunde mit 6 Paaren auf den Geräten
    Wenn Wertungsrichter A die Startnummern 15 und 16 beide auf Platz 6 setzt und die übrigen auf Platz 1 bis 4
    Dann fragt das Gerät vor der Bestätigung nach
    Und nach der Bestätigung zeigt es den nächsten Tanz

  @wdsf-7.21
  Szenario: Ein fehlendes Paar vom Gerät aus melden
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten, Startnummer 18 gilt als fehlend
    Wenn Wertungsrichter A das fehlende Paar 18 meldet und der Auswerter es aufnimmt
    Dann steht Startnummer 18 auf den Geräten von Wertungsrichter A und B

  @wdsf-7.21
  Szenario: Lehnt der Auswerter ab, bleibt die Runde, wie sie ist
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten, Startnummer 18 gilt als fehlend
    Wenn Wertungsrichter A das fehlende Paar 18 meldet und der Auswerter ablehnt
    Dann tanzen die Startnummern 11 bis 17

  @wdsf-7.22
  Szenario: Das Gerät rechnet die Prüfsumme selbst und zeigt sie
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Wenn Wertungsrichter A die Runde am Tablet wertet, unterschreibt und absendet
    Dann zeigt das Gerät die Prüfsumme nach der Vorschrift der WDSF
    Und der Turnierrechner kommt auf dieselbe Prüfsumme

  @wdsf-7.23
  Szenario: Die Prüfsummen aller Runden sind jederzeit abrufbar und verschlüsselt gespeichert
    Angenommen eine WDSF-Vorrunde mit 8 Paaren in 1 Gruppen auf den Geräten
    Und Wertungsrichter B hat seine Wertung abgesendet
    Wenn er sich auf einem anderen Gerät anmeldet
    Dann bekommt er dort die Prüfsumme seiner Vorrunde
    Und auf dem Turnierrechner ist die Prüfsumme nur verschlüsselt gespeichert

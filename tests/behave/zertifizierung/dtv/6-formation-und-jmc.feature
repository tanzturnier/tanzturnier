# language: de
@dtv
Funktionalität: DTV – zusätzliche Anforderungen für Formationen und JMC

  @dtv-1.2.7
  Szenario: Die Aufstellung kommt aus der Startliste
    Angenommen eine Veranstaltung aus der ESV
    Dann hat das Team „TSC Erfunden A“ 4 gemeldete Aktive
    Und für die erste Runde sind die 3 mit Startaufstellung vorgemerkt

  @dtv-1.6.1
  Szenario: Nur eingesetzte Aktive werden übertragen
    Angenommen ein gelaufenes Formationsturnier der ESV mit 6 Teams
    Wenn ich das Ergebnis an die ESV sende
    Dann nennt die Ergebnisdatei für Startnummer 12 genau die eingesetzten Aktiven

  @dtv-1.6.2
  Szenario: Nach einer Stichrunde ist ein neuer Upload nötig
    Angenommen ein Aufstiegsturnier für Formationen der ESV mit 6 Teams, drei davon gleichauf an der Spitze
    Und das Endergebnis ist gesendet
    Dann verlangt das Programm keinen neuen Upload
    Wenn eine Stichrunde um Platz 1 gewertet wird
    Dann verlangt das Programm einen neuen Upload

  @dtv-1.6.3
  Szenario: Die Startreihenfolge jeder Runde wird übertragen (JMC)
    Angenommen ein gelaufenes JMC-Formationsturnier der ESV mit 8 Teams
    Wenn ich das Ergebnis an die ESV sende
    Dann nennt die Ergebnisdatei je Runde die ausgeloste Startreihenfolge

  @dtv-1.6 @dtv-1.6.3
  Szenario: Ergebnisdatei und Startreihenfolge für Formationen Standard/Latein
    Angenommen ein gelaufenes Formationsturnier der ESV mit 6 Teams
    Wenn ich das Ergebnis an die ESV sende
    Dann nimmt die Prüfung vor dem Senden die Ergebnisdatei ohne Fehler an
    Und die Ergebnisdatei nennt den Tanz „LAT“ und die Runden „1 FK, FB FP, FA FP“
    Und die Ergebnisdatei nennt je Runde die ausgeloste Startreihenfolge

  @dtv-1.6
  Szenario: Ergebnisdatei für Formationen JMC
    Angenommen ein gelaufenes JMC-Formationsturnier der ESV mit 8 Teams
    Wenn ich das Ergebnis an die ESV sende
    Dann nimmt die Prüfung vor dem Senden die Ergebnisdatei ohne Fehler an
    Und die Ergebnisdatei nennt den Tanz „JMC“ und die Runden „1 JK, FB JP, FA JP“

  @dtv-1.6 @dtv-1.6.2
  Szenario: Die Stichrunde steht im neuen Upload
    Angenommen ein Aufstiegsturnier für Formationen der ESV mit 6 Teams, drei davon gleichauf an der Spitze
    Wenn eine Stichrunde um Platz 1 gewertet wird
    Und ich das Ergebnis an die ESV sende
    Dann nimmt die Prüfung vor dem Senden die Ergebnisdatei ohne Fehler an
    Und die Ergebnisdatei nennt eine Stichrunde um Platz 1 mit 3 Teams und ihren Wertungen

  @dtv-1.7.3
  Szenario: Kein Zwischenergebnis, solange eine Stichrunde möglich ist
    Angenommen ein laufendes Formationsturnier der ESV mit 6 Teams
    Wenn ich das Ergebnis an die ESV sende
    Dann ist nichts gesendet
    Und das Programm nennt als Grund „Stichrunde“

  @dtv-1.9.2
  Szenario: Kreuze werden gegen die Summen der Wertungsgebiete geprüft
    Angenommen eine Formationsrunde mit Punkten je Wertungsgebiet ist auf den Geräten freigegeben
    Wenn Wertungsrichter A Kreuze abgibt, die nicht zu seinen Punkten passen
    Dann weist der Turnierrechner auf den Widerspruch zu den Punkten hin
    Wenn Wertungsrichter A mehr Kreuze abgibt als vorgegeben
    Dann weist der Turnierrechner auf die Kreuzvorgabe hin
    Wenn Wertungsrichter A Kreuze passend zu Punkten und Vorgabe abgibt
    Dann nimmt der Turnierrechner die Wertung an

  @dtv-2.1.2
  Szenario: Kombinierte Startgruppen bei Formationen, nicht nach Anhang 5
    Angenommen zwei ESV-Turniere der Art „FormationJMC“, Jugend und Hauptgruppe, kombiniert gelaufen
    Dann hat jedes der beiden Turniere eine eigene Platzierung ab Platz 1

  @dtv-2.1.3
  Szenario: Solo männlich und weiblich lassen sich kombinieren, nicht nach Anhang 5
    Angenommen zwei ESV-Turniere, Solo männlich und Solo weiblich, kombiniert gelaufen
    Dann hat jedes der beiden Turniere eine eigene Platzierung ab Platz 1

  @dtv-2.10 @dtv-2.10.1 @dtv-2.10.2
  Szenario: Aufstellung vor einer Runde ändern und gegen die Grenzen prüfen
    Angenommen eine Veranstaltung aus der ESV
    Und das Team „TSC Erfunden A“ darf 1 bis 2 Aktive je Geschlecht und keinen Ausländer aufstellen
    Wenn ich für die 1. Runde nur „Nachname0“ und „Nachname1“ aufstelle
    Dann meldet das Programm keine Abweichung
    Wenn ich für die 1. Runde nur „Nachname0“ aufstelle
    Dann meldet das Programm zu wenige Aktive

  @dtv-2.10 @dtv-2.10.2
  Szenario: Zu viele Ausländer in der Aufstellung
    Angenommen eine Veranstaltung aus der ESV
    Und das Team „TSC Erfunden A“ darf 1 bis 2 Aktive je Geschlecht und keinen Ausländer aufstellen
    Und „Nachname1“ hat die Staatsangehörigkeit AUT
    Wenn ich für die 1. Runde nur „Nachname0“ und „Nachname1“ aufstelle
    Dann meldet das Programm zu viele Ausländer

  @dtv-2.10 @dtv-2.10.1
  Szenario: Die Aktiven stehen in der Form des Formblatts sortiert
    Angenommen eine Veranstaltung aus der ESV
    Dann zeigt die Aufstellung von „TSC Erfunden A“ die Aktiven als „Nachname, Vorname / Nation (Geschlecht)“ nach dem Namen sortiert

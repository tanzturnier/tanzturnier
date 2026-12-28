# language: de
@wdsf
Funktionalität: WDSF 1 – Sicherheit
  Abgegebene Wertungen sind gesperrt; nur die Chairperson gibt sie mit ihrem Kennwort frei.

  Grundlage:
    Angenommen ein WDSF-Turnier mit 8 Paaren, dessen Chairperson das Kennwort „Tango-2027“ gesetzt hat

  @wdsf-1.1
  Szenario: Nach dem Ende der Runde ändert der Auswerter keine Wertung
    Angenommen die Vorrunde ist gewertet und abgeschlossen
    Wenn der Auswerter ohne Kennwort ein Kreuz der Vorrunde ändert
    Dann ist die Wertung unverändert

  @wdsf-1.1
  Szenario: Bis zum Ende der Runde lässt sich ein Tippfehler vom Papierzettel berichtigen
    Angenommen die Vorrunde ist gewertet, aber nicht abgeschlossen
    Wenn der Auswerter ohne Kennwort ein Kreuz der Vorrunde ändert
    Dann ist die Wertung geändert
    Und nach einem Kennwort wurde nicht gefragt

  @wdsf-1.1
  Szenario: Ein digital abgegebener Bogen ist sofort gesperrt
    Angenommen Wertungsrichter A hat seinen Bogen der Vorrunde digital abgegeben
    Wenn der Auswerter ohne Kennwort ein Kreuz der Vorrunde ändert
    Dann ist die Wertung unverändert

  @wdsf-1.2
  Szenario: Ein falsches Kennwort gibt nichts frei
    Angenommen die Vorrunde ist gewertet und abgeschlossen
    Wenn der Auswerter mit dem Kennwort „Walzer-2027“ ein Kreuz der Vorrunde ändert
    Dann ist die Wertung unverändert

  @wdsf-1.2
  Szenario: Mit dem Kennwort der Chairperson lässt sich die Wertung ändern, der Turnierbericht vermerkt es
    Angenommen die Vorrunde ist gewertet und abgeschlossen
    Wenn der Auswerter mit dem Kennwort „Tango-2027“ ein Kreuz der Vorrunde ändert
    Dann ist die Wertung geändert
    Und der Turnierbericht vermerkt die Freigabe der Chairperson

  @wdsf-1.3
  Szenario: Das Kennwort steht nirgends im Klartext
    Wenn ich die Veranstaltung speichere und wieder öffne
    Dann gilt das Kennwort „Tango-2027“ weiter
    Aber das Kennwort „Walzer-2027“ gilt nicht
    Und die gespeicherte Datei enthält „Tango-2027“ nicht

  @wdsf-1.3
  Szenario: Ohne Kennwort weist das Programm vor dem Start darauf hin
    Angenommen ein WDSF-Turnier mit 8 Paaren
    Dann erinnert das Programm vor dem Start an das Kennwort der Chairperson

  @wdsf-1.4
  Szenario: Sicherungen entstehen im Lauf des Turniers, auch auf einem zweiten Laufwerk
    Angenommen die Veranstaltung ist gespeichert
    Wenn das Turnier bis zur Endrunde läuft und auf ein zweites Laufwerk gesichert wird
    Dann gibt es lesbare Sicherungen
    Und auf dem zweiten Laufwerk liegt eine Sicherung
    Und eine Sicherung lässt sich zurückholen

  @wdsf-1.4
  Szenario: Während des Turniers ist keine Datei gesperrt
    Angenommen die Veranstaltung ist gespeichert
    Dann kann ein anderes Programm die Veranstaltungsdatei lesen, kopieren und sperren

  @wdsf-1.5
  Szenario: Die weiteren Schutzfunktionen sind für die WDSF beschrieben
    Dann beschreibt „wdsf-system-description.md“ den Abschnitt „Security functions (1.5)“

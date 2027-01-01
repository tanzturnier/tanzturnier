# Serienwertung Senioren Gold Cup und Senioren Diamond Cup

Stand 2027-01-02. TSO 2027 F I 4.12.5 bis 4.12.7, 4.13.2 und 9.1, Ausschreibung „Senioren-Turnierserie 2027“ des DTV.

## Regeln

- Punkte je Turnier nach der Tabelle für Ranglistenpunkte (F I 9.1): Platz 1 bis 7 ergeben 80, 75, 72, 70, 68, 66, 64. Platz 8 ergibt 63, danach je Platz ein Punkt weniger bis 11 auf Platz 60. Ab Platz 61 gibt es 10 Punkte.
- Von den durchgeführten Qualifikationsturnieren zählt die Hälfte, abgerundet. Schlechtere Wertungen werden gestrichen.
- Das Abschlussturnier zählt doppelt.
- Seriensieger ist, wer nach dem Abschlussturnier die meisten Punkte hat.
- 2027: fünf Qualifikationsturniere, es zählen die besten zwei.

## Bedienung

- Turnier → „Serienwertung …“. Auch ohne geöffnete Veranstaltung.
- Veranstaltungsdateien auswählen. Das Programm liest daraus das Turnier der Serie und verändert die Dateien nicht. Das erste Turnier legt die Serie fest, Turniere des anderen Cups bleiben danach draußen.
- Turniere, von denen es keine Datei gibt, von Hand ergänzen: Ort, Datum, dann je Paar den Platz in die Tabelle.
- „Als Abschlussturnier“ kennzeichnet das Turnier, das doppelt zählt. Bei der Turnierform SA steht das schon richtig. Die ESV liefert die Cups als Einladungsturnier (EL), dort muss man es selbst setzen.
- „Qualifikationsturniere“: vorbelegt mit 5. Fällt ein Turnier aus, die Zahl verringern.
- Paare werden nach der Starter-ID der ESV zusammengeführt, sonst nach Name und Verein. „Zuordnung …“ ändert das.
- Gespeichert wird in einer eigenen Datei (`*.serie`), gedruckt über die Vorschau.

## Aufbau

- Rechnung `src/kern/serienwertung.*`, Datei `src/daten/seriendatei.*`, Druck `src/druck/serienwertung.cpp`, Fenster `src/app/serienfenster.*`.
- Zahlen in der Regeldatei `regeln.turnierserien` (`docs/regelwerk-format.md`).
- Tests `tst_serienwertung` und `app_serienwertung`.

## Annahmen

- **SW-1:** Bei Platzgleichheit erhalten alle die Punkte des besseren Platzes. So steht es für die Ranglisten in F I 9.1.1; 4.12.5 nennt nur die Tabelle.
- **SW-2:** Auch ausländische Paare und Equality-Paare erhalten Punkte und besetzen Plätze. 4.12.5 gibt „Teilnehmern“ Punkte, und 4.12.1 lässt Paare der Nachbarstaaten zu. F I 9.1.2 lässt ausländische Paare nur bei den Ranglisten außer Betracht. Wer nicht gewertet werden soll, lässt sich aus der Wertung nehmen; die Plätze der übrigen ändern sich dadurch nicht.
- **SW-3:** Gleiche Punktzahl ergibt einen geteilten Platz, auch Platz 1. Die TSO nennt keine Entscheidung.
- **SW-4:** Disqualifizierte haben teilgenommen, bekommen aber mangels Platz keine Punkte. Das gilt auch bei einer Disqualifikation vor dem ersten Tanz, das Ergebnis führt sie ebenso mit „D“.
- **SW-5:** Wer gemeldet war und nicht angetreten ist, hat nicht teilgenommen.
- **SW-6:** Das Abschlussturnier ist kein Serienturnier im Sinn von 4.12.6 (4.12.4 trennt beide). Es wird nie gestrichen und zählt bei der Hälfte nicht mit.
- **SW-7:** Im Zwischenstand zählt schon die Hälfte der vorgesehenen Turniere, nicht die Hälfte der bisher getanzten. Sonst hätte nach dem ersten Turnier niemand Punkte.

## Nicht umgesetzt

- Startrecht zum Abschlussturnier (F I 4.13.1.1 und 4.13.1.2)
- Mannschaftswettbewerbe der Serie

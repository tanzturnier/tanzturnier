# Veranstaltung prüfen

Stand: 2026-12-29. Kern `kern/veranstaltungspruefung.h` (Tests
`tests/tst_veranstaltungspruefung.cpp`), Fenster `app/pruefungsfenster.h` (geprüft im
Selbsttest, `app/pruefungsselbsttest.cpp`).

Vor dem Turniertag geht das Programm die ganze Veranstaltung durch und nennt, was nicht
zusammenpasst: ein Soloturnier, das als Paarturnier angelegt ist, eine doppelte
Startnummer, ein Wertungsrichter auf zwei Flächen zugleich. Es ändert nichts.

## Bedienung

„Turnier → Veranstaltung prüfen …“ oder der gleichnamige Knopf auf der Übersicht im
Kasten „Was noch fehlt“. Die Befunde stehen nach Turnier gruppiert, zuerst die zur ganzen
Veranstaltung. Eine Zeile anklicken öffnet die Stelle, an der etwas zu ändern ist, etwa
die Startliste oder den Block im Zeitplan. Das Fenster bleibt dabei offen und prüft nach
jeder Änderung neu; Erledigtes verschwindet von selbst.

Darunter steht, was geprüft wurde und wie viel davon: Turniere, Meldungen, Einsätze,
Blöcke im Zeitplan. Fehlen die Daten für einen Teil, steht dort „Nicht geprüft“ mit dem
Grund. „Nichts gefunden“ gilt also nur für das, was die Liste als geprüft nennt.

Geprüft werden Turniere, die noch nicht begonnen haben. Laufende, abgeschlossene und
ausgefallene zählt das Fenster nur. Am Arbeitsplatz im Netz lässt sich ebenso prüfen,
ändern kann dort nur, wer das jeweilige Turnier bearbeiten darf.

## Fehler und Hinweise

Ein Fehler heißt: So kann das Turnier nicht beginnen, oder die Angaben widersprechen
einander oder einer Regel sicher. Ein Hinweis kann richtig sein, zum Beispiel wenn eine
Genehmigung vorliegt; bitte ansehen.

| Bereich | Fehler | Hinweis |
|---|---|---|
| Termin | Datum fehlt oder liegt außerhalb der Veranstaltung; kombiniertes Turnier an einem anderen Tag als das führende; Turniernummer doppelt | Uhrzeit fehlt und das Turnier steht nicht im Zeitplan; Fläche fehlt bei mehreren Flächen; Datum der Veranstaltung fehlt |
| Starter | Solo, Paar oder Team passt nicht zur Wettbewerbsart; Startnummer doppelt oder fehlend; Paar an der Nummer des Verbands als doppelt erkannt; weniger als zwei Meldungen | Paar nur am Namen doppelt; eine Person in zwei Meldungen; Name unvollständig; Startliste der ESV beim letzten Abruf nicht final; Paar zweimal in der Starterliste; Startnummern zwischen Turnieren widersprüchlich |
| Regelwerk | keine Tänze; Ablauf nicht im Regelwerk; Kombination nicht zulässig | Klasse in der Startgruppe oder Turnierform nicht vorgesehen; Tänze weichen ab; Klassen nur mit Genehmigung getrennt; Wettbewerbsart oder Turnierform im Regelwerk unbekannt; Fassung passt nicht zum Datum |
| Zulassung | | Startbuch nennt eine andere Klasse; Doppelstart; Aufstellung eines Teams; Paar vermutlich gleichzeitig auf zwei Flächen (ohne Zeitplan) |
| Wertungsgericht und Leitung | weniger als drei Wertungsrichter; weniger als vorgesehen bei DM, Deutschland-Cup und Rangliste; ungerade Zahl bei Formationen, sonst gerade Zahl; Genehmigung nach D 8.1.8 oder D 8.1.9 nicht bestätigt; unter der Mindestzahl der Turnierform bei WDSF (World Open, Super Grand Prix, Formation und sonst, wo die 8 nur aus der absoluten Wertung folgt: Hinweis); Vereinsregel D 8.3.3; Kennung doppelt; kein Turnierleiter, bei WDSF keine Chairperson; bei WDSF Chairperson zugleich Protokollführer (C.2.5) | mehr als vorgesehen; Vereine in ähnlicher Schreibweise, die zusammen gegen D 8.3.3 verstießen; kein Beisitzer; Turnierleiter zugleich Beisitzer; bei WDSF ein Wertungsrichter, der selbst tanzt (C.4.5) |
| Einsätze | Lizenz reicht nicht; an dem Tag nicht verfügbar; Wertungsrichter gleichzeitig bei zwei Turnieren; tanzt am selben Tag selbst; wertet und leitet zugleich | Leitung gleichzeitig bei zwei Turnieren; Überschneidung nur geschätzt; Lizenz nicht geklärt |
| Zeitplan | Pflichtpause, Reihenfolge, Endzeit der Kinder und Junioren, Teilung auf zwei Tage | empfohlene Pause; Paare in zwei Turnieren zugleich; Runden fehlen oder entfallen; Turnier nicht eingeplant oder an einem anderen Tag |
| Startgeld | | fehlt, während die meisten Turniere desselben Verbands eines haben; fehlt in einem gemeinsam getanzten Turnier, während ein anderes der Kombination eines hat; über der Obergrenze für „Unter 8“, Kinder, Junioren und Jugend (TSO C 14: 15 € je Turnier und 30 € je Tag, Ranglistenturnier 20 €, WDSF 60 €; ohne Nachmeldezuschlag) |

Die Regeln stehen in den Prüfungen, die es schon gab, und kommen aus der jeweiligen
Regeldatei: Prüfung vor dem Start (`starthindernisse`, `starthinweise` in `kern/ablauf.h`,
dieselben Sätze wie im Turnierfenster), Personalplanung, Regelprüfung des Zeitplans,
Startbuch, Aufstellung, Stand der Regelfassung. Neu sind nur Vergleiche der Eingaben
untereinander.

Damit kein Fehlalarm entsteht:

- Kennt das Regelwerk die Wettbewerbsart nicht, gilt ihr Name, wenn er Solo oder Team nennt, und
  der Befund ist nur ein Hinweis. Sonst steht da, dass nicht verglichen wurde.
  Sind alle Meldungen von der falschen Art, führt der Sprung zum Turnier, sonst zur Startliste.
- Gleiche Namen mit verschiedenen Nummern des Verbands sind zwei Personen. Eine einzelne
  Person nur am Namen zählt erst bei gleichem Verein.
- Eine geschätzte Überschneidung (ohne Zeitplan) zählt nur bei zwei verschiedenen Flächen;
  auf derselben Fläche wechseln sich Turniere oft ab.
- Ein mitgeführtes Turnier einer Kombination wird nur auf sein Datum geprüft, alles andere
  im führenden.
- Fehlen Meldungen, Wertungsrichter oder Leitung in den meisten Turnieren (mindestens drei),
  steht das einmal bei der Veranstaltung statt bei jedem Turnier. So bleiben Wochen vorher
  die übrigen Befunde sichtbar.
- Bei Breitensportwettbewerben gilt die TSO nicht (Anhang 8). Lizenz, Vereinsregel,
  selbst tanzende Wertungsrichter und gerade Zahl stehen dort nur als Hinweis, ohne Fundstelle.
- Was bei allen fehlt, etwa Startgeld oder Zeitplan, gilt als Absicht und steht unter
  „Nicht geprüft“.

## Nicht geprüft

- Alter der Starter: Geburtsdaten liegen nicht vor. Hinweise zur Startgruppe kommen allein
  aus dem Startbuch.
- Verwandtschaft im Wertungsgericht und Einsätze bei früheren Meisterschaften
  (`personalplanung.md`).
- Zwei Turniere mit gleicher Uhrzeit auf derselben Fläche, solange es keinen Zeitplan gibt.
- Länder der Wertungsrichter bei WDSF-Turnieren (C.3.6): Die Fassungen der Regeln
  widersprechen sich (`wdsf-regeln-abgleich.md`).
- Einsätze ohne Uhrzeit oder ohne Angabe zur Verfügbarkeit an diesem Tag; wie viele es
  sind, steht im Fenster.
- Der Titel. Heißt ein Turnier „Solo“ und ist als Paarturnier angelegt, fällt es auf,
  sobald Solisten gemeldet sind.

Offene Netzeingaben am Arbeitsplatz („Prüfliste“) sind etwas anderes, siehe
`architektur/mehrplatz.md`.

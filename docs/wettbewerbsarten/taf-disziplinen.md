# TAF: alle Disziplinen und die Regel-Engine

Stand: 2026-12-30. Gebaut, bis auf die gesperrten Disziplinen in Abschnitt 6. Abschnitt 4 beschreibt, was dafür neu war.

Quelle: TAF-Reglement 2027, Stand 27.08.2026 (Link und Leseweise in `taf-discofox.md`). Gelesen: B, D bis H, K, L.

Frage: Lassen sich alle Wettbewerbe des TAF über dieselbe Regel-Engine abbilden?

**Ergebnis:** ja, mit einigen neuen Bausteinen. Sie nutzen Kreuze, Plätze und Majorität und unterscheiden sich in Angaben, die in die Regeldatei gehören. Zwei Formen brauchten eigene Bausteine: Battles (vier Disziplinen) und Jack & Jill.

## 1. Was für alle gilt

- Auswertung nach Skating- und Majoritätssystem (L).
- Rundenarten einschließlich Hoffnungsrunde und Stichrunde (K).
- Disqualifikation (H.9, L.3.5), Startfolge (L.2.1), Pflicht-Stichrunde bei Gleichstand auf Platz 1 (L.3.3).
- Zahl der Wertungsrichter nach Turnierform (H.11), Leitung durch den Supervisor (J.1).
- Altersklassen nach Geburtsjahr (B.3). Ausnahme: Commercial Dance hat eigene (E.2.3).
- Rundenstärken: eine Tabelle für Ausrichtermusik, eine für eigene Musik (L.3.2 a und b).

## 2. Disziplinen nach Rechenweg

| Gruppe | Disziplinen | Rechenweg | Einordnung |
|---|---|---|---|
| A: Paartänze mit Slow und Quick | Discofox Paartanz (F.2), Salsa (F.7, F.8) | Kreuze, dann Plätze; Tänze wechseln je Runde | Daten, dazu „Tänze je Phase“ und Hoffnungsrunde |
| B: eine Darbietung, eigene Musik | Ballett, Contemporary, Jazz, Musical, Orientalisch, Show Dance, ShowOnly, Stepptanz (D), Street Dance Show (E.12), Discofox-Kür (F.2) und -Formationen (F.3), Latin Show (F.6), Rueda (F.9), Production (G.2) | Kreuze, dann Plätze; ein Vortrag | Daten, dazu der Schnitt nach L.3.2 b |
| C: Ausrichtermusik, mehrere Durchgänge je Runde | Improvisation (D.8), Commercial (E.2), DiscoDance (E.3), Disco Slow (E.4), HipHop (E.5), Jumpstyle (E.9), Popping (E.10), Shuffle (E.11), Bachata (F.1), Latin und Ballroom Solo-Style (F.5) | Kreuze, dann Plätze; eine Wertung je Runde | Daten, dazu „Durchgänge je Runde“ |
| D: Battles | Breaking (E.1), All Style (E.6), Pure HipHop (E.7), House (E.8) | Punkte und Buchstaben, Setzliste, K.-o.-Baum | eigener Baustein |
| E: Jack & Jill | Discofox Jack & Jill (F.4) | Leader und Follower getrennt gewertet, Partner gelost | eigener Baustein |

Gruppen und Formationen aus C tanzen meist auf eigene Musik und laufen dann wie B. Inclusive Dance (G.1) folgt der jeweiligen Disziplin. 

## 3. Was in die Regeldatei gehört

| Angabe | Beispiele |
|---|---|
| Starterart und Größe | Solo, Duo, Paar, Trio, Gruppe 3–7, Company 3–18, Formation 8–24, Production ab 25 (B.1); das Programm kennt Paar, Einzel und Team |
| Startklassen | C/B/A/S; New Star, Rising Star, Super Star; 1. und 2. Bundesliga; keine |
| Kriterien mit Höchstwert | T, C, I je 10 (häufigster Fall); T 20, C 10, I 10, S 20 (Show Dance, Latin Show); T 10, C 10, I 15, S 15 (Musical); C 10, I 10, S 20 (ShowOnly); zwei Dimensionen je 5–50 (Improvisation, Production) |
| Tänze je Rundenart | Discofox: Hoffnungsrunde nur Slow. Salsa: Vorrunde nur Quick, Hoffnungsrunde nur Slow, danach Slow und Quick (F.7.5) |
| Durchgänge je Runde | DiscoDance: 0:30 gemeinsam, 1:00 in Gruppen, 0:30 gemeinsam (E.3.8.4) |
| Gruppengröße auf der Fläche | bis 8 in der Vorrunde, 2 bis 3 im Semifinale, meist allein im Finale (E.5.6.4) |
| Rundenplan | Musical und ShowOnly: bis 6 direkt Finale, sonst Vorrunde und Finale mit 3 (D.6.7.4, D.10.7.4). Production: ab 4 Startern ebenso (G.2.7.2) |

## 4. Was neu gebaut wurde

1. **Schnitt bei eigener Musik (L.3.2 b).** Kreuzvorgabe und Zahl der Weitergekommenen folgen einer Tabelle mit Spielraum, und nur Starter mit Majorität kommen weiter. `kreuzmehrheit@1` prüft bei einem Vortrag die richtige Schwelle, kennt aber die Tabelle nicht. Nötig ist ein neuer Baustein mit Tabelle als Parameter. Für 9 bis 12 Starter nennt der Text keine Regel.
2. **Durchgänge je Runde.** Mehrere Auftritte, eine Wertung. Betrifft Startgruppen, Zeitplan, Aushang und Moderation, nicht die Rechnung.
3. **Kriterienpunkte erfassen.** Beim Discofox reichen Plätze. Bei Show Dance (Formationen Erwachsene) teilt die Punktsumme das Feld in 1. und 2. Bundesliga (D.9.2). Battles brauchen Punkte in der Vorrunde.
4. **Sichtung mit Aufteilung.** Aus einem Feld werden mehrere Turniere (K.2). Discofox und Latin Solo-Style: Einteilung durch die Wertungsrichter. Show Dance: nach Mindestpunktzahl und ohne Bekanntgabe der Punkte.
5. **Battles.**
   - Vorrunde: 1 bis 10 Punkte; bei All Style Solo je Stil, höchstens 40.
   - Buchstaben: A = 4, B = 3, C = 2, D = 1, X = 0,5. Die Summe ergibt die Setzliste.
   - Gleichstand: erst Zahl der Buchstaben, dann Punktsumme, dann Redance (E.1.6). Ohne ihn legt das Programm die K.-o.-Runde nur mit Begründung an, dann entscheidet das Los; die Begründung steht im Turnierbericht (seit 2026-12-31).
   - K.-o.-Baum mit 16 Startern (Solo, Duo) oder 4 Crews mit Battle um Platz 3.
   - Entscheidung: Mehrheit aller Wertungsrichter. Enthaltungen sind einmal erlaubt, dann folgt ein weiterer Durchgang mit Pflicht zur Entscheidung.
   - Setzliste und Paarungen stehen in den gewöhnlichen Listen, auf Saalmonitor und Webseite als Gruppen zu zweit. Ein gezeichneter Baum fehlt.
6. **Jack & Jill.** Einzelne Meldungen als Leader oder Follower, Partnerauslosung je Tanz, zwei getrennte Ergebnisse. Im Finale tanzt jeder mit jedem. Ist eine Seite in der Unterzahl, tanzt sie mehrfach, gewertet wird nur der erste Durchgang.

## 5. Annahmen

TAF-A1 bis A19 stehen in `taf-discofox.md`. „IDO“ meint das IDO Rule Book 2024 und das Official's Book (Links dort).

| Nr. | Annahme | Grundlage |
|---|---|---|
| TAF-A20 | Bei eigener Musik folgt auf 9 bis 12 Starter in der Runde ein Semifinale. | L.3.2 b regelt nur 7–8 (direkt Finale) und ab 13; auch die IDO lässt die Lücke |
| TAF-A21 | Eine Präsentationsrunde ist ein Durchgang der Vorrunde ohne eigene Wertung. Das gilt auch für die Übersichtsrunde, in der alle tanzen und weiterkommen. | K.1, K.3 |
| TAF-A23 | Die Improvisationsrunde im Orientalischen Tanz ist ein Durchgang der Vorrunde. Bis 14 Starter gibt es keine Vorrunde, dann entfällt sie. | D.7.5 |
| TAF-A24 | Tribal Style: Kriterien je höchstens 10 Punkte. | D.7 nennt keine Höchstwerte |
| TAF-A25 | Ballett Repertoire: Der Zeitplan rechnet mit 5 Minuten. | D.2.4: „Keine zeitliche Begrenzung“ |
| TAF-A26 | Solo-Style: Jeder Tanz ist ein eigenes Turnier mit eigenem Ergebnis. „Ballroom“ sind die fünf Standardtänze. | F.5 |
| TAF-A27 | Lady Style läuft wie Salsa Solo. | F.7 |
| TAF-A28 | Inclusive Dance läuft wie ein Vortrag mit Technik, Choreografie und Image. | G.1 verweist auf die jeweilige Disziplin |
| TAF-A30 | Sichtung: Es gilt die höchste Klasse, für die mehr als die Hälfte der Wertungsrichter ist. Wer eine höhere nennt, stimmt damit auch für die niedrigere. | K.2 und F.2.8.10 nennen keine Rechnung |
| TAF-A31 | Sichtung Bundesliga: 50 % der möglichen Punkte ergeben die 1. Bundesliga (bei fünf Wertungsrichtern 150 von 300). | D.9.2, D.9.7.8 |
| TAF-A32 | Wer in derselben K.-o.-Runde ausscheidet, wird nach der Setzliste gereiht. | keine Regel |
| TAF-A33 | In die K.-o.-Runden kommen 16 ab 16 Startern, 8 ab 10, darunter 4. Die Turnierleitung kann eine andere Zahl wählen. Zwei Starter tanzen gleich das Finale. | E.1.7.4: „Die besten 16 kommen in die Setzliste“; die Grenze 10 aus IDO, Breaking (dort 16 erst ab 18) |
| TAF-A34 | Jeder Wertungsrichter vergibt A, B, C und D je viermal bei 16, je zweimal bei 8, je einmal bei 4 und bei Crews. X ist zusätzlich möglich. Eine Abweichung ist ein Hinweis, keine Sperre. | IDO, Breaking |
| TAF-A35 | „Zahl der Buchstaben“ zählt A bis D, nicht X. | IDO: „C und D ist besser als B“ |
| TAF-A36 | Die Paarungen bei 8 und 4 folgen der Form des 16er-Baums: 1–8, 5–4, 3–6, 7–2 und 1–4, 3–2. | Schaubild in E.1; die IDO-Tabelle für 8 ist anders beschriftet |
| TAF-A37 | Bei Solo und Duo tanzen die Verlierer der Halbfinals um Platz 3. | Schaubild in E.1 |
| TAF-A38 | Fehlt ein Gegner, kommt der andere kampflos weiter. | keine Regel |
| TAF-A39 | Jack & Jill: Leader und Follower sind zwei Turniere. Je Tanz lost das Programm neue Partner. Wer in einer früheren Runde schon zusammen getanzt hat, wird in Zwischenrunden gemieden, soweit das Feld es hergibt; eine Wiederholung sperrt nichts. Tanzt jemand mehrfach, zählt der erste Durchgang. | F.4 („bei Vor- und Zwischenrunden pro Tanz ein anderer Partner“) sagt nicht, ob das über Runden hinweg gilt |
| TAF-A40 | Jack & Jill, Finale: Jeder tanzt mit jedem, die Wertungsrichter vergeben danach einen Platz je Person und Tanz. In beiden Finals sollten gleich viele stehen; das Programm erzwingt es nicht. | F.4 nennt keine Rechnung. IDO, Book 3, 3.15.2: gleich viele von beiden Seiten |
| TAF-A41 | Klassen und Altersklassen, die nur im Turnierkalender stehen, gibt man auf der Turnierseite über „Andere …“ ein. | B.3, D bis F |
| TAF-A42 | Musical, ShowOnly und Production haben ein Finale mit drei Startern. Fehlt dort jemandem die Majorität, steht nur ein Hinweis an der Auswahl. | L.3.2 b verlangt die Majorität, D.6.7.4, D.10.7.4 und G.2.7.2 nennen fest drei |
| TAF-A43 | Jack & Jill: In jeder Runde werden Slow und Quick getanzt, weiter geht es nach der Tabelle für Ausrichtermusik. | F.4.5 nennt zwei Tänze nur fürs Finale; der Verweis auf die S-Klasse (F.3.8) kann auch heißen: Hoffnungsrunde nur Slow, Zwischenrunden im Wechsel (F.2.5); nach L.3.2 gibt der Supervisor die Zahl vor, das bleibt möglich |
| TAF-A44 | Bachata: Der gewertete Durchgang dauert 1:00. | F.1.7.4: „Eine weitere Minute“; F.1.4 nennt für Vorrunden 1:30 |
| TAF-A45 | Discofox-Formation und Jack & Jill: bei der DM 5 oder 7 Wertungsrichter, vorbelegt 5. | F.2.7.1 nennt 7 für Discofox-Paare |
| TAF-A46 | Formationen der Mini Kids tanzen so lange wie die übrigen Formationen; nur „Kinderformation“ ist kürzer. Im Orientalischen Tanz gilt das auch für Gruppen und Formationen der Kinder (2:15 bis 3:00); nur Solo und Duo der Mini Kids und Kinder enden bei 2:15. | D.2 bis D.12; D.7.4 nennt „Mini Kids und Kinder“ mit höchstens 2:15, ohne die Größe zu nennen |
| TAF-A47 | Haben bei eigener Musik mehr Starter eine Majorität, als die Tabelle zulässt, entscheidet die Kreuzsumme. Der Redance, getanzt oder auf dem Papier, kommt erst bei Gleichstand am Schnitt. | L.3.2 b verlangt einen „Paper-Redance“, ohne zu sagen, wer teilnimmt |
| TAF-A48 | Redance in der Setzliste eines Battles: Die Wertungsrichter vergeben Plätze, gerechnet nach Skating. | E.1.6 nennt Punkte wie in der Vorrunde und danach Buchstaben; beides führt zu einer Reihenfolge |
| TAF-A49 | Nachrücken: Zieht in einem Battle jemand zurück, rückt niemand nach, es gilt TAF-A38. In den übrigen Disziplinen bietet das Programm es an, vorgewählt ist es nicht. | F.2.8.13.2 kennt Nachrücker nur bei der Qualifikation |
| TAF-A50 | Fällt in einem Battle ein Halbfinale ganz aus, tanzen Sieger und Verlierer des anderen allein im „Battle um Platz 1“ und im „Battle um Platz 3“. Der Sieger wird Erster, der Verlierer Zweiter; dahinter steht niemand mehr. | keine Regel, folgt aus TAF-A38 |
| TAF-A51 | Haben bei eigener Musik mehr Starter eine Majorität, als verlangt sind, aber nicht mehr, als die Tabelle zulässt, kommen alle mit Majorität weiter (20 Starter, 14 mit Majorität: 14 statt 12). Weniger zu nehmen, entscheidet die Turnierleitung mit Begründung. | L.3.2: „Bei Kreuzwertungen qualifizieren sich diejenigen Teilnehmer für die nächste Runde, die die Majorität der Kreuze auf sich vereinen“ |

## 6. Was nicht geht

Gesperrt: Acrobatic Dance (das Reglement verweist auf die IDO), Folklore/Nationale Tänze und Song & Dance (Verweis auf den DWC), Rueda de Casino (weder Bewertung noch Runden genannt). Sie stehen in der Regeldatei mit Status „offen“, ein Turnier lässt sich nicht beginnen. K-Pop steht nur in der Liste A.2 und fehlt deshalb ganz.

Grenzen, die beim Einsatz wichtig sind:

- Punkte und Buchstaben der Battle-Vorrunde sowie Klassen der Sichtung gehen nur auf Papier und werden von Hand erfasst. Das Wertungsrichter-Tablet zeigt dafür einen Hinweis.
- Das Ergebnis einer Sichtung überträgt die Turnierleitung selbst in die Turniere der Klassen und ins Startbuch.
- Punkte und Plätze der Sichtung im Show Dance werden nicht öffentlich bekannt gegeben (D.9.2). Die Webseite zeigt nach dem Abschluss nur die Klassen, je Klasse nach Startnummer. Andere Ausgaben sperrt das Programm nicht: Die Turnierleitung gibt dieses Ergebnis nicht für den Saalmonitor frei.
- Die deutsche Rangliste rechnet über mehrere Turniere (B.12) und gehört nicht in dieses Programm. Deshalb prüft es auch nicht, ob in einem direkten Finale 50 % der möglichen Punkte erreicht sind (D.2.7.8, D.9.7.8).
- DiscoDance: Rising Stars auf den vorderen Plätzen steigen beim Deutschland Cup und bei der DM noch am selben Tag zu den Super Stars auf; wer dort nicht antritt, scheidet aus allen Turnieren des Tages aus (E.3.8.6). Die Turnierleitung meldet sie selbst nach und plant die Super Stars später ein. Bei der DM gibt es keine New-Star-Turniere, das Programm weist nicht darauf hin.
- Probe-Wertungsrichter (H.2) führt das Programm nicht. Ihre Bögen bleiben auf Papier.
- Verwarnungen (H.9) vermerkt die Turnierleitung unter „Sonderfall …“. Die Disqualifikation beim zweiten Verstoß spricht sie selbst aus.
- Nicht geprüft werden Alter, Mehrfachstarts und Altersabstand (B.3), die Bindung an eine Liga (C.4) und die Pflicht neuer Paare zur Sichtung (F.2.8.7).
- Das Tempo ist eine Angabe für Zeitplan und Moderation, keine Prüfung.

## 7. Aufstieg

Startbuch mit Punkten gibt es nur beim Discofox (F.2.8). Andere Disziplinen steigen nach Platz auf, etwa DiscoDance (E.3.8.6), oder TAF gibt den Aufstieg am Saisonende bekannt, etwa Salsa (F.7.7.11). Beides rechnet das Programm nicht aus. Das Startbuch hängt an der Disziplin, nicht am Verband.

## 8. Zulassung des Programms

L.1 schreibt für TAF-Turniere das Programm TopTurnier vor, über Ausnahmen entscheidet die TAF. Die Frage an die TAF steht in `../offene-punkte.md`.

## 9. Prüfung

`tst_tafarten` tanzt jede Disziplin mit 1 bis 110 Startern vom Anlegen bis zum Gesamtergebnis durch. Battles, Sichtung und Partnerlosung werden dort mit von Hand gerechneten Werten geprüft.

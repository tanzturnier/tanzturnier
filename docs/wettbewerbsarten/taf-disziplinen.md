# TAF: alle Disziplinen und die Regel-Engine

Stand: 2026-12-29. Analyse, nichts davon ist gebaut.

Quelle: TAF-Reglement 2027, Stand 27.08.2026 (Link und Leseweise in `taf-discofox.md`). Gelesen: B, D bis H, K, L.

Frage: Lassen sich alle Wettbewerbe des TAF über dieselbe Regel-Engine abbilden?

**Ergebnis:** Für die meisten Disziplinen ja. Sie nutzen Kreuze, Plätze und Majorität und unterscheiden sich in Angaben, die in die Regeldatei gehören. Zwei Formen brauchen eigene Bausteine: Battles (vier Disziplinen) und Jack & Jill.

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

Gruppen und Formationen aus C tanzen meist auf eigene Musik und laufen dann wie B. Inclusive Dance (G.1) folgt der jeweiligen Disziplin. Für Acrobatic Dance, Folklore und Song & Dance wurden keine Ablaufregeln gefunden; K-Pop steht nur in der Liste A.2.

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

## 4. Was neu gebaut werden muss

1. **Schnitt bei eigener Musik (L.3.2 b).** Kreuzvorgabe und Zahl der Weitergekommenen folgen einer Tabelle mit Spielraum, und nur Starter mit Majorität kommen weiter. `kreuzmehrheit@1` prüft bei einem Vortrag die richtige Schwelle, kennt aber die Tabelle nicht. Nötig ist ein neuer Baustein mit Tabelle als Parameter. Für 9 bis 12 Starter nennt der Text keine Regel.
2. **Durchgänge je Runde.** Mehrere Auftritte, eine Wertung. Betrifft Startgruppen, Zeitplan, Aushang und Moderation, nicht die Rechnung.
3. **Kriterienpunkte erfassen.** Beim Discofox reichen Plätze. Bei Show Dance (Formationen Erwachsene) teilt die Punktsumme das Feld in 1. und 2. Bundesliga (D.9.2). Ohne Semifinale gibt es im Ballett und Show Dance Ranglistenpunkte nur ab 50 % der möglichen Punkte (D.2.7.8, D.9.7.8). Battles brauchen Punkte in der Vorrunde.
4. **Sichtung mit Aufteilung.** Aus einem Feld werden mehrere Turniere (K.2). Discofox und Latin Solo-Style: Einteilung durch die Wertungsrichter. Show Dance: nach Mindestpunktzahl und ohne Bekanntgabe der Punkte.
5. **Battles.**
   - Vorrunde: 1 bis 10 Punkte; bei All Style Solo je Stil, höchstens 40.
   - Buchstaben: A = 4, B = 3, C = 2, D = 1, X = 0,5. Die Summe ergibt die Setzliste.
   - Gleichstand: erst Zahl der Buchstaben, dann Punktsumme, dann Redance (E.1.6).
   - K.-o.-Baum mit 16 Startern (Solo, Duo) oder 4 Crews mit Battle um Platz 3.
   - Entscheidung: Mehrheit aller Wertungsrichter. Enthaltungen sind einmal erlaubt, dann folgt ein weiterer Durchgang mit Pflicht zur Entscheidung.
   - Dazu Erfassung, Tablet, Baum auf Monitor und Ausdruck.
6. **Jack & Jill.** Einzelne Meldungen als Leader oder Follower, Partnerauslosung je Tanz, zwei getrennte Ergebnisse. Im Finale tanzt jeder mit jedem. Ist eine Seite in der Unterzahl, tanzt sie mehrfach, gewertet wird nur der erste Durchgang.

## 5. Offene Punkte, vor dem jeweiligen Bau zu klären

- Battles: Welche Setzplätze treffen aufeinander? Wer bekommt welche Plätze unter den Verlierern einer Runde? Gibt es bei Solo und Duo ein Battle um Platz 3? Wie viele Buchstaben vergibt jeder Wertungsrichter?
- Orientalischer Tanz: Die Improvisationsrunde fließt in die Wertung der Vorrunde ein (D.7.5), H.7 verbietet die Übernahme von Ergebnissen. Wie wird das gerechnet?
- Latin Solo-Style: Starter wählen ihre Tänze frei. Annahme: Jeder Tanz ist ein eigenes Turnier mit eigenem Ergebnis.
- Jack & Jill: Wie werden die Durchgänge im Finale zu einem Platz je Person?
- Klassen und Altersklassen vieler Disziplinen stehen im Turnierkalender statt im Reglement. Sie müssen deshalb beim Anlegen frei eingebbar bleiben.

## 6. Aufstieg und Ranglisten

- Startbuch mit Punkten gibt es nur beim Discofox vollständig (F.2.8). Andere Disziplinen steigen nach Platz auf, etwa DiscoDance (E.3.8.6), oder TAF gibt den Aufstieg am Saisonende bekannt, etwa Salsa (F.7.7.11).
- Die deutsche Rangliste rechnet über mehrere Turniere (B.12). Sie gehört nicht in dieses Programm.

## 7. Reihenfolge

| Stufe | Inhalt | Ergebnis |
|---|---|---|
| 1 | Discofox nach dem Plan in `taf-discofox.md` | erstes vollständiges TAF-Turnier; Unterbau für alle |
| 2 | Salsa, danach Gruppe B und C mit den Punkten 1 und 2 aus Abschnitt 4 | die meisten Disziplinen |
| 3 | Kriterienpunkte und Sichtung (Punkte 3 und 4) | Bundesliga-Einteilung, Mindestpunktzahl |
| 4 | Battles | Breaking, All Style, Pure HipHop, House |
| 5 | Jack & Jill | Discofox Jack & Jill |

Damit Stufe 1 nicht umgebaut werden muss, gilt schon dort:

- Die Disziplin ist ein eigenes Merkmal des Turniers. Keine Abfrage setzt „TAF“ mit „Discofox“ gleich.
- Kriterien, Tänze je Phase, Dauer, Rundenstärken und Klassen stehen in der Regeldatei.
- Die Hoffnungsrunde wird je Disziplin eingeschaltet; Salsa braucht sie ebenfalls.
- Das Startbuch hängt an der Disziplin, nicht am Verband.
- Eine Disziplin erscheint erst in der Auswahl, wenn sie vollständig durchgespielt und geprüft ist.

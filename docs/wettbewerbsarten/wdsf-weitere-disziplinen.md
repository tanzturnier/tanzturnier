# WDSF: ShowDance, Team Match, Professional Division und weitere Disziplinen

Stand: 2026-12-29, Regeldatei `regelwerk/wdsf-2027.json` Revision 10. Quelle: WDSF Competition Rules 2027 und die Zusatzregeln je Disziplin (Liste in `docs/wdsf-wettbewerbsarten-pruefung-2027.md`, Abschnitt Quellen). Belege im Code: `tst_wdsfarten`, `tst_wdsf`, Beispielrechnungen in der Regeldatei.

## Was gebaut ist

| Wettbewerbsart | Rundenfolge | Wertung | Belegt | Annahme |
|---|---|---|---|---|
| ShowDance (Standard, Latein), auch PD | bis 7 Finale; 8–11 Halbfinale, Finale 6; 12–15 erste Runde, 10, 6; ab 16 erste Runde, 12, 6 (H.17) | absolut, jedes Paar einzeln, vier Kriterien je Wertungsrichter, CP × 1,5 (H.16) | Runden, Kriterien, Faktor, 10 oder 12 Wertungsrichter, 30 Minuten zwischen allen Runden (H.17.5) | V1 |
| Team Match | ein Durchgang, 5 bis 8 Paare je Mannschaft | offene Noten 1 bis 3 in halben Schritten, kleinste Summe gewinnt (G.2) | Noten, Summe, Paar gegen Paar | V2 |
| Caribbean Einzeltanz (Salsa on 1, on 2, Bachata, Merengue), Shine | bis 6 Finale, dann Halbfinale, Viertelfinale … (Regel 15) | Kreuze, Finale einzeln mit absoluter Wertung (Regel 16) | Verfahren, vier Kriterien | V1 |
| Caribbean Dances | wie oben | Kreuze und Plätze über vier Tänze | Verfahren | – |
| Caribbean Show Dance, Rueda de Casino | wie oben | absolut in allen Runden, jeder Vortrag einzeln | Verfahren, Kriterien | V1 |
| Stage (Jazz, Contemporary, Tap), Stage Show Dance | bis 8 Finale, bis 16 Halbfinale, bis 32 Viertelfinale, darüber erste Runde (L.7) | absolut mit drei Kriterien, Show Dance mit vier; Kreuze und Plätze wählbar über die Turnierform | Runden, Kriterien | V1, V3 |
| Hip Hop Choreography | wie Stage | absolut mit fünf Kriterien; Kreuze und Plätze wählbar | Runden, Kriterien | V1, V3 |
| Folklore (Belly Dance, Flamenco), Street (Street Dance Show, Techno-Teams) | jede Runde halbiert das Feld, Finale höchstens 8 (K.4, N.4); ob 6, 7 oder 8, legt der Veranstalter fest | Kreuze und Plätze, einzeln | Halbierung, Finalgröße | V4 |
| Electric Boogie, Techno (Solo, Duo) | wie oben | Kreuze und Plätze, in Heats mit höchstens 6 (N.16.3.1, N.20.2.1.2) | Heats | V4, V8 |
| Disco Dance, Acrobatic Disco Dance, Disco Slow | Solo, Duo wie Stage (O.7.1); Teams bis 6 Finale, bis 12 Halbfinale, darüber Viertelfinale (O.7.2) | Vorrunden mit Kreuzen, Finale absolut mit drei Kriterien oder Kreuze und Plätze (O.14) | Runden, Kriterien, Heatgrößen | V1, V3, V8, V9 |
| Smooth | wie Paare | wie Paare, Tänze nach Teil M | Tänze | V5 |
| Professional Division | wie die Paare derselben Turnierform | wie die Paare; Skating als Vorgabe, absolute Wertung wählbar | Turnierformen, Altersgruppen | V6 |

Solo, Duo, Trio und Teams sind je Disziplin eigene Wettbewerbsarten („Stage Duo“, „Caribbean Shine Solo weiblich“). Die Disziplin steht in der Turnierart.

Mit „offen“ geführt und deshalb nicht startbar: **Breaking**, **Hip Hop Freestyle** (beide Battles mit Gruppen und K.-o.-Runden), **Flamenco Duo** (Pflichttanz und Free Dance zählen zusammen, K.17.1.10) und **Flamenco Solo Triple Dance** (drei Tänze, K.17.1.6). Bei Flamenco nennt die Regel keine Rechnung. Das Programm nennt den Grund, statt mit einem Paarablauf zu beginnen.

## Annahmen

- **V1 Rechnung der absoluten Wertung.** Die Regeln nennen Kriterien, Skala und bei ShowDance den Faktor, aber keine Rechnung. Gerechnet wird nach `ajs-3` mit einer Gruppe: Median je Kriterium, Fenster, Mittel, Summe. Werte ab 1,00 in Viertelschritten. Die Toleranz legt die Chairperson fest. Der Faktor 1,5 wird nach dem Mitteln angewandt. Für ShowDance nennt das Chairperson-Handbuch (4.2, 4.3) bei WM und KM 1,2 und im Finale 1,0. Ein Gleichstand im Finale bleibt geteilt; die Stage Rules (L.16.8) verweisen auf die Wertungstabelle, ohne die Rechnung zu nennen. Hip Hop kennt den Wert 0 für „nicht angetreten“ oder disqualifiziert, er wird als Ausfall geführt.
- **V2 Team Match.** Jeder Auftritt eines Paares ist im Programm ein „Tanz“ („Samba, Paar 3“). Bei gleicher Summe bleibt der Platz geteilt. Die Regel erlaubt mehr als acht Paare je Mannschaft, hinterlegt sind 5 bis 8. Vier Paare gibt es als Turnierart „Standard“ und „Latein“.
- **V3 Vorrunde ab 65 Startern.** L.7 und O.7.1 beschreiben nur eine erste Runde über dem Viertelfinale. Darüber hinaus wird eine Vorrunde vorgeschaltet.
- **V4 Folklore und Street.** Teil K und N nennen kein Wertungsverfahren.
- **V5 Smooth.** Teil M regelt nur Musik und Figuren. Rundenfolge und Wertung wie bei Paaren.
- **V6 PD.** Welche Turnierform mit welcher Zahl von Wertungsrichtern absolut gewertet wird, entscheidet nach den PD-Regeln die WDSF im Einzelfall. Die Vorgaben sind änderbar.
- **V8 Runden aus drei Teilen.** Electric Boogie, Techno und Disco beginnen und beenden jede Runde mit allen zusammen. Der Zeitplan rechnet nur die Heats dazwischen, die Zeit dafür ist als Zuschlag einzutragen.
- **V9 Disco.** Teil O verlangt absolute Wertung oder Skating nur für das Finale; Kreuze in den Vorrunden sind angenommen. Ab 25 Teams kommt eine erste Runde dazu. Die Zahl der Wertungsrichter nennt der Text nicht.
- **V10 Zusammengelegte Altersgruppen.** „Juvenile I/II“ und „Junior I/II“ sind bei Solo und Synchro Duo (E.2.1) und Caribbean (1.31) wählbar, „Junior I/II“ auch bei Stage Solo, Duo und Trio (L.5.6) und Disco Solo und Duo (O.5.5). Stage und Disco nennen das nur für WDSF Open; das prüft das Programm nicht. Getanzt werden alle Tänze: Die Beschränkung auf drei Tänze steht nur für Juvenile I. Synchro Trio und Teams bleiben bei Senior I bis IV (Synchro Rules 6.2).
- **V7 Vier Tänze.** Über 60 Paare darf bis vor der 48er-Runde ein Tanz ausfallen (E.8.1.1). Vorgabe sind alle fünf (Entscheidung des Nutzers 2026-12-30); vier legt die Chairperson unter „Tanz weglassen …“ fest. Welcher Tanz ausfällt, sagt die Regel nicht: Vorbelegt ist der letzte, danach je Runde der davor.

## Paare: Ergänzungen in Revision 10

- **Altersgruppen** nach E.2.1 vollständig, dazu PD Adult und PD Master Class I bis III.
- **Turnierformen** Open World Championship, Open Continental Championship, Open Rising Stars und die Formen der PD. Runden, Pausen und Vorgaben folgen der Grundform (`wdsfGrundform` in `src/kern/rundenablauf.cpp`), auch bei der PD Master Class (PD-E.3.5).
- **Pausen:** 20 Minuten, vor dem Finale der Weltmeisterschaften, Kontinentalmeisterschaften und Grand Slams 30 (E.9.1), ebenso bei PD-Meisterschaften und PD Super Grand Prix (PD-E.7.1) und den Titelturnieren Caribbean (1.77). ShowDance: 30 Minuten zwischen allen Runden (H.17.5). Zeitplan und laufende Veranstaltung rechnen gleich (`pausenvorgabe`).
- **Heats** (B.3.5, E.8.1.4): Der Vorschlag richtet sich nach Fläche, Turnierform und Rundengröße, das Halbfinale hat zwei Heats. Beim WDSF Open ist ein Heat ab 250 m² erlaubt. Für Caribbean-Titelturniere (Regel 1.71.3), Electric Boogie, Techno und Disco stehen eigene Einträge in `regeln.runden.heats`. Ohne Maße der Fläche rechnet das Programm wie bisher mit acht Paaren je Heat. Eine Zahl am Turnier oder am Programmpunkt geht vor. Weicht die Auslosung ab, steht ein Hinweis davor, keine Sperre.
- **Losart** (E.8.1.5): Runden ab 97 Paaren bekommen eine Auslosung für alle Tänze, ausgenommen Meisterschaften, Cups und Grand Slams (C.2.8.2). Eine Wahl am Turnier geht vor.
- **Solotänze der Grand Slams** (Liste 2026) je Ort im Dialog „Solotänze …“. Passt der Ort der Veranstaltung, ist er vorgewählt.

## Fremde Disziplinen

`regeln.schalter.nurGefuehrteArten` sperrt den Start, wenn das Regelwerk die Wettbewerbsart oder Turnierart nicht führt. Laufende Turniere sind nicht betroffen. Die Fassungen des DTV und WDSF 2026 haben den Schalter nicht.

## Nicht gebaut

- Stellprobe, Musikpanne, Name der Show und Invigilator bei ShowDance (H.11 bis H.19) sind nur Text der Regel, keine Schritte im Programm.
- Hochladen der Ergebnisse zur WDSF für diese Arten. Die Tanznamen der API sind nicht bekannt; das Programm nennt das als Hindernis.
- Teacher & Student (PD), dafür liegt kein Regeltext vor.
- Freilose nach der Weltrangliste.

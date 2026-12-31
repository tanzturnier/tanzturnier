# Prüfung WDSF-Wettbewerbsarten und Rundenabläufe – 2026-12-29

Auftrag: Sind alle Wettbewerbsarten der WDSF in den Rundenabläufen abgebildet, und sind sie richtig abgebildet? Geprüft gegen die WDSF Competition Rules mit Stand 1. Januar 2027 und die Zusatzregeln, Regeldatei `regelwerk/wdsf-2027.json` Revision 9. Prüfer: `pruefer-wdsf-regelwerk`.

**Urteil:** Paare, Ten Dance, Solo, Synchro, Choreographic und Formation sind da, ihre Rundenfolgen stimmen. ShowDance, Team Match, die Professional Division und die Disziplinen außerhalb von Standard und Latein fehlen. Ein importiertes ShowDance-Titelturnier läuft mit falschem Ablauf an, ohne dass das Programm es ablehnt.

## Umsetzung am 2026-12-29

**Das Urteil oben und die Befunde unten beschreiben den Stand vor der Umsetzung.** Mit Revision 10 der Regeldatei gilt:

| Befund | Stand |
|---|---|
| W1 | behoben: ShowDance ist eine eigene Art nach Teil H; Disziplinen, die das Regelwerk nicht führt, beginnen nicht mehr |
| W2 | behoben: Team Match mit Notensumme |
| W3 | behoben: Turnierformen und Altersgruppen der PD, im Import getrennt von den Amateuren |
| W4 | behoben: alle Altersgruppen nach E.2.1. Solo und Synchro Duo seit 2026-12-31 ebenso, auch Senior V (I.6.1 und Synchro Rules 6.1 verweisen auf E.2) |
| W5 | behoben: Open-WM, Open-KM, Rising Stars |
| W6 | behoben: Synchro und Choreographic werden zugeordnet; nicht gegen die echte API erprobt |
| W7 | behoben: Halbfinale in zwei Heats, Heatgröße nach B.3.5 |
| W8 | entschieden 2026-12-30: fünf Tänze als Vorgabe, vier nur nach Entscheidung der Chairperson |
| W9 | behoben: eine Auslosung für alle Tänze ab 97 Paaren, außer bei Meisterschaften und Cups |
| W10 | Solotänze je Ort hinterlegt; das Duell-Finale ist seit Revision 11 wählbar |
| Caribbean, Stage, Hip Hop Choreography, Folklore, Street, Disco, Smooth | gebaut, teils mit Annahmen |
| Breaking, Hip Hop Freestyle, Flamenco Duo, Flamenco Solo Triple Dance | nicht gebaut, als offen eingetragen und gesperrt |

Der Text zu Disco („Operating Policy on Rules for Disco DanceSport Disciplines“) lag bei der Prüfung nicht vor und wurde für die Umsetzung über die Regelseite der WDSF nachgeholt.

Annahmen und Grenzen: `docs/wettbewerbsarten/wdsf-weitere-disziplinen.md`.

## Abdeckung

| Wettbewerbsart | Regel | Stand | Bei Import aus der WDSF-API |
|---|---|---|---|
| Paare Standard, Latein | E.4, E.8 | vorhanden, Altersgruppen unvollständig (W4) | richtig |
| Ten Dance | E.8.1.1, E.8.1.2 | vorhanden | richtig |
| Solo weiblich, männlich | Teil I / Solo Rules | vorhanden | richtig, wenn der Name „Female“ oder „Male“ enthält |
| Synchro Duo, Trio, Teams | Synchro Rules | vorhanden | nicht zugeordnet (W6) |
| Choreographic Teams | Rule Q | vorhanden | nicht zugeordnet (W6) |
| Formation | Teil F | vorhanden | richtig |
| ShowDance Standard, Latein | Teil H | **fehlt** | wird Paarturnier mit einem Tanz (W1) |
| Team Match | Teil G | **fehlt** | keine Zuordnung |
| Professional Division | PD Supplementary Rules (ab 1.1.2025) | **fehlt** | Zusatz „PD“ fällt weg, läuft wie Amateure (W3) |
| Caribbean (Salsa, Bachata, …) | Caribbean Rules 2025, 1.71 | **fehlt** | Hinweis; ab 7 Startern kein Ablauf |
| Stage, Hip-Hop Choreography | Operating Policies | **fehlt** | wie Caribbean |
| Hip-Hop Freestyle, Breaking (Battles, K.-o., Gruppen) | Operating Policy, BRRM | **fehlt** | wie Caribbean |
| Folkloric, Urban, Disco | K, N, O | **fehlt** | wie Caribbean |
| Smooth | M (nur Musik und Syllabus) | **fehlt**, kein Ablauf im Regeltext | wie Caribbean |

Caribbean, Hip-Hop und Disco wurden als Beispiele durchgerechnet; die übrigen Zeilen „wie Caribbean“ folgen aus demselben Codeweg.

## Befunde

### W1 ShowDance-WM und -KM laufen mit falschem Verfahren an – blockiert, neu

Der Import legt ShowDance als „Einzel“ mit einem Tanz an (`src/wdsf/wdsfimport.cpp:121`). Bei WM und KM der Adults greift dann AJS 24 für Paare. Nachgerechnet:

| | Regel (H.11, H.16, H.17) | Programm |
|---|---|---|
| 13 Paare | erste Runde → 10 → 6 | keine Vorschau, Ziel nach der ersten Runde 6: Das Halbfinale entfällt |
| 16 bis 24 Paare | → 12 → 6 | erste Runde wird angelegt, keine Vorschau |
| Vortrag | jedes Paar allein, Reihenfolge je Runde gelost | alle Paare gleichzeitig |
| Kriterien | alle vier in jeder Runde, CP × 1,5 | AJS 24, im Viertelfinale ein Kriterium, CP nicht erhöht |

Ab 25 Paaren und beim International Invitational meldet das Programm richtig, dass die Rundenfolge nicht umgesetzt ist. Der Importhinweis bittet zwar, Runden und Verfahren selbst festzulegen, ein passendes ShowDance-Verfahren gibt es aber nicht. Bis ShowDance gebaut ist, sollte das Programm auch bei WM und KM ablehnen. Der Testentwurf `tests/daten/regelwerke/schema2/showdance-wdsf.json` ist ein Anfang. Offen in den Regeln: Toleranz, Rundung, Gleichstand.

### W2 Team Match fehlt – stört, neu

Teil G: mindestens vier Paare je Mannschaft, offene Wertung mit 1 / 1,5 / 2 / 2,5 / 3, Summe entscheidet, mindestens drei Wertungsrichter (C.3.3). Es gibt weder Wettbewerbsart noch Verfahren und keinen Eintrag unter `nichtUmgesetzt`.

### W3 Professional Division fehlt, die Quelle liegt inzwischen vor – stört, bekannt mit neuer Erkenntnis

`docs/wettbewerbsarten/wdsf-showdance-pd.md` führt die Quelle als fehlend. Die PD Supplementary Competition Rules sind veröffentlicht und nennen eigene Turnierformen (World Super Grand Prix, Open World Cup Master Class I bis III, Open Master Class, Open Rising Stars), eigene Altersgruppen (PD Adult, Master Class I ab 35/30, II ab 45/40, III ab 55/50) und eigene Vorgaben für Wertungsrichter und AJS. Der Import streicht „PD“ (`wdsfimport.cpp:66`); aus „PD LATIN“ mit „WORLD CHAMPIONSHIP“ wird die WDSF WM der Amateure.

### W4 Altersgruppen der Paare unvollständig – stört, neu

Bei „Einzel“ stehen nur Adult, Youth, Junior II und Senior I. Nach E.2.1 fehlen Juvenile I und II, Junior I, Under 21, Senior II bis V und die kombinierten Gruppen Juvenile I/II und Junior I/II. Die Auswahl erlaubt keine freie Eingabe (`src/app/seiten.cpp:1570`): Ein Turnier Senior II lässt sich nur per Import anlegen und trägt dann den Zusatz „nicht im Regelwerk“. Die Rundenfolge selbst stimmt für diese Gruppen. Solo und Synchro fehlt Senior V; ob die Zusatzregeln diese Gruppe dort vorsehen, ist zu klären.

### W5 Turnierformen fehlen, Open-WM wird falsch zugeordnet – stört, neu

Es fehlen Open World Championship und Open Continental Championship (E.4.2, unter anderem Senior I bis IV) und Rising Stars (E.4.9 c). Der Import macht aus „OPEN WORLD CHAMPIONSHIP“ und „OPEN CONTINENTAL CHAMPIONSHIP“ die „WDSF SubKM“ (`wdsfimport.cpp:153`). Die Rundenfolge ist dieselbe, aber Bezeichnung, Zahl der Wertungsrichter und Pausen richten sich nach der falschen Form. Nicht belegt ist, ob die API genau diese Bezeichnungen liefert.

### W6 Synchro und Choreographic kommen beim Import nicht in ihrer Art an – stört, neu

`wdsfWettbewerbsart` kennt nur „Formation“ und „Einzel“; für Solo gibt es eine Nachbehandlung, für Synchro und Choreographic nicht. Die Arten sind im Regelwerk vorhanden, müssen nach dem Import aber von Hand gewählt werden. Vermutet, weil die echten Bezeichnungen der API nicht vorlagen. Nebenbei veraltet: Der Hinweis, das Regelwerk kenne Solo nicht eigens (`wdsfimport.cpp:899`).

### W7 Halbfinale mit 7 oder 8 Paaren in einem Heat – stört, bekannt

E.8.1.4 verlangt bei WM, Open-WM und KM immer zwei Heats. Bei 7 und 8 Paaren schlägt das Programm einen Heat vor, weil es mit acht Paaren je Heat rechnet (`gruppenvorschlag`, `src/kern/zeitplan.cpp:546`). Ab 9 Paaren stimmt es. Die Tabelle B.3.5 (Heatgröße nach Fläche und Turnierart) ist insgesamt nicht hinterlegt. Die Zahl ist von Hand änderbar.

### W8 Mehr als 60 Paare: immer alle fünf Tänze – stört, bekannt

E.8.1.1: Über 60 Paare beginnt das Turnier mit vier Tänzen, der ausgelassene wechselt, ab der 48er-Runde sind es fünf. Das Programm legt alle Runden mit fünf an. Das Management-Dokument der WDSF widerspricht den Rules (`docs/wdsf-regeln-abgleich.md`, b2).

### W9 Auslosung über 96 Paare je Tanz neu – Kleinigkeit, bekannt

E.8.1.5: außer bei Meisterschaften und Cups bis zur 96er-Runde zufällig, aber nicht rotierend. Vorgabe im Programm ist immer „je Tanz neu“ (geprüft mit Open, 130 Paare). Die andere Losart ist wählbar.

### W10 Solotänze und Finale der Grand Slams – Kleinigkeit, teils neu

Für die Grand Slams wählt man die Solotänze von Hand; `docs/wettbewerbsarten/wdsf-solo-synchro.md:35` sagt, es liege keine Liste vor. „Solo Dances 2026“ enthält sie (Solotänze in Klammern, in Tanzfolge):

| Ort | Latein | Standard |
|---|---|---|
| Blackpool | S (Ch) P (R) J | LW (T) WW (SF) Q |
| Nanjing | P (S) R (Ch) J | WW (LW) SF (T) Q |
| Stuttgart | S (R) Ch (P) J | LW (WW) T (SF) Q |
| Rom | R (S) P (Ch) J | T (LW) SF (WW) Q |

Das ist die Liste für 2026; eine für 2027 war nicht zu finden. Das Duell-Finale der letzten Grand-Slam-Station (E.8.2.3) war bei der Prüfung nicht umgesetzt.

## Was stimmt

- **Rundenfolge gegen das Management-Excel, Zeile für Zeile berechnet:** WM, KM, SubKM, Grand Slam, World Open, Super Grand Prix, World Cup, Continental Cup und International Invitational mit 2 bis 280 Paaren ohne Abweichung. Open und International Open mit 2 bis 192 Paaren: sieben Paarzahlen (12 und 19 bis 24) nehmen den kürzeren Weg, den die Tabelle ausdrücklich erlaubt.
- **Oberhalb der Tabellen** bis 384 Paare Vorschlag, ab 385 klare Ablehnung.
- **Ten Dance:** höchstens vier Runden, bei Open bleibt die erste Runde bei mindestens der Hälfte. Bei WM ab 49 Paaren kürzt schon die erste Runde unter die Hälfte (60 → 24), obwohl sie noch mit Kreuzen gewertet wird. E.8.1.2 erlaubt das für „Competitions using AJS“; ob ein Turnier dazu zählt, das erst ab dem Viertelfinale AJS nutzt, sagt die Regel nicht.
- **AJS-Vorgabe:** WM, KM und Grand Slam Adult ab Viertelfinale, World Open ab Halbfinale, Youth und andere Gruppen Skating. Das passt zum Overview 2026.
- **Solo, Synchro, Choreographic:** Rundenfolge, Kategorien, Zahl im Finale und Wertungsrichter durch `tst_wdsfarten` belegt und mit den Regeltexten verglichen. **Formation** nur gelesen, nicht nachgerechnet.
- Gelaufen und bestanden: `tst_wdsfarten`, `tst_ablaufplan`, `tst_regelwerkschema2`, `tst_ajs24`, `tst_zeitplan` (ein Fall übersprungen), `tst_rundenablauf`.

## Widersprüche und Lücken in den Quellen

- Super Grand Prix: Overview 2026 nennt AJS ab Halbfinale. Die PD-Regeln nennen Skating mit neun Wertungsrichtern als Vorgabe und AJS nur auf Entscheidung. Das Programm folgt dem Overview; entschieden am 30.12.2026 (Johannes): PD Super Grand Prix mit AJS, PD Open mit Skating.
- World Open: C.3.1 verlangt mindestens 7 Wertungsrichter, die Ranglistenregeln 10, die Regeldatei hat 8.
- Overview Judging Systems und Solo Dances lagen nur für 2026 vor. Beides kann sich für 2027 ändern.

## Nicht geprüft

- Oberfläche am laufenden Programm, Ausdrucke, echte Antworten der WDSF-API.
- Die ganze Testreihe; gebaut wurden Kern, Daten und Import.
- Pro-Am und Teacher & Student: Die WDSF nennt sie, Regeln dazu waren nicht zu finden.

## Vorschlag zur Reihenfolge

1. W1 sofort absichern: unbekannte Disziplin nie mit einem Paarverfahren starten.
2. W4 und W5: Altersgruppen und Turnierformen in der Regeldatei ergänzen, Zuordnung im Import berichtigen.
3. ShowDance als Wettbewerbsart bauen.
4. W6 bis W10.
5. Entscheiden, ob Professional Division, Team Match, Caribbean, Stage, Hip-Hop und Breaking zum Umfang gehören. Was nicht dazugehört, unter `nichtUmgesetzt` eintragen.

## Quellen

Einstieg https://www.worlddancesport.org/Rules, abgerufen am 2026-12-29. Die Dateien liegen nicht im Projekt.

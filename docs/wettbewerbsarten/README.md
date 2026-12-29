# Weitere Wettbewerbsarten – Übersicht und Reihenfolge

Stand: 2026-12-20. Grundlage: TSO gültig ab 01.01.2027 (PDF, 357 S.), WDSF Competition Rules 2027.
Einzelanalysen in diesem Ordner. Umgesetzt: Equality, Doppelstart und kombiniertes Turnier (2026-12-21, Paket 1; Annahmen in annahmen-paket1.md). Alles andere ist noch offen.

## Matrix

| Art | Quelle vorhanden | Verfahren | Wiederverwendbar | Neu | Analyse |
|---|---|---|---|---|---|
| Formation Std/Lat (DTV) | TSO G I | 1 Vortrag je Runde, Punkte 1–10 → Kreuze/Plätze, WR in zwei Gruppen | Kreuzsumme, `werteTanz` (1 Tanz) | Mehrheitsauswahl, Großes/Kleines Finale, WR-Gruppen, Gleichstand „untere WR“, Platzziffern | formation.md |
| Solo-Formation (DTV) | TSO G II | wie Formation | wie oben | wie oben | formation.md |
| Formation (WDSF) | Rules F | Verfahren nicht festgelegt | – | – | formation.md |
| Mannschaft (DTV/WDSF) | TSO H, Rules G (sehr knapp) | Ziffern 1–3 (halbe Ziffern), Summe, kein Stechen | Stammdaten, Auslosung | Einheit Mannschaft, Aufstellung, Ziffernsumme | mannschaft.md |
| Solo/Synchro Duo Std/Lat (DTV) – **umgesetzt** | TSO F III | Kreuze und Skating wie Einzel | Ablauf und Auswertung unverändert | eigene Regeln je Art, Zusammenlegungen, ESV-Schlüssel angenommen | solo-synchro-dtv.md |
| JMC Solo/Duo | TSO I II | Kreuze + Majorität 1 Tanz | fast alles | Startfolge auf-/absteigend | jmc.md |
| JMC Small Group/Formation | TSO I I | Mehrheitsauswahl wie Formation | `werteTanz` | wie Formation, Platzierungsrunde | jmc.md |
| Breitensport | Anhang 8 (nur Richtlinien) | Ziffern 1–3 empfohlen, außerhalb der TSO | Ziffernsumme (aus Mannschaft) | – | breitensport-equality-kombination.md |
| Equality – **umgesetzt** | Anhang 8, Pilot bis 31.12.2027 | wie Einzel | Auswertung unverändert | Kennzeichen, Zulassungsprüfung, keine Aufstiegsdaten | dto.; annahmen-paket1.md, `src/kern/equality.*` |
| Kombiniertes Turnier – **umgesetzt** | F I 6.1/6.2, 7.1.10 | gemeinsam tanzen, getrennte Teilergebnisse | Auswertung unverändert | Regeln als Daten (`regeln.kombiniert`), Verknüpfung im Schritt „Prüfung“, Teillisten in Druck/HTML, ESV `kombiniertMit`/`platzTurnier` | dto.; annahmen-paket1.md AP1.20–AP1.27, `src/kern/kombiniert.*` |
| Doppelstart – **umgesetzt** | F I 5.3, Anhang 6 | Auswertung unverändert | – | Startmatrix als Daten (`regeln.doppelstart`), Prüfung als Hinweis, Ist-Einstufung im ESV-Export | dto.; annahmen-paket1.md AP1.11–AP1.19, `src/kern/doppelstart.*` |
| Basic Kombination (Pilot) | Anhang | getanzt = 10/8 Tänze; errechnet = neues Verfahren | Mehrtanzauswertung | errechnete Kombination (F I 6.8.3.2 umgesetzt, C-Klasse mit angehängter D-Liste fehlt) | dto. |
| WDSF ShowDance – **umgesetzt** | Rules H | AJS alle Runden, 4 Kriterien, CP ×1,5, feste Rundentabelle | AJS-Kern, Gewichtung | 4 Werte je WR, 1 Darbietung, Tabelle H.17.2 | wdsf-showdance-pd.md |
| WDSF Professional Division – **umgesetzt** | PD Supplementary Rules | wie Paare | Ablauf und Auswertung unverändert | Turnierformen, Altersgruppen | wdsf-weitere-disziplinen.md |
| WDSF Team Match, Caribbean, Stage, Hip Hop Choreography, Folklore, Street, Smooth – **umgesetzt** | Rules G, K, L, M, N, Zusatzregeln | Notensumme, AJS 3.0 mit einer Gruppe, Skating | AJS-Kern, Abläufe | bis fünf Werte je Wertungsrichter | wdsf-weitere-disziplinen.md |
| WDSF Breaking, Hip Hop Freestyle, Flamenco Duo und Triple Dance | nur teilweise | Battles mit K.-o., Flamenco mit zwei oder drei Tänzen | – | – | wdsf-weitere-disziplinen.md |
| TAF Discofox | TAF-Reglement 2027 F.2 | Kreuze und Skating, Slow/Quick je Rundenart, Hoffnungsrunde | Auswertung | Hoffnungsrunde, Verband TAF, Tänze je Phase, Startbuch | taf-discofox.md |
| TAF übrige Disziplinen | TAF-Reglement 2027 D bis G | meist Kreuze und Skating; Battles im K.-o.-System; Jack & Jill | Unterbau aus TAF Discofox | Schnitt bei eigener Musik, Durchgänge je Runde, Kriterienpunkte, Battles, Jack & Jill | taf-disziplinen.md |
| Rollstuhltanz (RT-TSO DBS) | **fehlt** | – | – | – | – |
| New Vogue | **fehlt** (TSO nennt es nur) | – | – | – | – |

## Gemeinsamer Unterbau (Voraussetzung für alles außer Equality/Doppelstart)

Aus code-einzel-annahmen.md:
- Regeldatei Schema 2: je Wettbewerbsart `teilnehmer`, `verfahren`, Regel-Überschreibungen, ESV-Schlüssel; Lader liest 1 und 2, unbekannte Kennungen werden abgelehnt.
- Registry `Rundenverfahren` im Kern statt Weiche Kreuze/AJS an ~60 Stellen.
- Starter mit Mitgliederliste (Formation, Gruppe, Mannschaft→Paare); Person mit eigener Kennung.
- Veranstaltungsdatei: unbekanntes `runde.verfahren` ablehnen statt still Kreuze.
- Mitgelieferte Fassung beim Speichern einbetten oder bei Abweichung nachfragen. Sonst ändert jede Erweiterung von dtv-tso-2027.json still die Grundlage gespeicherter Turniere (arc42 8.2a beschreibt die Rückfrage, sie gibt es nur für eigene Fassungen).

## Vorgeschlagene Reihenfolge

1. Unterbau (oben), ohne neue Art; vorher/nachher gleiche Ergebnisse.
2. Datenarten ohne neues Rechenverfahren: Equality, Doppelstart, kombiniertes Turnier, JMC Solo/Duo.
3. Mehrheitsauswahl + Großes/Kleines Finale: Formation, Solo-Formation, JMC Small Group/Formation.
4. Ziffernsumme: Mannschaft, Breitensport (soweit Landesregeln vorliegen).
5. WDSF ShowDance (4-Kriterien-AJS).
6. Professional Division, Rollstuhltanz, New Vogue erst mit Quellen.

## Vor der Umsetzung zu klären

- Formation: Rechenweg „bessere Wertung der unteren WR“ (G I 19.3); Finale 6 oder 7 Plätze.
- JMC: Ligatabelle, Platz eines Kreuzes nach I 23.1.3 (L-A1 bis L-A6); Rundung der Kreuzvorgabe ½ bzw. ⅔; Platzierung Ausgeschiedener Solo/Duo.
- Mannschaft: Bildung der Begegnungen, Paarzahl je Mannschaft, Weiterkommen.
- Breitensport: Quelle der Erwartung „zwei Vorrunden, kleines/großes Finale, Wahltänze“ (steht nicht in der TSO).
- ShowDance: Einzelheiten des angepassten AJS (Toleranz, Rundung, Gleichstand).
- Quellen fehlen: RT-TSO des DBS, New-Vogue-Ordnung, WDSF-PD-Regeln.

Abgleich mit den Beschlüssen der DTV-Sportkommission (2026-12-27), mit Lücken und Widersprüchen: `sk-beschluesse.md`.

# Weitere Wettbewerbsarten – Übersicht

Grundlage: TSO gültig ab 01.01.2027 (PDF, 357 S.), WDSF Competition Rules 2027, TAF-Reglement 2027.
Einzelanalysen in diesem Ordner, die Annahmen dazu stehen in der jeweiligen Datei.

Nicht umgesetzt sind: Mannschaft (DTV), Ziffernwertung im Breitensport, getanzte Basic Kombination und C-Klasse mit D-Liste, WDSF Breaking, Hip Hop Freestyle, Flamenco Duo und Triple Dance, TAF Acrobatic Dance, Folklore/Nationale Tänze, Song & Dance und Rueda de Casino, Rollstuhltanz und New Vogue.

## Matrix

| Art | Quelle vorhanden | Verfahren | Wiederverwendbar | Neu | Analyse |
|---|---|---|---|---|---|
| Formation Std/Lat (DTV) – **umgesetzt** | TSO G I | 1 Vortrag je Runde, Punkte 1–10 → Kreuze/Plätze, WR in zwei Gruppen | Kreuzsumme, `werteTanz` (1 Tanz) | Mehrheitsauswahl, Großes/Kleines Finale, WR-Gruppen, Gleichstand „untere WR“, Platzziffern | formation.md |
| Diamond Cup (DTV) – **umgesetzt** | TSO F I 4.12.3, 4.13.1.3; Ausschreibung Senioren-Turnierserie 2027 | Kreuze aus zwei Runden addiert, die besten 14 weiter, Endrunde mit Skating | Einzel (Auswertung, Endrunde, Stichrunde) | Auswahl `zielzahl@1`, Ablauf nach Startgruppe | diamond-cup.md |
| Solo-Formation (DTV) – **umgesetzt** | TSO G II | wie Formation | wie oben | wie oben | formation.md |
| Formation (WDSF) – **umgesetzt** | Rules F | Verfahren nicht festgelegt | – | – | formation.md |
| Mannschaft (DTV) | TSO H | Ziffern 1–3 (halbe Ziffern), Summe, kein Stechen | Stammdaten, Auslosung | Einheit Mannschaft, Aufstellung, Ziffernsumme | mannschaft.md |
| Solo/Synchro Duo Std/Lat (DTV) – **umgesetzt** | TSO F III | Kreuze und Skating wie Einzel | Ablauf und Auswertung unverändert | eigene Regeln je Art, Zusammenlegungen, ESV-Schlüssel angenommen | solo-synchro-dtv.md |
| JMC Solo/Duo – **umgesetzt** | TSO I II | Kreuze + Majorität 1 Tanz | fast alles | Startfolge auf-/absteigend | jmc.md |
| JMC Small Group/Formation – **umgesetzt** | TSO I I | Mehrheitsauswahl wie Formation | `werteTanz` | wie Formation, Platzierungsrunde | jmc.md |
| Breitensport | Anhang 8 (nur Richtlinien) | Ziffern 1–3 empfohlen, außerhalb der TSO | Ziffernsumme (aus Mannschaft) | – | breitensport-equality-kombination.md |
| Equality – **umgesetzt** | Anhang 8, Pilot bis 31.12.2027 | wie Einzel | Auswertung unverändert | Kennzeichen, Zulassungsprüfung, keine Aufstiegsdaten | dto.; annahmen-paket1.md, `src/kern/equality.*` |
| Kombiniertes Turnier – **umgesetzt** | F I 6.1/6.2, 7.1.10 | gemeinsam tanzen, getrennte Teilergebnisse | Auswertung unverändert | Regeln als Daten (`regeln.kombiniert`), Verknüpfung im Schritt „Prüfung“, Teillisten in Druck/HTML, ESV `kombiniertMit`/`platzTurnier` | dto.; annahmen-paket1.md AP1.20–AP1.27, `src/kern/kombiniert.*` |
| Doppelstart – **umgesetzt** | F I 5.3, Anhang 6 | Auswertung unverändert | – | Startmatrix als Daten (`regeln.doppelstart`), Prüfung als Hinweis, Ist-Einstufung im ESV-Export | dto.; annahmen-paket1.md AP1.11–AP1.19, `src/kern/doppelstart.*` |
| Basic Kombination (Pilot) | Anhang | getanzt = 10/8 Tänze; errechnet = neues Verfahren | Mehrtanzauswertung | errechnete Kombination (F I 6.8.3.2 umgesetzt, C-Klasse mit angehängter D-Liste fehlt) | dto. |
| WDSF ShowDance – **umgesetzt** | Rules H | AJS alle Runden, 4 Kriterien, CP ×1,5, feste Rundentabelle | AJS-Kern, Gewichtung | 4 Werte je WR, 1 Darbietung, Tabelle H.17.2 | wdsf-showdance-pd.md |
| WDSF Professional Division – **umgesetzt** | PD Supplementary Rules | wie Paare | Ablauf und Auswertung unverändert | Turnierformen, Altersgruppen | wdsf-weitere-disziplinen.md |
| WDSF Team Match, Caribbean, Stage, Hip Hop Choreography, Folklore, Street, Smooth – **umgesetzt** | Rules G, K, L, M, N, Zusatzregeln | Notensumme, AJS 3.0 mit einer Gruppe, Skating | AJS-Kern, Abläufe | bis fünf Werte je Wertungsrichter | wdsf-weitere-disziplinen.md |
| WDSF Breaking, Hip Hop Freestyle, Flamenco Duo und Triple Dance | nur teilweise | Battles mit K.-o., Flamenco mit zwei oder drei Tänzen | – | – | wdsf-weitere-disziplinen.md |
| TAF Discofox – **umgesetzt** | TAF-Reglement 2027 F.2 | Kreuze und Skating, Slow/Quick je Rundenart, Hoffnungsrunde | Auswertung | Hoffnungsrunde, Verband TAF, Tänze je Phase, Startbuch | taf-discofox.md |
| TAF übrige Disziplinen – **umgesetzt** (vier Disziplinen fehlen, siehe oben) | TAF-Reglement 2027 D bis G | meist Kreuze und Skating; Battles im K.-o.-System; Jack & Jill | Unterbau aus TAF Discofox | Schnitt bei eigener Musik, Durchgänge je Runde, Kriterienpunkte, Battles, Jack & Jill | taf-disziplinen.md |
| Rollstuhltanz (RT-TSO DBS) | **fehlt** | – | – | – | – |
| New Vogue | **fehlt** (TSO nennt es nur) | – | – | – | – |

## Vor der Umsetzung des Offenen zu klären

- Mannschaft: Bildung der Begegnungen, Paarzahl je Mannschaft, Weiterkommen.
- Breitensport: Quelle der Erwartung „zwei Vorrunden, kleines/großes Finale, Wahltänze“ (steht nicht in der TSO).
- Quellen fehlen: RT-TSO des DBS, New-Vogue-Ordnung.

Abgleich mit den Beschlüssen der DTV-Sportkommission (2026-12-27), mit Lücken und Widersprüchen: `sk-beschluesse.md`.

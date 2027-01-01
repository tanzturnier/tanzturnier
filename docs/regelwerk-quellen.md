# Regelwerk: Quellen, Lücken, WDSF

Gelesen am 2026-12-19. Alles in eigenen Worten bzw. Zahlen. Vollständig wiedergegeben ist nur, was auf den genannten Seiten stand.

## Quellen

**Maßgeblich ab 01.01.2027:** DTV TSO, Fassung gültig ab 01.01.2027 (Stand Dezember 2026, PDF vom Nutzer, 357 Seiten). Die Fundstellen in diesem Dokument und im Kern sind am 2026-12-19 auf die neue Nummerierung umgestellt; die alte Nummer steht in Klammern („2026: …“). Ausnahme: Aufstiegspunkte (F I 7.1 / Anhang 5) – der Aufstiegskern gilt nur bis 31.12.2026 und behält die Nummern der Fassung 2026, ab 2027 rechnet die ESV (E 8.3.1). Abgleich und offene Punkte: docs/tso-2027-abgleich.md.

Neu nach TSO 2027 umgesetzt (2026-12-19):
- C 16.2.2: Zahl der geschlagenen Teilnehmenden je Paar (Gesamtergebnis, HTML-Export)
- F I 6.5.4.6: neue Kreuzvorgabetabelle ab 60 Paaren; 6.5.1.1: vierte Zwischenrunde ab 80 Paaren (für Turniere ab 01.01.2027; ältere Turniere mit der Tabelle 2026)
- F I 6.5.4.7: Kreuzvorgabe abzüglich gesetzter Paare, 4.2.4.1/4.4.4.1: Sternchen bei DM/RLT ab 18 Paaren; seit 2026-12-20 im Rundenablauf (Auslassen, Einfügen, Abzug) und Tabelle 4.2.4.5 als `regeln.sternchen.tabelle` (Hinweis)
- F I 6.5.1.4: 10 Minuten Pause Pflicht nur bei vom DTV vergebenen Turnieren (DM, DC, RLT), sonst Empfehlung; 6.5.5: 5 Minuten nach General Look
- F I 6.6, C 16.3.4: Meldung als mittanzender Sieger / Aufsteiger (ESV meldungsTyp 3/4)
- F I 10.1.4, 10.2: Schrittvermerke (Verwarnung/Disqualifikation, ESV vd 1/2/3)
- D 2.2: Prüfung Turnierleiter/Beisitzer nach Turnierbeginn geändert
- F I 6.7.5: ganz ausgefallenes Paar in der Endrunde ohne Disqualifikation wird normal platziert, wenn es gestartet ist, also die Fläche schon betreten hat (F I 6.5.1.5, Entscheidung des Nutzers 2026-12-30)

Bisherige Quelle (Fassung 2026):
- DTV TSO, Fassung "Turnier und Sportordnung 2026" (Titelzeile der Seite; ein Stichtag/Versionsdatum steht nicht auf der Seite)
  - Basis-URL: https://tso.turnierprotokoll.de/
  - Glossar: /glossar.htm
  - Teil C: /tso_c.htm (Turnierdurchführung)
  - Teil D: /tso_d.htm (Turnierleitung, Wertungsgericht)
  - Teil F Teil I: /tso_f.htm (Einzel/Einzeltanz Paartanz)
  - Teil H: /tso_h.htm (Mannschaft, nur Kopf gelesen)
  - Anhang 2: /tso_anh2.htm (Majoritäts- und Skatingsystem)
  - Anhang 5: /tso_anh5.htm (Aufstiegsplätze und -punkte 2026)
- WDSF Competition Rules, Status 1. Januar 2026 (siehe Abschnitt WDSF)

## Fundstellen je Eintrag der `regelwerk/dtv-tso-<fassung>.json`
- Wettbewerbsart "Einzel"
  - Teil C 2.1: Tabelle der Wettbewerbsarten (Paar, Solo, Synchro Duo, Duo, Formation, Small Group, Solo-Formation) und Turnierarten (Standard, Latein, Kombination, JMC, Einzeltanz)
  - Teil F Teil I, Eingangstext: gilt für Paare in Standard, Latein, Kombination und den Einzeltänzen
  - Ein Paar = männlicher Partner + weibliche Partnerin; Sonderregel für Eintrag "Divers" im selben Eingangstext
- Startgruppen: F Teil I 1.1 (Tabelle), 1.4 (Unter 21, Senioren Gold, Senioren Diamond sind zusätzliche Gruppen, Wechsel in sie nicht möglich, Start zusätzlich zur eigenen Gruppe), 1.7
  - Kinder I: bis 9 Jahre
  - Kinder II: 10 und 11
  - Junioren I: 12 und 13
  - Junioren II: 14 und 15
  - Jugend: 16 bis 18
  - Unter 21: 16 bis 20
  - Hauptgruppe: ab 19 (älterer Partner)
  - Hauptgruppe II: ab 28 (ein Partner)
  - Senioren I: jüngerer Partner ab 30, älterer ab 35
  - Senioren II: 40/45
  - Senioren III: 50/55
  - Senioren IV: 60/65
  - Senioren V: beide ab 70
  - Senioren Gold: 50/60
  - Senioren Diamond: 60/70
  - Alter = im Wettkampfjahr (= Kalenderjahr, 1.2) vollendetes Lebensjahr
  - 1.7: Kinder I und II werden in allen Startklassen zusammen als "Kinder" durchgeführt; der LTV kann auf Antrag getrennte Durchführung genehmigen. Seit 2026-12-29 gibt es „Kinder“ als Startgruppe; bei I oder II allein steht vor dem Start ein Hinweis (nicht bei DM).
- Startklassen: F Teil I 2.1
  - Reihenfolge E, D, C, B, A, S (S = Sonderklasse); E nur Einsteiger (2.4: Beginn in D oder E; E→D jederzeit, nicht zurück)
  - Startklassenzugehörigkeit richtet sich nach der höchsten Klasse eines Partners (2.2)
- Tänze und Reihenfolge: F Teil I 3.1 (Tabelle), 3.3 (Reihenfolge grundsätzlich verbindlich), 3.4 (Kombination = alle 10 Tänze)
  - Standard: Langsamer Walzer, Tango, Wiener Walzer, Slowfox, Quickstep
  - Latein: Samba, Cha-Cha-Cha, Rumba, Paso Doble, Jive
  - Kombination: die Seite nennt nur "alle 10 Tänze"; die Folge Standard vor Latein ist eine Annahme (Glossar: "fünf Standard- und fünf Lateintänze pro Runde")
- Turnierformen: F Teil I 4.1 bis 4.14 (Turnierarten der Veranstaltung), Wertungsrichterzahl Teil D 8.1. Seit 2026-12-29 mit den zugelassenen Startklassen je Startgruppe und Turnierart.
  - Fünf Wertungsrichter bei Qualifikation und Abschluss Senioren Gold/Diamond Cup (4.12, 4.13): Ausschreibung der Senioren-Turnierserie 2027; D 8.1 nennt sie nicht. Ablauf des Diamond Cups: `wettbewerbsarten/diamond-cup.md`.
  - 97 bis 113 Paare: 80, 48, 24, 12, 6 (Rückmeldung Johannes Koch vom 2026-12-30). Gedruckt steht als zweite Kreuzvorgabe 60 (6.5.4.6, S. 57). Das Programm weist vor dem Start darauf hin.
  - 114 bis 192 Paare: gedruckte Kreuzvorgaben, also 96, 60, 48, 24, 12, 6, ab 144 Paaren 120, 80, 48, 24, 12, 6. Annahme: Fünf Zwischenrunden sind zulässig. Die Tabelle und die Hälfte-Regel (6.5.4.1) führen dahin, 6.5.1.1 nennt nur die vierte.
    - 114 bis 143 Paare: Rückmeldung Johannes Koch vom 2026-12-31 bestätigt 96, 60, 48, also fünf Zwischenrunden.
    - Über 192 Paare: Dieselbe Rückmeldung nimmt die zweite Kreuzvorgabe 96 ebenfalls an.
  - Über 192 Paare: von 193 bis 241 Paaren 144, von 242 bis 288 Paaren 192 (dieselbe Rückmeldung). Annahme: danach jeweils 96, 48, 24, 12, 6. Das Programm weist vor dem Start darauf hin. Die TSO endet bei 192. Darüber je Runde die Hälfte, aufgerundet.
  - Annahme: Bei der Kombination geht „höchstens vier Runden“ (6.5.1.2) den Pflicht-Zwischenrunden ab 49 Paaren (6.5.1.1) vor, wie bei der WDSF (Auskunft vom 2026-12-29, bestätigt am 2026-12-30). Das Programm weist vor dem Start darauf hin.
  - Die TSO nennt keine Kürzel. Die Kürzel der JSON sind selbst vergeben.
  - DM, DC: 9 Wertungsrichter (D 8.1.1: DM der S-Klassen, DM U21 A/S, DM Kinder/Junioren I und II/Jugend, Deutschland-Cups)
  - RLT: 7 (D 8.1.2.2)
  - GM, RM, LM: 7 oder 5 (D 8.1.3.2 bis 8.1.3.4 (2026: 8.1.3.3 bis 8.1.3.5)); JSON trägt das Minimum 5
  - OT: 5 (D 8.1.4.2)
  - IT: 5, davon mindestens 2 ausländische (D 8.1.4.1)
  - EL: 5 oder 3 (D 8.1.5.2)
  - ET (Einzeltanzwettbewerb): 5 oder 3 (D 8.1.5.1)
  - D 8.1.8: LTV-Sportwart oder Chairperson kann eine andere ungerade Zahl für 8.1.3 bis 8.1.5 genehmigen
  - D 8.1.1.4: bei DM Hauptgruppe S und Kinder/Junioren/Jugend je drei ausländische Wertungsrichter
  - D 8.1.7: bei Veranstaltungen mit unterschiedlicher Zahl am selben Tag werten alle Wertungsrichter (höhere Zahl zählt)
  - Mindestzahl-Wert "5 oder 3" in der JSON ist als 3 geführt (EL, ET)

## Was das Schema nicht abbildet, aber die Software braucht
- Tänze je Startklasse (F Teil I 3.2)
  - E: ein Tanz aus allen zehn (wörtlich „ein Tanz aus LW, TG, WW, SF, QS, SB, CC, RB, PD, JV“, 3.2 und 4.9.2; am 2026-12-27 am PDF „TSO ab 2027-01-01“, Stand Dezember 2026, nachgelesen)
    - In den Regeldateien seit 2026-12-27 als `anzahl: 1` bei `taenzeJeKlasse`, je Turnierart: Standard einer der fünf Standardtänze, Latein einer der fünf Lateintänze (Spalten in 2.1 und 4.9.1). Eine Kombination gibt es in der E-Klasse nicht (2.1).
    - Wer den Tanz festlegt, steht nicht in der TSO. Das Programm belegt deshalb keinen vor.
  - D Standard: LW, TG, SF, QU (ohne Wiener Walzer); D Latein: SB, CC, RB, JV (ohne Paso Doble)
  - C, B, A, S: alle fünf Tänze je Turnierart
  - Auffälligkeit: die E-Zeile nennt "QS" für Quickstep, sonst "QU"; ich habe "QU" angenommen
- Tänze und Musik (F Teil I 3.1): Taktzahl, Metronom, Taktart, Dauer
  - Normdauer 1,5 bis 2,0 Minuten; Paso Doble bis zum 2. Höhepunkt (max. 2,5)
  - Wiener Walzer bei Senioren IV und Diamond 1,0 bis 1,5; Senioren V alle Tänze 1,0 bis 1,5; Stichrundentänze 1,0
- Startklassen je Startgruppe und Turnierart (F Teil I 2.1)
  - Kinder I/II: D, C (Standard und Latein)
  - Junioren I/II: D, C, B
  - Jugend: D, C, B, A
  - Unter 21: A und S
  - Hauptgruppe, Hauptgruppe II, Senioren I bis V (V nur Standard): D, C, B, A, S (Senioren V nur Standard)
  - Senioren Gold, Senioren Diamond: A/S
  - Kombination (Std/Lat-Klassenpaar): Junioren I/II C/B, B/C, B/B; Jugend B/A, A/B, A/A; U21, Hauptgruppe bis Senioren III A/A, A/S, S/A, S/S (Senioren IV und V ohne Kombination)
  - E-Klasse (Tabelle in 2.1): in allen Startgruppen Kinder I bis Senioren V, Senioren IV/V nur Standard-Spalte; Einzeltänze (LW, TG, WW, SF, QS, SB, CC, RB, PD, JV)
- Rundenablauf (F Teil I 6.5)
  - 6.5.1.1: Endrunde, ggf. Vorrunde, höchstens zwei Zwischenrunden; ab 49 Paaren muss eine dritte, ab 97 (TSO 2027: ab 80) eine vierte Zwischenrunde sein
  - 6.5.1.2: Kombination höchstens vier Runden
  - 6.5.1.4: Pause zwischen Runden mindestens 10 Minuten (bei DTV-Turnieren)
  - 6.5.3: Gruppeneinteilung je Tanz ausgelost; ab der 96er Runde Gruppen für alle Tänze (feste Auslosung entfällt bei elektronischen Geräten)
  - 6.5.4.1: Mindestens die Hälfte der Paare der Vorrunde kommt weiter (Ausnahme Endrunde nach zweiter Zwischenrunde); bevorzugte Rundenfolgen 48-24-12-6, 36-24-12-6, 18-12-6
  - 6.5.4.3: Platzgleichheit auf dem Teiler: alle platzgleichen Paare kommen weiter, nächste Runde läuft mit ursprünglichem Teiler
  - 6.5.4.4: Endrunde nur wenn mindestens 6 Paare am Start (sonst alle in die Endrunde); bei Platzgleichheit bis Platz 7 Endrunde mit 7 Paaren; weitere Sonderfälle dort
  - 6.5.4.5: internationale und Einladungsturniere: Turnierleiter entscheidet, Endrunde bis 7 Paare, mindestens 3
  - Kreuzvorgaben (6.5.4.6), Paare 1. Runde → Kreuze pro Wertungsrichter und Tanz → nächste Runde
    - 192 bis 114: 96, dann 48
    - 113 bis 97: 80, dann 48
    - 96 bis 60: 48, dann 24
    - 59 bis 49: 36, dann 24
    - 48 bis 30: 24, dann 12
    - 29 bis 25: 18, dann 12
    - 24 bis 13: 12, dann 6 (Endrunde 6, ggf. 7)
    - 12 bis 7: 6 (Endrunde 6, ggf. 7)
    - 6 bis 2: General Look (Sichtungsrunde, keine Kreuze) mit gleicher Paarzahl, dann Endrunde mit allen
    - Endrunde bei bis zu 6 Paaren auch ohne Vorrunde/General Look
    - General Look: ca. 1 Minute je Tanz, nicht alle Tänze nötig, mindestens 5 Minuten Pause, gilt als Turnierbestandteil
  - 6.7.3: Wertungsrichter ermittelt je Tanz genau so viele Paare, wie weiterkommen sollen; Endrunde grundsätzlich 6 Paare
  - 6.7.4: Vor-/Zwischenrunde: geschlossene Auswahlwertung (Kreuz oder Plus); wer nicht antritt oder abbricht, erhält kein Kreuz
  - 6.7.5: Endrunde: Platzwertung; nicht angetretene/abgebrochene Tänze = schlechteste Wertung; DM, Deutschland-Cup, Gebietsmeisterschaft, Ranglistenturnier: geschlossene Platzwertung nach jedem Tanz, bei LM, OT, ET, EL, Mannschaft wählt der Veranstalter offen oder geschlossen
  - 6.7.2: Lift wird als "L" gewertet; in der Endrunde wie die schlechteste Wertung; erkennt die Mehrheit der Wertungsrichter einen Lift, muss der Turnierleiter disqualifizieren
- Ergebnisermittlung (F Teil I 6.8; Anhang 2)
  - 6.8.1: Vor-/Zwischenrunde: Kreuze aller Tänze addieren
  - 6.8.2: Endrunde: je Tanz absolute Mehrheit der Wertungen (Majoritätssystem), Platzsummen addieren, bei Gleichheit Skatingsystem
  - 6.8.3: Kombination: Std- und Lateinergebnis je Runde addieren; bei gleichen Platzziffern in der Endrunde Skating; aus zwei getrennten Turnieren (6.8.3.2): nur Paare, die in beiden gestartet sind, bereinigte Plätze addieren, kein Skating, Gleichstand = geteilte Plätze
  - 6.8.4: Bleibt nach Skating Gleichstand, gelten die Plätze als geteilt
  - Anhang 2 (Majoritätssystem/Skating): Regelwerk des Skatingsystems; Regel 11 dort: Stichrunde oder Teilung des ersten Preises liegt beim Veranstalter (zitiert aus dem englischen Regeltext, Wortlaut nicht übernommen)
- Stichrunde (6.5.6; 2026: 6.5.5): bei Platzgleichheit in Vor-/Zwischenrunden zur Ermittlung von Meisterschafts-Teilnehmern Pflicht; in allen Turniertänzen des Turniers; bleibt Gleichstand nach Skating, geteilte Plätze
- Aufstieg (F Teil I 7.1, 7.2; Anhang 5 "Aufstiegsplätze und -punkte 2026")
  - 7.1.1: nur Turniere I. Ordnung; Aufstiegspunkte nur in Klassen ohne S
  - 7.1.5: je geschlagenem, nicht platzgleichem Paar ein Punkt, höchstens 20 je Turnier
  - 7.1.2: geteilte Plätze zählen mit dem besseren Platz
  - 7.2.1/7.2.2: Plätze und Punkte legt die Sportkommission je Wettkampfjahr fest (Anhang 5 gibt 2026)
  - 7.2.3 (gelesen 2026-12-20): Aufstieg durch Beschluss des LTV bei LM (A: erste drei Paare; D/C/B: Endrundenteilnehmer), DC Hgr A Std/Lat: Plätze 1–3 müssen aufsteigen. Dieselbe LM-Regel für Solisten / Synchro Duos in F Teil III 76.2.3 (gleiche Seite `/tso_f.htm`)
  - Lesart der Tabelle in Anhang 5 (Zellen "A x 1-B C"): A Platzierungen unter den Plätzen 1 bis B und C Punkte. Die Zelltexte in der abgerufenen Seite sind ohne Trenner (z. B. "7 x 1-6100"); die Lesart "7 x 1-6" plus "100 Punkte" ist meine Interpretation und vor Einsatz zu prüfen.
    - Hauptgruppe und Hauptgruppe II, Standard und Latein: C: 7 x 1-6 / 100; B: 7 x 1-5 / 100; A: 7 x 1-3 / 150; S: 10 x 1-3 / 200
    - Senioren I Standard: C 5 x 1-6 / 50; B 5 x 1-5 / 100; A 5 x 1-3 / 100; S 10 x 1-3 / 120 (Latein: C 30; B 80; A 80; S 120)
    - Senioren II Standard: C 7 x 1-6 / 80; B 7 x 1-5 / 100; A 7 x 1-3 / 100; S 10 x 1-3 / 120 (Latein: 5 x 1-6 / 30; 5 x 1-5 / 80; 5 x 1-3 / 100; 5 x 1-3 / 120)
    - Senioren III Standard: C 7 x 1-6 / 80; B 7 x 1-5 / 100; A 7 x 1-3 / 100; S 10 x 1-3 / 150 (Latein: 30; 80; 80; 120)
    - Senioren IV Standard: C 5 x 1-6 / 50; B 5 x 1-5 / 50; A 5 x 1-3 / 100; S 7 x 1-3 / 150 (Latein: 30; 50; 75; 100)
    - Senioren V Standard: C 5 x 1-6 / 50; B 5 x 1-5 / 50; A 5 x 1-3 / 75; S 5 x 1-3 / 100
    - Kinder/Junioren/Jugend Standard (jeweils 7 x 1-3, Punkte): Kinder I C 20; Kinder II C 20; Junioren I C 20, B 30; Junioren II C 20, B 30; Jugend C 40, B 40, A 80
    - Kinder/Junioren/Jugend Latein (7 x 1-3): Kinder I C 30; Kinder II C 30; Junioren I C 40, B 70; Junioren II C 30, B 80; Jugend C 50, B 80, A 120
    - Unter 21, Senioren Gold, Diamond und Kombination: in Anhang 5 nicht gefunden
    - Hinweis der Seite: bis 31.12.2022 (bis Jugend) bzw. 31.12.2024 (ab Hauptgruppe) galt eine Mindestpunktzahl von 2 für eine Platzierung; aufgehoben, aber für Altergebnisse weiter gültig
  - 7.1.7: kombinierte Turniere: Plätze und Punkte getrennt nach Startgruppe bzw. Startklasse, mit Sonderregeln für Kinder bis Jugend und Hauptgruppe/Senioren
  - 7.1.8: Gruppenwechsel übernimmt Plätze und Punkte (nicht bei Rückwechsel nach 1.5: 0 Punkte, 0 Platzierungen)
  - 7.1.9: Aufstieg von Kinder/Junioren/Jugend in die nächste Altersgruppe mit Doppelstart; Punkte werden danach auf 0 gesetzt (7.1.9.2, 7.1.9.4, 7.1.9.6)
  - 7.1.12: Partnerwechsel: neues Paar beginnt mit 0
  - 7.4/7.3: Abstieg und Befreiung vom Abstieg (7.4.1): aufgestiegen oder keine Startverpflichtung im laufenden Jahr
  - 6.6: Aufgestiegene Paare und Sieger dürfen in der nächsthöheren Klasse derselben Veranstaltung mitstarten
- Weitere Regeln, die die Software kennen muss
  - 5.3: Doppelstart-Matrizen (Kinder bis Hauptgruppe und Hauptgruppe bis Senioren V); in der E-Klasse kein Doppelstart
  - 6.2/6.1: Kombination von Turnieren (zwei Startgruppen oder zwei Startklassen mit gleicher Tanzzahl)
  - 6.3: Mindestflächen 240 m² (Internationale/Deutsche Meisterschaften Sonderklassen), 180 m², 80 m²
  - 4.4.4: Sternchenpaare bei Ranglistenturnieren: ab 49 Paaren Plätze 1 bis 6 (7) der letzten DM in der ersten Zwischenrunde gesetzt; ab 60 Paaren zusätzlich die 6 führenden der Rangliste des Vormonats (Teil C 12.7 Verdachtsmeldung)
  - 9.1: Ranglistenpunkte Platz 1 bis 10: 80, 75, 72, 70, 68, 66, 64, 63, 62, 61; danach je Platz um 1 weniger bis Platz 60 (11 Punkte); ab Platz 61 konstant 10; Ranglistenwertung 9.2: beste 4 (Hauptgruppe, Senioren) bzw. 3 (Junioren II, Jugend) Ergebnisse der letzten 12 Monate
  - 10: Schrittbegrenzung (Kontrollkommission, Verwarnung, Disqualifikation)
  - Teil C 12.7: Verdachtsmeldung: Meldung zur nächsthöheren Startklasse frühestens 10 Tage vor dem Turnier

## Neue Regelwerksfassung hinzufügen

Seit ADR-17 („Regelwerk als Daten, Verfahren als Code“) beschreibt die Regeldatei die Fassung vollständig. Es gibt keinen Katalog im Code mehr. Schema, Felder und Schritte stehen in `docs/regelwerk-format.md`. Kurz für eine neue TSO-Fassung, z. B. 2028:

1. `regelwerk/dtv-tso-2028.json` aus der Vorgängerin kopieren.
2. Kopffelder setzen: `fassung` „2028“, `anzeigename`, `gueltigAb` 2028-01-01, `quelle`. Bei der Vorgängerin `gueltigBis` setzen.
3. `regeln` nach der neuen TSO anpassen, auch alle `fundstellen`.
4. Die Datei als Ressource in `src/app/CMakeLists.txt` eintragen.
5. Code ist nur für ein neues Rechenverfahren nötig, also für eine neue Kennung in `verfahren`, `fortsetzung` oder `kreuzformel`. Nie über die Fassungskennung oder das Tagesdatum unterscheiden; die statische Prüfung `tst_rundenablauf::keineFassungsvergleicheImKern` schlägt sonst an.
6. Tests ergänzen: `tests/testregelwerk.h` registriert alle Dateien. Fachtests mit `tso("2028")`.
7. Die Fundstellen dieses Dokuments und `docs/tso-2027-abgleich.md` (b2) nachführen.

WDSF: `regelwerk/wdsf-2027.json` enthält die belegten Werte aus `docs/wdsf-regeln-abgleich.md` (Competition Rules 2027):
- Pause 20 Minuten.
- Zuständigkeit Chairperson.
- Turnierformen mit WR-Zahlen.
- Rundentabellen aus dem WDSF Competition Management 2025 V2a (seit 2026-12-24, Abschnitt N8 im Abgleich).

Diese Punkte stehen in `nichtUmgesetzt` und meldet der Kern „für dieses Regelwerk noch nicht umgesetzt“:
- Rundentabelle: 2026 für Open ab 193 und andere Formen ab 281 Paaren, 2027 ab 385 Paaren;
- automatische Zuteilung von Freilosen nach der Weltrangliste.

Unbelegtes steht in `offen`. Das gilt zum Beispiel für den Startnummernbereich: 10–999 ist nicht belegt, eingetragen ist 1–999.

## WDSF Competition Rules

Gelesen wurde hier nur die Fassung 2026. Maßgeblich für 2027 ist `wdsf-regeln-abgleich.md`.

- Fassung: Status 1. Januar 2026, Stand der gelesenen Datei
  - Gelesene Datei: https://srbijaples.rs/eng/wp-content/uploads/2026/02/WDSF-Competition-Rules-2026.pdf (Kopie eines Mitgliedsverbands)
  - Offizielle Übersicht: https://www.worlddancesport.org/Rules/Competition (listet "Competition Rules 2026 – gültig ab 1.1.2026" und "Competition Rules 2027 – gültig ab 1.1.2027")
  - Die Fassung 2027 und das "Overview WDSF Judging Systems 2026" habe ich nicht lesen können (die PDF-Links der Seite waren nicht abrufbar, der Judging-Systems-Link lieferte HTML statt PDF)
- Altersgruppen (Rule E.2.1): Juvenile I (bis 9), Juvenile II (10/11), Junior I (12/13), Junior II (14/15), Youth (16 bis 18), Under 21 (16 bis 20), Adult (ab 19), Senior I bis V (35/30, 45/40, 55/50, 65/60, beide 70)
  - Unterschied zur TSO: keine Hauptgruppe II, kein Senioren Gold/Diamond; sonst gleiche Grenzen
  - Die Tabelle "welche Altersgruppe darf in welcher starten" steht in E.2.1; Zwei Altersgruppen können zusammengelegt werden
  - Bei den Senioren darf kein Partner jünger sein als vorgesehen; in den anderen Gruppen darf ein Partner jünger sein
- Tänze/Musik (E.3): 1,5 bis 2 Minuten (Paso Doble bis 2. bis 3. Höhepunkt); Taktzahlen wie TSO; Tanzreihenfolge zwingend (3.4); Ten Dance: alle 10 Tänze
- Rundenablauf (E.8.1)
  - Weltmeisterschaften, Cups, Open: mindestens 1. Runde, Halbfinale, Finale; 7 bis 12 Paare mindestens Halbfinale und Finale; bis 6 Paare nur Finale
  - Mehr als 60 Paare: erste Runden mit nur 4 Tänzen (Chairperson wählt, fehlender Tanz wechselt je Runde); ab 48er-Runde alle 5
  - Mindestens 50 % der Paare weiter (außer Ten Dance); bei Platzgleichheit kommen alle weiter (außer ins Finale)
  - Finale höchstens 6 Paare; qualifizieren mehr, entscheidet der Chairperson
  - Ten Dance: höchstens 1. Runde, Viertelfinale, Halbfinale, Finale; Finale beginnt mit Standard, dann Latein
  - Heatgrößen und Mindestflächen: Tabelle in Rule B.3.5 (z. B. bis 10 bis 14 Paare je Heat je nach Turnierart und Fläche; Halbfinale in 2 Heats)
  - Heatauslosung zufällig, ab 96er-Runde rotierend (bei Championships und Cups immer rotierend)
  - Pause mindestens 20 Minuten zwischen Runden (30 Minuten vor Finale bei WM/Kontinentalmeisterschaft/Grand Slam) (E.9.1)
  - Finals der Juvenile bis 21:00, Junior I bis 22:00, Junior II bis 23:00 (E.9.2)
- Wertungssysteme (E.8.2, E.8.4, E.8.5, E.8.6)
  - RJS: relatives System nach Skatingsystem (Regel 1 Auswahlrunden, Regeln 2 bis 4 Finale); Ergebnis nach Skating Regeln 5 bis 11
  - AJS: absolutes Bewertungssystem nach Performance Assessment Standards des Adjudicators-Handbuchs
  - Welches System je Turnierart gilt, legt die Sport Commission bis 30. September des Vorjahres fest und veröffentlicht es
  - Finalformate: Gruppentanz bei RJS; Solo-Tanzformate (je 1 Minute) in einem Zusatzdokument; Dualformat beim Grand-Slam-Finale
  - Veröffentlichung: Vorrunden nur Weitergekommene; Finale unter RJS geschlossene Wertung nach jedem Tanz; AJS darf Ränge und Scores zeigen, nie einzelne Wertungsrichter; nach Turnierende müssen die Einzelwertungen aller Runden sichtbar sein
- Zahl der Wertungsrichter (Rule C.3)
  - Mindestens 7: World/Continental Championships, Open World und Open Continental Championships, World Open, International Open, World Cups
  - Mindestens 5: Sub-Continental Championships, International Invitational, Continental Cups
  - Mindestens 3: Team Matches
  - Für "WDSF Open" ohne Zusatz nicht gefunden (Rule C.3 lesen)
- Lifts verboten (E.6), Chairperson darf disqualifizieren
- Unterschiede für die Software (Kurzliste)
  - Altersgruppen: keine Hauptgruppe II und Gold/Diamond; Namen Juvenile/Youth/Adult
  - Wertungssystem: TSO nur Kreuze + Skating (Majorität/Platzwertung); WDSF zusätzlich AJS
  - Rundenablauf: WDSF fordert mindestens Halbfinale ab 7 Paaren, TSO nutzt Kreuzvorgabetabelle (Vorrunde/Zwischenrunden nach Paarzahl)
  - Mehr als 60 Paare: nur 4 Tänze in frühen Runden (WDSF); in der TSO nicht gefunden
  - Wertungsrichterzahl: mindestens 7 bei WDSF-Hauptturnieren; TSO 9 bei DM
  - Rundenpausen: WDSF 20 min, TSO 10 min
  - Syllabus: Juvenile haben ein einheitliches eingeschränktes Syllabus (E.5.2); in der TSO gilt WDSF-Schrittbegrenzung für E, D, C (3.5)

## Nicht gefunden / unsicher
- Kein Versionsdatum der TSO auf der Seite; "stand" in der JSON ist das Abrufdatum 2026-12-19
- TSO-Teile nicht gelesen: A, B, E, G (Formation), I, J, K, L, M, N, O, P, Anhänge 1, 3, 4, 6, 7, 8 (nur Treffer-Suche); F Teil II und III nur überflogen. Solo, Synchro Duo, Formation, Mannschaft deshalb nicht in der JSON
- Welche Turniere die Software für "Einzel" überhaupt anbietet, ist offen (Einzeltanzwettbewerbe, Einladungsturniere)
- Kombination: Tanzreihenfolge in der TSO nicht ausdrücklich gefunden; Standard vor Latein ist Annahme
- Wertungsrichterzahl "5 oder 3" bzw. "7 oder 5": die JSON trägt das Minimum; Entscheidung über 3 oder 5 liegt beim Genehmigenden
- Aufstiegstabelle Anhang 5: Lesart der Zahlen (Platzierungen/Punkte) ungeprüft; keine Tabelle für Unter 21, Senioren Gold/Diamond, Kombination, E-Klasse
- Aufstieg D nach C: die Tabelle beginnt bei "Aufstieg in C"; ob D→C dazugehört, ist nicht gesondert angegeben
- Abstiegsregeln (F Teil I 7.3): "laut Bestimmungen der Sportkommission", keine Zahlen auf der TSO-Seite
- WDSF: "Redance" im Regeltext 2026 nicht gefunden; Stichrunde/Tiebreak nur über Skatingsystem (Rules 5 bis 11, Dokument "The Skating System", nicht gelesen)
- WDSF: Judging-Systems-Overview 2026, Skating-Dokument, Management-Dokument für Wettbewerbsabläufe, Rules 2027 nicht gelesen
- WDSF "Open"-Wertungsrichterzahl nicht eindeutig geklärt

## Korrektur nach Rückmeldung aus der Praxis (2026-12-19)

- Offenes Turnier (OT): `wertungsrichterMin` auf 3 gesetzt. Laut Nutzer sind 3 Wertungsrichter beim OT in der Praxis üblich; auch das Beispielturnier (OT, 2016) hat 3.
- Die erste Lesart „mindestens 5" (Teil D 8.1.4.2) passt dazu nicht und ist am TSO-Text noch einmal zu prüfen (vermutlich gilt dort „5 oder 3" bzw. eine Ausnahme nach Turnierart/Startklasse).

## Regelkern Sonderfälle (gelesen 2026-12-19, Teile C, D, F Teil I, Anhang 2, 4, 5)

Umsetzung in `src/kern/qualifikation.*`, `gesamtergebnis.*`, `sonderfaelle.*`, `aufstieg.*`, `abschluss.*`; Abnahme in `docs/abnahme-kleines-turnier.md`.

- Qualifikation bei Gleichstand (`analysiereSchnitte`, `pruefeSchnittwahl`)
  - F I 6.5.4.1: mindestens die Hälfte der Paare der vorigen Runde; ausgesetzt für die Endrunde nach der zweiten Zwischenrunde und nach Platzgleichheit am Teiler (6.5.4.3)
  - F I 6.5.4.3: Platzgleichheit am Teiler → alle Platzgleichen weiter, nächste Runde mit ursprünglichem Teiler
  - F I 6.5.4.4: Endrunde mit 6; Platzgleichheit bis 7 nach einer Zwischenrunde → 7 Pflicht („muss"); nach Vorrunde bis 12 Paare → 7 möglich („kann"); Vorrunde 11/12 Paare und Gleichheit bis 8+ → Zwischenrunde (sinnvoll 9 oder 10); nach zweiter Zwischenrunde → größtmögliche Endrunde bis 6
  - F I 6.5.4.5: internationale und Einladungsturniere → Turnierleiter entscheidet, Endrunde 3 bis 7
  - F I 6.5.1.1: höchstens 2 Zwischenrunden, ab 49 Paaren 3, ab 97 Paaren 4 (TSO 2027: ab 80)
  - D 4.5.1/4.5.2: Turnierleiter entscheidet über Zwischenrunden und Paarzahl; C 16.3.2 (2026: C 16.2): Entscheidungen mit Begründung in den Turnierbericht
  - Nicht geregelt (→ „Turnierleitung"): Gleichheit bis 7 nach Vorrunde mit mehr als 12 Paaren; Gleichheit bis 8+ nach der ersten Zwischenrunde oder nach Vorrunden ≠ 11/12 Paare
- Plätze und Gesamtergebnis (`setzeGesamtergebnis`)
  - F I 6.8.1 Kreuzsumme, 6.8.2/Anhang 2 Skating, 6.8.4 Gleichstand nach Skating = geteilt
  - C 16.2.2 (2026: C 16.1): Ergebnis der Ausgeschiedenen nach jeder Runde aushängen
  - C 19.1: Disqualifikation nach einer Runde → ohne Platz, Status D, ans Ende der zuletzt getanzten Runde, Ergebnisermittlung als hätte das Paar nicht teilgenommen; keine Punkte für und an das Paar
- Stichrunde (`pruefeStichrunde`, `werteStichrunde`)
  - F I 6.5.6.1 (2026: 6.5.5.x): Pflicht nur bei Platzgleichheit in Vor-/Zwischenrunden zur Ermittlung meisterschaftsberechtigter Paare; 6.5.6.2 in allen Turniertänzen; 6.7.5 Platzwertung wie Endrunde; 6.5.6.3 bleibt nach Skating Gleichstand → geteilt; 6.5.6.4 der vor der Stichrunde geteilte Platz gilt als errungen (Lesart: Ergebnisplatz bleibt geteilt, die Stichrunde entscheidet nur die Berechtigung)
  - Endrunde: Anhang 2 Regel 11 überlässt Stichrunde oder Preisteilung dem Veranstalter, F I 6.8.4 sagt „geteilt" → umgesetzt: geteilt, keine Stichrunde
  - Redance: in TSO-Teilen C, D, F, Glossar und Anhängen 1 bis 8 (Volltextsuche „Redance", „Hoffnungsrunde") nicht gefunden → nicht Teil eines DTV-Einzelturniers
- Paar fällt aus (`trageAusfallIn…`, `pruefeEndrundeMitAusfaellen`, `ergebnisvermerk`)
  - F I 6.7.4: Vor-/Zwischenrunde, Nichtantreten oder vorzeitiger Abbruch eines Tanzes → kein Kreuz
  - F I 6.7.5: End-/Stichrunde → schlechteste Wertung im Tanz
  - Aufgabe und Verletzung unterscheidet die TSO nicht
  - C 12.5: unentschuldigtes Fehlen nach Startmeldung = Verstoß (Turnierbericht, C 16.3.2 (2026: C 16.2))
  - F I 6.7.2: Lift „L"; in der Endrunde wie schlechteste Wertung; Mehrheit der WR → Turnierleiter muss disqualifizieren
- Wertungsgericht (`pruefeWertungsgericht`, `pruefeWertungsrichterAusfall`, `pruefeKreuzzahl`)
  - D 8.1.4.2: offene Turniere fünf WR; D 8.1.8 andere ungerade Zahl nur mit Genehmigung (LTV-Sportwart/Chairperson) → Start gesperrt, bis sie bestätigt ist
  - D 8.1.1, 8.1.2 (DM, DC, RLT, DM Solo): D 8.1.8 gilt dort nicht → weniger als vorgesehen sperrt den Start
  - D 8.1.9 (Formation, Solo-Formation): ungerade Zahl sperrt den Start, jede andere gerade nur mit Genehmigung
  - D 4.4: Ersatz-WR nur bei Turnierbeginn; D 8.2: kein Austausch während des Turniers; Ausfall während des Turniers nicht geregelt; D 6.2: Einsatz von Ersatz-WR gehört zu den Kompetenzen der Chairperson, wer ohne sie entscheidet, steht in Teil D nicht (Profi-Turniere: O 15.2.7, der TL)
  - D 8.3.3: ab fünf WR genau einmal zwei eines Vereins, wenn kein Paar des Vereins startet; D 11.10: WR tanzt am selben Tag nicht (nur DTV-Turniere; bei WDSF Hinweis auf die Befangenheit, Rules C.4.5)
  - F I 6.7.3: WR kreuzt je Tanz exakt so viele Paare, wie weiterkommen sollen (D 5.6: Beisitzer nicht verantwortlich, Software warnt)
- Aufstieg (`berechneAufstieg`, `regelwerk/dtv-aufstieg.json`)
  - F I 7.1.1 nur Turniere I. Ordnung; Turnierrang aus F I 4.2 bis 4.15 (OT, LM, GM, RLT, DM, DC, IT: I. Ordnung; ET, EL: II. Ordnung; RM ohne Angabe)
  - 7.1.2 geteilter Platz zählt mit dem besseren; 7.1.5 je geschlagenem, nicht platzgleichem Paar 1 Punkt, höchstens 20, S-Klasse keine Punkte
  - Anhang 5: Zellen im Seitenquelltext als `7 x 1-6<P>100` → 7 Platzierungen unter Plätzen 1 bis 6, 100 Punkte (frühere Unsicherheit der Lesart damit geklärt); Spalte „Aufstieg in Klasse C" gilt für Paare der D-Klasse
  - Mindestpunktzahl 2 für eine Platzierung: nur für Altergebnisse bis 2022/2024, nicht abgebildet
- Abschluss (`offenePunkteZumAbschluss`)
  - C 16.3.2 (2026: C 16.2) Turnierbericht; D 7.2 Unterschriften bei papierhafter Durchführung; C 16.6.1 (2026: C 16.3.1) Wertungszettel binnen drei Tagen einsenden (entfällt nur bei vollständiger ESV-Übertragung); C 16.2.1 (2026: C 17.3)/D 4.5.4 Bekanntgabe der Qualifizierten; D 5.5.5 Eintragung von Ergebnissen, Plätzen, Punkten

## WDSF-Ergebnis-API (gelesen 2026-12-19)

- Quelle: https://github.com/jaykay-design/WDSF-API/wiki (17 Wiki-Seiten, Stand letzte Änderung 2026-12-13); nur die Doku gelesen, keine Anfrage an WDSF-Server.
- Zusammenfassung, Feldtabellen, Ablauf und Abgleich mit dem Modell: `docs/schnittstelle-wdsf.md`.

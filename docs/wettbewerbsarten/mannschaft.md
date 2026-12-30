# Regelanalyse: Mannschaftswettbewerbe (DTV TSO 2027, WDSF CR 2027)

Stand: 2026-12-20. Grundlage: Textauszug der TSO, gültig ab 01.01.2027 (Stand Dezember 2026), und der WDSF Competition Rules 2027.
Die Mannschaft nach TSO ist nicht umgesetzt. Der WDSF Team Match ist es (`wdsf-weitere-disziplinen.md`). Was nicht in den Quellen steht, ist als **offen** markiert. Schlüsse, die nicht wörtlich dastehen, sind als **Ableitung** markiert.

## 1. Fundstellen

### DTV TSO 2027
- TSO H 1–15 „Regeln für Mannschaftswettbewerbe“ (S. 113–114): einzige eigene Regelung, sehr knapp.
  - H 1.1 Zusammensetzung
  - H 2–6 Startgruppen, -zugehörigkeit, Startklassen, Turnierarten, Turniertänze: jeweils „wie Einzelwettbewerbe“
  - H 7.1 Internationale Länderkämpfe, H 7.2 Mannschaftskämpfe
  - H 8 Zulassung der Paare
  - H 9 Turnierflächen
  - H 10 Rundenabwicklung (Runden, Auslosung, Endrunde, Stichrunden)
  - H 11 Wertungssystem
  - H 12 Ergebnisermittlung
  - H 13/14 Auf- und Abstieg: keine Bestimmungen
  - H 15 Turnierkleidung wie Einzel
- Glossar „Ziffernwertung“ (S. 12): Definition des Wertungssystems, ausdrücklich für Mannschafts- und Breitensportwettbewerbe.
- Weitere Stellen außerhalb von Teil H:
  - C 11.2.2: Wertungsgericht für Länderkämpfe und Mannschaftswettbewerbe mit DTV-Beteiligung lädt der DTV-Sportwart ein.
  - C 11.4.1 / 11.4.2: Einladung der Mannschaften über den Verein (DTV-Sportwart bzw. LTV-Vorstand).
  - C 15.1.6: Turnierprogramm nennt Paaraufstellungen und Mannschaftskapitäne.
  - C 16.2.2: Pflicht zur schriftlichen Ergebnisbekanntgabe mit geschlagenen Teilnehmenden gilt nur für Paar, Solo, Duo, Synchro Duo (Mannschaft nicht genannt).
  - C 16.3.1: Mannschaftskapitäne dürfen nach Turnierende die Wertungstabelle einsehen.
  - C 17.1: Vorverlegen des Beginns nur, wenn alle Mannschaften startbereit sind.
  - D 4.5.3: Turnierleiter entscheidet über die Zahl der Mannschaften für Zwischen- und Endrunde.
  - D 8.1.6: drei Wertungsrichter oder ein neutraler Wertungsrichter bei Länderkämpfen und Mannschaftskämpfen.
  - E 6.1: Definition „Paar“ (Partner und Partnerin) gilt auch für Mannschaftswettbewerbe Standard/Latein.
  - F I 4.16: Turniertitel (über H 7.2.6 für alle Mannschaftskämpfe).
  - F I 6.7.5: nennt Mannschaftswettbewerbe beim Wahlrecht offene/geschlossene Platzwertung der Endrunde (siehe Widerspruch in Abschnitt 7).
- Hinweis: Teil I 8 und 11 („Mannschafts-ID“, „Mannschaftsaufstellung“) betreffen Formationen/Small Groups, nicht Teil H.

### WDSF CR 2027
- Rule G.1 International Team Matches (S. 53): Turnierarten, Einladung, Definition der Mannschaft, Kosten.
- Rule G.2 Marking: Wertung und Ergebnis.
- Rule G.3 Competition Dress: nach WDSF-Kleiderordnung.
- Rule A.2.1: Regeln gelten auch für Team Matches.
- Rule B.1.1.3: „Team competitions“ als eigene Wettbewerbsart.
- Rule C.3.3: mindestens drei WDSF-Wertungsrichter bei genehmigten Team Matches.
- Rule E.4.6 a) und E.9.3 a): Team Matches sind von der Mindestzahl von vier Mitgliedsverbänden für „International“ ausgenommen.

### Projekt
- ESV kennt die Wettbewerbsart „Mannschaft“ mit Wertungstyp „M“ (Mannschaftspunkte): `docs/schnittstelle-esv.md`.
- Heute ausdrücklich nicht abbildbar: `src/esv/zuordnung.cpp` (`wertungstyp`), `src/esv/ergebnis.cpp`.

## 2. Teilnehmer: Aufbau einer Mannschaft

### DTV
- Eine Mannschaft besteht aus Paaren (H 1.1).
- Paare verschiedener Startgruppen und Startklassen dürfen gemischt werden (H 1.1).
- Startgruppen, Startklassen, Turnierarten, Tänze richten sich nach den Einzelregeln (H 2–6).
- Internationaler Länderkampf (H 7.1):
  - Startklassen: S, Masters S, Jugend A.
  - Turnierarten: S und Jugend A Standard, Latein oder Kombination; Masters S nur Standard.
  - Eine Mannschaft je Nation, mindestens vier Paare (H 7.1.4).
  - Paare kommen aus Zwischen- und Endrunde der letzten Deutschen Meisterschaften; Nominierung durch DTV-Sportwart, bei Jugend durch DTV-Jugendwart (H 7.1.5).
- Mannschaftskampf (H 7.2):
  - Startklassen: „ohne Bestimmung“.
  - Turnierart und Startberechtigung: nach Turnieranmeldung; Zulassung nach Einladung.
  - Paarzahl je Mannschaft: **offen** (keine Vorgabe).
- Jedes Paar braucht eine gültige Jahreslizenz für Einzel in Startgruppe und Turnierart und legt die ID-Karte vor (H 8.2).
- Nur Paare der angemeldeten Startklassen sind startberechtigt (H 8.1).
- Mannschaftskapitän: wird im Turnierprogramm genannt (C 15.1.6); Aufgaben nur Einsicht in die Wertungstabelle (C 16.3.1).
- Höchstzahl der Paare: **offen**.
- Ersatzpaare, Auswechseln während des Turniers: **offen**, Teil H regelt nichts.
  - Ableitung aus H 10.1.3: Innerhalb einer Runde dürfen die gegeneinander tanzenden Paare zwischen den Tänzen nicht wechseln. Ob zwischen Runden gewechselt werden darf, bleibt offen.
- Reihenfolge/Rangfolge der Paare innerhalb der Mannschaft: **offen**.

### WDSF
- Mindestens vier Paare je Mannschaft, ausgewählt nach der Rangliste des Mitgliedsverbands (G.1.1 c).
- Aufstellung darf während des Wettbewerbs nicht geändert werden (G.1.1 c) – also kein Ersatz während des Wettkampfs.
- Höchstzahl: **offen**.

## 3. Turnierformen und Ablauf

### DTV
- Turnierformen: Internationaler Länderkampf (H 7.1) und Mannschaftskampf (H 7.2), beide Turnierrang II. Ordnung.
- Turniertitel nach F I 4.16 (H 7.2.6).
- Turnierfläche: Länderkampf mindestens 180 m², keine Seite unter 12 m; sonst keine Vorgabe (H 9).
- Runden (H 10.1.1):
  - Endrunde Pflicht.
  - Optional eine Vorrunde.
  - Höchstens zwei Zwischenrunden.
  - Formulierung „soll“: Abweichung nicht ausgeschlossen.
- Jede Runde ohne Unterbrechung (H 10.1.2).
- In allen Tänzen tanzen immer dieselben Paare gegeneinander (H 10.1.3).
- Vor- und Zwischenrunde: Mannschaften werden in möglichst gleich große Gruppen gelost, unter Aufsicht des Beisitzers (H 10.2).
- Auswahl für Zwischen- und Endrunde: „keine Bestimmungen“ (H 10.3, H 11.3).
  - Turnierleiter entscheidet über die Zahl der Mannschaften (D 4.5.3).
  - Nach welchem Maßstab weiterkommt (Rang der Summe in der Gruppe?): **offen**.
- Endrunde: höchstens sechs Mannschaften (H 10.4).
- Stichrunden unzulässig; bei Platzgleichheit geteilter Platz (H 10.5).
- Tänze: wie Einzel (H 6), also die Tänze der Turnierart (Standard 5, Latein 5, Kombination 10).
  - Ob bei Mannschaftskampf weniger Tänze erlaubt sind: **offen** (Turnieranmeldung könnte es festlegen, steht aber nicht da).
- Wer tanzt gegen wen:
  - Fest steht nur: Die „jeweils gegeneinander startenden Paare“ bilden die Vergleichseinheit (H 12.1), über alle Tänze gleich (H 10.1.3).
  - Wie die Begegnungen gebildet werden (z. B. Paar 1 gegen Paar 1 jeder Mannschaft, Auslosung, Ranglistenplatz): **offen**.
  - Wie viele Paare je Begegnung auf der Fläche stehen: **offen**.
    - Ableitung: Die Skala 1–3 mit Halbstufen passt zu Begegnungen von zwei oder drei Paaren; belegt ist das nicht.
  - Ob in der Endrunde alle sechs Mannschaften gleichzeitig oder paarweise gegeneinander antreten: **offen**.
- Ergebnisbekanntgabe nach jeder Runde: C 16.2.2 nennt Mannschaft nicht; Bekanntgabe der Qualifizierten gilt nach C 16.2.1 allgemein.

### WDSF
- Turnierarten: Standard (LW, TG, WW, SF, QS) oder Latein (SB, CC, RB, PD, JV) (G.1.1 a). Kombination nicht vorgesehen.
- Nur nach Absprache zwischen Mitgliedsverbänden; höchstens einmal jährlich im selben Land zwischen denselben Verbänden (G.1.1 b).
- Runden, Gruppen, Endrunde: **offen**, G regelt nichts davon.
- In allen Tänzen dieselben Paare gegeneinander, kein Tausch (G.2.3).

## 4. Wertungsgericht und Ergebnisermittlung

### Wertungsgericht
- DTV: drei Wertungsrichter oder ein neutraler Wertungsrichter (D 8.1.6).
  - Was „neutral“ hier genau heißt (z. B. keiner der beteiligten Nationen/Vereine): **offen** in den gelesenen Stellen.
- DTV: Einladung durch DTV-Sportwart bei DTV-Beteiligung (C 11.2.2).
- WDSF: mindestens drei WDSF-Wertungsrichter (C.3.3).

### Wertungssystem DTV
- Ziffernwertung (Glossar): absolutes System, nicht relativ wie Skating.
- Vor- und Zwischenrunde: geschlossene Ziffernwertung (H 11.1).
- Endrunde: offene Ziffernwertung nach jedem Tanz (H 11.2), also Anzeige der Wertungen je Tanz.

### Rechenregel (H 12, Glossar)
1. Je Begegnung (Paare, die gegeneinander tanzen) und je Tanz gibt jeder Wertungsrichter jedem Paar eine Ziffer aus {1; 1,5; 2; 2,5; 3} (H 12.1).
2. 1 ist die beste Wertung, 3 die schlechteste (H 12.1, Glossar).
3. Gleiche Ziffern für mehrere Paare sind erlaubt, jede Ziffer beliebig oft (H 12.1, Glossar).
4. Alle Ziffern, die für Paare einer Mannschaft gegeben wurden, werden addiert (H 12.2): über alle Paare, alle Tänze, alle Wertungsrichter.
5. Das Ergebnis ist diese Summe (Glossar).
6. Platzierung: kleinere Summe ist besser.
   - **Ableitung** aus „1 ist die beste Wertung“; die Richtung steht nicht wörtlich da.
7. Gleiche Summe: geteilter Platz, keine Stichrunde (H 10.5).
   - Weitere Gleichstandsregel (z. B. Zahl der Einser, direkter Vergleich): keine. Ein Tiebreak wäre regelwidrig.

### Datenmodell (Ableitung für die Umsetzung)
- Einzelwertung: (Runde, Begegnung, Tanz, Wertungsrichter, Paar) → Ziffer in Halbschritten.
- Speicherung als ganze Zahl in Halbpunkten (2…6) vermeidet Rundungsfragen.
- Mannschaftssumme: Summe über alle Einzelwertungen ihrer Paare in der Runde.
- Zwischensummen je Tanz und je Paar sind für die offene Wertung und die Wertungstabelle nützlich, aber nicht vorgeschrieben.

### Nicht geregelt (offen)
- Ob in einer Runde alle Mannschaften gleich viele Paare stellen müssen.
  - Folge: Bei ungleicher Paarzahl wäre eine reine Summe unfair (mehr Paare → höhere Summe, also schlechter). Die TSO sagt nichts dazu.
- Ob Summen aus Vor-/Zwischenrunde in die Endrunde übernommen werden oder jede Runde neu zählt.
- Wie die Summe einer Runde die Auswahl für die nächste Runde bestimmt.
- Wie Plätze unterhalb der Endrunde vergeben werden (Ausgeschiedene der Vorrunde).
- Nicht angetretenes oder abbrechendes Paar: Für Einzel gilt „schlechteste Wertung“ (F I 6.7.5), für Mannschaft fehlt eine Regel; naheliegend wäre 3, belegt ist das nicht.
- Disqualifikation eines Paares oder einer Mannschaft.
- Umgang mit nur einem Wertungsrichter (D 8.1.6 erlaubt das): Rechnung bleibt dieselbe, nur weniger Summanden (Ableitung).
- Kombination: ob Standard- und Lateinsummen einfach addiert werden. Ableitung aus H 12.2 „alle Ziffern“: ja, belegt nicht.

## 5. Wiederverwendbar aus dem Einzelverfahren und was neu wäre

### Wiederverwendbar
- Stammdaten Startgruppen, Startklassen, Turnierarten und Tänze (H 2–6 verweisen auf Einzel) – vorhandene `wettbewerbsarten` der Regeldatei.
- Paar als Grundeinheit mit Lizenz- und ID-Prüfung im Check-in (H 8.2).
- Wertungsrichterverwaltung, Ersatz-WR, Protokoll, Turnierbericht.
- Auslosung (H 10.2) als Grundbaustein, aber auf Ebene der Mannschaften statt Paare.
- Rundenverwaltung (Vorrunde, Zwischenrunden, Endrunde) als Rahmen.
- Anzeige offener Wertung nach jedem Tanz (Endrunde, vorhandene Saalmonitor-/Moderationswege).
- Geteilter Platz als Darstellungsform.

### Nicht wiederverwendbar
- Skating (TSO Anhang 2), Majoritätssystem, Regeln 9–11: gelten für Platzwertung, hier nicht anwendbar.
- Kreuzauswertung (Vor-/Zwischenrunde Einzel): hier Ziffern statt Kreuze.
- Kreuzvorgabetabelle `regeln.runden.tabelle`, Sternchenpaare, General Look, Gleichstand an der Endrundengrenze: an Paarzahlen gebunden, für Mannschaften nicht geregelt.
- Stichrunde: ausdrücklich unzulässig.
- Aufstiegsberechnung: keine Bestimmungen (H 13).

### Neu
- Starter-Einheit „Mannschaft“ mit Name, Kapitän und Liste von Paaren (Paare aus verschiedenen Klassen/Gruppen erlaubt).
- Aufstellung je Runde: welche Paare in welcher Begegnung gegeneinander tanzen; über alle Tänze der Runde fest.
- Begegnungen bzw. Gruppen von Mannschaften je Runde (Losung unter Aufsicht des Beisitzers, zu protokollieren).
- Erfassung Ziffernwertung 1–3 in Halbschritten, geschlossen oder offen je Runde.
- Rechenverfahren „Ziffernsumme“ mit geteiltem Platz, ohne Tiebreak.
  - Für die Regeldatei: neue Verfahrenskennung, z. B. in `regeln.verfahren`, da „Rechenverfahren bleiben Code“ (`docs/regelwerk-format.md`).
- Regeldatei-Werte, die zu Daten werden könnten: Ziffernskala, Endrunde höchstens 6 Mannschaften, höchstens 2 Zwischenrunden, Mindestpaare je Länderkampfmannschaft 4, WR-Zahl 3 oder 1, Flächenmaß Länderkampf, Stichrunde „keine“.
- Wertungstabelle je Mannschaft und Einsicht für Kapitäne (C 16.3.1).
- ESV: Wertungstyp „M“ (Mannschaftspunkte); Datenformat für den Upload ist in der vorhandenen Doku nicht beschrieben (**offen**).
- Ziffernwertung ist laut Glossar auch das Verfahren für Breitensportwettbewerbe; ein gemeinsamer Rechenbaustein liegt nahe (Breitensport-Richtlinien nicht geprüft).

## 6. WDSF Team Match: Abweichungen zur TSO

- Turnierarten: nur Standard oder Latein; TSO erlaubt auch Kombination (H 7.1.2).
- Mannschaftsgröße: beide mindestens vier Paare (Länderkampf); WDSF verlangt Auswahl nach Verbandsrangliste, TSO nach DM-Ergebnis und Nominierung.
- Aufstellungswechsel: WDSF verbietet jede Änderung während des Wettbewerbs; TSO regelt das nicht ausdrücklich.
- Wertung: WDSF in **jeder** Runde offene Wertung (G.2.1); TSO geschlossen in Vor-/Zwischenrunde, offen nur in der Endrunde.
- Ziffernskala, gleiche Ziffern erlaubt, Addition: inhaltlich gleich (G.2.1, G.2.2, G.2.4).
- Gegeneinander tanzende Paare fest über alle Tänze: gleich; WDSF verbietet zusätzlich ausdrücklich den Tausch (G.2.3).
- Rundenaufbau, Auslosung, Endrundengröße, Stichrunde, Gleichstand: WDSF schweigt; TSO regelt Höchstzahl 6 und geteilten Platz.
- Wertungsrichter: WDSF mindestens drei WDSF-lizenzierte; TSO drei oder ein neutraler.
- Häufigkeit: WDSF höchstens einmal jährlich je Land und Verbandspaarung; TSO ohne solche Grenze.
- Kosten: WDSF nach Absprache der Verbände (nicht programmrelevant).

## 7. Offene Fragen

### Widersprüche
- F I 6.7.5 nennt „Mannschaftswettbewerbe“ beim Wahlrecht offene oder geschlossene **Platzwertung** der Endrunde; H 11.2 schreibt offene **Ziffernwertung** vor.
  - Vorschlag zur Klärung: H gilt als Spezialregel; F I 6.7.5 wäre dann ein Überbleibsel. Bestätigung durch DTV nötig.

### Lücken in Teil H (für die Umsetzung entscheidend)
- Wie werden die Begegnungen gebildet (wer gegen wen, wie viele Paare je Begegnung)?
- Wie viele Paare stellt eine Mannschaft in einem Mannschaftskampf, und müssen alle gleich viele stellen?
- Ersatzpaare: erlaubt, zwischen welchen Runden, Meldung an wen?
- Auswahl für Zwischen- und Endrunde: allein Ermessen des Turnierleiters oder Rangfolge der Summen?
- Werden Summen über Runden mitgenommen?
- Plätze der in Vor-/Zwischenrunde Ausgeschiedenen: nach Summe in der Gruppe, geteilt, gar nicht?
- Nicht angetretenes Paar, Abbruch, Disqualifikation: welche Ziffer bzw. Folge für die Mannschaft?
- Kombination: Addition beider Turnierarten oder getrennte Wertung?
- Bedeutung „neutraler Wertungsrichter“ (D 8.1.6).
- Ergebnisbekanntgabe: C 16.2.2 gilt nicht für Mannschaft – welche Form ist Pflicht?
- ESV-Upload für Wertungstyp „M“: Aufbau der Daten.
- Ob Tänze bei Mannschaftskämpfen per Turnieranmeldung reduziert werden dürfen.
- Ob bei Mannschaftskämpfen auch Einzel-Ergebnisse je Paar ausgewiesen werden sollen (nicht verlangt).

### WDSF
- Rundenaufbau und Gleichstand: gelten ersatzweise andere WDSF-Regeln, oder regelt das die Vereinbarung der Verbände?
- Höchstzahl der Paare je Mannschaft.

### Für das Projekt
- Lohnt der Aufwand: Mannschaftskämpfe sind selten und meist Einladungsformate; Priorität gegen Formation/Breitensport abwägen.
- Ein gemeinsamer Baustein „Ziffernwertung“ für Mannschaft und Breitensport sollte vor Umsetzung mit den Breitensport-Richtlinien (TSO Beschlüsse S. 352) abgeglichen werden.

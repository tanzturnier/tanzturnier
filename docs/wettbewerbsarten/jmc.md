# Regelanalyse Jazz und Modern/Contemporary (JMC)

Stand: 2026-12-20. Quelle: DTV-TSO gültig ab 01.01.2027 (Stand Dezember 2026), Textauszug.
Zweck: Grundlage für die JMC-Wettbewerbe in Regeldatei und Kern. Umgesetzt seit 2026-12-26 (`regelwerk/dtv-tso-2027.json` Revision 4); die dabei getroffenen Auslegungen stehen in Abschnitt 8. Die Abschnitte 5 und 7 geben den Stand vor der Umsetzung wieder.

Schreibweise der Fundstellen:
- „TSO I 17.4“ = Abschnitt I (Jazz und Modern/Contemporary), Ziffer 17.4.
- Teil I hat die Ziffern 1–32, Teil II die Ziffern 51–65. Die Ziffer zeigt also, welcher Teil gemeint ist.
- Früher hieß die Turnierart „JMD“. Das Programm schreibt überall JMC, auch in den Schlüsseln der ESV (`FormationJMC`, `JMC`, `TL-JMC`; Vorgabe des Auftraggebers vom 2026-12-26, die nächste Fassung der ESV-Anforderungen soll sie ebenso führen). Den alten Namen liest es weiter (`src/kern/jmc.h`).

## 1. Fundstellen; was regelt Teil I, was Teil II

### Abschnitt I, Teil I (Ziffern 1–32): Small Groups und Formationen
- Namensführung der Gruppen (1)
- Gruppengröße und zugehörige Personen (2)
- Startgruppen nach Alter, Wechsel der Startgruppe (3, 4)
- Ligen der Formationen, Ligabereiche, Ligazugehörigkeit (5–7)
- Mannschafts-ID, Jahreslizenz, Aufstellung im ESV-Portal (8)
- Dauer der Choreografie, Hebefiguren, Akrobatik (9)
- Musik (10)
- Turnierformen (11), kombinierte Turniere (12)
- Zulassung, Mannschaftsaufstellung, Ersatztänzer (13)
- Fläche (14), Stellproben (15)
- Turnier- und Rundenablauf, Startfolge, Auswahl (16, 17)
- Start (18), Wertungssystem (19, 20), Ergebnisermittlung (21)
- Platzziffern bei Ligaturnieren (22), Ranglisten (23)
- Auf- und Abstieg, Rückversetzung (24–27)
- Kleidung (28), Bildaufzeichnung (29)
- Startpflicht nach Qualifikation, Nachrücken (30)
- Sonderregeln für den WR-Einsatz (31), Auslandsstarts, Lizenzen Aktiver (32)

### Abschnitt I, Teil II (Ziffern 51–65): Einzelwettbewerbe Solo und Duo
- Startgruppen nach Alter, Wechsel (51)
- Startklassen: nur A (52)
- Dauer, Hebefiguren, Akrobatik (53)
- Turnierformen (54)
- Jahreslizenz und Zulassung Solo (55) und Duo (56)
- Kombinierte Startgruppen und -klassen (57)
- Fläche (58), Start (59)
- Rundenablauf, Startfolge, Auswahl, Endrundengröße, Stichrunde (60)
- Wertungssystem und Ergebnisermittlung (61)
- Auf- und Abstieg: derzeit keiner (62)
- Kleidung (63), Bildaufzeichnung (64), Auslandsstarts, Lizenzen (65)

### Weitere Fundstellen außerhalb von Abschnitt I
- TSO C 2.1: Tabelle der Turnier- und Wettbewerbsarten. JMC ist markiert für Solo und Duo (Einzelwettbewerbe) und für zwei Gruppenspalten. Im Textauszug verrutschen die Spalten; laut Teil I sind es Small Group und Formation. Vermutlich steht die JMC-Formation in der Spalte „Solo-Formation“. Am PDF prüfen.
- TSO C 2.3: Wettbewerbsarten nur in den vorgeschriebenen Startgruppen, -klassen, -ligen und Turnierformen.
- TSO C 5.1: Regionalmeisterschaften JMC schreibt das DTV-Präsidium aus.
- TSO C 12.3.2: Meldeschluss JMC 10 Tage vor dem ersten Veranstaltungstag, 23:59 Uhr. Bei Standard/Latein ist es der Dienstag davor.
- TSO C 19.1: Disqualifikation nach einer Runde gilt allgemein, auch für Small Group, Formation, Solo und Duo.
- TSO D 4.5.3: Der Turnierleiter entscheidet über die Zahl der Gruppen für Zwischen- und Endrunden.
- TSO D 5.1.1: Prüfpflichten des Beisitzers für JMC-Gruppen (Mannschafts-ID, ID-Karten, Aufstellung, WR-Lizenzen) und für JMC Solo/Duo.
- TSO D 7.1.1: Der Beisitzer sorgt dafür, dass die Mannschaftsaufstellung nach dem Turnier im ESV-Portal liegt.
- TSO D 8.1.3.1, 8.1.3.3, 8.1.4.4, 8.1.5.2: Zahl der Wertungsrichter (siehe Abschnitt 4).
- TSO D 12.2: Wertungszettel für Formationen, Small Groups, Duos und Solisten mit Punkten je Wertungsgebiet. Das widerspricht der Kreuz- und Platzwertung in Abschnitt I (siehe offene Fragen).
- TSO K 1, K 1.5: WR-Lizenz JMC/I gilt für Small Groups und Formationen, JMC/II für Solo und Duo.
- TSO J 1.2: eigene Turnierleiter-, Beisitzer- und Chairperson-Lizenz JMC.
- TSO Anhang 2 (Majoritäts- und Skatingsystem): Laut Vorwort entsprechen die Regeln 5 bis 9a dem Majoritätssystem.
- TSO Anhang 8: Pilotprojekt DM Hauptgruppe II Solo/Duo, beschlossen für 2023 bis 2026.
- Glossar: Kreuzevergabe, Majoritätssystem, Skatingsystem.

## 2. Wettbewerbsarten, Teilnehmerzahlen, Altersgruppen, Ligen/Klassen

### Wettbewerbsarten (TSO C 2.1, I Teil I, I Teil II)
- Solo: ein Tänzer
- Duo: zwei Tänzer, die Partnerschaft ist im ESV-Portal eingetragen (I 56.2.1). Gleichzeitig nur ein Duo je Person (I 56.2.4).
- Small Group: 3 bis 7 startende Tänzer (I 2.1)
- Formation: 6 bis 12 startende Tänzer (I 2.1)
- Kein Paartanz, keine Tanzfolge. Je Runde zeigt jeder Starter eine einzige Choreografie zu eigener Musik.
- Synchro Duo und Mannschaft gibt es in JMC nicht.

### Gruppengröße und Umfeld (I 2.2)
- Small Group: bis 7 Startende, 2 Ersatztänzer, bis 2 Betreuer, zusammen höchstens 11 Personen
- Formation: bis 12 Startende, 4 Ersatztänzer, bis 4 Betreuer, zusammen höchstens 20 Personen
- Ersatztänzer nur vor Beginn einer Runde, namentlich bei der Turnierleitung gemeldet. Der Einsatz kommt in die Mannschaftsaufstellung und ins ESV-Portal (I 13.4).
- Antreten dürfen nur Tänzer, die bis Donnerstag 23:59 Uhr im ESV-Portal aufgestellt sind. Bei internetbasierter Turniersoftware gilt Mitternacht vor dem Turnier (I 8.2).

### Startgruppen Small Group/Formation (I 3)
- Stichtag ist jeweils der Beginn des Kalenderjahres, in dem das Wettkampfjahr beginnt.
- Kinder: 12. Lebensjahr noch nicht vollendet
- Jugend: 16. Lebensjahr noch nicht vollendet
- Hauptgruppe: ohne Altersgrenze
- Hauptgruppe II: alle Teilnehmer haben das 30. Lebensjahr vollendet
- Wechsel nur zum nächsten Wettkampfjahr und nur aufwärts (I 4.1, 4.2)
- Hauptgruppe II mit Jahreslizenz darf auch in der Hauptgruppe starten (I 4.4)

### Startgruppen Solo/Duo (I 51)
- Kinder: unter 12 (am Stichtag nicht vollendet)
- Junioren I: unter 14
- Junioren II: unter 16
- Hauptgruppe: ohne Grenze
- Hauptgruppe II: 30 vollendet
- Die Gruppen weichen von Teil I ab: Junioren I/II statt Jugend.
- Wer das Höchstalter erreicht, wechselt zum nächsten Wettkampfjahr (I 51.6).
- Wechsel in die Hauptgruppe II und zurück nur auf Antrag bis 15. Januar (I 51.7, 51.8).
- Hauptgruppe II darf auch in der Hauptgruppe starten (I 55.2.1, 56.2.2).

### Startklassen Solo/Duo (I 52)
- Alle Startgruppen haben nur die Klasse A (I 52.1).
- Jeder beginnt in A (I 52.2).
- Ein Duo richtet sich nach der höchsten Duo-Klasse eines Partners (I 52.3). Praktisch belanglos, solange es nur A gibt.
- Solo kann nach Geschlecht getrennt ausgeschrieben werden. Kombiniert ist möglich, die Ergebnisse werden aber getrennt ermittelt (I 52.5).

### Ligen Formationen (I 5–7)
- Kinder: Landesliga, Verbandsliga
- Jugend: Landesliga, Verbandsliga
- Hauptgruppe: Landesliga, Verbandsliga, Oberliga, Regionalliga, 2. Bundesligen (zwei), 1. Bundesliga
- Hauptgruppe II: Landesliga, Verbandsliga
- Höchstzahlen: Landes- und Verbandsliga 15, Ober- und Regionalliga 12, 2. Bundesliga 12, 1. Bundesliga 10 Formationen
- Eine Verbandsliga gibt es nur, wenn in der Landesliga mindestens sechs Formationen bleiben (I 5.1.2, 5.2.2, 5.4.2).
- Jede Formation beginnt in der niedrigsten Liga ihres Ligabereichs (I 6.1).
- Ligabereiche: Landes- und Verbandsligen auf Landesebene, Oberligen auf Bereichsebene, Regional- und Bundesliga nach Bestimmung des SAS (I 7)
- Small Groups haben keine Ligen. Sie starten nach Startgruppe bei offenen Turnieren und Meisterschaften (I 11.5–11.8).

### Zulassung (I 8, 13, 55, 56)
- Gruppe: Mannschafts-ID und gültige Jahreslizenz (I 8.1)
- Solo/Duo: Jahreslizenz je Tänzer (I 55.1.1, 56.1.1)
- Nur die im ESV-Portal ausgewiesene Liga, Startgruppe und Klasse (I 13.2, 55.2.1, 56.2.2)
- Vereinsbindung: innerhalb von SG/Formation nicht für verschiedene Vereine (I 13.6), ebenso innerhalb von Solo/Duo (I 55.2.3, 56.2.5)
- Jedes Mitglied tanzt in nur einer Small Group bzw. Formation (I 13.7).
- Startruhe vier Monate nach Vereinswechsel, Solo/Duo (I 55.2.4, 56.2.6)

## 3. Turnierformen und Rundenablauf

### Turnierformen Formationen (I 11.1–11.4)
- Internationale Meisterschaft: Bundesliga Haupt- und Jugendgruppe, I. Ordnung, Startrecht laut Weltverband
- Deutsche Meisterschaft und Regionalmeisterschaft: I. Ordnung, laut Sportkommission
  - Kinder und Jugend: Qualifikation über RM Nord und Süd, je die ersten sieben fahren zur DM (I 11.2.4.1, 11.2.4.2). Startplätze je Gebiet sind fest aufgezählt.
- Ligaturnier: Landes- bis Bundesliga, I. Ordnung
- Einladungsturnier: II. Ordnung, laut Turnieranmeldung

### Turnierformen Small Groups (I 11.5–11.8)
- Offenes Turnier (I. Ordnung)
- Regionalmeisterschaft, Deutsche Meisterschaft, Internationale Meisterschaft (alle I. Ordnung)

### Turnierformen Solo/Duo (I 54)
- Internationale Meisterschaft (I. Ordnung)
- Deutsche Meisterschaft: Kinder, Junioren I, Junioren II, Hauptgruppe (I 54.2.1)
  - Kinder: alle mit Jahreslizenz
  - Übrige Gruppen: höchstens 24 Starter. Dazu gehören die Plätze 1–4 jedes regionalen Qualifikationsturniers und 8 Starter aus dem nationalen Qualifikationsturnier, zuzüglich nicht vergebener regionaler Plätze. Wer schon regional qualifiziert ist, wird national übergangen. Frei werdende DM-Plätze werden nicht nachbesetzt. I 21.3 gilt (I 54.2.3).
  - Hauptgruppe II: nur als Pilotprojekt 2023–2026 (Anhang 8)
- Qualifikationsturnier regional/national: Junioren 1, Junioren 2, Hauptgruppe (I 54.3)
- Einladungsturnier (II. Ordnung), offenes Turnier (I. Ordnung)
- Ein offenes Turnier braucht in jeder Startgruppe mindestens drei Starter (I 54.5.4).

### Kombinierte Turniere
- Formationen: Startgruppen eines Ligabereichs in Landes- und Verbandsliga können zusammen tanzen. Zulässig sind Kinder+Jugend oder Jugend+Haupt. Plätze und Platzziffern werden getrennt ermittelt (I 12).
- Solo/Duo: Startgruppen derselben Klasse oder Klassen zusammen. Plätze und „Aufstiegspunkte“ werden getrennt ermittelt (I 57).

### Rundenablauf Small Group/Formation (I 16, 17)
- Vorrunde und Endrunde, bei Bedarf eine oder mehrere Zwischenrunden (I 16.1.2)
- Jede Runde ohne Unterbrechung (I 17.1)
- Bis 7 Starter: Vorrunde und Endrunde mit allen. Der DTV-Beauftragte JMC oder die Chairperson kann auf die Vorrunde verzichten (I 17.9).
- Weiterkommen (I 17.4, 17.5):
  - Weiter kommt, wer die Majorität der Kreuze hat, also von mehr als der Hälfte der WR ein Kreuz. Die Mehrheitsgrenze ist abgeleitet aus Glossar und Anhang 2. Eine Zahl wie „4 von 6“ nennt nur die Std/Lat-Formation (G I 15.3.2).
  - Bis 7 mit Majorität: sie tanzen die Endrunde.
  - Mehr als 7 mit Majorität: es folgt eine (weitere) Zwischenrunde.
- Mindest- und Höchstgrößen (I 17.3):
  - Zwischen- und Endrunde: mindestens die Hälfte der Vorrunde
  - Endrunde: mindestens 3, höchstens 7
- Platzierungsrunde, nur Formationen bei Ligaturnieren (I 17.1, 17.4):
  - Die in der Vorrunde Ausgeschiedenen tanzen ihre Plätze aus.
  - Sie entfällt, wenn eine Zwischenrunde getanzt wird.
  - Sie entfällt, wenn nur eine Formation ausscheidet.
- Ohne Platzierungsrunde gilt die Summe der Kreuze der zuletzt getanzten Runde (I 17.4–17.6). Das betrifft:
  - Small Groups
  - Formationen nach einer Zwischenrunde
  - Formationen, die nicht bei einem Ligaturnier tanzen. Abgeleitet: I 17.1 nennt die Platzierungsrunde nur für Ligaturniere.
- Stichrunde nur bei Deutschen Meisterschaften um Platz 1 und 2 und bei Qualifikationsturnieren (I 17.8)
- Formationsturniere werden nicht geschachtelt. Ausnahmen entscheiden Gebiets- bzw. DTV-Beauftragter (I 16.2).
  - Die Regelprüfung im Zeitplan gibt einen Hinweis, wenn auf derselben Fläche zwischen zwei Runden ein anderes Turnier tanzt. Siegerehrungen und freie Blöcke zählen nicht.
  - „Optimieren“ hält die Runden beieinander. Ist ein Turnier schon geschachtelt, kann das genehmigt sein und bleibt möglich.
  - Annahme: gilt nur für Formationen, nicht für Small Groups.
- In Ausnahmefällen, etwa aus Jugendschutzgründen, sind Abweichungen vom Ablauf zulässig (I 16.1.4).

### Rundenablauf Solo/Duo (I 60)
- In der Regel eine Endrunde, ggf. mit Vorrunde und höchstens zwei Zwischenrunden (I 60.1)
- Jede Runde ohne Unterbrechung (I 60.3)
- Jede Zwischen- und Endrunde hat mindestens die Hälfte der Vorrunde. Ausnahme: die Endrunde nach einer zweiten Zwischenrunde (I 60.5.1).
- Rundeneinteilung nach Starterzahl, wenn möglich (I 60.5.1):
  - 48–24–12–6 oder 36–24–12–6
  - bei kleineren Feldern zusätzlich 18–12–6, 15–10–6, 13/14–9–6
- Gleichstand an der Schnittgrenze: alle Gleichplatzierten kommen weiter. Danach geht es mit dem ursprünglichen Teiler weiter, auch unter der Hälfte. Die Kreuzvorgabe folgt entsprechend (I 60.5.2).
- Endrundengröße (I 60.5.3):
  - Regelgröße 6, wenn mindestens 6 am Start sind; unter 6: alle
  - Gleichstand bis Platz 7 nach mindestens einer Zwischenrunde: Endrunde mit 7
  - Gleichstand bis Platz 7 nach einer Vorrunde mit höchstens 12: sofort Endrunde mit 7 ist zulässig
  - Gleichstand bis Platz 8 oder weiter: so viele wie möglich, höchstens 6
  - Die Halbregel bleibt, außer bei Gleichstand nach I 60.5.2.
- Gegenüber Std/Lat (F I 6.5.4.4) fehlen zwei Punkte:
  - die Pflicht-Zwischenrunde nach einer Vorrunde mit 11 oder 12 Startern
  - die Bedingung „nach zweiter Zwischenrunde“ beim Gleichstand bis Platz 8
- Stichrunde nur bei DM um Platz 1 und 2 und bei Qualifikationsturnieren (I 60.6.1)
- Abweichungen in Ausnahmefällen zulässig (I 60.2)

### Startreihenfolge
- Formationen: Die Startfolge wird in jeder Runde unter Aufsicht des Beisitzers ausgelost (I 17.2).
- Small Groups, Solo und Duo (I 17.2, 60.4.1):
  - Vor dem Turnier wird die Reihenfolge der Startliste ausgelost.
  - Runde 1 läuft aufsteigend ab der niedrigsten Startnummer.
  - Runde 2 läuft absteigend ab der höchsten Startnummer der Verbliebenen.
  - Für weitere Runden heißt es nur „fortfolgend“. Gemeint ist vermutlich ein Wechsel aufsteigend/absteigend (offen).
- Startnummer während des ganzen Starts sichtbar (I 18.3, 59.3)
- Der Start beginnt mit dem Betreten der Fläche (I 18.1, 59.1).

### Zeiten (nur Dokumentation, keine Wertung)
- Small Group: 2:30–3:00 (I 9.1)
- Formation: 3:00–4:00, Kinder 2:30–3:00 (I 9.1)
- Solo/Duo: 1:45–2:15 (I 53.1)
- Auftritt und Abgang ohne Musik: höchstens 20 s bei Gruppen (I 9.1.1), 10 s bei Solo/Duo (I 53.2)
- Verstöße ahndet die Sportkommission nach ihren Bestimmungen (I 9.4, 53.5). Wie, steht nicht in der TSO.

## 4. Wertungsgericht und Ergebnisermittlung

### Zahl der Wertungsrichter (TSO D 8.1)
- DM und Qualifikationsturniere JMC: 7 oder 5. Bis zu zwei ausländische WR auf Vorschlag des DTV-Beauftragten (D 8.1.3.1).
- Regionalmeisterschaften: 7 oder 5 (D 8.1.3.3). Das gilt allgemein, also auch für JMC.
- Sonstige JMC-Turniere: 5 (D 8.1.4.4)
- Einladungsturniere allgemein: 5 oder 3 (D 8.1.5.2). Ob das bei JMC vor D 8.1.4.4 geht, ist offen.
- Immer ungerade Zahl. Anders als bei der Std/Lat-Formation gibt es keine Teilung in obere und untere WR.
- Lizenz: JMC/I für SG/Formation, JMC/II für Solo/Duo (K 1, K 1.5). Bei internationalen Meisterschaften nur JMC/I (K 1.2).
- Befangenheit:
  - WR mit vereinseigener Formation in der Liga sind zulässig, Trainer oder Tänzer der eigenen Formation werten diese aber nicht (I 31.1).
  - Im selben Jahr nicht 1. Bundesliga und DM Hauptgruppe Formationen werten (I 31.2).
  - WR sind zu Stellproben nicht zugelassen (I 15.6).

### Vor- und Zwischenrunde: Auswahlwertung mit Kreuzen
- Geschlossene Wertung mit Plus- oder Kreuzzeichen (I 19.1, 61.1.1)
- Ergebnis = Summe der Kreuze je Starter (I 21.1, 61.3.1)
- Zahl der Kreuze je WR (Kreuzvorgabe):
  - Small Group, Vorrunde: die Hälfte der Starter (I 19.3)
  - Formation, Vorrunde: zwei Drittel der Starter (I 19.3)
  - Small Group, Zwischenrunde vor der Endrunde: genau die Hälfte, höchstens 6 (I 19.4.1)
  - Formation, Zwischenrunde vor der Endrunde: zwei Drittel, höchstens 6 (I 19.4.2)
  - Solo/Duo: die vorgegebene Zahl für die nächste Runde (I 61.1), das heißt nach den Teilern aus I 60.5.1
  - Rundung bei ungeraden Zahlen ist nirgends geregelt (offen).
- Weiterkommen:
  - SG/Formation: nach Majorität der Kreuze, nicht nach Rangfolge der Summen (I 17.4, 17.5). Die Zahl der Weiterkommenden ist also nicht fest.
  - Solo/Duo: Rangfolge nach Kreuzsumme, Schnitt am Teiler, Gleichstand am Schnitt kommt mit (I 60.5.2). Das entspricht Std/Lat F I 6.5.4.3.
- Kein Antritt oder Abbruch in Vor-/Zwischenrunde: kein Kreuz (I 61.1.1, ausdrücklich nur Solo/Duo)
- Plätze der Ausgeschiedenen nach Kreuzsumme der zuletzt getanzten Runde:
  - für SG/Formation ausdrücklich geregelt (I 17.4–17.6)
  - für Solo/Duo nicht ausdrücklich (offen, vermutlich ebenso)
- Kreuzgleiche Ausgeschiedene: geteilter Platz. Das steht nicht in Abschnitt I. Angelehnt an I 22.2 (Mittelwert-Platzziffer) und die übliche Praxis.

### End-, Platzierungs- und Stichrunde: offene Platzwertung, Majoritätssystem
- Offene Platzwertung. Ausnahmen kann der DTV-Beauftragte oder die Chairperson zulassen (I 19.2).
- Solo/Duo: platziert nach Leistung im Verhältnis zu allen Endrundenstartern (I 61.1.2). Ob die Wertung offen gezeigt wird, steht in Teil II nicht.
- Jeder WR vergibt jeden Platz genau einmal: 1 bis n. Das folgt aus Anhang 2, Regel 3/4. In Abschnitt I steht es nicht ausdrücklich.
- Platz = absolute Mehrheit der Wertungen (I 21.2, 61.3.2)
- Berechnung (Anhang 2, Regeln 5–8, ein einziger „Tanz“):
  - Mehrheit m = Anzahl WR / 2 abgerundet + 1, also 3 bei 5 WR und 4 bei 7 WR.
  - Für den gesuchten Platz p zählt man je Starter die Wertungen „p oder besser“, beginnend bei p = 1.
  - Erreicht genau ein Starter m, bekommt er Platz p (Regel 5).
  - Erreichen mehrere m, gewinnt die größere Mehrheit (Regel 6).
  - Bei gleich großer Mehrheit entscheidet die kleinere Summe der Wertungen, die die Mehrheit bilden (Regel 7a).
  - Ist auch die gleich, wird die nächste Platzspalte einbezogen (Regel 7b).
  - Sind alle Spalten ausgeschöpft, wird der Platz geteilt. Jeder bekommt den Mittelwert der freien Plätze (Regel 7c, 7d).
  - Erreicht niemand m, wird die nächste Spalte „p+1 oder besser“ einbezogen (Regel 8).
- Die Regeln 9–11 (Summenbildung über Tänze) spielen im Turnier keine Rolle, weil es nur einen Durchgang gibt.
- Wichtig: Abschnitt I nennt bei der Endrunde nur das „Majoritätssystem“, nicht ausdrücklich das Skatingsystem. Die Zuordnung zu den Regeln 5–8 stützt sich auf Glossar und Vorwort von Anhang 2. Ausdrücklich bestätigen lassen (offen).
- Kein Antritt oder Abbruch in der Endrunde, Solo/Duo: die schlechteste Wertung bei jedem WR (I 61.1.2)
- Abbruch bei Formationen: letzter Platz der Runde, in der abgebrochen wurde (I 22.4)

### Platzierungsrunde (Formationen, Ligaturnier)
- Gewertet wie die Endrunde: offene Platzwertung, Majorität (I 19.2)
- Die Plätze schließen an die Endrunde an (Endrunde 1…k, Platzierungsrunde k+1…n). Abgeleitet, nicht ausdrücklich.

### Relegation und Qualifikation (I 21.3)
- Das Ergebnis folgt aus den erreichten Runden: Wer in einer späteren Runde ist, liegt vorn.
- Fällt die Grenze mitten in die Ausgeschiedenen einer Runde, tanzen diese eine Platzierungsrunde. Plätze nach Kreuzen gelten dafür nicht als eindeutig.
- Wirkung auf das Platzergebnis:
  - DM: bleibt unberührt
  - Regionalmeisterschaft: wird durch die Platzierungsrunde geändert
- Gilt auch für die DM-Qualifikation Solo/Duo (I 54.2.3).

### Stichrunde
- Nur DM um Platz 1/2 und Qualifikationsturniere (I 17.8, 60.6.1)
- Gewertet mit offener Platzwertung (I 19.2, 61.1.2)
- Offen: Was löst sie aus? Vermutlich ein geteilter Platz nach Regel 7c. Bei Qualifikationsturnieren außerdem: welche Plätze?

### Gleichstand, Übersicht
- Kreuzsummen in Vor- und Zwischenrunde: geteilter Platz. Solo/Duo: alle Gleichen am Schnitt kommen weiter.
- Endrunde: Regeln 6–7d, zuletzt geteilter Platz
- Platz 1/2 bei DM: Stichrunde
- Rangliste Formationen (I 23.1.2, 23.1.3): Skating, siehe Abschnitt 6

### Platzziffern Ligaturnier (I 22)
- Platzziffer = erreichter Platz (I 22.2)
- Geteilte Plätze: Mittelwert der geteilten Plätze (I 22.2)
- Nicht angetreten: schlechteste Platzziffer des Turniers plus 3 (I 22.3)
- Abbruch: letzter Platz der Runde (I 22.4)
- Disqualifikation: letzter Platz (I 22.5). Das widerspricht C 19.1 (siehe offene Fragen).

## 5. Wiederverwendbar aus dem vorhandenen Einzelverfahren, und was neu ist

### Wiederverwendbar
- Skating für einen Tanz, Regeln 5–8 (`werteTanz` in `src/kern/skating.*`). Gilt für Endrunde, Platzierungsrunde und Stichrunde, mit genau einem Tanz.
- Skating über mehrere Tänze, Regeln 9–11 (`werteSumme`). Nur für Ranglisten-Gleichstand über Ligaturniere (I 23.1.2), mit Ligaturnieren als „Tänze“.
- Kreuzauswertung (`werteVorrunde`): Summenbildung über WR, für Solo/Duo samt Schnitt am Teiler und Gleichstand am Schnitt (I 60.5.2 ist fast wortgleich mit F I 6.5.4.3)
- Endrundengröße bei Gleichstand 6/7 (`regeln.runden.gleichstand`). Abweichungen siehe Abschnitt 3. Die Felder der Regeldatei reichen dafür möglicherweise nicht.
- Teiler-Fortsetzung (`regeln.runden.fortsetzung = "teiler"`): Solo/Duo nutzt 6, 12, 24, 48 plus die Sonderteiler 9, 10.
- Stichrunde (`src/kern/stichrunde.*`) mit Platzwertung
- Gesamtergebnis aus Rundenteilnahme mit geteilten Plätzen (`src/kern/gesamtergebnis.*`)
- Turnierformen mit WR-Zahlen in `wettbewerbsarten[].turnierformen`

### Neu
- Wettbewerbsart ohne Tänze: ein Durchgang je Runde. Die Regeldatei braucht `turnierarten` mit einer Pseudo-„Tanz“-Liste oder ein eigenes Feld.
- Startende sind Einzelpersonen, Duos oder Gruppen statt Paare:
  - Mannschafts-ID
  - Aufstellung mit Ersatztänzern (umgesetzt, `formation.md` Abschnitt 12)
  - Wechsel vor jeder Runde, mit Protokoll (I 13.4)
- Weiterkommen nach Majorität der Kreuze (SG/Formation) statt nach fester Kreuzvorgabe. Ein neues Verfahren, Kennung z. B. `"kreuzmajoritaet"`.
- Kreuzvorgabe als Anteil (1/2, 2/3, höchstens 6) statt als Tabelle
- Platzierungsrunde für ausgeschiedene Formationen bei Ligaturnieren
- Relegations- und Qualifikationslogik aus I 21.3, mit unterschiedlicher Wirkung bei DM und RM
- Startfolge statt Gruppeneinteilung. Die vorhandene `auslosung.*` lost Gruppen je Tanz aus.
  - Formation: in jeder Runde neu auslosen
  - SG/Solo/Duo: einmal auslosen, dann auf- und absteigend wechseln
- Platzziffern je Ligaturnier, mit Zuschlag +3 für nicht Angetretene
- Kombinierte Turniere mit getrennter Ergebnisermittlung je Startgruppe/-klasse, Solo auch je Geschlecht
- Endrunde mit 3 bis 7 Startern (SG/Formation) statt Regel 6/7
- Keine Startklassen-Aufstiegspunkte und keine Klassen außer A. `eigeneAufstiegsberechnung` bleibt aus.
- Meldeschluss 10 Tage vorher (C 12.3.2), falls das Programm Fristen prüft
- Namensführung für Gruppen: Verein, Gruppenname, Stadt (I 1.1). Personennamen sind im Gruppennamen nicht erlaubt (I 1.2).
- Wertungszettel ohne Tanzspalten. D 12.2 nennt Punkte je Wertungsgebiet (offen).

## 6. Liga, Aufstieg: in der Turniersoftware nötig oder extern?

### Im Turnier nötig
- Platzziffern je Ligaturnier (I 22), weil sie Teil des Turnierergebnisses sind und ins ESV-Portal gehen
- Platzierungsrunde und Relegations- bzw. Qualifikationsentscheidung, sofern sie im Turnier fällt (I 21.3, 24.5, 25.5)
- Startplätze für RM und DM: Das Programm muss sie nicht kennen, nur das Turnierergebnis liefern.

### Extern (Saison- und Verbandsebene)
- Ranglisten über drei bis sechs Ligaturniere (I 23.1.1)
- Skating-Entscheidung bei Ranglisten-Gleichstand (I 23.1.2, 23.1.3)
- Auf- und Abstieg (I 24, 25), Abstieg nach zwei Nichtantritten (I 25.6), Rückversetzung (I 27), Startpflicht-Sanktion (I 30)
- Ligagrößen, Ligabereiche, Nachrücken (I 5–7, 30.5)
- Begründung: Das alles hängt an mehreren Turnieren einer Saison, an Gremienbeschlüssen (FAS JMC, SAS) und am ESV-Portal. Ein einzelnes Turnier kennt diese Daten nicht.
- Solo/Duo: derzeit kein Auf- oder Abstieg (I 62)

### Optional
- Die Rangliste (I 23) rechnet seit 2026-12-27 die Ligatabelle, siehe Abschnitt 9. Auf- und Abstieg bleiben extern.

## 7. Offene Fragen

### Wertung
- Endrunde: Ist mit „Majoritätssystem“ (I 21.2, 61.3.2) genau Anhang 2, Regeln 5–8 samt 7a–7d gemeint? Ein ausdrücklicher Verweis fehlt, anders als bei Std/Lat (F I 6.8.2).
- D 12.2 verlangt Punkte je Wertungsgebiet für Formationen, SG, Duos und Solisten. Abschnitt I kennt nur Kreuze und Plätze. Gibt es JMC-Wertungsrichtlinien mit Wertungsgebieten? Sind die Punkte nur Hilfe für den WR, oder gehen sie ins Ergebnis ein?
- Rundung der Kreuzvorgabe bei 1/2 bzw. 2/3 und ungerader oder nicht teilbarer Starterzahl (I 19.3, 19.4)
- Der WR muss genau 1/2 bzw. 2/3 ankreuzen, gewertet wird aber nach Majorität. Was gilt in diesen Fällen?
  - weniger als 3 erreichen die Majorität (Endrunde mindestens 3, I 17.3)
  - weniger als die Hälfte erreicht die Majorität
- Zwischenrunde SG/Formation: Kreuzvorgabe höchstens 6, Endrunde aber bis 7. Wie kommt es nach einer Zwischenrunde zu einer Siebener-Endrunde?
- Solo/Duo: Zuordnung Starterzahl → erste Kreuzvorgabe fehlt als Tabelle. Die Teiler sind nur „wenn möglich“ genannt. Ist die Wahl Sache des Turnierleiters (D 4.5)?
- Solo/Duo: Bei Gleichstand bis Platz 8 nennt I 60.5.3 keine Bedingung „nach zweiter Zwischenrunde“ und keine Pflicht-Zwischenrunde bei 11/12. Bewusst anders als Std/Lat oder ein Redaktionsfehler?
- Solo/Duo: Wie werden Ausgeschiedene platziert? In Teil II steht nichts, vermutlich nach Kreuzsumme wie I 17.4.
- Solo/Duo: Ist die Endrundenwertung offen? I 61 sagt dazu nichts, anders als I 19.2.
- Startfolge „fortfolgend“ ab Runde 3: Wechsel auf- und absteigend oder weiter absteigend?
- Stichrunde: Auslöser und Platzbereich bei Qualifikationsturnieren. Gilt auch I 30.6, also Skating oder Stichrunde beim Nachrücken?

### Ablauf und Formen
- Platzierungsrunde auch bei RM, DM und Einladungsturnieren? I 17.1 nennt nur Ligaturniere.
- Disqualifikation: Laut I 22.5 bekommt die Formation den letzten Platz, laut C 19.1 bleibt sie unplatziert mit Status D und ihr Platz unbesetzt. Was gilt für die Platzziffer?
- Kombinierte Turniere: Werden die getrennten Plätze aus denselben WR-Wertungen neu berechnet, nur über die Teilmenge, oder aus dem Gesamtergebnis herausgelesen?
- I 57 spricht von „Aufstiegspunkten“, I 62 sagt, es gebe keinen Aufstieg. Ist das ein Überbleibsel?
- DM Hauptgruppe II Solo/Duo: Das Pilotprojekt (Anhang 8) nennt nur 2023–2026. Gilt es 2027 weiter?
- WR-Zahl bei JMC-Einladungsturnieren: 5 (D 8.1.4.4) oder 5/3 (D 8.1.5.2)?
- C 2.1: genaue Spaltenzuordnung der JMC-Gruppenwettbewerbe (Formation oder Solo-Formation) am PDF prüfen.
- I 11.2.4.2 (Jugend) ist ein wörtlicher Abklatsch von 11.2.4.1 und spricht von „Kinder“. Vermutlich ein Redaktionsfehler. Für die Software unerheblich.
- Die „Bestimmungen der Sportkommission“ (I 9.4, 16.1.1, 53.5) liegen nicht vor. Sie könnten den Ablauf von DM, RM und Ligaturnieren weiter festlegen.
- Prüfen Programm oder Turnierleitung Zeitgrenzen, Hebefiguren und Kleidung? Die TSO weist das der Turnierleitung oder Sportkommission zu. Im Programm höchstens als Vermerk oder Disqualifikation.

## 8. Umsetzung und Auslegungen (2026-12-26)

Abläufe in `regelwerk/dtv-tso-2027.json`: `jmc-formation-liga` (Ligaturnier), `jmc-formation` (DM, RM, Einladung), `jmc-small-group`, `jmc-einzel` (Solo, Duo). Test: `tests/tst_jmc.cpp`, dazu die Beispielrechnungen in der Regeldatei. Kein Beispiel stammt aus einem echten JMC-Turnier.

Geklärt:

- Rundung bei 1/2 und 2/3: kaufmännisch, so rechnet die Tabelle in TSO Anhang 4.
- Wertungsgebiete (D 12.2): Präsentationsfähigkeit, Technik, Choreographie, laut den Wertungsrichterzetteln JMC des DTV. Die Punkte helfen dem Wertungsrichter; ins Ergebnis gehen nur Kreuze und Plätze ein (I 19, 61).

Auslegungen, die der DTV bestätigen sollte:

- J-A1: Endrunde nach TSO Anhang 2, Regeln 5 bis 8. Abschnitt I sagt nur „Majoritätssystem“.
- J-A2: Kreuze der ersten Runde Solo/Duo: 7–12 Starter 6, 13–14 9, 15 10, 16–24 12, 25–48 24, darüber 48. Die TSO nennt nur die Teilerreihen (I 60.5.1). Bei mehr als 96 Startern gilt mindestens die Hälfte.
- J-A3: Haben bei Formation und Small Group weniger als drei oder weniger als die Hälfte eine Mehrheit, füllt die Kreuzsumme auf, Gleichstehende kommen mit (I 17.3 sagt nicht, wie).
- J-A4: Zwischenrunde Formation/Small Group: höchstens sechs Kreuze (I 19.4), trotzdem dürfen bis zu sieben mit Mehrheit in die Endrunde (I 17.3).
- J-A5: „Fortfolgend“ (I 17.2, 60.4.1) heißt abwechselnd: Runde 1 aufsteigend, 2 absteigend, 3 aufsteigend. Dass die Startnummern vor dem Turnier zugelost sein müssen, macht das Programm nicht selbst.
- J-A6: Ausgeschiedene Solo/Duo stehen nach der Kreuzsumme ihrer letzten Runde, wie I 17.4.
- J-A7: Platzierungsrunde nur bei Ligaturnieren (I 17.1).
- J-A8: Regionalmeisterschaft Formation/Small Group zählt für die Stichrunde als Qualifikation zur DM (I 11.2.4, 17.8).
- J-A9: Einladungsturniere mit 5 oder 3 Wertungsrichtern (D 8.1.5.2).
- J-A10: Disqualifiziert im Ligaturnier: letzte Platzziffer (I 22.5); in der Ergebnisliste bleibt der Platz leer (C 19.1).
- J-A11: Endrunde Solo/Duo: offene oder geschlossene Wertung wählt die Turnierleitung, I 61 legt nichts fest.
- J-A12: Nach der zweiten Zwischenrunde stehen acht oder mehr gleich an der Spitze: Die TSO nennt keine Lösung. Entschieden wird vor Ort (Festlegung 30.12.2026): Die Turnierleitung wählt mit Begründung eine weitere Zwischenrunde, acht tanzen nie die Endrunde. Dasselbe gilt für Einladungsturniere (F I 6.5.4.5), wenn keine Zahl mehr zulässig ist.

- J-A13: Geht die Grenze der Qualifikation durch einen Gleichstand in der Endrunde, entscheidet eine Stichrunde nur der Gleichstehenden (I 17.8, 60.6.1). Sie ändert das Ergebnis wie die Platzierungsrunde.
- J-A14: Wer die Runde abgebrochen hat, tanzt in der Platzierungsrunde nicht mit und steht dahinter (I 22.4).

Platzierungsrunde zur Qualifikation (I 21.3, seit 2026-12-29): Bei Regionalmeisterschaft und Qualifikationsturnier steht in den Turnierdaten unter „Plätze zur Meisterschaft“, wie viele Plätze berechtigen (Formation Kinder und Jugend 7 nach I 11.2.4, Solo/Duo 4 regional oder 8 national nach I 54.2.3, sonst laut Ausschreibung). Fällt die Grenze in die Ausgeschiedenen einer Runde, tanzen nach der Endrunde alle Ausgeschiedenen dieser Runde um ihre Plätze. Ihre Kreuzplätze gelten nicht als eindeutig. Das Ergebnis der Platzierungsrunde ersetzt sie; solange sie fehlt, bleibt das Endergebnis offen.

Relegation bei der DM der Hauptgruppe (I 21.3, 24.5, 25.5, seit 2026-12-29): Die Turnierleitung trägt unter „Sonderfall …“, „Relegation …“ die Startnummern ein; aus den Ligatabellen kennt das Programm sie nicht. Die zwei Startplätze der 1. Bundesliga folgen aus der erreichten Runde. In der Endrunde zählt der Platz. Reicht das nicht, tanzen die in derselben Runde Ausgeschiedenen eine Platzierungsrunde. Das Ergebnis der DM ändert sich nicht. Wer die Plätze hat, steht auf der Ergebnisseite und im Turnierbericht, nicht in den Daten für die ESV.

- J-A15: Stehen in der Endrunde zwei Relegationsteilnehmer nach Majorität gleich, tanzen auch sie die Platzierungsrunde.
- J-A16: Wer die Runde abgebrochen hat, tanzt in der Relegation nicht mit. Er steht hinter den übrigen dieser Runde (wie J-A14), aber vor allen, die früher ausschieden. Haben mehr abgebrochen als Plätze frei sind, bleibt der letzte Platz offen.

Regeln neben dem Ablauf (seit 2026-12-29, Regeldatei Revision 13):

- Kinder, Jugend und Hauptgruppe II nur in Landes- und Verbandsliga; Höchstzahlen je Liga (I 5.1 bis 5.4) und mindestens drei je Startgruppe im offenen Turnier Solo/Duo (I 54.5.4) als Hinweis vor dem Start. Im kombinierten Turnier zählt jedes Turnier für sich.
- DM und Qualifikationsturnier Solo/Duo nur in der Startklasse A (I 54.2.1, 54.3.1).
- Kombinierte Turniere nach I 12 (Kinder/Jugend, Jugend/Hauptgruppe, nur Landes- und Verbandsliga) und I 57 (Solo/Duo: Startgruppen oder Startklassen). Für Small Groups nennt die TSO keine Regel, das Programm urteilt dort nicht.
- Offene Wertung der Endrunde auch bei der DM (I 19.2); F I 6.7.5 gilt nur für Paare.
- Qualifikationsturnier der Formationen als Turnierform mit sieben, mindestens fünf Wertungsrichtern (D 8.1.3.1).
- Steht ein Wertungsrichter in den Stammdaten eines startenden Teams als Trainer, warnt das Programm (I 31.1). Es vergleicht nur den vollen Namen.

Nicht geprüft oder nicht umgesetzt: Einsatz in 1. Bundesliga und DM im selben Wettkampfjahr (I 31.2), Alter der Tanzenden und Betreuer (keine Daten), Relegationsturnier zur Oberliga (I 24.1, ohne Ablauf in der TSO), Internationale Meisterschaften, Auf- und Abstieg (Abschnitt 6).

Offen für den DTV: Gilt die Platzierungsrunde (I 17.4) auch beim Einladungsturnier? Gelten die höchstens sechs Kreuze (I 19.4) auch in einer Zwischenrunde, auf die eine weitere folgt?

## 9. Ligatabelle (2026-12-27, TSO I 23.1, Beschluss 139)

**Bedienung:** Turnier → „Ligatabelle …“. Veranstaltungsdateien auswählen; das Programm liest daraus das JMC-Ligaturnier, bei mehreren fragt es. Die Dateien werden nur gelesen. Frühere Turniere lassen sich von Hand ergänzen (Ort, Datum, dann die Platzziffern in der Tabelle, „n“ für nicht angetreten). Zugeordnet wird nach der Mannschafts-ID der ESV, sonst nach Name und Verein; „Zuordnung …“ ändert das. Die Zusammenstellung hat eine eigene Datei (`*.liga`), „Neu einlesen“ holt einen korrigierten Stand. Gedruckt wird mit Rechenweg und Hinweisen.

**Aufbau:** Rechnung `src/kern/ligatabelle.*`, Datei `src/daten/ligadatei.*`, Druck `src/druck/ligatabelle.cpp`, Fenster `src/app/ligafenster.*`. Die Zahlen stehen in der Regeldatei (Ablauf `jmc-formation-liga` → `rangliste`, siehe `regelwerk-format.md`). Eine andere Formationsart braucht dort denselben Block; `ligaregelnJmc` (Turniere nur von Hand) und die Texte im Fenster sind auf JMC zugeschnitten. Test: `tests/tst_ligatabelle.cpp`, von Hand gerechnete Beispiele; kein Beispiel stammt aus einer echten Liga.

**Rechnung:** Summe der Platzziffern. Bei gleicher Summe Regel 10 mit den Ligaturnieren als Tänzen, danach Regel 11 mit den Einzelwertungen. Die JMC-Hilfe von 2012 (ohne Regel 10) ist überholt.

Auslegungen, die der DTV bestätigen sollte:

- L-A1: „Platzierung, die sich durch die Kreuzvorgabe ergibt“ (I 23.1.3): Ein Kreuz zählt als Platz in Höhe der Kreuzvorgabe, bei 7 Kreuzen also Platz 7. Ein Kreuz heißt „unter den besten sieben“, und Skating zählt „Platz 7 und besser“. Dazu passt, dass kein Kreuz als schlechteste Platzierung zählt. Der Mittelwert der Plätze 1 bis 7 (4) wäre die andere Lesart.
- L-A2: „Schlechteste Platzierung der Runde“ ist die Zahl der Formationen, die in dieser Runde angetreten sind. „Beste Runde“ ist die letzte erreichte Auswahlrunde.
- L-A3: Die Platzierungsrunde ist kein Finale. Für Regel 11 zählen die Kreuze der Vorrunde, die Platzziffer kommt aus der Platzierungsrunde. Großes und Kleines Finale gibt es bei JMC nicht.
- L-A4: Hatten die Turniere verschieden viele Wertungsrichter, zählen alle Wertungen zusammen wie in einem Tanz. Mehrheit ist mehr als die Hälfte aller Wertungen (5 + 5 + 7 = 17, also 9). Ein Turnier mit sieben Wertungsrichtern wiegt damit mehr. Sind es innerhalb eines Turniers je Formation verschieden viele, gilt Regel 11 als nicht rechenbar.
- L-A5: Disqualifikation und Nichtantreten zählen für Regel 11 bei jedem Wertungsrichter als letzter Platz, Nichtantreten mit dem Zuschlag 3 aus I 22.3. Die TSO nennt dafür keine Wertungen.
- L-A6: Wer in einem Turnier nicht gemeldet ist, zählt dort als nicht angetreten (I 22.3), mit Hinweis. Hat eine Formation die Liga verlassen, nimmt man sie aus der Wertung; die Platzziffern der übrigen ändern sich nicht.
- L-A7: Kombinierte Turniere (I 12.1): Jede Startgruppe wird für sich durchgezählt, für Platzziffern, die Plätze der einzelnen Wertungsrichter und die Kreuzvorgabe. Als Kreuzvorgabe zählt, wie viele Kreuze der Wertungsrichter an die eigene Startgruppe vergeben hat.

Bleibt offen und steht so in der Tabelle:

- Fehlt eine Platzziffer, gibt es nur Summen und keine Plätze.
- Fehlen Einzelwertungen (von Hand ergänztes Turnier) und trennt Regel 10 nicht, bleibt die ganze Gruppe gleich („?“).
- Trennt auch Regel 11 nicht, bleibt der Platz geteilt. I 30.6 nennt beim Nachrücken eine Stichrunde.
- Weniger als drei Ligaturniere: vorläufig. Mehr als sechs: Hinweis (I 23.1.1).
- Zweimal nicht angetreten: Hinweis auf den Abstieg (I 25.6), keine Folge in der Tabelle.
- Haben kombinierte Turniere (I 12) in der Vorrunde nur Kreuzsummen statt einzelner Kreuze, fehlen die Wertungen für Regel 11: Die Summe sagt nicht, wie viele Kreuze an die eigene Startgruppe gingen.

# Prüfrunde 2 vom 31.12.2026

**Nachtrag vom selben Tag:** Der Nutzer hat die Fragen 1 und 2 aus Abschnitt 7 beantwortet. R2-VW-1 ist behoben, R2-KW-3 ist danach kein Fehler. Danach wurden auch die übrigen 25 P1 behoben, je mit Test und Gegenprobe, und von einem zweiten Prüfer unabhängig nachgeprüft. Was dabei offen blieb, steht in `offene-punkte.md` unter „Aus den Gegenprüfungen zur Prüfrunde 2“. P2 und P3 sind bis auf einzelne nebenbei behobene offen. Die Zahlen unten zeigen den Stand vor jeder Behebung.

Geprüft wurde der Stand `e245890` mit 28 Prüfern: den 22 der vorigen Runden und sechs neuen (Kassenwart, ESV-Schnittstelle, WDSF-Schnittstelle, Moderation und Turnierleitung, Dauerbetrieb, Testqualität). In diesem Stand sind der P0, die P1, die P2 und 60 von 65 P3 der vorigen Runde behoben. Während der Prüfung wurde am geprüften Stand nichts geändert.

Die Kennungen tragen `R2-`, weil die vorige Runde vom selben Tag zum Teil dieselben benutzt.

## 1. Ergebnis

| | P0 | P1 | P2 | P3 | Summe |
|---|---|---|---|---|---|
| vorige Runde, 22 Prüfer | 1 | 12 | 75 | 65 | 153 |
| diese Runde, dieselben 22 Prüfer | 1 | 16 | 57 | 81 | 155 |
| diese Runde, sechs neue Prüfer | 0 | 10 | 44 | 15 | 69 |
| **zusammen, Doppelte einmal** | 1 | 26 | 99 | 96 | 222 |

P0: falsches Ergebnis oder Datenverlust im normalen Ablauf. P1: Turnier blockiert, falsches Ergebnis im Sonderfall, stiller Verlust. P2: stört. P3: Kleinigkeit.

Woher die Befunde kommen:

| Herkunft | 22 bisherige | neue Prüfer | zusammen |
|---|---|---|---|
| aus unseren Korrekturen vom 30. und 31.12. (Folge oder Lücke) | 28 | 2 | 30 |
| lag schon im vorigen Stand, bisher nie gemeldet | 89 | 67 | 154 |
| stand schon in einem früheren Bericht | 38 | 0 | 38 |
| durch andere Änderungen seit der vorigen Runde entstanden | 0 | 0 | 0 |

Die Zahl ist trotz der Korrekturen nicht gesunken. 89 der 155 Befunde der 22 bisherigen Prüfer waren schon in der vorigen Runde zu finden und fielen dort niemandem auf. Die Prüfer nehmen sich jedes Mal andere Fälle vor; die Zahl einer Runde zeigt deshalb eher, wie viel sie in einem Durchgang schaffen, als wie viele Fehler noch da sind.

Die P0 und P1 sind nach dem Bericht des Prüfers am Code nachgesehen, Ausnahmen stehen beim Befund; die Beschreibungen sind aus den Berichten der Prüfer übernommen. P2 und P3 stehen so, wie die Prüfer sie belegt haben.

## 2. P0

### R2-VW-1 Abgeschlossenes Turnier rechnet nach dem Update anders

Prüfer: versionswechsel. Herkunft: aus Korrektur (50facde (Korrektur zu pruefung-unabhaengig-2026-12-30 P1-2)). Nachprüfung: Am Code nachvollzogen. Welche Zählung für abgeschlossene Turniere und für die TSO 2026 gelten soll, entscheidet der Nutzer (Frage 1).

- Alt: e285acc (26.1229.2142, Format 5), ebenso db7a0cc (Format 3). Neu: e245890 (Format 7). Geändert mit 50facde (26.1230.1642).
- Schritte: Turnier mit 3 Runden (24 Paare), in der 1. Zwischenrunde Ausfall "Disqualifikation", abschließen; mit beiden Ständen dieselbe Datei öffnen.
- Erwartet: Plätze wie damals, mindestens ein einmaliger Hinweis wie bei der Zählung der nicht Angetretenen. Tatsächlich: alle Paare hinter dem Disqualifizierten rutschen um einen Platz (12.-13. wird 13.-14., 18.-23. wird 19.-24.), still. Gleich bei TSO-2026- und TSO-2027-Dateien.
- Bei TSO 2026 besonders heikel: docs/tso-2027-abgleich.md:36 nennt den freibleibenden Platz "neu im Text" der TSO 2027.
- Folge (vermutet): Aushang, gemeldetes Ergebnis, Zahl der Geschlagenen und damit Aufstiegspunkte passen nicht mehr zusammen. docs/updates.md:122 ff. nennt die Änderung nicht.
- Fundstelle: src/kern/gesamtergebnis.cpp:72 und :101 (gilt unabhängig vom Stand der Datei).
- Beleg: ausgeführt (kern+daten beider Stände gebaut). Außerdem 400 abgewandelte Dateien db7a0cc gegen e245890: 11 Abweichungen, davon 8 aus diesem Grund, 3 aus von mir künstlich ohne "abTanz" eingesetzten Ausfällen (verworfen).
- Vorschlag: die neue Regel an einen Vermerk in Datei oder Runde binden (abgeschlossene Turniere behalten die alte Vergabe), mindestens beim ersten Öffnen Turniere und Startnummern nennen.
- Test: abgeschlossene Datei ohne den Vermerk mit Disqualifikation in der Zwischenrunde laden; Plätze wie vor 50facde bzw. Hinweistext vorhanden.

## 3. P1

### R2-BC-1 Getanztes Paar lässt sich spurlos aus dem Turnier nehmen

Prüfer: beisitzer-chairperson. Herkunft: aus Korrektur (Lücke in BC-02 (31.12.): Sperre aus 363919e greift nur bei abgeschlossenen Turnieren). Nachprüfung: Am Code nachvollzogen.

- Schritte: Turnier mit 8 Paaren, Vorrunde gewertet und beendet. In der Startliste Paar wählen, „Aus dem Turnier nehmen“, Rückfrage bestätigen. Ebenso „Teilnahme zurücknehmen“ und „Starter löschen“ in den Stammdaten.
- Erwartet: nach dem ersten Tanz gesperrt mit Verweis auf „Ausfall / Disqualifikation“, mindestens ein Vermerk mit Begründung. C 16.3.2 verlangt alle Vorkommnisse und Entscheidungen im Bericht, C 16.5.1 die Plätze aller Starter und sämtliche Wertungen. Bei Disqualifikation bleibt der Platz frei (C 19.1). WDSF nach `docs/wdsf-regeln-abgleich.md` N1, HB 1.22: Wer auf der Fläche stand, hat teilgenommen und bleibt in der Software.
- Tatsächlich: Meldung und Wertungen sind weg, das Feld schrumpft von 8 auf 7, die Plätze rücken auf (vorher 1–6 und 7–8, danach 1–5 und 6–7), kein Vermerk. Die Rückfrage nennt das Löschen, eine Sicherung wird angelegt; einen Regelhinweis gibt es nicht.
- Grenze: Paare aus der ESV sind geschützt. Betroffen sind von Hand gemeldete und nachgemeldete Paare und WDSF-Meldungen ohne ESV-Kennzeichen.
- Fundstelle: `src/app/seiten.cpp:2826` (`StartlisteSeite::entferne`), `src/app/stammseiten.cpp:1977-1998` und `loesche`, `src/kern/startnummern.cpp:406` (`meldeAb`).
- Beleg: Kernfunktion `ausgeführt` (Plätze und fehlender Vermerk), Bedienweg `gelesen`.
- Test: `meldeAb` für ein Paar in einer gewerteten Runde muss ablehnen oder genau einen Vermerk mit Nummer und Begründung hinterlassen.

### R2-SK-1 WDSF: Gleichstand über die Finalgrenze ohne mögliche Zahl hält das Turnier an

Prüfer: skating-experte. Herkunft: bekannt (pruefung-2026-12-30.md, Nachprüfung Runde 2, SK-09 (dort P3)). Nachprüfung: Am Code nachvollzogen. Stand am 30.12. als SK-09 (P3) in der Liste.

- Art: Fehler im Programm. Für DTV, Formation und JMC ist derselbe Fall gelöst (`src/kern/qualifikation.cpp:275-287`, `oeffneBeiSackgasse` in `src/kern/formation.cpp:194`), für den WDSF-Rundenplan nicht.
- Fundstelle: `src/kern/auswertung.cpp:498-505` (Zweig `nachWdsfPlan`). Angeboten wird nur ein Schnitt unter dem Ziel ab 2 Paaren oder einer darüber bis 8. Gibt es beides nicht, bleibt `optionen` leer.
- Vollständiger Fall: `WDSF Open` (ebenso `WDSF WM`), 9 Paare, 3 Wertungsrichter, 1 Tanz (LW), je 6 Kreuze.
  - A kreuzt 1 2 3 4 5 6, B kreuzt 4 5 6 7 8 9, C kreuzt 1 2 3 7 8 9.
  - Von Hand: 3 × 6 = 18 Kreuze, jedes Paar hat genau 2. Einziger möglicher Schnitt ist 9.
- Erwartet: Die Chairperson entscheidet, zum Beispiel weitere Runde mit 9 Paaren und Begründung. Beim DTV (OT) geht genau das.
- Tatsächlich: keine Option. Bei gewählter 9 sperrt „Weiter“: „Diese Paarzahl ist nach dem Regelwerk nicht zulässig.“ `legeNaechsteRundeAn` lehnt Endrunde und Zwischenrunde ab. Der Text dazu ist falsch: „Bei 9 Paaren trennt der Schnitt Paare mit gleicher Kreuzzahl (TSO F I 6.5.4.3)“; 9 trennt niemanden, und die TSO gilt hier nicht.
- Häufigkeit: selten. In rund 60 000 Zufallsturnieren `WDSF Open` mit 7 bis 30 Paaren kam es 11-mal vor, auch mit 12, 14 und 23 Paaren. Zufallskreuze sind kein Maß für echte Turniere.
- Beleg: ausgeführt (`wdsf9.cpp`), im Kern, nicht an der Oberfläche.
- Test: Obiger Fall mit `WDSF Open`; mindestens eine Option muss „Turnierleitung“ sein, und die Folgerunde muss sich damit anlegen lassen.

### R2-SK-2 Stichrunde: Zwei fehlende Paare lassen sich nicht beide als Letzte werten

Prüfer: skating-experte. Herkunft: übersehen (Zeilen vor 0d46d65 (blame ^7c060c4); in keinem früheren Bericht). Nachprüfung: Am Code nachvollzogen.

- Art: Fehler im Programm. F I 6.7.5 gilt ausdrücklich für „End- und Stichrunden“: Wer nicht antritt oder abbricht, erhält die schlechteste Wertung. Für die Endrunde ist das gebaut (Annahme F3: beide Letzte), für die Stichrunde nicht; `Stichrunde` (`src/kern/modell.h:677`) kennt keinen Ausfall.
- Fundstelle: `src/kern/stichrunde.cpp:961-976`: Jeder Platz muss genau einmal vergeben sein.
- Vollständiger Fall: OT, direkte Endrunde, 3 Paare, 3 Wertungsrichter, 1 Tanz. Wertungen Paar 1: 1 2 3, Paar 2: 2 3 1, Paar 3: 3 1 2.
  - Von Hand: Jedes Paar hat eine 1, zwei „2. und besser“ mit Summe 3, drei „3. und besser“ mit Summe 6. Alle teilen 1.–3.
  - Stichrunde: Paar 2 und 3 treten nicht an. Richtig ist 1 1 1 / 3 3 3 / 3 3 3, also 1., 2.–3., 2.–3.
- Tatsächlich: Eingabe abgewiesen („Plätze 1 bis 3 je genau einmal vergeben“). Weicht man auf abwechselnde Plätze aus (2 3 2 / 3 2 3), stehen die beiden auf 2. und 3. Bei ungerader Zahl aller Wertungen lässt sich der geteilte Platz so gar nicht erreichen.
- Häufigkeit: sehr selten. Ein einzelnes fehlendes Paar geht von Hand als Letzter.
- Beleg: ausgeführt (`kl.cpp`).
- Test: Obiger Fall mit zwei vermerkten Ausfällen; Ergebnis 1., 2.–3., 2.–3.

### R2-PF-1 Nach „Korrigieren …“ verstellt eine Pfeiltaste die Kreuzvorgabe einer beendeten Runde

Prüfer: protokollfuehrer. Herkunft: aus Korrektur (Freigabeknopf aus baa6a051 (30.12., „P2-3 Protokoll“) setzt keinen Fokus). Nachprüfung: Am Code nachvollzogen.

**Nach „Korrigieren …“ liegt der Fokus in „Kreuze je Wertungsrichter und Tanz“; eine Pfeiltaste ändert die Vorgabe der beendeten Runde ohne Vermerk.**

- Fundstelle: `src/app/runden.cpp:355-365` (Freigabe setzt keinen Fokus; der Knopf verschwindet, Qt gibt den Fokus an das nächste Feld) und `src/app/runden.cpp:373-386` (`m_vorgabe::valueChanged` ändert `zuQualifizieren`, ohne `vermerke`/`vermerkeKorrektur`).
- Schritte: Demo-Turniertag, Hauptgruppe B Standard, Zwischenrunde beenden, Endrunde werten. Reiter „1. Zwischenrunde“, „Korrigieren …“, „Runde korrigieren“. Dann Pfeil ab (um zum Paar zu gehen).
- Erwartet: Marke steht in der Kreuztabelle, wie `docs/eingabemasken.md` sagt („nimmt dieselben Tasten wie die Maske Kreuze“). Die Rückfrage verspricht: „Jede Änderung wird als Korrektur im Turnierbericht vermerkt.“
- Tatsächlich: Das Drehfeld hat den Fokus. Ein Pfeil ab: Vorgabe 6 → 5; zehnmal Pfeil ab: 6 → 1. Die gespeicherte Datei enthält `zuQualifizieren` = 5, in `ablauf.vermerke` steht nichts. Die Auswertung der beendeten Runde zeigt danach „5 Paare weiter“ bzw. „1 Paar“. `x`, `-` und Ziffern bewirken in diesem Zustand kein Kreuz.
- Sichtbar ist es nur an den roten Abweichungen; wer sie für Folgen der eigenen Korrektur hält, findet die Ursache schwer.
- Test: Selbsttest nach `korrigierenKnopf()->click()`: `focusWidget()` ist die `KreuzTabelle`, ein `QTest::keyClick(Qt::Key_Down)` lässt `zuQualifizieren` unverändert; zweiter Fall: Vorgabe einer beendeten Runde ändern erzeugt einen Vermerk „Korrektur“.

### R2-TL-1 Nach einer Wertungskorrektur drucken „Qualifizierte“ und „Ausgeschiedene“ ohne Warnung das alte Feld

Prüfer: turnierleiter. Herkunft: übersehen (Druckzeilen vor 0d46d65 (^a14475c, 6ab94d88); PF-3 (31.12.) betraf nur Bildschirmhinweise). Nachprüfung: Am Code nachvollzogen.

**Qualifikationslisten drucken nach einer Korrektur den alten Stand, ohne Warnung.**
- Fundstelle: `src/druck/listen.cpp:1848-1897` (`qualifiziertePaare` nimmt das Feld der schon angelegten Folgerunde), `:1784-1798` (`kreuzrundeMitNachfolger` prüft nicht, ob das Feld noch passt), Knöpfe `src/app/ablaufseite.cpp:3095`.
- Schritte: --demo-turniertag, Hauptgruppe B Standard, 1. Zwischenrunde (12) werten, "Endrunde anlegen" (6). Zweimal "‹ Zurück" bis zur Erfassung, bei WR A Kreuze ändern (bei einem qualifizierten Paar mit Entf drei Kreuze weg), "Auswertung anzeigen". Rechts "Qualifizierte Paare" drucken, dann "Ausgeschiedene Paare".
- Erwartet: Hinweis oder Sperre "Die Folgerunde passt nicht mehr, erst neu anlegen", oder die Liste nach dem neuen Stand.
- Tatsächlich: Die Vorschau "Qualifizierte Paare für die Endrunde" nennt das alte Feld mit den neuen Kreuzzahlen: Nr. 61 (12 Kreuze) steht als qualifiziert da, Nr. 52 (12 Kreuze) fehlt. "Ausgeschiedene Paare" führt Nr. 52 und 53 mit 12 Kreuzen auf 7.-8. Gleichzeitig zeigt der Bildschirm Nr. 52 als "weiter", Nr. 61 als "ausgeschieden" und meldet, 6 Paare seien wegen Kreuzgleichheit nicht möglich. Der Hinweis "Die schon angelegte nächste Runde hat ein anderes Starterfeld" steht nur klein unter der Tabelle, nicht in der Vorschau.
- Test: Kreuzrunde mit angelegter Folgerunde, Wertung so ändern, dass `folgerundeWeichtAb` wahr ist; `erzeuge` für beide Listen muss einen Fehler oder eine sichtbare Warnung liefern.

### R2-WC-1 WDSF-Turnier lässt sich nicht von Hand anlegen, angeboten werden nur deutsche Formen

Prüfer: wdsf-chairperson. Herkunft: übersehen (Zeilen vor 0d46d65 (e285accd, ^7d0e109); in keinem früheren Bericht). Nachprüfung: Am Code nachvollzogen.

- **Schritte:** Oberfläche Englisch, Veranstaltung mit WDSF-Regeln 2027 am 6. Februar 2027. „New competition“, bei „Eligibility“ `WDSF` eintragen, Liste „Competition form“ öffnen. Danach dasselbe bei einem vorhandenen Turnier „WDSF Open“.
- **Erwartet:** Wettbewerbsarten, Turnierformen und Altersgruppen des WDSF-Regelwerks.
- **Passiert:** Zur Wahl stehen DM, DC, RLT, GM, RM, LM, OT, IT, EL, ET, IET, SQ, SA, BSW; die Vorgabe ist OT, Klasse D, vier Tänze. Keine WDSF-Form ist dabei. Beim vorhandenen Turnier steht „WDSF Open (not in the rules)“ und „Adult (not in the rules)“, obwohl beides im WDSF-Regelwerk steht. Wer dort die Form umstellt, kann die WDSF-Form nicht wieder wählen.
- **Folge:** Ohne Übernahme von WDSF oder ESV gibt es kein WDSF-Turnier mit richtiger Form, also auch keine Vorgabe der absoluten Wertung. Solo, Synchro und Choreographic sollen laut `docs/wettbewerbsarten/wdsf-solo-synchro.md` (W-S6) gerade von Hand angelegt werden.
- **Fundstelle:** `src/app/seiten.cpp:1529-1533` (`TurnierSeite::regelwerk()` nimmt nur beim TAF ein anderes Regelwerk) und `:1757-1781`; `src/app/hauptfenster.cpp:1537` lädt dafür fest das des DTV.
- **Beleg:** ausgeführt (Bildschirm). Nicht als offen vermerkt.
- **Test:** Bei Zulassung „WDSF“ muss die Formliste der Turnierseite „WDSF Open“ und „WDSF WM“ enthalten und „DM“ nicht, und eine vorhandene WDSF-Form darf nicht „nicht im Regelwerk“ heißen.

### R2-WS-1 Vertauschte Startnummern sperren die Ergebnisse beider Paare

Prüfer: wdsf-schnittstelle. Herkunft: übersehen (Zeilen vor 0d46d65 (^7d0e109, ^7c060c4); in keinem früheren Bericht). Nachprüfung: Am Code nachvollzogen; wie die echte WDSF auf den Tausch reagiert, ist nur aus ihrer Dokumentation bekannt.

- Schritte: Paare 11 und 12 sind im Programm eingecheckt, die WDSF führt ihre Nummern vertauscht. Laden, Turnier werten, hochladen, wiederholen.
- Erwartet: Hinweis oder Hindernis vor dem Senden, oder ein Weg, die Nummern umzusetzen.
- Tatsächlich: Beim Laden steht „nicht geändert“ im Bericht. Der Uploadplan hat keinen Hinweis. In jedem von drei Läufen 7 von 9 angenommen, beide Paare mit 1014 abgelehnt, bei der WDSF weiter Rang 0. Der Dialog nennt die Ablehnungen, sagt aber „Erneutes Senden ist gefahrlos möglich“, was hier nie hilft. Sind alle Nummern um eins verschoben, kommt je Lauf nur ein Paar mehr durch (9 Läufe für 9 Paare).
- Fundstelle: `src/wdsf/wdsfupload.cpp:358` (Nummer geht immer mit), `:478-500`; `src/app/wdsfhochladen.cpp:136-138`.
- Beleg: ausgeführt (Prüfprogramme `a`, `e`). Vorbehalt: Die Attrappe lehnt mit 1014 ab, wie die WDSF den Tausch behandelt, ist nur aus der Dokumentation bekannt.
- Vorschlag: Vor dem Senden die Nummern der WDSF abrufen und bei Kollision Zwischennummern setzen oder anhalten.
- Test: Zwei Nummern tauschen, hochladen; erwartet alle angenommen oder ein Hindernis im Plan.

### R2-MT-1 Disqualifiziertes Paar wird weiter aufgerufen und vorgestellt

Prüfer: moderation-turnierleitung. Herkunft: übersehen (leitungsdaten.cpp und vorstellung.cpp unverändert seit 29.12.; nie gemeldet). Nachprüfung: Am Code nachvollzogen.

- **Fundstelle:** `src/server/leitungsdaten.cpp:286` (Gruppen ungefiltert), `src/kern/vorstellung.cpp:55` (nimmt Disqualifizierte ausdrücklich nicht heraus). Der Ausdruck der Gruppen filtert mit `antretendePaare` (`src/druck/listen.cpp:1679` ff.), der Saalmonitor auch (`src/server/monitorfolge.cpp:247-255`, gelesen).
- **Schritte:** Zwischenrunde mit 12 Paaren ausgelost, Nr. 53 disqualifiziert ab dem ersten Tanz (Tablet „Auslosung“, Druck „Rundenauslosung nach Gruppen“). Ebenso Endrunde, Nr. 2 disqualifiziert ab dem ersten Tanz (Vorstellung).
- **Erwartet:** Das Paar fehlt überall oder ist gekennzeichnet.
- **Tatsächlich:** Papier „Gruppe 1: 58, 59, 61, 63, 71“, Tablet „53 58 59 61 63 71“, ohne Warnung (`passt: true`). In der Vorstellung steht das disqualifizierte Paar auf Tablet und Papier, ohne Kennzeichen; „6 Paare“. „Rundenauslosung nach Paaren“ führt Nr. 53 mit Gruppen weiter.
- **Einschränkung:** betrifft Disqualifikationen, die vor Aufruf oder Vorstellung eingetragen sind. „Nicht angetreten“ ist in der Vorstellung richtig herausgenommen.
- **Beleg:** ausgeführt (`sz.txt`, `sz2.txt`, `w-dq.png`).
- **Vorschlag:** überall `antretendePaare()` verwenden.
- **Test:** Runde mit Disqualifikation ab Tanz 0; Nummern aus `leitungTeil(auslosung)`, `vorstellung()` und den Ausdrucken müssen gleich sein und das Paar nicht enthalten.

### R2-MT-2 Während des Kleinen Finales stellt das Tablet das Große Finale vor

Prüfer: moderation-turnierleitung. Herkunft: übersehen (vorstellung.cpp und leitungsdaten.cpp unverändert seit 29.12.; nie gemeldet). Nachprüfung: Am Code nachvollzogen.

- **Fundstelle:** `src/kern/vorstellung.cpp:45-49` (letzte Platzierungsrunde gewinnt), `src/server/leitungsdaten.cpp:235`; Text `src/server/web/app.js:914`, `:961`.
- **Schritte:** Regionalliga, 7 Teams, nach der Vorrunde Kleines Finale (2) und Großes Finale (5) angelegt, beide gelost, laufende Runde Kleines Finale. Reiter „Vorstellung“.
- **Erwartet:** Teams 89 und 87.
- **Tatsächlich:** „Reihenfolge: Endrunde, nach Startnummer“ und die Teams 85, 90, 84, 86, 88 des Großen Finales, eine Rundenwahl gibt es im Reiter nicht. „nach Startnummer“ stimmt auch nicht, es ist die geloste Folge. Reiter „Auslosung“ zeigt für das Kleine Finale nur „Gruppe 1: 89, Gruppe 2: 87“, ohne Teamnamen. „Zwischenstand“ nennt „Qualifiziert für die Großes Finale (5)“ und „Ausgeschieden (0)“; die zwei Teams des Kleinen Finales fehlen ohne Hinweis.
- Die gedruckte Vorstellungsliste der Runde ist richtig (89, 87).
- **Folge auch ohne Formation:** Für Zwischenrunde oder Halbfinale bietet das Tablet nur „alle Starter“ samt Ausgeschiedenen, das Papier jede Runde.
- **Beleg:** ausgeführt (`sz4.txt`, `w-liga.png`).
- **Vorschlag:** laufende Runde vorbelegen, Rundenwahl wie in den anderen Reitern, Hinweis „in ausgeloster Startfolge“.
- **Test:** Turnier mit beiden Finals, `ablauf.runde` = Kleines Finale; `leitungTeil("vorstellung")` muss die zwei Teams in Startfolge liefern.

### R2-MT-3 Angesetzte Stichrunde kommt auf dem Tablet nicht vor

Prüfer: moderation-turnierleitung. Herkunft: übersehen (teilErgebnis unverändert seit 29.12.; AA-3 betraf nur Urkunden). Nachprüfung: Am Code nachvollzogen.

- **Fundstelle:** `src/server/leitungsdaten.cpp:536-543` (prüft nur `endrundeAuswertbar`); die Siegerehrungsliste prüft Stichrunden (`src/druck/moderationslisten.cpp:84-95`).
- **Schritte:** Endrunde mit Gleichstand um Platz 1 nach Regel 11, Stichrunde angesetzt, nicht getanzt. Alle Reiter und „Zeitplan“ geöffnet.
- **Erwartet:** „Stichrunde um Platz 1 offen“, dazu Paare und Tänze.
- **Tatsächlich:** Das Wort Stichrunde steht nirgends. „Ergebnis“ zeigt zweimal „1.–2.“, oben wird „Start melden: Siegerehrung“ angeboten. Das Papier verweigert die Siegerehrungsliste richtig („Die Stichrunde um Platz 1 ist noch nicht ausgewertet“).
- Nebenbefund Papier: Ist über den Gleichstand noch nicht entschieden, druckt die Siegerehrungsliste „1.–2.“ ohne Hinweis, dass eine Stichrunde möglich ist.
- **Beleg:** ausgeführt (`sz.txt`, `w-stich.png`).
- **Vorschlag:** denselben Sperrgrund wie die Siegerehrungsliste auf dem Tablet zeigen, dazu Paare und Tänze der Stichrunde.
- **Test:** offene Stichrunde; `leitungTeil("ergebnis")` muss einen Hinweis mit „Stichrunde“ tragen.

### R2-AG-1 Webseite meldet „ausgeschieden“, wo noch um Plätze getanzt wird

Prüfer: ausgaben-abgleich. Herkunft: übersehen (htmlexport.cpp:2005 vor 0d46d65 (6ab94d88); nie gemeldet). Nachprüfung: Am Code nachvollzogen.

- **Turnier/Zustand:** DTV-Formation mit Kleinem Finale, JMC mit Platzierungsrunde, TAF Battle mit Battle um Platz 3; ab angelegter Folgerunde bis nach dem Abschluss.
- **Steht:** `turnier-1-runde-n.html` (de und en) führt alle, die nicht ins erste Finale kommen, unter „ausgeschieden“. Gedruckte „Ausgeschiedene Paare“: „In dieser Runde ist kein … ausgeschieden“. Video: „In dieser Runde ist niemand ausgeschieden“. Feed: `qualified:false`, aber `next` zeigt auf das zweite Finale.
- **Beispiel:** JMC, Nr. 5, 8, 1: HTML „ausgeschieden“, sie tanzen die Platzierungsrunde. Battle, Nr. 4 und 7: HTML „ausgeschieden“, sie tanzen um Platz 3.
- **Fundstelle:** `src/html/htmlexport.cpp:2005-2007` (nur Hoffnungsrunde abgefangen). Beleg: ausgeführt (`jmc`, `formation`, `taf_battle`).
- **Reproduktion:** Vorrunde werten, weiter bis die erste Finalrunde ausgelost ist, HTML-Export, Seite der Vorrunde bzw. des Halbfinales öffnen.
- **Soll/Ist:** Soll: je Gruppe die Zielrunde („weiter in das Kleine Finale / die Platzierungsrunde / die Battle um Platz 3“). Ist: „ausgeschieden“.
- **Vorschlag:** Die zweite Gruppe nach dem Feld der übrigen Folgerunden benennen, so wie bei der Hoffnungsrunde.
- **Test:** HTML-Export eines Turniers mit zweitem Finale; kein Paar aus dessen Startfeld darf unter „ausgeschieden“ stehen.

### R2-AG-2 Qualifikationsübersicht nennt die falsche Zielrunde

Prüfer: ausgaben-abgleich. Herkunft: übersehen (unterlagen.cpp:638 unverändert seit 29.12.; nie gemeldet). Nachprüfung: Am Code nachvollzogen.

- **Turnier/Zustand:** wie AG-1, gedruckte Liste „Qualifikationsübersicht“ ab angelegter Folgerunde.
- **Steht:** Überschrift „Halbfinale → Battle um Platz 3“, darunter „weiter“ bei Nr. 3 und 5. Genau diese beiden tanzen um **Platz 1**; Nr. 4 und 7, die um Platz 3 tanzen, haben eine leere Spalte. JMC: „Vorrunde → Platzierungsrunde“ mit „weiter“ bei den fünf Endrundenteilnehmern. Formation: „Vorrunde → Kleines Finale“ mit „weiter“ bei den sechs des Großen Finales; die erklärende Kopfzeile (Zeile 643) kommt bei dieser Form nicht. Monitor, Video und „Qualifizierte Paare“ nennen die Zielrunde richtig.
- **Fundstelle:** `src/druck/unterlagen.cpp:638` (`rundeName(t, ri) → rundeName(t, ri + 1)`), „weiter“ Zeile 685 meint aber das Feld der übernächsten Runde. Beleg: ausgeführt.
- **Soll/Ist:** Überschrift und „weiter“ müssen dieselbe Runde meinen.
- **Vorschlag:** Zielrunde wie im HTML-Export über `rundeDerGewaehlten` bestimmen und die Teilnehmer des zweiten Finales ausschreiben.
- **Test:** Für jede Zeile mit „weiter“ muss die Startnummer im Feld der in der Überschrift genannten Runde stehen (JMC, Battle, Formation).

### R2-AG-3 Sichtung: Punkte und Reihenfolge nach Punkten gehen nach draußen, Klassen fehlen

Prüfer: ausgaben-abgleich. Herkunft: übersehen (webserver.cpp, tvexport.cpp, leitungsdaten.cpp alt; TAF-1 meldete nur HTML-Seite). Nachprüfung: Am Code nachvollzogen.

- **Turnier/Zustand:** TAF „Discofox Sichtung“, abgeschlossen (`taf_sichtung`).
- **Steht:** Saalmonitor-Rotation, HTML, Feed, Video, Druck: nur Klassen (S, A, B, C).
  - Webschnittstelle `/api/turnier/1/ergebnis` und damit `/monitor?turnier=1` („Endergebnis“): keine Klassen, sondern Punkte (4,000 … 1,000), absteigend sortiert.
  - TV-Export `final/results.csv`: `score` 4.00 … 1.00 in derselben Reihenfolge, keine Klasse.
  - Intern: Tablet der Turnierleitung zeigt eine leere Spalte „Platz“ und keine Klasse; der Reiter „Ergebnis“ im Fenster zeigt Plätze „1.–2.“, „3.–4.“ …, die es nicht gibt. Wer daraus ansagt, verkündet eine Rangfolge.
- **Widerspricht:** `docs/html-export.md:243`, `docs/live-ergebnisdaten.md:102`, Kommentar `htmlexport.cpp:1682` (TAF D.9.2: Reihenfolge verriete die Platzierung).
- **Fundstelle:** `src/server/webserver.cpp:232` ff. (kein `istSichtung`), `src/tvexport/tvexport.cpp:83` und `:106`, `src/server/leitungsdaten.cpp:548`. Beleg: ausgeführt (JSON/CSV/Widgettabelle erzeugt); die Darstellung im Browser nur gelesen (`web/app.js:528`, `ergebnisTabelle`).
- **Vorschlag:** `istSichtung` in diesen Ausgaben wie im Monitor behandeln (Klasse statt Platz und Punkte, nach Klasse und Startnummer).
- **Test:** Abgeschlossene Sichtung; Web-JSON und TV-Dateien dürfen weder Punkte noch Platz enthalten und müssen die Klasse nennen.

### R2-AG-4 Kombiniertes Turnier: Turnierbericht des Partnerturniers meldet 0 Paare

Prüfer: ausgaben-abgleich. Herkunft: übersehen (unterlagen.cpp:215 und listen.cpp:2396 unverändert seit 29.12.; nie gemeldet). Nachprüfung: Am Code nachvollzogen.

- **Turnier/Zustand:** Demotag, „Jugend B Latein“ (getanzt in „Junioren II B Latein“), abgeschlossen.
- **Steht:** Turnierbericht: „Paare gemeldet 0 (davon 0 nachgemeldet)“, „Paare angetreten 0“, „Beginn / Ende – / –“, kein Abschnitt „Runden“. „Startliste“: „Zum Turnier ist noch kein Paar gemeldet“. Reiter „Ergebnis“ im Turnierfenster: „Noch keine Endrunde angelegt“. Ergebnisliste, Urkunden, Siegerehrung, Monitor und HTML zeigen dagegen 7 Paare mit Plätzen.
- **Fundstelle:** `src/druck/unterlagen.cpp:214` (zählt `t.meldungen`, beim Partner leer), `src/druck/listen.cpp:2401`, `src/app/seiten.cpp:3003`. Beleg: ausgeführt. Der Vermerk nach F I 6.2.7 steht im selben Bericht richtig, der Bericht ist also für den Partner vorgesehen.
- **Soll/Ist:** Zahlen und Runden aus dem führenden Turnier, auf die Paare des Partners eingeschränkt.
- **Nebenpunkt (keine eigene Zählung):** Zum selben Titel „Junioren II B Latein“ sagt der Monitor „6 Starter“, HTML „14 gemeldet, 13 gestartet“, der Turnierbericht „13 angetreten“ (gemeinsames Feld gegen eigenes Feld).
- **Vorschlag:** Bericht, Startliste und Ergebnisreiter wie `ergebnisliste` über `fuehrendesTurnier` umleiten.
- **Test:** Kombiniertes Turnier; Turnierbericht des Partners nennt dieselbe Paarzahl wie dessen Ergebnisliste.

### R2-ESV-1 Eine HTTP-200-Antwort ohne ESV-Antwortobjekt gilt als angenommen

Prüfer: esv-schnittstelle. Herkunft: übersehen (esvclient.cpp:276 unverändert seit 29.12.; nie gemeldet). Nachprüfung: Am Code nachvollzogen.

- Fundstelle: `src/esv/esvclient.cpp:276-278` (`if (antwort.code < 400) return {};`); Folge in `src/app/exportdialoge.cpp` (`EsvDialog::sende`) und `src/app/esvausfaelle.cpp:134`.
- Schritte: Ergebnis senden, Gegenstelle antwortet mit 200 und einer HTML-Seite.
- Erwartet: „Antwort nicht lesbar, offen, ob das Ergebnis ankam“, der Punkt bleibt offen.
- Tatsächlich: „Von der ESV angenommen (5239 Bytes, Code 200).“, `esvErstellt` = true. Ebenso bei leerem Rumpf, abgeschnittenem `{"code":604,…`, JSON ohne `code` und einem Rumpf, der stehen bleibt oder abbricht. Auch die Ausfallmeldung verschwindet aus der Liste. Die Doku nennt das Antwortobjekt bei allen Schreibzugriffen (`docs/schnittstelle-esv.md:39`).
- Einschränkung: Eine WLAN-Anmeldeseite scheitert bei https meist am Zertifikat. Wartungsseite, Zwischenrechner und abgebrochener Rumpf bleiben. Wie die echte ESV eine Annahme beantwortet, ist nicht erprobt.
- Beleg: ausgeführt (`p4`, `ui.py` Fälle 1 und 7).
- Vorschlag: Beim Schreiben nur ein lesbares Antwortobjekt mit `code` 2xx als Annahme werten, sonst „offen“ melden.
- Test: Senden gegen 200 mit HTML, leerem und abgeschnittenem Rumpf; erwartet Fehler und unveränderter Merker.

### R2-ESV-2 Kombiniertes Turnier, das zweite Ergebnis wird nicht angemahnt und bleibt nach einer Korrektur veraltet

Prüfer: esv-schnittstelle. Herkunft: übersehen (abschluss.cpp:98 und ablauf.cpp:287 unverändert seit 29.12.; nie gemeldet). Nachprüfung: Am Code nachvollzogen: `unterlagenVeraltet` setzt nur das eigene Turnier zurück.

- Fundstelle: `src/kern/abschluss.cpp:98`, `src/kern/auswertung.cpp:1041` (nur der eigene Merker), `src/kern/ablauf.cpp:287-290` (`unterlagenVeraltet` setzt nur das übergebene Turnier zurück).
- Schritte: (a) Kombination tanzen, nur das führende Turnier senden. (b) Beide senden, dann eine Wertung korrigieren.
- Erwartet: Das führende Turnier, in dem gearbeitet wird, nennt auch die Datei des Partners als offen; nach der Korrektur sind beide neu zu senden.
- Tatsächlich: (a) Die Abschlussliste des führenden Turniers nennt keine offene ESV-Datei mehr, der Partner fehlt beim Verband. Nur die Liste des Partners selbst enthielte den Punkt. (b) Führend `esvErstellt` = 0, Partner bleibt 1: Beim Verband bleibt dessen altes Ergebnis stehen.
- Beleg: ausgeführt im Kern (`p3` Fall 12, `p6` Fall K). Nicht an der Oberfläche geprüft: ob das Fenster des Partners seine Liste zeigt. In `docs/hilfe-turniertag.md` fand die Suche keinen Hinweis auf zwei Dateien.
- Vorschlag: Merker der Kombination gemeinsam zurücksetzen und in der Abschlussliste des führenden Turniers beide ESV-Dateien führen.
- Test: Kombination mit nur einem gesendeten Turnier und Korrektur nach beiden Sendungen; erwartet je ein offener Punkt für den Partner.

### R2-KW-1 Zweites Enter nach einer Teilzahlung bucht den Rest

Prüfer: kassenwart. Herkunft: übersehen (startgeld.cpp:254-259 und :343 unverändert seit 29.12.; nie gemeldet). Nachprüfung: Am Code nachvollzogen. Vom Prüfer als P0 gemeldet, siehe Abschnitt 4.

- Beleg: ausgeführt (Widget StartgeldBereich, Enter-Ereignis).
- Schritte: Paar mit offen 22,50 im Check-in, „10“ tippen, Enter, noch einmal Enter (etwa um den Dialog zu speichern). Zweiter Klick auf „Bezahlt buchen“ wirkt genauso.
- Erwartet: eine Buchung 10,00. Tatsächlich: nach der Buchung steht „12,50“ wieder im Feld, das zweite Enter bucht es; Liste 22,50 bar, Kassette 10,00.
- Fundstelle: `src/app/startgeld.cpp:258` (`aktualisiere` belegt mit dem Rest vor, aufgerufen nach jeder Buchung, :343), Enter `:213`.
- Vorschlag: Nach einer eigenen Buchung bleibt das Feld leer. Test: Teilbetrag buchen, zweites Enter, es bleibt bei einer Buchung.

### R2-KW-2 Zwei Kassen kassieren dasselbe Paar doppelt

Prüfer: kassenwart. Herkunft: übersehen (kern/startgeld.cpp:194 und aktualisiereStand seit 29.12.; nie gemeldet). Nachprüfung: Am Code nachvollzogen.

- Beleg: ausgeführt (zwei StartgeldBereich auf demselben Stand; `standNeu` ruft genau `aktualisiereStand`, `src/app/checkin.cpp:677`). Mit zwei echten Rechnern nicht nachgestellt.
- Schritte: Kasse A und B öffnen dasselbe Paar; A bucht 22,50; in B „Bezahlt buchen“.
- Erwartet: B bietet nichts mehr an oder fragt nach. Tatsächlich: Kopf zeigt „offen 0,00“, das Feld bleibt „22,50“, Knopf aktiv; B bucht ohne Hinweis; bezahlt 45,00, überzahlt 22,50.
- Fundstelle: `src/app/startgeld.cpp:267` (`aktualisiereStand` lässt das Feld, wie es ist), `src/kern/startgeld.cpp:196` (keine Prüfung auf Überzahlung).
- Vorschlag: Ändert sich der offene Betrag von außen und ist das Feld unangetastet, neu vorbelegen und melden. Test: A bucht, B `aktualisiereStand`, B-Feld leer, `buche` scheitert.

### R2-KW-3 Abgesagtes Turnier bleibt Forderung, keine Rückzahlung sichtbar

Prüfer: kassenwart. Herkunft: übersehen (sollDerMeldung unverändert seit 29.12.; nie gemeldet). Nachprüfung: Am Code nachvollzogen. Ob bei einer Absage erstattet wird, entscheidet der Nutzer (Frage 2).

- Beleg: ausgeführt (Zustand Ausgefallen, Abrechnung erzeugt).
- Schritte: Paare zahlen; Turnier A absagen (`lasseTurnierAusfallen`); Abrechnung und Startgeldfenster ansehen.
- Erwartet: Soll des abgesagten Turniers 0 (oder sichtbar als „abgesagt, zu erstatten“). Tatsächlich: Soll unverändert, nicht zahlende Paare stehen mit dem vollen Betrag unter „Offene Beträge“, überzahlt 0,00; nichts nennt die Absage.
- Fundstelle: `src/kern/startgeld.cpp:91` (`sollDerMeldung` kennt `Ablaufzustand::Ausgefallen` nicht), `src/kern/ablauf.cpp:262`. In den Festlegungen (`src/kern/startgeld.h`) und `docs/offene-punkte.md` nicht entschieden.
- Vorschlag: Nutzer entscheidet; mindestens Kennzeichnung je Turnier und Liste „zu erstatten“. Test: nach Ausfall Soll 0 und überzahlt = gezahlter Betrag.

### R2-CH-1 Tanzende Paare lassen sich im Check-in ohne Rückfrage als „fehlt unentschuldigt“ speichern

Prüfer: checkin-helfer. Herkunft: aus Korrektur (Lücke in CH-1 (363919e5): Sperre nur für abgeschlossene Turniere). Nachprüfung: Am Code nachvollzogen.

**Tanzende Paare lassen sich ohne Rückfrage und ohne Warnung als abwesend speichern.**
- Schritte: Check-in, Arbeitsbereich "Hauptgruppe B Standard" (Zustand läuft, Nr. 52 steht in Runde 1 und 2), Paar öffnen, Zustand "fehlt unentschuldigt", "Nur speichern".
- Erwartet: Sperre oder Rückfrage ("Das Paar tanzt schon").
- Tatsächlich: "Gespeichert", Kopf zählt "2 fehlen". In der Datei steht `fehltUnentschuldigt` für ein Paar mit Runden. Im Dialog steht nur "Runden schon angelegt".
- Folgen (gelesen): Turnierbericht zählt es als "unentschuldigt" und nicht als angetreten (`src/druck/unterlagen.cpp:222-226`); ESV-Status 3 (`src/esv/zuordnung.cpp:162-170`, `src/esv/ergebnis.cpp:916`); HTML-Startliste "nicht am Start" (`src/html/htmlexport.cpp:1873`).
- Ursache: `rundenHinweis` warnt nur beim Setzen auf "anwesend" (`src/app/checkin.cpp:425`); `checkeEin` sperrt nur abgeschlossene Turniere (`src/kern/checkin.cpp:360-362`; der Kommentar dort nennt genau diese Folge).
- Auch in `--demo` nachgestellt: Turnierfenster zeigt "abgeschlossen", das Paar ließ sich trotzdem auf "fehlt unentschuldigt" setzen (dort ist das Turnierende nicht gesetzt).
- Test: Kerntest, der für ein Paar mit Runde `checkeEin(..., FehltUnentschuldigt)` aufruft und Ablehnung (oder verlangte Bestätigung) erwartet.

### R2-UX-1 Reiter „Runden“ startet das Turnier an allen Prüfungen vorbei; danach steht „✓ abgeschlossen“

Prüfer: ux-turnierpraktiker. Herkunft: übersehen (7c060c4). Nachprüfung: Am Code nachvollzogen.

- **Bildschirm:** Turnierfenster, Reiter „Runden“ vor der ersten Runde, Knopf „Endrunde aus Startliste anlegen (5 Paare)“.
- **Schritte:** `--demo`, „Hauptgruppe B Standard“ doppelklicken. Der Reiter „Check-in“ sperrt den Start: 3 statt 5 Wertungsrichter, Genehmigung nach D 8.1.8 fehlt. Reiter „Runden“ wählen, Knopf klicken.
- **Erwartet:** dieselbe Sperre oder ein Verweis auf den Check-in.
- **Tatsächlich:**
  1. Die Endrunde entsteht mit einem Klick, ohne Rückfrage. Alle fünf Paare sind drin, obwohl keines als anwesend vermerkt ist. (Der Code lässt das bewusst zu, wenn noch niemand vermerkt ist; der Text auf der Seite nennt „gemeldete und anwesende Paare“.)
  2. Der Reiter „Check-in“ ist weg. Man landet in einer anderen Erfassung ohne „Weiter“ und ohne Unterlagen. Erst nach einem Reiterwechsel erscheint der geführte Ablauf, gleich bei „Wertungen erfassen“. Dort steht die fehlende Genehmigung nur noch als Hinweis; auswerten geht.
  3. Nach der Auswertung steht oben „✓ abgeschlossen“, auch auf dem Reiter „Abschluss“, während darunter „6 Punkte vor dem Abschluss offen, davon 1 Fehler“ steht. Die Übersicht meldet „Alle Turniere sind erledigt“, ohne den Zusatz „ohne Turnierende“ des normalen Wegs.
  4. Unter den sechs offenen Punkten fehlt die Genehmigung; nur ein leeres Kästchen steht darunter.
- **Folge:** Wer den Reitern von links nach rechts folgt, kann hier landen und am Abend den Abschluss (Bericht, ESV-Datei) vergessen.
- **Vorschlag:** Den Knopf vor der ersten Runde entfernen und auf „Check-in“ verweisen, oder `starthindernisse` davor prüfen und den Ablauf als „läuft“ führen. Nebenbei: Der Rundenplan darüber nennt „General Look → Endrunde“, angelegt wird nur die Endrunde.
- **Fundstelle:** `src/app/runden.cpp:614-620`, `:1307-1331`, `:1356-1372`; Zustand `src/kern/stammdaten.cpp:380-420`. Gleichartiger Knopf `src/app/seiten.cpp:3315` (nur gelesen). Bilder `cc1` bis `cc7`.
- **Beleg:** ausgeführt.
- **Test:** Selbsttest: Turnier mit 3 von 5 Wertungsrichtern ohne Genehmigung, Knopf auslösen; es darf keine Runde entstehen, und ohne Turnierende darf der Zustand nie „abgeschlossen“ heißen.

### R2-GV-1 Ersatzrechner mit älterer Sicherung verwirft still den neueren Stand an den Arbeitsplätzen

Prüfer: grossveranstaltung. Herkunft: aus Korrektur (363919e, Lücke zu pruefung-2026-12-31 NP-2). Nachprüfung: Am Code nachvollzogen: Gemeldet werden nur die eigenen Eingaben.

- **Lage:** S5 b mit S12. Fundstellen: `src/app/netzdialoge.cpp:402-450` (Meldungen nur zu Eingaben „an diesem Rechner gemacht“), `src/app/netzbetrieb.cpp:1232-1312`.
- **Schritte** (Skript `arbeit/grossveranstaltung/k4.py`, `k9_…`, zweimal gleich): Kopie der Datei beiseitelegen. Platz 1 führt „Open Senior II Standard“ zu Ende, der Hauptrechner „Hauptgruppe C Latein“ bis zur Endrunde. Platz 1 zeigt beide (5 und 3 Runden). Hauptrechner hart aus, Ersatzrechner öffnet die Kopie, Platz 1 trennt und verbindet neu.
- **Erwartet:** Der Platz hält den neueren Stand fest oder nennt wenigstens jedes Turnier, das am Ersatzrechner älter ist.
- **Tatsächlich:** Danach haben beide Turniere überall 0 Runden. Gesichert und gemeldet ist nur das selbst geführte. „Hauptgruppe C Latein“ nennt keine Meldung, am Ersatzrechner erscheint gar keine. Nach dem Trennen, vor dem neuen Verbinden, waren die 3 Runden am Platz noch da.
- **Folge:** Betroffen ist alles, was am Hauptrechner geführt wird, also auch jedes Turnier mit Digis. Dafür gibt es keine Zettel zum Nachtippen.
- **Einordnung:** Die Hilfe (`docs/hilfe-turniertag.md:245`) sagt allgemein, dass nach der letzten Sicherung Eingegebenes fehlt; „Hauptrechner werden …“ ist bekannt offen. Neu ist, dass der vorhandene neuere Stand ohne Hinweis überschrieben wird. Im Versuch entstand zwischen Kopie und Ausfall keine weitere Sicherung. Im Betrieb begrenzen Sicherungen alle 10 Minuten und am Rundenende auf einem zweiten Ziel den Verlust.
- **Beleg:** ausgeführt.
- **Szenario:** Angenommen, der Hauptrechner führt ein Turnier und ein Arbeitsplatz zeigt drei Runden davon. Wenn der Hauptrechner ausfällt, ein Ersatzrechner eine Sicherung von vor dem Turnier öffnet und der Arbeitsplatz sich neu verbindet, dann nennt der Arbeitsplatz das Turnier und hält die drei Runden zum Übernehmen bereit.
- **Test:** dieses Szenario in `3-rechnerausfall.feature`.

### R2-NP-01 Ohne Netz eingegebene Wertung wird bestätigt, aber nicht übernommen

Prüfer: netzwerk-pechvogel. Herkunft: übersehen (7c060c4, 155254fa). Nachprüfung: Am Code plausibel, nicht selbst nachgestellt.

Beleg: **ausgeführt** (eigenes Prüfprogramm gegen `libnetzbetrieb.a`, Verdichtung ab Werk bei 64 Änderungen, zweimal gleich).

Reihenfolge:
1. AP1 hält Turnier 1. Der Hauptrechner fällt aus.
2. AP1 wertet ohne Netz weiter (Auftrag 1 wartet).
3. Ein Ersatzrechner öffnet dieselbe Datei und stellt bereit. AP1 folgt ihm von selbst.
4. Der Ersatz fragt: „Darf AP1 Turniere führen?“ Die Frage bleibt zunächst stehen; Auftrag 1 wird zurückgestellt.
5. AP1 bucht inzwischen ein Startgeld (Auftrag 2). Das wird angenommen.
6. Am Ersatz fallen mindestens 64 weitere Änderungen an (im Test 70), das Protokoll wird verdichtet.
7. Die Turnierleitung antwortet „Ja“. AP1 sendet Auftrag 1 erneut.

- **Erwartet:** Die Wertung steht am Ersatz, oder sie liegt in „Nicht übertragene Eingaben“.
- **Tatsächlich:** Der Ersatz antwortet „Doppelt“, AP1 verbucht „Auftrag 1 bestätigt“. Danach steht an beiden Rechnern der alte Stand, 0 offene Eingaben, Ampel grün. AP1 meldet „Es wurde während der Unterbrechung am Hauptrechner geändert“; das stimmt nicht, geändert wurde ein anderes Turnier. Ein Sicherungspfad fehlt, das Turnier steht nicht in der Prüfliste. Die Wertung liegt nur in `bestaetigt/…-1.json` im Datenordner, worauf nichts hinweist.
- **Gegenprobe:** Ohne Schritt 5 oder ohne Schritt 6 kommt die Wertung an.
- **Ursache:** `src/netz/aenderungsprotokoll.cpp:197` setzt voraus, dass Aufträge eines Rechners der Reihe nach kommen. `src/netz/verbindung.cpp:437-440` stellt bei offener Freigabe einen Auftrag zurück und lässt spätere durch. `Netzbetrieb::verliereTurnier` (`src/app/netzbetrieb.cpp:912`) sichert nicht, weil der Auftrag als bestätigt gilt.
- **Test:** `tst_netzbetrieb`: Freigabe offen, Startgeld buchen, 64 Änderungen, „Ja“; die Wertung muss am Hauptrechner stehen.

### R2-NP-02 Hintergrundbild und schwaches WLAN: Arbeitsplätze verbinden sich endlos neu

Prüfer: netzwerk-pechvogel. Herkunft: aus Korrektur (2f29bfc (Korrektur zu pruefung-2026-12-31 NP-5)). Nachprüfung: Am Code plausibel, nicht selbst nachgestellt.

Beleg: **ausgeführt, Leitung simuliert** (Relais mit begrenztem Durchsatz auf localhost, Standardzeiten, erfundene Veranstaltung mit 75 Turnieren und 1218 Startern). Ein Bild steht für zufällige, nicht weiter packbare Daten der genannten Größe.

Schritte: Urkunde mit Hintergrundbild anlegen, 12 Arbeitsplätze verbinden, am Hauptrechner **eine** Startgeldbuchung.

| Bild | Gemeinsame Leitung | Ergebnis nach der Buchung |
|---|---|---|
| keins | 5 Mbit/s | nach 4 s überall da, immer grün |
| 0,45 MB | 10 Mbit/s | 3 Neuverbindungen, nach 12 s überall da |
| 0,45 MB | 5 Mbit/s | 9 Neuverbindungen, nach 20 s überall da |
| 0,9 MB | 10 Mbit/s | in 32 s bei **keinem** Platz angekommen, 48 Neuverbindungen |
| 1,5 MB | 20 Mbit/s | in 60 s bei **keinem** Platz angekommen, 84 Neuverbindungen, 126 MB übertragen |

Erstes Verbinden:

| Plätze | Bild | Leitung | Stand vollständig da |
|---|---|---|---|
| 1 | 0,45 MB | 1 Mbit/s | nach 5,9 s |
| 1 | 0,45 MB | 0,5 Mbit/s | in 45 s nie |
| 12 | 1,5 MB | 20 Mbit/s | in 45 s bei keinem |
| 12 | 1,5 MB | 50 Mbit/s | nach 6,3 bis 6,9 s |
| 29 | keins | 20 Mbit/s | nach 3,6 bis 4,4 s |

- **Erwartet:** Langsam, aber es kommt an; laufender Empfang gilt als Lebenszeichen.
- **Tatsächlich:** Der Stand ist eine einzige Nachricht. Dauert sie länger als 6 s, wird die Ampel rot, der Platz bricht ab und beginnt von vorn. Das hört nicht von selbst auf.
- **Fundstelle:** `src/netz/verbindung.cpp:739-742` (Neuverbinden bei Rot), `:878` und `:909` (Lebenszeichen nur bei vollständiger Nachricht).
- **Bekannt ist nur** die Datenmenge (`docs/offene-punkte.md`, „Layout-Bilder liegen im Kopf“). Neu ist, dass daraus eine Endlosschleife wird.
- **Umweg:** Bild entfernen oder Kabel statt WLAN.
- **Test:** `tst_netzbetrieb` mit gedrosselter Leitung: Übertragung über 6 s muss ohne Neuverbindung ankommen.

### R2-DS-1 PIN-Bremse zählt nach jeder gültigen Anmeldung wieder von vorn

Prüfer: datenschutz-sicherheit. Herkunft: übersehen (7d0e109; verwandt mit „PIN-Bremse nur je Adresse“ (pruefung-unabhaengig-2026-12-30)). Nachprüfung: Am Code nachvollzogen.

- Fundstelle: `src/server/digidienst.cpp` `anmelden` (`versuche = {0, 0}` nach gültiger PIN) und `fragePin` (gleiche Zeile im Erfolgszweig).
- Schritte: Code lesen; beide Zähler gelten je Absenderadresse, nicht je Wertungsrichter oder insgesamt.
- Erwartet: Fehlversuche bleiben gezählt, auch wenn dazwischen eine Anmeldung gelingt. Tatsächlich: Jede gültige PIN löscht den Zähler der Adresse. Bei `anmelden` geschieht das auch, wenn danach die Rückfrage „schon angemeldet“ folgt.
- Wer: jemand mit einer eigenen gültigen PIN im selben Netz. Aufwand: mittel, ein Skript. Schaden: Zugang als anderer Wertungsrichter, also fremde Wertung.
- Bemerkbar: Das verdrängte Gerät zeigt einen Hinweis, das Digi-Protokoll nennt die Verdrängung. Fehlversuche über die App (`fragePin`) stehen nur im Flugschreiber, nicht im Digi-Protokoll. Fest zugeordnete Digis sind geschützt: Eine Anmeldung von anderem Gerät wird abgelehnt.
- Beleg: gelesen. Widerlegungsversuch: `tst_digi::zuVieleFehlversuche` und die Tests der PIN-Frage prüfen die Sperre, der gesuchte Fall kam in den durchgesehenen Stellen nicht vor.
- Abhilfe: Zähler bei Erfolg nicht löschen, sondern mit der Zeit abklingen lassen; zusätzlich eine Grenze über alle Adressen mit Warnung am Turnierrechner.
- Test: Mehrere Fehlversuche, eine gültige Anmeldung und weitere Fehlversuche von einer Adresse müssen zur Sperre führen, für `anmelden` und `fragePin`.

### R2-DB-1 Dialog „Sicherungen“ friert das Programm ein

Prüfer: dauerbetrieb. Herkunft: übersehen (7c060c4). Nachprüfung: Am Code nachvollzogen.

- Fundstelle: `src/app/sicherungsdialog.cpp:196` (`aktualisiere` ruft `sicherungen()`), `:158` (erneut nach jeder neuen Sicherung); `src/daten/sicherung.cpp:360` und `:332` (`pruefeSicherung` liest und parst jede Datei vollständig).
- Schritte: Große Veranstaltung (Messlauf-Datei: 105 Turniere, 8,3 MB, Sicherung 1,6 MB), 100 bzw. 190 bzw. 600 Sicherungen im Sicherungsordner, Datei → Sicherungen …
- Erwartet: Liste in höchstens ein bis zwei Sekunden, Oberfläche bedienbar.
- Tatsächlich: `sicherungen()` braucht 11,9 bis 12,8 s bei 100 (Last 2,4), 23,2 s bei 190 (Last 5,5), 87 s bei 601 Einträgen (Last 2,7). Rund 120 bis 145 ms je Datei, linear. Der Aufruf läuft im Oberflächen-Thread; dort laufen auch Webserver, Digis und Check-in-Plätze. Bleibt der (nicht modale) Dialog offen, wiederholt sich das nach jeder Zettel-Sicherung. Nach drei Tagen sind laut Simulation der Aufräumregel rund 190 Dateien zu erwarten, dazu Turnierende-Stände, die nie entfernt werden.
- Beleg: ausgeführt (Funktion direkt gegen die fertigen Bibliotheken), Aufruf im Dialog gelesen.
- Vorschlag: Liste sofort aus Dateinamen und Größe füllen und Inhalt erst für die gewählte Zeile (oder im Hintergrund mit Zwischenspeicher) prüfen.
- Testidee: In `tst_sicherung` 200 Sicherungen einer großen Veranstaltung anlegen und verlangen, dass das Auflisten unter einer festen Zeit bleibt bzw. keine Datei vollständig parst.

## 4. Zurückgestuft und zusammengeführt

- **R2-KW-1 (P0 auf P1):** Die falsche Buchung entsteht erst durch ein zweites Enter oder einen zweiten Klick, steht sichtbar in der Liste und lässt sich zurücknehmen.
- **R2-TQ-1 bis R2-TQ-5 (P1 auf P2):** Es sind Lücken in den Tests. Einen Fehler im Programm hat der Prüfer an diesen Stellen nicht nachgewiesen. TQ-4 ist bestätigt: Auf GitHub liefen 126 Tests, auf dem Entwicklungsrechner sind es 189.
- **R2-CH-2 (P1 auf P2):** Einstufung wie am 30.12.
- **Zusammengeführt:** TL-4 mit R2-UX-5, MOD-1 mit R2-MT-2, MOD-2 mit R2-MT-5. Es gilt die höhere Einstufung. In den Zeilen je Prüfergruppe zählen MOD-1 und MOD-2 bei den bisherigen, MT-2 und MT-5 bei den neuen Prüfern, in der Summe einmal.
- **Nur zum Teil gleich, einzeln gezählt:** R2-MT-4 und R2-MOD-8, R2-MT-18 und R2-DTV-Z-04, R2-CH-7 und R2-UX-8, R2-TL-7 und R2-UX-14.
- **R2-VW-4 trifft vermutlich nicht zu:** Den vermissten Hinweis gibt es seit der vorigen Runde (`src/kern/ablauf.cpp:2170`, Test `fassungAmTurniertag`). Er zählt mit, weil er gemeldet wurde.
- **R2-KW-5 und R2-CH-3 widersprechen sich:** Der eine sagt aus dem Code, ein Klick nehme die letzte Buchung zurück, der andere fand den Knopf in der Bedienung grau. Die Bedienung gilt; die fehlende Rückfrage und die Teilerstattung aus R2-KW-5 bleiben.
- **R2-FL-6 ist schon behoben:** mit den Korrekturen am Fensterlayout für den Paketlauf auf GitHub (`6232d3b`), Test `app_layout_144`.
- **Umbenannt:** WC (wdsf-chairperson W), WS (wdsf-schnittstelle W), WR (wdsf-regelwerk R), VL (video-laie V und G).

## 5. P2 und P3 nach Gruppen

Herkunft: „Korrektur“, „übersehen“ und „bekannt“ wie in Abschnitt 1.

### DTV-Regeln und Turnierablauf

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-BC-3 | P2 | Verstößt ein Ersatz-Wertungsrichter gegen die Regeln zu Landesverband oder Auslandsanteil, fehlen eigene Rückfrage und Vermerk im Turnierbericht. | `src/kern/ablauf.cpp:2052` | Korrektur |
| R2-BC-4 | P2 | Ein internationales Turnier ohne ausländische Wertungsrichter wird vor dem Start angemahnt, im Turnierbericht steht davon nichts. | `src/kern/sonderfaelle.cpp:411` | Korrektur |
| R2-DTV-2 | P2 | Ab der 96er-Runde schlägt das Programm nicht die vorgeschriebene gemeinsame Gruppeneinteilung für alle Tänze vor. | `src/kern/auslosung.cpp:124` | bekannt |
| R2-UX-2 | P2 | Vorkommnisse lassen sich erst im Schritt Turnierende eintragen. | `src/app/ablaufseite.cpp:2166` | übersehen |
| R2-UX-3 | P2 | Im Schritt Qualifikation fehlen Disqualifikation und Rückzug, angeboten wird nur „Nicht angetreten“. | `src/app/ablaufseite.cpp:2746` | übersehen |
| R2-UX-6 | P2 | „Trotzdem abschließen“ ohne Begründung schließt den Dialog und tut ohne Meldung nichts. | `src/app/ablaufseite.cpp:2259` | übersehen |
| R2-GV-2 | P2 | Ein krank abgemeldeter Wertungsrichter erscheint in der Startwarnung nur als „noch nicht eingecheckt“. | `src/kern/checkin.cpp:622` | übersehen |
| R2-GV-5 | P2 | Ein kranker Wertungsrichter muss in jedem Turnier einzeln ersetzt werden. | `src/app/personalplanseite.cpp:769` | übersehen |
| R2-BC-6 | P3 | Wird die Chairperson erst nach Turnierbeginn eingetragen, fehlt dazu ein Vermerk im Turnierbericht. | `src/kern/auswertung.cpp:1206` | übersehen |
| R2-BC-7 | P3 | Ein getanztes Paar lässt sich im laufenden Turnier auf „abgemeldet“ stellen; der Turnierbericht nennt danach widersprüchliche Paarzahlen. | `src/app/seiten.cpp:2512` | Korrektur |
| R2-BC-8 | P3 | Wird eine Wertung nach Rundenende geändert und später zurückgeändert, verschwindet der Korrekturvermerk ganz aus dem Turnierbericht. | `src/kern/ablauf.cpp:312` | übersehen |
| R2-DTV-3 | P3 | Bei Deutschen Meisterschaften prüft das Programm nicht, ob drei ausländische Wertungsrichter eingesetzt sind. | `regelwerk/dtv-tso-2027.json:541` | übersehen |
| R2-DTV-4 | P3 | Drei nicht geprüfte TSO-Regeln, etwa die Mindestzahl der Nationen, fehlen in der Liste der nicht umgesetzten Regeln. | `regelwerk/dtv-tso-2027.json:247` | übersehen |
| R2-DTV-5 | P3 | Der Hinweistext in der DTV-Regeldatei beschreibt einen überholten Stand. | `regelwerk/dtv-tso-2027.json:13` | bekannt |
| R2-SK-3 | P3 | Die Seite „Runden“ zeigt Paare hinter einem disqualifizierten Paar einen Platz zu gut an; das Ergebnis selbst stimmt. | `src/app/runden.cpp:959` | Korrektur |
| R2-TL-2 | P3 | Solange keine zulässige Paarzahl gewählt ist, zeigt die Auswertung kreuzgleiche Paare teils als weiter, teils als ausgeschieden. | `src/kern/ablauf.cpp:1128` | übersehen |
| R2-TL-3 | P3 | Am Turnierende meldet das Programm „davon 1 Fehler“, kennzeichnet in der Liste aber nicht, welcher Punkt gemeint ist. | `src/app/ablaufseite.cpp:8361` | bekannt |
| R2-TL-5 | P3 | Beim Zurücknehmen eines Wertungsrichterausfalls steht „ab nächster Runde“, obwohl der Ausfall schon in der laufenden Runde galt. | `src/app/ablaufseite.cpp:7295` | übersehen |
| R2-UX-9 | P3 | Der Hinweis nennt mindestens 3 Wertungsrichter, erst danach heißt es, vorgesehen sind 5. | `src/kern/ablauf.cpp:1634` | übersehen |
| R2-UX-10 | P3 | Die Prüfung vor dem Start nennt nur das erste Hindernis statt aller. | `src/kern/ablauf.cpp:1624` | übersehen |
| R2-UX-11 | P3 | Der gemeldete Verstoß gegen TSO D 8.3.3 erklärt nicht, welche Grenze gilt. | `src/kern/sonderfaelle.cpp:435` | übersehen |

### Erfassung von Papierzetteln

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-PF-2 | P2 | Die voreingestellte Eingabe der Endrunde geht Wertungsrichter für Wertungsrichter, gedruckt und eingesammelt wird aber je Tanz ein Zettel. | `src/druck/listen.cpp:768` | bekannt |
| R2-PF-3 | P3 | Beim Gegenlesen liegt die Tabelle am Bildschirm quer zum Papierzettel, und eine Summe je Startnummer fehlt. | `src/app/ablaufseite.cpp:5611` | bekannt |
| R2-PF-4 | P3 | Die Erfassung der absoluten Wertung öffnet nicht beim ersten noch offenen Tanz, sondern beim ersten Wertungsrichter mit einer Lücke. | `src/app/ajsdialog.cpp:1009` | übersehen |

### Ausdrucke, Web, Saalmonitor, ESV

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-DTV-1 | P2 | Die Webseite zeigt bei Deutschen Meisterschaften, Deutschland-Cups und Ranglistenturnieren schon vor dem Start Startnummern, was die TSO verbietet. | `src/html/htmlexport.h:58` | übersehen |
| R2-DTV-Z-01 | P2 | Die gedruckte Wertungstabelle der Endrunde zeigt bei Gleichstand einen anderen Rechenweg als die TSO; die Plätze stimmen. | `src/druck/listen.cpp:491` | übersehen |
| R2-DTV-Z-02 | P2 | Bei kombinierten Turnieren fehlen im Teilergebnis die Zahl der geschlagenen Paare und im Aushang der Platz in der eigenen Startgruppe. | `src/druck/listen.cpp:2458` | bekannt |
| R2-DTV-Z-03 | P2 | Bei papierhafter Durchführung fehlt auf den DTV-Unterlagen die Unterschriftslinie für die Chairperson. | `src/druck/unterlagen.cpp:131` | bekannt |
| R2-MT-4 | P2 | Das Tablet warnt vor jeder Siegerehrung gleich, ob das Ergebnis feststeht oder nicht, und listet von Platz 1 abwärts. | `src/server/web/app.js:1017` | übersehen |
| R2-MT-5 | P2 | Vergangene Pausen lassen sich am Tablet noch starten; ein Tipp verschiebt den ganzen Zeitplan um Stunden. | `src/kern/zeitplan.cpp:1305` | übersehen |
| R2-MT-6 | P2 | Die Tanzfolge der Endrunde steht weder auf dem Tablet noch auf einer Moderationsliste. | `src/server/leitungsdaten.cpp:292` | übersehen |
| R2-MT-7 | P2 | Auf dem Tablet fehlen Nation und Landesverband der Paare und Wertungsrichter, die das Papier nennt. | `src/server/leitungsdaten.cpp:248` | übersehen |
| R2-MT-8 | P2 | In der Vorrunde abgehakte Paare erscheinen auf dem Tablet auch zur Endrunde schon als vorgestellt. | `src/server/web/app.js:913` | übersehen |
| R2-MT-9 | P2 | Vorstellungs- und Siegerehrungsliste sind zum Ablesen am Mikrofon mit 9 Punkt zu klein gedruckt. | `src/druck/moderationslisten.cpp:178` | übersehen |
| R2-MT-10 | P2 | Fällt ein Paar mitten in der Runde aus, steht es auf Tablet und Nachdruck in den späteren Tänzen ohne Kennzeichen. | `src/server/leitungsdaten.cpp:286` | übersehen |
| R2-MT-11 | P2 | Das Tablet nennt nur die Zahl der erfassten Wertungszettel, nicht, welche Wertungsrichter noch fehlen. | `src/server/leitungsdaten.cpp:158` | übersehen |
| R2-MT-12 | P2 | Das Tablet nennt keine Zeit der Auslosung; ein überholter Papierzettel ist deshalb nicht zu erkennen. | `src/server/leitungsdaten.cpp:255` | übersehen |
| R2-MT-13 | P2 | Bei gestörter Verbindung reagieren die Reiter des Tablets nicht, und das Alter des angezeigten Standes fehlt. | `src/server/web/app.js:1104` | übersehen |
| R2-MT-14 | P2 | Tablet, Programm und Zeitplan nennen die Turnierform nicht; zwei verschiedene Turniere heißen dort gleich. | `src/server/monitorfolge.cpp:45` | übersehen |
| R2-MOD-3 | P2 | Ein einziges WDSF-Turnier stellt Saalmonitor, Zeitplan und Tablet für alle Turniere auf Englisch. | `src/kern/stammdaten.cpp:71` | bekannt |
| R2-MOD-4 | P2 | Beim Abschließen fehlt der Hinweis, dass das Ergebnis sofort auf dem Saalmonitor erscheint. | `src/app/ablaufseite.cpp:2337` | bekannt |
| R2-AG-5 | P2 | Bei WDSF-Disqualifikation fehlt das „D“ am Platz in Ausgeschiedenenliste, Qualifikationsübersicht, Video und TV-Datei. | `src/druck/listen.cpp:1919` | Korrektur |
| R2-AG-6 | P2 | Das Web-Endergebnis eines TAF-Battles zeigt nur Platz 1 und 2; Platz 3 und 4 fehlen. | `src/server/webserver.cpp:248` | übersehen |
| R2-ESV-3 | P2 | Die Sendesperre vor Hoffnungsrunde oder Kleinem Finale greift beim Partnerturnier einer Kombination nicht. | `src/app/exportdialoge.cpp:1279` | übersehen |
| R2-ESV-4 | P2 | Die Startgruppe geht bei Startern ohne passendes Startbuch ohne Hinweis leer an die ESV. | `src/esv/ergebnis.cpp:947` | übersehen |
| R2-ESV-5 | P2 | Ein Zwischenstand mitten in der Runde meldet fehlende Wertungszettel der ESV als null Kreuze. | `src/esv/ergebnis.cpp:782` | übersehen |
| R2-ESV-6 | P2 | Lehnt die ESV eine Meldung ab, zeigt das Programm den genannten Grund nicht an. | `src/esv/esvclient.cpp:284` | übersehen |
| R2-ESV-7 | P2 | Bricht die Verbindung nach dem Empfang ab, geht dieselbe Meldung ein zweites Mal an die ESV. | `src/esv/esvclient.cpp` | übersehen |
| R2-ESV-8 | P2 | Das Programm unterscheidet nicht, ob eine ESV-Datei nur gespeichert oder von der ESV angenommen wurde. | `src/app/hauptfenster.cpp:3745` | übersehen |
| R2-ESV-9 | P2 | Erneutes Laden aus der ESV verschweigt geänderte Startzeiten, Klassen, Wertungsrichter und Turnierleitungen. | `src/esv/esvimport.cpp:796` | übersehen |
| R2-UX-7 | P2 | Der gedruckte Turnierbericht enthält interne Programmkennungen wie „skating@1“. | `src/druck/unterlagen.cpp:466` | bekannt |
| R2-DB-4 | P2 | Der Saalmonitor wird um Mitternacht leer, auch bei laufendem Turnier. | `src/server/monitorfolge.cpp:558` | übersehen |
| R2-DTV-Z-04 | P3 | Die Liste „Offizielle des Turniers“ nennt bei DTV-Turnieren das Land statt des Vereins. | `src/druck/wertungslisten.cpp:635` | übersehen |
| R2-DTV-Z-05 | P3 | Der Turnierbericht nennt zur digitalen Bestätigung die falsche TSO-Ziffer, nämlich die für papierhafte Durchführung. | `src/druck/unterlagen.cpp:159` | übersehen |
| R2-DTV-Z-06 | P3 | Die Beispielausdrucke nennen keine Regelwerksfassung, in der Fußzeile steht „nicht geladen“. | `src/app/demo.cpp:7208` | bekannt |
| R2-MT-15 | P3 | Bei kombinierten Turnieren fehlt das Partnerturnier im Zeitplan, und das Programm druckt dafür 0 Meldungen. | `src/druck/veranstaltungslisten.cpp:276` | übersehen |
| R2-MT-16 | P3 | Wie viele Paare weiterkommen, zeigt das Tablet vor der Runde nicht, das Papier nur als Kreuzvorgabe. | `src/server/leitungsdaten.cpp:176` | übersehen |
| R2-MT-17 | P3 | Paarungen im Battle heißen auf Tablet und Moderationsliste nur „Gruppe 1: 1, 14“, ohne Namen. | `src/druck/moderationslisten.cpp:260` | übersehen |
| R2-MT-18 | P3 | Kleine Sprechfallen: falsche Artikel vor Rundennamen, unerklärtes „D“, „GER“ statt Verein bei Offiziellen, fehlende Aufstiegsvermerke auf dem Tablet. | `src/server/web/app.js:961` | übersehen |
| R2-MOD-5 | P3 | Lange Namen schrumpfen am Saalmonitor auf halbe Schrift; ab zwölf Zeilen fehlen unten Zeilen. | `src/server/web/app.js:474` | Korrektur |
| R2-MOD-6 | P3 | Auf Englisch heißt dieselbe Runde im Zeitplan „Semi-final“, auf der Gruppentafel „Intermediate round 1“. | `src/kern/programm.cpp:79` | Korrektur |
| R2-MOD-7 | P3 | Auf dem Handy ist in der Rangliste der Webseite die Spalte „Paare geschlagen“ abgeschnitten. | `src/html/htmlexport.cpp:1696` | übersehen |
| R2-MOD-8 | P3 | Das Tablet listet das Ergebnis von Platz 1 abwärts und trennt Endrunde und Ausgeschiedene nicht; für die Siegerehrung unpraktisch. | `src/server/leitungsdaten.cpp:536` | übersehen |
| R2-MOD-9 | P3 | Die Gruppentafel am Saalmonitor zeigt den Tanznamen klein und grau und lässt die untere Bildhälfte leer. | `src/server/web/app.css:52` | übersehen |
| R2-AG-7 | P3 | Der Medaillenspiegel behauptet nach einer abgeschlossenen Sichtung, kein Turnier sei abgeschlossen. | `src/druck/moderationslisten.cpp:337` | übersehen |
| R2-ESV-10 | P3 | Der Ausfall-Dialog sagt nach einem Verbindungsabbruch nicht, dass offen ist, ob die Meldung ankam. | `src/app/esvausfaelle.cpp:109` | übersehen |
| R2-UX-12 | P3 | Endrundenzettel kommen ab Werk auf 25 Blatt A4, in der Vorschau nicht änderbar. | `src/app/druckoptionen.cpp:111` | übersehen |
| R2-UX-13 | P3 | Der Druckdialog schickt bei der Endrunde zum Auslosen auf eine nicht vorhandene Runden-Seite. | `src/druck/listen.cpp:622` | übersehen |
| R2-VA-7 | P3 | Unter Windows ohne eingerichteten Drucker tut „Drucken …“ vermutlich nichts. | `src/app/vorschau.cpp:184` | übersehen |

### WDSF

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-BC-2 | P2 | Über die Verwaltungsseite am Turnierrechner lässt sich ein abgegebener WDSF-Bogen ohne das Kennwort der Chairperson wieder öffnen. | `src/server/webserver.cpp:564` | übersehen |
| R2-WR-1 | P2 | Teacher-and-Student- und Pro-Am-Turniere starten nach dem Import ohne Hinweis als gewöhnliches Paarturnier, wenn nur der Name sie verrät. | `src/wdsf/wdsfimport.cpp:208` | übersehen |
| R2-WR-2 | P2 | Bei WDSF Open und International Open kennt das Programm keine Höchstzahl der Freilose und warnt nicht vor zu vielen. | `src/kern/rundenablauf.cpp:225` | bekannt |
| R2-WR-3 | P2 | Bei kleinen WDSF-Feldern wird schon die erste Runde absolut gewertet, obwohl Viertel- oder Halbfinale laut Plan erst folgen. | `src/kern/ajs.cpp:368` | übersehen |
| R2-WC-2 | P2 | Vor dem Start behauptet das Programm bei WDSF-Turnieren fälschlich, das Regelwerk kenne die Turnierform nicht. | `src/kern/ablauf.cpp:2194` | Korrektur |
| R2-WC-3 | P2 | Bei absoluter Wertung schlägt das Programm Heats mit bis zu acht Paaren vor; zulässig sind in der Regel höchstens sechs. | `src/kern/zeitplan.cpp:307` | übersehen |
| R2-WC-4 | P2 | Bei WDSF-Turnieren zeigen Check-in und Wertungsrichterauswahl statt der Nation nur eine leere Vereinsspalte. | `src/app/ablaufseite.cpp:3671` | übersehen |
| R2-WC-5 | P2 | Nach einem Abschluss trotz offener Punkte enthält der englische Turnierbericht einen halb deutschen Satz. | `src/kern/ablauf.cpp:352` | bekannt |
| R2-WS-2 | P2 | Bricht beim Melden eines Offiziellen die Verbindung ab, geht die Meldung unbemerkt ein zweites Mal an die WDSF. | `src/wdsf/wdsfclient.cpp:182` | übersehen |
| R2-WS-3 | P2 | Nach einer Korrektur oder einem abgebrochenen Hochladen erinnert nichts daran, das Ergebnis erneut zur WDSF zu senden. | `src/app/hauptfenster.cpp:3909` | übersehen |
| R2-WS-4 | P2 | Zieht die WDSF ein schon gemeldetes Paar zurück oder disqualifiziert es, bleibt das beim erneuten Laden ohne Hinweis. | `src/wdsf/wdsfimport.cpp:727` | übersehen |
| R2-WS-5 | P2 | Ein dauerhafter Serverfehler bei einem Teilnehmer stoppt das Hochladen aller folgenden, ohne den betroffenen zu nennen. | `src/wdsf/wdsfupload.cpp:445` | übersehen |
| R2-SK-4 | P3 | Wählt man bei einem WDSF-Turnier acht Paare für das Finale, schlägt die Seite „Runden“ fälschlich eine Zwischenrunde vor. | `src/app/runden.cpp:946` | übersehen |
| R2-WR-4 | P3 | Bei Turnieren der Professional Division warnt der Zeitplan nicht, wenn zwischen zwei Runden mehr als 60 Minuten liegen. | `src/kern/planregeln.cpp:66` | übersehen |
| R2-WR-5 | P3 | Die Caribbean-Turnierform „Open Sub-Continental Cup“ fehlt; Wertungsrichterzahl und Heats im Halbfinale werden dort nicht geprüft. | `src/wdsf/wdsfimport.cpp:134` | Korrektur |
| R2-WR-6 | P3 | Beim Stage-Solo fehlt der gemeinsame Wettbewerb von Frauen und Männern für den Fall, dass weniger als drei Männer antreten. | `regelwerk/wdsf-2027.json:1597` | übersehen |
| R2-WR-7 | P3 | Caribbean Show Dance Duo wird nicht nach weiblichen und männlichen Duos getrennt geführt. | `regelwerk/wdsf-2027.json:1537` | übersehen |
| R2-WR-8 | P3 | Bei Einladungsturnieren für Formationen kürzt der Vorschlag auch sehr kleine Felder, zwei Teams etwa auf ein Finale mit einem. | `regelwerk/wdsf-2027.json:3316` | übersehen |
| R2-WC-6 | P3 | Englische Ausdrucke und Webseiten nennen deutsche Kürzel wie „WDSF WM“ statt „World Championship“. | `src/druck/listen.cpp:128` | übersehen |
| R2-WC-7 | P3 | Im englischen Turnierbericht einer Formation steht das Geschlecht als deutsches „(w)“. | `src/kern/aufstellung.cpp:35` | übersehen |
| R2-WC-8 | P3 | In der englischen Oberfläche steht die Funktion der Offiziellen auf Deutsch. | `src/app/ablaufseite.cpp:3398` | übersehen |
| R2-WS-6 | P3 | Ein bei der WDSF disqualifizierter Teilnehmer wird beim ersten Laden ohne Hinweis normal gemeldet. | `src/wdsf/wdsfimport.cpp:766` | übersehen |
| R2-WS-7 | P3 | Nach Abzügen der Chairperson warnt das Zurücklesen fälschlich vor Wertungen eines unbekannten Wertungsrichters. | `src/wdsf/wdsfergebnisse.cpp:264` | übersehen |
| R2-WS-8 | P3 | Liefert die WDSF dasselbe Paar zweimal, wählt das Programm zufällig eine der beiden Kennungen, ohne Hinweis. | `src/wdsf/wdsfimport.cpp:726` | übersehen |
| R2-WS-9 | P3 | Die Dokumentation behauptet, Synchro-Turniere ließen sich nicht importieren und hochladen; beides geht inzwischen. | `docs/wettbewerbsarten/wdsf-solo-synchro.md:80` | übersehen |
| R2-WS-10 | P3 | Nach einer späten Disqualifikation passen bei AJS 24 die gesendeten Wertungen nicht mehr zu den Plätzen; ein Hinweis darauf fehlt. | `src/wdsf/wdsfupload.cpp:368` | übersehen |

### TAF

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-TAF-01 | P2 | Im Orientalischen Tanz lässt das Programm für Kinder und Junioren Klassen und Tanzarten zu, die das TAF-Reglement ausschließt. | `regelwerk/taf-2027.json:8599` | Korrektur |
| R2-TAF-02 | P2 | Beim All-Style-Battle lassen sich höchstens 16 Starter in die K.-o.-Runden übernehmen, obwohl das Reglement größere Runden nennt. | `regelwerk/taf-2027.json:15671` | bekannt |
| R2-TAF-03 | P2 | Der vorgeschriebene Showtitel fehlt auf Startliste und Vorstellungsliste; bei Solo und Duo lässt er sich nicht eingeben. | `src/kern/modell.h:92` | übersehen |
| R2-TAF-04 | P2 | Ausdrucke von Battle-Vorrunden nennen Kreuze und Kreuzvorgabe, obwohl dort mit Punkten gewertet wird. | `src/druck/listen.cpp:1639` | übersehen |
| R2-TAF-05 | P3 | Bei der Salsa-Sichtung verlangt die Turnierseite fünf Wertungsrichter, vorgeschrieben sind mindestens drei. | `regelwerk/taf-2027.json:16287` | übersehen |
| R2-TAF-06 | P3 | TAF-Ausgaben enthalten falsche oder DTV-typische Bezeichnungen, etwa „die Battle“, „LTV“ und „Beisitzer“. | `src/druck/listen.cpp:1862` | übersehen |

### Videoausgabe

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-TV-1 | P2 | Die Einblendungen „Zeitplan“ und „Als Nächstes“ zeigen bei WDSF-Turnieren deutsche Rundennamen. | `src/app/videoszene.cpp:830` | bekannt |
| R2-TV-2 | P2 | Der Spaltenkopf „Cha Cha Cha“ ist in englischen Wertungstafeln oben und unten abgeschnitten. | `src/app/videozeichnen.cpp:779` | bekannt |
| R2-TV-3 | P3 | Lange Hauptzeilen laufen in zwei WDSF-Grafiksätzen über den Schriftzug rechts im Balken. | `src/app/assets/videosaetze/erzeugen.py:209` | übersehen |
| R2-TV-4 | P3 | Weiße Startnummern und Zahlen auf hellen Flächen der Verbandssätze haben zu wenig Kontrast. | `src/app/assets/videosaetze/erzeugen.py:370` | Korrektur |
| R2-TV-5 | P3 | Der eingeblendete Zwischenstand im Skatingsystem erklärt nicht, dass die niedrigste Summe führt. | `src/app/videoszene.cpp:1707` | übersehen |
| R2-TV-6 | P3 | In den Verbandssätzen heben sich Medaillenplätze und Sieger kaum von den übrigen Plätzen ab. | `src/app/assets/videosaetze/erzeugen.py` | übersehen |
| R2-TV-7 | P3 | Die zweite Zeile der Tafel „Tanz“ ist in den Verbandssätzen auf dem Handy nicht zu lesen. | `src/app/assets/videosaetze/erzeugen.py:274` | Korrektur |
| R2-TV-8 | P3 | Beim Tippen einer Startnummer sieht der Bediener den Namen des Paares erst auf Sendung. | `src/app/videofenster.cpp:1957` | übersehen |
| R2-VL-V1 | P3 | Der Hinweis, dass Videovorlagen nicht gespeichert werden, nennt den Ausweg „Als Datei speichern“ nicht. | `src/app/videofenster.cpp:2678` | bekannt |
| R2-VL-V2 | P3 | Die pinke Vorschau hat keine sichtbare Erklärung, dass die Farbe im Videoprogramm durchsichtig wird. | `src/app/videofenster.cpp:1932` | Korrektur |
| R2-VL-G1 | P3 | Die Liste „Angabe aus dem Turnier einsetzen“ ist lang und zeigt viele Einträge, die nicht zur Einblendung passen. | `src/app/videoeditor.cpp:1709` | bekannt |
| R2-VL-G2 | P3 | Der gelbe Anfasser im Vorlageneditor verdeckt den ersten Buchstaben des gewählten Textes. | `src/app/videoeditor.cpp:248` | übersehen |
| R2-VL-G3 | P3 | Die Sprechblase zum Punkt hinter einer Einblendung sagt „eigenes Layout“ statt verständlich „von Ihnen geändert“. | `src/app/videoeditor.cpp:797` | bekannt |

### Digitale Wertung

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-WT-1 | P2 | Die Digi-Apps verschieben die Wertungsfelder schon nach einer einzigen verlorenen Abfrage; ein Tipp kann das falsche Paar treffen. | `mobil/android/app/src/main/java/de/tanzturnier/digi/Wertung.kt:909` | übersehen |
| R2-DB-5 | P2 | Eine volle Platte beschädigt das Digi-Protokoll dauerhaft. | `src/server/digiprotokoll.cpp:119` | übersehen |
| R2-WT-2 | P3 | Punktetabelle, AJS-Tasten und Merkpunkte-Knopf sind am Handy kleiner als 12 mm. | `src/server/web/digi/digi.css:329` | Korrektur |
| R2-WT-3 | P3 | Die Feldränder der Wertungsseite sind bei hellem Licht zu blass. | `src/server/web/digi/digi.css:11` | übersehen |
| R2-WT-4 | P3 | In der Endrunde mit sechs Paaren muss der Wertungsrichter auf dem Handy während des Tanzes rollen. | `src/server/web/digi/digi.css:512` | Korrektur |
| R2-DB-7 | P3 | Der Digi-Dienst rechnet Fristen mit der Wanduhr, eine Uhrumstellung verfälscht sie. | `src/server/digidienst.cpp:512` | übersehen |

### Check-in

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-CH-2 | P2 | Der Check-in bietet Paaren zum Nachmelden auch Formationsturniere und fremde Startgruppen oder Klassen ohne Hinweis an. | `src/kern/checkin.cpp:395` | bekannt |
| R2-CH-4 | P2 | Eine versehentliche Nachmeldung lässt sich am Check-in nicht zurücknehmen; das Startgeld bleibt offen. | `src/app/checkin.cpp:481` | bekannt |
| R2-UX-8 | P2 | Der Check-in hat keine Ansicht „nur offene“, und gleichnamige Turniere sind nicht zu unterscheiden. | `src/app/checkin.cpp:1430` | bekannt |
| R2-GV-3 | P2 | Checkt ein gemeldetes Paar nach dem ersten Zettel ein, meldet niemand, dass es nicht mittanzt. | `src/kern/nachtrag.cpp:127` | übersehen |
| R2-CH-6 | P3 | Mehrere Begriffe im Check-in muss ein Helfer erraten, etwa „ohne Besonderheit“ oder „Klasse laut Buch“. | `src/app/checkin.cpp` | Korrektur |
| R2-CH-7 | P3 | Zwei gleichnamige Turniere sind in der Auswahl „Arbeitsbereich“ nicht zu unterscheiden. | `src/app/checkin.cpp:1292` | bekannt |
| R2-CH-8 | P3 | Bei nicht gefundenem Paar, falschem Verein oder altem Partner nennt der Check-in den nächsten Schritt nicht klar. | `src/app/checkin.cpp:1377` | bekannt |
| R2-CH-9 | P3 | Der Check-in ist von der Übersicht aus schwer zu finden; ein eigener Knopf fehlt. | `src/app/uebersicht.cpp:776` | bekannt |
| R2-GV-6 | P3 | Eine ohne Verbindung vorgemerkte Check-in-Buchung ist nach dem Schließen des Dialogs unsichtbar. | `src/app/checkin.cpp:1513` | übersehen |
| R2-GV-7 | P3 | Die Ablehnung einer Nachmeldung in ein geführtes Turnier verschweigt den kurzen Weg „Paar nachmelden …“. | `src/app/checkin.cpp:996` | bekannt |

### Startgeld

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-KW-4 | P2 | Der Abrechnung fehlen Summen je Tag, Kasse und Verein, ein Kassensturz und eine Sammelzahlung. | `src/druck/startgeldlisten.cpp:262` | übersehen |
| R2-KW-5 | P2 | Buchungen lassen sich ohne Rückfrage und Grund zurücknehmen; eine Teilerstattung ist nicht buchbar. | `src/app/startgeld.cpp:189` | übersehen |
| R2-KW-6 | P2 | Beim Löschen eines Turniers mit bezahlten Meldungen erwähnt die Rückfrage das Geld nicht. | `src/app/seiten.cpp:1516` | übersehen |
| R2-KW-7 | P2 | Überzahlungen durch Tippfehler, etwa 1250 statt 12,50, werden ohne Rückfrage gebucht. | `src/app/startgeld.cpp:328` | übersehen |
| R2-KW-8 | P2 | Die Suche im Startgeldfenster filtert die Zeilen, die Summe darunter gilt aber weiter für alle. | `src/app/startgeld.cpp:635` | übersehen |
| R2-KW-9 | P2 | Nach dem Zurückspielen einer Sicherung fehlen spätere Zahlungen; welche Paare betroffen sind, sagt das Programm nicht. | `src/daten/sicherung.cpp:460` | Korrektur |
| R2-KW-10 | P2 | Wählt man die Gebühr „abweichend“, gilt sofort 0,00 Euro, bevor ein Betrag eingetragen ist. | `src/app/startgeld.cpp:472` | übersehen |
| R2-CH-3 | P2 | „Buchung zurücknehmen“ bleibt grau, obwohl die Buchung markiert ist. | `src/app/startgeld.cpp:321` | übersehen |
| R2-KW-11 | P3 | Das Startgeld eines Turniers lässt sich nach Zahlungen ohne Rückfrage ändern. | `src/app/seiten.cpp:1716` | übersehen |
| R2-KW-12 | P3 | Eine unbestätigte Buchung wird als „Nicht gebucht“ gemeldet, obwohl sie gebucht sein kann. | `src/app/netzdialoge.cpp:598` | übersehen |
| R2-CH-5 | P3 | „Bezahlt buchen“ gilt sofort, „Abbrechen“ nimmt die Buchung nicht zurück; ein Hinweis fehlt. | `src/app/startgeld.cpp:328` | bekannt |

### Fenster und Bedienung

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-UX-4 | P2 | Dasselbe Turnier gilt in Übersicht und Liste zugleich als „erledigt“ und „läuft“. | `src/app/uebersicht.cpp:805` | übersehen |
| R2-UX-5 | P2 | Eine leere Veranstaltung verweist auf den nicht vorhandenen Knopf „Turnier hinzufügen“. | `src/app/seiten.cpp:897` | bekannt |
| R2-FL-1 | P2 | Am Turnierende rutschen die Knöpfe der offenen Punkte beim Verschmälern oder bei größerer Schrift aus der Liste. | `src/app/ablaufseite.cpp:2174` | Korrektur |
| R2-FL-2 | P2 | Der Dialog „Wertungsrichter: Ausfall / Tausch“ wird bei großer Schrift höher als der Bildschirm. | `src/app/ablaufseite.cpp:7361` | übersehen |
| R2-FL-3 | P2 | Wächst ein Dialog durch Qt selbst, rückt er nicht nach oben und ragt unten hinaus. | `src/app/fenstergroesse.cpp:76` | übersehen |
| R2-FL-4 | P2 | Bei 150 % Schrift zeigt die Rundenansicht keine Zeile der Auswertung, und das Fenster ist zu hoch. | `src/app/runden.cpp:418` | übersehen |
| R2-FL-5 | P2 | Bei 150 % Schrift quetscht der Standtext den Zeitplan, die unteren Knöpfe sind abgeschnitten. | `src/app/zeitplanseite.cpp:171` | übersehen |
| R2-FL-6 | P2 | Bei 150 % Schrift macht „Starter“, „Nach Turnieren“ das Hauptfenster breiter als den Bildschirm. | `src/app/seiten.cpp:2378` | Korrektur |
| R2-DB-3 | P2 | Jedes offene Turnierfenster belegt rund 18 MB, nichts schließt sie oder warnt. | `src/app/hauptfenster.cpp:1679` | übersehen |
| R2-TL-6 | P3 | Nach dem Rückzug eines Paares nennen Überschrift und Reiter der Runde verschiedene Paarzahlen. | `src/app/turnierfenster.cpp:515` | bekannt |
| R2-TL-7 | P3 | Das Tablet der Turnierleitung ist nur unter „Digis einrichten“ zu finden, wo bei Papierwertung niemand sucht. | `src/app/digiseite.cpp:697` | übersehen |
| R2-UX-14 | P3 | Sammelpunkt: Beschriftungen unklar oder schlecht platziert, etwa Sprechblase mit Suchtext, versteckter Tablet-Knopf und QR-Code ohne Erklärung. | `src/app/hauptfenster.cpp:445` | übersehen |
| R2-FL-7 | P3 | Dialoge springen beim Öffnen bei 150 % Schrift in die Ecke, die Titelleiste liegt außerhalb. | `src/app/fenstergroesse.cpp:28` | Korrektur |
| R2-FL-8 | P3 | Ligatabelle und Videoausgabe öffnen unter Linux mit abgeschnittener Titelleiste. | `src/app/fenstergroesse.cpp:97` | übersehen |
| R2-FL-9 | P3 | Bei der absoluten Wertung ist der Spaltenkopf „Für diese Runde ausgefallen“ abgeschnitten. | `src/app/ajsdialog.cpp:115` | übersehen |
| R2-FL-10 | P3 | Das Suchfeld der Personalplanung ist viel zu schmal. | `src/app/personalplanseite.cpp:348` | übersehen |
| R2-FL-11 | P3 | Auswahlfelder schneiden den gewählten Text ohne Auslassungspunkte ab. | `src/app/ablaufseite.cpp:4438` | übersehen |

### Mehrplatzbetrieb und Großveranstaltung

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-GV-4 | P2 | Nach dem Wechsel auf eine ältere Fassung nennt die Meldung fälschlich eine Bearbeitung an einem anderen Rechner. | `src/app/netzdialoge.cpp:470` | übersehen |
| R2-NP-03 | P2 | Zwei Hauptrechner aus demselben Rechnerabbild erkennen sich nicht. | `src/netz/rollenautomat.cpp:33` | bekannt |
| R2-NP-04 | P3 | Die Verbindungsampel ist grün, bevor der Datenstand angekommen ist. | `src/netz/verbindung.cpp:761` | übersehen |
| R2-NP-05 | P3 | Der Arbeitsplatz meldet fälschlich, am Hauptrechner fehle eine Startgeldbuchung. | `src/app/netzbetrieb.cpp:1384` | Korrektur |
| R2-NP-06 | P3 | Nach einem harten Ausfall nennt das Programm nicht den letzten sicher gespeicherten Stand. | `src/app/hauptfenster.cpp:3456` | übersehen |
| R2-NP-07 | P3 | Eine volle Platte am Arbeitsplatz bleibt unbemerkt, offene Eingaben werden dort nicht gesichert. | `src/app/netzbetrieb.cpp:3398` | übersehen |

### Dateien, Versionen, Installation, Sicherheit

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-BC-5 | P2 | Das Wiederherstellen einer Sicherung löscht Disqualifikationen und Vermerke, ohne dass Vergleich oder Turnierbericht darauf hinweisen. | `src/daten/sicherung.cpp:446` | Korrektur |
| R2-VA-1 | P2 | Unter Windows fehlt der Eintrag in „Apps“, das Programm lässt sich dort nicht deinstallieren. | `paket/windows/tanzturnier.nsi:127` | bekannt |
| R2-VA-2 | P2 | Ein abgelehntes oder gescheitertes Update startet unter Windows wortlos die alte Version. | `src/update/installation.cpp:83` | übersehen |
| R2-VA-3 | P2 | Für ein als öffentlich eingestuftes Hallen-WLAN beschreibt die Hilfe Standardbenutzern keinen Ausweg aus der Firewall-Sperre. | `docs/hilfe-turniertag.md:65` | bekannt |
| R2-DS-2 | P2 | Mehrplatz-Dienst und App-Kanal begrenzen die Zahl der Verbindungen nicht ausreichend. | `src/netz/verbindung.cpp:247` | übersehen |
| R2-DS-3 | P2 | Der Prüfwert des Chairperson-Kennworts geht an alle Arbeitsplätze und in jeden Export. | `src/daten/speicher.cpp:1955` | übersehen |
| R2-DS-4 | P2 | Die Veranstaltungsdatei ist für andere Benutzerkonten desselben Rechners lesbar. | `src/daten/speicher.cpp:2469` | bekannt |
| R2-DB-2 | P2 | Nach dem Zurückstellen einer vorgehenden Uhr wird jede neue Sicherung sofort gelöscht, gemeldet wird Erfolg. | `src/daten/sicherung.cpp:437` | übersehen |
| R2-DB-6 | P2 | Vor einer vollen Platte warnt das Programm nicht, die spätere Meldung nennt die Ursache nicht. | `src/daten/sicherung.cpp:82` | übersehen |
| R2-VW-2 | P3 | Ältere Programmstände mit gleicher Formatnummer löschen neue Felder still. | `src/daten/speicher.h:32` | bekannt |
| R2-VW-3 | P3 | Von Hand vertippte Auswahlwerte in der Datei werden still zur Vorgabe und so zurückgeschrieben. | `src/daten/speicher.cpp:111` | Korrektur |
| R2-VW-4 | P3 | Bei einer Veranstaltung über Silvester soll der Hinweis fehlen, dass am 1.1. die TSO 2027 gilt. | `src/kern/veranstaltungspruefung.cpp:159` | bekannt |
| R2-VW-5 | P3 | Der Import nennt das Alter der Datei nicht, und vor einer Formatanhebung entsteht keine Kopie. | `src/app/auswahl.cpp:878` | bekannt |
| R2-VA-4 | P3 | Eine Veranstaltung in einem schreibgeschützten Ordner öffnet ohne jede Warnung. | `src/app/hauptfenster.cpp:2995` | übersehen |
| R2-VA-5 | P3 | Der Windows-Installer zeigt teils englische Texte. | `paket/windows/tanzturnier.nsi:1` | übersehen |
| R2-VA-6 | P3 | Das Update-Angebot am Turniermorgen hat „Jetzt aktualisieren“ als Vorgabeknopf. | `src/app/updateanbindung.cpp:312` | übersehen |
| R2-DS-5 | P3 | Digi-Datei und Digi-Protokoll bekommen ihre engen Zugriffsrechte erst nach dem Anlegen. | `src/server/digiablage.cpp:472` | übersehen |
| R2-DS-6 | P3 | Abgewiesene Anmeldungen wachsen unbegrenzt ins Digi-Protokoll. | `src/server/digidienst.cpp:1920` | bekannt |

### Tests

| Kennung | Schwere | Befund | Fundstelle | Herkunft |
|---|---|---|---|---|
| R2-TQ-1 | P2 | 26 von 54 geprüften Knöpfen und Feldern im Turnierablauf löst kein Test aus, darunter Ausfall, Rückzug, Nachrücken und Wieder öffnen. | `src/app/ablaufseite.cpp:1547` | übersehen |
| R2-TQ-2 | P2 | Kein Test prüft, was geschieht, wenn das Speichern erst beim Abschließen der Datei scheitert. | `src/daten/speicher.cpp:2476` | übersehen |
| R2-TQ-3 | P2 | Kein Test schließt das Programm mit offener Veranstaltung. | `src/app/hauptfenster.cpp:4604` | übersehen |
| R2-TQ-4 | P2 | 63 von 189 Tests laufen auf GitHub nicht mit, weil Python mit behave, Node und makensis im Container fehlen; ein grüner Lauf sagt darüber nichts. | `paket/linux/Dockerfile:22` | übersehen |
| R2-TQ-5 | P2 | Kein Test prüft, ob die Warnungen im Mehrplatzbetrieb wirklich am Bildschirm erscheinen. | `src/app/netzdialoge.cpp:424` | übersehen |
| R2-TQ-6 | P2 | Sperrabgleich und Aufstellungsprüfung vor dem Rundenstart sind nur im Kern getestet, nicht über den Knopf. | `src/app/ablaufseite.cpp:8457` | übersehen |
| R2-TQ-7 | P2 | Einige Tests zu behobenen Befunden prüfen nur die Funktion, nicht den Weg über die Oberfläche; ein Rückbau dort fiele nicht auf. | `src/app/seiten.cpp:1711` | Korrektur |
| R2-TQ-8 | P2 | Die Skatingtabelle für die ESV ist bei einer Entscheidung nur nach Regel 10 ungetestet. | `src/esv/ergebnis.cpp:1094` | übersehen |
| R2-TQ-9 | P2 | Weitere Bedienelemente wie Kreuzvorgabe, Genehmigung und „läuft“ können ausfallen, ohne dass ein Test anschlägt. | `src/app/ablaufseite.cpp:1181` | übersehen |
| R2-TQ-10 | P2 | Die Plätze nach einer Disqualifikation in einer späteren Runde prüft kein Kerntest. | `src/kern/gesamtergebnis.cpp:258` | übersehen |
| R2-GV-8 | P3 | Das Testszenario der Großveranstaltung vergibt unzulässige WDSF-Startnummern unter 10. | `tests/behave/grossturnier/szenario.py:83` | übersehen |
| R2-TQ-11 | P3 | Eine Prüfung im Test des Ablaufplans ist immer wahr. | `tests/tst_ablaufplan.cpp:456` | übersehen |
| R2-TQ-12 | P3 | Einige Tests hängen von der Uhrzeit oder vom Tempo des Rechners ab. | `tests/tst_sicherung.cpp:445` | übersehen |

## 6. Was geprüft wurde und stimmt

- **Skating:** 52.920 Endrunden gegen eine eigene Rechnung nach Anhang 2, rund 28.000 Zufallsturniere (DTV, WDSF, TAF) mit Ausfällen und Disqualifikationen. Keine Abweichung.
- **Rundenfolge:** WDSF mit 26 Turnierformen und jeder Zahl von 2 bis 400 Startern Zeile für Zeile gegen die Tabelle der WDSF; DTV-Tänze, Klassen und Startgruppen in 2.430 Zellen ohne Abweichung.
- **DTV-Zertifizierung:** 242 Zufallsturniere mit 7 bis 97 Paaren nachgerechnet, Qualifizierte und Plätze stimmen.
- **WDSF-Übertragung:** In 264 Zufallswettbewerben stimmt der gesendete Platz mit dem gedruckten überein.
- **Startgeld:** 3.000 Zufallsläufe mit 33.419 Buchungen, Kasse, Quittungen und Turniere stimmen auf den Cent.
- **Dauerbetrieb:** zwei geraffte Läufe von 26 und 19 Minuten ohne Absturz und Stillstand.
- **Tests:** 152 absichtlich eingebaute Fehler, 96 bemerkt, 53 unbemerkt, 3 offen. Von den 53 lagen 37 an Stellen, die kein Test erreicht. Bei Auswertung, Startgeld, Digi-Abgabe und Netzprotokoll schlugen die Tests an, bei der Bedienung oft nicht (R2-TQ-1 bis R2-TQ-12).
- **Mehrplatz:** Kabel, Absturz, Neustart und hohe Latenz ohne Verlust, abgesehen von R2-NP-01 und R2-GV-1.

## 7. Offene Fragen

An den Nutzer:

1. **R2-VW-1:** Behalten abgeschlossene Turniere die Plätze, mit denen sie abgeschlossen wurden? **Ja.** Gilt für Turniere nach TSO 2026 die alte Zählung? **Nein**, wer noch nicht abgeschlossen ist, zählt neu. Umgesetzt mit dem Feld `dqPlatzFrei`; Tests `abgeschlosseneBehaltenPlaetzeNachDisqualifikation` und `alteDqPlaetzeRueckenAuf`.
2. **R2-KW-3:** Wird bei der Absage eines Turniers das Startgeld erstattet, und soll das Programm die Erstattung führen? **Nein.** Das Startgeld bleibt geschuldet, das Programm bleibt so.
3. **R2-MOD-3** (offen): Sollen Monitor und Tablet bei einem WDSF-Turnier auf Englisch wechseln?

An die Verbände, neu in dieser Runde (die Fragen der früheren Berichte gelten weiter):

1. **DTV:** Darf ein Paar, das getanzt hat, aus dem Turnier genommen werden, etwa bei falscher Startklasse, oder ist das immer Ausfall oder Disqualifikation (R2-BC-1)?
2. **DTV, D 8.3.1 und 8.1.4.1:** Gelten die Vorgaben für das Wertungsgericht auch für einen Ersatz nach Turnierbeginn (R2-BC-3)?
3. **DTV, F I 6.5.4.6:** Folgt bei 97 bis 113 Paaren auf 80 die 60 oder die 48? Was gilt ab 114 und über 192 Paaren?
4. **DTV, F I 6.5.1.1 gegen 6.5.1.2:** Wie passen höchstens vier Runden in der Kombination zur dritten Zwischenrunde ab 49 Paaren?
5. **DTV, D 8.1:** Wie viele Wertungsrichter gelten bei Senioren Gold und Diamond Cup, wie viele bei JMC-Einladungsturnieren (8.1.4.4 gegen 8.1.5.2)?
6. **DTV, F I 6.5.4.4:** Was gilt bei Gleichstand bis Platz 8 nach nur einer Zwischenrunde?
7. **WDSF, 1.2:** Genügt es, das ganze Turnier nach einer Kennworteingabe zehn Minuten zu öffnen (R2-BC-2)?
8. **WDSF:** Wie behandelt die Datenbank zwei vertauschte Startnummern (R2-WS-1)?
9. **TAF, D.7.4 gegen D.7.7.3:** Sind Duos bei Mini Kids, Kindern und Junioren zugelassen?
10. **TAF, All-Style-Battle Solo:** Meint „Round of 1/32“ ein Feld von 32 oder 64?

## 8. Ungeprüftes und Grenzen

- Windows und macOS am Bildschirm, echte Drucker, Tablets, Hallen-WLAN, Mischer, die Server von ESV und WDSF.
- Alle Rechner im Netz waren Prozesse auf einem Gerät. Ruhezustand, Uhrumstellung und eine Nacht ohne Netz wurden nicht nachgestellt.
- Installation und Update unter Windows hat noch niemand auf einem fremden Rechner durchgespielt.
- **Unabhängigkeit:** Die Prüfer arbeiteten in einer Kopie ohne Git-Historie und ohne die früheren Prüfberichte. Einige sahen vor dem Lesen des Auftrags in den Projektordner (Dateinamen, Commit-Titel); den Inhalt eines früheren Prüfberichts hat nach eigener Angabe keiner gelesen.
- Die Herkunft ist über Git und die früheren Berichte abgeglichen. Bei Lücken in Korrekturen ist die Grenze zu „übersehen“ Ermessenssache.

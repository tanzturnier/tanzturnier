# Abgleich mit den WDSF-Regelwerken (Fassung 2027)

**Zuerst lesen:** Erstellt am 2026-12-19, vor der Umsetzung. Die Regelauszüge gelten, Aussagen wie „fehlt“ und der Vorschlag in (d) nicht mehr: Rundentabellen, Heatgröße, Finale mit Solotänzen, AJS am Digi und die eigene Regeldatei sind gebaut. Den Stand nennen `regelwerk/wdsf-2027.json` (`nichtUmgesetzt`, `offen`) und `wettbewerbsarten/wdsf-weitere-disziplinen.md`.

- Quelle: elf PDFs der WDSF, vom Nutzer geliefert (Liste in b). Die PDFs liegen nicht im Projekt.
- Text mit `pdftotext -layout` gewonnen. Bildseiten wurden angesehen: „Overview WDSF Judging Systems“ und die Tabelle B.3.5 (Rules S. 20).
- Seitenangaben = gedruckte Seitenzahl des jeweiligen PDFs. „Rules“ = WDSF Competition Rules, Status 1 January 2027.
- Inhalte in eigenen Worten. Wörtlich übernommen sind nur Zahlen und Tabellenwerte.
- „Nicht gefunden“ heißt: in den gelieferten PDFs per Volltextsuche nicht gefunden. Zweitquellen sind als solche gekennzeichnet, zum Beispiel die Wikis in `docs/anforderungen-wdsf.md` und `docs/schnittstelle-wdsf.md`.
- Vergleichsbasis DTV: `docs/tso-2027-abgleich.md` (TSO 2027).
- Vergleichsbasis Kern: `src/kern/*.h`, Stand 2026-12-19. Dort arbeitet parallel ein anderer Helfer an der „Regelwerksfassung je Veranstaltung“; Funktionsnamen können sich ändern.

## (a) Kurzfassung

**Was ein Programm für ein gewöhnliches WDSF-Open bzw. International Open (Standard/Latein, Skating) können muss:**

- **Rundenfolge nach der WDSF-Managementtabelle:** je Paarzahl Kreuze je Runde, Hoffnungsrunde (Redance) mit eigener Kreuzzahl, Achtel- bzw. Sechzehntelfinale.
  - Beim Open ist die Redance nicht Pflicht. Bei World Open und GrandSlam ist sie Pflicht.
- **Gesetzte Paare nach Weltrangliste** („star couples“): Die Tabelle sieht sie ab 49 Paaren vor; am Vorabend festgelegt werden sie ab 55 Meldungen. Sie steigen erst im 1/8- bzw. 1/16-Finale ein. Fehlende Freilose werden zu den Kreuzen der ersten Runde **addiert**.
- **Skating:** Regeln 1–11 wie DTV. Abweichend entscheidet die **Chairperson**: bei Gleichstand am Schnitt (Skating-Dokument), bei mehr als 6 Finalisten und bei untrennbarem Gleichstand nach Regel 11.
- **Gleichstand am Schnitt:** alle Gleichplatzierten kommen weiter, außer ins Finale. Die Kreuzvorgabe der nächsten Runde bleibt beim Ranglistenturnier unverändert.
- **Finale:** höchstens 6 Paare; qualifizieren sich mehr, entscheidet die Chairperson. Kein „Pflicht-7er-Finale“ wie in der TSO.
- **Heats:**
  - Größe aus Flächengröße und Turnierart (Tabelle B.3.5).
  - Auslosung zufällig. In großen Runden gilt dieselbe Einteilung für alle Tänze; ab der 96er-Runde wird sie je Tanz neu gemischt („rotating“, Lesart).
- **Wertungsgericht:**
  - Open 5/7/9 (höchstens 11), International Open 7/9 (höchstens 11), mit Mindestzahl verschiedener Länder.
  - Die Chairperson wertet nicht und darf nicht zugleich Scrutineer sein.
- **Pausen und Tänze:** mindestens 20 Minuten zwischen Runden. Über 60 Paare laut Rules nur 4 Tänze in den ersten Runden; das Management-Dokument widerspricht (b2).
- **Ergebnisse:**
  - binnen 12 Stunden nach dem Finale mit zertifizierter Software direkt an die WDSF-Datenbank (API)
  - Wertungsbögen binnen 48 Stunden an den Sports Director
- **Weltranglistenpunkte rechnet die WDSF** (Sports Director). Das Programm rechnet sie nicht.
- **Absolutes Wertungssystem (AJS):** nötig erst für World Open (ab Halbfinale), GrandSlam und Meisterschaften. Für Open und International Open gilt Skating in allen Runden (WRL-Regularien 2024, § 2.2).
  - Die AJS-Rechenregeln stehen in **keinem** der gelieferten PDFs (Verweis auf das „Adjudicators Handbook“).

**Wie weit der Kern davon entfernt ist:**

- **Passt schon:**
  - Skating-Rechnung 5–11 einschließlich der Sonderregel für halbe Plätze in Regel 10.
  - Die Beispiele des WDSF-Skating-Dokuments liegen großenteils schon als Tests vor (Quelle „[DP]“ in `tests/tst_skating.cpp`; Regel 5 und 6 zeilenweise identisch, übrige nach Startnummern und Ergebnissen).
  - Kreuzauswertung, Auslosung je Tanz bzw. für alle Tänze, Ausfall und Disqualifikation als Mechanik.
  - Erkennen und Platzieren importierter Hoffnungsrunden; Startnummern, Anwesenheit.
- **TSO-fest verdrahtet und für WDSF zu parametrieren:**
  - Rundenfolge (`kTabelle`), Schnittanalyse (TSO 6.5.4.x)
  - Sternchen-Kreuzvorgabe (Vorzeichen umgekehrt)
  - Gruppengröße (je 8 Paare), Pausen (10/5 Minuten), Lift-Regel („L“)
  - Wertungsgerichtsprüfung (Vereine statt Länder), Zuständigkeiten (TL/Veranstalter statt Chairperson)
- **Fehlt:**
  - ~~Redance als Rundenart samt Anlegen~~ – entfällt (Angabe des Nutzers vom 2026-12-20); Nachrechnen alter Dateien mit Hoffnungsrunden unverändert. Den Baustein gibt es seit 2026-12-29 für andere Regelwerke (`docs/regelwerk-format.md`); die WDSF- und DTV-Dateien schalten ihn nicht ein
  - Gesetzte Paare beim Anlegen der Runden auslassen und später einfügen
  - WDSF-Rundentabelle, Heatgröße aus der Fläche, Länderprüfung
  - Viertel- bzw. Halbfinal-Benennung (1, R, 2–9, F)
  - Solo-Finalformat als Rundenfolge im Rundenvorschlag (AJS-Finale mit Solotänzen ist gebaut, seit 2026-12-29 mit geloster Startfolge je Solotanz)
  - AJS in der digitalen Wertung (nur Entwurf, `docs/digitale-wertung.md`)
- **Gebaut 2026-12-20:** AJS komplett für die Erfassung von Papierzetteln (Fassung 3.0, Verfahren `ajs-3`; `docs/wdsf-ajs-berechnung.md` Abschnitt 7)
  - Zertifizierungs- und API-Anforderungen (siehe `docs/anforderungen-wdsf.md`)

## (b) Fassungen der gelieferten Dokumente

| Dokument | Fassung laut Dokument | Datum der PDF-Datei (pdfinfo) | Bemerkung |
|---|---|---|---|
| WDSF Competition Rules (111 S.) | Titelseite „STATUS: 1 January 2027“, Kennung „01012027“ | 2026-12-18 | Hauptdokument. Teile I (Solo), P (Synchro), Q (Choreographic) verweisen nur auf eigene Dokumente (Rules S. 64, 98) |
| The Skating System (22 S.) | kein Datum, keine Version | 2016-10-28 | Von Rules E.8.4.2a/E.8.5.1 als „The Skating System (WDSF)“ in Bezug genommen |
| Overview WDSF Judging Systems (1 S.) | Titel „(2026)“ | 2026-03-02 | Laut Rules E.8.4.3 legt die Sport Commission das Wertungssystem bis 30.09. des Vorjahres fest; eine Fassung „2027“ liegt nicht vor |
| Management of the WDSF World Ranking Tournaments (7 S.) | Titel „(2020)“, Kennung „191110“ | 2023-08-24 | Rules E.8.1.2 nennt ein „Management for all WDSF Competitions“ (auch Meisterschaften/Cups); geliefert ist nur das für Ranglistenturniere (b2) |
| WDSF World Ranking List – Regulations for the Conduct of WDSF World Ranking Tournaments (15 S.) | „Version 2024“ | 2024-05-06 | Wertungsrichter, Wertungssystem je Ranglistenturnier, Punkte |
| WDSF DanceSport Championship Protocol (8 S.) | „Version 1.5“, letzte Änderung 20.08.2022 | 2022-12-04 | nur Meisterschaften (Zeremonie, Programmheft) |
| WDSF PROTOCOL, Anthem, Flag, Code (5 S.) | Versionsliste, letzter Eintrag 28/04/2026 | 2026-09-18 | Länderkürzel (3 Buchstaben) der Mitgliedsverbände |
| Solo Dance Competition Rules (5 S.) | kein Datum | 2026-03-03 | Teil I der Rules |
| 2026_Solo dances (1 S.) | „2026“ | 2026-01-05 | Solotänze und Tanzfolge im Finale |
| WDSF Synchro Competition Rules (12 S.) | „change made on 16 August 2023“ | 2024-03-09 | Teil P der Rules |
| Operating Policy Choreographic Competition Rules (11 S.) | „change made on 16 August 2023“ | 2025-02-12 | Teil Q der Rules |

**Vorschlag Kennung:**

- Regelwerk `wdsf`, Fassung `wdsf-2027`, `gueltigAb` 2027-01-01, Bezeichnung „WDSF Competition Rules, Status 1 January 2027“.
- In der Fassungsdatei die Begleitdokumente mit eigenem Stand mitführen. Sie ändern sich unabhängig von den Rules und gehen in die Rechnung ein:
  - `management`: „Management WRT 2020“
  - `skating`: „The Skating System (WDSF), undatiert“
  - `wertungssysteme`: „Overview Judging Systems 2026“
  - `wrl`: „WRL Regulations 2024“
  - `solotaenze`: „2026“
- Bei einer neuen Solotanzliste oder Management-Fassung entsteht dann `wdsf-2027` mit geänderter Begleitliste, nicht unbedingt eine neue Hauptfassung.
- Alternativ, falls der parallele Umbau nur eine Kennung je Fassung vorsieht: `wdsf-2027` und die Begleitstände im Feld `hinweis`.

## (b2) Widersprüche zwischen den gelieferten Dokumenten

| Thema | Dokument 1 | Dokument 2 | Folgerung |
|---|---|---|---|
| Tänze in frühen Runden | Rules E.8.1.1 (S. 43): über 60 Paare nur 4 Tänze, Chairperson wählt, ausgelassener Tanz wechselt je Runde; ab der 48er-Runde alle 5 | Management § 3 (S. 7): bei allen Ranglistenturnieren alle fünf Tänze ab der ersten Runde | Rules 2027 sind jünger. Entschieden vom Nutzer am 2026-12-30: Vorgabe sind in jeder Runde alle fünf Tänze. Vier legt die Chairperson je Runde fest (`lasseTanzWeg`), meist zusammen mit dem Veranstalter, um Zeit zu sparen; der nach E.8.1.1 fällige Tanz ist vorbelegt (`faelligerTanz`) |
| Welches Management-Dokument | Rules E.8.1.2 (S. 43 f.): „Management for all WDSF Competitions“, auch für Meisterschaften und Cups, dort Anpassung der Kreuzzahl bei Gleichstand | geliefert: nur „Management … World Ranking Tournaments (2020)“ | Für Meisterschaften und Cups fehlt die Tabelle. Für Opens reicht das gelieferte Dokument |
| Finalgröße | Skating System Regel 2 (S. 4): Finale bis 8 Paare | Rules E.8.1.2: höchstens 6; bei mehr entscheidet die Chairperson | Rules maßgeblich: Vorgabe 6, Chairperson darf mehr zulassen. Die Rechnung kann bis 8 |
| Gleichstand am Schnitt | Skating System Regel 1 (S. 3): Chairperson entscheidet die Zahl der Weiterkommenden | Rules E.8.1.2, Management 1.12 (S. 6): alle Gleichplatzierten kommen weiter (außer ins Finale) | Rules maßgeblich. Nur beim Schnitt zum Finale entscheidet die Chairperson. Bleibt ihr dabei keine Zahl zwischen 2 und 8, bietet das Programm eine weitere Runde mit allen Gleichstehenden an (Annahme, 2026-12-31) |
| Länder der Wertungsrichter | Rules C.3.6 (S. 27): bei Ranglistenturnieren jeder Wertungsrichter aus einem anderen Land | WRL 2024 § 2.2 (S. 3 f.): z. B. Open 5 aus mind. 4, 7 aus mind. 5 Ländern | Prüfung je Fassung einstellbar; Vorgabe nach Rules strenger. Frage e6 |
| Jahr Wertungssysteme/Solotänze | Rules 2027 | Overview „2026“, Solotänze „2026“ | Für 2027 nachfordern (Frage e2) |
| Finalformat eines Open | WRL 2024 § 2.2: Open/International Open „Skating for all rounds“; Overview: „Classic format“ (5 Gruppentänze) für WDSF Competitions, „Revised Format“ (Solo + Gruppe) auf Antrag | „2026_Solo dances“: Solotänze gelten für Finals von Meisterschaften **und World Ranking Competitions** (Youth, U21, Adult) | **Unklar**, ob beim gewöhnlichen Open ein Solo-Finale vorkommt. Wie Solotänze unter Skating gewertet werden, steht in keinem Dokument. Frage e3 |
| Tanzfolge im Finale mit Solotänzen | Overview, Revised Format: Solo 1. Tanz, Gruppe 1.–3., Solo 4. Tanz, Gruppe 4.–5. | Solotanzliste 2026: Gruppe Ch, Solo S, Gruppe S, Gruppe R, Solo P, Gruppe P, Gruppe J (Cha-Cha vor Samba, entgegen der Reihenfolge in E.4.9 und der Pflicht nach E.3.4) | Folge nicht fest einbauen, sondern je Turnier aus den Daten der Fassung; Frage e3 |
| Tabelle B.3.5 | verweist auf „Rule E.8.2.3/E.8.2.4/E.8.2.5“ | Diese Nummern gibt es in E.8 der Fassung 2027 nicht. Für „E.8.2.3“ passt inhaltlich E.8.1.4 (Halbfinale in 2 Heats); Bezug von E.8.2.4/E.8.2.5 unklar | nur Fundstelle |

## (c) Regel für Regel

Spalten: Fundstelle | Was verlangt wird | Unterschied zur DTV-TSO 2027 | Kern heute | Befund | Nötige Änderung

### c1 Wertungssysteme (welches gilt wo)

| Fundstelle | Verlangt | Unterschied TSO | Kern heute | Befund | Änderung |
|---|---|---|---|---|---|
| Rules E.8.4.2, E.8.5 (S. 45 f.) | RJS = Skating (Regel 1 Kreuze in Vorrunden, 2–4 Platzierung im Finale, Ergebnis nach 5–11). AJS = absolute Wertung nach Performance Assessment Standards (Adjudicators Handbook); Ergebnis nach „AJS calculation rules“ | TSO nur Skating | `skating.*`, `vorrunde.*` | stimmt (RJS) / gebaut 2026-12-20 (AJS) | Wertungssystem je Runde als Eigenschaft der Fassung und des Turniers |
| Rules E.8.4.3 (S. 46) | Welches System je Turnierart gilt, beschließt die Sport Commission bis 30.09. des Vorjahres | – | – | fehlt | Zuordnung als Daten (JSON), nicht im Code |
| Overview Judging Systems 2026 | AJS: GrandSlam ab Viertelfinale (Final-Leg: Finale im Modus „DUEL“); Welt-/Kontinentalmeisterschaft Adult (Cups nach Ermessen des Sports Director) ab Viertelfinale; World Open ab Halbfinale; WDSF/PD Super Grand Prix ab Halbfinale. Revised Format (Solo + Gruppe): Welt-/Kontinentalmeisterschaft Youth/U21; andere Meisterschaften und WDSF-Turniere (Adult, Youth) auf Antrag. Classic (5 Gruppentänze): WDSF Competitions aller Altersgruppen | – | – | fehlt | Tabelle „Turnierart × Altersgruppe → System je Runde, Finalformat, Tanzfolge“ als Daten |
| WRL 2024 § 2.1/2.2 (S. 2–4) | International Open, Open: Skating in allen Runden. World Open: AJS ab Halbfinale, 10 WR. GrandSlam: AJS ab Viertelfinale, 12 WR. Meisterschaften Adult: AJS ab Viertelfinale, sonst Skating | – | – | – | Für ein Open reicht Skating |
| AJS-Rechnung (Komponenten, Median, Streichregel, Rundung, Gleichstand) | **in den gelieferten PDFs nicht vollständig festgelegt.** Rules H.16 (S. 62) nennt für ShowDance 4 Kriterien und Faktor 1,5 für CP | `src/kern/ajs.*` | gebaut 2026-12-20 nach den gelieferten Excel-Tabellen; Fenster um den eigenen Median, nicht der Formelfehler ab Startplatz 7 (`docs/wdsf-ajs-berechnung.md`) | API-Wiki bestätigt Median/Abweichung/Mittelung nur als Zweitquelle. Offene Punkte: offizielle AJS-Fassung, Vorlagenfehler und Chairperson-Abzug/Faktoren |
| Overview Judging Systems 2026 (Spalte „Order of Dances“); „2026_Solo dances“ | **Tanzfolge im Finale.** AJS (GrandSlam, Meisterschaften, World Open): Gruppe, Solo mit „kiss & cry“ (Wartebereich mit Anzeige der Wertung), Gruppe, Solo ohne kiss & cry, Gruppe; beim Super Grand Prix beide Solos ohne kiss & cry (das erste nur auf Wunsch, z. B. fürs Fernsehen, mit). Revised Format: Solo 1. Tanz, Gruppe 1.–3. Tanz, Solo 4. Tanz, Gruppe 4.–5. Tanz. Classic: Gruppe 1.–5. Tanz. Ten Dance: Standard, dann Latein. Solotanzliste 2026: Gruppe, Solo, Gruppe (bei AJS entfällt sie), Gruppe, Solo, Gruppe, Gruppe | TSO: nur Gruppentänze in fester Reihenfolge | Endrunde mit `Runde::taenze` | fehlt | Finalformat als Daten: Liste von (Tanz, Solo/Gruppe, kiss & cry); Reihenfolge änderbar (Zertifizierung 5.4/5.12). Widerspruch der beiden Folgen (b2) |
| Rules E.8.6 (S. 46) | Vorrunden: nach der Runde nur die Weitergekommenen (nach Nummer) und die Plätze der Ausgeschiedenen veröffentlichen. RJS-Finale geschlossene Wertung; Platzierung je Tanz darf gezeigt werden, Einzelwertungen nie; WR dürfen sie nicht sehen. Nach dem Turnier alle Einzelwertungen aller Runden veröffentlichen | TSO 6.7.5: geschlossen Pflicht nur bei DM/DC/GM/RLT; Einsicht nach Turnierende (C 16.3.1) | Aushänge, HTML-Export | teilweise | Anzeige „Platz je Tanz ohne Einzelwertungen“ fürs Finale; HTML nach Abschluss mit allen Rundenwertungen |

### c2 Skating System (WDSF-Dokument) gegen `src/kern/skating.*`

| Regel (Seite) | Inhalt | Unterschied TSO Anhang 2 | Kern | Befund | Änderung |
|---|---|---|---|---|---|
| Präambel (S. 2) | Ungerade WR-Zahl üblich. Doppelte oder unleserliche Wertung: Bogen geht an die Chairperson, die mit dem WR korrigiert | TSO D 4.6/5.7: TL/BS dürfen nicht zur Änderung auffordern | `pruefeEndrunde`, F11 (Warnung) | weicht ab (Zuständigkeit) | WDSF: Korrektur über die Chairperson zulassen und vermerken. Passt zu Zertifizierung 1.2 (nur Chairperson entsperrt). Einschränkung: nur vor dem Einsammeln des Zettels (Nachtrag 2026-12-20, N5). Ausnahme seit 2027-01-01: Kreuze für nicht angetretene Paare, siehe HB 3.6 und WDSF-K1 |
| Regel 1 (S. 3) | WR kreuzen genau die verlangte Zahl. Weiter kommen die mit den meisten Kreuzen. Geht der Schnitt nicht auf, entscheidet **die Chairperson allein** | TSO 6.5.4.3: alle Gleichplatzierten weiter; TL entscheidet (D 4.5) | `werteVorrunde`, `bestimmeNaechsteRunde`, `analysiereSchnitte` | weicht ab, durch Rules E.8.1.2 überlagert (b2) | Zuständigkeit „Chairperson“ in Texten; Schnittanalyse WDSF-Variante (c3) |
| Regel 2 (S. 4) | Im Finale bekommt jedes Paar von jedem WR einen Platz; Finale bis 8 Paare | TSO: Endrunde 6 (7) | `pruefeEndrunde` (beliebiges n) | stimmt | – |
| Regel 3, 4 (S. 4) | Plätze 1, 2, 3 …; kein WR darf Plätze doppelt vergeben | gleich | `pruefeEndrunde` | stimmt | – |
| Regel 5 (S. 5) | Majorität (3 von 5, 4 von 7 …), Plätze zählen, nicht addieren | gleich | `werteTanz`, Majorität `wr/2+1` (auch für 10/12 WR richtig) | stimmt | – |
| Regel 6 (S. 6) | Größere Majorität zuerst | gleich | `werteTanz` | stimmt | – |
| Regel 7 (S. 7 f.) | Gleiche Majorität: kleinere Summe; dann nächste Spalte nur für diese Paare; am Ende Mittelwert der Plätze; angesagt wird der höchste gemeinsame Platz | gleich (7a–7d) | `werteTanz` (Mittelwert), `plaetzeAusEndrunde` | stimmt | – |
| Regel 8 (S. 9 f.) | Keine Majorität: nächste Spalte | gleich | `werteTanz` | stimmt | – |
| Regel 9 (S. 11 f.) | Summe der Tanzplätze | gleich | `werteSumme` | stimmt | – |
| Regel 10 (S. 13–15) | Für den umstrittenen Platz Anzahl „Platz und besser“, dann Summe, **nicht** in tiefere Plätze. Halbe Plätze zählen als nächster ganzer Platz, in der Summe mit ihrem Wert. Je Durchgang nur ein Paar platzieren | gleich (10a–10e) | `werteSumme`, Lambda `r10` (halbe Plätze wie beschrieben) | stimmt | – |
| Regel 11 (S. 16–17) | Alle Wertungen der Gleichstehenden wie ein Tanz (Majorität über alle Wertungen); bestes Paar erhält den Platz, die übrigen zurück zu Regel 10. Bleibt Gleichstand, entscheidet **die Chairperson**: üblich Stichtanz um Platz 1, sonst geteilter Platz | TSO Regel 11: der **Veranstalter** entscheidet über Stichrunde oder Teilung | `werteSumme` (`ordne` mit `majoritaet11`), Annahme F7a (TL wählt) | stimmt (Rechnung) / weicht ab (Zuständigkeit) | F7a je Fassung: WDSF „Chairperson entscheidet“ |

**Rechenbeispiele des WDSF-Dokuments als Testfälle.** Die Quelle „[DP] dancepartner.com, The Skating System“ in `tests/tst_skating.cpp` entspricht diesem Dokument:

- Datenzeilen von Regel 5 (S. 5) und Regel 6 (S. 6) mit den Testzeilen 222–242 verglichen: identisch.
- Für die übrigen Beispiele stimmen nur Startnummern und beschriebene Ergebnisse laut Testkommentar überein; die Datenzeilen sind nicht verglichen.

| Seite | Beispiel | Test heute | Befund |
|---|---|---|---|
| S. 3 | Regel 1: Kreuze 10–19, 7 WR, 6 verlangt → nur 4 oder 7 möglich | keiner | **neu**: Der Textauszug zeigt nicht, welcher WR welches Kreuz gab; nur über Summen testbar (`ergebnisAusKreuzsummen` mit 4, 6, 4, 3, 4, 6, 0, 6, 7, 2 → mögliche Schnitte 4 und 7, nicht 6) |
| S. 5 | Regel 5, Waltz 51–56, 5 WR | `[DP] Rule 5` (Z. 222) | vorhanden |
| S. 6 | Regel 6, 61–66, 7 WR | `[DP] Rule 6` (Z. 233) | vorhanden |
| S. 7 f. | Regel 7, 71–76 | `[DP] Rule 7` (Z. 243) | vorhanden |
| S. 9 | Regel 8, 81–86 | `[DP] Rule 8` (Z. 253) | vorhanden; die Zeile von Nr. 81 ist im Textauszug unvollständig, nicht zeilenweise verglichen |
| S. 11 | Regel 9, 91–98 | `[DP] Rule 9` (Z. 393) | vorhanden |
| S. 11 f. | Regel 9, zweites Beispiel 11–18 (S/C/R/J, Summen 5, 7, 14, 14, 24, 25, 25, 30; Gleichstände offen) | keiner | **neu** (`werteSumme` ohne Einzelwertungen): Plätze 1, 2, 5, 8 nach Regel 9. 16/17 trennt schon Regel 10 (je zwei Plätze „6. und besser“, Summe 10 gegen 11 → 16 Sechster, 17 Siebter; eigene Rechnung, das Dokument lässt es offen). 13/14 bleiben nach Regel 10 gleich (je zwei „3. und besser“, Summe 6) → Regel 11, ohne Einzelwertungen nicht prüfbar |
| S. 13 | Regel 10, 101–106 (W, T, F) | `[DP] Rule 10` (Z. 406) | vorhanden |
| S. 14 | Regel 10, 101–106 (vier Paare mit 12) | Z. 417 | vorhanden |
| S. 15 | Regel 10, 101–107 (halbe Plätze, 101/103 → Regel 11) | Z. 428 | vorhanden |
| S. 16 f. | Regel 11, 111–115 (Waltz, Quickstep, 7 WR) | Z. 545 | vorhanden |
| S. 18–22 | „Final Example“ 111–118 (Foxtrot, Tango, 5 WR, 8 Finalisten): 115/116, 111/118, 112/113 über Regel 11; 117 nach Regel 10 direkt Platz 8 | Z. 575 | vorhanden. Tabellen S. 18–20 im Textauszug zerrissen und nicht zeilenweise verglichen; die Lösungsbeschreibung S. 21 f. deckt sich mit dem Testkommentar |

Der Fall „117 direkt auf 8“ ist kritisch für Regel 10/11: Er verlangt, dass nach Regel 10 schlechtere Paare hinter die Regel-11-Gruppe fallen. Der Kern macht das so (`rest` in `werteSumme`).

### c3 Rundenstruktur, Redance, Finale

| Fundstelle | Verlangt | Unterschied TSO | Kern | Befund | Änderung |
|---|---|---|---|---|---|
| Rules E.8.1.1 (S. 43) | Meisterschaften, Ranglistenturniere, Cups, Opens: mindestens erste Runde, Halbfinale, Finale; 7–12 Paare mindestens Halbfinale + Finale; bis 6 nur Finale | TSO: bis 6 GL + Endrunde; Vorrunde ab 7 | `schlageRundenfolgeVor` (TSO) | weicht ab (kein General Look) | WDSF: bis 6 direkt Finale, kein GL |
| Management 1.1–1.10 (S. 2–5) | Rundentabelle je Paarzahl (Kreuze / Redance-Kreuze / Paare der nächsten Runde): <12: 6 → Finale · 12: 8, Redance 2 → HF 10 → 6 · 13–18: 8, R 2–4 → HF 10–12 · 19–24: 10, R 6–8 → VF 16–18 → 12 → 6 · 25–30: 18, R 4–6 → VF 22–24 · 31–48: 18, R 6 → VF 24 · 49–60: 24, R 6, +6 gesetzt → 1/8 36 → 24 → 12 → 6 · 61–96: 24, R 12, +12 → 1/8 48 · 97–140: 48, R 20, +12 → 1/16 80 → 1/8 48 · 141–192: 60, R 20, +16 → 1/16 96 → 48 → 24 → 12 → 6 | TSO-Kreuzvorgabetabelle 6.5.4.6 (192–144: 120/80 …), Hälfteregel | `kTabelle2027` in `rundenablauf.cpp` | weicht ab | WDSF-Tabelle als Daten je Fassung; `schlageRundenfolgeVor` mit Tabelle als Parameter. **Ohne Redance (Open)** regelt das Dokument nur zwei Fälle, und zwar durch Überspringen einer Runde: 1.2 (12 Paare) direkt ins Finale mit 6; 1.4 (19–24) direkt ins Halbfinale (12), dann Finale. Für alle anderen Paarzahlen sind Kreuze ohne Redance **nicht geregelt** (Frage e7). Annahme bis zur Klärung: Kreuze der ersten Runde = Tabellenkreuze + Redance-Kreuze (ab 49 Paaren ohne die Freilose) |
| Management 1.11 (S. 6) | Über 192 Paare keine Redance-Pflicht; zusätzliche Qualifikation nach Vorjahresergebnis mit Bestätigung des Sports Director; ab dem 1/16-Finale (96) tanzen alle | TSO-Tabelle endet bei 192 | leer über 192 | fehlt | Hinweis „Chairperson/Sports Director“, Rundenfolge von Hand |
| Management 2 (S. 7), 1.14 | Open und International Open: wie GrandSlam/World Open, aber ohne Redance-Pflicht. PD-Turniere: Redance verboten | Redance gibt es in der TSO nicht | – | – | Schalter „Redance: Pflicht / erlaubt / verboten“ je Turnierart |
| Redance: wer tanzt, Plätze der in der Redance Ausgeschiedenen | **nicht gefunden.** Die Tabellen nennen nur die Kreuze für die Redance | – | `istHoffnungsrunde`, `ausgeschiedenePaare`, `setzeGesamtergebnis` erkennen und platzieren importierte Hoffnungsrunden; `Rundenart` hat keinen Wert dafür, `legeNaechsteRundeAn` legt keine an | teilweise | Rundenart „Hoffnungsrunde“ und Anlegen. Teilnehmer und Platzierung erst nach Klärung (Frage e7). Zertifizierung 2.3/5.6 verlangt Redance (`anforderungen-wdsf.md`) |
| Rules E.8.1.2 (S. 43 f.) | Mindestens 50 % weiter (außer Ten Dance); Gleichstand: alle weiter, außer ins Finale. Ranglistenturnier: Gleichstand ändert die Kreuzvorgabe der nächsten Runde **nicht**. Meisterschaften/Cups: Anpassung laut Management | TSO 6.5.4.1/6.5.4.3: gleich im Kern (Hälfte, alle weiter, ursprünglicher Teiler) | `bestimmeNaechsteRunde`, `analysiereSchnitte` | stimmt (Regelfall) / weicht ab (TSO-Sonderfälle 6.5.4.4) | Schnittanalyse ohne TSO-7er-Regeln und ohne „höchstens 2/3/4 Zwischenrunden“; WDSF-Fall „mehr als 6 im Finale → Chairperson“ |
| Rules E.8.1.2 | Finale höchstens 6; bei mehr entscheidet die Chairperson | TSO 6.5.4.4: 7 Pflicht bzw. möglich je Lage | `analysiereSchnitte` (TSO) | weicht ab | WDSF-Regel: Vorschlag 6, Wahl der Chairperson mit Vermerk |
| Rules E.8.1.1/E.8.1.2 | Ten Dance: höchstens 1. Runde, VF, HF, F; Finale Standard vor Latein; unter 50 % weiter erlaubt (mit AJS in irgendeiner Runde schon ab Runde 1, ganz ohne AJS ab 2. Runde zum HF) | TSO Kombination: höchstens 4 Runden (6.5.1.2) | Kombination mit 10 Tänzen, Std vor Lat (Annahme) | teilweise | Ten-Dance-Rundenfolge als eigene Tabelle; Hälfteregel aussetzen |
| Rules E.8.1.4 (S. 44) | Halbfinale in 2 Heats bei WM, Open-WM, Kontinental-M. | – | Auslosung frei | fehlt (nur Meisterschaften) | Vorgabe aus Tabelle B.3.5 |
| Rundennamen | Rules: first round, re-dance, 1/16, 1/8, quarter final, semi final, final. API: 1, R, 2–9, F | TSO: Vorrunde, n. Zwischenrunde, Endrunde | `rundenName` (TSO) | fehlt | WDSF-Namen englisch (Zertifizierung 5.10) und API-Kürzel |

### c4 Heats und Auslosung

| Fundstelle | Verlangt | Unterschied TSO | Kern | Befund | Änderung |
|---|---|---|---|---|---|
| Rules B.3.5 Tabelle (S. 20), E.8.1.3 | Heatgröße nach Fläche und Turnierart. **International Open:** Fläche mind. 250 m², kurze Seite 12 m, 25 m² je Paar, höchstens 10 Paare je Heat bei Mindestfläche, höchstens 14 bei 25 m² je Paar; HF 2 Heats, 1 möglich. **Open:** 200 m², 10 m, 20 m² je Paar, 10 / 14; HF 2 Heats, 1 bei mind. 250 m². World Open/GrandSlam: 250 m², 14 m, 25 m², 10 / 14, ab 48er-Runde höchstens 10, HF 2 Heats (AJS). Abweichung: Vizepräsident Sport vorab oder Chairperson am Tag mit Begründung im Bericht | TSO: keine Heatgröße (eigene Vorgabe 8 je Gruppe) | `standardGruppenzahl` (je angefangene 8 Paare); `Flaeche` hat `laenge`/`breite` | weicht ab | Heatgröße = min(14, Fläche ÷ m² je Paar), bei Mindestfläche 10; Werte je Turnierart in der Fassung; Hinweis bei Unterschreiten von Fläche oder Seitenlänge |
| Rules E.8.1.5 (S. 44), C.2.8.2 (S. 25) | Ab der ersten Runde zufällig, aber „not rotating through all dances“; ab der 96er-Runde zufällig und „rotating“. Meisterschaften/Cups: alle Runden rotierend. Ranglistenturniere: gemischte Heats ab Heats mit 96 oder weniger Paaren | TSO 6.5.3.1/6.5.3.2: je Tanz; ab der 96er-Runde für alle Tänze (gleiche Richtung, Lesart) | `loseGruppen(..., jeTanzNeu)` | stimmt (Mechanik) | „rotating“ ist nicht definiert. Lesart: rotierend = je Tanz neu gemischt (`jeTanzNeu = true`), sonst eine Einteilung für alle Tänze. Vorgabe je Paarzahl aus der Fassung |
| Rules C.2.8.1, 2.8.3, 2.8.6 (S. 25 f.) | Chairperson bestimmt Zahl der Heats und Paare je Heat, kann aus Sicherheitsgründen begrenzen; Qualifizierte nach Startnummer mit Heatzuteilung vor der nächsten Runde aushängen | TL/BS (D 4.5) | Aushang „Qualifizierte“ | teilweise | Aushang mit Heat je Paar (auch Zertifizierung 3.2/3.3) |

### c5 Gesetzte Paare (Stars)

| Fundstelle | Verlangt | Unterschied TSO | Kern | Befund | Änderung |
|---|---|---|---|---|---|
| Management 1.7–1.10 (S. 4 f.) | Die besten 6/12/12/16 der Weltrangliste steigen erst im 1/8- bzw. 1/16-Finale ein. Festlegung am Vorabend: 6 ab 55 Meldungen, 12 ab 68 (sonst 6), 16 ab 150 (sonst 12); bei 97–140 immer 12. Was bei 49–54 Meldungen am Vorabend gilt, steht nicht da (Lesart: keine; am Turniertag zusätzliche Freilose nach 1.13) | TSO-Sternchen nur DM/RLT ab 18 Paaren (4.2.4) | `Meldung::gesetztFuerRunde`, `pruefeSternchen` (TSO) | fehlt | Tabelle „Paarzahl → Freilose“ als Daten |
| Management 1.13 (S. 6 f.) | Nur Plätze 1–50 der Weltrangliste. Meldung spätestens 7 Tage vorher. Festlegung durch die Chairperson am Vorabend gegen 20 Uhr; nicht zurücknehmen. Ersatz durch den Nächstplatzierten bis Turnierbeginn. **Fehlende Freilose werden zu den Kreuzen der ersten Runde addiert.** Maßgeblich ist die Weltrangliste vom Monatsersten (sonst Vormonat) | TSO 6.5.4.7: Kreuzvorgabe **sinkt** um gesetzte Paare | `kreuzvorgabeOhneGesetzte` (subtrahiert) | weicht ab | WDSF: Kreuze erste Runde = Tabellenwert + (Freilose laut Tabelle − tatsächlich gesetzte, anwesende). Gesetzte beim Anlegen der ersten Runden auslassen und in der Einstiegsrunde einfügen |
| WRL 2024 § 7 (S. 7) | Grundlage der Freilose: Weltrangliste vom Ersten des Turniermonats | – | kein WRL-Platz im Modell | fehlt | Feld „WRL-Platz“ je Meldung (Import aus der API, `ranking`) |
| Prüfsumme (Zweitquelle, `anforderungen-wdsf.md`) | Gesetzte Paare zählen bei der Kreuz-Prüfsumme nicht; API `set = true` | – | – | fehlt | mit der Prüfsumme umsetzen |

### c6 Wertungsgericht, Chairperson

| Fundstelle | Verlangt | Unterschied TSO | Kern | Befund | Änderung |
|---|---|---|---|---|---|
| Rules C.3.1–3.3 (S. 27) | mind. 7: WM, Open-WM, Kontinental-M., World Open, **International Open**, World Cups; mind. 5: Subkontinental-M., International Invitational, Kontinental-Cups; mind. 3: Team Matches. „WDSF Open“ ohne Zusatz nicht genannt | TSO: OT 5, DM 9 … | `Turnierform::wertungsrichterMin/Soll` aus JSON; darunter roter Hinweis vor dem Start, keine Sperre. Die 8 (etwa World Open, Super Grand Prix, Formation) ist nur das kleinste Gericht der absoluten Wertung: einfacher Hinweis | teilweise | Turnierformen der Fassung `wdsf-2027` |
| WRL 2024 § 2.2 (S. 3 f.) | International Open: 7 aus mind. 6 oder 9 aus mind. 7 Ländern, höchstens 11 aus mind. 8. **Open: 5 aus mind. 4, 7 aus mind. 5 oder 9 aus mind. 6, höchstens 11 aus mind. 7.** International Open/Open: Lizenz A oder B; World Open/GrandSlam: A + AJS-Prüfung | TSO D 8.3.3: Vereine | `pruefeWertungsgericht` (Vereine, D 8.1.8) | fehlt | Länderprüfung (`Verein::nation` bzw. Nation des WR) mit Mindestzahl Länder je Größe; Höchstzahl 11. Schließt den offenen Punkt „WDSF Open“ in `regelwerk-quellen.md` |
| Rules C.3.6 (S. 27) | Bei Ranglistenturnieren und World Open jeder WR aus einem anderen Land | – | – | fehlt; Widerspruch zu WRL (b2) | Prüfregel je Fassung wählbar |
| Rules C.4.5 (S. 28) | Befangenheit (Familie, persönliche Beziehung) | TSO D 11.10 ähnlich | Hinweis „WR tanzt selbst“ (seit 2026-12-29 mit C.4.5 statt als Fehler nach TSO) | teilweise | nur Hinweis, nicht prüfbar |
| Rules C.2.5 (S. 22) | Chairperson ohne Stimme; Scrutineer darf nicht Chairperson sein | TSO: Chairperson optional | `Rollen` (Chairman) | fehlt (Prüfung) | Fehler bei gleicher Person als Chairperson und Auswerter; Chairperson nie als WR-Spalte |
| Rules C.2.7.1, 2.7.5 (S. 24 f.) | Vor Beginn sucht die Chairperson Ersatz für fehlende WR; ein sanktionierter WR kann für den Rest des Turniers ersetzt werden | TSO D 8.2: kein Austausch während des Turniers | F2 (TL entscheidet: weiterwerten oder Ersatz ab nächster Runde) | weicht ab (Zuständigkeit) | WDSF: Ersatz ab nächster Runde zulässig, aber nur durch die Chairperson, mit Vermerk |
| Ausfall eines WR während des Turniers (ohne Sanktion) | **nicht gefunden** (geklärt: Nachtrag 2026-12-20, N6) | TSO: nicht geregelt | F2 | unklar | wie F2, Zuständigkeit Chairperson (Frage e6) |
| Rules C.2.8.4, 2.8.7, 2.8.10 (S. 25 f.) | Chairperson prüft die Wertungen und bestätigt die Zahl der Qualifizierten; prüft in den Pausen die Arbeit der Auswertung; nur Chairperson und Scrutineers haben Zugang zu den Wertungen | – | – | fehlt | Freigabe „Qualifizierte bestätigt (Chairperson)“; Zugriffsschutz (Zertifizierung 1.1–1.3) |

### c7 Altersgruppen, Tänze, Musik, Pausen

| Fundstelle | Verlangt | Unterschied TSO | Kern | Befund | Änderung |
|---|---|---|---|---|---|
| Rules E.2.1 (S. 30–32) | Juvenile I (bis 9), II (10–11), Junior I (12–13), II (14–15), Youth (16–18), U21 (16–20), Adult (ab 19), Senior I–V (35/30, 45/40, 55/50, 65/60, beide 70). Zwei Gruppen kombinierbar. Ein Partner darf jünger sein (nicht bei Senioren). Tabelle „wer darf wo starten“ | wie `regelwerk-quellen.md`; TSO hat Hgr II, kein U21 | `regelwerk/dtv-tso-2026.json` (Startgruppen) | fehlt (WDSF-Daten) | Startgruppen der Fassung; Prüfung „darf starten“ nach Tabelle E.2.1 |
| Rules E.4.9 (S. 40 f.) | Open: Standard (W, T, WW, SF, Q), Latein (S, Ch, R, P, J), Ten Dance. Juvenile: Veranstalter darf 3 (Juv I) bzw. 4 (Juv II) von 5 vorgeben, vorher veröffentlicht. Rising Stars: Adult ohne WRL-Plätze 1–50 | TSO-Klassen D/E mit weniger Tänzen | `Turnierart::taenze`, `Klassentaenze` | fehlt (Daten) | Turnierarten Std/Lat/Ten; Juvenile-Tanzauswahl; Hinweis Rising Stars (WRL-Platz) |
| Rules E.3.4 (S. 33) | Tanzfolge verbindlich, Abweichung nur mit vorheriger schriftlicher Zustimmung des Sports Director | TSO 3.3: DTV-Sportwart oder Chairperson | – | unklar | Hinweis bei abweichender Reihenfolge |
| Rules E.8.1.1 (S. 43) | Über 60 Paare: erste Runden mit 4 Tänzen (Chairperson wählt, ausgelassener Tanz wechselt je Runde), ab 48er-Runde alle 5 | TSO: nicht vorhanden | `Runde::taenze` (leer = wie Turnier), `lasseTanzWeg`, `tanzWeglassenHinweise`, `faelligerTanz` | erfüllt (2026-12-30) | Vorgabe fünf Tänze, vier nur nach Entscheidung der Chairperson, mit Namen im Turnierbericht (b2); Hinweis bei höchstens 60 Paaren, ab der 48er-Runde und bei demselben Tanz wie in der Runde davor |
| Rules E.3.1 (S. 32) | Musik 1:30–2:00; Paso Doble bis 2. bzw. 3. Höhepunkt; Chairperson kann verlängern. Solotänze 1 Minute (E.8.2.2) | – | – | stimmt (nicht Programmaufgabe) | höchstens für den Zeitplan |
| Rules E.9.1, C.2.6.13 (S. 24, 46) | Pause mindestens 20 Minuten zwischen Runden; 30 Minuten zwischen HF und Finale bei WM/Kontinental-M./GrandSlam | TSO 10 Minuten (DTV-vergeben), 5 nach GL | `pausenvorgabe`, `kPauseMinuten` | weicht ab | Pausenwerte je Fassung |
| Rules E.9.2 (S. 46 f.) | Finals und Siegerehrung Juvenile vor 21 Uhr, Junior I vor 22 Uhr, Junior II vor 23 Uhr | TSO C 17.2 anders | Regelprüfung im Zeitplan (`planregeln.*`) | umgesetzt | – |

### c8 Lift, Syllabus, Kleidung, Disqualifikation, Ausfall

| Fundstelle | Verlangt | Unterschied TSO | Kern | Befund | Änderung |
|---|---|---|---|---|---|
| Rules E.6 (S. 42) | Lifts verboten; die **Chairperson kann** disqualifizieren | TSO 6.7.2: WR gibt „L“, Finale „L“ = schlechteste Wertung, Majorität → DQ Pflicht | `kLift`, `ersetzeLiftInEndrunde`, `liftMehrheit`, F6 | weicht ab | Bei WDSF kein „L“ erfassbar; nur DQ durch die Chairperson |
| Rules E.5.2.1/5.2.2 (S. 42) | Juvenile-Syllabus, Invigilator berichtet an die Chairperson. Verstoß in der ersten Runde → Verwarnung; in der nächsten Runde oder im Finale → DQ durch die Chairperson | TSO 10.2: Schrittbegrenzung E/D/C, je Runde ein Vermerk, zweite Verwarnung → DQ | `Runde::schrittvermerke`, `pruefeSchrittbegrenzung` | teilweise | Vermerk wiederverwenden; Prüfung je Fassung (WDSF: nur Juvenile, Verwarnung nur in Runde 1) |
| Rules E.10.3, C.2.8.9 (S. 26, 47) | Kleidung: Chairperson prüft vor bzw. in der ersten Runde, weist an, sonst DQ in der nächsten Runde; Chairperson oder Sports Director kann disqualifizieren | – | Ausfallart Disqualifikation mit Begründung | stimmt (Mechanik) | Begründungsauswahl „Kleidung“, „Lift“, „Syllabus“ |
| Platz nach Disqualifikation | **nicht gefunden** in Rules und Management (geklärt, aber widersprüchlich: Nachtrag 2026-12-20, N1) | TSO C 19.1: ohne Platz, Platz bleibt frei | `setzeGesamtergebnis` (C 19.1, F4) | unklar | API: Status `Disqualified` (`schnittstelle-wdsf.md`); Platzvergabe bei der WDSF erfragen (Frage e8) |
| Nichtantreten / Abbruch in Vorrunde und Finale | **nicht gefunden** (geklärt: Nachtrag 2026-12-20, N1) | TSO 6.7.4/6.7.5 | `trageAusfallIn…` (TSO) | unklar | Zweitquelle Zertifizierung 7.20: im Finale mehrere Paare auf dem letzten Platz, wenn zwei oder mehr aufhören. Vorerst TSO-Mechanik, als „Annahme WDSF“ kennzeichnen. Wer die Fläche nie betreten hat, ist nicht angetreten und bekommt keinen Platz (Entscheidung des Nutzers 2026-12-30) |
| Nichterschienen (missing/excused), Rückzug | **nicht gefunden** in den Rules; Zertifizierung 5.11; API `Noshow`/`Excused`/`Withdrawn` | TSO C 12.5 | `Anwesenheit` | stimmt | – |

### c9 Startnummern, Ergebnisse, Fristen, Weltrangliste, Software

| Fundstelle | Verlangt | Unterschied TSO | Kern | Befund | Änderung |
|---|---|---|---|---|---|
| Rules D.4.5 (S. 30); Championship Protocol Rule 1.2b (S. 1) | Startnummer zwei- bis dreistellig; keine führende Null (10–999) | TSO 6.4.1: keine Vorschrift | Startnummernvergabe (`kern/startnummern.*`) | stimmt | Vergabe und Nachmeldung in WDSF-Turnieren 10–999; von Hand gesetzte andere Nummern nennt ein Hinweis, auch „Startnummern drucken“ bei WDSF-Vorlagen |
| Rules D.4.1–4.4 und Anhang „WDSF Number Cards“ (Stand 2027-01-01, 10 S., https://dancesport.box.com/s/owibw9t3zqtv0vhq9xxp8qkvl9kgigzi, verlinkt auf worlddancesport.org/Rule) | „large“ 15 × 21 cm (mit Werbefläche 18 × 21) ab Junior II: Ziffern 125–135 mm hoch, 55–60 breit, 1 und 7 40–60. „small“ 13 × 17 cm (mit Werbefläche 15 × 17), Pflicht bei Juvenile I und II und Junior I, sonst erlaubt: 110–120 hoch, 45–50 breit, 1 und 7 35–50. Abstand mindestens 6, Strichstärke 10–20 (Zeichnung). Arial Narrow fett, schwarz auf hell. Karte höchstens DIN A5 plus 20 % für Werbung | TSO 6.4.1: keine Vorschrift | `druck/urkunden.cpp` (`nummernvorlage`) | stimmt | Vorlagen „WDSF Standard“ (A5 quer) und „WDSF Kinder“ (17 × 13 cm), je auch mit Werbefläche (21 × 18, 17 × 15 cm); Maße in `tst_layout::startnummernVorlagenMasse` |
| Management § 4 (S. 7) | Ranglistenturniere: zertifizierte Auswertungssoftware Pflicht; Ergebnisse **direkt an die WDSF-Datenbank spätestens 12 Stunden** nach dem Finale | TSO C 16.5.3: 12 h ESV | ESV-Datei; keine API | fehlt | API-Anbindung nach `docs/schnittstelle-wdsf.md` (Statusablauf, `participant`/`result`, Wertungen je Runde) |
| Rules C.2.9.1–2.9.3 (S. 26) | Veranstalter schickt alle Wertungen und Rechenblätter binnen 48 Stunden an den Sports Director. Bericht der Chairperson binnen 7 Tagen. Originalbögen 30 Tage aufbewahren | TSO C 16.6.1: 3 Tage | Abschlussliste (DTV) | weicht ab | Abschlussliste je Fassung: 12 h API, 48 h Bögen, 30 Tage Aufbewahrung; Bericht ist Sache der Chairperson |
| WRL 2024 § 5, § 7, § 9 (S. 6–15) | Punkte je Platz nach Tabellen (GrandSlam, World Open, International Open, Open Adult, Youth/Senior) mit Zu- und Abschlägen (Paarzahl, Länder, WR-Zahl, Top-Paare); **Berechnung durch den WDSF Sports Director**. WRL = 6 beste Ergebnisse in 12 Monaten (Youth 4) | TSO: Aufstiegspunkte rechnet die ESV | – | stimmt (nicht Programmaufgabe) | nichts rechnen; nur Platz und Wertungen melden |
| Zertifizierung der Software | Management § 4: Pflicht. C.2.6.3: Chairperson prüft Auswertung, Computerteam und Formulare. X.1.8/1.9 (S. 98 f.): Scrutineer-Lizenz A (alle, auch Titelturniere) bzw. B (ohne Titelturniere). Technische Anforderungen stehen **in keinem** gelieferten PDF | TSO C 16.1.1: DTV-Zertifikat | – | fehlt | siehe `docs/anforderungen-wdsf.md` (Requirements-Wiki 2021; dort auch Prüfsumme, Ausdrucke, PDA) |
| Länderkürzel („WDSF PROTOCOL, Anthem, Flag, Code“) | Liste: Dreibuchstaben-Code je Mitgliedsverband (z. B. ARG, AUS) | – | `Verein::nation` (frei) | teilweise | Länderliste aus diesem Dokument bzw. der API; Codes ändern sich (Versionsliste) |

### c10 Protokoll (soweit Ausdrucke und Ablauf betroffen)

| Fundstelle | Verlangt | Kern | Befund | Änderung |
|---|---|---|---|---|
| Championship Protocol V1.5 Rule 1.2b (S. 1) | Programmheft bei Meisterschaften: Paare alphabetisch nach Nachname von Partner oder Partnerin; Wertungsrichter nach Land alphabetisch | Startliste nach Nummer | fehlt (nur Meisterschaften) | Startliste „alphabetisch“ und Offiziellenliste „nach Land“ |
| Championship Protocol Rule 4 (S. 4 f.) | Siegerehrung: Ansage vom letzten zum ersten Finalplatz; keine Ansage von WR | Siegerliste | teilweise | Ansageliste Finale „vom letzten Platz aufwärts“ |
| Rules E.8.6.4, C.2.9 | Wertungen nach Turnierende veröffentlichen; Bögen 48 h an WDSF | HTML-Export | teilweise | siehe c1, c9 |

### c11 Solo, Synchro, Choreographic (knapp)

**Stand 2026-12-26: gebaut** in der Fassung WDSF 2027, samt Finale mit Solotänzen. Was gilt und was angenommen ist: `wettbewerbsarten/wdsf-solo-synchro.md`.

**Solo** (Solo Dance Competition Rules = Rules Teil I; Solotänze 2026)

- Einzelstarter weiblich oder männlich, keine gemischten Kategorien (I.5).
- Disziplinen Standard, Latein, 10 Tänze. Juvenile I nur W/T/Q bzw. S/Ch/J (I.4).
- Altersgruppen und Musik wie E.2/E.3.
- **Wertung: Skating in allen Runden, Auswahl und Rundenablauf nach E.8** (I.11). WDSF Open Solo mit eigener Solo-Weltrangliste (I.8.1.1).
- Bausteine: geht mit vorhandenem Skating-Kern. `StarterArt::Einzel` gibt es; Kategorie m/w und Startnummer am Rücken (I.16) sind nur Stammdaten.
- Nicht zu verwechseln mit den **Solotänzen im Paarfinale** („2026_Solo dances“):
  - Tanzfolge Latein: Ch Gruppe, S Solo, S Gruppe, R Gruppe, P Solo, P Gruppe, J Gruppe. Standard analog mit T und SF solo.
  - Bei AJS entfällt der Gruppentanz nach dem Solotanz. Das Programm legt das AJS-Finale seit 2026-12-29 nach dieser Liste an (vorher galt die Stelle in der Tanzfolge, im Latein war dadurch der Cha-Cha-Cha solo statt der Samba).
  - Gilt für Youth, U21, Adult.
  - Ob Solo- und Gruppentanz unter Skating zwei getrennt gewertete „Tänze“ sind: **nicht gefunden** (Frage e3). Geklärt im Nachtrag 2026-12-20 (N4): eine gemeinsame Wertung.
  - Zertifizierung 5.4/5.12: Tanzreihenfolge im Finale änderbar.

**Synchro** (Synchro Competition Rules = Rules Teil P)

- Duo und Trio: Skating in allen Runden, Auswahl nach E.8 (14.1).
- Teams: AJS („Formation Team AbsoluteJudging System“) oder Skating; die Wahl genehmigt der Vizepräsident Sport. Bei AJS mind. 8 bzw. 10 WR der Lizenz A (14.2).
- Auftrittsfolge je Runde unter Aufsicht der Chairperson ausgelost (14.3). Zweite Runde ab mehr als 6 Teams (14.4); mindestens die Hälfte weiter (14.5); Finale höchstens 6, bei Gleichstand 7 (14.6).
- Bausteine: Skating-Teil geht mit dem Kern als Team-Starter. Fehlen: Auftrittsfolge statt Heats und Team-AJS.

**Choreographic** (Operating Policy = Rules Teil Q)

- AJS oder Skating, Genehmigung des Vizepräsidenten Sport; mind. 8 bzw. 10 WR „A“ (Q 14.1).
- Auftrittsfolge ausgelost (14.2). Mindestens die Hälfte weiter (14.3). 6 Teams sollen ins Finale, zweite Runde ab mehr als 8 Teams (14.4); Finale höchstens 8 (14.5).
- Bausteine: wie Synchro. Die Finalgröße bis 8 kann der Skating-Kern schon.

**Formation, ShowDance** (Rules F.7, H.16, nur der Vollständigkeit halber)

- Formation: Finale höchstens 6 (7 bei Gleichstand), mindestens 7 WR aus 7 Ländern; im Finale Platzierung ohne doppelte Plätze.
- ShowDance: AJS mit 10/12 WR und 4 Kriterien, CP mit Faktor 1,5.

## (d) Vorschlag: WDSF als eigenes Regelwerk neben der TSO

**Grundsatz:** Was sich mit dem Stand der WDSF-Dokumente ändert, gehört in **Regeldaten (JSON je Fassung)**. Rechenverfahren und Abläufe sind **Code**, der über diese Daten parametriert wird. Das passt zum laufenden Umbau „Regelwerksfassung je Veranstaltung“ (`regelwerk/dtv-tso-2026.json` → zusätzlich `regelwerk/wdsf-2027.json`).

- **In die JSON-Fassung (Daten):**
  - Startgruppen und Teilnahmetabelle (E.2.1); Turnierarten mit Tänzen und Juvenile-Auswahl; Turnierformen (Open, International Open, World Open, GrandSlam …) mit WR-Min/Max und Ländermindestzahl je Größe
  - Rundentabelle je Paarzahl: Kreuze, Redance-Kreuze, Freilose mit Schwellen, Rundennamen
  - Redance-Status je Turnierform; Heattabelle B.3.5; Pausen; Wertungssystem je Turnierform/Altersgruppe/Runde; Finalformat und Tanzfolge (Solotänze des Jahres)
  - Zuständigkeiten: wer bei Schnitt-, Final- und Regel-11-Gleichstand entscheidet (DTV: TL/Veranstalter, WDSF: Chairperson)
  - Lift-Regel (mit/ohne „L“); Fristen (12 h, 48 h, 30 Tage)
  - Begleitdokumente mit Stand (b)
- **Parametrierbar zu machen (heute TSO-fest):**
  - `schlageRundenfolgeVor` / `kreuzvorgabeErsteRunde`: Tabelle aus der Fassung statt `kTabelle2027`
  - `analysiereSchnitte` / `pruefeSchnittwahl`: TSO-Sonderfälle 6.5.4.4 nur bei TSO; WDSF-Regel „Finale ≤ 6, sonst Chairperson“, Ten-Dance-Ausnahme
  - `kreuzvorgabeOhneGesetzte`: Vorzeichen bzw. WDSF-Formel (fehlende Freilose addieren)
  - `standardGruppenzahl`: aus Fläche und Heattabelle
  - `pausenvorgabe`, `kPauseMinuten`
  - `pruefeWertungsgericht`: Länder statt Vereine, Min/Max, Chairperson ≠ Auswerter
  - `ersetzeLiftInEndrunde` / `liftMehrheit`: nur wenn die Fassung „L“ kennt
  - `pruefeSchrittbegrenzung`: WDSF-Variante Syllabus
  - `rundenName`: WDSF-Namen und API-Kürzel
  - Annahmen F2, F7a, F11: Zuständigkeit aus der Fassung
- **Neu:**
  - Rundenart Hoffnungsrunde (Redance) mit Anlegen und Platzierung
  - Freilose: Gesetzte beim Anlegen auslassen und einfügen, WRL-Platz je Meldung, Festlegung am Vorabend mit Sperre gegen Rücknahme
  - Heatgröße aus der Fläche
  - Länderliste
  - Finalformat mit Solotänzen (Tanzfolge mit Solo/Gruppe)
  - AJS (Komponentenerfassung, Rechnung, Rangbildung), erst nach Beschaffung der Rechenregeln
  - API und Prüfsumme (siehe `anforderungen-wdsf.md`, `schnittstelle-wdsf.md`)

**Arbeitspakete nach Wichtigkeit für ein gewöhnliches WDSF Open / International Open mit Skating:**

1. **Fassung `wdsf-2027` anlegen (Daten):**
   - Startgruppen, Turnierarten, Turnierformen Open/International Open mit WR-Regeln, Pausen 20 Minuten, Startnummern 10–999, Begleitdokumente
   - Tests: Laden der Fassung; Open mit 4 Ländern bei 5 WR → in Ordnung, mit 3 → Fehler; International Open mit 5 WR → Fehler
2. **Zuständigkeiten Chairperson:**
   - Regel-11-Gleichstand, mehr als 6 Finalisten, WR-Ersatz, Freigabe der Qualifizierten
   - Texte und Vermerke je Fassung; Prüfung Chairperson ≠ Auswerter, Chairperson nie WR-Spalte
3. **Rundenfolge nach Management-Tabelle ohne Redance:**
   - Kreuze je Runde, Rundennamen, keine TSO-Sonderfälle
   - Schnitt: Gleichstand → alle weiter (Kreuzvorgabe der nächsten Runde unverändert), Finale ≤ 6
   - Tests aus Management 1.1–1.10: z. B. 40 Paare mit Redance → erste Runde 18 Kreuze, Redance 6, VF 24 → 12, HF 12 → 6; 12 Paare ohne Redance → direkt Finale 6; 20 Paare ohne Redance → HF 12 → 6
   - Ohne Redance bei anderen Paarzahlen (z. B. 40 Paare → erste Runde 24 Kreuze) ist nur eine Annahme (c3, Frage e7)
4. **Gesetzte Paare (ab 49 Paaren):**
   - Freilos-Tabelle mit Schwellen 55/68/150
   - Gesetzte erst in der Einstiegsrunde; fehlende Freilose zu den Kreuzen der ersten Runde addieren
   - WRL-Platz je Meldung; Prüfung „nur Plätze 1–50“
   - Tests: 55 Meldungen → 6 Freilose am Vorabend; 6 Freilose, 4 anwesend → erste Runde 24 + 2 Kreuze (1.13)
   - Lesart, vor dem Test zu klären: 49–54 Meldungen → keine Freilose am Vorabend; kommen am Turniertag mehr Paare, sind zusätzliche Freilose zu vergeben (1.13)
5. **Heats aus Fläche und Turnierart (B.3.5):**
   - Auslosungsvorgabe „gleich für alle Tänze“ über 96, „je Tanz neu“ ab 96 (Lesart)
   - Aushang Qualifizierte mit Heat
   - Tests: Open, 15 × 20 m, 20 m² je Paar → 14 je Heat; Fläche 180 m² → Hinweis
6. **Redance (Hoffnungsrunde):**
   - Rundenart, Anlegen mit Redance-Kreuzen aus der Tabelle, Platzierung der Ausgeschiedenen
   - Erst nach Klärung von Frage e7; für World Open/GrandSlam Pflicht, für Opens optional
7. **Lift und Syllabus nach WDSF:** kein „L“; DQ durch die Chairperson; Syllabus-Vermerk nur Juvenile.
8. **Tänze je Runde:** Vorschlag 4 Tänze über 60 Paare mit wechselndem ausgelassenem Tanz (nach Klärung des Widerspruchs b2); Juvenile 3/4 Tänze.
9. **Finale mit Solotänzen:** Tanzfolge laut Solotanzliste, Reihenfolge änderbar. Wertung erst nach Klärung von Frage e3.
10. **Abschluss und Meldung:** Fristen 12 h / 48 h / 30 Tage in der Abschlussliste; API-Anbindung und Prüfsumme als eigenes Paket nach `anforderungen-wdsf.md`.
11. **Neue Skating-Testfälle:** Regel 1 (S. 3) und Regel 9 zweites Beispiel (S. 11 f.); Kommentar „[DP] = WDSF The Skating System“ ergänzen.
12. **AJS:** erst für World Open, GrandSlam und Meisterschaften; zuerst Rechenregeln beschaffen (Frage e4).
13. **Ten Dance, Solo-, Synchro- und Choreographic-Turniere:** nur bei Bedarf (Frage e1).

## (e) Offene Fragen an den Nutzer

1. **Welche WDSF-Turnierarten richtest du tatsächlich aus?**
   - WDSF Open bzw. International Open (Skating) als Ziel?
   - Auch World Open, GrandSlam, Meisterschaften (AJS)?
   - Ten Dance, Solo, Synchro, Choreographic, Juvenile?
2. **Fassungen 2027 der Begleitdokumente:** „Overview Judging Systems“ und die Solotanzliste liegen nur für 2026 vor. Gibt es die 2027er? Gibt es das in E.8.1.2 genannte „Management for all WDSF Competitions“ (auch für Meisterschaften und Cups)?
3. **Solo-Finale beim Open:** Kommt beim gewöhnlichen Open ein Finale mit Solotänzen vor? Und wenn ja: Wie werden Solotanz und folgender Gruppentanz unter Skating gewertet (zwei Tänze in der Summe oder einer)? Nicht in den PDFs.
4. **AJS:** Wird es gebraucht? Wenn ja, brauchen wir die „AJS calculation rules“ bzw. das Adjudicators Handbook. Die Rechnung steht in keinem gelieferten PDF; die API-Wiki-Beschreibung ist nur Zweitquelle.
5. **Vier Tänze über 60 Paare:** Rules E.8.1.1 (4 Tänze) oder Management § 3 (alle fünf ab Runde 1)? **Entschieden 2026-12-30 (Nutzer):** Vorgabe fünf, die Chairperson kann vier festlegen.
6. **Länder und Ersatz-WR:**
   - Gilt beim Open „jeder WR aus einem anderen Land“ (C.3.6) oder die WRL-Mindestzahl (z. B. 7 aus 5 Ländern)?
   - Soll ein WR-Ausfall während des Turniers wie F2 behandelt werden, aber nur durch die Chairperson?
7. **Redance:**
   - Wie viele Kreuze gelten ohne Redance (Open) außer bei 12 und 19–24 Paaren? Das Management-Dokument regelt nur diese beiden Fälle.
   - Wer tanzt sie (alle in Runde 1 Ausgeschiedenen)?
   - Wie werden die in der Redance Ausgeschiedenen gegen die übrigen Ausgeschiedenen platziert?
   - Richtest du Opens mit Redance aus?
8. **Disqualifikation und Ausfall bei WDSF:** Platzvergabe nach DQ und bei Abbruch im Finale steht in keinem PDF. Vorerst TSO-Mechanik (C 19.1, 6.7.4/6.7.5) als gekennzeichnete Annahme übernehmen? Entschieden ist seit 2026-12-30: Wer zum ersten Tanz die Fläche nicht betritt, gilt als nicht angetreten, ohne Platz.
9. **Weltrangliste:** Woher soll der WRL-Platz für die Freilose kommen (API `ranking` oder Eingabe von Hand)?
10. **Zertifizierung:** Soll das Programm bei der WDSF zertifiziert werden? Für Ranglistenturniere ist das Pflicht (Management § 4). Ohne Zertifikat darf es dort nicht eingesetzt werden.

## Methode, Grenzen

- **Gelesen:**
  - Rules: B.1, B.3 (mit Bildseite 20), C.2–C.4, D.4, E.1–E.10 vollständig; F.7, H.16; Verweise I, P, Q; X.1.8/1.9 und Y nur per Suche
  - Skating System vollständig; Final Example S. 18–20 nur als zerrissener Textauszug
  - Management, WRL-Regularien § 1–8 und § 9.1; Solo-Dokumente, Overview (Bild)
  - Synchro und Choreographic: Wertungsabschnitte; Championship Protocol Rule 1 und 4; Länderliste nur Kopf und Versionsliste
- **Volltextsuche** in den Rules nach redance, substitute, replace, injury, withdraw, disqualif, scrutin, certif, AJS, absolute, median, deviation, component: Fundstellen wie oben, sonst „nicht gefunden“.
- **Nicht gelesen:** Rules A, B.2, B.4–B.6, E.4.1–E.4.8 im Einzelnen, F (außer F.7), G, H (außer H.16), J–O, X, Z; WRL § 9.2–9.5 (Punktetabellen); Synchro/Choreographic außer Wertung.
- **Nicht geprüft:** Kein Build, kein Testlauf. Aussagen zum Kern beruhen auf den Headern und dem gelesenen Ausschnitt von `skating.cpp` (Regel 10/11).
- **Folgepflege:** `docs/regelwerk-quellen.md`, Abschnitt „WDSF Competition Rules“, beruht auf der Fassung 2026 und ist in folgenden Punkten überholt:
  - Wertungsrichter beim Open: jetzt WRL 2024 § 2.2
  - Redance: jetzt Management-Tabelle
  - Heattabelle: jetzt B.3.5
  - Judging Overview: jetzt gelesen
  Nicht geändert, weil außerhalb des Auftrags.

## Stand 2026-12-19 (R18)

- Stichrunde: weder Competition Rules 2027 noch The Skating System sehen eine vor; `verfahren.stichrunde` = `keine`, Gleichstand nach Regel 11 bleibt geteilt (vorher stand dort `kreuze` ohne Wirkung).
- Endrundengrenze als Daten: `runden.gleichstand` mit Rules E.8.1.2 (keine Erweiterung der Endrunde über 6, Chairperson entscheidet), `zwischenrundenHoechstens` ohne Grenze.
- Nicht gebaut: Rundentabelle 1.1–1.10, Redance, Freilose/gesetzte Paare (1.13). Für Redance fehlt in den Unterlagen, wer tanzt und wie die dort Ausgeschiedenen platziert werden. Bleibt in `nichtUmgesetzt`.

## Nachtrag 2026-12-20: Chairperson-Unterlagen

Ausgewertet am 2026-12-20, nur gelesen, kein Code und keine Regeldatei geändert. Die Dateien liegen nicht im Projekt.

**Quellen und Kürzel:**

| Kürzel | Dokument | Stand laut Dokument | Bemerkung |
|---|---|---|---|
| HB | Chairperson's Reference Handbook (32 S.) | Version 3.0, Januar 2023 (PDF 2023-04-01) | „Version 3.0“ ist die Fassung des **Handbuchs**, nicht die AJS-Fassung. Eine AJS-Versionsnummer steht nirgends |
| OP18 | Operating Policy „Duties and obligations of WDSF Chairpersons“ | Version 2.0, Juli 2018 | gilt als neuere der beiden Fassungen |
| OPalt | Operating Policy „Duties and obligations of WDSF Chairperson“ | ohne Version (PDF 2018-09) | ältere Gliederung 1–9; weicht in zwei Punkten von OP18 ab (siehe unten) |
| OV | Organizers' Obligations to WDSF Chairmen (Meisterschaften und Cups) | ohne Datum | Fristen für den Veranstalter |
| CR | Chairperson's Report & Check List (docx) | Version 2.0 | Formular; Feldliste siehe N5 |
| Ov26 | Overview WDSF Judging Systems (2026) | 2026 | gleiche Datei wie bisher als „Overview“ zitiert |
| – | Athletes Code of Conduct, Adjudicators' Code of Conduct, Code of Ethics, Statutes 2025 | – | nur durchsucht: kein Inhalt zu Platzierung, Auswertung oder Software. Einziger Bezug: WR dürfen vor Turnierende keine Zwischenergebnisse oder Wertungen anderer WR einsehen (Adjudicators' Code, S. 7) |

Seiten = gedruckte Seitenzahl. Rangfolge bei Widerspruch: Rules 2027 vor HB (2023) vor OP18/OPalt (2018). Die Rules 2027 enthalten das Wort „redance“ nicht. Das stützt die Angabe des Nutzers, dass es seit 2026 keine Redance mehr gibt. HB 1.14, 3.11, 3.12 und OP18 3.2 erwähnen die Redance noch; sie sind älter und daher kein Widerspruch.

### N1 Rückzug, Verletzung, Nichtantreten, Disqualifikation

| Fundstelle | Inhalt (eigene Worte) | Stand im Programm | Folge |
|---|---|---|---|
| HB 1.22 (S. 15 f.) | **Rückzug (retire):** Alle bis zur Meldung an die Chairperson erhaltenen Wertungen, Punkte und Plätze bleiben. Das Paar wird nach dem platziert, was es bis dahin hat. Bei Rückzug zwischen zwei Runden landet es auf dem letzten Platz der Runde, die es nicht mehr tanzt. Kein anderes Paar rückt in die nächste Runde nach. Ein Austreten „als wäre man nie angetreten“ gibt es nicht: Wer auf der Fläche stand, hat teilgenommen. Das Paar bleibt in der Software. Die Chairperson prüft, dass nach der Meldung niemand mehr gewertet hat | Nutzerentscheidung AJS: „letzter Platz der laufenden Runde“, nicht gebaut. Skating: TSO-Mechanik (`trageAusfallIn…`) | **Bestätigt** für den Rückzug vor oder zwischen Runden: letzter Platz der nicht mehr getanzten Runde. **Weicht ab** beim Rückzug mitten in einer Runde: Die Unterlage sagt nicht „zwangsweise Letzter“, sondern „Platz nach den bisherigen Wertungen“. In einer Vorrunde zählen die Kreuze der getanzten Tänze. Qualifiziert sich das Paar damit, rückt niemand nach, und es wird Letzter der nächsten Runde. Gilt für Skating und AJS gleich, die Unterlage unterscheidet nicht |
| HB 1.23 (S. 16) | Ein zurückgezogenes Paar darf auf eigenen Wunsch weitertanzen, aber nur in den ausgelosten Heats | Rückzug ist endgültig (Annahme) | Rückzug zurücknehmbar machen, solange die Runde läuft |
| HB 1.8 (S. 9) | **Tanz nicht beendet** (aus welchem Grund auch immer, auch Verletzung): Das Paar verlässt die Fläche. In Vorrunden wird es in diesem Tanz nicht gewertet, im Finale bekommt es in diesem Tanz den letzten Platz. Am nächsten Tanz darf es wieder teilnehmen. Revised Format: Solo- und folgender Gruppentanz ergeben **eine gemeinsame Wertung**. Wer das Solo abbricht, tanzt die zugehörige Gruppe nicht mit. Wer in der Gruppe abbricht, wird dort Letzter | TSO 6.7.4/6.7.5 | Bestätigt die bisherige Annahme. Neu: Abbruch betrifft nur den Tanz, nicht das Turnier |
| HB 1.9 (S. 9 f.) | Unterbrochenes Solo im Finale (Revised Format oder AJS): Bei grundlegender Unterbrechung wird das Paar im Tanz Letzter | AJS: kein Platz je Tanz, nur Punkte | **Wie „Letzter im Tanz“ unter AJS umzusetzen ist, steht nicht da** (niedrigster Wert? Tanzergebnis 0?) |
| HB 1.10 (S. 10) | Verletzung: Paar sofort von der Fläche; ist es verletzt und kommt nicht allein hinaus, Musik stoppen. Kein eigener Platzierungsfall, es gilt 1.8 | Ausfallart „Verletzung“ | keine Änderung |
| HB 1.11 (S. 10 f.) | **Mehrere Paare Letzter im Finale** sind zulässig, etwa nach Verletzung oder Disqualifikation. Die Chairperson setzt das gegen die Wertungsrichter durch. Weil die meisten Programme das nicht können, wird dann von Hand gerechnet | `schalter.dqPlatzEndrunde` = `letzter`; ob mehrere Paare im selben Tanz „Letzter“ werden können, ist nicht geprüft | Das Programm sollte das können, statt auf Papier auszuweichen. **Wie mehrere Letzte rechnerisch eingehen (z. B. bei 6 Paaren zwei Mal Platz 6 oder je 5,5), steht nicht da** |
| HB 1.15 (S. 12) | Verspätung in späteren Runden oder im Finale: Das Paar darf weitertanzen. Im Finale wird es in jedem verpassten Tanz Letzter. Die Chairperson prüft, dass niemand verpasste Tänze gewertet hat | – | Finale: verpasste Tänze als „Letzter“ erfassbar machen. Vorrunde: keine Kreuze im verpassten Tanz |
| HB 1.14 (S. 12) | Verspätung zur ersten Runde: grundsätzlich kein Start. Ausnahme nach Ermessen: Das Paar tanzt den ganzen letzten Tanz der ersten Runde | Anwesenheit | Nachträgliches Aufnehmen in eine laufende erste Runde (nur letzter Tanz) zulassen |
| HB 1.17, 1.19 (S. 13 f.) | Fläche vorzeitig verlassen: Wertungen des Tanzes gestrichen, im Finale Letzter im Tanz. Wiederholung → Verwarnung, dann DQ. Gleiches beim vorzeitigen Aufhören | – | wie 1.8 |
| HB 1.3 (S. 6) | Standard ohne Haltung (absichtlich): Letzter im Tanz | – | wie 1.8 |
| HB 1.2 (S. 6) | Partnertausch: Disqualifikation; im Finale Letzter im betroffenen Tanz | – | siehe Widerspruch bei 1.4 |
| HB 1.4 (S. 6 f.) | **Platzvergabe nach Disqualifikation:** Vor dem Finale rücken alle dahinter Platzierten einen Platz auf. In eine schon getanzte Runde rückt dadurch niemand nach. Nach dem Finale wird zuerst mit allen Wertungen gerechnet. Dann wird das Ergebnis des disqualifizierten Paares in jedem Tanz gestrichen, alle dahinter rücken je Tanz einen Platz auf, und die Summe wird nach Skating neu gebildet. Das gestrichene Ergebnis wird nicht veröffentlicht, aber für eine Berufung aufbewahrt | `dqPlatzEndrunde` = `letzter` (einziger erlaubter Wert); Vorrunde TSO C 19.1 „ohne Platz, Platz bleibt frei“; Nutzerentscheidung AJS: letzter Platz der Runde | **Widerspricht** dem gebauten Stand (Skating) und der Nutzerentscheidung (AJS): Bei der WDSF fällt das disqualifizierte Paar aus der Liste, die anderen rücken auf. Das Handbuch ist aber nicht einheitlich: 1.2 und 1.11 setzen das Paar im Finale auf den letzten Platz eines Tanzes. Nicht entschieden, Frage an den Nutzer (offene-punkte.md) |
| HB 1.24 (S. 16) | Nicht erschienene (no show) und entschuldigte Paare (excused) müssen mit dem Ergebnis gemeldet werden. Die WDSF ahndet wiederholtes unentschuldigtes Fehlen mit Ranglistenpunkten. Der Veranstalter gibt Absagen an den Scrutineer weiter | `Anwesenheit` | Bestätigt: Status „nicht erschienen“ und „entschuldigt“ getrennt führen und exportieren (API `Noshow`/`Excused`) |
| HB 3.2 (S. 22), 3.3, 3.4 (S. 22 f.) | Falsche Paare aufgerufen: Runde wird gestrichen und mit den richtigen Paaren wiederholt, Folgerunden sofort anhalten. Falsche Paare im Finale: Finale wiederholen; 7 statt 6 zuzulassen ist keine Lösung. Wurden falsche Listen ausgehängt und sind Paare abgereist, geht es mit den Anwesenden weiter, ohne Paare hinzuzufügen | – | Funktion „Runde wiederholen“: Wertungen verwerfen, Vermerk, Paarliste korrigieren |
| HB 1.7 (S. 8) | Wertungen verloren (z. B. Rechnerausfall): Runde bzw. Tanz wiederholen, alte Wertungen vollständig vernichten bzw. löschen, Paare informieren | Datensicherung | wie „Runde wiederholen“. Löschen der alten Wertungen mit Vermerk; Aufbewahrung widerspricht hier ausdrücklich |

**Ergebnis zu 1:**
- Mehrere betroffene Paare: Im Finale ausdrücklich zulässig (1.11). Die Rechnung dazu ist nicht beschrieben. In Vorrunden gilt sinngemäß, dass alle nach ihren bisherigen Wertungen platziert werden.
- Unterschied Skating/AJS: Die Unterlagen unterscheiden nicht. AJS-Besonderheiten fehlen außer 1.9.

### N2 AJS

| Fundstelle | Inhalt (eigene Worte) | Stand im Programm | Folge |
|---|---|---|---|
| HB 4.2 (S. 29) | Wertebereich offen von 1 bis 10, darf nicht eingeengt werden. Beispiele 9,75 und 9,5 deuten auf Viertelschritte, eine Schrittweite wird nicht genannt | `werte` 100–1000, Schritt 25 | bestätigt |
| HB 4.2 (S. 29) | **Toleranz fest je Turnierart und Runde:** World Open 1,5 in allen AJS-Runden (Halbfinale, Finale). Welt- und Kontinentalmeisterschaften, Cups und Grand Slam: 1,2 im Viertel- und Halbfinale, 1,0 im Finale. Werte außerhalb streicht das System automatisch | `ajs.geltung[].toleranz` je Form und Rundentyp; `festlegung: chairperson` für Super Grand Prix | **Umgesetzt:** Vorgabe wird beim Ansetzen vorbelegt, Abweichung bleibt wählbar und wird vermerkt. Bei Chairperson-Festlegung ist die fachliche Entscheidung noch offen. |
| HB 4.1 (S. 28) | Gestrichen wird nur, was außerhalb der Toleranz liegt; WR sollen möglichst alle innerhalb liegen. Gleiche Werte für mehrere Paare sind erlaubt | Fenster um den eigenen Median | Streichen bestätigt. **Worauf sich das Fenster bezieht (Median), wie gemittelt und gerundet wird: nicht gefunden** |
| HB 4.2 (S. 30) | **Ausfall eines WR während des Turniers:** Weil die Software sonst falsch rechnet, gibt die Chairperson für alle Paare in allen Tänzen den niedrigsten Wert „0“ von Hand ein. Der Scrutineer prüft, ob alle Werte richtig eingehen | AJS-A5: fehlende Wertung zählt nicht als 0; WR wird als ausgefallen markiert, gerechnet wird über die übrigen der Gruppe | **Widerspricht AJS-A5.** Nicht gleichwertig: `ajs.cpp` bildet den Median über alle Werte (`median2`, Z. 114). Eine 0 verschiebt den Median nach unten und damit das Fenster. Die Unterlage beschreibt eine Notlösung für fremde Software, keine Regel. Frage an den Nutzer. **Nachtrag 2026-12-29:** In der heutigen Schnittstelle der WDSF heißt 0 „not scored“ und wird vor der Rechnung weggelassen (Wiki, Scoring-methods). Beide Wege ergeben dort dasselbe |
| HB 2.2, 2.4 (S. 17–19) | Fehlender WR: Ersatz oder Verkleinerung des Wertungsgerichts. Bei AJS Verkleinerung auf eine AJS-taugliche Zahl (Beispiel 12 → 10), wie beim Skating durch Auslosung | `wertungsrichter` [8, 10, 12], `gruppenGleichGross` | bestätigt. Neu: „WR per Los streichen“ (bei AJS so viele, dass die Gruppen gleich groß bleiben) mit Vermerk |
| HB 4.1 (S. 29) | Im Viertel- und Halbfinale (Gruppen zu 6 Paaren) wird bei CP nur die „Presentation“ gewertet | Komponente CP | nur Hinweis auf dem WR-Zettel bzw. im Digi |
| HB 4.3 (S. 31) | Aufbauten: Einzel; Formation (anderer Name der Komponente 3); ShowDance (CP × 1,5). Vor dem Start prüfen: Aufbau, Solotänze, Netz, Timer, Geräte, Akkus, **Toleranz je Runde**. Während der Runde: Daten kommen an, WR im richtigen Heat, WR haben bestätigt. Nach jedem Heat bestätigt der Scrutineer den vollständigen Empfang, erst dann startet der nächste | Komponenten mit Gewicht als Daten | bestätigt den Datenansatz (Gewicht 1500 für CP bei ShowDance). Kontrollliste für die Digi-Wertung |
| HB 4.1 (S. 28) | Digi: Der Bestätigen-Knopf erscheint erst, wenn alle Paare bewertet sind. Bestätigt wird in den letzten 10 Sekunden bzw. direkt nach Musikende; Countdown der letzten 15 Sekunden | nur Entwurf (`digitale-wertung.md`) | in den Digi-Entwurf übernehmen |
| HB 4.2 (S. 30 f.) | Gerät defekt: Der WR wertet auf Papier dieselbe Komponente weiter, die Chairperson gibt ein oder überwacht die Eingabe. Netz defekt: Daten aus den Geräten auslesen, dann kein „kiss & cry“ | Papiererfassung gebaut | bestätigt die Papiererfassung als Rückfall |
| HB 4.2 (S. 30) | Heats: AJS ab Viertelfinale, höchstens 6 Paare je Heat, bei Gleichstand ausnahmsweise 7. Viertelfinale 4 Heats, Halbfinale 2 Heats | `ajsRundentypImTurnier`, `ajsVorgesehen` | **Umgesetzt:** 25–28 Paare werden bei passender Folgerunde als Viertelfinale und 13–14 als Halbfinale erkannt. |
| HB 4.2 (S. 30) | Musik: Viertelfinale 1:50, Halbfinale 1:45, Finalsolo 1:05, Finalgruppe 1:45. Beginn der Zeitmessung, wenn zwei Paare der Gruppe begonnen haben | – | nur Zeitplan |
| HB 4.2 (S. 29 f.) | Solotänze: für World Open und Meisterschaften jährlich durch die Sports Commission, für Grand Slam durch das Managing Committee | `finaleTanzfolge` | bestätigt „Tanzfolge als Daten je Jahr“ |
| HB 5.1 (S. 32) gegen Ov26 | Anhang „Stand 2023“: Grand Slam mit 3 Solotänzen und anderer Folge. Der Anhang verweist selbst auf die jeweils aktuelle Übersicht. Ov26: 2 Solotänze, Folge Gruppe, Solo mit kiss & cry, Gruppe, Solo ohne, Gruppe | AJS-A3: Gruppe, Solo, Gruppe, Solo, Gruppe | AJS-A3 entspricht Ov26; kein Widerspruch |
| – | **Nicht gefunden in allen gelieferten Unterlagen:** Median als Bezug, Mittelung, Rundung und Nachkommastellen, Gleichstand (geteilt oder Stichregel), Abzüge der Chairperson, Gruppierung der WR (TQ+PS / MM+CP), Zahl der WR je Turnierart (nur Beispiel 12 → 10), Versionsbezeichnung „AJS 3.0“ | AJS-A2, A4, A5, Gruppen, Rundung nach den Excel-Vorlagen | bleibt Annahme bzw. Excel-Vorlage; „AJS 3.0“ stammt nur aus der Angabe des Nutzers und den Excel-Tabellen |

### N3 Wertungssysteme und Turnierformen

| Fundstelle | Inhalt | Stand im Programm | Folge |
|---|---|---|---|
| Ov26; HB 5.1 (S. 32) | AJS: Grand Slam ab Viertelfinale (Final-Leg: Finalheats im Modus „DUEL“); Welt- und Kontinentalmeisterschaften Adult ab Viertelfinale; World- und Continental-Cup nach Ermessen des Sports Director; World Open und WDSF/PD Super Grand Prix ab Halbfinale. Revised Format (Skating mit Solotänzen): Welt-/Kontinentalmeisterschaft Youth/U21; andere Meisterschaften und Turniere auf Antrag. Classic (5 Gruppentänze, Skating): alle übrigen, alle Altersgruppen | `ajs.geltung`: nur „WDSF WM“ (VF–F) und „WDSF World Open“ (HF–F); Startgruppe Adult | fehlende Formen siehe unten |
| HB 4.2 (S. 29) | Toleranzen je Form (siehe N2) | – | in `geltung` je Eintrag aufnehmen |
| HB 3.8 (S. 24) | Die Kategorie eines Ranglistenturniers (z. B. International Open → Open) darf nur das Präsidium bzw. der Sports Director ändern, nicht die Chairperson. Alle Regeln der Kategorie gelten ausnahmslos | Turnierform frei wählbar | Hinweis beim Ändern der Turnierform nach Turnierbeginn |
| – | **Zahl der WR je Form: in diesen Unterlagen nicht gefunden.** Werte aus dem bisherigen Abgleich (Rules C.3, WRL 2024 § 2.2): World Open 10, Grand Slam 12; Meisterschaften, World Cups mind. 7; Kontinental-Cups, Subkontinental-M. mind. 5 | `WDSF WM` und `WDSF World Open` mit `wertungsrichterMin` 7 | Widerspruch in der Datei: AJS verlangt 8, 10 oder 12. Für AJS-Formen `wertungsrichterZulaessig` [8, 10, 12] bzw. [10] / [12] |

Fehlende Turnierformen für `regelwerk/wdsf-2027.json` (nur Vorschlag):

| Form | WR | AJS-Geltung | Toleranz QF / HF / F | Quelle |
|---|---|---|---|---|
| WDSF Grand Slam | 12 (WRL § 2.1) | VF, HF, F; Final-Leg Finale „DUEL“ | 1,2 / 1,2 / 1,0 | Ov26, HB 4.2 |
| WDSF Continental Championship | mind. 7 (C.3.1), für AJS 8/10/12 | VF, HF, F (Adult) | 1,2 / 1,2 / 1,0 | Ov26, HB 4.2 |
| WDSF/PD Super Grand Prix | nicht gefunden | HF, F | nicht genannt (Annahme 1,5 wie World Open?) | Ov26 |
| WDSF World Cup | mind. 7 | nach Ermessen des Sports Director: Schalter je Turnier | 1,2 / 1,2 / 1,0 | Ov26, HB 4.2 |
| WDSF Continental Cup | mind. 5 | wie World Cup | wie World Cup | Ov26, Rules C.3.2 |
| WDSF Subcontinental Championship | mind. 5 | Skating | – | Rules C.3.2 |
| bestehend „WDSF World Open“ | 10 | HF, F | – / 1,5 / 1,5 | HB 4.2 |
| bestehend „WDSF WM“ | 8/10/12 statt mind. 7 | VF, HF, F nur Adult; Youth/U21 Revised Format (Skating) | 1,2 / 1,2 / 1,0 | Ov26, HB 4.2 |

### N4 Rundenfolge und Ablauf

| Fundstelle | Inhalt | Stand im Programm | Folge |
|---|---|---|---|
| HB 3.11 (S. 25) | Zahl der Weiterkommenden nach dem Management-Dokument. **Bei Gleichstand am Schnitt kommen alle Gleichplatzierten weiter** | `zustaendig.schnittgrenze` = chairperson; AJS-A2: alle, beim Schnitt ins Finale optional „keines“ | bestätigt Rules E.8.1.2. Für AJS ist „keines“ nur beim Schnitt zum Finale als Chairperson-Wahl möglich |
| HB 1.13 (S. 11) | Mehr als 8 Paare im Finale gibt es nicht. Qualifizieren sich mehr als 8, kommen nur die besten 5 ins Finale | `endrundePaare` 6, `endrundeHoechstens` 8, Chairperson wählt 3–6 | ergänzt Rules E.8.1.2 (höchstens 6, sonst Chairperson). Kein Widerspruch zur Datei; die Regel „mehr als 8 → 5“ als Vorschlag in der Auswahl anbieten |
| HB 4.2 (S. 30) | AJS-Heats höchstens 6, bei Gleichstand ausnahmsweise 7 | – | siehe N2 (AJS-A8) |
| HB 3.13 (S. 26) | Wurden mindestens zwei Runden angekündigt und kommen sehr wenige Paare, soll die Chairperson trotzdem zwei Runden versuchen. Geht das nicht (z. B. unter 6 Paaren), ist eine Sichtungsrunde (general look) mit allen Tänzen, etwa 1:15 Musik und allen WR möglich | `runden.generalLook` false | Rules 2027 E.8.1.1 (bis 6 Paare nur Finale) sind jünger. Höchstens als Wahlmöglichkeit der Chairperson, keine Vorgabe |
| HB 1.18, 1.20 (S. 13 f.); OP18 vor Ort 6 (S. 2) | Gesetzte Paare: Festlegung durch die Chairperson am Vorabend gegen 20 Uhr. Kommen am Turniertag mehr Paare, gibt es nach Meldeschluss weitere Freilose. Veröffentlichte Freilose werden nicht zurückgenommen. Lehnt ein Paar ab, kann das nächstplatzierte nachrücken, solange die endgültige Liste nicht veröffentlicht ist. Der Veranstalter veröffentlicht nur mit Bestätigung der Chairperson | `sternchen.vorhanden` false, `nichtUmgesetzt` | bestätigt Management 1.13 (c5). Neu: Ablehnen und Nachrücken; Sperre gegen Rücknahme |
| HB 3.2 (S. 21) | Die Chairperson prüft: richtige Zahl Paare in der nächsten Runde, Gesetzte in ihrer Einstiegsrunde, keine Vertauschung qualifiziert/nicht qualifiziert | – | Prüfliste vor dem Aushang |
| OP18 Während 3.2 (S. 3); OPalt 8.2 (S. 3) | Gemischte Heats bei Ranglistenturnieren ab Heats mit 96 Paaren oder weniger (OP18) bzw. 48 oder weniger (OPalt); bei Meisterschaften ab der ersten Runde | „rotating“ ab 96 (Lesart c4) | Die beiden Policies widersprechen sich. OP18 und Rules C.2.8.2 (96) sind maßgeblich |
| HB 3.15 (S. 26 f.) | Geänderte Heateinteilung nach dem Aushang: ansagen, Zeit zum Nachsehen geben, Digi-Geräte neu anmelden, jeden Heat prüfen | – | Digi: Hinweis „Einteilung geändert, neu laden“ |
| HB 1.12 (S. 11); HB 4.2 (S. 30) | Paar im falschen Heat: Die WR werten es im richtigen Heat. Bei AJS können sie nicht zwischen Heats wechseln, sie merken sich den Wert und tragen ihn zu Beginn des richtigen Heats ein | – | Digi: Paar eines anderen Heats nachtragen können |
| HB 3.16 (S. 26 f.) | Ten Dance: Finale Standard vor Latein. Vorschlag zur Reihenfolge der Disziplinen je Runde (wenige Kleiderwechsel): 4 Runden L-S, S-L, L-S, S-L; 3 Runden S-L, L-S, S-L; 2 Runden L-S, S-L | Kombination Std vor Lat | Vorschlag je Runde als Daten, wenn Ten Dance gebraucht wird |
| HB 1.8 (S. 9) | Revised Format: Solo und folgender Gruppentanz = **eine gemeinsame Wertung** | Frage e3 offen | **Klärt e3 teilweise:** Unter Skating ist das ein „Tanz“ in der Summe, nicht zwei. Wie WR Solo und Gruppe zu einer Platzierung zusammenfassen, steht nicht da |
| OP18 vor Ort 1.13 (S. 3); OPalt 6.13 | Pausen zwischen Runden mindestens 20 bzw. 30 Minuten je nach Turnierart | `pausen.minuten` 20 | bestätigt; 30 Minuten (HF → Finale bei WM, Kontinental-M., Grand Slam laut Rules) stehen im Zeitplan (`pauseZwischen`), nicht als Datum |
| OV (S. 1) | Bei Meisterschaften und Cups soll der Tag nicht vor 9 Uhr beginnen; zwischen zwei Runden nicht mehr als 4 Stunden Pause | Regelprüfung im Zeitplan | umgesetzt als Hinweis |
| – | **Redance:** Rules 2027 ohne Redance; die älteren Unterlagen (HB 2023, OP 2018) kennen sie noch | `schalter.redance` false | **kein Widerspruch** zur Angabe des Nutzers |

### N5 Pflichten der Chairperson mit Softwarebezug

| Fundstelle | Inhalt | Stand im Programm | Folge |
|---|---|---|---|
| OP18 vor dem Turnier 1–4 (S. 1) | Mindestens 2 Wochen vorher: vorläufiger Zeitplan und Flächengröße. Mindestens 10 Tage vorher: Paarliste. Der Scrutineer prüft alle Meldungen gegen die WDSF-Datenbank (Personen und Paare gültig, Startberechtigung in Altersgruppe und Kategorie), am Turniertag noch einmal | keine API | Meldeprüfung gegen die WDSF-Datenbank als Teil der API-Anbindung (`schnittstelle-wdsf.md`) |
| OP18 vor dem Turnier 8 (S. 2) | Der Veranstalter nennt der Chairperson u. a. den Scrutineer und das verwendete Auswertungssystem sowie die WR-Liste je Turnier samt Änderungen | Offiziellenliste | Ausdruck „Offizielle je Turnier“ |
| OV (S. 1 f.) | Meisterschaften und Cups: Mindestens 15 Tage vorher liefert der Veranstalter Zeitplan, **Ablaufplan (management plan)**, Startliste, WR-Einsatzplan und Flächenplan als Entwurf. Eine Woche vorher stimmt die Chairperson zu oder schlägt Änderungen vor. Eine Woche vorher kommen die endgültigen Fassungen | Zeitplan, Startliste | Ausdrucke bzw. Exporte: Zeitplan, Rundenplan je Paarzahl, Startliste, WR-Einsatzplan, jeweils mit Stand „Entwurf / endgültig“ |
| OP18 vor Ort 1.3, 1.11, 1.12, 1.14 (S. 2 f.) | Die Chairperson prüft Bereitschaft von Scrutineers und Rechnerteam sowie alle Formulare, die Anzeige für Ergebnisse und Heats und die Trennung des Auswerteplatzes vom Publikum. Bei TV-Übertragung gehen die richtigen Runden- und Finalergebnisse an das WDSF-Kommunikationsteam bzw. das Fernsehteam | – | Export „Ergebnis der Runde“ für Anzeige und Fernsehen |
| OP18 Während 3.1, 3.4, 3.6, 3.7, 3.10, 3.11 (S. 3 f.) | Die Chairperson bestimmt Zahl der Heats und Paare je Heat, prüft die Wertungen und bestätigt die Zahl der Qualifizierten. Die Liste der Qualifizierten hängt nach Startnummer mit Heat aus, bevor die nächste Runde beginnt. In den Pausen prüft sie die Arbeit des Scrutineers. Nur Chairperson und Scrutineers sehen die Wertungen bis zur Übergabe am Turnierende | wie c4, c6 | bestätigt c6 (Freigabe der Qualifizierten durch die Chairperson, Zugriffsschutz) |
| HB 3.2 (S. 21 f.) | Vor Turnierende keine vorläufigen oder detaillierten Ergebnisse (z. B. Wertungen der ersten Runde) veröffentlichen. Falsch ausgehängte Auslosungen einsammeln und berichtigen | HTML-Export; AJS-A6 | bestätigt AJS-A6; HTML-Export mit Einzelwertungen erst nach Turnierende |
| HB 3.6 (S. 23 f.) | Falsche Zahl Kreuze: Liegt der Fehler am Rechner und gilt er für alle Paare gleich, wird ohne Korrektur weitergemacht. Auf Papier: Der WR wird belehrt; nach dem Einsammeln des Zettels bzw. Schließen der Eingabe wird nichts mehr geändert, auch nicht bei Wertung eines Paares, das gar nicht auf der Fläche war | F11 (Warnung) | **Klärt c2 Präambel:** Korrektur durch den WR nur vor dem Einsammeln. Danach bleibt der Zettel, wie er ist. Wertung eines nicht getanzten Paares bleibt stehen (anders als HB 1.15/1.22, wo die Chairperson verpasste Tänze prüft). **Nachtrag 2027-01-01 (WDSF-K1, Rückmeldung aus der Praxis):** Chairpersons lassen solche Kreuze auch nach der Abgabe umsetzen. Das Programm bietet es an („Kreuze umsetzen …“), nennt dabei diese Stelle und vermerkt, wer es angeordnet hat. In den Rules 2027 ist dazu nichts gefunden. Frage an die WDSF: Gilt HB 3.6 hier noch? |
| HB 3.10 (S. 25) | Unterbrechung (Stromausfall, Alarm): genau mit demselben Heat, Tanz und derselben Runde fortsetzen; im Bericht vermerken | Datensicherung | Programm muss den Stand „Heat/Tanz/Runde“ sicher wieder herstellen |
| HB 2.2, 2.3 (S. 17 f.) | WR-Ausfall: siehe N6 | F2 | siehe N6 |
| OP18 nachher 4.1–4.3 (S. 4) | Der Scrutineer lädt das Ergebnis auf die WDSF-Website und **schließt** das Turnier. Er druckt der Chairperson einen vollständigen Satz aller Wertungen aus. Bericht nach offiziellem Formular. Veranstalter und Scrutineer halten die Originalbögen 30 Tage bereit | Abschlussliste DTV | Abschluss je Fassung: API-Upload mit Abschluss („close“), Druck „alle Wertungen aller Runden“ für die Chairperson, Aufbewahrung 30 Tage |
| OPalt 9.1–9.3 (S. 3 f.) | Wertungen und Rechenblätter binnen 48 Stunden an den Sports Director, Bericht binnen 7 Tagen, Bögen 30 Tage | wie c9 | bestätigt c9 (Rules C.2.9) |
| CR | **Felder des Chairperson Report:** Kopf: Datum, Veranstalter (Name, Kontakt), Ort (Stadt, Halle), Name des Turniers, Art der Turniere (WDSF-Kategorie, Altersgruppe). Technik: Check-in (Verfahren, z. B. von Hand, Kartenleser, direkt an die Auswertung), **Auswertung und Rechner (Name des Systems, Geräte oder Papier, Probleme, nützliche Funktionen)**, Erste Hilfe, Licht, Umkleiden Paare, Umkleiden Offizielle, DJ und Ton, WR-Bereich, Anzeigetafeln für Heats und Ergebnisse, Platz der Scrutineers, **Zeitplan (Richtigkeit, Verzögerungen und Gründe, Beginn und Ende je Tag)**. Zusammenarbeit: erster Kontakt vorab, Zusammenarbeit vorher und währenddessen, Unterkunft, Abholung, Transport. Einhaltung: Verhaltenskodex WR (Hinweise in der WR-Besprechung, Verstöße und Maßnahmen), Pflichten des Veranstalters gegenüber WR und Chairperson, ID-Karten. **Vorfälle:** Kleiderordnung, Wettkampfregeln, ID-Karten, sonstige, jeweils mit Lösung und Grund. Weiteres. Datum und Unterschrift | Protokoll der Entscheidungen | Das Programm kann Kopf, Auswertungssystem, Zeitplan-Soll/Ist und die Vorfälle (DQ, Rückzug, Abbruch, WR-Ersatz, Verkleinerung des Wertungsgerichts, wiederholte Runden, Freilose) als Entwurf liefern. Alles Übrige füllt die Chairperson aus |
| HB 2.1 (S. 17); HB 3.5 (S. 23) | Disqualifikation eines WR und Probleme mit Startnummern sind im Bericht zu vermerken. Startnummern unleserlich: neue Nummern mit Check-in und Scrutineers | Startnummern änderbar | Vermerk ins Protokoll |

### N6 Klärung bisheriger Einträge

| Bisheriger Eintrag | Klärung durch |
|---|---|
| c6 „Ausfall eines WR während des Turniers (ohne Sanktion)“ – nicht gefunden | **HB 2.2, 2.3 (S. 17 f.):** Die Chairperson darf einen Ersatz vom Ort einsetzen, mit den übrigen WR weitermachen oder auf die nächstniedrigere ungerade Zahl verkleinern (Streichen eines WR per Los, mit Blick auf geringere Ranglistenpunkte bei weniger WR oder Ländern). Fällt der WR aus, bevor alle Heats eines Tanzes getanzt sind, werden **alle seine Wertungen gestrichen**. Ein Ersatz-WR muss eine aktive WDSF-Lizenz haben; die Chairperson prüft das bei jedem selbst veranlassten Wechsel (2.4). Vorher mit dem Scrutineer klären, ob die Software das kann. Folge: F2 erweitern um „Wertungen des Tanzes streichen“ und „WR per Los streichen“ |
| c8 „Platz nach Disqualifikation“ – nicht gefunden | HB 1.4 (Aufrücken, Paar ohne veröffentlichten Platz), aber 1.2/1.11 (Letzter im Finaltanz). Siehe N1 |
| c8 „Nichtantreten / Abbruch“ – nicht gefunden | HB 1.8, 1.15, 1.17, 1.22. Siehe N1 |
| c8 „Nichterschienen, Rückzug“ | HB 1.22–1.24. Siehe N1 |
| c11 / Frage e3 „Solo- und Gruppentanz unter Skating“ | HB 1.8: eine gemeinsame Wertung |
| c2 Präambel „Korrektur über die Chairperson“ | HB 3.6: nur bis zum Einsammeln |
| c3 / c5 Gesetzte Paare: Festlegung am Vorabend | HB 1.18, 1.20: bestätigt, ergänzt um Ablehnen und Nachrücken |
| c4 „rotating ab 96“ | OP18 3.2 (96) gegen OPalt 8.2 (48); Lesart unverändert, „rotating“ weiter nicht definiert |
| `wdsf-ajs-berechnung.md` AJS-A1 | **Umgesetzt:** HB 4.2 ist als `ajs.geltung[].toleranz` je Turnierform und Rundentyp hinterlegt; Abweichungen bleiben wählbar und werden vermerkt. Chairperson-Festlegung bleibt fachlich offen. |
| AJS-A5 | **Bewusste Abweichung:** HB 4.2 nennt 0-Ersatz für einen ausgefallenen WR; der Kern markiert den WR als ausgefallen und rechnet über die übrigen Wertungen, damit die 0 den Median nicht verschiebt. Hochgeladen wird 0, das zählt bei der WDSF als „nicht gewertet“ (2026-12-29). |
| AJS-A2 an der Grenze | **Umgesetzt:** alle Gleichplatzierten kommen weiter; nur beim Schnitt ins Finale ist „keines“ als Chairperson-Wahl möglich. |
| AJS-A8 | **Umgesetzt:** Rundentyp aus Paarzahl und Runde; die Gleichstands-Ausnahmen 25–28 (VF) und 13–14 (HF) werden berücksichtigt. |
| AJS 3.0 als Fassung | in keiner Unterlage belegt; nur Angabe des Nutzers |

### N7 Rundenfolge WDSF Open umgesetzt (2026-12-20)

- `regeln.runden.wdsfOpen` (Format: `regelwerk-format.md`), Kern `wdsfOpenRundenfolge`, `wdsfGesetztePaare`, `starterfeldErsteRunde`; Gesetzte (Freilose) fehlen in der ersten Runde und steigen in der zweiten ein, ihre Zahl wird vom ersten Ziel abgezogen (c5, Management 1.13). Über 192 Paaren bleibt es bei „noch nicht umgesetzt“ mit Kreuzvorgabe von Hand (1.11).
- Belegt sind nur Management 1.2 (12 Paare direkt ins Finale, erste Runde 6) und 1.4 (19–24 direkt ins Halbfinale 12). Die zuerst eingetragenen Zeilen 12 → 10/6 und 19–24 → 18/12/6 widersprachen dem und sind korrigiert. Alle übrigen Zeilen sind die Annahme aus c3 (Kreuze + Redance-Kreuze + Freilose laut Tabelle, Spannen oberer Wert); Frage e7 bleibt offen. (Seit 2026-12-24 belegt, siehe N8.)
- Nicht gebaut: Freilose nach der Weltrangliste zuteilen (Freilose kommen aus dem Import), Eingabe der Freilose in der Oberfläche; der Check-in zeigt sie nur an.
- `regelwerk/wdsf-2025.json` und `wdsf-2026.json` (am selben Tag eingetragen) stützen sich auf Dokumente, die in (b) nicht stehen; ihre Werte sind nicht belegt (Vermerk jeweils in `offen`). Die Fassung 2026 ist Wert für Wert die Fassung 2027.

### N8 Rundentabellen für alle WDSF-Formen und Ten Dance (2026-12-24)

Quelle: WDSF Competition Management, Datei `CompetitionManagement-2025V2a.xlsx` (Dateistand 2026-02-08), verlinkt auf https://www.worlddancesport.org/Rules, abgerufen am 2026-12-24. Das ist das in Rules E.8.1.2 genannte „Management for all WDSF Competitions“, das bisher fehlte (b2). Die Datei hat zwei Blätter ohne Redance.

- **Blatt „Any WDSF Competition“** → `regeln.runden.wdsfTabelle` (Fassungen 2026 und 2027, jeweils Revision 2): 7 bis 280 Paare mit der Höchstzahl der Freilose. Gilt im Programm für WM, KM, SubKM, Cups, World Open, Grand Slam, Super Grand Prix und alle weiteren WDSF-Formen im Paartanz.
- **Blatt „WDSF Open only“** → bestätigt `regeln.runden.wdsfOpen` Zeile für Zeile. Der direkte Weg bei 12 und bei 19–24 Paaren ist dort ausdrücklich erlaubt; bei Zielspannen (z. B. 22–24) steht der obere Wert. Frage e7 ist damit beantwortet.
- **Gleichstand** (Fußnote): Alle Gleichstehenden kommen weiter. Bei Meisterschaften und Cups steigt die Kreuzzahl der nächsten Runde so weit, dass mindestens die Hälfte weiterkommt (nicht beim Schnitt ins Finale). Bei Ranglistenturnieren bleibt sie. Die Tabelle nennt nur „Championships“; die Cups sind aus Rules E.8.1.2 ergänzt.
- **Ten Dance** (Turnierart „Kombination“, zehn Tänze): keine eigene Tabelle in der Quelle. Rules E.8.1.1 erlaubt höchstens erste Runde, Viertelfinale, Halbfinale, Finale. Bis 32 Paare passt die allgemeine Tabelle. Darüber leitet das Programm ab: erste Runde → 24 → 12 → 6. Das gilt, sobald AJS für irgendeine Runde des Turniers vorgesehen oder gewählt ist, auch wenn die erste Runde mit Kreuzen gewertet wird (Entscheidung des Nutzers 2026-12-30 zu „using AJS“, E.8.1.2). Nur ganz ohne AJS kommt aus der ersten Runde mindestens die Hälfte weiter, gekürzt wird dann beim Schnitt ins Halbfinale. Die Kürzung auf diese Zielgrößen ist nicht von der WDSF bestätigt.
- **Solo, Formation, Duo:** unverändert ohne Tabelle.
- **Fassung 2025** bleibt unverändert: Die Tabelle trägt den Dateistand Februar 2026, und die 2025er Werte hängen an einem nachgerechneten Turnier.
- Nicht gebaut: Freilose nach der Weltrangliste. Vier statt fünf Tänze (E.8.1.1) gibt es seit 2026-12-29 als Vorschlag, die Chairperson entscheidet, nur bei Turnieren mit genau fünf Tänzen; wie die Regel auf Ten Dance anzuwenden wäre, sagt die Quelle nicht.

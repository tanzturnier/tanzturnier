# Abgleich mit der TSO 2027 (gültig ab 01.01.2027)

**Zuerst lesen:** (a) und (b) zeigen den Stand vom 2026-12-19, vor der Umsetzung. Was dort „fehlt“ oder „weicht ab“, ist zum großen Teil umgesetzt; es gelten (d2) und (d3).

- Quelle: PDF „Turnier- und Sportordnung des DTV (TSO)“, Titelseite „Stand: Dezember 2026, Gültig ab: 01.01.2027“, 357 Seiten, vom Nutzer geliefert. Das PDF liegt nicht im Projekt.
- Seitenangaben = gedruckte Seitenzahl („TSO n“), Abschnittsnummern wie im PDF.
- Inhalte stehen hier in eigenen Worten. Wörtlich übernommen sind nur Zahlen und Tabellenwerte.
- Vergleichsbasis ist das, was das Programm heute annimmt: `docs/regelwerk-quellen.md` (Online-TSO „2026“), `docs/abnahme-kleines-turnier.md`, `docs/pruefung-regelkern.md`, `src/kern/*.h`, `regelwerk/*.json`.
- Ein Hinweis zur Formulierung: „weicht von der 2026-Lesart ab“ heißt, dass das PDF anders lautet als das, was im Projekt dokumentiert oder umgesetzt ist. Ob der DTV die Regel geändert hat oder ob die frühere Lesart falsch war, lässt sich hier nicht belegen.

## (a) Kurzfassung

- **Geprüft:** 95 Regeln bzw. Regelgruppen (Tabelle b, eine weitere Zeile ist nur ein Verweis). Zeilen mit zwei Befunden zählen unter dem ersten. Davon:
  - stimmt: 64 (einige davon nur als Fundstelle anzupassen)
  - weicht ab: 7
  - fehlt: 17
  - unklar: 6
  - teilweise: 1
- **Für ein kleines offenes Turnier (OT, bis 48 Paare) ist die Rechnung unverändert richtig.**
  - Gleich geblieben: Kreuzvorgabe bis 48 Paare, Hälfte-Regel, Endrunden-Sonderfälle, General Look, Skating Regeln 5–11, Ausfall, Lift, Disqualifikation.
  - Die Skating-Beispiele A–E im PDF stimmen mit `tests/tst_skating.cpp` überein (Stichprobe).
- **Wichtigste Abweichungen und Lücken**
  1. **C 16.1.1/16.1.2 + Glossar:** DTV-Turniere dürfen nur mit einem vom DTV zertifizierten Turnierprotokollprogramm laufen; die Zertifizierung erteilt die DTV-Geschäftsstelle. Technische Anforderungen stehen nicht in der TSO.
     - Ohne Zertifikat ist das Programm für DTV-Turniere nicht zulässig. Das ist eine organisatorische Frage, aber die wichtigste.
  2. **F I 10.2.2/10.2.3:** Verwarnungen und Disqualifikationen wegen Schrittbegrenzung sind ausdrücklich „in der Turnierprotokoll-Software“ einzutragen: je Runde genau ein Vermerk. Das Modell kennt das nicht; die ESV-Datei schreibt `vd` nur als 0 oder 3.
  3. **F I 6.6 + C 16.3.4 (+ C 12.4.1):** Mittanzende Sieger und Aufsteiger müssen im Programm als solche vermerkt und so an die ESV übermittelt werden. Heute ist das nur „Nachmeldung“ (ESV `meldungsTyp` 3/4 fehlt).
  4. **D 5.5.6 + F I 7.2.4:** Aufstiege durch Beschluss (z. B. Endrunde einer LM) werden über eine Erfassungsmaske im Turnierprotokollprogramm eingetragen. Diese Maske fehlt; die ESV-Datei schreibt `aufstieg` immer als 0.
  5. **C 16.2.2:** Der Aushang der Ausgeschiedenen nach jeder Runde und das Endergebnis müssen außer dem Platz die **Zahl der geschlagenen Teilnehmenden** (unter Berücksichtigung von Disqualifikationen) enthalten. Das fehlt in den Listen.
  6. **F I 6.5.4.6 + 6.5.1.1:** Ab 60 Paaren weicht die Kreuzvorgabetabelle ab, und die vierte Zwischenrunde ist schon ab 80 Paaren Pflicht (2026-Lesart: ab 97). `kTabelle` in `src/kern/rundenablauf.cpp` muss geändert werden; kleine Turniere betrifft das nicht.
  7. **F I 7.1.6:** Die Aufstiegspunkte werden anders gerechnet.
     - Jedes angetretene Paar erhält einen Punkt.
     - Bei DM, DC, WDSF-Turnieren mit DTV-Rangliste, RLT, LM und RM gibt es zwei Punkte je geschlagenem Paar, höchstens 40.
     - Bei allen anderen Turnieren einen Punkt je geschlagenem Paar, höchstens 20.
     - Anhang 5 hat für Kinder bis Jugend neue Werte und neue Spalten.
     - Nach E 8.3.1 ermittelt **ausschließlich die ESV** die Aufstiege. Das bestätigt die Nutzerentscheidung „keine eigene Aufstiegsberechnung“. Der optionale Kern (`min(geschlagen, 20)`) ist damit aber veraltet.
  8. **C 19.1:** Neu im Text (gegenüber der 2026-Lesart): Der durch die Disqualifikation frei gewordene Platz bleibt unbesetzt. Das stützt Annahme F4 („kein Aufrücken“) und macht Fund A1 (leerer 1. Platz) TSO-konform. Seit 2026-12-30 gilt das auch in Vor- und Zwischenrunden: Der Platz nach Kreuzen bleibt frei, die Paare dahinter behalten ihren.
  9. **Viele Fundstellen sind umnummeriert**, zum Beispiel Stichrunde 6.5.5 → 6.5.6, Turnierbericht C 16.2 → C 16.3.2, Wertungszettel C 16.3.1 → C 16.6.1. Die Fundstellen erscheinen im Programm sichtbar (Abschlussliste, Schnittbegründungen, Turnierbericht). Siehe Tabelle (b2).
- **Widerspruch zu Nutzerentscheidungen:** Nur **F2** widerspricht teilweise: „Ersatz-WR ab der nächsten Runde“ verstößt gegen D 8.2 (kein Austausch während des Turniers); D 6.2 zählt den Einsatz von Ersatz-WR zu den Kompetenzen der Chairperson. Zwei weitere Entscheidungen weichen leicht ab:
  - F7a: Nach Anhang 2 Regel 11 entscheidet der Veranstalter, nicht der Turnierleiter.
  - `kPauseMinuten`: 6.5.1.4 gilt nur für vom DTV vergebene Turniere.
  - Alles Übrige ist mit der TSO 2027 vereinbar (Abschnitt c).

## (b) Regel für Regel

Spalten: Fundstelle (Seite) | Was die Regel verlangt | Was das Programm heute tut | Befund | Nötige Änderung

### Glossar und Teil C (Turnierdurchführung)

| Fundstelle | Regel | Programm heute | Befund | Änderung |
|---|---|---|---|---|
| Glossar „Turnierprotokollprogramm“ (S. 11), C 16.1.1, 16.1.2 (S. 21) | Nur ein vom DTV zertifiziertes Programm ist zulässig, lokal oder in der Cloud. Die Zertifizierung erteilt die DTV-Geschäftsstelle. | Keine Zertifizierung. | fehlt | Organisatorisch klären (offene Frage 1). |
| Glossar „Turnier“ (S. 11) | Ein Turnier beginnt mit dem ersten Tanz der ersten Runde und endet mit der Siegerehrung. | Kein eigener Begriff. Relevant für D 2.2 und D 8.2 („während des Turniers“). | unklar | Turnierbeginn = Start der ersten Runde im Ablauf festhalten. |
| Glossar „Kreuze“ (S. 10) | Kreuzevergabe in Vor- und Zwischenrunden ab mehr als 6 Teilnehmenden | `schlageRundenfolgeVor`: bis 6 Paare General Look ohne Kreuze | stimmt | – |
| Glossar „Rundenauslosung – Heats“ (S. 10) | Bei großen Feldern Heats für alle Tänze vorab nach Startnummern, papierhaft oder elektronisch bekanntgegeben | `auslosung.*`: je Tanz neu oder, vom Turnierleiter gewählt, für alle Tänze gleich | stimmt | – |
| C 12.3.1 (S. 20) | Meldeschluss Std/Lat/Kombi/Einzeltanz: Dienstag vor dem ersten Veranstaltungstag, 23:59 Uhr | Meldungen kommen aus der ESV bzw. werden erfasst; keine Fristprüfung | fehlt (gering) | Optional: Hinweis bei Meldung nach Meldeschluss |
| C 12.4.1–12.4.4 (S. 20) | Nach Meldeschluss nur zulässig: mittanzende Sieger und Aufsteiger, Doppelstarter bei Meisterschaften; Nachmeldungen mit Zustimmung des Ausrichters (DM/RL mit DTV-Sportwart, LM mit LTV-Sportwart, sonst bis 36 h vor dem ersten Turniertag) | `Meldestatus` Regulär/Nachgemeldet; Nachmeldung beim Check-in | teilweise | Meldeart „Sieger“ und „Aufsteiger“ ergänzen (siehe F I 6.6) |
| C 12.5 (S. 20) | Unentschuldigtes Fehlen nach Startmeldung ist ein Verstoß; die Entschuldigung ist nachzuweisen | Check-in entschuldigt/unentschuldigt, Zählung im Turnierbericht | stimmt | – |
| C 12.6 (S. 20) | Endgültige Startlisten frühestens 24 h vor dem ersten Veranstaltungstag; bei späteren Nachmeldungen pflegt der Veranstalter die Startliste im Turnierprotokollprogramm | Nachmeldung im Programm möglich | stimmt | – |
| C 12.7 (S. 20) | Verdachtsmeldung frühestens 10 Tage vorher | nicht abgebildet (ESV-Sache) | stimmt (nicht Programmaufgabe) | – |
| C 14.1, 14.2 (S. 21) | Höchstes Startgeld für „Unter 8“, Kinder, Junioren, Jugend: 15 € je Turnier, 30 € je Turniertag; Ranglistenturniere Junioren/Jugend 20 €, WDSF-Turniere 60 € | `startgeldgrenze` in `kern/startgeld.*`, Hinweis beim Turnier, beim Zuweisen und in der Veranstaltungsprüfung | stimmt | – (Nachmeldezuschlag nicht mitgezählt, Annahme) |
| C 15.1 (S. 21) | Turnierprogramm: Veranstalter/Ausrichter, TL/BS/WR mit Verein, Wettbewerbsart/Startgruppe/-klasse/Turnierart, Teilnehmende mit Verein | Startliste/Turnierprogramm (Abnahme Z. 10) | stimmt | – |
| C 16.2.1 (S. 21) | Qualifizierte unverzüglich schriftlich bekanntgeben | `tst_druck::qualifizierteUndAusgeschiedene`; `abschluss.h` zitiert „C 17.3“ | stimmt | Fundstelle → C 16.2.1 |
| C 16.2.2 (S. 22) | Ergebnis der Ausgeschiedenen nach jeder Runde bzw. Endergebnis schriftlich, **mindestens Platz und Zahl der geschlagenen Teilnehmenden unter Berücksichtigung von Disqualifikationen** | Aushang mit Platzbereich, ohne Zahl der Geschlagenen; `abschluss.h` zitiert „C 16.1“ | fehlt (Zahl der Geschlagenen) | Spalte „geschlagen“ in Aushang und Ergebnisliste, DQ nicht mitgezählt; Fundstelle → C 16.2.2 |
| C 16.3.1 (S. 22) | Recht auf Einsicht in die Wertungstabelle nach Turnierende | Wertungstabellen (Abnahme Z. 41) | stimmt | – |
| C 16.3.2 (S. 22) | Turnierbericht: alle besonderen Vorkommnisse, Verstöße, Entscheidungen von TL/Chairperson mit Begründung | `unterlagen.cpp`, `abschluss.h` zitiert „C 16.2“ | stimmt | Fundstelle → C 16.3.2 |
| C 16.3.3 (S. 22) | Im Turnierbericht stehen TL, BS, ggf. Chairperson und die WR | Zeile „Chairperson“ in „Allgemeine Angaben“ des Turnierberichts (`druck/unterlagen.cpp`, wenn benannt), neben Turnierleiter, Beisitzer und Wertungsgericht; Entscheidungen der Chairperson (Ersatz-WR) als Vermerk „Chairperson“ im Abschnitt „Entscheidungen und Vermerke“; Test `tst_druck` (Chairperson, Sonderstart im Bericht) | stimmt | – |
| C 16.3.4 (S. 22) | Mittanzende Sieger und Aufsteiger beim Übermitteln als solche vermerken | ESV `meldungsTyp` nur 1/2 (`esv/zuordnung.h`) | fehlt | Meldeart Sieger/Aufsteiger im Modell, Anzeige, ESV-Typ 3/4 |
| C 16.4 (S. 22) | Zwischenergebnisse (Qualifizierte und Plätze der Ausgeschiedenen bzw. alle tatsächlich Teilnehmenden) kann man sofort in der ESV bereitstellen; neue ersetzen alte | ESV-Datei als Endergebnis; Versand ausgenommen | stimmt (optional) | – |
| C 16.5.1, 16.5.3 (S. 22) | Endergebnis = Plätze aller Starter, sämtliche Wertungen, Wertungstabellen **und Turnierbericht**; muss binnen 12 h nach Ende des letzten Turniertages in der ESV sein | ESV-Datei mit `vorkommnisse`; Versand ausgenommen; Abnahme nennt „C 16.3.1“ | stimmt (Datei) | Fundstelle → C 16.5.3; Turnierbericht-Text vollständig in `vorkommnisse` prüfen |
| C 16.6.1, 16.6.2 (S. 22 f.) | Wertungszettel binnen drei Tagen einsenden **oder als Scan in der ESV bereitstellen**; entfällt bei digitalen Wertungsgeräten in einem dafür zertifizierten Programm mit ESV-Übertragung | Abschlusspunkt „Einsendung binnen 3 Tagen“ (`abschluss.h`, zitiert „C 16.3.1“) | stimmt | Fundstelle → C 16.6.1; Scan als Alternative nennen; Wegfall nur bei zertifizierter digitaler Wertung |
| C 16.7.1 / D 7.1 (S. 23, 27) | TL, BS, Chairperson bestätigen das Endergebnis binnen 24 h in der ESV | ausgenommen (ESV) | stimmt (nicht Programmaufgabe) | – |
| C 17.1 (S. 23) | Beginn nur vorverlegen, wenn alle startbereit sind | Hinweis (Abnahme Z. 11) | stimmt | – |
| C 17.2 (S. 23) | Kinder/Junioren/Jugend: alle Runden ohne Unterbrechung in einer Veranstaltung | nicht abgebildet | fehlt (gering) | Optional: Hinweis im Zeitplan |
| C 19.1 (S. 23) | DQ nach einer Runde: ohne Platz, Status D, ans Ende der zuletzt getanzten Runde, in der Ergebnisermittlung wie nicht teilgenommen; Paare davor erhalten für dieses Paar keine Aufstiegspunkte; **der frei gewordene Platz bleibt unbesetzt** | `setzeGesamtergebnis` mit F4: kein Aufrücken, Lücke möglich (Fund A1), in jeder Runde | stimmt (Lücke ist jetzt ausdrücklich TSO-konform) | Kommentar in `gesamtergebnis.h` und A1 in `pruefung-regelkern.md` mit Verweis auf C 19.1 letzter Satz schließen |
| C 19.2 (S. 23) | DQ im Turnierbericht mit Begründung | `Ausfall::begruendung` Pflicht | stimmt | – |

### Teil D (Turnierleitung, Wertungsgericht)

| Fundstelle | Regel | Programm heute | Befund | Änderung |
|---|---|---|---|---|
| D 2.1 (S. 25) | Sonstige Turniere: ein TL, ein BS, ggf. Protokollführer | Pflicht TL, Hinweis ohne BS | stimmt | – |
| D 2.2 (S. 25) | TL und BS während des Turniers einer Startklasse nicht auswechseln | keine Sperre (Abnahme Z. 13 „offen“) | fehlt | Rückfrage und Vermerk beim Ändern nach Turnierbeginn |
| D 2.3, 2.4, 6.1–6.3 (S. 25, 27) | Chairperson (vom DTV oder LTV eingesetzt) ist weisungsbefugt. Zusätzlich darf sie Turnierkombinationen genehmigen, **Ersatz-WR einsetzen**, TL und Moderator trennen und die Tanzreihenfolge ändern. Ihre Entscheidungen kommen in den Bericht. | Chairperson im Modell | unklar | Ersatz-WR während des Turniers mit Vermerk, wer entschieden hat (siehe F2) |
| D 4.4 (S. 26) | Fehlen bei Turnierbeginn BS oder WR, setzt der TL einen Ersatz ein (vorrangig Lizenzinhaber); 8.2–8.3.5 und 9 gelten auch für Ersatz-WR | Ersatz-WR je Turnier/Runde (`effektiveWertungsrichter`) | stimmt | – |
| D 4.5.1–4.5.4 (S. 26) | TL entscheidet über Zwischenrunden, Paarzahl und Gruppeneinteilung und gibt die Qualifizierten schriftlich bekannt | `qualifikation.*` (Schnitte bewertet, TL wählt) | stimmt | – |
| D 4.6, 5.7 (S. 26 f.) | TL und BS dürfen WR nicht zur Änderung der Wertung auffordern | F11: Warnung, Wertung wie abgegeben | stimmt | Warntext darf nicht zur Korrektur durch den WR auffordern (prüfen) |
| D 5.5.5 (S. 27) | BS beaufsichtigt Eintragung und Platzermittlung im Turnierprotokollprogramm | Eingabe + Auswertung | stimmt | – |
| D 5.5.6 (S. 27) | Aufstiege durch Beschluss werden über eine **Erfassungsmaske im Turnierprotokollprogramm** eingetragen | fehlt; ESV `aufstieg` = 0 | fehlt | Maske „Aufstieg durch Beschluss“ je Paar; ESV `aufstieg` = 2 |
| D 5.6 (S. 27) | BS ist nicht verantwortlich für die Kreuzzahl je Tanz und die Plätze im Finale | Warnung, keine Sperre | stimmt | – |
| D 7.2 (S. 27) | Bei papierhafter Durchführung bestätigen TL/BS/Chairperson die Unterlagen mit Unterschrift | Abschlussliste + Unterschriftslinien | stimmt | Seit 2026-12-20 nur bei Einstellung „Papierhafte Durchführung“ am Turnierende (Vorgabe aus): dann offener Punkt „Unterschriften“ und Unterschriftslinien auf Turnierbericht/Unterlagen. Im Normalfall Upload in die ESV mit digitaler Signatur von TL und BS: kein offener Punkt, nur Hinweiszeile, im Druck Namen mit Vermerk „Signatur digital in der ESV“ |
| D 8.1.1 (S. 27 f.) | 9 WR: DM S-Klassen, DM U21 A/S, DM Kinder/Jun I+II/Jugend, Deutschland-Cups (8.1.1.5) | JSON DM 9, DC 9 | stimmt | – |
| D 8.1.2 (S. 28) | 7 WR: RLT Std/Lat; DM Solo/Synchro Duo | JSON RLT 7 | stimmt | – |
| D 8.1.3.2–8.1.3.4 (S. 28) | 7 oder 5 WR: GM, RM, LM | JSON min 5/soll 7; Doku zitiert „8.1.3.3 bis 8.1.3.5“ | stimmt | Fundstellen → 8.1.3.2–8.1.3.4 |
| D 8.1.4 (S. 28) | 5 WR: IT (mind. 2 ausländische), **OT**, Einladungsturniere mit internationaler Beteiligung | JSON OT min 3/soll 5, IT 5, mind. 2 ausländische als Hinweis (seit 2026-12-31); „Einladung mit int. Beteiligung“ fehlt als Form | stimmt / fehlt (Form) | Turnierform „Einladungsturnier mit internationaler Beteiligung“ (5 WR, II. Ordnung) ergänzen |
| D 8.1.5 (S. 28) | 5 oder 3 WR: Einzeltanzwettbewerbe, Einladungsturniere | JSON ET/EL min 3/soll 5 | stimmt | – |
| D 8.1.7, 8.1.8 (S. 28) | Gleicher Tag: alle WR werten (höhere Zahl zählt); andere ungerade Zahl für 8.1.3–8.1.5 nur mit Genehmigung von LTV-Sportwart oder Chairperson | `pruefeWertungsrichterzahl` (Sperre bis zur Genehmigung, `abweichungGenehmigt`, `genehmigteZahl`; bei 8.1.1 und 8.1.2 ganz), mehr: Hinweis | stimmt | – |
| D 8.1.9 | Formation und Solo-Formation: 10, 8 oder 6 WR, andere gerade Zahl nur mit Genehmigung (`wettbewerbsarten/formation.md`) | `pruefeWertungsrichterzahl` | stimmt | – |
| D 8.2 (S. 28) | Bei mehreren Turnieren dürfen WR getauscht werden, **nicht während des Turniers** | WR-Ausfall-Dialog, Ersatz und Tausch ab nächster Runde möglich, mit Hinweis auf D 8.2 (F2) | weicht ab | siehe Abschnitt c, F2 |
| D 8.3.3 (S. 29) | Ab 5 WR genau einmal zwei WR eines Vereins, wenn kein Starter des Vereins dabei ist | `pruefeWertungsgericht` | stimmt | – |
| D 11.8 (S. 30) | Verwarnung eines WR im Turnierbericht | Bericht (Abnahme Z. 44) | stimmt | – |
| D 11.10 (S. 30) | Eingesetzte WR tanzen am selben Tag nicht | Prüfhinweis | stimmt | – |
| D 12.1–12.8 (S. 31) | Wertungszettel: Turnierdaten; Kreuzsumme je Paar; in Vor-/Zwischenrunden „0“ bei fehlendem Kreuz; Endrundenplätze; Name und Unterschrift des WR; Änderungen abzeichnen | `tst_druck::wrZettelKreuzrunde/Endrunde` | unklar | Druckbild prüfen: Summenfeld je Paar, Hinweis „0“, Name und Unterschrift |

### Teil E (Aktive)

| Fundstelle | Regel | Programm heute | Befund | Änderung |
|---|---|---|---|---|
| E 8.2.6 (S. 36) | Ermittelt das Turnierprotokollprogramm Plätze falsch, gilt die mit dem Endergebnis übermittelte Wertung | – | stimmt (Hinweis auf Haftung: Fehler im Programm werden wirksam) | – |
| E 8.3.1–8.3.3 (S. 36) | Aufstiegsplätze und -punkte ermittelt **ausschließlich die ESV**; nur für Turniere bis 31.12.2026 gelten die vom Programm übermittelten Punkte | Nutzerentscheidung „keine eigene Aufstiegsberechnung“; optionaler Kern bleibt | stimmt | ESV-Felder `punkte`/`platzierungen` ab 2027: offene Frage 4 |
| E 9.1 (S. 37) | Startlisten und Ergebnisse (Name, Verein) werden veröffentlicht, aber nicht an unberechtigte Dritte weitergegeben | HTML-Export (Datenschutz-Test) | stimmt | – |

### F Teil I (Einzel Paartanz)

| Fundstelle | Regel | Programm heute | Befund | Änderung |
|---|---|---|---|---|
| F I Eingang (S. 38) | Paar = männlicher Partner + weibliche Partnerin; „Divers“ wählt bei der ID-Karte | Modell Partner/Partnerin | stimmt | – |
| Anhang 8 „Equality-Tanzpaare“ (S. 354 f., Pilot bis 31.12.2027) | DVET-Paare (zwei Frauen oder zwei Männer, beide ab 18) dürfen bei OT und RLT in Hgr bis Sen V und in den Senioren-Serien starten. Sie bekommen **keine Punkte und Platzierungen** (wie mittanzende ausländische Paare). Rollen frei wählbar. Konkrete ESV-Umsetzung noch offen. | nicht geprüft, ob das Modell zwei gleiche Rollen zulässt und „ohne Punkte“ kennzeichnen kann | unklar | Prüfen; ggf. Kennzeichen „startet außer Wertung für Aufstieg“ (wie Grenzverkehr/Ausland) |
| F I 1.1–1.7 (S. 38 f.) | Startgruppen und Altersgrenzen (Tabelle) | JSON-Startgruppen; Grenzen wie `regelwerk-quellen.md` | stimmt (Werte gleich) | – |
| F I 2.1 (S. 39 f.) | Startklassen je Startgruppe; E-Klasse Sen IV/V nur eine Turnierart-Spalte | `startklassenJeGruppe` (Sen V Latein nicht abgebildet, bekannt) | stimmt | seit 2026-12-29 je Turnierart (Sen IV E, Sen V nur Standard), dazu „Kinder“ (1.7) und A/S |
| F I 2.6 (S. 40) | Sen IV D–S Latein nur zusammen mit Sen III Latein gleicher Klasse anmeldbar; Sen V D–A Standard nur zusammen mit Sen IV Standard | nicht abgebildet; in der 2026-Doku nicht erwähnt | fehlt (gering) | Optional: Hinweis beim Anlegen |
| F I 3.2 (S. 41) | Tänze je Klasse: D Std ohne WW, D Lat ohne PD, E ein Tanz | `taenzeJeKlasse`; E über `anzahl: 1` (TSO 2026 Revision 2, TSO 2027 Revision 6) | stimmt seit 2026-12-27; vorher falsch: Für E galten alle Tänze der Turnierart, hier irrtümlich als „stimmt“ eingetragen | Am PDF geprüft (S. 41: „ein Tanz aus LW, TG, WW, SF, QS, SB, CC, RB, PD, JV“, ebenso 4.9.2 S. 49). Wer den Tanz auswählt, sagt die TSO nicht: Das Programm belegt keinen vor. Test `tst_eklasse` |
| F I 3.3 (S. 41) | Tanzreihenfolge verbindlich; Ausnahme nur mit DTV-Sportwart oder Chairperson | nicht geprüft, ob die Reihenfolge änderbar ist | unklar | Bei abweichender Reihenfolge Hinweis + Vermerk |
| F I 3.4 (S. 41) | Kombination: alle zehn Tänze; Reihenfolge Std/Lat nicht genannt | Annahme Std vor Lat | stimmt (Annahme bleibt) | – |
| F I 3.6, 6.7.2 (S. 41, 58) | Lifts unzulässig. WR gibt „L“; im Finale zählt „L“ wie „6“ bzw. die schlechteste Wertung; erkennt die Majorität einen Lift, muss der TL disqualifizieren. Ahndung sonst nach Bestimmungen der SK. | „L“ rechnet nur in der Endrunde (F6). Am Digi in jeder Runde (seit 2026-12-28), die Turnierleitung sieht die Mehrheit | stimmt | Vom Papier in Kreuzrunden kein „L“ erfassbar; siehe c, F6 |
| F I 4.2–4.15 (S. 42–51) | Turnierrang: DM, DC, RLT, GM, LM, OT, IT, WDSF in D: I. Ordnung; ET (4.9.3), Gold/Diamond-Quali und -Abschluss, Einladung mit int. Beteiligung (4.14.3), Einladung (4.15.3): II. Ordnung; RM (4.6) ohne Rang-Tabelle | `dtv-aufstieg.json` `turnierrang` (RM fehlt) | stimmt | RM: 7.1.6.1 nennt RM bei den Turnieren mit doppelten Punkten → Rang I. naheliegend, offene Frage 6; seit 2026-12-29 Startklassen je Form, IET (4.14), Senioren Gold/Diamond Cup (4.12, 4.13) |
| F I 4.2.4, 4.4.4 (S. 44–47) | Sternchenpaare bei DM und RLT (nicht WDSF) **ab 18 Paaren** (Tabelle 4.2.4.5); nicht angetretene Sternchenpaare werden aus der Rangliste aufgefüllt | **umgesetzt am 2026-12-20:** Schwelle 18 aus `regeln.sternchen.mindestpaare`, Tabelle 4.2.4.5 als `regeln.sternchen.tabelle` (Prüfhinweis), ein Stern = Runde 2, zwei Sterne = Runde 3 | stimmt | Nachrücken nach 4.2.4.4 von Hand (Annahme STERN-4) |
| F I 5.3 (S. 54) | Doppelstart-Matrizen; in der E-Klasse kein Doppelstart | nicht abgebildet | fehlt (gering) | Optional: Hinweis bei Meldung |
| F I 6.1, 6.2 (S. 55) | Kombinierte Turniere: höchstens zwei; Plätze und Punkte getrennt; Klassen nur mit gleicher Tanzzahl (nicht E+D, nicht D+C); Vermerk im Bericht mit Genehmigendem (6.2.7) | `kern/kombiniert.*`, `regeln.kombiniert` (2026-12-21) | stimmt | Prüfung als Hinweis, Genehmigung sperrt den Start, Vermerk im Turnierbericht (AP1.20–AP1.27) |
| F I 6.4.1 (S. 55) | Partner trägt die Startnummer; keine Vergabevorschrift | Startnummernvergabe | stimmt | – |
| F I 6.5.1.1 (S. 55 f.) | Mindestens 2 Paare; höchstens 2 Zwischenrunden; **ab 49 Paaren dritte, ab 80 Paaren vierte** Zwischenrunde Pflicht | Rundenzahl aus Tabelle + Halbierung; 2026-Lesart „ab 97 vierte“ | weicht von der 2026-Lesart ab | mit neuer Tabelle (siehe 6.5.4.6); seit 2026-12-30 von 97 bis 113 Paaren 80, 48 statt 80, 60, ab 114 Paaren fünf Zwischenrunden zulässig (Annahme), über 192 Paaren 144 bzw. 192 (siehe `regelwerk-quellen.md`) |
| F I 6.5.1.2, 6.5.1.3 (S. 56) | Kombination höchstens 4 Runden; jede Runde ohne Unterbrechung | – | stimmt (nicht geprüft für Kombination) | seit 2026-12-29 vier Runden durchgesetzt, Hinweis ab 49 Paaren wegen 6.5.1.1 (`tst_einzelzulassung`) |
| F I 6.5.1.4 (S. 56) | Mindestens 10 Minuten Pause zwischen den Runden, **bei allen vom DTV vergebenen Turnieren** (auch Serien) | `kPauseMinuten = 10` als „Regel“ für alle Turniere | weicht ab (Geltungsbereich) | Hinweis nur bei vom DTV vergebenen Turnieren als Regel, sonst als Empfehlung (Abschnitt c) |
| F I 6.5.1.5 (S. 56) | Der Start ist erfolgt, wenn das Paar zum ersten Tanz der ersten Runde die Fläche betritt | F10: nur Anwesende in die erste Runde; wer die Fläche nie betritt, ist nie gestartet (`nieGestartet`) | stimmt | Vom Nutzer bestätigt 2026-12-30: Angetreten ist, wer zum ersten Tanz die Fläche betritt. |
| F I 6.5.3.1, 6.5.3.2 (S. 56) | Gruppen je Tanz möglichst gleich groß, unter Aufsicht des BS ausgelost; ab der 96er-Runde für alle Tänze; feste Auslosung entfällt bei elektronischen Wertungsgeräten | `auslosung.*`: je Tanz neu, „gleich für alle Tänze“ ist ab 96 Paaren in der Runde vorgeschlagen (`runden.losart`), sonst wählt es der Turnierleiter; `standardGruppenzahl` = eine Gruppe je angefangene 8 Paare | stimmt (Gruppengröße steht nicht in der TSO, Vorgabe ist eigene) | – |
| F I 6.5.4.1 (S. 56) | Mindestens die Hälfte der Paare der Vorrunde kommt weiter (außer Endrunde nach 2. ZR und nach Gleichstand am Teiler); bevorzugt 48–24–12–6, 36–24–12–6, 18–12–6 | `qualifikation.cpp`: `2*k < n` → zu wenig (entspricht Anhang 4, z. B. 7 → 4) | stimmt | – |
| F I 6.5.4.3 (S. 56) | Gleichstand am Teiler: alle kommen weiter; nächste Runde mit ursprünglichem Teiler; Kreuzvorgabe analog | `bestimmeNaechsteRunde` | stimmt | – |
| F I 6.5.4.4 (S. 56 f.) | Endrunde ab 6 Paaren; bei weniger alle; Gleichstand bis 7 nach ≥1 ZR → 7 Pflicht; nach Vorrunde ≤12 → 7 möglich; Vorrunde 11/12 und Gleichstand bis 8+ → ZR; nach 2. ZR höchstens 6 | `analysiereSchnitte` | stimmt (Wortlaut wie 2026-Lesart) | – |
| F I 6.5.4.5 (S. 57) | IT, Einladung (mit/ohne int.): TL entscheidet, Endrunde 3 bis 7; bei Einladungsturnieren darf die Endrunde geteilt werden | Endrunde 3–7 | stimmt | geteilte Endrunde nicht abgebildet (gering) |
| F I 6.5.4.6 (S. 57) | Kreuzvorgabe: 192–144: 120/80 · 143–114: 96/60 · 113–97: 80/60 · 96–80: 60/48 · 79–60: 48/24 · 59–49: 36/24 · 48–30: 24/12 · 29–25: 18/12 · 24–13: 12/ER 6 (ggf. 7) · 12–7: 6/ER · 6–2: GL, dann ER mit allen | `kTabelle`: 114–192: 96/48 · 97–113: 80/48 · 60–96: 48/24, Rest gleich | **weicht ab (ab 60 Paaren)** | `kTabelle` ersetzen; Folgeschritte nach der 2. ZR klären (offene Frage 5) |
| F I 6.5.4.7 (S. 57) | Die Kreuzvorgabe sinkt um die Zahl der per Sternchen gesetzten Paare | **umgesetzt am 2026-12-20:** `legeErsteRundeAn`, `zielgroesseFolgerunde` (Tabelle 6.5.4.6 nach allen Paaren im Turnier, minus die für die nächste Runde Gesetzten) | stimmt | – |
| F I 6.5.5 (S. 57 f.) | General Look: keine Kreuze, ca. 1 Minute je Tanz, nicht alle Tänze, alle gemeinsam; **mindestens 5 Minuten Pause bis zur Endrunde**; gilt als Turnierbestandteil; alle WR verfolgen ihn; Schrittkontrolle möglich. Bis 6 Paare auch Endrunde ohne VR/GL. | `generalLook`, `mitGeneralLook` | stimmt | Pausenhinweis nach GL: 5 statt 10 Minuten |
| F I 6.5.6.1–6.5.6.4 (S. 58) | Stichrunde (Pflicht nur zur Meisterschaftsqualifikation), alle Tänze, geteilt bei Gleichstand nach Skating; der vor der Stichrunde geteilte Platz gilt als errungen | `pruefeStichrunde`, `werteStichrunde`; überall zitiert als „6.5.5“ | stimmt | Fundstellen → 6.5.6 |
| F I 6.6.1, 6.6.2 (S. 58) | Aufgestiegene Paare dürfen nach ihrem Turnier in der nächsthöheren Klasse (oder der Doppelstart-Gruppe) derselben Veranstaltung starten, Sieger am selben Tag in der nächsthöheren Klasse; beides **im Turnierprotokollprogramm als solches** bei der Nachmeldung vermerken | Nachmeldung ohne Art | fehlt | siehe C 16.3.4 |
| F I 6.7.3 (S. 58) | WR ermittelt je Tanz exakt so viele Paare, wie weiterkommen sollen; Endrunde 6; unter 6 so viele wie am Start | `pruefeKreuzzahl` (Warnung, F11) | stimmt | – |
| F I 6.7.4 (S. 58) | Vor-/Zwischenrunde: kein Kreuz bei Nichtantreten oder Abbruch | `trageAusfallInKreuzrundeEin`, `effektiveKreuze` | stimmt | – |
| F I 6.7.5 (S. 58 f.) | End- und Stichrunde: schlechteste Wertung bei Nichtantreten oder Abbruch; geschlossene Platzwertung Pflicht bei DM/DC/GM/RLT; bei LM/OT/ET/EL wählt der Veranstalter offen oder geschlossen | `trageAusfallInEndrundeEin`; **umgesetzt am 2026-12-25:** Eingabe „offen“ oder „verdeckt“ je Endrunde, offen nicht bei DM/DC/GM/RLT (`offeneWertungErlaubt`) | stimmt | Gilt für Paare, die gestartet sind (F I 6.5.1.5, vom Nutzer bestätigt 2026-12-30), auch bei Abbruch im ersten Tanz. Fehlt ein Paar in einer direkten Endrunde ganz, bekommt es keinen Platz |
| F I 6.8.1–6.8.4 (S. 59) | Kreuzsumme; Majorität je Tanz, Platzsumme, Skating bei Gleichstand; Kombination addiert; errechnete Kombination nur Kombinierer, kein Skating; nach Skating geteilt | `vorrunde.*`, `skating.*`, `gesamtergebnis.*`; errechnete Kombination **umgesetzt am 2026-12-27** (`errechnetekombination.*`) | stimmt | – |
| Anhang 8 „Basic Kombination“ (S. 348 f., Pilot) | D- und C-Kombination als LM oder OT, I. Ordnung; „errechnet“ (aus Std- und Lat-Turnier, C-Kombi mit D-Ergebnissen dahinter) oder „getanzt“ (wie 6.8.3.1); D-Kombi 8 Tänze (ohne WW/PD) | Kombination nur mit 10 Tänzen und Klassen ab B; D-Kombi „errechnet“ über `errechnetekombination.*` | fehlt (C-Kombi, getanzte D-Kombi) | offene Frage 7 |
| F I 7.1.1–7.1.5 (S. 59) | Punkte und Plätze nur bei Turnieren I. Ordnung; geteilter Platz zählt mit dem besseren; S-Klasse ohne | `berechneAufstieg` | stimmt | – |
| F I 7.1.6, 7.1.6.1, 7.1.6.2 (S. 59) | **Jedes angetretene Paar bekommt einen Punkt**; DM/DC/WDSF mit DTV-RL/RLT/LM/RM: zwei Punkte je geschlagenem, nicht platzgleichem Paar, höchstens 40 (insgesamt höchstens 41); sonst einen, höchstens 20 (insgesamt höchstens 21) | `punkte = min(geschlagen, 20)`; `punkteHoechstens: 20` | **weicht ab** | Nur falls der optionale Kern bleibt: Grundpunkt + Faktor je Turnierform; sonst Kern als „bis 2026“ markieren (offene Frage 4) |
| F I 7.1.7 (S. 59) | Platzierungen nach Anhang 5 | Daten `dtv-aufstieg.json` (2026) | siehe Anhang 5 | – |
| F I 7.1.9 (S. 60) | Überzählige Platzierungen in je 10 Punkte umwandeln (ESV, ab Dienstag 13 Uhr) | – | stimmt (ESV-Sache) | – |
| F I 7.1.10 (S. 60) | Kombinierte Turniere: Plätze und Punkte je eigener Startgruppe/-klasse (Regeln für Kinder–Jugend bzw. Hgr/Senioren) | `teilergebnisse` in `kern/kombiniert.*` (2026-12-21); Punkte rechnet die ESV | stimmt (Plätze) | zitiert wird 7.1.10 (AP1.21, AP1.27) |
| F I 7.2.4 (S. 62) | Aufstieg durch Beschluss: LM A-Klasse Plätze 1–3, LM D/C/B Endrundenteilnehmer (laut LTV); DC Hgr A Plätze 1–3 müssen; sofort wirksam; fehlt er im Endergebnis, gilt die LTV-Bestätigung | fehlt | fehlt | siehe D 5.5.6 |
| F I 9.1 (S. 62 f.) | Ranglistenpunkte (80, 75, 72, …, ab Platz 61 konstant 10); ausländische Paare unberücksichtigt | nicht im Programm | stimmt (nicht Programmaufgabe) | – |
| F I 10.1.3, 10.1.4 (S. 63 f.) | Protokoll der Kontrollkommission dem Turnierbericht beifügen; **Schrittkontrolle setzt voraus, dass vor dem Finale mindestens eine Vorrunde oder ein General Look getanzt wurde** | `mitGeneralLook = false` möglich, ohne Hinweis | fehlt | Hinweis: ohne GL/VR keine Schrittkontrolle (E/D/C, 3.5); Bericht: Anlage „Protokoll Kontrollkommission“ |
| F I 10.2.1–10.2.4 (S. 64) | Ermahnung (nicht in der ESV), Verwarnung (**je Runde genau ein Vermerk „Verwarnung wegen Schrittbegrenzung“ in der Turnierprotokoll-Software**), Disqualifikation (**Vermerk „Disqualifikation wegen Schrittbegrenzung“**), im Finale sofortige DQ bei schwerem Verstoß | `vd` nur 0/3 (`esv/zuordnung.h`); Ausfallart ohne Schrittbegrenzung | fehlt | Vermerkart je Runde und Paar; DQ-Art „Schrittbegrenzung“; ESV `vd` 1/2; Bericht |

### Anhänge

| Fundstelle | Regel | Programm heute | Befund | Änderung |
|---|---|---|---|---|
| Anhang 2, Regeln 1–11 (S. 201–215) | Majoritäts- und Skatingsystem; Regel 7c/7d geteilter Tanzplatz = Mittelwert; Regel 11 letzter Satz: bei weiterem Gleichstand entscheidet **der Veranstalter** über Stichrunde oder Teilung des 1. Preises | `skating.*`; F7a | stimmt | Zuständigkeit siehe c, F7a |
| Anhang 2, Beispiele (Abbildung 1–19, S. 203–215) | A (Regel 5, S. 203), B (6, S. 204), C (7a, S. 204), D (7b, S. 205), E (8, S. 206), F (9a, S. 206), G (10a/10d, S. 208, nur 4 Tänze), H (10b erster Satz, S. 208), J (10b zweiter Satz, S. 209), K (10c, S. 209), L1–L4 (10e1–4, S. 210 f.), M (11a–c, S. 212), N (11b, S. 213 f.), P (11d, S. 214 f.) | `tst_skating.cpp` zitiert dieselben Beispiele, aber mit **anderer Abbildungsnummer** und einem „Beispiel D2 (Regel 7c/7d)“ als Abb. 5, das es im PDF 2027 nicht gibt | stimmt (A–E Daten verglichen) / weicht ab (Nummerierung) | Kommentare auf Abb.-Nr. 2027 umstellen; F–P Zeile für Zeile gegen das PDF prüfen; D2 als „aus Fassung 2026“ kennzeichnen |
| Anhang 4 (S. 325) | Tabelle 1/2 und 2/3 je Paarzahl (1–50) | Hälfte-Regel `2*k < n` | stimmt | Test: n = 1…50 gegen Tabelle 1/2 |
| Anhang 5 Hgr, Hgr II, Sen I–V (S. 326–328) | Aufstiegsplätze/-punkte 2027 | `dtv-aufstieg.json` | stimmt (alle Werte gleich) | `stand`/`bezeichnung` auf 2027 |
| Anhang 5 Kinder–Jugend (S. 329) | **Std:** Kin I D→C 7×1-3/30 · Kin I C→Jun I B 7×1-3/50 · Kin II D→C 30 · Kin II C→Jun I B 50 · Jun I D→C 30 · Jun I C→B 40 · Jun II D→C 30 · Jun II C→B 40 · Jun II B→Jugend A 10×1-3/120 · Jugend D→C 50 · C→B 50 · B→A 90 · Jugend A→Hgr S 10×1-3/200. **Lat:** 40 · 90 · 40 · 90 · 50 · 80 · 50 · 90 · 160 (10×1-3) · Jugend 70 · 100 · 140 · Hgr S 200 (10×1-3) | JSON 2026: z. B. Kin C Std 20, Jun I B Std 30, Jugend A Std 80, keine altersgruppenübergreifenden Spalten | **weicht ab** | Nur falls der optionale Kern bleibt: Werte und Spalten „Aufstieg von/nach“ übernehmen |
| Anhang 5 Hinweis (S. 335) | Mindestpunktzahl 2 nur für Altergebnisse | nicht abgebildet | stimmt | – |

## (b2) Umnummerierte Fundstellen (Programm/Doku → TSO 2027)

Nachgewiesen ist nur die rechte Spalte (PDF). Die linke Spalte ist das, was heute im Projekt steht.

| heute im Projekt | TSO 2027 | Inhalt | Stellen im Projekt |
|---|---|---|---|
| C 16.1 | C 16.2.2 | Ergebnis der Ausgeschiedenen nach jeder Runde | `abschluss.h`, `gesamtergebnis.h`, Abnahme Z. 32, 40, 41, 43 |
| C 16.2 | C 16.3.2 | Turnierbericht | `abschluss.h`, `qualifikation.h`, `sonderfaelle.h`, Abnahme Z. 8, 44 |
| C 16.3.1 (Wertungszettel) | C 16.6.1 | Einsenden binnen drei Tagen | `abschluss.h`, Abnahme Z. 46 |
| C 16.3.1 (12 h ESV) | C 16.5.3 | Endergebnis binnen 12 h | Abnahme „Ausgenommen“ |
| C 17.3 | C 16.2.1 | Qualifizierte bekanntgeben | `abschluss.h`, Abnahme Z. 21 |
| D 8.1.3.3–8.1.3.5 | D 8.1.3.2–8.1.3.4 | GM, RM, LM: 7 oder 5 WR | `regelwerk-quellen.md` |
| F I 6.5.5 (Stichrunde) | F I 6.5.6 | Stichrunden | `rundenablauf.h`, `gesamtergebnis.h`, `abschluss.h`, Abnahme Z. 38, 50 |
| F I 6.5.5 (in der 2026-Doku als Teil von 6.5.4.6) | F I 6.5.5 | General Look | – |
| F I 7.1.5 (ein Punkt, höchstens 20) | F I 7.1.6.2 (7.1.5 = S-Klasse ohne Punkte) | Aufstiegspunkte | `aufstieg.h`, `regelwerk-quellen.md` |
| F I 7.1.7 (kombinierte Turniere) | F I 7.1.10 | Plätze/Punkte bei kombinierten Turnieren | `aufstieg.h`, Abnahme „Nicht Aufgabe“ |
| F I 7.1.8 (Gruppenwechsel) | F I 7.1.11 | Übernahme von Plätzen/Punkten | `regelwerk-quellen.md` |
| F I 7.1.9 | F I 7.1.12 | Aufstieg in die höhere Altersgruppe | `regelwerk-quellen.md` |
| F I 7.1.11 (Statusinformation) | – (7.1.11 = Gruppenwechsel) | – | Abnahme Z. 43 → C 16.2.2 |
| F I 7.1.12 (Partnerwechsel) | F I 7.1.14 | neues Paar beginnt mit 0 | `regelwerk-quellen.md` |

Hinweis: Die TSO verweist an manchen Stellen selbst noch auf alte Nummern. C 16.2.2 nennt „F 7.1.7“ für kombinierte Turniere, F I 6.1 ebenso; der Inhalt steht jetzt in 7.1.10. F I 7.1.11 verweist für den Rückwechsel auf „Ziffer 1.5“, gemeint ist sachlich 1.6. Zitiert wird hier, was gedruckt ist.

## (c) Nutzerentscheidungen (`src/kern/annahmen.h`) gegen die TSO 2027

Seit 2027-01-01 haben nur F4, F10 und F11 einen Schalter; die übrigen sind in `annahmen.h` als Kommentar festgehalten.

| Festlegung | Entscheidung | TSO 2027 | Ergebnis |
|---|---|---|---|
| F1 Wertungsrichterzahl unter Soll | 3 WR beim OT zulässig, nur Hinweis | D 8.1.4.2: OT fünf WR; D 8.1.8: andere ungerade Zahl für 8.1.3 bis 8.1.5 nur in Ausnahmefällen mit Genehmigung von LTV-Sportwart oder Chairperson | **umgestellt am 2026-12-19** (Nutzer: „Regelkonform umstellen“): Prüfpunkt im Schritt Prüfung, Start gesperrt bis „Genehmigung liegt vor“ mit wer/wann; Vermerk im Turnierbericht. Zulässige Zahlen je Turnierform in `regelwerk/dtv-tso-*.json` (`wertungsrichterZulaessig`, `wertungsrichterGenehmigungMoeglich`). 2026 gleichlautend. |
| F2 Ausfall und Ersatz eines Wertungsrichters | WR fällt aus: weiterwerten oder **Ersatz ab der nächsten Runde**; gewertete Runden bleiben | D 8.2: Austausch nicht während des Turniers. D 4.4: Ersatz durch den TL nur bei Turnierbeginn. D 6.2: „Einsatz von Ersatzwertungsrichtern“ ist Kompetenz der Chairperson. Den Ausfall während des Turniers selbst regelt die TSO nicht (Volltextsuche). | **⚠ WIDERSPRUCH (teilweise):** Ersatz ab der nächsten Runde durch den TL widerspricht D 8.2. Weiterwerten mit den übrigen ist nicht geregelt, also vereinbar. **Umgestellt am 2026-12-19** (Nutzer: „Regelkonform umstellen“): vor Beginn Ersatz durch den TL (D 4.4); nach Beginn nur als bestätigte Entscheidung der Chairperson mit Begründung (D 6.2, Vermerk); ohne Chairperson gesperrt; Weiterwerten bleibt. Gilt auch unter TSO 2026 (D 4.4, 6.2, 8.2 dort wortgleich, Online-TSO gelesen 2026-12-19). **Geändert am 2026-12-29** (Nutzer: „warnen statt sperren“): Ohne benannte Chairperson ist der Ersatz möglich, mit Warnung, Pflichtangabe „Entschieden von“, Begründung und Vermerk. Wer dann entscheidet, steht in Teil D nicht; das Programm sagt das so und behauptet weder ein Verbot noch eine Erlaubnis. Nur für die Profi-Turniere legt die TSO es fest: Ohne Chairperson übernimmt der Turnierleiter ihre Aufgaben (O 15.2.7). D 8.2 bleibt genannt. Beide PDF gelesen 2026-12-29 (2026: Stand August 2026, 2027: Stand Dezember 2026), Wortlaut von D 4.4, 6.1 bis 6.3 und 8.2 gleich. |
| F3 Doppelter Ausfall in der Endrunde | Zwei Ausfälle im selben Endrundentanz: beide letzter Platz | F I 6.7.5: jedes Paar, das nicht antritt oder abbricht, erhält die schlechteste Wertung | vereinbar. Fund A2 (Tanzplatz 5,5 statt 6) bleibt eine Auslegungsfrage; die TSO regelt nur die Wertung. |
| F4 `endrundeDisqualifiziertBleibtLetzter` | DQ oder ganz ausgefallen in der Endrunde: am Ende mit Vermerk, keine Neuauswertung, kein Aufrücken | C 19.1: DQ ohne Platz mit Status D am Ende der Runde; der frei gewordene Platz bleibt unbesetzt. „Ganz ausgefallen“ ist dagegen F I 6.7.5 (schlechteste Wertung in jedem Tanz, das Paar erhält regulär einen Platz). | **vereinbar für DQ** (der leere Platz aus Fund A1 ist durch C 19.1 gedeckt). Für „ganz ausgefallen“ ist F4 überflüssig, aber unschädlich: Das Paar landet über 6.7.5 ohnehin hinten, solange es einen Platz bekommt und nicht „ohne Platz“ geführt wird. Das gilt seit 2026-12-30 nur noch für Paare, die in einer früheren Runde getanzt haben; wer nie getanzt hat, steht ohne Platz außerhalb des Starterfelds (Entscheidung des Nutzers). |
| F5 Qualifiziertes Paar tritt nicht an | Der Platz bleibt frei, niemand rückt nach (seit 2026-12-30, Rückmeldung Johannes Koch) | Für Einzel Paartanz nicht gefunden (Nachrücken gibt es nur bei Sternchenpaaren 4.2.4.4 und bei Formationen); D 4.5.2: TL entscheidet über die Paarzahl | ungeregelt, Rückmeldung eingeholt |
| F6 Lift | „L“ wirkt nur in der Endrunde; Kreuze in Vorrunden unverändert | F I 6.7.2: Der WR gibt „L“ in einem Tanz (jede Runde). Eine Rechenregel gibt es nur für das Finale. Die Majorität führt in jeder Runde zur Pflicht-DQ. | vereinbar für die Rechnung. Seit 2026-12-28 nimmt das Digi „L“ in jeder Runde an, und die Runde nennt ab der Mehrheit die Pflicht-DQ. Seit 2027-01-02 steht sie auch als Hinweis im Schritt Qualifikation und als offener Punkt vor dem Abschluss (R5-BC-1). **Lücke:** Bei Papierwertung wird „L“ in einer Vor- oder Zwischenrunde nicht erfasst; dort hängt die Pflicht-DQ am TL. |
| F7a Gleichstand um Platz 1 | Geteilt als Vorgabe, TL kann eine Stichrunde ansetzen | F I 6.8.4: geteilt; Anhang 2 Regel 11: Stichrunde oder Teilung entscheidet **der Veranstalter** | **umgestellt am 2026-12-19** für TSO 2027: Text „Der Veranstalter entscheidet über Stichrunde oder geteilten Platz (Anhang 2 Regel 11)“, Vermerk entsprechend. Unter TSO 2026 Text wie bisher (Vorgabe), obwohl `regelwerk-quellen.md` auch für 2026 den Veranstalter nennt. **Seit 2026-12-19** wird die Stichrunde angesetzt, erfasst und gewertet (`src/kern/stichrunde.*`); `verfahren.stichrunde` ist `skating` (F I 6.7.5 „End- und Stichrunden“ mit Platzwertung). |
| F10 `nurAnwesendeInErsteRunde` | Nur Anwesende in die erste Runde | F I 6.5.1.5: Start = Betreten der Fläche zum ersten Tanz; C 16.4.1: Vorrunde = tatsächlich Teilnehmende | vereinbar |
| F11 `falscheKreuzzahlNurWarnung` | Warnung, Wertung wie abgegeben | F I 6.7.3 (exakte Zahl ist Pflicht des WR), D 5.6 (BS nicht verantwortlich), D 4.6 und 5.7 (keine Aufforderung zur Änderung) | vereinbar |
| Autodruck | kein automatischer Druck | keine Regel | vereinbar |
| `kPauseMinuten = 10` (als „Regel, keine Annahme“) | 10 Minuten Pause zwischen Runden | F I 6.5.1.4 gilt nur für vom DTV vergebene Turniere (auch Serien); nach einem General Look 5 Minuten (6.5.5) | **weicht ab (Geltungsbereich):** Beim OT ist das keine Pflicht. Kommentar und Hinweis anpassen. |
| „Keine eigene Aufstiegsberechnung“ (Abnahme) | ab 2027 rechnet die ESV | E 8.3.1, 8.3.3 | **bestätigt** |

## (d) Änderungsliste für Phase 2 (nach Wichtigkeit für ein kleines Turnier)

1. **Fundstellen umstellen** (Tabelle b2), damit Abschlussliste, Schnittbegründungen und Turnierbericht die Nummern der TSO 2027 zeigen.
   - Dateien: `src/kern/abschluss.h/.cpp`, `qualifikation.h/.cpp`, `rundenablauf.h`, `gesamtergebnis.h`, `sonderfaelle.h`, `aufstieg.h`, `annahmen.h`, `docs/abnahme-kleines-turnier.md`, `docs/regelwerk-quellen.md`, `regelwerk/dtv-tso-2026.json` (`bezeichnung`, `stand`, `hinweis`).
   - Test: Volltextsuche nach „6.5.5“, „C 16.1“, „C 16.2“, „C 17.3“, „16.3.1“ im Code liefert keine veralteten Treffer mehr; vorhandene Tests mit Fundstellen-Strings anpassen.
2. **Zahl der geschlagenen Teilnehmenden** in Aushang und Ergebnisliste (C 16.2.2), Disqualifizierte nicht mitgezählt.
   - Dateien: `src/kern/gesamtergebnis.*` (Feld `geschlagen` je Zeile), `src/druck/listen.cpp`, HTML-Export.
   - Tests:
     - 7 Paare, Plätze 1–7 → geschlagen 6…0
     - geteilter Platz 4.–5. → beide 2
     - DQ eines Paares → zählt bei niemandem
2. **(gleichrangig) Schrittbegrenzung erfassen** (F I 10.2.2/10.2.3, 10.1.3/10.1.4).
   - Vermerk „Verwarnung wegen Schrittbegrenzung“: je Runde und Paar höchstens einer.
   - Disqualifikationsart „wegen Schrittbegrenzung“.
   - Turnierbericht: Anlage Protokoll der Kontrollkommission.
   - Hinweis, wenn bei E/D/C ohne Vorrunde oder General Look direkt ins Finale gegangen wird.
   - ESV `vd` 1/2.
   - Dateien: `src/kern/modell.h` (Ausfallart/Vermerk), `sonderfaelle.*`, `esv/zuordnung.*`, `druck/unterlagen.cpp`, `kern/ablaufhinweise.cpp`.
   - Tests:
     - zweite Verwarnung derselben Runde wird abgelehnt
     - DQ wegen Schrittbegrenzung → Status D wie C 19.1, ESV `vd` = 2
     - Rundenfolge ohne GL bei D-Klasse → Hinweis
4. **Mittanzende Sieger und Aufsteiger** (F I 6.6, C 16.3.4, C 12.4.1): Meldeart „Sieger“/„Aufsteiger“ bei der Nachmeldung, sichtbar in Startliste und Ergebnis, ESV `meldungsTyp` 3/4.
   - Dateien: `src/kern/modell.h` (`Meldestatus`), `checkin.*`, `esv/zuordnung.*`, `esv/ergebnis.cpp`.
   - Tests: Nachmeldung als Sieger → ESV-Typ 3; Aufsteiger → 4; normale Nachmeldung → 2.
5. **WR-Ausfall nach Nutzerentscheidung zu F2** (D 8.2, D 6.2): erledigt. Mit Chairperson nur auf deren Entscheidung, ohne Chairperson mit Warnung und Angabe, wer entschieden hat (Stand 2026-12-29, siehe F2).
   - Dateien: `src/kern/sonderfaelle.*` (`pruefeWertungsrichterAusfall`), `src/app/ablaufseite.cpp` (`wrAusfallDialog`).
   - Test: `tst_sonderfaelle::wertungsrichterFaelltAus` um den Fall „Ersatz ohne Chairperson → Fehler/Warnung“ erweitern.
6. **D 2.2:** Wechsel von TL oder BS nach Turnierbeginn (Glossar: erster Tanz der ersten Runde) nur mit Rückfrage und Vermerk.
   - Datei: `src/app/stammseiten.cpp` o. ä. und `kern/ablauf.cpp`.
   - Test: Kern-Funktion „Turnier begonnen?“ plus Vermerk.
7. **Aufstieg durch Beschluss** (D 5.5.6, F I 7.2.4): Erfassungsmaske je Paar, nur bei LM (D/C/B: Endrundenteilnehmer, A: Plätze 1–3) und DC Hgr A (1–3 Pflicht); Turnierbericht; ESV `aufstieg` = 2.
   - Test: Beschluss bei Platz 4 einer LM A → abgelehnt; bei Platz 2 → ESV 2.
8. **Pausenhinweis** (6.5.1.4, 6.5.5): 10 Minuten als Regel nur bei vom DTV vergebenen Turnierformen (DM, DC, RLT, IT); 5 Minuten nach General Look; beim OT nur Empfehlung.
   - Dateien: `annahmen.h` (Kommentar), `kern/ablaufhinweise.cpp`.
   - Test: OT mit 8 Minuten → kein Regelverstoß, nur Hinweis.
9. **F7a-Text:** „Veranstalter entscheidet: Stichrunde oder geteilter Platz“ (Anhang 2 Regel 11).
   - Datei: `ablaufseite.cpp`.
10. **F1-Hinweis** um „Genehmigung LTV-Sportwart/Chairperson nötig (D 8.1.8)“ ergänzen, Vermerk im Bericht.
11. **Skating-Testkommentare** auf die Abbildungsnummern 2027 umstellen, Beispiele F–P gegen S. 206–215 Zeile für Zeile prüfen, D2 als „Fassung 2026“ kennzeichnen.
    - Neuer Test: Hälfte-Regel gegen Anhang 4 (n = 1…50).
12. **Kreuzvorgabe ab 60 Paaren** (6.5.4.6, 6.5.1.1).
    - `kTabelle` neu: {144–192: 120/80}, {114–143: 96/60}, {97–113: 80/60}, {80–96: 60/48}, {60–79: 48/24}, {49–59: 36/24}, Rest unverändert.
    - Folgeschritte nach der 2. ZR nach Antwort auf offene Frage 5.
    - Regelstand nach Turnierdatum wählen (Turniere bis 31.12.2026 mit alter Tabelle).
    - Tests: `tst_rundenablauf::kreuzvorgabe` für 59, 60, 79, 80, 96, 97, 113, 114, 143, 144, 192 Paare; 80 Paare → vier Zwischenrunden.
13. **Sternchen** (4.2.4, 4.4.4, 6.5.4.7): Kreuzvorgabe minus gesetzte Paare. **Umgesetzt am 2026-12-20** (siehe d2 Nr. 13).
14. **Optionaler Aufstiegskern** (nur falls er bleibt, offene Frage 4):
    - Grundpunkt je angetretenem Paar (7.1.6).
    - Faktor 2 / höchstens 40 bei DM, DC, RLT, LM, RM (7.1.6.1).
    - Anhang 5 Kinder–Jugend 2027 mit Spalten „von/nach“.
    - `dtv-aufstieg.json` als „2027“ neu, die alte Datei als „2026“ behalten.
    - Tests:
      - OT Hgr C, 10 Paare: Platz 1 → 1 + 9 = 10 Punkte
      - LM, 30 Paare: Platz 1 → 1 + min(2·29, 40) = 41
      - geteilter Platz 3.–4. bei OT mit 8 Paaren → je 1 + 4
15. **Weitere Kleinigkeiten** (gering):
    - Hinweise zu C 12.3/12.4 (Meldeschluss, 36 h), F I 2.6 (Sen IV Lat / Sen V Std nur gemeinsam), 5.3 (Doppelstart, E ohne Doppelstart), 3.3 (Tanzreihenfolge)
    - Turnierform „Einladungsturnier mit internationaler Beteiligung“ (D 8.1.4.3, F I 4.14)
    - RM-Turnierrang (offene Frage 6)
    - (erledigt 2026-12-20) Chairperson im Turnierbericht (C 16.3.3)
    - WR-Zettel-Druckbild nach D 12
    - Equality-Paare (Anhang 8)

## (d2) Stand der Umsetzung (Phase 2, Teil A: Kern, ESV, HTML, Regelwerk, Tests)

Bereich: `src/kern`, `src/esv`, `src/html`, `regelwerk/`, `tests/`, Doku. `src/druck` und `src/app` sind unverändert; was dort fehlt, steht in (d3).

| Nr. (d) | Punkt | umgesetzt am 2026-12-19 / offen | Stelle, Hinweis |
|---|---|---|---|
| 1 | Fundstellen auf die Nummern 2027 | **umgesetzt am 2026-12-19** (Kern, Tests, `regelwerk/dtv-tso-2026.json`, `docs/regelwerk-quellen.md` mit alter Nummer in Klammern) | Abschlussliste: C 16.2.1, C 16.2.2, C 16.3.2, C 16.6.1, F I 6.5.6.x. Schnittbegründungen: C 16.3.2. Aufstiegskern behält absichtlich die Nummern 2026 (Nr. 14). Teil B (2026-12-19): `docs/abnahme-kleines-turnier.md` umgestellt; sichtbare Texte in `src/druck`/`src/app` nennen die Nummern 2027. **Fundstellen je Fassung umgesetzt am 2026-12-19:** zentrale Zuordnung `fundstelle(Fassung, Schlüssel)` in `src/kern/fundstellen.*` (Tabelle b2 + Online-TSO 2026); Abschlussliste, Schnittbegründungen, Stichrunden-, Pausen-, Schrittbegrenzungs- und WR-Texte, Legende „Geschl.“ in Druck und Ergebnisansicht beziehen die Nummer der Fassung des Turniers. Unter TSO 2026 ohne C 16.2.2 (Spalte bleibt als Angabe des Programms). |
| 2 | Zahl der geschlagenen Teilnehmenden (C 16.2.2) | **umgesetzt am 2026-12-19** im Kern (`Ergebniszeile::geschlagen`) und im HTML-Export (Spalte „Geschl.“) | Ein schlechterer, nicht gleicher Platz zählt als geschlagen; Disqualifizierte und Paare ohne Platz zählen nicht. Teil B: Ergebnisliste, Aushang der Ausgeschiedenen, Startliste mit Ergebnis, Ergebnisansicht (Spalte „Geschl.“); Urkunden bewusst ohne |
| 2b | Schrittbegrenzung (F I 10.1.4, 10.2) | **umgesetzt am 2026-12-19:** Modell `Runde::schrittvermerke`, Speichern/Laden, Wirkung „DQ wegen Schrittbegrenzung“ wie C 19.1 (auch F4), ESV `vd` 1/2/3, Prüfungen `pruefeSchrittbegrenzung` (10.1.4, je Runde höchstens ein Vermerk, zweite Verwarnung → 10.2.3), `schrittkontrolleMoeglich` | Die Ermahnung (10.2.1) steht nur im Protokoll der Kontrollkommission und wird nicht geführt. Teil B: Eingabe im Ablauf (Knopf „Schrittbegrenzung …“, nur wenn `schrittkontrolleMoeglich`), Hinweise im Schritt Wertung, Vermerke in Ergebnisliste und Turnierbericht mit Anlage „Protokoll der Kontrollkommission“. **offen:** den Vermerk aus dem ESV-Portal (frühere Verwarnung, 10.2.3) kennt das Programm nicht |
| 4 | Mittanzende Sieger / Aufsteiger (F I 6.6, C 16.3.4) | **umgesetzt am 2026-12-19:** `Meldung::sonderstart`, Speichern/Laden, ESV `meldungsTyp` 3/4 | Auf das Ergebnis wirkt die TSO nicht ein (nur Vermerk; Plätze und Punkte rechnet die ESV, F I 7.1.3). Teil B: wählbar in der Startliste der Turnierseite, im Check-in-Dialog und bei der Nachmeldung im Ablauf; Vermerk in Startliste, Ergebnisliste, Startliste mit Ergebnis und Turnierbericht. Nachweis 2026-12-20: ESV-Test `tst_esv::tso2027VdUndMeldungstyp`; Warnung über aus dem Turnier zu nehmende Paare als Hinweis in Prüfung/Check-in (`sonderstartDoppelmeldungen`, Test `tst_auswertung::sonderstartWarnung`; Annahme: gleiche Gruppe, Art und Tag, niedrigere Klasse noch nicht begonnen) |
| 5 | WR-Ausfall F2 | **umgesetzt am 2026-12-19** | `pruefeWertungsrichterErsatz`, `setzeErsatzwertungsrichter`, Dialog im Ablauf, Sperre in der WR-Zuteilung der Turnierseite nach Beginn; Tests `tst_sonderfaelle::ersatzwertungsrichter`, `tst_auswertung::ersatzwertungsrichterAbNaechsterRunde`, Selbsttest. Seit 2026-12-29 ohne Chairperson Warnung statt Sperre |
| 6 | D 2.2 TL/BS nach Turnierbeginn | **umgesetzt am 2026-12-19** als Kernfunktion: `turnierHatBegonnen`, `pruefeLeitungswechsel` | Teil B: angebunden auf Turnierseite und im Ablauf; nach Beginn Rückfrage mit Begründung, Vermerk „Turnierleitung“ im Turnierbericht |
| 7 | Aufstieg durch Beschluss | **umgesetzt am 2026-12-20:** `Meldung::beschluss` (erfasst, Bemerkung, Zeitpunkt), Speichern/Laden (additiv), Kern `kern/beschluss.*` (Zulässigkeit, Setzen, Rücknahme mit Vermerk, DC-Pflichthinweis), ESV `aufstieg` = 2 nur bei weiterhin zulässigem Beschluss (sonst 0 und Befund), Maske „Aufstieg durch Beschluss …“ im Schritt Endrundenergebnis und am Turnierende, Vermerk in Ergebnisliste, Startliste mit Ergebnis, Turnierbericht (eigener Abschnitt) und HTML-Export (Spalte Vermerk) | Regel aus dem PDF (D 5.5.6, F I 7.2.4.1–7.2.4.4) geprüft. Gilt, wo die Regeldatei die Fundstelle nennt (optionale Schlüssel): Paare `aufstiegDurchBeschluss` (2027 F I 7.2.4, 2026 F I 7.2.3), Solo/Synchro Duo `aufstiegDurchBeschlussSolo` (2027 F III 76.2.4, 2026 F III 76.2.3; nur LM, kein DC). Hinweise auf Sofort-Wirksamkeit/D 5.5.6 und LTV-Ersatzbestätigung nur, wo `beschlussErsatzbestaetigung[Solo]` steht (nur 2027: F I 7.2.4.4, F III 76.2.4.3). Seit 2026-12-20 (Nachtrag) auch unter TSO 2026 freigeschaltet. Annahmen AdB1–AdB6 in `kern/beschluss.h` und `kern/annahmen.h`: geteilter Platz über Platz 3 mit Rückfrage erfassbar (seit 2026-12-30), Disqualifizierte nicht, DC nur Hauptgruppe (nicht Hgr. II), Wettbewerbsarten Einzel/Paar sowie „Solo…“/„Duo“/„Synchro Duo“ (andere gesperrt), „übermittelt“ = ESV-Datei gespeichert (Rückfrage „schon hochgeladen?“; Änderung setzt den Merker zurück), DC-Pflicht nur Hinweis. Test `tests/tst_beschluss.cpp`, `tst_druck::aufstiegDurchBeschlussVermerk` |
| 8 | Pausenhinweis | **umgesetzt am 2026-12-19:** `pausenvorgabe` (10 Minuten Pflicht nur DM/DC/RLT, sonst Empfehlung; 5 Minuten nach General Look), Hinweistext in `schrittHinweise` | Festgelegt: „vom DTV vergeben“ = DM, DC, RLT (C 5.1). IT gehört nicht dazu (wird vom LTV/Verein angemeldet). General Look erkannt als Vorrunde ≤ 6 Paare ohne Kreuzvorgabe |
| 9 | F7a-Text | **umgesetzt am 2026-12-19** (nur TSO 2027) | `gleichstandPlatzEinsHinweis/-Vermerk`; Test `tst_auswertung::gleichstandPlatzEinsJeFassung` |
| 10 | F1 | **umgesetzt am 2026-12-19** als Prüfpunkt mit Startsperre | `pruefeWertungsrichterzahl`, `wertungsrichterzahlImTurnier`, `Turnierablauf::genehmigungDurch`; Tests `tst_sonderfaelle::wertungsrichterzahlGenehmigung`, `tst_auswertung::wertungsrichterzahlSperrtStart`, `tst_speicher` |
| 11 | Skating-Beispiele | **umgesetzt am 2026-12-19:** F, G, H, J, K, L1–L4, M, N, P mit S. 206–215 verglichen, alle Daten und Ergebnisse identisch, Abbildungsnummern auf 2027 umgestellt, D2 als „Fassung 2026“ markiert. Regeln 8–10 (S. 205–207) gelesen: Inhalt unverändert | Kein neuer Test nötig, weil alle Beispiele schon als Test vorliegen. Druckfehler der Quelle in L3 (Summe 53: 22 statt 23) besteht auch 2027. **offen:** Test der Hälfte-Regel gegen Anhang 4 (n = 1…50) |
| 12 | Kreuzvorgabe ab 60 Paaren, 4. ZR ab 80 | **umgesetzt am 2026-12-19:** `kTabelle2027`, seit dem Zusatzauftrag Wahl nach der **Regelwerksfassung der Veranstaltung** (`tsoAb2027(fassung)`, `tsoFassungDesTurniers`), nicht mehr nach dem Datum; das Datum bestimmt nur die Vorgabe beim Anlegen/Laden | Nach den zwei Tabellenschritten folgt als Vorschlag der kleinste Teiler 48-24-12-6, der die Hälfteregel erfüllt. Ab 114 Paaren gibt das 5 Zwischenrunden (TSO: ab 80 mindestens 4). Der TL entscheidet (offene Frage 5). |
| 13 | Sternchen (6.5.4.7, 4.2.4.1/4.4.4.1, 4.2.4.5) | **umgesetzt am 2026-12-20** (nur DM/RLT ab 18 Paaren, `sternchenWirksam`): gesetzte Paare (`Meldung::gesetztFuerRunde` 2 = ein Stern, 3 = zwei Sterne) fehlen in den Runden davor (`starterfeldErsteRunde`), werden in ihre Zwischenrunde eingefügt (`sternchenInFolgerunde` in `folgefeld`/`qualifizierte`), die Kreuzvorgabe der Runde davor sinkt um ihre Zahl (`kreuzvorgabeOhneGesetzte`); Tabelle 6.5.4.6 nach allen Paaren im Turnier (PDF: „Anzahl Paare im Turnier“). Schnittprüfung: Hälfte-Regel 6.5.4.1 zählt die Gesetzten als Teilnehmer der nächsten Runde, Höchstzahl Zwischenrunden nach allen Paaren, eingesetzte Gesetzte gelten nicht als Gleichstand am Teiler. Ausgeschiedene Gesetzte werden in ihrer Einstiegsrunde platziert. | Oberfläche: Spalte „Gesetzt“ (–/★/★★) in der Startliste, nach dem Anlegen der ersten Runde gesperrt; Hinweise (`sternchenHinweise`: Schwelle, Tabelle 4.2.4.5) in der Startliste und im Schritt Prüfung; Check-in-Hinweis mit den Gesetzten und den noch nicht eingecheckten. Druck: `*`/`**` in der Startliste mit Legende. Annahmen STERN-1 bis STERN-4 (`kern/annahmen.h`). Tests `tst_rundenablauf::sternchen*`. Offen: „Sternpaare per Rangliste setzen“ (braucht ESV-05) |
| 14 | Aufstiegskern | **gekennzeichnet am 2026-12-19:** „gilt bis 31.12.2026“ (Kommentar in `aufstieg.h`, `gueltigBis` in `dtv-aufstieg.json`, geladen in `Aufstiegstabelle::gueltigBis`) | Nicht auf 2027 umgebaut; ab 2027 rechnet die ESV (E 8.3.1) |
| – | Endrunde ganz ausgefallen ohne DQ (6.7.5) | **geprüft am 2026-12-19:** Der Kern trennt die Fälle schon. Ausfall ohne DQ → schlechteste Wertung, regulärer Platz. Nur bei DQ → Status D ohne Platz (F4) | F4-Kommentar in `annahmen.h` auf die Disqualifikation beschränkt; neuer Test `tst_auswertung::endrundeGanzAusgefallenVsDisqualifiziert`. **Geändert am 2026-12-30:** Ist die Endrunde die erste Runde und hat das Paar die Fläche nicht betreten, ist es nie gestartet (`tst_auswertung::direkteEndrundeOhneAngetretene`) |
| – | Nutzerentscheidungen F1, F2, F7a | **regelkonform umgestellt am 2026-12-19** (siehe c) | |
| – | Disqualifizierte in der Endrunde (C 19.1) | **umgesetzt am 2026-12-19:** in allen Ergebnisdarstellungen hinter den platzierten Paaren (`endrundenAnzeigefolge`), Plätze unverändert | |

## (d3) Teil B für Druck und Oberfläche (genaue Stellen)

1. **Geschlagene Teilnehmende (C 16.2.2)**
   - In `src/druck/listen.cpp` die Spalte aus `Ergebniszeile::geschlagen` aufnehmen (−1 → „–“):
     - `ergebnisliste()` (ab Z. 1156; Spalten um Z. 1170 und 1199)
     - Aushang „Ausgeschiedene“ (Spalten um Z. 283 und 342)
     - Siegerliste/Gesamtergebnis (um Z. 696)
2. **Kreuzvorgabe nach Datum:** Die Aufrufe `schlageRundenfolgeVor(paare)` in `src/druck/listen.cpp:1070` und `src/app/runden.cpp:390` rechnen ohne Datum mit der Tabelle 2027. Für Altturniere `t.datum` übergeben (`schlageRundenfolgeVor(paare, true, t.datum)`).
3. **Schrittbegrenzung:**
   - Eingabe „Verwarnung / Disqualifikation wegen Schrittbegrenzung“ je Paar und Runde in `src/app/ablaufseite.cpp` (neben dem Ausfall-Dialog). Dafür `setzeSchrittvermerk`/`entferneSchrittvermerk` verwenden.
   - Hinweise aus `pruefeSchrittbegrenzung` anzeigen.
   - Den Dialog nur anbieten, wenn eine Kontrolle möglich ist (`schrittkontrolleMoeglich`, 10.1.4).
   - Turnierbericht (`src/druck/unterlagen.cpp`):
     - Vermerke auflisten
     - Anlage „Protokoll der Kontrollkommission“ (10.1.3)
4. **Sieger/Aufsteiger:**
   - Beim Nachmelden in `src/app/checkin.cpp` (um Z. 163 „(nachgemeldet)“) und in der Meldungsmaske `Meldung::sonderstart` wählbar machen. Anzeige: „(mittanzender Sieger)“ bzw. „(Aufsteiger)“.
   - Startliste und Ergebnisliste in `src/druck/listen.cpp` mit Vermerk.
5. **D 2.2:** Vor dem Ändern von TL oder BS `pruefeLeitungswechsel(alt, neu, turnierHatBegonnen(t))` aufrufen, bei Fehler Rückfrage und `vermerke(t, …, "Turnierleitung", …)`. Betroffen:
   - `src/app/ablaufseite.cpp:890/892`
   - `src/app/seiten.cpp:975/982`
6. **Pause:** Den Text liefert `schrittHinweise` schon. Falls die Oberfläche eigene Pausentexte zeigt, auf `pausenvorgabe()` umstellen.
7. **Fundstellen in Texten:** In `src/druck/unterlagen.cpp` und `src/app/ablaufseite.cpp` nach „C 16.1“, „C 16.2“, „C 16.3.1“, „C 17.3“ und „6.5.5“ suchen und nach Tabelle (b2) umstellen. Der Stichrundentext steht in `ablaufseite.cpp:527–540`.
8. **Nach Nutzerentscheidung:**
   - F7a-Text „Veranstalter entscheidet“ in `ablaufseite.cpp:527–540`
   - F2 in `AblaufSeite::wrAusfallDialog` (`ablaufseite.cpp:1318`)
   - F1-Hinweis

### Stand Teil B (2026-12-19)

| Nr. (d3) | Stand |
|---|---|
| 1 Geschlagene | umgesetzt (Druck und Ergebnisansicht; Urkunden bewusst nicht) |
| 2 Kreuzvorgabe | umgesetzt über die Regelwerksfassung der Veranstaltung statt über das Datum (ADR-11 in `docs/architektur/arc42.md`) |
| 3 Schrittbegrenzung | umgesetzt (Eingabe, Hinweise, Ergebnisliste, Turnierbericht mit Anlage) |
| 4 Sieger/Aufsteiger | umgesetzt (Turnierseite, Check-in, Nachmeldung; Listen und Bericht) |
| 5 D 2.2 | umgesetzt (Rückfrage mit Begründung, Vermerk) |
| 6 Pause | umgesetzt über `schrittHinweise`/`pausenvorgabe`; die Oberfläche hat keine eigenen Pausentexte |
| 7 Fundstellen | umgesetzt; seit 2026-12-19 je Fassung (`src/kern/fundstellen.*`) |
| 8 F1, F2, F7a | umgesetzt am 2026-12-19 (siehe c) |
| – Chairperson | Zeile „Chairperson“ im Turnierbericht (C 16.3.3), wenn benannt |
| – Sternchen | umgesetzt am 2026-12-20 (Auslassen, Einfügen, Kreuzvorgabe, Startliste, Hinweise); Setzen nach der DTV-Rangliste seit 2026-12-30 (`esv/esvrangliste.*`) |

### Regelwerksfassung je Veranstaltung (2026-12-19)

- Die Veranstaltung trägt `regelwerk {tso, wdsf}`; das Datum bestimmt nur die Vorgabe (ADR-11). Alle Regeln, die sich zwischen 2026 und 2027 unterscheiden, fragen die Fassung ab.
- Neue Fassung hinzufügen: siehe `docs/regelwerk-quellen.md`, Abschnitt „Neue Regelwerksfassung hinzufügen“.

### Nachtrag in eine ausgeloste erste Runde (2026-12-29)

Ein Paar kommt nach der Auslosung dazu, durch Nachmeldung oder verspäteten Check-in. Die gelesenen Teile der TSO regeln diesen Fall nicht ausdrücklich, sie enthalten auch kein Verbot. `src/kern/nachtrag.*` hält sich an diese Stellen:

| Fundstelle | Folge für den Nachtrag |
| --- | --- |
| C 12.4 | Ob das Paar starten darf, entscheidet das Programm nicht. Es behandelt nur Paare, die beim Check-in schon zugelassen wurden. |
| F I 6.5.3.1 | Gruppen möglichst gleich groß, je Tanz ausgelost. Nutzerentscheidung vom 2026-12-29: Das Paar tanzt in jedem Tanz in der letzten Gruppe mit, neu gelost wird nicht. Die Auslosung der anderen bleibt gültig. Die letzte Gruppe kann dadurch um mehr als ein Paar größer sein als die übrigen. Liegt sie über der Höchstzahl der Fläche, warnt das Programm und lässt es zu. |
| F I 6.5.4.6 | Die Kreuzvorgabe hängt an der Paarzahl und zieht mit, außer sie wurde von Hand gesetzt. Beginnt das Turnier mit der neuen Zahl mit einer anderen Runde (sechs auf sieben Paare), wird neu angelegt statt nachgetragen. |
| F I 6.5.1.5 | Der Start ist erfolgt, wenn das Paar zum ersten Tanz die Fläche betritt. Läuft die Runde, nimmt das Programm niemanden mehr auf und verweist an die Turnierleitung. |
| WDSF, Zertifizierung 5.3 (`anforderungen-wdsf.md`, Nr. 31) | Auch bei festen Gruppen nach Startnummer kommt das Paar in die letzte Gruppe, gleich welche Nummer es hat. Die übrigen verschieben sich nicht. |

Die WDSF erlaubt nach Ermessen, ein verspätetes Paar nur den letzten Tanz der ersten Runde tanzen zu lassen (HB 1.14). Das ist nicht gebaut und steht in `offene-punkte.md`. Dass die letzte Gruppe ohne neues Los der TSO genügt, ist unsere Auslegung, keine Auskunft des DTV.

## (e) Offene Fragen an den Nutzer

1. **Zertifizierung (C 16.1.1/16.1.2):** Soll das Programm beim DTV zertifiziert werden? Ohne Zertifikat ist es für DTV-Turniere nicht zulässig. Die TSO nennt keine technischen Anforderungen. Ein Entwurf von 2017 liegt vor und ist abgeglichen: `docs/anforderungen-dtv.md`; welche Fassung gilt, ist offen.
2. **F2 (WR-Ausfall):** Ersatz ab der nächsten Runde widerspricht D 8.2. Möglichkeiten:
   - (a) Ersatz nur, wenn eine Chairperson ihn einsetzt (D 6.2), sonst weiterwerten
   - (b) nur weiterwerten
   - (c) wie bisher, mit Warnung „nicht TSO-konform“
   - Entschieden: 2026-12-19 (a), 2026-12-29 geändert: ohne Chairperson Warnung statt Sperre (Abschnitt c, F2)
3. **F4 für „ganz ausgefallen“:** Soll ein in der Endrunde ganz ausgefallenes Paar (kein DQ) nach 6.7.5 regulär einen Platz bekommen (schlechteste Wertung in jedem Tanz)? Bei DQ bleibt es nach C 19.1 bei „ohne Platz, Platz bleibt unbesetzt“. **Entschieden am 2026-12-30:** Ja, wenn es in einer früheren Runde getanzt hat. Hat es keinen einzigen Tanz getanzt (direkte Endrunde), ist es nicht angetreten: kein Platz, zählt nicht zum Starterfeld. Gilt für Paare, Solo und Duo beim DTV und bei der WDSF.
4. **Aufstiegskern und ESV-Felder:** Die ESV rechnet ab 2027 allein (E 8.3.1). Was soll die ESV-Datei in `punkte`/`platzierungen`/`punkteGesamt` enthalten: leer, 0 oder weiter berechnet? Soll der optionale Kern auf die Regel 2027 (Grundpunkt, Faktor 2, Anhang 5 neu) umgestellt oder als „nur bis 2026“ eingefroren werden?
5. **Rundenfolge ab 97 Paaren:** Die Tabelle nennt nur die ersten beiden Zwischenrunden (z. B. 80 → 60). Danach verlangt 6.5.4.1 mindestens die Hälfte, und bevorzugt sind 48–24–12–6. Die TSO sagt nicht, wie es weitergeht (z. B. 60 → 30 oder 60 → 48). Vorschlag: der TL entscheidet, das Programm schlägt die nächstkleinere Zahl der bevorzugten Folge vor, die die Hälfte-Regel erfüllt. Für kleine Turniere ohne Belang. **Rückmeldung Johannes Koch vom 2026-12-30:** 97 → 80 → 48 → 24 → 12 → 6 (umgesetzt für 97 bis 113 Paare), 193 bis 241 Paare 144, 242 bis 288 Paare 192, Kombination höchstens vier Runden. Am 2026-12-31 bestätigt: 114 bis 143 Paare 96, 60, 48; die zweite Kreuzvorgabe 96 über 192 Paaren nimmt er ebenfalls an.
6. **Regionalmeisterschaft:** F I 4.6 hat keine Rang-Tabelle, 7.1.6.1 nennt RM aber bei den Turnieren mit doppelten Aufstiegspunkten. Als I. Ordnung führen?
7. **Kombination:** (Kombinierte Turniere und die errechnete Kombination 6.8.3.2 sind umgesetzt.) Soll auch der Pilot „Basic Kombination“ D/C (Anhang 8, auch als OT möglich) unterstützt werden (getanzt, und errechnet für die C-Klasse)?
8. **Equality-Paare (Anhang 8, Pilot bis 31.12.2027):** Sollen DVET-Paare (zwei Frauen oder zwei Männer, ohne Aufstiegswertung) bei OT erfassbar sein? Die ESV-Umsetzung beschreibt der DTV laut TSO noch.
9. **Sternchen ab 18 Paaren (4.2.4.1, 4.4.4.1):** Nur bei DM/RLT relevant. Werden diese Turnierformen überhaupt angeboten?

### Recherche DTV-Webseite und TSO-Wortlaut (2026-12-20)

Quellen: TSO 2027 (PDF Stand Dezember 2026), TSO Stand Juni 2022 (tanzsport.de), öffentliche Seiten von tanzsport.de. `esv.tanzsport.de` war nicht abrufbar. Durchführungsbestimmungen oder eine ESV-Schnittstellenbeschreibung sind öffentlich nicht zu finden.

- **F I 6.6 Sonderstart:** Die Ziffer gewährt ein Recht, in der höheren Klasse zu starten, und verlangt den Vermerk (C 16.3.4). Eine Pflicht, das Paar aus dem niedrigeren Turnier zu nehmen, steht dort nicht.
  - Folge: Der Hinweis `sonderstartDoppelmeldungen` (nur Hinweis, keine Sperre) passt.
- **Sternchen, Kreuzvorgabe ≤ 6 (STERN-5):** Ungeregelt. F I 6.5.4.7 sagt nur „reduziert sich um die Anzahl“, und ein Entscheider ist nicht genannt.
  - Rückmeldung Johannes Koch vom 2026-12-30: Die Zwischenrunde wird immer getanzt. So umgesetzt.
  - Rückmeldung Johannes Koch vom 2026-12-31 (STERN-2, STERN-6): Veröffentlichte Sterne gelten auch, wenn weniger als 18 Paare starten; bei Gleichstand an der Grenze bekommen alle zwei Sterne. Bis 12 Paare gibt es keine Zwischenrunde, dort tanzen alle ab der ersten Runde.
  - 4.2.4.2–4.2.4.4 bestätigen STERN-4: Veröffentlichung am Vortag bis 20 Uhr, die Meldezahl zu diesem Zeitpunkt ist verbindlich, Nachrücken nach Rangliste.
- **Beschluss bei geteiltem Platz 3 (AdB1):** Ungeregelt. Die TSO schreibt bei LM „die ersten drei Paare“ und beim DC „Plätze 1 bis 3“.
  - Rückmeldung Johannes Koch vom 2026-12-30: Bei der LM entscheidet der LTV, beim DC sollten beide aufsteigen, im Zweifel fragt das Programm. So umgesetzt.
- **DC-Pflichtaufstieg (AdB6):** Wie er erfasst wird, ist nicht beschrieben.
  - Das Änderungsprotokoll einer anderen Turniersoftware (2016) sagt, manuelles Eintragen von Aufsteigern sei nur bei LM möglich, als „Beschluss“-Aufstieg. Das spricht dafür, dass die ESV den DC-Aufstieg selbst führt.
  - Der Hinweis ohne Sperre bleibt.
- **Solo/Synchro Duo:** F Teil III 76.2.4 (in der Aufgabe als „F II“ bezeichnet; das PDF nennt Solo/Synchro Duo „F Teil III“, Teil II ist Teacher&Student) bestätigt dieselbe LM-Regel ohne DC-Teil, dazu 76.2.4.2 Sofort-Wirksamkeit und 76.2.4.3 LTV-Ersatzbestätigung.
  - Umgesetzt am 2026-12-20 (Schlüssel `aufstiegDurchBeschlussSolo`, Test `tst_beschluss::soloLmAUndDuoLmC`). Die ESV-Datei schreibt `aufstieg` für Solo/Duo auf demselben Weg wie für Paare.
- **TSO 2026:** Den Aufstieg durch Beschluss gab es schon in der TSO 2022 (F I 7.2.3, gleicher Inhalt). Neu in 2027 sind nur die eigene Ziffer, die Sofort-Wirksamkeit und die Ersatzbestätigung durch den LTV.
  - Am 2026-12-20 in der Projektquelle für 2026 bestätigt (Online-TSO 2026, `tso.turnierprotokoll.de/tso_f.htm`, siehe `docs/regelwerk-quellen.md`):
    - F I 7.2.3 „Zusätzlich gelten folgende Aufstiegsmöglichkeiten“: LM A die ersten drei Paare, LM D/C/B Endrundenteilnehmer, jeweils nach Beschluss des LTV; DC Hgr A Std/Lat Plätze 1–3 müssen aufsteigen.
    - F III 76.2.3: dieselbe LM-Regel für Solisten / Synchro Duos.
    - Keine Sofort-Wirksamkeit, keine LTV-Ersatzbestätigung.
  - Die Sperre unter 2026 ist aufgehoben: `dtv-tso-2026.json` nennt `aufstiegDurchBeschluss` = F I 7.2.3 und `aufstiegDurchBeschlussSolo` = F III 76.2.3. Hinweise auf 7.2.4.3/7.2.4.4 und D 5.5.6 entfallen unter 2026.
- **ESV-Felder `sterne`, `aufstieg`:** Keine öffentliche Beschreibung. Ansprechpartner laut DTV-Seiten: ESV-Support.
- **Zertifizierung:** Öffentlich nur C 16.1.1/16.1.2 (Erteilung durch die DTV-Geschäftsstelle) und eine DTV-Meldung von 2015 zu den damals zertifizierten Programmen. Den Anforderungskatalog führt die ESV-Seite (`esv.tanzsport.de/projekt/zertifizierung`, Version 1.6.1 laut Suchtreffer, von hier nicht abrufbar); den Entwurf 2.0.0 von 2017 wertet `docs/anforderungen-dtv.md` aus.

## Methode, Grenzen

- Text mit `pdftotext -layout` gewonnen. Gezielt gelesen:
  - Glossar (S. 10–12), C 11–21 (S. 19–24), D vollständig (S. 25–31), E 4.3–9 (S. 35–37)
  - F Teil I vollständig (S. 38–66; 4.x nur Tabellenköpfe und Turnierrang)
  - Anhang 2 (S. 201–215: Regeltext 1–7d, 11 vollständig, Regeln 8–10 nur Überschriften und Beispielköpfe)
  - Anhang 4 (S. 325), Anhang 5 (S. 326–335), Anhang 8 (S. 347–349, 354 f.)
- Volltextsuche über das ganze PDF (Silbentrennung entfernt) nach Nachrücken, Redance, Hoffnungsrunde, Signatur, Ausfall, Verletzung, Check-in, Anwesenheit, Gruppengröße.
  - Für Einzel Paartanz ohne weitere Treffer.
  - Eigene Vorgaben an digitale Wertungsgeräte, Signaturen oder Ersatzverfahren bei Geräteausfall: **nicht gefunden.** Erwähnt sind digitale Wertung nur in C 16.6.2 und F I 6.5.3.2, Software nur im Glossar, in C 16.1, D 5.5.5/5.5.6 und F I 10.2.
- Nicht oder nur überflogen: Teile A, B, C 1–10, E 1–4, F Teil II (Teacher&Student, S. 67), F Teil III (Solo/Synchro Duo), G, H, I, J, K, L, M, N, O, P, Anhang 1, 3, 6, 7 und Anhang 8 Breitensport (S. 350–353).
- Skating-Beispiele: A, B, C, D und E Zeile für Zeile mit `tests/tst_skating.cpp` verglichen (gleich); F–P nicht vollständig verglichen (mehrspaltige Tabellen, maschineller Vergleich unzuverlässig).

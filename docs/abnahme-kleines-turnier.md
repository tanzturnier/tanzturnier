# Abnahme: kleines DTV-Einzelturnier (Papierwertung, ohne ESV-Versand)

Messlatte für „100 %": ein offenes DTV-Einzelturnier Standard oder Latein (Turnierform OT, I. Ordnung), Papierwertung, ein Turnierbüro, ohne ESV-Kommunikation, vom Anlegen bis zum Abschluss regelgerecht nach TSO 2026 (https://tso.turnierprotokoll.de/, gelesen 2026-12-19).

Zeilenweise geprüft am 2026-12-19 gegen das Arbeitsverzeichnis (nicht committet). Belege wurden im Code nachgesehen (grep in `src/`, `tests/`, `src/app/demo.cpp`), nicht aus Berichten übernommen. Testnamen = QtTest-Funktion (`Datei::Funktion`), „Selbsttest" = `src/app/demo.cpp` (Oberfläche, Qt offscreen, Aufruf `--selbsttest`). Die Oberfläche (`src/app`, HTML-/ESV-Anbindung, Digis) wird parallel weiterentwickelt; Zeilen dazu geben den **Stand zum Prüfzeitpunkt** wieder. Automatisierte Prüfung ersetzt keine Abnahme bei einem echten Turnier.

Stände: **erfüllt** (mit Beleg) · **teilweise** (was fehlt, steht dabei) · **offen** · **entfällt**

## Anforderungen

| # | Anforderung | TSO | Stand | Beleg |
|---|---|---|---|---|
| | **Vorbereitung** | | | |
| 1 | Veranstaltung anlegen (Titel, Datum, Ort, Veranstalter, Ausrichter) | C 15.1.1 | erfüllt | Selbsttest `stammdatenTest`; `tst_speicher::rundreiseJson` |
| 2 | Turnier anlegen: Startgruppe, Startklasse, Turnierart, Turnierform | F I 1.1, 2.1, 3.1, 4.8 | erfüllt | `src/app/seiten.cpp` (Auswahlfelder); `tst_stammdaten::turnierDuplizieren` |
| 3 | Tänze je Startklasse vorbelegen (D ohne Wiener Walzer / Paso Doble, E ein Tanz) | F I 3.2 | erfüllt: Vorbelegung beim Anlegen, beim Klassenwechsel und beim ESV-Import; eine Abweichung meldet der Schritt Prüfung | `kern/stammdaten.cpp` `vorlageTurnier`, `wechsleStartklasse`; `kern/ablaufhinweise.cpp` `schrittHinweise` (`taenzeFuer`), Daten `regelwerk/dtv-tso-*.json`; `tst_speicher::regelwerkErgaenzungen`, `tst_eklasse` |
| 4 | Zulässige Startklassen je Startgruppe prüfen | F I 2.1, 4.8 | teilweise: Hinweis im Schritt Prüfung, keine Sperre bei der Eingabe | `kern/ablaufhinweise.cpp` `schrittHinweise` (`klasseZulaessig`) |
| 5 | Turnierrang I./II. Ordnung je Turnierform | F I 4.2–4.15 | entfällt (ab 2027 rechnet die ESV) – nur für Aufstiegspunkte nötig; Lader und Kern bleiben | `tst_speicher::aufstiegstabelleLaedt`, `turnierrangImTurnier` |
| | **Meldung, Check-in, Startnummern** | | | |
| 6 | Starter und Meldungen erfassen, Nachmeldungen kennzeichnen | C 12.4 | erfüllt | Selbsttest `stammdatenTest`, `checkinTest` (Nachmeldung als Entwurf); `tst_checkin::nachmeldungNachEinstellung` |
| 7 | Check-in: anwesend / entschuldigt / unentschuldigt | C 12.5 | erfüllt | `tst_checkin::anwesenheitJeTurnier`, `::bereichNachTagOderTurnier`, `::schnellsucheEinFeld`; Selbsttest `checkinTest` |
| 8 | Unentschuldigtes Fehlen als Verstoß für den Turnierbericht vormerken | C 12.5, 16.2 | erfüllt | `src/druck/unterlagen.cpp` (Zählung im Turnierbericht), `src/druck/listen.cpp` |
| 9 | Startnummern vergeben und drucken | – (keine TSO-Vorgabe) | erfüllt | `tst_stammdaten::startnummernEinheitlich`, `::startnummernJeTurnier`; `tst_druck::turnierunterlagen`; Selbsttest „Speichern und Startnummer drucken" → Vorschau |
| 10 | Startliste / Turnierprogramm mit Turnierleitung, WR, Paaren und Vereinen | C 15.1.1–15.1.4 | erfüllt | `tst_druck::pdfStartlisteMitUmbruch`, `::veranstaltungslisten` |
| 11 | Turnierbeginn nur vorverlegen, wenn alle startbereit | C 17.1 | erfüllt als Hinweis (früherer Beginn und offene Anwesenheit werden im Schritt Check-in angezeigt) | `tst_auswertung::fruehererBeginnWirdAngezeigt`; `kern/ablaufhinweise.cpp` |
| | **Turnierleitung und Wertungsgericht** | | | |
| 12 | Turnierleiter und Beisitzer benennen | D 2.1 | erfüllt | `tst_auswertung::pruefungSperrtOhneTurnierleiter`; Hinweis „Kein Beisitzer benannt" in `schrittHinweise` |
| 13 | Turnierleiter/Beisitzer während des Turniers nicht auswechseln | D 2.2 | erfüllt: nach Turnierbeginn Wechsel nur nach Rückfrage mit Begründung (leer = Abbruch), Vermerk „Turnierleitung“ im Turnierbericht; auf der Turnierseite und im Ablauf | `app/seiten.cpp` `leitungswechselBestaetigt` (`pruefeLeitungswechsel`, `turnierHatBegonnen`); Selbsttest „Leitungswechsel nach Beginn …“ |
| 14 | WR-Zahl je Turnierform, nur ungerade, Abweichung nur mit Genehmigung | D 8.1, 8.1.8 | erfüllt (seit 2026-12-19 regelkonform, F1): Prüfpunkt im Schritt Prüfung, Start gesperrt bis „Genehmigung liegt vor“ mit wer/wann, Vermerk im Turnierbericht; zulässige Zahlen je Turnierform aus `regelwerk/dtv-tso-*.json`. Seit 2026-12-29 sperrt eine zu kleine Zahl bei DM, DC, RLT und DM Solo ganz (D 8.1.1, 8.1.2 ohne Genehmigung). Eine gerade Zahl sperrt im Einzel nicht: Sie ist eine Warnung, „Trotzdem beginnen“ bleibt möglich | `tst_sonderfaelle::wertungsgerichtAnzahl`, `::wertungsrichterzahlGenehmigung`; `tst_auswertung::wertungsrichterzahlSperrtStart`; `tst_speicher`; Selbsttest |
| 15 | Höchstens einmal zwei WR eines Vereins (ab 5 WR), Verein ohne Starter | D 8.3.3 | erfüllt als Prüfhinweis im Schritt Prüfung | `tst_sonderfaelle::wertungsgerichtVereine`; `schrittHinweise` → `pruefeWertungsgericht` |
| 16 | WR tanzt am selben Tag nicht selbst | D 11.10 | erfüllt als Prüfhinweis im Schritt Prüfung | `tst_sonderfaelle::wertungsrichterTanztSelbst`; `wertungsgerichtslage` |
| 17 | Ersatz-WR bei Turnierbeginn eintragen | D 4.4 | erfüllt | Zuordnung je Turnier/Runde (`effektiveWertungsrichter`); `tst_stammdaten::wertungsrichterUmstellen` |
| 18 | WR fällt während des Turniers aus | D 8.2, D 4.4, D 6.2 | erfüllt (seit 2026-12-19 regelkonform, F2): Weiterwerten mit den verbliebenen (Hinweis bei gerader Zahl / unter Minimum / unter Soll); Ersatz vor Beginn durch TL, nach Beginn als bestätigte Entscheidung der Chairperson mit Begründung; ist keine benannt, mit Warnung und der Angabe, wer entschieden hat (seit 2026-12-29, vorher gesperrt); auch als Tausch ohne Ausfall; Vermerk im Turnierbericht | `tst_sonderfaelle::wertungsrichterFaelltAus`, `::ersatzwertungsrichter`; `tst_auswertung::ersatzwertungsrichterAbNaechsterRunde`; Selbsttest; `src/app/ablaufseite.cpp` `wrAusfallDialog` |
| | **Rundenablauf und Auslosung** | | | |
| 19 | Rundenfolge und Kreuzvorgabe aus der Paarzahl, General Look bis 6 Paare | F I 6.5.1, 6.5.4.6 | erfüllt | `tst_rundenablauf::rundenfolge`, `::kreuzvorgabe`, `::endrundeOhneGeneralLook`; Selbsttest `ablaufTest` (7 und 14 Paare) |
| 20 | Qualifikation bei Gleichstand: alle Schnitte mit Bewertung, Wahl des Turnierleiters prüfen | F I 6.5.4.1–6.5.4.5, D 4.5 | erfüllt | `tst_rundenablauf::gleichheitAmTeilerAlleKommenWeiter`, `tst_sonderfaelle::gleichstandAmTeiler`; Selbsttest 14 Paare |
| 21 | Qualifizierte schriftlich bekanntgeben | C 16.2.1, D 4.5.4 | erfüllt | `tst_druck::qualifizierteUndAusgeschiedene` |
| 22 | Gruppen je Tanz auslosen, ab 96er-Runde für alle Tänze (wählbar, nicht automatisch) | F I 6.5.3 | erfüllt | `tst_rundenablauf::jeTanzNeuGemischt`, `::auslosungDerRunde`, `::jedesPaarGenauEinmalJeTanz` |
| 23 | Vorhandene Auslosung nicht stillschweigend ersetzen, externe Auslosung übernehmen | – (Nutzervorgabe) | erfüllt | `tst_rundenablauf::externeAuslosung`; Selbsttest „abgelehntes Neulosen lässt Auslosung unverändert" |
| 24 | Pause zwischen Runden (10 Minuten Pflicht bei DM/DC/RLT, sonst Empfehlung; 5 nach General Look) | F I 6.5.1.4, 6.5.5 | teilweise: Hinweis im Schritt Rundenermittlung nach Fassung der Veranstaltung; keine Zeitplansteuerung | `kern/auswertung.cpp` `pausenvorgabe`, `kern/ablaufhinweise.cpp` `schrittHinweise`; `tst_auswertung` |
| | **Wertungseingabe** | | | |
| 25 | Kreuze je WR und Tanz eingeben (Papierzettel) | F I 6.7.4 | erfüllt | Selbsttest `ablaufTest` (Tastatureingabe, Tanzwechsel); `tst_auswertung::siebenPaareVonPruefungBisEnde` |
| 26 | Kreuzzahl je WR und Tanz gegen die Vorgabe prüfen | F I 6.7.3 (D 5.6) | erfüllt als Warnung, Zettel wird wie abgegeben gewertet (F11) | `tst_sonderfaelle::kreuzzahlJeWertungsrichter` |
| 27 | Endrundenplätze eingeben und auf Vollständigkeit prüfen | F I 6.7.5, Anhang 2 | erfüllt | `tst_skating::pruefeEndrunde`; Selbsttest `ablaufTest` |
| 28 | Lift „L": Endrunde wie schlechteste Wertung, Mehrheit → Disqualifikation | F I 6.7.2 | erfüllt (Rechnung nur Endrunde, F6; am Digi in jeder Runde wertbar) | `tst_sonderfaelle::lift`, `tst_auswertung::endrundeMitAusfallUndLift`, `tst_digi::liftInDerVorrunde`, `tst_digi::liftInDerEndrunde` |
| | **Auswertung** | | | |
| 29 | Kreuzsummen und Reihenfolge | F I 6.8.1 | erfüllt | `tst_vorrunde::*` |
| 30 | Skating Regeln 5–11 | F I 6.8.2, Anhang 2 | erfüllt | `tst_skating::*` (TSO-Beispiele, Zufallsvergleich) |
| 31 | Gleichstand nach Skating als geteilter Platz („2.–3.") | F I 6.8.4 | erfüllt im Kern | `tst_gesamtergebnis::endrundeDreifachGeteilt`, `::platzTexte` |
| 32 | Plätze der Ausgeschiedenen je Runde mit Platzbereich | C 16.2.2, F I 6.8.1 | erfüllt | `tst_rundenablauf::ausgeschiedeneMitPlatzbereich` |
| 33 | Gesamtergebnis über alle Runden inkl. Status D | F I 6.8, C 19.1 | erfüllt; Disqualifikation nur mit erfundenen Fällen geprüft | `tst_gesamtergebnis::*` |
| | **Sonderfälle** | | | |
| 34 | Paar tritt zu Runde/Tanz nicht an oder bricht ab (Kreuzrunde) | F I 6.7.4 | erfüllt im Kern und Ablauf; manuelle Dialogprüfung offen | `tst_sonderfaelle::ausfallKreuzrunde`, `tst_auswertung::ausfallLaesstTurnierAusfallen` |
| 35 | Paar tritt zu Tanz nicht an oder bricht ab (Endrunde) | F I 6.7.5 | erfüllt (F3) | `tst_sonderfaelle::ausfallEndrundeEinPaar`, `::ausfallEndrundeZweiPaare`; Selbsttest Aufgabe ab drittem Endrundentanz |
| 36 | Disqualifikation mit Begründung, Status D, ans Ende der Runde | C 19.1, 19.2 | erfüllt nach Festlegung F4; Anzeige seit 2026-12-19 in Druck, Ergebnisansicht und HTML hinter den platzierten Paaren (`tst_auswertung::endrundenAnzeigefolgeDisqualifiziertHinten`); Fund A1 (möglicher leerer 1. Platz) offen | `tst_gesamtergebnis::disqualifikationInEndrundeBleibtLetzter`, `::disqualifikationInVorrunde` |
| 37 | Qualifiziertes Paar tritt zur nächsten Runde nicht an: Nachrücken? | – | erfüllt (Platz bleibt frei, F5) | `tst_auswertung::nachrueckenBietetNaechstplatzierteAn` |
| 38 | Stichrunde bei Meisterschaftsqualifikation (beim OT nicht einschlägig) | F I 6.5.6 | erfüllt (2026-12-19): Ansetzen im Ergebnis-Schritt („Stichrunde Meisterschaftsqualifikation …“, sichtbar bei eingetragenen Meisterschaftsplätzen), Erfassung, Skating, Berechtigung, geteilter Platz bleibt (6.5.6.4); Zettel und Wertung über die Vorschau; Abschnitt im Turnierbericht. Ebenso Stichrunde um Platz 1 (Anhang 2 Regel 11) | `tst_auswertung::stichrundenImTurnier`, `tst_gesamtergebnis::stichrundeEntscheidet`, `tst_druck::verfuegbarkeit`, Selbsttest „Ablauf: Stichrunde …“ |
| 38a | Hoffnungsrunde und gesetzte Paare im Gesamtergebnis | – | teilweise: Kern-Test vorhanden | `tst_auswertung::hoffnungsrundeUndGesetztePaare` |
| | **Ausdrucke und Unterlagen** | | | |
| 39 | Wertungsrichterzettel | D 5.5.4 | erfüllt | `tst_druck::wrZettelKreuzrunde`, `::wrZettelEndrunde` |
| 40 | Aushang der Ausgeschiedenen nach jeder Runde | C 16.2.2 | erfüllt | `tst_druck::qualifizierteUndAusgeschiedene`, `::ausgeschiedeneOhneKreuze` |
| 41 | Wertungstabellen zur Einsicht nach dem Turnier | C 16.2.2 | erfüllt | `tst_druck::wertungstabelleInhalt`, `::wertungenKreuzrunde` |
| 42 | Ergebnisliste | D 5.5.5 | erfüllt | `tst_druck::ergebnislisteStimmtMitSkating`, `::pdfErgebnisliste` |
| 43 | Statusinformation für Teilnehmende (Platz, Zahl der geschlagenen Teilnehmenden) | C 16.2.2 | erfüllt: Platz und Spalte „Geschl.“ in Ergebnisliste, Aushang der Ausgeschiedenen, Startliste mit Ergebnis, Ergebnisansicht; Punkte/Platzierungen rechnet ab 2027 die ESV | `tst_druck::ergebnislisteStimmtMitSkating`, `::qualifizierteUndAusgeschiedene`; Selbsttest `vergleiche` |
| 44 | Turnierbericht: Vorkommnisse, Verstöße, Entscheidungen des Turnierleiters mit Begründung, Verwarnungen von WR | C 16.3.2, D 11.8 | erfüllt (einfacher Bericht mit Vorkommnissen und Ablaufvermerken) | `tst_sonderfaelle::vermerkUndTurnierbericht`; `src/druck/unterlagen.cpp` |
| 45 | Unterschriften von Turnierleiter und Beisitzer auf den Unterlagen | D 7.2 | erfüllt als Bestätigung in der Abschlussliste; Unterschrift selbst auf Papier | `kern/abschluss.cpp`; Selbsttest „offene Unterlagen verhindern Abschluss" |
| 46 | Wertungszettel binnen drei Tagen einsenden (Erinnerung/Checkliste) | C 16.6.1 | erfüllt als Abschlusspunkt | `kern/abschluss.cpp`; `tst_sonderfaelle::abschlussVollstaendig` |
| 46a | **Urkunden** (auch auf Vordruck) | – | erfüllt (Dialog, Vorschau, Vordruck-Lage), kein Autodruck | `src/druck/urkunden.cpp`; `tst_druck::turnierunterlagen` (Auswahl, Vordruck); Selbsttest Druckmenü über Vorschau |
| 46b | **Startnummern** drucken (Satz und Einzelnummer beim Check-in) | – | erfüllt | `tst_druck::turnierunterlagen`; Selbsttest „Speichern und Startnummer drucken" |
| 46c | **Check-in** veranstaltungsweit (Suche, je Tag/Turnier) | C 12.5 | erfüllt | `tst_checkin::*`; Selbsttest `checkinTest` (nicht modal, Veranstaltungswechsel) |
| 46d | **Unterlagenpaket** (Deckblatt, Bericht, Ergebnisliste … in einer Vorschau) | C 16.3 | erfüllt | `unterlagenpaket` in `src/druck/druck.h`; `tst_druck::turnierunterlagen`; Menüpunkt in `ablaufseite.cpp` |
| 46e | **HTML-Export** der Ergebnisse | – | erfüllt (Stand zum Prüfzeitpunkt) | `tst_html::*` (Platzierungen wie Kern, Datenschutz, nur Geänderte); Selbsttest `exportTest` (Menü, Ablauf-Knopf, Ordnerwarnung) |
| 46f | **ESV-Ergebnisdatei** erzeugen (Versand ausgenommen) | ESV-Schnittstelle | erfüllt für Datei erzeugen (Stand zum Prüfzeitpunkt); Disqualifikation als Fehler gemeldet | `tst_esv::vollstaendigesTurnierGegenSchema`, `::endrundentabelleWieAuswertung`, `::ausfallmeldung`; Selbsttest `exportTest` (Dialog, JSON parst) |
| 46g | **Digis** (digitale Wertung) | – | teilweise: gebaut und automatisch geprüft (Kreuz- und Endrunde bis ins Modell, Gerätewechsel); auf echten Geräten im Turnier ungeprüft | `src/server/tst_digi.cpp` (`kreuzrundeBisInsModell`, `endrunde`, `zweitesGeraetNurNachRueckfrage`); Selbsttest `digiTest`; `tests/digi-live.mjs` (nicht in CTest) |
| | **Aufstieg** | | | |
| 47 | Aufstiegspunkte und Platzierungen je Paar (Tabelle als Daten) | F I 7.1, Anhang 5 | entfällt (ab 2027 rechnet die ESV); optionaler Kern bleibt | `tst_aufstieg::*` |
| 48 | „Aufstieg erreicht" mit Startbuchstand als Eingabe | F I 7.2, 7.1.10 | entfällt (ab 2027 rechnet die ESV) | – |
| 49 | Mittanzende Sieger/Aufsteiger in der nächsthöheren Klasse | F I 6.6, 7.1.3, 7.1.5 | entfällt (ab 2027 rechnet die ESV), soweit es um Punkte geht; Meldung in höherer Klasse ist normale Meldung | `kern/aufstieg.h` (ausdrücklich nicht abgedeckt) |
| | **Abschluss und Datensicherung** | | | |
| 50 | Prüfliste „Turnier abschlussfähig" | C 16, D 7.2, F I 6.5.6 | erfüllt | `tst_sonderfaelle::abschlussVollstaendig`, `::abschlussLeer`; Selbsttest „offene Unterlagen verhindern Abschluss" |
| 51 | Speichern im eigenen Format, automatisch | – (Betrieb) | erfüllt | `tst_speicher::*`; automatisches Speichern in `src/app/hauptfenster.*` |
| 52 | Papier-Rückfall bei Rechnerausfall (Blanko-Endrundentabelle) | – (Betrieb) | erfüllt | `Liste::BlankoEndrundentabelle` (`src/druck/druck.h`); `tst_druck::veranstaltungslisten` |
| 54 | Sicherungskopien: zeit- und ereignisgesteuert, zweites Ziel, Wiederherstellen mit Vor-Sicherung | – (Betrieb) | erfüllt | `tst_sicherung::*`; Selbsttest `sicherungTest`; `src/daten/sicherung.*`, `src/app/sicherungsdialog.*` |

**Zählung** (Zeilen 1–53 mit 38a, 46a–46g, ohne Abschnittszeilen; 61 Zeilen): erfüllt 53 · teilweise 4 · offen 0 · entfällt 4 (Stand 2026-12-27; Fundstellen auf TSO 2027 umgestellt).

## Vom Nutzer entschieden

Die Festlegungen stehen in `src/kern/annahmen.h` (entschieden 2026-12-19). Einen Schalter haben nur F4, F10 und F11; die übrigen sind dort als Kommentar festgehalten. Der Turnierbericht listet die Festlegungen nicht auf; er nennt nur einzelne Anwendungsfälle, z. B. Zettel mit abweichender Kreuzzahl (F11) und Entscheidungen, zu denen es einen Vermerk gibt (F1, F2):

- **F1** Weniger Wertungsrichter als vorgesehen (z. B. drei beim offenen Turnier): nur mit Genehmigung (D 8.1.8); Start gesperrt bis zur Bestätigung (geändert 2026-12-19, „Regelkonform umstellen“). → Zeile 14
- **F2** WR fällt aus: Weiterwerten mit den übrigen; Ersatz nach Turnierbeginn durch die Chairperson (D 6.2, D 8.2), ohne sie mit Warnung und Angabe, wer entschieden hat, vor Beginn durch den TL (D 4.4); gilt für TSO 2026 und 2027 (geändert 2026-12-19 und 2026-12-29). → Zeile 18
- **F3** Zwei Ausfälle im selben Endrundentanz: beide erhalten den letzten Platz. → Zeile 35
- **F4** Disqualifiziert oder ganz ausgefallen in der Endrunde: „bleibt Letzter" – mit Vermerk am Ende, Plätze der übrigen wie gerechnet (kein Aufrücken, keine Neuauswertung). Offener Fund A1 in `docs/pruefung-regelkern.md`. → Zeilen 33, 36
- **F5** Nachrücken: Beim DTV rückt niemand nach, der Platz bleibt frei (Rückmeldung Johannes Koch vom 2026-12-30). → Zeile 37
- **F6** Lift rechnet nur in der Endrunde; Kreuze in Vor-/Zwischenrunden bleiben wie gegeben. → Zeile 28
- **F7a** Gleichstand um Platz 1: geteilter Platz als Vorgabe; nach TSO 2027 entscheidet der Veranstalter über Stichrunde oder geteilten Platz (Anhang 2 Regel 11), unter TSO 2026 Text wie bisher (geändert 2026-12-19). → Zeilen 31, 38
- **F10** Nur anwesende Paare gehen in die erste Runde. → Zeile 7 (`tst_auswertung::nurAnwesendeInErsteRunde`)
- **F11** Falsche Kreuzzahl: Warnung, Wertung wie abgegeben. → Zeile 26
- **Kein Autodruck**, keine Autodruck-Profile; jede Liste über die Vorschau. → Zeilen 46a, 46b
- **Keine eigene Aufstiegsberechnung**: ab 2027 rechnet die ESV. → Zeilen 5, 43, 47–49

## Was für ein kleines Turnier noch fehlt (nach Wichtigkeit)

1. Probelauf mit echten Personen am echten Turnier (Turnierbüro, Papierzettel, Aushänge), inklusive manueller Bedienung aller Sonderfall-Dialoge (Ausfall, Disqualifikation, Nachrücken, WR-Ausfall).
2. Fund A1 / F4 fachlich klären: Disqualifikation in der Endrunde kann einen leeren 1. Platz erzeugen; kein Vergleichsfall im Altmaterial.
3. ~~Zeile 13: Änderung von Turnierleiter/Beisitzer nach Turnierbeginn abfangen.~~ Erledigt.
4. ~~Zeile 3: Tänze beim Anlegen aus dem Regelwerk vorbelegen.~~ Erledigt. Zeile 4 früher prüfen.
5. ~~Zeile 18: Ersatz-WR ab nächster Runde direkt im Ablauf bedienbar machen.~~ Erledigt 2026-12-19 (regelkonform über die Chairperson).
6. Druck auf echten Druckern und das Windows-Paket auf einem fremden Rechner prüfen.
7. Für Meisterschaften (nicht OT): Stichrundenwertung in der Oberfläche ist seit 2026-12-19 vorhanden (Zeile 38); Gleichstand über den Meisterschaftsplatz in der Endrunde bleibt Frage an den DTV. Digis mit echten Geräten nur, falls digital gewertet werden soll (Zeile 46g).

## Ausgenommen (ESV-Kommunikation, nicht mitgezählt)

- C 16.3.1: Ergebnisse binnen 12 Stunden im ESV-Portal bereitstellen (Datei erzeugen ist Zeile 46f; der Versand ist ausgenommen)
- D 7.1: Bestätigung durch Turnierleitung im ESV binnen 24 Stunden
- D 5.1.1: ID-Karten mit den vom ESV übermittelten Startdaten abgleichen
- C 12.6: Startbuchdaten aus dem ESV
- F I 7.1.11: vom ESV-System erkannte Aufstiegschance
- F I 10.2: ESV-Vermerke zu Schrittbegrenzung

## Nicht Aufgabe der Software (nicht mitgezählt)

- D 8.3.4, 8.3.5: Verwandtschaft von WR (keine Daten; Selbstprüfung der WR)
- D 4.3.2, 4.3.3, 5.5.2: Fläche, Musik, Tempi
- D 5.3, Anhang 1: Turnierkleidung
- Redance: in der TSO nicht vorgesehen (Volltextsuche in C, D, F, Glossar, Anhängen 1–8)
- Kombinierte Turniere (F I 6.1, 7.1.7) und Kombination: nicht Teil eines kleinen Turniers
- Mehrplatzbetrieb (mehrere Rechner): nicht nötig für ein Turnierbüro; ungeprüft

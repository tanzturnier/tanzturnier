# Anforderungen des DTV an Turniersoftware, Fassung 2014

Stand: 2026-12-30. Maßgabe neben `anforderungen-esv-2015.md` (ESV, Stufe 2) und `anforderungen-dtv.md` (Entwurf 2017). In eigenen Worten zusammengefasst, gegen den Code gelesen und mit den Szenarien unter `tests/behave/zertifizierung/dtv14/` am gebauten Programm geprüft. Spalte „Test“: was den Punkt prüft; `tests/tst_nachweis.cpp` schlägt an, wenn ein Test fehlt.

## Quelle und Verhältnis zur Fassung 2017

- „Anforderungen zur Zertifizierung von Turniersoftware im DTV“, Stand 07.04.2014, 2 Seiten. Vom Nutzer geliefert; das PDF liegt nicht im Repo.
- Die Fassung 2017 (`anforderungen-dtv.md`) handelt fast nur von der ESV. Diese hier beschreibt Turnierverwaltung, Ergebnisermittlung, Ausdrucke und digitale Wertung. Beide gelten für uns nebeneinander.
- Die Nummern beider Dokumente überschneiden sich, meinen aber Verschiedenes. In Tests und Texten heißt ein Punkt von hier deshalb `dtv14-1.2`, einer von 2017 `dtv-1.2`.
- Zertifikate gibt es getrennt für Einzel, für Formationen und für Solos, Duos und Gruppen, dazu eines für die digitale Wertung.
- Wo sich zwei Unterlagen widersprechen, gilt die neuere (Festlegung des Nutzers vom 2026-12-30). Das betrifft auch die TSO 2027: Aufstiegsplätze und Aufstiegspunkte ermittelt danach nur noch die ESV (E 8.3.1). Punkte, die eine Berechnung im Programm verlangen, stehen deshalb als „gegenstandslos“ da.
- Ob der DTV die Fassung von 2014 noch anwendet, ist nicht bekannt (Fragen unten).

## 1 Turnierverwaltung

| Nr. | Anforderung | Stand | Befund | Test |
|---|---|---|---|---|
| 1.1 | Alle Regeln der TSO für die beantragten Wettbewerbsarten | erfüllt | Einzel, Kombination, Formation und JMC laufen nach TSO 2027, Abgleich in `tso-2027-abgleich.md`. Mannschaftswettkämpfe bietet das Programm nicht an, dafür wird keine Zertifizierung beantragt (Annahme) | `tst_rundenablauf::kreuzvorgabe`, `tst_formation::losungen`, `tst_kombiniert::nichtNachAnhang5` |
| 1.2 | Gleich große Gruppen auslosen: je Tanz neu; fest nach Startnummern; im ersten Tanz gelost und in den anderen gleich | erfüllt | Alle drei Arten wählbar, Vorgabe ist je Tanz neu. Die TSO 2027 F I 6.5.3 sieht das Los vor und lässt die feste Auslosung bei elektronischen Wertungsgeräten entfallen; wer feste Gruppen wählt, muss das beachten | `tst_rundenablauf::auslosungsartenDerWdsf`, `tst_rundenablauf::jeTanzNeuGemischt` |
| 1.3 | Startreihenfolge: vom Programm gelost, von Hand gelost und eingegeben, auf- oder absteigend nach Startnummern | erfüllt | „Startfolge festlegen …“ bei allem, was einzeln vorgetragen wird | `tst_jmc::startfolge`, Selbsttest „Startfolge: absteigend, erste nach hinten verschoben, übernommen und vermerkt“ |
| 1.4 | Disqualifikation nach den Regeln der Wettbewerbsart | erfüllt | je Runde und Tanz, bei Formationen auch wegen verbotener Figuren | `tst_gesamtergebnis::disqualifikationInVorrunde`, `tst_formation::trickDisqualifikationWieJede` |
| 1.5 | Einzel, Solo, Duo, Gruppe: Starter am Ende der Vorrunde aus dem Turnier nehmen | erfüllt | „Nicht angetreten …“ in Wertung und Qualifikation | `tst_auswertung::nachDerVorrundeErsatzlosGestrichen`, `tst_auswertung::nichtAngetreteneNachDerRundeAustragen` |
| 1.6 | Ausdrucke deutsch, für internationale Turniere wahlweise englisch | erfüllt | Sprache je Ausdruck wählbar | `tst_druck::englischeAusdrucke` |
| 1.7 | Gesetzte Paare (Sternpaare) bei Ranglistenturnieren und Deutschen Meisterschaften | erfüllt | Tabelle der TSO 2027 F I 4.2.4 | `tst_rundenablauf::sternchenDmEinstiegZwischenrunde`, `tst_rundenablauf::sternchenZweiSterneAb80` |
| 1.8 | Kreuzvorgabe frei oder nach Turnierform; steht auf dem WR-Zettel | erfüllt | Vorschlag nach Regelwerk, änderbar | `tst_rundenablauf::kreuzvorgabe`, `tst_druck::wrZettelKreuzrunde` |
| 1.9 | Nicht teilnehmende Paare als entschuldigt oder unentschuldigt führen | erfüllt | Check-in | `tst_druck::korrigierteStartliste` |
| 1.10 | Datensicherung (Soll) | erfüllt | von selbst, wahlweise auf ein zweites Laufwerk | `tst_sicherung::anlegenUndPruefen`, `tst_sicherung::zweitesZiel`, `tst_sicherung::wiederherstellen` |

## 2 Ergebnisermittlung

| Nr. | Anforderung | Stand | Befund | Test |
|---|---|---|---|---|
| 2.1 | Ergebnis nach TSO | erfüllt | | `tst_gesamtergebnis::disqualifikationInVorrunde`, `tst_druck::ergebnislisteStimmtMitSkating` |
| 2.2 | Skatingsystem bis einschließlich Regel 11 | erfüllt | gegen das Lehrbuch „The Skating System“ gerechnet | `tst_skating::endrunde` |
| 2.3 | Aufstiegspunkte berechnen, auch nach Anhang 5; keine, wo es keine gibt (S-Klasse) | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV. Der Rechenkern (`kern/aufstieg.h`) ist da und abgeschaltet (ADR-08) | `tst_aufstieg::punkteUndPlatzierungen` (nur der Kern) |

## 3 Ausdrucke

| Nr. | Anforderung | Stand | Befund | Test |
|---|---|---|---|---|
| 3.1 | Deckblatt mit Turnierleiter, Beisitzer, gegebenenfalls Chairperson, Wertungsrichtern | erfüllt | Eine eingesetzte Chairperson steht seit 2026-12-30 dabei | `tst_druck::turnierunterlagen` |
| 3.2 | Startliste | erfüllt | | `tst_druck::pdfStartlisteMitUmbruch` |
| 3.3 | Qualifizierte Teilnehmer | erfüllt | | `tst_druck::qualifizierteUndAusgeschiedene` |
| 3.4 | WR-Zettel mit den Teilnehmern der Runde, Platz je Tanz und für die Summe | erfüllt | | `tst_druck::wrZettelKreuzrunde`, `tst_druck::wrZettelFormation` |
| 3.5 | Rundenauslosung nach Gruppen oder Startreihenfolge | erfüllt | | `tst_druck::auslosungslisten` |
| 3.6 | Ausgeschiedene mit Plätzen und, wo vergeben, Aufstiegspunkten | erfüllt | Plätze ja. Aufstiegspunkte vergibt das Programm nicht (2.3), also stehen dort keine | `tst_druck::qualifizierteUndAusgeschiedene` |
| 3.7 | Unterlagen nach TSO C 14 (Zählung von 2014): Turnierbericht mit Anlage, berichtigtes Programm mit entschuldigten und unentschuldigten Paaren, Wertungstabellen gesamt und Endrunde, gegebenenfalls Skatingtabelle | erfüllt | Als „Anlage zum Turnierbericht“ gilt uns die Ergebnisliste (Annahme, siehe Fragen). „Unterlagenpaket“ enthält Wertungstabelle Endrunde, Skatingtabelle und berichtigte Startliste nicht, sie werden einzeln gedruckt | `tst_druck::turnierunterlagen`, `tst_druck::korrigierteStartliste`, `tst_druck::wertungstabelleInhalt`, `tst_druck::skatingTabelle` |

## 4 Digitale Wertung

| Nr. | Anforderung | Stand | Befund | Test |
|---|---|---|---|---|
| 4.1 | Geräte stellt der Veranstalter; der Wertungsrichter kann das Programm weder versehentlich noch absichtlich verlassen | erfüllt | Gilt für den Betrieb mit der Digi-App auf Geräten des Veranstalters: Android als Vereinsgerät, iOS betreut, siehe `digi-app.md`, „Wie fest die Sperre ist“. Dazu das Werten im Browser abschalten („Browser“ im Abschnitt Digis), dann nimmt der Turnierrechner nur noch die App an. Im Browser und auf privaten Geräten ist der Punkt nicht erfüllt. Sperre geprüft in `mobil/` (`AblaufTest.kt`, `AblaufTests.swift`); Probe auf echten Geräten steht aus | `tst_digi::browserwegAusgeschaltet` |
| 4.2 | Hält der Akku keine 24 Stunden: Ladestand ständig am Turnierrechner überwachen | erfüllt | Die App meldet den Stand laufend. Ab 15 % ohne Ladegerät warnt der Turnierrechner in der laufenden Runde: am Knopf „Digis“, über der Liste und in der Zeile des Wertungsrichters. Ein Browser meldet den Stand oft nicht, dann steht dort „unbekannt“ | `tst_digi::auftragKreuzrunde`, `tst_digiverbindungen::meldetSichUndWirdGezeigt` |
| 4.3 | Zu Positivwertungen anhalten: kein pauschales Setzen aller Kreuze | erfüllt | jedes Kreuz ein Tipp, Zählung gegen die Vorgabe | `tst_digi::kreuzrundeBisInsModell` |
| 4.4 | Bei einem Gerätedefekt bleiben die Wertungen erhalten, keine Runde wird wiederholt | erfüllt | Jede Eingabe geht als Entwurf an den Turnierrechner und in die Begleitdatei | `tst_digiablage::neustartRundgang` |
| 4.5 | Bedienung deutsch, für ein internationales Wertungsgericht englisch | erfüllt | je Wertungsrichter und am Gerät umstellbar | `tst_digi::sprachen` |
| 4.6 | Vorrunden: Zahl der Teilnehmer und Kreuzvorgabe anzeigen; vergebene Kreuze je Tanz (Soll) | erfüllt | | `tst_digi::auftragKreuzrunde` |
| 4.7 | Nach Rundenbeginn eintreffende Starter auf den Geräten ergänzen | erfüllt | am Turnierrechner „In die Runde aufnehmen …“, offene Bögen wachsen mit. Vom Gerät aus melden geht nur bei der WDSF | `tst_digi::rundeGeaendert`, `tst_nachtrag::verspaeteterCheckin` |
| 4.8 | Unterschrift spätestens am Rundenende; danach kann kein Dritter die Wertung ändern | erfüllt | Ein abgegebener Bogen ist auch am Turnierrechner zu (`wertungGesperrt`). Ändern geht nur mit neuer Unterschrift: am Gerät über „Korrektur …“ oder mit einem neu unterschriebenen Papierzettel. Beides verlangt eine Begründung, der Papierzettel steht im Turnierbericht | `tst_digi::doppeltUndSperre`, `tst_rundenablauf::wertungsSperreDerWdsf` |
| 4.9 | Nach einer Korrektur neu unterschreiben und übertragen | erfüllt | Entsperren löscht die Unterschrift | `tst_digiablage::bestaetigungUnterschriftPruefsumme` |
| 4.10 | Wertungen als ausgefüllte WR-Zettel drucken | erfüllt | „Ausgefüllte Wertungsrichterzettel“ | `tst_druck::ausgefuellteZettel` |
| 4.11 | Unterschrift auf den ausgefüllten Zetteln | erfüllt | auf den „Wertungsbögen“ der Digi-Seite; die Liste aus 4.10 zeigt sie nicht | `tst_digilisten::wertungsboegen` |
| 4.12 | Hinweis, wenn die Mehrheit der Wertungsrichter einen Lift erkennt | erfüllt | Hinweis je Tanz und Paar, ab der Mehrheit „Disqualifikation Pflicht“ | `tst_digi::liftInDerVorrunde`, `tst_digi::liftInDerEndrunde` |

## Was dieser Katalog gegenüber den bisherigen Unterlagen Neues verlangte

In keinem unserer Kataloge standen als Anforderung des DTV: feste Gruppen nach Startnummern (1.2), eine Sperre gegen Verlassen (4.1), die ständige Überwachung des Ladestands (4.2), der Schutz unterschriebener Wertungen auch am Turnierrechner (4.8) und die Chairperson auf dem Deckblatt (3.1). Alle fünf sind seit 2026-12-30 gebaut oder geregelt.

## Fragen an die DTV-Geschäftsstelle

Ergänzen die Fragen in `anforderungen-dtv.md`.

1. Gilt die Fassung vom 07.04.2014 neben der von 2017 weiter, vor allem ihr Teil über die digitale Wertung?
2. Verlangt der DTV die Auslosung „fest nach Startnummern“ noch? Die TSO 2027 F I 6.5.3 beschreibt das Los.
3. Welches Blatt ist mit „Anlage zum Turnierbericht“ gemeint?
4. Genügt bei 4.1 die App-Sperre auf Geräten des Veranstalters bei abgeschaltetem Browserweg?
5. Darf bei 4.8 der Papierzettel eines Wertungsrichters eingegeben werden, wenn sein Gerät nach der Unterschrift ausfällt?

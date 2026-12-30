# Prüfprotokoll DTV-Zertifizierung

Lauf vom 2026-12-30 12:24 UTC, Programmstand `1e85dc1c6b3012b76ce01200e171d96ef52de99e`, Linux x86_64. Erzeugt von `werkzeuge/pruefprotokoll.py`; die Ergebnisse stammen aus diesem Lauf.

Gesamtlauf: 175 Testprogramme, 175 ohne Fehler. Selbsttest der Oberfläche: 1166 Prüfungen bestanden, nicht bestanden: Speichern in schreibgeschützten Ordner scheitert sichtbar (), danach wieder möglich. Der Lauf fand mit Administratorrechten statt; für diese gilt der Schreibschutz eines Ordners nicht, die Prüfung dazu kann deshalb hier nicht bestehen.

Aufstiegspunkte und Laufzettel aus den drei Katalogen sind gegenstandslos: Ab 2027 ermittelt nur die ESV die Aufstiege (TSO E 8.3.1). Widersprechen sich die Dokumente, gilt das neuere.

## Teil A: Anforderungen zur Zertifizierung von Turniersoftware im DTV, 07.04.2014

Die Anforderungen sind in eigenen Worten wiedergegeben.

Ergebnis: 32 Punkte, 31 erfüllt, 1 gegenstandslos.

Nicht voll erfüllte Punkte: –.

| Nr. | Anforderung | Stand | Umsetzung und Bemerkung | Prüfungen und Ergebnis |
|---|---|---|---|---|
| 1.1 | Alle Regeln der TSO für die beantragten Wettbewerbsarten | erfüllt | Einzel, Kombination, Formation und JMC laufen nach TSO 2027, Abgleich in `tso-2027-abgleich.md`. Mannschaftswettkämpfe bietet das Programm nicht an, dafür wird keine Zertifizierung beantragt (Annahme) | `tst_rundenablauf::kreuzvorgabe`: bestanden; `tst_formation::losungen`: bestanden; `tst_kombiniert::nichtNachAnhang5`: bestanden |
| 1.2 | Gleich große Gruppen auslosen: je Tanz neu; fest nach Startnummern; im ersten Tanz gelost und in den anderen gleich | erfüllt | Alle drei Arten wählbar, Vorgabe ist je Tanz neu. Die TSO 2027 F I 6.5.3 sieht das Los vor und lässt die feste Auslosung bei elektronischen Wertungsgeräten entfallen; wer feste Gruppen wählt, muss das beachten | `tst_rundenablauf::auslosungsartenDerWdsf`: bestanden; `tst_rundenablauf::jeTanzNeuGemischt`: bestanden |
| 1.3 | Startreihenfolge: vom Programm gelost, von Hand gelost und eingegeben, auf- oder absteigend nach Startnummern | erfüllt | „Startfolge festlegen …“ bei allem, was einzeln vorgetragen wird | `tst_jmc::startfolge`: bestanden; Selbsttest „Startfolge: absteigend, erste nach hinten verschoben, übernommen und vermerkt“: bestanden |
| 1.4 | Disqualifikation nach den Regeln der Wettbewerbsart | erfüllt | je Runde und Tanz, bei Formationen auch wegen verbotener Figuren | `tst_gesamtergebnis::disqualifikationInVorrunde`: bestanden; `tst_formation::trickDisqualifikationWieJede`: bestanden |
| 1.5 | Einzel, Solo, Duo, Gruppe: Starter am Ende der Vorrunde aus dem Turnier nehmen | erfüllt | „Nicht angetreten …“ in Wertung und Qualifikation | `tst_auswertung::nachDerVorrundeErsatzlosGestrichen`: bestanden; `tst_auswertung::nichtAngetreteneNachDerRundeAustragen`: bestanden |
| 1.6 | Ausdrucke deutsch, für internationale Turniere wahlweise englisch | erfüllt | Sprache je Ausdruck wählbar | `tst_druck::englischeAusdrucke`: bestanden |
| 1.7 | Gesetzte Paare (Sternpaare) bei Ranglistenturnieren und Deutschen Meisterschaften | erfüllt | Tabelle der TSO 2027 F I 4.2.4 | `tst_rundenablauf::sternchenDmEinstiegZwischenrunde`: bestanden; `tst_rundenablauf::sternchenZweiSterneAb80`: bestanden |
| 1.8 | Kreuzvorgabe frei oder nach Turnierform; steht auf dem WR-Zettel | erfüllt | Vorschlag nach Regelwerk, änderbar | `tst_rundenablauf::kreuzvorgabe`: bestanden; `tst_druck::wrZettelKreuzrunde`: bestanden |
| 1.9 | Nicht teilnehmende Paare als entschuldigt oder unentschuldigt führen | erfüllt | Check-in | `tst_druck::korrigierteStartliste`: bestanden |
| 1.10 | Datensicherung (Soll) | erfüllt | von selbst, wahlweise auf ein zweites Laufwerk | `tst_sicherung::anlegenUndPruefen`: bestanden; `tst_sicherung::zweitesZiel`: bestanden; `tst_sicherung::wiederherstellen`: bestanden |
| 2.1 | Ergebnis nach TSO | erfüllt | – | `tst_gesamtergebnis::disqualifikationInVorrunde`: bestanden; `tst_druck::ergebnislisteStimmtMitSkating`: bestanden |
| 2.2 | Skatingsystem bis einschließlich Regel 11 | erfüllt | gegen das Lehrbuch „The Skating System“ gerechnet | `tst_skating::endrunde`: bestanden |
| 2.3 | Aufstiegspunkte berechnen, auch nach Anhang 5; keine, wo es keine gibt (S-Klasse) | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV. Der Rechenkern (`kern/aufstieg.h`) ist da und abgeschaltet (ADR-08) | `tst_aufstieg::punkteUndPlatzierungen`: bestanden |
| 3.1 | Deckblatt mit Turnierleiter, Beisitzer, gegebenenfalls Chairperson, Wertungsrichtern | erfüllt | Eine eingesetzte Chairperson steht seit 2026-12-30 dabei | `tst_druck::turnierunterlagen`: bestanden |
| 3.2 | Startliste | erfüllt | – | `tst_druck::pdfStartlisteMitUmbruch`: bestanden |
| 3.3 | Qualifizierte Teilnehmer | erfüllt | – | `tst_druck::qualifizierteUndAusgeschiedene`: bestanden |
| 3.4 | WR-Zettel mit den Teilnehmern der Runde, Platz je Tanz und für die Summe | erfüllt | – | `tst_druck::wrZettelKreuzrunde`: bestanden; `tst_druck::wrZettelFormation`: bestanden |
| 3.5 | Rundenauslosung nach Gruppen oder Startreihenfolge | erfüllt | – | `tst_druck::auslosungslisten`: bestanden |
| 3.6 | Ausgeschiedene mit Plätzen und, wo vergeben, Aufstiegspunkten | erfüllt | Plätze ja. Aufstiegspunkte vergibt das Programm nicht (2.3), also stehen dort keine | `tst_druck::qualifizierteUndAusgeschiedene`: bestanden |
| 3.7 | Unterlagen nach TSO C 14 (Zählung von 2014): Turnierbericht mit Anlage, berichtigtes Programm mit entschuldigten und unentschuldigten Paaren, Wertungstabellen gesamt und Endrunde, gegebenenfalls Skatingtabelle | erfüllt | Als „Anlage zum Turnierbericht“ gilt uns die Ergebnisliste (Annahme, siehe Fragen). „Unterlagenpaket“ enthält Wertungstabelle Endrunde, Skatingtabelle und berichtigte Startliste nicht, sie werden einzeln gedruckt | `tst_druck::turnierunterlagen`: bestanden; `tst_druck::korrigierteStartliste`: bestanden; `tst_druck::wertungstabelleInhalt`: bestanden; `tst_druck::skatingTabelle`: bestanden |
| 4.1 | Geräte stellt der Veranstalter; der Wertungsrichter kann das Programm weder versehentlich noch absichtlich verlassen | erfüllt | Gilt für den Betrieb mit der Digi-App auf Geräten des Veranstalters: Android als Vereinsgerät, iOS betreut, siehe `digi-app.md`, „Wie fest die Sperre ist“. Dazu das Werten im Browser abschalten („Browser“ im Abschnitt Digis), dann nimmt der Turnierrechner nur noch die App an. Im Browser und auf privaten Geräten ist der Punkt nicht erfüllt. Sperre geprüft in `mobil/` (`AblaufTest.kt`, `AblaufTests.swift`); Probe auf echten Geräten steht aus | `tst_digi::browserwegAusgeschaltet`: bestanden |
| 4.2 | Hält der Akku keine 24 Stunden: Ladestand ständig am Turnierrechner überwachen | erfüllt | Die App meldet den Stand laufend. Ab 15 % ohne Ladegerät warnt der Turnierrechner in der laufenden Runde: am Knopf „Digis“, über der Liste und in der Zeile des Wertungsrichters. Ein Browser meldet den Stand oft nicht, dann steht dort „unbekannt“ | `tst_digi::auftragKreuzrunde`: bestanden; `tst_digiverbindungen::meldetSichUndWirdGezeigt`: bestanden |
| 4.3 | Zu Positivwertungen anhalten: kein pauschales Setzen aller Kreuze | erfüllt | jedes Kreuz ein Tipp, Zählung gegen die Vorgabe | `tst_digi::kreuzrundeBisInsModell`: bestanden |
| 4.4 | Bei einem Gerätedefekt bleiben die Wertungen erhalten, keine Runde wird wiederholt | erfüllt | Jede Eingabe geht als Entwurf an den Turnierrechner und in die Begleitdatei | `tst_digiablage::neustartRundgang`: bestanden |
| 4.5 | Bedienung deutsch, für ein internationales Wertungsgericht englisch | erfüllt | je Wertungsrichter und am Gerät umstellbar | `tst_digi::sprachen`: bestanden |
| 4.6 | Vorrunden: Zahl der Teilnehmer und Kreuzvorgabe anzeigen; vergebene Kreuze je Tanz (Soll) | erfüllt | – | `tst_digi::auftragKreuzrunde`: bestanden |
| 4.7 | Nach Rundenbeginn eintreffende Starter auf den Geräten ergänzen | erfüllt | am Turnierrechner „In die Runde aufnehmen …“, offene Bögen wachsen mit. Vom Gerät aus melden geht nur bei der WDSF | `tst_digi::rundeGeaendert`: bestanden; `tst_nachtrag::verspaeteterCheckin`: bestanden |
| 4.8 | Unterschrift spätestens am Rundenende; danach kann kein Dritter die Wertung ändern | erfüllt | Ein abgegebener Bogen ist auch am Turnierrechner zu (`wertungGesperrt`). Ändern geht nur mit neuer Unterschrift: am Gerät über „Korrektur …“ oder mit einem neu unterschriebenen Papierzettel. Beides verlangt eine Begründung, der Papierzettel steht im Turnierbericht | `tst_digi::doppeltUndSperre`: bestanden; `tst_rundenablauf::wertungsSperreDerWdsf`: bestanden |
| 4.9 | Nach einer Korrektur neu unterschreiben und übertragen | erfüllt | Entsperren löscht die Unterschrift | `tst_digiablage::bestaetigungUnterschriftPruefsumme`: bestanden |
| 4.10 | Wertungen als ausgefüllte WR-Zettel drucken | erfüllt | „Ausgefüllte Wertungsrichterzettel“ | `tst_druck::ausgefuellteZettel`: bestanden |
| 4.11 | Unterschrift auf den ausgefüllten Zetteln | erfüllt | auf den „Wertungsbögen“ der Digi-Seite; die Liste aus 4.10 zeigt sie nicht | `tst_digilisten::wertungsboegen`: bestanden |
| 4.12 | Hinweis, wenn die Mehrheit der Wertungsrichter einen Lift erkennt | erfüllt | Hinweis je Tanz und Paar, ab der Mehrheit „Disqualifikation Pflicht“ | `tst_digi::liftInDerVorrunde`: bestanden; `tst_digi::liftInDerEndrunde`: bestanden |

## Teil B: ESV-Zertifizierung, Stufe 2, Fassung 1.6 vom 25.03.2015

Die Anforderungen sind in eigenen Worten wiedergegeben. Geprüft gegen einen Nachbau der ESV, nicht gegen das echte System.

Ergebnis: 30 Punkte, 14 gegenstandslos, 15 erfüllt, 1 abweichend.

Nicht voll erfüllte Punkte: 5.1.

| Nr. | Anforderung | Stand | Umsetzung und Bemerkung | Prüfungen und Ergebnis |
|---|---|---|---|---|
| 0.1 | Nur Einzelturniere; Ergebnisse von Formation, JMC und Mannschaft dürfen sich nicht hochladen lassen | gegenstandslos | Der Entwurf 2.0.0 verlangt den Upload von Formation und JMC und geht als neuere Fassung vor. Mannschaft gibt es im Programm nicht | `tst_esv::formationMitZweiFinals`: bestanden |
| 1.1 | Veranstaltung automatisch anlegen (freiwillig) | erfüllt | „Aus der ESV …“ | `tst_esvclient::uebernahme`: bestanden |
| 1.2 | Startlisten: jeder Download überschreibt; Hinweis beim Öffnen und Warnung beim Turnierstart, solange der finale Stand fehlt; danach kein Download mehr; „entschuldigt“ hat Vorrang; Startsperren entfernen; Schrittverwarnung je Turnierart; höhere Klasse von Doppelstartern | erfüllt | Der Entwurf 2.0.0 erlaubt den erneuten Download nach dem finalen Stand; das Programm lässt ihn bis zum Beginn des ersten Turniers zu | `tst_esvclient::startlisteErneut`: bestanden; `tst_esvclient::uebernahme`: bestanden |
| 1.3 | Ranglisten laden und Sterne automatisch setzen (freiwillig) | erfüllt | Turnier → „ESV: Rangliste und Sternchenpaare …“ schlägt die Sterne vor, der Turnierleiter übernimmt sie, der Turnierbericht vermerkt es. Vergeben wird nach TSO 2027 F I 4.2.4 und 4.4.4 allein nach der Rangliste; den Vorrang nach DM-Platz aus der Fassung 1.6 kennt die TSO nicht mehr | `tst_esvclient::sterneNachRangliste`: bestanden; `tst_esvclient::ranglisteZumTurnier`: bestanden |
| 1.4 | Lizenzträger laden und prüfen (freiwillig) | erfüllt | kommt mit jeder Startliste, Suche nur mit vollständiger Nummer | `tst_esvclient::bestandDerLizenztraeger`: bestanden |
| 1.5a | Aufstiegstabelle laden | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV | – |
| 1.5b | Ergebnis als Gesamtexport, Antwort anzeigen, Tänze in der Reihenfolge des Turniers | erfüllt | auch Zwischenergebnisse | `tst_esv::inhaltDesErgebnisses`: bestanden; `tst_esvclient::ergebnis`: bestanden |
| 1.6 | Ausgefallene Turniere melden, beim Gesamtexport von selbst, tageweise gesammelt | erfüllt | nach dem Endergebnis fragt das Programm nach offenen Ausfällen des Tages | `tst_esv::ausfallmeldung`: bestanden; `tst_esvclient::weitereUploads`: bestanden |
| 1.7 | Digitale Wertungszettel hochladen (freiwillig) | gegenstandslos | Freiwillig und nicht angeboten: Das Schema der Wertungszettel ist nicht veröffentlicht. Die Zettel gibt es als Ausdruck und PDF, auch mit Unterschrift | – |
| 1.8 | Zugangsdaten nicht oder nur verschlüsselt speichern | erfüllt | Geheimspeicher des Systems | `tst_upload::geheimspeicherNurSitzung`: bestanden |
| 1.9 | Kein Upload vor Hoffnungslauf oder B-Finale | erfüllt | `esv::uploadSperre` | Selbsttest „ESV senden: gesperrt vor Hoffnungslauf oder B-Finale“: bestanden |
| 2.1 | Turnier-ID speichern und übertragen, bei kombinierten Turnieren beide | erfüllt | – | `tst_esv::vollstaendigesTurnierGegenSchema`: bestanden; `tst_kombiniert::esv`: bestanden |
| 2.2 | Aufstiegsdaten je Starter bis zum Ausscheiden ändern, Kennzeichen „Laufzettel drucken“, Zielwerte nie von Hand | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV. Das Startbuch wird nur angezeigt | – |
| 2.3 | Ohne Aufstiegsziel Maske sperren und keine Punkte ausgeben | gegenstandslos | Es gibt weder Maske noch Punkteausgabe | – |
| 2.4 | BSW-Paare nach dem Aufstieg in dieser Turnierart auf entschuldigt setzen | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV | – |
| 2.5 | Disqualifikation, Disqualifikation und Verwarnung wegen Schrittbegrenzung; die zweite Verwarnung führt zur Disqualifikation | erfüllt | – | `tst_auswertung::schrittbegrenzung`: bestanden |
| 2.6 | Check-in: Aufstiegsdaten ändern, Laufzettelpaare anzeigen | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV. Das Startbuch wird nur angezeigt | – |
| 2.7 | Beim Turnierstart die Klasse laut Startbuch prüfen, Warnung mit vorgegebenem Wortlaut | erfüllt | – | `tst_checkin::abweichendeKlasseLautStartbuch`: bestanden |
| 3.1 | Keine Punkte für Paare ohne Aufstiegsziel | gegenstandslos | Das Programm berechnet keine Punkte | – |
| 3.2 | Keine Punkte für höherklassige Doppelstarter | gegenstandslos | wie 3.1 | – |
| 3.3 | Punkte, Platzierungen und Aufstieg nach jeder Runde bestimmen und an weitere Starts weitergeben | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV | – |
| 4.1 | Berichtigte Startliste mit Punkten, Platzierungen, fehlendem Rest und „LZ“ | erfüllt | Liste vorhanden. TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV; die Angaben entfallen | `tst_druck::korrigierteStartliste`: bestanden |
| 4.2 | Ausgeschiedene und Endrundenergebnis mit Punkten, Platzierung und Aufstieg | erfüllt | Listen vorhanden. TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV; die Angaben entfallen | `tst_druck::qualifizierteUndAusgeschiedene`: bestanden; `tst_druck::ergebnislisteStimmtMitSkating`: bestanden |
| 4.3 | Laufzettel, gekoppelt an das Ergebnis und einzeln | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV | – |
| 4.4 | Checksummen für Turnierleiter, Beisitzer und Chairperson drucken | gegenstandslos | Der Entwurf 2.0.0 (dort 4.4) verbietet den Ausdruck und geht als neuere Fassung vor | `tst_druck::keinPruefsummenzettelBeimDtv`: bestanden |
| 4.5 | Verwarnung wegen Schrittbegrenzung auf „Qualifizierte Starter“ | erfüllt | – | `tst_druck::qualifizierteUndAusgeschiedene`: bestanden |
| 4.6 | WR-Zettel: Turniernummer, Runde und DTV-ID am oberen Rand, Kreuzvorgabe | erfüllt | gegen das Beispiel-Layout nicht geprüft | `tst_druck::wrZettelKreuzrunde`: bestanden |
| 4.7 | Keine Aufstiegsangaben für Paare ohne Ziel, auch nicht im Export | gegenstandslos | Das Programm gibt keine aus | – |
| 4.8 | Keine Aufstiegsangaben für höherklassige Doppelstarter, auch nicht im Web-Export | gegenstandslos | wie 4.7 | – |
| 5.1 | Nachmeldungen nur mit Kennzeichen der ESV, sonst auch bei von Hand angelegten Veranstaltungen nicht; Abgleich mit der Starterliste nur in Nachmeldung und Check-in | abweichend | Turniere der ESV: erfüllt. Zu von Hand angelegten Turnieren lässt das Programm eine Nachmeldung nur nach ausdrücklicher Bestätigung zu; ohne sie geht das Turnier nicht weiter. Beides steht im Turnierbericht (Entscheidung des Nutzers vom 2026-12-30). Der Wortlaut verbietet sie dort ganz. Diese Turniere können weder Startlisten beziehen noch Ergebnisse hochladen | `tst_checkin::nachmeldungLautEsv`: bestanden; `tst_esvclient::nachmelderAbgleichen`: bestanden; `tst_nachtrag::nachmeldungOhneFreigabe`: bestanden |

## Teil C: ESV-Zertifizierungsanforderungen, Version 2.0.0-SNAPSHOT vom 30.12.2017 (Entwurf)

Die Anforderungen sind in eigenen Worten wiedergegeben. Geprüft gegen einen Nachbau der ESV, nicht gegen das echte System.

Ergebnis: 49 Punkte, 39 erfüllt, 10 gegenstandslos.

Nicht voll erfüllte Punkte: –.

| Nr. | Anforderung | Stand | Umsetzung und Bemerkung | Prüfungen und Ergebnis |
|---|---|---|---|---|
| 1.1 | Turniere über die Veranstaltungsschnittstelle anlegen; von Hand angelegte dürfen weder Startlisten beziehen noch Ergebnisse hochladen | erfüllt | Import gebaut. Hochgeladen wird nur, was aus der ESV übernommen wurde (`Turnier::ausEsv`); dessen Turniernummer ist gesperrt, eine Kopie gilt als von Hand angelegt. WDSF-Turniere in Deutschland: zuerst die ESV, erst danach die WDSF; direkt aus der WDSF nur nach Warnung und Bestätigung, dann ohne Startliste der ESV und ohne Hochladen (`schnittstelle-esv.md` 9.5b) | `tst_esvclient::uebernahme`: bestanden; `tst_stammdaten::turnierDuplizieren`: bestanden; Selbsttest „ESV senden: ein von Hand angelegtes Turnier geht nicht hinaus“: bestanden |
| 1.2 | Startliste laden; jeder Download überschreibt die gespeicherten Daten | erfüllt | Turnier → „ESV: Startliste aktualisieren …“ (`aktualisiereAusEsv`) | `tst_esvclient::startliste`: bestanden; `tst_esvclient::startlisteErneut`: bestanden; Selbsttest „ESV-Startliste: erneut geladen“: bestanden |
| 1.2.1 | Status der Startliste speichern; finalen Stand am Vortag oder ersten Tag laden | erfüllt | `Veranstaltung::esv` | `tst_esvclient::startlisteErneut`: bestanden; Selbsttest „ESV-Herkunft: Meldestand, Kennzeichen und Aufstellung“: bestanden |
| 1.2.2 | Beim Öffnen am Vortag und an den Veranstaltungstagen warnen, wenn der Status nicht 2 ist | erfüllt | Warnung mit Angebot zum Laden | `tst_esvclient::startlisteErneut`: bestanden; Selbsttest „ESV-Startliste: erneut geladen“: bestanden |
| 1.2.3 | Alle Starter importieren, auch entschuldigte; „entschuldigt“ im Programm hat Vorrang vor importiertem „anwesend“ | erfüllt | Eine Abmeldung im Programm bleibt beim erneuten Laden | `tst_esvclient::uebernahme`: bestanden; `tst_esvclient::startlisteErneut`: bestanden |
| 1.2.4 | Meldungen mit Startsperre automatisch entfernen | erfüllt | beim Anlegen und beim erneuten Laden; nicht in begonnenen Turnieren | `tst_esvclient::uebernahme`: bestanden; `tst_esvclient::startlisteErneut`: bestanden |
| 1.2.5 | Verwarnung wegen Schrittbegrenzung je Turnierart am Paar speichern | erfüllt | `Startbuchstand::verwarnungSchritt`, dazu die Vermerke der Runden | `tst_esvclient::nachmelderAbgleichen`: bestanden; `tst_druck::qualifizierteUndAusgeschiedene`: bestanden |
| 1.2.6 | Höhere Startklasse von Doppelstartern | erfüllt | `Starter::startbuch` | `tst_esvclient::uebernahme`: bestanden; `tst_esvclient::startlisteErneut`: bestanden |
| 1.2.9 | Stammdaten von Startern und Lizenzträgern nicht bearbeitbar | erfüllt | `ausEsv` an Startern, Wertungsrichtern und Turnierleitung sperrt Namen, Verein, IDs. Frei bleiben Startnummer, WDSF-ID, Kurzname, Musikthema, Trainer; an Lizenzträgern die DTV-ID, mit ihr wechselt die Person | Selbsttest „ESV-Stammdaten: Namen der Starter und Turniernummer sind nicht änderbar“: bestanden; Selbsttest „ESV-Stammdaten: Name und Verein eines Wertungsrichters“: bestanden |
| 1.4 | Alle Lizenzträger zusammen mit der Startliste laden | erfüllt | Kommt mit jeder Startliste (`EsvVeranstaltungslader`); verschlüsselt auf dem Rechner (`esv/esvbestand.*`), Schlüssel im Geheimspeicher, nach sieben Tagen gelöscht | `tst_esvclient::bestandDerLizenztraeger`: bestanden; Selbsttest „ESV-Lizenzträger: verschlüsselt abgelegt“: bestanden |
| 1.4.1 | Lizenzträger nach ID suchen; Suche vom Namen zur ID ist verboten | erfüllt | Turnier → „ESV: Lizenzträger suchen …“ und beim Eintragen der DTV-ID, auch ohne Netz. Nur mit vollständiger DE-Nummer; keine Suche nach Namen, keine Liste, kein Export | `tst_esvclient::bestandDerLizenztraeger`: bestanden; Selbsttest „ESV-Lizenzträger: verschlüsselt abgelegt“: bestanden |
| 1.4.2 | TL, BS, Chairperson auf Turnierleiterlizenz prüfen und deutlich warnen | erfüllt | `warneLeitungslizenz` bei jeder Wahl von TL, BS und Chairperson. Annahme: JMC-Turniere verlangen `TL-JMC`, alle anderen `TL` | Selbsttest „ESV-Lizenzen: Warnung bei Turnierleiter, Beisitzer und Chairperson“: bestanden |
| 1.5 | Aufstiegstabelle laden | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV | – |
| 1.6 | Endergebnis hochladen, Antwort anzeigen, Kennzeichen `endergebnis`, Tänze in Turnierreihenfolge | erfüllt | `ergebnis.cpp`, ESV-Dialog; Formation Standard/Latein und JMC seit 2026-12-28, mit A- und B-Finale und Stichrunden (`schnittstelle-esv.md` 8.12) | `tst_esv::vollstaendigesTurnierGegenSchema`: bestanden; `tst_esv::inhaltDesErgebnisses`: bestanden; `tst_esvclient::ergebnis`: bestanden; `tst_esv::formationMitZweiFinals`: bestanden; `tst_esv::formationMitStichrunde`: bestanden |
| 1.7.1 | Zwischenergebnis: Antwort anzeigen, `endergebnis` nicht wahr | erfüllt | ESV-Dialog | `tst_esv::vollstaendigesTurnierGegenSchema`: bestanden; `tst_esv::vorTurnierendeOhneTabellen`: bestanden |
| 1.7.2 | Kein Upload vor Hoffnungslauf bzw. B-Finale | erfüllt | `esv::uploadSperre`: gesperrt, solange die Besten einer Runde in keiner Folgerunde stehen. Bewusst ausgelegt: Redance ist seit 2026 entfallen, ein B-Finale legt das Programm nicht selbst an | Selbsttest „ESV senden: gesperrt vor Hoffnungslauf oder B-Finale“: bestanden |
| 1.8 | Ausgefallene Turniere melden, beim Gesamtexport automatisch, tageweise gesammelt | erfüllt | Turnier → „ESV: Ausgefallene Turniere melden …“ sendet alle offenen Ausfälle nach Tagen; nach einem Endergebnis fragt das Programm nach offenen Ausfällen desselben Tages | `tst_esv::ausfallmeldung`: bestanden; `tst_esvclient::weitereUploads`: bestanden; Selbsttest „ESV: ausgefallene Turniere gesammelt gemeldet“: bestanden |
| 1.9.1 | Digitale WR-Zettel an den Ergebnisupload koppeln | gegenstandslos | Der Upload (1.9) ist freiwillig und nicht angeboten | – |
| 1.10 | Zugangsdaten nicht oder nur verschlüsselt speichern | erfüllt | Geheimspeicher des Systems | `tst_upload::geheimspeicherNurSitzung`: bestanden; Selbsttest „ESV-Zugang: gespeichert, Kennwort und Kennschlüssel nicht in den Einstellungen“: bestanden |
| 2.1 | Turnier-ID speichern und übertragen, auch bei kombinierten Turnieren | erfüllt | `turnierNummer`, `kombiniertMit` | `tst_esv::vollstaendigesTurnierGegenSchema`: bestanden; `tst_kombiniert::esv`: bestanden |
| 2.1.1 | Kombinierte Turniere: `platzGesamt*`, `platzTurnier*`, ursprüngliche Startgruppe | erfüllt | Form von `kombiniertMit` ist Annahme AP1.23 | `tst_kombiniert::esv`: bestanden; `tst_kombiniert::teilergebnisKinderBisJugend`: bestanden |
| 2.2 | Punkte und Platzierungen nur bei Laufzettelpaaren änderbar, bis zum Ausscheiden im ersten Turnier; Zielwerte nie | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV. Das Startbuch wird nur angezeigt | – |
| 2.3 | Ohne Aufstiegsziel: Maske sperren, keine Punkte ausgeben | gegenstandslos | Es gibt weder Maske noch Punkteausgabe | – |
| 2.4 | BSW-Paare nach erreichtem Aufstieg in dieser Turnierart auf entschuldigt setzen | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV | – |
| 2.5 | Disqualifikation, Disqualifikation und Verwarnung wegen Schrittbegrenzung; Verwarnung gilt je Turnierart für die ganze Veranstaltung, die zweite führt zur Disqualifikation | erfüllt | `schrittverwarnungVorhanden`: eigene Verwarnungen der Turnierart und die der Startliste; die zweite wird nach Rückfrage zur Disqualifikation. In die Ergebnisdatei kommt nur, was in diesem Turnier geschah | `tst_auswertung::schrittbegrenzung`: bestanden; `tst_esv::tso2027VdUndMeldungstyp`: bestanden; Selbsttest „Ablauf: zweite Verwarnung wegen Schrittbegrenzung“: bestanden |
| 2.6.1 | Check-in: Laufzettelpaar anzeigen, Aufstiegsdaten bearbeiten | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV. Das Startbuch wird nur angezeigt | – |
| 2.7 | Beim Turnierstart Klasse laut Startbuch prüfen, Warnung mit vorgegebenem Wortlaut | erfüllt | `abweichendeKlassen` vor „Turnier beginnen“, Wortlaut der Vorgabe | `tst_checkin::abweichendeKlasseLautStartbuch`: bestanden; Selbsttest „Turnierstart: Warnung bei abweichender Klasse laut Startbuch“: bestanden |
| 2.8 | Mehrtägige Veranstaltung zusammenhängend; Warnung bei einer anderen Veranstaltung am Vor- oder Folgetag | erfüllt | Warnung beim Anlegen (`ordner::anNachbartagen`), für Dateien im Veranstaltungsordner | Selbsttest „Auswahl: andere Veranstaltung am Vor- oder Folgetag wird erkannt“: bestanden |
| 2.9 | Aktualisierte Startbuchdaten im Netz weitergeben | erfüllt | Mehrplatzbetrieb gebaut, das Startbuch kommt an jedem Platz an. Fortgeschrieben wird es ab 2027 nur in der ESV (E 8.3.1) | `tst_netzbetrieb::startbuchKommtBeimNebenplatzAn`: bestanden |
| 3.1, 3.2 | Keine Punkte für Paare ohne Ziel und für höherklassige Doppelstarter | gegenstandslos | Das Programm berechnet keine Punkte | – |
| 3.3 | Punkte, Platzierungen, Aufstieg nach jeder Runde bestimmen und an weitere Starts vererben | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV | – |
| 4.1 | Korrigierte Startliste mit Punkten, Platzierungen, fehlendem Rest und „LZ“ | erfüllt | Liste vorhanden. TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV; die Angaben entfallen | `tst_druck::korrigierteStartliste`: bestanden |
| 4.2 | Ergebnis nach jeder Runde mit Punkten, Platzierung, Aufstieg | erfüllt | Listen vorhanden. TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV; die Angaben entfallen | `tst_druck::ergebnislisteStimmtMitSkating`: bestanden |
| 4.3 | Laufzettel automatisch mit dem Ergebnis drucken; ohne finalen Meldestand für jeden Starter | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV | – |
| 4.4 | Kein Ausdruck von Checksummenzetteln (Level 2) | erfüllt | Es gibt keinen | `tst_druck::keinPruefsummenzettelBeimDtv`: bestanden |
| 4.5 | Verwarnung wegen Schrittbegrenzung auf „Qualifizierte Starter“ | erfüllt | Hinweiszeile auf „Qualifizierte Paare“ | `tst_druck::qualifizierteUndAusgeschiedene`: bestanden |
| 4.6 | WR-Zettel: Turniernummer, Runde, DTV-ID am oberen Rand, Kreuzvorgabe | erfüllt | `WrZettel::kennzeile`, `vorgabe`; gegen das Beispiel-Layout nicht geprüft | `tst_druck::wrZettelKreuzrunde`: bestanden; `tst_druck::wrZettelEndrunde`: bestanden |
| 4.7, 4.8 | Keine Aufstiegsangaben für diese Paare in Listen und Exporten | gegenstandslos | wie 3.1 | – |
| 5.1 | Nachmeldung nur, wenn die ESV sie für das Turnier erlaubt; Abgleich mit der Starterliste je Wettbewerbsart | erfüllt | Nachmeldung zu Turnieren der ESV nur mit deren Kennzeichen (`nachmeldungGesperrt`), ausgenommen mittanzende Sieger und Aufsteiger. Dann kommt die Starterliste der Wettbewerbsart mit; Abgleich per Nummer im Nachmeldedialog und im Check-in, sonst nirgends. Sie liegt nur auf dem Rechner, der die Startliste geladen hat | `tst_checkin::nachmeldungLautEsv`: bestanden; `tst_esvclient::nachmelderAbgleichen`: bestanden; Selbsttest „ESV-Nachmelder: Startbuch im Check-in“: bestanden |
| 5.2 | Basis-URL frei wählbar | erfüllt | Zugangsdialog | `tst_esvclient::adresse`: bestanden; Selbsttest „ESV-Zugang: ohne Adresse, mit http oder ohne Daten keine Anfrage“: bestanden |
| 1.2.7 | Aufstellung aus der Startliste übernehmen, `startaufstellung` für die erste Runde vormerken (gilt für F, JF) | erfüllt | `kern/aufstellung.*` | `tst_aufstellung::jeRunde`: bestanden; Selbsttest „ESV-Herkunft: Meldestand, Kennzeichen und Aufstellung“: bestanden |
| 1.6.1 | Nur tatsächlich eingesetzte Aktive übertragen (gilt für F, JF) | erfüllt | `eingesetzteAktive`), auch im Turnierbericht je Runde | `tst_aufstellung::jeRunde`: bestanden; `tst_druck::ergebnislisteFormation`: bestanden |
| 1.6.2 | Nach Stich- oder Relegationsrunde warnen, dass ein neuer Upload nötig ist (gilt für F, JF) | erfüllt | `erneuterUploadNoetig`); Relegationsrunden ohne Auswirkung auf das Ergebnis führt das Programm nicht | `tst_auswertung::stichrundenImTurnier`: bestanden |
| 1.6.3 | Startreihenfolge je Runde übertragen (gilt für F, JE, JF) | erfüllt | Startnummern in der ausgelosten Folge, so auch die Beschreibung im Schema. Für Stichrunden null, das Programm lost dort keine Folge | `tst_kombiniert::nichtNachAnhang5`: bestanden; `tst_esv::formationMitZweiFinals`: bestanden |
| 1.7.3 | Kein Zwischenergebnis vor einer möglichen Stichrunde (`esv::uploadSperre`: nur Endergebnisse) (gilt für F, JF) | erfüllt | – | Selbsttest „ESV senden: gesperrt vor Hoffnungslauf oder B-Finale“: bestanden |
| 1.9.2 | Digitale Wertung: Kreuze aus den Summen über alle Wertungsgebiete gegen die Vorgabe prüfen (gilt für F, JF) | erfüllt | am Turnierrechner, auf der Webseite der Geräte und in den Digi-Apps (`kern/punktzettel.*`, Test `tst_digi::punkteJeWertungsgebiet`): Punkte je Gebiet, Summe, daraus Kreuze; Prüfung gegen Vorgabe und Summen beim Absenden. Beide Apps werden in der CI gebaut und getestet. JMC: Präsentationsfähigkeit, Technik, Choreographie (`tst_jmc::wertungsgebieteFuerAlle` | `tst_digi::punkteJeWertungsgebiet`: bestanden; `tst_formation::punktzettelGegenSummen`: bestanden; `tst_jmc::wertungsgebieteFuerAlle`: bestanden |
| 2.1.2 | Kombinierte Startgruppen, Ergebnis nicht nach Anhang 5 (gilt für F, JF) | erfüllt | `gemeinsamTanzbar`, eigene Platzierung je Turnier | `tst_kombiniert::nichtNachAnhang5`: bestanden |
| 2.1.3 | Solo männlich und weiblich kombinieren, Ergebnis nicht nach Anhang 5 (gilt für JE) | erfüllt | – | `tst_kombiniert::nichtNachAnhang5`: bestanden |
| 2.10–2.10.2 | Aufstellung vor jeder Runde ändern, auf Mindest-, Höchst- und Ausländerzahl prüfen, in fester Form sortiert anzeigen (gilt für F, JF) | erfüllt | „Aufstellungen …“ vor dem Turnier und vor jeder Runde, auf Wunsch aus der digitalen Startaufstellung der ESV, Warnung vor dem Start, auch bei fehlender Angabe und zu vielen Ersatzleuten; ohne ESV von Hand | `tst_aufstellung::jeRunde`: bestanden; `tst_aufstellung::angabePflicht`: bestanden; `tst_aufstellung::ersatz`: bestanden; `tst_aufstellung::vonHand`: bestanden; `tst_aufstellung::grenzen`: bestanden; `tst_aufstellung::staatsangehoerigkeit`: bestanden; `tst_aufstellung::darstellung`: bestanden; Selbsttest „Aufstellung: Aktive in der Form des Formblatts“: bestanden |

## Teil D: Leistungen über die Anforderungen hinaus

Eine Auswahl; jeder Punkt ist durch eine Prüfung belegt.

Ergebnis: 15 Punkte, 15 erfüllt.

Nicht voll erfüllte Punkte: –.

| Nr. | Anforderung | Stand | Umsetzung und Bemerkung | Prüfungen und Ergebnis |
|---|---|---|---|---|
| M1 | Mehrere Rechner führen eine Veranstaltung | erfüllt | Zwei Turniere laufen gleichzeitig an zwei Plätzen. Ohne Verbindung geht es weiter, abgeglichen wird danach | `tst_netzbetrieb::zweiTurniereGleichzeitigOhneVerlust`: bestanden; `tst_netzbetrieb::ohneVerbindungWeiterarbeiten`: bestanden |
| M2 | Lückenloses Protokoll der digitalen Wertung | erfüllt | Jede Eingabe mit Zeit und Gerät; eine nachträgliche Änderung am Protokoll fällt auf | `tst_digiablage::protokollInhalt`: bestanden; `tst_digiablage::protokollManipulation`: bestanden |
| M3 | Abgleich der digitalen Wertung mit dem Turnierergebnis | erfüllt | Ausdruck nennt jede Abweichung | `tst_digilisten::abgleichOhneAbweichung`: bestanden; `tst_digilisten::abgleichMitAbweichung`: bestanden |
| M4 | Fehlende Unterlagen und Unstimmigkeiten vor dem Turnier finden | erfüllt | „Veranstaltung prüfen“: Meldestand, Lizenzen, Wertungsgericht, Zeitplan | `tst_veranstaltungspruefung::meldestandDerEsv`: bestanden; `tst_veranstaltungspruefung::mindestzahlDerWertungsrichter`: bestanden |
| M5 | Unzulässige Doppelstarts erkennen | erfüllt | nach der Tabelle der TSO, vor dem Start | `tst_doppelstart::matrixWieTso`: bestanden; `tst_doppelstart::hinweislisteVorDemStart`: bestanden |
| M6 | Zeitplan der Veranstaltung rechnen und mit dem Lauf abgleichen | erfüllt | mit Pausen nach den Regeln und Prognose | `tst_zeitplan::regelnDtv`: bestanden; `tst_zeitplan::prognoseLaufenderBlock`: bestanden |
| M7 | Einsatz der Wertungsrichter planen | erfüllt | prüft Lizenz, Verfügbarkeit und gleichzeitige Einsätze | `tst_personalplan::gleichzeitig`: bestanden; `tst_personalplan::regelnImWertungsgericht`: bestanden |
| M8 | Ergebnisse als Webseiten | erfüllt | ohne Daten, die nicht öffentlich sind | `tst_html::platzierungenWieKern`: bestanden; `tst_html::escapingUndDatenschutz`: bestanden |
| M9 | Kein Ergebnis vor der Siegerehrung | erfüllt | Der Live-Export hält zurück | `tst_html::liveExportHaeltZurueck`: bestanden |
| M10 | Saalmonitor | erfüllt | laufende Runde, Auslosung und Ergebnis | `tst_monitor::laufendeRundeMitAuslosung`: bestanden |
| M11 | Tablet für die Turnierleitung | erfüllt | Stand aller Flächen; Kopplung mit Code | `tst_leitung::uebersichtTagUndFlaeche`: bestanden; `tst_leitung::kopplungRichtigFalschSperre`: bestanden |
| M12 | Check-in am Terminal | erfüllt | Paare melden sich selbst an | `tst_terminal::sucheFindetDasPaar`: bestanden; `tst_terminal::ueberHttp`: bestanden |
| M13 | Turniere nach WDSF-Regeln mit absoluter Wertung | erfüllt | AJS 3.0 und AJS 24, gegen die Testwerte der Rechentabellen | `tst_ajs::testvektoren`: bestanden; `tst_ajs24::turnier`: bestanden |
| M14 | Unveränderte Regeldateien | erfüllt | Prüfsumme jeder mitgelieferten Regeldatei | `tst_regelpruefsummen::mitgelieferteDateienUnveraendert`: bestanden |
| M15 | Fehlerberichte ohne Kennwörter | erfüllt | Geheimes kommt nicht ins Protokoll | `tst_diagnose::geheimesKommtNichtInsProtokoll`: bestanden |

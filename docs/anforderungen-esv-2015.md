# Anforderungen des DTV zur ESV, Stufe 2, Fassung 1.6 von 2015

Stand: 2026-12-30. Dritte Maßgabe neben `anforderungen-dtv-2014.md` (Stufe 1, Programm) und `anforderungen-dtv.md` (Entwurf 2.0.0 von 2017). In eigenen Worten zusammengefasst, gegen den Code gelesen und mit den Szenarien unter `tests/behave/zertifizierung/esv15/` geprüft, gegen einen Nachbau der ESV. Spalte „Test“: was den Punkt prüft; `tests/tst_nachweis.cpp` schlägt an, wenn ein Test fehlt.

## Quelle und Verhältnis zur Fassung 2017

- „Anforderungen zur ESV-Zertifizierung von Turniersoftware im DTV – Stufe 2 – V1.6“, Datei vom 25.03.2015, 4 Seiten. Vom Nutzer geliefert; das PDF liegt nicht im Repo.
- Sie gilt nur für Einzelturniere Standard, Latein und Kombination.
- Der Entwurf 2.0.0 von 2017 baut darauf auf und zählt ähnlich, aber nicht gleich. Ein Punkt von hier heißt in Tests `esv15-1.2`.
- Das Original vergibt die Nummer 1.5 zweimal; hier 1.5a und 1.5b. 0.1 ist der Satz über der Tabelle.

Wo sich beide widersprechen, folgt das Programm der jüngeren Fassung:

| Punkt | Fassung 1.6 (2015) | Entwurf 2.0.0 (2017) | Programm |
|---|---|---|---|
| Formation und JMC hochladen | verboten | verlangt | lädt hoch |
| Checksummen für Turnierleiter, Beisitzer, Chairperson drucken | verlangt | verboten | druckt keine |
| Startliste nach dem finalen Stand erneut laden | verboten | freiwillig erlaubt | bis zum Beginn des ersten Turniers |

## Abgleich

| Nr. | Anforderung | Stand | Befund | Test |
|---|---|---|---|---|
| 0.1 | Nur Einzelturniere; Ergebnisse von Formation, JMC und Mannschaft dürfen sich nicht hochladen lassen | abweichend | Formation und JMC gehen an die ESV, wie es der Entwurf 2.0.0 verlangt. Mannschaft gibt es im Programm nicht | `tst_esv::formationMitZweiFinals` |
| 1.1 | Veranstaltung automatisch anlegen (freiwillig) | erfüllt | „Aus der ESV …“ | `tst_esvclient::uebernahme` |
| 1.2 | Startlisten: jeder Download überschreibt; Hinweis beim Öffnen und Warnung beim Turnierstart, solange der finale Stand fehlt; danach kein Download mehr; „entschuldigt“ hat Vorrang; Startsperren entfernen; Schrittverwarnung je Turnierart; höhere Klasse von Doppelstartern | teilweise | Alles gebaut bis auf eines: Nach dem finalen Stand lässt sich die Liste neu laden, bis das erste Turnier beginnt. Der Entwurf 2.0.0 erlaubt das | `tst_esvclient::startlisteErneut`, `tst_esvclient::uebernahme` |
| 1.3 | Ranglisten laden und Sterne automatisch setzen (freiwillig) | fehlt | Freiwillig. Der Client kann sie laden, Sterne setzt der Turnierleiter von Hand | – |
| 1.4 | Lizenzträger laden und prüfen (freiwillig) | erfüllt | kommt mit jeder Startliste, Suche nur mit vollständiger Nummer | `tst_esvclient::bestandDerLizenztraeger` |
| 1.5a | Aufstiegstabelle laden | fehlt | Entscheidung ADR-08: Ab 2027 ermittelt nur die ESV die Aufstiege (TSO E 8.3.1) | – |
| 1.5b | Ergebnis als Gesamtexport, Antwort anzeigen, Tänze in der Reihenfolge des Turniers | erfüllt | auch Zwischenergebnisse | `tst_esv::inhaltDesErgebnisses`, `tst_esvclient::ergebnis` |
| 1.6 | Ausgefallene Turniere melden, beim Gesamtexport von selbst, tageweise gesammelt | erfüllt | nach dem Endergebnis fragt das Programm nach offenen Ausfällen des Tages | `tst_esv::ausfallmeldung`, `tst_esvclient::weitereUploads` |
| 1.7 | Digitale Wertungszettel hochladen (freiwillig) | fehlt | Freiwillig. Die Zettel gibt es als Ausdruck und PDF, auch mit Unterschrift | – |
| 1.8 | Zugangsdaten nicht oder nur verschlüsselt speichern | erfüllt | Geheimspeicher des Systems | `tst_upload::geheimspeicherNurSitzung` |
| 1.9 | Kein Upload vor Hoffnungslauf oder B-Finale | erfüllt | `esv::uploadSperre` | Selbsttest „ESV senden: gesperrt vor Hoffnungslauf oder B-Finale“ |
| 2.1 | Turnier-ID speichern und übertragen, bei kombinierten Turnieren beide | erfüllt | | `tst_esv::vollstaendigesTurnierGegenSchema`, `tst_kombiniert::esv` |
| 2.2 | Aufstiegsdaten je Starter bis zum Ausscheiden ändern, Kennzeichen „Laufzettel drucken“, Zielwerte nie von Hand | fehlt | wie 1.5a. Das Startbuch wird nur angezeigt | – |
| 2.3 | Ohne Aufstiegsziel Maske sperren und keine Punkte ausgeben | gegenstandslos | Es gibt weder Maske noch Punkteausgabe | – |
| 2.4 | BSW-Paare nach dem Aufstieg in dieser Turnierart auf entschuldigt setzen | fehlt | hängt an 3.3 | – |
| 2.5 | Disqualifikation, Disqualifikation und Verwarnung wegen Schrittbegrenzung; die zweite Verwarnung führt zur Disqualifikation | erfüllt | | `tst_auswertung::schrittbegrenzung` |
| 2.6 | Check-in: Aufstiegsdaten ändern, Laufzettelpaare anzeigen | fehlt | wie 2.2 | – |
| 2.7 | Beim Turnierstart die Klasse laut Startbuch prüfen, Warnung mit vorgegebenem Wortlaut | erfüllt | | `tst_checkin::abweichendeKlasseLautStartbuch` |
| 3.1 | Keine Punkte für Paare ohne Aufstiegsziel | gegenstandslos | Das Programm berechnet keine Punkte | – |
| 3.2 | Keine Punkte für höherklassige Doppelstarter | gegenstandslos | wie 3.1 | – |
| 3.3 | Punkte, Platzierungen und Aufstieg nach jeder Runde bestimmen und an weitere Starts weitergeben | fehlt | wie 1.5a | – |
| 4.1 | Berichtigte Startliste mit Punkten, Platzierungen, fehlendem Rest und „LZ“ | teilweise | Liste vorhanden, diese Angaben nicht | `tst_druck::korrigierteStartliste` |
| 4.2 | Ausgeschiedene und Endrundenergebnis mit Punkten, Platzierung und Aufstieg | teilweise | Listen vorhanden, diese Angaben nicht | `tst_druck::qualifizierteUndAusgeschiedene`, `tst_druck::ergebnislisteStimmtMitSkating` |
| 4.3 | Laufzettel, gekoppelt an das Ergebnis und einzeln | fehlt | wie 1.5a; das Beispiel-Layout liegt nicht vor | – |
| 4.4 | Checksummen für Turnierleiter, Beisitzer und Chairperson drucken | abweichend | Der Entwurf 2.0.0 (dort 4.4) verbietet den Ausdruck | `tst_druck::keinPruefsummenzettelBeimDtv` |
| 4.5 | Verwarnung wegen Schrittbegrenzung auf „Qualifizierte Starter“ | erfüllt | | `tst_druck::qualifizierteUndAusgeschiedene` |
| 4.6 | WR-Zettel: Turniernummer, Runde und DTV-ID am oberen Rand, Kreuzvorgabe | erfüllt | gegen das Beispiel-Layout nicht geprüft | `tst_druck::wrZettelKreuzrunde` |
| 4.7 | Keine Aufstiegsangaben für Paare ohne Ziel, auch nicht im Export | gegenstandslos | Das Programm gibt keine aus | – |
| 4.8 | Keine Aufstiegsangaben für höherklassige Doppelstarter, auch nicht im Web-Export | gegenstandslos | wie 4.7 | – |
| 5.1 | Nachmeldungen nur mit Kennzeichen der ESV, sonst auch bei von Hand angelegten Veranstaltungen nicht; Abgleich mit der Starterliste nur in Nachmeldung und Check-in | teilweise | Turniere der ESV: erfüllt. Von Hand angelegte Turniere lassen Nachmeldungen zu; sie können weder Startlisten beziehen noch Ergebnisse hochladen | `tst_checkin::nachmeldungLautEsv`, `tst_esvclient::nachmelderAbgleichen` |

## Was dieser Katalog Neues verlangt

Gegenüber dem Entwurf von 2017 kam die Warnung beim Turnierstart ohne finalen Meldestand hinzu (1.2). Sie ist seit 2026-12-30 eingebaut.

## Fragen an die DTV-Geschäftsstelle

Ergänzen die Fragen in `anforderungen-dtv.md`.

1. Gilt für 0.1, 1.2 und 4.4 der Entwurf 2.0.0 oder die Fassung 1.6?
2. Dürfen von Hand angelegte Veranstaltungen ohne Verbindung zur ESV Nachmeldungen annehmen (5.1)?
3. Entfallen mit der TSO 2027 die Punkte 1.5a, 2.2 bis 2.4, 2.6, 3.1 bis 3.3, 4.1 bis 4.3, 4.7 und 4.8?

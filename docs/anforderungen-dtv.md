# Anforderungen des DTV an Turniersoftware (Zertifizierung)

Stand: 2026-12-26. In eigenen Worten zusammengefasst und gegen den Code gelesen (keine Bedienprüfung, kein Lauf gegen die ESV). Spalte „Test“: was den Punkt prüft. `tests/tst_nachweis.cpp` schlägt an, wenn ein erfüllter Punkt keinen Test hat oder ein genannter Test fehlt; `Selbsttest „…“` meint die Meldung aus `tanzturnier --selbsttest`, die so beginnt.

## Quelle

- „Elektronische Sportverwaltung – Zertifizierungsanforderungen Turniersoftware“, Deutscher Tanzsportverband, **Version 2.0.0-SNAPSHOT, Stand 30.12.2017**, 20 Seiten. Vom Nutzer geliefert; das PDF liegt nicht im Repo.
- **Das ist ein Entwurf:** „SNAPSHOT“, das Datum der Version steht dort als „xx.xx.2017“, die Abschaltung alter Tokens als „xx.xx.xxxx“.
- Daneben gelten zwei ältere Dokumente mit eigener Zählung: `anforderungen-dtv-2014.md` (Turnierverwaltung, Ausdrucke, digitale Wertung) und `anforderungen-esv-2015.md` (ESV, Fassung 1.6). Letztere widerspricht diesem Entwurf in drei Punkten, siehe dort.
- Letzte Fassung mit Datum laut Änderungshistorie: 1.6.1 vom 11.05.2015. Welche Fassung heute gilt, ist offen.
- Nicht vorhanden: die im Text genannten Beispiel-Layouts für Laufzettel und WR-Zettel.

## Verfahren

- Stufe 1: vollständige TSO-Konformität für die zu zertifizierenden Wettbewerbsarten.
- Stufe 2: die Anforderungen unten, je Wettbewerbsart: E = Einzel Standard/Latein/Kombination, F = Formation Standard/Latein, JE = JMC/Jazz Solo und Duo, JF = JMC/Jazz Gruppen und Formationen. Der Katalog 2.0.0-SNAPSHOT schreibt noch den alten Namen „JMD“.
- Nach der Zertifizierung vergibt der DTV ESV-Tokens für das nächstfolgende Release (Major oder Minor).
- Neuzertifizierungen für F und JMC gehen nur auf Schnittstellen-Level 2 (2.0.0). Für ein neues Programm mit E sagt der Text das nicht ausdrücklich.
- Kosten, Dauer, Gültigkeit und Ansprechpartner für den Antrag nennt das Dokument nicht.

## Abgleich Einzelwettbewerbe (Spalte E)

42 Pflichtpunkte: 30 erfüllt, 12 gegenstandslos. „Erfüllt“ heißt: im Code vorhanden, an der ESV nicht erprobt.

| Nr. | Anforderung | Stand | Befund | Test |
|---|---|---|---|---|
| 1.1 | Turniere über die Veranstaltungsschnittstelle anlegen; von Hand angelegte dürfen weder Startlisten beziehen noch Ergebnisse hochladen | erfüllt | Import gebaut. Hochgeladen wird nur, was aus der ESV übernommen wurde (`Turnier::ausEsv`); dessen Turniernummer ist gesperrt, eine Kopie gilt als von Hand angelegt. WDSF-Turniere in Deutschland: zuerst die ESV, erst danach die WDSF; direkt aus der WDSF nur nach Warnung und Bestätigung, dann ohne Startliste der ESV und ohne Hochladen (`schnittstelle-esv.md` 9.5b) | `tst_esvclient::uebernahme`, `tst_stammdaten::turnierDuplizieren`, Selbsttest „ESV senden: ein von Hand angelegtes Turnier geht nicht hinaus“ |
| 1.2 | Startliste laden; jeder Download überschreibt die gespeicherten Daten | erfüllt | Turnier → „ESV: Startliste aktualisieren …“ (`aktualisiereAusEsv`) | `tst_esvclient::startliste`, `tst_esvclient::startlisteErneut`, Selbsttest „ESV-Startliste: erneut geladen“ |
| 1.2.1 | Status der Startliste speichern; finalen Stand am Vortag oder ersten Tag laden | erfüllt | `Veranstaltung::esv` | `tst_esvclient::startlisteErneut`, Selbsttest „ESV-Herkunft: Meldestand, Kennzeichen und Aufstellung“ |
| 1.2.2 | Beim Öffnen am Vortag und an den Veranstaltungstagen warnen, wenn der Status nicht 2 ist | erfüllt | Warnung mit Angebot zum Laden | `tst_esvclient::startlisteErneut`, Selbsttest „ESV-Startliste: erneut geladen“ |
| 1.2.3 | Alle Starter importieren, auch entschuldigte; „entschuldigt“ im Programm hat Vorrang vor importiertem „anwesend“ | erfüllt | Eine Abmeldung im Programm bleibt beim erneuten Laden | `tst_esvclient::uebernahme`, `tst_esvclient::startlisteErneut` |
| 1.2.4 | Meldungen mit Startsperre automatisch entfernen | erfüllt | beim Anlegen und beim erneuten Laden; nicht in begonnenen Turnieren | `tst_esvclient::uebernahme`, `tst_esvclient::startlisteErneut` |
| 1.2.5 | Verwarnung wegen Schrittbegrenzung je Turnierart am Paar speichern | erfüllt | `Startbuchstand::verwarnungSchritt`, dazu die Vermerke der Runden | `tst_esvclient::nachmelderAbgleichen`, `tst_druck::qualifizierteUndAusgeschiedene` |
| 1.2.6 | Höhere Startklasse von Doppelstartern | erfüllt | `Starter::startbuch` | `tst_esvclient::uebernahme`, `tst_esvclient::startlisteErneut` |
| 1.2.9 | Stammdaten von Startern und Lizenzträgern nicht bearbeitbar | erfüllt | `ausEsv` an Startern, Wertungsrichtern und Turnierleitung sperrt Namen, Verein, IDs. Frei bleiben Startnummer, WDSF-ID, Kurzname, Musikthema, Trainer; an Lizenzträgern die DTV-ID, mit ihr wechselt die Person | Selbsttest „ESV-Stammdaten: Namen der Starter und Turniernummer sind nicht änderbar“, Selbsttest „ESV-Stammdaten: Name und Verein eines Wertungsrichters“ |
| 1.4 | Alle Lizenzträger zusammen mit der Startliste laden | erfüllt | Kommt mit jeder Startliste (`EsvVeranstaltungslader`); verschlüsselt auf dem Rechner (`esv/esvbestand.*`), Schlüssel im Geheimspeicher, nach sieben Tagen gelöscht | `tst_esvclient::bestandDerLizenztraeger`, Selbsttest „ESV-Lizenzträger: verschlüsselt abgelegt“ |
| 1.4.1 | Lizenzträger nach ID suchen; Suche vom Namen zur ID ist verboten | erfüllt | Turnier → „ESV: Lizenzträger suchen …“ und beim Eintragen der DTV-ID, auch ohne Netz. Nur mit vollständiger DE-Nummer; keine Suche nach Namen, keine Liste, kein Export | `tst_esvclient::bestandDerLizenztraeger`, Selbsttest „ESV-Lizenzträger: verschlüsselt abgelegt“ |
| 1.4.2 | TL, BS, Chairperson auf Turnierleiterlizenz prüfen und deutlich warnen | erfüllt | `warneLeitungslizenz` bei jeder Wahl von TL, BS und Chairperson. Annahme: JMC-Turniere verlangen `TL-JMC`, alle anderen `TL` | Selbsttest „ESV-Lizenzen: Warnung bei Turnierleiter, Beisitzer und Chairperson“ |
| 1.5 | Aufstiegstabelle laden | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV | – |
| 1.6 | Endergebnis hochladen, Antwort anzeigen, Kennzeichen `endergebnis`, Tänze in Turnierreihenfolge | erfüllt | `ergebnis.cpp`, ESV-Dialog; Formation Standard/Latein und JMC seit 2026-12-28, mit A- und B-Finale und Stichrunden (`schnittstelle-esv.md` 8.12) | `tst_esv::vollstaendigesTurnierGegenSchema`, `tst_esv::inhaltDesErgebnisses`, `tst_esvclient::ergebnis`, `tst_esv::formationMitZweiFinals`, `tst_esv::formationMitStichrunde` |
| 1.7.1 | Zwischenergebnis: Antwort anzeigen, `endergebnis` nicht wahr | erfüllt | ESV-Dialog | `tst_esv::vollstaendigesTurnierGegenSchema`, `tst_esv::vorTurnierendeOhneTabellen` |
| 1.7.2 | Kein Upload vor Hoffnungslauf bzw. B-Finale | erfüllt | `esv::uploadSperre`: gesperrt, solange die Besten einer Runde in keiner Folgerunde stehen. Bewusst ausgelegt: Redance ist seit 2026 entfallen, ein B-Finale legt das Programm nicht selbst an | Selbsttest „ESV senden: gesperrt vor Hoffnungslauf oder B-Finale“ |
| 1.8 | Ausgefallene Turniere melden, beim Gesamtexport automatisch, tageweise gesammelt | erfüllt | Turnier → „ESV: Ausgefallene Turniere melden …“ sendet alle offenen Ausfälle nach Tagen; nach einem Endergebnis fragt das Programm nach offenen Ausfällen desselben Tages | `tst_esv::ausfallmeldung`, `tst_esvclient::weitereUploads`, Selbsttest „ESV: ausgefallene Turniere gesammelt gemeldet“ |
| 1.9.1 | Digitale WR-Zettel an den Ergebnisupload koppeln | gegenstandslos | Der Upload (1.9) ist freiwillig und nicht angeboten | – |
| 1.10 | Zugangsdaten nicht oder nur verschlüsselt speichern | erfüllt | Geheimspeicher des Systems | `tst_upload::geheimspeicherNurSitzung`, Selbsttest „ESV-Zugang: gespeichert, Kennwort und Kennschlüssel nicht in den Einstellungen“ |
| 2.1 | Turnier-ID speichern und übertragen, auch bei kombinierten Turnieren | erfüllt | `turnierNummer`, `kombiniertMit` | `tst_esv::vollstaendigesTurnierGegenSchema`, `tst_kombiniert::esv` |
| 2.1.1 | Kombinierte Turniere: `platzGesamt*`, `platzTurnier*`, ursprüngliche Startgruppe | erfüllt | Form von `kombiniertMit` ist Annahme AP1.23 | `tst_kombiniert::esv`, `tst_kombiniert::teilergebnisKinderBisJugend` |
| 2.2 | Punkte und Platzierungen nur bei Laufzettelpaaren änderbar, bis zum Ausscheiden im ersten Turnier; Zielwerte nie | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV. Das Startbuch wird nur angezeigt | – |
| 2.3 | Ohne Aufstiegsziel: Maske sperren, keine Punkte ausgeben | gegenstandslos | Es gibt weder Maske noch Punkteausgabe | – |
| 2.4 | BSW-Paare nach erreichtem Aufstieg in dieser Turnierart auf entschuldigt setzen | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV | – |
| 2.5 | Disqualifikation, Disqualifikation und Verwarnung wegen Schrittbegrenzung; Verwarnung gilt je Turnierart für die ganze Veranstaltung, die zweite führt zur Disqualifikation | erfüllt | `schrittverwarnungVorhanden`: eigene Verwarnungen der Turnierart und die der Startliste; die zweite wird nach Rückfrage zur Disqualifikation. In die Ergebnisdatei kommt nur, was in diesem Turnier geschah | `tst_auswertung::schrittbegrenzung`, `tst_esv::tso2027VdUndMeldungstyp`, Selbsttest „Ablauf: zweite Verwarnung wegen Schrittbegrenzung“ |
| 2.6.1 | Check-in: Laufzettelpaar anzeigen, Aufstiegsdaten bearbeiten | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV. Das Startbuch wird nur angezeigt | – |
| 2.7 | Beim Turnierstart Klasse laut Startbuch prüfen, Warnung mit vorgegebenem Wortlaut | erfüllt | `abweichendeKlassen` vor „Turnier beginnen“, Wortlaut der Vorgabe | `tst_checkin::abweichendeKlasseLautStartbuch`, Selbsttest „Turnierstart: Warnung bei abweichender Klasse laut Startbuch“ |
| 2.8 | Mehrtägige Veranstaltung zusammenhängend; Warnung bei einer anderen Veranstaltung am Vor- oder Folgetag | erfüllt | Warnung beim Anlegen (`ordner::anNachbartagen`), für Dateien im Veranstaltungsordner | Selbsttest „Auswahl: andere Veranstaltung am Vor- oder Folgetag wird erkannt“ |
| 2.9 | Aktualisierte Startbuchdaten im Netz weitergeben | erfüllt | Mehrplatzbetrieb gebaut, das Startbuch kommt an jedem Platz an. Fortgeschrieben wird es ab 2027 nur in der ESV (E 8.3.1) | `tst_netzbetrieb::startbuchKommtBeimNebenplatzAn` |
| 3.1, 3.2 | Keine Punkte für Paare ohne Ziel und für höherklassige Doppelstarter | gegenstandslos | Das Programm berechnet keine Punkte | – |
| 3.3 | Punkte, Platzierungen, Aufstieg nach jeder Runde bestimmen und an weitere Starts vererben | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV | – |
| 4.1 | Korrigierte Startliste mit Punkten, Platzierungen, fehlendem Rest und „LZ“ | erfüllt | Liste vorhanden. TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV; die Angaben entfallen | `tst_druck::korrigierteStartliste` |
| 4.2 | Ergebnis nach jeder Runde mit Punkten, Platzierung, Aufstieg | erfüllt | Listen vorhanden. TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV; die Angaben entfallen | `tst_druck::ergebnislisteStimmtMitSkating` |
| 4.3 | Laufzettel automatisch mit dem Ergebnis drucken; ohne finalen Meldestand für jeden Starter | gegenstandslos | TSO 2027 E 8.3.1 geht vor: Aufstiegsplätze und Aufstiegspunkte ermittelt nur die ESV | – |
| 4.4 | Kein Ausdruck von Checksummenzetteln (Level 2) | erfüllt | Es gibt keinen | `tst_druck::keinPruefsummenzettelBeimDtv` |
| 4.5 | Verwarnung wegen Schrittbegrenzung auf „Qualifizierte Starter“ | erfüllt | Hinweiszeile auf „Qualifizierte Paare“ | `tst_druck::qualifizierteUndAusgeschiedene` |
| 4.6 | WR-Zettel: Turniernummer, Runde, DTV-ID am oberen Rand, Kreuzvorgabe | erfüllt | `WrZettel::kennzeile`, `vorgabe`; gegen das Beispiel-Layout nicht geprüft | `tst_druck::wrZettelKreuzrunde`, `tst_druck::wrZettelEndrunde` |
| 4.7, 4.8 | Keine Aufstiegsangaben für diese Paare in Listen und Exporten | gegenstandslos | wie 3.1 | – |
| 5.1 | Nachmeldung nur, wenn die ESV sie für das Turnier erlaubt; Abgleich mit der Starterliste je Wettbewerbsart | erfüllt | Nachmeldung zu Turnieren der ESV nur mit deren Kennzeichen (`nachmeldungGesperrt`), ausgenommen mittanzende Sieger und Aufsteiger. Dann kommt die Starterliste der Wettbewerbsart mit; Abgleich per Nummer im Nachmeldedialog und im Check-in, sonst nirgends. Sie liegt nur auf dem Rechner, der die Startliste geladen hat | `tst_checkin::nachmeldungLautEsv`, `tst_esvclient::nachmelderAbgleichen`, Selbsttest „ESV-Nachmelder: Startbuch im Check-in“ |
| 5.2 | Basis-URL frei wählbar | erfüllt | Zugangsdialog | `tst_esvclient::adresse`, Selbsttest „ESV-Zugang: ohne Adresse, mit http oder ohne Daten keine Anfrage“ |

Freiwillig: 1.2.9 (zweiter Eintrag dieser Nummer) Startliste als Datei, 1.2.10 erneuter Download nach finalem Stand (gebaut), 1.3 Ranglisten (gebaut), 1.4.3 Einzelabfrage (gebaut), 1.7 Zwischenergebnisse (gebaut), 1.9 digitale WR-Zettel, 2.6 Check-in (gebaut).

## Formationen und JMC (nur zusätzliche Punkte)

| Nr. | Gilt für | Anforderung | Stand | Test |
|---|---|---|---|---|
| 1.2.7 | F, JF | Aufstellung aus der Startliste übernehmen, `startaufstellung` für die erste Runde vormerken | erfüllt (`kern/aufstellung.*`) | `tst_aufstellung::jeRunde`, Selbsttest „ESV-Herkunft: Meldestand, Kennzeichen und Aufstellung“ |
| 1.6.1 | F, JF | Nur tatsächlich eingesetzte Aktive übertragen | erfüllt (`eingesetzteAktive`), auch im Turnierbericht je Runde | `tst_aufstellung::jeRunde`, `tst_druck::ergebnislisteFormation` |
| 1.6.2 | F, JF | Nach Stich- oder Relegationsrunde warnen, dass ein neuer Upload nötig ist | erfüllt (`erneuterUploadNoetig`); Relegationsrunden ohne Auswirkung auf das Ergebnis führt das Programm nicht | `tst_auswertung::stichrundenImTurnier` |
| 1.6.3 | F, JE, JF | Startreihenfolge je Runde übertragen | erfüllt: Startnummern in der ausgelosten Folge, so auch die Beschreibung im Schema. Für Stichrunden null, das Programm lost dort keine Folge | `tst_kombiniert::nichtNachAnhang5`, `tst_esv::formationMitZweiFinals` |
| 1.7.3 | F, JF | Kein Zwischenergebnis vor einer möglichen Stichrunde (`esv::uploadSperre`: nur Endergebnisse) | erfüllt | Selbsttest „ESV senden: gesperrt vor Hoffnungslauf oder B-Finale“ |
| 1.9.2 | F, JF | Digitale Wertung: Kreuze aus den Summen über alle Wertungsgebiete gegen die Vorgabe prüfen | erfüllt am Turnierrechner, auf der Webseite der Geräte und in den Digi-Apps (`kern/punktzettel.*`, Test `tst_digi::punkteJeWertungsgebiet`): Punkte je Gebiet, Summe, daraus Kreuze; Prüfung gegen Vorgabe und Summen beim Absenden. Beide Apps werden in der CI gebaut und getestet. JMC: Präsentationsfähigkeit, Technik, Choreographie (`tst_jmc::wertungsgebieteFuerAlle`) | `tst_digi::punkteJeWertungsgebiet`, `tst_formation::punktzettelGegenSummen`, `tst_jmc::wertungsgebieteFuerAlle` |
| 2.1.2 | F, JF | Kombinierte Startgruppen, Ergebnis nicht nach Anhang 5 | erfüllt (`gemeinsamTanzbar`, eigene Platzierung je Turnier) | `tst_kombiniert::nichtNachAnhang5` |
| 2.1.3 | JE | Solo männlich und weiblich kombinieren, Ergebnis nicht nach Anhang 5 | erfüllt | `tst_kombiniert::nichtNachAnhang5` |
| 2.10–2.10.2 | F, JF | Aufstellung vor jeder Runde ändern, auf Mindest-, Höchst- und Ausländerzahl prüfen, in fester Form sortiert anzeigen | erfüllt („Aufstellungen …“ vor dem Turnier und vor jeder Runde, auf Wunsch aus der digitalen Startaufstellung der ESV, Warnung vor dem Start, auch bei fehlender Angabe und zu vielen Ersatzleuten; ohne ESV von Hand) | `tst_aufstellung::jeRunde`, `tst_aufstellung::angabePflicht`, `tst_aufstellung::ersatz`, `tst_aufstellung::vonHand`, `tst_aufstellung::grenzen`, `tst_aufstellung::staatsangehoerigkeit` (Anteil Deutscher, 1. Bundesliga), `tst_aufstellung::darstellung`, Selbsttest „Aufstellung: Aktive in der Form des Formblatts“ |

Den Ablauf für JMC (Formation, Small Group, Solo, Duo) führt das Regelwerk TSO 2027 seit Revision 4; Auslegungen in `wettbewerbsarten/jmc.md` Abschnitt 8, Test `tst_jmc`.

## TSO 2027 gegen dieses Dokument

- Ab 2027 ermittelt ausschließlich die ESV die Aufstiege (E 8.3.1, `tso-2027-abgleich.md`). Das Dokument von 2017 verlangt die Berechnung im Programm. Betroffen: 1.5, 2.2, 2.4, 2.6.1, 2.9, 3.1–3.3, 4.1–4.3, 4.7, 4.8. Bei Widersprüchen gilt die neuere Unterlage (Festlegung des Nutzers vom 2026-12-30), hier die TSO. Die Bestätigung durch den DTV steht aus (Frage 2).
- Nachmeldungen: 5.1 lässt sie nur mit Kennzeichen der ESV zu. Die TSO 2027 (C 12.4) erlaubt sie in bestimmten Fällen. Ob die ESV das Kennzeichen dafür setzt, ist offen.

## Fragen an die DTV-Geschäftsstelle

1. Welche Fassung der Zertifizierungsanforderungen gilt, und ist 2.0.0 je beschlossen worden?
2. Entfallen mit der TSO 2027 Aufstiegsberechnung, Aufstiegstabelle und Laufzettel?
3. (erledigt 2026-12-29) Schnittstelle: nur noch 2.0, 1.6.2 ist bei der ESV abgeschaltet.
4. Wie laufen Antrag und Prüfung ab, mit welchen Kosten, welcher Dauer und Gültigkeit?
5. (teilweise erledigt 2026-12-29) Der Kennschlüssel liegt vor. Gilt er auch für das Testsystem, und darf er im Paket mitgeliefert werden?
6. Gibt es die Beispiel-Layouts für Laufzettel und WR-Zettel?

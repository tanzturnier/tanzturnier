# Druckstücke vom Altprogramm – Katalog und Abgleich

Stand 2026-12-25, gelesen aus der hier installierten Fassung des Altprogramms
(Menüs, Listenauswahl und Dialoge). Zweck: Unsere Ausdrucke sollen inhaltlich vollständig sein;
das Aussehen ist das eigene (Abschnitt 10). Die Namen links sind die Bezeichnungen, wie sie im Altprogramm
im Menü oder in der Listenauswahl stehen.

Beispiel-PDFs: 106 Stück (davon 32 Wertungsrichterzettel, siehe Abschnitt 9), gedruckt am 2026-12-25 aus einer Kopie der
Veranstaltung „Dance Sport Festival DSF 2026“ – siehe Abschnitt 8. Sie
enthalten echte Namen und liegen deshalb außerhalb des Repositorys.

Spalte „bei uns“: Kennung aus `listenkatalog()` in `src/druck/listen.cpp`;
„–“ = gibt es bei uns nicht, „?“ = erst am Beispiel-PDF zu entscheiden.

## 1. Vorbereitung (Menü Drucken)

| Altprogramm | bei uns | Anmerkung |
|---|---|---|
| Deckblatt (nur ohne Vorschau) | `deckblatt` | Begrüßungstext und Seitenränder einstellbar |
| Wertungsrichter | `wertungsrichter` | |
| Startliste | `startliste` | Option: mehrere Startlisten je Blatt |
| Programm (nur ohne Vorschau) | `programm` | |
| Blanko Endrundentabelle | `blanko-endrundentabelle` | |
| Blanko-WR-Zettel | – | leerer Wertungsrichterzettel |
| Korrigierte Startliste | `startliste-korrigiert` | |
| Korrigierte Startliste (nur Sternpaare) | – | |
| Wertungsrichter-Einsatzplan | `wr-einsatzplan` | |
| Wertungsrichter PIN-Liste | WR-PIN-Liste | ohne Katalogeintrag (`digilisten.cpp`) |
| TL/BS/PR-Einsatzplan | `einsatzplan-turnierleitung` | |
| Turnierlisten | (Druckdialog) | Dialog „Listen drucken“: Turnier, Liste, Runde – siehe 2–4 |
| Turnierbericht → komplett / Bericht / Anlage | `turnierbericht` | Anlage getrennt druckbar, „blanko ER-Tabellen anhängen“ |
| WDSF-Turnierbericht | `wdsf-turnierbericht` | immer englisch |
| Institutionsstatistik → Nach Institution / Nach Starts | – | |
| Startliste nach Institution | – | |
| Starter labels | – | Etiketten |
| Startnummern → Allgemein / Nach Institution (nur ohne Vorschau) | `startnummern` | Designprofil, von–bis |
| Gesamte Startliste | `gesamte-startliste` | |
| Startgebühren → Gebührenübersicht | `startgeld-abrechnung` | |
| Startgebühren → Gebühren nach Starter | `startgeld-abrechnung` | bei uns ein Abschnitt |
| Startgebühren → Grobabschätzung je Turnier | `startgeld-abrechnung` | dort das Soll je Turnier |
| Startgebühren → Einnahmeabrechnung | `startgeld-abrechnung` | |
| Urkunden | `urkunden` | fünf Profile, Urkundendesigner, Testdruck, 5-mm-Raster |
| Programmheft (Export) | – | |
| Zeitplan (Zeitplanmanager → Drucken) | `zeitplan` | |
| Rangliste anzeigen / drucken | – | |
| Laufzettel drucken / Einzelne Laufzettel nachdrucken | ? | Check-in; bei uns `checkin-codes` |
| Startnummer drucken (Einzelstarter) | `startnummern` | Nachdruck einer Nummer |
| Urkunde drucken (Einzelstarter) | `urkunden` | |
| Startgeldquittung / Quittungsbeleg drucken | Startgeldquittung | ohne Katalogeintrag |
| Teilnehmerstatistik → Drucken | – | |

## 2. Vor jeder Runde (Listen-Autodruck „Listen vor jeder Runde“)

| Altprogramm | bei uns | Anmerkung |
|---|---|---|
| Deckblatt (nur 1. Runde) | `deckblatt` | |
| Wertungsrichterzettel | `wr-zettel` | Option: mehrere je Blatt, Werbezeile |
| Rundenauslosung (nach Gruppen) / Startreihenfolge | `auslosung-gruppen` | |
| Rundenauslosung (nach Paaren) | `auslosung-paare` | |
| Rundenauslosung (Wertungsrichter) | – | |
| Rundenauslosung nach Runden | `auslosung-gruppen` | |
| Qualifizierte Starter | `qualifizierte` | |
| Direkt qual. Starter (nur bei Hoffnungsrunden) | – | |
| Qual. Paare für die nächste Runde (ohne Sterne) | – | |
| Teilnehmer der Hoffnungsrunde | – | |
| Ausgeschiedene Starter (ab 2. Runde) | `ausgeschiedene` | |
| Individ. Wertungen (nicht Mannschaft, ab 2. Runde) | `individuelle-wertungen` | „Individuelle Wertungen der ausgesch. Paare“ |
| Wertungen der vorigen Runde (ab 2. Runde) | `wertungen` | |
| Vorläufige Wertungstabelle (ab 2. Runde) | `wertungstabelle-vorlaeufig` | |
| Qualifikationsübersicht | `qualifikation` | |
| Kreuzanzahl-Übersicht | – | |
| Zwischenergebnisse und Auslosung/Startreihenfolge | – | Kombiliste |
| Vorstellung beim 1. Tanz (nur bei Einzel) | `vorstellung` | |
| Liste der LTVs/Nationen (ab 24er Runde) | `nationen-vereine` | |
| ER-Tabelle Leerformular (nur vor Finale) | `blanko-endrundentabelle` | |
| Urkunden ohne Plätze (nur vor Finale) | – | Urkunden für Finalteilnehmer |
| Urkunden für die ausgeschiedenen Starter | `urkunden` | bei uns über die Platzauswahl |
| Dig. ausgefüllte Wertungsrichterzettel | `wr-zettel-ausgefuellt` | bei uns aus allen erfassten Wertungen, ohne Bild der Unterschrift |
| Wertungsrichter-Checksummen / TL/BS-Checksummen | – | |
| Differenzreport Dig.+Man. Wertung | – | |
| Startbuchaufkleber | – | |
| Trennblatt | – | |

## 3. Nach der Endrunde (Listen-Autodruck „Listen nach der Endrunde“)

| Altprogramm | bei uns | Anmerkung |
|---|---|---|
| Endrundenergebnis | `ergebnisliste` | auch „Endrundenergebnis der einzelnen Tänze“ |
| Endergebnis nach Platz | `ergebnisliste` | bei uns mit dem Endrundenergebnis in einem Stück |
| Ergebnis mit Punkten | – | |
| Ergebnis nach LTV (nur GM, DM) | `ergebnis-ltv` | |
| Ergebnis Vereinswertung / Regelturniere | – | |
| Startliste mit Ergebnis | `startliste-ergebnis` | |
| Wertungstabelle Endrunde | `wertungstabelle` | |
| Wertungstabelle Skating (nur bei Bedarf) | `wertungstabelle-skating` | Regel 10 und 11 |
| Wertungstabelle B-Finale (nur bei Bedarf) | – | |
| Wertungstabelle Gesamt | `wertungstabelle-gesamt` | |
| Individ. Wertungen (nicht bei Mannschaft) | `individuelle-wertungen` | |
| Wertungsanalyse | – | Rechenweg der Prozentwerte unbekannt |
| Urkunden | `urkunden` | auch „Urkunden des kl. Finales“ |
| Startnummern | `startnummern` | |
| Anlage zum Turnierbericht | `turnierbericht` | |
| DTV-Ausdruck (TB+Anl., Startl. Erg., Wert-Tab. ER+Skat.+Ges.) | Unterlagenpaket | Sammelauftrag |
| Checksummen | – | Rechenweg unbekannt |
| Startbuchaufkleber | – | |

## 4. Sonderfälle der Rundenfolge

| Altprogramm | bei uns | Anmerkung |
|---|---|---|
| Stichrunde: Wertungsrichterzettel, Stichrundenergebnis | `stichrunde-zettel`, `stichrunde-wertung` | „Qualifikationsstichrunde um Plätze …“ |
| Ergebnis des Kleinen Finales / des B-Finales | – | |
| Wertungen Gr. Finale / Kl. Finale / B-Finale | – | |
| Ergebnis Sichtung, Battle-Sichtung | – | |
| Kür-Ergebnis | – | |
| Endergebnis Gesamt / Standard / Latein | – | Kombination |

## 5. Was das Altprogramm nicht hat, wir aber drucken

`panels`, `offizielle`, `siegerehrung`, `medaillenspiegel`, `ajs-zettel`,
`ajs-ergebnis`, `ajs-einzelwertungen`, `checkin-codes`, Ablaufplan.

## 6. Einstellungen, die den Aufbau aller Listen ändern

Aus „Optionen → Drucken allg.“ und der Einstellungsdatei:

- Namensfolge: Vorname Nachname / Nachname, Vorname (getrennt für Paare und
  für TL/WR); Nachname in Großbuchstaben
- Reihenfolge Partner/Partnerin, Trennzeichen zwischen den Partnern (`/`)
- 2. Partner bündig untereinander (nur Startliste)
- keinen Rahmen drucken, Hintergrund weiß
- mehrere Startlisten je Blatt (Programmdruck), mehrere Wertungsrichterzettel
  je Blatt
- individuelle Werbeinfozeile auf dem Wertungszettel
- Sprache der Ausdrucke getrennt für Turnierlisten (`EN/DE`, zweisprachig) und
  Veranstaltungslisten (`DE`)
- Vereinsangabe bei DTV-Paaren, Text statt Verein (`Germany`)
- Deckblatt: Kopf- und Fußrand, zehn Zeilen Begrüßungstext
- Druckdialog: Drucker, Druckqualität, Exemplare, „bis zu Platz / ab Platz“,
  „Deckblatt drucken“, „incl. Help list“, „Vorschau anzeigen“, „Fenster nach
  Listendruck nicht schließen“
- Autodruck: fünf Profile, je Profil Listenfolge vor jeder Runde und nach der
  Endrunde, je Liste Anzahl und Drucker (bis zu sechs Drucker)

## 7. Verwandt: Textvorlagen des HTML-/Textexports

Keine Druckvorlagen, aber derselbe inhaltliche Aufbau, als lesbare Vorlagen
mit Platzhaltern unter `vorlagen\` (deutsch) und
`…\Templates\` (englisch), je für `einzel`, `formation`, `mannschaft`:

`deckblat`, `starter`, `rundenlosung`, `zwergebn`, `ergebnis`, `ergwert`,
`ergwert2`, `werttabendr`, `werttabskat`, `werttabges`, `report`.

Urkundenprofile stehen in `urkunden.ini` (je Feld: Text mit Platzhalter wie
`<Paar>`, `<Grp+Kl+Art>`, `<PlatzEigeneKlasse>`, Lage in mm, Schrift, Größe,
Farbe, Ausrichtung).

## 8. Beispiel-PDFs

Ablage: `C:\Users\johannes\Documents\Tanzturnier\altprogramm-druckbeispiele`
(nicht im Repository, echte Teilnehmerdaten). Das Altprogramm hat keine eigene
PDF-Ausgabe; gedruckt wurde über „Microsoft Print to PDF“.

Dateiname: `<Turnier>_<Runde>_<Liste>.pdf` für Listen aus dem Dialog „Listen
drucken“, `turnier_…` und `veranstaltung_…` für die Punkte des Druckmenüs.

| Dateien | Inhalt |
|---|---|
| `ot-hgr-a-latein_vorrunde_*` (10) | alle Listen einer Vorrunde, DTV-Turnier, deutsch |
| `ot-hgr-a-latein_1-zwischenrunde_*` (11) | alle Listen einer Zwischenrunde |
| `ot-hgr-a-latein_endrunde_*` (14) | alle Listen einer Endrunde |
| `ot-kin-d-latein_endrunde_wertungstabelle-skating` | Skating-Tabelle (nur bei Bedarf angeboten) |
| `wdsf-open-std-sen1_vorrunde_*` (10), `…_endrunde_*` (14) | dieselben Listen bei einem WDSF-Turnier, englisch, mit „Liste der Nationen“ und „Wertungsanalyse“ |
| `wdsf-open-lat-solo-jun1_endrunde_*` (7) | Solo-Wettbewerb |
| `wdsf-open-std-jun2_endrunde_*` (2) | Skating report, Analysis of marking |
| `wdsf-wm-std-sen3_endrunde_rundenauslosung-*` (2) | Auslosung einer Endrunde (nur bei Weltmeisterschaften angeboten) |
| `turnier_*` (5) | Startliste, Korrigierte Startliste, Turnierbericht mit Anlage, WDSF-Turnierbericht, Startnummern |
| `veranstaltung_*` (13) | Deckblatt, Programm, Wertungsrichter, Blanko-Endrundentabelle, WR-Einsatzplan, WR-PIN-Liste, TL/BS/PR-Einsatzplan, WDSF-Wertungsrichter-Checksummen, Gesamtstartliste, vier Startgebührenlisten |

Was der Dialog „Listen drucken“ je Runde anbietet (so gelesen):

- Vor-/Zwischenrunde: Liste der Nationen (nur WDSF), qualifizierte Paare,
  Liste zur Paarvorstellung beim 1. Tanz, Rundenauslosung nach Runden,
  Rundenauslosung nach Paaren, ausgeschiedene Paare der Vorrunde (ab 2. Runde),
  Wertungsrichterzettel, Wertungen, individuelle Wertungen, Vorläufige
  Wertungstabelle, Ausgefüllte Wertungsrichterzettel, Urkunden
- Endrunde: Liste der Nationen, qualifizierte Paare, ausgeschiedene Paare,
  Wertungsrichterzettel, Urkunden (Finalisten) ohne Plätze, Wertungstabelle
  Endrunde, Endergebnis nach Platz, Ergebnis nach LTV, individuelle Wertungen,
  Endrundenergebnis, Wertungstabelle Gesamt, Startliste mit Endergebnis,
  Wertungstabelle Skating (bei Bedarf), Urkunden, TL/BS-Checksummen,
  Ausgefüllte Wertungsrichterzettel, Wertungsanalyse (nur WDSF)

Auffälligkeiten:

- „qualifizierte Paare“ der Vorrunde trägt die Überschrift „Teilnehmer der
  Vorrunde“.
- Die Korrigierte Startliste druckt ohne Vorschau je Turnier des Tages einen
  eigenen Druckauftrag.
- Turnierbericht: Vorgabe zwei Exemplare; Bericht und Anlage in einem Auftrag.
- Der letzte Punkt des Druckmenüs erzeugt bei dieser Veranstaltung „WDSF
  scoring check sums“ je Wertungsrichter (Vorgabe drei Exemplare).

Nicht brauchbar oder nicht erzeugt:

- Urkunden (4 Dateien) und Startnummern sind leer: In der Kopie der
  Veranstaltung sind die Layoutprofile ohne Inhalt („Layout 1“ …).
- Korrigierte Startliste (nur Sternpaare), Institutionslisten, Starter labels,
  Startbuchaufkleber, Trennblatt, Laufzettel, Quittung, Rangliste,
  Teilnehmerstatistik: im Druckmenü dieser Veranstaltung nicht vorhanden oder
  nicht gedruckt.
- Stichrunde, Kleines Finale/B-Finale, Hoffnungsrunde, Formation, Mannschaft:
  kommen in dieser Veranstaltung nicht vor.

## 9. Formen des Wertungsrichterzettels

Aus den Beispiel-PDFs (`*wertungsrichterzettel.pdf`), am Textinhalt gelesen.
Immer A4 hoch. Kopf: Datum, Ort, Fläche, Klasse, Runde, „Seite“; oben rechts
die Kennzeile `Turniernummer # Runde # Verbands-ID` (Runde `1`, `2` …, `F` =
Endrunde; die Verbands-ID fehlt bei WDSF-Turnieren). Fuß: „Unterschrift:“,
darunter Kürzel und Name des Wertungsrichters, rechts Paarzahl und Vorgabe.

| Form | Aufbau | Blätter | Beispiel |
|---|---|---|---|
| Kreuzzettel, kleines Feld | alle Tänze untereinander, je Block 15 Startnummern, letzte Zeile „Summe“; rechts unten „18 Paare / 12 Kreuze“ | 1 je WR | `ot-hgr-a-latein_vorrunde`, `…_1-zwischenrunde`, `ot-kin-d-latein_vorrunde` (4 Tänze) |
| Kreuzzettel, großes Feld | **ein Tanz je Blatt**, bis zu 10 Blöcke à 15 Startnummern, ohne Summenzeile; „150 Couples / 126 Marks“ | 1 je WR und Tanz (9 × 5 = 45) | `wdsf-wm-std-sen3_vorrunde` |
| Platzzettel Endrunde | ein Tanz je Zettel, Startnummern in einer Zeile, „6 Paare / Aufstellung an Pos. 1“ | 1 je WR und Tanz (7 × 5 = 35) | `ot-hgr-a-latein_endrunde`, `ot-kin-d-latein_endrunde` (28), `wdsf-wm-std-sen3_endrunde` |
| Platzzettel, mehrere je Blatt | derselbe Zettel, alle Tänze eines WR untereinander auf einem Blatt (Option „mehrere Wertungsrichterzettel auf ein Blatt“) | 1 je WR (7 statt 35) | `variante-mehrere-je-blatt_ot-hgr-a-latein_endrunde` |
| Solo, Vorrunde | je Block Startnummernzeile und Zeile „Mark“; „81 Solos / 62 Marks“ | 1 je WR und Tanz | `wdsf-wm-lat-solo_vorrunde` |
| Solo, Endrunde | wie Platzzettel, Zeile „Place“, „6 Solos“ | 1 je WR | `wdsf-open-lat-solo-jun1_endrunde`, `wdsf-wm-lat-solo_endrunde` |
| Englische Fassung | wie oben mit „Date / Location / Comp / Round / Page / No. / Sum / Signature / Couples / Marks / Set up at pos.“ | – | alle `wdsf-…` |
| Ausgefüllter Zettel (digitale Wertung) | immer alle Tänze auf einem Blatt je WR; Kreuze als `X`/`-` mit Summe bzw. Plätze als Ziffern; statt Druckzeit die Gerätekennung („Digi1705“) | 1 je WR (großes Feld: mehr) | `…_ausgefuellte-wertungsrichterzettel` |

Beobachtungen:

- Die Option „mehrere je Blatt“ ändert nur die Endrunde; der Kreuzzettel der
  Vorrunde bleibt gleich.
- Die Werbeinfozeile („Individuelle Wertungszettel“, eigener Text statt
  „Standardzeile“) erschien trotz gesetzter Option in keinem PDF.
- Nicht erzeugt: Zettel nach Gruppen sortiert (Hinweistext im Programm: „Bei
  mehr als 15 Startern pro Gruppe können die Wertungszettel nur nach Nummern
  sortiert gedruckt werden“), Blanko-WR-Zettel, Stichrunde, Formation.

## 10. Abgleich unserer Ausdrucke (2026-12-25)

Der Abgleich gilt nur für den Inhalt. Das Seitenbild ist seit 2026-12-26 wieder
das eigene; Rahmen, Balken und Spaltenfolge der Beispiele sind nicht das Vorbild.

Inhalt, der auf jeder Liste stehen muss:

- Angaben zum Turnier: Datum, Ort, Form, Startgruppe, Startklasse, Turnierart;
  je nach Liste dazu Veranstalter, Ausrichter, Paare, Kreuzvorgabe, Majorität
  und die Kurzzeile mit WR, TL und BS.
- Name der Liste mit Runde: „Wertungen der …“, „Rundenauslosung für die …“,
  „Qualifizierte Paare für die …“, „Ausgeschiedene Paare der …“.
- Ergebnislisten: Platz, Nr., Paar, Verein mit LTV, geschlagene Paare.
- Wertungstabelle Endrunde: Majorität; „Summe“ ist die laufende Summe der
  Tanzplätze.
- Wertungstabelle gesamt/vorläufig: Wertungsrichter × Startnummern, 15 je
  Seite. Die Kreuze je Tanz stehen in `individuelle-wertungen` und `wertungen`.
- Wertungen der Runde: zuerst Paar × Wertungsrichter, danach die Aufstellung je
  Tanz.
- Wertungsrichterzettel nach Abschnitt 9; bis zu fünf Endrundenzettel je Blatt.

Eigenes Seitenbild (`src/druck/zeichnen.cpp`):

- Kein Seitenrahmen, kein Titelbalken, kein Angabenkasten, kein Turnierkürzel
  hinter dem Kopf (das steht nur auf den Wertungsrichterzetteln).
- Kopf auf jeder Seite: Veranstaltung groß, darunter Datum und Ort; dann links
  das Turnier, rechts der Name der Liste, darunter eine Linie.
- Angaben zum Turnier nur auf der ersten Seite, darunter eine feine graue Linie.
- Tabellen mit grau hinterlegtem Spaltenkopf und hellen Zeilenstreifen;
  Spaltenlinien nur in Wertungstabellen, fein und grau.
- Der Verein hat eine eigene Spalte, der Platz steht vorn. Lange Namen brechen
  in der Zelle um (höchstens drei Zeilen).
- Wertungsrichterzettel sind Formulare und behalten ihren Rahmen.

Weitere Unterschiede: Die Spalte „Punkte“ heißt bei uns „Geschl.“ (TSO C 16.2.2);
Unterschriftslinien nur bei papierhafter Durchführung (TSO D 7.2); die
eingekreisten Plätze (Bedeutung nicht geklärt) fehlen.

Nicht nachgebaut: Wertungsanalyse und Checksummen, weil der Rechenweg aus den
PDFs nicht hervorgeht, sowie die übrigen Zeilen mit „–“.

## Offen

- Die Listennummern des Autodrucks in der Einstellungsdatei (`AutoVRliste`, `AutoERliste`)
  sind den Namen noch nicht zugeordnet.
- Zeilen mit „?“ am Beispiel entscheiden.

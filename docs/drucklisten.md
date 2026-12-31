# Gedruckte Listen: Inhalt und Seitenbild

Alle Listen stehen in `listenkatalog()` (`src/druck/listen.cpp`), gezeichnet
werden sie in `src/druck/zeichnen.cpp`.

## Inhalt

- Angaben zum Turnier: Datum, Ort, Form, Startgruppe, Startklasse, Turnierart;
  je nach Liste dazu Veranstalter, Ausrichter, Paare, Kreuzvorgabe, Majorität
  und die Kurzzeile mit WR, TL und BS.
- Name der Liste mit Runde: „Wertungen der …“, „Rundenauslosung für die …“,
  „Qualifizierte Paare für die …“, „Ausgeschiedene Paare der …“.
- Duell-Finale: `auslosung-gruppen` nennt je Tanz die drei Gruppen zu zwei Paaren, der Wertungsrichterzettel AJS wiederholt sie unter der Tabelle.
- Finale mit Solotänzen: `auslosung-gruppen` heißt „Startfolge der Solotänze“ und
  zeigt je Solotanz Position, Nr., Paar und Verein oder Land, darunter die Tanzfolge.
  `auslosung-paare` nennt je Paar die Position in den Solotänzen.
- Ergebnislisten: Platz, Nr., Paar, Verein mit LTV, geschlagene Paare
  („Geschl.“, TSO C 16.2.2).
- Führendes Turnier einer Kombination: „Gesamtergebnis (gemeinsam mit …)“ über der gemeinsamen Liste
- Partnerturnier einer Kombination: Startliste, korrigierte Startliste und Turnierbericht nennen nur dessen Paare, gezählt
  auch je Runde. Runden, Leitung und Wertungsgericht kommen aus dem führenden Turnier, dessen Bericht nennt das ganze Feld.
- Kleines Finale, Platzierungsrunde, Hoffnungsrunde: Die Qualifikationsübersicht nennt als Ziel die Runde der Gewählten und
  bei den übrigen die Runde, in der sie weitertanzen.
- Qualifizierte, Ausgeschiedene und Qualifikationsübersicht warnen in der Vorschau und auf dem Blatt, wenn die Wertungen nach
  einer Korrektur ein anderes Feld ergeben als das der angelegten nächsten Runde.
- Vorstellungsliste und Auslosungen: ohne Paare, die vor der Runde ausgefallen oder disqualifiziert sind, und ohne den Grund.
- Sichtung (TAF): Die Ergebnisliste ordnet nach Klasse, darin nach Startnummer. Die Folge der Punkte ist intern (D.9.2).
- WDSF: Turnierbericht und Deckblatt nennen zu Offiziellen und Wertungsrichtern die Nation
- Wertungstabelle Endrunde: Majorität; „Summe“ ist die laufende Summe der
  Tanzplätze.
  Gedruckt werden die Plätze, mit denen gerechnet wurde: Bei Lift, Aufgabe und
  Disqualifikation weichen sie vom Wertungszettel ab (F I 6.7.2, 6.7.5).
- Absolut gewertete Endrunde (AJS 3.0): Statt „Wertungstabelle Endrunde“ und „Wertungstabelle Skating“ gibt es
  „Ergebnisliste AJS“ (Punkte je Tanz und Komponente) und „Einzelwertungen AJS“ (nur für die Turnierleitung,
  nicht aushängen). Die Ergebnisliste nennt Punkte je Tanz statt Tanzplätzen. „Wertungen der Runde“ zeigt
  bei jeder dieser Runden die Punkte. AJS 24 vergibt Plätze: Tanzplätze, Regel und „Wertungstabelle
  Skating“ bleiben, nur „Wertungstabelle Endrunde“ entfällt.
  Die „Ergebnisliste AJS“ hängt aus und nennt deshalb keinen Grund für Disqualifikation oder
  Abzug; er steht in „Einzelwertungen AJS“ und im Turnierbericht.
- Urkunden: Solange eine angesetzte Stichrunde offen ist, gibt es keine, wie bei der Siegerehrungsliste.
- Wertungstabelle gesamt/vorläufig: Wertungsrichter × Startnummern, 15 je
  Seite. Die Kreuze je Tanz stehen in `individuelle-wertungen` und `wertungen`.
- Wertungen der Runde: zuerst Paar × Wertungsrichter, danach die Aufstellung je
  Tanz.
- Wertungsabweichungen (AJS und Endrunde): nur für die Chairperson, nicht aushängen
  (`docs/wertungsabweichung.md`).
- Unterschriftslinien nur bei papierhafter Durchführung (TSO D 7.2) und bei
  WDSF-Turnieren.

## Seitenbild

- Kopf auf jeder Seite: Veranstaltung groß, darunter Datum und Ort; dann links
  das Turnier, rechts der Name der Liste, darunter eine Linie.
- Angaben zum Turnier nur auf der ersten Seite, darunter eine feine graue Linie.
- Kein Rahmen um die Seite, kein Titelbalken, kein Kasten um die Angaben.
- Tabellen mit grau hinterlegtem Spaltenkopf und hellen Zeilenstreifen;
  Spaltenlinien nur in Wertungstabellen, fein und grau.
- Der Verein hat eine eigene Spalte, der Platz steht vorn. Lange Namen brechen
  in der Zelle um (höchstens drei Zeilen).

## Abgleich der digitalen Wertung

- A4 quer, je Turnier: oben die Übersicht aller Runden mit Zahl der verglichenen, abweichenden und nicht
  verglichenen Bögen, darunter je Runde die Abweichungen (Wertungsrichter, Tanz, Startnummer, abgegeben,
  gewertet, Zeitpunkt, Name, Begründung) und die Korrekturen am Gerät.
- „Keine Abweichung“ steht nur für tatsächlich verglichene Bögen. Papier und fehlende Digi-Daten haben eigene Spalten.
- Trägt oben den Vermerk „Vertraulich“. Nicht verfügbar, wenn im Turnier nichts digital abgegeben wurde.
- Inhalt und Datenquelle: `digitale-wertung.md`, „Abgleich der digitalen Wertung“.

## Wertungsrichterzettel

- Formular mit Rahmen; das Turnierkürzel steht grau im Kopf.
- Kreuzrunde: je Wertungsrichter ein Zettel mit allen Tänzen und Summenzeile, in
  Blöcken zu 15 Startnummern. Passt das nicht auf ein Blatt, je Tanz ein Zettel.
  Die Eingabe springt in derselben Reihenfolge weiter (`zettelaufteilung`, `zettelfolge` in `src/druck/druck.h`).
  - Die Gruppe steht nicht auf dem Zettel, auch nicht mit „Zettel erst nach Gruppe“; dort
    trennt eine dicke senkrechte Linie die Gruppen. Die Einteilung nennen die Rundenauslosungen.
- Endrunde: je Wertungsrichter und Tanz ein Zettel, bis zu fünf desselben Wertungsrichters je Blatt.
  Der AJS-Zettel nennt zu jedem Solotanz die Startposition (Spalte „Pos.“).
- Ausgefüllte Zettel zeigen einen Lift als „L“: in der Endrunde statt des Platzes (F I 6.7.2), in der Kreuzrunde neben
  dem Kreuz („X L“, „- L“), weil es dort weiter zählt.
- Formation und Solo-Formation (RJS, TSO G I 17.5, D 12.2; seit 2026-12-27): Zettel in der
  Form des DTV-Formulars „Formationen Standard/Latein RJS“ vom 01.01.2026
  (`wr_a4_form_stdlat-rjs.pdf`), ohne Logo. Erst UNTEN (TQ, MM), dann OBEN
  (TS, CP), Startnummern in Auftrittsfolge (G I 18.2), 14 je Zettel, der Rest auf einem Folgezettel.
  - Name, Liga, Runde usw. sind eingedruckt. „Bereich“ ist die Staffel der 2. Bundesliga
    (Ligabereich, G I 5.1.1); so gelesen, das Formular erklärt das Feld nicht.
  - Über dem Rahmen, zusätzlich zum Formular: Kreuzvorgabe, Folgeseite und Kennzeile.
  - Druck erst, wenn die WR-Gruppen gelost sind.
  - Ausgefüllte Zettel zeigen Kreuz oder Platz. Punkte gibt es nur im Ausdruck der digitalen
    Wertungsbögen; bei Papier erfasst sie das Programm nicht.
  - Stichrunden haben seit 2026-12-29 denselben Zettel; die WR-Gruppen werden für sie neu gelost.

# Gedruckte Listen: Inhalt und Seitenbild

Alle Listen stehen in `listenkatalog()` (`src/druck/listen.cpp`), gezeichnet
werden sie in `src/druck/zeichnen.cpp`.

## Inhalt

- Angaben zum Turnier: Datum, Ort, Form, Startgruppe, Startklasse, Turnierart;
  je nach Liste dazu Veranstalter, Ausrichter, Paare, Kreuzvorgabe, Majorität
  und die Kurzzeile mit WR, TL und BS.
- Name der Liste mit Runde: „Wertungen der …“, „Rundenauslosung für die …“,
  „Qualifizierte Paare für die …“, „Ausgeschiedene Paare der …“.
- Ergebnislisten: Platz, Nr., Paar, Verein mit LTV, geschlagene Paare
  („Geschl.“, TSO C 16.2.2).
- Wertungstabelle Endrunde: Majorität; „Summe“ ist die laufende Summe der
  Tanzplätze.
- Wertungstabelle gesamt/vorläufig: Wertungsrichter × Startnummern, 15 je
  Seite. Die Kreuze je Tanz stehen in `individuelle-wertungen` und `wertungen`.
- Wertungen der Runde: zuerst Paar × Wertungsrichter, danach die Aufstellung je
  Tanz.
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

## Wertungsrichterzettel

- Formular mit Rahmen; das Turnierkürzel steht grau im Kopf.
- Kreuzrunde: je Wertungsrichter ein Zettel mit allen Tänzen und Summenzeile, in
  Blöcken zu 15 Startnummern. Passt das nicht auf ein Blatt, je Tanz ein Zettel.
- Endrunde: je Wertungsrichter und Tanz ein Zettel, bis zu fünf je Blatt.

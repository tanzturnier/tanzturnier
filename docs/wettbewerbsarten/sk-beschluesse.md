# Beschlüsse der Sportkommission: Abgleich mit dem Programm

Stand: 2026-12-27.

- Quelle: https://www.tanzsport.de/de/sportwelt/sportbetrieb/beschluesse-sportkommission, alle dort verlinkten PDFs (Beschlüsse 44 bis 154 mit Lücken, Umlaufbeschlüsse B9 bis B18, Sammelprotokolle 2024). Sie sind heruntergeladen und nach Themen durchgesehen; genau gelesen sind die unten genannten.
- Gegenprobe: `TSO_ab-2027-01-01.pdf` von derselben Website (Dateistand 18.12.2026). Wo Beschluss und TSO sich widersprechen, gilt hier die TSO.

## Stimmt mit dem Programm überein

| Beschluss | Inhalt | Programm |
|---|---|---|
| 91, 92, 103 | RJS, Solo-Formationen, 6/8/10 Wertungsrichter | siehe `formation.md` |
| 93, 142 | Oberliga für Formationen, DM der Solo-Formationen | im Regelwerk |
| 84, 147 | Kreuzvorgabe über 96 Paare; Spalte „Paare im Turnier“ | `regeln.runden`, zählt Paare im Turnier |
| 127 | Kreuzvorgabe minus gesetzte Sternchenpaare | `sternchen.kreuzformel` = `abzug` |
| 125 | Ermahnung, Verwarnung, Disqualifikation; Kontrolle nur mit Vorrunde oder General Look | `Runde::schrittvermerke`; die Ermahnung steht nur im Protokoll der Kontrollkommission |
| 48 | Auslosung je Tanz, ab der 96er Runde eine Einteilung für alle Tänze | Auslosung |
| 60 | D-Klasse ohne Wiener Walzer bzw. Paso Doble, C-Klasse alle Tänze | `taenzeJeKlasse` |
| 135 | Start = Betreten der Fläche zum ersten Tanz | nur Anwesende in die erste Runde |
| 131, 132, 140, 146 | Aufstiegspunkte und -plätze 2027 | rechnet ab 2027 die ESV (E 8.3.1) |
| 116 | Equality-Paare nur bei offenen und Ranglistenturnieren | `ausgeschlosseneFormen` |

## Lücken

1. **Errechnete Kombination (95, TSO F I 6.8.3.2):** umgesetzt am 2026-12-27: „Turnier → Errechnete Kombination …“ verknüpft ein Standard- und ein Lateinturnier derselben Veranstaltung und rechnet nach dem Beschluss (nur Paare aus beiden, bereinigte Plätze addieren, kleinste Summe gewinnt, gleiche Summe = geteilter Platz, kein Skating). Liste, Siegerehrungsliste, Urkunden, Webseite. Nicht an die ESV gemeldet. Annahmen in `breitensport-equality-kombination.md`, Abschnitt 6.6.
2. **Solo und Synchro Duo Standard/Latein (130, 129, 131; TSO F Teil III).** umgesetzt am 2026-12-27: eigene Wettbewerbsarten in der TSO 2027 mit Startgruppen, Klassen, Tänzen, Turnierformen, Doppelstart und Kombination nach F III, dazu ESV-Import und Ergebnisdatei. Die ESV-Schlüssel sind angenommen; Annahmen in `solo-synchro-dtv.md`.
3. **Staatsangehörigkeit in der 1. Bundesliga (B18, TSO G I 11.12 und G II 61.12).** Mindestens 50 % der Startenden müssen Deutsche sein. umgesetzt am 2026-12-27: Der Anteil steht als `staatsangehoerigkeit` im Regelwerk 2027, geprüft wird je Runde im Dialog „Aufstellungen“ und vor dem Start der Runde (Hinweis, keine Sperre). Fehlende Nationalität wird eigens gemeldet. Annahmen F-A14 bis F-A17 in `formation.md`.
4. **Ranglistengleichstand der JMC-Ligen (139, TSO I 23.1.2, 23.1.3).** umgesetzt am 2026-12-27: Turnier → „Ligatabelle …“, Skating über die Ligaturniere, Kreuze aus Vorrunden werden in Plätze umgerechnet. Auslegungen L-A1 bis L-A6 in `jmc.md`, Abschnitt 9.
5. **Trickbegrenzung bei Formationen (93, TSO G I 8.3.1).** Erst Verwarnung, dann Disqualifikation. umgesetzt am 2026-12-27: „Sonderfall → Trickbegrenzung …“ im Ablauf, für die Probe und jede Runde, mit Vorschlag der Disqualifikation; Ergebnisliste und Turnierbericht führen die Vermerke. Annahmen F-A18 bis F-A20 in `formation.md`.

## Widersprüche zwischen Beschluss und TSO

- **WR-Zahl bei JMC-Qualifikationsturnieren:** Beschluss 137 senkt sie auf 5. D 8.1.3.1 der TSO 2027 nennt weiter „sieben oder fünf“. Das Programm folgt der TSO; 5 ist in beiden zulässig.
- **Ausländische Personen in Formationen:** Beschluss B18 behält „bis zu vier Personen“ und ergänzt die 50 % für die 1. Bundesliga. In der TSO 2027 stehen in 11.12 und 61.12 nur noch die 50 %.

## Ohne Folgen für das Programm

Kleidung (101, 104, 117), Tempi (121, 136: das Programm gibt keine Tempi vor), Startberechtigung und Ranglistenpflicht (102, 124, 126, 129, 141, 153, 154), Startgruppenwechsel (122, 123: führt die ESV), Meldefristen (98), Upload-Fristen (50, 71, 100, 120, 149), Laufzettel (148), Anti-Doping (145), Breaking (115, 144: nicht im Programm), Stellproben (81, 138).

Offen für RJS bleibt, was auch die Beschlüsse nicht regeln: F-A2 und F-A6 in `formation.md`.

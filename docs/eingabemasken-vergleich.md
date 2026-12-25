# Eingabe der Wertungen: Altprogramm und dieses Programm

Stand 2026-12-25. Das Altprogramm wurde an einer Kopie der mitgelieferten Beispielveranstaltung bedient (Vorrunde und Endrunde, alle Eingabearten). Ziel: Wer von dort kommt, soll die Wertungen im gewohnten Ablauf eintippen können.

## Eingabearten im Vergleich

Gewählt wird die Eingabe hier je Runde im Schritt **Runde**, Feld **Eingabe**. Vorgabe für die erste Runde und die Endrunde ist die Eingabe der zuletzt beendeten gleichartigen Runde der Veranstaltung, sonst „Zettel für Zettel“.

| Altprogramm | Dieses Programm | Ablauf |
|---|---|---|
| Vorrunde: Einzelwertung nach der Runde | Einzelkreuze nach der Runde (Zettel für Zettel) | ein Wertungsrichter, alle Tänze |
| Vorrunde: Einzelwertung nach jedem Tanz | Einzelkreuze nach jedem Tanz | ein Tanz, Wertungsrichter nacheinander, mit Schnelleingabe |
| Vorrunde: Wertungssumme nach der Runde | Kreuzsummen je Wertungsrichter nach der Runde | je Wertungsrichter eine Zahl je Paar |
| – | Nur Kreuzsumme je Paar | eine Zahl je Paar für das ganze Gericht |
| Endrunde: nach der Runde (verdeckt) | Plätze nach der Runde (Zettel für Zettel) | ein Wertungsrichter, alle Tänze |
| Endrunde: nach jedem Tanz (verdeckt) | Plätze nach jedem Tanz, verdeckt | ein Tanz, Spalte für Spalte (Zettel) |
| Endrunde: nach jedem Tanz (offen) | Plätze nach jedem Tanz, offen | ein Tanz, Zeile für Zeile (wie angesagt) |

Im Altprogramm sieht die Endrundenmaske in allen drei Fällen gleich aus; „nach der Runde“ verhielt sich im Versuch wie „nach jedem Tanz (verdeckt)“. Hier führt „nach der Runde“ zum Zettel mit allen Tänzen, weil das Papier so aussieht.

Offene Wertung wird bei DM, DC, GM und RLT nicht angeboten (TSO F I 6.7.5).

## Übernommene Tasten

| Maske | Tasten |
|---|---|
| Kreuze | `x` `1` `+` `*` Leertaste = Kreuz; `-` `0` `/` = kein Kreuz; springt von selbst weiter |
| Schnelleingabe | Startnummer + Eingabe = Kreuz, nochmals = zurücknehmen; Eingabe im leeren Feld = Zettel übernehmen; fremde Nummer wird gemeldet |
| Kreuzsummen | eine Ziffer je Paar, springt weiter; mehr Kreuze als Tänze werden nicht angenommen |
| Plätze | Ziffern, `L` = Lift; Ausrechnung, Platz und laufende Summe stehen daneben; doppelte Plätze sofort rot |
| alle | Rücktaste = letzte Eingabe zurück; Bild auf/ab = voriger/nächster Zettel (Endrunde: Tanz); Alt + Kennung holt einen Wertungsrichter |

## Bewusst anders

- **Falsche Kreuzzahl:** Das Altprogramm geht ohne Hinweis weiter. Hier hält die Maske an und nennt Ist und Soll. Steht es so auf dem Papier, übernimmt Strg+Eingabe den Zettel.
- **Falsche Summe** bei Kreuzsummen je Wertungsrichter (Soll = Kreuzvorgabe × Tänze): ebenso.
- **Doppelter Platz:** Das Altprogramm färbt nur. Hier sind beide Felder zusätzlich rot umrandet. Hier hält zusätzlich die Eingabetaste am Ende des Tanzes an und springt zur falschen Spalte.
- **Leere Felder:** Das Altprogramm verlangt in jedem Feld Kreuz oder Strich. Hier reichen die Kreuze, leere Felder werden beim Übernehmen zu Strichen.
- **Alle Wertungsrichter sichtbar:** Das Altprogramm zeigt in der Vorrunde einen Zettel allein. Hier stehen die übrigen daneben, getippt wird weiter ein Zettel nach dem anderen.
- **Stand oben:** Bei Eingabe nach jedem Tanz zählt er fertige Tänze, sonst Zettel.
- **Doppelt gedrückte Eingabetaste** übernimmt nicht auch den nächsten Zettel.

## Umstellen während der Runde

- Zwischen den Masken für Einzelkreuze und zwischen denen für Plätze: Eingaben bleiben erhalten.
- Von Kreuzsummen je Wertungsrichter zu Kreuzsummen je Paar: Die Summen bleiben, die Aufteilung entfällt.
- Alle anderen Wechsel verwerfen die Kreuze der Runde, nach Rückfrage.

## Nicht nachgebaut

Halbkreuze und Mannschaftswertung, geteilte und addierte Vorrunden, A-/B-Finale, Finale mit Kür und Double Final. Sie betreffen die Turnierart, nicht die Eingabe.

## Quelltext

`src/kern/eingabemaske.*` (Zustände, Summen, Ausrechnung), `src/app/tanzmaske.*` (Maske), `AblaufSeite::waehleEingabe`. Tests: `tst_eingabemaske` und der Selbsttest („Eingabemasken …“).

# Prüfung Papiererfassung und Turnierabwicklung – 2026-12-25

Auftrag: Turnierabwicklung und Eingabe der Wertungen von Papierzetteln unter Zeitdruck. Runde 1 mit sechs Prüfern (Protokollführer,
UX, Turnierleiter, Beisitzer/Chairperson, Skating, WDSF), alle zunächst nicht einverstanden.

## Befunde der ersten Runde

| # | Schwere | Befund | Lösung |
|---|---|---|---|
| P1 | blockierend | Ein disqualifiziertes Paar kam nach seinen Kreuzen in die nächste Runde. | `vorrundenergebnis` (kern/rundenablauf): Schnitt und Folgefeld ohne Disqualifizierte (TSO C 19.1); bei den Ausgeschiedenen am Ende, im DTV ohne Platz. |
| P2 | blockierend | Nach einer Korrektur galten Bericht, Ergebnisliste, ESV-Datei und Unterschriften weiter als erledigt. | `unterlagenVeraltet` an jeder Stelle, die Wertungen, Ausfälle oder Vermerke ändert; nach dem Rundenende dazu ein Vermerk „alt → neu“ (`vermerkeKorrektur`). |
| P3 | blockierend | Ein neuer Ausfallvermerk ersetzte eine Disqualifikation ohne Hinweis; Dialog mit vorgewähltem Paar. | Rückfrage und Vermerk; Paar und Art sind nicht vorgewählt. |
| P4 | stört | Schnitt blieb nach einer Korrektur alt; „Runde behalten“ ohne Begründung. | Vorschlag wird gespeichert (`Runde::schnittVorschlag`) und verglichen; Begründung mit abweichenden Startnummern im Bericht. |
| P5 | stört | Lücken, doppelte Plätze und abweichende Kreuzzahl fielen beim Blick aufs Papier nicht auf. | Signalton bei jeder Abweichung; die Meldung steht, bis alles stimmt, dann übernimmt Eingabe von jedem Feld. |
| P6 | stört | Taste zu viel überschrieb das letzte Feld; doppelte Eingabe verschob den nächsten Zettel. | Letztes Feld gesperrt bis Rücktaste oder Bewegung; 400 ms Sperre nach dem Zettelwechsel. |
| P7 | stört | Strg+Eingabe übernahm auch leere und falsche Zettel sofort. | Leer nie; eine Abweichung wird erst gemeldet, der zweite Druck übernimmt wie abgegeben. |
| P8 | stört | Falsche Gesamtsumme bei Kreuzsummen führte mit der nächsten Eingabetaste in die Auswertung. | Ton, Meldung, Fokus bleibt in der Tabelle; Strg+→ geht bewusst weiter. |
| P9 | stört | Stichrunde: eigener, langsamer Dialog, der sich vor dem Tanzen öffnete. | Erst ansetzen, dann erfassen; dieselbe Tabelle wie der Zettel. |
| P10 | stört | Rückzug vor der Runde und Ausfall eines Wertungsrichters mitten in der Runde nicht abbildbar. | „Paar zieht zurück …“ mit Nachrücker auf dem Platz in der Auslosung; Wertungen des Wertungsrichters in der laufenden Runde streichen. |
| P11 | stört | AJS-Zettel nicht in der Folge des Ausdrucks; rote Felder ließen sich übergehen; Verlust bei „Abbrechen“. | Druckfolge, rotes Feld hält an, jeder Wert sofort gespeichert. |
| P12 | stört | Turnierfenster höher als ein Notebook. | Hohe Schritte rollen; Mindesthöhe im Selbsttest geprüft (760). |

Nebenbefund: Verbindungen im Saalnetz liefen über den Internet-Proxy des Rechners, wenn einer eingetragen war, und kamen dann nicht zustande.
Sie umgehen ihn jetzt.

## Bewusst so

- Die Erfassung folgt dem Zettel, den dieses Programm druckt: 15 Paare je Seite, Tanz für Tanz. Wer fremde Zettel verwendet, kann mit den
  Pfeiltasten anders gehen.
- Einzelne Korrekturen werden vermerkt, aber nicht einzeln begründet.
- Abbruch innerhalb eines Tanzes der Endrunde: Die TSO regelt nicht, wie ein halb gewerteter Tanz zählt; Entscheidung der Turnierleitung.

## Selbst prüfen

`TANZTURNIER_SELBSTTEST_TEIL=erfassung` mit `--selbsttest` läuft in Sekunden und tippt eine ganze Vorrunde mit der Tastatur (docs/bauen.md).

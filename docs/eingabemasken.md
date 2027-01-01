# Eingabe der Wertungen

Stand 2026-12-25. Ziel: Wertungen vom Papierzettel zügig und ohne Maus eintippen, in Vorrunde und Endrunde.

## Eingabearten

Gewählt wird die Eingabe hier je Runde im Schritt **Runde**, Feld **Eingabe**. Vorgabe für die erste Runde und die Endrunde ist die Eingabe der zuletzt beendeten gleichartigen Runde der Veranstaltung, sonst in der Vorrunde „Zettel für Zettel“ und in der Endrunde „nach jedem Tanz, verdeckt“.

| Runde | Eingabe | Ablauf |
|---|---|---|
| Vorrunde | Einzelkreuze nach der Runde (Zettel für Zettel) | ein Wertungsrichter, alle Tänze |
| Vorrunde | Einzelkreuze nach jedem Tanz | ein Tanz, Wertungsrichter nacheinander, mit Schnelleingabe |
| Vorrunde | Kreuzsummen je Wertungsrichter nach der Runde | je Wertungsrichter eine Zahl je Paar |
| Vorrunde | Kreuzsumme je Paar | eine Zahl je Paar für das ganze Gericht |
| Endrunde | Plätze nach der Runde (Zettel für Zettel) | ein Wertungsrichter, alle Tänze |
| Endrunde | Plätze nach jedem Tanz, verdeckt (Zettel für Zettel) | ein Tanz, Spalte für Spalte (Zettel) |
| Endrunde | Plätze nach jedem Tanz, offen (Paar für Paar, wie angesagt) | ein Tanz, Zeile für Zeile (wie angesagt) |

In der Endrunde druckt das Programm je Wertungsrichter und Tanz einen Zettel, der nach jedem Tanz eingesammelt wird. Dazu passt „nach jedem Tanz, verdeckt“. „Nach der Runde“ führt zu einer Maske mit allen Tänzen, für eigene Zettel in dieser Form.

Offene Wertung wird bei DM, DC, GM und RLT nicht angeboten (TSO F I 6.7.5). Diese Auswahl gibt es nicht bei Formation und JMC, dort gilt das Wertungsschema, und nicht bei TAF. Kreuzsummen gibt es bei WDSF-Turnieren nicht.

## Tasten

| Maske | Tasten |
|---|---|
| Kreuze | `x` `1` `+` `*` Leertaste = Kreuz; `-` `0` `/` = kein Kreuz; springt von selbst weiter |
| Schnelleingabe | Startnummer + Eingabe = Kreuz, nochmals = zurücknehmen; Eingabe im leeren Feld = Zettel übernehmen; fremde Nummer wird gemeldet |
| Kreuzsummen | eine Ziffer je Paar, springt weiter; mehr Kreuze als Tänze werden nicht angenommen |
| Plätze | Ziffern, `L` = Lift; Ausrechnung, Platz und laufende Summe stehen daneben; doppelte Plätze sofort rot |
| alle | Rücktaste = letzte Eingabe zurück; Bild auf/ab = voriger/nächster Zettel (Endrunde: Tanz); Alt + Kennung holt einen Wertungsrichter |

„Korrigieren …“ auf dem Reiter einer beendeten Kreuzrunde nimmt dieselben Tasten wie die Maske „Kreuze“; keine Taste schaltet ein Kreuz um. Der Cursor steht danach gleich in den Kreuzen. Eine geänderte Kreuzvorgabe steht in einer beendeten Runde als Korrektur im Turnierbericht.

## Prüfungen und Anzeige

- **Falsche Kreuzzahl:** Die Maske hält an und nennt Ist und Soll. Steht es so auf dem Papier, übernimmt Strg+Eingabe den Zettel.
- **Falsche Summe** bei Kreuzsummen je Wertungsrichter (Soll = Kreuzvorgabe × Tänze): ebenso. Bis dahin zählt der Zettel nicht als erfasst und „Weiter“ wartet.
- **Doppelter Platz:** Beide Felder werden rot gefärbt und umrandet. Die Eingabetaste hält am Ende des Tanzes an und springt zur falschen Spalte. Auf dem Zettel mit allen Tänzen hält sie am Ende des Zettels an und springt zum ersten der beiden Felder.
- **Leere Felder:** Die Kreuze reichen, leere Felder werden beim Übernehmen zu Strichen.
- **Alle Wertungsrichter sichtbar:** Neben dem Zettel stehen die übrigen, getippt wird weiter ein Zettel nach dem anderen.
- **Stand oben:** Bei Eingabe nach jedem Tanz zählt er fertige Tänze, sonst Zettel.
- **Nicht angetreten, Kreuzrunde:** Vor dem Druck ausgetragen fehlt die Nummer auf dem Papier, danach steht sie dort. Das Programm rät nicht (`papierstand.h`): Vor dem ersten Kreuz fragt es je Starter „Steht Nr. X auf dem gedruckten Zettel?“ (J/N) und nimmt so lange keinen Wert an, der von der Zeile abhängt; die Schnelleingabe geht weiter. Bei „Nein“ überspringt die Marke die Zeile. Die Antwort gilt für die Runde, bis die Zettel an diesem Platz neu gedruckt oder als PDF gespeichert werden (jeder Weg über `vorschau.cpp`, gemerkt in `zettelausdrucke.h`), die Erfassung oder das Fenster verlassen wird; F8 fragt neu. Wer erst ab einem späteren Tanz ausfällt, steht immer auf dem Papier. Ein angefangener Zettel, der mit anderen Zeilen getippt wurde, beginnt mit dem ersten neuen Wert von vorn. Ein Kreuz bei einem nicht Angetretenen und eine Taste zu viel halten den Zettel an; beim Summenzettel hält eine Taste zu viel immer an. Gibt es in dieser Sitzung Ausdrucke der Runde mit und ohne dieselbe Nummer, wird ein Zettel nur nach dem letzten Feld ohne Nachfrage übernommen, in allen drei Masken. Fehlt die Nummer nach der letzten Antwort auf dem Papier, fragt das Programm auch dann, wenn im letzten Feld ein Kreuz steht oder das Blatt voll ist („Steht Nr. … auf dem Papier in der zuletzt getippten Zeile?“): Ein Zettel mit einer Zeile mehr, nach dem letzten Kreuz beendet, hat dieselben Tasten; die Schnelleingabe hängt an keiner Zeile und ist ausgenommen. Auf dem Papier steht links über dem Rahmen „ohne Nr. X“.
- **Ausfall in der Platzrunde:** Steht die Marke auf dem ausgefallenen Paar, geht sie gleich zum nächsten Feld.
- **Fenster geschlossen und neu geöffnet:** Alles Getippte bleibt, auch eine Kreuzsumme ohne Eingabetaste. Die Marke steht auf dem nächsten offenen Feld, bei Kreuzen hinter dem letzten Kreuz („Angefangener Zettel, weiter bei Nr. …“); es kann gleich weitergetippt werden. Nur eine halb getippte Nummer der Schnelleingabe entfällt.
- **Doppelt gedrückte Eingabetaste** übernimmt nicht auch den nächsten Zettel.

## Umstellen während der Runde

- Zwischen den Masken für Einzelkreuze und zwischen denen für Plätze: Eingaben bleiben erhalten.
- Von Kreuzsummen je Wertungsrichter zu Kreuzsummen je Paar: Die Summen bleiben, die Aufteilung entfällt.
- Alle anderen Wechsel verwerfen die Kreuze der Runde, nach Rückfrage.

## Quelltext

`src/kern/eingabemaske.*` (Zustände, Summen, Ausrechnung), `src/app/tanzmaske.*` (Maske), `AblaufSeite::waehleEingabe`. Tests: `tst_eingabemaske` und der Selbsttest („Eingabemasken …“).

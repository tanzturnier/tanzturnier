# HeatDraw: Live-Daten für Tänzer

Stand: 2027-01-02. Tanzturnier sendet eine Veranstaltung auf Wunsch an den Live-Dienst HeatDraw (`https://heatdraw.app`). Tänzer sehen dort auf dem Telefon, wann und in welcher Gruppe sie tanzen und wie es ausging. Gebaut nach der Schnittstellenbeschreibung 0.2.1. Gegen den echten Dienst geprüft sind Verbindung, Veranstaltung, Turnier mit Startern und Zeitplan (2027-01-02). **Runden und Endergebnis kennt der Server noch nicht**, sie sind nur gegen den Nachbau geprüft.

## Bedienung

- „Datei → HeatDraw …“, je Veranstaltung ein Schalter. Aus heißt: Es geht nichts hinaus. Die Vorgabe ist aus.
- Der Dialog nennt, was gesendet wird und was nicht.
- „Verbindung prüfen“ fragt nur, ob der Zugang gilt. Es schaltet nichts ein und überträgt keine Turnierdaten.
- Dialog und Statuszeile zeigen den Stand. Der Dialog nennt dazu den letzten erfolgreichen Versand und den letzten Fehler.
- Ohne Netz läuft das Turnier weiter. Ist das Netz wieder da oder das Programm neu gestartet, geht der neueste Stand hinaus.
- Ausschalten beendet das Senden. Was schon beim Dienst steht, bleibt dort bis zum Ende der Aufbewahrungsfrist, sieben Tage nach dem letzten Veranstaltungstag.

Gesendet wird von einer Stelle: vom Hauptrechner, und nur aus der Datei, in der eingeschaltet wurde. Eine Kopie derselben Datei oder ein anderer Rechner zeigt „HeatDraw: nicht von hier“ und sendet erst, wenn dort ausdrücklich eingeschaltet wird. Wechselt der Hauptrechner, muss man am neuen also einmal einschalten. Er sendet dann unter derselben Kennung weiter, die Veranstaltung steht nicht doppelt bei HeatDraw. „Speichern unter“ ergibt eine neue Veranstaltung, die nicht sendet.

## Zugang

- Das Token gehört zum Programm, nicht zur Veranstaltung. Es kommt beim Bauen aus `TANZTURNIER_HEATDRAW_TOKEN` (`bauen.md`) und steht nie im Repository, in Protokollen oder in der Oberfläche.
- Ohne Token ist der Menüpunkt da, der Schalter aber gesperrt, und der Dialog sagt warum.
- Im Programm liegt das Token nur verdeckt. Wer ein Paket zerlegt, kann es auslesen. Dann muss es beim Dienst getauscht und eine neue Version ausgeliefert werden.
- Mit `TANZTURNIER_KEIN_NETZ=1` (Tests, Selbsttest) gilt das eingebaute Token nicht.

## Was gesendet wird

Jedes Dokument ersetzt seinen Vorgänger ganz. Grundlage sind die öffentlichen Ergebnisdaten (`live-ergebnisdaten.md`): Was dort noch nicht freigegeben ist, geht auch hier nicht hinaus.

| HeatDraw | Eigene Daten |
|---|---|
| **Veranstaltung** `name`, `startDate`, `endDate` | Titel (leer: „Tanzturnier“), eingetragener Zeitraum, sonst nach den Turnieren |
| `timeZone` | Zeitzone dieses Rechners |
| `venue`, `city`, `organizer` | Turnierstätte, Ort, Veranstalter (sonst Ausrichter) |
| `floors` | Flächen mit Kürzel und Halle |
| **Turnier** `title`, `date`, `disciplines` | Titel, Datum, Wettbewerbsart und Turnierart |
| `entries[].kind` | Paar `couple`, Einzel `single`, Formation und Team `team` |
| `startNumber` | Startnummer, sobald sie öffentlich ist |
| `status` | Meldestand, Check-in und Disqualifikation |
| `displayName`, `club`, `nation` | Anzeigename, Verein, Nation mit drei Buchstaben |
| `persons` | Paar zwei, Einzel eine, je mit Name, WDSF-MIN und DTV-Nummer (`DTV`). Team: nur die Nummern der Aufstellung, keine Namen |
| **Runde** `code`, `kind`, `sequence`, `name` | `1`, `2` … Auswahlrunden, `R` Hoffnungsrunde, `F` Endrunde, `FA`/`FB` großes und kleines Finale, `S1` Stichrunde |
| `dances`, `heats` | Tänze und Auslosung. Dieselbe Einteilung in allen Tänzen steht einmal ohne Tanz da |
| `current` | Tanz und Gruppe, siehe unten |
| `entries[].outcome`, `rank`, `rankTo`, `irm` | nach der Freigabe: weiter, Hoffnungsrunde oder ausgeschieden mit Platz; Ausfälle |
| **Endergebnis** `rank`, `rankTo`, `irm`, `promoted` | erst nach „Turnier abschließen“; `promoted` bei wirksamem Aufstieg durch Beschluss |
| **Zeitplan** `plannedStart`, `expectedMinutes` | veröffentlichter Zeitplan |
| `estimatedStart`, `actualStart`, `actualEnd`, `state` | Prognose, Startsignale und Stand des Blocks |

Nie gesendet: Geburtsdaten, einzelne Wertungen, Kreuze, Punkte, Wertungsrichter, Gründe für Ausfälle, Namen von Teammitgliedern, Startgeld, gesperrte Paare.

### Was fehlt

- `current` gibt es nur, wenn das Programm Tanz und Gruppe sicher kennt: Der Tanz hat ein eigenes Startsignal, seine geplante Dauer ist nicht vorbei, und er hat genau eine Gruppe. Welche von mehreren Gruppen tanzt, hält Tanzturnier nicht fest.
- Sichtungen mit Klassen statt Plätzen haben kein Endergebnis bei HeatDraw, die Schnittstelle hat dafür kein Feld.
- Blöcke ohne geplante Anfangszeit fehlen im Zeitplan, etwa wenn der Tag eines Saals keinen Beginn hat. HeatDraw verlangt die Zeit.
- Ausgefallene Turniere fehlen. Waren sie schon gesendet, werden sie zurückgezogen.
- Punkte, Aufstiegspunkte, Platzierungen und die neue Klasse gehen nicht hinaus.
- Der Platz Ausgeschiedener fehlt in den Runden gemeinsam getanzter Turniere. Der eigene Platz steht im Endergebnis.

## Annahmen

- Der Rechner steht in der Zeitzone der Veranstaltung. Kennt er keine, wird nicht gesendet und der Grund gezeigt.
- Teammitglieder erscheinen ohne Namen, weil das auch die übrigen Ausgaben so halten. Ihre Nummern braucht der Dienst, damit ein Mitglied sein Team findet.
- Bei Turnieren des TAF fehlt die nationale Nummer: Das Feld enthält dort die eines anderen Verbands.
- Gemeinsam getanzte Turniere sind bei HeatDraw einzelne Turniere mit eigener Startliste und eigenen Plätzen.
- Testveranstaltungen werden wie echte gesendet. HeatDraw hat kein Kennzeichen dafür.

## Versand

- `src/heatdraw`: `heatdrawDokumente` bildet die Veranstaltung ab (reine Funktion), `HeatdrawSender` hält den Server auf diesem Stand, `HeatdrawStand` merkt sich die Versionen, `HeatdrawAttrappe` ist der Nachbau für Tests.
- `src/app/heatdrawausgabe.*`: Schalter, Auslöser und Ablage des Versionsstands. `src/app/heatdrawdialog.*`: Dialog.
- Keine Warteschlange: Der Sender vergleicht Soll und Bestätigtes und schickt immer nur die neueste Fassung, ein Dokument zur Zeit, asynchron. Neu gerechnet wird 2 Sekunden nach einer Änderung und alle 30 Sekunden (Prognose). Der Zeitplan geht höchstens einmal in der Minute hinaus.
- Die Kennung bei HeatDraw ist eine zufällige UUID in der Veranstaltungsdatei (`heatdraw.eventId`). Sie ist vertraulich, deshalb nicht die Kennung der Veranstaltung. Die Versionen liegen je Rechner neben den Einstellungen. Fehlen sie, nennt der Server bei der ersten Ablehnung seine Version.

| Antwort | Verhalten |
|---|---|
| kein Netz, 408, 5xx | Wiederholung mit wachsendem Abstand, höchstens 60 Sekunden |
| 429 | Pause nach `Retry-After` |
| 401, 403 | angehalten, Meldung; weiter nach „Verbindung prüfen“ oder neuem Einschalten |
| 409 Version | mit der nächsten Version nach der des Servers noch einmal |
| 409 Verweis noch in Gebrauch | erst eine Zwischenfassung mit altem und neuem Starter, dann die Runden, dann die endgültige |
| 422 und andere Ablehnungen | dieses Dokument ruht, bis es sich ändert; die übrigen gehen weiter |
| Veranstaltung beim Dienst abgelaufen | angehalten, Meldung |
| Kennung gehört einem anderen Programm | einmal eine neue Kennung |

## Tests

- `tst_heatdraw`: Abbildung, jedes Dokument gegen einen Auszug der Schemata. Mit `TZ_HEATDRAW_OPENAPI=<Datei>` zusätzlich gegen `components/schemas` der Originalbeschreibung, als JSON.
- `tst_heatdrawsender`: Versionen, Netzausfall, 409, 422, 429, fehlendes Token.
- `tst_heatdrawausgabe`: Schalter, Kopie, Neustart, Dialog.
- `tst_heatdrawecht`: gegen `https://heatdraw.app`, nur in Bauten mit Token und mit Netz, sonst übersprungen, auch in GitHub Actions. Jeder Lauf legt eine eigene Veranstaltung „TEST …“ mit erfundenen Startern an, liest alles zurück, vergleicht es und zieht es am Ende zurück. Runden und Endergebnis überspringt er, solange der Server diese Pfade nicht kennt.
- Selbsttest „HeatDraw“ (`TANZTURNIER_SELBSTTEST_TEIL=heatdraw`): laufendes Testturnier über den Dialog an den Nachbau, mit Netzausfall.

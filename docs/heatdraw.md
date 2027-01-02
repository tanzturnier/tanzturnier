# HeatDraw: Live-Daten für Tänzer

Stand: 2027-01-02. Tanzturnier sendet eine Veranstaltung von sich aus an den Live-Dienst HeatDraw (`https://heatdraw.app`). Tänzer sehen dort auf dem Telefon, wann und in welcher Gruppe sie tanzen und wie es ausging. Gebaut nach der Schnittstellenbeschreibung 0.3.0. Gegen den echten Dienst geprüft (2027-01-02): Verbindung, Veranstaltung mit Testkennzeichen, Turnier mit Startern, Zeitplan, Runde, Endergebnis und Offizielle. Nur gegen den Nachbau geprüft: Netzausfall, 429 und 5xx, das Zurückziehen nach einem Wechsel des Testkennzeichens, das erneute Senden nach einem unbekannten Verweis, das Entfernen noch genannter Offizieller und das Senden als Vorgabe.

## Bedienung

- Senden ist die Vorgabe (Nutzer, 2027-01-02). Es beginnt mit der ersten Änderung an einer Veranstaltung mit Datum und Turnier, deren letzter Tag nicht vorbei ist. Bloßes Öffnen sendet nichts. Das Programm meldet einmal, dass es jetzt sendet.
- „Datei → HeatDraw …“ wählt es je Veranstaltung ab. Dann geht nichts hinaus, und das bleibt so. Das eingebaute Testturnier („Test: Demo-Turniertag“) sendet nicht von selbst.
- „Als Test senden“: für Generalprobe und Entwicklung. HeatDraw zeigt Testveranstaltungen nur auf Geräten, die das eingeschaltet haben, und löscht sie 24 Stunden nach der letzten Änderung. Das Kennzeichen gehört fest zur Kennung. Umschalten vergibt deshalb eine neue und zieht die alte Veranstaltung zurück, ohne Netz später, auch nach einem Neustart. Zurückgezogen wird nur, was dieser Rechner gesendet hat.
- „Einsätze der Offiziellen senden“: Vorgabe aus, siehe „Offizielle“.
- Der Dialog nennt, was gesendet wird und was nicht.
- „Verbindung prüfen“ fragt nur, ob der Zugang gilt. Es schaltet nichts ein und überträgt keine Turnierdaten.
- Dialog und Statuszeile zeigen den Stand. Der Dialog nennt dazu den letzten erfolgreichen Versand und den letzten Fehler.
- Ohne Netz läuft das Turnier weiter. Ist das Netz wieder da oder das Programm neu gestartet, geht der neueste Stand hinaus.
- Ausschalten beendet das Senden. Was schon beim Dienst steht, bleibt dort bis zum Ende der Aufbewahrungsfrist, sieben Tage nach dem letzten Veranstaltungstag.

Gesendet wird von einer Stelle: vom Hauptrechner, und nur aus der Datei, in der eingeschaltet wurde. Eine Kopie derselben Datei oder ein anderer Rechner zeigt rot „HeatDraw: nicht von hier“ und sendet erst, wenn dort ausdrücklich eingeschaltet wird. Wechselt der Hauptrechner, muss man am neuen also einmal einschalten. Er sendet dann unter derselben Kennung weiter, die Veranstaltung steht nicht doppelt bei HeatDraw. „Speichern unter“ und „Duplizieren“ ergeben eine neue Veranstaltung mit eigener Kennung. Für sie gilt wieder die Vorgabe, außer das Senden war beim Original abgewählt. Die Kopie einer Testveranstaltung bleibt ein Test.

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
| `test` | „Als Test senden“, in jeder Fassung |
| `officials` (Veranstaltung) | nur eingeschaltet: WDSF-MIN und DTV-Nummer, kein Name |
| **Turnier** `title`, `date`, `disciplines` | Titel, Datum, Wettbewerbsart und Turnierart |
| `entries[].kind` | Paar `couple`, Einzel `single`, Formation und Team `team` |
| `startNumber` | Startnummer, sobald sie öffentlich ist |
| `status` | Meldestand, Check-in und Disqualifikation |
| `displayName`, `club`, `nation` | Anzeigename, Verein, Nation mit drei Buchstaben |
| `persons` | Paar zwei, Einzel eine, je mit Name, WDSF-MIN und DTV-Nummer (`DTV`). Team: nur die Nummern der Aufstellung, keine Namen |
| `officials` (Turnier) | nur eingeschaltet: Wertungsrichter `adjudicator` mit Kennbuchstabe, Turnierleiter `competition_director`, Beisitzer `assessor`, Chairperson `chairperson`, Protokoll `scrutineer`, Musik `music` |
| **Runde** `code`, `kind`, `sequence`, `name` | `1`, `2` … Auswahlrunden, `R` Hoffnungsrunde, `F` Endrunde, `FA`/`FB` großes und kleines Finale, `S1` Stichrunde |
| `dances`, `heats` | Tänze und Auslosung. Dieselbe Einteilung in allen Tänzen steht einmal ohne Tanz da |
| `current` | Tanz und Gruppe, siehe unten |
| `entries[].outcome`, `rank`, `rankTo`, `irm` | nach der Freigabe: weiter, Hoffnungsrunde oder ausgeschieden mit Platz; Ausfälle |
| **Endergebnis** `rank`, `rankTo`, `irm`, `promoted` | erst nach „Turnier abschließen“; `promoted` bei wirksamem Aufstieg durch Beschluss |
| **Zeitplan** `plannedStart`, `expectedMinutes` | veröffentlichter Zeitplan |
| `estimatedStart`, `actualStart`, `actualEnd`, `state` | Prognose, Startsignale und Stand des Blocks |
| `officialIds` | nur eingeschaltet: an einer Runde, wenn dort ein anderes Gericht wertet als im ganzen Turnier; an der Siegerehrung der Turnierleiter |

Nie gesendet: Geburtsdaten, einzelne Wertungen, Kreuze, Punkte, Namen von Wertungsrichtern und anderen Offiziellen, Gründe für Ausfälle, Namen von Teammitgliedern, Startgeld, gesperrte Paare.

### Offizielle

Wertungsrichter, Turnierleitung und Protokoll finden ihre Einsätze in der App über ihre Nummer.

- **Fachlicher Vorbehalt (HeatDraw O28):** Ob ein Wertungsgericht vor dem Turnier sichtbar sein darf, ist mit DTV und WDSF nicht geklärt. Wer die Nummer einer Person kennt, sieht deren Einsätze. Deshalb ist der Schalter aus, und der Dialog sagt es.
- Wer weder WDSF-MIN noch DTV-Nummer hat, fehlt. Nichts wird geraten.
- Dieselbe Nummer bei Wertungsrichtern und Funktionären ist eine Person mit mehreren Aufgaben.
- Nach einem Ersatz stehen am Turnier beide Wertungsrichter, an jeder Runde nur, wer dort wertet.
- Bei gemeinsam getanzten Turnieren gilt das Gericht des führenden Turniers.
- Stichrunden stehen nicht im Zeitplan; ein eigenes Gericht dort ist nicht erkennbar. Hat in einer Runde niemand eine Nummer, fehlt die Angabe, und HeatDraw zeigt die Runde allen Offiziellen des Turniers.
- Besprechungen und andere freie Blöcke haben im Programm keine Personen und gehen ohne hinaus.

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
- An der Siegerehrung ist der Turnierleiter im Einsatz, sonst niemand.
- Wer nur bei Turnieren des TAF dabei ist, erscheint nur mit WDSF-MIN.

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
| 422 unbekannter Verweis | einmal das Übergeordnete noch einmal, dann dieses Dokument |
| 409 Testkennzeichen | neue Kennung, die alte Veranstaltung wird zurückgezogen |
| Veranstaltung beim Dienst abgelaufen | angehalten, Meldung |
| Kennung gehört einem anderen Programm | einmal eine neue Kennung |

## Tests

- `tst_heatdraw`: Abbildung, jedes Dokument gegen einen Auszug der Schemata. Mit `TZ_HEATDRAW_OPENAPI=<Datei>` zusätzlich gegen `components/schemas` der Originalbeschreibung, als JSON.
- `tst_heatdrawsender`: Versionen, Netzausfall, 409, 422, 429, fehlendes Token.
- `tst_heatdrawausgabe`: Schalter und Vorgabe, Wechsel des Testkennzeichens, Kopie, Neustart, Dialog.
- `tst_heatdrawecht`: gegen `https://heatdraw.app`, nur in Bauten mit Token und mit Netz, sonst übersprungen, auch in GitHub Actions. Jeder Lauf legt eine eigene Veranstaltung „TEST …“ mit erfundenen Startern an, liest alles zurück, vergleicht es und zieht es am Ende zurück. Alles trägt das Testkennzeichen. Runden, Endergebnis, Testkennzeichen und Offizielle überspringt er, solange der Server sie nicht kennt.
- Selbsttest „HeatDraw“ (`TANZTURNIER_SELBSTTEST_TEIL=heatdraw`): laufendes Testturnier über den Dialog an den Nachbau, mit Netzausfall.

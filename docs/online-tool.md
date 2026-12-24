# Schnittstelle zum Online-Tool (Zeitplan)

Stand: 2026-12-24. Das Turnierprogramm schickt den veröffentlichten Zeitplan und
den Stand der Blöcke an das Online-Tool „eventtimetable“. Die sendende Seite ist
gebaut (`src/online`). **Die Empfangsseite im Online-Tool fehlt noch.** Die
Schnittstelle ist ohne Einblick in dessen Quelltext festgelegt; beim Einbau kann
sich daran etwas ändern (siehe „Beim Einbau zu klären“).

Konzept dazu: `zeitplan.md`, „Kopplung an das Online-Tool“.

## Aufrufe

Adresse: Eingabe der Nutzerin oder des Nutzers plus `/api/turnierprogramm/zeitplan`.
Immer mit `Authorization: Bearer <Zugangsschlüssel>`. Der Schlüssel gehört zu
genau einer Veranstaltung im Online-Tool und bestimmt, wohin geschrieben wird.

| Aufruf | Zweck | Antwort bei Erfolg |
|---|---|---|
| `GET` | „Verbindung prüfen“, ändert nichts | 200 mit `{"veranstaltung": "<Titel im Online-Tool>"}` |
| `PUT` | Ganzer Stand, ersetzt den vorigen | 2xx, Inhalt beliebig (204 genügt) |

Fehler: 401 oder 403 falscher Schlüssel, 422 Inhalt abgelehnt, 429 oder 5xx
vorübergehend. Ein JSON-Text `{"fehler": "…"}` erscheint im Turnierprogramm.
Weiterleitungen werden nicht befolgt.

## Inhalt von PUT

```json
{
  "version": 1,
  "veranstaltung": { "kennung": "…", "titel": "Winterball" },
  "veroeffentlichtUm": "2027-03-01T12:00:00+01:00",
  "bloecke": [
    {
      "kennung": "17",
      "tag": "2027-03-13",
      "flaeche": "A",
      "reihenfolge": 1,
      "art": "runde",
      "turnier": "Hgr. A Standard",
      "text": "Vorrunde",
      "textEn": "First round",
      "geplant": "2027-03-13T10:00:00+01:00",
      "dauer": 1800,
      "beginntVonSelbst": false,
      "endetVonSelbst": false,
      "stand": "laeuft",
      "istBeginn": "2027-03-13T10:05:00+01:00"
    }
  ]
}
```

| Feld | Bedeutung |
|---|---|
| `kennung` | Bleibt für einen Block immer gleich, eindeutig je Veranstaltung |
| `tag` | Veranstaltungstag; Blöcke nach Mitternacht gehören zum Vortag |
| `flaeche`, `reihenfolge` | Saal und Platz darin je Tag, ab 1 |
| `art` | `runde`, `tanz` (aufgeteilte Runde: je Tanz ein Block), `siegerehrung`, `block` |
| `turnier` | Turniertitel, leer bei freien Blöcken |
| `text`, `textEn` | Runde, bei `tanz` mit Tanz, sonst Titel des Blocks; ohne Turniertitel |
| `geplant` | Veröffentlichte Zeit, Referenz der Verspätung. Fehlt, wenn der Block erst danach dazukam |
| `nichtVor` | Frühester Beginn, fehlt ohne Vorgabe |
| `dauer` | Geplante Dauer in Sekunden |
| `beginntVonSelbst`, `endetVonSelbst` | Block beginnt oder endet nach der Uhr (Pausen) |
| `stand` | `kommt`, `laeuft`, `beendet` |
| `istBeginn`, `istEnde` | Gemeldete Zeiten, `istEnde` nur bei beendeten Blöcken; fehlen, wenn unbekannt |
| `geschaetzt` | `true`: Beginn nachträglich geschätzt, sonst fehlt das Feld |

Alle Zeiten tragen den Abstand zu UTC. Namen von Paaren, Paarzahlen und
Wertungen sind nie enthalten.

## Was die Empfangsseite tun muss

- Blöcke über Veranstaltung und `kennung` zuordnen: vorhandene ändern, neue
  anlegen, nicht mehr genannte aus dem Turnierprogramm löschen. Von Hand im
  Online-Tool angelegte Blöcke nicht anfassen.
- Alles in einer Transaktion, danach einmal neu berechnen und verteilen.
- `stand` geht auch rückwärts: Ein falscher Start wird zurückgenommen, dann
  steht wieder `kommt` ohne `istBeginn`.
- Unbekannte Felder übergehen, unbekannte `version` mit 422 ablehnen.
- Den Schlüssel nur als Prüfsumme speichern und nie protokollieren.

## Senden im Turnierprogramm

- Einrichten: Seite „Zeitplan“, „Online-Tool …“. Schalter und Adresse stehen je
  Veranstaltung auf diesem Rechner, nicht in der Datei. Der Schlüssel liegt nur
  im Schlüsselspeicher des Systems, abgelegt je Adresse und Veranstaltung.
- Vor der Veröffentlichung geht nichts hinaus.
- Etwa eine halbe Sekunde nach einer Änderung wird der ganze Stand geschickt,
  aber nur, wenn er sich vom zuletzt angenommenen unterscheidet. Alle 30
  Sekunden wird geprüft, ob eine Pause von selbst begonnen oder geendet hat.
- Die Prognose wird nicht geschickt, das Online-Tool rechnet selbst.
- Ausfälle: neuer Versuch nach 5, 15, 30, dann alle 60 Sekunden, immer mit dem
  neuesten Stand. Lehnt das Online-Tool ab (falscher Schlüssel, 422), folgt der
  nächste Versuch erst nach einer Änderung.
- Der Stand steht in der Statuszeile. Der Turnierablauf wartet nie.
- Nur der Hauptrechner sendet. Nach „Speichern unter“ ist es eine neue
  Veranstaltung; das Online-Tool muss dafür neu eingerichtet werden.
- Verlangt `https`; `http` geht nur zum eigenen Rechner (Testserver).

## Ausprobieren ohne Online-Tool

```bash
build/linux/src/online/online_testserver 8095 test
```

Dann „Online-Tool …“ mit `http://localhost:8095` und dem Schlüssel `test`
einrichten. Jeder angenommene Stand wird ausgegeben. Der Nachbau
(`src/online/onlineempfaenger.*`) prüft den Inhalt wie oben beschrieben und
dient auch dem Test `tst_online`.

## Beim Einbau zu klären

- Passt die Abbildung auf Programmblöcke, Säle und Zustände des Online-Tools?
  Vor allem: gleiche Referenzzeit, Blöcke ohne `geplant`, Rücknahme eines Starts.
- Fortschritt (`/api/setProgress`) wird nicht geschickt: Das Turnierprogramm
  kennt keinen Fortschritt innerhalb eines Blocks.
- Die vorhandenen Aufrufe `/api/eventItemState` und `/api/setProgress` sind laut
  Konzept offen. Wer sie kennt, kann den Stand ohne Schlüssel ändern, auch bei
  Blöcken aus dem Turnierprogramm.
- Hinweistexte, Logo und Sponsoren der Saal-Displays werden nicht geschickt.

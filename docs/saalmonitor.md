# Saalmonitor (Rotation)

Ein Bildschirm im Saal, im Foyer oder in der Umkleide zeigt ohne Bedienung
reihum, was gerade wichtig ist: die Auslosung der laufenden Runde, die
Qualifizierten, die Ergebnisse abgeschlossener Turniere und dazwischen den
Veranstaltungstitel. Die Seite kommt vom eingebauten Webserver; ein Browser im
Vollbild genügt.

Stand 2026-12-20. Code: `src/server/monitorfolge.h/.cpp` (reine Funktion),
Route in `src/server/webserver.cpp`, Seite in `src/server/web/app.js`/`app.css`.
Tests: `tst_monitor`, `tests/behave/webseiten`. Für Bildschirmfotos: `monitor_testserver [port]`
(erfundene Veranstaltung am heutigen Tag). Als vierte Angabe nimmt er eine
gespeicherte Veranstaltung, z. B. den Demo-Turniertag aus
`tanzturnier --demo-turniertag 14:00 --speichern <datei>`.

## Adressen und Parameter

| Adresse | Inhalt |
|---|---|
| `/monitor` | Rotation über die Turniere des heutigen Tages (Automatik) |
| `/monitor?flaeche=<id>` | Rotation nur über die Turniere einer Fläche |
| `/monitor?turniere=3,5` | Rotation über ausdrücklich gewählte Turniere |
| `/monitor?turnier=<id>` | ein Turnier als Startliste, nach dem Abschluss die Endrunde mit Tanzplätzen (absolute Wertung: Punkten); das Gesamtergebnis aller Runden zeigt `?turniere=<id>` |
| `/zeitplan` | eigenes Display für den Zeitplan, siehe docs/zeitplan.md |
| `/api/monitor` | die fertige Bildschirmfolge als JSON |

Die Übersichtsseite `/` zeigt einen Verweis „Monitor (Rotation)“ und je
angelegter Fläche einen Verweis „Monitor Fläche <Kürzel>“.

Die Seite reicht die Parameter ihrer Adresszeile an `/api/monitor` durch:

| Parameter | Bedeutung | Vorgabe |
|---|---|---|
| `turniere` | Turnier-IDs, durch Komma getrennt (höchstens 50) | leer = Automatik |
| `flaeche` | Flächen-ID, wirkt nur in der Automatik | alle Flächen |
| `listen` | erlaubte Arten: `titel`, `auslosung`, `qualifizierte`, `ausgeschiedene`, `ergebnis`, `startliste`, `zeitplan` | alle außer `ausgeschiedene` und `zeitplan` |
| `zeilen` | Zeilen je Bildschirm (4–30); das Startnummernraster hat Zeilen × 8 Felder | Listen mit Namen 8, Raster und Zeitplan 12 |
| `sprache` | `de` oder `en` (`docs/mehrsprachigkeit.md`) | Wahl am Gerät, sonst Englisch bei WDSF-Turnieren, Deutsch bei DTV-Turnieren |

Ungültige Werte fallen ohne Fehlermeldung auf die Vorgabe zurück, damit der
Saalbildschirm nie eine Fehlerseite zeigt. Kopfzeilen wie bei allen Routen:
`Cache-Control: no-store`, `X-Content-Type-Options: nosniff`.

Die Antwort enthält `titel` (Veranstaltung), `version` und `bildschirme[]`.
Jeder Bildschirm hat die Felder `art`, `dauer` (Sekunden), `turnier`,
`ueberschrift`, `untertitel`, `teil`/`teile` und je nach Art `gruppen`
(Name, Nummern), `nummern` oder `zeilen` (Startnummer, Name, Verein, beim
Ergebnis auch Platz). `version` ist eine Prüfsumme über den Inhalt,
ohne die Zeiten des Zeitplans: Sie rücken jede Minute weiter, die Rotation soll
deswegen nicht von vorn beginnen.

## Verhalten der Seite

- Die Seite blättert selbst weiter, sobald die Anzeigedauer abgelaufen ist
  (Vorgaben: Titel 8 s, Auslosung, Qualifizierte und Ergebnis je 15 s,
  Ausgeschiedene 12 s, Startliste 12 s).
- Sie lädt beim Start und bei jeder Meldung „geaendert“ über den WebSocket
  neu; sie fragt nicht im Sekundentakt ab. Nur wenn sich die Version ändert,
  beginnt die Folge von vorn.
- Eine leere Folge zeigt eine ruhige Tafel mit Veranstaltungstitel und Uhrzeit.
- Bei Verbindungsverlust bleibt der letzte Stand stehen, und der Statushinweis
  erscheint.
- Lange Listen werden auf mehrere Bildschirme verteilt („Teil 1 von 3“).
  Unten rechts steht dezent die Stelle in der Folge („2 / 5“).
- Darstellung: dunkler Grund, hoher Kontrast, Startnummern als Raster, die
  Schriftgröße richtet sich nach der kürzeren Bildschirmseite. Im Querformat
  16:9; hochkant 5 Nummern je Zeile und keine Vereinsspalte.
- Passt eine Liste trotz Seitenumbruch nicht auf den Bildschirm, wird ihre
  Schrift verkleinert, bis alle Zeilen zu sehen sind.
- Daten werden nur als Text eingesetzt (`textContent`).

## Arten

| Art | Inhalt |
|---|---|
| `titel` | Veranstaltungstitel, Turnierstätte, Uhrzeit; einmal je Durchlauf zu Beginn |
| `auslosung` | Gruppen der gespeicherten Auslosung der laufenden Runde, je Tanz einen Bildschirm, nur einen, wenn die Einteilung für alle Tänze gilt; Einzelstarter als Startreihenfolge; im Finale mit Solotänzen je Solotanz die Startreihenfolge; nur Startnummern |
| `qualifizierte` | Startnummern der nächsten Runde, aufsteigend |
| `ausgeschiedene` | Startnummer, Name und Verein der in der Runde Ausgeschiedenen (Vorgabe: aus) |
| `ergebnis` | Platz, Startnummer, Name, Verein; Gesamtergebnis über alle Runden, „D“ bei Disqualifikation |
| `startliste` | nur, wenn ein noch nicht begonnenes Turnier ausdrücklich gewählt ist |
| `zeitplan` | je Fläche der laufende und die nächsten Blöcke mit voraussichtlicher Zeit (Vorgabe: aus) |

Besteht die Folge nur aus dem Titel, wird sie leer geliefert; die Seite zeigt
dann die ruhige Tafel.

Kombinierte Turniere: Auslosung, Qualifizierte und Startliste tragen beide Titel
(„A / B“). Das Ergebnis erscheint je Turnier unter dessen Titel, mit den Plätzen
nach TSO F I 7.1.10 wie im HTML-Export. Wer nur das Partnerturnier wählt
(`?turniere=` oder `?turnier=`), sieht nur dessen Ergebnis.

## Regeln der Automatik (ohne `turniere`)

1. Nur Turniere des heutigen Tages (Datum des Turnierrechners). Ein Turnier
   ohne eigenes Datum zählt mit, wenn heute im Zeitraum der Veranstaltung
   liegt; hat die Veranstaltung keinen Zeitraum, zählt es immer.
2. Mit `flaeche` nur die Turniere dieser Fläche.
3. Je Turnier entscheiden Ablaufzustand und Ablaufschritt:

| Zustand / Schritt | gezeigt |
|---|---|
| läuft, Wertung, Auslosung gespeichert und passend zum Starterfeld | `auslosung` der aktuellen Runde |
| läuft, Rundenermittlung der Runde n (n − 1 ist eine Kreuzrunde) | `qualifizierte` (und `ausgeschiedene`) der Runde n − 1 |
| läuft, Qualifikation, die Folgerunde ist schon angelegt (Korrektur) | `qualifizierte` (und `ausgeschiedene`) dieser Runde |
| läuft, Endrundenergebnis oder Turnierende | nichts (die Siegerehrung steht aus) |
| abgeschlossen, Endrunde vollständig und fehlerfrei auswertbar | `ergebnis` |
| nicht begonnen, ausgefallen | nichts |

4. Reihenfolge: zuerst der Titel, dann die laufenden Turniere in der
   Ablaufreihenfolge des Tages, dann die abgeschlossenen, zuletzt beendete
   zuerst und höchstens drei.

Mit `turniere` erscheinen die gewählten Turniere in der angegebenen
Reihenfolge. Datum, Fläche und die Grenze von drei Turnieren spielen keine
Rolle. Die Regeln je Turnier gelten genauso; zusätzlich gibt es die
`startliste` für nicht begonnene Turniere.

## Schutz vor vorzeitiger Veröffentlichung

- **Qualifizierte und Ausgeschiedene** erscheinen erst, wenn die Entscheidung
  feststeht, also die Folgerunde angelegt ist. Gezeigt werden die
  Startnummern dieser angelegten Runde, nicht der rechnerische Vorschlag. Ist
  ein Schnitt gesetzt, die Folgerunde aber nicht angelegt (Korrekturfall),
  erscheint nichts. Nie für eine Endrunde. Folgt eine im Ablauf angelegte
  Hoffnungsrunde, zeigt die Tafel die direkt Qualifizierten und danach, wer sie
  tanzt; ausgeschieden ist dann noch niemand. Bei einer nur aus Importdaten
  erkannten Hoffnungsrunde erscheint wie bisher nichts. Sobald die
  Folgerunde in der Wertung ist, verschwinden die Qualifizierten.
- **Das Ergebnis** erscheint nur, wenn der Ablaufzustand „abgeschlossen“ ist
  und die letzte Runde eine vollständig und fehlerfrei auswertbare Endrunde
  ist. Ein ausgewertetes, aber nicht abgeschlossenes Turnier erscheint auch
  dann nicht, wenn es ausdrücklich gewählt ist.
- **Alte Dateien** (Ablaufzustand „unbestimmt“) werden über `turnierstand()`
  eingeordnet. Ist das Turnier danach abgeschlossen (fertige Endrunde),
  erscheint das Ergebnis. Ein laufendes Turnier ohne geführten Ablauf zeigt
  nichts, weil nicht feststeht, ob eine Entscheidung schon gefallen ist.
- **Der Endpunkt liefert nur, was angezeigt wird:** Anzeigetexte und
  Startnummern. Keine Wertungen, Kreuzsummen, Tanzplätze, Summen oder
  Verbands-IDs, keine Daten nicht gezeigter Turniere. Die Rotationsseite lädt
  `/api/veranstaltung` nicht.

## Nicht umgesetzt

Bilder oder Sponsoren zwischen den Listen, Freitext (beides gibt es auf
dem Zeitplan-Display), Einstellungen in der App-Oberfläche.

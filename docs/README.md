# Dokumente im Überblick

Wegweiser durch `docs/`. Fett sind die Dokumente, die für ihr Thema maßgeblich sind. Widerspricht ein Dokument dem Programm, gilt das Programm; bitte das Dokument dann berichtigen.

## Bedienung

| Datei | Inhalt |
|---|---|
| **`hilfe-turniertag.md`** | ein Turnier Schritt für Schritt durchführen |
| `eingabemasken.md` | Wertungen vom Papierzettel eingeben |
| `digitale-wertung.md`, `digi-app.md` | Wertung am Digi im Browser und in den Apps für Android und iOS |
| `zeitplan.md`, `personalplanung.md` | Zeitplan der Veranstaltung, Einsatz von Wertungsrichtern und Offiziellen |
| `veranstaltung-pruefen.md` | Unstimmigkeiten einer Veranstaltung finden |
| `checkin-terminal.md`, `tablet-turnierleitung.md`, `saalmonitor.md` | Geräte neben dem Turnierrechner |
| `drucklisten.md`, `html-export.md`, `namenskuerzung.md` | Ausdrucke, Ergebnisse als Webseiten, Kürzen langer Namen |
| `videoausgabe.md`, `videovorlagen.md` | Einblendungen für Livestream und Saal, eigene Vorlagen |
| `wertungsabweichung.md` | Bericht über Abweichungen je Wertungsrichter |
| `testmodus.md`, `assistent.md`, `mehrsprachigkeit.md` | Ausprobieren mit Testdaten, KI-Assistent, Deutsch und Englisch |

`src/app/CMakeLists.txt` bettet 14 dieser Dateien ins Programm ein, der KI-Assistent liest daraus. Welche Abschnitte er bekommt, wählt `src/app/assistenthilfe.cpp` nach der Überschrift. Wer eine Datei oder Überschrift umbenennt, muss beide Stellen nachziehen.

## Bauen und Betrieb

| Datei | Inhalt |
|---|---|
| **`bauen.md`** | bauen, testen, Pakete, CI |
| `updates.md` | Updates und Download-Server |
| `diagnose.md` | Fehlerberichte, Verbindungsprüfung, Fernwartung |
| `lizenzschluessel.md`, `lizenzen-dritter.md` | Programmlizenz der Module, Lizenzen fremder Bausteine |
| `mehrplatz-erprobung.md` | Mehrplatzbetrieb zwischen zwei Rechnern von Hand prüfen |

## Architektur

| Datei | Inhalt |
|---|---|
| **`architektur/arc42.md`** | Aufbau, Entscheidungen (ADR), Risiken |
| `architektur/mehrplatz.md` | Mehrplatzbetrieb im Einzelnen |
| `architektur/digi-kommunikation.md` | Verbindung zwischen Digis und Turnierrechner |
| `architektur/regel-engine-entwurf.md` | Entwurf der Regel-Engine, wegen der Begründungen behalten |
| `design-system.md` | Gestaltung der Desktop-Oberfläche |

## Schnittstellen

| Datei | Inhalt |
|---|---|
| `schnittstelle-esv.md` | ESV des DTV; Stand in Abschnitt 9 |
| `schnittstelle-wdsf.md` | WDSF-API v2; Stand in Abschnitt 7 |
| `online-tool.md` | Zeitplan ins Online-Tool |
| `live-ergebnisdaten.md` | Ergebnisdaten für Grafik und Medien |
| `heatdraw.md` | Live-Dienst HeatDraw für Tänzer: was gesendet wird, Bedienung, Annahmen |

## Regeln und Wettbewerbsarten

Womit das Programm rechnet, steht in `regelwerk/*.json`, samt Lücken unter `nichtUmgesetzt` und `offen`. Die Dokumente nennen Quellen und Annahmen.

| Datei | Inhalt |
|---|---|
| **`regelwerk-format.md`** | Aufbau der Regeldateien |
| `neue-wettbewerbsart.md` | Anleitung: eine Wettbewerbsart ergänzen |
| **`wettbewerbsarten/README.md`** | welche Wettbewerbsarten es gibt, welche fehlen, Analyse je Art |
| `regelwerk-quellen.md` | Fundstellen zu den Regeldaten |
| `tso-2027-abgleich.md`, `wdsf-regeln-abgleich.md`, `wdsf-wettbewerbsarten-pruefung-2027.md` | Abgleich mit TSO und WDSF Rules 2027; die Befunde beschreiben den Stand vor der Umsetzung |
| `wdsf-ajs24.md`, `wdsf-ajs-berechnung.md` | absolute Wertung: AJS 24 (Vorgabe 2027) und AJS 3.0 |

## Zertifizierung und Prüfung

| Datei | Inhalt |
|---|---|
| `anforderungen-dtv-2014.md`, `anforderungen-esv-2015.md`, `anforderungen-dtv.md` (Entwurf 2017), `ueber-die-anforderungen.md`, `anforderungen-wdsf.md` | Anforderungen der Verbände mit Stand je Punkt; `tests/tst_nachweis.cpp` liest die Tabellen |
| `wdsf-system-description.md` | Systembeschreibung für die WDSF (englisch) |
| `nachweise/` | Prüfprotokolle, erzeugt von `werkzeuge/pruefprotokoll.py`; nicht von Hand ändern, außer `wdsf-points.md` |
| `abnahme-kleines-turnier.md` | Abnahmeliste für ein kleines DTV-Turnier |
| `grossturnier-szenario.md` | Drehbuch der Tests für ein Großturnier |
| `pruefung-regelkern.md` | unabhängige Prüfung der Auswertung, Quelle der Testfälle |
| `pruefer-personas.md` | die Prüfer unter `.claude/agents/` |
| `pruefstatistik.md` | Zahl der Befunde je Prüfrunde, nach jeder Runde fortschreiben |
| `pruefung-2027-01-02-runde-5.md`, `pruefung-2027-01-02-runde-5-einzelberichte.md` | Prüfrunde 5: alle Befunde mit Gegenprüfung und Abgleich, noch nichts behoben; dazu die Berichte im Wortlaut |
| `pruefung-2027-01-01.md` | Prüfrunde 3: alle Befunde mit Status und Fundstellen, Stand der Zweige, Übergabe |
| `pruefung-2026-12-31-runde-2.md` | Prüferlauf mit 28 Prüfern nach den Korrekturen vom selben Tag, noch nicht behoben |
| `pruefung-2026-12-31.md` | Prüferlauf mit 22 Prüfern und was daraus behoben wurde |
| `pruefung-2026-12-30.md` | offene Funde des Prüferlaufs vom 30.12. |
| `pruefung-unabhaengig-2026-12-30.md` | unabhängiger Prüferlauf vom selben Tag, mit offenen P2, P3 und Regelfragen |

## Offen

**`offene-punkte.md`** sammelt, was fehlt, was ungeprüft ist und was entschieden wurde.

## Was nicht hierher gehört

Übergabenotizen, Zwischenstände und Prüfberichte, deren Befunde erledigt sind. Was davon offen bleibt, kommt nach `offene-punkte.md`, eine Entscheidung als ADR nach `arc42.md`. Den Rest bewahrt die Git-Historie.

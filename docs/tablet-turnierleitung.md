# Tablet der Turnierleitung

Turnierleiter und Beisitzer sehen auf einem Tablet am Flächenrand, was sie
für den Ablauf brauchen: Starter und Anwesenheit, Auslosung, Zwischenstand,
Wertungen und Ergebnis, außerdem eine Vorstellungsliste für die Moderation.
Das Tablet zeigt an. Eingreifen lässt sich an zwei Stellen: im Zeitplan mit „Start melden“
und „Start zurücknehmen“ (seit 2026-12-24) und, wenn am Turnierrechner eingeschaltet, bei
der Anwesenheit. Alles andere bleibt am Turnierrechner.

## Koppeln

- Am Turnierrechner: im Turnierfenster in „Digis einrichten …“ unten
  „Tablet der Turnierleitung …“.
  Der Dialog zeigt die Adresse (`http://<rechner>:<port>/tablet`) und einen
  Kopplungscode mit 8 Zeichen.
- Am Tablet die Adresse öffnen und den Code einmal eingeben (Groß-/Klein-
  schreibung, Leerzeichen und Bindestriche egal). Danach merkt sich das Gerät
  die Sitzung.
- Ohne Sitzung zeigt `/tablet` nur die Code-Eingabe.
- Die Sitzung gilt
  - nur für die geöffnete Veranstaltung (Wechsel der Veranstaltung beendet
    alle Sitzungen und erzeugt einen neuen Code),
  - bis 05:00 Uhr am Morgen nach dem Koppeln,
  - bis zum Widerruf im Dialog („Ausgewähltes Gerät widerrufen“, „Alle
    widerrufen“). Ein widerrufenes Tablet fällt sofort zur Code-Eingabe zurück.
- „Neuer Code“ ändert nur den Code; gekoppelte Geräte bleiben gekoppelt.
- Fehlversuche: nach 5 falschen Codes von derselben Adresse 30 s Sperre.
- Sitzungen liegen nur im Speicher des Turnierrechners. Nach einem Neustart
  des Programms muss neu gekoppelt werden.

### Ablage im Gerät

- Die Sitzungskennung liegt wie bei der digitalen Wertung im Klartext in
  `localStorage` (Schlüssel `tz-leitung-sitzung`) und wird im Kopf
  `Authorization: Bearer …` gesendet; nie in der Adresszeile, nie im Protokoll.
- Weitere Schlüssel: `tz-leitung-geraet` (Gerätename für die Liste in der App),
  `tz-leitung-flaeche` (gewählte Fläche), `tz-leitung-marken`
  (Abstreichmarkierungen, Verfall nach 24 h).

## Bedienung

- Startseite: Kacheln mit den Turnieren des Tages (vor der Veranstaltung der
  erste, danach der letzte Turniertag) mit Startzeit, Fläche, Zustand, laufender
  Runde, Startern und Anwesenden. Flächenwahl nur bei mehreren Flächen, im
  Gerät gemerkt. Verweis „Besetzung“.
- Sprache: Flaggenmenü oben, im Gerät gemerkt (`docs/mehrsprachigkeit.md`).
- Turnier: Reiter Starter | Auslosung | Zwischenstand | Wertung | Ergebnis |
  Vorstellung. Reiter ohne Daten sind ausgegraut und nennen den Grund. Bei
  Auslosung, Zwischenstand und Wertung eine Rundenwahl, vorbelegt mit der
  laufenden Runde (•).
- Abstreichen: In Auslosung (Gruppen) und Vorstellung (Paare) antippen; die
  Markierung bleibt im Gerät je Turnier und Runde. „Alle Markierungen dieser
  Runde löschen“ mit Rückfrage.
- Anwesenheit (seit 2026-12-29, Vorgabe aus): am Turnierrechner unter „Digis
  einrichten → Tablet der Turnierleitung“ einschalten. Im Reiter Starter setzt ein Tippen
  auf „anwesend melden“ den Stand; „…“ bietet auch „fehlt entschuldigt“ und „fehlt“. Zum
  Zurücknehmen den Vermerk antippen und „offen“ wählen. Das geht bis zur ersten
  Runde, danach nur am Turnierrechner. Gebucht wird nur das geöffnete Turnier;
  „Auch noch offen“ nennt weitere Turniere des Paares am selben Tag. Entschuldigte
  Paare lassen sich nur über „offen“ auf „anwesend“ setzen, wenn der Check-in das
  direkte Einchecken nicht erlaubt. Offenes Startgeld zeigt das Tablet nicht.
- Aktualisierung über den WebSocket des Servers; Reiter, Runde und Scroll-
  position bleiben erhalten. Bei Verbindungsverlust bleibt der letzte Stand
  stehen, der Statushinweis erscheint.
- Auf dem Handy steht der Verein unter dem Namen statt in einer eigenen Spalte.
- Ansicht, Turnier, Reiter und Runde stehen im Adressanker (`#a=turnier&t=3&r=wertung&n=1`).

## Inhalte

| Reiter | Inhalt |
|---|---|
| Starter | Nummer, Name, Verein, Anwesenheit (anwesend, offen, fehlt, abgemeldet) |
| Vorstellung | die Startenden der gewählten Runde, vor der ersten Runde alle, nach Startnummer (bei ausgeloster Startreihenfolge in deren Folge); wer vor der Runde ausgefallen oder disqualifiziert ist, fehlt ohne Vermerk. Häkchen gelten je Runde: Teamname, Namen ausgeschrieben, Verein. Auswahl über `kern/vorstellung.h`, dieselbe wie die gedruckte Vorstellungsliste |
| Auslosung | je Tanz (bzw. einmal für alle Tänze) die Gruppen; Hinweis, wenn die Auslosung nicht mehr zum Feld passt; ohne vor der Runde Ausgefallene |
| Zwischenstand | letzte Kreuzrunde bis zur gewählten Runde: Qualifizierte mit Kreuzsumme, Ausgeschiedene mit Platz von–bis; ausgewertet, aber Schnitt offen: nur Kreuzsummen. Tanzen die Übrigen weiter (Kleines Finale, Platzierungsrunde, Hoffnungsrunde), stehen sie unter „Weiter in …“ und nicht unter „Ausgeschieden“. Warnung, wenn das Feld der Folgerunde nach einer Korrektur nicht mehr passt. AJS 3.0: Punkte statt Kreuze |
| Wertung | Kreuzrunde: Kreuze je Wertungsrichter und Tanz, Summe (im Kreuzsummenmodus nur die Summe). Endrunde: Plätze je Wertungsrichter und Tanz, Tanzplatz, Summe, Platz, geteilte Plätze mit *, Hinweis auf Regel 10/11. AJS: als „absolute Wertung“ mit Punkten je Tanz, Gesamtpunkten und Platz; AJS 24 mit Kreuzen bzw. Tanzplätzen und Summe |
| Ergebnis | Gesamtergebnis mit geteilten Plätzen; vor dem Abschluss mit dem Hinweis „nicht veröffentlichen“. Ist eine angesetzte Stichrunde offen, steht derselbe Grund wie bei der Siegerehrungsliste oben, dazu die Stichrunde mit Paaren und Tänzen; die Plätze darunter heißen „Vorläufiger Stand“. Sichtung (TAF): Klassen statt Plätzen und Punkten. Kombinierte Turniere: erst je Turnier, dann gemeinsam |

Bei kombinierten Turnieren zeigt die Übersicht an beiden Kacheln, mit wem
zusammen getanzt wird. Die Kachel des Partnerturniers führt zum führenden
Turnier, denn dort liegen Runden und Wertung.

Unvollständige Runden erscheinen nur als „Wertung läuft, x von y
Wertungsrichtern erfasst“, ohne Teilergebnisse. Aufstiegspunkte zeigt das
Tablet nicht (Berechnung nach ADR-08 abgeschaltet).

## Schnittstellen

Alle Antworten mit `Cache-Control: no-store` und `X-Content-Type-Options: nosniff`.

| Methode | Adresse | Schutz | Antwort |
|---|---|---|---|
| POST | `/api/kopplung/leitung` `{code, geraet}` | offen | `{sitzung}`; 401 falscher Code; 429 `{sekunden}` bei Sperre |
| POST | `/api/kopplung/leitung/abmelden` | Sitzung | 204 |
| GET | `/api/leitung/uebersicht?flaeche=` | Sitzung | Turniere des Tages |
| GET | `/api/leitung/besetzung` | Sitzung | Veranstalter, Ausrichter, Funktionäre nach Aufgabe, Wertungsgericht je Turnier |
| GET | `/api/leitung/turnier/<id>` | Sitzung | Kopf, Runden mit Stand, Reiter mit Daten/Grund |
| GET | `/api/leitung/turnier/<id>/<teil>?runde=` | Sitzung | `starter`, `vorstellung`, `auslosung`, `zwischenstand`, `wertung`, `ergebnis` |
| GET | `/api/leitung/zeitplan` | Sitzung | Programm des Tages je Fläche, je Block `startbar` und `ruecknehmbar` |
| POST | `/api/leitung/zeitplan/start`, `…/zurueck` `{position}` | Sitzung | `{ok}`; 409 `{grund}`, wenn der Turnierrechner ablehnt |
| POST | `/api/leitung/anwesenheit` `{turnier, starter, vorher, neu}` | Sitzung, eingeschaltet | `{ok}`; 409 `{grund}`; Werte `offen`, `anwesend`, `entschuldigt`, `fehlt` |

- Ohne gültige Sitzung antworten alle `/api/leitung/…`-Routen mit 401 und leerem Rumpf.
- Ungültige Parameter (`flaeche`, `runde`, unbekannter Teil) fallen still auf
  die Vorgabe zurück (alle Flächen, laufende Runde, Starter).
- Anwesenheit bucht über denselben Weg wie Check-in-Terminal und Arbeitsplätze
  (`kern/checkin.h`). `vorher` ist der Stand, den das Tablet zeigte: Hat jemand
  inzwischen etwas anderes eingetragen, wird abgelehnt. Maßgeblich ist der Stand am
  Hauptrechner: Was ein getrennter Arbeitsplatz inzwischen eingetragen hat, kennt er
  erst nach dem Abgleich. Ohne TLS kann, wer im WLAN mitliest, eine Sitzung übernehmen
  und damit auch Anwesenheit setzen; deshalb ist das Setzen in der Vorgabe aus. Gerät, Starternummer in der
  Datei, alter und neuer Stand stehen im Diagnoseprotokoll.
- Die Daten kommen aus `src/server/leitungsdaten.*` (reine Funktionen über die
  Kernfunktionen der Auswertung), der Zugang aus `src/server/leitungszugang.*`.

## Was offen bleibt

`/api/veranstaltung` enthält nur noch Öffentliches: Titel, Zeitraum, Flächen,
Turniere mit Bezeichnung, Datum, Uhrzeit, Fläche, Zustand und Startliste
(Nummer, Namen, Teamname, Verein; ohne Abgemeldete). `/api/turnier/<id>/ergebnis`
liefert Plätze erst nach Abschluss des Turniers (wie der Saalmonitor), gerechnet
wie Ergebnisliste und HTML (mit Lifts und Ausfällen, seit 2026-12-21).
Enthalten sind die Starter der Endrunde, seit 2026-12-29 auch bei absoluter
Wertung und nach einer Disqualifikation:

| Feld | Inhalt |
|---|---|
| `art` | `skating`, `absolut` oder `sichtung` |
| `klasse` | nur `sichtung`: Klasse je Starter; Plätze und Punkte fehlen, geordnet nach Klasse und Startnummer |
| `taenze`, `taenzeKurz` | Namen und Kurzzeichen der Tänze |
| je Starter `platzText`, `disqualifiziert`, `geteilt` | Platz wie auf dem Saalmonitor („2.“, „1.–2.“, „D“, „6. D“), mit Stichrunden; Begründungen stehen nie dabei |
| `platz` | als Zahl, geteilte Plätze gemittelt; fehlt bei Disqualifikation ohne Platz |
| `tanzplaetze`, `summe`, `regel` | nur `skating` |
| `tanzpunkte`, `punkte` | nur `absolut`: Punkte je Tanz und gesamt, keine Einzelwertungen; fehlen bei Disqualifikation |
| `gemeinsam` | kombiniertes Turnier: nur Starter und Plätze des gefragten Turniers; Tanzplätze und Summe stammen aus dem gemeinsamen Feld, die Seite zeigt sie deshalb nicht |

Nicht umgesetzt:

- Nachrichtenzeile vom Turnierrechner an die Tablets
- Zeitnahme für AJS-Wettbewerbe
- Runde vom Tablet aus freigeben
- Sitzungen über einen Neustart des Programms hinweg
- TLS (Mitlesen im WLAN möglich, wie bei der digitalen Wertung)

# Videoausgabe (Einblendungen für Livestream und Saalbild)

Stand 2026-12-20. Eingebaut im Turnierbüro, kein eigenes Programm.
Code: `src/app/videoausgabe.h`, `videoszene.cpp` (Texte), `videozeichnen.cpp` (Bild), `videofenster.cpp` (Fenster), `videofernsteuerung.cpp` (Stream Deck), `flaggen.cpp`.

## Bedienung

- Menü **Turnier → Videoausgabe …** öffnet das Steuerfenster (nicht modal, auch am Arbeitsplatz „nur Ansicht“, weil es nichts ändert).
- Links: Turnier (Vorgabe: das laufende), Runde, Tanz, Gruppe, Paar, Offizieller, Platz, Seite, zwei Zeilen Infotext.
  Tanz, Paar, Offizieller und Platz haben Zurück-/Vor-Knöpfe (◀ ▶).
  Bei „Platz“ steht der Sieger am Ende: Vorgabe ist der letzte Platz der Endrunde, ▶ geht zum nächstbesseren.
- Darunter ein Knopf je Einblendung: Tanz, Paar, Offizielle, Einteilung, Qualifizierte, Ausgeschiedene, Ergebnis, Siegerehrung, Pause, Infotext, Uhr.
  - Der Knopf legt die Einblendung nur in die Vorschau; nochmals drücken leert sie. Auch Blättern und Infotext ändern nur die Vorschau.
- Rechts zwei Bilder: links die Vorschau, rechts mit rotem Rahmen das Sendebild.
  - „Auf Sendung“ (Strg+Eingabe, Mac ⌘+Eingabe) übernimmt die Vorschau in die Ausgabe.
  - „Ausblenden“ (Strg+Umschalt+Eingabe, Mac ⇧⌘+Eingabe) lässt nur den Hintergrund stehen.
  - Darunter in Rot, warum sich eine Einblendung nicht senden lässt oder von der Sendung genommen wurde.
- Hintergrund, Uhr und Animationen wirken sofort auf beide Bilder: Key-Farbe (Farbdialog, Vorgabe Magenta), Schwarz oder ein Bild (füllt die Fläche). Die Wahl wird gespeichert.
  „Uhr immer zeigen“ setzt eine kleine Uhr oben rechts zu Bauchbinden und Tafeln.
- Ausgabe: „Fenster“ oder „Vollbild auf Bildschirm n“ (Vorgabe: zweiter Bildschirm, falls vorhanden), dann „Ausgabe starten“.
  Esc im Ausgabefenster beendet die Ausgabe; Esc im Steuerfenster tut nichts (schließt nicht versehentlich beides).

## Animationen

Einblendungen kommen und gehen bewegt, im Sendebild und in der Ausgabe. Die Vorschau zeigt gleich das fertige Bild. Abschalten: Haken „Animationen“ im Steuerfenster.

| Einblendung | Bewegung | Dauer |
|---|---|---|
| Bauchbinde | goldenes Feld wischt auf, Balken klappt nach rechts, Text schiebt sich hoch | 0,55 s |
| Paar zu Paar, Tanz zu Tanz | Balken bleibt, nur der Text wechselt | 0,28 s |
| Sieger | wie Bauchbinde, danach läuft ein Lichtstreif einmal über den Balken | 1,4 s |
| Ergebnis, Ausgeschiedene | Kopf, dann Zeile für Zeile; beim Blättern bleibt die Tafel stehen, wenn die neue Seite nicht kürzer ist | bis 1 s |
| Nummern | Kachel für Kachel | 0,9 s |
| Pause | klappt aus der Mitte auf | 0,4 s |
| Ausblenden | klappt zusammen | 0,25 s |

- Es bewegen sich nur deckende Flächen. Überblendungen und Schatten gäben Farbsäume in der Key-Farbe.
- Kommt eine neue Einblendung, während eine Bewegung läuft, folgt sie danach. „Ausblenden“ mitten in der Bewegung wirkt sofort.

## Ausgabeweg

- **Zweiter Bildschirm:** HDMI-Ausgang des Rechners als eigener Bildschirm, von dort per HDMI/SDI-Wandler in den Bildmischer oder an den Saalmonitor. Vollbild, randlos, ohne Mauszeiger.
- **Fensteraufnahme:** Ausgabe als Fenster, in der Streaming-Software (z. B. OBS) als Fensteraufnahme. Die Key-Farbe dort oder im Bildmischer per Chroma-Key entfernen.
- Alle Flächen sind deckend gezeichnet, damit der Key sauber trennt; Bauchbinden liegen im unteren Drittel, Listen und Nummern mit Kopfbalken, die Uhr oben rechts.
- **Nicht** vorhanden: direkte Ausgabe auf DeckLink-/SDI-Karten, Alphakanal (Key/Fill) oder NDI. Dafür den Weg über zweiten Bildschirm oder Fensteraufnahme nehmen.

- **Key-Farbe:** Vorgabe ist seit 2026-12-24 Magenta (255, 0, 255). Ein grüner Key stanzt auch das Grün aus Flaggen (Italien, Sachsen …). Eine früher gespeicherte grüne Farbe bleibt erhalten, das Steuerfenster weist dann darauf hin. OBS oder Bildmischer müssen auf dieselbe Farbe stehen.

## Flaggen

Bei Paar, Offiziellen, Siegerehrung, Ergebnis und Ausgeschiedenen steht die Flagge vor dem Namen, ebenso bei Teams.

- **WDSF-Turnier** (Turnierform oder Zulassung beginnt mit „WDSF“): Flagge der Nation aus dem Feld „Nation“ bei Startern, Wertungsrichtern und Offiziellen (WDSF-Code, z. B. `GER`). Ist nur ein deutscher Landesverband erfasst, erscheint die deutsche.
- **DTV-Turnier:** Flagge des Bundeslands aus dem Feld „LTV“ (Schlüssel wie `TBW` oder Name wie „Bayern“). Gäste mit ausländischer Nation zeigen ihre Landesflagge.
- Fehlt die Angabe oder ist sie unbekannt, bleibt die Flagge weg.
- Bilder und Herkunft: `src/app/assets/flaggen/README.md`.

## Fernsteuerung mit dem Stream Deck

1. Im Steuerfenster unter „Fernsteuerung (Stream Deck)“ einschalten. Sie läuft, solange das Steuerfenster offen ist.
2. „Adressen für die Tasten …“ öffnen und die Adresse der gewünschten Funktion kopieren.
3. In der Stream-Deck-Software je Taste die Aktion „System: Website“ anlegen, die Adresse einfügen und die GET-Anfrage im Hintergrund ankreuzen. Alternativ geht jede andere Software, die HTTP-GET aufruft.

Aufbau: `http://127.0.0.1:8790/video/SCHLÜSSEL/BEFEHL`

| Befehl | Wirkung |
|---|---|
| `umschalten/BILD` | sendet die Einblendung; läuft sie schon, wird sie ausgeblendet |
| `direkt/BILD` | sendet die Einblendung |
| `vorschau/BILD` | legt sie nur in die Vorschau |
| `senden`, `ausblenden` | wie die Knöpfe im Steuerfenster |
| `weiter/FELD`, `zurueck/FELD` | blättert in der Vorschau |
| `infotext?zeile1=…&zeile2=…` | Infotext in die Vorschau |
| `ausgabe/an`, `ausgabe/aus` | Ausgabe starten, beenden |
| `status` | Vorschau und Sendebild als JSON |

- BILD: `tanz`, `paar`, `offizielle`, `einteilung`, `qualifizierte`, `ausgeschiedene`, `ergebnis`, `siegerehrung`, `pause`, `infotext`, `uhr`.
- FELD: `runde`, `tanz`, `gruppe`, `paar`, `offizieller`, `platz`, `seite`.
- Lässt sich etwas nicht senden, antwortet das Programm mit 409 und dem Grund.
- Erreichbar nur vom eigenen Rechner und nur mit dem Schlüssel. Der Schlüssel bleibt gleich, die Tasten müssen also nur einmal belegt werden. Die Sperren im nächsten Abschnitt gelten auch hier.
- Die Tasten zeigen den Zustand nicht an; dafür bräuchte es ein eigenes Stream-Deck-Plugin.

## Schutz vor vorzeitiger Veröffentlichung

- **Qualifizierte/Ausgeschiedene** nur, wenn die nächste Runde angelegt ist. Der vorgeschlagene oder gewählte Schnitt allein genügt nicht.
- **Ergebnis/Siegerehrung** nur, wenn die letzte Runde eine Endrunde ist und vollständig und fehlerfrei ausgewertet ist. Vorher bleibt auch die Platzliste im Steuerfenster leer, damit sie nichts verrät.
- Ändert eine Korrektur ein Ergebnis oder eine Qualifikation auf Sendung, wird die Einblendung weggenommen und kommt nicht von selbst zurück. Der Bediener prüft und sendet neu.
- Nichts geht von selbst auf Sendung, auch nicht, wenn eine gesperrte Einblendung in der Vorschau liegt und die Sperre fällt.
- In allen anderen Fällen bleibt die Einblendung leer; das Steuerfenster nennt den Grund.

## Prüfen ohne Fenster

```
tanzturnier --video-beispiele ORDNER
```

Schreibt jede Einblendung der Demo als PNG (1920×1080), dazu ein Bild des Steuerfensters, dazu je Bewegung einen Bogen mit 12 Bildern (`bewegung-*.png`), prüft Bewegungen, Flaggen, Trennung von Vorschau und Sendung, Fernsteuerung und die Sperrfälle (unvollständige Endrunde, Kreuzrunde ohne Entscheidung, Qualifizierte der Endrunde, Turnier ohne Runden). Exit-Code 0 = alles in Ordnung.

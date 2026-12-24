# Videoausgabe (Einblendungen für Livestream und Saalbild)

Stand 2026-12-24. Eingebaut im Turnierbüro, kein eigenes Programm.
Code: `src/app/videoausgabe.h`, `videoszene.cpp` (Texte), `videozeichnen.cpp` (Bild), `videofenster.cpp` (Fenster), `videofernsteuerung.cpp` (Stream Deck), `flaggen.cpp`.

## Bedienung

- Menü **Turnier → Videoausgabe …** öffnet das Steuerfenster (nicht modal, auch am Arbeitsplatz „nur Ansicht“, weil es nichts ändert).
- Links: Turnier (Vorgabe: das laufende), Runde, Tanz, Gruppe, Paar, Offizieller, Platz, Seite, zwei Zeilen Infotext.
  Tanz, Paar, Offizieller und Platz haben Zurück-/Vor-Knöpfe (◀ ▶).
  Bei „Platz“ steht der Sieger am Ende: Vorgabe ist der letzte Platz der Endrunde, ▶ geht zum nächstbesseren.
- Filter: Vor dem Turnier lässt sich die Liste nach Tag und Fläche filtern (Vorgabe: alle). Die Filter stehen nur da, wenn es mehrere Tage oder Flächen gibt; zur Wahl stehen nur Flächen, auf denen am gewählten Tag getanzt wird.
  - Passt das gewählte Turnier nicht zum Filter, wechselt die Vorschau zum laufenden, sonst zum ersten passenden Turnier. Das Sendebild bleibt stehen.
  - Wird das gewählte Turnier verlegt, bleibt es gewählt; ein Filter, der nicht mehr passt, springt auf „alle“ zurück.
- Darunter ein Knopf je Einblendung: Tanz, Paar, Offizielle, Einteilung, Qualifizierte, Ausgeschiedene, Ergebnis, Wertung, Siegerehrung, Pause, Infotext, Uhr.
  - Der Knopf legt die Einblendung nur in die Vorschau; nochmals drücken leert sie. Auch Blättern und Infotext ändern nur die Vorschau.
- Rechts zwei Bilder: links die Vorschau, rechts mit rotem Rahmen das Sendebild.
  - „Auf Sendung“ (Strg+Eingabe, Mac ⌘+Eingabe) übernimmt die Vorschau in die Ausgabe.
  - „Ausblenden“ (Strg+Umschalt+Eingabe, Mac ⇧⌘+Eingabe) lässt nur den Hintergrund stehen.
  - Darunter in Rot, warum sich eine Einblendung nicht senden lässt oder von der Sendung genommen wurde.
- Hintergrund, Uhr und Animationen wirken sofort auf beide Bilder: Key-Farbe (Farbdialog, Vorgabe Magenta), Schwarz oder ein Bild (füllt die Fläche). Die Wahl wird gespeichert.
  „Uhr immer zeigen“ setzt eine kleine Uhr oben rechts zu Bauchbinden und Tafeln.
- „Pause, weiter“: Haken setzen, Uhrzeit einstellen (Vorschlag: in zehn Minuten) und bei Bedarf auswählen oder schreiben, was danach kommt. Auf der Tafel steht dann „Weiter um 15:30 Uhr“ und „mit …“. Ist die Zeit vorbei, weist das Steuerfenster darauf hin; die Tafel bleibt, wie sie ist.
- „Bauchbinden von selbst ausblenden nach“: 2 bis 60 Sekunden, ab Werk aus. Gilt für Tanz, Paar, Offizielle und Infotext; Siegerehrung, Listen und Tafeln bleiben stehen. Die Restzeit steht über dem Sendebild, neues Senden beginnt die Zeit von vorn.
- „Stream Deck darf Ergebnis senden“: je Turnier, erst zur Siegerehrung ankreuzen (siehe Schutz vor vorzeitiger Veröffentlichung).
- Eine neue Einblendung beginnt auf Seite 1; bei anderer Runde beginnen auch Tanz und Gruppe von vorn.
- Ausgabe: „Fenster“ (1920×1080, auf kleineren Bildschirmen kleiner; die tatsächliche Größe steht über dem Sendebild) oder „Vollbild auf Bildschirm n“ (Vorgabe: zweiter Bildschirm, falls vorhanden), dann „Ausgabe starten“.
  Esc im Ausgabefenster beendet die Ausgabe; Esc im Steuerfenster tut nichts (schließt nicht versehentlich beides).

## Inhalt

- **Tanz:** Turnier, Runde, „Tanz 1 von 5“, Zahl der Paare.
- **Einteilung, Qualifizierte:** bis 8 Startnummern mit Namen, Flagge und Verein, darüber nur die Nummern. Bei Qualifizierten zusätzlich „6 von 9 weiter“.
- **Herkunft als Text:** Bundesland (DTV) oder Ländercode (WDSF) beim Verein.
- **Wertung:** Endrunde mit Platz je Tanz (LW, TG …) und Summe; gewonnene Tänze in Gold. Die Kopfzeile erklärt die Zählweise: niedrigste Summe gewinnt, bei gleicher Summe entscheidet die Skatingregel oder die Stichrunde. Gezeigt wird die gewählte Endrunde, sonst die letzte. Bei absoluter Wertung (AJS) gibt es sie nicht. Einen Zwischenstand nach einzelnen Tänzen zeigt sie nicht.
- **Plätze:** Feld in Gold, Silber und Bronze, ab Platz 4 Blau. In der Siegerehrung steht der Turniername; der Sieger bekommt „Sieger“ und eine größere Bauchbinde, auch bei geteiltem ersten Platz.

## Animationen

Einblendungen kommen und gehen bewegt, im Sendebild und in der Ausgabe. Die Vorschau zeigt gleich das fertige Bild. Abschalten: Haken „Animationen“ im Steuerfenster.

| Einblendung | Bewegung | Dauer |
|---|---|---|
| Bauchbinde | goldenes Feld wischt auf, Balken klappt nach rechts, Text schiebt sich hoch | 0,55 s |
| Paar zu Paar, Tanz zu Tanz | Balken bleibt, nur der Text wechselt | 0,28 s |
| Sieger | wie Bauchbinde, danach läuft ein Lichtstreif einmal über den Balken | 1,4 s |
| Ergebnis, Wertung, Ausgeschiedene | Kopf, dann Zeile für Zeile; beim Blättern bleibt die Tafel stehen, überzählige Zeilen klappen weg | bis 1 s |
| Nummern | Kachel für Kachel | 0,9 s |
| Pause | klappt aus der Mitte auf | 0,4 s |
| Ausblenden | klappt zusammen | 0,25 s |

- Es bewegen sich nur deckende Flächen. Überblendungen und Schatten gäben Farbsäume in der Key-Farbe.
- Kommt eine neue Einblendung, während sich ein Bild aufbaut, folgt sie danach. „Ausblenden“ wirkt dann sofort. Steht das Bild schon fast oder läuft nur noch der Lichtstreif, wird normal ausgeblendet oder gewechselt.

## Ausgabeweg

- **Zweiter Bildschirm:** HDMI-Ausgang des Rechners als eigener Bildschirm, von dort per HDMI/SDI-Wandler in den Bildmischer oder an den Saalmonitor. Vollbild, randlos, ohne Mauszeiger.
- **Fensteraufnahme:** Ausgabe als Fenster, in der Streaming-Software (z. B. OBS) als Fensteraufnahme. Die Key-Farbe dort oder im Bildmischer per Chroma-Key entfernen.
- Alle Flächen sind deckend gezeichnet, damit der Key sauber trennt; Bauchbinden liegen im unteren Drittel, Listen und Nummern mit Kopfbalken, die Uhr oben rechts.
- Kanten liegen in jeder Ausgabegröße auf ganzen Bildpunkten und mischen sich nicht mit der Key-Farbe. Die beste Schärfe gibt 1920×1080.
- **Nicht** vorhanden: direkte Ausgabe auf DeckLink-/SDI-Karten, Alphakanal (Key/Fill) oder NDI. Dafür den Weg über zweiten Bildschirm oder Fensteraufnahme nehmen.

- **Key-Farbe:** Vorgabe ist seit 2026-12-24 Magenta (255, 0, 255). Ein grüner Key stanzt auch das Grün aus Flaggen (Italien, Sachsen …). Eine früher gespeicherte grüne Farbe bleibt erhalten, das Steuerfenster weist dann darauf hin. OBS oder Bildmischer müssen auf dieselbe Farbe stehen.

## Flaggen

Bei Paar, Offiziellen, Siegerehrung und allen Listen mit Namen steht die Flagge vor dem Namen, ebenso bei Teams.

- **WDSF-Turnier** (Turnierform oder Zulassung beginnt mit „WDSF“): Flagge der Nation aus dem Feld „Nation“ bei Startern, Wertungsrichtern und Offiziellen (WDSF-Code wie `GER`, ISO-Code wie `DE` oder `CHE`, Ländername deutsch oder englisch). Ist nur ein deutscher Landesverband erfasst, erscheint die deutsche.
- **DTV-Turnier:** Flagge des Bundeslands aus dem Feld „LTV“ (Schlüssel wie `TBW` oder Name wie „Bayern“). Gäste ohne Landesverband, aber mit ausländischer Nation zeigen ihre Landesflagge.
- Fehlt die Angabe oder ist sie unbekannt, bleibt die Flagge weg. Unbekannte Angaben nennt das Steuerfenster.
- Bilder und Herkunft: `src/app/assets/flaggen/README.md`.

## Fernsteuerung mit dem Stream Deck

1. Im Steuerfenster unter „Fernsteuerung (Stream Deck)“ einschalten. Sie läuft, solange das Steuerfenster offen ist.
2. „Adressen für die Tasten …“ öffnen und die Adresse der gewünschten Funktion kopieren.
3. In der Stream-Deck-Software je Taste die Aktion „System: Website“ anlegen, die Adresse einfügen und die GET-Anfrage im Hintergrund ankreuzen. Alternativ geht jede andere Software, die HTTP-GET aufruft.

Aufbau: `http://127.0.0.1:8790/video/SCHLÜSSEL/BEFEHL`

| Befehl | Wirkung |
|---|---|
| `umschalten/BILD` | sendet die Einblendung; läuft genau diese schon, wird sie ausgeblendet; ist in der Vorschau z. B. ein anderes Paar gewählt, wechselt sie dorthin |
| `direkt/BILD` | sendet die Einblendung |
| `naechstes/FELD` | ein Druck: sendet die gewählte Einblendung; war sie zuletzt schon auf Sendung, die nächste (`paar`, `tanz`, `platz`, `gruppe`, `offizieller`) |
| `vorschau/BILD` | legt sie nur in die Vorschau |
| `senden`, `ausblenden` | wie die Knöpfe im Steuerfenster |
| `weiter/FELD`, `zurueck/FELD` | blättert in der Vorschau |
| `infotext?zeile1=…&zeile2=…` | Infotext in die Vorschau |
| `pause?minuten=10`, `pause?bis=15:30&mit=…` | Pausentafel in die Vorschau; ohne Angaben ohne Uhrzeit |
| `ausgabe/an`, `ausgabe/aus` | Ausgabe starten, beenden |
| `status` | Vorschau und Sendebild als JSON |

- BILD: `tanz`, `paar`, `offizielle`, `einteilung`, `qualifizierte`, `ausgeschiedene`, `ergebnis`, `wertung`, `siegerehrung`, `pause`, `infotext`, `uhr`.
- FELD: `runde`, `tanz`, `gruppe`, `paar`, `offizieller`, `platz`, `seite`.
- Lässt sich etwas nicht senden, antwortet das Programm mit 409 und dem Grund, auch wenn die Ausgabe nicht gestartet ist.
- Erreichbar nur vom eigenen Rechner und nur mit dem Schlüssel. Der Schlüssel bleibt gleich, die Tasten müssen also nur einmal belegt werden. Die Sperren im nächsten Abschnitt gelten auch hier.
- Die Tasten zeigen den Zustand nicht an; dafür bräuchte es ein eigenes Stream-Deck-Plugin.

## Schutz vor vorzeitiger Veröffentlichung

- **Qualifizierte/Ausgeschiedene** nur, wenn die nächste Runde angelegt ist. Der vorgeschlagene oder gewählte Schnitt allein genügt nicht.
- **Ergebnis/Wertung/Siegerehrung** nur, wenn die letzte Runde eine Endrunde ist und vollständig und fehlerfrei ausgewertet ist. Vorher bleibt auch die Platzliste im Steuerfenster leer, damit sie nichts verrät.
- **Fernsteuerung:** Ergebnis, Wertung und Siegerehrung sendet sie nur, wenn der Haken „Stream Deck darf Ergebnis senden“ gesetzt ist; sonst landen sie nur in der Vorschau. „Auf Sendung“ im Steuerfenster braucht den Haken nicht. Er gilt bis zum Schließen des Steuerfensters und erlischt, wenn die Auswertung zurückgenommen oder ein gesendetes Ergebnis korrigiert wird.
- Ändert eine Korrektur ein Ergebnis, eine Qualifikation oder die Einteilung auf Sendung oder gehört eine Startnummer plötzlich zu einem anderen Paar, wird die Einblendung weggenommen und kommt nicht von selbst zurück. Der Bediener prüft und sendet neu.
- Nichts geht von selbst auf Sendung, auch nicht, wenn eine gesperrte Einblendung in der Vorschau liegt und die Sperre fällt.
- In allen anderen Fällen bleibt die Einblendung leer; das Steuerfenster nennt den Grund.

## Prüfen ohne Fenster

```
tanzturnier --video-beispiele ORDNER
```

Schreibt jede Einblendung der Demo als PNG (1920×1080), dazu ein Bild des Steuerfensters, dazu je Bewegung einen Bogen mit 12 Bildern (`bewegung-*.png`), prüft Bewegungen, Flaggen, Trennung von Vorschau und Sendung, Fernsteuerung und die Sperrfälle (unvollständige Endrunde, Kreuzrunde ohne Entscheidung, Qualifizierte der Endrunde, Turnier ohne Runden). Exit-Code 0 = alles in Ordnung.

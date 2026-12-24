# Videoausgabe (Einblendungen für Livestream und Saalbild)

Stand 2026-12-24. Eingebaut im Turnierbüro, kein eigenes Programm.
Code: `src/app/videoausgabe.h`, `videoszene.cpp` (Texte), `videozeichnen.cpp` (Bild), `videofenster.cpp` (Fenster), `videogpu.cpp` (Anzeige über die Grafikkarte), `videofernsteuerung.cpp` (Stream Deck), `flaggen.cpp`.

## Bedienung

- Menü **Turnier → Videoausgabe …** öffnet das Steuerfenster (nicht modal, auch am Arbeitsplatz „nur Ansicht“, weil es nichts ändert). Es lässt sich maximieren; Vorschau und Sendebild wachsen mit.
- Links: Turnier (Vorgabe: das laufende), Runde, Tanz, Gruppe, Paar, Offizieller, Platz, Seite, zwei Zeilen Infotext.
  Tanz, Paar, Offizieller und Platz haben Zurück-/Vor-Knöpfe (◀ ▶).
  Bei „Platz“ steht der Sieger am Ende: Vorgabe ist der letzte Platz der Endrunde, ▶ geht zum nächstbesseren.
- Filter: Vor dem Turnier lässt sich die Liste nach Tag und Fläche filtern (Vorgabe: alle). Die Filter stehen nur da, wenn es mehrere Tage oder Flächen gibt; zur Wahl stehen nur Flächen, auf denen am gewählten Tag getanzt wird.
  - Passt das gewählte Turnier nicht zum Filter, wechselt die Vorschau zum laufenden, sonst zum ersten passenden Turnier. Das Sendebild bleibt stehen.
  - Wird das gewählte Turnier verlegt, bleibt es gewählt; ein Filter, der nicht mehr passt, springt auf „alle“ zurück.
- Darunter ein Knopf je Einblendung: Tanz, Paar, Offizielle, Einteilung, Qualifizierte, Ausgeschiedene, Ergebnis, Wertung, Siegerehrung, Pause, Infotext, Uhr, Zeitplan, Als Nächstes.
  - Der Knopf legt die Einblendung nur in die Vorschau; nochmals drücken leert sie. Auch Blättern und Infotext ändern nur die Vorschau.
- Rechts zwei Bilder: links die Vorschau, rechts mit rotem Rahmen das Sendebild.
  - „Auf Sendung“ (Strg+Eingabe, Mac ⌘+Eingabe) übernimmt die Vorschau in die Ausgabe.
  - „Ausblenden“ (Strg+Umschalt+Eingabe, Mac ⇧⌘+Eingabe) lässt nur den Hintergrund stehen.
  - Darunter in Rot, warum sich eine Einblendung nicht senden lässt oder von der Sendung genommen wurde.
- Hintergrund, Uhr und Animationen wirken sofort auf beide Bilder: Key-Farbe (Farbdialog, Vorgabe Magenta), Schwarz oder ein Bild (füllt die Fläche). Die Wahl wird gespeichert.
  „Uhr immer zeigen“ setzt eine kleine Uhr oben rechts zu Bauchbinden und Tafeln.
- „Pause, weiter“: Haken setzen, Uhrzeit einstellen (Vorschlag: in zehn Minuten) und bei Bedarf auswählen oder schreiben, was danach kommt. Auf der Tafel steht dann „Weiter um 15:30 Uhr“ und „mit …“. Ist die Zeit vorbei, weist das Steuerfenster darauf hin; die Tafel bleibt, wie sie ist.
- „Bauchbinden von selbst ausblenden nach“: 2 bis 60 Sekunden, ab Werk aus. Gilt für Tanz, Paar, Offizielle und Infotext; Siegerehrung, Listen und Tafeln bleiben stehen. Die Restzeit steht über dem Sendebild, neues Senden beginnt die Zeit von vorn.
- „Ergebnis freigegeben“: je Turnier, erst zur Siegerehrung ankreuzen (siehe Schutz vor vorzeitiger Veröffentlichung).
- Läuft im Turnier schon eine andere Runde als die gewählte, steht daneben ein Knopf dorthin („Zur Endrunde“), beim Turnier „Zum laufenden“. Laufen mehrere, gilt das erste, das zum Filter passt. Umgeschaltet wird nicht von selbst, weil man die Qualifizierten der alten Runde oft noch zeigt. Bei Tanz, Paar und Einteilung weist das Steuerfenster zusätzlich darauf hin.
- Das Mausrad verstellt keine Auswahl- und Zahlenfelder, es rollt nur die Spalte.
- Eine neue Einblendung beginnt auf Seite 1; bei anderer Runde beginnen auch Tanz und Gruppe von vorn.
- Ausgabe: „Fenster“ (1920×1080, auf kleineren Bildschirmen kleiner; die tatsächliche Größe steht über dem Sendebild) oder „Vollbild auf Bildschirm n“ (Vorgabe: zweiter Bildschirm, falls vorhanden), dann „Ausgabe starten“.
  Die Ausgabe beginnt immer leer. Vorher Geprobtes geht nicht mit hinaus. Ohne Ausgabe heißt das rechte Bild „Ausgabe aus, Probe: …“ und hat einen grauen Rahmen; Rot heißt, dass Zuschauer es sehen.
  Esc im Ausgabefenster beendet die Ausgabe; Esc im Steuerfenster tut nichts (schließt nicht versehentlich beides).

## Inhalt

- **Tanz:** Turnier, Runde, „Tanz 1 von 5“, Zahl der Paare.
- **Einteilung, Qualifizierte:** bis 8 Startnummern mit Namen, Flagge und Verein, darüber nur die Nummern. Bei Qualifizierten zusätzlich „6 von 9 weiter“.
- **Herkunft als Text:** Bundesland (DTV) oder Ländercode (WDSF) beim Verein.
- **Wertung:** Endrunde mit Platz je Tanz (LW, TG …) und Summe; gewonnene Tänze in Gold. Die Kopfzeile erklärt die Zählweise: niedrigste Summe gewinnt, bei gleicher Summe entscheidet die Skatingregel oder die Stichrunde. Gezeigt wird die gewählte Endrunde, sonst die letzte. Paare ohne Platz (disqualifiziert) stehen mit grauem Feld und „ohne Platz“ statt Zahlen am Ende. Bei absoluter Wertung (AJS) gibt es sie nicht. Einen Zwischenstand nach einzelnen Tänzen zeigt sie nicht.
- **Plätze:** Feld in Gold, Silber und Bronze, ab Platz 4 Blau. In der Siegerehrung steht der Turniername; der Sieger bekommt „Sieger“ und eine größere Bauchbinde, auch bei geteiltem ersten Platz.
- **Zeitplan, Als Nächstes:** „Zeitplan“ zeigt den laufenden und die nächsten Blöcke der Fläche des gewählten Turniers, seitenweise; „Als Nächstes“ den nächsten Block mit voraussichtlicher Zeit. Beide nur aus dem veröffentlichten Zeitplan (docs/zeitplan.md), die Zeiten rücken auch auf Sendung jede Minute nach.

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

## Zeichnen mit Prozessor oder Grafikkarte

Im Steuerfenster unter „Darstellung“: „Zeichnen mit: Prozessor / Grafikkarte“. Vorgabe ist Prozessor. Die Wahl wird gespeichert (`video/zeichnenMit`), gilt nur für das Ausgabefenster und wirkt sofort, auch während einer Einblendung oder mitten in ihrer Bewegung. Das Ausgabefenster bleibt dabei dasselbe, eine Fensteraufnahme in OBS muss also nicht neu gewählt werden.

- **Was sich ändert:** Das Bild selbst zeichnet auf beiden Wegen der Prozessor, Bildpunkt für Bildpunkt gleich. „Grafikkarte“ zeigt es über Metal (Mac), Direct3D 11 (Windows) oder OpenGL (Linux) und richtet sich nach dem Bildwechsel des Bildschirms statt nach einem festen Zeitgeber von 16 ms. Das hilft gegen ungleichmäßige Bewegungen und zerrissene Bilder, besonders bei einer Ausgabe mit 50 Hz. Rechenzeit spart es nicht. Warum so: ADR-24 in `docs/architektur/arc42.md`.
- **Rückfall:** Startet die Grafikkarte nicht, kann der Treiber nur auf dem Prozessor rechnen oder geht die Verbindung verloren, übernimmt der Prozessor dasselbe Bild und das Steuerfenster nennt den Grund. Auch bei stehendem Bild fällt ein Ausfall nach etwa einer Sekunde auf, ein hängender Treiber nach zwei bis drei Sekunden. Die Auswahl springt auf Prozessor und bleibt dort, bis sie wieder von Hand gestellt wird.
- **Prüfen am eigenen Rechner:** `tanzturnier --video-messen` öffnet etwa eine halbe Minute lang Ausgabefenster, prüft Umschalten und Rückfall und misst beide Wege in 1920×1080 und 3840×2160.

Messung 2026-12-24, Linux-Cloud mit vier Kernen **ohne Grafikkarte** (OpenGL rechnet dort auf dem Prozessor, llvmpipe), 60 Hz, Folge aus Ergebnis, Wertung, Sieger und Ausblenden:

| Weg, Größe | Zeichnen im Mittel | höchstens | ausgelassene Bilder | längste Lücke |
|---|---|---|---|---|
| Prozessor 1920×1080 | 2,9 ms | 6,1 ms | 0 % | 20 ms |
| Grafikkarte 1920×1080 | 2,6 ms | 5,9 ms | 0 % | 18 ms |
| Prozessor 3840×2160 | 21,1 ms | 47,2 ms | 39 % | 53 ms |
| Grafikkarte 3840×2160 | 23,3 ms | 62,0 ms | 68 % (Software-Treiber) | 100 ms |

In 1920×1080 reichen beide Wege. In 3840×2160 ist das Zeichnen der großen Schrift der Engpass, auf beiden Wegen gleich; Bewegungen dauern gleich lang, laufen aber mit weniger Bildern. Für die Zeile „Grafikkarte“ ist der Wert von echter Hardware maßgeblich, er steht noch aus.

Noch auf echter Hardware zu prüfen:

1. Mac und Windows: `--video-messen` laufen lassen, kein „FEHLER“, bei Grafikkarte in 1920×1080 höchstens vereinzelt ausgelassene Bilder.
2. Mac: Key-Farbe mit der Digitalen Farbmesser-App (Anzeige „Native Werte“) auf beiden Wegen vergleichen, auch auf einem Bildschirm mit P3-Farbraum. Sie muss gleich sein.
3. Ausgabe mit 50 Hz am HDMI/SDI-Wandler: Bauchbinde und Ergebnis ein- und ausblenden, auf Ruckeln und zerrissene Bilder achten, beide Wege.
4. Vollbild auf dem zweiten Bildschirm, während der Sendung hin- und herschalten: kein schwarzes Aufblitzen, Mauszeiger bleibt weg, Esc beendet die Ausgabe.
5. Windows: OBS-Fensteraufnahme mit der Aufnahmemethode „Windows 10 (1903 und neuer)“; mit „BitBlt“ kann das Bild der Grafikkarte schwarz sein.
6. Windows: während der Sendung den Grafiktreiber mit Strg+Umschalt+Win+B neu starten. Entweder läuft das Bild weiter oder der Prozessor übernimmt mit Meldung.
7. Alter Windows-Laptop: Grafikkarte wählen; geht sie nicht, muss die Meldung kommen und das Bild stehen bleiben.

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

- BILD: `tanz`, `paar`, `offizielle`, `einteilung`, `qualifizierte`, `ausgeschiedene`, `ergebnis`, `wertung`, `siegerehrung`, `pause`, `infotext`, `uhr`, `zeitplan`, `naechstes`.
- FELD: `runde`, `tanz`, `gruppe`, `paar`, `offizieller`, `platz`, `seite`.
- Lässt sich etwas nicht senden, antwortet das Programm mit 409 und dem Grund, auch wenn die Ausgabe nicht gestartet ist.
- Erreichbar nur vom eigenen Rechner und nur mit dem Schlüssel. Der Schlüssel bleibt gleich, die Tasten müssen also nur einmal belegt werden. Die Sperren im nächsten Abschnitt gelten auch hier.
- Die Tasten zeigen den Zustand nicht an; dafür bräuchte es ein eigenes Stream-Deck-Plugin.

## Schutz vor vorzeitiger Veröffentlichung

- **Qualifizierte/Ausgeschiedene** nur, wenn die nächste Runde angelegt ist. Der vorgeschlagene oder gewählte Schnitt allein genügt nicht. Fehlen in der nächsten Runde die Besten, ist es vermutlich eine Hoffnungsrunde; dann bleibt beides gesperrt, bis die Runde danach steht, auch auf dem Saalmonitor. Nach der Hoffnungsrunde zeigt „Qualifizierte“ auch die direkt Weitergekommenen.
- **Ergebnis/Wertung/Siegerehrung** nur, wenn die letzte Runde eine Endrunde ist und vollständig und fehlerfrei ausgewertet ist. Eine angesetzte Stichrunde um Platz 1 muss ebenfalls ausgewertet sein; ist sie nur möglich, weist das Steuerfenster darauf hin. Vorher bleibt auch die Platzliste im Steuerfenster leer, damit sie nichts verrät.
- **Freigabe:** Ergebnis, Wertung und Siegerehrung brauchen je Turnier eine Freigabe. Fehlt der Haken „Ergebnis freigegeben“, fragt „Auf Sendung“ bei laufender Ausgabe einmal nach; „Jetzt zeigen“ setzt ihn. Das Stream Deck sendet ohne Freigabe nicht, die Einblendung landet nur in der Vorschau. Die Freigabe gilt bis zum Schließen des Steuerfensters und nur für genau diesen Stand: Jede Korrektur an Plätzen oder Endrundenwertungen hebt sie auf, auch wenn gerade etwas anderes oder nichts auf Sendung ist.
- Ändert eine Korrektur ein Ergebnis, eine Qualifikation oder die Einteilung auf Sendung oder gehört eine Startnummer plötzlich zu einem anderen Paar, wird die Einblendung weggenommen und kommt nicht von selbst zurück. Der Bediener prüft und sendet neu.
- Nichts geht von selbst auf Sendung, auch nicht, wenn eine gesperrte Einblendung in der Vorschau liegt und die Sperre fällt.
- In allen anderen Fällen bleibt die Einblendung leer; das Steuerfenster nennt den Grund.

## Prüfen ohne Fenster

```
tanzturnier --video-beispiele ORDNER
```

Schreibt jede Einblendung der Demo als PNG (1920×1080), dazu ein Bild des Steuerfensters, dazu je Bewegung einen Bogen mit 12 Bildern (`bewegung-*.png`), prüft Bewegungen, Flaggen, Trennung von Vorschau und Sendung, Fernsteuerung und die Sperrfälle (unvollständige Endrunde, Kreuzrunde ohne Entscheidung, Qualifizierte der Endrunde, Turnier ohne Runden). Exit-Code 0 = alles in Ordnung.

Die Kantenproben laufen zusätzlich über die Grafikkarte, jeder Bildpunkt muss dem Bild des Prozessors gleichen. Ist kein Treiber da, steht im Bericht „Kantenprobe Grafikkarte übersprungen“; ein Software-Treiber (Linux: Mesa) genügt. Umschalten und Rückfall prüft der Schalter nur mit `QT_QPA_PLATFORM=offscreen`, sonst ginge ein Ausgabefenster auf; dafür gibt es `--video-messen`. OpenGL braucht unter Linux auch offscreen einen X-Server:

```
xvfb-run -s "-screen 0 3840x2160x24" env QT_QPA_PLATFORM=offscreen tanzturnier --video-beispiele ORDNER
xvfb-run -s "-screen 0 3840x2160x24" env TANZTURNIER_VIDEO_GPU=software tanzturnier --video-messen
```

`TANZTURNIER_VIDEO_GPU=software` lässt Software-Treiber zu, `=aus` tut so, als gäbe es keine Grafikkarte.

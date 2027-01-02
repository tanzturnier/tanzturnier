# Videoausgabe (Einblendungen für Livestream und Saalbild)

Stand 2026-12-29. Eingebaut im Turnierbüro, kein eigenes Programm.
Code: `src/app/videoausgabe.h`, `videoszene.h` mit `videoszene*.cpp` (Auswahl und Texte, eigene Bibliothek ohne Fenster), `videozeichnen.cpp` (Bild, Bewegungsablauf, Testbild), `videofenster.cpp` (Fenster) mit seinen Regeln in `videoauswahl.cpp`, `videofreigaben.cpp`, `videosendung.cpp` und `videovorlagenwahl.cpp`, `videogpu.cpp` (Anzeige über die Grafikkarte), `videosignal.cpp` (Bildgeber, Key und Fill auf Bildschirmen), `videondi.cpp`, `videoomt.cpp`, `videodecklink.cpp` (SDI), `videosignalzeile.cpp` (Bedienung der Signalwege), `videobrowser.cpp` und `web/quelle.html` (Browserquelle), `videoautomatik.cpp` (Betrieb ohne Bediener), `videofernsteuerung.cpp` (Stream Deck) mit `web/bedienen.html` (Bedienseite), `flaggen.cpp`.

## Bedienung

- **Videoausgabe** in der linken Leiste, direkt unter „Zeitplan“, oder das Menü **Turnier → Videoausgabe …** öffnet das Steuerfenster (nicht modal, auch am Arbeitsplatz „nur Ansicht“, weil es nichts ändert). Es lässt sich maximieren; Vorschau und Sendebild wachsen mit.
- Links: Turnier (Vorgabe: das laufende), Runde, Tanz, Gruppe, Paar, Offizieller, Platz, Seite, zwei Zeilen Infotext.
  Tanz, Paar, Offizieller und Platz haben Zurück-/Vor-Knöpfe (◀ ▶).
  Bei „Platz“ steht der Sieger am Ende: Vorgabe ist der letzte Platz der Endrunde, ▶ geht zum nächstbesseren.
- Filter: Vor dem Turnier lässt sich die Liste nach Tag und Fläche filtern (Vorgabe: alle). Die Filter stehen nur da, wenn es mehrere Tage oder Flächen gibt; zur Wahl stehen nur Flächen, auf denen am gewählten Tag getanzt wird.
  - Passt das gewählte Turnier nicht zum Filter, wechselt die Vorschau zum laufenden, sonst zum ersten passenden Turnier. Das Sendebild bleibt stehen.
  - Wird das gewählte Turnier verlegt, bleibt es gewählt; ein Filter, der nicht mehr passt, springt auf „alle“ zurück.
- Darunter ein Knopf je Einblendung. Der Knopf oder seine Taste blendet sie ein, nochmals drücken blendet sie aus. Ein anderer Knopf löst die laufende ab.
  - Die Knöpfe stehen in vier Gruppen: **Vorstellung** (Eröffnung, Wertungsgericht, Offizielle), **Runde** (Tanz, Paar, Einteilung, Zwischenstand, Qualifizierte, Ausgeschiedene), **Finale und Siegerehrung** (Wertung, Ergebnis nach Tanz, Kiss and Cry, Ergebnis, Siegerehrung, Podest) und **Rahmen** (Pause, Zeitplan, Als Nächstes, Infotext, Uhr). „Tastenkürzel …“, die Bedienseite im Browser und die Adressliste für das Stream Deck haben dieselbe Reihenfolge; sie steht in `videoknopfgruppen()` (`videotasten.cpp`).
  - Was mit der jetzigen Auswahl nichts zu zeigen hätte, ist grau; der Grund steht in der Sprechblase, bei der Taste unter den Hinweisen. „Infotext“ ist grau, solange beide Zeilen leer sind. Was gerade zu sehen ist, lässt sich immer wegnehmen.
  - ◀ ▶ und die Pfeile an „Gruppe“ und „Seite“ schalten die laufende Einblendung gleich weiter, wenn das Feld in ihr vorkommt, zum Beispiel den nächsten Wertungsrichter bei „Offizielle“. Bei gesperrten Ergebnissen fragt das Programm vorher. Ist nichts oder etwas anderes zu sehen, ändert sich nur die Auswahl.
  - Eine Auswahl in der Liste und Schreiben ändern nie, was zu sehen ist. „Auswahl übernehmen“ (Strg+Eingabe, Mac ⌘+Eingabe) oder derselbe Knopf zeigt die neue Auswahl. „Auswahl übernehmen“ ist nur bedienbar, wenn sich etwas unterscheidet.
- **Tasten der Einblendungen** (stehen auf den Knöpfen, ⇧ ist Umschalt; auf Englisch andere, passend zu den Namen):

  | Vorstellung, Runde | Taste | Finale und Siegerehrung, Rahmen | Taste |
  |---|---|---|---|
  | Eröffnung | ⇧E | Wertung | W |
  | Wertungsgericht | ⇧W | Ergebnis nach Tanz | ⇧T |
  | Offizielle | O | Kiss and Cry | K |
  | Tanz | T | Ergebnis | E |
  | Paar | P | Siegerehrung | S |
  | Einteilung (Gruppen) | G | Podest | D |
  | Zwischenstand | Z | Pause | ⇧P |
  | Qualifizierte | Q | Zeitplan | ⇧Z |
  | Ausgeschiedene | A | Als Nächstes | N |
  | | | Infotext | I |
  | | | Uhr | U |

  - „Tastenkürzel …“ über den Knöpfen ändert sie, auch auf F-Tasten oder Kombinationen mit Strg; ein leeres Feld heißt keine Taste. Doppelte und vom Programm gebrauchte Tasten (Ziffern, Pfeile, Eingabe, Esc, Alt+…) nimmt der Dialog nicht an. Die Belegung gilt je Rechner (`video/tasten`), „Vorgabe“ stellt die mitgelieferte wieder her.
  - In Textfeldern schreiben die Buchstaben Text; Eingabe verlässt das Infotextfeld, danach gelten die Tasten wieder.
- **Vorschau-Modus** (Haken über den Knöpfen, ab Werk aus, wird gespeichert): Knöpfe und Tasten legen die Einblendung erst in die Vorschau, nochmals drücken leert sie. Links steht dann die Vorschau, rechts das Sendebild, und „Auf Sendung“ (Strg+Eingabe, Mac ⌘+Eingabe) übernimmt sie in die Ausgabe. Wo diese Seite von der Vorschau spricht, gilt das ohne Vorschau-Modus für die Auswahl.
- Rechts das Sendebild, bei laufender Ausgabe mit rotem Rahmen.
  - „Ausblenden“ (Strg+Umschalt+Eingabe, Mac ⇧⌘+Eingabe) lässt nur den Hintergrund stehen.
  - Darunter die Hinweise. Rot: Auf der Sendung fehlt etwas oder etwas wurde nicht gesendet, auch abgelehnte Tasten des Stream Decks. Gelb: gut zu wissen. „Gelesen“ räumt Erledigtes weg.
- Weitere Tasten: Strg+Pfeil links/rechts blättert, was zur Einblendung gehört (Paar, Tanz, Platz, Gruppe oder Seite); steht sie auf Sendung, wechselt sie gleich mit, wie bei ◀ ▶. Startnummer tippen und Eingabe sendet das Paar. Im Vorschau-Modus ändert beides nur die Vorschau. Nach jeder Auswahl in einer Liste liegt der Tastenfokus auf dem Bild, Tasten verstellen die Listen dann nicht mehr.
- Hintergrund, Uhr und Animationen wirken sofort auf beide Bilder: Key-Farbe (Farbdialog, Vorgabe Magenta), Schwarz oder ein Bild (füllt die Fläche). Die Wahl wird gespeichert. Die Sprechblasen an Auswahl, Farbknopf und beiden Bildern erklären die Key-Farbe: Das Videoprogramm macht sie durchsichtig, die Zuschauer sehen dort das Kamerabild.
  „Uhr immer zeigen“ setzt eine kleine Uhr oben rechts zu Bauchbinden und Tafeln.
- „Pause, weiter“: Haken setzen, Uhrzeit einstellen (Vorschlag: in zehn Minuten) und bei Bedarf auswählen oder schreiben, was danach kommt. Auf der Tafel steht dann „Weiter um 15:30 Uhr“ und „mit …“. Ist die Zeit erreicht, steht dort von selbst „Gleich geht es weiter“, und das Steuerfenster weist darauf hin.
- „Bauchbinden von selbst ausblenden nach“: 2 bis 60 Sekunden, ab Werk aus. Gilt für Tanz, Paar, Offizielle, Infotext und Kiss and Cry; Siegerehrung, Listen und Tafeln bleiben stehen. Deckt Kiss and Cry seine Felder von selbst auf, zählt die Zeit ab dem letzten Feld, sonst ab jedem „Auf Sendung“. Die Restzeit steht über dem Sendebild, neues Senden beginnt die Zeit von vorn.
- „Seiten von selbst weiterblättern“ (Reiter „Darstellung“): ab Werk für das Wertungsgericht, alle 8 Sekunden; auf Wunsch für alle Listen oder nie, 3 bis 60 Sekunden je Seite. Nach der letzten Seite kommt wieder die erste, bis etwas anderes gesendet oder ausgeblendet wird. Die Vorschau blättert nur mit, wenn sie dasselbe zeigt.
- „Ergebnis“: Freigabe je Turnier (siehe Schutz vor vorzeitiger Veröffentlichung).
- Läuft im Turnier schon eine andere Runde als die gewählte, steht daneben ein Knopf dorthin („Zur Endrunde“), beim Turnier „Zum laufenden“. Laufen mehrere, gilt das erste, das zum Filter passt. Umgeschaltet wird nicht von selbst, weil man die Qualifizierten der alten Runde oft noch zeigt. Bei Tanz, Paar und Einteilung weist das Steuerfenster zusätzlich darauf hin.
- Das Mausrad verstellt keine Auswahl- und Zahlenfelder, es rollt nur die Spalte.
- Eine neue Einblendung beginnt auf Seite 1; bei anderer Runde beginnen auch Tanz und Gruppe von vorn.
- Reiter „Bildschirm“: Fenster in 1920×1080 oder 3840×2160 (auf kleineren Bildschirmen kleiner; die tatsächliche Größe steht über dem Sendebild) oder Vollbild auf einem Bildschirm, dann „Ausgabe starten“. Die Liste nennt echte Bildpunkte und Hz.
  Die Ausgabe beginnt immer leer. Vorher Geprobtes geht nicht mit hinaus. Ohne Ausgabe heißt das rechte Bild „Ausgabe aus, Probe: …“ und hat einen grauen Rahmen; Rot heißt, dass Zuschauer es sehen.
  Steht etwas auf Sendung, fragt das Programm vor dem Beenden nach, egal ob über Esc, X, den Knopf, das Steuerfenster oder das Programmende. Esc im Steuerfenster tut nichts.
  Verschwindet der Ausgabebildschirm (Kabel, Wandler), verschwindet auch die Ausgabe, statt über die Bedienung zu springen. Kommt er zurück, geht es dort mit demselben Bild weiter.
  Solange eine Ausgabe läuft, bleiben Rechner und Bildschirme wach. Benachrichtigungen des Systems stellt man selbst ab („Nicht stören“).
- Reiter „Darstellung“: Hintergrund, eigene Balkenfarben und Akzentfarbe, Logo der Veranstaltung (steht auf weißer Platte). Neue Farben und ein neues Logo erscheinen auf Sendung erst mit dem nächsten Bild, in der Vorschau sofort. Sicherheitsränder in der Vorschau: 3,5 % und 5 %.

## Inhalt

- **Tanz:** Turnier, Runde, „Tanz 1 von 5“, Zahl der Paare.
- **Einteilung:** oben Tanz und Gruppe („Tango, Gruppe 1 / 7“), darunter die Startnummern der Gruppe auf Kacheln, unten kleiner, wer als Nächstes tanzt („Danach: Tango, Gruppe 2 / 7“); ab 97 Nummern auf mehreren Seiten. Neben der nächsten Gruppe stehen höchstens 48 je Seite; hat sie selbst mehr als 48, entfällt sie, damit die Ziffern groß bleiben; nach der letzten Gruppe steht dort die erste des nächsten Tanzes, nach dem letzten Tanz nichts. In der Endrunde geht das auch ohne Auslosung, dann mit allen Paaren. „Einteilung mit Namen“ (Reiter „Darstellung“) zeigt statt der Nummern die Paare mit Namen, bis 24 je Gruppe, ohne die nächste Gruppe. In den Sätzen von DTV und WDSF sehen Startnummern aus wie in TopTurnier Video: reine Schrift mit dunklem Umriss (lesbar auch über hellem Parkett) zu sechst je Reihe, im Kopf Turnier, „Standard / Vorrunde“, Ort und Land, und dahinter kein Hintergrundbild, auch nicht bei „Bild zeigen“. Passen drei Reihen nicht, stehen mehr Nummern in einer Reihe, erst danach wird die Schrift kleiner. Battles, Startfolgen und Jack & Jill stehen immer mit Namen da. Im Finale mit Solotänzen zeigt „Einteilung“ zum gewählten Solotanz die geloste Startfolge.
- **Qualifizierte:** bis 24 Paare mit Namen, Flagge und Verein auf gleichmäßig gefüllten Seiten zu höchstens 8 Zeilen, darüber nur die Nummern, höchstens 96 je Seite und gleichmäßig verteilt (140 als 70 + 70). Bei Qualifizierten zusätzlich „6 von 9 weiter“, bei „Tanz“ das Ziel der Runde.
- **Paar:** über dem Balken Turnier und Runde. **Ausgeschiedene:** mit erreichtem Platz.
- **Formation:** „Paar“ nennt den Auftritt in der gelosten Folge („Formation 3 von 8“), ◀ ▶ blättert in dieser Folge. Sind in den Stammdaten „Musikthema“ und „Trainer/in“ eingetragen, stehen sie dort neben dem Bundesland oder der Nation; reicht der Platz nicht (auch neben einem Logo), entfallen ganze Teile: zuerst der Trainer, dann die Musik, dann der Verein. Neben einem Logo steht nur die Musik, der Trainer nur, wenn keine Musik eingetragen ist. „Tanz“ zeigt statt eines Tanzes die Runde, „Einteilung“ die Startfolge. Ergebnis und Wertung zählen über Großes und Kleines Finale durch. „Wertung“ zeigt die offen gezeigten Plätze der Wertungsrichter, die unteren zuerst; das Kleine Finale zeigt sie, sobald es selbst gewertet ist. „Kiss and Cry“ deckt dieselben Plätze je Formation Feld für Feld auf, sobald alle Wertungsrichter für sie gewertet haben; den Platz am Schluss gibt es erst nach dem ganzen Finale. Lange Teamnamen stehen in zwei Zeilen und notfalls ohne „e. V.“ oder mit dem „Kurznamen“ aus den Starterangaben (`namenskuerzung.md`); das Logo neben einem Namen ist höchstens 300 Bildpunkte breit. „Tanz“ nennt in der Vorrunde „Mehrheit der Kreuze: Großes Finale“, im Kleinen Finale „um die Plätze 6 bis 8“. Der Verein steht nur daneben, wenn der Teamname ihn nicht schon nennt.
- **Formation mit absoluter Wertung (WDSF):** „Kiss and Cry“ deckt nach dem Auftritt TQ, MM, TS und CP auf, dann Gesamt und Platz. „Zwischenstand“ zeigt nach jedem Auftritt, wer führt („Stand nach 3 von 6 Formationen“); wer eben getanzt hat, ist hervorgehoben, Medaillenfarben gibt es erst am Ende. Nach dem letzten Auftritt erscheint dort die Wertung und braucht deren Freigabe. „Paar“ und „Kiss and Cry“ nennen die bisherige Führung. „Wertung“ nennt je Formation die vier Kategorien und die Summe. Punkte gibt es nur im Finale (WDSF CR E.8.6.3), davor nur, wer weiter ist.
- **Eröffnung:** Titel, Turnier, Ort, Datum, Logo. **Wertungsgericht:** alle Wertungsrichter der Runde mit ihrem Buchstaben. **Offizielle:** Name, Aufgabe, Verein und Land, bei Wertungsrichtern ohne den Buchstaben. Die Aufgabe ist die Rolle im Turnier; steht im Feld „Funktion“ etwas Eigenes („MC“, „Moderation“), geht das vor. **Podest:** die ersten drei nebeneinander, auch bei geteilten Plätzen.
- **Zwischenstand:** in der Endrunde nach jedem vollständig gewerteten Tanz Platz je Tanz und Summe, gerechnet wie am Ende. Medaillenfarben gibt es erst am Ende: Bei absoluter Wertung ist nur der erste Platz golden. Nach dem letzten Tanz verweist er auf die Wertung.
- **Kiss and Cry** (Endrunden mit absoluter Wertung, AJS): die Punkte eines Paars nach seinem Tanz, Feld für Feld: TQ, MM, PS, CP, die Gesamtpunkte, zuletzt der Platz. Gesamtpunkte und Platz gelten nur für diesen Tanz, frühere Tänze zählen nicht mit; den Stand über alle Tänze zeigt „Zwischenstand“. Paar und Tanz wählen, dann deckt jedes „Auf Sendung“ das nächste Feld auf; mit „von selbst aufdecken“ (Reiter „Darstellung“) laufen die Felder im eingestellten Abstand. Der Platz zählt nur Paare, die bis zu diesem Tanz fertig gewertet sind („1 von 3“); Gold gibt es für den ersten Platz, Silber und Bronze nur, wenn die Endrunde aus einem einzigen Tanz besteht. Er bleibt stehen, wenn das nächste Paar dazukommt. Die Wertungen einzelner Wertungsrichter zeigt das Programm nie. Geht bei Einzel- und Solotänzen, auch für Teams. **AJS 24:** je Komponente das Mittel der Wertungsrichter, dann der Platz in diesem Tanz nach Skating; keine Summe.
- **Ergebnis nach Tanz** (Endrunden): die Plätze aller Paare in einem Tanz, sobald er und die Tänze davor vollständig gewertet sind; den Tanz unter „Tanz“ wählen, auch nachträglich. Im Skatingsystem mit Verein, geteilte Plätze als „1.–2.“, disqualifizierte Paare ohne Platz am Ende. Die Wertungen einzelner Wertungsrichter stehen nicht darin, bei geschlossener Wertung dürfen sie nicht gezeigt werden. Hat die Endrunde nur einen Tanz, verweist es auf die Wertung. Den Stand über alle bisherigen Tänze zeigt „Zwischenstand“. Bei absoluter Wertung (AJS): alle Paare mit Platz und Punkten in diesem Tanz, ohne die Kategorien, sobald der Tanz für alle gewertet ist. AJS 24: nur der Tanzplatz. Hat die Endrunde mehrere Tänze, ist immer nur der erste Platz golden, denn es sind die Plätze eines einzelnen Tanzes.
- Bei mehr als fünf gewerteten Tänzen stehen auch die Zwischenstände auf zwei Seiten, jeweils mit der Summe aller („Gesamt aus 9 Tänzen“).
- Endrunden der Übrigen heißen „Kleines Finale“.
- **Herkunft als Text:** Bundesland (DTV) oder Ländercode (WDSF) beim Verein.
- **Wertung:** Endrunde mit Platz je Tanz und Summe; gewonnene Tänze in Gold. Die Kopfzeile erklärt die Zählweise: niedrigste Summe gewinnt, bei gleicher Summe entscheidet die Skatingregel oder die Stichrunde. Gezeigt wird die gewählte Endrunde, sonst die letzte. Paare ohne Platz (disqualifiziert) stehen mit grauem Feld und „ohne Platz“ statt Zahlen am Ende. Bei mehr als fünf Tänzen stehen die Tänze auf zwei Seiten, jeweils mit Namen und der Summe aller („Summe aus 10 Tänzen“). Bei AJS 3.0 stehen Punkte statt Plätzen, die höchste Summe gewinnt; bei AJS 24 Plätze wie im Skatingsystem. Einen Zwischenstand nach einzelnen Tänzen zeigt sie nicht.
- **Ergebnis:** Seite 1 zeigt die ganze Endrunde, die übrigen Paare folgen ab Seite 2.
- **Tanz stehen lassen** (Reiter „Darstellung“): kleine Tafel oben links mit Tanz, Runde und „Tanz 2 von 5“. Sie bleibt über „Ausblenden“ hinweg stehen, folgt jeder gesendeten Einblendung „Tanz“ und klappt weg, solange eine große Tafel steht. Läuft inzwischen eine andere Runde oder ein anderes Turnier auf der Fläche, warnt das Steuerfenster rot. Der Titel über dem Sendebild nennt sie („Auf Sendung: Paar + Tafel Tango“).
- **Plätze:** Feld in Gold, Silber und Bronze, ab Platz 4 Blau. In der Siegerehrung steht der Turniername; der Sieger bekommt „Sieger“ und eine größere Bauchbinde, auch bei geteiltem ersten Platz.
- **Zeitplan, Als Nächstes:** „Zeitplan“ zeigt den laufenden und die nächsten Blöcke der Fläche des gewählten Turniers, seitenweise; „Als Nächstes“ den nächsten Block mit voraussichtlicher Zeit. Beide nur aus dem veröffentlichten Zeitplan (docs/zeitplan.md), die Zeiten rücken auch auf Sendung jede Minute nach.

## Animationen

Einblendungen kommen und gehen bewegt, im Sendebild und in der Ausgabe. Die Vorschau (Vorschau-Modus) zeigt gleich das fertige Bild. Abschalten: Haken „Animationen“ im Steuerfenster.

| Einblendung | Bewegung | Dauer |
|---|---|---|
| Bauchbinde | goldenes Feld wischt auf, Balken klappt nach rechts, Text schiebt sich hoch | 0,55 s |
| Paar zu Paar, Tanz zu Tanz | Balken bleibt, nur der Text wechselt | 0,28 s |
| Sieger | wie Bauchbinde, danach läuft ein Lichtstreif einmal über den Balken | 1,4 s |
| Ergebnis, Wertung, Ausgeschiedene | Kopf, dann Zeile für Zeile; beim Blättern bleibt die Tafel stehen, überzählige Zeilen klappen weg, zusätzliche rollen in einem Stück auf | bis 1 s |
| Nummern | Kachel für Kachel | 0,9 s |
| Kiss and Cry | nur das neue Feld klappt auf | 0,6 s |
| Tanz stehen lassen, kleine Uhr | klappen auf und zu, beim Tanzwechsel schiebt sich nur der Text | 0,3 s |
| Pause | klappt aus der Mitte auf | 0,4 s |
| Ausblenden | klappt zusammen | 0,25 s |

- Es bewegen sich nur deckende Flächen. Überblendungen und Schatten gäben Farbsäume in der Key-Farbe.
- Kommt eine neue Einblendung, während sich ein Bild aufbaut, folgt sie danach. „Ausblenden“ wirkt dann sofort. Steht das Bild schon fast oder läuft nur noch der Lichtstreif, wird normal ausgeblendet oder gewechselt.

## Ausgabeweg

Jeder Weg startet für sich, auch mehrere zugleich; alle zeigen dasselbe Sendebild.

| Weg | Transparenz | Takt | wofür |
|---|---|---|---|
| SDI über DeckLink oder UltraStudio | Key und Fill auf zwei Ausgängen, wenn das Gerät es kann; sonst Key-Farbe | gibt das Gerät vor, folgt dem Haustakt | Bildmischer im Ü-Wagen, Fernsehproduktion |
| NDI | Alphakanal im Signal | fester Bildtakt | vMix, OBS, TriCaster, Mischer mit NDI |
| OMT | Alphakanal im Signal | fester Bildtakt | vMix, OBS mit Erweiterung; freies Protokoll |
| Browserquelle | Alphakanal in der Seite | fester Bildtakt, der Mischer zeigt ihn in seinem | OBS, vMix, ohne weitere Software |
| Key und Fill auf zwei Bildschirmausgängen | zwei HDMI-Signale | nicht bildgenau zueinander | Behelf, wenn es kein SDI gibt |
| Bildschirm oder Fenster | Key-Farbe | Bildschirm | HDMI-Wandler, Saalmonitor, Fensteraufnahme in OBS |

- **Formate** für SDI, NDI und OMT: 1080p25, p29,97, p50, p59,94, p60, 1080i50, 1080i59,94 und 2160p25 bis p60. Das Format muss zur Produktion passen. Bei 1080i stammen die beiden Halbbilder aus verschiedenen Zeitpunkten, die Bewegung ist also so flüssig wie bei 50p.
- **Bildtakt:** Ein eigener Programmfaden rechnet jedes Bild auf seinen Zeitpunkt. Was im Turnierbüro geschieht, hält die Bewegung nicht an. Der Stand neben dem Weg zählt ausgefallene Bilder.
- **Alpha:** Im Auslieferungszustand ist jeder Bildpunkt ganz deckend oder ganz durchsichtig (schwarz). Es ist deshalb gleich, ob der Mischer auf vormultipliziertes („shaped“, „linear“) oder einfaches Alpha steht, und es gibt keine Farbsäume. Eine eigene Vorlage kann halbdurchsichtige Teile enthalten (Abschnitt „Vorlagen“). Dann gilt: NDI trägt unvormultipliziertes Alpha, wie NDI es für BGRA festlegt, und OMT ebenso; bei SDI und bei Key und Fill auf zwei Bildschirmen ist das Fill vormultipliziert, der Mischer muss auf vormultipliziertes Alpha stehen.
- **Testbild:** Farbbalken, Graukeil, Pegel (0/8 und 255/247), Key-Feld, Sicherheitsränder und ein Laufbalken auf alle laufenden Wege. Damit den Mischer einstellen: Im Key-Feld muss das Kamerabild stehen, der Laufbalken darf nicht springen. Es endet mit „Ausblenden“ oder dem nächsten „Auf Sendung“. Steht etwas auf Sendung oder meldet der Mischer Rotlicht, fragt das Programm vorher nach.
- **Farbraum und Pegel:** SDR nach Rec. 709, auch in 2160p. Das Programm übergibt 8 Bit RGB mit Alpha, das SDI-Gerät wandelt in Videopegel. HDR (HLG, PQ) und Rec. 2020 gibt es nicht; in einer HDR-Produktion wandelt der Mischer.
- **Gleichmaß:** Weicht der Takt mehr als 4 ms vom Soll ab, steht „Takt schwankt um … ms“ im Stand.

### SDI mit DeckLink oder UltraStudio

1. Treiber „Desktop Video“ von Blackmagic Design installieren, Gerät anstecken.
2. Reiter „SDI, NDI, OMT, OBS/vMix“, „Neu suchen“, Gerät und Format wählen.
3. „Key und Fill getrennt“: Fill liegt auf dem ersten, Key auf dem zweiten SDI-Ausgang. Ob das Gerät das kann, fragt das Programm beim Gerät ab. Manche können es nur in SD; dann kommt beim Starten eine Meldung.
4. Geräte ohne getrennten Key (etwa solche mit nur einem SDI-Ausgang) senden das Bild mit Hintergrund: Magenta als Key-Farbe oder Schwarz.
5. Liegt am Referenzeingang ein Haustakt, zeigt der Stand „Haustakt gekoppelt“.

Vor der Sendung mit der Technik klären:

- Verbindung für 2160p50/60: ein Kabel 12G oder vier Kabel 3G (Square Division oder 2SI). Das stellt man in „Desktop Video Setup“ ein.
- 3G-SDI: Level A oder Level B, ebenfalls in „Desktop Video Setup“. Bleibt der Mischer bei 1080p50 schwarz, ist das der erste Verdacht.
- Geräteprofil: Bei Karten mit umschaltbaren Anschlüssen müssen Key und Fill zum selben Ausgangspaar gehören.
- Haustakt anschließen und die Phase am Mischer prüfen. Key und Fill kommen aus demselben Gerät und liegen bildgenau zueinander.

Wird ein UltraStudio im Betrieb abgezogen, meldet das Steuerfenster die Unterbrechung und sendet weiter, sobald es wieder da ist. Reine Aufnahmegeräte (Recorder) erscheinen nicht. Zwischen Tastendruck und Bild liegen rund vier Bilder Vorlauf, bei 50p also etwa 80 ms.

### NDI

Die NDI-Laufzeit liegt nicht bei; sie kommt mit den kostenlosen „NDI Tools“ (https://ndi.video/tools). Das Signal erscheint unter dem eingestellten Namen im Netz. Für 2160p50 Gigabit-Ethernet mit genügend Reserve einplanen, kein WLAN. Meldet der Mischer sein Rotlicht zurück, steht im Stand „vom Bildmischer gesendet“. NDI ist eine eingetragene Marke der Vizrt NDI AB.

### OMT

Open Media Transport ist ein freies Protokoll (MIT-Lizenz) für denselben Zweck wie NDI: Bild mit Alphakanal über das Netz, ohne Zutun gefunden, mit Rotlicht zurück. vMix empfängt es, für OBS gibt es die Erweiterung `omtplugin`.

Alles Nötige liegt den Paketen bei (`libomt` und `libvmx`). Name und Format wählen, „Starten“, dann erscheint das Signal im Netz.

- **Ports:** TCP ab 6400 (bis 6600) am Turnierrechner, dazu UDP 5353 für das Auffinden. Die Firewall muss beides zulassen.
- **IPv6:** `libomt` startet nur, wenn IPv6 im Betriebssystem eingeschaltet ist. Das Netz selbst darf reines IPv4 sein.
- **Linux:** braucht den Dienst `avahi-daemon`. `.deb` und `.rpm` empfehlen ihn, die meisten Desktops haben ihn ohnehin; beim AppImage muss er im System sein. Das Programm prüft ihn vor dem Start, weil `libomt` ohne ihn das ganze Programm beenden würde.
- **Stand:** „Empfänger verbunden“ ohne Anzahl, weil ein Empfänger für Bild und Ton je eine Verbindung aufbaut. „Ruft aber kein Bild ab“ heißt: Die Gegenstelle ist da, zeigt das Signal aber nicht an.
- **Selbst gebautes Programm:** Dort fehlen die Bibliotheken, die Zeile „OMT (Netzwerk)“ nennt dann den Ordner für beide. `paket/omt/bauen.sh` (macOS, Linux) und `paket\omt\bauen.ps1` (Windows) bauen sie. Unter Linux finden sie sich nur neben dem Programm oder nach `sudo ldconfig` in `/usr/local/lib`.
- **Alte Prozessoren:** OMT läuft auch ohne AVX2, komprimiert dann aber langsamer.
- **Rechenlast:** `libomt` komprimiert auf dem Prozessor. Gemessen auf einem Rechner mit vier Kernen, der nebenbei baute: 4 ms je Bild in 1080p, 14 ms in 2160p. Bei 2160p50 bleiben von 20 ms also nur wenige zum Zeichnen; vorher auf dem eigenen Rechner prüfen, ob Bilder ausfallen. Solange niemand zusieht, gibt das Programm kein Bild weiter und die Last entfällt.

### Browserquelle für OBS und vMix

Das Sendebild als HTML5-Seite mit Transparenz. OBS und vMix legen sie als Ebene über das Kamerabild, ohne Key-Farbe und ohne NDI.

1. Reiter „SDI, NDI, OMT, OBS/vMix“, Zeile „Browserquelle“. Läuft OBS oder vMix auf einem anderen Rechner, „auch aus dem Netz“ wählen. Dann „Starten“.
2. „Adresse kopieren“.
3. In OBS eine Quelle „Browser“ anlegen, in vMix einen Eingang „Web Browser“. Adresse einfügen, Breite und Höhe wie das Bildformat (1920 × 1080 oder 3840 × 2160).

- Die Adresse bleibt gleich, auch nach einem Neustart. Ändert sich im Netz die IP-Adresse des Rechners, muss sie neu eingetragen werden.
- Die Browserquelle muss laufen, wenn OBS oder vMix die Seite zum ersten Mal lädt. Sonst dort die Quelle einmal neu laden. War die Seite einmal da, verbindet sie sich nach einer Unterbrechung von selbst neu.
- Geht die Verbindung verloren, wird die Ebene nach drei Sekunden leer. Eine alte Einblendung bleibt also nicht über der Kamera stehen.
- Die Adresse erlaubt nur das Ansehen und zeigt nur, was auf Sendung ist, nie die Vorschau. Die Übertragung ist nicht verschlüsselt.
- Übertragen wird nur, was sich ändert. Ein stehendes Bild braucht fast nichts, ein Übergang großer Tafeln kurz bis zu etwa 1 MB je Bild. Im Netz deshalb Gigabit-Kabel, kein WLAN.
- OBS meldet, ob die Quelle gerade im Programm steht; im Stand steht dann „vom Bildmischer gesendet“.
- Ports: 8794 für die Seite, 8795 für die Bilder. Beide muss die Firewall durchlassen.

### Zweiter Rechner als Reserve

Im Mehrplatzbetrieb kann ein zweiter Rechner dieselbe Veranstaltung öffnen und seine eigene Videoausgabe senden. Der Mischer bekommt beide Signale und schaltet bei einem Ausfall um. Auf Sendung gibt an beiden Rechnern der jeweilige Bediener; die Steuerfenster sind nicht gekoppelt.

### Key-Farbe und Schärfe

- Kanten liegen in jeder Ausgabegröße auf ganzen Bildpunkten und mischen sich nicht mit der Key-Farbe. Gezeichnet wird immer in der Auflösung der Ausgabe, in 4K also mit echter 4K-Schärfe; nichts wird hochgerechnet.
- **Schrift:** Inter liegt dem Programm bei (`src/app/assets/schrift`), Einblendungen sehen also auf jedem System gleich aus. Ziffern sind gleich breit.
- **Key-Farbe:** Vorgabe ist seit 2026-12-24 Magenta (255, 0, 255). Ein grüner Key stanzt auch das Grün aus Flaggen (Italien, Sachsen …). Eine früher gespeicherte grüne Farbe bleibt erhalten, das Steuerfenster weist dann darauf hin. OBS oder Bildmischer müssen auf dieselbe Farbe stehen.

## Bildschirmausgabe: Bewegung normal oder im Takt des Bildschirms

Im Steuerfenster unter „Bildschirm“: „Bewegung: normal / im Takt des Bildschirms“. Vorgabe ist normal; das ist hier der Weg „Prozessor“, der andere der Weg „Grafikkarte“. NDI, OMT und SDI haben ihren eigenen Takt, sie betrifft es nicht. Die Wahl wird gespeichert (`video/zeichnenMit`), gilt nur für das Ausgabefenster und wirkt sofort, auch während einer Einblendung oder mitten in ihrer Bewegung. Das Ausgabefenster bleibt dabei dasselbe, eine Fensteraufnahme in OBS muss also nicht neu gewählt werden.

- **Was sich ändert:** Das Bild selbst zeichnet auf beiden Wegen der Prozessor, Bildpunkt für Bildpunkt gleich. „Grafikkarte“ zeigt es über Metal (Mac), Direct3D 11 (Windows) oder OpenGL (Linux) und richtet sich nach dem Bildwechsel des Bildschirms statt nach einem festen Zeitgeber von 16 ms. Das hilft gegen ungleichmäßige Bewegungen und zerrissene Bilder, besonders bei einer Ausgabe mit 50 Hz. Rechenzeit spart es nicht. Warum so: ADR-24 in `docs/architektur/arc42.md`.
- **Rückfall:** Startet die Grafikkarte nicht, kann der Treiber nur auf dem Prozessor rechnen oder geht die Verbindung verloren, übernimmt der Prozessor dasselbe Bild und das Steuerfenster nennt den Grund. Auch bei stehendem Bild fällt ein Ausfall nach etwa einer Sekunde auf, ein hängender Treiber nach zwei bis drei Sekunden. Die Auswahl springt auf „normal“ und bleibt dort, bis sie wieder von Hand gestellt wird.
- **Prüfen am eigenen Rechner:** `tanzturnier --video-messen` öffnet etwa eine halbe Minute lang Ausgabefenster, prüft Umschalten und Rückfall und misst beide Wege in 1920×1080 und 3840×2160.

Messung 2026-12-24, Linux-Cloud mit vier Kernen **ohne Grafikkarte** (OpenGL rechnet dort auf dem Prozessor, llvmpipe), 60 Hz, Folge aus Ergebnis, Wertung, Sieger und Ausblenden:

| Weg, Größe | Zeichnen im Mittel | höchstens | ausgelassene Bilder | längste Lücke |
|---|---|---|---|---|
| Prozessor 1920×1080 | 2,9 ms | 6,1 ms | 0 % | 20 ms |
| Grafikkarte 1920×1080 | 2,6 ms | 5,9 ms | 0 % | 18 ms |
| Prozessor 3840×2160 | 21,1 ms | 47,2 ms | 39 % | 53 ms |
| Grafikkarte 3840×2160 | 23,3 ms | 62,0 ms | 68 % (Software-Treiber) | 100 ms |

Diese Messung stammt aus der Zeit vor dem Textspeicher. Seither zeichnet das Programm Schrift einmal und setzt sie danach nur noch ein; der Bildgeber brauchte auf demselben Rechner in 2160p50 im Mittel 4 ms und höchstens 13 ms je Bild bei 20 ms Zeit, ein Bild von 180 fiel beim Start aus (`--video-signale takt`, 2026-12-24).

Noch auf echter Hardware zu prüfen:

1. Mac und Windows: `--video-messen` laufen lassen, kein „FEHLER“, bei Grafikkarte in 1920×1080 höchstens vereinzelt ausgelassene Bilder.
2. Mac: Key-Farbe mit der Digitalen Farbmesser-App (Anzeige „Native Werte“) auf beiden Wegen vergleichen, auch auf einem Bildschirm mit P3-Farbraum. Sie muss gleich sein.
3. Ausgabe mit 50 Hz am HDMI/SDI-Wandler: Bauchbinde und Ergebnis ein- und ausblenden, auf Ruckeln und zerrissene Bilder achten, beide Wege.
4. Vollbild auf dem zweiten Bildschirm, während der Sendung hin- und herschalten: kein schwarzes Aufblitzen, Mauszeiger bleibt weg, Esc beendet die Ausgabe.
5. Windows: OBS-Fensteraufnahme mit der Aufnahmemethode „Windows 10 (1903 und neuer)“; mit „BitBlt“ kann das Bild der Grafikkarte schwarz sein.
6. Windows: während der Sendung den Grafiktreiber mit Strg+Umschalt+Win+B neu starten. Entweder läuft das Bild weiter oder der Prozessor übernimmt mit Meldung.
7. SDI: Testbild in 1080i50, 1080p50 und 2160p50 über DeckLink und UltraStudio; Key am zweiten Ausgang, Pegel am Messgerät, Haustakt an- und abstecken, UltraStudio im Betrieb abziehen. Bisher nur gegen eine nachgebaute Treiberbibliothek geprüft (`tests/attrappe_decklink.cpp`).
8. NDI: im Mischer mit Alpha, 2160p50 über das Produktionsnetz. Geprüft ist bisher 1080p50 auf einem Rechner gegen die echte Laufzeit.
9. Alter Windows-Laptop: Grafikkarte wählen; geht sie nicht, muss die Meldung kommen und das Bild stehen bleiben.
10. Vorlage mit halbdurchsichtiger Fläche und mit Schrift ohne Fläche darunter: über NDI in vMix oder OBS und über SDI mit Key und Fill am Bildmischer ansehen. Die Kanten dürfen weder hell noch dunkel gesäumt sein; bei SDI steht der Mischer dafür auf vormultipliziertem Alpha. Geprüft ist bisher nur das Bild im Programm, kein Mischer.
11. OMT: Windows und macOS aus dem fertigen Paket, in vMix und OBS mit Alpha, Rotlicht, 1080p50 und 2160p50 über das Netz. Geprüft ist bisher nur Linux, dort 1080p50 gegen die echte Bibliothek auf einem Rechner (für einen Rechner ohne IPv6 angepasst).
12. Browserquelle in OBS und vMix, auf demselben Rechner und über das Netz: Transparenz, Gleichmaß in 1080p50 und 2160p50, Rotlicht aus OBS. Geprüft ist bisher Chromium auf demselben Rechner in 1080p50, dort Bildpunkt für Bildpunkt gleich.

## Vorlagen

Das Aussehen der Einblendungen lässt sich je Veranstaltung ändern. Welche Einblendungen es gibt und was in ihnen steht, bleibt Sache des Programms; eine Vorlage bestimmt Farben, Schrift, Logo, Lage, Größe, Deckkraft, eigene Grafiken und die Bewegung. Das Aussehen ohne Vorlage heißt Auslieferungszustand. Dazu bringt das Programm die Grafiksätze der Verbände mit (nächster Abschnitt). Beides lässt sich nicht verändern, von einem Satz aber eine eigene Kopie anlegen.

Im Reiter „Darstellung“ steht die Zeile „Vorlage“. Die Auswahl gilt für die Veranstaltung und wird mit ihr gespeichert, im Mehrplatzbetrieb also an jedem Platz. „Datei laden …“ nimmt eine Vorlage aus einer Datei (`*.tzvideo`) dazu und wählt sie; gibt es den Namen schon, bekommt sie eine Zahl dahinter. „Vorlagen bearbeiten …“ öffnet den Editor. Ist eine Vorlage gewählt, bestimmt sie Farben und Logo; die Knöpfe dafür im Steuerfenster sind dann gesperrt. Eine neu gewählte oder geänderte Vorlage geht erst mit dem nächsten „Auf Sendung“ hinaus, was gerade gesendet wird, bleibt, wie es ist.

Der Editor ist ein eigenes Fenster neben dem Steuerfenster; gesendet und ausgeblendet wird währenddessen wie sonst. Er zeigt links die Vorlagen, die Einblendungen und die Elemente der gewählten Einblendung, in der Mitte die Einblendung mit Beispieldaten und rechts die Eigenschaften. Über dem Bild steht immer, was gerade geht, mit dem nächsten Schritt als Knopf. „Neu“ fragt nach einem Namen und legt eine Vorlage an, die aussieht wie der Auslieferungszustand, mit den Farben aus dem Steuerfenster. Der Reiter „Stil“ ändert Farben, Schrift (auch aus einer Schriftdatei) und Logo für alle Einblendungen der Vorlage auf einmal.

Eine Einblendung wird im Bild angeklickt und gezogen; damit bekommt sie ihr eigenes Layout. Die mitgelieferte Einblendung bleibt dabei ein Ganzes (der Baustein), das sich verschieben und in der Größe ändern lässt. „Hinzufügen“ bringt Texte (auch gleich mit farbigem Hintergrund), Flächen, Bilder, Flagge und Logo an einen freien Platz. „In einzelne Teile zerlegen“ macht aus dem Ganzen einzelne Flächen und Texte mit Platzhaltern wie `{Name}` oder `{Startnummer}`. Lage, Größe und eigene Ergänzungen bleiben, der Balken einer Bauchbinde richtet sich weiter nach dem längeren Text, das Logo folgt ihm. Beim Zerlegen verrutscht nichts; nur die Siegerehrung zeigt den ersten Platz danach so groß wie die anderen, weil die Teile für alle Plätze gelten. Wird ein Text größer, rückt die Zeile darunter weiter und der Balken wächst mit. Bei Wertung, Zwischenstand und Ergebnis nach Tanz stehen die Zahlen dann in gleich breiten Spalten unter ihren Köpfen. Die Teile bilden eine Gruppe: Der erste Klick wählt alle, ein zweiter nur das angeklickte Teil. Name und Vereinszeile gibt es in zwei Fassungen, mit und ohne Flagge; Änderungen gelten für beide. Ein Bild behält an den Ecken gezogen sein Seitenverhältnis, an den Seiten ändert sich nur der Rahmen. Mehrere Elemente wählt man mit Umschalt oder Strg, mit einem aufgezogenen Rahmen oder mit Strg+A, „Gruppieren“ hält sie zusammen. Einblendungen mit eigenem Layout tragen in der Liste einen Punkt. „Zurück zum Auslieferungszustand“ im Reiter „Einblendung“ entfernt das Layout wieder.

Elemente lassen sich in der Zeichenfläche anklicken, ziehen und an den Griffen in der Größe ändern. Sie rasten auf 4 Rasterpunkte, an den Sicherheitsrand und an die Bildmitte; mit Alt bewegen sie sich frei, die Pfeiltasten schieben um 1, mit Umschalt um 10 Punkte. Entf entfernt das gewählte Element. Alle Maße gelten im Raster 1920×1080. Ein Doppelklick auf einen Text führt ins Textfeld. „Angabe aus dem Turnier einsetzen“ darunter listet die Platzhalter und zeigt zu jedem, was er in der Beispieleinblendung gerade enthält; steht im Feld nur ein anderer Platzhalter, tritt der neue an seine Stelle. „Lange Namen“ füllt die Beispieldaten mit sehr langen Namen. Passt ein Text nicht, wird die Schrift bis zur eingestellten kleinsten Größe kleiner, danach nimmt das Programm die kürzere Fassung des Namens und kürzt zuletzt mit „…“; der Editor meldet das unter der Zeichenfläche. „Duplizieren“ (Strg+D) legt das gewählte Element noch einmal an, „Kopieren“ und „Einfügen“ (Strg+C, Strg+V) tragen es in eine andere Einblendung oder eine andere Vorlage, ein Bild und eine eingebettete Schrift reisen dabei mit. Unter „Weitere Einstellungen“ stehen seltener gebrauchte Angaben. Für Flächen gibt es „Mindestbreite“: Mit einem Wert über 0 wird die Fläche so schmal, wie ihre Texte es zulassen, höchstens so breit wie gezeichnet. Für Texte mit Zahlenspalten gibt es „Spalten bis“, die größte Breite einer Spalte. „Aufbau einer anderen Einblendung hierher kopieren“ im Reiter „Einblendung“ ersetzt das Layout durch das einer anderen Einblendung derselben Vorlage. Unter der Zeichenfläche lassen sich die Beispieldaten ändern: lange Namen, eine gewählte Zahl von Zeilen, und mit „Tafel und Uhr“ die stehenden Teile am Rand dazu. Tafel und kleine Uhr stehen selbst am Ende der Liste der Einblendungen und bekommen dort ein eigenes Layout aus Elementen.

Im Reiter „Bewegung“ bekommt jedes Element seinen Auftritt: aufwischen, hereinschieben oder einblenden, mit Richtung, Beginn und Dauer. „In Stützpunkte umwandeln“ schreibt die Bewegung als Tabelle aus Zeitpunkt, Versatz, Deckkraft und sichtbarem Anteil aus, die sich Zeile für Zeile ändern und ergänzen lässt. „Abspielen“ zeigt Auftritt, Stand und Abgang, der Regler daneben jeden Zeitpunkt des Auftritts. Beim Abgang läuft der Auftritt in 250 ms rückwärts. Wird mitten in einem Auftritt aus eigenen Elementen die nächste Einblendung gesendet, wartet sie höchstens eine Sekunde; danach geht der Auftritt von dort aus ab, wo er steht, oder läuft beim nächsten Paar derselben Einblendung mit neuem Text zu Ende. Das gilt auch für Tafel und kleine Uhr aus eigenen Elementen; stehen nur sie auf Sendung und werden ganz weggenommen, gehen sie ohne Wartezeit ab. Die mitgelieferten Einblendungen bauen sich wie bisher fertig auf. Die Einstellung „Bewegung: keine“ im Steuerfenster gilt auch für Vorlagen.

Halbdurchsichtige Flächen, runde Ecken, Bilder mit weichem Rand, Schrift ohne Fläche darunter und das Einblenden brauchen den Alphakanal und gehen deshalb sauber nur über NDI, OMT, die Browserquelle oder SDI mit Key und Fill hinaus. Über eine Key-Farbe gäbe es Farbsäume. Der Editor weist unter der Zeichenfläche darauf hin. Das Steuerfenster meldet es gelb, solange eine solche Einblendung in der Vorschau liegt, und rot, wenn sie über eine Key-Farbe auf Sendung ist. Aufwischen und Hereinschieben deckender Flächen gehen über jeden Weg.

„Als Datei speichern …“ schreibt die gezeigte Vorlage samt Bildern und Schriften in eine Datei, die sich an einem anderen Rechner oder in einer anderen Veranstaltung laden lässt. Rückgängig (Strg+Z) gilt für alle Schritte im Editor und springt zu der Einblendung, an der geändert wurde. „Übernehmen und schließen“ legt die geänderten Vorlagen in der Veranstaltung ab und wählt die gezeigte; was inzwischen an einem anderen Platz dazugekommen ist, bleibt erhalten. „Abbrechen“ verwirft nach Rückfrage. Das Dateiformat beschreibt `docs/videovorlagen.md`.

### Grafiksätze von DTV und WDSF

In der Auswahl „Vorlage“ stehen nach dem Auslieferungszustand fünf Sätze mit den Grafiken der Verbände: DTV, WDSF World and European Championship, WDSF GrandSlam, WDSF Open und WDSF Professional Division. Sie liegen im Programm. Die Veranstaltung speichert nur, welcher gewählt ist, und bleibt deshalb klein, auch im Mehrplatzbetrieb.

Laufen auf einer Veranstaltung Turniere beider Verbände, bekommt ein Turnier in der Zeile „Nur dieses Turnier“ seinen eigenen Satz. Er gilt für alle Einblendungen, solange dieses Turnier oben gewählt ist; auf die übrigen Turniere wirkt er nicht. Der Knopf „Vorschlag“ daneben nennt den Satz, der zu Verband und Turnierform passt, und wählt ihn auf Klick. Von selbst stellt das Programm nichts um. Vorgeschlagen wird der DTV-Satz für alle Turniere außerhalb der WDSF, bei der WDSF nach der Turnierform: GrandSlam; Weltmeisterschaft, Kontinentalmeisterschaft, Subkontinentalmeisterschaft, World Cup und Continental Cup mit dem Satz für Welt- und Europameisterschaften; Professional Division, wenn „PD“ oder „Professional Division“ in Titel, Startgruppe oder Turnierform steht; sonst Open.

Die Grafiken decken nicht jede Einblendung ab, die das Programm kennt. Zeitplan, Pause, Eröffnung und Uhr, beim DTV auch Kiss and Cry, erscheinen in der gewohnten Form und in den Farben des Satzes, ebenso die Stufen des Podests unter dem Kopf des Satzes. Wertung und Zwischenstand zeigen im WDSF-Satz die Gesamtzahl, keine Spalten je Tanz, und stehen deshalb auch bei zehn Tänzen nur einmal da; der DTV-Satz zeigt beides. Seine Kopfzeile ist schmal: Wird die Erklärung der Zählweise dort zu klein, steht nur „Niedrigste Summe gewinnt“ oder gar keine da, Turnier und Seite bleiben. Im Zwischenstand nach dem Skatingsystem steht im Feld links die Startnummer, Plätze gibt es noch nicht. Das Feld am Ende der Zeile nennt das Länderkürzel; bei Landesverbänden und ohne Nation bleibt es leer, es gehört zur Grafik des Verbands. In Listen steht die Flagge direkt vor dem Namen. In allen Bauchbinden eines Satzes beginnen Name und zweite Zeile an derselben Stelle; Startnummer, Platz oder Uhrzeit stehen links davor. „Tanz“ steht in allen Sätzen oben links, mit derselben Tafel wie „Tanz stehen lassen“: Der Haken entscheidet nur noch, ob sie nach dem Ausblenden bleibt.

In den Listen liegt ein Hintergrundbild über dem ganzen Bild, wie in den Beispielen der WDSF; das Kamerabild ist dann nicht zu sehen. „Hintergrund der Vorlage“ im Reiter „Darstellung“ bietet dafür drei Möglichkeiten: „Bild zeigen“, „ohne Bild“ (dahinter steht das Kamerabild) und „Video statt Bild“. Bei Qualifizierten, Ausgeschiedenen und Ergebnis nach Tanz bleibt das Bild immer, das sind die offiziellen Blätter. Die Wahl gilt an diesem Rechner, auch für eigene Vorlagen, und auf Sendung mit dem nächsten Bild.

### Hintergrundvideo

„Video wählen …“ nimmt eine Videodatei. Hat die gewählte Vorlage kein vollflächiges Hintergrundbild, liegt das Video von selbst ganz hinten hinter Listen und Tafeln, nicht hinter Bauchbinden. Das Programm spielt sie ohne Ton in Endlosschleife ab, in Vorschau und Sendebild, auf dem Ausgabebildschirm und über NDI, OMT, SDI sowie Key und Fill. Das Video läuft durch, wenn die Einblendung wechselt.

- **Format:** Am besten MP4 mit H.264, 1920 × 1080, 25 oder 50 Bilder je Sekunde. 4K nicht nehmen: 3840 × 2160 ruckelte auf einem Rechner mit vier Kernen (rund 20 Bilder je Sekunde). Unter Linux und Windows gehen auch HEVC, VP9 und ProRes, AV1 nicht. Unter macOS geht, was der QuickTime Player abspielt. Ein anderes Seitenverhältnis füllt das Bild, was übersteht, fällt weg.
- **Schleife:** Damit der Übergang nicht auffällt, müssen erstes und letztes Bild zueinander passen.
- **Browserquelle:** Sie zeigt weiter das Bild der Vorlage. Sie überträgt nur Unterschiede zum vorigen Bild, und bei einem vollflächigen Video ist jedes Bild ganz neu (etwa 8 MB). Für OBS und vMix mit Video NDI oder OMT nehmen, oder „ohne Bild“ wählen und das Video im Mischer unter die Einblendungen legen. Auch die Bedienseite im Browser zeigt das Bild.
- **Störung:** Fehlt die Datei oder lässt sie sich nicht abspielen, steht das Bild der Vorlage, und das Steuerfenster meldet es rot.
- **Rechenlast:** Auf einem Rechner mit vier Kernen zeichnete der Bildgeber in 1080p50 mit einem Video in 1080p50 im Mittel 7 ms je Bild, ohne Ausfall (2026-12-29, Linux, ohne echte SDI- oder NDI-Technik). Entpacken und Umrechnen laufen auf dem Prozessor: Gemessen auf zwei Kernen kostete das Video rund 0,9 Kerne zusätzlich. **Nicht auf dem Turnierbüro-Laptop mit zwei Kernen** abspielen; dort „Bild zeigen“ oder „ohne Bild“ wählen, das Video macht besser der Streaming-Rechner oder der Mischer. Auf anderen schwachen Rechnern vorher proben.

Für die WDSF-Sätze sind die Beispielbilder in den Grafikpaketen der WDSF maßgebend (Vorgabe vom 2027-01-01). Was dort nicht steht, kommt nicht dazu: kein Streifen über „Paar“ und „Siegerehrung“, kein Platz in Worten, keine grauen Felder, in der Tafel oben links nur eine Zeile, im Kiss and Cry weder Tanz noch Verein. Der Kopf der Listen nennt oben die Veranstaltung und darunter Disziplin und Tanz („Latin / Cha Cha Cha“), ohne Tanz die Überschrift der Einblendung („Latin / Result“); Seite und Zählweise stehen nicht da. Einzige Ausnahme sind die Flaggen vor den Namen, ein Wunsch aus dem Turnierbetrieb. Für Siegerehrung, Offizielle, „Als Nächstes“, Podest und Startnummern gibt es kein Beispiel der WDSF; sie sind aus deren Balken gebaut.

Im DTV-Satz steht über „Paar“ und „Siegerehrung“ ein Streifen mit Turnier und Runde, beim Sieger „Sieger · Turnier“ in Gold. Seine Listen nennen rechts neben dem Namen den Platz in Worten, wo es ihn gibt („Platz 31–48“, „ohne Platz“); ohne Platz ist das Feld links grau.

Alle Sätze haben weiche Ränder und Schatten und brauchen den Alphakanal. Was angezeigt wird und wann es gesperrt ist, ändern sie nicht.

### Eigene PNG-Grafiken einlesen

„Grafiken aus Ordner …“ im Editor macht aus einem Ordner mit PNG- oder JPEG-Bildern eine neue Vorlage. Heißen die Dateien wie die eines mitgelieferten Satzes, bietet das Programm dessen Aufbau an und setzt die Bilder aus dem Ordner ein; so lässt sich eine geänderte Fassung eines Verbands übernehmen. Sonst ordnet eine Tabelle jedes Bild einer Einblendung zu, einen Listenbalken mit „Je Zeile“ allen Zeilen. Bilder im Format 16:9 kommen an ihre Stelle im Bild, durchsichtige Ränder schneidet das Programm ab. Texte und einzelne Teile werden danach im Editor zurechtgerückt.

## Flaggen

Bei Paar, Offiziellen, Siegerehrung und allen Listen mit Namen steht die Flagge vor dem Namen, ebenso bei Teams.

- **Sprache:** Einblendungen eines WDSF-Turniers sind englisch, auch wenn das Programm deutsch läuft; alle übrigen folgen der Oberfläche. Es zählt das gewählte Turnier, nicht der Grafiksatz, auch bei Eröffnung, Pause, Zeitplan und der Tafel oben links. Hinweise im Steuerfenster bleiben in der Sprache der Oberfläche. Selbst geschriebene Texte (Infotext, Pause) übersetzt das Programm nicht, im Turniertitel nur bekannte Begriffe.
- **WDSF-Turnier** (Turnierform oder Zulassung beginnt mit „WDSF“): Flagge der Nation aus dem Feld „Nation“ bei Startern, Wertungsrichtern und Offiziellen (WDSF-Code wie `GER`, ISO-Code wie `DE` oder `CHE`, Ländername deutsch oder englisch). Ist nur ein deutscher Landesverband erfasst, erscheint die deutsche.
- **DTV-Turnier:** Flagge des Bundeslands aus dem Feld „LTV“ (Schlüssel wie `TBW` oder Name wie „Bayern“). Gäste ohne Landesverband, aber mit ausländischer Nation zeigen ihre Landesflagge.
- Haben Offizielle oder Wertungsrichter weder Nation noch LTV, gelten die Angaben desselben Vereins an anderer Stelle der Veranstaltung (Ausrichter, Veranstalter, Starter, Wertungsrichter, Offizielle), sofern sie sich nicht widersprechen. Steht im Feld für Verein oder LTV nur ein Land („Italy“), gilt dieses, auch wenn als Nation nur „GER“ eingetragen ist: Das setzt die Übernahme aus der ESV ein, wenn dort keine Nation vermerkt ist.
- Fehlt die Angabe oder ist sie unbekannt, bleibt die Flagge weg. Unbekannte Angaben nennt das Steuerfenster, bei WDSF-Turnieren auch Offizielle ohne Nation.
- Bilder und Herkunft: `src/app/assets/flaggen/README.md`.

## Automatik ohne Bediener

Für Turniere, bei denen niemand die Einblendungen bedienen kann. Haken „Automatik ohne Bediener“ über den Knöpfen, dazu die Ausgabe wie sonst starten, zum Beispiel die Browserquelle. Code: `videoautomatik.cpp` (was gezeigt wird), `videoautomatiklauf.cpp` (wann).

| Stand des Turniers | zu sehen |
|---|---|
| Prüfung, Check-in | Turnier, „Gleich geht es los“ |
| erste Runde wird gewertet | einmal die Einteilung, danach etwa jede Minute Turnier und Runde für 8 Sekunden |
| nächste Runde angelegt | nach der Wartezeit einmal die Qualifizierten |
| Folgerunde wird gewertet | nach der Wartezeit einmal die Einteilung, ohne Auslosung die Qualifizierten; dazu etwa jede Minute Turnier und Runde |
| Qualifikation, Endrundenergebnis, Turnierende | nichts, bis die nächste Runde angelegt oder das Turnier abgeschlossen ist |
| abgeschlossen, seit höchstens 30 Minuten | nach der Wartezeit einmal das Ergebnis, höchstens vier Seiten, danach Seite 1 im Wechsel mit „Als Nächstes“. Läuft schon das nächste Turnier, kommt nur Seite 1 und nur einmal. Von einer Sichtung kommen immer alle Seiten |
| kein Turnier läuft | „Als Nächstes“, wenn der Zeitplan veröffentlicht ist |

- **Wartezeit:** „Entscheidungen nach“ 0 bis 15 Minuten, ab Werk 2, gezählt ab dem Augenblick, in dem die nächste Runde angelegt oder das Turnier abgeschlossen ist. Wird die Runde zurückgenommen, beginnt die Zeit neu. Der Moderator soll es vorher im Saal ansagen können.
- **Ergebnis:** Hier gilt „Turnier abschließen“ als Freigabe, wie bei HTML-Export und TV-Export. Eine fertig gewertete Endrunde genügt nicht. Die Freigabe im Steuerfenster braucht die Automatik nicht und ändert sie auch nicht.
- Sie zeigt nur Turniere im geführten Ablauf. Laufen mehrere Flächen, oben die Fläche wählen; sonst gilt das erste Turnier der Liste, in dem getanzt wird.
- **Von Hand geht immer vor:** Wer eine Einblendung sendet oder ausblendet, auch mit dem Stream Deck oder der Bedienseite, schaltet die Automatik aus. Der Haken setzt sie wieder in Gang. Sie ist nach jedem Öffnen des Steuerfensters aus.
- Ändert sich die Lage oder korrigiert jemand etwas, verschwindet das Bild. Nach zehn Sekunden Ruhe beginnt die Automatik mit den neuen Daten von vorn.
- Steht der Ablauf auf einer früheren Runde, weil dort etwas berichtigt wird, bleibt das Bild leer.
- Sind in der Runde schon Wertungen erfasst, entfällt die Einteilung: Beim nächsten Tanz können die Gruppen andere sein.
- **Erst nach der Siegerehrung abschließen.** Wer vorher „Turnier abschließen“ wählt, gibt das Ergebnis nach der Wartezeit für den Livestream frei.
- **Große Sichtung:** Läuft schon das nächste Turnier, zeigt die Automatik höchstens vier Ergebnisseiten am Stück. Dann ist das laufende Turnier dran, danach kommen die nächsten vier. Bei 130 Startern dauert das rund acht Minuten. Wird inzwischen ein weiteres Turnier abgeschlossen, kommt dessen Ergebnis zuerst und danach der Rest der Sichtung.
- Einteilungen mit mehr als vier Tafeln lässt sie weg, sonst wäre zu lange kein Tanzen zu sehen.
- Welcher Tanz gerade läuft, weiß das Programm nicht. Bei mehreren Tänzen steht deshalb nur die Runde da. Einzelne Paare, Offizielle und die Siegerehrung zeigt die Automatik nicht.

## Fernsteuerung mit dem Stream Deck

1. Im Steuerfenster im Reiter „Fernsteuerung“ „Einschalten“ ankreuzen. Sie läuft, solange das Steuerfenster offen ist.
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
| `laufend` | springt zur laufenden Runde des laufenden Turniers |
| `ausgabe/an`, `ausgabe/aus` | Bildschirmausgabe starten; alle Ausgaben beenden, ohne Rückfrage |
| `ausgabe/sdi`, `ausgabe/ndi`, `ausgabe/omt`, `ausgabe/browser`, `ausgabe/schirme` | diesen Signalweg mit den eingestellten Werten starten; beginnt leer |
| `ecke/an`, `ecke/aus` | stehende Tafel mit dem gewählten Tanz |
| `status` | Vorschau, Sendebild und stehende Tafel als JSON |

- BILD: `tanz`, `paar`, `offizielle`, `einteilung`, `qualifizierte`, `ausgeschiedene`, `ergebnis`, `wertung`, `siegerehrung`, `pause`, `infotext`, `uhr`, `eroeffnung`, `wertungsgericht`, `zwischenstand`, `podest`, `zeitplan`, `naechstes`, `kissandcry`, `tanzpunkte`.
- FELD: `runde`, `tanz`, `gruppe`, `paar`, `offizieller`, `platz`, `seite`.
- Lässt sich etwas nicht senden, antwortet das Programm mit 409 und dem Grund, auch wenn keine Ausgabe läuft. Der Grund erscheint auch im Steuerfenster. Tanz, Paar und Einteilung lehnt es ab, wenn eine andere Runde läuft als die gewählte; dafür gibt es `laufend`.
- Erreichbar nur vom eigenen Rechner und nur mit dem Schlüssel. „Auch aus dem Netz erreichbar“ öffnet sie für Steuerpulte an anderen Rechnern; die Übertragung ist unverschlüsselt, deshalb nur im eigenen Produktionsnetz einschalten. Der Schlüssel bleibt gleich, die Tasten müssen also nur einmal belegt werden. Die Sperren im nächsten Abschnitt gelten auch hier.
- Die Tasten zeigen den Zustand nicht an; dafür bräuchte es ein eigenes Stream-Deck-Plugin.

## Bedienseite im Browser

Für den Fall, dass der Rechner mit der Ausgabekarte bei der Regie steht und der Bediener am Protokollplatz sitzt. Die Seite läuft auf jedem Rechner oder Tablet mit aktuellem Browser im selben Netz.

1. Am Rechner mit der Videoausgabe das Steuerfenster öffnen, Reiter „Fernsteuerung“: „Einschalten“ und „Auch aus dem Netz erreichbar“ ankreuzen.
2. „Bedienseite …“ öffnen, die Adresse kopieren und am Protokollplatz im Browser aufrufen.
3. Ausgabe am Rechner oder auf der Seite unter „Ausgabe starten oder beenden“ starten.

- Die Seite zeigt Vorschau und Sendebild, dieselben Einblendungen in denselben Gruppen, dieselben Listen wie das Steuerfenster und dessen Hinweise. Die Bilder sind Standbilder, Bewegungen sieht man dort nicht.
- Tasten: Strg+Eingabe sendet, Strg+Umschalt+Eingabe blendet aus, Strg+Pfeil blättert, Startnummer tippen und Eingabe legt das Paar in die Vorschau. Kürzel je Einblendung gibt es auf der Seite nicht. Nicht verfügbare Einblendungen sind auch hier grau.
- Die Seite arbeitet immer mit Vorschau. Seite und Steuerfenster bedienen dieselbe Auswahl. Hat am Steuerfenster inzwischen jemand etwas anderes gewählt, sendet die Seite nicht und sagt es.
- Ergebnisse gibt ohne weitere Einstellung nur das Steuerfenster frei. Mit „Ergebnisse auch von der Bedienseite freigeben“ fragt die Seite vor dem Senden nach, wie „Auf Sendung“ im Steuerfenster. Die Zusage gilt nur für genau das gefragte Bild. Stream-Deck-Tasten können weiterhin nichts freigeben.
- Reißt die Verbindung ab, deckt eine rote Meldung die Seite zu. Die Sendung läuft unverändert weiter; Befehle werden nicht nachgeholt.
- Ein Stream Deck am Protokollplatz geht genauso: Mit „Auch aus dem Netz erreichbar“ nennen „Adressen für die Tasten …“ die Netzadresse des Rechners.
- Port 8790. Die Adresse enthält den Schlüssel der Fernsteuerung und wird unverschlüsselt übertragen, deshalb nur im eigenen Produktionsnetz einschalten.

## Schutz vor vorzeitiger Veröffentlichung

- **Qualifizierte/Ausgeschiedene** nur, wenn die nächste Runde angelegt ist. Der vorgeschlagene oder gewählte Schnitt allein genügt nicht. Fehlen in der nächsten Runde die Besten, ist es vermutlich eine Hoffnungsrunde; dann bleibt beides gesperrt, bis die Runde danach steht, auch auf dem Saalmonitor. Wurde die Hoffnungsrunde im Ablauf angelegt, stehen die direkt Qualifizierten fest: „Qualifizierte“ zeigt sie sofort, „Ausgeschiedene“ bleibt bis nach der Hoffnungsrunde gesperrt. Nach der Hoffnungsrunde zeigt „Qualifizierte“ auch die direkt Weitergekommenen.
- Ergeben die Wertungen nach einer Korrektur ein anderes Feld als das der angelegten nächsten Runde, bleiben **Qualifizierte, Ausgeschiedene und Ergebnis** gesperrt („Ergebnis wird geprüft“ mit dem Grund, nur für den Bediener).
- Wer vor der Runde zurückgezogen hat, zählt bei „Tanz“ und „Qualifizierte“ nicht mit.
- **Gemeinsam getanzte Turniere:** Die Runden-Einblendungen nennen alle Klassen, „Paar“ die eigene; bei „Ausgeschiedene“ steht „gemeinsam Platz …“. Ergebnis, Podest und Siegerehrung bleiben je Turnier.
- Bei Solotänzen blättert „Paar“ in der Startfolge des Tanzes.
- **Ergebnis/Wertung/Siegerehrung** nur, wenn die letzte Runde eine Endrunde ist und vollständig und fehlerfrei ausgewertet ist. Eine angesetzte Stichrunde um Platz 1 muss ebenfalls ausgewertet sein; ist sie nur möglich, weist das Steuerfenster darauf hin. Vorher bleibt auch die Platzliste im Steuerfenster leer, damit sie nichts verrät.
- **Freigabe in zwei Stufen:** Ohne Freigabe fragt das Programm vor dem Senden nach, solange eine Ausgabe läuft, auch bei Knopf und Taste ohne Vorschau-Modus, und das Stream Deck sendet nicht (Bedienseite: siehe dort). „Siegerehrung, Platz für Platz“ gibt nur die einzelnen Plätze frei; Ergebnis, Wertung und Podest bleiben gesperrt, bis Platz 1 gezeigt ist. „Alles frei“ gibt sofort alles frei. Die Freigabe gilt bis zum Schließen des Steuerfensters und nur für genau diesen Stand: Jede Korrektur an Plätzen, Tanzplätzen, Disqualifikation oder Stichrunde hebt sie auf, das steht dann rot im Steuerfenster, bis neu freigegeben ist. Während der Rückfrage wirkt „Ausblenden“ (Strg+Umschalt+Eingabe) weiter.
- **Zwischenstand:** eigene Freigabe je gewertetem Tanz. **Ergebnis nach Tanz:** ebenfalls eigene Freigabe je Tanz, sie gibt nur die Plätze dieses Tanzes frei. Bei absoluter Wertung ist es ohne Freigabe zu senden, nach dem letzten Tanz erst mit „Alles frei“, denn dann steht auch das Endergebnis fest.
- **Kleines Finale (Formation):** eigene Freigabe für seine Wertung und den Platz in „Kiss and Cry“; Ergebnis, Siegerehrung und das Große Finale bleiben gesperrt. Im Großen Finale braucht der Platz in „Kiss and Cry“ mindestens „Siegerehrung, Platz für Platz“, auch beim Aufdecken von selbst. Die offenen Wertungen brauchen keine Freigabe: erst senden, wenn sie im Saal zu sehen sind.
- **Kiss and Cry** mit absoluter Wertung braucht keine Freigabe: Es nennt nur, was dieses Paar erreicht hat, und das nur auf Knopfdruck. Ändern sich seine Punkte, verschwindet die Tafel.
- Eine Stichrunde wirkt nur, wenn genau ihre Paare noch den Platz teilen. Ändert eine Korrektur die Gleichstände, gilt sie als überholt und das Ergebnis bleibt gesperrt, bis sie entfernt oder neu angesetzt ist.
- Ändert eine Korrektur ein Ergebnis, eine Qualifikation oder die Einteilung auf Sendung oder gehört eine Startnummer plötzlich zu einem anderen Paar, wird die Einblendung weggenommen und kommt nicht von selbst zurück. Der Bediener prüft und sendet neu.
- Ohne Automatik geht nichts von selbst auf Sendung, auch nicht, wenn eine gesperrte Einblendung in der Vorschau liegt und die Sperre fällt.
- In allen anderen Fällen bleibt die Einblendung leer; das Steuerfenster nennt den Grund.

## Anforderungen als Behave-Szenarien

Die Anforderungen des Prüfers für Fernsehgrafik stehen als Szenarien in `tests/behave/features` und laufen unter Linux in ctest als `behave_video_*` mit, wenn Python mit behave, Pillow und numpy da ist. Sie steuern das echte Programm über `tanzturnier --video-pruefstand` (Befehle als JSON-Zeilen, eigene Einstellungen, keine Turnierdaten). Einrichten und Grenzen: `tests/behave/README.md`.

## Prüfen ohne Fenster

```
tanzturnier --video-beispiele ORDNER
```

Schreibt jede Einblendung der Demo als PNG (1920×1080), dazu ein Bild des Steuerfensters, dazu je Bewegung einen Bogen mit 12 Bildern (`bewegung-*.png`), prüft Bewegungen, Flaggen, Trennung von Vorschau und Sendung, Fernsteuerung und die Sperrfälle (unvollständige Endrunde, Kreuzrunde ohne Entscheidung, Qualifizierte der Endrunde, Turnier ohne Runden). Exit-Code 0 = alles in Ordnung.

`tanzturnier --video-vorlagen ORDNER` prüft nur die Vorlagen und ihren Editor und ist Teil von `--video-beispiele`: Eine Vorlage ohne eigenes Layout und der Baustein in voller Größe ändern keinen Bildpunkt, auch nicht mitten im Auftritt; die Layouts aus Elementen zeichnen jede Einblendung deckend, ihr Auftritt endet im Standbild und ihr Abgang leer; die mitgelieferten Sätze laden und zeichnen ohne Mängel, auch mit langen Namen; Datei und Text überstehen den Rundlauf, fremde, beschädigte und neuere Dateien werden abgewiesen; Tafel und kleine Uhr aus Elementen treten auf, wechseln den Text und gehen ab; beim Blättern mit anderer Zeilenzahl beginnt der Wechsel ohne Sprung und bleibt deckend; ein vier Sekunden langer Auftritt wird nach einer Sekunde unterbrochen und geht von seinem Stand aus ab; eine Tafel mit drei Sekunden langem Auftritt wird ebenso abgelöst und läuft stetig weiter, und ganz weggenommen geht sie sofort von ihrem Stand aus ab; eine kürzere Seite in einem abgelösten Auftritt läuft vor der nächsten zu Ende; eigene Elemente neben dem Lichtstreif zählen zum Aufbau; ein Text mit freier Bewegung behält im Abgang sein Feld; die Legende erscheint nie vor der letzten Zeile; die Zahlen der Wertung stehen in jeder Spalte unter ihrem Kopf, und eine lange Summe in ihrer breiteren Spalte verkleinert sie nicht; die Tafel folgt der Breite ihres Texts und ihre Schrift bleibt beim Tanzwechsel in der Fläche; Tafel und kleine Uhr gehen bei einem Vorlagenwechsel ab und treten neu auf; die Tafel lässt sich während eines langen Auftritts schalten, ohne dass er springt; wenige Zahlenspalten stehen rechts; der Editor wird über seine Funktionen bedient, einschließlich Ziehen, Stützpunkten und Rückgängig bis zum Anfang, Duplizieren, Kopieren in eine andere Einblendung und Layout übernehmen, und zusätzlich mit Mausereignissen in der Zeichenfläche: Element anklicken, ziehen, am Griff vergrößern, Auswahl aufheben. Dazu entstehen `vorlageneditor*.png` und je Einblendung `vorlage-elemente-*.png`. In ctest läuft das als `video_vorlagen`.

`tanzturnier --video-bedienen SOCKEL` öffnet das Steuerfenster mit Demodaten und nimmt Mausklicks und Tasten von außen entgegen. `werkzeuge/video-bedienen.py ORDNER start` startet es ohne Bildschirm, weitere Befehle klicken, ziehen, tippen und liefern jeweils ein Foto der Fenster. Damit arbeitet die Prüferrolle `pruefer-video-laie`, die den Vorlageneditor wie ein Ungeübter bedient.

`tanzturnier --video-signale` prüft den Bildgeber: sauberes Alpha in allen Bewegungen, fester Takt, Halbbilder, dazu NDI, OMT und die erste DeckLink-Karte, wenn vorhanden. Mit `TZ_HINTERGRUNDVIDEO=DATEI` spielt `video` diese Datei ab und misst mit; die CI prüft so die fertigen Pakete. `bild`, `takt`, `video`, `ndi`, `omt`, `browser` oder `sdi` dahinter prüft nur diesen Teil. In ctest laufen `video_signale_*` unter Linux gegen die nachgebaute Karte und eine nachgebaute OMT-Bibliothek (`tests/attrappe_omt.cpp`).

Die Kantenproben laufen zusätzlich über die Grafikkarte, jeder Bildpunkt muss dem Bild des Prozessors gleichen. Ist kein Treiber da, steht im Bericht „Kantenprobe Grafikkarte übersprungen“; ein Software-Treiber (Linux: Mesa) genügt. Umschalten und Rückfall prüft der Schalter nur mit `QT_QPA_PLATFORM=offscreen`, sonst ginge ein Ausgabefenster auf; dafür gibt es `--video-messen`. Auf dem Mac zeigt Metal nur in echten Fenstern; offscreen überspringt der Schalter dort den Teil mit der Grafikkarte. OpenGL braucht unter Linux auch offscreen einen X-Server:

```
xvfb-run -s "-screen 0 3840x2160x24" env QT_QPA_PLATFORM=offscreen tanzturnier --video-beispiele ORDNER
xvfb-run -s "-screen 0 3840x2160x24" env TANZTURNIER_VIDEO_GPU=software tanzturnier --video-messen
```

`TANZTURNIER_VIDEO_GPU=software` lässt Software-Treiber zu, `=aus` tut so, als gäbe es keine Grafikkarte.

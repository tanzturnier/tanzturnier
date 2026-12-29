# Zeitplan (Konzept)

Stand: 2026-12-24. Gebaut sind die Schritte 1 bis 4 der Umsetzung: der Kern
(`kern/zeitplan.h`, Tests in `tests/tst_zeitplan.cpp`), die Seite „Zeitplan“
(`app/zeitplanseite.h`, `app/zeitachse.h`, geprüft im Selbsttest) mit dem
Ausdruck als Tabelle und der Turniertag mit Ist-Zeiten, Prognose und Verspätung.
Dazu kommen Displays, Saalmonitor, Tablet, HTML-Export und Videoausgabe
(`kern/programm.h`, `server/zeitplananzeige.h`). Von Phase 2 ist die sendende
Seite gebaut (`src/online`, Schnittstelle in `online-tool.md`), im Online-Tool
fehlt die Empfangsseite. Einzelheiten und Lücken stehen unter „Umsetzung
Schritt 2“ bis „Umsetzung Schritt 5“.

Wer in welchem Turnier wertet und leitet, plant die Seite „Personalplanung“ auf
Basis dieses Zeitplans (`personalplanung.md`).

Der Zeitplan plant vor dem Turnier die Runden aller Turniere je Tag und Fläche
aus den aktuellen Starterzahlen, zeigt sie als Zeitachse und führt am Turniertag
Ist-Zeiten und Verspätung mit. Er ersetzt die Excel-Zeitplanung und das
Weiterklicken von Hand im Online-Tool „eventtimetable“.

Abgrenzung: „Ablaufplan“ ist im Programm schon der Rundenablauf einer
Wettbewerbsart als Graph (`kern/ablaufplan.h`). Das hier heißt durchgehend
„Zeitplan“.

## Ausgangslage

### Im Turnierprogramm vorhanden

- Rundenfolge aus Meldungen bzw. Anwesenden: `rundenplanDesTurniers`
  (`kern/rundenablauf.h`), einschließlich WDSF Open und Sternchenpaaren.
- Tänze je Runde abweichend vom Turnier: `Runde::taenze` (WDSF Rules E.8.1.1,
  4 statt 5 Tänze in großen Runden).
- Gruppenzahl: `standardGruppenzahl` (eine Gruppe je angefangene 8 Paare).
- Pause zwischen Runden aus dem Regelwerk: `pausenvorgabe`
  (`kern/auswertung.h`).
- Je Turnier Datum, Uhrzeit, Fläche; Ist-Zeiten nur für Turnierbeginn und
  -ende, Auslosung (`Rundenauslosung::zeitpunkt`) und Rundenende
  (`Runde::beendet`).
- Grobe Verspätung je Fläche in der Übersicht (`kern/uebersicht.h`), gemessen
  nur am Turnierbeginn.

### Im Turnierprogramm fehlt

- Dauer einer Runde, Zeitpunkt „Runde läuft“, Positionen außerhalb des
  Sports (Pause, Ehrung).
- Zeitplan im Saalmonitor, im HTML-Export und im Chairperson-Report
  (`offene-punkte.md`, `saalmonitor.md`).
- Ausdruck des Zeitplans mit Stand „Entwurf / endgültig“
  (`wdsf-regeln-abgleich.md`, OV S. 1 f.).

### Online-Tool (eventtimetable)

- Programmblöcke je Saal mit Soll-, berechneten und Ist-Zeiten. Ein
  Statuswechsel löst Neuberechnung und Verteilung an die Displays aus.
  „Gestartet“ beendet den laufenden Block im selben Saal.
- Verspätung gegen eine eingefrorene Referenzzeit je Block, plus Überziehung
  des laufenden Blocks.
- Planungsmodul nach der Excel-Vorlage (`resources/js/planningCalc.mjs`).
  Die Überführung der Planung in Programmblöcke ist dort nicht gebaut.
- Statuswechsel und Fortschritt sind über offene Aufrufe von außen setzbar
  (`/api/eventItemState/{id}/{state}/{zeit?}`, `/api/setProgress/{id}/{wert}`).
  Ein Aufruf zum Anlegen oder Ändern von Blöcken von außen fehlt.

## Grundsatz

- Das Turnierprogramm ist die Quelle für Plan und Ist-Zeiten. Beides steht in
  der Veranstaltungsdatei und wird im Kern gerechnet (ohne Qt, ohne Netz).
- Lokale Anzeige ist Sache des Turnierprogramms: Der eingebaute Webserver
  liefert die Displays im Saal als Webseiten aus, ohne Internet.
- Das Online-Tool ist nur Verteiler ins Internet. Es bekommt Plan und Zustände
  der Veranstaltung geschickt (Phase 2) und rechnet wie bisher selbst weiter.
  Es wird nie zurückgelesen.
- Eine Rechnung, eine Zeichnung: dieselbe Kernfunktion für Planung, Anzeige,
  Druck, Saalmonitor und Export.

## Datenmodell

### Zeitplan

- Je Veranstaltung ein Zeitplan, gegliedert nach Tag und Fläche.
- Je Tag und Fläche eine Startzeit und eine geordnete Liste von Positionen.

### Position

| Art | Bezug | Dauer |
|---|---|---|
| Runde | Turnier und Stelle im Rundenplan | berechnet |
| Tanz einer Runde | wie Runde, dazu der Tanz | berechnet |
| Siegerehrung | Turnier | Vorgabe, übersteuerbar |
| freier Block | Titel (Pause, Ehrung, Eintanzen, Show) | von Hand |

Je Position:

- berechnete Dauer; Übersteuerung von Tänzen, Gruppenzahl oder Dauer
- „nicht vor“ (Uhrzeit, optional)
- veröffentlichte Zeit (eingefroren beim Veröffentlichen)
- Ist-Start, Ist-Ende; Kennzeichen „geschätzt“ (Ablage siehe unten)
- freier Block: „beginnt von selbst nach dem Vorgänger“, „endet von selbst
  nach der Dauer“, Mindestdauer (für das Aufholen, siehe Prognose)

Paare, Gruppen und Dauer werden nie gespeichert, sondern bei jeder Rechnung
aus den Turnieren bestimmt.

Runden tragen eine feste Kennung nach ihrer Lage: `vorrunde` (auch General
Look), `zwischenrunde-1`, `zwischenrunde-2`, …, `hoffnungsrunde`, `endrunde`.
Fällt eine Zwischenrunde weg, bleibt die Endrunde dieselbe Position mit allen
Einstellungen.

### Ablage in der Datei

Alle Felder sind additiv, Formatversion 3 bleibt.

- Veranstaltung: `zeitplan` (Vorgaben, Tage mit Positionen, Zeitpunkt der
  Veröffentlichung).
- Turnier: `zeitvorgaben` (nur Abweichungen), `siegerehrungIst`.
- Fläche: `maxPaare` (fehlt = nicht festgelegt).
- Runde: `istzeiten`, ein Eintrag oder bei Aufteilung einer je Tanz.
- Freier Block: Ist-Zeiten an der Position.

Die Ist-Zeiten von Runde und Siegerehrung stehen am Turnier, weil ein
Arbeitsplatz im Netz nur sein ganzes Turnier schickt, nicht den Kopf der
Veranstaltung.

Dauern stehen in ganzen Sekunden (2,2 Minuten = 132), damit keine
Gleitkommazahl die Aufrundung verfälscht.

Ein älterer Programmstand übergeht diese Felder und verliert sie beim
Speichern.

### Zeitvorgaben

Je Veranstaltung, je Turnier übersteuerbar.

| Vorgabe | Wert |
|---|---|
| Faktor je Rundentyp (Minuten je Tanz und Gruppe) | Zwischenrunden und Semifinale 2,0 · Finale 2,5 · General Look 1,5 |
| Faktor erste Runde | 2,0 (Excel: 2,2; siehe „Zuschlag Vorstellung“) |
| Paare je Gruppe | 8, siehe unten |
| Zuschlag Vorstellung (erste Runde eines Turniers) | fest, 3 Minuten |
| Dauer Siegerehrung | 10 Minuten |
| Pause zwischen Runden desselben Turniers | aus dem Regelwerk (`pausenvorgabe`) |
| Aufteilung je Tanz vorschlagen ab | 10 Gruppen, einstellbar |
| Umziehpause zwischen Standard und Latein (Kombination) | 20 Minuten, einstellbar; 0 = keine |

- Der Rundentyp geht vor: Ist die erste Runde ein General Look oder gleich die
  Endrunde, gilt dessen Faktor; der Zuschlag kommt dazu.
- Paare je Gruppe: Die Fläche kann festlegen, wie viele Paare im Normalfall
  höchstens zugleich tanzen. Übersteuerbar je Turnier und je Runde. Es gilt
  Runde vor Turnier vor Fläche vor Veranstaltung (8). Es zählt die Fläche, auf
  der die Runde im Plan steht. Eine Gruppenzahl von Hand geht allem vor.
- Hoffnungsrunden rechnen wie Zwischenrunden, weitere Platzierungsrunden
  (Kleines Finale) wie das Finale. Die Runde nach der Hoffnungsrunde rechnet mit
  direkt Qualifizierten und Aufsteigern zusammen.

## Berechnung

- Dauer einer Runde: `Tänze × Gruppen × Faktor`, auf ganze Minuten
  aufgerundet, plus Zuschlag Vorstellung in der ersten Runde.
- Gruppen: Paare der Runde ohne gesetzte, die in ihr nicht tanzen, geteilt
  durch die Paare je Gruppe, aufgerundet. Von Hand übersteuerbar.
- Tänze: die der Runde (`Runde::taenze`), sonst die des Turniers; im Plan je
  Runde wählbar.
- Startzeiten: fortlaufend ab der Startzeit des Tages; „nicht vor“ schiebt
  nach hinten.
- Warnung, wenn zwischen zwei Runden desselben Turniers weniger als die
  Pausenvorgabe liegt.
- Tanzt eine Runde Standard und Latein, zählt die Umziehpause einmal zu ihrer
  Dauer. Beim Aufteilen je Tanz wird daraus ein eigener Block „Umziehpause“,
  beim Zusammenfassen steckt sie wieder in der Runde.
- Prüfwerte aus der Excel-Vorlage als Tests im Kern: 5 Tänze × 3 Gruppen ×
  2,2 = 33 min; Finale mit Siegerehrung 5 × 1 × 2,5 + 10 = 23 min; General
  Look 3 Tänze × 1 × 1,5 = 5 min; Donnerstag 16:45 bis 23:53. Der letzte ist
  als Test noch offen, dafür fehlen die Zeilen der Excel-Vorlage.
- WDSF-Turniere sind vor dem Turnier einplanbar, seit die Rundentabellen für
  alle Formen und Ten Dance im Regelwerk stehen (2026-12-24, Fassungen 2026
  und 2027). Ohne Rundentabelle (WDSF 2025 außer Open, Open ab 193 Paaren,
  andere Formen ab 281) hilft weiter nur ein freier Block.

### Zuschlag Vorstellung

- Fester Zuschlag in Minuten (Entscheidung 2026-12-24), nicht je Paar.
- Die Excel rechnet die erste Runde mit Faktor 2,2 statt 2,0. Das ist
  vermutlich derselbe Mehraufwand, nur anteilig. Mit eigenem Zuschlag ist die
  Vorgabe für die erste Runde deshalb 2,0; der Wert bleibt einstellbar.
- 3 Minuten entsprechen dem Excel-Mehraufwand bei 5 Tänzen und 3 Gruppen.

### Siegerehrung

- Eigene Position mit eigener Dauer, kein Zuschlag auf der Endrunde. So lässt
  sie sich verschieben oder mit anderen sammeln.

## Blockgröße

- Vorgabe: eine Runde ist ein Block; die Tänze sind nur Fortschritt
  („Tanz 3 von 5“).
- Je Rundenposition wählbar: „je Tanz aufteilen“. Aus der Runde wird je Tanz
  ein Block, zum Beispiel „Vorrunde – Samba (13 Gruppen)“. Dauer je Block:
  `Gruppen × Faktor`. Gebraucht bei großen WDSF-Turnieren in den Vorrunden.
- Das Programm schlägt die Aufteilung ab der eingestellten Gruppenzahl vor.
- Der Zuschlag Vorstellung hängt am ersten Tanzblock.
- Rundung: Aufgeteilte Runden rechnen in Sekunden, gerundet wird nur die
  Anzeige. Sonst entstünde je Tanz eine eigene Aufrundung (13 Gruppen × 2,2 =
  28,6 → 29 min, mal 5 Tänze = 145 statt 143 min).

## Planung aus den Starterzahlen

- Reihenfolge und Verschachtelung der Turniere legt der Nutzer einmal fest.
- Paarzahlen, Gruppen und Dauern rechnen sich bei jeder Änderung der
  Meldungen neu, nach dem Check-in mit den Anwesenden.
- Vor den Meldungen rechnet der Plan mit „Erwartete Paare“ aus der Turnierseite
  (`Turnier::erwartetePaare`, additiv 2026-12-27). Die Anzeige schreibt dann
  „etwa 14“, auch im Ausdruck. Das gilt, solange weniger Paare gemeldet sind,
  längstens bis zum Check-in; dann zählen nur noch die Meldungen.
- Ändert sich die Rundenzahl eines Turniers (eine Zwischenrunde fällt weg oder
  kommt hinzu), erscheint ein Hinweis mit Vorschlag. Das Programm baut den
  Plan nicht still um. Eine entfallene Runde bleibt markiert stehen und zählt
  0 Minuten, bis der Vorschlag übernommen ist.
- „Mit den Anwesenden“ gilt, sobald das Turnier den Schritt Check-in verlassen
  hat und mindestens zwei Paare anwesend sind.
- „Turnier einplanen“ setzt zwischen die Runden freie Blöcke „Pause“ nach der
  Vorgabe des Regelwerks, die von selbst beginnen und enden. Die Uhrzeit des
  Turniers wird Beginn eines leeren Tages, sonst „nicht vor“ der ersten Runde.
- Sobald eine Runde angelegt ist, gelten ihre tatsächlichen Werte
  (Startnummern, Tänze, Gruppen der Auslosung) statt der geplanten.
- Stand „Entwurf“ oder „veröffentlicht“. Beim Veröffentlichen werden die
  Zeiten eingefroren; die Verspätung misst immer gegen diesen Stand. Erneutes
  Veröffentlichen ist eine ausdrückliche Handlung.

## Regeln prüfen und optimieren

### Regelprüfung

Sie läuft nach jeder Änderung von selbst. Der Knopf im Kopf der Seite zeigt das
Ergebnis („Regeln eingehalten“, „2 Regelverstöße“, „Regeln: 1 Hinweis“) und
öffnet die Liste aller geprüften Regeln mit Quelle. Das Fenster darf offen
bleiben und zieht mit. Die Treffer stehen auch unter „Hinweise“ und am Block.
Geprüft werden immer die geplanten Zeiten, nicht die Prognose.

| Regel | Quelle | Art |
|---|---|---|
| Reihenfolge der Runden | – | Verstoß |
| Pause zwischen den Runden: WDSF 20 min, vor dem Finale von WM, Kontinentalmeisterschaft und Grand Slam 30 min | WDSF Rules E.9.1 | Verstoß |
| Pause zwischen den Runden: DTV 10 min, nach General Look 5 min | TSO F I 6.5.1.4, 6.5.5 | Verstoß bei vom DTV vergebenen Turnieren, sonst Hinweis |
| Umziehpause zwischen Standard und Latein | Zeitvorgabe | Hinweis |
| Finale und Siegerehrung: Juvenile bis 21 Uhr, Junior I bis 22 Uhr, Junior II bis 23 Uhr | WDSF Rules E.9.2 | Verstoß |
| Kinder, Junioren und Jugend: ein Turnier nicht auf zwei Tage geteilt | TSO C 17.2 | Verstoß |
| Beginn nicht vor der angekündigten Zeit des Turniers | TSO C 17.1 | Hinweis |
| Eingetragene Uhrzeit („nicht vor“) gehalten | Zeitplan | Hinweis |
| Meisterschaften und Cups: nicht vor 9 Uhr, höchstens 4 Stunden zwischen zwei Runden | WDSF-Organisationshinweise | Hinweis |
| Paare und Wertungsrichter nicht gleichzeitig auf zwei Flächen | – | Hinweis |

- WDSF-Regeln gelten für Turniere, deren Turnierform oder Zulassung mit „WDSF“
  beginnt, sonst gilt die TSO.
- Die TSO nennt für Kinder und Jugend keine Uhrzeit. Eine Teilung in Nachmittag
  und Abend am selben Tag (C 17.2) erkennt die Prüfung nicht.
- Für die Umziehpause der Amateure steht in keinem der beiden Regelwerke eine
  Minutenzahl. Die TSO nennt 20 Minuten Sektionswechsel nur für Teacher and
  Student (F II 39.2) und Professionals (O 8.2); daher der Vorgabewert.
- Uhrzeiten und die 30 Minuten stehen im Kern (`planregeln.*`, `pauseZwischen`),
  nicht in den Regelwerksdateien. Sie ändern kein Ergebnis, und eine geänderte
  Datei gälte nur für neue Veranstaltungen.

### Optimieren

„Optimieren …“ macht für den gezeigten Tag einen Vorschlag mit wenig Leerlauf:
Die Pause des einen Turniers wird mit Runden anderer gefüllt. Vor dem Übernehmen
zeigt das Programm Ende und Leerlauf je Fläche, vorher und nachher. Ein Schritt
„Widerrufen“ stellt den alten Plan her.

- Fläche, Tag, Beginn und Dauern bleiben, ebenso die Reihenfolge der Runden im
  Turnier.
- Eine eingetragene Uhrzeit gilt in beide Richtungen: nie früher, möglichst
  nicht später. Geht es nicht, nennt die Rückfrage Block und Verspätung. Auch die
  Uhrzeit eines Turniers wird beim Einplanen so eingetragen; wer mehr Spielraum
  will, leert „Nicht vor“.
- Blöcke „Pause“ und „Umziehpause“ ohne Uhrzeit fallen weg und entstehen neu, wo
  sie noch nötig sind. Andere freie Blöcke bleiben hinter ihrem Vorgänger, am
  Tagesanfang bleiben sie dort.
- Eine Siegerehrung direkt nach dem Finale bleibt dort.
- Die Rückfrage nennt auch, vor welchen eingetragenen Uhrzeiten Leerlauf bleibt.
- Kein Turnier beginnt vor seiner angekündigten Zeit. Turniere mit gemeinsamen
  Paaren oder Wertungsrichtern laufen nicht neu gleichzeitig; Paaren, die in
  Standard und Latein starten, bleibt die Umziehpause.
- Nur vor dem Turnier: Hat an dem Tag ein Block begonnen, gibt es keinen
  Vorschlag.
- Es ist eine Suche mit festem Startwert: gleicher Plan, gleicher Vorschlag. Das
  Ergebnis ist gut, aber nicht nachweislich das beste. Es wird mit der
  Regelprüfung gegengerechnet und nie mit mehr Verstößen angeboten.

## Turniertag

### Blockwechsel erkennen

Regel wie im Online-Tool: Der Start eines Blocks beendet den laufenden Block
derselben Fläche. Gebraucht werden also nur Startsignale. Dieses Ende wird
gerechnet, nicht geschrieben: Der laufende Block kann zu einem Turnier gehören,
das ein anderer Rechner führt. Einen versehentlichen Start kann man deshalb
zurücknehmen, der Vorgänger läuft dann weiter.

| Fall | Startsignal |
|---|---|
| Runde mit digitaler Wertung | Freigabe der Runde an die Wertungsrichter |
| AJS-Runde | Freigabe je Tanz; liefert auch den Fortschritt |
| Runde auf Papier | Knopf „Start der Runde melden“, sonst geschätzt (siehe unten) |
| Tanzblock einer aufgeteilten Runde | läuft nach seiner Dauer von selbst weiter; Knopf „nächster Tanz“ korrigiert |
| freier Block | von Hand oder von selbst nach dem Vorgänger |
| Siegerehrung | von Hand; „Turnier abgeschlossen“ beendet sie spätestens |

Papier: Es gibt kein sauberes Signal. Die Auslosung liegt Minuten vor dem
ersten Tanz, der erste erfasste Zettel danach. Deshalb gibt es den Knopf „Start der
Runde melden“ im Turnierfenster und „Start melden“ auf der Seite „Zeitplan“; auf dem
Tablet der Turnierleitung kommt er mit Schritt 4. Fehlt der Klick, wird der
Beginn geschätzt, sobald die Runde beendet ist: Rundenende minus geplante
Dauer, nicht vor dem Ende des Blocks davor auf der Fläche und nicht vor dem
Ende der Runde davor im Turnier. Die Schätzung wird gerechnet, nicht
gespeichert, und ist als geschätzt gekennzeichnet. Wird die Runde wieder
geöffnet, verschwindet sie von selbst.

Startsignale zählen nur am Tag des Blocks (nach Mitternacht bis 6 Uhr), damit
Proben vor dem Turnier keine Ist-Zeiten hinterlassen. Ein zweites Signal für
dieselbe Runde ändert nichts.

Eine Siegerehrung ohne Startsignal gilt als vorbei, sobald auf der Fläche ein
späterer Block begonnen hat; sonst hielte ein vergessener Klick den ganzen Plan
auf. Wird sie wirklich verschoben, schiebt man den Block nach hinten.

Kreuzrunden gibt die digitale Wertung als ganze Runde frei. Für aufgeteilte
Vorrunden gibt es deshalb kein Signal je Tanz; daher das Weiterlaufen nach
Dauer.

### Prognose und Verspätung

- Prognose: Ist-Zeiten, wo vorhanden; der laufende Block endet frühestens
  jetzt; alles Folgende schließt an. „Nicht vor“ und die veröffentlichte Zeit
  eines Turnierbeginns gelten als frühester Start.
- Freie Blöcke dürfen in der Prognose bis zu ihrer Mindestdauer schrumpfen.
  So wird sichtbar, wo sich Verspätung aufholen lässt.
- Verspätung je Fläche: Läuft ein Block, sein Start minus veröffentlichte Zeit
  plus Überziehung. Sonst Prognose minus veröffentlichte Zeit des nächsten
  Blocks; darin steckt die Überziehung schon. Negativ heißt vor dem Plan.
- Runde ohne Startsignal: `Runde::beendet` beendet sie, der Beginn wird
  geschätzt.
- Die Verspätung der Übersicht (`Uebersicht::verspaetung`) kommt aus dieser
  Rechnung, sobald der Plan des Tages veröffentlicht ist. Flächen ohne
  veröffentlichten Plan rechnen weiter mit den Uhrzeiten der Turniere.

## Anzeige

- Zeitachse, Flächen als Spalten, Blöcke farbig je Turnier.
- Veröffentlichte Zeit als Schatten hinter der Prognose.
- Jetzt-Linie; Verspätung groß je Fläche.
- Planung: Tabelle (wie die Excel) und Zeitachse nebeneinander; Blöcke per
  Ziehen und Ablegen verschiebbar (siehe „Grafische Planung“).
- Dieselbe Zeichnung für: Seite „Zeitplan“, Druck (mit Stand „Entwurf /
  endgültig“), Saalmonitor (neue Bildschirmart), Tablet der Turnierleitung,
  HTML-Export.

## Grafische Planung

Der Zeitplan wird auf der Zeitachse selbst geplant, nicht nur in der Tabelle.
Tabelle und Zeitachse zeigen denselben Plan; eine Änderung in der einen
erscheint sofort in der anderen.

### Verschieben mit der Maus

- Block innerhalb einer Fläche ziehen: ändert die Reihenfolge. Beim Ziehen
  zeigt eine Einfügemarke, wohin er kommt; die folgenden Blöcke rücken nach.
- Block auf eine andere Fläche oder einen anderen Tag ziehen: wechselt Fläche
  bzw. Tag. Bei Runden wird nachgefragt, ob das ganze Turnier wechselt oder
  nur diese Runde.
- Ziehen ändert die Reihenfolge, nicht die Uhrzeit. Die Uhrzeit ergibt sich
  aus dem Vorgänger. Eine feste Zeit setzt man über „nicht vor“.
- Unterer Rand eines freien Blocks ziehen: ändert seine Dauer. Bei Runden ist
  die Dauer berechnet; dort öffnet der Rand die Übersteuerung.
- Mehrere Blöcke markieren und gemeinsam ziehen (zum Beispiel alle Runden
  eines Turniers).
- Raster für freie Dauern: 5 Minuten.

### Vorrat

- Seitlich eine Liste der noch nicht eingeplanten Positionen: Runden aller
  Turniere aus dem Rundenplan, Siegerehrungen.
- Von dort auf die Zeitachse ziehen; zurückziehen nimmt die Position aus dem
  Plan.
- Vorlagen für freie Blöcke (Pause, Ehrung, Eintanzen, Show) zum
  Hineinziehen.
- „Turnier einplanen“ legt alle Runden eines Turniers mit den Pausen der
  Vorgabe hintereinander an; danach lassen sich andere Turniere
  dazwischenziehen.

### Prüfungen beim Ziehen

Verstöße werden beim Ziehen angezeigt. Harte Verstöße lassen das Ablegen
nicht zu, weiche werden am Block markiert.

| Prüfung | Art |
|---|---|
| Runden eines Turniers in falscher Reihenfolge | hart |
| Zwei Runden desselben Turniers gleichzeitig auf zwei Flächen | hart |
| Pause zwischen Runden desselben Turniers unter der Vorgabe | hart, wenn das Regelwerk sie zur Pflicht macht, sonst weich |
| Start vor „nicht vor“ | nicht möglich, der Block rückt nach hinten |
| Wertungsrichter oder Paar gleichzeitig auf zwei Flächen | weich |
| Zeitgrenzen des Regelwerks | nur angezeigt, siehe „Regeln prüfen und optimieren“ |

### Bedienung

- Rückgängig und Wiederholen für jede Änderung.
- Alles auch ohne Maus: Block wählen, mit Tasten nach oben und unten
  verschieben, Fläche wechseln.
- Zoom der Zeitachse; kurze Blöcke bleiben lesbar (Mindesthöhe, Text im
  Hinweisfeld).
- Am Turniertag: beendete und laufende Blöcke sind fest, nur künftige lassen
  sich verschieben. Die veröffentlichte Zeit bleibt als Schatten stehen.
- Im Mehrplatzbetrieb plant ein Rechner zur Zeit; die anderen sehen den Plan
  nur.

## Lokale Displays

Der eingebaute Webserver (`src/server`) liefert Zeitplan-Displays als
Webseiten, so wie das Online-Tool es im Internet tut. Jedes Gerät im lokalen
Netz mit Browser kann sie zeigen.

- Eine Seite je Fläche und eine für die ganze Veranstaltung (alle Flächen).
- Inhalt: laufender Block hervorgehoben, folgende Blöcke mit
  voraussichtlicher Zeit, Verspätung, Uhr. Erledigte Blöcke verschwinden.
- Aktualisierung ohne Bedienung, wie beim Saalmonitor (Abfrage mit
  Versionskennung); bei Verbindungsabbruch bleibt der letzte Stand stehen
  und ist als veraltet erkennbar.
- Eigene Seite neben der Rotation des Saalmonitors; zusätzlich als
  Bildschirmart in der Rotation wählbar.
- Schutz wie beim Saalmonitor: nur Anzeigetexte und Zeiten, keine Wertungen,
  keine Ergebnisse vor der Freigabe.
- Zu klären, was vom Display des Online-Tools übernommen wird: Hinweistexte
  mit Gültigkeitszeitraum, Logos, Sponsorenband, Sprachen, Parameter zum
  Ausblenden von Uhr und Logo.

## Kopplung an das Online-Tool (Phase 2)

Nicht Teil der ersten Ausbaustufe. Das Turnierprogramm ist Master, das
Online-Tool Gateway für die Verteilung im Internet.

- Plan: Positionen als Programmblöcke anlegen und aktualisieren, zugeordnet
  über eine Kennung des Turnierprogramms. Dafür braucht das Online-Tool einen
  neuen Aufruf mit Zugangsschlüssel.
- Die veröffentlichte Zeit wird dort die Referenzzeit der Verspätung.
- Zustände: im selben Aufruf wie der Plan, nicht über die vorhandenen Aufrufe.
  Diese brauchen die Nummern der Blöcke im Online-Tool, die das
  Turnierprogramm nicht kennt, weil es nie zurückliest. Fortschritt innerhalb
  eines Blocks kennt das Turnierprogramm nicht.
- Aufgeteilte Runden werden je Tanz ein eigener Block.
- Im Turnierprogramm: Senden im Hintergrund, nur vom Hauptrechner, Fehler als
  Hinweis in der Statuszeile. Der Ablauf hält nie an.

### Umsetzung Schritt 2

So ist es gebaut, soweit das Konzept oben es offen lässt:

- Verschieben ändert nur den Zeitplan, nicht Datum und Fläche in den
  Turnierdaten. Weichen sie voneinander ab, steht das unter „Hinweise“.
- Ziehen und Verschieben wird abgelehnt, wenn dadurch ein neuer harter Verstoß
  entsteht. Eingaben in Feldern (Dauer, „nicht vor“) gehen immer, ein Verstoß
  steht dann unter „Hinweise“. Bestehende Verstöße (etwa aus einer
  geänderten Vorgabe) sperren den Plan nicht, sie stehen unter „Hinweise“.
- Eine Siegerehrung vor dem Ende der Endrunde gilt als falsche Reihenfolge.
- „Alle Turniere einplanen“ hängt die Turniere nach Tag und Uhrzeit auf ihren
  Flächen an; Turniere ohne Datum bleiben im Vorrat.
- Die Nachfrage „Ganzes Turnier / Nur die Auswahl“ kommt auch mit den Tasten.
  Beim ganzen Turnier wandern die Pausen zwischen seinen Runden mit.
- Tasten: Pfeile wählen, Alt mit Pfeil verschiebt, Eingabe oder F2 bearbeitet,
  Entf nimmt aus dem Plan.
- Der Verlauf für „Widerrufen“ beginnt neu, sobald der Plan von anderer Stelle
  geändert wurde (Netz, gelöschtes Turnier).
- Die Höchstzahl Paare je Fläche steht unter Stammdaten, Flächen („Max.
  Paare“). Der Vorschlag für die Gruppenzahl beim Auslosen rechnet mit
  derselben Vorgabe wie der Plan.
- Im Netz plant der Hauptrechner, Arbeitsplätze sehen den Plan.

Noch nicht gebaut: die Zeitachse im Druck (gedruckt wird die Tabelle) und
Hinweise zu Zeitgrenzen (siehe „Offen“).

### Umsetzung Schritt 3

- Die Seite zeigt Ist-Zeiten und Prognose statt der geplanten Zeiten, sobald am
  Tag ein Block begonnen hat, am Turniertag selbst schon vorher, wenn der Plan
  veröffentlicht ist. Die geplanten Zeiten stehen im Hinweisfeld der Zelle.
- Die Zeiten rücken jede Minute nach. Laufende Blöcke tragen ▶, beendete ✓ und
  sind blass; die Verspätung steht groß über jeder Fläche.
- Ist-Zeiten stehen nicht im Verlauf: Ein falscher Start geht über „Start
  zurücknehmen“ zurück (Kontextmenü, Turnierfenster). „Widerrufen“ beginnt mit
  jedem Start neu, sonst könnte es einen laufenden Block verschieben.
- Prüfungen beim Ziehen rechnen auch am Turniertag mit den geplanten Zeiten.
- Führt ein anderer Rechner das Turnier, wird der Start dort gemeldet; freie
  Blöcke startet der Hauptrechner.

### Umsetzung Schritt 4

- Eine Rechnung für alles Öffentliche: `src/kern/programm.h`. Vor dem Tag nur
  veröffentlichte Blöcke und Zeiten; am Tag selbst die Prognose und auch
  Blöcke, die danach eingefügt wurden. Keine Paarzahlen, keine Wertungen,
  entfallene Runden fehlen. Ohne Veröffentlichung bleibt alles leer.
- Gezeigt wird der heutige Tag (bis 6 Uhr der Abend davor), sonst der nächste.
- Display: `/zeitplan`, mit `flaeche=<id>` eine Fläche, `sprache=en` englisch,
  `uhr=0` und `logo=0` blenden aus. Je Fläche der laufende Block, die folgenden
  mit voraussichtlicher und geplanter Zeit und die Verspätung. Beendetes
  verschwindet; was nicht passt, steht als „3 weitere“ darunter. Bei
  Verbindungsabbruch bleibt der letzte Stand mit Uhrzeit stehen.
- „Displays …“ auf der Seite „Zeitplan“: Adressen, bis zu drei Hinweistexte
  (deutsch, englisch, zeigen bis), Logo und höchstens acht Sponsoren.
  Hinweistexte stehen in der Veranstaltung, die Pfade der Bilder nur auf dem
  Rechner. PNG, JPEG, GIF und WebP bis 5 MB; kein SVG, es könnte Skripte
  enthalten.
- Englisch sind feste Texte, Rundennamen, Siegerehrung und die Titel aus dem
  Vorrat (Pause, Ehrung, Eintanzen). Turniertitel und eigene Titel bleiben.
- Saalmonitor: Bildschirmart `zeitplan`, nur wenn sie in `listen=` steht;
  bestehende Rotationen ändern sich nicht.
- Tablet der Turnierleitung: Ansicht „Zeitplan“ und im Turnier mit „Start melden“ und
  „Start zurücknehmen“. Es gelten die Prüfungen der Seite
  „Zeitplan“. Freie Blöcke beendet weiter der Turnierrechner.
- HTML-Export: Seite `zeitplan.html`, am Turniertag mit voraussichtlicher Zeit
  und „Stand 14:35 Uhr“. Sie entsteht bei jedem Export neu, automatisch also
  nach jeder entschiedenen Runde, nicht bei jedem gemeldeten Start.
- Videoausgabe: „Zeitplan“ (Liste) und „Als Nächstes“ (Bauchbinde), beide für
  die Fläche des gewählten Turniers. Die Zeiten rücken auch auf Sendung nach.

### Umsetzung Schritt 5 (sendende Seite)

- Beschreibung für beide Seiten: `online-tool.md`. Sie ist ohne Einblick in den
  Quelltext des Online-Tools entstanden und beim Einbau dort zu prüfen.
- Geschickt wird immer der ganze Stand statt einzelner Änderungen. Geht etwas
  verloren, stimmt nach der nächsten Übertragung alles wieder; statt einer
  Warteschlange genügt der neueste Stand.
- Kein eigener Arbeits-Thread: Qt Network überträgt ohnehin im Hintergrund.
- Geprüft gegen einen Nachbau der Empfangsseite, nicht gegen das echte
  Online-Tool.

## Mehrplatzbetrieb

- Der Zeitplan ist Teil der Veranstaltungsdatei und geht mit dem Netzabgleich
  mit.
- Ist-Zeiten setzt der Rechner, an dem die Runde geführt wird.

## Reihenfolge der Umsetzung

1. Kern: Modell, Berechnung, Prognose, Verspätung, Tests gegen die Excel-Werte;
   Speichern und Laden.
2. Seite „Zeitplan“ mit Tabelle und Zeitachse; Druck.
3. Ist-Zeiten aus dem geführten Ablauf und der digitalen Wertung; Jetzt-Linie;
   Übersicht.
4. Lokale Displays über den eingebauten Webserver; Saalmonitor, Tablet der
   Turnierleitung, HTML-Export.

Phase 2:

5. Kopplung an das Online-Tool (beide Seiten). Gebaut: sendende Seite.

## Entscheidungen

| Datum | Entscheidung |
|---|---|
| 2026-12-24 | Blockgröße: Runde als Vorgabe; je Runde in Tänze aufteilbar (große WDSF-Vorrunden) |
| 2026-12-24 | Vorstellung in der ersten Runde: fester Zuschlag |
| 2026-12-24 | Zeitvorgabe: Faktor je Rundentyp wie in der Excel-Vorlage |
| 2026-12-24 | Turnierprogramm ist Master; das Online-Tool ist Gateway ins Internet und bekommt die Daten geschickt |
| 2026-12-24 | Lokale Displays liefert das Turnierprogramm selbst als Webseiten |
| 2026-12-24 | Anbindung an das Online-Tool erst in Phase 2 |
| 2026-12-24 | Grafische Planung auf der Zeitachse, Blöcke per Ziehen und Ablegen verschiebbar |
| 2026-12-24 | Erste Runde: Faktor 2,0 plus Zuschlag Vorstellung von 3 Minuten |
| 2026-12-24 | Aufteilung je Tanz vorschlagen ab 10 Gruppen |
| 2026-12-24 | Aufgeteilte Runden rechnen in Sekunden, gerundet wird nur die Anzeige |
| 2026-12-24 | Ist-Zeiten von Runde und Siegerehrung stehen am Turnier, die freier Blöcke an der Position |
| 2026-12-24 | Entfallene Runde bleibt markiert stehen und zählt 0 Minuten, bis der Vorschlag übernommen ist |
| 2026-12-24 | Höchstzahl Paare zugleich als Vorgabe je Fläche, übersteuerbar je Turnier und je Runde |
| 2026-12-24 | Papier-Runden: Knopf „Runde läuft“; fehlt der Klick, wird der Beginn aus dem Rundenende geschätzt und gekennzeichnet |
| 2026-12-24 | Lokale Displays zeigen zusätzlich Hinweistexte, Logo und Sponsoren und gibt es auf Englisch |
| 2026-12-24 | HTML-Export: veröffentlichte Zeit, am Turniertag daneben die voraussichtliche mit deutlichem Stand |
| 2026-12-24 | Einblendungen zum Zeitplan in der Videoausgabe |
| 2026-12-24 | Phase 2: zuerst die sendende Seite im Turnierprogramm mit selbst festgelegter Schnittstelle |
| 2026-12-24 | Das Online-Tool darf für die Empfangsseite geändert werden, nur auf einem eigenen Branch |
| 2026-12-24 | Regelprüfung läuft nach jeder Änderung von selbst, Ergebnis am Knopf |
| 2026-12-24 | Umziehpause bei Turnieren über Standard und Latein |
| 2026-12-24 | Optimieren verringert den Leerlauf; eingetragene Uhrzeiten nie früher, möglichst nicht später, sonst Hinweis |

## Offen

- Erneutes Veröffentlichen am Turniertag: Der Kern friert die geplanten Zeiten
  ein, nicht die Prognose. Ob dann die Prognose gelten soll, ist zu klären.
- Rundentypen der Excel ohne Entsprechung im Programm (zum Beispiel
  „SF WO“, Faktor 2,5).
- Mehrere Flächen: Abhängigkeiten zwischen Flächen (ein Turnier wechselt die
  Fläche, Wertungsrichter auf zwei Flächen).
- WDSF-API v2 `schedule`: ob der Zeitplan dorthin gemeldet werden soll.

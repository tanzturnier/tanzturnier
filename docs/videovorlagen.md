# Videovorlagen (`*.tzvideo`)

Eine Videovorlage legt fest, wie die Einblendungen der Videoausgabe aussehen. Das Programm gibt vor, welche Einblendungen es gibt und welche Texte sie tragen; Lage, Größe, Farben, Schrift, Deckkraft, eigene Grafiken und die Bewegung beim Auftritt bestimmt die Vorlage. Ohne Vorlage gilt der Auslieferungszustand. Bedienung und Editor beschreibt `docs/videoausgabe.md`, die Entscheidung dahinter ADR-29 in `docs/architektur/arc42.md`. Der Quelltext liegt in `src/app/videovorlage.*` (Daten, Datei), `videoplatzhalter.cpp`, `videoelementlayout.cpp` (Layouts aus Elementen), `videobeispiel.cpp` (Beispielszenen) und `src/app/videoeditor.*` (Editor) mit `videolayout.*` (Auswählen, Ziehen, Zerlegen), gezeichnet wird in `src/app/videozeichnen.cpp`.

## Wo Vorlagen liegen

Die Vorlagen einer Veranstaltung stehen in deren Datei, im Feld `videovorlagen`; `videovorlage` nennt die Kennung der gewählten. Beide Felder sind additiv: Fehlen sie, gilt der Auslieferungszustand, und ältere Programmfassungen lesen die Datei weiter. Im Mehrplatzbetrieb wandern die Vorlagen mit der Veranstaltung an jeden Platz.

Die Grafiksätze der Verbände liegen im Programm, je Satz ein Ordner in `src/app/assets/videosaetze` mit `vorlage.json` und Bildern. Ihre Kennung beginnt mit `satz:` (`satz:dtv`, `satz:wdsf-world-european`, `satz:wdsf-grandslam`, `satz:wdsf-open`, `satz:wdsf-pd`). In `videovorlage` steht dann nur sie, der Inhalt kommt nie in die Veranstaltung. Kennt eine ältere Programmfassung den Satz nicht, zeigt sie den Auslieferungszustand.

`Turnier.videovorlage` (additiv) nennt die Vorlage eines einzelnen Turniers: leer wie die Veranstaltung, `-` der Auslieferungszustand, sonst eine Kennung. Fehlt die genannte Vorlage, gilt die der Veranstaltung.

Zum Weitergeben schreibt der Editor eine Vorlage als Datei mit der Endung `.tzvideo`. Die Datei ist JSON in UTF-8 und enthält alles, was die Vorlage braucht, auch Bilder und Schriftdateien (Base64). Vorgeschlagen wird der Ordner `Dokumente/Tanzturnier/Videovorlagen`. Beim Laden bekommt die Vorlage eine neue Kennung, dieselbe Datei lässt sich also mehrmals laden.

## Aufbau der Datei

```json
{
  "art": "tanzturnier-videovorlage",
  "format": 1,
  "kennung": "…",
  "name": "Vereinsfarben",
  "stil": {
    "balkenVon": "#122856", "balkenBis": "#2454a0", "akzent": "#e8b020", "text": "#ffffff",
    "silber": "#c8ced6", "bronze": "#cd8950",
    "schrift": "", "logo": "", "logoplatte": "#ffffff"
  },
  "einblendungen": {
    "paar": {
      "zeileDx": 0, "zeileDy": 90, "umbruchNach": 0, "umbruchDx": 0, "umbruchDy": 0, "zeilentakt": 80,
      "elemente": [
        { "art": "baustein", "x": 0, "y": 0, "b": 1920, "h": 1080 },
        { "art": "flaeche", "x": 96, "y": 60, "b": 900, "h": 60, "farbe": "@dunkel", "deckkraft": 0.8 },
        { "art": "text", "x": 104, "y": 60, "b": 880, "h": 60, "text": "{veranstaltung} · {turnier}",
          "groesse": 32, "kleinste": 22, "fett": true, "ausrichtung": "links", "farbe": "@text",
          "bewegung": "wischen", "richtung": "links", "verzoegerung": 100, "dauer": 300 }
      ]
    }
  },
  "bilder": [ { "kennung": "<SHA-256>", "typ": "png", "daten": "<Base64>" } ],
  "schriften": [ { "name": "Hausschrift.ttf", "daten": "<Base64>" } ]
}
```

`format` zählt hoch, wenn eine neuere Fassung etwas schreibt, das eine ältere nicht versteht; eine Datei mit höherer Zahl lehnt das Programm mit einer Meldung ab. Unbekannte Schlüssel überliest es, fehlende ersetzt es durch die Vorgabe.

Alle Maße beziehen sich auf ein Raster von 1920×1080, gleich in welcher Auflösung gesendet wird. Farben stehen als `#rrggbb` oder mit Deckkraft als `#aarrggbb`. Beginnt der Wert mit `@`, verweist er auf eine Farbe des Stils und ändert sich mit ihm: `@balkenVon`, `@balkenBis`, `@akzent`, `@text`, `@dunkel`, `@blass` (Schrift, etwas zurückgenommen), `@zeileHell` und `@hervor` (jede zweite und die hervorgehobene Zeile einer Liste), `@logoplatte`, dazu in Zeilen `@platz` (Gold, Silber, Bronze, sonst die Balkenfarbe) und `@platztext` (dunkle Schrift auf heller Platzfarbe).

Unter `einblendungen` steht je Einblendung höchstens ein Layout. Die Schlüssel sind `tanz`, `paar`, `offizielle`, `einteilung`, `qualifizierte`, `ausgeschiedene`, `ergebnis`, `wertung`, `siegerehrung`, `pause`, `infotext`, `uhr`, `eroeffnung`, `wertungsgericht`, `zwischenstand`, `podest`, `zeitplan`, `naechstes`, `kissandcry`, `tanzpunkte` und `startnummern` (alles, was nur Startnummern zeigt: die Einteilung und große Felder). Fehlt eine Einblendung, sieht sie aus wie im Auslieferungszustand, nur mit Farben, Schrift und Logo des Stils.

## Elemente

Ein Layout ist eine Liste von Elementen, gezeichnet von hinten nach vorn. Jedes hat `art`, die Lage `x`, `y`, `b`, `h` und wahlweise `name`. Nur der Editor nutzt `gruppe` (Elemente mit gleicher Kennung wählt und verschiebt er gemeinsam) und `fassung` (dasselbe Teil für zwei Fälle, etwa mit und ohne Flagge: Änderungen gelten für beide); für das Zeichnen haben sie keine Bedeutung. Die Platzhalter zeigt der Editor mit verständlichen Namen (`{Startnummer}`), in der Datei stehen immer die Schlüssel (`{kennung}`).

| `art` | Bedeutung | eigene Schlüssel |
|---|---|---|
| `baustein` | die mitgelieferte Einblendung als Ganzes, verschoben und verkleinert auf das Feld (immer 16:9) | keine |
| `flaeche` | Rechteck | `farbe`, `farbeBis` und `verlauf` (`waagrecht`, `senkrecht`), `radius` |
| `text` | eine Zeile Text mit Platzhaltern | `text`, `schrift`, `groesse`, `kleinste`, `fett`, `kursiv`, `versalien`, `zweizeilig`, `ausrichtung`, `farbe` |
| `bild` | Bild aus `bilder` | `bild` (Kennung), `einpassen` (`ganz`, `fuellen`, `strecken`) |
| `flagge` | Flagge des Paars oder der Zeile | keine |
| `logo` | Logo des Stils oder des Steuerfensters | keine |

Für alle außer dem Baustein gelten außerdem `deckkraft` (0 bis 1), `nur` mit `nurFeld` (`gefuellt` oder `leer`: Das Element erscheint nur, wenn der genannte Platzhalter gefüllt beziehungsweise leer ist), `jeZeile`, `nachZeilen` und die Bewegung. `nurFeld` nimmt auch mehrere Namen mit Komma: `gefuellt` verlangt dann alle, `leer` keinen. Ein Ausrufezeichen vor einem Namen kehrt diesen einen um, `rechtsUnten,!wert1` heißt also „Land vorhanden und keine Zahlen“. Nur für Bedingungen gibt es `flagge`, `flaggen` (irgendeine Zeile der Liste hat eine Flagge), `plaetze` (die Liste ist nach Plätzen gereiht; im Zwischenstand nach dem Skatingsystem ist sie es noch nicht), `logo` (der Stil oder das Steuerfenster hat ein Logo), `hervor` (hervorgehobene Zeile) und `gerade` (jede zweite Zeile). `nachZeilen` setzt ein Element einmal unter die letzte Zeile, versetzt, als wäre es die nächste; so folgt die Legende der Länge der Liste und tritt im Takt nach der letzten Zeile auf. Eine Fläche mit `mindestbreite` über 0 wird so schmal, wie die Texte in ihr es zulassen, aber nicht schmaler als dieser Wert; ihr Feld ist dann die größte Breite, die linke Kante bleibt stehen, und beim Wechsel des Texts wächst oder schrumpft sie mit. Gemessen werden die Textelemente, deren Feld ganz in der Fläche liegt; ihre Schrift wird an der rechten Kante der Fläche abgeschnitten, solange diese wächst oder schrumpft. Das Feld eines solchen Texts schrumpft mit und behält seinen Abstand zur rechten Kante der Fläche, zentrierter und rechtsbündiger Text folgt ihr also. Mit `folgt` gehören Teile ausdrücklich zusammen: Die Texte mit derselben Kennung bestimmen die Breite statt der Texte in der Fläche, und was keine `mindestbreite` hat und kein Text ist (Logo und seine Platte), rückt um das Maß nach links, um das die Fläche schmaler wird.

Ein Layout mit Baustein zeigt die mitgelieferte Einblendung und davor oder dahinter eigene Elemente. Ein Layout ohne Baustein besteht nur aus eigenen Elementen. Der Editor kann zu jeder Einblendung ein solches Layout als Ausgangspunkt erzeugen, auch für Wertung, Zwischenstand und Ergebnis nach Tanz.

`jeZeile` wiederholt ein Element für jede Zeile der Einblendung (Paar, Startnummer, Feld), versetzt um `zeileDx` und `zeileDy`. Nach `umbruchNach` Zeilen beginnt eine neue Reihe, versetzt um `umbruchDx` und `umbruchDy`. `zeilentakt` verzögert den Auftritt je Zeile in Millisekunden (höchstens 500). Mit `zeilenVonHinten` tritt die letzte Zeile zuerst auf; das mitgelieferte Podest nutzt das, damit der Sieger zuletzt erscheint.

Manche Einblendungen wechseln mit dem Inhalt ihre Form: Die Einteilung zeigt Kacheln mit Startnummern und nur auf Wunsch Zeilen mit Namen, Qualifizierte zeigen ab 25 Paaren Kacheln. Für die Kacheln gilt das Layout `startnummern`, mit `{danachTitel}` und `{danach}` für die nächste Gruppe. Zeigt es `{turnier}` oder `{titel}` selbst und dazu den Baustein, zeichnet der Baustein nur Schrift ohne Kacheln. Ein Layout ohne Baustein gilt nur für die Form, für die es gebaut ist; in der anderen zeichnet das Programm die mitgelieferte Fassung in den Farben des Stils.

## Werte und Vorgaben

Fehlt ein Schlüssel, gilt die Vorgabe. Zahlen außerhalb des Bereichs meldet nur der KI-Assistent (`docs/assistent.md`), das Laden begrenzt oder ersetzt sie still. Die Tabelle steht im Quelltext in `src/app/videoformat.cpp`.

| Schlüssel | Bereich | Vorgabe |
|---|---|---|
| `x`, `y` | -1920 bis 3840, -1080 bis 2160 | je Art |
| `b`, `h` | 1 bis 3840, 1 bis 2160 | je Art |
| `deckkraft` | 0 bis 1 | 1 |
| `radius` | 0 bis 540 | 0 |
| `mindestbreite`, `spaltenbreite` | 0 bis 1920 | 0 (aus) |
| `groesse`, `kleinste` | 8 bis 600 | 48 und 28 |
| `fett` | `true`, `false` | `true` |
| `kursiv`, `versalien`, `zweizeilig`, `jeZeile`, `nachZeilen` | `true`, `false` | `false` |
| `ausrichtung` | `links`, `mitte`, `rechts` | `links` |
| `farbe` | Farbe | Fläche `@balkenVon`, Text `@text` |
| `farbeBis` | Farbe, nur mit `verlauf` | `@balkenBis` |
| `bewegung`, `richtung` | siehe unten; `links`, `rechts`, `oben`, `unten`, `mitte` | `wischen`, `links` |
| `verzoegerung`, `dauer` | 0 bis 5000 ms | 0 und 350 |

Schrift braucht ungefähr das 1,2-Fache ihrer Größe als Höhe. Text, Flagge und Logo gehören zwischen x 96 und 1824 und zwischen y 54 und 1026, weil manche Bildschirme den Rand abschneiden. `@akzent` färbt auch das Feld von Platz 1: Wer es für die Vereinsfarbe nimmt, verliert das Gold auf Podest und Ergebnisliste.

## Platzhalter

Platzhalter stehen in geschweiften Klammern im Text. Den Inhalt liefert das Programm; die Sperren gegen vorzeitige Veröffentlichung gelten unverändert, weil die Vorlage nur zeichnet, was die Szene enthält.

| Platzhalter | Inhalt |
|---|---|
| `{titel}`, `{untertitel}` | Haupt- und Unterzeile der Einblendung |
| `{untertitelOhneLand}` | Unterzeile ohne das Länderkürzel, für Layouts mit `{nation}` daneben |
| `{kennung}` | Startnummer, Platz, Uhrzeit oder Kürzel im linken Feld |
| `{oberzeile}` | kleine Zeile über der Bauchbinde |
| `{hervorgehoben}` | hervorgehobene Zeile einer Tafel (etwa „Weiter um 15:30 Uhr“) |
| `{legende}` | Fußzeile einer Liste |
| `{danachTitel}`, `{danach}` | Startnummern: nächster Tanz und nächste Gruppe, und ihre Nummern nebeneinander |
| `{disziplinRunde}` | Startnummern: Disziplin und Runde („Standard / Vorrunde“) |
| `{disziplinTitel}` | Disziplin und Überschrift („Standard / Ergebnis“), beim Ergebnis nach Tanz der Tanz („Standard / Tango“) |
| `{veranstaltung}`, `{ort}`, `{turnier}` | Name der Veranstaltung, Ort, Turnier |
| `{runde}`, `{tanz}` | Runde und Tanz, bei Einblendungen zu einer Runde oder einem Tanz |
| `{rundeTanz}` | „Endrunde · Tanz 2 von 5“, bei „Tanz“ und in der Tafel oben links |
| `{uhrzeit}`, `{datum}` | Uhrzeit und Datum des Rechners |
| `{spalte1}` …, `{spalten}` | Spaltenköpfe einer Tabelle, einzeln oder alle |
| `{links}`, `{mitte}`, `{rechts}`, `{rechtsUnten}`, `{kuerzel}`, `{nr}`, `{wert1}` …, `{werte}` | Felder der jeweiligen Zeile, nur in Elementen mit `jeZeile`. `{nr}` ist die laufende Nummer der Zeile, nicht die Startnummer; Platz oder Startnummer stehen in `{links}` |
| `{platzangabe}` je Zeile | Platz in Worten: bei „Ausgeschiedene“ der erreichte („Platz 31–48“), sonst nur „ohne Platz“, leer bei allen übrigen |
| `{startnummer}`, `{nation}` | Startnummer und Nation (`GER`) des Paars, in Bauchbinde, Kiss and Cry und je Zeile. In einer Ergebnisliste steht so neben dem Platz auch die Startnummer |
| `{platz}`, `{gesamt}` je Zeile | Platz und letzte Zahl der Zeile (Summe oder Punkte), leer, wenn die Einblendung sie nicht zeigt |
| `{ortNation}` | Land des Orts als Kürzel: aus der Ortsangabe („Stuttgart, Germany“), sonst das des Ausrichters oder Veranstalters. `{ort}` steht dann ohne das Land |
| `{komponente1}`, `{punkte1}` … | Kiss and Cry: Kürzel und Punkte der Kategorien einzeln, leer bis zum Aufdecken |
| `{gesamt}`, `{platz}` | Kiss and Cry: Gesamtpunkte und Platz im gewählten Tanz, leer bis zum Aufdecken |
| `{gesamtWort}`, `{platzWort}` | die Wörter dazu in der Sprache der Einblendung |

Steht `{werte}` oder `{spalten}` allein in einem Text, teilt das Programm dessen Feld in so viele Spalten, wie die Tabelle Köpfe hat, und setzt jeden Eintrag mittig in seine. Zwei Felder mit gleicher linker Kante und gleicher Breite, eines im Kopf und eines je Zeile, ergeben so eine Tabelle, deren Zahlen unter ihren Köpfen stehen. Die Spalten sind gleich breit; hat die Tabelle eine Summe, ist deren Spalte am Ende 1,4-mal so breit wie die anderen. Alle Zeilen bekommen dieselbe Schriftgröße; sie wird erst kleiner, wenn ein Eintrag nicht in seine eigene Spalte passt, die Summe also nicht in die breitere. Lange Köpfe wie „Langsamer Walzer“ oder „Cha-Cha-Cha“ stehen in zwei Zeilen, und eine 1 oder 1,5 erscheint in der Akzentfarbe. Mit `spaltenbreite` über 0 wird keine Spalte breiter als dieser Wert, die Summe nicht breiter als sein 1,4-Faches; bei wenigen Spalten stehen sie dann nach der `ausrichtung` des Texts links, mittig oder rechts im Feld. Ein anderer Text derselben Zeile, dessen Feld unter solche Spalten reicht, endet 20 Rasterpunkte vor der ersten Spalte. Die mitgelieferten Tabellen setzen 130 und rechtsbündig und ziehen das Feld des Namens bis an den rechten Rand: Je weniger Spalten das Turnier hat, desto mehr Platz bleibt dem Namen; lange Paare stehen in zwei Zeilen. Zusammen mit anderem Text in einem Element stehen die Einträge wie bisher nebeneinander.

Passt ein Text nicht in sein Feld, verkleinert das Programm die Schrift bis `kleinste`, nimmt danach die kürzere Fassung des Namens, die es auch im Auslieferungszustand verwendet (`namenskuerzung.md`), und kürzt erst zuletzt mit „…“. Mit `zweizeilig` bricht es vorher in zwei Zeilen um.

## Bewegung

Jedes Element hat einen Auftritt: `bewegung` ist `keine`, `wischen` (deckt das Element von `richtung` aus auf), `schieben` (schiebt es aus der eigenen Kante herein), `einblenden` oder `frei`. `verzoegerung` und `dauer` stehen in Millisekunden und reichen bis 5000, Stützpunkte bis 10 000; größere Werte kürzt das Programm beim Laden. Wird während eines Auftritts die nächste Einblendung gesendet, wartet sie den Aufbau ab. Bei eigenen Elementen wartet sie höchstens eine Sekunde: Dann geht der Auftritt von der Stelle aus ab, an der er gerade steht, ohne Sprung; ist die nächste dieselbe Einblendung mit anderem Inhalt (das nächste Paar), wechselt der Text und der Auftritt läuft zu Ende. Die mitgelieferten Einblendungen bauen sich wie bisher immer fertig auf. Dasselbe gilt für Tafel und kleine Uhr am Rand, wenn sie aus Elementen bestehen: Ihr Auftritt läuft über den Wechsel hinweg weiter oder geht von seinem Stand aus ab. Wird während eines langen Auftritts nur die Tafel oder die Uhr geschaltet, geschieht das ebenfalls nach höchstens einer Sekunde, und der Auftritt läuft dabei weiter; das gilt auch, wenn nur Tafel oder Uhr auf Sendung sind. Werden sie dabei ganz weggenommen, wartet das nicht: Sie gehen sofort von ihrem Stand aus ab; räumt gerade noch ein anderes Bild oder Randstück, folgt das nach dessen Abgang von höchstens 250 ms. Eine Ausnahme bleibt: Hat ein Inhaltswechsel in einem abgelösten Auftritt Zeilen oder Elemente mit Bedingung dazugebracht oder weggenommen, wartet die nächste Einblendung, bis dieser Auftritt ganz fertig ist. Der Lichtstreif über Sieger und Podest zählt nicht zum Aufbau, eigene Elemente neben dem Baustein zählen bis zu ihrem Ende. Beim Abgang läuft der ganze Auftritt in 250 ms rückwärts. Ein Element, das zu Beginn seiner freien Bewegung schon sichtbar ist, wischt beim Abgang weg, jede Zeile aus dem Zustand, den sie erreicht hat; ein Text behält dabei sein Feld.

Wechselt nur der Inhalt derselben Einblendung (nächstes Paar, nächste Seite), rollt der Text; Flächen bleiben stehen. Hat die neue Seite mehr oder weniger Zeilen, treten die zusätzlichen mit ihrer eigenen Bewegung auf und die überzähligen laufen ihre rückwärts; dasselbe gilt für Elemente, deren Bedingung nur vorher oder nur nachher zutrifft. Ein Element „unter der letzten Zeile“ wandert an seinen neuen Platz; läuft sein Auftritt noch, behält es den Takt der alten Zeilenzahl. Ändert sich der Stil, tritt die Einblendung ab und neu auf.

`frei` nimmt eigene Stützpunkte:

```json
"bewegung": "frei", "richtung": "links",
"keyframes": [
  { "ms": 0,   "dx": -300, "dy": 0, "deckkraft": 0, "aufgedeckt": 1, "kurve": "linear" },
  { "ms": 400, "dx": 20,   "dy": 0, "deckkraft": 1, "aufgedeckt": 1, "kurve": "weichAus" },
  { "ms": 600, "dx": 0,    "dy": 0, "deckkraft": 1, "aufgedeckt": 1, "kurve": "weich" }
]
```

Ein Stützpunkt nennt den Zeitpunkt seit Beginn des Auftritts, den Versatz im Raster, die Deckkraft und den Anteil, der von `richtung` aus schon sichtbar ist. `kurve` beschreibt den Weg vom vorigen Stützpunkt hierher: `linear`, `weichAus` (bremst ab), `weichEin` (beschleunigt) oder `weich`. Die einfachen Bewegungen sind intern dieselben Stützpunkte; der Editor schreibt sie auf Wunsch aus.

## Halbdurchsichtiges

Der Auslieferungszustand kennt nur ganz deckende und ganz durchsichtige Bildpunkte und geht deshalb über jeden Ausgabeweg. Eine Vorlage kann das ändern: durch Deckkraft unter 100 %, runde Ecken, Bilder mit weichem Rand, freistehende Schrift ohne Fläche darunter oder eine Bewegung, die einblendet. Solche Einblendungen brauchen den Alphakanal, also NDI, OMT oder SDI mit Key und Fill. Über eine Key-Farbe entstünden Farbsäume. Editor und Steuerfenster erkennen den Fall am gezeichneten Bild, auch zu mehreren Zeitpunkten von Auftritt und Abgang, und weisen darauf hin, das Steuerfenster in Rot, sobald eine solche Einblendung über eine Key-Farbe auf Sendung ist.

NDI bekommt unvormultipliziertes Alpha, wie es die NDI-Dokumentation für BGRA verlangt, OMT ebenso. Bei SDI und bei Key und Fill auf zwei Bildschirmen ist das Fill-Signal vormultipliziert; der Bildmischer muss dafür auf vormultipliziertes Alpha stehen (je nach Hersteller „shaped“, „linear“ oder „pre-multiplied key“).

## Tafel und kleine Uhr am Rand

Die stehende Tafel mit Tanz und Runde oben links und die kleine Uhr oben rechts sind keine Einblendungen zum Senden, das Programm zeigt sie neben anderen. Ohne eigenes Layout nehmen sie Farben und Schrift des Stils an. Unter den Schlüsseln `randtafel` und `randuhr` kann eine Vorlage ihnen ein Layout aus Elementen geben; einen Baustein gibt es dafür nicht. In der Tafel füllt `{titel}` den Tanz und `{untertitel}` Runde und Fortschritt, die Uhr nutzt `{uhrzeit}`. Haben `tanz` und `randtafel` genau dasselbe Layout, zeigt das Programm „Tanz“ als diese Tafel, nie beide zugleich; überdecken sich zwei verschiedene Layouts, weicht die Tafel, solange „Tanz“ zu sehen ist. `{turnier}`, `{runde}`, `{tanz}`, `{veranstaltung}` und `{ort}` kommen aus dem Turnier der Tafel, nicht aus der Einblendung daneben. Auftritt, Abgang und Textwechsel folgen denselben Regeln wie bei den Einblendungen, auch für Elemente mit Bedingung, die beim Wechsel des Texts erscheinen oder gehen. Das mitgelieferte Layout der Tafel nutzt `mindestbreite` und ist wie die Tafel ohne Layout zwischen 260 und 700 Rasterpunkte breit. Wechselt mitten in der Sendung die Vorlage und damit das Layout oder der Stil, gehen Tafel und kleine Uhr in ihrem alten Aussehen ab und treten im neuen auf. Im Editor stehen beide am Ende der Liste; der Haken „Tafel und Uhr“ unter der Zeichenfläche zeigt sie neben jeder anderen Einblendung, bei der das Programm sie zeigt.

## Was das Programm prüft

Beim Laden ersetzt es fehlende Werte durch die Vorgabe, lässt Elemente unbekannter Art weg und macht die Farben des Stils deckend, weil sie auch die mitgelieferten Einblendungen färben. Editor und Steuerfenster melden, wenn eine Schrift auf dem Rechner fehlt oder nicht in der Vorlage enthalten ist, wenn ein Bild fehlt, wenn ein Layout keine Elemente hat, wenn Zeilen mit den echten Daten nicht ins Bild passen (etwa vier Paare auf dem Podest) und wenn ein Auftritt länger als drei Sekunden dauert. Eine Vorlage aus einer neueren Programmfassung, die sich nicht lesen lässt, bleibt unverändert in der Veranstaltung und wird im Steuerfenster genannt.

## Grenzen

Der Baustein lässt sich als Ganzes verschieben und verkleinern, seine Teile einzeln nicht; wer das will, baut die Einblendung aus Elementen. Texte bleiben einzeilig oder zweizeilig, Fließtext gibt es nicht. Schriftdateien wandern mit der Vorlage; ob die Lizenz der Schrift das erlaubt, muss der Nutzer prüfen. Gedrehte Elemente, Masken und Videoclips gibt es nicht. Die mitgelieferten Layouts aus Elementen zeigen dieselben Angaben wie der Baustein, teilen aber an zwei Stellen fest ein, was der Baustein nach dem Inhalt einteilt: Die Bauchbinde ist immer gleich breit, und die Liste zeigt kein Nationenkürzel. Beim Einfügen in eine andere Vorlage reisen Bild und eingebettete Schrift eines Elements mit.

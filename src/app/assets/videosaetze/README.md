# Mitgelieferte Grafiksätze der Videoausgabe

Je Ordner ein Satz: `vorlage.json` (Aufbau wie `docs/videovorlagen.md`) und seine Bilder. Im Programm liegen sie unter `:/videosaetze`, gelesen werden sie von `src/app/videosaetze.cpp`.

| Ordner | Satz | Rechte |
|---|---|---|
| `dtv` | Grafiken des Deutschen Tanzsportverbandes | DTV |
| `wdsf-world-european` | WDSF World and European Championship | WDSF |
| `wdsf-grandslam` | WDSF GrandSlam | WDSF |
| `wdsf-open` | WDSF Open | WDSF |
| `wdsf-pd` | WDSF Professional Division | WDSF |

Die Grafiken und die Zeichen darin gehören den Verbänden und stehen nicht unter der Lizenz des Programms (EUPL). DTV und WDSF haben genehmigt, dass das Programm sie mitliefert. Wer sie außerhalb davon verwenden will, braucht die Zustimmung des Verbands. Die WDSF stellt ihre Sätze für ihre Turniere bereit, für die Halle und für den Livestream: https://www.worlddancesport.org/Press/Corporate-Identity/TV-Graphics

## Ändern

Maßgebend für die WDSF-Sätze sind die Ordner „Examples“ in den Paketen der WDSF. Nichts hinzufügen, was dort nicht steht; Ausnahme sind die Flaggen in den Listen.

`vorlage.json` und Bilder nicht von Hand ändern, `erzeugen.py ORDNER` schreibt beides neu. ORDNER enthält die Originale der Verbände in Unterordnern mit den Namen aus der Tabelle; das Skript braucht Pillow und numpy. Ohne ORDNER bleiben die Bilder, wie sie sind, und nur die Layouts entstehen neu; das reicht, wenn Texte und Lagen sich ändern. Mit ORDNER macht es fast Durchsichtiges (Alpha bis 2 von 255) ganz durchsichtig und schneidet den leeren Rand ab. In den Originalen der WDSF hat sonst jeder Bildpunkt des ganzen Bildes einen Wert.

Drei Bilder im Satz `dtv` sind keine Originale: `ort.png` (Reiter mit Ort und Land) und `ort-ohne-land.png` (nur der Ort, wenn das Land fehlt) zeichnet das Skript in den Farben des Satzes, `tanzpaar.png` setzt es aus dem Umriss in `dance.png` und den Farben in `background.jpg` zusammen. In `vorlage.json` fehlt ihnen deshalb `original`; beim Einlesen eigener Grafiken bleiben sie, wie sie sind.

Die Bilder mit `-grau` im Namen (nur im Satz `dtv`) sind ebenfalls keine Originale: Das Skript nimmt dem Feld links in einem Listenbalken die Farbe, für Zeilen ohne Platz. Mit ORDNER entstehen sie neu.

Neben Kennung und Datei steht je Bild sein Originalname und die Lage des Ausschnitts im Original. Damit lässt sich ein neuer Satz mit denselben Dateinamen im Vorlageneditor über „Grafiken aus Ordner …“ einlesen.

Ein neuer Satz braucht einen Ordner, einen Eintrag in `videosaetze()` und, wenn er vorgeschlagen werden soll, einen in `vorgeschlagenerVideosatz()`. Die Kennung (`satz:…`) steht in Veranstaltungsdateien und bleibt fest.

# Behave-Szenarien der Videoausgabe

Die Szenarien der Zertifizierung bei DTV und WDSF stehen in [`zertifizierung/`](zertifizierung/README.md).

Die Störfälle einer großen Veranstaltung (über 1.000 Paare, drei Säle, mehrere Rechner, gestörtes Netz) stehen in [`grossturnier/`](grossturnier/README.md).

Saalmonitor und Tablet der Turnierleitung stehen in `webseiten/`: Der Demo-Turniertag läuft im `monitor_testserver`, geprüft wird im echten Browser (Plätze kombinierter Turniere, nichts vor der Freigabe, keine abgeschnittenen Zeilen, Kopplung). Die Wertungsseite im Browser (`digi.feature`: Größe der Zahlentasten, Hinweise ohne Verbindung) läuft gegen den `digi_testserver`. In ctest heißen sie `behave_webseiten_*`. Lesbarkeit im Saal und Bedienung an echten Geräten prüft weiter ein Mensch.

Die Anforderungen des Prüfers für Fernsehgrafik (`.claude/agents/pruefer-tv-grafik.md`) als ausführbare Szenarien auf Deutsch. Sie steuern das gebaute Programm (`tanzturnier --video-pruefstand`): dieselbe Videosteuerung wie im Betrieb, mit Beispielturnieren. Farben, Kanten, Ränder und Bewegungen misst Python in den Bildern, unabhängig vom Zeichencode.

## Einrichten und starten

```bash
python3 -m venv tests/behave/.venv
```

```bash
tests/behave/.venv/bin/pip install -r tests/behave/requirements.txt
```

In ctest (Linux): einmal mit diesem Python konfigurieren, dann laufen sie als `behave_video_*` mit.

```bash
cmake --preset linux -DTZ_BEHAVE_PYTHON=$PWD/tests/behave/.venv/bin/python
```

```bash
QT_QPA_PLATFORM=offscreen ctest --preset linux -R behave_video
```

Eine einzelne Datei von Hand:

```bash
cd tests/behave && QT_QPA_PLATFORM=offscreen TANZTURNIER=../../build/linux/src/app/tanzturnier TZ_ATTRAPPEN=../../build/linux/tests/attrappen .venv/bin/behave features/03-nichts-zu-frueh.feature
```

`TZ_BILDER_BEHALTEN=1` lässt die gemessenen Bilder im temporären Ordner liegen.

## Was wo steht

| Datei | Anforderung |
|---|---|
| `01-information` | Jede Einblendung beantwortet die Frage des Zuschauers |
| `02-absolute-wertung` | Einzelwertungen, Kiss and Cry, Ergebnis nach Tanz |
| `03-nichts-zu-frueh` | Sperren, Freigabe, Korrekturen |
| `04-darstellung` | Sicherheitsrand, Kanten bis 4K, Kontrast, Medaillenfarben, lange Namen, große Felder auf Seiten, Erklärung der Key-Farbe |
| `05-bewegung` | Dauer, stehender Balken, Aufbau, kein Schlitz beim Blättern |
| `06-fahren` | Tasten, Vorschau-Modus, gesperrte Knöpfe, Ausblenden, Bildschirm abgezogen |
| `07-fernsteuerung` | Stream Deck |
| `12-bedienseite` | Bedienung im Browser, Freigabe aus der Ferne |
| `08-signalweg` | Key und Fill, Bildtakt, Halbbilder, SDI gegen die nachgebaute Karte |
| `10-formation` | Formationsturniere nach TSO 2027: Startfolge, Großes und Kleines Finale |
| `11-wdsf-formation` | Formations-WM mit absoluter Wertung: Kiss and Cry nach dem Auftritt, wer führt, Punkte nur im Finale |
| `13-grafiksaetze` | Sätze von DTV und WDSF, Satz je Turnier, Vorschlag, Sperren und Aufdecken bleiben; Platz in Worten, Kontrast und Name wie ohne Satz |
| `14-automatik` | Betrieb ohne Bediener: was wann kommt, Wartezeit, Ergebnis erst nach dem Abschluss, von Hand geht vor |
| `15-sendesprache` | WDSF-Turniere englisch, auch die Aufgaben der Offiziellen, alle übrigen wie die Oberfläche, unabhängig vom Grafiksatz |
| `09-nur-am-geraet` | nur am echten Gerät zu prüfen, wird immer übersprungen |

## Was die Szenarien nicht leisten

- Ob ein Bild gut aussieht, entscheidet ein Mensch: Wirkung der Schrift, Aufteilung, Lesbarkeit auf dem Handy, Gefühl der Bewegung. Dafür bleibt der Prüfer.
- Hardware (`09-nur-am-geraet`): SDI am Mischer, NDI in 2160p50, Windows- und macOS-Grafik, alte Laptops.
- Umschalten zwischen Prozessor und Grafikkarte prüft `--video-beispiele` und `--video-messen`.
- WDSF-Formationen mit absoluter Wertung (Kiss and Cry) fehlen noch.

## Neues Szenario

Schritte stehen in `features/steps/schritte.py`, Messungen in `features/bild.py`, die Befehle des Prüfstands in `src/app/videopruefstand.cpp`. Eine neue Lage (Beispielturnier) kommt dort in `lage`.

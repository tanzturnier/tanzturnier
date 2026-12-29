# Das Großturnier als Szenario

Eine erfundene Veranstaltung in der Größe von danceComp und Dance Sport Festival, mit den Störfällen, die dort vorkommen. Hintergrund, Quellen und das Drehbuch für die Probe von Hand: [`docs/grossturnier-szenario.md`](../../../docs/grossturnier-szenario.md).

Jeder Rechner in der Halle ist ein eigener Prozess des echten Programms (`tanzturnier --zertifizierung-pruefstand`). Zwischen den Rechnern liegt eine Strecke (`strecke.py`), die verzögert, hängt oder getrennt wird. „Der Rechner geht aus“ heißt: Der Prozess wird hart beendet.

## Starten

Python und Pakete wie in [`tests/behave/README.md`](../README.md). Alles zusammen in ctest:

```bash
QT_QPA_PLATFORM=offscreen ctest --preset linux -R behave_grossturnier
```

Eine Datei von Hand, mit den gemessenen Zeiten:

```bash
cd tests/behave && QT_QPA_PLATFORM=offscreen TANZTURNIER=$PWD/../../build/linux/src/app/tanzturnier .venv/bin/behave --no-capture grossturnier/4-netz.feature
```

Die Veranstaltung als Datei zum Öffnen im Programm:

```bash
python3 tests/behave/grossturnier/szenario.py grossturnier.json
```

## Was wo steht

| Datei | Inhalt |
|---|---|
| `szenario.py` | erzeugt die Veranstaltung, bei jedem Lauf dieselbe |
| `strecke.py` | die gestörte Netzstrecke |
| `1-grosses-feld` bis `9-drei-tage` | die Störfälle G1 bis G9 |
| `steps/schritte.py` | die Schritte dazu |

`@offen` heißt: Das Programm kann es noch nicht. Der Grund steht unter dem Szenario, es wird übersprungen und zählt nie als bestanden. `@vor_ort` geht nur mit echtem Gerät.

## Einen Störfall ergänzen

1. Szenario in die passende `.feature`-Datei schreiben, so wie man es in der Halle erzählen würde.
2. Laufen lassen. Schlägt es fehl, weil das Programm es nicht kann: `@offen` setzen und den Grund darunter schreiben. Den Schritt nicht weicher machen.
3. Im Drehbuch (Abschnitt „Störfälle“) eine Zeile ergänzen.

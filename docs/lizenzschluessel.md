# Lizenzschlüssel

Eine Lizenz gilt für einen Namen oder Verein, hat eine frei wählbare Laufzeit und schaltet Module frei. Geprüft wird ohne Internet (ADR-28).

| Modul | Kennung | Schaltet frei |
|---|---|---|
| DTV | `dtv` | Abruf und Versand mit der ESV [geplant] |
| WDSF | `wdsf` | Abruf und Versand mit der WDSF-API [geplant] |

Alles andere läuft ohne Lizenz, auch das Erzeugen der ESV-Ergebnisdatei.

## Zwei Schlüssel

| | Wo | Wozu |
|---|---|---|
| Geheimer Schlüssel | nur beim Aussteller, Datei `lizenz-geheim.pem` mit Kennwort | Lizenzen ausstellen |
| Öffentlicher Schlüssel | im Programm, 43 Zeichen, darf jeder sehen | Lizenzen prüfen |

Der geheime Schlüssel gehört nicht in den Bau, nicht ins Repository und nicht in die Geheimnisse von GitHub. Aus einem ausgelieferten Programm lässt sich alles auslesen; stünde er dort, könnte jeder Lizenzen ausstellen.

## Einmal einrichten

1. Generator bauen: `cmake --build build/<preset> --target lizenzgenerator`. Er liegt in `build/<preset>/src/lizenz/` und kommt in kein Paket.
2. Generator starten. Beim ersten Mal legt er das Schlüsselpaar an und fragt nach einem Kennwort (mindestens 12 Zeichen).
3. Den Ordner (Knopf „Ordner öffnen“) sichern, das Kennwort getrennt davon. Ohne beides gibt es keine neuen Lizenzen für die ausgelieferten Programme.
4. Den öffentlichen Schlüssel aus dem Fenster für den Bau hinterlegen:
   - auf dem eigenen Rechner: Umgebungsvariable `TANZTURNIER_LIZENZ_OEFFENTLICH`, die Paketskripte übernehmen sie; oder `-DTANZTURNIER_LIZENZ_OEFFENTLICH=…` beim Konfigurieren
   - bei GitHub: Settings → Secrets and variables → Actions → Variables, gleicher Name

CMake zeigt den Schlüssel beim Konfigurieren an. Ohne ihn baut alles, das Programm nimmt dann aber keine Lizenz an.

## Lizenz ausstellen

Im Fenster Inhaber, Module und Laufzeit angeben (Monate, Tage, bis zum Datum oder unbefristet). Das Ergebnis als Text in eine E-Mail kopieren oder als `.tzlizenz` speichern. Jede Lizenz steht danach in `lizenzen.csv` neben dem Schlüssel. Die Datei enthält Kundennamen und gehört nicht ins Repository.

Ohne Fenster, zum Beispiel für ein Skript:

```bash
lizenzgenerator ausstellen --inhaber "TSC Musterstadt e. V." --module dtv,wdsf --ab 2027-01-01 --monate 12
```

Weitere Befehle: `neu`, `oeffentlich`, `pruefen DATEI`, alle Angaben mit `--help`. Das Kennwort wird abgefragt oder kommt aus `TANZTURNIER_LIZENZ_KENNWORT`.

Verlängern heißt: neue Lizenz ausstellen, sie ersetzt die eingetragene. Dasselbe gilt für ein weiteres Modul.

## Lizenz eintragen

Im Programm unter „Hilfe → Lizenz …“ den Text einfügen oder die Datei öffnen. Umbrüche und Text drumherum stören nicht. Die Lizenz gilt für diesen Rechner und Benutzer und steht nicht in der Veranstaltungsdatei. Ab 30 Tagen vor dem Ablauf steht das im Menü.

## Aufbau

`TZ1.<Angaben>.<Unterschrift>`, beide Teile base64url. Die Angaben sind JSON:

```json
{"ab":"2027-01-01","bis":"2027-12-31","inhaber":"TSC Musterstadt e. V.","module":["dtv","wdsf"],"nr":"2027-0001"}
```

- `ab` und `bis` sind der erste und der letzte gültige Tag. Ohne `bis` ist die Lizenz unbefristet.
- Unterschrieben (Ed25519) ist der Text vor dem letzten Punkt.
- Unbekannte Module zeigt das Programm an und übergeht sie. Eine Lizenz darf also Module nennen, die erst eine spätere Fassung kennt.

## Für Entwickler

Vor einer lizenzpflichtigen Funktion mit dem Tag des Turniers fragen:

```cpp
if (!eingetrageneLizenz(turniertag).erlaubt(Lizenzmodul::Dtv))
    return; // Hinweis auf „Hilfe → Lizenz …“
```

Neues Modul: `Lizenzmodul` und `lizenzmodule()` in `src/lizenz/lizenz.*` ergänzen, dazu die Tabelle oben. Dialog und Generator zeigen es dann von selbst.

Schlüsselwechsel: neues Paar in einem anderen Ordner anlegen (`--ordner`), beide öffentlichen Schlüssel mit Komma in `TANZTURNIER_LIZENZ_OEFFENTLICH` eintragen. Alte Lizenzen gelten weiter, bis der alte Schlüssel dort entfernt wird.

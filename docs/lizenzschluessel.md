# Lizenzschlüssel

Eine Lizenz gilt für einen Namen oder Verein, hat eine frei wählbare Laufzeit und schaltet Module frei. Geprüft wird ohne Internet (ADR-28).

Der Kunde trägt zwei Dinge ein:

```
Name / Verein:    TSC Musterstadt e. V.
Lizenzschlüssel:  AQBNJ-3PPM3-F2S93-Y9WK2-2H6EA
```

Der Name steht nicht im Schlüssel, er gehört aber zum Schlüssel: Mit einem anderen Namen ist der Schlüssel ungültig. Groß- und Kleinschreibung, Leer- und Satzzeichen zählen nicht, „tsc musterstadt ev“ geht also auch. Beim Schlüssel sind Kleinbuchstaben und fehlende Striche egal, O statt 0 und I oder L statt 1 auch. Einen Tippfehler erkennt das Programm und sagt es.

| Modul | Kennung | Schaltet frei |
|---|---|---|
| DTV | `dtv` | Versand an die ESV: Ergebnisse, Zwischenstände, Ausfallmeldungen |
| WDSF | `wdsf` | Versand an die WDSF-API [geplant, schaltet derzeit nichts frei] |

Alles andere läuft ohne Lizenz, auch das Herunterladen von der ESV und der WDSF und das Erzeugen der ESV-Ergebnisdatei.

Ohne Lizenz weist das Programm an drei Stellen darauf hin:

- In den Dialogen, die von der ESV herunterladen, steht, dass erst das Senden eine Lizenz braucht.
- In der Statuszeile steht „Senden an die ESV: Programmlizenz fehlt“, wenn die Veranstaltung ein Turnier mit ESV-Nummer enthält und am Turniertag keine Lizenz gilt. Der Hinweis entfällt bei Testveranstaltungen, für Turniere mit schon gespeicherter ESV-Datei und am Arbeitsplatz „nur Ansicht“.
- Beim Senden nennt ein Dialog den Grund und bietet „Lizenz eintragen …“ und „Datei speichern …“ an. Nach dem Eintragen geht es mit der Rückfrage vor dem Senden weiter.

Maßgeblich ist der Tag des Turniers, ersatzweise der erste Tag der Veranstaltung. Eine Lizenz lässt sich also auch nach dem Turnier noch ausstellen, wenn ihr Beginn (`--ab`) am Turniertag oder davor liegt. Ist sie inzwischen abgelaufen, lässt sie sich nur über den Hinweis beim Senden eintragen, nicht über das Menü.

In der Oberfläche heißt sie „Programmlizenz“, damit sie nicht mit den Lizenzen der Wertungsrichter und Turnierleiter verwechselt wird.

## Das Geheimnis

Ausstellen und Prüfen beruhen auf demselben Geheimnis (32 Byte). Es steckt in jedem offiziellen Paket. Wer es dort ausliest, kann Lizenzen erzeugen; das ist der Preis für den kurzen Schlüssel. Deshalb:

- nie ins Repository, nie in eine GitHub-Variable, nie an `cmake -D` (es stünde dann in `CMakeCache.txt`)
- nur in der Umgebung des Baurechners, in der Datei `.env` im Projektordner oder als GitHub-Secret
- beim Aussteller nur verschlüsselt, Datei `lizenz-geheimnis.tzg` mit Kennwort

Beim Konfigurieren zeigt CMake nur das Prüfzeichen (8 Zeichen), dasselbe wie der Generator, und woher das Geheimnis kam („aus Umgebung“ oder „aus .env“). So sieht man im Bauprotokoll, ob das richtige Geheimnis drin ist, ohne es zu verraten.

## Einmal einrichten

1. Generator bauen: `cmake --build build/<preset> --target lizenzgenerator`. Er liegt in `build/<preset>/src/lizenz/` und kommt in kein Paket.
2. Generator starten. Beim ersten Mal legt er das Geheimnis an und fragt nach einem Kennwort (mindestens 12 Zeichen).
3. Den Ordner (Knopf „Ordner öffnen“) sichern, das Kennwort getrennt davon. Ohne beides gibt es keine Lizenzen mehr für die ausgelieferten Programme.
4. Mit „Geheimnis kopieren“ das Geheimnis für den Bau hinterlegen:
   - bei GitHub: Settings → Secrets and variables → Actions → Secrets, Name `TANZTURNIER_LIZENZ_GEHEIMNIS`
   - auf dem eigenen Baurechner: Datei `.env` im Projektordner (Vorlage `.env.beispiel`) mit der Zeile `TANZTURNIER_LIZENZ_GEHEIMNIS=…`, oder eine Umgebungsvariable gleichen Namens. Die Umgebungsvariable geht vor. `.env` steht in `.gitignore`; das Geheimnis liegt darin aber im Klartext auf der Platte. Auf dem Mac ist der Schlüsselbund sicherer:

     ```bash
     security add-generic-password -a "$USER" -s TANZTURNIER_LIZENZ_GEHEIMNIS -w
     export TANZTURNIER_LIZENZ_GEHEIMNIS="$(security find-generic-password -a "$USER" -s TANZTURNIER_LIZENZ_GEHEIMNIS -w)"
     ```

     Die Paketskripte und `cmake --preset …` übernehmen beides. Nach einer Änderung an `.env` konfiguriert CMake beim nächsten Bau von selbst neu.

Ohne Geheimnis baut alles, das Programm nimmt dann aber keine Lizenz an.

## Lizenz ausstellen

Im Fenster Inhaber, Module und Laufzeit angeben (Monate, Tage, bis zum Datum oder unbefristet). „Name und Schlüssel kopieren“ legt beides für die E-Mail in die Zwischenablage. Jede Lizenz steht danach mit Nummer in `lizenzen.csv` neben dem Geheimnis. Die Datei enthält Kundennamen und gehört nicht ins Repository.

Ohne Fenster, zum Beispiel für ein Skript:

```bash
lizenzgenerator ausstellen --inhaber "TSC Musterstadt e. V." --module dtv,wdsf --ab 2027-01-01 --monate 12
```

Weitere Befehle: `neu`, `geheimnis`, `pruefen --inhaber NAME SCHLÜSSEL`, alle Angaben mit `--help`. Das Kennwort wird abgefragt oder kommt aus `TANZTURNIER_LIZENZ_KENNWORT`.

Verlängern heißt: neue Lizenz ausstellen, sie ersetzt die eingetragene. Dasselbe gilt für ein weiteres Modul. Gleiche Angaben ergeben denselben Schlüssel.

## Lizenz eintragen

Im Programm unter „Hilfe → Programmlizenz …“. Die Lizenz gilt für diesen Rechner und Benutzer und steht nicht in der Veranstaltungsdatei. Ab 30 Tagen vor dem Ablauf steht das im Menü.

## Aufbau

25 Zeichen Crockford-Base32 (ohne I, L, O, U), 125 Bit:

| Bits | Inhalt |
|---|---|
| 2 | Fassung, derzeit 1 |
| 40 | Module (10 Bit), Beginn in Tagen ab 1.1.2026 (15), Laufzeit in Tagen, 0 = unbefristet (15); überdeckt mit HMAC(Geheimnis, Prüfwert) |
| 78 | Prüfwert: HMAC-SHA-256(Geheimnis, Fassung, Angaben, Name) |
| 5 | CRC-5 über alles davor, erkennt jedes falsche Zeichen |

Grenzen: Beginn 2026 bis 2115, Laufzeit bis 89 Jahre, 10 Module. Bits unbekannter Module zeigt das Programm an und übergeht sie; eine Lizenz darf also Module enthalten, die erst eine spätere Fassung kennt.

## Für Entwickler

Vor einer lizenzpflichtigen Funktion mit dem Tag des Turniers fragen:

```cpp
if (!eingetrageneLizenz(turniertag).erlaubt(Lizenzmodul::Dtv))
    return; // Hinweis auf „Hilfe → Programmlizenz …“
```

Neues Modul: `Lizenzmodul` und `lizenzmodule()` in `src/lizenz/lizenz.*` mit dem nächsten freien Bit ergänzen, dazu die Tabelle oben. Ein vergebenes Bit nie umwidmen. Dialog und Generator zeigen das Modul dann von selbst.

Geheimnis wechseln (etwa wenn es öffentlich geworden ist): neues Geheimnis in einem anderen Ordner anlegen (`--ordner`). Sollen alte Lizenzen weiter gelten, beide mit Komma in `TANZTURNIER_LIZENZ_GEHEIMNIS` eintragen, sonst nur das neue.

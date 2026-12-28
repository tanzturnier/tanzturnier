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
| WDSF | `wdsf` | Versand der Ergebnisse an die WDSF (das Hochladen selbst ist noch abgeschaltet, `kWdsfHochladenFreigegeben`) |

Alles andere läuft ohne Lizenz, auch das Herunterladen von der ESV und der WDSF und das Erzeugen der ESV-Ergebnisdatei.

Ohne Lizenz weist das Programm an drei Stellen darauf hin:

- In den Dialogen, die von der ESV herunterladen, steht, dass erst das Senden eine Lizenz braucht.
- In der Statuszeile steht „Senden an die ESV: Programmlizenz fehlt“, wenn die Veranstaltung ein Turnier mit ESV-Nummer enthält und am Turniertag keine Lizenz gilt. Der Hinweis entfällt bei Testveranstaltungen, für Turniere mit schon gespeicherter ESV-Datei und am Arbeitsplatz „nur Ansicht“.
- Beim Senden an ESV oder WDSF nennt ein Dialog den Grund und bietet „Lizenz eintragen …“ an, bei der ESV auch „Datei speichern …“. Nach dem Eintragen geht es bei der ESV mit der Rückfrage vor dem Senden weiter; bei der WDSF ist die Bestätigung schon gegeben, sie sendet gleich. Ausfallmeldungen, die gesammelt gemeldet werden, nennen nur den Grund.

Maßgeblich ist der Tag des Turniers, ersatzweise der erste Tag der Veranstaltung. Eine Lizenz lässt sich also auch nach dem Turnier noch ausstellen, wenn ihr Beginn (`--ab`) am Turniertag oder davor liegt. Ist sie inzwischen abgelaufen, lässt sie sich nur über den Hinweis beim Senden eintragen, nicht über das Menü.

In der Oberfläche heißt sie „Programmlizenz“, damit sie nicht mit den Lizenzen der Wertungsrichter und Turnierleiter verwechselt wird.

## Das Geheimnis

Ausstellen und Prüfen beruhen auf demselben Geheimnis (32 Byte). Es steckt in jedem offiziellen Paket. Wer es dort ausliest, kann Lizenzen erzeugen; das ist der Preis für den kurzen Schlüssel. Deshalb:

- nie ins Repository, nie in eine GitHub-Variable, nie an `cmake -D` (es stünde dann in `CMakeCache.txt`)
- nur in der Umgebung des Baurechners, in der Datei `.env` im Projektordner oder als GitHub-Secret
- beim Aussteller nur verschlüsselt, Datei `lizenz-geheimnis.tzg` mit Kennwort

Beim Konfigurieren zeigt CMake nur das Prüfzeichen (8 Zeichen), dasselbe wie der Generator, und woher das Geheimnis kam („aus Umgebung“ oder „aus .env“). So sieht man im Bauprotokoll, ob das richtige Geheimnis drin ist, ohne es zu verraten.

## Einmal einrichten

Ausgestellt werden die Lizenzen mit dem Lizenzgenerator, einem eigenen Programm im Repository [lizenzgenerator](https://github.com/tanzturnier/lizenzgenerator). Dort steht, wie das Geheimnis entsteht, gesichert und gewechselt wird. Er bindet `src/lizenz/lizenz.*` von hier ein.

Mit „Geheimnis kopieren“ im Generator das Geheimnis für den Bau hinterlegen:

- bei GitHub: Settings → Secrets and variables → Actions → Secrets, Name `TANZTURNIER_LIZENZ_GEHEIMNIS`
- auf dem eigenen Baurechner: Datei `.env` im Projektordner (Vorlage `.env.beispiel`) mit der Zeile `TANZTURNIER_LIZENZ_GEHEIMNIS=…`, oder eine Umgebungsvariable gleichen Namens. Die Umgebungsvariable geht vor. `.env` steht in `.gitignore`; das Geheimnis liegt darin aber im Klartext auf der Platte. Auf dem Mac ist der Schlüsselbund sicherer:

  ```bash
  security add-generic-password -a "$USER" -s TANZTURNIER_LIZENZ_GEHEIMNIS -w
  export TANZTURNIER_LIZENZ_GEHEIMNIS="$(security find-generic-password -a "$USER" -s TANZTURNIER_LIZENZ_GEHEIMNIS -w)"
  ```

  Die Paketskripte und `cmake --preset …` übernehmen beides. Nach einer Änderung an `.env` konfiguriert CMake beim nächsten Bau von selbst neu.

Ohne Geheimnis baut alles, das Programm nimmt dann aber keine Lizenz an.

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

Vor jedem Senden an ESV oder WDSF steht `lizenzZumSenden(…)` (`src/app/exportdialoge.h`): prüft das Modul am Turniertag und zeigt sonst den Hinweis. Für andere lizenzpflichtige Funktionen mit dem Tag des Turniers fragen:

```cpp
if (!eingetrageneLizenz(turniertag).erlaubt(Lizenzmodul::Dtv))
    return; // Hinweis auf „Hilfe → Programmlizenz …“
```

Die Behave-Szenarien der Zertifizierung umgehen die Sperre nicht. Der Prüfstand würfelt beim Start ein eigenes Geheimnis, stellt damit eine zeitweilige Lizenz aus (Befehl `programmlizenz`) und prüft sie mit `pruefeLizenz` wie jede andere. Der Bau braucht dafür kein Geheimnis, und die Schlüssel gelten nirgends sonst.

Neues Modul: `Lizenzmodul` und `lizenzmodule()` in `src/lizenz/lizenz.*` mit dem nächsten freien Bit ergänzen, dazu die Tabelle oben. Ein vergebenes Bit nie umwidmen. Der Dialog zeigt das Modul dann von selbst, der Generator nach dem Aktualisieren seines Submoduls.

Geheimnis wechseln (etwa wenn es öffentlich geworden ist): neues Geheimnis in einem anderen Ordner anlegen (`--ordner`). Sollen alte Lizenzen weiter gelten, beide mit Komma in `TANZTURNIER_LIZENZ_GEHEIMNIS` eintragen, sonst nur das neue.

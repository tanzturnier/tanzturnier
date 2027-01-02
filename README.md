# Tanzturnier

Turniersoftware für den Tanzsport. Plattformübergreifend (macOS, Linux, Windows), C++20 mit Qt 6, gebaut mit CMake.

Stand: Veranstaltung, Check-in, geführter Turnierablauf, Auswertung, Druck, Exporte und Mehrplatzbetrieb sind gebaut. Digital gewertet wird im Browser oder in den Apps für Android und iOS. Was offen oder nicht erprobt ist, steht in `docs/offene-punkte.md`.

Das Programm ist kostenlos. Turniere lassen sich damit ohne Lizenz vorbereiten, durchführen und auswerten. Nur das Senden von Daten an DTV und WDSF braucht eine kostenpflichtige Lizenz.

Entwickler und Inhaber des Projekts ist Johannes Rudolph (johannes.rudolph@gmx.com).

*Tanzturnier is open source software (EUPL 1.2) for running dance competitions, developed and maintained by Johannes Rudolph. Free of charge for preparing, running and evaluating competitions. Only submitting data to DTV and WDSF requires a paid licence.*

## Was das ist

- Eigenständiger Neubau.
- Entwickelt nach TSO- und WDSF-Regelwerk. Das Programm kennt nur sein eigenes Dateiformat.
- Kein fremder Code, keine fremden Inhalte (Vorlagen, Hilfetexte, Vereinsdatenbank).
- Der endgültige Name ist offen; „Tanzturnier" ist ein Arbeitstitel.

## Entscheidung: Qt 6 / C++

- Druck und PDF-Ausgabe sind in Qt enthalten.
- HTTP und WebSocket (Tablets, Monitore) aus derselben Bibliothek.
- UDP/TCP für Mehrplatzbetrieb und Funk-Wertungsbögen aus derselben Bibliothek.
- Paketierung für alle drei Systeme aus einer Hand.
- Fachkern ohne Qt-Abhängigkeit bleibt austauschbar und einzeln testbar.

## Schichten

| Ordner | Inhalt | Abhängig von |
|---|---|---|
| `src/kern` | Fachlogik, reines C++ (Datenmodell, Regelwerk und Regelwerksfassungen, Skating, Vorrunde) | – |
| `src/daten` | Speichern/Laden im eigenen Format (JSON), Regelwerk laden | kern, Qt Core |
| `dateiformat` | Format der Veranstaltungsdatei für andere Programme: Schema, Beispiele, Änderungsprotokoll | – |
| `src/druck` | Listen, Unterlagen, Urkunden als Druckmodell; Zeichnen für Vorschau und PDF | kern, Qt Gui/PrintSupport |
| `src/esv` | ESV-Ergebnisdatei schreiben, Zuordnung zu ESV-Kennungen; Bibliothek `esvnetz`: Abruf und Versand über die ESV-Schnittstelle 2.0 (`docs/schnittstelle-esv.md` Abschnitt 9), Nachbau `esv_testserver`, Abfragen `esv_abfrage` | kern, Qt Core, Qt Network |
| `src/html` | Ergebnisse als statische Webseiten exportieren (`htmlexport`) | kern, Qt Core |
| `src/feed` | Ergebnisdaten als JSON-Dateien und XML-Nachrichten für Grafik und Medien (`docs/live-ergebnisdaten.md`), Schema `ergebnisdaten.schema.json`; Bibliothek `feedversand`: Versand per HTTP POST, Testserver `feed_testserver` | kern, Qt Core, Qt Network |
| `src/http` | Kleiner HTTP-Server für die eingebauten Seiten und Schnittstellen | Qt Network |
| `src/server` | Eingebetteter Webserver (`webserver`), Digi-Wertung für Tablets (`digidienst`), Testserver `digi_testserver` | kern, daten, http, Qt Network/WebSockets |
| `src/lizenz` | Lizenzschlüssel prüfen (`docs/lizenzschluessel.md`); ausgestellt werden sie im Repository `lizenzgenerator` | Qt Core |
| `src/online` | Zeitplan an das Online-Tool schicken (`docs/online-tool.md`), Testserver `online_testserver` | kern, server, Qt Network |
| `src/heatdraw` | Veranstaltung an den Live-Dienst HeatDraw senden (`docs/heatdraw.md`), Nachbau `heatdrawattrappe` für Tests | kern, feed, Qt Network |
| `src/wdsf` | WDSF-API v2, lesen und Ergebnisse hochladen (`docs/schnittstelle-wdsf.md` Abschnitt 7), Nachbau `wdsf_testserver`, Abfragen `wdsf_abfrage` | Qt Network |
| `mobil` | Digi-App für Wertungsrichter, Android und iOS (`docs/digi-app.md`), eigener Bau ohne CMake | `src/server` (nur über HTTP) |
| `src/app` | Fenster für Turnierbüro und Check-in | alle inneren Schichten, Qt Widgets |

Regel: Abhängigkeiten zeigen nur nach innen. `kern` kennt keine andere Schicht und kein Qt.

## Bauen

macOS (Homebrew):

```
brew install qt cmake ninja
cmake --preset mac
cmake --build --preset mac
ctest --preset mac
```

Linux (Debian 13 / Ubuntu mit Qt ≥ 6.8, sonst Qt über den Qt-Installer):

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-private-dev qt6-websockets-dev qt6-multimedia-dev libgl-dev libcups2-dev
cmake --preset linux
cmake --build --preset linux
QT_QPA_PLATFORM=offscreen ctest --preset linux
```

Windows (PowerShell, Qt-Kit `msvc2022_64` mit „Qt WebSockets“):

```
$env:QT_ROOT = "C:\Qt\6.8.3\msvc2022_64"
cmake --preset windows
cmake --build --preset windows
ctest --preset windows
```

- Voraussetzung: Qt ab 6.8 mit Core, Gui, Widgets, PrintSupport, Network, WebSockets, Test.
- Build-Verzeichnis: `build/<preset>`.
- `.github/workflows/paket.yml` baut macOS, Linux und Windows bei jedem Push auf `main`. Die ganze Testreihe läuft dort nur unter Linux.
- Pakete (DMG, `.tar.gz`, `.deb`, `.rpm`, AppImage, Windows-ZIP und -Installer) und Einzelheiten: `docs/bauen.md`, Skripte in `paket/`.

## Tests

- QtTest-Programme in `tests/` (Skating, Vorrunde, Rundenablauf, Speichern) sowie
  `tst_druck` und `tst_server` neben ihren Bibliotheken; alle über `ctest --preset mac`.
  Die Oberfläche prüft `tanzturnier --selbsttest`.
- `tanzturnier --messlauf` (auch in ctest) bedient eine Veranstaltung mit rund 800 Startern und misst, wie lange die
  Oberfläche dabei steht. Kein Schritt darf länger als 1,5 Sekunden dauern. Tabellen, die mit der Veranstaltung
  wachsen, füllt man deshalb mit `Tabellenaufbau` (`src/app/tabellenaufbau.h`).
- Hell/Dunkel ohne Umstellen des Systems prüfen: Umgebungsvariable
  `TANZTURNIER_FARBSCHEMA=dunkel` (oder `hell`) erzwingt das Farbschema nur für
  diese App, z. B. `TANZTURNIER_FARBSCHEMA=dunkel tanzturnier --selbsttest --bildschirmfoto ordner/bild.png`.
  Ohne die Variable folgt die App dem System (nur für Tests und Bildschirmfotos gedacht).
- Testfälle für die Auswertung (Skating, Regeln 5–11) stammen aus öffentlichen Quellen:
  - DTV TSO, Anhang 2
  - dancepartner.com
  - Wikipedia (Skating-System)
- Eigene Ergebnisse werden gegen diese Beispiele geprüft, nicht gegen fremden Programmcode.

## Dokumentation

Übersicht über alle Dokumente: `docs/README.md`. Zum Einstieg:

- `docs/offene-punkte.md`: offene Fragen und nächste Schritte
- `docs/diagnose.md`: Fehlerberichte, Verbindungsprüfung und Fernwartung, einmalige Einrichtung
- `docs/hilfe-turniertag.md`: ein Turnier Schritt für Schritt durchführen, was den nächsten Schritt sperrt
- `docs/assistent.md`: KI-Assistent einrichten, Fragen stellen, Turniere und Zeitplan aus einer Ausschreibung vorschlagen lassen, Videovorlagen, Datenschutz, Prüfstand
- `docs/videoausgabe.md`: Einblendungen für Livestream und Saalbild (linke Leiste „Videoausgabe“ oder Menü „Turnier → Videoausgabe …“)

## Quelltext im Verlauf

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/tanzturnier/tanzturnier/statistik/verlauf-dunkel.svg">
  <img alt="Zeilen Quelltext im Verlauf, nach Bereichen" src="https://raw.githubusercontent.com/tanzturnier/tanzturnier/statistik/verlauf-hell.svg">
</picture>

Wird täglich neu gezeichnet (`.github/workflows/quelltext.yml`), Zahlen als Tabelle auf dem [Zweig `statistik`](https://github.com/tanzturnier/tanzturnier/tree/statistik). Selbst erzeugen: `python3 werkzeuge/quelltextverlauf.py`, Ausgabe in `build/quelltext`.

## Lizenz und Support

Tanzturnier steht unter der European Union Public Licence, Version 1.2 (EUPL-1.2), siehe `LICENSE`. Alle Sprachfassungen der EUPL sind gleichermaßen gültig, die deutsche steht unter https://eupl.eu/1.2/de/. Das Programm darf frei genutzt, verändert und weitergegeben werden. Turniere vorbereiten, Wertungen erfassen, auswerten, drucken und die ESV-Ergebnisdatei erzeugen geht ohne Lizenz, für Breitensport und jedes andere Turnier.

Eine Lizenz braucht nur, wer Daten an einen Verband sendet: an die ESV (Modul DTV) und an die WDSF (Modul WDSF). Das Herunterladen von beiden geht ohne Lizenz. Eine Lizenz wird auf einen Namen oder Verein ausgestellt und hat eine feste Laufzeit. Eingetragen wird sie unter „Hilfe → Programmlizenz …“ mit dem Namen und einem Schlüssel aus 25 Zeichen, geprüft wird ohne Internet. Nur die offiziellen Pakete nehmen Lizenzen an, ein selbst gebautes Programm nicht. Aufbau, Generator und Bau: `docs/lizenzschluessel.md`.

Unterstützung gibt es für Inhaber einer gültigen Lizenz. Lizenzen und Unterstützung: Johannes Rudolph, johannes.rudolph@gmx.com.

Die Grafiken von DTV und WDSF in `src/app/assets/videosaetze` gehören den Verbänden und stehen nicht unter der EUPL. Fremde Bestandteile und ihre Lizenzen zeigt das Programm unter „Hilfe → Lizenzen Dritter …“, jedes Paket enthält sie im Ordner `Lizenzen`. Übersicht und Pflege: `docs/lizenzen-dritter.md`.

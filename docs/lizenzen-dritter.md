# Lizenzen Dritter

Tanzturnier selbst steht unter der EUPL 1.2 (`LICENSE`). Diese Übersicht nennt fremde Bestandteile und Laufzeiten. Stand 2026-12-24, vor jeder Auslieferung mit dem tatsächlichen Paketinhalt abgleichen.

| Bestandteil | Verwendung | Lizenz | Bemerkung |
|---|---|---|---|
| Qt 6 (Core, Gui, Widgets, PrintSupport, Network, WebSockets) | dynamisch gebunden, liegt den Paketen bei | LGPL 3 (oder kommerziell) | Lizenztext und Hinweis beilegen, Austausch der Bibliotheken möglich halten |
| OpenSSL 3 | `src/netz` | Apache 2.0 | |
| libcurl, libssh2 | Hochladen (optional) | curl-Lizenz, BSD-3-Clause | |
| libsecret | Passwortablage unter Linux (optional) | LGPL 2.1 oder neuer | kommt vom System |
| Windows App SDK (WinUI 3) | Oberfläche unter Windows, Laufzeit liegt dem Paket bei | Lizenz von Microsoft | Bedingungen für die Weitergabe der Laufzeit beachten |
| DeckLink-Kopfdateien | `src/extern/decklink` | siehe `src/extern/decklink/LIZENZ.txt` | Treiber wird zur Laufzeit geladen, liegt nicht bei |
| NDI | `src/app/videondi.cpp`, Aufrufe nach den Kopfdateien des SDK | MIT (Kopfdateien) | Laufzeit liegt nicht bei. NDI ist eine Marke der Vizrt NDI AB |
| Schrift Inter 4.0 | Videoeinblendungen | SIL OFL 1.1 | `src/app/assets/schrift/OFL.txt` |
| ESV-JSON-Schemata | Testdaten `tests/daten/esv` | Apache 2.0 | `LICENSE-esv-json-schema.txt` |
| Flaggen | `src/app/assets/flaggen` | je Vorlage | Herkunft in der README dort. Nutzungsrecht der Nationenflaggen aus dem WDSF-Dokument vor der Veröffentlichung klären |

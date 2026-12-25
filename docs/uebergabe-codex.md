# Fortsetzung nach Claudes Nutzungslimit (2026-12-19)

Der zuletzt nachgereichte Helferbericht wurde aus der lokalen Projektsitzung gelesen. Anders als in der Pausennachricht ist der geführte Ablauf bereits im Turnierfenster eingehängt. Nicht eingebunden war das vorbereitete Check-in-Fenster. Es wurde jetzt ergänzt. Weiterhin nichts committet.

## Aktueller Einstieg für Claude · Digis am 19.12.2026

Johannes möchte mit einem einzelnen Digi testen und die Eingaben beim Tippen am Turnierrechner sehen, damit ein ausgefallenes Gerät ersetzt werden kann. Testfall war danceComp 2024, 07.07., WDSF OPEN Latin JUN.II "GS", Vorrunde mit 13 Paaren und elf Wertungsrichtern, Gerät B. Bei importierten Runden ohne gesetzten Ablaufzustand war „Runde freigeben“ trotz aktiver Wertung grau. Freigabe und Annahme verwenden jetzt den abgeleiteten `turnierstand(*t)` in `src/app/digiseite.cpp` und `hauptfenster.cpp`. Ein Digi reicht für eine einzelne Abgabe. „Weiter“ verlangt weiterhin alle nötigen Zettel.

### Stand im Arbeitsverzeichnis

- `src/server/web/digi/digi.js` sendet den vollständigen Entwurf direkt per PUT ohne die frühere 400-ms-Wartezeit. Pro Sitzung und Freigabe läuft eine Anfrage. Bei schnellen Änderungen folgt der neueste Stand nach der Quittung. Der reguläre Abgleich alle drei Sekunden und das Online-Ereignis holen ausstehende Änderungen nach. `digi.css` lässt die Bestätigung auch auf schmalen Geräten sichtbar.
- `src/server/digidienst.{h,cpp}` meldet jeden angenommenen Entwurf über `entwurfGeaendert`. Die vorhandene Speicherung in `m_boegen` und die Rückgabe des eigenen Bogens per `auftrag` dienen dem Gerätewechsel. Kein neuer API-Endpunkt. Die Live-Werte werden nicht allgemein per Status-WebSocket veröffentlicht.
- `src/app/digiseite.{h,cpp}` zeigt links den Status und rechts für den ausgewählten Wertungsrichter die Startnummern, Tänze, Kreuze bzw. Plätze und die Uhrzeit. Der Entwurf bleibt auch bei Verbindungsverlust lesbar. Erst Absenden überträgt ihn ins Veranstaltungsmodell. `hauptfenster.cpp` prüft die Abgabe und schützt manuelle Erfassungen.
- **Grenze** Der laufende Turnierrechner hält Entwürfe im RAM. Bei Rechnerneustart oder Veranstaltungswechsel gehen sie verloren. Neue Freigabe-IDs nach Neustart verhindern eine automatische Zuordnung alter Browserentwürfe. Noch unbestätigte Änderungen können bei Geräteausfall fehlen. Keine neue dauerhafte Entwurfsablage, keine automatische Wertung von Teilbögen.

### Nächster sinnvoller Schritt

Die App wurde nach der Importkorrektur gestartet, danach für die Live-Anzeige neu gebaut. Die laufende Benutzersitzung wurde für diesen letzten Build nicht beendet. Vor Neustart laufende Entwürfe abschließen und Veranstaltung speichern. Dann `build/mac/src/app/tanzturnier.app` starten und die Digi-Seite neu laden. Mit einer Testkopie im Schritt **Wertungen erfassen** den Reiter **Digis** öffnen, Runde freigeben, B auswählen und mit aktueller PIN anmelden. Kreuze setzen und entfernen. Nach „am Rechner gesichert“ Gerät ausschalten, am Ersatzgerät dieselbe PIN eingeben und Übernahme bestätigen. Stand vergleichen, weiterwerten und absenden. Auch Endrundenplätze, WLAN-Abbruch und Wiederverbindung mit echten Geräten testen. Diese manuellen Tests stehen aus.

### Prüfung der Live-Version

macOS-Build, 17/17 CTest-Programme, Qt-Selbsttest und `rtk node tests/digi-live.mjs` bestanden. Befehle für Build und Qt siehe unten. Die Sandbox blockierte zunächst Testports, der Wiederholungslauf mit lokalen Ports war erfolgreich. `src/app/demo.cpp` prüft in `digiTest` auch den Import, Teilbogen, Entfernen eines Kreuzes ohne Änderung der fertigen Tänze, Gerätewechsel und Ablehnung der verdrängten Sitzung. Der separate Node-Test simuliert schnelle Eingaben und Netzverlust mit nachgeholter Übertragung. Er gehört nicht zu CTest. Protokolle unter `build/mac/digi-live-ctest.log` und `build/mac/digi-live-test.log`, Screenshot `build/mac/oberflaeche-digis.png`. Keine Commits erstellt.

## In dieser Fortsetzung erledigt

- `src/app/checkin.*` in den Build aufgenommen; Menü **Turnier → Check-in …** öffnet ein nicht modales, wiederverwendetes Fenster. Im Ablauf führt **Paare einchecken …** zum Check-in des aktuellen Turniers.
- Hauptfenster gleicht den Check-in nach Änderungen ab und schließt ihn beim Veranstaltungswechsel. Der gewählte Turnierbereich bleibt beim Umsortieren über die Turnier-ID erhalten.
- Paar-Dialog führt Nachmeldungen zunächst als Entwurf. Abbrechen verwirft sie. Speichern prüft sämtliche Meldungen auf einer aktuellen Kopie, bevor Änderungen übernommen werden. Zwischenzeitlich umsortierte/gelöschte Turniere werden abgefangen. Änderungen anderer Bereiche werden nicht aus dem alten Dialogstand überschrieben.
- **Speichern und Startnummer drucken** führt in die bestehende Vorschau. Einheitliche Nummern erscheinen einmal; die Kopienzahl wird berücksichtigt. Kein Autodruck.
- Veraltete feste Zahl von zwölf Druckmenüpunkten im Selbsttest durch den Listenkatalog ersetzt (aktuell 19).
- Oberflächen-Selbsttest erweitert: Entwurf abbrechen, Nachmeldung speichern, atomare Fehlerbehandlung, Umsortieren bei offenem Dialog/Fenster, Suche, Menüintegration, Vorschau, Veranstaltungswechsel und zwei geführte Turniere.
- Szenario 1: sieben Paare, Vorrunde und Endrunde, Abschluss.
- Szenario 2: 14 Paare, erste Runde mit zwei Gruppen, Zwischenrunde mit Gleichstand am 6er-Schnitt, gemeinsame Qualifikation von sieben Finalpaaren, Aufgabe eines Paares ab dem dritten Endrundentanz, Abschluss.
- In beiden Szenarien: Sperre ohne Anwesenheit/Auslosung/vollständige Wertungen, abgelehntes Neulosen lässt Auslosung unverändert, offene Unterlagen verhindern Abschluss. Externe Erledigungen werden im Test ausdrücklich in der Abschlusscheckliste bestätigt.

## Prüfung

```sh
rtk proxy cmake --build --preset mac
rtk proxy ctest --preset mac --output-on-failure
QT_QPA_PLATFORM=offscreen rtk proxy build/mac/src/app/tanzturnier.app/Contents/MacOS/tanzturnier --selbsttest --bildschirmfoto build/mac/oberflaeche.png
```

Build, alle 17 CTest-Programme und Oberflächen-Selbsttest erfolgreich. Servertests und Selbsttest brauchen die Erlaubnis, lokale Ports zu öffnen; in der Sandbox scheitert sonst der Serverstart. Protokoll: `build/mac/selbsttest-uebernahme.log`. Bildschirmfotos: `build/mac/oberflaeche-ablauf-*.png` und `build/mac/oberflaeche-checkin.png` (ohne echten Bildschirm, über Qt offscreen).

Linux/Windows und echte Handys/Tablets wurden nicht geprüft. Die neuen Rückfragen im Ablauf werden im Selbsttest über Dialogersatz beantwortet; das ist keine vollständige manuelle Bedienprüfung jedes Dialogs.

## Anschließend offen

1. Der Reiter **Digis** und der Einstieg aus der Wertung sind integriert. Der Selbsttest simuliert fünf Wertungsrichter einschließlich Korrektur und Freigabeende. Echte Geräte bleiben zu prüfen. `docs/digitale-wertung.md` beschreibt die vorhandene Schnittstelle. Seit 19.12.2026 liegt der Digi-Zustand (PINs, Freigaben, Entwürfe, Bögen, Sitzungen) in `<name>.digi`, jedes Ereignis im verketteten `<name>.digiprotokoll` (R4/R17, ADR-15); WR-PIN-Liste und Protokoll im Reiter Digis über die Vorschau. Abgesendete Wertungen übernimmt das speicherbare Veranstaltungsmodell.
2. ESV- und HTML-Export sind in der Oberfläche eingebunden (siehe Abschnitt am Ende); manuelle Bedienprüfung steht aus.
3. Gewünschter Mehrplatzbetrieb samt grün/roter Verbindungsanzeige und Erkennung mehrerer Server. Bestehende HTTP-/Digi-Tests sind kein Nachweis dieses Mehrplatzbetriebs.
4. Noch nicht manuell geprüfte Dialogpfade, echte Digi-Geräte, Stichrundenwertung und weitere Grenzen aus `offene-punkte.md`.

Entscheidungen im bestehenden `kern/annahmen.h` wurden beibehalten, insbesondere keine automatische Aufstiegsberechnung, kein Autodruck und unveränderte Behandlung disqualifizierter Endrundenpaare. Kein neuer Regelentscheid wurde getroffen.

## HTML-Export und ESV-Datei in der Oberfläche (2026-12-19)

- Neu: `src/app/exportdialoge.{h,cpp}` mit `HtmlExportDialog` und `EsvDialog`; gelinkt gegen `htmlexport` und `esv`.
- **Datei → Ergebnisse als Webseiten exportieren …**: Zielordner, Umfang (Veranstaltung/Tag/Turnier), nur geänderte, Farbschema samt eigener Farbe, Titel/Untertitel, Wertungen je WR, Vereine, Sprache, beide Ausfall-Schalter. Vorauswahl in QSettings (`htmlExport/…`, ohne Titel/Untertitel). Rückfrage bei nicht leerem Ordner ohne `.tanzturnier-html`. Ergebnis (Fehler rot, Hinweise grau) im Dialog, danach „Ordner öffnen“/„Im Browser öffnen“.
- **Turnier → ESV-Ergebnisdatei speichern …** / **ESV-Ausfallmeldung speichern …** für das gewählte Turnier: Version (Vorgabe 2.0.0-wip, nicht gemerkt), Befunde (Fehler fett rot, Hinweise grau), bei Fehlern nur mit „Trotzdem speichern“. Schreibt `Ergebnisdatei::daten` unverändert (`QSaveFile`) als `ergebnis-<id>.json` bzw. `ausfall-<id>.json`; id = ESV-Turnier-ID, ersatzweise interne Turnier-ID. Bei 1.6.2 mit Endergebnis Prüfsumme kopierbar angezeigt. Dialog sagt deutlich: nicht gesendet. Kein Netzwerkcode.
- Ablauf-Schritt Turnierende: Knöpfe „Webseiten für dieses Turnier …“ und „ESV-Ergebnisdatei speichern …“ (bei ausgefallenem Turnier „ESV-Ausfallmeldung …“) über `Kontext::htmlExport`/`esvDatei`.
- Selbsttest `exportTest` in `src/app/demo.cpp`: Dialoge über `druckoptionenAbfangen()`/`fuehreAus`, Rückfrage/Dateiwahl über `exportErsatz()`, temporäre Ordner; prüft index.html, Warnung bei fremdem Ordner, Ablauf-Knöpfe, JSON parst, Bytes gleich `erzeugeErgebnis`, Prüfsumme. Eigene QSettings-Schlüssel werden gesichert und zurückgesetzt. Bildschirmfotos `build/mac/oberflaeche-html-export.png`, `build/mac/oberflaeche-esv.png`.
- Geprüft: Build, CTest 18/18 (ein Test kam vom parallelen Helfer hinzu), Selbsttest bestanden. Nicht geprüft: echte Bedienung am Bildschirm, QFileDialog/QDesktopServices-Pfade, Linux/Windows.

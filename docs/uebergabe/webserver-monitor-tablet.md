# Übergabe: Saalmonitor-Rotation und Tablet der Turnierleitung

Stand 2026-12-20, angehalten auf Wunsch des Nutzers (Limit).

## Auftrag

- A: `/monitor` ohne `?turnier=` zeigt eine selbstlaufende Rotation (Titel, Auslosung, Qualifizierte, Ausgeschiedene, Ergebnis, Startliste) mit Schutz vor vorzeitiger Veröffentlichung.
- B: `/tablet` wird zum Arbeitsmittel für Turnierleiter/Beisitzer mit Kopplungscode, geschützten `/api/leitung/…`-Routen und einer auf Öffentliches beschränkten `/api/veranstaltung`.

## Fertig und geprüft

- A komplett (Code, Tests, Doku `docs/saalmonitor.md`, Fotos `build/monitor-bilder/`).
  - `build/monitor/src/server/tst_monitor` → 14/14 bestanden.
- B Server:
  - `leitungszugang.*`: Code, Kopplung, Sperre nach 5 Fehlversuchen für 30 s, Widerruf, Ablauf 05:00, Veranstaltungswechsel.
  - `leitungsdaten.*`: Übersicht, Besetzung, Turnierkopf, Teile, öffentliche Veranstaltung.
  - Routen in `webserver.cpp`.
  - `tst_leitung`: 11/11 bestanden (vor der letzten Testanpassung, siehe unten); `tst_server` 10/10, `tst_digi` 22/22, `tst_digiablage` 8/8.
  - `ctest --test-dir build/monitor` → 29/29 bestanden, bevor ein anderer Helfer an `digidienst.h`/`digiablage.cpp` zu arbeiten begann.
- B Tablet-Seite (`app.js`, `app.css`) headless im Browser durchgespielt (Skripte unten), Fotos in `build/tablet-bilder/`:
  - ohne Sitzung Code-Eingabe, falscher Code abgewiesen, Kopplung klappt;
  - Adresszeile ohne Kennung; alle Reiter von T1/T2/T3 angesehen;
  - Abstreichen übersteht Neuladen; Quer- und Hochformat;
  - nach einer Wertungsänderung (Auslöser im Testserver) zieht das Tablet nach und bleibt im Reiter;
  - nach einem Widerruf fällt es zur Code-Eingabe zurück, die Sitzung wird aus localStorage gelöscht;
  - `/api/leitung/uebersicht` ohne Kopf liefert 401 mit leerem Rumpf;
  - `/api/veranstaltung` enthält weder Wertungen noch Kreuzsummen noch dtvId.
- Übersicht `/` zeigt jetzt echte Starterzahlen. Einzelmonitor `/monitor?turnier=` lädt sofort statt erst nach dem WebSocket und zeigt die Startliste (vorher leer). `/digi` liefert 200.
- Selbsttest (`QT_QPA_PLATFORM=offscreen TANZTURNIER_KEIN_NETZ=1 build/monitor/src/app/tanzturnier.app/Contents/MacOS/tanzturnier --selbsttest`): nur 1 FEHLER, „AJS: ohne gewählte Toleranz …“. Der stammt aus dem parallelen WDSF/AJS-Auftrag, nicht von hier.

## Nachgeprüft

- App-Dialog „Tablet der Turnierleitung …“ (Knopf auf der Digi-Seite, Klasse `LeitungsDialog` in `src/app/digiseite.cpp`): Der GUI-Selbsttest öffnet ihn jetzt über den echten Digi-Seitenknopf und prüft Fenstertitel, Tablet-Adresse, nichtleeren Kopplungscode und die fünfspaltige Sitzungstabelle. Der Dialog wird anschließend wieder geschlossen.
- Verifiziert im Bauordner `build/monitor`: `tst_server`, `tst_monitor` und `tst_leitung` jeweils bestanden (3/3 fokussierte Tests). Der Qt-GUI-Selbsttest mit gestartetem lokalem Webserver gibt den neuen Tablet-Dialog-Nachweis als „ok“ aus (Öffnen, Adresse, Code, Sitzungstabelle); der Gesamtlauf endet in dieser Umgebung später noch mit Exit 139 und wird deshalb nicht als vollständig bestanden gewertet.
- Der netzlose Selbsttest bleibt ebenfalls automatisierbar: Bei nicht gestarteten Webservern akzeptiert der Nachweis den sichtbaren Status „Webserver nicht gestartet.“ und prüft weiterhin Code und Sitzungstabelle.
- Letzte Änderungen, wegen des fremden Baubruchs nicht mehr gebaut:
  - `tst_leitung.cpp` widerruft im Test das Gerät mit dem Namen „eins“ statt `front()`;
  - `Leitungszugang::sitzungen()` sortiert bei gleicher Zeit nach Nummer.
  - Grund: Der Test war flaky (QHash-Reihenfolge) und schlug einmal fehl.
- `--demo`-App in Teil B nicht neu geöffnet. Geprüft wurde nur gegen `monitor_testserver`.
- Kein MSVC-/Linux-Bau. Die Konversionsprüfung (`-Wconversion -Wsign-conversion -Wshorten-64-to-32`) auf leitungsdaten/leitungszugang/tst_leitung ergab keine Warnung.

Nachtrag: Der Bau nach dem Pausenbericht lief durch, `tst_leitung` mit den beiden letzten Änderungen: 11/11 bestanden. Ein voller `ctest`-Lauf danach steht noch aus.

## Angefangen

- Nichts halb offen. Der fokussierte App-Selbsttest deckt den bisher fehlenden Öffnungs- und Inhaltsnachweis des Leitungsdialogs ab.

## Nicht begonnen (Vorschlag Reihenfolge)

1. Bauen, sobald der fremde Bruch behoben ist; `tst_leitung` und `ctest` laufen lassen.
2. App-Dialog in der `--demo`-App offscreen bzw. per Foto prüfen.
3. Offen laut Auftrag, nur zu berichten:
   - Nachrichtenzeile an die Tablets;
   - Zeitnahme für AJS-Wettbewerbe;
   - Eingriffe vom Tablet;
   - Sitzungen über einen Neustart hinweg;
   - Aufstiegspunkte im Zwischenstand (ADR-08 abgeschaltet);
   - Bilder/Sponsoren/Freitext/Zeitplan im Monitor;
   - Monitor-Einstellungen in der App.

## Entwurfsentscheidungen und Stolperstellen

- Kopplung über `POST /api/kopplung/leitung` (Muster der Digi-Kopplung). Die Sitzung liegt im Klartext in localStorage `tz-leitung-sitzung`, wie `tz-digi-sitzung`, und wird als Bearer-Kopf gesendet.
- WebSocket-Ereignis `{"ereignis":"leitung"}` bei Sitzungsänderungen. Das Tablet lädt dann neu und bekommt bei einem Widerruf 401.
- Ergebnisroute `/api/turnier/<id>/ergebnis` verlangt `turnierAbgeschlossen(t)` (neu in `monitorfolge.h`). Unbestimmte alte Dateien mit fertiger Endrunde gelten über `turnierstand` als abgeschlossen; davon hängt `tst_server::ergebnis` ab.
- Zwischenstand gilt als „entschieden“, sobald eine Folgerunde existiert, auch ohne vollständige Kreuze.
- Die Wertungsrichter-Kennung fällt auf A, B, C … zurück, wenn ein Stammsatz fehlt.
- `monitor_testserver [port] [ausloeserordner]`: fester Testcode nur dort. Dateien `aendern` oder `widerrufen` im Ordner lösen eine Wertungsänderung bzw. einen Widerruf aus.
- Bauordner `build/monitor`, NICHT `build/mac`. Andere Helfer brechen den Bau zeitweise (zuletzt `digidienst.h` m_bindungen und `digiablage.cpp`). Nicht von hier, nicht angefasst.

## Geänderte/neue Dateien

- Neu:
  - `src/server/monitorfolge.h/.cpp`, `tst_monitor.cpp`, `monitor_testserver.cpp`;
  - `src/server/leitungszugang.h/.cpp`, `leitungsdaten.h/.cpp`, `tst_leitung.cpp`;
  - `docs/saalmonitor.md`, `docs/tablet-turnierleitung.md`, diese Notiz.
- Geändert:
  - `src/server/CMakeLists.txt`, `webserver.h/.cpp`, `digidienst.h/.cpp` (nur `zufallsKennung`);
  - `src/server/web/app.js`, `app.css`;
  - `src/app/digiseite.cpp` (Dialog und Knopf; Datei eines anderen Bereichs);
  - `docs/architektur/arc42.md` (Bausteinzeile server, R24, Änderungsverlauf).

## Prüfbefehle

- `cmake --build build/monitor && ctest --test-dir build/monitor`
- Browser:
  - `build/monitor/src/server/monitor_testserver 8096 build/tablet-ausloeser &`
  - dann die Node-CDP-Skripte, die nur im Scratchpad liegen und neu zu schreiben sind: headless Chrome mit `--remote-debugging-port`, Code im Feld `.codefeld` eingeben, Formular `.kopplung` absenden.

## Befund `/api/veranstaltung`

- Vorher: das ganze Modell (`nachJson`) an jeden Browser. Darin standen:
  - Wertungen, Kreuzsummen, Schnitt, AJS;
  - Verbands-IDs von Startern, Wertungsrichtern und Funktionären;
  - Anwesenheit, Turnierbericht, lokale Bildpfade, Regelwerk.
- Dazu zeigte die Ergebnisroute Plätze schon vor dem Abschluss.
- Jetzt nur: Titel, Zeitraum, Flächen, Turniere (Bezeichnung, Datum, Uhrzeit, Fläche, Zustand) und Startliste (Nummer, Namen, Teamname, Verein).
- Abhängig davon: Übersicht, Einzelmonitor, früher das Tablet. Rotation und Digi brauchen die Route nicht.
- Das Format passt jetzt zu dem, was `app.js` schon erwartete; vorher war die Startliste deshalb leer.

## Offene Fragen an den Nutzer

- Sollen Leitungssitzungen einen Programmneustart überstehen (dann in `.digi`-ähnlicher Datei, Klartextrisiko wie R22)?
- Ist der Ablauf um 05:00 Uhr am Folgetag recht?

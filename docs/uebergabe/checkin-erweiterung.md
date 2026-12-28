# Übergabe: Check-in-Erweiterung (Stand 2026-12-20, pausiert)

## Auftrag in zwei Sätzen
Den vorhandenen Check-in um Wertungsrichter-Check-in mit Uhrzeit, die Uhrzeit des Eincheckens beim Paar, eine Startbuch-Kontrolle im Paar-Dialog und das Einchecken per Handscanner (gedruckter Code 128, den das Suchfeld erkennt) erweitern. Dazu Tests, ein Doku-Abschnitt und je eine Zeile in arc42; kein Commit.

## Stand je Punkt

| Punkt | Stand |
|---|---|
| 1 Uhrzeit beim Paar | **Fertig, gebaut, Prüfung unvollständig.** Kern, Speichern/Laden und Anzeige (Paar-Dialog-Spalte „Check-in“, Trefferliste) sind fertig. Der Selbsttest-Schritt ist geschrieben, aber nicht durchgelaufen (siehe Stolperstellen). |
| 2 WR-Check-in | **Fertig, gebaut, nicht geprüft.** Kern, Speichern, `WrCheckinDialog`, Umschalter „Paare / Wertungsrichter“ (QTabBar) und Hinweis im Ablauf sind fertig. Einen Einsatzplan-Druck je WR gibt es nicht, deshalb gibt es nur „Einchecken“ und „Auschecken“. |
| 3 Startbuch | **Fertig, gebaut, nicht geprüft.** Neue Kernfunktion `pruefeStartbuch`, Bereich „Startbuch“ im Paar-Dialog. **Im Betrieb füllt noch nichts `Starter::startbuch`**: Import aus der ESV-Startliste fehlt, also steht dort sonst immer „Keine Buchdaten vorhanden“. |
| 4 Scanner / Code 128 | **Fertig, gebaut, nicht geprüft.** Codeerkennung, sofortiges Öffnen bei Eingabe, Code-128-Erzeugung, neue Liste „Check-in-Liste mit Codes“ (Freie Seiten mit Strichcode-Feld). Das PDF ist noch nicht angesehen; Lesbarkeit am echten Scanner ist nur angenommen. |
| 5 Tests | **Angefangen.** Der Selbsttest-Schritt `src/app/checkinselbsttest.cpp` ist geschrieben und eingetragen, sein Lauf ist nicht durchgekommen. Der Kern-Test `tests/tst_checkinzusatz.cpp` war fertig entworfen, ist aber **nicht angelegt** (siehe „Nächste Schritte“). |
| 6 Doku | **Nicht begonnen:** Abschnitt unter docs/, arc42 (Baustein + Änderungsverlauf). |

## Entwurfsentscheidungen
- Modell (alles additiv in `src/kern/modell.h`):
  - `Meldung::eingechecktUm` (ISO, leer = nie);
  - `struct Startbuchstand` (turnierart, startgruppe, startklasse, punkte, platzierungen, zielPunkte, zielPlatzierungen, platzierungBis, quelle, stand; -1 = nicht geliefert) und `Starter::startbuch`;
  - `enum WrAnwesenheit {Offen, Anwesend, Abgemeldet}`, `struct WrCheckin {wertungsrichterId, tag, zustand, seit}`, `Veranstaltung::wrCheckin`.
- Speichern (`src/daten/speicher.cpp`):
  - `eingechecktUm` je Meldung nur, wenn gesetzt;
  - `startbuch` je Starter nur, wenn nicht leer;
  - WR-Anwesenheit unter `checkin.wertungsrichter` (zustand: "offen"/"anwesend"/"abgemeldet").
  - Der Netzabgleich überträgt denselben Stand, daran ist nichts geändert.
- Uhrzeit:
  - Die Zeit kommt als Parameter `jetzt` in den Kern: `checkeEin(..., jetzt = {})`, `meldeNachImCheckin(..., fehler, jetzt = {})`, `checkeWrEin`.
  - Beim Wechsel auf anwesend wird sie gesetzt; ist das Paar schon anwesend, bleibt die alte Zeit; jeder andere Zustand löscht sie.
  - Die App nimmt die Systemuhr; `setzeUhr(...)` in Fenster und Dialogen dient den Tests.
- WR-Tag:
  - `checkintag(v, bereich)` liefert den Tag des Turniers, den gewählten Tag oder bei „Alle Tage“ den einzigen Tag; sonst leer, und die Oberfläche bittet um Tagwahl.
  - Als eingesetzt gilt das Wertungsgericht des Turniers plus die WR-Listen von Runden und Stichrunden.
- „Auschecken“ vermerkt **abgemeldet** (nicht offen). Erneutes Einchecken ist jederzeit möglich. Offene Frage an den Nutzer.
- WR-Hinweis:
  - `wrAnwesenheitsHinweis()` ist in `src/kern/ablauf.cpp` in `schrittHinweise` eingehängt: Schritt Check-in mit dem Wertungsgericht des Turniers, Schritt Rundenermittlung mit `effektiveWertungsrichter` der Runde.
  - Er ist leer, solange am Tag kein WR eingecheckt ist. Keine Sperre. `ablaufseite.cpp` ist unberührt.
- Änderungsprotokoll: Eine „Eintragsart Checkin“ gibt es im Code nicht. WR-Änderungen laufen wie beim Paar über den `geaendert`-Rückruf (Speichern und Mehrplatz).
- Codes:
  - Aufbau `TZ-S-<StarterId>` / `TZ-W-<WrId>`, seit 2026-12-28 mit fünf Buchstaben als Zusatz (`docs/checkin-terminal.md`, „Gedruckter Code“).
  - `leseCheckincode` liest tolerant: Kleinbuchstaben, Y statt Z, ß oder anderes Satzzeichen statt „-“ (Scanner mit US-Belegung).
  - Ein unbekannter Code liefert nichts und fällt nicht in die Namenssuche.
  - Geöffnet wird nur bei Eingabe (`CheckinFenster::bestaetigeEingabe`), nie beim Tippen.
- Code 128:
  - `src/kern/strichcode.*`, Mustertabelle als `constexpr`.
  - Druckfeld `FreiesFeld::striche` (neu), gezeichnet in `zeichnen.cpp`.
  - Ruhezone 10 Module, Modulbreite 0,38 mm, höchstens 70 mm.
- Liste:
  - `Liste::CheckinCodes` (am Ende des Enums), Ebene Veranstaltung, Kennung `checkin-codes`.
  - `Druckauftrag::turnierIndex >= 0` heißt nur der Tag dieses Turniers, sonst alle Tage, je Tag eine neue Seite. Ein neues Feld in `Druckauftrag` hätte `-Wmissing-field-initializers` ausgelöst.
  - Inhalt: erst die Paare, dann die WR des Tages mit Code.
- Startbuch:
  - Bezug nur bei DTV, Std/Lat, bekannter Startgruppe, Klasse gesetzt und nicht BSW, weder Formation noch Breitensport, Starterart Paar.
  - Grenze: aus der Aufstiegstabelle, die das Regelwerk nennt (`regelnDesTurniers(...).regeln.schalter.aufstiegstabelle`), solange der Turniertag ≤ `gueltigBis` ist; sonst die Ziel-Werte der Quelle; sonst keine.
  - Hinweise nach Dringlichkeit: KeineDaten > KlasseWeichtAb > AufstiegErfuellt.
  - Bei Sonderstart wird keine Klassenabweichung gemeldet.
  - Neue Kernfunktion `aufstiegsgrenzeErreicht` in `aufstieg.h`.
- Die Aufstiegstabelle ist jetzt App-Ressource `:/regelwerk/dtv-aufstieg.json`. Der Regelwerkskatalog überspringt Namen mit „aufstieg“.
- Die Warnung C4456 in `src/app/checkin.cpp` ist behoben (Schleifenvariable `art` statt `s`).

## Dateien
Neu:
- `src/kern/startbuch.h/.cpp`
- `src/kern/strichcode.h/.cpp`
- `src/druck/checkinliste.cpp`
- `src/app/checkinselbsttest.cpp`
- diese Notiz

Geändert (eigene):
- `src/kern/checkin.h/.cpp`
- `src/app/checkin.h/.cpp`
- `src/kern/aufstieg.h/.cpp` (eine Funktion ergänzt)
- `src/kern/ablauf.cpp` (Include und zwei Hinweis-Einfügungen)
- `src/kern/CMakeLists.txt`
- `src/druck/druck.h`, `listen.cpp` (Katalogeintrag und case), `zeichnen.cpp` (Strichcode), `src/druck/CMakeLists.txt`

Gemeinsame Dateien (kleinste Einfügungen):
- `src/kern/modell.h`: Felder oben.
- `src/daten/speicher.cpp`: Konstante `kWrAnwesenheit`, Speichern und Laden der drei Felder.
- `src/app/demo.cpp`: 2 Zeilen, die Deklaration von `checkinZusatzTest` und der Aufruf nach `checkinTest`.
- `src/app/CMakeLists.txt`: `checkinselbsttest.cpp` und `dtv-aufstieg.json` in den Regelwerk-Ressourcen.
- `hauptfenster.*` nicht angefasst.

## Bauen und prüfen
- Bauordner: `build/checkin` (nicht `build/mac`)
  - `cmake -S . -B build/checkin -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt`
  - `cmake --build build/checkin`
  - `ctest --test-dir build/checkin`
- Letzter Bau (2026-12-20): **vollständig ohne Fehler.** Es bleiben drei Warnungen, die nicht aus den von mir geänderten Dateien kommen:
  - `src/app/demo.cpp:1817` nodiscard: die Zeile war vor meiner Einfügung schon da.
  - `src/app/tst_netzbetrieb.cpp:102`: `missing field 'eingechecktUm'`, **durch das neue Meldungsfeld ausgelöst**. Die Datei gehört dem 2b-Auftrag und ist nicht angefasst; die Abhilfe ist ein `, {}` am Ende der Aggregat-Initialisierung.
  - `tst_druck.cpp:219` unbenutzte Funktion `zaehle`: nicht von mir.
- ctest: **noch nicht gelaufen.**
- Selbsttest:
  - Befehl: `QT_QPA_PLATFORM=offscreen TANZTURNIER_KEIN_NETZ=1 build/checkin/src/app/tanzturnier.app/Contents/MacOS/tanzturnier --selbsttest --bildschirmfoto build/checkin-bilder/selbsttest.png`
  - **Der Lauf hing** nach „Check-in: Arbeitsbereich und Suchtext bleiben beim Umsortieren erhalten“. Die Zeile kam doppelt; danach kam weder „Menü öffnet ein wiederverwendetes …“ noch ein Schritt „Check-in+“. Nach etwa 5 Minuten habe ich den eigenen Prozess beendet.
  - Ursache ungeklärt. Möglich sind: das neue Fenster, das über `oeffneCheckin()` geöffnet wird (QTabBar, Suche im Konstruktor), der erste Schritt von `checkinZusatzTest` oder parallele Änderungen am Hauptfenster.
  - Zuerst eingrenzen, z. B. den Aufruf von `checkinZusatzTest` in demo.cpp vorübergehend auskommentieren.
- PDF der neuen Liste: `--druck-beispiele ORDNER` erzeugt `checkin-codes.pdf` über den Katalog, noch nicht ausgeführt und noch nicht angesehen.

## Nächste Schritte
1. Den Hänger im Selbsttest eingrenzen und beheben, dann die Bilder in `build/checkin-bilder` ansehen.
2. Kern-Test `tests/tst_checkinzusatz.cpp` anlegen und in `tests/CMakeLists.txt` eintragen:
   - `tz_test(tst_checkinzusatz kern druck)`, `TZ_AUFSTIEG_PFAD` wie bei `tst_speicher`, `target_include_directories(... ${PROJECT_SOURCE_DIR}/tests)` falls nötig;
   - Regelwerk über `testregelwerk.h`, `tso("2026")`, `v.regelwerk.tso = "2026"`.
   - Inhalt:
     - Zeitstempel: setzen, behalten, löschen; Nachmeldung „direkt einchecken“; alte Datei ohne Feld (JSON ohne `eingechecktUm` und ohne `checkin.wertungsrichter`); JSON-Rundlauf aller neuen Felder.
     - WR: Liste je Tag inkl. Rundenersatz, ein-/auschecken, Zusammenfassung, Suche nach Kennbuchstabe/Name, Hinweis erst nach dem ersten Check-in am Tag.
     - Startbuch: drei Hinweise, Normalfall ohne Hinweis, Sonderstart, Grenze aus der Tabelle (Hgr. Std C→B: 100 Punkte, 7 Platzierungen bis Platz 5), Grenze aus der Quelle bei Turniertag nach `gueltigBis`, ausgeblendet bei WDSF/Formation/BSW/Team.
     - Scan: Paar-/WR-Code, Code außerhalb des Bereichs mit Hinweis, unbekannter Code leer, tolerante Schreibweisen, normale Suche unverändert.
     - Code 128: alle 107 Muster verschieden; 11 bzw. 13 Module; Striche gerade, Lücken ungerade; Start B `211214`; Stopp `2331112`; „TZ-S-17“ → Werte {104,52,58,13,51,13,17,23,19,106} (von Hand: 843 mod 103 = 19); Dekodier-Rundlauf.
     - Liste: 2 Tage = 2 Seiten; Codes je Paar und WR; Modulbreite ≥ 0,3 mm.
3. ctest komplett, Selbsttest, `--druck-beispiele`, PDF ansehen.
4. Doku:
   - Abschnitt zu WR-Check-in, Startbuch-Hinweisen und Scannen (Codeaufbau, Liste „Check-in-Liste mit Codes“) z. B. in einer passenden Datei unter docs/;
   - arc42 je eine Zeile bei den Bausteinen und im Änderungsverlauf.

## Offene Fragen an den Nutzer
- Soll „Auschecken“ den WR als „abgemeldet“ vermerken (so umgesetzt) oder nur auf „offen“ zurücksetzen?
- Woher sollen die Buchdaten kommen? Import aus der ESV-Startliste ist nicht Teil dieses Auftrags, ohne ihn zeigt der Bereich im Betrieb nur „Keine Buchdaten“.
- Einsatzplan je Wertungsrichter als eigener Druck gewünscht? Dann wäre „Einchecken und Einsatzplan drucken“ möglich.

## Nicht Teil des Auftrags (offen)
Startgeld und Quittung, Laufzettel, Kamera/Self-Check-in, Designprofile für Startnummern.

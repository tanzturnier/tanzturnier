# Mehrsprachigkeit

Quellsprache ist Deutsch. Stand 2026-12-24: Oberfläche, Meldungen aus dem Kern (Prüfungen, Hinweise, Fehler), Ausdrucke, HTML-Export und alle Webseiten gibt es auf Deutsch und Englisch. Gespeichert wird immer deutsch, übersetzt wird erst bei der Anzeige und beim Druck. Was deutsch bleibt, steht unter „Kern-Meldungen“.

## Wo welche Sprache gewählt wird

| Bereich | Auswahl | Stand Englisch | Ort der Texte |
|---|---|---|---|
| Programmoberfläche | Flagge oben rechts auf der Seite „Veranstaltung wählen“ oder Datei → Sprache / Language, je Rechner; dort sofort, bei geöffneter Veranstaltung ab dem nächsten Start | vollständig | `src/app/uebersetzungen/tanzturnier_en.ts` |
| Kern-Meldungen | wie die Programmoberfläche | vollständig, Ausnahmen siehe unten | `src/texte/kernvorlagen.inc` und dieselbe `.ts` |
| Videoausgabe | wie die Programmoberfläche, WDSF-Turniere immer englisch | vollständig | dieselbe `.ts` |
| Digi-Seiten der Wertungsrichter | je Wertungsrichter (Stammdaten → Wertungsrichter), am Gerät umstellbar | vollständig | `TEXTE` in `src/server/web/digi/digi.js` |
| Ausdrucke | Druckdialoge | vollständig | `src/druck/uebersetzung.cpp`, Sätze des Kerns wie oben |
| HTML-Export | Exportdialog | vollständig | `T("de", "en")` in `src/html/htmlexport.cpp` |
| Zeitplan-Display | `/zeitplan?sprache=en` | vollständig | `src/server/zeitplananzeige.cpp`, `src/kern/programm.cpp` |
| Übersicht, Monitor, Tablet | `?sprache=en`, Flaggenmenü auf Übersicht und Tablet, sonst Grundsprache | vollständig | `EN` in `src/server/web/app.js` |
| Digi-Verwaltung | wie die Programmoberfläche | vollständig | `EN` in `src/server/web/digi/verwaltung.js` |

Fachbegriffe (Tänze, Startgruppen, Runden, Rollen) stehen in `src/kern/begriffe.cpp`. Neue Übersetzungen richten sich danach.

## Oberfläche

- `src/app/sprache.*`: Wahl speichern (`oberflaeche/sprache` in den Rechnereinstellungen), Übersetzungen laden, Datums- und Zahlenformate umstellen.
- Sprachfeld der Startseite: `AuswahlSeite::baueSprachfeld` in `src/app/auswahl.cpp`. Flagge und Name in der eigenen Sprache, damit man es ohne Deutschkenntnisse findet. Eine neue Sprache braucht dort und in `baueSprachmenue` einen Eintrag.
- Auf der Startseite wirkt die Wahl sofort, über das Sprachfeld wie über das Menü: Die Schleife in `src/app/main.cpp` lädt die Übersetzung und ersetzt das Hauptfenster durch ein neues an derselben Stelle (Ordner und markierte Veranstaltung bleiben). Das Programm startet nicht neu, nur der Webserver. Ist eine Veranstaltung geöffnet, gilt die Wahl erst ab dem nächsten Programmstart, damit Netzbetrieb, Digis und Videoausgabe nicht abreißen.
- Übersetzte Texte deshalb nie in `static`-Variablen ablegen, sie blieben in der alten Sprache stehen. Unübersetzt mit `QT_TRANSLATE_NOOP` ablegen und bei der Anzeige `tr()` rufen.
- Vorgabe ist Deutsch, auch auf einem englischen System. Eine Einstellung „wie das System“ gibt es nicht.
- `TANZTURNIER_SPRACHE=de|en` geht der gespeicherten Wahl vor.
- `--selbsttest`, `--druck-beispiele` und `--video-…` laufen immer deutsch; im Video-Prüfstand stellt der Befehl `sprache` die Einblendungen auf Englisch.
- Datum anzeigen: `anzeigeLocale().toString(d, datumsmuster(QStringLiteral("ddd dd.MM.")))`, nie `QLocale(QLocale::German)`.
- Die Einblendungen der Videoausgabe folgen der Sprache der Oberfläche, die eines WDSF-Turniers sind immer englisch (`videoEnglisch`). Dafür gibt es `Englischbereich` (`sprache.h`): Solange er lebt, liefern `tr()` und die Anzeigenamen in diesem Faden Englisch, ohne dass Fenster ihre Sprache wechseln. Eine einstellbare Sendesprache gibt es nicht.
- Namen aus dem Kern (Turnier, Runde, Tanz, Zustand, Listenname, Planregel) für die Anzeige immer über `src/app/anzeigenamen.*` holen. Feste Texte stehen dort in `kKerntexte`, Kontext `Kern`.

### Texte übersetzen

1. Text im Quelltext in `tr("…")` setzen.
2. `cmake --build build/<preset> --target uebersetzungen` übernimmt neue Texte in die `.ts` und entfernt weggefallene.
3. In der `.ts` übersetzen (Qt Linguist oder Texteditor) und `type="unfinished"` entfernen. Unfertige Einträge erscheinen deutsch.
4. Neu bauen.

Regeln:

- Eigene Fensterklassen brauchen `Q_OBJECT`, Klassen in `.cpp`-Dateien `Q_DECLARE_TR_FUNCTIONS`. Sonst sucht Qt den Text unter dem Namen der Basisklasse und findet ihn nicht. Der Test `uebersetzungskontexte` meldet solche Klassen.
- Freie Funktionen `tr()` im Namensraum `tz` nutzen den Kontext `tz`.
- Den Klassennamen vor `::tr(` ausschreiben, nie über `using L = …;` abkürzen: lupdate löst die Abkürzung nicht auf, der Text bleibt zur Laufzeit deutsch.
- In Kopfdateien unter `src/app` `template <typename X>` schreiben, nicht `template <class X>`: lupdate aus Qt 6.8 verliert sonst die folgenden Klassen der Datei. `tst_sprache` prüft das.
- Texte, die in die Veranstaltungsdatei gehen, nicht übersetzen. Das gilt auch für Vermerke: Sie entstehen mit `satz()` und werden bei der Anzeige übersetzt. Tanznamen in Auswahllisten deshalb aus den Daten des Eintrags lesen, nicht aus dem angezeigten Text. Der Zeitplan speichert deshalb „Pause“ immer deutsch und übersetzt nur die Anzeige.
- `tst_sprache` prüft, dass Übersetzungen dieselben Platzhalter (`%1` …) nennen.

Der Bau braucht `lrelease` und `lupdate` aus Qt Linguist (`docs/bauen.md`). Ohne sie warnt CMake und das Programm bleibt deutsch.

## Kern-Meldungen

Der Kern liefert weiter fertige deutsche Sätze. Sie stehen in Dateien, Ausdrucken und Tests, und der Kern kennt keine Oberflächensprache. Übersetzt wird erst bei der Anzeige.

- Im Kern jeden Satz mit `satz("Platz %1 ist geteilt (%2).", platz, fundstelle)` bilden (`src/kern/satz.h`), nicht mit `+`. Für `const char *` gibt es `SATZTEXT`, für `QString` `QSATZ` (`src/kern/qsatz.h`).
- `src/texte/kernvorlagen.inc` listet alle Vorlagen. Fehlt eine, nennt `tst_sprache` die Zeile zum Einfügen. Danach wie oben mit dem Ziel `uebersetzungen` weiter.
- Bei der Anzeige `kernText(…)` statt `QString::fromStdString(…)` verwenden. `src/texte/kernsaetze.cpp` sucht die Vorlage zum fertigen Satz, übersetzt die Werte darin (Runden, Tänze, Teilsätze) und setzt den englischen Satz zusammen. Auf deutscher Oberfläche geschieht nichts. Im Druck heißt der Aufruf `kernsatz(…)` (`src/druck/intern.h`) und richtet sich nach der Drucksprache.
- Was zu keiner Vorlage passt, bleibt deutsch. Kurze Vorlagen wie `%1 und %2` gelten nur, wenn alle Werte bekannt sind, damit Namen unverändert bleiben.
- Keine Logik am Wortlaut festmachen und keine Rückgabe von `kernText` speichern.

Deutsch bleiben:

- die Prüfung eingelesener Regeldateien und die Beispielrechnung (`regelwerkdatei.cpp`, `ablaufdefinition.cpp`, Teile von `engine.cpp`), dazu die Sperrgründe im Ablaufplan
- Fundstellen („i. V. m. Anhang 8“)
- Namen, Titel und freie Eingaben, auch Begründungen in Vermerken. Der feste Teil eines Vermerks erscheint englisch, in der Datei steht er deutsch.
- Vermerke aus älteren Veranstaltungsdateien, wenn ihr Wortlaut zu keiner Vorlage passt
- das Netzprotokoll

## Digi-Seiten

- Bis zur PIN: Grundsprache der Veranstaltung (`grundsprache`). Englisch, sobald ein WDSF-Turnier dabei ist, sonst Deutsch. Das Gerät weiß vor der Anmeldung nicht, zu welchem Turnier es gehört.
- Nach der Anmeldung: Sprache des Wertungsrichters (`spracheDesWertungsrichters`), Spalte „Sprache am Gerät“ in Stammdaten → Wertungsrichter. Ohne Eintrag nach der Nation: Deutsch für GER, AUT, SUI und LIE, sonst Englisch. Ohne Nation: Deutsch bei eingetragenem Landesverband, sonst die Grundsprache. Änderungen kommen am angemeldeten Gerät mit dem nächsten Abgleich an (3 s).
- Am Gerät umstellbar (Anmeldeseite, „Aa“; im Browser mit Flaggen, `SPRACHFLAGGEN` in `digi.js`). Die Wahl hält bis zur nächsten An- oder Abmeldung oder bis der Turnierrechner für den Wertungsrichter eine andere Sprache schickt.
- Dateiformat: `wertungsrichter[].sprache` = `de` oder `en`, fehlt bei „Automatisch“. Schnittstelle: `GET /api/digi/v1/start` (ohne Anmeldung) und `wertungsrichter.sprache` in `anmelden` und `auftrag`.
- Namen von Turnier, Runde und Tanz schickt der Turnierrechner zusätzlich englisch (`turnierEn`, `rundenNameEn`, `nameEn`). Der Wechsel geht deshalb auch ohne Verbindung.
- Fehler übersetzt das Gerät nach dem Fehlercode (`f_<code>` in `TEXTE.en`), der Text des Turnierrechners ist immer deutsch.
- Das Protokoll der digitalen Wertung wird deutsch gespeichert. Programm und Ausdruck zeigen es in ihrer Sprache.
- `tests/digi-live.mjs` prüft, dass beide Sprachen dieselben Schlüssel und Platzhalter haben.

## Übersicht, Monitor, Tablet und Digi-Verwaltung

- Reihenfolge der Wahl: `?sprache=de|en` in der Adresse, dann die am Gerät gemerkte Wahl (Flaggenmenü, `SPRACHEN` in `app.js`, `localStorage` `tz-sprache`), dann die Grundsprache der Veranstaltung aus `/api/info`. Ein WDSF-Turnier in der Veranstaltung stellt die Seiten also ohne Zutun auf Englisch.
- Die Adresse geht vor, damit ein Saalmonitor seine Sprache behält. Links und Abfragen geben sie weiter.
- Die Seiten schreiben deutsch und holen den englischen Text mit `T("Runde {0}", …)` aus der Tabelle `EN`. `tests/webseiten-sprache.mjs` (ctest `webseiten_sprache`) meldet fehlende Einträge und ungleiche Platzhalter.
- Daten übersetzt der Server: Abfragen mit `?sprache=en` laufen durch `englischeAntwort` (`src/server/antwortsprache.cpp`), das nur bekannte Felder anfasst. Namen und Vereine gehören nicht dazu. Neue Felder mit festem Text dort eintragen.
- Die Digi-Verwaltung folgt der Sprache des Programms (`sprache` in `verwaltung/status`).

## Nächste Schritte

1. Englische Fachbegriffe und Regeltexte durch jemanden mit WDSF-Erfahrung prüfen lassen.

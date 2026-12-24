# Mehrsprachigkeit

Quellsprache ist Deutsch. Stand 2026-12-24: Oberfläche und Digi-Seiten gibt es auf Deutsch und Englisch. Meldungen aus dem Kern (Prüfungen, Hinweise, Vermerke) sind noch deutsch, ebenso Monitor, Tablet und Digi-Verwaltung.

## Wo welche Sprache gewählt wird

| Bereich | Auswahl | Stand Englisch | Ort der Texte |
|---|---|---|---|
| Programmoberfläche | Datei → Sprache / Language, je Rechner, ab dem nächsten Start | vollständig bis auf Kern-Meldungen | `src/app/uebersetzungen/tanzturnier_en.ts` |
| Videoausgabe | wie die Programmoberfläche | vollständig | dieselbe `.ts` |
| Digi-Seiten der Wertungsrichter | je Wertungsrichter (Stammdaten → Wertungsrichter), am Gerät umstellbar | vollständig | `TEXTE` in `src/server/web/digi/digi.js` |
| Ausdrucke | Druckdialoge | fast vollständig | `src/druck/uebersetzung.cpp` |
| HTML-Export | Exportdialog | vollständig | `T("de", "en")` in `src/html/htmlexport.cpp` |
| Zeitplan-Display | `/zeitplan?sprache=en` | vollständig | `src/server/zeitplananzeige.cpp`, `src/kern/programm.cpp` |
| Kern-Meldungen, Monitor, Tablet, Digi-Verwaltung | – | fehlt | im Quelltext |

Fachbegriffe (Tänze, Startgruppen, Runden, Rollen) stehen in `src/kern/begriffe.cpp`. Neue Übersetzungen richten sich danach.

## Oberfläche

- `src/app/sprache.*`: Wahl speichern (`oberflaeche/sprache` in den Rechnereinstellungen), Übersetzungen laden, Datums- und Zahlenformate umstellen.
- Vorgabe ist Deutsch, auch auf einem englischen System. Eine Einstellung „wie das System“ kommt erst, wenn auch die Kern-Meldungen übersetzt sind. Sonst sähen Nutzer mit englischem System ein Gemisch.
- `TANZTURNIER_SPRACHE=de|en` geht der gespeicherten Wahl vor.
- `--selbsttest`, `--druck-beispiele` und `--video-…` laufen immer deutsch.
- Datum anzeigen: `anzeigeLocale().toString(d, datumsmuster(QStringLiteral("ddd dd.MM.")))`, nie `QLocale(QLocale::German)`.
- Die Einblendungen der Videoausgabe folgen der Sprache der Oberfläche. Eine eigene Sendesprache gibt es nicht.
- Namen aus dem Kern (Turnier, Runde, Tanz, Zustand, Listenname, Planregel) für die Anzeige immer über `src/app/anzeigenamen.*` holen. Feste Texte stehen dort in `kKerntexte`, Kontext `Kern`.

### Texte übersetzen

1. Text im Quelltext in `tr("…")` setzen.
2. `cmake --build build/<preset> --target uebersetzungen` übernimmt neue Texte in die `.ts` und entfernt weggefallene.
3. In der `.ts` übersetzen (Qt Linguist oder Texteditor) und `type="unfinished"` entfernen. Unfertige Einträge erscheinen deutsch.
4. Neu bauen.

Regeln:

- Eigene Fensterklassen brauchen `Q_OBJECT`, Klassen in `.cpp`-Dateien `Q_DECLARE_TR_FUNCTIONS`. Sonst sucht Qt den Text unter dem Namen der Basisklasse und findet ihn nicht. Der Test `uebersetzungskontexte` meldet solche Klassen.
- Freie Funktionen `tr()` im Namensraum `tz` nutzen den Kontext `tz`.
- Texte, die in die Veranstaltungsdatei gehen, nicht übersetzen. Das gilt auch für Vermerke. Tanznamen in Auswahllisten deshalb aus den Daten des Eintrags lesen, nicht aus dem angezeigten Text. Der Zeitplan speichert deshalb „Pause“ immer deutsch und übersetzt nur die Anzeige.
- `tst_sprache` prüft, dass Übersetzungen dieselben Platzhalter (`%1` …) nennen.

Der Bau braucht `lrelease` und `lupdate` aus Qt Linguist (`docs/bauen.md`). Ohne sie warnt CMake und das Programm bleibt deutsch.

## Digi-Seiten

- Bis zur PIN: Grundsprache der Veranstaltung (`grundsprache`). Englisch, sobald ein WDSF-Turnier dabei ist, sonst Deutsch. Das Gerät weiß vor der Anmeldung nicht, zu welchem Turnier es gehört.
- Nach der Anmeldung: Sprache des Wertungsrichters (`spracheDesWertungsrichters`), Spalte „Sprache am Gerät“ in Stammdaten → Wertungsrichter. Ohne Eintrag nach der Nation: Deutsch für GER, AUT, SUI und LIE, sonst Englisch. Ohne Nation: Deutsch bei eingetragenem Landesverband, sonst die Grundsprache. Änderungen kommen am angemeldeten Gerät mit dem nächsten Abgleich an (3 s).
- Am Gerät umstellbar (Anmeldeseite, „Aa“). Die Wahl hält bis zur nächsten An- oder Abmeldung oder bis der Turnierrechner für den Wertungsrichter eine andere Sprache schickt.
- Dateiformat: `wertungsrichter[].sprache` = `de` oder `en`, fehlt bei „Automatisch“. Schnittstelle: `GET /api/digi/v1/start` (ohne Anmeldung) und `wertungsrichter.sprache` in `anmelden` und `auftrag`.
- Namen von Turnier, Runde und Tanz schickt der Turnierrechner zusätzlich englisch (`turnierEn`, `rundenNameEn`, `nameEn`). Der Wechsel geht deshalb auch ohne Verbindung.
- Fehler übersetzt das Gerät nach dem Fehlercode (`f_<code>` in `TEXTE.en`), der Text des Turnierrechners ist immer deutsch.
- Die Protokolle am Turnierrechner bleiben deutsch.
- `tests/digi-live.mjs` prüft, dass beide Sprachen dieselben Schlüssel und Platzhalter haben.

## Nächste Schritte

1. Kern-Meldungen als Vorlage plus Werte liefern statt als fertige Sätze. Vorher die Stellen lösen, an denen Logik am Wortlaut hängt: `schnittBrauchtBegruendung` in `src/kern/auswertung.cpp` („Turnierbericht“) und `legeNaechsteRundeAn` in `src/kern/ablauf.cpp` („Hinweis: “).
2. Monitor, Tablet und Digi-Verwaltung.
3. Sprache gespeicherter Vermerke und des Turnierberichts je Veranstaltung festlegen (offen, Entscheidung des Nutzers).
4. Englische Fachbegriffe und Regeltexte durch jemanden mit WDSF-Erfahrung prüfen lassen.

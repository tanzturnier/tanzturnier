# UX-Prüfung aus der Turnierpraxis – 2026-12-20

Prüfer: `pruefer-ux-turnierpraktiker` (Wertungsrichter und Turnierleiter mit Erfahrung aus bisherigen Turnierprogrammen). Erster vollständiger Durchgang.
Befunde sind Hinweise, keine Tatsachen: vor einer Änderung nachprüfen.

## Grundlage

- Selbsttest mit Bildschirmfotos, Druckbeispiele, Code in `src/app`, `src/kern`, `src/server/web`.
- Echt bedient: Demomodus (Turnierfenster, Druckdialog, Sicherungen), Digi-, Verwaltungs- und Tablet-Seite im Browser.
- Einschränkung: Bauordner war älter als einige Quellen (nicht neu gebaut); Selbsttest brach mit rc=139 ab, daher fehlen Bilder zu Turnier-Allgemein, Startliste, Starter, Sicherung, Netz.

## Urteil

Mit Einschränkungen. Der geführte Ablauf (Schrittleiste, Unterlagen-Spalte, gesperrter Weiter-Knopf mit Grund) trägt einen Umsteiger durchs Turnier. Bremsen: rote „BLOCKIERT"-Meldungen für normale Wartezustände, Wiederholungen, und eine Abschlussliste, in der offene Punkte abgehakt statt erledigt werden.

## Befunde

| # | Art | Schwere | Bildschirm | Kern | Vorschlag | Fundstelle | Status |
|---|---|---|---|---|---|---|---|
| B1 | Führung fehlt | blockiert | Turnierende, „Offene Punkte vor dem Abschluss" | Offene Punkte sind ankreuzbar; Haken = „geprüft" (nur im Tooltip), danach Abschluss z. B. ohne Ergebnisliste möglich. Widersprüchliche Zeilen wie „✓ Ergebnisliste nicht erstellt". | Knopf je Zeile („Ergebnisliste anzeigen …"); „Trotzdem abschließen" nur mit Pflicht-Begründung; offene vor erledigten Punkten. | `src/app/ablaufseite.cpp` 734, 1947–1952; `src/kern/abschluss.cpp` 55/59 | umgesetzt 2026-12-20 |
| B2 | unklar | stört | Kopfbanner im Ablauf | Jeder Wartezustand rot als „BLOCKIERT" (z. B. 0 von 5 Paaren anwesend). „NÄCHSTER SCHRITT" wiederholt nur den Knopftext. | Zustand „WARTET" (gelb) mit Zahl; „BLOCKIERT" nur für echte Fehler. | `src/app/ablaufseite.cpp` 944–955 | umgesetzt 2026-12-20 |
| B3 | zu viel / Führung fehlt | stört | Prüfung vor dem Start, zu wenige WR | Derselbe Satz fünfmal; einziger Ausweg „Genehmigung liegt vor", „Wertungsrichter ergänzen" fehlt; Datum im ISO-Format. | Blocker einmal oben, Knöpfe „Wertungsrichter zuteilen …" und „Genehmigung eintragen …"; Datum 19.12.2026. | `src/app/ablaufseite.cpp` 245–280, 920–927 | umgesetzt 2026-12-20 |
| B4 | unklar | stört | Digi-Seite, Digi-Verwaltung | Kein Turniername im Digi-Kopf; Spalte „Turnier" leer bei Turnieren ohne freien Titel. | Anzeigenamen senden („Hgr. C Standard · Vorrunde"). | `src/server/digidienst.cpp` 930, 1027, 1351, 1356 | umgesetzt 2026-12-20 |
| B5 | Gewohnheit / Tastatur | stört | Wertungen erfassen (Kreuzzettel) | Kein „Zettel fertig, nächster WR" per Tastatur; Pflicht-Kästchen „vollständig"; keine Tastenkürzel im Ablauf. | Strg+Eingabe = fertig + nächster WR; Bild-ab/-auf blättern; Kürzel für Weiter. | `src/app/ablaufseite.cpp` 107–115, 479–528 | umgesetzt 2026-12-20 (Strg+Eingabe, Bild ab/auf, Strg+→; Eingabe am letzten Feld nur bei vermerktem Zettel) |
| B6 | unklar | stört | Tablet der Turnierleitung | Kopplung steckt unter „Digis …", wo Papierwerter es nicht suchen. | Knopf neben „Drucken …" oder Menü „Turnier". | `src/server/web/tablet.html`, `src/app/digiseite.cpp` | umgesetzt 2026-12-20 (Knopf im Turnierfenster neben „Drucken …“; Hinweis steht in `src/server/web/app.js`) |
| B7 | zu viel | stört | Turnierfenster, Reiter „Runden" | „Neu beginnen …" auch bei laufendem Turnier; Rückfrage „Alle Runden werden ersetzt. Fortfahren?" ohne Hinweis auf Wertungsverlust; Entwicklerbegriff „Startwert". | Konkrete Rückfrage mit Zahl der Wertungen, vorher Sicherung; „Startwert" unter „Erweitert". | `src/app/runden.cpp` 342, 1007 | umgesetzt 2026-12-20 |
| B8 | unklar | stört | ESV-Ergebnisdatei | Bis zu 53 ungruppierte rote Fehlerzeilen, kein Weg zur Korrekturstelle. | Nach Art gruppieren, Knopf „Wertungsrichter bearbeiten …"; Schnittstellenversion unter „Erweitert". | `src/app/exportdialoge.cpp` | umgesetzt 2026-12-20 |
| B9 | unklar | Kleinigkeit–stört | Mehrplatz-Hinweise | „Stufe 2a/2b", „Sperre", „Fingerabdruck", „Multicast/Broadcast". | „Dieser Rechner zeigt nur an; geändert wird am Hauptrechner X." | `src/app/hauptfenster.cpp` 2904, 3018, 3980; `src/app/netzdialoge.cpp` | umgesetzt 2026-12-20 (auch Turnierfenster: „Bearbeiten übernehmen“, „wird an Rechner „X“ bearbeitet“) |
| B10 | zu viel | Kleinigkeit | Listen drucken | 16 Listen, 10 ausgegraut, darunter AJS- und Stichrunden-Listen, die beim Turnier nie vorkommen. | Grundsätzlich unmögliche Listen ausblenden; Ausgrauen nur für „noch nicht". | `src/app/druckdialog.cpp` 237–277 | umgesetzt 2026-12-20 |
| B11 | unklar / Gewohnheit | Kleinigkeit | Hauptfenster, Navigation | „Tanzturnier" statt Veranstaltungsname; Turnierliste ohne Zustandszeichen; Klick vs. Doppelklick mit verschiedener Bedeutung; abgeschnittene Tageszeile. | Veranstaltungsname als Kopf, Zustandszeichen, Doppelklick = Turnierfenster. | `src/app/hauptfenster.cpp` 3079–3104, ab 3164 | umgesetzt 2026-12-20 |
| B12 | zu viel | Kleinigkeit | Seite „Veranstaltung" | Regelwerksverwaltung mitten in den Stammdaten; keine Prüfung „bis ≥ von". | Unter „Erweitert …"; Datumsprüfung. | `src/app/seiten.cpp` 639–659, 892–913 | umgesetzt 2026-12-20 |
| B13 | zu viel | Kleinigkeit | Check-in | „Einstellungen" dauerhaft über der Suche; zwei Sprechweisen für Anwesenheit. | Hinter Knopf „Einstellungen …"; einheitliche Spalte. | `src/app/checkin.cpp` | umgesetzt 2026-12-20 |
| B14 | zu viel | Kleinigkeit | Turnierende, „Nachweise" | „Abweichende WR-Zahl genehmigt" auch bei regulärer Zahl; doppelt zur Prüfung. | Nur wenn nötig, vorbelegt. | `src/app/ablaufseite.cpp` 726, 1926 | umgesetzt 2026-12-20 |
| B15 | unklar | Kleinigkeit | Sicherungsdialog | Knopf „Close" englisch (Qt-Übersetzung fehlt vermutlich); „Jetzt sichern" aktiv vor erstem Speichern. | qtbase-Übersetzung laden; Knopf sperren mit Grund. | `src/app/sicherungsdialog.cpp` | umgesetzt 2026-12-20 |
| B16 | unklar | Kleinigkeit | verschiedene | Uneinheitliche TSO-Fundstellen; Turnierzustand klein und grau; Digi zeigt vor Anmeldung „keine Verbindung". | Einheitlich „TSO F I …"; Zustand als farbiges Feld; „nicht angemeldet". | `src/app/runden.cpp`, `src/app/turnierfenster.cpp` 177, `src/server/web/digi/digi.js` | umgesetzt 2026-12-20 (Oberfläche: TSO F I 6.7.3/6.5.4.3; Zustand als Feld mit Zeichen und Farbe; Kern-Texte in `qualifikation.cpp`, `ablauf.cpp`, `aufstieg.cpp` jetzt „(TSO F I …)“) |
| B17 | Gewohnheit | Kleinigkeit | Menüs | Kein Menü „Bearbeiten"/Rückgängig, kein Menü „Hilfe". | Hilfe-Menü mit Kurzanleitung und Tastenkürzeln. | `src/app/hauptfenster.cpp` 2735–2800 | umgesetzt 2026-12-20 |

## Umsetzungsstand (2026-12-20, abends)

- Gebaut in `build/mac`: ctest 30/30, Selbsttest bestanden (347 Prüfungen).
- Alle Befunde B1–B17 umgesetzt. Zuletzt (2026-12-20, spät):
  - B5: Strg+Eingabe (macOS ⌘+Eingabe) vermerkt den Zettel und wechselt zum nächsten offenen Wertungsrichter; Bild ab/auf blättert; Strg+→ löst „Weiter“ aus; Eingabe am letzten Feld wechselt, wenn der Zettel als vollständig vermerkt ist, sonst Hinweis. In „Hilfe → Tastenkürzel …“ eingetragen.
  - B6: „Tablet der Turnierleitung …“ oben rechts im Turnierfenster; Hinweis am Tablet (`src/server/web/app.js`) nennt den Ort.
  - B9: Turnierfenster ohne „Sperre“: „Bearbeiten übernehmen“, „Nur Ansicht: Turnier wird an Rechner „X“ bearbeitet“; Gründe als ganze Sätze; „Stufe 2b“ aus dem Konflikttext.
  - B14: Nachweis WR-Zahl nur, wenn die Genehmigung nötig war oder vermerkt ist; Haken und „durch, am“ aus der Prüfung vor dem Start.
  - B16: Fundstellen „TSO F I 6.7.3“ und „TSO F I 6.5.4.3“ (laut `docs/tso-2027-abgleich.md` für TSO 2027; Fassung 2026 nicht gegengeprüft); Fundstellen im Kern ohne „TSO“-Vorsatz („(F I 6.5.4.4)“ u. a. in `src/kern/qualifikation.cpp`) noch nicht vereinheitlicht; Turnierzustand als farbiges Feld mit Zeichen (○ ● ✓ ✕).
  - Rückfragen im geführten Ablauf (Check-in, Qualifikation) nennen die Zahl der erfassten Wertungen, sichern vorher, Vorgabe „Nein“ – gemeinsame Funktion mit dem Reiter „Runden“.
- Nebenbei: toter Kommentarblock in `hauptfenster.cpp` (2223 Zeilen) und `seiten.cpp` entfernt.
- Absturz rc=139 tritt nur mit `--selbsttest --bildschirmfoto` auf und bestand schon vor den Änderungen.

## Streichliste

- „Version der Schnittstelle" im ESV-Dialog → Erweitert.
- „Startwert" der Auslosung → Erweitert bzw. nur im Turnierbericht.
- AJS- und Stichrunden-Listen im Druckdialog bei DTV-Skating-Turnieren → ausblenden.
- Regelwerk einspielen / exportieren / Vorhanden auf der Seite Veranstaltung → Erweitert.
- Check-in-„Einstellungen" → hinter einen Knopf.
- Nachweis „Abweichende WR-Zahl genehmigt" am Turnierende → nur wenn nötig.
- Wiederholte TSO-Hinweise, die das Banner doppeln → weg.
- „Regel 9" in jeder Zeile der Endrunden-Ergebnisansicht → nur bei Regel 10/11.
- „+ Turnier" in der Navigation → entbehrlich neben „Neues Turnier".

## Gut gelöst

- Schrittleiste mit „Unterlagen"-Spalte je Schritt und Vorschau – besser als gewohnt.
- Weiter-Knöpfe nennen die Handlung („Wertung starten", „Nächste Runde anlegen").
- „Turnier öffnen" nach Tagen mit Zustandszeichen, jedes Turnier im eigenen Fenster – wie gewohnt.
- Digi-Seite: große Felder, „1 von 6 Kreuzen · noch 5 offen", „am Rechner gesichert".
- Gefährliche Aktionen mit Begründungspflicht (Ersatz-WR, Disqualifikation, neue PINs).

## Nicht geprüft

- Turnierdaten/Allgemein, Starter, WR- und Turnierleitungslisten live (nur Code).
- Netzdialoge, Sonderfall-Dialoge, Tastaturbedienung live, Vorschau-Fenster, gekoppeltes Tablet, Saalmonitor, Videoausgabe, HTML-Export im Browser.

## Nebenbei gesehen (außerhalb UX)

- Selbsttest bricht mit rc=139 nach „Vorschau: Format umstellen und als PDF speichern" ab (`src/app/demo.cpp` um 2710).
- Qualifikationsansicht: bei gleicher Kreuzzahl Einzelplätze statt Platzbereich („8.–12.") – fachlich prüfen.
- Druckbeispiele: Fußzeile „nach (nicht geladen)", leere Zeile „Regelwerk" im Turnierbericht – vermutlich nur ohne geladenes Regelwerk.
- Dieselbe Runde heißt im Druckdialog „Vorrunde", anderswo „General Look".
- Webserver lauscht im Demomodus auf allen Netzadressen (Datenschutz-Thema).

## Zweiter Durchgang (2026-12-20, abends)

Urteil: mit Einschränkungen, deutlich besser als im ersten Durchgang. Grundlage: Selbsttest-Bildschirmfotos und Code, keine Live-Bedienung (B4, B10, B15, Netzdialoge, Hilfe und Tastenkürzel nicht gesehen).

Nachprüfung: erledigt B6, B11 (kleiner Rest), B12, B13, B14; laut Code erledigt B3, B9, B17; teilweise B1, B2, B5, B7, B8; neu verschlechtert B16 (Zustandsfeld abgeschnitten); nicht nachgeprüft B4, B10, B15.

| # | Art | Schwere | Kern | Vorschlag | Fundstelle | Status |
|---|---|---|---|---|---|---|
| B18 | unklar | stört (hoch) | Zustandsfeld oben rechts im Turnierfenster in der Höhe abgeschnitten, Text unlesbar (selbst im Bildschirmfoto bestätigt). | Höhe an Reiterleiste anpassen oder in die Titelzeile verlegen. | `src/app/turnierfenster.cpp` 38–41, Stil `#turnierstand` | umgesetzt 2026-12-20: Zustandsfeld, Sperrhinweis, „Tablet der Turnierleitung …“ und „Drucken …“ in eigener Kopfzeile über den Reitern; Bildschirmfoto geprüft („● läuft · ER: 6“ vollständig lesbar) |
| B19 | zu viel / unklar | stört | Turnierende: dreimal rot gesperrt („BLOCKIERT – 5 offene Punkte", „NICHT ABSCHLIESSBAR", „Gesperrt – Grund oben"); fehlende Unterlagen sind normale Restarbeit. | Banner gelb „WARTET – 5 Punkte vor dem Abschluss offen", inneren roten Kasten streichen. | `src/app/ablaufseite.cpp` 1062–1064, 2130–2146 | umgesetzt 2026-12-20: fehlende Unterlagen = gelb „WARTET – N Punkte vor dem Abschluss offen“; nur Fehler (Wertungsgericht, Eingabefehler, keine Endrunde) = „BLOCKIERT“; innerer roter Kasten durch neutrale graue Zeile ersetzt |
| B20 | Führung fehlt | stört | „1 Fehler im Wertungsgericht (TSO D 8)" ohne Knopf; Liste nur ~3 Zeilen hoch, Rest per Scrollen; „Trotzdem abschließen …" sieht aus wie die normalen Knöpfe. | Knopf „Wertungsgericht prüfen …"; Liste ohne Scrollen; „Trotzdem abschließen …" kleiner neben den Hauptknopf. | `src/app/ablaufseite.cpp` 800–810, 2146 ff. | umgesetzt 2026-12-20: Knopf „Wertungsgericht prüfen …“ (öffnet die WR-Zuteilung); Liste ohne inneres Scrollen, so hoch wie die Punkte; „Trotzdem abschließen …“ als flacher Textknopf rechts neben dem Hauptknopf |
| B21 | Gewohnheit / Tastatur | stört | Neue Kürzel nur im Hilfe-Menü, nicht in der Hinweiszeile unter dem Zettel. | Hinweiszeile und Tooltip ergänzen. | `src/app/ablaufseite.cpp` 1628 | umgesetzt 2026-12-20: Hinweiszeile unter dem Zettel (Kreuz- und Endrunde) und Tooltip am Kästchen mit Strg/⌘+Eingabe, Bild ab/auf, Strg/⌘+→ |
| B22 | unklar | Kleinigkeit–stört | ESV: nur WR-Fehler gruppiert, Offizielle einzeln; „▸" nicht als aufklappbar erkennbar; Knopf „Offizielle" statt „Turnierleitung"; voller Systempfad. | Offizielle gruppieren, Knopf umbenennen, nur Dateiname + „Im Finder zeigen". | `src/app/exportdialoge.cpp` | offen |
| B23 | zu viel | Kleinigkeit | „Neu beginnen …" bei laufendem Turnier weiter oben rechts, als randloser Text. | Ins Menü „Turnier" oder unter „Erweitert". | `src/app/runden.cpp` 475 | offen |
| B24 | Gewohnheit | Kleinigkeit | Tabelle „Turniere der Veranstaltung" und „Geöffnete Turnierfenster" ohne Zustandszeichen; „+ Turnier" doppelt. | Spalte „Stand", Zeichen bei geöffneten Fenstern, „+ Turnier" streichen. | `src/app/hauptfenster.cpp`, `einstellungsseiten.cpp` | umgesetzt 2026-12-20: Spalte „Stand“ (Zeichen + Kurzstand) in „Turniere der Veranstaltung“, Zeichen bei geöffneten Turnierfenstern, „+ Turnier“ gestrichen (Menü Turnier → Neues Turnier, Kurzanleitung angepasst) |
| B25 | unklar | Kleinigkeit | Check-in-Knopf „Einstellungen …" anders gestaltet; leere Spalte „IDs". | Einheitlicher Knopfstil; „IDs" nur mit Werten. | `src/app/checkin.cpp` | umgesetzt 2026-12-20: „Einstellungen …“ als gewöhnlicher Knopf (nicht default/autoDefault, kein Tab-Fokus); Spalte „IDs“ nur mit Werten |
| B26 | fachlich falsch | stört | Abschlussliste verlangte „Unterschriften von Turnierleiter und Beisitzer“ als offenen Punkt. Laut Wertungsrichter/Turnierleiter unterschreibt vor Ort niemand mehr; die Unterlagen gehen in die ESV, TL und Beisitzer signieren dort digital. TSO 2027 D 7.2 verlangt Unterschriften nur bei papierhafter Durchführung. | Unterschrift nur bei papierhafter Durchführung; sonst Hinweis auf die ESV. | `src/kern/abschluss.cpp`, `src/app/ablaufseite.cpp`, `src/druck/unterlagen.cpp` | umgesetzt 2026-12-20: Einstellung „Papierhafte Durchführung (Unterlagen werden vor Ort unterschrieben)“ am Turnierende, Vorgabe aus (Datei-Feld `papierhaft`, `unterschrieben` weiter gelesen/geschrieben); im Normalfall kein offener Punkt, neutrale Hinweiszeile zur ESV-Übermittlung, Turnierbericht ohne Unterschriftslinien; offen: ob die ESV-Datei erstellt wurde, merkt sich das Programm noch nicht |

Nebenbei: Demo „Großes Turnierwochenende" ordnet in der Navigation Turniere „So 20.12." zu, die in der Tabelle mit Sa 19.12. stehen – Tageszuordnung prüfen.

- ESV-Merker (2026-12-20): Nach erfolgreichem Speichern der ESV-Ergebnisdatei wird `esvErstellt` am Turnier gesetzt. Bei DTV-Turnieren ohne papierhafte Durchführung ist „ESV-Ergebnisdatei nicht erstellt" ein offener Punkt (normaler Arbeitsstand, gelb) mit Knopf „ESV-Ergebnisdatei speichern …". Test `abschlussEsvDatei`. Der Merker wird nicht zurückgesetzt, wenn sich Ergebnisse danach noch ändern.

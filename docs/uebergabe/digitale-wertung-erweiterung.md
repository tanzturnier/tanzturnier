# Übergabe: Erweiterung der digitalen Wertung („Digis“)

Stand 2026-12-20, Arbeit auf Wunsch des Nutzers pausiert (Limit). Nichts committet.

## Auftrag in zwei Sätzen

Die Browser-Wertung der Wertungsrichter (http im LAN, keine App) um absolute Wertung (AJS) je Tanz, „alle Bögen da“ mit optionaler Weiterleitung zur Auswertung, Zurücksetzen einzelner Geräte, feste Gerätebindung und eine kurze Vergleichs-Prüfsumme ergänzen. Grundsätze bleiben: Spalte nur aus der Sitzung, Fingerabdruck je Freigabe, nichts in geänderte Runden, alles im verketteten Protokoll, nie PINs/Tokens im Protokoll, Verwaltung nur vom Turnierrechner. Vollständiger Auftragstext: siehe Auftrag der Aufsicht (Punkte 1–8, „Bauen und Prüfen“, „Bericht“).

## Stand je Punkt

| Punkt | Stand |
|---|---|
| 1 AJS auf dem Gerät | **angefangen** (nur Server-Grundlagen, siehe unten). Gerät (`digi.js`), Absenden (`sendeAbAjs`), Reiter und Tests fehlen. |
| 2 Alle Bögen da / direkt zur Auswertung | **nicht begonnen** (nur Struktur `DigiRundenstand` und Deklarationen in `digidienst.h`). |
| 3 Gerät zurücksetzen | **nicht begonnen** (nur Deklarationen). |
| 4 Gerätebindung | **nicht begonnen** (nur Deklarationen und Member `m_bindungen`, `m_beendet`). |
| 5 Prüfsumme | **fertig, ungeprüft**: freie Funktion `kurzePruefsumme()`. Noch nicht in Absendung, Auftrag, Status, Protokolltext oder Reiter verdrahtet. |
| 7 Tests | **nicht begonnen**. Die vorhandenen Tests laufen unverändert durch (siehe unten). |
| 8 Doku | **nicht begonnen** (`docs/digitale-wertung.md`, arc42 unverändert). |

Geprüft: `cmake -S . -B build/digi2 -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt && ninja -C build/digi2` baut ohne Fehler und ohne neue Warnungen. `ctest --test-dir build/digi2 -R "digi|server|qrcode|speicher"`: 6/6 bestanden (tst_digi, tst_digiablage, tst_qrcode, tst_speicher u. a.). Selbsttest, Browser und `tests/digi-live.mjs` wurden mit dem Zwischenstand **nicht** ausgeführt.

## Was schon im Code steht (alles additiv, Kreuz-/Platzrunden unverändert)

`src/server/digidienst.h`
- `DigiFreigabe`: neu `int tanz = -1` (AJS: eine Freigabe **je Tanz**), `std::string ajsAbdruck`.
- `DigiBogen`: neu `tanz = -1`, `werte2` (zweiter Wert im Solotanz), `pruefsumme` ("sha256:…"), `uebernommen`, `verworfen` (Zähler), `ajsAbdruck`.
- `DigiRundenstand {freigegeben, eingeteilt, da, alleDa, befunde}`.
- Freie Funktionen: `kurzePruefsumme`, `digiAjsAbdruck`, `ajsBogenStehtImModell`, `entferneAjsDigiWerte` (alle **definiert**).
- `Schluessel` der Bögen ist jetzt `tuple<Turnier, Runde, WR, Tanz>` (Tanz −1 = ganze Runde).
- Signale `entwurfGeaendert/bogenEntsperrt/bogenAbgesendet` haben einen 4. Parameter `tanz` (Empfänger-Lambdas mit drei Parametern bleiben gültig, deshalb baut `hauptfenster.cpp` unverändert).
- Zusatzparameter mit Vorgabe: `bogen(…, tanz=-1)`, `entsperreBogen(…, tanz=-1)`, `meldeUebernahme(…, tanz=-1)` (setzt jetzt `b.uebernommen`).
- **Nur deklariert, noch nicht definiert** (nicht aufgerufen, daher kein Linkfehler): `rundenstand`, `meldeAlleBoegenDa`, `beendeSitzung`, `erneuerePin`, `verwirfEntwurf`, `bindeGeraet`, `loeseBindung`, `setzeGeraetename`, `verwaltungsAktion`, privat `ajsVorgabe`, `leseAjsWerte`, `sendeAbAjs`, `fehlendeAjsWerte`, `pruefsummeVon`, `geraetText`, `beendeSitzungenVon`.

`src/server/digidienst.cpp`
- `trageBogenEin`: AJS-Zweig (Bogen eines Tanzes → `setzeAjsWertung`, ausgefallene Paare nach `Runde::ausfaelle` übersprungen, `erfassteZettel` bei AJS bewusst **nicht** gesetzt, damit `pruefeAbgabe` im Hauptfenster den zweiten Tanz nicht ablehnt).
- `wendeAn` vergleicht auch `ajs.wertungen`; `passtNoch` prüft zusätzlich `ajsAbdruck` und Tanzindex.
- `gibFrei` gibt bei AJS den nächsten noch nicht freigegebenen Tanz frei; neu `gibTanzFrei(t, r, tanz)` mit Prüfungen (`pruefeAjsFestlegung`, Verfahren umgesetzt, `regelnUnlesbar` leer). Ersetzt nicht mehr passende Freigaben der Runde, verwirft Bögen mit anderem Abdruck (`bogen_verworfen`).
- `sperre` sperrt alle Freigaben der Runde (alle Tänze).
- `entsperreBogen(…, tanz)`: bei AJS werden die Werte auch aus der Serverkopie entfernt; `uebernommen=false`; Protokoll mit Tanz und Prüfsumme.
- `sendeAb` arbeitet für Kreuz/Platz wie bisher mit Tanz −1. **TODO:** Weiche `if (istAjs(*f)) return sendeAbAjs(…)` nach den gemeinsamen Prüfungen (Kommentar an `const Schluessel schluessel{…, -1}`).
- `zahlenAusJson` (für `sendeAbAjs`) steht vorbereitet mit `[[maybe_unused]]`.
- `status()` und `rundenUebersicht()` sind noch die alten (kein AJS, keine Prüfsumme, keine Bindung). Ein fertiger Entwurf der neuen Fassung ging beim Abbruch verloren; Inhalt siehe Entwurf unten.

`src/server/digiablage.cpp`: Bögen speichern/laden `tanz` (fehlt = −1), Schlüssel mit Tanz, `meldeUebernahme` mit Tanz, `meldeAbgesendeteNach` meldet mit Tanz. **Noch nicht** in der Ablage: `werte2`, `pruefsumme`, `uebernommen`, `verworfen`, `ajsAbdruck` (Bogen und Freigabe), `bindungen`, `beendet`. Die Formprüfung beim Laden (`werte.size()==taenze.size()`) muss für AJS-Bögen auf `werte.size()==1` angepasst werden.

## Entwurf für den Rest (so geplant, bitte übernehmen statt neu entwerfen)

**AJS-Schnittstelle (in v1, additiv).** Eine AJS-Freigabe sieht für das Gerät aus wie eine Runde mit **einem** Tanz:
`{freigabe, turnierId, runde, passt, turnier, rundenName, art:"ajs", tanz, tanzName, startnummern, taenze:[{name, gruppen, ausgefallen}], ajs:{fassung, verfahren, gruppe, komponenten:["TQ + PS"] bzw. ["TQ","PS"], solo, werte:1|2, min, max, schritt}, bogen:{revision, werte:[[w1…]], werte2:[[w2…]], abgesendet, fertig, fehlend, pruefsumme, verworfen}}`.
- Werte in Hundertsteln, **−1 = offen** (nicht 0, weil `wertMin` aus der Regeldatei kommt).
- Entwurf/Absenden über die vorhandenen Pfade `PUT …/entwurf`, `POST …/absenden` mit `{revision, werte, werte2?, komponenten?, verworfen?}`.
- Server: `komponenten` ≠ eigene Gruppe → 403 `fremde_komponente`; `werte2` im Gruppentanz → 422; Wert nicht −1 und `pruefeAjsWert` nicht leer → 422 `werte_ungueltig`; beim Absenden fehlende Werte (ohne ausgefallene Paare) → 422 `unvollstaendig` `{meldungen}`.
- Manuelle Papierwerte dieses Wertungsrichters für den Tanz in der Serverkopie → 409 `runde_geaendert`.
- `auftrag` liefert AJS-Freigaben nur an Wertungsrichter mit Gruppe; kein Median, keine Werte anderer, keine Toleranz.
- Prüfsumme: `bogenJson` wie bisher, bei AJS zusätzlich `tanz` und `werte2`. Kreuzbögen bleiben bytegleich, damit alte Prüfsummen gleich bleiben.
- Protokoll: `ajs_absendung` / `ajs_korrektur` mit vollständigen Werten, `pruefsumme`, `kurz`. Freigabe-Ereignis `freigabe` mit `tanz`, `verfahren`, `fassung` (schon gebaut).
- Gerät (`digi.js`): bekanntes Verfahren nur `"ajs-3"`, sonst klare Meldung statt Maske. Je Paar eine Zeile (Gruppen wie bei Kreuzen), Solotanz zwei Felder nebeneinander. Eigene Zifferntastatur im Fuß: Ganzzahl-Tasten von ⌊min/100⌋ bis ⌊max/100⌋ und Nachkomma-Tasten aus dem Raster (bei 25: ,00 ,25 ,50 ,75). Unzulässige Kombinationen sind gesperrt, nach gültigem Wert springt der Fokus weiter, ausgefallene Paare werden übersprungen. Zähler „n Werte fehlen“, „Tanz absenden“ erst bei Vollständigkeit. Nach dem Absenden automatisch die nächste offene Freigabe derselben Runde wählen.

**Hauptfenster (kleinste Eingriffe, nach Neulesen von `hauptfenster.cpp`).**
- Lambda `bogenAbgesendet` auf `(int id, int ri, int wr, int tanz)` umstellen, `bogen(…, tanz)` und `meldeUebernahme(…, tanz)` verwenden.
- In `darfEntsperren` nach der `!r`-Prüfung: `if (istAjsRunde(*r)) return ajsBogenStehtImModell(*r, b);`.
- Lambda `bogenEntsperrt` mit `tanz` und AJS-Zweig `entferneAjsDigiWerte(*r, wr, tanz)`.
- Danach eine Zeile für die Weiterleitung, siehe unten.

**Alle Bögen da.** `rundenstand(t, r)`:
- Kreuz/Platz: erwartet = Wertungsrichter der Freigabe; da = Bogen `abgesendet && uebernommen`.
- AJS: Wertungsrichter mit Gruppe, ohne `ajs.ausgefallen`, × alle Tänze; „freigegeben“ erst, wenn jeder Tanz freigegeben ist.
- Befunde: Kreuzzahl je Tanz ≠ `zuQualifizieren` aus den Bogenwerten (Text „B …: Quickstep 2 statt 3 Kreuze (bestätigt)“), `warnungBestaetigt`, offene Korrektur.
- Einstellung `bool digiDirektZurAuswertung = false` in `Veranstaltung` (`modell.h`), dazu `speicher.cpp` schreiben/lesen und Round-trip in `tests/tst_speicher.cpp`.
- Auslöser: nach `meldeUebernahme(true)` im Hauptfenster eine freie Funktion (z. B. in einer neuen Datei `src/app/digiaktionen.*`). Wechsel nur, wenn alles da ist, keine Befunde, `weiterGesperrt(v, t, {})` leer und bei AJS `werteAjsRunde().auswertbar`. Dann `r.beendet` setzen und `schrittWeiter(t)`, per `QTimer::singleShot(0)`, weil das noch im HTTP-Aufruf läuft. Protokoll `alle_boegen` mit `weitergeleitet` und `grund`.
- Ablaufseite: im Schritt Wertung Hinweis „Alle 7 Bögen da“ und `m_weiter`-Text „Zur Auswertung ›“. Nie über die Auswertung hinaus.

**Gerät zurücksetzen und Bindung.** Eine einzige neue Route in `webserver.cpp`: `POST /api/digi/v1/verwaltung/aktion` (lokal, Kopf `X-Tz-Verwaltung`) → `verwaltungsAktion`.
- Aktionen: `sitzung_beenden`, `neue_pin`, `entwurf_verwerfen` (Begründung Pflicht, nur nicht abgesendet), `binden`, `loesen`, `geraetename`, `tanz_freigeben`.
- Beendete Sitzung → 401 `sitzung_beendet`.
- Verwerfen: `verworfen`-Zähler erhöhen, Revision erhöhen. Entwurf/Absenden mit kleinerem `verworfen` → 409 `entwurf_verworfen`. Das Gerät übernimmt dann den Serverstand und löscht den lokalen Entwurf. Achtung, `digi.js` Zeile ~270 sendet sonst den alten Entwurf erneut; der Fall „verlorene Quittung nach Neustart“ muss weiter funktionieren.
- Bindung: Anmeldung mit anderer Gerätekennung (auch mit `ersetzen:true` und per QR-Token, das Token wird dann **nicht** verbraucht) → 409 `geraet_gebunden`, Protokoll `anmeldung_abgewiesen` mit `grund:"gebunden"`. Bindung übersteht „neue PIN“ (einzeln und für alle). Ablage: `bindungen:[{wr, geraet, name}]`, `beendet:[{token, wr}]`.
- Ereignisse: `sitzung_beendet`, `pin_neu`, `entwurf_verworfen`, `geraet_gebunden`, `bindung_geloest`, `geraetename`, alle mit `wer`.
- Doku: Die Gerätekennung ist nur ein Zufallswert im Browser und über http kopierbar. Das ist Bedienschutz, kein Sicherheitsmerkmal.
- Reiter Digis: `digiseite.cpp` wird **gleichzeitig vom Tablet-Helfer geändert** (LeitungsDialog). Deshalb eigene Dialoge in eine neue Datei `src/app/digiaktionen.*` legen (in `src/app/CMakeLists.txt` eintragen) und in `digiseite.cpp` nur kleine Einhänge setzen.
- Neue PIN: Karte über `wrPinListe(v, {ein Eintrag}, basis)` in der Vorschau, kein Autodruck.

**Prüfsumme.** `kurzePruefsumme` (16 Zeichen in 4 Gruppen, 27-Zeichen-Alphabet ohne 0/O/1/I/L/5/S/8/B) in Absenden-Antwort, `bogen` des Auftrags, `status` je Wertungsrichter, Protokolltext („Vergleich K7MQ-…“) und Reiter anzeigen. Doku: Abgleich Gerät↔Rechner, kein Ersatz für WDSF-Prüfsumme/Signatur.

## Stolperstellen

- `digiseite.cpp` ändert parallel der Tablet-Helfer (`LeitungsDialog`, 14:09). Vor jedem Edit neu lesen.
- Im Wertungsschritt behandelt `weiterGesperrt` AJS-Vorrunden über den Endrundenzweig (`istKreuzrunde` ist bei AJS false). Das gehört zum WDSF-Helfer; für die automatische Weiterleitung beachten.
- Der Gesamtbau scheiterte zwischendurch an fremden halbfertigen Dateien (`checkinliste.cpp`): warten und erneut bauen, nicht reparieren.
- `build/mac` nicht benutzen (Programm des Nutzers, Ports 8090/8091). Eigener Ordner `build/digi2`.
- Im Testserver (`digi_testserver`) ruft niemand `meldeUebernahme` auf. Für „alle Bögen da“ dort `bogenAbgesendet` → `meldeUebernahme(true)` verbinden.

## Geänderte Dateien (keine neuen außer dieser Notiz)

- `src/server/digidienst.h`
- `src/server/digidienst.cpp`
- `src/server/digiablage.cpp`

## Prüfbefehle

```
cmake -S . -B build/digi2 -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt
ninja -C build/digi2
ctest --test-dir build/digi2
QT_QPA_PLATFORM=offscreen TANZTURNIER_KEIN_NETZ=1 build/digi2/src/app/tanzturnier.app/Contents/MacOS/tanzturnier --selbsttest
```
Browserprüfung: `build/digi2/src/server/digi_testserver <eigener Port>`, headless wie in `tests/digi-live.mjs`, Bilder nach `build/digi2-bilder`.

## Offene Fragen an den Nutzer

- AJS-Korrektur je Tanz (so entworfen) statt für die ganze Runde: einverstanden?
- Soll die Gerätebindung beim Erzeugen neuer PINs für alle bestehen bleiben (Entwurf: ja)?
- Zählen auf Papier erfasste Zettel bei „Alle Bögen da“ mit? Entwurf: nur Digi-Bögen; gemischte Runden zeigen den Hinweis nicht.

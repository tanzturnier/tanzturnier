# Übergabe: WDSF-Vorgaben aus den Chairperson-Unterlagen (Stand 2026-12-20, pausiert)

## Auftrag
Die Auswertung der WDSF-Chairperson-Unterlagen (docs/wdsf-regeln-abgleich.md, Nachtrag N1–N6; docs/offene-punkte.md) in Regelkern und `regelwerk/wdsf-2027.json` umsetzen. Grundsatz des Nutzers: bei WDSF-Turnieren gelten die WDSF-Vorgaben, Nutzerangaben treten zurück; Werte als Daten, Verfahren als Code, Lader streng.

## Fertig und geprüft
Geprüft mit `cmake --build build/wdsf` (Kern, Daten, Tests) und `QT_QPA_PLATFORM=offscreen ctest --test-dir build/wdsf -j8`:
- tst_ajs: 31/31 bestanden (10 neue Testfälle, erfundene Daten).
- Alle übrigen Tests bestanden, außer `tst_druck::katalog` (erwartet 8 Listen auf Ebene Veranstaltung, gefunden 9). Das kommt von einem anderen Helfer (Druckkatalog), nicht von diesem Auftrag.

Je Punkt:
1. **AJS-Toleranz je Turnierform und Rundentyp** (HB 4.2): `ajs.geltung[].toleranz` (Objekt Rundentyp → Hundertstel), `ajsToleranzvorgabe()`. Vorbelegt in `stelleRundeAufAjsUm` und `legeFolgerundeNachAjsAn`. Eine Abweichung steht im Ausdruck (`ajsVermerke`: „abweichend von der Vorgabe …“). Ersetzt AJS-A1.
2. **Fehlende Turnierformen:** `WDSF KM`, `WDSF Grand Slam`, `WDSF Super Grand Prix`, `WDSF World Cup`, `WDSF Continental Cup`, `WDSF SubKM`.
   - Super Grand Prix: `festlegung: "chairperson"`, also keine Vorgabe; der Dialog verlangt eine Wahl, der Ausdruck vermerkt „von der Chairperson festgelegt“. Das ist eine Nutzerangabe ohne WDSF-Fundstelle.
   - Cups: `ermessen: true`, d. h. wählbar, aber nicht vorgesehen.
3. **WR-Zahlen:**
   - WM, KM, World Open, Super Grand Prix und die Cups haben `wertungsrichterZulaessig` [8, 10, 12]; Grand Slam [10, 12].
   - `pruefeWertungsgericht` meldet eine gerade, ausdrücklich zulässige Zahl nicht mehr als Fehler und warnt nicht mehr „mehr als vorgesehen“. Für DTV ändert sich nichts, das prüft ein Test.
   - `wertungsgerichtslage` liest `zulaessig` aus der Turnierform.
   - Neue Warnung `ajsWertungsrichterHinweis` im Ablaufschritt Prüfung (ablauf.cpp), wenn die Zahl nicht AJS-tauglich ist (nur Startgruppen der AJS-Geltung).
4. **Viertelfinale 25–28 / Halbfinale 13–14** in Folgerunden: `ajsRundentypImTurnier()`, neue Überladung `ajsVorgesehen(regeln, t, ri)`.
5. **Gleichstand am Schnitt (AJS):** Alle Gleichstehenden kommen weiter. Nur beim Schnitt ins Finale darf die Chairperson „keines“ wählen (`AjsAuswahl::wahl/vorschlag`, `ajsWeiterkommende(e, n, zumFinale)`); `legeFolgerundeNachAjsAn` setzt das durch.
   - Finalgröße: Rules E.8.1.2 (6, sonst Chairperson) bleibt maßgeblich vor HB 1.13. Nicht geändert, so dokumentiert.
6. **DQ-Schalter:** `schalter.dqPlatzEndrunde` erlaubt jetzt `letzter` (TSO, unverändert), `letzterDerRunde` (WDSF-Vorgabe) und `aufruecken` (HB 1.4).
   - `setzeGesamtergebnis(..., dqMitPlatz)`; neue Überladungen `gesamtergebnisImTurnier(t, regeln)` und `gesamtergebnisOhneStichrunden(t, const Regelwerk*)`.
   - Ohne Regelwerk wird für WDSF die Fassung zum Turnierdatum genommen (`fassungFuerDatum`), für DTV gilt das bisherige Verhalten.
   - In AJS-Runden wird ein disqualifiziertes Paar Letzter der Runde und kann nicht weiterkommen.
7. **Rückzug (HB 1.22) in AJS-Runden:**
   - Über `Runde::ausfaelle`, ohne Änderung an modell.h. `werteAjs(..., ausfaelle)`: Ab `abTanz` wird nichts verlangt und nichts gezählt.
   - abTanz 0 oder DQ: letzter Platz, bei mehreren geteilt (Annahme).
   - Rückzug mitten in der Runde: Platz nach den bisherigen Punkten. Später erfasste Wertungen werden nicht gezählt und erzeugen einen Hinweis.
   - Ein zurückgezogenes Paar, das sich trotzdem qualifiziert, kommt mit Rückzug vor der Runde in die Folgerunde; niemand rückt nach.
8. **`abzug: "keiner"`:** `setzeAjsAbzug` nimmt dann nichts an. Alte Abzüge werden nicht gerechnet und nicht gedruckt; die Auswertung gibt einen Hinweis.
9. **Lader:** neue Geltungsfelder optional (alte Dateien und gespeicherte Runden bleiben lesbar), Werte streng geprüft (Toleranz aus `toleranzen`, Rundentyp aus `runden`, keine Vorgabe bei `chairperson`). `ajsRegelnJson` schreibt die Felder mit; Rundlauf-Test vorhanden.

## Fertig, aber ungeprüft (App-Bau durch fremde Baustelle blockiert)
Der App-Bau scheitert zurzeit an `src/server/digiablage.cpp` (fremder Helfer, halbfertig). Davor scheiterte er an `netzbetrieb.cpp` und `checkinselbsttest.cpp`. Darum ist das App-Binary in build/wdsf veraltet; der Selbsttest lief zweimal mit dem alten Binary (304 ok, 1 FEHLER, und zwar die unten angepasste Stelle).
- `src/app/ajsdialog.*`:
  - Toleranz-Auswahl zeigt „(Vorgabe)“ bzw. „– Chairperson legt fest –“; Hinweistext zur Vorgabe; Vermerk bei Abweichung.
  - Knopf „Rückzug / Disqualifikation …“ im Reiter Ergebnis; neue Methoden `markiereAusfall`, `hebeAusfallAuf`, `frageAusfall`.
  - Platzspalte zeigt „(D)“ bzw. „(Rückzug)“.
  - Folgerunde: bei Gleichstand ohne Wahl automatisch alle.
  - Kompiliert hat das zuletzt nicht im Gesamtbau. Prüfen!
- `src/app/demo.cpp` (Selbsttest ajsTest): Die Prüfung „ohne Toleranz unvollständig“ wurde ersetzt durch „World Open mit 1,5 vorbelegt“. Neue Prüfung: Rückzug ab Tanz 4 markieren und zurücknehmen.

## Noch nicht begonnen / offen (Reihenfolge-Vorschlag)
1. Gesamtbau abwarten, dann Selbsttest zweimal laufen lassen (Befehle unten). Bei Fehlern im Dialog oder demo.cpp nachbessern.
2. Doku nachziehen (nur offene-punkte.md ist aktualisiert):
   - `src/kern/annahmen.h`: Kommentare AJS-A1 (jetzt Vorgabe aus Daten), A2, A8.
   - `docs/wdsf-ajs-berechnung.md` §7.2: Tabelle A1, A2, A5 (Begründung: 0 verschiebt den Median, Nutzerentscheidung) und A8.
   - `docs/wdsf-regeln-abgleich.md`: Nachtrag „umgesetzt am …“.
   - `docs/regelwerk-format.md`: neue Felder `geltung[].toleranz/festlegung/ermessen` und die Werte von `dqPlatzEndrunde`.
   - `docs/architektur/arc42.md`: Bausteine, ADR-17/18-Bezug, Risiken, Änderungsverlauf.
   - Vermerken, dass die Unterlagen keine AJS-Versionsnummer nennen. Der Vermerk steht schon im JSON-`offen`.
3. Rückzug in WDSF-Skating-Runden: Die Rechnung passt schon. Offen ist, dass das TSO-Nachrücken (F5) auch bei WDSF angeboten wird. Das liegt in der Ablauf-Oberfläche; als offener Punkt dokumentiert.
4. HB 1.4 „aufruecken“ im Finale: Neuberechnung je Tanz nach Skating ohne das Paar ist nicht umgesetzt; heute rücken nur die Plätze auf.
5. Aufrufer von `gesamtergebnisImTurnier(t)` mit Veranstaltung auf die Überladung mit Regelwerk umstellen. Betroffen sind seiten.cpp, druck, html, esv, server, video; alle fremd oder nicht in diesem Auftrag.
6. Nicht Teil dieses Auftrags: Chairperson-Bericht, Solo/Duel-Finale, gesetzte Paare/Freilose, Datenlieferung an die WDSF.

## Entwurfsentscheidungen, Annahmen, Stolperstellen
- Rückzug und DQ in AJS nutzen den vorhandenen `Rundenausfall` (Art Aufgabe bzw. Disqualifikation). Es gibt keine neue Ausfallart, weil das Switches in sonderfaelle, html und druck getroffen hätte.
- Mehrere Paare auf dem letzten Platz teilen ihn (Annahme; Frage 4 offen).
- Abweichende Toleranz wird zur Druckzeit aus `r.ajs.regeln`, Turnierform und Rundentyp berechnet; nichts wird gespeichert.
- World Open `wertungsrichterMin` 8 und Super Grand Prix min 8 sind aus AJS abgeleitet, nicht belegt (Kommentar in der JSON).
- Cups: Rundentypen nicht genannt; Annahme VF/HF/F wie Meisterschaften.
- In `legeFolgerundeNachAjsAn` kann die Referenz `g` nach `push_back` ungültig werden. Deshalb wird danach `t.runden.back().ajs.regeln` benutzt; bei Änderungen beachten.
- Keine Test- oder Selbsttestprüfung fragt die Prüfsumme der WDSF-JSON fest ab.

## Geänderte Dateien
src/kern/ajsregeln.h, src/kern/ajs.h, src/kern/ajs.cpp, src/kern/regelwerk.h, src/kern/auswertung.h, src/kern/auswertung.cpp, src/kern/gesamtergebnis.h, src/kern/gesamtergebnis.cpp, src/kern/sonderfaelle.cpp, src/kern/ablauf.cpp, src/daten/regelwerkdatei.cpp, regelwerk/wdsf-2027.json, src/app/ajsdialog.h, src/app/ajsdialog.cpp, src/app/demo.cpp (zwei kleine Stellen in ajsTest), tests/tst_ajs.cpp, docs/offene-punkte.md, neu: docs/uebergabe/wdsf-vorgaben.md.

## Bauordner und Prüfbefehle
- `cmake -S . -B build/wdsf -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt` (NICHT build/mac)
- `cmake --build build/wdsf`
- `QT_QPA_PLATFORM=offscreen ctest --test-dir build/wdsf -j8`
- Selbsttest zweimal: `QT_QPA_PLATFORM=offscreen TANZTURNIER_KEIN_NETZ=1 build/wdsf/src/app/tanzturnier.app/Contents/MacOS/tanzturnier --selbsttest`

## Offene Fragen an den Nutzer / Widersprüche
- Frage 4: Mehrere Letzte in einem Finaltanz – beide Platz n oder geteilter Mittelwert? Heute: geteilter letzter Platz.
- Frage 5: „Letzter im Tanz“ unter AJS (abgebrochenes Solo, HB 1.9) – nicht umgesetzt.
- Frage 7: Herkunft der Bezeichnung „AJS 3.0“ unbekannt; die Kennung bleibt.
- Widerspruch HB 1.4 (aufrücken) gegen HB 1.2/1.11 (Letzter): Der Nutzer hat „Letzter“ gewählt; „aufruecken“ ist als Schalter vorhanden.
- Widerspruch HB 4.2 (0 für ausgefallenen AJS-WR eintragen) gegen AJS-A5: Der Nutzer bleibt bei AJS-A5, weil eine 0 den Median verschiebt.
- Widerspruch Rules E.8.1.2 (Finale höchstens 6) gegen HB 1.13 (höchstens 8): Die Rules 2027 gelten als neuere Quelle.
- Soll das TSO-Nachrücken bei WDSF-Skating-Runden abgeschaltet werden (HB 1.22 „niemand rückt nach“)?

## Nachtrag 2026-12-20 abends: Rundenfolge WDSF Open fertiggestellt

Ein anderes Werkzeug hatte die Umstellung bis ca. 17:51 Uhr begonnen und unfertig hinterlassen; fertiggestellt im Auftrag „Ja, fertigstellen“.
- Kern: `wdsfOpenRundenfolge`, `wdsfGesetztePaare`, `wdsfGesetzteInFolgerunde`, `rundenplanDesTurniers` (rundenablauf.*), `starterfeldErsteRunde`, `rundenfolgeNichtUmgesetzt` mit Turnier (ablauf.*); Daten `regeln.runden.wdsfOpen`. Bestätigte Freilose (`Meldung::gesetztFuerRunde = 2`, bisher schon gespeichert) fehlen in Runde 1, ihre Zahl wird vom ersten Ziel abgezogen, sie steigen in Runde 2 ein. Über 192 Paaren: Kreuzvorgabe von Hand (Dialog wie bisher).
- Check-in zeigt die Freilose als Hinweis an (neu). Eingabe der Freilose in der Oberfläche fehlt (nur Import).
- Tabellenkorrektur: 12 Paare → [6], 19–24 → [12, 6] nach Management 1.2/1.4 (in 2026 und 2027; 2025 unverändert). Übrige Zeilen bleiben Annahme (Abgleich c3, Frage e7).
- Fassungen: `wdsf-2025.json` und `wdsf-2026.json` sind neu; ihre Quellenangaben nennen Unterlagen, die dem Projekt nicht vorliegen (2025 u. a. veröffentlichte Wertungen einer echten Veranstaltung). Nicht gelöscht, in `offen` als „Annahme – Herkunft unbelegt“ vermerkt. Mit ihnen gilt für ein Turnier 2026 die Fassung 2026 (Werte = 2027), sonst nach der Regel „letzte vorhandene“ bzw. „älteste vorhandene“ die 2027. Entscheidung des Nutzers offen.
- Tests: tst_rundenablauf (neu `wdsfOpenTabelle`; `regelfassung` an die neuen Fassungen angepasst), tst_speicher (`regelwerkFehltWirdGemeldet`: „noch nicht umgesetzt“ jetzt über 192 Paaren, 30 Paare legen die Runde an), Selbsttest `wdsfCheckinTest` (Open-Tabelle mit Freilosen ohne Rückfrage; Dialog über 192 Paaren) und Regelwerksschritt (WDSF 2026/2027).
- Nachweis (build/wdsf2, macOS): Bau ohne Fehler, `ctest` 30/30, Selbsttest zweimal bestanden (je 327 Schritte ok). MSVC/Linux ungeprüft.
- Offen: Kennung der Open-Formen steht im Code (`istWdsfOpenPaarturnier`), nicht in den Daten (ADR-17); Druck/HTML zeigen die Freilose nicht gesondert.

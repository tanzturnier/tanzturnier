# Neue Wettbewerbsart anlegen (Regel-Engine, Schema 2)

Stand: 2026-12-21, Regel-Engine Schritte 0–8 gebaut (arc42 ADR-21, Entwurf `docs/architektur/regel-engine-entwurf.md`). Format der Regeldatei: `docs/regelwerk-format.md`, Abschnitt „Schema 2“. TAF-Dateien: „TAF“ als `verband`, Vorgaben in `docs/wettbewerbsarten/taf-disziplinen.md`, Abschnitt 7.

Grundsatz: Der Ablauf (Phasen, Übergänge, Wahl der Bausteine) steht als Daten in der Regeldatei. Jede Rechnung, die ein Ergebnis bestimmt, ist ein Baustein im Code mit Kennung@Version und Fundstelle. Eine Wettbewerbsart ohne neuen Baustein braucht keine Programmänderung, nur eine neue Regeldatei bzw. Revision.

## 1. Analyse und Fundstellen

- Regeltext der Art lesen (TSO-Teil bzw. WDSF-Regel) und je Schritt die Fundstelle notieren: Rundenfolge, Auswahl je Runde, Wertung, Platzierung der Ausgeschiedenen, Gleichstand, Stichrunde, Zuständigkeiten.
- Vorhandene Analysen: `docs/wettbewerbsarten/*` (Formation, Mannschaft, JMC, Breitensport, ShowDance, TAF). Neue Analyse dort ablegen.
- Prüfen, ob alle Schritte mit den Bausteinen im Katalog gehen (`bausteinkatalog()` in `src/kern/ablaufdefinition.cpp`, Auswertung in `src/kern/verfahren.cpp`). Was nicht geht, ist ein neuer Baustein (Abschnitt 3).
- Unklare Regelstellen nicht raten: als Annahme festhalten (Entwurf Abschnitt 10) oder in der Datei `"status": "offen"` setzen (sperrt den Start, Datei lädt).

## 2. Regeldatei schreiben

- Ausgangspunkt: ein Ablauf aus `regelwerk/dtv-tso-2027.json` oder `regelwerk/wdsf-2027.json`, die Testdatei `tests/daten/regelwerke/schema2/einzel-dtv.json` (vollständig, startbar) oder die Entwurfsbeispiele `formation-dtv.json`, `mannschaft-dtv.json`, `showdance-wdsf.json` (gültig, aber „offen“).
- Kopf und `regeln` wie Schema 1, dazu `"schema": 2`.
- `wertungen`: je Wertungsschema Erfassung, Einheit, Auswertungsbaustein, Rang, Sonderfälle, Gleichstand.
- `ablaeufe`: Phasen mit Typ (`sichtung`/`auswahl`/`platzierung`), Wertung, Auswahlbaustein, Übergängen (`weiter`) und Platzbereich (`plaetze`). Darf eine Runde verschieden gewertet werden: weitere zulässige Wertungen in `weitereWertungen`, Übergänge danach mit `"wenn": {"wertung": [...]}`. Entscheidungen der Turnierleitung als Ziel `entscheidung` mit `optionen` und ggf. `begruendungPflicht` (im Programm: Entscheidungsdialog, Vermerk im Turnierbericht).
- `wettbewerbsarten[]`: `teilnehmer`, `ablauf` bzw. `ablaufJeForm` (eigener Ablauf einer Startgruppe: `ablaufJeStartgruppe`), `bezeichnungen` (z. B. „Mannschaft/Mannschaften“, englisch „team/teams“ – erscheint in Druck, HTML und Oberfläche statt „Paar“), `esv`, `fundstellen`.
- `bausteine.erfordert`: genau die verwendeten Bausteine.
- `fundstellen` an Art, Ablauf, Phase und Bausteinverweis eintragen (Fundstelle des Regeltexts, z. B. „TSO 2027 G I 15.3“).
- Turniere wählen die Art über `Turnier::wettbewerbsart`. Ist der Name leer: genau eine Art → diese, sonst „Einzel“, sonst gesperrt.
- Laden prüft streng (Feldpfad-Meldungen); jedes unbekannte Feld ist ein Fehler. Prüfregeln: `docs/regelwerk-format.md` „Prüfregeln“.

## 3. Neuer Baustein (nur wenn nötig)

- Kennung: `<name>@1`; eine geänderte Rechnung ist immer eine neue Version (`@2`), nie eine Änderung an `@1` (ausgelieferte Dateien und gespeicherte Schnappschüsse verweisen darauf).
- Eintrag im Katalog (`bausteinkatalog()` in `src/kern/ablaufdefinition.cpp`): Facette, `umgesetzt`, Herkunft mit Fundstelle (z. B. „neu (Formation G I 15.3)“), Parameter mit Typ und Bereich, Ausgänge.
- Umsetzung je Facette:
  - Auswertung: in `src/kern/verfahren.cpp` (`findeAuswertung`), Rangrichtung aus dem Baustein.
  - Planung und Auswahl: Funktion in `src/kern/engine.cpp` (`planungen()`/`auswahlen()`), Signatur wie `Planungsbaustein`/`Auswahlbaustein` in `src/kern/engine.h`.
  - Platzierung, Startfolge, Gleichstand: dort, wo der Katalogeintrag es nennt; keine neue Weiche auf `Rundenart`/`Wertungsverfahren` außerhalb von `verfahren*`/`engine*` (Zähler in `tst_verfahren` darf nur sinken).
- Kein Rückfall: Kennt ein Programmstand den Baustein nicht, lehnt er die Datei ab; im Mehrplatzbetrieb lehnt ein solcher Arbeitsplatz die Kopplung mit „Programmstand zu alt“ ab.
- Solange der Baustein nicht gebaut ist: Katalogeintrag mit `umgesetzt = false`, in der Datei nur unter `"status": "offen"`.

## 3a. Ablaufplan prüfen

- Den Ablauf der neuen Datei als Plan ansehen: Veranstaltungsseite → Zeile „Regelwerk“ → „Abläufe …“. Der Reiter „Übersicht“ zeigt alle Abläufe aller Fassungen mit Runden, zulässigen Wertungen und Folgerunden; Doppelklick öffnet den Plan (eigene Fassung vorher über „Regelwerke verwalten“ einspielen).
- Der Plan wird allein aus den Regeldaten gezeichnet: Phasen (blau Auswahl, grün Platzierung, grau Sichtung), Entscheidungen der Turnierleitung (orange Sechseck, Kanten danach gestrichelt), Wege der Rundentabelle (grau), wiederholbare Runden mit Kreispfeil und Höchstzahl.
- Prüfen: jede Phase erreichbar, jede Kante mit der gemeinten Bedingung („wenige Paare“, „sonst“, Bereiche) und Feldherkunft (alle/gewählte/übrige), Platzbereiche und Stichrunden unter dem Plan, „Offen: …“ nur, wo gewollt. Sperrgründe stehen über dem Plan.
- Zum Abstimmen mit dem Verband: „Drucken …“ (Vorschau, PDF, auch englisch). Im Test: `TZ_ABLAUFPLAN_AUSGABE=1 tst_ablaufplan` gibt den Plan als Text aus; `tst_ablaufplan` um die neue Datei erweitern (Knoten, Kanten, Ebenen).

## 4. Beispielrechnungen

- Jeder startbare Ablauf braucht mindestens ein Beispiel (`beispiele[]`): Starter, WR-Zahl, je Runde Phase, Starterfeld und Wertungen, ggf. `entscheidung` (gewählte Option), erwartete Phasenfolge und Plätze.
- Beispiele aus dem Regeltext bzw. aus nachgerechneten echten Turnieren nehmen (Quelle im `name` oder `kommentar` nennen).
- Der Lader rechnet jedes Beispiel über den geführten Ablauf nach; jede Abweichung lehnt die Datei ab. Die Datei beweist so beim Laden, dass Programmstand und Datei zusammenpassen.

## 5. Tests

- `tests/tst_regelwerkschema2.cpp`: Datei lädt; Fehlervarianten je neuer Regel in `tests/daten/regelwerke/schema2/fehlerfaelle.json`.
- `tests/tst_engine.cpp`: Ablauf Runde für Runde (Phase, Feld, Platzbereich, Entscheidung mit Begründung und Vermerk), Sperrgründe.
- Neuer Baustein: eigener Test mit Fundstellenbeispielen (Muster `tests/tst_verfahren.cpp`, `tests/tst_ajs.cpp`), Grenzfälle (Gleichstand, Rückzug, Disqualifikation, fehlende Werte).
- Selbsttest (`--selbsttest`), wenn Oberfläche betroffen ist.

## 6. Vergleichslauf

- `tst_vergleichslauf` vergleicht Ergebnisse und alle Ausgaben (Druck de/en, HTML, ESV, Monitor, Tablet) der Bestandsdateien und Zufallsturniere mit der Referenz unter `tests/daten/vergleichslauf/`.
- Eine neue Wettbewerbsart darf Einzel nicht verändern: der Vergleichslauf muss ohne neue Referenz grün bleiben. Referenzen nur nach ausdrücklicher Freigabe neu erzeugen.
- Der Abschnitt „Regelgrundlage“ des Turnierberichts gehört seit der Nachbesserung zu Schritt 8 (A10.14) zur Byte-Referenz; er nennt Fassung und Revision. Erhöht eine Änderung die `revision` einer mitgelieferten Datei, ändern sich genau diese Zeilen (und die Kopfzeile „# Vergleichslauf … (Revision n)“). Dann: Referenz mit `TANZTURNIER_VERGLEICHSLAUF_NEU=1` neu erzeugen, vorher und nachher mit `diff -r` vergleichen und belegen, dass sich nur diese Stellen ändern (Paket 1: nur die Kopfzeile von `dtv-tso-2027.txt`, weil die Zufallsturniere ihre eingebettete Revision 1 behalten).
- Neue Felder an Starter, Meldung oder Turnier additiv anlegen: nur schreiben und drucken, wenn gesetzt (Muster `Starter::zulassung`, Paket 1). So bleibt Einzel bytegleich.
- Liefert eine neue Prüfung nur Hinweise (Zulassung, Doppelstart), gehören sie in `schrittHinweise` (Prüfschritt, Check-in) und in die Oberfläche beim Melden; Muster `zulassungshinweise` in `src/kern/equality.h`.

## 7. Mitgelieferte Datei und Revision

- Neue mitgelieferte Datei: unter `regelwerk/` ablegen, in `src/app/CMakeLists.txt` (Ressource `regelwerk`) und in `regelwerkDatei` eintragen, Prüfsumme in `tst_regelpruefsummen` festnageln.
- Ausgelieferte Dateien sind unveränderlich. Jede Änderung an der Rechengrundlage einer ausgelieferten Datei: `revision` erhöhen und Prüfsumme neu festnageln. Reine Textpflege (`kommentar`, `hinweis`) ändert nur die erste Prüfsumme, nicht die Rechengrundlage.
- Veranstaltungen behalten den eingebetteten Stand; beim Öffnen mit abweichender installierter Fassung fragt das Programm, die Antwort steht als Vermerk „Regelstand“ im Turnierbericht.

## 8. Doku

- arc42 (ADR-21, Änderungsverlauf), `docs/regelwerk-format.md` bei neuen Feldern, Analyse unter `docs/wettbewerbsarten/`, offene Annahmen im Entwurf Abschnitt 10.

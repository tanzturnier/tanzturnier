# Regeldatei-Format (Schema 1 und 2)

Stand: 2026-12-21. Entscheidung: arc42 ADR-17 „Regelwerk als Daten, Verfahren als Code“.

## Grundsätze

- Je Fassung eine JSON-Datei: `regelwerk/dtv-tso-<kennung>.json`, `regelwerk/wdsf-<kennung>.json`, `regelwerk/taf-<kennung>.json`.
- Alles, was sich zwischen Fassungen unterscheiden kann, steht in der Datei. Der Kern fragt nie nach der Kennung („ist das 2027?“). Er liest nur die Werte. Eine statische Prüfung in `tst_rundenablauf::keineFassungsvergleicheImKern` hält das fest.
- Rechenverfahren bleiben Code, zum Beispiel Skating, Kreuzauswertung, Auslosung und die Fortsetzung der Rundenfolge. Die Datei wählt sie über Kennungen aus. Eine unbekannte Kennung lehnt die Datei ab.
- Mitgelieferte Fassungen liegen als Ressource vor. Sie sind schreibgeschützt und maßgeblich.
- Eigene Fassungen liegen im Benutzerordner `regelwerke/` (AppData). Im Test und im Selbsttest gilt stattdessen `TANZTURNIER_REGELWERKE`.
- Eine eigene Fassung darf keine mitgelieferte Kennung überdecken.
- Strenge Prüfung (`src/daten/regelwerkdatei.cpp`):
  - Pflichtfeld fehlt, falscher Typ, unbekannter Auswahlwert, Lücke oder Überlappung in der Rundentabelle, unbekannte Verfahrenskennung: die Datei wird **abgelehnt**. Die Meldung nennt das Feld, z. B. „Feld regeln.runden.tabelle[2].bis: ganze Zahl erwartet“. Bei einem JSON-Syntaxfehler nennt sie Zeile und Spalte.
  - Es gibt keinen stillen Rückfall auf Vorgaben.
  - Unbekannte Zusatzfelder ergeben nur eine Warnung. Seit 2026-12-21 gehen diese Warnungen auch beim Anmelden mitgelieferter und eigener Dateien nicht mehr verloren: Protokoll (`qWarning`), Statuszeile beim Start und Veranstaltungsdaten → „Regelwerke verwalten“ → „Vorhanden“ (`regelwerkLaderWarnungen`). Auch Zusatzfelder in `turnierarten[k]`, `taenzeJeKlasse[k]` und `startklassenJeGruppe[k]` werden gemeldet.
  - `kommentar` ist in jedem Objekt erlaubt.
- Prüfsumme: SHA-256 über die kanonische Form, also Schlüssel sortiert und kompakt. Einrückung und Schlüsselreihenfolge ändern sie nicht. Sie bleibt unverändert berechnet, damit gespeicherte Summen alter Veranstaltungsdateien weiter passen.
- Zweite Prüfsumme „Rechengrundlage“ (seit 2026-12-21, Regel-Engine-Entwurf Entscheidung 5): SHA-256 über die kanonische Form **ohne** die reinen Textfelder `kommentar` und `hinweis` (auf jeder Ebene) sowie `regeln.offen` und `regeln.nichtUmgesetzt` (`rechengrundlage` in `src/daten/regelwerkdatei.h`, `Regelwerk::pruefsummeRechengrundlage`). Textpflege ändert sie nicht. Sie wird in der Veranstaltungsdatei mitgespeichert (`tsoPruefsummeRechengrundlage`, `wdsfPruefsummeRechengrundlage`, nur zur Information). Beim Öffnen vergleicht das Programm die Rechengrundlage des eingebetteten Stands mit der installierten Fassung (aus dem Inhalt berechnet, nicht aus dem gespeicherten Feld).
- Die Veranstaltungsdatei speichert unter `regelwerk` Folgendes:
  - je Verband die Kennung und die Prüfsumme (`tso`, `tsoPruefsumme`, `wdsf`, `wdsfPruefsumme`) und die zweite Prüfsumme;
  - den vollständigen Inhalt (`tsoInhalt`, `wdsfInhalt`), seit 2026-12-21 **auch bei mitgelieferten Fassungen** (Entscheidung 3). Diese sind mit `tsoMitgeliefert`/`wdsfMitgeliefert` = `true` gekennzeichnet; fehlt das Feld, war es eine eigene Fassung (bis 2026-12-20 wurden nur eigene eingebettet). Ein eingebetteter Stand einer mitgelieferten Fassung gilt nicht als „angepasstes Regelwerk“.
- Je Runde hält die Veranstaltungsdatei ab Format 3 (`kFormatVersion`, Regel-Engine Schritt 6, 2026-12-21) einen Schnappschuss der verwendeten Bausteine fest (`runde.schnappschuss`: `ablauf`, `wertung`, `abgeleitet`, `bausteine` je `{facette, baustein, parameter}`; Facetten wie im Bausteinkatalog: `auswertung`, `planung`, `auswahl`, `platzierung`, `startfolge`, `gleichstand`), dazu `phase`, `phasentyp`, `plaetze`, `feldAus`. An einer Hoffnungsrunde steht zusätzlich `direktWeiter` (Startnummern, die an ihr vorbeigehen); nur dann bekommt die Datei Format 4. Mit einem TAF-Turnier bekommt sie Format 5. Ein Baustein im Schnappschuss, den der Programmstand nicht kennt oder nicht umgesetzt hat, lässt das Laden mit Feldpfad scheitern (wie ein unbekanntes `runde.verfahren`). Altdateien (Format 1/2) bekommen ihn beim Laden aus diesem Regelwerk abgeleitet (`abgeleitet: true`), außer für die noch offene letzte Runde eines Turniers (keine Platzierungsrunde). Felder im Einzelnen: arc42 8.1.
- Beim Öffnen gilt die eingebettete Fassung. Weicht die installierte Datei gleicher Kennung ab (`pruefeRegelstand` in `src/kern/regelfassung.h`):
  - nur Texte verschieden (Rechengrundlage gleich): keine Rückfrage, es gilt die installierte Fassung, Hinweis in der Statuszeile;
  - Rechengrundlage verschieden: Rückfrage „beim gespeicherten Stand bleiben oder wechseln?“, bei mitgelieferten Fassungen mit Hinweis auf den früheren Stand (und die Revisionen, falls verschieden). Sind schon Runden gewertet, warnt sie dabei;
  - Abgelehnte Einbettung (z. B. neueres Schema): Inhalt, Kennzeichen und Prüfsumme bleiben unverändert in der Datei, auch beim Speichern und im Netz. Ist eine Fassung gleicher Kennung installiert, fragt das Programm beim Öffnen, ob der gespeicherte Stand bleiben soll (gerechnet wird in jedem Fall nach der installierten); sonst Hinweis, das Regelwerk gilt als nicht geladen.
  - Gespeicherte Prüfsumme passt nicht zum eingebetteten Inhalt: maßgeblich ist die aus dem Inhalt berechnete, Hinweis beim Öffnen. `…Mitgeliefert: true` gilt nur, wenn die mitgelieferte Fassung gleicher Kennung installiert ist; sonst „angepasstes Regelwerk“ (das Kennzeichen wird trotzdem zurückgeschrieben).
  - Altdatei ohne eingebetteten Inhalt (nur Prüfsumme): wie bisher gilt die installierte Fassung, aber mit sichtbarem Hinweis (Meldungsfenster, bei gewerteten Runden als Warnung) statt nur Statuszeile. Erst danach wird beim Speichern die installierte Fassung eingebettet; ein Speichern ohne diesen Schritt (z. B. Kopie anlegen) lässt die gespeicherte Prüfsumme unverändert.
  - „Beim gespeicherten Stand bleiben“ wird nicht vermerkt; die Rückfrage kommt bei jedem Öffnen wieder, solange die installierte Fassung abweicht.
- Prüfsummen der mitgelieferten Dateien sind im Test `tests/tst_regelpruefsummen.cpp` festgenagelt. Eine Änderung einer ausgelieferten Datei ist nur als neue Revision zulässig (Entscheidung 4); bis zum ersten ausgelieferten Stand werden die Summen dort bei Änderungen neu eingetragen.
- Vergleichslauf: `tests/tst_vergleichslauf.cpp` schreibt je mitgelieferter Fassung eine kanonische Textausgabe (Rundenfolge 1–200, Schnitt, Zufallsturniere, AJS) und vergleicht sie mit `tests/daten/vergleichslauf/<datei>.txt`. Neu erzeugen nur bewusst mit `TANZTURNIER_VERGLEICHSLAUF_NEU=1`.

## Felder

### Oberste Ebene

| Feld | Typ | Pflicht | Bedeutung |
|---|---|---|---|
| `schema` | Zahl | ja | Formatversion `1` oder `2` (Schema 2: Abschnitt „Schema 2“ unten; seit 2026-12-21) |
| `verband` | `"DTV"` \| `"WDSF"` \| `"TAF"` | ja | Verband. TAF seit 2026-12-29 (`regelwerk/taf-2027.json`) |
| `fassung` | Text | ja | Kennung (Buchstaben, Ziffern, `.`, `-`, `_`), z. B. `"2027"`, `"2027-kreisliga"` |
| `anzeigename` | Text | ja | z. B. „TSO 2027“; erscheint in Listen, Bericht und HTML |
| `gueltigAb`, `gueltigBis` | Text | ja | `JJJJ-MM-TT` oder leer (unbegrenzt). Bestimmt die Vorgabe aus dem Veranstaltungsdatum, nur bei mitgelieferten Fassungen (siehe „Vorgabe aus dem Datum“) |
| `quelle` | Text | ja | Quelle der Regeln |
| `basiertAuf` | Text | ja | Kennung der Basisfassung bei abgeleiteten Fassungen, sonst leer |
| `bezeichnung`, `stand` | Text | ja | Langname; Datum der Erfassung |
| `hinweis` | Text | nein | Freitext |
| `revision` | Zahl ≥ 1 | nein (Vorgabe 1) | Revision der Fassung (seit 2026-12-21). Eine ausgelieferte Datei wird nie geändert; Korrektur oder Ergänzung = neue Datei gleicher Kennung mit höherer Revision (Entscheidung 4). Der Lader liest das Feld; mehrere Revisionen gleicher Kennung gleichzeitig im Programm unterstützt die Registry noch nicht (offen, Regel-Engine-Entwurf 4.1) |
| `regeln` | Objekt | ja | siehe unten |
| `wettbewerbsarten` | Liste | ja, nicht leer | Startgruppen, Klassen, Turnierarten mit Tänzen, Turnierformen mit WR-Zahlen (Aufbau wie bisher, Felder siehe `regelwerk/dtv-tso-2027.json`) |

### `regeln.runden`

| Feld | Typ | Bedeutung |
|---|---|---|
| `tabelle` | Liste von `{von, bis, ersteRunde, zweiteRunde}` | Kreuzvorgabe nach Paarzahl (TSO F I 6.5.4.6). Die Liste beginnt bei `endrundePaare + 1`, ohne Lücke und ohne Überlappung. `zweiteRunde` = 0 heißt: danach die Endrunde. Leer heißt: für dieses Regelwerk nicht umgesetzt. Der Kern legt dann keine Kreuzrunden an und meldet das. |
| `wdsfOpen` | Liste von `{von, bis, zielgroessen}`, optional (seit 2026-12-20) | Nur WDSF Open/International Open, Paartanz Standard/Latein: Zielgrößen der Runden nach Paarzahl (ohne Redance). `zielgroessen[0]` = Kreuze der ersten Runde einschließlich der Freilose laut Tabelle; bestätigte Freilose (`gesetztFuerRunde = 2`) werden davon abgezogen, fehlen in der ersten Runde und steigen in der zweiten ein. Jede weitere Zahl ist die Kreuzvorgabe der nächsten Runde, die letzte die Finalgröße (= `endrundePaare`). Der Lader verlangt lückenlose Bereiche ab `endrundePaare + 1` und streng fallende Zielgrößen kleiner als `von`. Über der letzten Zeile: „noch nicht umgesetzt“, Kreuzvorgabe von Hand. `"vorschlag": true` an einer Zeile (auch in `wdsfTabelle`, seit 2026-12-26): Die Zahlen stehen in keiner WDSF-Tabelle, das Programm weist darauf hin |
| `wdsfTabelle` | Liste von `{von, bis, sterne, zielgroessen}`, optional (seit 2026-12-24) | Alle anderen WDSF-Formen im Paartanz und Ten Dance in jeder Form. `zielgroessen` wie bei `wdsfOpen`, dieselben Prüfungen des Laders. `sterne` = höchstens so viele Freilose laut Tabelle (0 = keine vorgesehen); darüber kommt beim Check-in ein Hinweis, keine Sperre. Ten Dance: Bei mehr als drei Zielgrößen gelten nur die letzten drei (höchstens vier Runden); ohne AJS mindestens die Hälfte der Paare in Runde 2. Fehlt das Feld, bleibt es für diese Formen bei der Kreuzvorgabe von Hand |
| `fortsetzung` | `"halbieren"` \| `"teiler"` | Verfahren nach den Tabellenschritten (Verfahrenskennung) |
| `teiler` | Liste von Zahlen | bevorzugte Teiler für `"teiler"`, aufsteigend |
| `mindestpaare` | Zahl | kleinste Paarzahl eines Turniers |
| `mindestpaareTurniertag` | Zahl, optional (seit 2026-12-29, Vorgabe 2) | So viele Anwesende genügen am Turniertag, wenn genug gemeldet waren |
| `endrundePaare`, `endrundeHoechstens` | Zahl | Regelgröße und Höchstzahl der Endrunde |
| `generalLook` | ja/nein | General Look bis `endrundePaare` Paare möglich |
| `zwischenrundenHoechstens` | Liste von `{abPaare, hoechstens}`, aufsteigend, optional | Höchstzahl der Zwischenrunden nach Paarzahl. Vorgabe (ohne Feld): ab 0 Paaren 2, ab 49 Paaren 3, ab 97 Paaren 4 – das bisherige Verhalten der TSO-Dateien (seit 2026-12-19 als Daten) |
| `tabelle[].annahme` | ja/nein, optional | Zeile weicht von der Vorschrift ab oder ergänzt sie (seit 2026-12-29); das Programm weist vor dem Start darauf hin. `kommentar` ist je Zeile erlaubt |
| `rundenHoechstens` | Liste von `{turnierart, runden, fundstelle}`, optional | Höchstzahl aller Runden je Turnierart (seit 2026-12-29, F I 6.5.1.2: Kombination vier). Die Schritte der Rundentabelle bleiben, danach folgt gleich die Endrunde |
| `heats` | Liste, optional (seit 2026-12-29) | Vorschlag für die Heats nach WDSF Rules B.3.5 und E.8.1.4: `formen[]`, `quadratmeterJePaar`, `hoechstens` (Paare je Heat), `hoechstensAb48` (ab der 48er-Runde, fehlt = `hoechstens`), `halbfinale` (Mindestzahl der Heats vor dem Finale), `halbfinaleEinHeatErlaubt`, `einHeatAbQuadratmeter` (erst ab dieser Fläche). Mit `wettbewerbsarten[]` gilt der Eintrag für Arten mit eigenem Ablauf; dann sind `formen` (fehlt = alle), Fläche und Höchstzahl freiwillig, dazu `hoechstensHalbfinale`. `fundstelle` steht im Hinweis. Vorgabe bleiben acht Paare je Heat, die Regel begrenzt nur |
| `vierTaenze` | `{abPaare, alleTaenzeAb}`, optional (seit 2026-12-29) | Ab `abPaare` Paaren im Turnier darf die Chairperson in WDSF-Kreuzrunden mit mehr als `alleTaenzeAb` Paaren einen Tanz weglassen, ohne dass das Programm darauf hinweist (E.8.1.1). Vorgabe bleiben alle Tänze |
| `losart` | `{alleTaenzeGleichAb, nichtFormen[]}`, optional (seit 2026-12-29) | Runden ab dieser Paarzahl bekommen als Vorgabe eine Auslosung für alle Tänze (E.8.1.5), außer in `nichtFormen` |
| `gleichstand` | Objekt, optional | Gleichstand an der Endrundengrenze (TSO F I 6.5.4.4/6.5.4.5, WDSF Rules E.8.1.2): `erweiterungNachZwischenrunde` (Endrunde mit `endrundePaare + 1` nach einer Zwischenrunde erlaubt), `erweiterungBeiVorrundeHoechstens` (ebenso direkt nach der Vorrunde bis zu dieser Paarzahl), `zwischenrundeBeiVorrunde` (Paarzahlen nach der Vorrunde, bei denen statt dessen eine Zwischenrunde folgt), `groesstmoeglicheNachZwischenrunden` (ab so vielen Zwischenrunden die größtmögliche Endrunde), `auswahlVon`/`auswahlBis` (Bereich der Endrundengröße zur Auswahl), `auswahlFormen` (Turnierformen, bei denen der Turnierleiter wählt), `kommentar`. Fehlende Felder haben die Werte der TSO-Dateien. Vorher und nachher gleiche Ergebnisse für 1–200 Paare belegt (Vergleichslauf 2026-12-19) |

### `regeln.pausen`

| Feld | Typ | Bedeutung |
|---|---|---|
| `minuten` | Zahl | Pause zwischen den Runden |
| `nachGeneralLook` | Zahl | Pause nach einem General Look; 0 = wie `minuten` |
| `pflicht` | `"alle"` \| `"vergebene"` | Bei `"vergebene"` ist die Pause nur in den `pflichtFormen` Pflicht, sonst Empfehlung |
| `pflichtFormen` | Liste von Texten | Turnierformen, z. B. `["DM","DC","RLT"]` |

### `regeln.sternchen`

Die Felder sind `vorhanden` (ja/nein), `mindestpaare` (Zahl), `formen` (Liste) und `kreuzformel` (Verfahrenskennung, nur `"abzug"`). Optional `tabelle`: Liste von `{"von", "bis", "einStern", "zweiSterne"}` (aufsteigend, ohne Überlappung) – Paare im Turnier → Zahl der Paare mit einem Stern (gesetzt für die 1. Zwischenrunde) und zwei Sternen (2. Zwischenrunde), TSO 2027 F I 4.2.4.5. Das Programm nutzt sie nur für Hinweise; gesetzt wird von Hand (`Meldung::gesetztFuerRunde` 2 bzw. 3).

### `regeln.zustaendig`

Die Felder `gleichstandPlatzEins`, `ersatzVorBeginn`, `ersatzNachBeginn` und `schnittgrenze` nehmen je einen der Werte `"turnierleiter"`, `"veranstalter"` oder `"chairperson"` an.

### `regeln.schalter`

| Feld | Bedeutung |
|---|---|
| `geschlageneAusweisen` | Zahl der geschlagenen Teilnehmenden ist Pflicht (Legende mit Fundstelle) |
| `eigeneAufstiegsberechnung`, `aufstiegstabelle` | Aufstiegsberechnung im Programm; Datei der Tabelle. Derzeit nur Daten, die Vorgabe steht an der Veranstaltung |
| `wrUnterzahlGenehmigung` | weniger WR als vorgesehen nur mit Genehmigung |
| `schrittbegrenzung`, `sonderstartVermerk`, `redance`, `liftVermerkDurchWr` | ja/nein |
| `nurGefuehrteArten` | ja/nein, optional (seit 2026-12-29): Ein Turnier beginnt nur, wenn die Datei seine Wettbewerbsart und Turnierart führt. Ohne den Schalter läuft Unbekanntes wie „Einzel“ |
| `dqPlatzEndrunde` | `"letzter"`, `"letzterDerRunde"`, `"aufruecken"` oder `"letzterBleibtLeer"`: DQ-Platzierung. TSO `letzter`; WDSF `letzterDerRunde`; `aufruecken` bildet die alternative HB-1.4-Variante ab; TAF `letzterBleibtLeer` (seit 2026-12-29): die anderen rücken auf, der Disqualifizierte bekommt keinen Platz, der letzte der Runde bleibt leer |
| `einzelwertungenVeroeffentlichen` | ja/nein, optional (seit 2026-12-29, Vorgabe ja): Bei nein zeigen HTML-Seite und öffentlicher Feed keine Kreuze und Plätze der Wertungsrichter. Im Exportdialog lässt sich das je Export aufheben |

### Weitere Felder in `regeln`

| Feld | Bedeutung |
|---|---|
| `startnummern` | `{von, bis}` |
| `fristen` | `{wertungszettelTage}` |
| `verfahren` | `{vorrunde, zwischenrunde, endrunde, stichrunde}` mit den Kennungen `"kreuze"`, `"skating"` und `"keine"` (im Regelwerk nicht vorgesehen). `stichrunde`: `"skating"` = Stichrunde mit Platzwertung (TSO F I 6.7.5, ausgewertet in `src/kern/stichrunde.*`), `"keine"` = Gleichstand bleibt geteilt (WDSF, seit 2026-12-19; vorher stand dort fälschlich `"kreuze"`, das nichts berechnete) |
| `fundstellenPraefix` | z. B. `"TSO"`, `"WDSF CR"` |
| `fundstellen` | Objekt mit allen Regel-Schlüsseln aus `src/kern/fundstellen.cpp`, z. B. `turnierbericht`, `stichrundePflicht`, `geschlageneTeilnehmende`. Ein leerer Text heißt: die Regel gibt es in dieser Fassung nicht. Ein fehlender Schlüssel ist ein Fehler, ein unbekannter ergibt eine Warnung. Ausnahme: die später ergänzten Schlüssel zum Aufstieg durch Beschluss sind optional (`fundstellePflicht` in `src/kern/fundstellen.cpp`): `aufstiegDurchBeschluss` (Paare; 2027 `"F I 7.2.4"`, 2026 `"F I 7.2.3"`) und `aufstiegDurchBeschlussSolo` (Solo/Synchro Duo; 2027 `"F III 76.2.4"`, 2026 `"F III 76.2.3"`); fehlt einer, gibt es für diese Wettbewerbsart keine Erfassung. `beschlussErsatzbestaetigung` / `beschlussErsatzbestaetigungSolo` (nur 2027: `"F I 7.2.4.4"`, `"F III 76.2.4.3"`) schalten die Hinweise auf Sofort-Wirksamkeit und LTV-Ersatzbestätigung ein |
| `offen` | Widersprüche oder Lücken der Quellen (Text) |
| `nichtUmgesetzt` | Daten, die der Kern noch nicht rechnet (Text) |

### `regeln.ajs` (optional, seit 2026-12-20)

Absolute Wertung (WDSF AJS). Fehlt der Block, bietet die Fassung keine AJS an (DTV). Streng geladen; ein unbekanntes `verfahren` ist ein Ladefehler.

| Feld | Inhalt |
|---|---|
| `fassung` | AJS-Fassung als Text, z. B. „3.0“ (eigene Versionierung, unabhängig von der Regelwerksfassung) |
| `verfahren` | Rechenverfahren: `ajs-3` (Mittelwerte, unten) oder `ajs-skating@1` (AJS 24, eigener Abschnitt) |
| `quelle` | Herkunft der Regeln (Text) |
| `komponenten[]` | `kuerzel`, `name`, `gewicht` (Tausendstel, 1000 = 1,0), `gruppe` (Index in `gruppen`), `wert` (0/1: Wertstelle im Solotanz) |
| `gruppen[]` | Namen der WR-Gruppen, z. B. „TQ+PS“, „MM+CP“ |
| `werte` | `min`, `max`, `schritt` in Hundertsteln, `einheit` = „hundertstel“ |
| `toleranzen[]`, `toleranzVorgabe` | wählbare Toleranzen in Hundertsteln; Vorgabe 0 = muss gewählt werden, sonst eine der Toleranzen |
| `grenzenEinschliessen`, `rueckfall` | Grenzwert zählt; `mittelAlle` |
| `rundung` | `nachkommastellen` (3), `art` (`halbVonNullWeg`), `stelle` (`komponente`) |
| `gleichstand`, `abzug`, `fehlendeWertung` | `geteilt`; `tanz` oder `keiner`; `ausgefallenMarkieren` |
| `wertungsrichter` | Liste zulässiger Zahlen (z. B. `[8,10,12]`); zusätzlich `gruppenGleichGross`, `werteJeWr.gruppe` (1) und `werteJeWr.solo` (2) |
| `geltung[]` | `formen` (Turnierformen), `runden` (`viertelfinale`/`halbfinale`/`finale`), optional `toleranz` je Rundentyp (Hundertstel), `festlegung: "chairperson"` oder `ermessen: true`, `kommentar` |
| `wettbewerbsarten[]` | optional (seit 2026-12-26): Arten mit implizitem Ablauf, für die AJS gilt; alle anderen werten nach Skating. Fehlt das Feld, gilt AJS für alle |
| `startgruppen[]`, `finaleTanzfolge[]` | Startgruppen, für die AJS gilt; `gruppe`/`solo` je Finaltanz |

#### Block mit `ajs-skating@1` (AJS 24, seit 2026-12-29)

Beschreibung: `docs/wdsf-ajs24.md`. Pflicht sind genau vier Komponenten.

| Feld | Inhalt |
|---|---|
| `komponenten[]` | `kuerzel`, `name`, `zusammen` (0/1: bei zwei Werten im Gruppentanz zählt sie zum ersten oder zweiten). Reihenfolge = Spalten im Solotanz |
| `werte` | wie oben, `schritt` 10 = Zehntel |
| `abzug`, `fehlendeWertung` | `keiner`; `ausgefallenMarkieren` |
| `ungeradeWertungsrichter` | `true`: Hinweis bei gerader Zahl |
| `geltung[]` | `formen`, `kriterien` je Rundentyp (`viertelfinale`/`halbfinale`/`finale`: Werte je Gruppentanz, 1, 2 oder 4; ein fehlender Rundentyp wertet mit Kreuzen), `ermessen`, `kommentar` |
| `startgruppen[]`, `wettbewerbsarten[]`, `finaleTanzfolge[]` | wie oben |

Toleranz, Gruppen und Rundung gibt es hier nicht; ihre Felder sind ein Ladefehler.

### `regeln.ajsWeitere` (optional, seit 2026-12-29)

Liste weiterer vollständiger AJS-Blöcke, die neben der Vorgabe `regeln.ajs` je Runde wählbar sind. Jede `fassung` darf nur einmal vorkommen. `wdsf-2027.json` führt hier AJS 3.0.

Was eine neue AJS-Fassung nur mit Daten ändern kann und wofür neuer Code nötig ist: `docs/wdsf-ajs-berechnung.md` Abschnitt 7.1.

### `regeln.solofinale` (optional, seit 2026-12-26)

Finale nach Skating, in dem ausgewählte Tänze erst solo und dann in der Gruppe getanzt werden, mit einer Wertung je Tanz.

| Feld | Bedeutung |
|---|---|
| `formen[]`, `startgruppen[]` | In diesen Turnierformen und Startgruppen wird das Finale so vorgeschlagen; sonst nur wählbar |
| `taenze` | je Turnierart (`Standard`, `Latein`, `Kombination`) die vorgeschlagenen Solotänze. Die Tanzfolge ergibt sich mit `regeln.ajs.finaleTanzfolge` |
| `jahr` | optional (seit 2026-12-29): Kalenderjahr der Liste. Findet das Turnier in einem anderen Jahr statt, weist die Rundenermittlung darauf hin |
| `orte[]` | optional (seit 2026-12-29): `{ort, formen[], folge}`; `folge` nennt je Turnierart die ganze Tanzfolge, der zweite und der vierte Tanz sind solo. Mit `duell: true` statt `folge` ist das Finale ein Duell-Finale (`docs/wdsf-ajs24.md`, Abschnitt 7). Wählbar im Dialog „Solotänze“, vorgewählt nach dem Ort der Veranstaltung |
| `quelle`, `kommentar` | Herkunft, Erläuterung |

Ohne den Block gibt es die Wahl nicht (`src/kern/solofinale.cpp`).

### `regeln.equality` (optional, seit 2026-12-21, Paket 1)

Zulassung von Equality-Paaren (gleichgeschlechtliche oder geschlechtsunabhängige Paare mit DVET-Zulassung, TSO 2027 Anhang 8, Pilot). Nur in `dtv-tso-2027.json` (ab Revision 2). Fehlt der Block (TSO 2026, WDSF, eingebettete Revision 1), zeigt das Programm „keine Equality-Prüfung möglich“ als Hinweis; das Kennzeichen am Starter bleibt, eine Aufstiegswertung gibt es trotzdem nicht (Annahme AP1.4 in `docs/wettbewerbsarten/annahmen-paket1.md`). Schema 1 und 2 lesen den Block mit demselben Code (`leseEquality` in `src/daten/regelwerkdatei.cpp`); ein unbekanntes Feld ist in Schema 1 eine Warnung, in Schema 2 ein Fehler mit Feldpfad.

| Feld | Inhalt |
|---|---|
| `gueltigAb`, `gueltigBis` | Zeitraum des Pilots (`JJJJ-MM-TT`, leer = offen); Turniere außerhalb ergeben „nicht zugelassen“. `gueltigBis` darf nicht vor `gueltigAb` liegen |
| `turnierformen[]` | Kürzel der Turnierformen, in denen Equality-Paare starten dürfen (2027: `OT`, `RLT`); jedes Kürzel muss in einer Wettbewerbsart vorkommen |
| `serien[]` | Startgruppen von Turnierserien, in denen sie zusätzlich starten dürfen (2027: Senioren Gold/Diamond) |
| `ausgeschlosseneFormen[]` | Kürzel, die immer ausgeschlossen sind (Meisterschaften, internationale Turniere: `DM`, `GM`, `RM`, `LM`, `IT`) |
| `startgruppen[]` | zulässige Startgruppen (Namen wie in `wettbewerbsarten[].startgruppen`; Pflicht, nicht leer) |
| `altersfolge[]`, `naechstjuengereAb` | Reihenfolge der Altersgruppen von jung nach alt; ab `naechstjuengereAb` darf ein Paar auch eine Altersgruppe jünger starten (muss in `altersfolge` stehen) |
| `mindestalter` | Jahre am 31.12. des Turnierjahres (optional, ≥ 0); nicht erfasst, daher nur Hinweis „bestätigen“ |
| `aufstiegswertung` | Pflicht; `false` = keine Punkte/Platzierungen, kein Aufstieg, kein Aufstieg durch Beschluss |
| `fundstellen` | Objekt; Pflicht `pilot`, optional `turnierformen`, `serien`, `ausgeschlossen`, `startgruppen`, `naechstjuengere`, `mindestalter`, `aufstieg`. Fehlt ein optionaler Schlüssel, gilt `pilot` |
| `kommentar` | Text |

Die Prüfung (`src/kern/equality.*`) liefert nur Hinweise, sie sperrt nichts: beim Melden (Starterformular), im Check-in, im Prüfschritt und in der Hinweisliste vor dem Start.

### `regeln.turnierserien` (optional, seit 2027-01-02)

Serienwertung der Senioren-Turnierserien nach TSO 2027 F I 4.12 und 4.13. Nur in `dtv-tso-2027.json` (ab Revision 19). Fehlt der Block, gibt es für die Fassung keine Serienwertung.

| Feld | Inhalt |
|---|---|
| `startgruppen[]` | Pflicht, nicht leer. Je Startgruppe eine eigene Serie; jede muss in einer Wettbewerbsart vorkommen |
| `abschlussform` | optional: Kürzel der Turnierform, die das Abschlussturnier kennzeichnet (2027: `SA`) |
| `qualifikationen` | Vorgabe für die Zahl der Qualifikationsturniere (≥ 1), im Fenster änderbar |
| `teiler` | gewertet werden `qualifikationen / teiler`, abgerundet |
| `faktorAbschluss` | Faktor für die Punkte des Abschlussturniers |
| `punkte[]` | Punkte für Platz 1, 2, …; nicht steigend, nicht kleiner als `punkteDanach` |
| `punkteDanach` | Punkte für alle Plätze hinter der Tabelle |
| `fundstellen[]`, `kommentar` | Text |

Die Rechnung steht in `src/kern/serienwertung.*`, die Auslegungen in `docs/wettbewerbsarten/senioren-serien.md`.

### `regeln.doppelstart` (optional, seit 2026-12-21, Paket 1)

Doppelstart nach TSO 2027 F I 5.3 und Anhang 6. Nur in `dtv-tso-2027.json` (Revision 2). Fehlt der Block, zeigt das Programm bei einem Doppelstart „nicht prüfbar“ als Hinweis (AP1.16 in `docs/wettbewerbsarten/annahmen-paket1.md`). Schema 1 und 2 lesen den Block mit demselben Code (`leseDoppelstart` in `src/daten/regelwerkdatei.cpp`); ein unbekanntes Feld ist in Schema 1 eine Warnung, in Schema 2 ein Fehler mit Feldpfad. Alle genannten Startgruppen und Klassen müssen in einer Wettbewerbsart vorkommen.

| Feld | Inhalt |
|---|---|
| `matrix[]` | Pflicht, nicht leer. Je Zeile `einstufung` (eigene Startgruppe, eindeutig), `startberechtigt[]` (Startgruppen, in denen das Paar starten darf, einschließlich der eigenen; nicht leer), `fundstelle` (Pflicht), optional `strittig[]` mit `startgruppe` (muss in `startberechtigt` stehen) und `hinweis` (Text des Hinweises, AP1.11), `kommentar` |
| `ausgeschlosseneKlassen[]` | Startklassen ohne Doppelstart (2027: `E`); gilt für die eigene und die Klasse des Turniers |
| `klassenausnahmen[]` | Fälle aus F I 7.1.12, in denen der Doppelstart nach Aufstieg in einer anderen Klasse erlaubt ist: `einstufungen[]` (müssen in `matrix` stehen), `klasse` (eigene), `startgruppe`, `startklasse` (Turnier), `fundstelle` |
| `meisterschaftsformen[]` | Turnierformen, für die C 12.4.1 (Nachmeldung von Doppelstartern) gilt |
| `fundstellen` | Objekt; Pflicht `doppelstart`, optional `ausgeschlosseneKlassen`, `nachmeldung` (ohne `nachmeldung` kein Nachmeldehinweis) |
| `kommentar` | Text |

Die Prüfung (`src/kern/doppelstart.*`) liefert nur Hinweise: beim Melden (Starterformular), im Check-in und in der Hinweisliste vor dem Start. Die eigene Einstufung kommt aus dem Startbuch des Paares zur Turnierart.

### `regeln.kombiniert` (optional, seit 2026-12-21, Paket 1)

Kombiniertes Turnier nach TSO 2027 F I 6.1/6.2 und 7.1.10. Nur in `dtv-tso-2027.json` (Revision 2). Fehlt der Block, heißt die Prüfung „nicht prüfbar“ und das Teilergebnis wird für beide Listen neu durchnummeriert (AP1.26). Gelesen von `leseKombiniert` in `src/daten/regelwerkdatei.cpp`, Schema 1 und 2 gleich; unbekanntes Feld: Schema 1 Warnung, Schema 2 Fehler. Alle Startgruppen und Klassen müssen in einer Wettbewerbsart vorkommen.

| Feld | Inhalt |
|---|---|
| `hoechstens` | Zahl der Turniere, die kombiniert werden dürfen (2027: 2, F I 6.2.3) |
| `gruppenfolge[]` | Startgruppen in ihrer Nachbarschaftsfolge (Kinder I … Jugend, Hauptgruppe, Hauptgruppe II, Senioren I–V); ohne Wiederholung |
| `ueberEineGruppeMitAusnahme` | `true`: eine Gruppe Abstand nur als Ausnahme (F I 6.2.4), Ergebnis „mit Ausnahme“ |
| `klassenpaare[]` | zulässige Klassenpaare `[niedrigere, höhere]` (2027: C/B, B/A, A/S, F I 6.2.5) |
| `gesamtergebnisKlasse` | `hoehere` oder `niedrigere`: welche Klasse bei Klassenkombination die Plätze laut Gesamtergebnis behält |
| `altersbereiche[]` | `name`, `startgruppen[]` (aus `gruppenfolge`, ohne Doppelte über die Bereiche), `gesamtergebnisGruppe` (`aeltere`/`juengere`), `fundstelle` (7.1.10.1 / 7.1.10.2) |
| `genehmigungPflicht` | `true`: ohne „Genehmigt von“ ist der Start im führenden Turnier gesperrt (F I 6.2.7) |
| `fundstellen` | Pflicht `kombiniert`, `ergebnis`; optional `antrag`, `hoechstens`, `startgruppen`, `startklassen`, `entscheidung`, `genehmigung` |
| `kommentar` | Text |

Kern: `src/kern/kombiniert.*` (Prüfung, Verknüpfen/Lösen, Teilergebnis, Vermerk).

### `regeln.errechneteKombination` (optional, seit 2026-12-27)

Errechnete Kombination nach TSO 2027 F I 4.2.2 und 6.8.3.2 (SK-Beschluss 95). Nur in `dtv-tso-2027.json` (Revision 6). Fehlt der Block, rechnet das Programm genauso; es ordnet nur die Vorschläge nicht nach 4.2.2 und warnt nicht. Gelesen von `leseErrechneteKombination` in `src/daten/regelwerkdatei.cpp`, Schema 1 und 2 gleich.

| Feld | Inhalt |
|---|---|
| `meisterschaften[]` | `turnierform`, `startgruppe`, optional `startklasse` (fehlt: jede): Meisterschaften, deren Kombination errechnet wird (2027: DM Unter 21, DM Hauptgruppe II S). Die drei Werte müssen in einer Wettbewerbsart gemeinsam vorkommen |
| `fundstellen` | Pflicht `ergebnis`, `meisterschaften` |
| `kommentar` | Text |

Kern: `src/kern/errechnetekombination.*`.

## Schema 2: Abläufe als Daten (seit 2026-12-21)

Regel-Engine-Entwurf (`docs/architektur/regel-engine-entwurf.md`) Schritte 4–8, arc42 ADR-21. Der Lader liest Schema 1 und 2. Ein Programmstand vor Schritt 4 lehnt Schema 2 mit „Version 2 wird nicht unterstützt“ ab. Stand dieses Abschnitts: 2026-12-21, Schritte 0–8 gebaut. Wie man damit eine neue Wettbewerbsart anlegt: `docs/neue-wettbewerbsart.md`.

### Was sich gegenüber Schema 1 ändert

- `"schema": 2`. Alle Felder aus Schema 1 bleiben gleich, mit derselben Bedeutung und denselben Pflichten (`regeln`, `wettbewerbsarten` mit Startgruppen, Klassen, Turnierarten und Turnierformen).
- Neu auf oberster Ebene: `bausteine`, `wertungen`, `ablaeufe`, `beispiele`. Neu je Wettbewerbsart: `teilnehmer`, `bezeichnungen`, `ablauf`/`ablaufJeForm`, `wertungsrichter`, `esv`, `status`, `fundstellen`.
- Ein **unbekanntes Feld ist ein Fehler** und keine Warnung mehr. Das gilt in der ganzen Datei, auch in `regeln` und `regeln.fundstellen`.
- Der Ablauf wird ausgeführt (Engine `src/kern/engine.*`, seit Schritt 5): erste Runde, Folgerunden, Phase und Platzbereich jeder neuen Runde kommen aus dem Graphen. Ein Ablauf, den die Engine noch nicht ausführen kann (z. B. parallele Zielphasen), sperrt den Start mit Grund; es gibt keinen Rückfall auf Einzel.
- Schema-1-Dateien bekommen beim Laden **implizit** den Ablauf `einzel` (Entwurf 2.6, `impliziteAblaufdaten` in `src/kern/ablaufdefinition.cpp`):
  - Wertungen `kreuze` (`kreuzsumme@1`) und `plaetze-skating` (`skating@1`); mit `regeln.ajs` zusätzlich `ajs` (Verfahren aus `regeln.ajs.verfahren`) und die Wertungswahl `ajs-geltung@1`.
  - Planung `einzel-tso-runden@1`, oder `wdsf-open-runden@1`, wenn `regeln.runden.wdsfOpen` Zeilen hat.
  - Auswahl `einzel-tso-schnitt@1`, Stichrunde nach `regeln.verfahren.stichrunde`.
  - Die Datei, ihre Prüfsumme und alle bisherigen Werte bleiben unverändert. Das belegt `tst_regelwerkschema2` gegen Referenzen, die mit dem Lader vor Schritt 4 erzeugt wurden.
- Datenstrukturen: `src/kern/ablaufdefinition.h` (ohne Qt), am Regelwerk als `Regelwerk::ablaeufe`. Gelesen wird in `src/daten/regelwerkdatei.cpp`.

### Bausteine

- Kennung mit Version, z. B. `kreuzsumme@1`. Ausnahme ist der Altname `ajs-3`. Es gibt keine Ergänzung oder Umdeutung: `skating` und `skating@2` sind unbekannt.
- Katalog: `bausteinkatalog()` in `src/kern/ablaufdefinition.h`.
  - Auswertung: alle Bausteine aus `src/kern/verfahren.h` (`findeAuswertung`).
  - Übrige Facetten (Planung, Auswahl, Platzierung, Startfolge, Gleichstand): nach Entwurf 2.5.
  - Je Baustein: Facette, „umgesetzt“ ja/nein, Parameter (Name, Typ, Bereich), benannte Ausgänge.
- Noch nicht umgesetzt: `ziffernsumme@1`, `rundentabelle@1`, `rangschnitt@1`.
- `kreuzschnitt@1` (JMC Solo/Duo, TSO I 60.5): Schnitt am Teiler `zuQualifizieren`, Gleichstehende kommen mit. Parameter `mindestAnteil`, `endrunde` (6), `endrundeBeiGleichstand` (7). Ausgänge `endrunde`, `zwischenrunde`, `endrundeMoeglich`, `entscheidung`.
- `zielzahl@1` (seit 2027-01-01): Auswahl, bei der die Zahl der Weiterkommenden nicht die Kreuzvorgabe ist (Diamond Cup). Die Phase braucht eine `kreuzvorgabe`. Parameter, alle freiwillig:
  - `weiter`: so viele kommen weiter, bei Gleichstand auf dem letzten Platz alle Gleichstehenden. Ohne Angabe scheidet niemand aus.
  - `hoechstens`: Obergrenze bei Gleichstand, sonst die größte mögliche Zahl darunter. Gibt es keine, entscheidet die Turnierleitung.
  - `runden`: so viele Runden zählen zusammen, diese eingeschlossen. Die Summe gilt für Weiterkommen und Platz.
- `aufsteiger@1` (seit 2026-12-29): Auswahl der Hoffnungsrunde, nur in einer Phase, die eine andere als `hoffnungsrunde` nennt. Gezählt werden die Aufsteiger (ab 1), verlangt sind je Wertungsrichter so viele Kreuze, wie aufsteigen sollen. Bei Gleichstand am Schnitt kommen alle Gleichstehenden mit; mehr oder weniger wählt die Turnierleitung mit Begründung, aber nie mitten durch einen Gleichstand. Das Feld der nächsten Runde sind direkt Qualifizierte und Aufsteiger. Parameter `endrunde` und `endrundeBeiGleichstand`: bis zu so vielen Startern der nächsten Runde (beide Gruppen zusammen) ist sie die Endrunde. `staerken` (wie bei `rundenstaerke@1`) schlägt die Zahl der Aufsteiger so vor, dass beide Gruppen zusammen der angestrebten Rundenstärke am nächsten kommen. `majoritaet` wie bei `rundenstaerke@1`. Ausgänge `endrunde`, `zwischenrunde`, `entscheidung`.
- `rundenstaerke@1` (seit 2026-12-29, TAF L.3.2 a): Schnitt nach angestrebten Rundenstärken. `staerken` ist eine Liste `[Ziel, von, bis]`, nach dem Ziel aufsteigend, Bereiche dürfen überlappen; vorgeschlagen wird die Grenze im Bereich, die dem Ziel am nächsten liegt, ohne einen Gleichstand zu trennen. `endrunde`: bis zu so vielen folgt die Endrunde. `"majoritaet": "hinweis"` kennzeichnet Weitergekommene mit höchstens der Hälfte der möglichen Kreuze, `"pflicht"` lässt sie nicht weiterkommen (TAF L.3.2 b). Ausgänge `endrunde`, `zwischenrunde`, `entscheidung`.
- `punkteschnitt@1`: Schnitt nach der Rangfolge einer Punktrunde. `turnierbaum: "zweierpotenz"` (seit 2026-12-29) lässt nur 2, 4, 8, 16 … zu und schlägt 16 ab 16 Startern vor, 8 ab 10, sonst 4 (höchstens `hoechstens`). `uebrige` nennt, wie viele Ausgeschiedene höchstens in eine eigene Runde gehen (Battle um Platz 3).
- `buchstaben@1` (Auswertung, seit 2026-12-29, TAF E.1.6): Punkte und ein Buchstabe je Wertungsrichter. Es zählt die Summe der Buchstabenwerte, dann die Zahl der Buchstaben, dann die Punktsumme.
- `einstufung@1` (Auswertung, seit 2026-12-29): Sichtung. Jeder Wertungsrichter nennt eine Klasse, es gilt die höchste, für die mehr als die Hälfte ist. Mit `klassenAbProzent` werden stattdessen Punkte vergeben, die Klasse folgt aus dem Anteil an der möglichen Summe.
- `begegnung@1` (Auswahl) und `setzliste@1` (Startfolge) (seit 2026-12-29): K.-o.-Runde. Paarungen nach der Setzliste der Vorrunde (1–16, 9–8, 5–12, 13–4, 3–14, 11–6, 7–10, 15–2), je Paarung ein Kreuz je Wertungsrichter, die Mehrheit aller kommt weiter. Ohne Mehrheit wird neu getanzt. Fehlt der Gegner, kommt der andere kampflos weiter.
- `kreuzmehrheit@1` hat zusätzlich `alleBis`: Bis zu dieser Starterzahl kommen alle weiter (TSO I 17.9).
- `kreuzmehrheit@1` mit `"mehrheit": "keine"` (seit 2026-12-26, WDSF Synchro und Choreographic): Es zählt die verlangte Kreuzzahl statt der Mehrheit, in denselben Grenzen; Gleichstehende kommen bis zur Höchstzahl mit.
- `notensumme@1` (seit 2026-12-29, WDSF Team Match, Rules G.2): Summe aller Noten, die kleinste gewinnt, gleiche Summe ergibt einen geteilten Platz.
- `folge-auf-absteigend@1`: Startfolge nach Startnummern, erste Runde aufsteigend, danach abwechselnd.
- `wertungen.<name>.gebiete`: Wertungsgebiete, in denen jeder Wertungsrichter Punkte vergibt (ohne `wrGruppen`).
- Ein Verweis steht als Text (`"auswertung": "kreuzsumme@1"`) oder als Objekt: `{"baustein", "parameter", "status", "durch", "einheit", "kommentar", "fundstellen"}`.
- Ein Objekt nur mit `"status": "offen"` ist ein offener Wert ohne Baustein.
- `bausteine.erfordert`: Liste der verwendeten Bausteine.
  - Jeder Baustein, der außerhalb von „offen“ verwendet wird, muss darin stehen.
  - Jeder Eintrag muss verwendet werden. Doppelte Einträge sind ein Fehler.

### `wertungen` (Objekt: Name → Wertungsschema)

| Feld | Pflicht | Inhalt |
|---|---|---|
| `erfassung` | ja | `kreuze`, `plaetze`, `punkte`, `ziffern`, `ajsWerte` als Text oder Objekt `{art, werteJeWr, werteInHalben, gleicheErlaubt}`; oder offener Wert |
| `einheit` | ja | `tanz` oder `vortrag` |
| `auswertung` | ja | Baustein der Facette Auswertung oder offener Wert |
| `rang` | nein | `hoeherBesser` oder `niedrigerBesser` |
| `bekanntgabe` | nein | `geschlossen`, `offen`, `offenJeTanz`, `wahl` |
| `sonderfaelle` | nein | `lift`, `ausfall` |
| `kriterien` | nein | `[{name, hoechstwert}]` (seit 2026-12-29): Hilfsspalten auf dem Wertungszettel, aus denen der Wertungsrichter seine Plätze ableitet. Eingegeben werden sie nicht |
| `wrGruppen` | nein | `{namen, gebiete, gleichGross, losung (jeRunde/einmal), status}` |
| `gleichstand` | nein | Liste von Bausteinen der Facette Gleichstand, in der Reihenfolge der Schritte |
| `aggregation` | nein | `{ueber: "teilstarter", art: "summe"}` |
| `jeBegegnung` | nein | ja/nein |
| `ajs` | nein | `{komponenten[{kuerzel, gewicht}], gruppen, wertungsrichter, toleranz (Zahl oder offen), rundung (nur offen)}`; oder `{regeln}` mit einem vollständigen Block wie `regeln.ajs`, der nur für diese Wertung gilt (WDSF-Formation). Dort ist `immerZweiWerte: true` Pflicht: jeder Wertungsrichter gibt in jeder Runde dieselbe Zahl von Werten je Vortrag. `werteJeWr.solo` nennt die Zahl (1 bis 5, seit 2026-12-29); `komponenten[].wert` ordnet die Werte zu. Mit `verfahren: "notensumme@1"` (Team Match) gibt es eine Note je Auftritt, alle Noten werden addiert, `rang` ist `niedrigerBesser`. Mit `buchstaben@1` oder `einstufung@1` hat eine Komponente `stufen` (`[["A", 400], …]`, Werte in Hundertsteln, der letzte mit 0 heißt „keiner“); weitere Felder: `komponenten[].hoechstens` (Höchstpunktzahl), `buchstabenJeWr` (so oft vergibt jeder A, B, C und D bei 16 Weiterkommenden, bei 8 die Hälfte, bei 4 ein Viertel; Abweichung ist ein Hinweis), `klassenAbProzent` (`[["1. Bundesliga", 50], ["2. Bundesliga", 0]]`) |
| `status`, `kommentar`, `fundstellen` | nein | – |

### `ablaeufe` (Objekt: Name → Ablauf; Name aus Kleinbuchstaben, Ziffern, Bindestrich)

| Feld | Pflicht | Inhalt |
|---|---|---|
| `phasen` | ja, nicht leer | Liste der Phasen (unten) |
| `fuehrung` | nein | nur `"einzel"` (seit 2026-12-27): Der Kern führt die Runden wie im Einzel (Rundentabelle, Freilose, Sternchenpaare, freie Wahl des Schnitts, keine Rückfrage). Siehe „Einzel als Ablauf in der Datei“ |
| `start` | nein | Einstieg als Übergangsliste, nur mit Ziel-Feld `alle`. `ausgang` bezieht sich auf die Ausgänge der Planung, z. B. `einzel-tso-runden@1`: `vorrunde`, `endrunde`. Liefert die Planung Ausgänge, ist `start` Pflicht; liefert sie im Turnier keinen, kann das Turnier nicht beginnen (kein Rückfall auf `sonst`) |
| `planung` | nein | Baustein der Facette Planung. `rundentabelle@1` mit Parameter `tabelle`: `[{von, bis, folge[{phase, starter}]}]`, lückenlos ab 1, `bis` 0 = unbegrenzt (nur in der letzten Zeile) |
| `wertungswahl` | nein | Baustein der Facette Planung, der die Wertung je Runde wählt (`ajs-geltung@1`) |
| `stichrunde` | nein | `[{zweck (platzEins/meisterschaft/qualifikation/relegation/siegerDisqualifiziert/schnitt) oder plaetze{von,bis}, turnierform[], startgruppen[], wiederholen, baustein, durch, berechtigt[], fundstellen[], status}]`. `meisterschaft`: Gleichstand am letzten berechtigten Platz, ohne Wirkung auf die Plätze (F I 6.5.6). `qualifikation` (seit 2026-12-29): Platzierungsrunde aller in der Runde Ausgeschiedenen, durch die die Grenze geht, ihr Ergebnis gilt (I 21.3). `schnitt` (seit 2026-12-29): Redance derer, die am Schnitt einer Kreuzrunde gleichauf liegen. `wiederholen`: Ist die Stichrunde wieder gleich, folgt eine weitere. `berechtigt`: übliche Zahl der berechtigten Plätze als Vorschlag |
| `platzziffern` | nein | `{turnierformen, nichtAngetreten{zuschlag}, abbruch, dq}`. `turnierformen` (seit 2026-12-29) begrenzt sie auf Ligaturniere |
| `rangliste` | nein | Ligatabelle über die Ligaturniere dieses Ablaufs (seit 2026-12-27, `kern/ligatabelle.h`), nur zusammen mit `platzziffern`: `{turniere{von, bis}, gleichstand ("skating"), vorrundenwertung ("kreuzvorgabe"), nichtAngetretenAbstieg{ab, fundstelle}}`. `nichtAngetretenAbstieg` ist nur ein Hinweis |
| `pflichtschritte` | nein | `[{id, vor ("ersteRunde" oder Phase), fehlen (disqualifikation/hinweis)}]` |
| `pausen` | nein | `{zwischenRundenMinuten, nachStellprobeMinuten}` |
| weitere Felder | nein | nur als offener Wert, z. B. `"begegnungen": {"status": "offen", …}`. Sonst ist ein unbekanntes Feld ein Fehler |
| `status`, `kommentar`, `fundstellen` | nein | – |

Einstieg ohne `start`: die ersten Phasen der Planungsfolgen (`rundentabelle@1`), sonst die erste Phase.

### Phase

| Feld | Pflicht | Inhalt |
|---|---|---|
| `id` | ja | Kennung aus Kleinbuchstaben, Ziffern, Bindestrich. `entscheidung` ist reserviert |
| `name` | nein | Anzeigename |
| `typ` | ja | `sichtung`, `auswahl`, `platzierung` |
| `wertung` | bei `auswahl` und `platzierung` | Name eines Wertungsschemas: Vorgabe der Runde |
| `weitereWertungen` | nein | Weitere zulässige Wertungen dieser Runde (seit 2026-12-27). Je Eintrag ein Name oder `{"wertung", "auswahl", "kreuzvorgabe"}`, siehe unten |
| `auswahl` | bei `auswahl` | Baustein der Facette Auswahl |
| `weiter` | bei `sichtung` und `auswahl`; bei `platzierung` verboten | Übergänge (unten) |
| `plaetze` | bei `platzierung` | `{"ab": n}` oder `{"anschliessendAn": "<phase>"}` |
| `wiederholbar`, `hoechstens` | – | `hoechstens` ist bei `wiederholbar` Pflicht: Zahl ≥ 1 oder `"ausRegeln"` (`regeln.runden.zwischenrundenHoechstens`). `"ausRegeln"` nur mit `auswahl: einzel-tso-schnitt@1` an derselben Phase; führt ein Übergang ohne diesen Baustein hinein, müssen die Regeln für jede Paarzahl mindestens eine Zwischenrunde erlauben |
| `hoffnungsrunde` | nein | Kennung der Phase, die die Turnierleitung nach dieser Runde einschieben kann (seit 2026-12-29), siehe unten |
| `taenze` | nein | Tänze dieser Runde (seit 2026-12-29), alle aus der Turnierart. Ohne Angabe die Tänze des Turniers |
| `taenzeImWechsel` | nein | Statt `taenze`: Liste von Listen, je Durchgang einer wiederholbaren Phase die nächste, danach von vorn (seit 2026-12-29) |
| `tanzdauer` | nein | `{von, bis}` in Sekunden (seit 2026-12-29), für Zeitplan und Musikangabe |
| `durchgaenge` | nein | Mehrere Auftritte mit einer gemeinsamen Wertung (seit 2026-12-29): `[{name, dauer, kann, taenze, starter}]`, `dauer` in Sekunden, `kann`: freiwillig. Für Zeitplan und Musikangabe; `starter`: wie viele gleichzeitig tanzen |
| `finalaufteilung` | nein | Kleines und Großes Finale (seit 2026-12-29): `{kleinesFinale, grossesFinale, grosses[[Starter, davon im Großen]]}`. Die Turnierleitung kann nach dieser Runde aufteilen; der Sieger des Kleinen tanzt im Großen noch einmal mit |
| `startfolge`, `ausgeschiedene` | nein | Bausteine der Facetten Startfolge und Platzierung |
| `kreuzvorgabe` | nein | `{art: tabelle/anteil/fest/stufen, stufen[{bis, kreuze}] (nur bei `stufen`, aufsteigend, letzte ohne `bis`), zaehler, nenner, rundung (ab/auf/kaufmaennisch oder offen; Pflicht bei anteil), hoechstens, fest, jeForm{Form: Zahl}, status}` |
| `bekanntgabe`, `mindestStarter`, `hoechstensStarter`, `status`, `kommentar`, `fundstellen` | nein | – |

### Hoffnungsrunde (seit 2026-12-29)

- `"hoffnungsrunde": "<phase>"` an einer Auswahlphase schaltet sie ein. Ohne die Angabe bietet das Programm keine an, so bei allen mitgelieferten DTV- und WDSF-Dateien. Beispiel: `tests/daten/regelwerke/schema2/hoffnungsrunde.json`.
- Sie ist freiwillig. Im Schritt „Qualifikation“ legt die Turnierleitung fest, wie viele direkt weiterkommen und wie viele aus der Hoffnungsrunde dazukommen. Eine Vorgabe macht das Programm nicht, es zeigt nur, wie groß beide Runden werden.
- Alle übrigen tanzen sie, außer Disqualifizierten und Zurückgezogenen. Danach tanzen direkt Qualifizierte und Aufsteiger zusammen; wohin, sagen die Übergänge der Hoffnungsphase.
- Technische Grenzen: mindestens zwei direkt, mindestens zwei in der Hoffnungsrunde, mindestens ein Aufsteiger und mindestens einer, der ausscheidet. Direkt weiter geht es nur mit einer Zahl, die keinen Gleichstand trennt.
- Wer ausscheidet, steht hinter allen Weitergekommenen, geordnet nur nach den Kreuzen der Hoffnungsrunde, bei Gleichstand mit geteiltem Platz.
- Nur nach `kreuzmehrheit@1` und `kreuzschnitt@1` und nur mit Kreuzen. Eine umgekehrte Startfolge der Runde danach richtet sich nach der Runde vor der Hoffnungsrunde, der letzten, die alle getanzt haben.
- Die Hoffnungsphase hat Typ `auswahl`, die Auswahl `aufsteiger@1`, keine `kreuzvorgabe`, kein `wiederholbar` und als Feld ihrer Ziele nur `gewaehlte`. Kein Übergang führt sonst in sie, und nur eine Phase nennt sie.

### Zulässige Wertungen je Runde (seit 2026-12-27)

- `wertung` und `weitereWertungen` zusammen sind die Auswahl „Wertungssystem“ in der Rundenermittlung. Steht nur eine Wertung da, zeigt das Programm keine Auswahl. Jede neue Runde beginnt mit der Vorgabe; nur im Einzel belegt `ajs-geltung@1` die Runde nach `regeln.ajs.geltung` vor.
- Eine weitere Wertung übernimmt alle übrigen Angaben der Phase. Braucht sie einen anderen Auswahlbaustein, steht er im Objekt; dann gilt auch dessen `kreuzvorgabe` statt der der Phase (`kreuzvorgabe` ohne `auswahl` ist ein Fehler).
- Jede zulässige Wertung einer Phase braucht eine andere `erfassung` (`kreuze`, `plaetze`, `ajsWerte`). Zwei Wertungen gleicher Erfassung sperren den Start, weil die gespeicherte Runde sie nicht unterscheidet.
- Umgestellt wird nur, solange nichts erfasst ist.

```json
{
  "id": "vorrunde", "typ": "auswahl", "wertung": "formation-ajs",
  "auswahl": {"baustein": "punkteschnitt@1", "parameter": {"mindestAnteil": [1, 2]}},
  "weitereWertungen": [
    {"wertung": "formation-kreuze",
     "auswahl": {"baustein": "kreuzmehrheit@1", "parameter": {"mindestAnteil": [1, 2]}},
     "kreuzvorgabe": {"art": "anteil", "zaehler": 2, "nenner": 3, "rundung": "kaufmaennisch"}}
  ],
  "weiter": [
    {"wenn": {"wertung": ["formation-kreuze"]}, "ziele": [{"ziel": "endrunde", "feld": "gewaehlte"}]},
    {"sonst": true, "ziele": [{"ziel": "zwischenrunde", "feld": "gewaehlte"}]}
  ]
}
```

### Einzel als Ablauf in der Datei (seit 2026-12-27)

- `dtv-tso-2027` und `wdsf-2027` (seit Revision 5) beschreiben Einzel als Ablauf `einzel`, WDSF Solo und Synchro Duo/Trio als `einzel-skating` (ohne absolute Wertung). Beide tragen `"fuehrung": "einzel"`.
- Die Rechnung bleibt in den gekapselten Bausteinen `einzel-tso-runden@1` bzw. `wdsf-open-runden@1` und `einzel-tso-schnitt@1`. Weicht der Ablauf von dem ab, was der Kern bei dieser Führung tut (anderer Auswahlbaustein, andere Phasennamen, eigene Kreuzvorgabe …), ist er gesperrt.
- Eine Wertung mit `ajsWerte` ohne eigenen Block `ajs` gilt nach `regeln.ajs`; dann ist `"wertungswahl": "ajs-geltung@1"` Pflicht und die Wertung nur als `weitereWertungen` zulässig. Ausnahme (seit 2026-12-29): In der Endrunde darf sie Vorgabe sein, wenn der Ablauf nur über `ablaufJeForm` erreicht wird und `regeln.ajs.geltung` das Finale für alle diese Turnierformen nennt (`einzel-world-open`).
- `"ablauf": "implizit"` und Schema 1 werden weiter gelesen: Veranstaltungen tragen ihren Regelstand eingebettet.

### Übergänge und Bedingungen (feste Menge, keine Sprache)

- Übergang: `{"wenn": {…}, "ziele": [...], "uebrige": <Baustein Platzierung>}` oder `{"sonst": true, "ziele": [...]}`. Es gilt der erste Treffer.
- `{"sonst": true}` ist als letzter Eintrag Pflicht und nur dort erlaubt.
- `wenn` (alle angegebenen müssen zutreffen):
  - `ausgang`: Name, den der Auswahl- bzw. Planungsbaustein liefert. Er wird gegen die Ausgänge im Katalog geprüft.
  - `starter`, `gewaehlt`, `uebrige`: `{ab, bis}` oder `{gleich}`. Im Einstieg gibt es `gewaehlt` und `uebrige` nicht.
  - `getanzt`: `{phase, ab|bis}`.
  - `turnierform`: Liste von Kürzeln, die eine Wettbewerbsart der Datei führt.
  - `wertung`: Liste von Wertungen, mit denen die Runde getanzt wurde (seit 2026-12-27). Nur in `weiter`, nur Wertungen, die die Phase zulässt.
  - Jeder andere Schlüssel ist ein Fehler (kein „oder“, kein Rechnen).
- Ziel: `{"ziel": "<phase>", "feld": "alle|gewaehlte|uebrige"}`.
- Oder als Entscheidung: `{"ziel": "entscheidung", "durch": …, "optionen": [<phasen>], "begruendungPflicht": true}`.
  - `durch`: `turnierleiter`, `veranstalter`, `chairperson` oder ein Schlüssel aus `regeln.zustaendig`.
  - Die `optionen` sind Kanten im Graphen.

### Wettbewerbsart (zusätzliche Felder)

| Feld | Pflicht | Inhalt |
|---|---|---|
| `teilnehmer` | ja | `{art: paar/einzel/duo/gruppe/mannschaft, einheit: paar/person, startendMin, startendMax, ersatzMax, staatsangehoerigkeit, nurEinTeam}` |
| `teilnehmer.nurEinTeam` | nein | Fundstelle der Regel, dass niemand im selben Turnier in zwei Teams tanzen darf. Fehlt sie, prüft das Programm das nicht. Seit 2026-12-28, WDSF F.1.1 |
| `teilnehmer.staatsangehoerigkeit` | nein | `{nation, mindestanteilProzent, startklassen, turnierformen, fundstelle}`, statt des Anteils auch `mindestanzahl` (dann ist `nation` freiwillig, ohne sie gilt das Land des Teams, und ohne Startklassen und Turnierformen gilt die Regel immer; seit 2026-12-28, WDSF F.1.2): So viele der Startenden müssen diese Nationalität haben, wenn Startklasse **oder** Turnierform genannt ist. Beide müssen in derselben Art vorkommen. Seit 2026-12-27, TSO G I 11.12 |
| `trickbegrenzung` | nein | `{startklassen, fundstelle}`: Ligen mit begrenzten Figuren. Dort bietet der Ablauf „Trickbegrenzung …“ an. Seit 2026-12-27, TSO G I 8.3.1 |
| `starterzahlen` | nein | Liste `{turnierformen, startgruppen, startklassen, mindestens, hoechstens, fundstelle}`; leere Listen gelten für alle. Hinweis vor dem Start. Seit 2026-12-29, TSO I 5, I 54.5.4 |
| `wertungsrichtereinsatz` | nein | `{neutral[{turnierformen, startklassen}], neutralFundstelle, trainerFundstelle}`: wo kein Wertungsrichter aus einem teilnehmenden Verein werten darf, und die Stelle für Trainer. Seit 2026-12-29, TSO G I 11.13.2, I 31.1 |
| `kombination` | nein | `{startgruppenpaare, startklassen, klassenKombinierbar, genehmigung, fundstellen{kombiniert, startgruppen, startklassen, geschlecht, genehmigung, entscheidung}}`: eigene Regeln für kombinierte Turniere statt `regeln.kombiniert`. `geschlecht` erlaubt verschiedene Wettbewerbsarten. Seit 2026-12-29, TSO I 12, I 57 |
| `ablauf`, `ablaufJeForm` | eines davon | Vorgabe-Ablauf bzw. Turnierform → Ablauf. Jede Turnierform braucht einen Ablauf |
| `ablaufJeStartgruppe` | nein | Liste `{startgruppe, turnierformen, ablauf, kommentar, fundstellen}` (seit 2027-01-01): eigener Ablauf einer Startgruppe in diesen Turnierformen, geht `ablauf` und `ablaufJeForm` vor. Unbekannte Startgruppe, Turnierform oder Ablauf und doppelte Zuordnungen sind Fehler, ebenso Auswahlphasen mit demselben Namen wie im Grundablauf: An der Phase der ersten Runde erkennt das Programm, mit welchem Ablauf ein Turnier begonnen hat. Begonnene Turniere bleiben bei ihrem Ablauf |
| `partner` | nein | Wettbewerbsart der zugelosten Partner (seit 2026-12-29, Jack & Jill): Beide Turniere laufen getrennt, das Programm lost je Runde und Tanz, wer mit wem tanzt |
| `bezeichnungen` | nein | `{starter, starterMehrzahl, starterEnglisch, starterMehrzahlEnglisch}`; die englischen Felder optional (seit Schritt 8). Ohne Angabe und in Schema 1: „Paar/Paare“ bzw. „couple/couples“. Siehe „Bezeichnungen“ unten |
| `wertungsrichter` | nein | `{gerade: true}`: alle `wertungsrichterZulaessig` gerade. Die WR-Zahlen bleiben in `turnierformen` |
| `esv` | nein | `{wettbewerbsart, wertungstyp{sichtung, auswahl, platzierung}, stichrunde}` |
| `turnierarten[].tempo` | nein | `[{tanz, von, bis}]` in Schlägen je Minute (seit 2026-12-29), nur Anzeige |
| `startbuch` | nein | Punkte, Platzierung und Aufstieg nach dem Turnier, siehe „Startbuch“ |
| `status`, `fundstellen` | nein | – |
| `regeln` | – | eigene Regeln der Art, siehe „Eigene Regeln einer Art“ |
| `fundstellenErsatz` | – | Liste `[von, nach]`: Fundstellen in festen Texten des Programms („F I 6.“ → „F III 75.“); die längste passende gewinnt |
| `zusammenlegungen` | – | `startgruppen[]`, `startklassen[]` mit `name`, `aus` (mindestens zwei), `fundstelle` und `nichtBei` bzw. `nurBei` (Turnierformen; `nurBei` seit 2026-12-29). Mit Fundstelle weist die Prüfung auf eine getrennte Ausschreibung hin, ohne ist es nur eine Auswahl |

Turnierformen kennen seit 2026-12-29 `praesidium` (vom DTV-Präsidium ausgeschrieben, C 5.1) und `praesidiumKlassen` (nur in diesen Startklassen, z. B. Bundesligen). Daran hängt allein die Prüfung, dass jeder Wertungsrichter aus einem anderen Landesverband kommt (D 8.3.1).

Seit 2026-12-31: `wertungsrichterAusland` ist die Mindestzahl ausländischer Wertungsrichter (D 8.1.4.1, Internationales Turnier: 2). Fehlt sie, gibt es keine Vorgabe. Sind es weniger, steht ein Hinweis in der Prüfung vor dem Start; der Start bleibt frei.

Ebenfalls seit 2026-12-29:

- `andereForm` an der Turnierform: `{turnierform, startklassen, fundstelle}`. In diesen Startklassen weist das Programm auf die andere Form hin (D 8.1.9).
- `teilnehmer.gleichgeschlechtlich`: `{hoechstanteilProzent, startklassen, fundstelle}` (G I 2.1).
- `stichrunde[].zweck` kennt `relegation`: Die `berechtigt` (genau eine Zahl) Startplätze gehen unter den angegebenen Teilnehmern nach der erreichten Runde weg, das Ergebnis bleibt. `startgruppen` begrenzt den Eintrag.
- `kreuzmehrheit@1`: `mitBegruendungAb` und `mitBegruendungBis` lassen andere Zahlen als `mindestens`/`hoechstens` mit Begründung der Turnierleitung zu, nie unter `mindestAnteil`.

### Startbuch (seit 2026-12-29)

- `wettbewerbsarten[].startbuch` hängt an der Disziplin, nicht am Verband. Die Aufstiegstabelle des DTV (`regeln.schalter.aufstiegstabelle`) ist davon unabhängig.
- `klassenfolge`: Startklassen aufsteigend. In der letzten gibt es Punkte, aber keinen Aufstieg. `ohneStartgruppen`: Gruppen ohne Startbuch.
- `punkte[]`: `{formen, jeGeschlagenes, hoechstens, mindestens[]}`. `mindestens` nennt die Punkte für Platz 1, 2, …; es gilt der höhere Wert. `hoechstens` 0 heißt ohne Grenze.
- `platzierungAbProzent`: Eine Platzierung bekommt nur ein Finalteilnehmer, der so viel Prozent der Teilnehmer geschlagen hat.
- `aufstieg[]`: `{platzierungen, punkte}`, eine Zeile genügt.
- `direktaufstieg`: `{formen, bisPlatz}`. Der Erste steigt auf; steht er schon höher im Startbuch, geht der Aufstieg bis `bisPlatz` über.
- Gerechnet wird in `src/kern/startbuchpunkte.h`. Die Startbücher selbst ändert das Programm nicht.

## Eigene Regeln einer Art (seit 2026-12-27)

- `wettbewerbsarten[].regeln` nennt nur, was von `regeln` der Datei abweicht. Erlaubt sind `runden`, `pausen`, `sternchen`, `fundstellen`, `equality`, `doppelstart`, `kombiniert` und `kommentar`; alles andere wird abgelehnt.
- Objekte gelten Feld für Feld, Listen sowie `doppelstart` und `kombiniert` ersetzen die der Datei ganz, `null` entfernt einen freiwilligen Block. Geprüft wird der fertige Satz mit denselben Regeln wie `regeln`.
- Im Code liefert `regelnDesTurniers` das Regelwerk der Art (`Regelwerk::fuerWettbewerbsart`, `fuerArt` gesetzt); Beispielrechnungen der Art rechnen damit. Beispiel: Solo Standard/Latein in `dtv-tso-2027.json`.

### Bezeichnungen (seit Schritt 8)

- Feste Texte in Druck (deutsch und englisch), HTML-Export und Programmoberfläche nennen die Teilnehmer der Wettbewerbsart statt „Paar“: z. B. `{"starter": "Mannschaft", "starterMehrzahl": "Mannschaften", "starterEnglisch": "team", "starterMehrzahlEnglisch": "teams"}`.
- Ersetzt werden ganze Wörter: „Paar“, „Paares“ → `starter`; „Paare“, „Paaren“ → `starterMehrzahl`; englisch „couple(s)“/„Couple(s)“ (Großschreibung bleibt). „Paarturnier“ oder „Startpaar“ bleiben stehen.
- Genus und Artikel werden nicht angepasst („das Mannschaft“ ist möglich). Fehlen die englischen Felder, erscheint im englischen Druck das deutsche Wort.
- Abfrage im Code: `starterbezeichnung(turnier, regeln)` und `mitStarterbezeichnung` (`src/kern/engine.h`).
- Nicht ersetzt: Veranstaltungslisten über mehrere Turniere, Urkunden und Startnummern, Check-in, Seiten der digitalen Wertung.

### Entscheidungen der Turnierleitung (seit Schritt 8)

- Ein Ziel `{"ziel": "entscheidung", "optionen": [...], "durch": …, "begruendungPflicht": …}` hält den geführten Ablauf nach der Runde an: Die Turnierleitung wählt im Entscheidungsdialog eine Option (Anzeige: `name` der Phase) und gibt bei `begruendungPflicht` eine Begründung an. Ohne Wahl wird keine Runde angelegt.
- Der Turnierbericht vermerkt die Entscheidung (Vermerkart „Entscheidung“: Runde, Zahl der Weiterkommenden, gewählte Phase, Zuständigkeit, Begründung).
- Ein Ziel `entscheidung` **ohne** `optionen` (wie in Einzel: `"durch": "schnittgrenze"`) ist die bisherige Schnittentscheidung: Die Turnierleitung wählt die Zahl der Weiterkommenden, das Programm die Phase. Kein Dialog.
- Bei `"fuehrung": "einzel"` und in Schema 1 erscheint der Dialog nie: Nach einer absolut gewerteten Runde nennt der Ablauf zwar die Optionen, gewählt wird aber wie bisher im AJS-Dialog.

### `beispiele` (Beispielrechnungen; Format vorläufig)

- Liste der Beispiele, je Beispiel: `{name, ablauf, wettbewerbsart?, turnierform?, startgruppe?, starter[Startnummern], wertungsrichter, runden[{phase, wertung?, starter?, wertungen[tanz][starter][wr], entscheidung?}], erwartet{folge[phasen], plaetze[{startnummer, platz}]}}`.
- Schritt 4 prüft nur die Form: Verweise, Abmessungen der Wertungsmatrix, ganze Zahlen ≥ 0, Startnummern, Folge passend zu `runden`.
- Der Lader rechnet jedes Beispiel eines startbaren Ablaufs über den geführten Ablauf nach (Engine, `fuehreBeispieleAus`): erste Runde wie beim Turnierbeginn, Wertungen der Runde eintragen, Folgerunde mit der Zahl der Starter der nächsten Beispielrunde (bzw. der Option aus `entscheidung`). Abweichende Phase, abweichendes Feld, abweichende `erwartet.folge` oder abweichender Platz lehnt die Datei ab (Feldpfad `beispiele[i]…`). Plätze geteilt = Mittelwert. Erfasst werden Kreuze, Plätze und Punkte (auch Buchstaben und Klassen der Sichtung).
- `runden[].wertung`: gewählte Wertung aus `weitereWertungen` der Phase (ohne Angabe die Vorgabe).
- `runden[].entscheidung`: Phase, die die Turnierleitung nach dieser Runde wählt, wenn der Ablauf dort eine Entscheidung mit Optionen verlangt (wie im Dialog, Begründung „Beispielrechnung“).
- Welcher Ablauf ein Turnier führt: Schema 1 immer `einzel`; Schema 2 die Art mit dem Namen `Turnier::wettbewerbsart`, darin `ablaufJeStartgruppe` zu Startgruppe und Turnierform, sonst `ablaufJeForm` zur Turnierform, sonst `ablauf`. Leerer Name (seit Schritt 8): hat die Datei genau eine Art, gilt sie; sonst die Art „Einzel“, falls vorhanden; sonst ist das Turnier gesperrt („nennt keine Wettbewerbsart“). Fehlt Art oder Ablauf, ist er nicht startbar oder kann die Engine ihn noch nicht ausführen, beginnt das Turnier nicht.
- Jeder startbare Ablauf braucht mindestens ein Beispiel (Entwurf 4.5, Entscheidung 10).

### Status „offen“

- `"status": "offen"` (sonst `"umgesetzt"`, Vorgabe) an einer Art, einem Ablauf, einer Phase, einem Wertungsschema oder einem Bausteinverweis, oder ein offener Wert an Stelle eines Werts.
- „offen“ ist kein Ladefehler. Es sperrt aber den Start: `Ablaufdefinition::startbar` = nein, mit Gründen in `sperrgruende`. Eine Art ist startbar, wenn sie selbst nicht offen ist und alle ihre Abläufe startbar sind.
- Ein unbekannter Baustein (nicht im Katalog) ist nur mit `"status": "offen"` am Verweis selbst zulässig; ein offener Zusammenhang genügt nicht, damit ein Tippfehler nicht durchrutscht.
- Ein Baustein aus dem Katalog, der noch nicht umgesetzt ist, ist nur in einem offenen Zusammenhang zulässig. Offen ist ein Zusammenhang, wenn einer dieser Teile ausdrücklich „offen“ ist:
  - der Verweis selbst, die Phase oder der Ablauf;
  - das Wertungsschema;
  - jede Wettbewerbsart, die den Ablauf nutzt (bzw. jede Phase, die die Wertung nutzt).
- Sonst wird die Datei abgelehnt. Es wird nie geraten.

### Prüfregeln (jeder Verstoß lehnt die Datei mit Feldpfad ab)

- Form:
  - Pflichtfeld fehlt, falscher Typ, unbekannter Auswahlwert, unbekanntes Feld.
  - Phasen-id ungültig, doppelt oder `entscheidung`; Name einer Art doppelt.
- Bausteine:
  - Kennung unbekannt (auch eine unbekannte Version).
  - Noch nicht umgesetzt außerhalb von „offen“.
  - Falsche Facette.
  - Unbekannter Parameter oder Wert außerhalb des Bereichs.
  - `bausteine.erfordert` unvollständig, mit unbenutztem oder doppeltem Eintrag.
  - `skating@1` bei Einheit `vortrag`.
- Verweise: Wertung, Phase, Ablauf, Turnierform, Zuständigkeit (`durch`), Ausgang des Bausteins.
- Graph:
  - Es gibt eine Startphase.
  - Jedes Ziel und jede Option existiert.
  - Jede Phase ist vom Start erreichbar.
  - Mindestens eine erreichbare Phase vom Typ `platzierung`.
  - Jede Phase führt zu einer Platzierung oder Entscheidung.
  - Keine Kreise. Erlaubt ist nur die Wiederholung einer Phase mit `wiederholbar` und `hoechstens`. Die Stichrunde liegt außerhalb des Graphen.
- Übergänge: `sonst` zuletzt und nur dort; keine leere Bedingung, auch kein `ausgang: ""`; im Einstieg nur `alle`; Selbstverweis nur bei `wiederholbar`.
- Platzbereiche:
  - Ziele, die gemeinsam erreicht werden, enthalten genau eine Platzierungsphase mit `ab`. Gemeinsam erreicht heißt: in einem Übergang, je Option einer Entscheidung, oder am Ende einer Planungsfolge.
  - `anschliessendAn` hängt an einer Phase derselben Gruppe, die Plätze vergibt, ohne Kreis.
- Wertungsrichter:
  - `wertungsrichter.gerade` verlangt gerade zulässige Zahlen.
  - `wrGruppen.gleichGross` geht nur mit gerader WR-Zahl.
- Arten: jede Turnierform hat einen Ablauf; jeder Ablauf wird von einer Art und jede Wertung von einer Phase verwendet.
- Beispielrechnungen: siehe oben.
- Zahlen: ganze Zahlen müssen im int-Bereich liegen (z. B. 1e10 ist ein Fehler mit Feldpfad).
- Die Prüfung von Graph, Bausteinen und Verweisen (`pruefeAblaufdaten`) läuft erst, wenn Form und Typen fehlerfrei sind.
- Startsperre statt Ladefehler (`nichtAusfuehrbar`): Angaben, die gelesen, aber noch nicht ausgeführt werden, sperren den Start mit Feldpfad, sobald sie vom Kernverhalten abweichen – `rang`, `bekanntgabe`, `sonderfaelle`, `jeBegegnung`, `gleichstand` der Wertung, `bekanntgabe`/`ausgeschiedene`/Startfolge-Parameter der Phase und `stichrunde` (muss `regeln.verfahren.stichrunde` entsprechen). Einzelheiten: Regel-Engine-Entwurf A10.26.

### Beispiel (gekürzt; vollständig: `tests/daten/regelwerke/schema2/einzel-dtv.json`)

```json
{
 "schema": 2, "verband": "DTV", "fassung": "2027-schema2-einzel", "…": "Kopf und regeln wie Schema 1",
 "bausteine": {"erfordert": ["kreuzsumme@1", "skating@1", "einzel-tso-runden@1", "einzel-tso-schnitt@1",
                             "platz-nach-rangschluessel@1", "gruppen-gelost@1", "stichrunde-skating@1"]},
 "wertungen": {
  "kreuze": {"erfassung": "kreuze", "einheit": "tanz", "auswertung": "kreuzsumme@1", "rang": "hoeherBesser"},
  "plaetze-skating": {"erfassung": "plaetze", "einheit": "tanz", "auswertung": "skating@1", "sonderfaelle": ["lift", "ausfall"]}},
 "ablaeufe": {"einzel": {
  "planung": {"baustein": "einzel-tso-runden@1"},
  "start": [{"wenn": {"ausgang": "endrunde"}, "ziele": [{"ziel": "endrunde", "feld": "alle"}]},
            {"sonst": true, "ziele": [{"ziel": "vorrunde", "feld": "alle"}]}],
  "phasen": [
   {"id": "vorrunde", "typ": "auswahl", "wertung": "kreuze", "startfolge": "gruppen-gelost@1",
    "kreuzvorgabe": {"art": "tabelle"}, "auswahl": "einzel-tso-schnitt@1",
    "weiter": [{"wenn": {"ausgang": "zwischenrunde"}, "ziele": [{"ziel": "zwischenrunde", "feld": "gewaehlte"}]},
               {"wenn": {"ausgang": "endrunde"}, "ziele": [{"ziel": "endrunde", "feld": "gewaehlte"}]},
               {"sonst": true, "ziele": [{"ziel": "entscheidung", "durch": "schnittgrenze", "begruendungPflicht": true}]}],
    "ausgeschiedene": "platz-nach-rangschluessel@1"},
   {"id": "zwischenrunde", "…": "wie vorrunde, zusätzlich", "wiederholbar": true, "hoechstens": "ausRegeln"},
   {"id": "endrunde", "typ": "platzierung", "wertung": "plaetze-skating", "plaetze": {"ab": 1}}],
  "stichrunde": [{"zweck": "platzEins", "baustein": "stichrunde-skating@1", "durch": "gleichstandPlatzEins"},
                 {"zweck": "meisterschaft", "baustein": "stichrunde-skating@1"}]}},
 "wettbewerbsarten": [{"name": "Einzel", "…": "wie Schema 1", "teilnehmer": {"art": "paar"}, "ablauf": "einzel"}],
 "beispiele": [{"name": "8 Paare", "ablauf": "einzel", "starter": [1, 2, 3, 4, 5, 6, 7, 8], "wertungsrichter": 5,
                "runden": [{"phase": "vorrunde", "wertungen": [["… 8 Zeilen je 5 Kreuze …"]]},
                           {"phase": "endrunde", "starter": [1, 2, 3, 4, 5, 6], "wertungen": [["… 6 Zeilen je 5 Plätze …"]]}],
                "erwartet": {"folge": ["vorrunde", "endrunde"], "plaetze": [{"startnummer": 1, "platz": 1}]}}]
}
```

- Weitere gültige Dateien:
  - `formation-dtv.json` (3.2), `mannschaft-dtv.json` (3.3), `showdance-wdsf.json` (3.4).
  - Alle drei mit `"status": "offen"` an der Wettbewerbsart, weil sie noch nicht umgesetzte Bausteine verwenden. Abweichend vom Entwurf, der dort nur einzelne Werte als offen markiert.
- `punkteschnitt@1` (Auswahl nach der Rangfolge der absoluten Wertung): `alleBis` (bis zu dieser Zahl schlägt das Programm alle vor), `vorschlagAnteil` (sonst dieser Anteil, kaufmännisch gerundet), `mindestAnteil`, `hoechstens`, `hoechstensBeiGleichstand`. Die Zahl legt die Chairperson in diesen Grenzen fest. `vorschlag` (seit 2026-12-26): bevorzugte Zahl, wenn sie in den Grenzen liegt, z. B. 6 Teams im Finale bei höchstens 8.
- `startklassenJeGruppe[].turnierart` (seit 2026-12-27): Der Eintrag gilt nur dort, z. B. Senioren V nur Standard.
- `turnierformen[].klassen[]` (seit 2026-12-27): Startklassen, die eine Turnierform zulässt, optional je `startgruppen` und `turnierarten` (seit 2026-12-29); ohne Angabe alle.
- `turnierformen[].weitereStarter[]` (seit 2026-12-29): `klasse`, `turnierart`, `tanz`. Starter dieser Klasse gelten in einem Turnier mit genau diesem Tanz nicht als abweichend, z. B. D-Klasse im Paso Doble (F I 4.9.4).
- `zusatzgruppen[]` an einer Wettbewerbsart (seit 2026-12-29): Startgruppen, in denen Paare zusätzlich zur eigenen starten (F I 1.4: Unter 21, Senioren Gold, Senioren Diamond). Das Programm prüft dort keinen Doppelstart; jede in der Gruppe zulässige Klasse passt.
- `taenzeJeKlasse[]` an einer Wettbewerbsart: optional `startgruppe` (seit 2026-12-26), dann gilt der Eintrag nur dort, z. B. drei Tänze für Juvenile I.
  - Optional `anzahl` (seit 2026-12-27, ganze Zahl ab 1, höchstens so viele wie wählbar): Getanzt werden nur so viele der Tänze, die nach `ohne` übrig bleiben; welche, legt das Turnier fest. Klasse E der TSO: `"ohne": [], "anzahl": 1` je Turnierart. Fehlt das Feld, gelten alle übrigen Tänze. `ohne` bleibt Pflicht, auch leer.
  - Wirkung: Ein neues Turnier und der ESV-Import bekommen keinen Tanz vorbelegt, er ist zu wählen; ohne Tanz sperrt der Schritt Prüfung. Der Hinweis „Tänze weichen vom Regelwerk ab“ prüft Anzahl, Zugehörigkeit und Reihenfolge (`Wettbewerbsart::tanzanzahl`, `vorbelegteTaenze`, `taenzeRegelgerecht`).
  - Programmstände vor 2026-12-27 kennen `anzahl` nicht: In Schema 1 (TSO 2026) warnen sie nur, in Schema 2 (TSO 2027 ab Revision 6) lehnen sie den eingebetteten Stand ab und rechnen mit ihrer installierten Fassung.
- Beispielrechnungen mit absoluter Wertung: `toleranz` je Runde in Hundertsteln, je Starter zwei Werte je Wertungsrichter nebeneinander, erst die Wertungsrichter der ersten, dann der zweiten Gruppe.
- Fehlerhafte Varianten je Prüfregel: `tests/daten/regelwerke/schema2/fehlerfaelle.json`.

### Festhalten, Bericht und Mehrplatz (Bezug zu Schema 2)

- Jede neue Runde hält einen Schnappschuss ihrer Bausteine fest (`runde.schnappschuss`, Veranstaltungsdatei Format 3). Der Turnierbericht zeigt ihn im Abschnitt „Regelgrundlage“ zusammen mit Fassung (`anzeigename`), `revision` und Ablauf.
- Mehrplatz: Der Hauptrechner schickt die Liste der benötigten Bausteine (`bausteine.erfordert` aller Turniere und die Kennungen der Schnappschüsse). Ein Arbeitsplatz, dessen Programmstand einen davon nicht kennt, lehnt die Kopplung mit „Programmstand zu alt“ ab.
- Ausgelieferte Regeldateien sind unveränderlich; jede Änderung an der Rechengrundlage einer mitgelieferten Datei kommt als neue `revision` (Prüfsummen in `tst_regelpruefsummen` festgenagelt).

## Beispiel (gekürzt)

```json
{
 "schema": 1, "verband": "DTV", "fassung": "2027-kreisliga", "anzeigename": "Kreisliga 2027",
 "gueltigAb": "", "gueltigBis": "", "quelle": "Beschluss LTV vom …", "basiertAuf": "2027",
 "bezeichnung": "…", "stand": "2027-02-01",
 "regeln": {
  "runden": {"tabelle": [{"von": 7, "bis": 12, "ersteRunde": 6, "zweiteRunde": 0}, …],
             "fortsetzung": "teiler", "teiler": [6, 12, 24, 48], "mindestpaare": 2,
             "endrundePaare": 6, "endrundeHoechstens": 8, "generalLook": true},
  "pausen": {"minuten": 10, "nachGeneralLook": 5, "pflicht": "vergebene", "pflichtFormen": ["DM", "DC", "RLT"]},
  …
 },
 "wettbewerbsarten": […]
}
```

## Vorgabe aus dem Datum (Stand 2026-12-19)

- Die Kennung (`fassung`) ist eine freie, eindeutige Zeichenkette. Es kann mehrere Fassungen je Jahr geben (Nutzervorgabe). Maßgeblich für die Auswahl ist allein `gueltigAb`, tagesgenau; sortiert wird nach `gueltigAb`, nicht nach Kennung. `tst_rundenablauf::fassungskennungNieAlsJahreszahl` prüft, dass keine Kennung als Zahl gelesen oder auf vier Zeichen gekürzt wird.
- Es gilt die zuletzt begonnene mitgelieferte Fassung des Verbands. Eine Fassung endet spätestens mit dem Beginn der nächsten.
- „Solange es kein aktuelles Regelwerk gibt, gilt immer das letzte vorhandene“ (Nutzervorgabe 2026-12-19, `waehleFassungFuerDatum` in `src/kern/regelfassung.h`):
  - Datum nach dem `gueltigBis` der jüngsten Fassung: die jüngste gilt weiter. Ein `gueltigBis` lässt eine Veranstaltung nie ohne Regelwerk.
  - Datum in einer Lücke zwischen zwei Fassungen: die letzte, die vor dem Datum begann.
  - Datum vor der ältesten Fassung: die älteste.
  - In diesen Fällen zeigen die Veranstaltungsdaten einen ruhigen Hinweis („Für den … liegt keine eigene Fassung vor; es gilt die letzte vorhandene: …“). Das sperrt nichts.
- Laden: Zwei mitgelieferte Fassungen eines Verbands mit gleichem `gueltigAb` → die zweite wird abgelehnt. Reicht `gueltigBis` über den Beginn der nächsten hinaus, gilt ab dort die spätere; der Lader warnt.
- Abgrenzung: Ist an einer Veranstaltung eine Fassung gespeichert, die im Programm fehlt (eigene Fassung weder installiert noch eingebettet), bleibt es beim Platzhalter: Prüfung gesperrt, kein stiller Wechsel. Die Veranstaltungsdaten zeigen die gespeicherte Fassung als „(nicht geladen)“ und bieten die letzte vorhandene zum bewussten Umstellen an.
- Datumswechsel über eine Fassungsgrenze (seit 2026-12-21, Regel-Engine Schritt 8): Rückfrage nur für einen Verband, zu dem die Veranstaltung Turniere hat. Ohne solche Turniere folgt die Fassung des Verbands still dem Datum, außer ein gespeicherter Stand (eigene Fassung, abgelehnte Einbettung) fiele dabei weg – dann wird weiter gefragt.
- Hinweis zu den mitgelieferten Dateien: TSO 2026 trägt kein `gueltigAb` (nach hinten unbegrenzt), daher gilt sie für Daten vor 2027 ohne Hinweis. WDSF 2027 beginnt am 01.01.2027, für 2025 und 2026 liegen eigene Dateien bei.

## So legt man eine neue Fassung an

1. **Eigene, abgeleitete Fassung** (z. B. Landesregel):
   1. In den Veranstaltungsdaten „Als Kopie exportieren …“ wählen.
   2. In der Datei `fassung` auf eine neue Kennung setzen, `anzeigename` ändern und `basiertAuf` auf die Basis setzen.
   3. Die Werte ändern.
   4. „Regelwerk einspielen …“ wählen. Die Datei wird geprüft und in den Benutzerordner übernommen.
   5. Die Fassung an der Veranstaltung wählen.
   6. Listen, Bericht und HTML tragen dann „nach angepasstem Regelwerk … (Basis …)“. Der ESV-Dialog warnt.
2. **Neue mitgelieferte Fassung** (neue TSO):
   1. Datei `regelwerk/dtv-tso-<kennung>.json` mit `gueltigAb`/`gueltigBis` anlegen. Die jüngste Fassung lässt `gueltigBis` leer.
   2. Die Gültigkeit der Vorgängerfassung begrenzen (optional: sie endet ohnehin mit dem `gueltigAb` der neuen).
   - Unterjährige Fassungen (mehrere je Jahr): Kennung mit Monat, z. B. `"2027-07"` für eine Fassung ab 01.07.2027, Dateiname `dtv-tso-2027-07.json`, `anzeigename` z. B. „TSO, Stand 01.07.2027“. Die Kennung ist nur ein Name; das Programm liest sie nie als Jahreszahl.
   3. Die Datei als Ressource in `src/app/CMakeLists.txt` eintragen.
   4. Tests in `tests/testregelwerk.h` und den Fachtests ergänzen.
   5. Code ist nur nötig, wenn ein neues Rechenverfahren (neue Kennung) hinzukommt.

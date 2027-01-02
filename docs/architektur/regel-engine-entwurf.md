# Entwurf: Regel-Engine für Wettbewerbsarten und Rundenabläufe

**Zuerst lesen:** Entwurf vor dem Umbau, „heute“ meint den Stand davor. Gebaut ist die Engine wie in `docs/regelwerk-format.md` und `docs/neue-wettbewerbsart.md` beschrieben. Behalten wird er wegen der Begründungen und der Annahmen in Abschnitt 10, auf die Code und arc42 verweisen.

Stand: 2026-12-21. Beschlossen (vorläufig, arc42 ADR-21). Gebaut sind die Schritte 0–8 (alle 2026-12-21; je Schritt der Stand in der Tabelle 5.2, Einzelheiten in ADR-21): 0 Sicherungsnetz, 1 Bausteinkatalog `kern/verfahren.*`, 2 Weichen außerhalb des Kerns, 3 Rangschlüssel und Platzbereiche je Phase (`tst_phasen`), 4 Lader Schema 2 (`kern/ablaufdefinition.*`, `tst_regelwerkschema2`), 5 Engine (`kern/engine.*`, `tst_engine`), 6 Veranstaltungsdatei Format 3 (Stand in 4.4), 7 Doku (`docs/regelwerk-format.md` Schema 2, `docs/neue-wettbewerbsart.md`), 8 Querschnitt (Bezeichnungen je Art, Entscheidungsdialog, Regelgrundlage im Turnierbericht, Bausteinvergleich beim Koppeln). Offen: die Wettbewerbsarten selbst (7.2) und die Annahmen in Abschnitt 10, die der Auftraggeber bestätigen oder korrigieren soll.

- Auftrag: weg von fest einprogrammierten Abläufen, hin zu einer Engine, die je Wettbewerbsart anders arbeitet und je TSO-/WDSF-Fassung aus einer Konfiguration kommt.
- Grundlage: `docs/wettbewerbsarten/*` (README, formation, mannschaft, jmc, breitensport-equality-kombination, wdsf-showdance-pd), arc42 ADR-17/ADR-18, 8.2a/8.2c, `docs/regelwerk-format.md`, `regelwerk/dtv-tso-2027.json`, `regelwerk/wdsf-2027.json`, Kern unter `src/kern`.
- `docs/wettbewerbsarten/dtv-webrecherche.md` lag beim Schreiben nicht vor. Ergebnisse daraus können offene Punkte in Abschnitt 4 schließen, ändern aber den Aufbau nicht.
- Bezeichner statt Zeilennummern, weil parallel am Code gearbeitet wird.
- Nach der Entscheidung des Auftraggebers erledigt (Schritt 7, 2026-12-21): ADR (als ADR-21, weil ADR-19/20 vergeben waren), arc42 5.2/8.1/8.2a, `docs/regelwerk-format.md` Schema 2, `docs/neue-wettbewerbsart.md`.

## 0. Kurzfassung

- Empfehlung: **Ablauf als Daten, Rechnen als geprüfte Bausteine.** Das ist ADR-17 eine Ebene weiter gedacht, keine Abkehr davon.
- Als Daten: welche Runden es gibt, in welcher Folge, mit welcher Erfassung und welchem Wertungsbaustein, wer weiterkommt (Baustein + Zahlen), wohin die Übrigen gehen, Startfolge, WR-Zahl und -Gruppen, Platzbereiche, Stichrunde ja/nein, Zuständigkeiten.
- Als Code: jede Rechnung, die ein Ergebnis bestimmt (Skating Regeln 1–11, Majorität Regeln 5–8, Kreuzsumme, AJS, Ziffernsumme, die TSO-Gleichstandsregeln an der Endrundengrenze).
- Keine Ausdruckssprache. Bedingungen kommen aus einer festen, kleinen Menge (Abschnitt 2.4).
- Ehrliche Grenze: Eine TSO-Änderung, die **neu rechnet** (neue Gleichstandsregel, neue Rundung), braucht weiterhin ein Programm-Update mit neuem Baustein. Alles andere wird eine neue Regeldatei. Das ist Entscheidung 1.
- Zwei stille Fehlerwege müssen **vor** jeder Erweiterung zu (Schritt 0): Fassungswechsel mitgelieferter Dateien ohne Rückfrage (`pruefeRegelwerksstand`), unbekanntes `runde.verfahren` wird zu Kreuzen (`src/daten/speicher.cpp`).
- Aufwand Engine ohne neue Wettbewerbsart: 26 – 43 PT. Neue Arten danach einzeln (Abschnitt 7).

## 1. Grenze Konfiguration / Code

### 1.1 Drei Stufen im Vergleich

| | A: nur Parameter (heute) | B: Ablauf aus Bausteinen (Empfehlung) | C: Ausdruckssprache |
|---|---|---|---|
| Was die Datei beschreibt | Zahlen, Tabellen, Schalter | zusätzlich Rundenfolge, Übergänge, Wahl der Bausteine | zusätzlich Formeln und Regeln selbst |
| Neue Wettbewerbsart | Code an ~65 + ~110 Stellen | Datei, wenn Bausteine reichen; sonst 1 Baustein | Datei |
| Zertifizierbar | ja, Programm = Prüfgegenstand | ja: Bausteine einzeln geprüft, Datei mit Prüfsumme | schwer: jede Datei ist ein Programm |
| Nachrechenbar von Hand | ja | ja, Baustein = benannte Regel der TSO | nur mit Kenntnis der Sprache |
| Testbar | Fachtests je Verfahren | Fachtests je Baustein + Beispielrechnungen je Datei | Tests je Datei nötig, Kombinatorik offen |
| Fehlkonfiguration | gering | mittel, durch strenge Prüfung beherrschbar | hoch, Fehler erst im Turnier sichtbar |
| Aufwand | – | mittel | hoch (Sprache, Editor, Fehlersuche, Doku) |

### 1.2 Begründung für Stufe B

- Zertifizierbarkeit:
  - Der DTV prüft Rechenergebnisse. Ein Baustein mit Kennung und Version (`skating@1`) ist ein fester Prüfgegenstand.
  - Eine Formel in einer Datei wäre ein neuer Prüfgegenstand je Datei. Die offene Frage an den DTV (gilt die Zertifizierung für eigene Fassungen?) würde zum Normalfall.
- Nachrechenbarkeit:
  - Jede TSO-Regel hat einen Namen und eine Fundstelle. Bausteine tragen genau diese (`majoritaet@1` = Anhang 2 Regeln 5–8).
  - Der Turnierbericht kann je Runde nennen: Fassung, Ablauf, Baustein, Parameter.
- Testbarkeit:
  - Skating Regel 10/11, 7er-Endrunde, AJS-Rundung sind die fehlerträchtigen Stellen. Sie haben heute Fachtests (`tst_skating`, `tst_ajs`). In einer Ausdruckssprache müssten sie je Datei neu bewiesen werden.
- Fehlkonfiguration:
  - Die Analysen zeigen, dass die Arten sich in **Zahlen und Reihenfolge** unterscheiden, kaum in der Rechenart (Abschnitt 1.4). Mehr Freiheit als nötig schafft nur Fehlerquellen.
- Wunsch des Auftraggebers:
  - „Bei jeder TSO-Änderung eine neue Konfiguration“ ist mit B erfüllt, solange die Änderung Ablauf, Zahlen oder die Wahl vorhandener Regeln betrifft.
  - Nicht erfüllt bei neuer Rechenart. Dann: neuer Baustein, neue Kennung, alte Runden rechnen mit ihrer alten weiter (wie heute `ajs-3` → `ajs-4`).

### 1.3 Was Daten wird, was Code bleibt

| Thema | Daten (Regeldatei) | Code (Baustein mit Kennung@Version) |
|---|---|---|
| Teilnehmerart | `teilnehmer` (paar, einzel, duo, gruppe, mannschaft), Mitglieder min/max, Bezeichnung | Prüfung der Aufstellung |
| Ablaufgraph | Phasen, Übergänge, Startbedingung, Höchstzahl Zwischenrunden | Ausführung des Graphen (eine Engine) |
| Rundentabellen | Kreuzvorgabe nach Starterzahl, feste Zielgrößen (WDSF Open, ShowDance H.17.2), Anteil ½ / ⅔ | Tabellensuche, Fortsetzung `halbieren`/`teiler` |
| Auswahl | Baustein + Schwellen (Mehrheit, höchstens 7, mindestens die Hälfte) | `einzel-tso-schnitt`, `kreuzmehrheit`, `rangschnitt` |
| Erfassung | Art (Kreuze, Plätze, Punkte, Ziffern, AJS-Werte), Wertebereich, Raster, Einheit (Tanz/Vortrag) | Masken, Zettel, Digi-Seiten je Erfassungsart |
| Auswertung | Wahl des Bausteins, Gewichte, Toleranzen | Kreuzsumme, Skating 1–11, Majorität 5–8, AJS, Ziffernsumme |
| WR | zulässige Zahlen, Gruppen (Zahl, Namen, gleich groß, Losung je Runde) | Gruppenvorschlag, Prüfung |
| Startfolge | Baustein je Phase (gelost je Runde, einmal gelost dann auf-/absteigend, Gruppen) | Auslosung (`src/kern/auslosung.*`) |
| Platzierung | Platzbereich einer Phase („ab 1“, „anschließend an …“), Ausgeschiedene nach Rangschlüssel | geteilte Plätze, Mittelwert |
| Gleichstand | Reihenfolge der Schritte, Stichrunde je Turnierform und Platzbereich | jeder einzelne Schritt (z. B. „untere WR“) |
| Sonderfälle | DQ-Platz, Nichtantritt (+3), Abbruch | Einarbeitung ins Ergebnis |
| Zuständigkeit | wer entscheidet (Turnierleiter, Chairperson, Veranstalter) | Rückfrage, Vermerk im Bericht |
| Schnittstellen | ESV-Wettbewerbsart, Wertungstyp je Phase | Export/Import |

### 1.4 Probe: reichen Parameter, oder braucht es den Graphen?

- Auswahl über Kreuzmehrheit, ein Baustein `kreuzmehrheit@1` gegen drei Quellen:

| Parameter | Formation DTV (G I 15.3) | JMC Small Group/Formation (I 17) | WDSF Formation (F.7) |
|---|---|---|---|
| Mehrheit | mehr als die Hälfte der WR | mehr als die Hälfte (abgeleitet) | Mehrheit der Kreuze (F.7.5) |
| direkt ins Finale bis | 7 | 7 | 6, bei Gleichstand 7 (F.7.4) |
| mindestens weiter | Hälfte der Vorrunde | Hälfte, Endrunde mindestens 3 | Hälfte (F.7.3) |
| bei mehr Gewählten | Zwischenrunde | Zwischenrunde | 2. Runde bzw. Semifinale |
| nach Zwischenrunde höchstens | 6 | 7 (Kreuzvorgabe höchstens 6, offen) | 6 |
| zu wenige mit Mehrheit | nicht geregelt → Entscheidung | nicht geregelt → Entscheidung | nicht geregelt |

  - Ergebnis: Die **Auswahl** ist ein Baustein mit Parametern.
  - Der Unterschied liegt im **Graphen**: Wohin gehen die Nichtgewählten? DTV-Formation: Kleines Finale. JMC-Formation im Ligaturnier: Platzierungsrunde, außer nach Zwischenrunde oder bei nur einer Ausgeschiedenen. Small Group und WDSF: Platz nach Kreuzsumme.
  - Also braucht es beides: Bausteine mit Parametern **und** einen Graphen für die Wege.
- Feste Rundentabelle, ShowDance H.17.2 gegen `regeln.runden.wdsfOpen`:
  - Gleiche Form `{von, bis, zielgroessen}`.
  - Andere Bedeutung: bei WDSF Open ist `zielgroessen[0]` die Kreuzvorgabe einschließlich Freilosen; bei ShowDance wird nach Punktrang geschnitten und es gibt keine Kreuze.
  - Ergebnis: ein Planungsbaustein `rundentabelle@1` mit Daten; die Auswahl dahinter ist `rangschnitt@1`. `wdsfOpen` bleibt zunächst gekapselt (Abschnitt 2.6) und kann später darauf abgebildet werden.

## 2. Modell der Engine

### 2.1 Kette

- Wettbewerbsart → Ablaufdefinition (je Turnierform wählbar) → Phasen → je Phase Wertungsschema, Startfolge, Auswahl, Übergänge → Ergebnis.
- Vier getrennte Facetten je Phase. Die heutige Weiche `istAjsRunde`/`istKreuzrunde` vermischt sie:
  1. **Erfassung**: Was gibt ein WR ein? (Kreuze, Plätze, Punkte je Gebiet, Ziffern, AJS-Werte)
  2. **Auswertung**: Wie wird daraus je Starter ein Rangschlüssel oder Platz?
  3. **Auswahl**: Wer kommt weiter, wer entscheidet bei Gleichstand?
  4. **Platzierung**: Welchen Platzbereich vergibt die Phase, wie werden Ausgeschiedene eingereiht?
- Beleg, dass die Trennung nötig ist: ShowDance wertet mit AJS **und** wählt aus (1. Runde); Formation erfasst Punkte, wertet aber Kreuze bzw. Plätze.

### 2.2 Begriffe im Datenformat (Schema 2)

- `wertungen`: benannte Wertungsschemata (Erfassung + Auswertung + Rangrichtung + WR-Gruppen).
- `ablaeufe`: benannte Ablaufdefinitionen (Phasen, Start, Übergänge, Stichrunde).
- `wettbewerbsarten[i]`: zusätzlich `teilnehmer`, `bezeichnungen`, `ablauf` (Vorgabe) und `ablaufJeForm` (Turnierform → Ablauf), `esv`, optional `regeln` (überschreibt Teile von `regeln` je Art, fehlende Werte erben).
- Weitere Felder eines Ablaufs: `start` (Einstieg nach Starterzahl), `planung` (Baustein für die vorgeschlagene Rundenfolge), `stichrunde`, `platzziffern`, `pflichtschritte` (z. B. Stellprobe), `pausen` (überschreibt `regeln.pausen` für diesen Ablauf).
- WR-Zahlen bleiben in `turnierformen[].wertungsrichterZulaessig`; die Art ergänzt nur `wertungsrichter.gerade` und die Gruppen im Wertungsschema. Keine zweite Quelle für dieselbe Zahl.
- `durch` nennt immer eine Rolle (`turnierleiter`, `veranstalter`, `chairperson`) oder einen Schlüssel aus `regeln.zustaendig`, der auf eine Rolle zeigt. Andere Werte lehnt der Lader ab.
- `bausteine.erfordert`: Liste aller verwendeten Bausteine mit Version. Fehlt einer im Programm: Datei abgelehnt.
- `offen`: Eine Phase oder ein Parameter mit `"status": "offen"` macht den Ablauf **nicht startbar** („für dieses Regelwerk noch nicht umgesetzt“, wie heute bei leerer Rundentabelle). Nie raten.

### 2.3 Phase

| Feld | Bedeutung |
|---|---|
| `id`, `name` | Kennung im Graphen, Anzeigename (deutsch; englisch über Übersetzung der Kennung) |
| `typ` | `sichtung` (ohne Wertung), `auswahl`, `platzierung` |
| `wertung` | Verweis auf ein Wertungsschema |
| `wiederholbar`, `hoechstens` | z. B. Zwischenrunde, Höchstzahl aus Daten |
| `startfolge` | Baustein: `gruppen-gelost@1`, `folge-gelost-je-runde@1`, `folge-auf-absteigend@1` |
| `kreuzvorgabe` | `tabelle` \| `anteil {zaehler, nenner, rundung, hoechstens}` \| `fest` je Turnierform |
| `auswahl` | Baustein + Parameter; liefert einen **benannten Ausgang** und die Listen `gewaehlte`, `uebrige` |
| `weiter` | geordnete Liste `{wenn, ziele[{ziel, feld}], uebrige}`; erster Treffer gilt |
| `plaetze` | nur `platzierung`: `{"ab": 1}` oder `{"anschliessendAn": "<phase>"}` |
| `ausgeschiedene` | Baustein für die Plätze derer, die hier enden (`platz-nach-rangschluessel@1`) |

### 2.4 Bedingungen: feste Menge, keine Sprache

- Erlaubte Schlüssel in `wenn` (alle angegebenen müssen zutreffen):
  - `ausgang`: Name, den der Auswahlbaustein liefert (`endrunde`, `zwischenrunde`, `entscheidung`, …)
  - `starter`, `gewaehlt`, `uebrige`: Zahl mit `{bis}`, `{ab}`, `{gleich}`
  - `getanzt`: `{phase, ab|bis}` (z. B. „nach einer Zwischenrunde“)
  - `turnierform`: Liste von Kürzeln
  - `wertung`: Liste der Wertungen, mit denen die Runde getanzt wurde (seit 2026-12-27; nur in `weiter`)
- `{"sonst": true}` als letzter Eintrag ist Pflicht, außer die Fälle sind nachweislich vollständig.
- Kein Rechnen, keine Verweise auf andere Felder, kein „oder“. Was sich damit nicht sagen lässt, gehört in einen Baustein.
- Ziel `entscheidung` ist ein vollwertiger Ausgang: `{"ziel": "entscheidung", "durch": "turnierleiter", "optionen": [...], "begruendungPflicht": true}`. Die Engine hält an, fragt, vermerkt im Turnierbericht (wie heute `Entscheidung::Turnierleitung`, `Runde::schnittBegruendung`).

### 2.4a Zulässige Wertungen je Phase (2026-12-27)

- Eine Phase nennt ihre Vorgabe (`wertung`) und weitere zulässige Wertungen (`weitereWertungen`), je Wertung bei Bedarf mit eigenem Auswahlbaustein und eigener Kreuzvorgabe. Im Kern ist jede weitere Wertung eine fertige Kopie der Phase (`Phase::alternativen`); `phaseMitWertung` liefert die Fassung, mit der eine Runde läuft.
- Die Wertung einer Runde wird nicht zusätzlich gespeichert: Sie folgt aus der Erfassung der Runde. Deshalb hat jede zulässige Wertung einer Phase eine andere Erfassung.
- Oberfläche: `zulaessigeWertungen` füllt die Auswahl „Wertungssystem“, `stelleRundeAufWertungUm` stellt um.

### 2.5 Bausteinkatalog (Startbestand)

| Kennung | Facette | Herkunft im Code | Status |
|---|---|---|---|
| `kreuzsumme@1` | Auswertung | `werteVorrunde`, `kreuzsummenDerRunde`, `effektiveKreuze` | vorhanden |
| `skating@1` | Auswertung | `werteEndrunde`, `werteTanz`, `werteSumme` (Regeln 1–11) | vorhanden |
| `majoritaet@1` | Auswertung | `werteTanz` (Regeln 5–8, ein Durchgang) | vorhanden, neu benannt |
| `ajs-3` | Auswertung | `werteAjs`, `komponenteAjs3` | vorhanden |
| `ajs-skating@1` | Auswertung | `werteAjsMitSkating` (AJS 24, `src/kern/ajs24.*`) | vorhanden (2026-12-29) |
| `ziffernsumme@1` | Auswertung | – | neu |
| `einzel-tso-runden@1` | Planung | `schlageRundenfolgeVor`, `kreuzvorgabeErsteRunde`, Sternchen-Funktionen | vorhanden, gekapselt |
| `einzel-tso-schnitt@1` | Auswahl | `bestimmeNaechsteRunde`, `schnittanalyse`, `Endrundengleichstand` | vorhanden, gekapselt |
| `wdsf-open-runden@1` | Planung | `wdsfOpenRundenfolge`, `wdsfGesetzteInFolgerunde` | vorhanden, gekapselt |
| `rundentabelle@1` | Planung | – (Form wie `WdsfOpenRundenzeile`) | neu |
| `kreuzmehrheit@1` | Auswahl | – | neu |
| `rangschnitt@1` | Auswahl | Teile aus AJS-Folgerunde | neu |
| `platz-nach-rangschluessel@1` | Platzierung | `ausgeschiedenePaare`, `setzeGesamtergebnis` | vorhanden, verallgemeinern |
| `gruppen-gelost@1` | Startfolge | `src/kern/auslosung.*` | vorhanden |
| `folge-gelost-je-runde@1`, `folge-auf-absteigend@1` | Startfolge | `Rundenauslosung` (Gruppen zu je einer Nummer) | neu |
| `stichrunde-skating@1` | Gleichstand | `src/kern/stichrunde.*` | vorhanden |
| `geteilt-mittelwert@1` | Gleichstand | in `werteTanz`, `plaetzeAusEndrunde` | vorhanden |
| `entscheidung@1` | Auswahl | `Entscheidung::Turnierleitung`, `Runde::schnitt`, `schnittBegruendung` | vorhanden, verallgemeinern |
| `ajs-geltung@1` | Planung | `ajsVorgesehen`, `ajsRundentypImTurnier`, `belegeAjsVor` | vorhanden, gekapselt |

- Jeder Baustein beschreibt im Code seine Parameter (Name, Typ, Bereich). Der Lader prüft dagegen.
- Jeder Baustein nennt seine Fundstellen-Schlüssel; der Text kommt weiter aus `regeln.fundstellen`.

### 2.6 Einzel bleibt gekapselt

- Einzel wird **nicht** in allgemeine Grundbausteine zerlegt. `einzel-tso-runden@1` und `einzel-tso-schnitt@1` rufen die heutigen Funktionen unverändert auf und lesen wie heute `regeln.runden`, `regeln.sternchen`.
- Grund: 6.5.4.3–6.5.4.7 (Gleichstand am Teiler, 7er-Endrunde, Pflicht-Zwischenrunde bei 11/12, Sternchenabzug) sind über Jahre belegt und per Vergleichslauf 1–200 Paare abgesichert. Eine Neuzerlegung bringt nur Risiko.
- Eine Schema-1-Datei bekommt beim Laden **implizit** den Ablauf `einzel` und die Wertungen `kreuze`/`plaetze-skating`. Die Datei bleibt unverändert, ihre Prüfsumme auch.
- Das gilt auch für die WDSF-Dateien (`wdsf-2025/2026/2027.json`, ebenfalls Schema 1). Ihre implizite Abbildung braucht zusätzlich:
  - `planung` = `wdsf-open-runden@1`, wenn `regeln.runden.wdsfOpen` vorhanden ist und die Turnierform ein Open ist.
  - Die Form- und Art-Erkennung aus `istWdsfOpenPaarturnier` (heute im Code, einschließlich `starts_with("solo")`) wandert **unverändert in diesen Baustein**. Sie entfällt erst, wenn eine Schema-2-Datei die Zuordnung über `ablaufJeForm` selbst trägt.
  - AJS-Geltung: gekapselter Baustein `ajs-geltung@1` um `ajsVorgesehen`, `ajsRundentypImTurnier`, `ajsToleranzvorgabe`, `belegeAjsVor` (Rundentyp-Erkennung mit den Ausnahmen 25–28 und 13–14 Paare). Er wählt je Runde zwischen den Wertungen `kreuze`/`plaetze-skating` und `ajs`.
  - Freilose (`wdsfGesetztePaare`, `wdsfGesetzteInFolgerunde`) bleiben Teil von `wdsf-open-runden@1`.

- Seit 2026-12-27 steht dieser Ablauf in `dtv-tso-2027` und `wdsf-2027` ausdrücklich in der Datei (`"fuehrung": "einzel"`, A10.31). Gekapselt bleiben die Bausteine; ältere Fassungen und eingebettete Stände werden weiter implizit gelesen.

### 2.6a Abgrenzung: was nicht in die Engine gehört

- Die Engine arbeitet **je Turnier**. Außerhalb liegen:

| Thema | Wo | Art |
|---|---|---|
| Equality | Kennzeichen an Meldung/Starter, Zulassungsprüfung, befristete Geltung in der Regeldatei | Daten + Prüfung; Ablauf `einzel` unverändert |
| Doppelstart | Startmatrix in der Regeldatei, Prüfung beim Melden/Check-in, Ist-Einstufung im Export | Daten + Prüfung; Auswertung unverändert |
| Kombiniertes Turnier (F I 6.1/6.2) | Verknüpfung „kombiniert mit“ über der Engine; Teilergebnis je Ursprungsturnier als eigener Ergebnisbaustein | Schicht über den Turnieren |
| Errechnete (Basic) Kombination | Verknüpfung „errechnet aus“, eigener Rechenbaustein über fertigen Gesamtergebnissen; umgesetzt am 2026-12-27 (`kern/errechnetekombination.*`), ohne angehängte D-Liste | Schicht über den Turnieren |
| Liga, Auf-/Abstieg, Ranglisten | ESV/Ligaverwaltung | nicht im Programm |
| Starter-Mitglieder, Aufstellung, Ersatz | Stammdaten-Modell | eigene Baustelle (5.2) |

- Gemeinsam getanzte Runde zweier Turniere (kombiniertes Turnier): **in diesem Entwurf nicht gelöst.**
  - Die Engine kennt keine Runde, die zu zwei Turnieren gehört.
  - Denkbarer Weg: ein führendes Turnier mit allen Startern tanzt und wertet; die Teilergebnisse werden daraus je Ursprungsturnier abgeleitet (Baustein `teilergebnis`). Ob das der TSO genügt, ist mit `breitensport-equality-kombination.md` Abschnitt 3 zu klären, bevor es jemand baut.

### 2.7 Brüche im heutigen Modell, die die Engine auflösen muss

- `Turnier::runden` ist eine Liste, „weitergekommen = steht in späterer Runde“ (`nummernSpaetererRunden`, `ausgeschiedenePaare`, `setzeGesamtergebnis`).
  - Bricht beim Kleinen Finale und bei der Platzierungsrunde: Die Nichtgewählten stehen in einer späteren Runde, sind aber nicht weitergekommen.
  - Lösung: `Runde` bekommt `phase` (Kennung aus dem Ablauf) und `feldAus` (Runde und Liste `gewaehlte`/`uebrige`).
  - Innerhalb einer Kette von `auswahl`-Phasen bleibt die heutige Regel die Wahrheit: ausgeschieden ist, wer in keiner späteren Runde der Kette steht. Nur so kommen Sternchenpaare, WDSF-Freilose, Nachrücker (`rueckeNach`) und Hoffnungsrunden richtig heraus; `feldAus` deckt sie nicht ab und ersetzt die Regel nicht.
  - `plaetze` und `feldAus` legen nur fest, welchen Platzbereich **parallele** `platzierung`-Phasen vergeben (Großes/Kleines Finale, Platzierungsrunde). Einzel hat genau eine `platzierung`-Phase; dort ändert sich nichts.
  - Der Vergleichslauf zu Schritt 3 enthält diese vier Fälle ausdrücklich.
  - **Stand Schritt 3 (2026-12-21):**
    - `Runde` hat `phase` (Kennung), `phasentyp` (optional, `Phasentyp` aus `kern/ablaufdefinition.h`), `plaetze` (`Platzvorgabe {ab, anschliessendAn}`) und `feldAus` (`Feldherkunft {runde, liste: gewaehlte|uebrige}`). Noch nicht gespeichert (Schritt 6) und von keinem Programmweg gesetzt; ohne Angabe gilt die Ableitung aus `Rundenart` und Lage (`phasentypDerRunde`, `phaseDerRunde`: `endrunde`, `sichtung` für den General Look, `vorrunde`, `zwischenrunde`, dazu `hoffnungsrunde`), die genau den bisherigen Stand ergibt.
    - „Endet in Runde i“ (in keiner späteren Runde) bleibt die Wahrheit für Ausgeschiedene und Plätze, auch bei parallelen Platzierungsphasen: wer ins Kleine Finale geht, bekommt dort seinen Platz. Neu ist nur, **wo** ein Block beginnt: `setzeGesamtergebnis` vergibt je Runde einen Platzblock, ohne Vorgabe wie bisher nach allen späteren Runden, mit `plaetzeAb` bzw. `anschliessendAn` an der genannten Stelle, unabhängig von der Folge in der Liste (Kleines Finale vor dem Großen getanzt). Anschluss an eine fehlende Runde oder im Kreis: ohne Platz, mit Hinweis.
    - „Weitergekommen“ ist eine eigene Abfrage `weitergekommene(t, ri)`: späteren Runden, die aus den Übrigen der Runde gespeist werden (`feldAus.liste = uebrige`), zählen nicht. `nummernSpaetererRunden` bleibt die Abfrage „endet nicht hier“. „Weiter“ in Kreuzrundenübersicht und Wertungstabelle (`unterlagen.cpp`) und in der Videoausgabe (`videoszene.cpp`) fragt `weitergekommene`.
    - `istPlatzierungsrunde` stützt sich auf die Phase; `indexDerPlatzierungsrunde` nennt die Runde, die Platz 1 vergibt; `platzierungAusgewertet` verlangt die letzte Runde und davor jede Platzierungsrunde mit Platzvorgabe (Altdatei mit zwei Endrunden ohne Vorgabe: wie bisher nur die letzte).
    - Belegt durch `tst_phasen`: Kopien des Stands vor Schritt 3 gegen den neuen Weg (reine Funktion mit allen Schaltern, 3000 Fälle; 600 Turniere über den Kern mit gesetzten Paaren, Nachrückern über `rueckeNach`, Hoffnungsrunde, Stichrunde um Platz 1, Disqualifikation, Rückzug, fehlenden Plätzen, Altdatei; je ohne Regelwerk, DTV 2027, WDSF 2027). Der Vergleichslauf hat Sternchen und WDSF-Freilose, aber keine Nachrücker, keine Hoffnungsrunde und keine gefüllten Stichrunden; deshalb diese eigenen Tests. Vergleichslauf unverändert grün, Referenzen nicht neu erzeugt.
    - Grenze: `feldAus` nennt genau eine Quelle. Eine Zwischenrunde nach einer Hoffnungsrunde (Feld aus Vorrunde **und** Hoffnungsrunde) lässt sich damit nicht beschreiben; für sie bleibt `feldAus` leer (abgeleitet). Seit 2026-12-29 nennt stattdessen die Hoffnungsrunde selbst die direkt Qualifizierten (`Runde::direktWeiter`). Sichtung (General Look) zählt bei `istAuswahlrunde` weiter mit.
- `Rundenart {Vorrunde, Zwischenrunde, Endrunde}` trägt drei Fragen zugleich: Kreuze oder Plätze, letzte Runde, offene Wertung.
  - Lösung: `typ` der Phase plus Wertungsschema. `Rundenart` bleibt als abgeleiteter Wert für Altcode, bis er umgestellt ist.
  - `istHoffnungsrunde` und `istGeneralLook` werden eigene Phasen statt Erkennung aus dem Starterfeld (Import bleibt bei der Erkennung).
- `Rundenteilnahme::kreuze` ist „höher ist besser“, AJS nutzt es schon für Tausendstel.
  - Lösung: `rangschluessel` (Ganzzahl) + `richtung` + `skala` für die Anzeige. Ziffernsumme: niedriger ist besser, halbe Ziffern als Ganzzahl in Halben.
  - **Stand Schritt 3 (2026-12-21):** `Rundenteilnahme::rangschluessel` + `richtung` (`Rangrichtung`, leer = `kreuze`), `Rundenergebnis::richtung`, `hintersterSchluessel` (Rückzug/DQ/fehlender Wert hinten in beiden Richtungen), `Ergebniszeile::richtung`; `setzeGesamtergebnis` und `ausgeschiedenePaare` ordnen nach der Richtung. `skala` (Anzeige) fehlt noch (Schritt 8); Listen zeigen den Schlüssel weiter als „Kreuze“.
- Mannschaft: Wertung je Paar, Ergebnis je Mannschaft.
  - Lösung: `aggregation {ueber: "teilstarter", art: "summe"}` im Wertungsschema; setzt `Starter::teilStarterIds` voraus (Starter-Modell, nicht Teil der Engine).
- Wertungsmatrix `Runde::wertungen[tanz][starter][wr]` in `int`:
  - passt für Kreuze, Plätze, Ziffern (in Halben), mit „Tanz“ = Einheit (Tanz oder Vortrag).
  - Punkte je Wertungsgebiet und AJS brauchen mehrere Werte je WR: eigener Block nach dem Muster `AjsRunde`, verallgemeinert auf n Werte.
- Direkte Aufrufe an der Weiche vorbei: `werteStichrunde` in `gesamtergebnis.cpp`, öffentliches Ergebnis-JSON in `src/server/webserver.cpp` (rechnet Skating direkt, ohne Lifts und Ausfälle). Beide gehen über die Engine. **Erledigt (Schritt 1/2, 2026-12-21):** `werteStichrunde` rechnet über `skating@1`; `oeffentlichesErgebnis` (Webserver) über `werteRunde`/`werteEndrundeImTurnier` mit Lifts und Ausfällen. AJS-Endrunde und Endrunde mit Disqualifikation bleiben dort unveröffentlicht (offen).

### 2.8 Schnittstelle im Kern (Skizze)

- `kern/verfahren.h`:
  - `struct Erfassungsschema { art; einheit; werteJeWr; bereich; gruppen; }`
  - `struct Rundenergebnis { je Starter: rangschluessel, platz (Platzbereich), aufschluesselung; richtung; vollstaendig; fehler; hinweise; }`
  - `struct Auswertungsbaustein { kennung; pruefeParameter(); unvollstaendig(t, r); werte(t, r) -> Rundenergebnis; }`
  - `struct Auswahlbaustein { kennung; waehle(Rundenergebnis, lage, parameter) -> {ausgang, gewaehlte, uebrige, optionen}; }`
  - `const Auswertungsbaustein *findeAuswertung(kennung)` usw.; analog zu `ajsVerfahrenUmgesetzt`.
- `kern/ablaufdefinition.h`: Datenstrukturen aus Abschnitt 2.2–2.4, ohne Qt.
- `kern/engine.h`: `ersterSchritt(t, ablauf)`, `naechsterSchritt(t, ri, ablauf) -> {ziele | entscheidung | ende}`, `gesamtergebnis(t, ablauf)`.
- `ablaufrunden.cpp` (`legeErsteRundeAn`, `legeNaechsteRundeAn`, `zielFuerSchnitt`) und `ablaufhindernis.cpp` (`weiterHindernis`) rufen die Engine statt eigener Fallunterscheidung.
- Der Kern fragt weiter nie nach Fassung oder Name der Wettbewerbsart. Statische Prüfung wie `keineFassungsvergleicheImKern`, erweitert um Vergleiche mit Artnamen. `istWdsfOpenPaarturnier` (`starts_with("solo")`) entfällt: die Art wählt ihren Ablauf selbst.

## 3. Datenformat: Beispiele

- Alle Beispiele gekürzt. Was die Quellen offen lassen, ist mit `"status": "offen"` markiert und nicht mit einem Wert belegt.
- Kürzel der Turnierformen für Formation, Mannschaft und ShowDance sind Platzhalter.

### 3.1 Einzel Standard/Latein DTV (heutiger Stand, muss gleich rechnen)

```json
{
 "schema": 2, "verband": "DTV", "fassung": "2027",
 "bausteine": {"erfordert": ["kreuzsumme@1", "skating@1", "einzel-tso-runden@1",
   "einzel-tso-schnitt@1", "platz-nach-rangschluessel@1", "gruppen-gelost@1", "stichrunde-skating@1"]},
 "regeln": {"runden": {"tabelle": ["… wie Schema 1 …"], "fortsetzung": "teiler", "endrundePaare": 6,
   "gleichstand": {"…": "wie Schema 1"}}, "sternchen": {"…": "…"}},
 "wertungen": {
  "kreuze": {"erfassung": "kreuze", "einheit": "tanz", "auswertung": "kreuzsumme@1",
             "rang": "hoeherBesser", "bekanntgabe": "geschlossen"},
  "plaetze-skating": {"erfassung": "plaetze", "einheit": "tanz", "auswertung": "skating@1",
             "sonderfaelle": ["lift", "ausfall"], "bekanntgabe": "wahl"}
 },
 "ablaeufe": {
  "einzel": {
   "planung": {"baustein": "einzel-tso-runden@1"},
   "phasen": [
    {"id": "sichtung", "name": "General Look", "typ": "sichtung",
     "weiter": [{"sonst": true, "ziele": [{"ziel": "endrunde", "feld": "alle"}]}]},
    {"id": "vorrunde", "name": "Vorrunde", "typ": "auswahl", "wertung": "kreuze",
     "startfolge": {"baustein": "gruppen-gelost@1"}, "kreuzvorgabe": {"art": "tabelle"},
     "auswahl": {"baustein": "einzel-tso-schnitt@1"},
     "weiter": [
      {"wenn": {"ausgang": "zwischenrunde"}, "ziele": [{"ziel": "zwischenrunde", "feld": "gewaehlte"}]},
      {"wenn": {"ausgang": "endrunde"}, "ziele": [{"ziel": "endrunde", "feld": "gewaehlte"}]},
      {"sonst": true, "ziele": [{"ziel": "entscheidung", "durch": "schnittgrenze", "begruendungPflicht": true}]}],
     "ausgeschiedene": {"baustein": "platz-nach-rangschluessel@1"}},
    {"id": "zwischenrunde", "name": "Zwischenrunde", "typ": "auswahl", "wertung": "kreuze",
     "wiederholbar": true, "…": "wie Vorrunde; Höchstzahl aus regeln.runden.zwischenrundenHoechstens"},
    {"id": "endrunde", "name": "Endrunde", "typ": "platzierung", "wertung": "plaetze-skating",
     "plaetze": {"ab": 1}}
   ],
   "stichrunde": [
    {"zweck": "platzEins", "baustein": "stichrunde-skating@1", "durch": "gleichstandPlatzEins"},
    {"zweck": "meisterschaft", "baustein": "stichrunde-skating@1"}]
  }
 },
 "wettbewerbsarten": [{"name": "Einzel", "teilnehmer": {"art": "paar"},
   "bezeichnungen": {"starter": "Paar", "starterMehrzahl": "Paare"},
   "ablauf": "einzel", "esv": {"wettbewerbsart": "Einzel", "wertungstyp": {"auswahl": "K", "platzierung": "P"}},
   "startgruppen": ["…"], "turnierformen": ["…"]}]
}
```

- `durch` verweist auf einen Schlüssel aus `regeln.zustaendig` (feste Menge, kein freier Pfad).
- Der Einstieg (Sichtung, Vorrunde oder gleich Endrunde) kommt aus `einzel-tso-runden@1`, wie heute aus `schlageRundenfolgeVor`.
- WDSF Einzel: gleiche Phasen; `planung` = `wdsf-open-runden@1` je Turnierform über `ablaufJeForm`; Phasen dürfen `wertungJeForm` tragen, das die AJS-Geltung (`regeln.ajs.geltung`) ersetzt. Bis dahin bleibt `ajsVorgesehen` als gekapselter Baustein.

### 3.2 Formation DTV (Vorrunde → Mehrheitsauswahl → Großes/Kleines Finale)

```json
"wertungen": {
 "formation-auswahl": {
  "erfassung": {"status": "offen", "kommentar": "Punkte 1–10 je Wertungsgebiet erfassen und Kreuze ableiten, oder nur Kreuze erfassen (D 12.2 regelt nur den Zettel) – Entscheidung 8"},
  "einheit": "vortrag", "auswertung": "kreuzsumme@1", "rang": "hoeherBesser", "bekanntgabe": "geschlossen",
  "wrGruppen": {"namen": ["untere", "obere"], "gebiete": [["TQ", "MM"], ["TS", "CP"]],
                "gleichGross": true, "losung": "jeRunde"}},
 "formation-platz": {
  "erfassung": "plaetze", "einheit": "vortrag", "auswertung": "majoritaet@1", "bekanntgabe": "offen",
  "wrGruppen": {"…": "wie oben"},
  "gleichstand": [
   {"baustein": "untere-wr", "status": "offen", "kommentar": "G I 19.3: Rechenweg nicht in der TSO"},
   {"baustein": "geteilt-mittelwert@1"}]}
},
"ablaeufe": {
 "formation-liga": {
  "start": [
   {"wenn": {"starter": {"bis": 5}}, "ziele": [{"ziel": "grosses-finale", "feld": "alle"}]},
   {"sonst": true, "ziele": [{"ziel": "vorrunde", "feld": "alle"}]}],
  "phasen": [
   {"id": "vorrunde", "name": "Vorrunde", "typ": "auswahl", "wertung": "formation-auswahl",
    "startfolge": {"baustein": "folge-gelost-je-runde@1"},
    "kreuzvorgabe": {"art": "anteil", "zaehler": 2, "nenner": 3,
                     "rundung": {"status": "offen", "kommentar": "G I 17.3 nennt keine Rundung"},
                     "jeForm": {"DM": 6}},
    "auswahl": {"baustein": "kreuzmehrheit@1",
                "parameter": {"mehrheit": "mehrAlsHaelfte", "mindestAnteil": [1, 2],
                              "zuWenige": "entscheidung"}},
    "weiter": [
     {"wenn": {"ausgang": "entscheidung"},
      "ziele": [{"ziel": "entscheidung", "durch": "turnierleiter", "begruendungPflicht": true}]},
     {"wenn": {"gewaehlt": {"bis": 7}, "uebrige": {"ab": 1}},
      "ziele": [{"ziel": "grosses-finale", "feld": "gewaehlte"}, {"ziel": "kleines-finale", "feld": "uebrige"}]},
     {"wenn": {"gewaehlt": {"bis": 7}}, "ziele": [{"ziel": "grosses-finale", "feld": "gewaehlte"}]},
     {"sonst": true, "ziele": [{"ziel": "zwischenrunde", "feld": "gewaehlte"}],
      "uebrige": {"baustein": "platz-nach-rangschluessel@1"}}]},
   {"id": "zwischenrunde", "name": "Zwischenrunde", "typ": "auswahl", "wertung": "formation-auswahl",
    "kreuzvorgabe": {"art": "anteil", "zaehler": 2, "nenner": 3, "jeForm": {"DM": 4}},
    "auswahl": {"baustein": "kreuzmehrheit@1",
                "parameter": {"hoechstens": 6, "beiMehr": "entscheidung"}},
    "weiter": [
     {"wenn": {"ausgang": "entscheidung"},
      "ziele": [{"ziel": "entscheidung", "durch": "turnierleiter", "begruendungPflicht": true}]},
     {"sonst": true, "ziele": [{"ziel": "endrunde", "feld": "gewaehlte"}],
      "uebrige": {"baustein": "platz-nach-rangschluessel@1"}}]},
   {"id": "grosses-finale", "name": "Großes Finale", "typ": "platzierung",
    "wertung": "formation-platz", "plaetze": {"ab": 1}},
   {"id": "kleines-finale", "name": "Kleines Finale", "typ": "platzierung",
    "wertung": "formation-platz", "plaetze": {"anschliessendAn": "grosses-finale"}, "mindestStarter": 1},
   {"id": "endrunde", "name": "Endrunde", "typ": "platzierung",
    "wertung": "formation-platz", "plaetze": {"ab": 1}}
  ],
  "stichrunde": [
   {"turnierform": ["DM"], "plaetze": {"von": 1, "bis": 2}, "baustein": "stichrunde-skating@1"},
   {"turnierform": ["AUF"], "plaetze": {"von": 1, "bis": 4}, "baustein": "stichrunde-skating@1"}],
  "platzziffern": {"nichtAngetreten": {"zuschlag": 3}, "abbruch": "letzterDerRunde", "dq": "letzterDesTurniers"}
 }
},
"wettbewerbsarten": [{"name": "Formation", "teilnehmer": {"art": "gruppe", "einheit": "paar",
   "startendMin": 5, "startendMax": 8, "ersatzMax": 4},
   "bezeichnungen": {"starter": "Formation", "starterMehrzahl": "Formationen"},
   "ablaufJeForm": {"LIGA": "formation-liga", "DM": "formation-liga"},
   "wertungsrichter": {"gerade": true},
   "esv": {"wettbewerbsart": "FormationStdLat", "wertungstyp": {"auswahl": "FK", "platzierung": "FP"},
           "stichrunde": "PSR"}}]
```

- WR-Zahlen 6/8/10 (D 8.1.9) stehen wie bisher in `turnierformen[].wertungsrichterZulaessig`.
- JMC Formation nutzt denselben Baustein mit anderem Graphen: statt `kleines-finale` eine Phase `platzierungsrunde` mit `wenn: {uebrige: {ab: 2}, turnierform: [Liga]}`; sonst `uebrige` nach Kreuzsumme. Ungerade WR-Zahl, keine WR-Gruppen.
- Solo-Formation (G II): gleicher Ablauf, eigene `teilnehmer` (4–16 Personen), Gleichstandsschritt wie G I, Lift-Regel entfällt.
- Aufstiegsturnier (Endrunde mindestens 4 auch ohne Mehrheit, 15.3.6): eigener Ablauf `formation-aufstieg` mit Parameter `mindestens: 4`.

### 3.3 Mannschaft (Ziffernsumme)

```json
"wertungen": {
 "ziffern": {
  "erfassung": {"art": "ziffern", "werteInHalben": [2, 3, 4, 5, 6], "gleicheErlaubt": true},
  "einheit": "tanz", "jeBegegnung": true,
  "auswertung": "ziffernsumme@1",
  "aggregation": {"ueber": "teilstarter", "art": "summe"},
  "rang": "niedrigerBesser",
  "gleichstand": [{"baustein": "geteilt-mittelwert@1"}]}
},
"ablaeufe": {
 "mannschaftskampf": {
  "phasen": [
   {"id": "vorrunde", "name": "Vorrunde", "typ": "auswahl", "wertung": "ziffern", "bekanntgabe": "geschlossen",
    "startfolge": {"baustein": "gruppen-gelost@1", "einheit": "mannschaft"},
    "auswahl": {"baustein": "entscheidung@1", "durch": "turnierleiter",
                "kommentar": "H 10.3 / H 11.3: keine Bestimmungen; D 4.5.3"},
    "weiter": [{"sonst": true, "ziele": [{"ziel": "entscheidung", "durch": "turnierleiter",
                "optionen": ["zwischenrunde", "endrunde"], "begruendungPflicht": true}]}],
    "ausgeschiedene": {"status": "offen", "kommentar": "Plätze der Ausgeschiedenen nicht geregelt"}},
   {"id": "zwischenrunde", "typ": "auswahl", "wertung": "ziffern", "wiederholbar": true, "hoechstens": 2,
    "…": "wie Vorrunde"},
   {"id": "endrunde", "name": "Endrunde", "typ": "platzierung", "wertung": "ziffern",
    "bekanntgabe": "offenJeTanz", "hoechstensStarter": 6, "plaetze": {"ab": 1}}
  ],
  "stichrunde": [],
  "begegnungen": {"status": "offen", "kommentar": "H 12.1: Bildung der Begegnungen nicht geregelt"}
 }
}
```

- Die Auswertung ist vollständig bestimmt (H 12): Summe aller Ziffern aller Paare, Tänze und WR; kleiner ist besser; gleiche Summe = geteilter Platz; keine Stichrunde.
- Der Ablauf ist es nicht. Deshalb lädt die Datei, der Ablauf ist aber erst startbar, wenn `begegnungen` und `ausgeschiedene` entschieden sind (Entscheidung 9).
- Breitensport (Ziffern 1–3 nur als Richtlinie) kann dasselbe Wertungsschema ohne `aggregation` nutzen.

### 3.4 WDSF ShowDance (AJS, 4 Kriterien, feste Rundentabelle)

```json
"wertungen": {
 "showdance-ajs": {
  "erfassung": {"art": "ajsWerte", "werteJeWr": 4},
  "einheit": "vortrag",
  "auswertung": {"status": "offen",
                 "kommentar": "H.16.1 nennt eine für ShowDance angepasste AJS-Fassung; Inhalt liegt nicht vor. Kandidat ajs-3 mit einer Gruppe – erst nach Klärung von Toleranz und Rundungsfolge"},
  "ajs": {"komponenten": [
           {"kuerzel": "TQ", "gewicht": 1000}, {"kuerzel": "MM", "gewicht": 1000},
           {"kuerzel": "PS", "gewicht": 1000}, {"kuerzel": "CP", "gewicht": 1500}],
          "gruppen": ["alle"], "wertungsrichter": [10, 12],
          "toleranz": {"status": "offen"}, "rundung": {"status": "offen"}},
  "rang": "hoeherBesser"}
},
"ablaeufe": {
 "showdance": {
  "planung": {"baustein": "rundentabelle@1", "parameter": {"tabelle": [
    {"von": 1,  "bis": 7,  "folge": [{"phase": "finale"}]},
    {"von": 8,  "bis": 11, "folge": [{"phase": "halbfinale"}, {"phase": "finale", "starter": 6}]},
    {"von": 12, "bis": 15, "folge": [{"phase": "runde1"}, {"phase": "halbfinale", "starter": 10}, {"phase": "finale", "starter": 6}]},
    {"von": 16, "bis": 0,  "folge": [{"phase": "runde1"}, {"phase": "halbfinale", "starter": 12}, {"phase": "finale", "starter": 6}]}]}},
  "phasen": [
   {"id": "runde1", "name": "1. Runde", "typ": "auswahl", "wertung": "showdance-ajs",
    "startfolge": {"baustein": "folge-gelost-je-runde@1"},
    "auswahl": {"baustein": "rangschnitt@1",
                "parameter": {"zielgroesse": "ausPlanung",
                              "gleichstand": {"status": "offen", "kommentar": "ob E.8.1.2 für Teil H gilt, steht nirgends"}}},
    "weiter": [{"sonst": true, "ziele": [{"ziel": "halbfinale", "feld": "gewaehlte"}],
                "uebrige": {"baustein": "platz-nach-rangschluessel@1", "status": "offen"}}]},
   {"id": "halbfinale", "name": "Halbfinale", "typ": "auswahl", "wertung": "showdance-ajs", "…": "wie runde1, Ziel finale"},
   {"id": "finale", "name": "Finale", "typ": "platzierung", "wertung": "showdance-ajs", "plaetze": {"ab": 1}}
  ],
  "stichrunde": [],
  "pflichtschritte": [{"id": "stellprobe", "vor": "ersteRunde", "fehlen": "disqualifikation"}],
  "pausen": {"nachStellprobeMinuten": 180, "zwischenRundenMinuten": 30}
 }
}
```

- Kürzel TQ/MM/PS und die Gewichte 1000 sind **Zweitquelle** (AJS-Unterlagen im Projekt). Teil H belegt nur „4 Kriterien“ und CP × 1,5.
- `pausen` überschreibt hier `regeln.pausen` (H.17.5/H.17.6).
- Zeigt: Phase vom Typ `auswahl` mit AJS-Wertung; `Rundenart` und Verfahren sind unabhängig.
- `"bis": 0` = unbegrenzt, wie bei den heutigen Tabellen.
- Der Lader müsste `werteJeWr` 4 und eine einzige WR-Gruppe zulassen (heute erzwingt `regelwerkdatei.cpp` 1 bzw. 2 und `gruppenGleichGross`).

## 4. Versionierung

### 4.1 Eine Fassung = eine Datei, unveränderlich nach Auslieferung

- Bleibt: je TSO-/WDSF-Fassung eine Datei, Auswahl über `gueltigAb` (`waehleFassungFuerDatum`), Kennung frei.
- Stichtag: Das gilt ab dem ersten ausgelieferten Stand bzw. dem Stand, der zur Zertifizierung eingereicht wird. Bis dahin werden die Dateien täglich geändert; festgenagelte Prüfsummen vorher würden nur stören.
- Neu: Eine ausgelieferte Datei wird **nie mehr geändert**. Korrektur oder Ergänzung (z. B. Formation kommt in die TSO 2027 hinzu) = neue Datei mit neuem Feld `revision` (`2027`, Revision 2). Alte Revisionen bleiben im Programm.
  - Folge: Zu jeder Prüfsumme, die je in einer Veranstaltung stand, gibt es den Inhalt. Sonderlogik wie `alteWdsf2027` in `speicher.cpp` entfällt.
  - Test: Prüfsummen aller mitgelieferten Dateien fest eingetragen; eine Änderung ohne neue Revision bricht den Build.
  - `kommentar`-Änderungen ändern heute die Prüfsumme. Vorschlag: `kommentar`, `offen`, `nichtUmgesetzt`, `hinweis` aus der kanonischen Form ausnehmen (zweite Summe „Rechengrundlage“), damit Textpflege keine Revision braucht. Entscheidung 5.
- Schema: `kRegelwerkSchema` 2; der Lader liest 1 und 2. Ein alter Build lehnt Schema 2 mit klarer Meldung ab.

### 4.2 Festhalten an der Veranstaltung

- Heute: Kennung + SHA-256 je Verband; Inhalt nur bei eigenen Fassungen.
- Neu: **Inhalt immer einbetten**, auch bei mitgelieferten Fassungen (12–17 KB je Datei).
  - Grund 1: Die Veranstaltung ist auf jedem Rechner und mit jedem späteren Programmstand nachrechenbar.
  - Grund 2: Netzbetrieb. `docs/architektur/mehrplatz.md` sagt nichts dazu, wie die Regeldatei auf die Nebenrechner kommt (per Suche geprüft). Stufe 2a überträgt laut Konzept den vollständigen Stand (`nachJson`, Bereich `veranstaltung`); eine eingebettete Fassung reist dann mit. Im Code nicht nachgeprüft; bei späterer bereichsweiser Übertragung neu zu prüfen.
- Zusätzlich je Runde ein **Schnappschuss**: `phase`, Kennung und Parameter der verwendeten Bausteine, Wertungsschema. Analog zu `AjsRunde::regeln`.
  - Gewertete Runden rechnen immer mit ihrem Schnappschuss, nie mit der aktuellen Datei.
- Je Turnier ein Vermerk, mit welcher Fassung, Revision und Prüfsumme es begonnen wurde (Turnierbericht, ESV-Dialog).

### 4.3 Änderung mitten im Turnier

- Mit „Turnier beginnen“ (`beginneTurnier`) ist der Ablauf des Turniers eingefroren.
- Fassungswechsel an der Veranstaltung wirkt auf nicht begonnene Turniere sofort.
- Für laufende Turniere nur ausdrücklich: Rückfrage, Sicherung davor (gibt es schon als Anlass „vor Fassungswechsel“), Vermerk im Turnierbericht, Pflichtbegründung.
  - Gewertete Runden bleiben, wie sie sind (Schnappschuss).
  - Die Engine prüft, ob der Stand im neuen Ablauf einen Platz hat (Phase mit gleicher `id` vorhanden). Wenn nicht: Wechsel abgelehnt.
- Abgeschlossene Turniere: kein Wechsel; nur „Wieder öffnen“ mit Vermerk.

### 4.4 Alte Veranstaltungsdateien

- Format bis 2 (`kFormatVersion`): Runden ohne `phase`. Beim Laden wird `phase` aus `Rundenart`, Lage (`rundenName`), `istGeneralLook`, `istHoffnungsrunde` abgeleitet; `verfahren` fehlt = Kreuze/Skating, `"ajs"` = AJS. Das ist die heutige Bedeutung, kein Raten.
- Gespeicherte Prüfsumme ohne Inhalt (alte Dateien, mitgelieferte Fassung):
  - Summe = eine bekannte Revision: diese gilt, Inhalt wird beim nächsten Speichern eingebettet.
  - Summe unbekannt: **Rückfrage** statt Statuszeile, bei gewerteten Runden mit Warnung; Entscheidung im Turnierbericht. Seit Schritt 0 gebaut (2026-12-21); seit Schritt 8 steht die Entscheidung als Vermerk „Regelstand“ im Turnierbericht jedes Turniers des Verbands.
- Format 3 (`kFormatVersion` 3), sobald eine Datei Phasen enthält, die ein alter Build falsch lesen würde. Ein alter Build lehnt Format 3 ab (Prüfung gibt es schon).
  - **Stand Schritt 6 (2026-12-21):** gebaut. Format 3 speichert je Runde `phase`, `phasentyp`, `plaetze`, `feldAus` und `schnappschuss` (`kern/schnappschuss.h`: Ablauf, Wertungsschema, je Facette Kennung@Version mit Parametern, `abgeleitet`), nur was gesetzt ist; leer = abgeleitet wie bisher. Format 3 wird unverändert zurückgeschrieben (kein Ergänzen beim Laden, `turnierNachJson` ohne Regelwerk).
  - Altdateien (Format 1/2, `ergaenzePhasenstand`): Die letzte Runde eines Turniers bleibt ganz leer, außer sie ist eine Platzierungsrunde: Sie ist noch offen, ihre Ableitung hängt an Vorgabe und Starterfeld (Sichtung) und an der Folgerunde (Hoffnungsrunde) und würde festgehalten beim Weiterarbeiten anders rechnen (`tst_speicher::altdateiOffeneRundeBleibtAbgeleitet`). Grenze: Nimmt der Ablauf Runden zurück, ist die wieder offene Runde schon festgehalten; das Zurücknehmen müsste ihre Felder leeren (Schritt 5). Für alle übrigen Runden: `phase`/`phasentyp` aus `phaseDerRunde`/`phasentypDerRunde`; `plaetze`/`feldAus` bleiben leer (leer ist die heutige Ableitung; ein gesetztes `ab: 1` würde Altdateien mit zwei Endrunden anders rechnen); Schnappschuss aus dem Regelwerk des Turniers (Ablauf wie `ablaufDesTurniers`, Auswertung aus der Runde, Startfolge/Auswahl/Platzierung aus der Phase, Planung des Ablaufs), nur umgesetzte Bausteine der passenden Facette, gekennzeichnet `abgeleitet`. Ohne Regelwerk oder bei einer Phase, die der Ablauf nicht kennt (`hoffnungsrunde`), nur die Auswertung; ein unlesbarer AJS-Block (z. B. `ajs-4`) ergibt keine Auswertung.
  - Festhalten im laufenden Turnier: Die Engine (Schritt 5) setzt `phase`/`phasentyp`/`plaetze`/`feldAus` neuer Runden und den Schnappschuss (`halteSchnappschussFest` über `schnappschussAusRegelwerk`, `abgeleitet = false`). Rücknahme (`gibPhaseFrei`): Löscht der Ablauf spätere Runden (`legeNaechsteRundeAn`, `legeFolgerundeNachAjsAn`), ändert sich Starterfeld (`rueckeNach`, Meldung entfernt) oder Kreuzvorgabe der Runde (Runden-/Ablaufseite), werden `phase`/`phasentyp`/Schnappschuss der Runde geleert (wieder abgeleitet); beim Wechsel Kreuze/AJS nur der Schnappschuss. Gerechnet wird noch nicht mit dem Schnappschuss (offen, Engine).
  - Belegt durch `tst_vergleichslauf::format3Rundreise` (Bestandsdateien, 24 Zufallsturniere DTV 2026/2027 und WDSF 2027 mit AJS und Freilosen: als Format 2 laden → speichern → laden, Lage und Ergebnis jeder Runde, Gesamtergebnis und alle Ausgaben gleich, zweite Speicherung bytegleich; dazu nach jeder Runde als Altdatei gespeichert, geöffnet und mit den übrigen Runden weitergeführt: gleich) und `tst_speicher` (Rundreise der Felder, Ablehnungen, Sichtung, Hoffnungsrunde, zwei Endrunden, unlesbarer AJS-Block, Format 1).
  - Schließt nebenbei die in ADR-18 offene Lücke „ältere Programme lesen eine AJS-Runde als Kreuzrunde“.

### 4.5 Strenge Prüfung beim Laden

- Datei (Schema 2), jeder Verstoß = Ablehnung mit Feldpfad:
  - unbekannter Baustein oder unbekannte Version; Baustein nicht in `bausteine.erfordert`
  - unbekanntes Feld (in Schema 2 Fehler statt Warnung), doppelter Name von Art, Ablauf, Wertung oder Phase
  - Parameter außerhalb des Bereichs, den der Baustein angibt
  - Graph: jedes `ziel` existiert; jede Phase erreichbar; jeder Weg endet in einer `platzierung` oder einer `entscheidung`; kein Kreis außer über `wiederholbar` mit `hoechstens`
  - `weiter` ohne `sonst`, wenn die Fälle nicht nachweislich vollständig sind
  - Platzbereiche: genau eine Phase je Weg mit `ab: 1`; `anschliessendAn` ohne Kreis
  - Facetten passen: `auswahl` braucht einen Rangschlüssel, `platzierung` ein Platzergebnis; WR-Gruppen `gleichGross` nur mit gerader WR-Zahl; Einheit `vortrag` nicht mit Skating über mehrere Tänze
  - Tabellen lückenlos und ohne Überlappung (wie heute)
- `"status": "offen"` ist kein Ladefehler, sperrt aber den Start des Ablaufs mit Meldung.
- Veranstaltungsdatei:
  - unbekannte `phase`, unbekannter Baustein im Schnappschuss: Runde wird **gesperrt angezeigt**, nicht gerechnet, unverändert zurückgeschrieben (Muster `regelnUnlesbar`). Nie Rückfall auf Kreuze.
  - **Gebaut abweichend (Schritt 6, 2026-12-21):** Ablehnung der ganzen Datei mit Feldpfad, wie bei `runde.verfahren` seit Schritt 0: unbekannter `phasentyp`, `feldAus` mit unbekannter Liste oder ohne frühere Runde, `plaetze` ohne gültigen Wert, Baustein im Schnappschuss unbekannt, nicht umgesetzt oder für eine andere Facette; Format > 3 mit „neuerer Programmstand“. Eine unbekannte `phase`-Kennung ist kein Fehler (freie Kennung aus dem Ablauf).
- Beispielrechnungen in der Datei (`beispiele`: Eingabe → erwartetes Ergebnis je Ablauf):
  - mitgelieferte Dateien: Pflicht, laufen im Test und im Selbsttest.
  - eigene Dateien: laufen beim Einspielen; Abweichung = Ablehnung.
  - Nutzen: Fehlkonfiguration fällt beim Einspielen auf, nicht im Turnier. Dem DTV kann man Datei und Beispiele gemeinsam vorlegen.

### 4.6 Bausteinversionen

- Kennung mit Version (`skating@1`). Eine Änderung, die ein Ergebnis ändern kann, ist immer eine neue Version; die alte bleibt im Programm.
- Fehlerkorrektur in einem Baustein: Entscheidung 6 (alte Runden mit alter Version weiterrechnen und Hinweis zeigen, oder neu rechnen).
- `ajs-3` behält seinen Namen (in gespeicherten Runden vorhanden); die Registry führt ihn als Version 1 seiner Familie.

## 5. Einbettung in den vorhandenen Code

### 5.1 Wohin die Weichen gehen

- Bestand (Zählung 2026-12-20, `grep`): `istAjsRunde`/`istKreuzrunde` 65 Treffer in 16 Dateien; `Rundenart::Endrunde` rund 110 Treffer in mindestens 30 Dateien (einschließlich Tests und Testserver). Die zweite Gruppe ist der größere Posten.
- Jede Stelle stellt eine von fünf Fragen. Zuordnung nach Datei; je Stelle in Schritt 1/2 zu bestätigen:

| Frage | künftig | vor allem in |
|---|---|---|
| Was wird erfasst? | `Erfassungsschema` der Runde | `ajsdialog.cpp`, `ablaufseite.cpp`, `runden.cpp`, `digidienst.cpp`, `listen.cpp` (Zettel) |
| Ist die Runde vollständig, wie wird gewertet? | `Auswertungsbaustein::unvollstaendig/werte` | `auswertung.cpp`, `ajs.cpp`, `stichrunde.cpp`, `webserver.cpp` |
| Wer kommt weiter, welche Runde folgt? | Engine `naechsterSchritt` | `ablaufrunden.cpp`, `ablaufqualifikation.cpp`, `ablaufhindernis.cpp`, `rundenablauf.cpp`, `ablaufseite.cpp` |
| Welche Plätze, wer ist ausgeschieden? | Engine `gesamtergebnis` | `rundenablauf.cpp`, `gesamtergebnis.cpp`, `esv/ergebnis.cpp`, `htmlexport.cpp` |
| Wie heißt es, welche Spalten? | `Rundenergebnis::aufschluesselung`, `bezeichnungen`, Phasenname | `listen.cpp`, `moderationslisten.cpp`, `htmlexport.cpp`, `leitungsdaten.cpp`, `monitorfolge.cpp` |

- `istAjsRunde`, `istKreuzrunde` bleiben während der Migration als dünne Hüllen über dem Erfassungsschema und entfallen am Ende.
- Statische Prüfung im Test: außerhalb von `kern/verfahren*` und `kern/engine*` kein Vergleich mit `Wertungsverfahren::` oder `Rundenart::Endrunde` mehr (Zähler darf nur sinken).
- Stand nach Schritt 2 (2026-12-21, Zähler 90 → 14, im Kern 26 → 7):
  - Was wird erfasst: `erfassungsart(r)`, Kennung im Geräteprotokoll `erfassungsartKennung` (`"kreuze"`/`"plaetze"`/`"ajs"`). Nur dort, wo AJS schon vorher behandelt ist oder die Hülle `istKreuzrunde` genau gleich war; sonst Phase (unten), damit AJS-Runden sich wie bisher verhalten.
  - Ist die Runde vollständig, wie wird gewertet: `werteRunde` (öffentliches Ergebnis des Webservers, Stand der Runden im Tablet, Abschlusslage, HTML-Endrundentabelle, Siegerehrung AJS). Wo Tanzplätze, Summe und Regel gebraucht werden, bleibt `werteEndrundeImTurnier` (Darstellung, Schritt 8). `werteStichrunde` rechnet seit Schritt 1 über `skating@1`.
  - Welche Plätze, wer ist ausgeschieden, letzte Runde: `istPlatzierungsrunde`, `istAuswahlrunde`, `indexDerPlatzierungsrunde`, `platzierungsrunde`, `platzierungErreicht`, `platzierungAusgewertet` in `kern/verfahren.h`; heute aus `Rundenart::Endrunde`, mit den Phasen (Schritt 3/5) eine Stelle.
  - Seit Schritt 5 (Zähler 14 → 7, im Kern 7 → 1): Zielart neuer Runden in `ablaufrunden.cpp`/`ajs.cpp` und geplante Runden der Rundenseite fragen den Phasentyp (`phasentypDerArt`, Zielphase der Engine).
  - Offen (Wert vom Typ `Rundenart` statt Runde, oder andere Frage): ESV-Zuordnung `zuordnung.cpp` (5.3, Phasentyp aus der Regeldatei), Namen je Rundenart (`rundenName(Rundenart)`, `nameFuer`, Kürzel in `stammdaten.cpp`, Schritt 8), Verfahrenswahl der Ablaufseite (5.3), Speichern des AJS-Blocks (`speicher.cpp`, Schritt 6), Schnittregel „Gleichstand am Teiler der Runde davor“ (über `istAuswahlrunde`, bleibt in `einzel-tso-schnitt@1`).
  - Erfassungsfragen, die vorerst über die Phase beantwortet werden, damit AJS-Runden sich nicht ändern (Schritt 3/8 je Erfassungsart lösen, nicht nur über die Phase): Kreuz- oder Platzzettel und Spalten der Wertungstabelle gesamt (`listen.cpp`, `unterlagen.cpp`), Vorschau Zahl oder × (`digiseite.cpp`), Platzfeld und Lift-Zweig (`ablaufseite.cpp`), Endrunden- oder Kreuzansicht (`runden.cpp`), `DigiDienst::istEndrunde`/`kreuzvorgabe` und Art der Freigabe (`digidienst.cpp`).
  - Gefunden, nicht geändert: Der HTML-Zwischenstand nimmt bei AJS-Auswahlrunden die Gesamtpunkte auch für Paare mit Rückzug/DQ (`letzter`), das Gesamtergebnis setzt sie auf 0.

### 5.2 Migrationspfad

- Regel für jeden Schritt: alter und neuer Weg laufen nebeneinander, ein **Vergleichslauf** belegt Gleichheit, erst dann wird der alte Weg entfernt.
- Vergleichslauf (einmal bauen, in jedem Schritt nutzen):
  - Rundenfolge und Schnitt für 1–200 Paare, beide DTV-Fassungen, WDSF 2025–2027 (wie der Lauf vom 2026-12-19)
  - alle Veranstaltungen unter `tests/daten`
  - Zufallsturniere mit festem Startwert: Kreuz- und Platzmatrizen, 3–11 WR, 2–48 Paare, Ausfälle, Lifts, DQ, Sternchen, AJS; verglichen werden `Gesamtergebnis`, `Kreuzauswertung`, `Endrundenauswertung`, `AjsAuswertung` feldweise
  - Ausgaben: Ergebnisliste, Wertungstabelle, HTML, ESV-JSON bytegleich für die Bestandsdateien

| Schritt | Inhalt | Vergleich |
|---|---|---|
| 0 | Sicherungsnetz: Inhalt mitgelieferter Fassungen einbetten, Rückfrage bei unbekannter Summe, Revisionen, Prüfsummen festnageln, unbekanntes `runde.verfahren` sperren statt Kreuze, Lader-Warnungen sichtbar, Vergleichslauf-Werkzeug | Bestandsdateien laden und speichern ohne Ergebnisänderung |
| 1 | `kern/verfahren.h` mit Registry; `kreuzsumme@1`, `skating@1`, `majoritaet@1`, `ajs-3` als Hüllen; Kern-Weichen (`ablauf.cpp`, `auswertung.cpp`, `rundenablauf.cpp`, `ajs.cpp`) fragen das Verfahren | voller Vergleichslauf |
| 2 | Weichen außerhalb des Kerns (app, druck, html, server, esv) und die `Rundenart::Endrunde`-Abfragen auf die fünf Fragen umstellen; `webserver.cpp` und `werteStichrunde` über den gemeinsamen Weg | Ausgaben bytegleich |
| 3 | `Rundenteilnahme` mit `rangschluessel`/`richtung`; Gesamtergebnis entlang von Phasen mit Platzbereich; `Runde::phase`, `feldAus` | `Gesamtergebnis` feldgleich; ausdrücklich mit Sternchenpaaren, WDSF-Freilosen, Nachrückern, Hoffnungsrunde. **Gebaut 2026-12-21** (Stand in 2.7, Test `tst_phasen`) |
| 4 | Lader Schema 2, Datenstrukturen, Graphprüfung, Beispielrechnungen; Schema 1 → impliziter Ablauf `einzel` | Schema-1-Dateien: gleiche Prüfsumme, gleiche `Regelwerk`-Werte  **Gebaut 2026-12-21** (Test `tst_regelwerkschema2`; Testdateien 3.1–3.4 unter `tests/daten/regelwerke/schema2/`; Abweichungen: Formation, Mannschaft, ShowDance tragen dort `"status": "offen"` an der Art, Regeln je Art werden noch abgelehnt, Beispielrechnungen werden erst mit Schritt 5 ausgeführt) |
| 5 | Engine; `legeErsteRundeAn`, `legeNaechsteRundeAn`, `weiterHindernis`, `zielFuerSchnitt` rufen sie; Einzel über gekapselte Bausteine | Rundenfolge 1–200, geführter Ablauf der Testturniere  **Gebaut 2026-12-21** (`kern/engine.*`; Planung `einzel-tso-runden@1`/`wdsf-open-runden@1`, Auswahl `einzel-tso-schnitt@1`/`entscheidung@1` gekapselt; `legeFolgerundeNachAjsAn` ebenfalls; Vergleichslauf bytegleich, Referenzen nicht neu erzeugt; Test `tst_engine`. Abweichungen/Grenzen: parallele Zielphasen, Planungsfolgen, Pflichtschritte, eigene Pausen/Platzziffern, `mindestStarter`, Kreuzvorgabe außer `tabelle` und Wertungen außer Kreuze/`kreuzsumme@1` bzw. Plätze/`skating@1` sperren den geführten Ablauf (`nichtAusfuehrbar`); `hoechstens: ausRegeln` prüft weiter die Rundentabelle, nicht die Engine; Beispiel in `einzel-dtv.json` korrigiert, weil seine Kreuze keinen Schnitt 6 erlaubten) |
| 6 | Veranstaltungsdatei Format 3: Phase, Schnappschuss je Runde, Ableitung für Altdateien | Altdateien laden → speichern → laden: gleiche Ergebnisse. **Gebaut 2026-12-21** (Stand in 4.4, Test `tst_vergleichslauf::format3Rundreise`) |
| 7 | Doku: ADR, arc42, `regelwerk-format.md` Schema 2, Anleitung „neue Wettbewerbsart“ | – **Gebaut 2026-12-21** (ADR-21, arc42 5.2, `docs/regelwerk-format.md` Schema 2 mit Bezeichnungen und Entscheidungen, `docs/neue-wettbewerbsart.md`, Abschnitt 10 hier) |
| 8 | Querschnitt: Bezeichnungen aus der Art, Entscheidungsdialog, Bausteine im Bericht, Bausteinvergleich im Netz | Ausgaben für Einzel bytegleich. **Gebaut 2026-12-21** (Vergleichslauf ohne neue Referenz grün; Bezeichnungen `starterbezeichnung`/`mitStarterbezeichnung` in Druck, HTML, App; Entscheidungsdialog `app/entscheidungsdialog.*` mit Vermerk „Entscheidung“; Abschnitt „Regelgrundlage“ und Vermerk „Regelstand“ im Turnierbericht; Bausteinliste im Kopf des Netzstands ohne Protokollanhebung; Kleinfunde AJS/DQ, Fassungsrückfrage je Verband, Rücknahme, leerer Artname. Abweichungen: Abschnitt „Regelgrundlage“ ist im Vergleichslauf ausgeklammert statt Referenz neu – Entscheidung beim Auftraggeber, A10.14; Bezeichnungen ohne Genus, nicht in Veranstaltungslisten, Urkunden, Check-in, Digi-Seiten) |

- Nach Schritt 6 gibt es noch keine neue Art, aber alles ist vorbereitet. Danach je Art ein eigener Auftrag (Abschnitt 7.2).
- Starter mit Mitgliederliste (`Starter::mitglieder`, `teilStarterIds`) ist eine eigene Baustelle neben der Engine. Voraussetzung für Formation, Gruppe, Mannschaft; nicht für JMC Solo/Duo, Equality, ShowDance.

### 5.3 Auswirkungen

- Oberfläche:
  - Erfassungsmasken je **Erfassungsart**, nicht je Wettbewerbsart: Kreuzraster und Platzraster (vorhanden), AJS-Dialog (vorhanden, auf n Werte je WR erweitern), Ziffernraster (neu), Punkte je Wertungsgebiet (neu, nur falls Entscheidung 8 so fällt).
  - Schrittleiste des geführten Ablaufs (`Ablaufschritt`) bleibt; Namen der Runden kommen aus der Phase.
  - Texte „Paar/Paare“ aus `bezeichnungen` der Art (rund 59 Stellen im Druck, 25 in HTML laut Analyse).
  - Verfahrenswahl je Runde (`ablaufseite.cpp`): nur noch, was der Ablauf zulässt.
  - Entscheidungen der Turnierleitung als einheitlicher Dialog mit Optionen und Pflichtbegründung.
- Druck (immer über Vorschau, unverändert):
  - WR-Zettel und Wertungstabelle je Erfassungsart; Ergebnisliste aus `Rundenergebnis::aufschluesselung`.
  - `enum class Liste` nur hinten ergänzen (gespeicherte Druckauswahl).
  - Turnierbericht nennt Fassung, Revision, Ablauf und je Runde die Bausteine.
- HTML/Monitor: Spalten aus der Aufschlüsselung; Bekanntgabe (`geschlossen`/`offen`/`offenJeTanz`) aus dem Wertungsschema steuert, was wann sichtbar ist.
- Digitale Wertung:
  - `"art"` im Geräteprotokoll = Erfassungsart; `kDigiSchnittstelle` 2. Ein Gerät mit altem Stand lehnt ab statt falsch darzustellen.
  - Neue Seite je neuer Erfassungsart; Kreuze und Plätze mit „Tanz = Vortrag“ gehen mit der vorhandenen Seite.
  - Schnappschuss der Runde gehört in `DigiFreigabe`. **Stand Schritt 6:** als Abdruck `DigiFreigabe::bausteinAbdruck` (nur am Rechner; ändert sich der Schnappschuss, passt die Freigabe nicht mehr; leer = nicht geprüft). Geräteseiten und `kDigiSchnittstelle` unverändert; `kDigiSchnittstelle` 2 kommt erst mit einer neuen Erfassungsart.
- ESV:
  - `esv.wettbewerbsart` und `esv.wertungstyp` je Phasentyp aus der Regeldatei statt fester Liste in `src/esv/zuordnung.cpp`.
  - Stichrunden PSR/RSR für Formation/Gruppen; Personenliste aus `mitglieder`.
  - Level 2 ist laut Doku nicht final; Teamname fehlt im Ergebnis-Schema. Bleibt Risiko außerhalb der Engine.
- Netzbetrieb:
  - Regelfassung reist eingebettet mit der Veranstaltung (4.2; zu prüfen, siehe dort).
  - Beim Koppeln vergleichen Haupt- und Nebenrechner die Liste der Bausteine. Fehlt einem Nebenrechner ein Baustein der Veranstaltung: Kopplung abgelehnt mit Meldung „Programmstand zu alt“. Ob das eine neue `kProtokollVersion` braucht, ist im Schritt zu klären.
  - **Stand Schritt 6 (2026-12-21):** `kProtokollVersion` 3. Grund: Ein Arbeitsplatz liest jeden Turnierteil im eigenen `kFormatVersion` (`turnierAus` in `app/netzbetrieb.cpp`); ein Stand mit Format 2 überginge Phase und Schnappschuss und schickte das Turnier ohne sie zurück. Den vollen Stand (Kopf mit `"format": 3`) lehnt er zwar ab, aber nur mit einer Protokollzeile. Mit Version 3 sehen sich alte und neue Stände nicht (Ankündigung mit anderer Version wird verworfen); von Hand verbunden lehnt der Handschlag mit „andere Protokollversion“ ab (`src/netz/verbindung.cpp`).
  - Bausteinvergleich: nicht im Handschlag (`src/netz` kennt bewusst keinen Kern), sondern beim Zusammensetzen des empfangenen Stands: Lehnt `ausJson` ihn streng ab (Format, Phasentyp, Baustein im Schnappschuss), meldet der Arbeitsplatz „Programmstand zu alt“ mit Grund und beendet die Kopplung, beim vollen Stand wie bei einem einzelnen Turnierteil nach der Kopplung (dann bleibt der bisherige Stand; `tst_netzbetrieb::programmstandZuAlt`, `programmstandZuAltNachKopplung`). Am Hauptrechner wird eine unlesbare Änderung eines Arbeitsplatzes wie bisher nur protokolliert. Offen: Vergleich der Bausteinliste schon im Handschlag (auch für Bausteine, die nur in der eingebetteten Regelfassung stehen; deren Einbettung lehnt ein älterer Stand ab, rechnet dann aber nach der installierten Fassung gleicher Kennung, falls vorhanden).
  - Gerechnet wird nur auf dem Hauptrechner oder mit identischem Schnappschuss; nie mit einer lokal installierten, abweichenden Datei.

## 6. Risiken

- R1 Überverallgemeinerung: Der Graph wird mächtiger als die fünf bekannten Abläufe brauchen. Gegenmittel: nur die Bedingungen aus 2.4; jede Erweiterung braucht eine Quelle in TSO/WDSF.
- R2 Einzel rechnet nach dem Umbau anders. Gegenmittel: Kapselung (2.6), Vergleichslauf je Schritt, keine Zerlegung.
- R3 Fehlkonfiguration eigener Fassungen (Landesregeln) mit Ablaufänderung. Gegenmittel: strenge Prüfung, Beispielrechnungen, Kennzeichnung „nach angepasstem Regelwerk“, ESV-Warnung (gibt es). Offene Frage 22 an den DTV bleibt.
- R4 Fachliche Lücken: Formation 19.3, Rundung ⅔, Mannschaft Begegnungen/Auswahl, ShowDance-AJS. Die Engine ist fertig, die Art trotzdem nicht startbar. Gegenmittel: `status: offen` sperrt; Klärung beim DTV/WDSF früh anstoßen.
- R5 Migration der rund 175 Weichen dauert länger; Zwischenstand mit zwei Wegen. Gegenmittel: sinkender Zähler im Test, Schritte 1 und 2 getrennt abnehmbar.
- R6 Parallele Sitzungen ändern `ablauf.cpp`, `auswertung.cpp`, `ablaufseite.cpp`. Gegenmittel: Schritt 1 additiv (neue Dateien), Umstellung dateiweise in kurzen Abständen.
- R7 Alte Programmstände im Netz oder beim Dateiaustausch lesen neue Dateien. Gegenmittel: Schema 2, Format 3, Digi-Schnittstelle 2, Bausteinvergleich beim Koppeln.
- R8 Einbettung vergrößert Dateien und Sicherungen um einige zehn KB. Unkritisch.
- R9 Zertifizierung: Der DTV könnte die Engine als neues Prüfobjekt sehen. Gegenmittel: Bausteine mit Fundstellen, Beispielrechnungen, Vergleichslauf als Nachweis; früh nachfragen (Entscheidung 11).
- R10 Starter-Modell und ESV Level 2 sind nicht Teil der Engine, halten aber Formation und Mannschaft auf.

## 7. Aufwand (grob)

### 7.1 Engine (Schritte 0–8)

Entwicklung: 26 – 43 Personentage (zzgl. QA/Abnahme)

| Schritt | PT |
|---|---|
| 0 Sicherungsnetz, Revisionen, Vergleichslauf-Werkzeug | 2,5 – 4 |
| 1 Verfahrensschnittstelle, Kern-Weichen | 3 – 5 |
| 2 Weichen außerhalb des Kerns, `Rundenart`-Abfragen | 4 – 7 |
| 3 Rangschlüssel, Gesamtergebnis entlang Phasen | 2 – 3,5 |
| 4 Lader Schema 2, Graphprüfung, Beispielrechnungen | 4 – 6 |
| 5 Engine, Anbindung des geführten Ablaufs | 4 – 7 |
| 6 Veranstaltungsdatei Format 3, Altdateien | 2 – 3 |
| 7 Doku (ADR, arc42, Formatbeschreibung) | 1 – 1,5 |
| 8 Querschnitt aus 5.3: `bezeichnungen` statt fester „Paar“-Texte (rund 84 Stellen), einheitlicher Entscheidungsdialog, Bausteine im Turnierbericht, Bausteinvergleich beim Koppeln | 3,5 – 6 |
| Summe | 26 – 43 |

- Nicht enthalten: Digi-Schnittstelle 2 und neue Erfassungsseiten (7.2, erst mit der ersten neuen Erfassungsart nötig).

- Jede Position enthält Tests, Übersetzungen (deutsch/englisch), Code Review und Changelog.
- Unsicherheit: Sie sitzt in Schritt 2 und 5. Die rund 110 `Rundenart::Endrunde`-Stellen sind nicht einzeln gesichtet, und `ablaufseite.cpp` wird parallel geändert.

Risiken, die die Schätzung nach oben treiben:
- +2 PT: mehr als ein Viertel der `Rundenart`-Stellen braucht fachliche Klärung statt mechanischer Umstellung.
- +1,5 PT: Netzbetrieb braucht für den Bausteinvergleich eine neue Protokollversion.
- +1 PT: getrennte Prüfsumme „Rechengrundlage“ (Entscheidung 5) wird gewünscht.
- offen: Der DTV verlangt für die Zertifizierung eine eigene Nachweisform.

### 7.2 Je Wettbewerbsart danach (Größenordnung, eigene Aufträge)

| Art | PT | Voraussetzung |
|---|---|---|
| Starter mit Mitgliedern, Aufstellung, Masken | 5 – 8 | – |
| JMC Solo/Duo (Startfolge auf-/absteigend, Teiler) | 3 – 5 | Rundung/Teilerwahl geklärt |
| Formation DTV + Solo-Formation (Mehrheit, Großes/Kleines Finale, WR-Gruppen) | 8 – 13 | Starter-Modell, G I 19.3, Entscheidung 8 |
| JMC Small Group/Formation | 3 – 5 | Formation DTV |
| Mannschaft, Breitensport (Ziffernsumme) | 6 – 10 | Starter-Modell, Entscheidung 9 |
| WDSF ShowDance | 5 – 8 | AJS-Fassung für ShowDance liegt vor |
| Digitale Wertung je neuer Erfassungsart | 3 – 5 | – |

- Unsicherheit: Sie hängt an den offenen Regelfragen der Analysen, nicht an der Engine.

## 8. Entscheidungen für den Auftraggeber

1. **Wie weit soll die Konfiguration reichen?** Stufe B (Ablauf als Daten, Rechnen als geprüfte Bausteine) oder Stufe C (freie Ausdruckssprache)?
   - Empfehlung: B. Folge: Eine TSO-Änderung mit neuer Rechenart braucht ein Programm-Update; Ablauf, Zahlen, Rundenfolge und Wahl der Regeln nicht.
2. **Soll Einzel gekapselt bleiben** (heutige Funktionen als ein Baustein) oder in allgemeine Bausteine zerlegt werden?
   - Empfehlung: gekapselt. Gleiches Ergebnis ist so belegbar; Zerlegung bringt keinen Nutzen für Einzel.
3. **Mitgelieferte Fassungen immer in die Veranstaltung einbetten?**
   - Empfehlung: ja. Nachrechenbar auf jedem Rechner; im Netz reist die Fassung voraussichtlich mit dem Stand mit (zu prüfen).
4. **Ausgelieferte Regeldateien unveränderlich, Korrekturen als neue Revision, alte Revisionen bleiben im Programm?**
   - Empfehlung: ja. Sonst wird jede Ergänzung (Formation in der TSO 2027) zur stillen Änderung laufender Veranstaltungen.
5. **Sollen Kommentar- und Hinweistexte die Prüfsumme nicht mehr ändern** (zweite Summe nur über die Rechengrundlage)?
   - Empfehlung: ja, wenn Entscheidung 4 angenommen wird; sonst entstehen Revisionen nur wegen Textpflege.
6. **Fehler in einem Rechenbaustein nach Auslieferung:** Rechnen alte Veranstaltungen mit der alten Version weiter (mit Hinweis und Angebot „neu rechnen“), oder immer mit der korrigierten?
   - Empfehlung: alte Version bleibt, Hinweis beim Öffnen, Neurechnen nur ausdrücklich mit Vermerk im Bericht.
7. **Regelwechsel im laufenden Turnier:** ganz sperren, oder mit Rückfrage, Sicherung, Begründung und Vermerk erlauben?
   - Empfehlung: erlauben, aber nur ausdrücklich; gewertete Runden bleiben unangetastet.
8. **Formation: Punkte 1–10 je Wertungsgebiet erfassen und Kreuze/Plätze ableiten, oder nur Kreuze/Plätze erfassen?**
   - Empfehlung: zuerst nur Kreuze/Plätze (deckt den Zettel nach D 12.4, weniger offene Fragen); Punkte später als zweite Erfassungsart.
9. **Mannschaft: Wer legt Begegnungen, Auswahl und Plätze der Ausgeschiedenen fest, solange die TSO schweigt?**
   - Empfehlung: Entscheidung der Turnierleitung mit Vermerk; keine erfundene Regel. Beim DTV nachfragen, ob es Durchführungsbestimmungen gibt.
10. **Dürfen eigene Fassungen (Landesregeln) auch Abläufe ändern, oder nur Zahlen wie bisher?**
    - Empfehlung: Abläufe ja, aber nur mit Beispielrechnungen in der Datei und weiter mit Kennzeichnung „nach angepasstem Regelwerk“; kein Editor im Programm.
11. **Zertifizierung: Soll der DTV jetzt gefragt werden**, ob er Bausteine + Regeldatei + Beispielrechnungen als Prüfgegenstand annimmt und ob je Wettbewerbsart getrennt zertifiziert wird?
    - Empfehlung: ja, vor Schritt 4, weil die Antwort die Nachweisform bestimmt.
12. **Reihenfolge nach der Engine:** zuerst JMC Solo/Duo (wenig Neues), dann Formation, Mannschaft, ShowDance wie in der README der Analysen?
    - Empfehlung: ja; Starter-Modell parallel zu den Schritten 3–6 beginnen.
13. **Offene Regelfragen an Verbände** (Formation G I 19.3 „untere WR“, Rundung der ⅔-Kreuzvorgabe, ShowDance-AJS): Wer fragt an, bis wann?
    - Empfehlung: jetzt anstoßen; die Engine sperrt diese Abläufe bis zur Antwort, rät aber nicht.

## 9. Getroffene Entscheidungen (2026-12-20)

Auftrag des Auftraggebers: offene Fragen selbst beantworten, Korrektur im Nachgang. Daher vorläufig entschieden:
- 1: Stufe B (Ablauf als Daten, Rechnen als geprüfte Bausteine).
- 2: Einzel bleibt gekapselt.
- 3: Mitgelieferte Fassungen werden immer eingebettet.
- 4: Ausgelieferte Regeldateien unveränderlich ab erstem Release; Korrekturen als neue Revision.
- 5: Ja, zweite Prüfsumme nur über die Rechengrundlage (Kommentare/Hinweise ändern sie nicht).
- 6: Alte Bausteinversion rechnet weiter; Hinweis beim Öffnen; Neurechnen nur ausdrücklich mit Vermerk.
- 7: Regelwechsel im laufenden Turnier nur ausdrücklich mit Rückfrage, Sicherung, Begründung, Vermerk; gewertete Runden bleiben.
- 8: Formation zuerst nur Kreuze/Plätze erfassen.
- 9: Mannschaft: Entscheidung der Turnierleitung mit Vermerk, keine erfundene Regel.
- 10: Eigene Fassungen dürfen Abläufe ändern, nur mit Beispielrechnungen und Kennzeichnung.
- 11, 13: Anfragen an DTV/WDSF kann nur der Auftraggeber stellen; offen, Abläufe mit `status: offen` bleiben gesperrt.
- 12: Reihenfolge wie empfohlen.

## 10. Annahmen zur Bestätigung (Stand 2026-12-21)

Diese Punkte hat die Umsetzung (Schritte 0–8) selbst entschieden, weil Regeltext oder Auftrag sie nicht eindeutig festlegen. Sie sind gebaut und getestet; der Auftraggeber bestätigt oder korrigiert sie. Die Nummer (A10.n) dient als Bezug in Code-Kommentaren und Rückmeldungen.

### Regeldatei und Ablauf

- A10.1 Leerer Wettbewerbsart-Name am Turnier: genau eine Art in der Datei → diese; sonst die Art „Einzel“, falls vorhanden; sonst Sperre mit Grund (`ablaufDesTurniers`, `kArtOhneAngabe`). Früher: erste Art der Datei.
- A10.2 Schema 1 bekommt immer den impliziten Ablauf `einzel`; Einzel bleibt gekapselt (Entscheidung 2).
- A10.3 Eine Regeldatei mit ungültigem Ablauf wird ganz abgelehnt (Feldpfad), nicht geladen und gesperrt. Gesperrt (lädt, startet nicht) wird nur, was ausdrücklich `"status": "offen"` trägt oder was die Engine noch nicht ausführen kann.
- A10.4 Die Entwurfsbeispiele Formation, Mannschaft, ShowDance tragen `"status": "offen"` an der ganzen Art (Entwurf markierte nur einzelne Werte), weil sie noch nicht gebaute Bausteine nutzen.
- A10.5 Regeln je Wettbewerbsart (`wettbewerbsarten[].regeln`) gibt es seit 2026-12-27 für die Blöcke `runden`, `pausen`, `sternchen`, `fundstellen`, `equality`, `doppelstart`, `kombiniert`; jeder andere Block wird abgelehnt. `regelnDesTurniers` liefert das Regelwerk der Art.
- A10.6 Ein Ziel `entscheidung` ohne `optionen` ist die bisherige Schnittentscheidung der Turnierleitung (Zahl der Weiterkommenden); der Entscheidungsdialog erscheint nur bei Entscheidungen mit Optionen und nie in Einzel.
- A10.7 Eine Entscheidung mit Optionen ist auch dann Pflicht, wenn die Turnierleitung im Programm schon eine Rundenart gewählt hat: der gewöhnliche Weg (`legeNaechsteRundeAn`, nach AJS-Runden `legeFolgerundeNachAjsAn`) lehnt ab, es gibt keine stille Wahl; Ablaufseite, Rundenseite und AJS-Dialog fragen über den Entscheidungsdialog. Ohne `begruendungPflicht` ist die Begründung freiwillig, der Vermerk entsteht trotzdem.
- A10.8 Rücknahme (spätere Runden wegfallen) behält in Schema 2 eine vom Ablauf gesetzte Phase und den festgehaltenen Schnappschuss; in Einzel/Schema 1 und bei abgeleitetem Schnappschuss wird wie bisher freigegeben.
- A10.9 Beispielrechnungen mit `entscheidung` wählen die Option wie im Dialog, Begründung „Beispielrechnung“.

### Auswertung und Ergebnis

- A10.10 Ein AJS-Block einer Runde ohne `verfahren` gilt als `ajs-3` (Altdateien vor der Kennung; `auswertungskennung`).
- A10.11 Öffentliches Ergebnis des Webservers rechnet über den Baustein wie Druck, HTML und ESV: Lifts und Ausfälle zählen (früher galt eine Endrunde mit Lift als unvollständig); eine Endrunde ohne zugeteiltes Wertungsgericht gilt nicht als vollständig. Unveröffentlicht wie bisher: AJS-Endrunde und Endrunde mit Disqualifikation.
- A10.12 AJS-Auswahlrunde mit Rückzug vor der Runde oder Disqualifikation: Das Paar steht hinten (wie im Gesamtergebnis), auch im HTML-Zwischenstand und in der Liste der Ausgeschiedenen, nicht nach seinen Punkten.
- A10.13 Ein disqualifiziertes Paar rückt nie nach (Nachrückvorschlag).

### Veranstaltungsdatei, Bericht, Netz

- A10.14 Abschnitt „Regelgrundlage“ im Turnierbericht gehört seit 2026-12-21 zur Byte-Referenz des Vergleichslaufs (Entscheidung des Auftraggebers). Beim Neuerzeugen belegt: reine Einfügung (je Ausgabedatei zwei Blöcke „Regelgrundlage“/„Rules basis“, keine gelöschte oder geänderte Zeile); die Ausklammerung in `tst_vergleichslauf` ist entfernt.
- A10.15 Der Abschnitt „Regelgrundlage“ weist nicht aus, ob ein Schnappschuss abgeleitet (Altdatei) oder festgehalten ist; ein leerer Schnappschuss wird aus dem Regelwerk abgeleitet angezeigt. Sonst sähe derselbe Stand je nach Herkunft verschieden aus.
- A10.16 Die Rückfrage zum gespeicherten Regelstand beim Öffnen wird nur in noch nicht abgeschlossenen Turnieren des betroffenen Verbands vermerkt (Vermerkart „Regelstand“), auch in Turnieren, die noch nicht begonnen haben; die Datei gilt dann als geändert. Abgeschlossene Turniere (Turnierende gesetzt bzw. vollständig gewertet laut `turnierstand`, oder ESV-Ergebnisdatei erstellt/hochgeladen, `ablauf.esvErstellt`) bleiben unverändert (Entscheidung des Auftraggebers 2026-12-21; Selbsttest).
- A10.17 Die letzte, noch offene Runde einer Altdatei (keine Platzierungsrunde) bleibt beim Laden ganz abgeleitet (ohne Phase und Schnappschuss).
- A10.18 Ungültige Phasen-/Schnappschussangaben in der Veranstaltungsdatei lehnen die ganze Datei ab (Feldpfad) statt die Runde gesperrt anzuzeigen (Abweichung von 4.5).
- A10.19 Protokollversion 3 im Mehrplatzbetrieb (noch nicht ausgeliefert). Der Bausteinvergleich beim Koppeln kam ohne weitere Anhebung: Liste `bausteine` im Kopf des vollständigen Stands; ein Programmstand mit Protokoll 3 ohne diese Prüfung übergeht das Feld (dann greift nur die strenge Prüfung des Turnierteils).
- A10.20 Fassungsrückfrage bei Datumswechsel nur je Verband mit Turnieren; ohne Turniere des Verbands still dem Datum folgen, außer ein gespeicherter Stand fiele weg.

### Bezeichnungen

- A10.21 Bezeichnungen werden wortweise ersetzt („Paar/Paares“, „Paare/Paaren“, englisch „couple(s)“), ohne Genus und Artikel anzupassen. Fehlen die englischen Felder, erscheint im englischen Druck das deutsche Wort. Sätze mit Artikel oder Genus („das Paar“, „kein Paar“, „des Paares“, „zum nächsten Paar“) erhalten nur bei abweichender Bezeichnung eine neutrale Fassung (Mehrzahl oder „Startnummer“); bei „Paar/Paare“ bleibt jeder Text bytegleich (Vergleichslauf). Komposita („Paarname“, „Sternchenpaare“) und Bindestrichwörter („Paar-Dialog“) werden nicht angepasst.
- A10.22 Ersetzt (Stand Schritt 8, Teil A1): Listen eines Turniers oder einer Runde über `erzeuge` und über ihre direkten Einstiege (Turnierbericht samt Vorspann, Startliste mit Ergebnis, Wertungstabelle gesamt, Qualifikationsübersicht, Deckblatt, Siegerehrungs- und Vorstellungsliste, Urkunden; Startnummern setzen den Rahmen, ihre feste Ausgabe enthält kein „Paar“), HTML-Seiten eines Turniers, turnierbezogene Texte der App (Ablauf, Runden, Endrunde, Ergebnis, Druckdialog, Startnummern-/Urkundendialog, Videobilder) und der Check-in (Fenster: Spaltenkopf, Stand, Reiter), wenn alle Turniere des gewählten Bereichs (Turnier, Tag oder alle Tage) dieselbe Bezeichnung tragen; Meldungen und Protokolltexte der digitalen Wertung; die Verwaltungsseite der Digis nennt sie je Runde („8 Formationen“), das Feld `starter` kommt nur bei abweichender Bezeichnung (Einzel-Nutzlast unverändert). Bewusst nicht ersetzt: Veranstaltungslisten über mehrere Turniere und die Check-in-Liste mit Codes (je Tag, kein Turnier im Kontext), der Paar-Dialog, die Einstellung „entschuldigter Paare“ und die Meldung zu unbekannten Codes im Check-in sowie Stammdaten/Startgeld (je Starter über mehrere Turniere; „Paar“ bezeichnet dort die Starterart mit zwei Personen, ebenso „je Paar“ bei Urkunden), der Spaltenkopf „Paare“ der Digi-Verwaltung (mehrere Turniere), Layout-Literale des Nutzers, Vermerke im Turnierprotokoll (gespeicherte werden nicht umgeschrieben; auch neu erzeugte Vermerke der App wie Kreuzvorgabe und Qualifikation nennen weiter „Paare“), Hilfe ohne Turnier (Hauptfenster), der AJS-Dialog (nicht umgestellt), Videofenster-Beschriftung und Videobild-Auswahl, Export-Hinweise zu DTV-IDs sowie Sätze mit Genus in bereits ersetzten Drucklisten, die noch keine neutrale Fassung haben („das Paar“, „des Paares“, „kein Paar“ in listen.cpp).

### Abweichungen aus den Schritten 4–6 (Tabelle 5.2)

- A10.23 Schritt 5: parallele Zielphasen, Planungsfolgen, Pflichtschritte, eigene Pausen/Platzziffern, `mindestStarter`, Kreuzvorgabe außer `tabelle` und Wertungen außer Kreuze/`kreuzsumme@1` bzw. Plätze/`skating@1` sperren den geführten Ablauf (`nichtAusfuehrbar`) statt zu rechnen. Seit dem Review (Fund 1) sperren außerdem gelesene, aber nicht ausgeführte Angaben, sobald sie vom Kernverhalten abweichen (A10.26).
- A10.24 `hoechstens: "ausRegeln"` rechnet nicht die Engine, sondern die Schnittanalyse von `einzel-tso-schnitt@1` (`regeln.runden.zwischenrundenHoechstens`). Daher lässt die Prüfung der Ablaufdaten es nur zu, wenn die Phase selbst mit `einzel-tso-schnitt@1` auswählt; führt ein Einstieg oder eine Phase ohne diesen Baustein hinein (Entscheidung, andere Auswahl), muss die Regel für jede Starterzahl mindestens eine Zwischenrunde erlauben (Review-Fund 2; gewählt statt Engine-Prüfung, weil diese das Einzel-Verhalten bei erzwungenen unzulässigen Schnitten ändern könnte). Die Höchstzahl einer Zahl `hoechstens` prüft die Engine jetzt auch bei der gewählten Option einer Entscheidung.
- A10.25 Schritt 4/5: Das Beispiel in `einzel-dtv.json` wurde korrigiert, weil seine Kreuze keinen Schnitt 6 erlaubten.
- A10.26 Review-Fund 1 (`nichtAusfuehrbar`, Feldpfad je Grund): Kernverhalten je Phasentyp – Auswahl (Kreuze, `kreuzsumme@1`): `rang` „hoeherBesser“, `bekanntgabe` „geschlossen“, keine `sonderfaelle`, kein `gleichstand`-Baustein (Gleichstand am Schnitt entscheidet die Turnierleitung); Platzierung (Plätze, `skating@1`): „niedrigerBesser“, „wahl“, `sonderfaelle` genau „lift“ und „ausfall“, `gleichstand` nur `geteilt-mittelwert@1`. Fehlt `rang`, `bekanntgabe` oder `gleichstand`, gilt das Kernverhalten (keine Sperre); fehlende `sonderfaelle` heißen „keine“, weil die Liste die erfassbaren Sonderfälle nennt. `jeBegegnung: true` sperrt. `ausgeschiedene` nur in Auswahlphasen und nur `platz-nach-rangschluessel@1`; Bausteine ohne Parameter (Startfolge `gruppen-gelost@1`, Ausgeschiedene, Stichrunde, Gleichstand) sperren mit Parametern oder `einheit`. `bekanntgabe` an einer Sichtung sperrt. `stichrunde` muss genau dem entsprechen, was der Kern nach `regeln.verfahren.stichrunde` rechnet: bei einem Verfahren `platzEins` (zuständig, falls angegeben, `gleichstandPlatzEins`) und `meisterschaft` mit `stichrunde-skating@1`, ohne Turnierformen oder Platzbereich; bei „keine“ keine Stichrunde. `einzel-dtv.json` erfüllt das unverändert; die impliziten Abläufe aller mitgelieferten Fassungen auch (Test `tst_engine`).
- A10.27 Review-Fund 3: Eine Schnittzahl ohne Einstufung der Schnittanalyse (kein möglicher Schnitt) liefert bei `einzel-tso-schnitt@1` den Ausgang „entscheidung“ statt einer festen Grenze 6; `zielFuerSchnitt` grenzt dann nach `regeln.runden.endrundePaare` ab. Für alle mitgelieferten Fassungen ist das 6, Einzel rechnet gleich (Vergleichslauf unverändert grün).
- A10.28 Review-Fund 4: Liefert ein Planungsbaustein keinen Ausgang, meldet `ersterSchritt` einen Fehler statt dem „sonst“-Zweig zu folgen. Ein Ablauf mit Planung, deren Baustein Ausgänge liefert, braucht `start` (Ladefehler). `einzel-tso-runden@1`/`wdsf-open-runden@1` liefern nur „vorrunde“/„endrunde“ (Katalog ohne „sichtung“), weil der Kern keinen General Look als erste Runde anlegt (`legeErsteRundeAn` hat keinen Weg dorthin). Deshalb haben der implizite Ablauf und `einzel-dtv.json` keinen Einstiegszweig und keine Phase „sichtung“ mehr (sie wäre vom Start aus unerreichbar); General-Look-Runden aus Altdateien und Importen führt der Altdatenzweig von `naechsterSchritt` im impliziten Ablauf wie bisher in die Endrunde. Die Indizes der Fehlerfälle zu `einzel-dtv.json` sind entsprechend verschoben. Offen: Soll der Kern den General Look (TSO F I 6.5.4.6) als wählbaren Einstieg anbieten, käme der Zweig mit einem Planungsausgang „sichtung“ zurück.
- A10.29 Review-Funde 5, 7, 8: Ab Format 3 lehnt das Laden einer Veranstaltungsdatei eine fehlende oder unbekannte `runde.art` und eine fehlende oder unbekannte `ausfaelle[].art` mit Feldpfad ab (Format 1/2 lesen wie bisher mit Ersatzwert). In Regeldateien sind `wenn.ausgang: ""` und ganze Zahlen außerhalb des int-Bereichs (z. B. 1e10, 1e300) Ladefehler statt undefiniertem Umwandeln.
- A10.30 Review-Fund 10: Die Bausteinkataloge (`bausteinkatalog`, Planungs- und Auswahlbausteine der Engine) liegen in `std::deque`; Zeiger aus `findeBaustein`/`findePlanungsbaustein`/`findeAuswahlbaustein` bleiben gültig, wenn ein Test Bausteine anmeldet.

### Wertungen je Runde und Einzel in der Datei (2026-12-27)

- A10.31 `"fuehrung": "einzel"` ist eine ausdrückliche Angabe am Ablauf und wird nicht aus den Bausteinen erraten: Sie entscheidet, ob der Kern den Schnitt frei wählen lässt. Abweichungen vom Kernverhalten sperren (`nichtAusfuehrbar`).
- A10.32 Nach einer absolut gewerteten Runde nennt der Einzel-Ablauf die Entscheidung der Chairperson zwischen Zwischenrunde und Endrunde. Gewählt wird wie bisher im AJS-Dialog; das Ergebnis ist unverändert.
- A10.33 Die mitgelieferten Abläufe für WDSF-Formation, Synchro- und Choreographic-Teams bleiben je Turnierform bei einer Wertung (AJS oder Kreuze/Plätze). Eine Wahl je Runde wäre eine Regelentscheidung und keine technische.
- A10.34 Die Vorschau der Rundenfolge rechnet mit der Vorgabewertung jeder Phase.

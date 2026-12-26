# Code-Annahmen „ein Paar, Einzelwettbewerb, Kreuze/Skating bzw. AJS“

Stand: 2026-12-20. Nur gelesen, keine Codeänderung.

- Zeilennummern stammen aus `grep -n` beim Lesen.
- Der Code wurde während der Analyse parallel geändert (z. B. kam `Meldungsgebuehr` in `modell.h` hinzu). Zeilen können sich also verschoben haben; maßgeblich ist der zitierte Bezeichner.
- Fachliche Regeln zu Formation, JMC, Mannschaft und ShowDance stehen in den Schwesterdateien `formation.md`, `jmc.md`, `mannschaft.md` und `wdsf-showdance-pd.md`.
- Hier steht nur, was der Code annimmt und was sich ändern müsste.
- Zu Breitensport, Equality, kombinierten Turnieren und Doppelstart enthält das Repo keine Regelinhalte. Belegt ist nur `docs/offene-punkte.md:31`: „Doppelstart und kombinierte Turniere fehlen“.

## Kurzbild

- **Starter (Teilnehmer):** Schon vorbereitet ist ein Feld `StarterArt {Paar, Einzel, Team}` mit `teamname`. Es fehlen eine Mitgliederliste, Rollen bzw. Geschlecht, eine stabile Personen-ID und die Beziehung Team→Paare (Mannschaft).
- **Wettbewerbsart:** Sie ist nur eine Zeichenkette (`Turnier::wettbewerbsart`) und wird nur für Klassen-/Tanz-/WR-Prüfungen und die ESV gelesen. Rechnen und Ablauf hängen nicht an ihr.
- **Verfahren:** Gewählt wird per `Rundenart` (Endrunde ja/nein) und `Runde::verfahren ∈ {Kreuze, Ajs}`. Diese Weiche ist über rund 60 Stellen verstreut (`istAjsRunde`/`istKreuzrunde`), dazu kommen direkte `Rundenart::Endrunde`-Abfragen in Druck, HTML und Server.
  - Die Regeldatei hat zwar `regeln.verfahren` je Rundenart.
  - Gelesen wird davon aber nur der Eintrag `"stichrunde"`.
- **Regeldaten:** Sie gelten je Datei (also je Fassung), nicht je Wettbewerbsart. Rundentabelle, Endrundengröße, Sternchen, Pausen und Startnummernbereich lassen sich nicht je Art einstellen.

---

## 1. Datenmodell (`src/kern/modell.h`)

### 1.1 Starter

- `src/kern/modell.h:26` `struct Person {vorname, nachname, dtvId, wdsfId}`.
  - Kein Geschlecht und keine Rolle (Führende/Folgende), obwohl das ESV-Schema `geschlecht` kennt (Startliste `person-l1/l2`).
  - Keine eigene ID in der Veranstaltung: Personen sind Werte im Starter, nicht zentral geführt.
- `src/kern/modell.h:39` `enum class StarterArt { Paar, Einzel, Team }`. Vorhanden, aber ohne Duo, Gruppe/Small Group und Mannschaft.
- `src/kern/modell.h:60` `struct Starter`:
  - `partner` und `partnerin` (`:64`): genau zwei feste Plätze, benannt nach Herr/Dame.
    - Ein Equality-Paar müsste hier mit „Partnerin“ beschriftet werden.
    - Ein Duo passt technisch hinein, ist aber falsch beschriftet.
  - `teamname` (`:65`): einziger Team-Baustein. Es gibt keine Mitglieder, keine Startaufstellung, keinen Kapitän, Trainer oder Musiktitel (ESV `team-l2`: `name`, `kapitaen`, `trainer`, `musikTitel`; `personen[].startaufstellung`).
  - `verein` ist genau ein Verein. Für Formationen ist das passend; Paare aus zwei Vereinen sind nicht abbildbar (im Repo kein Beleg, ob nötig).
  - `globaleNummer` (`:67`) und `paarId` (`:68`, „Paar-/Team-ID“) sind schon für Teams gedacht.
  - `startbuch` gilt je Turnierart (Standard/Latein), nicht je Wettbewerbsart. Das ESV-Startbuch L2 hat dagegen das Feld `wettbewerbsart`.
- Was ein Team, eine Formation oder ein Solist bräuchte (Vorschlag, additiv):
  - `Starter::mitglieder: std::vector<Mitglied>` mit `Person`, Rolle (Führend/Folgend/neutral), `startaufstellung` (bool, Ersatz) und optionaler Personen-ID.
  - `partner`/`partnerin` blieben als Lese-Fassade für Paare (alte Dateien und Code).
  - `Starter::teamangaben {kapitaen, trainer, musikTitel}`.
  - Mannschaft (Team aus Paaren): `Starter::teilStarterIds` (Verweis auf Paar-Starter), weil die Paare einzeln mit eigener Startnummer tanzen und die Wertung auf das Team summiert wird (Wertungstyp `M`).
  - Doppelstarter (Person in zwei Startern): Dafür braucht es eine stabile Personenidentität (mindestens die `dtvId` als Schlüssel), sonst fehlt der Abgleich „tanzt am selben Tag“. Siehe 3.6.
  - `StarterArt` erweitern (Duo, Gruppe, Mannschaft) oder durch „Anzahl Mitglieder min/max je Wettbewerbsart“ aus der Regeldatei ersetzen.

### 1.2 Meldung und Startnummer

- `src/kern/modell.h:98` `struct Meldung {starterId, startnummer, …}`: Die Startnummer gehört zur Meldung im Turnier. Für Formationen passt das.
  - ESV L2: „Meldung: `startNr` (ESV-vergeben, nur Formation/Gruppen)“ (`docs/schnittstelle-esv.md:111`). Die Nummer wäre beim Import zu übernehmen statt neu zu vergeben.
- `src/kern/modell.h:394` `StartnummernModus {Einheitlich, JeTurnier}`. Bei „Einheitlich“ trägt ein Starter in allen Turnieren dieselbe Nummer. Seit 2026-12-25 auch `JeTag`, Paare und Einzelstarter getrennt gezählt (`kern/startnummern.h`).
  - Ein Doppelstarter in zwei Paaren hat zwei Starter, also zwei Nummern. Das ist korrekt.
  - Eine Person in Paar und Formation ist bisher nicht verknüpft.
- Runden sprechen Teilnehmer nur über die Startnummer an (`modell.h`, Kopfkommentar). Das ist neutral und für jede Starterart brauchbar.

### 1.3 Turnier und Runde

- `src/kern/modell.h:361` `Turnier::wettbewerbsart`: Zeichenkette („Einzel“, „Formation“, …) ohne Bindung an ein Verfahren.
- `src/kern/modell.h:209` `enum class Wertungsverfahren { Kreuze, Ajs }`.
  - `Runde::verfahren` (`:275`): Die Weiche je Runde kennt zwei Werte, und „Kreuze“ heißt in der Endrunde Skating.
- `Runde::wertungen[tanz][starter][wr]` (Kommentar oberhalb von `struct Runde`): Werte sind 1/0 (Kreuz) oder ein Platz 1..n.
  - Für Formation/JMC nennt die ESV „5 bzw. 4 virtuelle Tänze“ (`docs/schnittstelle-esv.md:88`). Die Matrix ließe sich mit Wertungsgebieten statt Tänzen weiterverwenden, sofern die Werte ganzzahlige Kreuze oder Plätze bleiben.
  - Punktwertungen (JS/RJS, Mannschaftspunkte) passen nicht in `int`-Kreuze bzw. -Plätze. Sie bräuchten einen eigenen Block wie `AjsRunde`.
- `Rundenart {Vorrunde, Zwischenrunde, Endrunde}`: Es gibt keine Platzierungs- oder Hoffnungsrunde als eigene Art. Die Hoffnungsrunde wird über `istHoffnungsrunde` gesondert erkannt (Druck).
- `src/kern/modell.h:195` `Rundenauslosung`: Eine Startreihenfolge (Einzelauftritte, Formationen) ist schon als „Gruppen zu je einer Nummer“ vorgesehen. Das ist ein guter Anknüpfungspunkt.
- `Liftwertung`, `Schrittvermerk`, `Sonderstart` und die Sternchen (`gesetztFuerRunde`) sind Paar- bzw. TSO-Einzel-Fachlichkeit. Sie bleiben, gelten aber nicht für jede Art. Steuern ließe sich das über Schalter je Wettbewerbsart statt je Fassung.

---

## 2. Regeldatei, Lader und Prüfsumme

### 2.1 Welche Felder ein Wettbewerbsart-Eintrag heute hat

- Struktur: `src/kern/regelwerk.h:45` `struct Wettbewerbsart`. Felder:
  - `name`
  - `startgruppen`, `startklassen`
  - `turnierarten[{name, taenze}]`
  - `turnierformen[{kuerzel, name, wertungsrichterMin, wertungsrichterSoll, wertungsrichterZulaessig, wertungsrichterGenehmigungMoeglich}]`
  - `taenzeJeKlasse[{klasse, turnierart, ohne}]`
  - `startklassenJeGruppe[{startgruppe, klassen}]`
  - `kommentar` (nur in der Datei)
- Lader: `src/daten/regelwerkdatei.cpp:564` `leseWettbewerbsarten`. Erlaubte Schlüssel (`:574`): `name`, `startgruppen`, `startklassen`, `turnierarten`, `turnierformen`, `taenzeJeKlasse`, `startklassenJeGruppe`, `kommentar`.
- Alle mitgelieferten Dateien (DTV 2026/2027, WDSF 2025/2026/2027, Schema 1) enthalten genau eine Art, `"Einzel"`.

### 2.2 Lehnt der Lader unbekannte Werte ab?

- **Unbekannte Felder:** Sie werden nicht abgelehnt, nur gewarnt (`nurBekannte`, `regelwerkdatei.cpp:42` „unbekannt, wird ignoriert“).
  - Die Warnungen gehen beim Anmelden mitgelieferter und eigener Dateien verloren, denn `ladeRegelwerk(f.readAll(), r, &fehler)` übergibt keine Warnliste (`:797`, `:824`). Nur „Einspielen“ zeigt sie an.
  - In `turnierarten[k]`, `taenzeJeKlasse[k]` und `startklassenJeGruppe[k]` ruft der Lader `nurBekannte` gar nicht auf. Ein Zusatzfeld dort bleibt also ohne jede Warnung (`:587`).
- **Unbekannte Werte von `name`:** Beliebige Texte sind erlaubt; es gibt keine Aufzählung und keine Prüfung auf doppelte Namen.
  - Ein zweiter Eintrag `"name": "Formation"` lädt also schon heute mit Schema 1.
  - Wirkung: Die Art erscheint in der Turnierseite und wird wie ein Paarturnier mit Kreuzen/Skating gerechnet. Nichts sperrt das.
- **Verfahrenskennungen:** Sie werden streng geprüft, aber nur in `regeln.verfahren` (`:544–545`, erlaubt `kreuze|skating|keine`) und in `regeln.ajs.verfahren`. Beides gilt für die ganze Datei.
  - Von `regeln.verfahren` liest der Code nur `"stichrunde"`: `src/kern/stichrunde.cpp:24`, `src/kern/ablauf.cpp:407` und `src/app/druckdialog.cpp`.
  - `vorrunde`, `zwischenrunde` und `endrunde` werden geladen, aber nirgends ausgewertet.
- **Schema:** `kRegelwerkSchema = 1` (`src/daten/regelwerkdatei.h:18`). Jede andere Zahl lehnt der Lader ab (`regelwerkdatei.cpp:741`, „Version %1 wird nicht unterstützt“).

### 2.3 Geht `"art": "Formation"` plus `"verfahren": "…"` mit Schema 1?

- **Technisch ja.** Neuer Code kann optionale Felder im Eintrag lesen; fehlen sie, gelten `art = Einzel` und das Verfahren aus `regeln.verfahren`.
- **Fachlich nein.** Ein älterer Build (anderer Rechner im Netz, eingebettete oder eigene Fassung, die weitergegeben wird) liest die Felder nicht, warnt höchstens und rechnet Kreuze/Skating.
  - Genau das schließt ADR-17 aus: Es darf nie stillschweigend nach einem anderen Verfahren gerechnet werden.
  - Mitgelieferte Dateien sind weniger betroffen, weil sie mit dem Programm kommen.
  - Eigene Fassungen werden aber vollständig in die Veranstaltung eingebettet (`speicher.cpp:671`, `inhalt = r.eigen() ? r.inhalt : …`) und wandern so mit.
- **Empfehlung:** Schema 2 nur für Dateien, die Wettbewerbsarten mit eigenem Verfahren enthalten.
  - Der Lader nimmt 1 und 2 an. Ein alter Build lehnt Schema 2 mit klarer Meldung ab.
  - Alternative ohne Schemawechsel: ein Pflichtfeld `"erfordert": ["wettbewerbsart-verfahren"]` auf oberster Ebene, das ein alter Build als unbekanntes Feld nur warnen würde. Das wirkt also nicht. Deshalb Schema 2.
- **Folge:** Eine Veranstaltung hat genau eine TSO-Fassung (`Regelwerksfassung::tso`), und die Registry führt eine Datei je Verband und Kennung (`findeRegelwerk`).
  - Neue DTV-Arten (Formation, JMC, Mannschaft) müssen deshalb in **dieselbe** Datei `dtv-tso-2027.json`.
  - Ein Wechsel der Prüfsumme der mitgelieferten Fassung ist damit unvermeidbar (siehe 2.4).
- Zusätzlich nötig: `regeln` je Wettbewerbsart überschreibbar machen, etwa durch einen Block `wettbewerbsarten[i].regeln` mit denselben Feldern wie `regeln`, der fehlende Werte erbt.
  - Grund: Rundentabelle, `endrundePaare`, Sternchen und Startnummernbereich gelten heute je Datei (`src/kern/regelwerk.h:225–237`).
- `src/app/einstellungsseiten.cpp:83` nimmt `wettbewerbsarten.front()` als Vorlage, dazu fest „OT/Hauptgruppe/D/Standard“.
  - Die Reihenfolge in der Datei ist damit nicht beliebig: „Einzel“ muss vorne bleiben.

### 2.4 Was passiert, wenn man `regelwerk/dtv-tso-2027.json` ändert

- **Prüfsumme:** SHA-256 über das kanonische JSON (`regelwerkdatei.cpp:712`, kompakt, sortierte Schlüssel).
  - Jede inhaltliche Änderung ändert die Summe, **auch eine reine `kommentar`-Änderung**.
  - Reine Formatierung (Leerzeichen, Schlüsselreihenfolge) ändert sie nicht.
- **Speichern:** Für mitgelieferte Fassungen schreibt das Programm nur Kennung und Prüfsumme, nicht den Inhalt (`speicher.cpp:671`).
- **Öffnen einer älteren Veranstaltung** (`src/app/hauptfenster.cpp:1388` `pruefeRegelwerksstand`, aufgerufen bei `:1446`):
  - Installiert ist die Kennung „2027“ mit neuer Summe, gespeichert ist die alte Summe. `findeRegelwerk(…, summe)` findet nichts, weil der alte Inhalt nicht eingebettet ist.
  - Damit läuft der else-Zweig: **keine Rückfrage**, nur eine Statuszeile für 15 s (`:1423–1425`, „…in einem anderen Stand bearbeitet, der nicht mehr vorliegt. Es gilt die installierte Fassung.“).
  - Die Summe wird gelöscht, die Datei gilt als geändert (`m_geaendert = regelwerkGewechselt`). Beim nächsten Speichern steht die neue Summe drin.
  - Das gilt auch, wenn schon Runden gewertet sind. Den Hinweis auf gewertete Runden gibt es nur im Zweig mit eingebetteter Fassung (`:1405`).
  - Die Rückfrage gibt es also nur bei eingebetteten (eigenen) Fassungen. arc42 8.2a („beim Öffnen gilt der eingebettete Stand, bei Abweichung Rückfrage“) gilt nur für diese.
  - Der alte Stand einer mitgelieferten Fassung ist danach nicht mehr rekonstruierbar. Dass das Turnier nachrechenbar bleibt, ist für mitgelieferte Fassungen also nur so weit gesichert, wie die geänderten Felder das Rechnen nicht berühren.
- **Tests:** Kein Test nagelt die Summe der mitgelieferten Datei fest. Gesucht wurde in `tests/`, `tests/daten`, `audit/`, `paket/` und CMake.
  - `tests/tst_speicher.cpp:982` `regelwerkPruefsummeKanonisch` vergleicht nur relativ (gleicher Inhalt gibt gleiche Summe, 64 Zeichen).
  - `tests/tst_speicher.cpp:1052` arbeitet mit einer eigenen Testfassung.
  - Inhaltlich hängen Tests an der Datei: `tst_speicher` (Standard hat 5 Tänze, „Langsamer Walzer“ zuerst, OT Soll 5 und Min 3, Art „Einzel“ vorhanden) und `tests/tst_html.cpp:587` (lädt die Datei als Basis).
  - Eine **zusätzliche** Art bricht diese Tests nicht; eine geänderte Art „Einzel“ kann sie brechen.
  - `tst_rundenablauf.cpp:1008` `keineFassungsvergleicheImKern` verbietet Vergleiche wie `== "20xx"` im Kern. Ein Vergleich `wettbewerbsart == "Formation"` im Kern verstößt nicht dagegen, wäre aber ADR-17-widrig (siehe 8).
- **Präzedenzfall:** Im Produktivcode steht eine fest eingetragene Altsumme, `src/daten/speicher.cpp:978` `alteWdsf2027`. Damit hat man bereits einmal einen Fassungswechsel mit Sonderlogik nachgezogen.
  - Das zeigt: Ohne eingebetteten Inhalt mitgelieferter Fassungen wird jede Änderung zur Migrationsfrage.

---

## 3. Kern-Verfahren

### 3.1 Weiche für das Verfahren

- `src/kern/ajs.cpp:351` `istAjsRunde` und `src/kern/ablauf.cpp:24` `istKreuzrunde` (`art != Endrunde && verfahren != Ajs`).
  - Treffer je Datei (Lesestand): ablauf 14, ajsdialog 10, digidienst 7, ablaufseite 5, leitungsdaten 4, ajs 4, htmlexport 4, listen 4, rundenablauf 3, auswertung 3 und weitere.
  - Jedes neue Verfahren müsste an all diesen Stellen einen weiteren Zweig bekommen. AJS ist nach genau diesem Muster eingehängt worden (arc42 8.2c, „Anbindung“).
- `src/kern/auswertung.cpp:118` `werteEndrundeImTurnier`: erst der AJS-Zweig, sonst Lift, Ausfälle und `werteEndrunde` (Skating, `:212`).
- `src/kern/auswertung.cpp:418` `gesamtergebnisOhneStichrunden`: AJS-Zweig, sonst Endrunde (Skating) oder Kreuzsummen (`:453`). Die Zeilen der Runden (`Rundenteilnahme`) kennen nur `kreuze` oder `endplaetze`. AJS nutzt `kreuze` schon als „höher ist besser“-Schlüssel (Tausendstel).
  - Für weitere Punktverfahren wäre das allgemein zu fassen: `rangschluessel` statt `kreuze`.
- Direkte Aufrufe von Skating an der Weiche vorbei:
  - `src/kern/gesamtergebnis.cpp:243` (`werteStichrunde`).
  - `src/server/webserver.cpp:194` (öffentliches Ergebnis-JSON, letzte Endrunde, an `werteEndrundeImTurnier` vorbei, rechnet also auch keine Lifts oder Ausfälle).

### 3.2 Rundenablauf und Schnitt

- `src/kern/rundenablauf.h` Kopf: „Rundenablauf eines Einzel-Turniers nach DTV-TSO Teil F Teil I, Abschnitt 6.5“.
  - Kreuzvorgabe, Halbieren/Teiler, General Look ab 2 bis 6 Paaren, Endrunde 6, 7er-Endrunde: alles aus `regeln.runden` (je Fassung).
- `src/kern/rundenablauf.cpp:41` `istWdsfOpenPaarturnier`: `!klein(t.wettbewerbsart).starts_with("solo")`. Das ist die einzige Stelle im Kern, die nach dem Text der Wettbewerbsart verzweigt.
- `src/kern/qualifikation.*` (Schnittanalyse) und `kern/vorrunde.*` arbeiten nur auf Kreuzsummen.
- Sternchen (gesetzte Paare) gibt es je Fassung, nicht je Art.

### 3.3 Gesamtergebnis

- `src/kern/gesamtergebnis.h` Kopf: „Gesamtergebnis eines Einzelturniers … nach DTV-TSO“. Kreuzsumme für Ausgeschiedene, Skating im Finale, geteilte Plätze, Stichrunde.
- Bei Mannschaft (Summe der Teampaare) oder Formation mit eigener Wertung bräuchte es eine Aggregation über Teilstarter. Dafür gibt es keinen Platz in `Rundenteilnahme`.

### 3.4 Ablauf und Prüfungen

- `src/kern/ablauf.h` `Ablaufkontext::wettbewerbsart`: Der Ablauf liest die Art nur für Warnungen zu WR-Zahl, Klasse und Tänzen (`ablauf.cpp:398`, `:689`).
  - Unbekannte Art: `wettbewerbsart()` liefert `nullptr`, die Prüfungen entfallen still, gerechnet wird trotzdem Kreuze/Skating.
- `src/kern/auswertung.cpp:509` `wertungsgerichtslage`: Zulässige WR-Zahlen kommen aus der Turnierform der Art. `:528` erfasst „Personen, die am selben Tag tanzen“ nur über `partner`/`partnerin`. Formationsmitglieder würden fehlen.

### 3.5 Starterbezogene Kernfunktionen

- `src/kern/stammdaten.cpp:123` `anzeigename`: berücksichtigt Team und Einzel. Das ist die zentrale Stelle, gut.
- `src/kern/checkin.cpp:63` (Suche nach IDs von partner/partnerin/paarId) und `:189` (Suche nach Namen inkl. `teamname`): Mitglieder sind nicht durchsuchbar.
- `src/kern/startbuch.cpp:86`: Die Startbuchprüfung läuft nur für `StarterArt::Paar`. JMC-Solisten haben laut ESV aber ein Startbuch (`docs/schnittstelle-esv.md:63`).

### 3.6 Doppelstart und kombinierte Turniere

- Im Code gibt es nur `sonderstartDoppelmeldungen` (Sonderstart nach F I 6.6). Ein Doppelstart über Wettbewerbsarten hinweg und kombinierte Turniere (ein Ergebnis aus mehreren Turnieren) fehlen (`docs/offene-punkte.md:31`).

---

## 4. Oberfläche

- `src/app/stammseiten.cpp:395` Art-Auswahl „Paar / Einzel / Solo / Team / Formation“; `:416` feste Zeilen „Partner / Person“ und „Partnerin“; `:625` Teamname nur bei Team. Eine Mitgliederliste gibt es nicht.
- `src/app/seiten.cpp:1508` Starter-Tabelle mit festen Spalten „Partner / Einzel / Team“ und „Partnerin“ (`:1551`).
- `src/app/seiten.cpp:873`/`:1054` Turnierseite: Auswahl der Art aus der Regeldatei; davon abhängig sind Formen, Gruppen, Klassen und Turnierarten.
- `src/app/einstellungsseiten.cpp:83` Vorlage für ein neues Turnier: erste Art plus feste Werte.
- `src/app/ablaufseite.cpp`:
  - `:937` Rückfall auf „Einzel“, wenn die Art leer ist.
  - `:1418–1419` Verfahrensauswahl der Runde: „Kreuze“/„Skating“ und AJS nur, wenn die **Fassung** einen AJS-Block hat (nicht je Art).
  - `:404`, `:1374` Nachmelden „Paar nachmelden …“ mit den Feldern „Partner“ und „Partnerin“.
  - Viele Texte sagen „Paare“ (Check-in, Schnitt, Nachrücken, Kopfzeilen).
- `src/app/checkin.cpp:566` Reiter „&Paare“, `:689` Spalte „Paar“, `:786` „%1 Paare“, `:115` Suche nach partner/partnerin-IDs.
- `src/app/turnierfenster.cpp`: keine eigenen Annahmen gefunden (kein Treffer zu `Rundenart`, `istAjs`, Paar oder Wettbewerbsart). Die Annahmen liegen in den eingebetteten Seiten (`ablaufseite`, `seiten`).
- Für die Verallgemeinerung:
  - Bezeichnungen aus der Art ableiten („Paar“, „Formation“, „Solist“, „Team“), etwa über ein Feld `starterBezeichnung` je Wettbewerbsart in der Regeldatei.
  - Erfassungsmasken je Verfahren: Kreuz-/Platzraster wie bisher, ein eigener Dialog wie `ajsdialog` für Punktverfahren.

---

## 5. Druck, HTML und Monitor

- `src/druck/listen.cpp:26` `paar(const Starter&)` = `anzeigename`: Name zentral, aber Funktion und rund 59 Texte heißen „Paar“ (Lesestand). Weitere: `unterlagen.cpp` (11), `htmlexport.cpp` (25).
- `src/druck/druck.h:144` `enum class Liste`: `Wertungsrichterzettel` (Kreuze/Plätze), `Wertungstabelle` (Skating), eigene AJS-Listen (`:180` `AjsZettel` …).
  - Jedes weitere Verfahren bekäme nach diesem Muster eigene Listeneinträge. Gespeicherte Druckauswahlen hängen an den Enum-Werten, daher nur hinten anfügen.
- `src/druck/listen.cpp` mit Spalten „Punkte“ oder „Kreuze“ je nach `istAjsRunde`, Abfragen `Rundenart::Endrunde` und `istHoffnungsrunde`.
- `src/html/htmlexport.cpp:231` (Wertungen je WR nur ohne AJS), `:684` Skating-Text, `:893` Punkte/Kreuze.
- `src/server/leitungsdaten.cpp:86` (`istKreuzrunde`-Gegenstück), `:129` `"absolut"`, `:181` `partnerin` nur bei Paar.
- `src/server/web/app.js:22` `paarName` setzt den Namen nur aus `partner`/`partnerin` zusammen, ohne `teamname`. `teamname` wird nur an einer Stelle angezeigt (`:537`). Die Namensbildung ist also uneinheitlich.
- `src/server/webserver.cpp:194` Ergebnis-JSON: Skating direkt (siehe 3.1).

---

## 6. ESV

### 6.1 Was ESV-Doku und Schema hergeben (`tests/daten/esv/schema/common.json`)

- `wettbewerbsart`-Enum: `Einzel`, `FormationStdLat`, `Mannschaft`, `Solo`, `SoloMaennlich`, `SoloWeiblich`, `Duo`, `SmallGroup`, `FormationJMD`.
- `wertungstyp`: `K`, `M` (Mannschaftspunkte), `P`, `FK`/`FP` (Formation), `JK`/`JP` (JMC), `JS`.
- Startliste `starter-l1/l2`:
  - `team` (`name`, `kapitaen`; L2 zusätzlich `trainer`, `musikTitel`).
  - `personen[]`: „bei Formations- und Gruppenwettbewerben alle Tänzer inkl. Ersatztänzer“, L2 mit `startaufstellung`.
  - `person` mit `geschlecht`.
  - `aufstellung{min,max,ausland}` (Doku `docs/schnittstelle-esv.md:111`).
- **Ergebnis** `ergebnis-starter-l2`: Eigenschaften `id`, `startNr`, `personen`, `staat`, `status`, `meldungsTyp`, `sterne`, `startgruppe`, `startklasse`, `wettbewerbsart`, `ergebnis`, `wertung`, `stichrundenwertung`.
  - **Kein `team`- und kein Namensfeld**: Der Formationsname lässt sich im Ergebnis nicht übertragen, nur Personen und Starter-ID.
- `starter-wertung-vr`: „Kreuz- oder Mannschaftswertung“, eine Matrix je WR über die Tänze mit Summe. `starter-wertung-js`: eine Zahl.
- Stichrunden PSR/RSR „nur für Gruppen- und Formationswettbewerbe“.
- WR-Zettel digital: „Formation/JMC: 5 bzw. 4 virtuelle Tänze“ (`docs/schnittstelle-esv.md:88`).
- Formation/JMC/Gruppen gibt es nur über Level 2 (`docs/schnittstelle-esv.md:109`). Level 2 ist laut Doku noch nicht final (`:258`).
- Fazit: Das Schema bildet Formation, Gruppen, Solo und Duo im Ergebnis ab (Wertungstyp, Personenliste). Mannschaft ist über `M` vorgesehen, die Darstellung im Code aber offen. Der Teamname fehlt im Ergebnis.

### 6.2 Code (`src/esv/*`)

- `src/esv/zuordnung.cpp:73` `wettbewerbsart`: Leer, „Einzel“ oder „Paar“ wird zu `Einzel`. „Formation“ allein ist zweideutig und bleibt leer, das führt im Export zu einem Fehler (`ergebnis.cpp:889`).
- `src/esv/zuordnung.cpp:98` `wertungstyp`: Der Wertungstyp ergibt sich aus der Art und „Endrunde ja/nein“. `Mannschaft` gibt leer zurück, der Export meldet „nicht abbildbar“ (`:108`, `ergebnis.cpp:891`). `JS` wird hier nie geliefert, auch nicht für AJS.
- `src/esv/ergebnis.cpp:719–723` Personen: `partner`, dazu `partnerin`, außer bei Einzel. Für Teams also höchstens zwei Personen statt aller Tänzer. Ohne Namen gibt es den Fehler „keine Personen erfasst“.
  - `:701` Paar-ID ist Pflicht („Paar-ID“). Für Teams ist die Team-ID gemeint, das passt sinngemäß.
  - Ein Geschlecht wird nicht geschrieben (das Ergebnis-Schema verlangt keins).
- `src/esv/ergebnis.cpp:756` `jmdEinzel` (Solo*/Duo): Wettbewerbsart je Starter (L2).
- `src/esv/ergebnis.cpp:970` Stichrunden werden bei Einzel nicht übertragen; PSR/RSR für Formation wären umzusetzen.
- Zwei Vokabulare: Die ESV verlangt `FormationStdLat`/`FormationJMD`/…, der Kern prüft mit `starts_with("solo")`.
  - Vorschlag: Die Regeldatei führt je Wettbewerbsart `esvSchluessel`, und `zuordnung.cpp` liest ihn von dort statt aus einer festen Liste.

---

## 7. Digitale Wertung (`src/server/digidienst.*`, Web-App)

- `src/server/digidienst.h:47` `DigiFreigabe` und `:67` `DigiBogen`: `werte[tanz][starter]` mit 1/0 (Kreuz) oder einem Platz. Für AJS gibt es zusätzlich `tanz ≥ 0` (Freigabe je Tanz), `werte2` (zweiter Wert) und `ajsAbdruck`.
- `src/server/digidienst.cpp:1031`: `"art"` an das Gerät ist `ajs`, `plaetze` oder `kreuze`. Das ist die Weiche im Geräteprotokoll (`kDigiSchnittstelle = 1`).
- `src/server/digidienst.cpp:427` `kreuzvorgabe`: Kreuzvorgabe = `zuQualifizieren` der Runde. Plausibilität: Zahl der Kreuze.
- Für Formation mit virtuellen Tänzen und Kreuzen/Plätzen passt der vorhandene Bogen, wenn `taenze` die Wertungsgebiete sind.
- Für Punktverfahren (JS/RJS, Mannschaftspunkte) braucht es eine neue `art` und eine neue Erfassungsseite in der Web-App. Ein alter Browserstand müsste eine unbekannte `art` ablehnen, also die Schnittstellenversion erhöhen oder eine Prüfung der `art` im Gerät einbauen.
- Die Unterschrift im ESV-WR-Zettel gilt je WR, unabhängig von der Art.

---

## 8. Vorschlag: minimaler Erweiterungspunkt (ADR-17-konform)

Ziel: Eine neue Wettbewerbsart mit eigenem Verfahren entsteht aus **Daten in der Regeldatei** plus **einer Verfahrenskennung, hinter der Code steht**. Der Kern fragt nie nach dem Namen der Art.

### 8.1 Regeldatei (Schema 2)

- Neue Felder je `wettbewerbsarten[i]` (in Schema 2 Pflicht, in Schema 1 implizit vorbelegt):
  - `teilnehmer`: `"paar" | "einzel" | "duo" | "gruppe" | "mannschaft"` mit `mitgliederMin`/`mitgliederMax` (Prüfung beim Melden und Einchecken).
  - `verfahren`: `{vorrunde, zwischenrunde, endrunde, stichrunde}` mit Kennungen wie heute (`kreuze`, `skating`, `keine`) plus neuen, z. B. `formation-kreuze-gebiete`, `mannschaft-punkte`, `js-2.1`.
    - Unbekannte Kennung = Ladefehler, wie bei `regeln.ajs.verfahren`.
  - `regeln` (optional): Überschreibt Teile von `regeln.runden`, `sternchen`, `pausen`, `startnummern` und `schalter` je Art, fehlende Werte erben aus `regeln`.
  - `esvSchluessel` (z. B. `FormationStdLat`) und `starterBezeichnung` (Anzeige: „Paar“, „Formation“, …).
  - Optional ein verfahrenseigener Block wie `ajs` (Komponenten, Wertebereich) unter `wettbewerbsarten[i].<verfahren>`, analog zu `AjsRegeln`.
- `regeln.verfahren` auf oberster Ebene bleibt für Schema 1 die Vorgabe der Art „Einzel“.
- Lader: Er akzeptiert `schema ∈ {1, 2}`. Unbekannte Felder **in Schema 2** sind Fehler statt Warnung, zumindest in `wettbewerbsarten[i]`. Doppelte `name` sind Fehler.

### 8.2 Kern

- Eine Schnittstelle je Verfahrenskennung statt verstreuter `if (istAjsRunde)`-Zweige, etwa `kern/verfahren.h`:
  - `struct Rundenverfahren { kennung; vollstaendig(t, r); werteRunde(t, r) -> Rundenergebnis{rang je Starter, schluessel, hinweise, fehler}; folgerunde(...); }`
  - Registry wie `ajsVerfahrenUmgesetzt`.
  - `Kreuze`, `Skating` und `ajs-3` werden die ersten drei Einträge.
  - `werteEndrundeImTurnier`, `gesamtergebnisOhneStichrunden`, `istKreuzrunde` und `kreuzrundeUnvollstaendig` delegieren dorthin.
- `Runde::verfahren` wird von `enum {Kreuze, Ajs}` zu einer Verfahrenskennung (Zeichenkette), beim Ansetzen der Runde aus der Wettbewerbsart der Regeldatei kopiert.
  - Wie bei `AjsRunde::regeln` kommt eine Kopie des Verfahrensblocks in die Runde, damit sie nachrechenbar bleibt.
- `Rundenteilnahme::kreuze` wird verallgemeinert zu „Rangschlüssel, höher ist besser“ (bei AJS schon so benutzt).
- Starter: `mitglieder` und `teilStarterIds` additiv; `partner`/`partnerin` bleiben für Paare.
- Rechenkern, Druck und HTML sprechen den Teilnehmer nur über `anzeigename` und die Startnummer an. Das ist heute schon fast so.

### 8.3 Datei und Laufzeit

- Veranstaltungsdatei: Eine unbekannte `runde.verfahren` muss beim Laden **abgelehnt** oder als „nicht umgesetzt“ gekennzeichnet werden.
  - Heute fällt alles außer `"ajs"` still auf Kreuze zurück (`src/daten/speicher.cpp:294`).
  - Für das neue Feld reicht der Mechanismus `regelnUnlesbar` (wie bei AJS), oder man erhöht `kFormatVersion` (heute 2, Prüfung `speicher.cpp:848`).
- Mitgelieferte Fassungen ebenfalls einbetten, oder zumindest bei Abweichung mit gewerteten Runden **fragen** statt nur die Statuszeile zu zeigen (siehe 2.4). Sonst macht jede Ergänzung um eine neue Art laufende DTV-Veranstaltungen stillschweigend „anders gerechnet“.

### 8.4 Reihenfolge der Umsetzung (Abhängigkeiten)

1. Verfahrensschnittstelle im Kern, dahinter Kreuze, Skating und AJS ohne Verhaltensänderung, mit Vergleichslauf wie bei ADR-17.
2. Lader Schema 2 und Wettbewerbsart-Felder; die Art „Einzel“ bekommt implizit das heutige Verhalten.
3. Starter-Mitglieder plus Masken und Bezeichnungen.
4. Erste neue Art (z. B. Formation Std/Lat, wenn die Regeln geklärt sind, siehe `formation.md`) samt ESV-Wertungstyp `FK`/`FP` und PSR/RSR.
5. Digi-`art` je Verfahren.

---

## 9. Risiken

- **Stilles Falschrechnen:**
  - Eine unbekannte Art in der Regeldatei wird als Paar mit Kreuzen/Skating gerechnet (2.2).
  - Eine unbekannte `runde.verfahren` in der Veranstaltungsdatei wird zu Kreuzen (8.3).
  - Ein alter Build ignoriert neue Felder (2.3).
  - Alle drei widersprechen ADR-17. Gegenmittel: Schema 2 und strenges Laden.
- **Prüfsummenwechsel der mitgelieferten TSO 2027:** Ohne Rückfrage wird auf den neuen Stand gewechselt, der alte ist nicht rekonstruierbar (2.4). Das berührt die DTV-Zertifizierung (Nachrechenbarkeit).
  - Vor jeder Änderung an `dtv-tso-2027.json` klären: einbetten oder fragen.
  - Auch reine Kommentaränderungen lösen das aus.
- **Verstreute Weiche:** Ein drittes Verfahren nach AJS-Muster heißt rund 60 weitere `if`-Zweige in Kern, Druck, HTML, Server und Oberfläche. Dazu kommen Aufrufe an der Weiche vorbei (`webserver.cpp:194`, `gesamtergebnis.cpp:243`). Ohne Umbau (8.2) ist das Risiko von Lücken hoch.
- **Regeldaten je Datei statt je Art:** Rundentabelle und Endrundengröße der Paare würden für Formationen gelten, solange es keine Überschreibung je Art gibt.
- **Starter-Modell:** Höchstens zwei Personen. ESV-Personenlisten für Formationen wären unvollständig, die Prüfung auf Personen am selben Tag (WR-Befangenheit) übersieht Formationsmitglieder (`auswertung.cpp:528`), und Doppelstarter sind nicht erkennbar.
- **ESV:** Level 2 ist nicht final; im Ergebnis fehlt der Teamname; Mannschaft (`M`) ist nicht abbildbar; „Formation“ allein ist zweideutig.
- **Reihenfolge in der Regeldatei:** `wettbewerbsarten.front()` ist die Vorlage für neue Turniere. Steht eine neue Art vorne, ändert sich still die Vorgabe.
- **Geräteprotokoll:** Eine neue `art` ohne Versionssprung könnte von alten Browserständen falsch dargestellt werden.
- **Fachliche Grundlage fehlt:** Für Formation/Mannschaft fehlen prüfbare TSO-Abschnitte und Beispieldaten (`docs/offene-punkte.md:27`); für Solo/Synchro/Choreographic gibt es kein DTV-Gegenstück (`:29`); zu Breitensport und Equality ist im Repo nichts belegt.

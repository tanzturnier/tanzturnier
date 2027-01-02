# Live-Ergebnisdaten für Grafik und Medien

Stand: 2026-12-30. Stufe 0 (TV-Export repariert, Freigaberegeln im Kern), Stufe 1 (Dokumente als Dateien), Stufe 2 (absolute Wertung, Formationen) und Stufe 3 (Versand per HTTPS) sind umgesetzt.

Fernsehgrafik, Livestream und Medien sollen Startlisten, Rundenergebnisse und Endergebnisse maschinenlesbar bekommen und dabei erkennen, ob ein Stand vorläufig ist, ob er freigegeben ist und ob er einen früheren ersetzt. Vorbild ist der Olympic Data Feed (ODF) des IOC. Das Programm schreibt dieselben Dokumente in einem eigenen JSON-Format und, wenn gewünscht, als XML-Nachrichten im Aufbau des ODF. Erster Abnehmer soll die Grafik eines Livestreams sein.

## Was der ODF vormacht

Eine ODF-Nachricht hat einen Kopf mit Art, Kennung, Versionsnummer, Status und Zeitstempel. Ändert sich etwas, geht die ganze Nachricht mit höherer Version erneut hinaus. Der Empfänger muss also nie Einzeländerungen zusammensetzen. Genauso arbeitet bei uns schon die Schnittstelle zum Online-Tool (`online-tool.md`).

Für Breaking gibt es ein eigenes Datenwörterbuch, Fassung SOG-2024-BKG-1.4 vom 19. April 2024. `DT_RESULT` trägt dort Startliste und Ergebnis einer Begegnung in einer Nachricht und durchläuft die Status `START_LIST`, `LIVE` und `OFFICIAL`. Wertungen stehen je Wertungsrichter (A, B, …), Runde und Kriterium einzeln darin. Das Turnen (SOG-2024-GAR-3.3) liefert das Muster für Ranglisten: `Rank` mit `RankEqual` bei geteiltem Platz, daneben `SortOrder` als lückenlose Anzeigereihenfolge und `QualificationMark` für das Weiterkommen.

Beides hilft beim Entwurf, passt aber nicht unverändert. Kreuzrunden, Skating mit Platzziffern je Tanz und Stichrunden kommen in keinem der beiden Wörterbücher vor. Für Standard und Latein gibt es nur die Disziplincodes `STD` und `LAT` in der Codeliste der olympischen Bewegung, ein Datenwörterbuch dazu ließ sich nicht finden.

## Eigenes Format

Das Programm schreibt ein eigenes, kleines JSON-Format mit englischen Feldnamen und legt es als Dateien ab oder schickt es an einen Empfänger. Die XML-Nachrichten sind eine Umsetzung daraus.

JSON, weil das Programm es für ESV, WDSF und Online-Tool ohnehin schreibt. Englisch, weil die Empfänger bei internationalen Turnieren sitzen.

Das bisherige CSV/XML in `src/tvexport` bleibt für die Sendergrafik, die es liest.

## Was Stufe 0 am TV-Export geändert hat

Der Export schrieb das Endergebnis bisher vor der Siegerehrung in seine Dateien. Jetzt stehen die Paare der offenen Runde ohne Platz und `score` in `current/data.csv` und `overall/data.csv`, nach Startnummer geordnet, und `final/results.csv` entsteht erst mit „Turnier abschließen“. Vor und nach der Wertung der Endrunde sind die Dateien Byte für Byte gleich. Eine Disqualifikation in der offenen Runde ist ebenfalls nicht zu erkennen. Steht erst eine Hoffnungsrunde, gelten die Besten der Runde davor nicht mehr als ausgeschieden.

Geschrieben wird auch nach Korrekturen, etwa zwei Sekunden nach der letzten Änderung und nur, was sich geändert hat. Beim Wiederöffnen verschwindet `final/results.csv`. Dateien eines ganz gelöschten Turniers bleiben liegen. Bei absoluter Wertung nennt `score` jetzt Punkte statt Tausendstel.

Das Schreiben läuft in einem Arbeits-Thread (`src/app/tvliveexport.*`), ein stockendes Netzlaufwerk hält das Programm im Turnierablauf nicht mehr an. Beim Schließen wartet es auf einen angefangenen Schreibvorgang. Ist der Ordner nicht erreichbar, erscheint eine Meldung, und alle 30 Sekunden folgt ein neuer Versuch. Eine geöffnete Kopie der Veranstaltungsdatei exportiert nicht, solange das Original noch da ist; wer den Ordner neu festlegt, übernimmt den Export für die Kopie. „Datei → TV-Grafik-Export ausschalten“ beendet ihn.

An einer echten Sendergrafik ist nichts davon erprobt, auch nicht, ob sie leere Felder in `rank` und `score` verträgt.

## Bedienung

„Datei → Ergebnisdaten für Grafik und Medien …“ öffnet den Dialog. Er hat zwei Reiter, einen für die öffentlichen Daten und einen für die Regie. Auf jedem stehen ein Ordner und ein Empfänger im Netz (Abschnitt „Versand“) mit eigenem Schalter, alles ab Werk aus. „Verbindung prüfen“ schickt ein Lebenszeichen an die eingetragene Adresse. Die Einstellung gilt für die Veranstaltung auf diesem Rechner. Der Dialog lehnt es ab, wenn einer der beiden Ordner im anderen liegt oder wenn im Ordner die Daten einer anderen Veranstaltung oder fremde Dateien gleichen Namens stehen. Er sucht auch in den Ordnern darüber und darunter nach Daten des anderen Zugangs, gleich welcher Veranstaltung, damit alte Vorabdaten nicht unter einem freigegebenen Ordner liegen bleiben. Dokumente ohne `index.json` gelten dabei als Daten des anderen Zugangs, weil ihr Zugang nicht mehr zu erkennen ist. Beim Schreiben wird das noch einmal geprüft. Zwei verschiedene Freigabenamen für denselben Ordner erkennt das Programm nicht.

Geschrieben wird wie beim TV-Export etwa zwei Sekunden nach der letzten Änderung, in einem Arbeits-Thread, bei einem Fehler alle 30 Sekunden erneut. Eine geöffnete Kopie der Veranstaltungsdatei schreibt nicht, solange das Original noch da ist. Ausschalten hält das Schreiben an, die vorhandenen Dateien bleiben liegen, ebenso im alten Ordner, wenn ein anderer gewählt wird. Nach „Speichern unter“ schreibt die neue Datei nicht mehr, sie ist eine eigene Veranstaltung und braucht einen eigenen Ordner; das Programm weist darauf hin. Wer die Vorabdaten der Regie nicht mehr braucht, muss den Ordner selbst löschen.

## Dokumente

Das Format kennt drei Arten. `entries` ist die Startliste eines Turniers, `round` eine Runde von der Auslosung bis zum Ergebnis, `ranking` der Gesamtstand des Turniers. Der Zeitplan gehört nicht dazu, dafür gibt es `src/online`. Alle Felder beschreibt `src/feed/ergebnisdaten.schema.json` (JSON Schema 2020-12); ein Empfänger kann seine Prüfung darauf aufbauen. Felder, die er nicht kennt, soll er übergehen. Fehlt eine Angabe, fehlt auch ihr Feld.

Jedes Dokument hat eine Kennung aus Turnier und Runde: `t7` für das Turnier mit der Id 7, `t7.r2` für seine zweite Runde, `t7.s1` für die erste Stichrunde. Zusammen mit der Kennung der Veranstaltung und der Art ist sie eindeutig. Runden haben im Modell keine eigene Id, die Nummer ist ihre Stelle in `Turnier::runden`. Wird eine Runde zurückgenommen und neu angelegt, behält sie deshalb ihre Kennung und bekommt eine höhere Version.

Beispiel einer entschiedenen Vorrunde, auf zwei Paare gekürzt:

```json
{
  "format": 1,
  "event": "6f0c…",
  "stream": "b1d2…",
  "type": "round",
  "code": "t7.r1",
  "version": 4,
  "status": "official",
  "test": false,
  "created": "2027-03-13T14:35:10+01:00",
  "competition": { "title": "Hgr. A Standard", "category": "Standard", "date": "2027-03-13" },
  "round": { "name": "First round", "kind": "recall", "advance": 1 },
  "dances": [{ "name": "Waltz", "code": "W" }, { "name": "Tango", "code": "T" }],
  "heats": [[[11, 12]], [[11, 12]]],
  "judges": ["A", "B", "C"],
  "results": [
    {
      "number": 11, "sort": 1, "qualified": true, "total": 5,
      "entry": {
        "type": "couple", "name": "Max Muster / Erika Muster",
        "members": [{ "given": "Max", "family": "Muster" }, { "given": "Erika", "family": "Muster" }],
        "club": "TSC Beispiel", "nation": "GER"
      },
      "marks": [[1, 1, 0], [1, 1, 1]]
    },
    {
      "number": 12, "sort": 2, "rank": 2, "rankTo": 2, "qualified": false, "total": 1,
      "entry": {
        "type": "couple", "name": "John Doe / Jane Doe",
        "members": [{ "given": "John", "family": "Doe" }, { "given": "Jane", "family": "Doe" }],
        "club": "Dance Club", "nation": "USA"
      },
      "marks": [[0, 0, 1], [0, 0, 0]]
    }
  ]
}
```

`marks` ist nach Tanz und dann nach Wertungsrichter geordnet, wie in `dances` und `judges`. In der Endrunde stehen dort Plätze, `dancePlaces` nennt die Platzziffer je Tanz und `total` ihre Summe. `heats` enthält die Einteilung nach Tanz und Gruppe.

Die Art der Runde steht in `kind`: `recall` ist eine Kreuzrunde, `redance` eine Hoffnungsrunde, `general_look` eine Sichtungsrunde ohne Wertung, dazu kommen `final` und `danceoff`. Bei den letzten beiden nennt `scoring` das Verfahren: `skating`, `majority` (Formation nach TSO) oder `absolute`. Eine Stichrunde verweist mit `after` auf die Runde, deren Gleichstand sie auflöst.

Wer sich qualifiziert hat, trägt noch keinen Platz. Wer erst durch die Hoffnungsrunde muss, ist mit `redance` gekennzeichnet. Im `ranking` steht bei Paaren, die noch tanzen, `competing` statt eines Platzes, bei allen anderen mit `lastRound` die letzte getanzte Runde. Geteilte Plätze gibt `rank` mit `rankTo` als Bereich wieder, denn „7.–9.“ ist bei uns der Normalfall und `RankEqual` allein sagt nicht, wie viele Paare sich den Platz teilen. `sort` ist die Reihenfolge der Anzeige, nie ein Platz. Passt nach einer Korrektur die angelegte nächste Runde nicht mehr zu den Wertungen, gilt die korrigierte Runde so lange als offen: Ihre Paare stehen mit `competing` im `ranking`.

Bei DM, Deutschland-Cup und Rangliste werden vor dem Start keine Startnummern veröffentlicht: In `entries` steht dann `number` 0 und die Liste ist nach Namen geordnet.

Ausfälle erscheinen als `irm` mit `DNS`, `DNF` oder `DSQ`. Eine Aufgabe und eine Verletzung sind beide `DNF`. Gründe werden nie übertragen; das entspricht der Regel im HTML-Export.

Werden Turniere gemeinsam getanzt, gibt es Dokumente nur für das führende, `combinedWith` nennt die übrigen. `rank` ist der gemeinsame Platz. Bei jedem Paar steht in `origin` das Turnier, für das es gemeldet ist, und mit dem Endergebnis in `originRank` und `originRankTo` der Platz darin.

Namen stehen voll darin. Für Kurzformen sind `entry.nameShort` und `short` je Person vorgesehen, geschrieben werden sie noch nicht.

## Kreuze aus mehreren Runden

Zählen für Weiterkommen und Platz die Kreuze mehrerer Runden zusammen (Diamond Cup, 1. Zwischenrunde), steht die Summe in `combinedTotal`. `total` bleibt die Kreuzsumme dieser Runde und `advance` ihre Kreuzvorgabe. Geordnet ist nach `combinedTotal`. Fehlt das Feld, zählt nur diese Runde.

## Absolute Wertung

Jede Runde mit absoluter Wertung trägt `"scoring": "absolute"`, auch die Vorrunde; `advance` fehlt dort. `total` sind die Punkte mit drei Nachkommastellen nach Abzügen, mehr ist besser. In der Endrunde nennt `dancePoints` sie zusätzlich je Tanz, in Vor- und Zwischenrunden nicht. Wer vor der Runde zurückzieht oder disqualifiziert wird, hat keine Punkte. Einzeln getanzte Tänze sind in `dances` mit `solo` gekennzeichnet.

Eine Sichtung (TAF) vergibt Klassen, keine Plätze: Runde und `ranking` nennen je Starter `class`, `rank`, `total` und `dancePoints` fehlen. Geordnet sind sie nach Klasse und Startnummer, denn die Folge der Punkte ist intern. Im TV-Export steht die Klasse in der Spalte `rank`, `score` bleibt leer.

Das gilt für AJS 3.0. AJS 24 rechnet mit Kreuzen und Plätzen und steht deshalb wie eine gewöhnliche Runde im Dokument: in Vor- und Zwischenrunden mit `advance` und der Kreuzsumme, in der Endrunde mit `"scoring": "skating"`, Platzsumme und Tanzplätzen.

Noten der Wertungsrichter und Punkte je Komponente gehen in keinem Zugang hinaus, auch nicht an die Regie. Die WDSF erlaubt nur Platz und Punkte (Competition Rules E.8.6.3, Annahme AJS-A6). Die Punkte einer Vor- oder Zwischenrunde erscheinen mit der Folgerunde, wie auf den Webseiten. Die Videoausgabe ist strenger und zeigt sie nur im Finale.

## Formationen

`entry.type` ist `team`, `name` der Name der Formation; Tänzer und Trainer stehen nicht darin. Als Tanz steht `Performance`, `heats` enthält die Startfolge mit einer Formation je Gruppe.

Folgen auf die Vorrunde zwei Finals, entstehen zwei Dokumente mit `kind` `final`, benannt „A final“ und „B final“. `places` nennt den Platzbereich, um den getanzt wird, zum Beispiel `[1, 5]` und `[6, 8]`. In der Vorrunde steht bei jeder Formation in `next`, welches Finale sie tanzt; `qualified` ist nur für das Große Finale wahr. Für die Freigabe gelten beide Finals zusammen als eine offene Runde. Ist das Kleine gewertet, sieht es nur die Regie, und auch sie bekommt die Plätze erst, wenn beide gewertet sind.

## XML-Nachrichten

Der Schalter „Zusätzlich als XML-Nachrichten schreiben“ im Dialog gilt für beide Zugänge und ist ab Werk aus. Neben `t7.r1.round.json` liegt dann `t7.r1.round.xml` mit derselben Version. `index.json` nennt Namen und Prüfsumme unter `xml`. Wird nur dieser Schalter ausgeschaltet, löscht das Programm die Nachrichten wieder; wird das Schreiben ganz abgeschaltet, bleiben sie liegen wie alle anderen Dateien. Die Freigabe ist dieselbe wie beim JSON, eine Nachricht ändert sich nur zusammen mit ihrem Dokument.

Jede Runde wird zu `DT_RESULT`, der Gesamtstand zu `DT_RANKING`. Startlisten der Turniere, Zeitplan und Teilnehmerlisten gibt es nicht; die Grundlagen des ODF erlauben das, weil Namen auch im Ergebnis stehen. Andere Turnierarten als Standard und Latein haben keinen Code und deshalb keine Nachricht. Wird die Turnierart nachträglich so geändert, gilt die alte Nachricht als zurückgenommen.

`DocumentCode` hat 34 Zeichen. `STDOT7----------------RND1000100--` steht für Standard, Geschlecht offen, Turnier 7, erste Runde. Die Phase heißt nach der Stelle `RND1`, `RND2` und so weiter, die Endrunde `FNL-`, eine Stichrunde `TIE-`. Eine Zwischenrunde heißt nicht `SFNL`, weil erst mit der Endrunde feststeht, dass sie das Semifinale war, und die Kennung sich nicht mehr ändern darf. `CompetitionCode` sind die ersten 15 Zeichen der Kennung der Veranstaltung.

| JSON | `DT_RESULT` | `DT_RANKING` |
|---|---|---|
| `start_list` | `START_LIST` | |
| `live` | `LIVE` | `PARTIAL` |
| `unofficial` | `UNOFFICIAL` | `PROVISIONAL` |
| `official` | `OFFICIAL` | `OFFICIAL` |
| `withdrawn` | ohne Status und ohne `Competition` | ebenso |

Solange im Gesamtstand niemand einen Platz hat, fehlt `Competition` auch dort. Der ODF kennt kein Gegenstück zu `embargo`; der Ordner der Regie ist deshalb auch hier streng zu trennen. Testveranstaltungen tragen `FeedFlag="T"`. Ändert sich etwas, nachdem eine Fassung `OFFICIAL` war, steht in `Note` ein fester Hinweis ohne Grund.

Diese Werte hat das Programm selbst festgelegt, ein Empfänger muss sie kennen: `ResultType` ist `RECALLS`, `PLACES` oder `POINTS`. `QualificationMark` ist `Q` für weiter, `R` für die Hoffnungsrunde und `B` für das Kleine Finale. Je Tanz steht ein `ExtendedResult` mit `Code="DANCE"` und der Nummer des Tanzes in `Pos`, darin je Wertungsrichter eine `Extension` mit `Code="JUDGE"` und dem Buchstaben in `Pos`. In `ExtendedInfos` stehen `KIND`, `SCORING`, `ADVANCE`, `PLACES` und je Tanz `DANCE` mit den Gruppen als `HEAT`.

Bei einem Ausfall steht nur `IRM`, bis dahin erreichte Punkte nennt nur das JSON. Ein geteilter Platz ist `Rank` mit `RankEqual="Y"`; wie weit der Bereich reicht, steht nur im JSON. `Gender` ist Pflicht und immer `X`, also ohne Angabe. Fehlt die Nation, steht bei den Personen `XXX`. Die Codes der Starter bestehen aus Turnier und Startnummer (`T7N11`), Verbandsnummern gehen nicht hinaus.

Gegen die veröffentlichten Schemas für Paris 2024 und Milano Cortina 2026 (Entwurf 1.30, dort fehlt ein Typ und musste ergänzt werden) sind die Nachrichten aus `tst_feed` gültig. Die Schemas liegen wegen ihrer Lizenz nicht bei; mit `TZ_ODF_XSD=<Pfad zu odf2.xsd>` prüft `tst_feed` dagegen und braucht dafür `xmllint`. Ein Schema prüft nur den Aufbau, nicht die eigenen Codes.

Für vMix, OBS, Singular.live und CasparCG war kein Beleg zu finden, dass sie ODF unmittelbar lesen. vMix liest laut Hilfe CSV, XML und JSON als flache Liste mit einer Zeile je Paar. Wer dort eigene Grafiken füllen will, nimmt am ehesten den TV-Export (`src/tvexport`) mit seinen CSV-Dateien.

Für fertige Einblendungen in OBS und vMix braucht es keine dieser Dateien. Die Browserquelle der Videoausgabe liefert das Sendebild als Webseite mit Transparenz, siehe `videoausgabe.md`, Abschnitt „Browserquelle für OBS und vMix“.

## Was nicht enthalten ist

Ausgefallene Turniere haben keine Dokumente. Namen der Wertungsrichter gehen nirgends hinaus, auch wenn die Webseiten sie zeigen.

## Status und Freigabe

| Status | Bedeutung | Auslöser im Programm |
|---|---|---|
| `start_list` | Feld und Einteilung stehen, noch keine Wertung | Runde angelegt |
| `live` | Runde läuft oder ist noch nicht freigegeben | Beginn gemeldet oder erste Wertung |
| `unofficial` | Vollständig gewertet, noch nicht freigegeben | nur im Zugang für die Regie |
| `official` | Freigegeben | Folgerunde angelegt, beim Finale „Turnier abschließen“ |
| `withdrawn` | Dokument gilt nicht mehr, ohne Inhalt | Runde zurückgenommen, Turnier gelöscht |

Die Tabelle gilt für `round`. `entries` bleibt `start_list`, bis die erste Runde angelegt ist, und wird dann `official`. `ranking` beginnt mit der ersten Runde als `live` und wird mit dem Abschluss `official`.

Es gibt zwei Zugänge mit getrennten Ordnern und getrennten Zählern, in `index.json` als `access` mit `public` oder `director` benannt. Der öffentliche folgt denselben Regeln wie die Webseiten: Kreuze erst mit der Folgerunde, nach einer Hoffnungsrunde erst mit der Runde danach, Endergebnis erst mit dem Abschluss. Bis dahin bleibt der Status `live`, und auch die Versionsnummer steht still. Sonst ließe sich an ihr ablesen, dass das Ergebnis feststeht. Dasselbe gilt für eine Disqualifikation in der offenen Runde. Eine neue Fassung entsteht in der offenen Runde nur, wenn sich am Feld etwas ändert: durch einen Rückzug, eine andere Kreuzvorgabe oder nachgetragene Anwesenheit. Abgeschlossen ist ein Turnier hier nur, wenn es jemand abgeschlossen hat, auch wenn es ohne den geführten Ablauf über die freien Seiten lief; HTML-Export und TV-Export geben in diesem Fall schon die vollständige Endrunde frei. Eine Stichrunde verriete den Gleichstand schon durch ihre Existenz und erscheint öffentlich deshalb erst neben dem Endergebnis.

Der Zugang für die Regie liefert das Endergebnis schon als `unofficial`, damit die Siegerehrung vorbereitet werden kann. Er ist ab Werk aus. Der Dialog nennt, wer das Ergebnis damit vor dem Saal sieht. Jedes Dokument, das vom öffentlichen Stand abweicht, trägt `"embargo": true`.

Wird ein abgeschlossenes Turnier wieder geöffnet, geht der öffentliche Stand auf `live` ohne Plätze zurück. Ein Empfänger, der sein Bild an die Daten bindet, nimmt das Ergebnis damit selbst weg.

Die Freigaberegeln stehen in `src/kern/freigabe.h` und gelten für HTML-Export, TV-Export und diese Daten. Der Saalmonitor richtet sich nach dem Ablaufschritt und hat eigene Regeln, die Videoausgabe behält ihre Freigabe von Hand.

## Versionen und Neustart

Vor dem Schreiben bildet das Programm eine Prüfsumme über den freigegebenen Inhalt ohne Version und Zeit. Nur wenn sie sich geändert hat, steigt die Version um eins. Bloßes Speichern oder eine Änderung an einem anderen Turnier erzeugt keine neue Fassung.

Der Zähler liegt auf dem schreibenden Rechner im Datenordner des Programms und wird gespeichert, bevor die Dateien entstehen. Nach einem Absturz kann so eine Nummer fehlen, aber nie zweimal mit verschiedenem Inhalt vorkommen. Übernimmt im Mehrplatzbetrieb ein anderer Rechner, kennt er ihn nicht. Dafür gibt es `stream`: eine zufällige Kennung, die mit dem Zähler entsteht. Sieht der Empfänger eine neue, verwirft er seinen Bestand dieser Veranstaltung und übernimmt den vollständigen Satz, den das Programm nach jedem Start zuerst schreibt. Dasselbe geschieht, wenn der Zähler verloren oder beschädigt ist. Es soll nur der Hauptrechner schreiben. Einen verspätet zurückkehrenden alten Hauptrechner erkennt der Empfänger daran nicht, das bleibt Aufgabe der Rollenvergabe in `src/netz`.

## Dateien

Das Programm schreibt Dateien in einen Ordner, je Dokument eine, zum Beispiel `t7.r1.round.json`. Jede wird atomar ersetzt. In einem neuen Ordner steht zuerst eine `index.json` ohne Dokumente, damit der Zugang auch nach einem Abbruch zu erkennen ist. Nach den Dokumenten folgt `index.json` mit Kennung, Version, Status und Prüfsumme aller Dokumente; wer nur diese Datei beobachtet, bekommt alles mit. Eine Grafik im selben Netz braucht nicht mehr. Liest jemand genau zwischen zwei Schreibvorgängen, passt die Prüfsumme nicht zur Datei; dann kommt gleich eine neue `index.json`.

## Versand

Seit 2026-12-30 schickt das Programm die Dokumente auf Wunsch auch an einen Empfänger, mit oder ohne Ordner. Der Empfänger betreibt den Server und nennt Adresse und Schlüssel, das Programm schickt von sich aus. Abzurufen gibt es am Turnierrechner nichts. So überträgt auch der ODF seine Nachrichten (Foundation Principles 8.2).

Je Zugang gibt es eine Adresse. Das Format gilt für beide:

| | JSON | XML-Nachrichten |
|---|---|---|
| Aufruf | `POST`, ein Dokument je Aufruf | ebenso |
| `Content-Type` | `application/json; charset=utf-8` | `application/xml; charset=UTF-8` |
| Schlüssel | `Authorization: Bearer <Schlüssel>` | `X-API-KEY: <Schlüssel>` |
| Verpackung | keine | `Content-Encoding: gzip` |
| Lebenszeichen | `"type": "alive"` | `DT_KA` |
| Umfang | alle Dokumente | Runden und Gesamtstand in Standard und Latein |

Der Inhalt ist derselbe wie in den Dateien, mit derselben Version. `index.json` geht nicht hinaus. Welcher Zugang sendet, steht im Lebenszeichen unter `access`, abweichende Dokumente der Regie tragen wie immer `embargo`. In den XML-Nachrichten fehlt beides, dort unterscheidet nur die Adresse.

Die Antwort des Empfängers entscheidet, wie es weitergeht:

| Antwort | Folge |
|---|---|
| 2xx | angenommen, das nächste Dokument folgt |
| 400, 409, 413, 422 | dieses Dokument ist abgewiesen und kommt erst mit einer neuen Fassung wieder, die übrigen gehen weiter |
| alles andere, auch 401, 404 und Weiterleitungen, oder zehn Sekunden keine Antwort | dasselbe noch einmal nach 5, 5, 15 und dann alle 30 Sekunden |

Es ist immer nur ein Dokument unterwegs. Wartet eines noch, wenn eine neuere Fassung entsteht, geht nur die neuere hinaus. Nach dem Öffnen der Veranstaltung und nach „OK“ im Dialog kommt der volle Satz; was der Empfänger schon hat, erkennt er an `stream`, `code` und `version`. Ein Dokument kann doppelt ankommen, wenn nur die Antwort verloren ging. Geht 30 Sekunden nichts hinaus, folgt ein Lebenszeichen. Ein Empfänger, der es nicht kennt, darf es mit 400 abweisen.

Verlangt wird `https`, Weiterleitungen befolgt das Programm nicht. `http` geht nur auf demselben Rechner. Der Schlüssel liegt im Schlüsselspeicher des Betriebssystems, abgelegt unter Adresse, Veranstaltung und Zugang, nie in den Einstellungen oder der Veranstaltungsdatei. Beide Zugänge an dieselbe Adresse lehnt der Dialog ab.

Gesendet wird nur vom Hauptrechner und nicht aus einer Kopie. Beim Schließen wartet das Programm je Zugang höchstens fünf Sekunden auf offene Dokumente. Bei einer Störung wartet es nur den laufenden Versuch ab und holt den Rest nach, wenn die Veranstaltung wieder geöffnet wird. Der Turnierablauf wartet nie auf den Empfänger, und ein stockender Ordner hält den Versand nicht auf.

Vom olympischen Weg fehlen die Nachrichten zu Beginn und Ende eines Wettkampftags (`DT_LOCAL_ON`, `DT_LOCAL_OFF`) und ein Dienst zum Nachfordern. Wer etwas verpasst hat, bekommt mit „OK“ im Dialog den vollen Satz.

Ausprobieren lässt es sich ohne Empfänger: `feed_testserver` aus dem Bauordner nimmt unter `http://localhost:8096/ergebnisse` mit dem Schlüssel `test` alles an und schreibt je Eingang eine Zeile; mit einem Ordner als drittem Wert legt er die Inhalte dort ab. Mit einem echten Empfänger ist noch nichts erprobt.

## Datenschutz

Übertragen werden Namen, Verein, Nation, Startnummer und Ausfälle ohne Grund. Geburtsdaten, Verbandsnummern und Kontaktangaben nie. Einzelwertungen je Wertungsrichter sind ein eigener Schalter; im Dokument steht der Buchstabe, nie der Name. Die offene Frage zur Einwilligung aus `offene-punkte.md` gilt hier ebenso. Im Testmodus steht `test` auf `true`, damit Probedaten nicht als echtes Ergebnis auf Sendung gehen.

## Lizenz des ODF

Die Unterlagen dürfen laut ihrer Lizenz benutzt werden, um ähnliche Standards für andere Veranstaltungen zu entwickeln. Ein abgeleitetes Werk muss dem IOC kostenlos überlassen werden und dessen Copyright-Vermerk samt Lizenztext tragen, und das IOC erhält daran Nutzungsrechte. Namen und Marken des IOC brauchen eine schriftliche Erlaubnis. Es gilt Schweizer Recht.

Ob ein Programm, das Nachrichten in diesem Aufbau schreibt, schon ein abgeleitetes Werk ist, sagt der Text nicht. Die oben festgelegten Codes für Standard und Latein könnten eines sein. Ungeklärt ist auch, wie sich die Pflichten mit der EUPL des Programms vertragen. Die Startseite verweist zusätzlich auf Nutzungsbedingungen („ODF Terms of Use Agreement“), die nicht aufzufinden waren. Vor einer Veröffentlichung der XML-Nachrichten sollte jemand mit Fachkenntnis das prüfen oder beim IOC anfragen.

Bis dahin gilt: Die Oberfläche nennt weder „ODF“ noch das IOC, und Texte, Tabellen und Schemas aus den Unterlagen liegen nicht im Repository. Für das JSON-Format stellt sich die Frage nicht in dieser Form, es hat eigene Feldnamen und eine eigene Gliederung.

## Reihenfolge der Umsetzung

Stufe 0 bis 3 sind erledigt. Der Code liegt in `src/feed`: `feed.*` liest als reine Funktion das Modell, `feedstand.*` führt die Versionen und schreibt die Dateien, `feedsender.*` verschickt sie, `src/app/feedausgabe.*` stößt alles an. `tst_feed` spielt ein Turnier mit Korrektur, Disqualifikation, geteiltem Platz, Stichrunde und Wiederöffnen durch, dazu Formationen mit zwei Finals und die absolute Wertung, und prüft jedes Dokument gegen das Schema. `tst_feedsender` prüft den Versand gegen den Nachbau eines Empfängers (`feedempfaenger.*`). `tst_feedausgabe` prüft Neustart, verlorenen Zähler, Kopie und die Trennung der Ordner im Dialog. `tests/behave/zertifizierung/ablauf/ergebnisdaten.feature` fährt ein Turnier im echten Hauptfenster und liest die Ordner wie eine Grafik.

`src/feed/odf.*` setzt die Dokumente in XML um. Eine Anpassung an das Format des WDSF-Medienteams (Anforderung 44 in `anforderungen-wdsf.md`) käme zuletzt und nur auf Bestellung.

## Zu entscheiden

Offen ist, mit welchem Programm der Livestream die Daten liest. Mit einem Empfänger ist noch nichts erprobt, Änderungen am Format sind bis dahin billig. Beim WDSF-Medienteam wäre zu klären, ob es ein eigenes Format vorgibt.

Der Nutzer hat am 2026-12-29 entschieden, das Endergebnis im TV-Export bis zum Abschluss zu sperren. Braucht eine Sendergrafik es früher, kann sie die Ergebnisdaten für die Regie lesen, oder der Export bekommt denselben Schalter.

## Quellen

- ODF Foundation Principles, R-SOG-2024 FND V2.3, 23. Februar 2024 (Kopf 3.3.2, Hinweis 6.12, Status 6.13, Übertragung 8, Codes 10.3)
- ODF General Messages Interface Document, OWG2026-GEN-4.6, 10. Dezember 2025 (`DT_RESULT` 2.1.6, `DT_RANKING` 2.1.18)
- ODF Figure Skating Data Dictionary, OWG2026-FSK-1.3, 31. Juli 2025 (Paare und Wertungen je Preisrichter)
- Olympic Movement Sport and Discipline Technology Codes 2.7, 2. Juli 2026 (`STD`, `LAT` in 2.5)
- Schemas: [Paris 2024](https://odf.olympictech.org/2024-Paris/schema/ODF-Schema.zip), [Milano Cortina 2026](https://odf.olympictech.org/2026-MiCo/schema/odf-schema.zip)
- [vMix 28, Data Sources](https://1.vmix.com/help28/DataSourcesTypes.html)
- [ODF Breaking Data Dictionary](https://odf.olympictech.org/2024-Paris/OG/PDF/ODF_BKG_Data_Dictionary.pdf), SOG-2024-BKG-1.4, 19. April 2024
- [ODF Artistic Gymnastics Data Dictionary](https://odf.olympictech.org/2024-Paris/OG/PDF/ODF_GAR_Data_Dictionary.pdf), SOG-2024-GAR-3.3

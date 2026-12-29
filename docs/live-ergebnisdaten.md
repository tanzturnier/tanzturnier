# Konzept Live-Ergebnisdaten für Grafik und Medien

Stand: 2026-12-29. Entwurf, nichts davon ist gebaut.

Fernsehgrafik, Livestream und Medien sollen Startlisten, Rundenergebnisse und Endergebnisse maschinenlesbar bekommen und dabei erkennen, ob ein Stand vorläufig ist, ob er freigegeben ist und ob er einen früheren ersetzt. Vorbild ist der Olympic Data Feed (ODF) des IOC. Übernommen werden seine Grundgedanken, nicht sein Format.

## Was der ODF vormacht

Eine ODF-Nachricht hat einen Kopf mit Art, Kennung, Versionsnummer, Status und Zeitstempel. Ändert sich etwas, geht die ganze Nachricht mit höherer Version erneut hinaus. Der Empfänger muss also nie Einzeländerungen zusammensetzen. Genauso arbeitet bei uns schon die Schnittstelle zum Online-Tool (`online-tool.md`).

Für Breaking gibt es ein eigenes Datenwörterbuch, Fassung SOG-2024-BKG-1.4 vom 19. April 2024. `DT_RESULT` trägt dort Startliste und Ergebnis einer Begegnung in einer Nachricht und durchläuft die Status `START_LIST`, `LIVE` und `OFFICIAL`. Wertungen stehen je Wertungsrichter (A, B, …), Runde und Kriterium einzeln darin. Das Turnen (SOG-2024-GAR-3.3) liefert das Muster für Ranglisten: `Rank` mit `RankEqual` bei geteiltem Platz, daneben `SortOrder` als lückenlose Anzeigereihenfolge und `QualificationMark` für das Weiterkommen.

Beides hilft beim Entwurf, passt aber nicht unverändert. Kreuzrunden, Skating mit Platzziffern je Tanz und Stichrunden kommen in keinem der beiden Wörterbücher vor. Ein „ODF für Standard und Latein“ müssten wir erfinden, und kein Empfänger könnte es ohne Anpassung lesen.

## Entscheidungsvorschlag

Wir bauen ein eigenes, kleines JSON-Format mit englischen Feldnamen und legen es als Dateien ab. Die Übertragung per HTTP kommt danach. Eine ODF-Ausgabe entsteht erst, wenn ein Abnehmer sie verlangt und sein Wörterbuch vorlegt; sie wäre dann eine Umsetzung aus demselben Zwischenstand.

JSON, weil das Programm es für ESV, WDSF und Online-Tool ohnehin schreibt. Englisch, weil die Empfänger bei internationalen Turnieren sitzen.

Das bisherige CSV/XML in `src/tvexport` bleibt für die Sendergrafik, die es liest. Es muss vorher repariert werden.

## Mängel im heutigen TV-Export

Die folgenden Punkte stammen aus dem Lesen des Codes, nicht aus einem Versuch mit einer echten Sendergrafik.

Der schwerste betrifft die Geheimhaltung. `Hauptfenster` ruft `exportiereTv` nach dem Schritt „Endrundenergebnis“ auf, also vor der Siegerehrung. `planeTurnier` schreibt `final/results.csv`, sobald die Endrunde auswertbar ist, und auch `overall/data.csv` und `current/data.csv` enthalten dann die Plätze. HTML-Export und Saalmonitor halten sie bis „Turnier abschließen“ zurück. Wer die Dateien ungeprüft anzeigt, verrät den Sieger.

Korrekturen lösen keinen neuen Export aus, anders als bei den Webseiten. Nach „Zurück“ oder „Turnier wieder öffnen“ bleibt der alte Stand liegen, auch eine `results.csv`, die nicht mehr gilt.

Bei absoluter Wertung hält `Ergebniszeile::kreuze` Tausendstel. `standDatei` schreibt den Wert ohne Umrechnung in `score`, er ist damit tausendfach zu groß.

Geschrieben wird im Thread der Oberfläche. Liegt der Ordner auf einem Netzlaufwerk, das gerade nicht antwortet, steht das Programm. Außerdem lässt sich der Export über das Menü nicht mehr abschalten, sobald ein Ordner gewählt ist.

## Dokumente

Das Format kennt drei Arten. `entries` ist die Startliste eines Turniers, `round` eine Runde von der Auslosung bis zum Ergebnis, `ranking` der Gesamtstand des Turniers. Der Zeitplan gehört nicht dazu, dafür gibt es `src/online`.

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
  "competition": { "title": "Hgr. A Standard", "category": "Standard" },
  "round": { "name": "First round", "kind": "recall", "advance": 1 },
  "dances": ["SW", "TG"],
  "judges": ["A", "B", "C"],
  "results": [
    {
      "number": 11, "sort": 1, "qualified": true, "total": 5,
      "entry": { "type": "couple", "names": ["Max Muster", "Erika Muster"], "club": "TSC Beispiel", "nation": "GER" },
      "marks": [[1, 1, 0], [1, 1, 1]]
    },
    {
      "number": 12, "sort": 2, "rank": 2, "rankTo": 2, "qualified": false, "total": 1,
      "entry": { "type": "couple", "names": ["John Doe", "Jane Doe"], "club": "Dance Club", "nation": "USA" },
      "marks": [[0, 0, 1], [0, 0, 0]]
    }
  ]
}
```

`marks` ist nach Tanz und dann nach Wertungsrichter geordnet, wie in `dances` und `judges`. In der Endrunde stehen dort Plätze, und `dancePlaces` nennt die Platzziffer je Tanz. Bei absoluter Wertung steht statt `total` das Feld `points` als Dezimalzahl. `kind` ist `recall`, `final` oder `danceoff`, dazu kommt `scoring` mit `skating` oder `absolute`, wenn es keine Kreuzrunde ist. Wer sich qualifiziert hat, trägt noch keinen Platz. Geteilte Plätze gibt `rank` mit `rankTo` als Bereich wieder, denn „7.–9.“ ist bei uns der Normalfall und `RankEqual` allein sagt nicht, wie viele Paare sich den Platz teilen.

Ausfälle erscheinen als `irm` mit `DNS`, `DNF` oder `DSQ`. Gründe und das Wort „Verletzung“ werden nie übertragen; das entspricht der Regel im HTML-Export.

## Status und Freigabe

| Status | Bedeutung | Auslöser im Programm |
|---|---|---|
| `start_list` | Feld und Einteilung stehen, noch keine Wertung | Runde angelegt |
| `live` | Runde läuft oder ist noch nicht freigegeben | Beginn gemeldet oder erste Wertung |
| `unofficial` | Vollständig gewertet, noch nicht freigegeben | nur im Zugang für die Regie |
| `official` | Freigegeben | Folgerunde angelegt, beim Finale „Turnier abschließen“ |
| `withdrawn` | Dokument gilt nicht mehr, ohne Inhalt | Runde zurückgenommen, Turnier gelöscht |

Es gibt zwei Zugänge mit getrennten Zielen. Der öffentliche folgt denselben Regeln wie die Webseiten: Kreuze erst mit der Folgerunde, nach einer Hoffnungsrunde erst mit der Runde danach, Endergebnis erst mit dem Abschluss. Bis dahin bleibt der Status `live`, und auch die Versionsnummer steht still. Sonst ließe sich an ihr ablesen, dass das Ergebnis feststeht.

Der Zugang für die Regie liefert das Endergebnis schon als `unofficial`, damit die Siegerehrung vorbereitet werden kann. Er ist ab Werk aus. Beim Einschalten nennt der Dialog, wer das Ergebnis damit vor dem Saal sieht. Jedes solche Dokument trägt `"embargo": true`.

Wird ein abgeschlossenes Turnier wieder geöffnet, geht der öffentliche Stand auf `live` ohne Plätze zurück. Ein Empfänger, der sein Bild an die Daten bindet, nimmt das Ergebnis damit selbst weg.

Die Freigaberegeln stehen heute in `Exporter::lage()` und `rundeEntschieden()` in `src/html/htmlexport.cpp`, ähnlich noch einmal beim Saalmonitor. Eine dritte Kopie wäre der sichere Weg zu Abweichungen. Der erste Umbauschritt zieht sie deshalb als reine Funktion nach `src/kern/freigabe.h`, die der HTML-Export, der TV-Export und die neuen Daten gemeinsam benutzen. Die Videoausgabe behält ihre Freigabe von Hand.

## Versionen und Neustart

Vor dem Senden bildet das Programm eine Prüfsumme über den freigegebenen Inhalt ohne Version und Zeit. Nur wenn sie sich geändert hat, steigt die Version um eins. Bloßes Speichern oder eine Änderung an einem anderen Turnier erzeugt keine neue Fassung.

Der Zähler liegt auf dem sendenden Rechner, wie die übrigen Exporteinstellungen. Übernimmt im Mehrplatzbetrieb ein anderer Rechner, kennt er ihn nicht. Dafür gibt es `stream`: eine zufällige Kennung, die mit dem Zähler entsteht. Sieht der Empfänger eine neue, verwirft er seinen Bestand dieser Veranstaltung und übernimmt den vollständigen Satz, den das Programm nach jedem Start zuerst schickt. Es sendet nur der Hauptrechner. Einen verspätet zurückkehrenden alten Hauptrechner erkennt der Empfänger daran nicht, das bleibt Aufgabe der Rollenvergabe in `src/netz`.

## Übertragung

In der ersten Ausbaustufe schreibt das Programm Dateien in einen Ordner, je Dokument eine, zum Beispiel `t7.r1.round.json`. Jede wird atomar ersetzt. Danach folgt `index.json` mit Kennung, Version, Status und Prüfsumme aller Dokumente; wer nur diese Datei beobachtet, bekommt alles mit. Eine Grafik im selben Netz braucht nicht mehr.

Danach kommt der Versand per HTTPS. Das Programm schickt jedes geänderte Dokument mit `POST` an eine eingestellte Adresse, den Schlüssel im Kopf `Authorization`. Wiederholung mit wachsendem Abstand, keine Weiterleitungen, Schlüssel nur im Geheimspeicher: Das alles kann `OnlineSender` bereits und lässt sich übernehmen. Wartet ein Dokument noch, wenn eine neuere Fassung entsteht, geht nur die neuere hinaus. Alle 30 Sekunden meldet ein Lebenszeichen, dass die Verbindung steht. Der Turnierablauf wartet in keinem Fall auf den Empfänger.

## Datenschutz

Übertragen werden Namen, Verein, Nation und Startnummer. Geburtsdaten, Verbandsnummern und Kontaktangaben nie. Einzelwertungen je Wertungsrichter sind ein eigener Schalter; der Buchstabe steht im Dokument, der Name dazu nur, wenn auch die Webseiten ihn zeigen. Die offene Frage zur Einwilligung aus `offene-punkte.md` gilt hier ebenso. Im Testmodus steht `test` auf `true`, damit Probedaten nicht als echtes Ergebnis auf Sendung gehen.

## Lizenz des ODF

Die Grundlagen des ODF dürfen laut ihrer Lizenz benutzt werden, um ähnliche Standards für andere Veranstaltungen zu entwickeln. Ein abgeleitetes Werk muss dem IOC kostenlos überlassen werden und dessen Copyright-Vermerk tragen, und das IOC erhält daran Nutzungsrechte. Namen und Marken des IOC brauchen eine schriftliche Erlaubnis. Wie sich das mit der EUPL des Programms verträgt, ist ungeklärt.

Der Vorschlag umgeht die Frage nach Möglichkeit: eigene Feldnamen, eigene Gliederung, keine übernommenen Tabellen oder Texte, kein „ODF“ im Namen der Funktion. Ob das rechtlich genügt, müsste vor einer Veröffentlichung jemand mit Fachkenntnis beurteilen. Vor einer echten ODF-Ausgabe ist diese Prüfung zwingend.

## Reihenfolge der Umsetzung

Stufe 0 behebt die Mängel am vorhandenen TV-Export und zieht die Freigaberegeln in den Kern. Sie lohnt sich auch, wenn der Rest nie gebaut wird. Fertig ist sie, wenn ein Test belegt, dass vor dem Abschluss kein Platz aus der Endrunde in irgendeiner Datei steht und nach dem Wiederöffnen keine alte `results.csv` übrig bleibt.

Stufe 1 bringt die drei Dokumente als Dateien, zunächst für Kreuzrunden, Skating und Stichrunden im Einzelturnier. Neu ist dafür `src/feed` mit einer reinen Funktion, die das Modell liest, und einem Zustand für die Versionen. Geprüft wird mit einem Turnierdurchlauf samt Korrektur, Disqualifikation und geteiltem Platz, dazu ein JSON-Schema, das auch der Empfänger verwenden kann.

Absolute Wertung und Formationen mit parallelen Finals folgen als Stufe 2, der HTTPS-Versand mit einem Testempfänger nach dem Muster von `online_testserver` als Stufe 3. Eine Anpassung an ODF oder an das Format des WDSF-Medienteams (Anforderung 44 in `anforderungen-wdsf.md`) käme zuletzt und nur auf Bestellung.

## Zu entscheiden

Offen ist, wer die Daten als Erster abnimmt. Ohne einen Empfänger, der mitprüft, sollte nach Stufe 0 Schluss sein. Mit dem WDSF-Medienteam wäre vor Stufe 1 zu klären, ob es ein eigenes Format vorgibt.

Zu entscheiden ist auch, ob die heutige Sendergrafik das Endergebnis vor der Siegerehrung braucht. Falls ja, bekommt der alte Export in Stufe 0 denselben Schalter für die Regie, sonst wird er schlicht gesperrt.

## Quellen

- [ODF Foundation Principles](https://odf.olympictech.org/2024-Paris/general/HTML/foundation/Foundation_Principles_body.htm), R-SOG-2024 FND V2.2, 16. Juni 2023
- [ODF General Messages Interface Document](https://odf.olympictech.org/2024-Paris/general/PDF/ODF_GEN_R-SOG-2024-GEN.pdf), SOG-2024-GEN-3.7, 23. Februar 2024
- [ODF Breaking Data Dictionary](https://odf.olympictech.org/2024-Paris/OG/PDF/ODF_BKG_Data_Dictionary.pdf), SOG-2024-BKG-1.4, 19. April 2024
- [ODF Artistic Gymnastics Data Dictionary](https://odf.olympictech.org/2024-Paris/OG/PDF/ODF_GAR_Data_Dictionary.pdf), SOG-2024-GAR-3.3

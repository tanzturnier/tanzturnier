# KI-Assistent

Ein KI-Programm wie Claude Desktop kann sich mit Tanzturnier verbinden und Videovorlagen vorbereiten. Sie beschreiben dort in eigenen Worten, wie die Einblendungen aussehen sollen. Der Assistent baut daraus einen Vorschlag, und Sie entscheiden in Tanzturnier, ob er übernommen wird. Ab Werk ist das ausgeschaltet. Wer es nicht einschaltet, merkt davon nichts.

## Was der Assistent sieht und darf

Lesen kann er die Videovorlagen der Veranstaltung und die mitgelieferten: Farben, Schriften, Lage und Größe der Teile. Den Namen Ihrer Vorlagen und eigene feste Texte darin zeigt Tanzturnier nicht, dort steht für ihn „[Text 1]“; es könnten Personen gemeint sein. Gibt es mehrere Vorlagen, sagen Sie ihm deshalb, die wievielte in der Liste Sie meinen. Namen, Startnummern, Vereine, Lizenzen, Wertungen und Ergebnisse gibt Tanzturnier nicht heraus. Vorschaubilder zeichnet das Programm mit erfundenen Paaren.

Logos und Bilder erscheinen in der Vorschau des Assistenten als graues Feld. Mit dem Haken „Logos und Bilder der Vorlagen zeigen“ sieht er sie wirklich. Das hilft ihm, Farben auf das Logo abzustimmen, schickt das Bild samt Schriftzug aber auch an den Anbieter des KI-Programms.

Ändern kann er nur seine eigenen Vorschläge. Die liegen neben der Veranstaltung in einer Datei mit der Endung `.assistent` und wirken sich auf nichts aus, bis Sie sie übernehmen. Auf Sendung schalten kann er nicht. Wertungen, Auslosung und Ergebnisse sind im Programm fest gesperrt; keine Einstellung hebt das auf.

Was der Assistent liest, geht in der Regel über das Internet an den Anbieter des KI-Programms. Tanzturnier berechnet nichts dafür. Ob das KI-Programm etwas kostet, hängt von Ihrem Konto dort ab.

## Einrichten

Öffnen Sie „Hilfe → KI-Assistent …“ und setzen Sie den Haken „KI-Assistent erlauben“. Klicken Sie darunter auf „Mit Claude Desktop verbinden …“ und bestätigen Sie. Tanzturnier ergänzt einen Eintrag in der Einstellungsdatei von Claude und legt vorher eine Kopie der Datei an.

Claude liest die Einstellung nur beim Start. Beenden Sie es deshalb vollständig, unter Windows über das Symbol neben der Uhr, am Mac mit Befehl und Q, und öffnen Sie es wieder. Sobald Claude auf Tanzturnier zugreift, fragt das Programm: „Ein KI-Programm möchte sich verbinden.“ Haben Sie Claude gerade gestartet, wählen Sie „Zulassen“. Die Freigabe gilt, bis Sie Tanzturnier beenden oder die Verbindung trennen.

Für Claude Code und andere KI-Programme steht der nötige Eintrag im selben Fenster unter „Anderes KI-Programm“.

## Eine Vorlage bestellen

Schreiben Sie in Claude zum Beispiel: „Mach mir eine Videovorlage für Tanzturnier. Unsere Farben sind Rot und Weiß, Logo rechts, Name größer.“ Der Assistent legt eine Kopie einer vorhandenen Vorlage an, ändert sie, prüft sie auf Mängel und sieht sich Vorschaubilder an, auch mit sehr langen Namen. Bitten Sie ruhig um Änderungen, bis es passt.

Der Vorschlag steht in Tanzturnier unter „Hilfe → Vorschläge des Assistenten …“; unten in der Leiste erscheint ein Hinweis. Links sehen Sie die Vorschläge, rechts jede betroffene Einblendung vorher und nachher. „Mit sehr langen Namen zeigen“ macht sichtbar, ob Texte zu klein werden. Ihr Logo setzen Sie mit „Logo wählen …“ selbst ein, der Assistent kann keine Bilddateien liefern.

Mit „Übernehmen“ kommt die Vorlage in die Veranstaltung. Die Zuschauer sehen weiter das bisherige Aussehen, bis Sie in der Videoausgabe unter „Vorlage“ die neue wählen. „Übernehmen und im Editor öffnen“ führt gleich zur Weiterarbeit von Hand, wie bei jeder eigenen Vorlage (`docs/videoausgabe.md`). „Rückgängig“ nimmt die Vorlage wieder heraus, solange Sie sie nicht geändert oder gewählt haben. Beides hält das Programm als „durch Assistent“ fest: Es steht im Fenster der Vorschläge unter „Protokoll“ und in der Veranstaltungsdatei, nicht in der ESV-Datei.

## Wenn etwas nicht geht

Fragt Tanzturnier nicht nach, ist Claude meist noch im Hintergrund gelaufen: ganz beenden und neu öffnen. Haben Sie versehentlich abgelehnt, klicken Sie in „Hilfe → KI-Assistent …“ auf „Verbindungen wieder erlauben“. Während einer Sendung zeichnet Tanzturnier Vorschaubilder nur kleiner und langsamer, damit die Videoausgabe nicht stockt. Auf einem Arbeitsplatz, der nur Ansicht hat, lassen sich Vorschläge nicht übernehmen.

Zum Abschalten genügt es, den Haken „KI-Assistent erlauben“ zu entfernen. „Aus Claude Desktop entfernen“ nimmt auch den Eintrag dort zurück und löscht die angelegte Kopie. Unter Windows sollte Claude beendet sein, bevor Sie Tanzturnier von Hand neu installieren oder entfernen, weil es das Programm sonst offen hält. Updates aus dem Programm heraus kümmern sich selbst darum.

## Für Entwickler

Das KI-Programm startet `tanzturnier --assistent`. Dieser kleine Prozess spricht MCP über Standardein- und -ausgabe (Fassungen 2026-07-28, 2025-11-25 und 2025-06-18) und reicht Aufrufe über einen lokalen Sockel an das laufende Programm weiter. Entscheidung, Rechte und Werkzeugliste stehen in ADR-37 (`docs/architektur/arc42.md`), der Quelltext in `src/assistent` und `src/app/assistent*`.

Protokoll und Freigabe prüft `tst_assistent`, die Werkzeuge der Selbsttest:

```bash
TANZTURNIER_SELBSTTEST_TEIL=assistent tanzturnier --selbsttest
```

Für einen Durchlauf mit einem echten MCP-Client gibt es einen Prüfstand. Er öffnet eine Beispielveranstaltung mit Kunstnamen und lässt Verbindungen ohne Rückfrage zu, aber nur, wenn `TANZTURNIER_ASSISTENT_ORT` auf einen eigenen Ordner für den Sockel zeigt:

```bash
TANZTURNIER_ASSISTENT_ORT=/tmp/ort tanzturnier --assistent-pruefstand /tmp/pruefstand
```

Der Client startet dann mit derselben Variablen `tanzturnier --assistent`.

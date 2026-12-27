# KI-Assistent

Ein KI-Programm wie Claude Desktop oder die ChatGPT-App kann sich mit Tanzturnier verbinden. Es beantwortet Fragen zur Bedienung, sieht nach, warum es in einem Turnier nicht weitergeht, und bereitet Videovorlagen vor. Vorschläge übernehmen nur Sie, in Tanzturnier. Ab Werk ist das ausgeschaltet. Wer es nicht einschaltet, merkt davon nichts.

## Was der Assistent sieht und darf

Lesen kann er die Videovorlagen der Veranstaltung und die mitgelieferten: Farben, Schriften, Lage und Größe der Teile. Den Namen Ihrer Vorlagen und eigene feste Texte darin zeigt Tanzturnier nicht, dort steht für ihn „[Text 1]“; es könnten Personen gemeint sein. Gibt es mehrere Vorlagen, sagen Sie ihm deshalb, die wievielte in der Liste Sie meinen. Namen, Startnummern, Vereine, Lizenzen, Wertungen und Plätze gibt Tanzturnier nicht heraus. Vorschaubilder zeichnet das Programm mit erfundenen Paaren.

Haben Sie „Fragen zur Bedienung und zum Stand“ freigegeben, liest er dazu die mitgelieferte Anleitung und den Stand der Turniere: Startgruppe, Klasse, Turnierart und -form, Regelwerk, Beginn, Schritt, Runde, wie viele Paare anwesend oder Zettel erfasst sind und wie viele weiterkommen. Dazu kommen die Zahl der Wertungsrichter, die Programmversion und ob dieser Rechner im Netz bereitstellt. Bei weniger als sechs Paaren fehlt die Zahl der Anwesenden, sonst ließe sich mit der Startliste erraten, wer fehlt. Den Titel eines Turniers sieht er nicht, weil dort Namen stehen können. Von den Meldungen des Programms bekommt er nur die, die Tanzturnier dafür freigegeben hat, mit „[ausgeblendet]“ an der Stelle von Namen und Nummern. Hinweise zu einzelnen Paaren, zu Disqualifikationen und zu geteilten Plätzen bekommt er nicht oder nur als allgemeine Aufforderung, etwa dass über eine Stichrunde zu entscheiden ist. Daraus und aus Hinweisen zur Kreuzgleichheit lässt sich ablesen, dass es einen Gleichstand gibt, nicht zwischen wem. Ebenso sieht er, dass ein Zettel eine falsche Zahl von Kreuzen hat, nicht wessen Zettel. Auf Ihrem Bildschirm steht immer die ganze Meldung.

Ganz ohne Rückschluss geht es nicht: Startgruppe, Klasse und Beginn stehen meist auch in einem veröffentlichten Zeitplan. Wer beides vergleicht, erkennt die Veranstaltung.

Auch Geräte, Rechner, WLANs und Adressen bekommt er nur als Nummer.

Logos und Bilder erscheinen in der Vorschau des Assistenten als graues Feld. Mit dem Haken „Logos und Bilder der Vorlagen zeigen“ sieht er sie wirklich. Das hilft ihm, Farben auf das Logo abzustimmen, schickt das Bild samt Schriftzug aber auch an den Anbieter des KI-Programms.

Ändern kann er nur seine eigenen Vorschläge. Die liegen neben der Veranstaltung in einer Datei mit der Endung `.assistent` und wirken sich auf nichts aus, bis Sie sie übernehmen. Auf Sendung schalten kann er nicht. Wertungen, Auslosung und Ergebnisse sind im Programm fest gesperrt; keine Einstellung hebt das auf.

Was der Assistent liest, geht in der Regel über das Internet an den Anbieter des KI-Programms. Tanzturnier berechnet nichts dafür. Ob das KI-Programm etwas kostet, hängt von Ihrem Konto dort ab.

## Einrichten

Sie brauchen ein KI-Programm auf diesem Rechner, zum Beispiel Claude Desktop (claude.ai/download) oder die ChatGPT-App (siehe unten), ein Konto beim Anbieter und Internet. Richten Sie es am besten vor dem Turniertag ein und stellen Sie eine Probefrage.

Öffnen Sie „Hilfe → KI-Assistent …“ und setzen Sie den Haken „KI-Assistent erlauben“. Darunter wählen Sie, wobei er helfen darf. Die Videoeinblendungen sind vorgewählt; Fragen zur Bedienung und zum Stand geben Sie dort eigens frei, sonst sieht der Assistent davon nichts. Klicken Sie dann auf „Mit Claude Desktop verbinden …“ und bestätigen Sie. Tanzturnier ergänzt einen Eintrag in der Einstellungsdatei von Claude und legt vorher eine Kopie der Datei an.

Claude liest die Einstellung nur beim Start. Beenden Sie es deshalb vollständig, unter Windows mit der rechten Maustaste auf dem Symbol neben der Uhr (eventuell hinter dem kleinen Pfeil), am Mac mit Befehl und Q, und öffnen Sie es wieder. Sobald Claude auf Tanzturnier zugreift, fragt das Programm: „Ein KI-Programm möchte sich verbinden.“ Haben Sie Claude gerade gestartet, wählen Sie „Zulassen“. Eingerichtet wird nur einmal. Die Freigabe gilt aber nur, bis Sie Tanzturnier beenden oder die Verbindung trennen; danach fragt das Programm wieder, und Sie wählen wieder „Zulassen“.

Für Claude Code und andere KI-Programme steht der nötige Eintrag im selben Fenster unter „Anderes KI-Programm“.

## Mit ChatGPT verbinden

Das geht nur mit der ChatGPT-App auf diesem Rechner (Windows, macOS, Linux). ChatGPT im Browser und auf dem Handy kann Tanzturnier nicht erreichen. Installieren Sie die App, melden Sie sich dort an und klicken Sie in „Hilfe → KI-Assistent …“ auf „Mit ChatGPT verbinden …“. Tanzturnier ergänzt den Eintrag „tanzturnier“ in der Datei `config.toml` im Ordner `.codex` Ihres Benutzerordners und legt vorher eine Kopie an. Alles andere darin bleibt Zeichen für Zeichen, wie es war. Codex auf demselben Rechner nutzt dieselbe Datei und kennt Tanzturnier danach auch.

Beenden Sie die ChatGPT-App danach ganz, unter Windows und Linux mit Strg und Q, am Mac mit Befehl und Q, und öffnen Sie sie neu. Nur das Fenster zu schließen genügt oft nicht. Die Rückfrage „Ein KI-Programm möchte sich verbinden.“ kommt mitunter erst, wenn Sie ChatGPT etwas zu Tanzturnier fragen. Sieht ChatGPT nach „Zulassen“ oder nach einer geänderten Freigabe nicht, was es darf, beenden Sie es noch einmal ganz und beginnen Sie eine neue Unterhaltung, während Tanzturnier läuft.

Ist die Datei schreibgeschützt, fehlerhaft oder ungewöhnlich geschrieben, ändert Tanzturnier nichts und sagt, was zu tun ist. „Aus ChatGPT entfernen“ nimmt den Eintrag wieder heraus und löscht die Kopie.

## Fragen zur Bedienung stellen

Öffnen Sie in Tanzturnier die Veranstaltung und fragen Sie in Claude zum Beispiel: „Warum kann ich in Tanzturnier die Runde nicht starten?“ Der Assistent sieht nach, welche Turniere laufen und was den nächsten Schritt sperrt, schlägt in der Anleitung nach und nennt die Knöpfe. Laufen mehrere Turniere, sagen Sie gleich dazu, um welches es geht, etwa „Hauptgruppe B Standard“.

Er kann dabei nichts ändern und nichts drücken. Namen von Paaren oder Wertungsrichtern kennt er nicht; schreiben Sie sie auch nicht in Ihre Frage, denn was Sie dort eingeben, geht an den Anbieter des KI-Programms. Fragen zur Auslegung der Turnierordnung entscheidet der Turnierleiter, nicht der Assistent. KI-Programme können sich irren: Passt eine Antwort nicht zu dem, was Sie auf dem Bildschirm sehen, gilt der Bildschirm.

## Eine Vorlage bestellen

Schreiben Sie in Claude zum Beispiel: „Mach mir eine Videovorlage für Tanzturnier. Unsere Farben sind Rot und Weiß, Logo rechts, Name größer.“ Der Assistent legt eine Kopie einer vorhandenen Vorlage an, ändert sie, prüft sie auf Mängel und sieht sich Vorschaubilder an, auch mit sehr langen Namen. Bitten Sie ruhig um Änderungen, bis es passt.

Der Vorschlag steht in Tanzturnier unter „Hilfe → Vorschläge des Assistenten …“; unten in der Leiste erscheint ein Hinweis. Links sehen Sie die Vorschläge, rechts jede betroffene Einblendung vorher und nachher. „Mit sehr langen Namen zeigen“ macht sichtbar, ob Texte zu klein werden. Ihr Logo setzen Sie mit „Logo wählen …“ selbst ein, der Assistent kann keine Bilddateien liefern.

Mit „Übernehmen“ kommt die Vorlage in die Veranstaltung. Die Zuschauer sehen weiter das bisherige Aussehen, bis Sie in der Videoausgabe unter „Vorlage“ die neue wählen. „Übernehmen und im Editor öffnen“ führt gleich zur Weiterarbeit von Hand, wie bei jeder eigenen Vorlage (`docs/videoausgabe.md`). „Rückgängig“ nimmt die Vorlage wieder heraus, solange Sie sie nicht geändert oder gewählt haben. Beides hält das Programm als „durch Assistent“ fest: Es steht im Fenster der Vorschläge unter „Protokoll“ und in der Veranstaltungsdatei, nicht in der ESV-Datei.

## Wenn etwas nicht geht

Sagt der Assistent, er könne den Stand der Turniere nicht sehen, fehlt meist die Freigabe: In „Hilfe → KI-Assistent …“ steht „Fragen zur Bedienung und zum Stand“ dann auf „nicht“. Fragt Tanzturnier nicht nach, ist Claude meist noch im Hintergrund gelaufen: ganz beenden und neu öffnen. Haben Sie versehentlich abgelehnt, klicken Sie in „Hilfe → KI-Assistent …“ auf „Verbindungen wieder erlauben“. Während einer Sendung zeichnet Tanzturnier Vorschaubilder nur kleiner und langsamer, damit die Videoausgabe nicht stockt. Auf einem Arbeitsplatz, der nur Ansicht hat, lassen sich Vorschläge nicht übernehmen.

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

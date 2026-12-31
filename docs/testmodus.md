# Testmodus

Zum schnellen Durchspielen von Rundenabläufen, ohne Kreuze und Plätze von Hand einzugeben.

- **Einschalten:** Der Name der Veranstaltung beginnt mit `Test:`, z. B. „Test: Herbstpokal“ (Groß-/Kleinschreibung egal). Name ohne `Test:` = kein Testmodus.
  - Vorhandene Veranstaltung: auf der Startseite wählen, „Umbenennen …“ (oder F2), Häkchen „Testveranstaltung“. Ist sie geöffnet, genügt das Feld „Titel“ auf der Seite „Veranstaltung“. Zurück geht es genauso.
  - Soll das Original erhalten bleiben, vorher „Duplizieren“ und die Kopie umbenennen. Die Kopie hat eine eigene Kennung, ein eingeschalteter Webexport geht nicht auf sie über.
  - Ein eingeschalteter Webexport bleibt beim Umbenennen bestehen, zufällige Ergebnisse können also auf der Vereinsseite erscheinen.
- **Kein Senden an ESV und WDSF** (seit 2026-12-31, Rückmeldung eines Anwenders: beim Üben soll bei den Verbänden nichts kaputtgehen): Ergebnisse, Ausfallmeldungen und Offizielle lassen sich aus einer Testveranstaltung nicht senden, der Dialog nennt den Grund. Das gilt auch für die Testsysteme der Verbände.
  - Es geht weiter: herunterladen, Vorschau der digitalen Aufstellung, ESV-Datei speichern.
  - Die Sperre hängt allein am Namen. Wird `Test:` entfernt, bleiben zufällige Ergebnisse und die Turniernummern stehen und lassen sich senden.
  - Code: `esvTestsperre` (`src/app/exportdialoge.*`) für die ESV, `hindernisse` in `planeWdsfUpload` und `planeWdsfOffizielle` für die WDSF.
- **Testpaare anlegen …:** Knopf in der Startliste. Fragt nach der Zahl (1 bis 500) und legt so viele erfundene Starter zusätzlich an („Test-<Nr.>“, mit Verein und Startnummer).
  - Je nach Turnier Paare, Teams (Formation, Mannschaft; Knopf „Testteams anlegen …“) oder Einzelstarter (Solo; „Teststarter anlegen …“). Maßgeblich ist `teilnehmer` der Wettbewerbsart in der Regeldatei, sonst ihr Name.
  - Sie stehen auch in der zentralen Starterliste. Anwesenheit bleibt offen; im Check-in setzt „Alle offenen anwesend“ sie auf einmal. Im Netzbetrieb nur am Hauptrechner.
- **Offene Wertungen zufällig ausfüllen:** Knopf im Reiter der laufenden Runde, Schritt „Wertung“. Füllt alle offenen Zettel der Runde und vermerkt sie als vollständig.
  - Kreuzrunde: je Wertungsrichter und Tanz genau die Kreuzvorgabe, auch bei Eingabe als Kreuzsumme.
  - Endrunde: je Wertungsrichter und Tanz jeder Platz einmal.
  - AJS: zulässige Werte; Gruppen und Toleranz müssen wie sonst festgelegt sein. AJS 24: im Finale kein Wert doppelt, sonst kein Gleichstand an der Grenze.
  - Schon eingetragene Wertungen, Lifts und Ausfälle bleiben.
  - Jedes Paar bekommt je Runde eine zufällige Stärke, um die die Wertungsrichter streuen. Kreuzgleichheit am Schnitt kommt vor.
- **Test: bis zur Endrunde durchlaufen:** Knopf unten im Turnierfenster, ab jedem Schritt vor der Endrunde.
  - Setzt offene Anwesenheiten auf anwesend, lost aus (übliche Gruppenzahl), füllt die Wertungen und legt die nächsten Runden an. Hält bei der Wertung der Endrunde; sie bleibt offen.
  - Schnitt: Vorschlag des Programms, sonst die am besten eingestufte Paarzahl mit der Begründung „Testmodus: automatisch gewählt“. Ist wegen Kreuzgleichheit keine Paarzahl zulässig, wird neu gewürfelt.
  - AJS: Bei Gleichstand am Schnitt kommen alle Gleichstehenden weiter, das Feld wird also größer. Bei Formationen fasst das Finale höchstens sieben (F.7.4); wären es mehr, kommt keine der gleichstehenden weiter. Lässt auch das die Hälfte nicht übrig (F.7.3), wählt der Testmodus die größere Zahl und trägt als Begründung „Testmodus: automatisch gewählt“ ein.
  - AJS: offene Toleranz wie in der Runde davor, sonst eine mittlere der Fassung.
  - Fehlt eine Angabe (z. B. Turnierleiter, Wertungsrichter), hält der Durchlauf an und nennt den Grund.
- Jedes Ausfüllen steht als Vermerk „Testmodus“ im Turnierbericht.
- Nicht abgedeckt: Stichrunden.

Code: `src/kern/testmodus.h` (ohne Oberfläche), Test `tests/tst_testmodus.cpp`.

## Demo-Veranstaltung mitten im Turniertag

Knopf „Demo-Veranstaltung anlegen“ auf der Startseite („Veranstaltung wählen“). Legt die Datei „Test: Demo-Turniertag“ mit dem heutigen Datum in einen eigenen Unterordner des Veranstaltungsordners und öffnet sie. Alle Namen sind erfunden. Der Titel beginnt mit `Test:`, die Hilfen oben stehen also bereit.

- **Stand:** die Uhrzeit des Anlegens. Was bis dahin getanzt wäre, ist über den geführten Ablauf mit Zufallswertungen gewertet; je Fläche läuft eine Runde, teilweise erfasst. Der Rest ist offen.
- **Fläche A, TSO 2027, 5 bzw. 6 Wertungsrichter:**
  - Hauptgruppe D Standard, abgeschlossen
  - Junioren II B / Jugend B Latein, kombiniert (F I 6.2.4), abgeschlossen mit Teilergebnissen
  - Hauptgruppe C Latein, abgeschlossen
  - Hauptgruppe B / A Standard, kombiniert (F I 6.2.5): Zwischenrunde läuft, ein Teil der Zettel erfasst
  - Hauptgruppe S Kombination (10 Tänze), Formation Regionalliga Latein (Ligaturnier, 7 Formationen), Senioren I S Standard: noch nicht begonnen
- **Fläche B, WDSF 2027, 10 bzw. 7 Wertungsrichter:**
  - World Open Adult Latein, abgeschlossen; Halbfinale und Finale mit absoluter Wertung (AJS), im Finale Samba und Paso Doble solo mit geloster Startfolge
  - World Open Adult Standard: Halbfinale mit absoluter Wertung läuft, die ersten Tänze erfasst; „bis zur Endrunde durchlaufen“ führt ins Finale mit Tango und Slowfox solo
  - Open Youth Latein, Open Adult Ten Dance, Weltmeisterschaft Formation Latein (absolute Wertung), International Open Junior II Standard: noch nicht begonnen
- **Zeitplan:** veröffentlicht, mit Ist-Zeiten; beide Flächen liegen etwa zehn Minuten hinter dem Plan. Der Tag beginnt so, dass die Uhrzeit des Anlegens in den beiden laufenden Runden liegt (Fläche A gut fünf Stunden, Fläche B knapp vier Stunden vorher), aber nie vor Mitternacht. Wer die Demo vor etwa 5:30 Uhr anlegt, bekommt deshalb weniger getanzte Turniere.
- **Dazu:** Check-in der kommenden Turniere je nach Nähe zum Beginn, Abmeldungen, Nachmeldungen, fehlende Paare, Startgeld mit Buchungen (einige offen), Wertungsrichter-Check-in, Wertungsgerichte, Turnierleitung.
- Die Regelwerksfassungen sind fest TSO 2027 und WDSF 2027, unabhängig vom Datum: kombinierte Turniere und alle Arten der Formation gibt es erst dort.
- Gleiche Uhrzeit ergibt dieselbe Veranstaltung; nur die Veranstaltungskennung ist jedes Mal neu. Ein zweiter Klick legt eine zweite Datei daneben.
- Kommandozeile: `tanzturnier --demo-turniertag [HH:MM]` öffnet die Demo ohne Datei, auf Wunsch für eine andere Uhrzeit; mit `--speichern DATEI` wird nur die Datei geschrieben.
- Nicht enthalten: Stichrunden, digitale Wertung (Tablets), Mehrplatzbetrieb.

Code: `src/app/demoturnier.h`, Selbsttest `src/app/demoturnierselbsttest.cpp` (läuft mit `tanzturnier --selbsttest`).

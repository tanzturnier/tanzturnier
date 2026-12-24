# Testmodus

Zum schnellen Durchspielen von Rundenabläufen, ohne Kreuze und Plätze von Hand einzugeben.

- **Einschalten:** Der Name der Veranstaltung beginnt mit `Test:`, z. B. „Test: Herbstpokal“ (Groß-/Kleinschreibung egal). Name ohne `Test:` = kein Testmodus.
- **Testpaare anlegen …:** Knopf in der Startliste. Fragt nach der Zahl (1 bis 500) und legt so viele erfundene Starter zusätzlich an („Test-<Nr.>“, mit Verein und Startnummer).
  - Je nach Turnier Paare, Teams (Formation, Mannschaft; Knopf „Testteams anlegen …“) oder Einzelstarter (Solo; „Teststarter anlegen …“). Maßgeblich ist `teilnehmer` der Wettbewerbsart in der Regeldatei, sonst ihr Name.
  - Sie stehen auch in der zentralen Starterliste. Anwesenheit bleibt offen; im Check-in setzt „Alle offenen anwesend“ sie auf einmal. Im Netzbetrieb nur am Hauptrechner.
- **Offene Wertungen zufällig ausfüllen:** Knopf im Reiter „Ablauf“, Schritt „Wertung“. Füllt alle offenen Zettel der Runde und vermerkt sie als vollständig.
  - Kreuzrunde: je Wertungsrichter und Tanz genau die Kreuzvorgabe, auch bei Eingabe als Kreuzsumme.
  - Endrunde: je Wertungsrichter und Tanz jeder Platz einmal.
  - AJS: zulässige Werte; Gruppen und Toleranz müssen wie sonst festgelegt sein.
  - Schon eingetragene Wertungen, Lifts und Ausfälle bleiben.
  - Jedes Paar bekommt je Runde eine zufällige Stärke, um die die Wertungsrichter streuen. Kreuzgleichheit am Schnitt kommt vor.
- **Test: bis zur Endrunde durchlaufen:** Knopf unten im Reiter „Ablauf“, ab jedem Schritt vor der Endrunde.
  - Setzt offene Anwesenheiten auf anwesend, lost aus (übliche Gruppenzahl), füllt die Wertungen und legt die nächsten Runden an. Hält bei der Wertung der Endrunde; sie bleibt offen.
  - Schnitt: Vorschlag des Programms, sonst die am besten eingestufte Paarzahl mit der Begründung „Testmodus: automatisch gewählt“. Ist wegen Kreuzgleichheit keine Paarzahl zulässig, wird neu gewürfelt.
  - AJS: offene Toleranz wie in der Runde davor, sonst eine mittlere der Fassung.
  - Fehlt eine Angabe (z. B. Turnierleiter, Wertungsrichter), hält der Durchlauf an und nennt den Grund.
- Jedes Ausfüllen steht als Vermerk „Testmodus“ im Turnierbericht.
- Nicht abgedeckt: Stichrunden.

Code: `src/kern/testmodus.h` (ohne Oberfläche), Test `tests/tst_testmodus.cpp`.

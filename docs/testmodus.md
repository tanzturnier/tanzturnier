# Testmodus

Zum schnellen Durchspielen von Rundenabläufen, ohne Kreuze und Plätze von Hand einzugeben.

- **Einschalten:** Der Name der Veranstaltung beginnt mit `Test:`, z. B. „Test: Herbstpokal“ (Groß-/Kleinschreibung egal). Name ohne `Test:` = kein Testmodus.
- **Offene Wertungen zufällig ausfüllen:** Knopf im Reiter „Ablauf“, Schritt „Wertung“. Füllt alle offenen Zettel der Runde und vermerkt sie als vollständig.
  - Kreuzrunde: je Wertungsrichter und Tanz genau die Kreuzvorgabe, auch bei Eingabe als Kreuzsumme.
  - Endrunde: je Wertungsrichter und Tanz jeder Platz einmal.
  - AJS: zulässige Werte; Gruppen und Toleranz müssen wie sonst festgelegt sein.
  - Schon eingetragene Wertungen, Lifts und Ausfälle bleiben.
  - Jedes Paar bekommt je Runde eine zufällige Stärke, um die die Wertungsrichter streuen. Kreuzgleichheit am Schnitt kommt vor.
- Jedes Ausfüllen steht als Vermerk „Testmodus“ im Turnierbericht.
- Nicht abgedeckt: Stichrunden.

Code: `src/kern/testmodus.h` (ohne Oberfläche), Test `tests/tst_testmodus.cpp`.

# Videoausgabe (Einblendungen für Livestream und Saalbild)

Stand 2026-12-20. Eingebaut im Turnierbüro, kein eigenes Programm.
Code: `src/app/videoausgabe.h`, `videoszene.cpp` (Texte), `videozeichnen.cpp` (Bild), `videofenster.cpp` (Fenster).

## Bedienung

- Menü **Turnier → Videoausgabe …** öffnet das Steuerfenster (nicht modal, auch am Arbeitsplatz „nur Ansicht“, weil es nichts ändert).
- Links: Turnier (Vorgabe: das laufende), Runde, Tanz, Gruppe, Paar, Offizieller, Platz, Seite, zwei Zeilen Infotext.
  Tanz, Paar, Offizieller und Platz haben Zurück-/Vor-Knöpfe (◀ ▶).
- Darunter ein Knopf je Einblendung: Tanz, Paar, Offizielle, Einteilung, Qualifizierte, Ausgeschiedene, Ergebnis, Siegerehrung, Pause, Infotext, Uhr.
  - Höchstens eine ist aktiv; nochmals drücken blendet aus.
  - „Alles ausblenden“ lässt nur den Hintergrund stehen.
- Rechts: Vorschau, darunter in Rot der Grund, wenn eine gewählte Einblendung leer bleibt.
- Hintergrund: Key-Farbe (Farbdialog), Schwarz oder ein Bild (füllt die Fläche). Die Wahl wird gespeichert.
  „Uhr immer zeigen“ setzt eine kleine Uhr oben rechts zu Bauchbinden und Tafeln.
- Ausgabe: „Fenster“ oder „Vollbild auf Bildschirm n“ (Vorgabe: zweiter Bildschirm, falls vorhanden), dann „Ausgabe starten“.
  Esc im Ausgabefenster beendet die Ausgabe; Esc im Steuerfenster tut nichts (schließt nicht versehentlich beides).

## Ausgabeweg

- **Zweiter Bildschirm:** HDMI-Ausgang des Rechners als eigener Bildschirm, von dort per HDMI/SDI-Wandler in den Bildmischer oder an den Saalmonitor. Vollbild, randlos, ohne Mauszeiger.
- **Fensteraufnahme:** Ausgabe als Fenster, in der Streaming-Software (z. B. OBS) als Fensteraufnahme. Die Key-Farbe dort oder im Bildmischer per Chroma-Key entfernen.
- Alle Flächen sind deckend gezeichnet, damit der Key sauber trennt; Bauchbinden liegen im unteren Drittel, Listen und Nummern mit Kopfbalken, die Uhr oben rechts.
- **Nicht** vorhanden: direkte Ausgabe auf DeckLink-/SDI-Karten, Alphakanal (Key/Fill) oder NDI. Dafür den Weg über zweiten Bildschirm oder Fensteraufnahme nehmen.

## Schutz vor vorzeitiger Veröffentlichung

- **Qualifizierte/Ausgeschiedene** nur, wenn die Entscheidung über die nächste Runde feststeht: die nächste Runde ist angelegt, oder der Schnitt ist gewählt und der Vorschlag passt genau dazu. Für eine Endrunde gibt es beides nicht.
- **Ergebnis/Siegerehrung** nur, wenn die letzte Runde eine Endrunde ist und vollständig und fehlerfrei ausgewertet ist. Vorher bleibt auch die Platzliste im Steuerfenster leer, damit sie nichts verrät.
- Wird ein Ergebnis durch eine Korrektur wieder ungültig, verschwindet die Einblendung beim nächsten Abgleich von selbst.
- In allen anderen Fällen bleibt die Einblendung leer; das Steuerfenster nennt den Grund.

## Prüfen ohne Fenster

```
tanzturnier --video-beispiele ORDNER
```

Schreibt jede Einblendung der Demo als PNG (1920×1080), dazu ein Bild des Steuerfensters, und prüft die Sperrfälle (unvollständige Endrunde, Kreuzrunde ohne Entscheidung, Qualifizierte der Endrunde, Turnier ohne Runden). Exit-Code 0 = alles in Ordnung.

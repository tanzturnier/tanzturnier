# Übergabe – Stand 2026-12-20, nach weiterer Abarbeitung

Fünf parallele Aufträge wurden wegen des Nutzungslimits angehalten. Jeder hat
eine eigene Notiz in diesem Ordner. Nichts ist committet; der ganze Stand liegt
unversioniert im Arbeitsverzeichnis. Die Berichte der Helfer sind von der
Aufsicht **nicht** nachgeprüft, außer wo es unten ausdrücklich steht.

| Auftrag | Notiz | Kurzstand |
|---|---|---|
| Mehrplatz Stufe 2b Teil 1 + „Turniere nur im eigenen Fenster“ | `mehrplatz-2b.md` | Fensterzwang und Sperre beim Öffnen/Schließen gebaut; Check-in bleibt am Arbeitsplatz vorerst lesend |
| WDSF-Vorgaben (Handbuch) | `wdsf-vorgaben.md` | Kern, Restlogik, Aufrufer und Doku gebaut und fokussiert getestet |
| Check-in-Erweiterung | `checkin-erweiterung.md` | gebaut und im Gesamt-Selbsttest geprüft; Doku/Fragen bleiben teilweise offen |
| Digitale Wertung (AJS, Bindung, Prüfsumme) | `digitale-wertung-erweiterung.md` | AJS-Server, Oberfläche, Prüfsumme, Verwaltung und Gerätebindung gebaut; automatische Weiterleitung offen |
| Monitor-Rotation + Tablet der Turnierleitung | `webserver-monitor-tablet.md` | gebaut, fokussiert geprüft und im GUI-Selbsttest geöffnet |

## Nachtrag 14:40 Uhr (von der Aufsicht geprüft)

- Punkte 2, 3 und 5 unten sind erledigt: Der Selbsttest griff den neuen
  Menüeintrag „Check-in-Liste mit Codes“ statt des Check-in-Fensters
  (`src/app/demo.cpp`, `checkinTest`); Listenzahl 8 → 9 in `demo.cpp` und
  `src/druck/tst_druck.cpp`; WR-Suche: genauer Kennbuchstabe geht dem
  Namensteil vor (`src/kern/checkin.cpp`, `sucheWrZumCheckin`).
- Gesamtstand in `build/r4`: Bau ohne Fehler, `ctest` 29/29, Selbsttest
  zweimal bestanden (319 Schritte).
- Testpaket für macOS (arm64, ad-hoc signiert) aus diesem Stand:
  `build/freund-paket-aktuell/`. `build/mac` ist weiterhin der ältere Stand.

## Nachweis des aktuellen Gesamtstands

- Gesamtbau: `build/fortsetzung-weiter`
- `ctest --test-dir build/fortsetzung-weiter -j1`: **30/30 bestanden**
- GUI-Selbsttest: **bestanden**
- Releasebau: `build/release-mac-final`, ad-hoc signiert und mit `codesign --verify` geprüft
- Windows-PowerShell-Skript syntaktisch gültig; echter Windows-Lauf benötigt Windows/MSVC/Qt/OpenSSL.
- Nachtrag 2026-12-20 abends, WDSF-Rundenfolge Open fertiggestellt (`wdsf-vorgaben.md`, letzter Abschnitt):
  `build/wdsf2` Bau ohne Fehler, `ctest` **30/30 bestanden**, Selbsttest zweimal **bestanden** (je 327 Schritte).
  Herkunft von `regelwerk/wdsf-2025.json` und `wdsf-2026.json` unbelegt – Entscheidung des Nutzers offen.

## Noch offene technische Punkte

- Mehrplatz: Inhaberanzeige in Statusleiste/Netzwerkdialog, sichtbare Behandlung von Sperrverlust,
  paralleler Check-in und Zwei-Prozess-Test.
- Digi: automatische Weiterleitung „Alle Bögen da“, Bedienknöpfe für Verwaltungsaktionen,
  eigene Zifferntastatur.
- Release: DMG-Erzeugung war auf diesem Rechner durch `hdiutil` blockiert.

## Übergreifende Stolperstellen

- Mehrere Aufträge haben dieselben Dateien berührt: `src/kern/modell.h`,
  `src/daten/speicher.cpp`, `src/app/demo.cpp`, `src/app/CMakeLists.txt`,
  `src/app/digiseite.cpp`, `src/server/digidienst.*`, `docs/architektur/arc42.md`.
  Vor jedem Edit neu lesen.
- Netzprotokoll ist jetzt Version 2: Rechner mit älterem Stand finden neuere
  nicht mehr. Mac und Windows brauchen denselben Stand.
- `/api/veranstaltung` liefert nur noch öffentliche Felder; alles Weitere kommt
  aus `/api/leitung/…` (nur nach Kopplung).
- Regeln der Zusammenarbeit: nur erfundene Daten in Tests/Doku; keine PINs,
  Tokens, Codes in Berichten; jeder Druck über die Vorschau; kein Commit ohne Auftrag.

## Offene Fragen an den Nutzer (gesammelt)

- Mehrplatz: Sperre verfällt 30 s nach Verbindungsverlust – richtig?
- WDSF: mehrere Letzte in einem Finaltanz; „Letzter im Tanz“ unter AJS;
  Nachrücken nach Rückzug bei WDSF abschalten?
- Check-in: „Auschecken“ = „abgemeldet“ oder zurück auf „offen“? Woher kommen
  die Buchdaten? Einsatzplan je Wertungsrichter als eigener Druck?
- Weitere stehen in den einzelnen Notizen (Digi: drei Fragen, Webserver).

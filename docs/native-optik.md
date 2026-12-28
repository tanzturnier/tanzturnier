# Native Optik auf macOS und Windows – Bestand und Vorschlag

Stand 2026-12-21, Phase 1 (nur Bestandsaufnahme, kein Produktivcode geändert).

Ziel:
- macOS: sieht aus und bedient sich wie eine normale Mac-App.
- Windows 11: sieht aus wie eine normale Windows-App (Fluent).
- Qt Widgets bleibt (eine Codebasis, ein zu zertifizierendes Programm). Keine SwiftUI-/WinUI-Neuentwicklung.

## 1. Wie die Bilder entstanden sind

- Gebaut mit den Einstellungen des Presets `mac` (Homebrew-Qt **6.12.1**, RelWithDebInfo), eigener Build-Ordner `build-agent-optik/`.
- macOS 27 (Darwin 27.0), Cocoa-Plattform, nicht offscreen.
- Zwei Quellen:
  - Selbsttest: `TANZTURNIER_FARBSCHEMA=hell|dunkel tanzturnier --selbsttest --bildschirmfoto PFAD.png`. Den Modus gibt es schon (58 Bilder je Lauf); kein neuer Code nötig. Fotos über `QWidget::grab()`, also **ohne** Titelleiste, Menüleiste, Werkzeugleiste und Sheets.
  - Echte Fenster: `tanzturnier --demo` gestartet, Fenster mit `screencapture -l <Fenster-ID>` aufgenommen (mit Titelleiste, Fenster aktiv).
  - Dunkel: echte Fenster während eines Dunkel-Selbsttests laufend mitgeschnitten (`screencapture -l` je Fenster des Prozesses, alle 0,7 s), brauchbare Bilder ausgewählt.
- Befund zum Selbsttest: Die **Dunkel**-Fotos aus `grab()` sind unbrauchbar (Seitenfläche weiß, weiße Beschriftungen unsichtbar, Auswahlfelder fehlen). Das echte Fenster ist dunkel korrekt (Vergleich unten). Vermutete Ursache: Der Mac-Stil überlässt den Fensterhintergrund dem nativen Fenster; `grab()` zeichnet ihn nicht. Hell fällt es nicht auf, weil der Fensterhintergrund unter macOS 27 ohnehin weiß ist. Folge: Dunkel-Bilder nur aus echten Fenstern.
- Abdeckung: Hell alle Hauptseiten und die wichtigen Dialoge; dunkel die Hauptseiten Veranstaltung, Turniere, Wertungsrichter, Turnierdaten, Auswahl, Turnierfenster (Runden, Ergebnis, Ablauf/Check-in, Digis) und der Netzwerkstatus. Dunkel fehlen Flächen, Turnierleitung, WR-Panels, Startliste und die Export-/Check-in-Dialoge (im Mitschnitt nicht in einem fertig gezeichneten Zustand erwischt).
- Windows: Auf diesem Mac nicht prüfbar (nur `libqmacstyle` installiert). Alle Windows-Zeilen unten sind **nicht am Gerät geprüft**. CI und Windows-Paket bauen mit Qt **6.8.3** (`.github/workflows/build.yml`, `docs/bauen.md`), der Mac mit 6.12.1.

## 2. Vorher-Bilder (macOS)

### Hauptfenster

| Hell | Dunkel |
|---|---|
| ![Hauptfenster hell](native-optik/mac-hell-hauptfenster.png) | ![Hauptfenster dunkel](native-optik/mac-dunkel-hauptfenster.png) |

### Turnierfenster (Runden)

| Hell | Dunkel |
|---|---|
| ![Turnierfenster hell](native-optik/mac-hell-turnierfenster.png) | ![Turnierfenster dunkel](native-optik/mac-dunkel-turnierfenster.png) |

### Hauptseiten

| Seite | Hell (Selbsttest) | Dunkel (echtes Fenster) |
|---|---|---|
| Veranstaltung wählen | ![](native-optik/mac-hell-auswahl.png) | ![](native-optik/mac-dunkel-auswahl.png) |
| Turniere | ![](native-optik/mac-hell-turniere.png) | ![](native-optik/mac-dunkel-turniere.png) |
| Wertungsrichter | ![](native-optik/mac-hell-wertungsrichter.png) | ![](native-optik/mac-dunkel-wertungsrichter.png) |
| Turnierdaten | ![](native-optik/mac-hell-turnierleitung.png) (Turnierleitung) | ![](native-optik/mac-dunkel-turnierdaten.png) |
| Starter | ![](native-optik/mac-hell-starter.png) | ![](native-optik/mac-dunkel-arbeitsplatz-werkzeugleiste.png) (am Arbeitsplatz, mit Netzwerk-Werkzeugleiste) |
| Ergebnis | ![](native-optik/mac-hell-ergebnis.png) | ![](native-optik/mac-dunkel-ergebnis.png) |
| Ablauf | ![](native-optik/mac-hell-ablauf-wertung.png) (Wertung erfassen) | ![](native-optik/mac-dunkel-ablauf-checkin.png) (Check-in) |
| Digis | ![](native-optik/mac-hell-digis.png) | ![](native-optik/mac-dunkel-digis.png) |

Nur hell:
- Flächen: ![](native-optik/mac-hell-flaechen.png)
- WR-Panels: ![](native-optik/mac-hell-panels.png)
- Startliste: ![](native-optik/mac-hell-startliste.png)

### Dialoge und Nebenfenster

- ESV-Ergebnisdatei (hell): ![ESV-Dialog](native-optik/mac-hell-dialog-esv.png)
- HTML-Export (hell): ![HTML-Export](native-optik/mac-hell-dialog-html-export.png)
- Check-in, Wertungsrichter (hell): ![Check-in WR](native-optik/mac-hell-dialog-checkin-wr.png)
- Check-in-Fenster (hell): ![Check-in](native-optik/mac-hell-checkin.png)
- Startgeld (hell): ![Startgeld](native-optik/mac-hell-startgeld.png)
- Layout-Designer (hell): ![Designer](native-optik/mac-hell-designer.png)
- Netzwerkstatus (dunkel): ![Netzwerkstatus](native-optik/mac-dunkel-dialog-netzwerkstatus.png)

### Fehlbild des Selbsttests (dunkel, nur zur Dokumentation)

- ![Selbsttest dunkel](native-optik/selbsttest-dunkel-fehlbild.png)

Nicht fotografiert (nur im echten Fenster sichtbar, Bedienung nötig):
- Menüleiste und Programmmenü, Sheets, Über-Dialog, Sicherungen, Druckdialog.
- Für diese Stellen stammt die Bewertung aus dem Code.

## 3. Bestand im Code

### Stil und Farben

- Kein eigener `QStyle`, kein `QStyleFactory`: Qt wählt den Systemstil (`macos`, `windows11`). Kommentar in `main.cpp`.
- `systemfarben.cpp`: zentrale Farbtabelle je Rolle hell/dunkel, neutrale Töne aus der Systempalette, Akzent aus `QPalette::Accent`. Wacht über Wechsel des Farbschemas. Gut gelöst.
- `setStyleSheet` steht nur noch an zwei Stellen:
  - `hauptStil()` in `hauptfenster.cpp` (Fenster-Stylesheet, Wähler über `objectName`).
  - `systemfarben.cpp` `wendeAn()`: Stylesheet nur an der einzelnen Beschriftung (`setzeTextrolle`, `setzeBandrolle`).
- Die im Auftrag genannten Dateien (`netzdialoge`, `sicherungsdialog`, `exporthochladen`, `turnierfenster`, `exportdialoge`, `videofenster`) setzen kein eigenes Stylesheet mehr. Sie gehen über `setzeTextrolle` (nur Textfarbe/Fett an `QLabel`). Das stört den nativen Stil nicht.
- `alsSheet()`: Dialoge, die zu einem Fenster gehören, erscheinen auf dem Mac als Sheet. Vorhanden.

### `hauptStil()` im Einzelnen

| Regel | Wirkung im Bild | Nativ? |
|---|---|---|
| `QTreeWidget#navigation, #turniernavigation`: `font-size: 14px`, `background: palette(base)`, `border: none` | Seitenleiste weiß (hell) bzw. schwarz (dunkel), Schrift fest 14 px statt Systemgröße (Mac 13 pt), Auswahl als graue Vollbreite | teils: Schrift und Zeilenmaße nicht vom System. Die eckige Vollbreiten-Auswahl ist aber Qts normale Mac-Darstellung – auch Tabellen und Listen ohne Stylesheet zeigen sie (Auswahl, „Unterlagen“). Eine abgerundete Finder-Auswahl gibt es nur mit eigenem Delegate (M4) |
| `::item { padding: 4px }` | Zeilenhöhe fest | nein, aber unauffällig |
| `QLabel#abschnitt` (TURNIERE, GEÖFFNETE TURNIERFENSTER): 12 px, fett, Versalien, Band mit Fläche und Linie | ähnelt Finder-Abschnitten, aber mit Band und Trennlinie | halb |
| `QLabel#ueberschrift` 20 px, `#marke` 15 px | feste Größen | nein (nicht relativ zur Systemschrift) |
| `QLineEdit#filter` nur `margin` | Suchfeld sieht nativ aus | ja |
| `QListWidget#offene` `border/background/padding` | Liste wird selbst gezeichnet, fällt kaum auf | halb |
| Statuskästen `#ablaufstatus`, `#turnierstand` | eigene Karten und Plaketten (Design-System) | bewusst eigen: Inhalt, kein Bedienelement – bleibt |

### Schriftgrößen außerhalb des Stylesheets

- Relativ und bewusst groß, unkritisch:
  - `seiten.cpp` Wertungstabelle `× 1,15`, `videofenster.cpp` `× 1,15`, `digiseite.cpp` Kopplungscode `× 2 + 6`, `netzdialoge.cpp` Kopplungscode 34 pt (Anzeige zum Abtippen).
- Fest, aber nur im gezeichneten Symbol: `seiten.cpp` Zustandszeichen 13 px im 16-px-Bild.
- Konflikt mit der Doku: `docs/design-system.md` schreibt feste Pixelgrößen vor (Seitenname 20 px, Text 13–14 px). Das widerspricht „relativ zur Systemschrift“ und muss mit angepasst werden. Erledigt 2026-12-28: vier relative Stufen.

### Menüs, Rollen, Kurzbefehle

- Vorhanden:
  - `QuitRole` an „Beenden“, `AboutRole` an „Über Tanzturnier“.
  - `setUnifiedTitleAndToolBarOnMac(true)`.
  - Standard-Kurzbefehle über `QKeySequence::Open/Save/SaveAs/Quit/Print`. Eigene nur ⌘⇧O (Veranstaltung wechseln) und ⌘T (Neues Turnier); Qt bildet Ctrl auf dem Mac auf ⌘ ab. In Ordnung.
  - Tastenkürzel-Übersicht zeigt `QKeySequence::NativeText`.
- Fehlt:
  - **Kein Einstellungen-Fenster.** Einstellungen liegen verstreut: Veranstaltungsordner (Auswahl), Sicherungen (Datei-Menü), Rechnername/Netz (Netzwerk-Menü), Drucksprache (in den Druckdialogen). `PreferencesRole` (⌘,) braucht also erst einen Einstiegspunkt.
  - Kein Menü **Bearbeiten** (Ausschneiden, Kopieren, Einfügen, Alles auswählen). Auf dem Mac erwartet, auf Windows üblich.
  - Kein Menü **Fenster** (Minimieren ⌘M, Zoomen, Liste der offenen Turnierfenster). Auf dem Mac erwartet.
  - „Drucken“ ist ein eigenes Hauptmenü. Auf beiden Plattformen unüblich (normal: Ablage/Datei → Drucken …). Fachlich gewollt (viele Listen) – nur benennen, nicht zwingend ändern.
  - Titel: `setWindowModified` mit `[*]` ist vorhanden. Es fehlt `setWindowFilePath` (Mac: Dokumentsymbol im Titel, ⌘-Klick zeigt den Ordner). Der Titel trägt zudem die Programmversion („Tanzturnier 26.1221.1656 – …“); auf dem Mac steht dort üblicherweise nur der Dokumentname, die Version im Über-Dialog.

### Knöpfe und Dialoge

- `QDialogButtonBox` in rund 20 Dateien. Knöpfe zeichnet der native Stil (im Bild: Mac-Kapselknöpfe, Standardknopf blau).
- Reihenfolge stimmt nicht überall: Hauptaktion mit `ActionRole` landet auf dem Mac links, „Schließen“ rechts (im Bild: ESV „Datei speichern …“, HTML-Export „Exportieren“). Mac-Regel: Hauptaktion ganz rechts. 15 Stellen mit `ActionRole` (`exportdialoge` 5, `netzdialoge` 4, `prueflistedialog` 2, `startgeld` 2, `checkin` 1, `seiten` 1), davon nur ein Teil Hauptaktion.
- Check-in-Dialog richtig: „Einchecken“ `AcceptRole` rechts, „Auschecken“ links.

### Fensterteile

- Reiter mit `setDocumentMode(true)` (Turnierfenster, Runden, Seiten): graue Leiste mit eckigen Reitern. Mac-typisch wäre ein mittiges Segment (so wie im HTML-Export, dort ohne Dokumentmodus).
- Tabellen: Gitterlinien, zentrierte fette Kopfzeilen, kräftiges Blau für die aktuelle Zelle. Wirkt eher Windows-klassisch als Mac. Qt-Tabellen erreichen `NSTableView` nie ganz; Gitter und Kopf lassen sich angleichen.
- Netzwerk-Werkzeugleiste am Arbeitsplatz (Bild „Starter“, dunkel): erscheint als eigenes gelbes Band unter der Titelleiste, nicht mit ihr verschmolzen; sie trägt nur einen Hinweistext, keine Befehle. Wirkt wie eine Meldungsleiste, nicht wie eine Mac-Werkzeugleiste.
- Statuszeile unten (Webserver, Sicherung, Netz): Mac-Programme haben selten eine. Inhalt ist für den Betrieb wichtig, bleibt. Am Arbeitsplatz läuft sie über (Text abgeschnitten, Bild „Starter“, dunkel).
- Titelleiste, Ampelknöpfe, Rollbalken: nativ (Cocoa).

## 4. Änderungsliste

Aufwand in Personentagen (PT), Spanne. Unsicherheit sitzt vor allem in der Sichtprüfung auf beiden Plattformen und in Selbsttests, die Knöpfe oder Layout über Text oder Lage finden.

### Gemeinsam (macOS und Windows)

| Nr. | Änderung | Wirkung | Aufwand |
|---|---|---|---|
| G1 | Schriftgrößen in `hauptStil()` relativ zur Systemschrift (Seitentitel z. B. `× 1,5`, Marke `× 1,15`, Navigation Systemgröße); `design-system.md` auf relative Angaben umstellen | Mac 13 pt, Windows 9 pt Segoe UI; Systemschriftgröße (Barrierefreiheit) greift | 0,5 – 0,75 PT |
| G2 | Stylesheet von `QTreeWidget#navigation`, `#turniernavigation`, `QListWidget#offene` entfernen; Hintergrund und Abstände über Palette und `setIndentation` | Systemschrift und Zeilenmaße; Windows 11: Fluent-Auswahl mit Akzentstrich (dort zeichnet der Stil wieder selbst). Mac: kaum sichtbare Änderung, die Finder-Auswahl kommt erst mit M4 | 0,5 – 1 PT |
| G3 | Knopfrollen prüfen: Hauptaktion als `AcceptRole`/`ApplyRole` statt `ActionRole`, Standardknopf setzen | Mac: Hauptaktion rechts; Windows: Hauptaktion links von Schließen/Abbrechen | 0,75 – 1,25 PT |
| G4 | Reiter: Turnierfenster auf dem Mac ohne Dokumentmodus (mittiges Segment); übrige Reiter prüfen | Mac-typische Reiter | 0,25 – 0,5 PT |
| G5 | Tabellen angleichen: Gitter aus, wo Zeilenwechselfarben reichen; Auswahlfarbe aus der Palette statt eigenem Blau (Wertungseingabe ausgenommen, dort ist Deutlichkeit Pflicht) | ruhiger, systemnäher | 0,5 – 1 PT |
| G6 | Selbsttest-Fotos dunkel reparieren: Fensterhintergrund vor `grab()` füllen oder `QScreen::grabWindow` | Nachher-Bilder dunkel aus dem Selbsttest möglich | 0,25 – 0,5 PT |
| G7 | Menü **Bearbeiten** (Ausschneiden, Kopieren, Einfügen, Alles auswählen; Standard-Kurzbefehle, an das Fokus-Widget weitergereicht) | auf beiden Plattformen erwartet | 0,5 – 0,75 PT |

### macOS

| Nr. | Änderung | Wirkung | Aufwand |
|---|---|---|---|
| M1 | **Einstellungen-Fenster** mit `PreferencesRole` (⌘,): bündelt Veranstaltungsordner, Sicherung, Rechnername/Netz, Drucksprache; auf Windows unter „Datei → Einstellungen …“ | Mac-Gewohnheit „Tanzturnier → Einstellungen …“; zugleich Einstellungen an einer Stelle | 1,5 – 2,5 PT |
| M2 | Menü **Fenster**: Minimieren ⌘M, Zoomen, alle nach vorne, Liste der offenen Turnierfenster | Mac-Gewohnheit; Turnierfenster leichter wiederzufinden | 0,5 – 0,75 PT |
| M3 | `setWindowFilePath`; auf dem Mac Version aus dem Fenstertitel nehmen | Dokumentsymbol in der Titelleiste, ⌘-Klick zeigt Ordner, Titel wie bei Mac-Programmen | 0,25 PT |
| M4 | Seitenleiste im Finder-Stil ohne Durchscheinen: Hintergrund aus der Fensterfarbe, Abschnittsüberschriften klein grau ohne Band und Linie, Auswahl abgerundet mit Akzent (eigener Delegate) | sieht aus wie eine Mac-Seitenleiste, bleibt reines Qt | 1 – 1,5 PT |
| M5 | Seitenleiste **durchscheinend** (`NSVisualEffectView`, ab macOS 26 Glas-Effekt) per Objective-C++ hinter einem transparenten Qt-Widget | echtes Mac-Material | 1,5 – 3 PT, Risiko hoch |
| M6 | Echte Werkzeugleiste mit häufigen Befehlen (Speichern, Turnier öffnen, Check-in, Drucken) | Mac-typisch, aber Produktentscheidung; die Qt-Werkzeugleiste ist keine `NSToolbar` | 0,5 – 1 PT (optional) |

Risiko M5:
- Objective-C++-Datei nur für macOS, eigener Build-Zweig, plattformeigener Code in einem zu zertifizierenden Programm.
- Qt zeichnet Widgets deckend; alle Flächen über dem Effekt müssen transparent werden. Fehlbilder beim Neuzeichnen, Größenändern und Hell/Dunkel-Wechsel möglich.
- Jedes Qt- oder macOS-Update kann es brechen; im Selbsttest nicht prüfbar (`grab()` zeigt das Material nicht).

### Windows 11 (nicht am Gerät geprüft)

| Nr. | Änderung | Wirkung | Aufwand |
|---|---|---|---|
| W1 | Sichtprüfung mit Stil `windows11` auf echtem Windows 11 (VM), hell und dunkel, Bilder wie oben; Qt 6.8.3 gegen neuere Fassung vergleichen und Qt-Version für Windows festlegen | belastbare Liste für Windows; `windows11` kam mit Qt 6.7 und wurde seither stark nachgebessert | 0,5 – 1 PT |
| W2 | Nach G2 prüfen, dass Navigation und Listen den `windows11`-Stil wieder bekommen (ein Stylesheet am Widget schaltet auf vereinfachtes Zeichnen) | Fluent-Auswahl, Rundungen | 0,25 PT |
| W3 | Schrift: keine feste Schrift setzen; Qt nimmt die Systemschrift (Segoe UI 9 pt). Nur prüfen | Windows-typische Schrift | 0 – 0,25 PT |
| W4 | Ränder: feste Ränder `20/14` und `8` in Seiten und Leiste durch Stil-Metriken bzw. ein Fluent-Raster (Vielfache von 4) ersetzen | Fluent-Abstände | 0,5 – 1 PT |
| W5 | Dunkle Titelleiste und Dunkelmodus der Steuerelemente prüfen | keine helle Titelleiste über dunklem Inhalt | in W1 enthalten |
| W6 | **Mica** über `DwmSetWindowAttribute(DWMWA_SYSTEMBACKDROP_TYPE)` und transparenten Fensterhintergrund | echtes Windows-11-Material | 1,5 – 3 PT, Risiko hoch |

Risiko W6:
- Kein Qt-Programmierzugang; nur über die Windows-API, plattformeigener Code.
- Qt-Widgets zeichnen deckend; durchscheinender Hintergrund braucht `WA_TranslucentBackground` und transparente Paletten, mit Fehlbildern bei Größenänderung und älteren Grafiktreibern.
- Nur Windows 11 (22H2 und neuer); Windows 10 bleibt ohne.

### Mit Qt Widgets nicht erreichbar

- **Liquid Glass (macOS 26/27) als Ganzes:** Titelleiste, Ampel, Rollbalken und die von AppKit gezeichneten Knöpfe bekommen den neuen Look schon heute (im Bild: Kapselknöpfe). Nicht erreichbar: schwebende Glas-Seitenleiste, Glas-Werkzeugleiste mit gruppierten Knöpfen, Glas-Effekte an eigenen Flächen. Kein Qt-Programmierzugang; nur teilweise über Objective-C++ (M5), mit hohem Risiko.
- **Echte `NSToolbar`** (anpassbar, Glas-Gruppen): Qt 6 Widgets bietet keine; `setUnifiedTitleAndToolBarOnMac` verschmilzt nur optisch.
- **Mica/Acrylic auf Windows:** kein Qt-Programmierzugang; nur über die Windows-API (W6).
- **WinUI-Steuerelemente** (NavigationView, InfoBar, Fluent-Animationen): nicht in Qt Widgets; nur nachgebaut.
- **Tabellen wie `NSTableView` oder WinUI-DataGrid:** nur angenähert (G5).

## 5. Empfehlung

Nebenarbeiten je Paket (in den Zeilen oben nicht enthalten):

| Position | Paket 1 | Paket 2 |
|---|---|---|
| Tests und Selbsttest anpassen (Knopfrollen, Menüs, Fotos) | 0,5 – 0,75 PT | 0,25 – 0,5 PT |
| Nachher-Bilder hell/dunkel (Mac; Windows in W1) | 0,25 – 0,5 PT | 0,25 PT |
| arc42 (Querschnitt Oberfläche, ADR), `design-system.md` | 0,25 – 0,5 PT | 0,25 PT |
| Übersetzungen (neue Menü- und Dialogtexte, `tr()`) | 0 – 0,25 PT | 0,25 PT |
| Code Review, Changelog | 0,25 – 0,5 PT | 0,25 PT |
| Summe Nebenarbeiten | 1,25 – 2,5 PT | 1,25 – 1,5 PT |

- **Paket 1, zur Freigabe:** G1, G2, G3, G4, G6, G7, M2, M3, W1, W2, W3.
  - Änderungen 4,25 – 7,25 PT, Nebenarbeiten 1,25 – 2,5 PT, **gesamt 5,5 – 9,75 PT** (zzgl. Abnahme).
  - Wirkung Windows: Navigation und Listen bekommen den `windows11`-Stil zurück, Schrift und Knopfreihenfolge stimmen, Sichtprüfung am Gerät.
  - Wirkung Mac: vor allem Verhalten – Knopfreihenfolge, Reiter, Menüs Bearbeiten/Fenster, Titel mit Dokumentsymbol. Die Seitenleiste sieht danach noch nicht wie im Finder aus; das bringt erst M4.
  - Reines Qt, kein plattformeigener Code.
- **Paket 2, danach empfohlen:** M4 (Seitenleiste Finder-Stil) zuerst, dann M1 (Einstellungen-Fenster), G5 (Tabellen), W4 (Fluent-Abstände).
  - Änderungen 3,5 – 6 PT, Nebenarbeiten 1,25 – 1,5 PT, **gesamt 4,75 – 7,5 PT**.
  - M4 ist der größte sichtbare Gewinn auf dem Mac; wer den Mac-Eindruck vorziehen will, nimmt M4 in Paket 1 (+ 1 – 1,5 PT).
  - M1 ist zugleich ein Bedienvorteil (Einstellungen an einer Stelle).
- **Nicht empfohlen:** M5 (durchscheinende Seitenleiste), W6 (Mica); M6 nur auf ausdrücklichen Wunsch.
  - Begründung: plattformeigener Code, im Selbsttest nicht prüfbar, bricht bei Updates – für ein zu zertifizierendes Programm schlechtes Verhältnis von Nutzen zu Risiko.

Risiken, die die Schätzung nach oben treiben:
- Selbsttests finden Knöpfe über Lage oder Reihenfolge: + 0,5 PT, falls G3 viele Tests anfasst.
- `windows11`-Stil unter Qt 6.8.3 mit Mängeln, die erst ein Qt-Update behebt: offen (Qt-Wechsel für Windows ist eine eigene Entscheidung; Paketierung und Zertifizierungsstand betroffen).
- Paralleler Umbau an `hauptfenster.cpp` durch andere Arbeiten (Netzsperren): + 0,25 – 0,5 PT Abgleich.

Annahmen (selbst geklärt):
- Statuskästen, Plaketten und Farbrollen des Design-Systems bleiben; sie sind Inhalt, keine Bedienelemente.
- Hauptmenü „Drucken“ bleibt (fachlich gewollt).
- Statuszeile bleibt auf beiden Plattformen.

Phase 2 (nach Freigabe): umsetzen, Nachher-Bilder hell/dunkel neben die Vorher-Bilder, `docs/architektur/arc42.md` mitpflegen (Querschnitt Oberfläche, ggf. ADR „Native Optik über den Systemstil, kein plattformeigener Code“), Tests und `--selbsttest` grün.

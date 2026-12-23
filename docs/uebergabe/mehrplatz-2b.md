# Übergabe: Mehrplatz Stufe 2b Teil 1 (Arbeitsplätze dürfen bearbeiten)

Stand 2026-12-20, ergänzt um den UI-Teil der Sperrverwaltung.

## Aktueller Abschluss dieses Teilstücks

- src/app/turnierfenster.*: Öffnen fordert die Turniersperre an. Bei
  Ablehnung bleibt das Fenster als Ansicht offen und zeigt den Rechnernamen;
  Bearbeitungsbedienelemente sind gesperrt. Beim Schließen wird über die
  vorhandene Netzlogik erst übertragen und anschließend freigegeben.
- Änderungen aus einem gesperrten Turnierfenster melden sich über
  turnierBearbeitet() beim Netzbetrieb.
- src/app/checkin.*: Am Arbeitsplatz ist der Check-in derzeit
  anzeigen-only. Das verhindert lokale Änderungen, die mangels feinerer
  Check-in-Sperre nicht an den Hauptrechner übertragen werden könnten.
- Der App-Bau in build/fortsetzung-agenten war erfolgreich; tst_checkin
  bestand. tst_netzbetrieb konnte in der Umgebung wegen eines
  fehlgeschlagenen TLS-Listenstarts nicht bis zu den Sperrtests laufen.

## Auftrag

- Entscheidung des Nutzers: „ja 2b bauen, ohne code“.
- Arbeitsplätze dürfen bearbeiten; der Hauptrechner bleibt die einzige Stelle,
  die speichert und sichert. Sperre je Turnier. Kein Kopplungscode nötig
  (Schalter „Kopplungscode verlangen“ bleibt, Vorgabe aus).
- Zusatz des Nutzers vom selben Tag: Turniere **immer im eigenen Fenster**,
  kein Ansehen/Bearbeiten eines Turniers mehr eingebettet im Hauptfenster.
- Vollständiger Zuschnitt (Punkte 1–9) siehe Abschnitt „Zuschnitt“ unten.

## Fertig und vom Helfer geprüft (Logikebene)

- `tst_netzlogik` 33/0, `tst_netzverbindung` 14/0, `tst_netzbetrieb` 24/0
  (davon 10 neu). Bauordner `build/netz2b`.
- Teilübertragung statt ganzem Modell:
  - Bereich `stand:kopf` = Veranstaltung ohne Turniere, sendet nur der
    Hauptrechner.
  - Bereich `turnier:<id>` = ein Turnier, gepackt; sendet der Sperrinhaber mit
    erwartetem Versionsstand.
  - Dieselbe Serialisierung wie `src/daten/speicher` (nachJson/ausJson), keine
    eigene Feldliste – neue Modellfelder gehen von selbst mit.
  - Höchstens ein Auftrag je Turnier unterwegs; Eingaben dazwischen werden
    zusammengefasst und nach 300 ms gesendet.
  - Verdichtet wird ab 64 Änderungen; Versions-/Auftragsstände bleiben über die
    Verdichtung erhalten.
- Messung (ein Prozess, localhost, 87 Turniere / 1400 Starter, erfundene Daten):
  voller Stand gepackt 527 397 Byte; eine Turnieränderung 5 961 Byte;
  Hauptrechner übernommen nach 453 ms, zweiter Arbeitsplatz nach 687 ms.
- Getestete Fälle: Sperre holen/abgeben/abgelehnt (mit Rechnername, auch der
  Hauptrechner braucht sie); Änderung kommt an, wird gespeichert, zweiter Platz
  sieht sie, Bestätigung an Absender; veraltete Änderung abgelehnt und als
  Datei gesichert; zwei Turniere gleichzeitig ohne Verlust; Sperrverfall bei
  Verbindungsverlust; Aufheben von Hand am Hauptrechner; Wiederverbinden mit
  ungesendeter Eingabe (nachgesendet bzw. abgelehnt und gesichert);
  Stammdaten vom Arbeitsplatz werden verworfen.

- Die Inhaberanzeige ist umgesetzt: Die Statusleiste führt aktive Turniersperren
  mit Rechnernamen auf; der Netzwerkstatus zeigt dieselbe Liste auch bei
  mehreren Sperren.
- Sperrverlust ist sichtbar behandelt: Das Turnierfenster schaltet sofort auf
  Nur-Ansicht, zeigt den Grund und bietet „Sperre erneut anfordern“. Zusätzlich
  erscheint eine Netzwerkmeldung; nicht übertragene Eingaben werden weiterhin
  über den vorhandenen Sicherungspfad ausgewiesen.

## Geänderte Dateien

- `src/netz/protokoll.h` – Protokollversion 2, `Zeiten::sperreVerfaelltAbMs`
- `src/netz/aenderungsprotokoll.h/.cpp`
- `src/netz/sperrverwaltung.h/.cpp` – `vonHandLoesen(id, auchAktiv)`,
  `verfallenLassen()`
- `src/netz/verbindung.h/.cpp`, `src/netz/knoten.h/.cpp`
- `src/netz/tst_netzlogik.cpp`
- `src/app/netzbetrieb.h/.cpp` – 2b-Schnittstelle: Sperren,
  `turnierBearbeitet`, `nichtUebertragen`; Signale `turnierEmpfangen`,
  `sperreVerloren`, `eingabeAbgelehnt`, `stammdatenVerworfen`, `hinweis`;
  Sicherung nicht übernommener Eingaben nach
  `<datenOrdner>/nicht-uebertragen/*.json`
- `src/app/tst_netzbetrieb.cpp`

## Noch offen (geplante Reihenfolge)

1. **Hauptfenster-Umbau „Turniere nur im Turnierfenster“** – erledigt.
   Unterpunkte Startliste/Runden/Ergebnis in der linken Leiste entfallen;
   Öffnen immer im eigenen Fenster (vorhandenes nach vorn holen); prüfen, dass
   das Turnierfenster alles kann, was die eingebetteten Seiten konnten;
   Selbsttest (`src/app/demo.cpp`) und Tests umstellen.
2. **Sperre an der Oberfläche** – Turnierfenster-Teil erledigt. Offen bleiben
   eine übergreifende Inhaberanzeige in Statusleiste/Netzwerkdialog und die
   vollständige Behandlung von Sperrverlust samt sichtbarer Aktionsmeldung.
3. **Check-in vom Arbeitsplatz** – noch offen. Der Arbeitsplatz darf aktuell
   nur ansehen; paralleler Check-in braucht eine feinere Protokolleinheit als
   die bestehende Turniersperre, einschließlich WR-Check-in und Uhrzeit.
4. Zuschnitt 9 (Webserver/Digi/Sicherung nur am Hauptrechner) neu prüfen.
5. Schritte in `src/app/netzselbsttest.cpp`, Selbsttest zweimal, `ctest`
   gesamt, Lauf mit zwei echten Prozessen (eigene Datenordner und Ports).
6. Doku: `docs/architektur/mehrplatz.md` (Abschnitt Stufe 2b Teil 1),
   `docs/mehrplatz-erprobung.md`, arc42.

## Stolperstellen und Annahmen

- Protokollversion 2: Rechner mit 2a-Stand und 2b-Stand sehen sich nicht; alle
  Rechner brauchen denselben Stand.
- Sperre verfällt nach 30 s ohne Verbindung; Aufheben von Hand geht auch bei
  aktiver Sperre (Abweichung von 2a). **Frage an den Nutzer: 30 s richtig?**
- Ändert der Hauptrechner ein Turnier, das ein Arbeitsplatz hält, wird das
  nicht verteilt (nur Hinweis); der Sperrinhaber überschreibt es. Wird durch
  die Sperre an der Oberfläche verhindert – die fehlt noch.
- Tests dürfen kein echtes UDP auf 47800 öffnen; nie in `build/mac` bauen,
  solange dort das Programm des Nutzers läuft.

## Zuschnitt Teil 1 (Kurzfassung)

1. Hauptrechner speichert allein; Arbeitsplatz schickt Änderungen.
2. Sperre je Turnier, sichtbar mit Rechnername; endet beim Schließen, bei
   Verbindungsverlust nach kurzer Frist, von Hand am Hauptrechner.
3. Check-in von mehreren Plätzen gleichzeitig (feinere Einheit als Turnier).
4. Wertungserfassung und Rundenablauf vom Arbeitsplatz im gesperrten Turnier.
5. Stammdaten bleiben dem Hauptrechner vorbehalten.
6. Keine verlorenen Änderungen, Ablehnung veralteter Stände, Bestätigung,
   sichtbares „nicht übertragen“, Wiederholung nach Wiederverbinden.
7. Bei Verbindungsverlust Eingabe anhalten, nichts geht still verloren.
8. Anzeige, wer welches Turnier hält.
9. Webserver, Digi-Ablage, Sicherung, Bereitstellung nur am Hauptrechner.

Nicht in Teil 1: Hauptrechnerwechsel über die Oberfläche, Arbeiten ohne
Verbindung mit Zusammenführen, Konfliktauflösung zweier Hauptrechner.

## Prüfen

```
cmake -S . -B build/netz2b -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt
cmake --build build/netz2b
ctest --test-dir build/netz2b
QT_QPA_PLATFORM=offscreen TANZTURNIER_KEIN_NETZ=1 \
  build/netz2b/src/app/tanzturnier.app/Contents/MacOS/tanzturnier --selbsttest
```

# Was das Programm über die Anforderungen des DTV hinaus leistet

Stand: 2026-12-30. Auswahl für das Prüfprotokoll des DTV (`nachweise/pruefprotokoll-dtv.md`, Teil D). Keiner dieser Punkte steht in `anforderungen-dtv-2014.md`, `anforderungen-esv-2015.md` oder `anforderungen-dtv.md`. Aufgenommen ist nur, was ein Test belegt.

| Nr. | Anforderung | Stand | Befund | Test |
|---|---|---|---|---|
| M1 | Mehrere Rechner führen eine Veranstaltung | erfüllt | Zwei Turniere laufen gleichzeitig an zwei Plätzen. Ohne Verbindung geht es weiter, abgeglichen wird danach | `tst_netzbetrieb::zweiTurniereGleichzeitigOhneVerlust`, `tst_netzbetrieb::ohneVerbindungWeiterarbeiten` |
| M2 | Lückenloses Protokoll der digitalen Wertung | erfüllt | Jede Eingabe mit Zeit und Gerät; eine nachträgliche Änderung am Protokoll fällt auf | `tst_digiablage::protokollInhalt`, `tst_digiablage::protokollManipulation` |
| M3 | Abgleich der digitalen Wertung mit dem Turnierergebnis | erfüllt | Ausdruck nennt jede Abweichung | `tst_digilisten::abgleichOhneAbweichung`, `tst_digilisten::abgleichMitAbweichung` |
| M4 | Fehlende Unterlagen und Unstimmigkeiten vor dem Turnier finden | erfüllt | „Veranstaltung prüfen“: Meldestand, Lizenzen, Wertungsgericht, Zeitplan | `tst_veranstaltungspruefung::meldestandDerEsv`, `tst_veranstaltungspruefung::mindestzahlDerWertungsrichter` |
| M5 | Unzulässige Doppelstarts erkennen | erfüllt | nach der Tabelle der TSO, vor dem Start | `tst_doppelstart::matrixWieTso`, `tst_doppelstart::hinweislisteVorDemStart` |
| M6 | Zeitplan der Veranstaltung rechnen und mit dem Lauf abgleichen | erfüllt | mit Pausen nach den Regeln und Prognose | `tst_zeitplan::regelnDtv`, `tst_zeitplan::prognoseLaufenderBlock` |
| M7 | Einsatz der Wertungsrichter planen | erfüllt | prüft Lizenz, Verfügbarkeit und gleichzeitige Einsätze | `tst_personalplan::gleichzeitig`, `tst_personalplan::regelnImWertungsgericht` |
| M8 | Ergebnisse als Webseiten | erfüllt | ohne Daten, die nicht öffentlich sind | `tst_html::platzierungenWieKern`, `tst_html::escapingUndDatenschutz` |
| M9 | Kein Ergebnis vor der Siegerehrung | erfüllt | Der Live-Export hält zurück | `tst_html::liveExportHaeltZurueck` |
| M10 | Saalmonitor | erfüllt | laufende Runde, Auslosung und Ergebnis | `tst_monitor::laufendeRundeMitAuslosung` |
| M11 | Tablet für die Turnierleitung | erfüllt | Stand aller Flächen; Kopplung mit Code | `tst_leitung::uebersichtTagUndFlaeche`, `tst_leitung::kopplungRichtigFalschSperre` |
| M12 | Check-in am Terminal | erfüllt | Paare melden sich selbst an | `tst_terminal::sucheFindetDasPaar`, `tst_terminal::ueberHttp` |
| M13 | Turniere nach WDSF-Regeln mit absoluter Wertung | erfüllt | AJS 3.0 und AJS 24, gegen die Testwerte der Rechentabellen | `tst_ajs::testvektoren`, `tst_ajs24::turnier` |
| M14 | Unveränderte Regeldateien | erfüllt | Prüfsumme jeder mitgelieferten Regeldatei | `tst_regelpruefsummen::mitgelieferteDateienUnveraendert` |
| M15 | Fehlerberichte ohne Kennwörter | erfüllt | Geheimes kommt nicht ins Protokoll | `tst_diagnose::geheimesKommtNichtInsProtokoll` |

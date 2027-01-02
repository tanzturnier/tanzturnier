# Prüfrunde 5 vom 2.1.2027, Befundliste

Geprüft wurde `470c2c4c` (`origin/main` vom 2.1.2027, GitHub-Lauf 53268491807 grün) mit allen 27 Prüfern. `taf-regelwerk` lief nicht mit, weil die TAF zurückgestellt ist. Zum Zeitpunkt der Prüfung war nichts behoben. Die Fundstellen gelten für `470c2c4c`.

**Nachtrag 2.1.2027:** Die fünf P1 (R5-BC-1, R5-WS-1, R5-TL-1, R5-NP-1, R5-NP-2) sind behoben, jeder mit Test und Gegenprobe. P2 und P3 sind offen. Die Zahlen unten bleiben, wie sie bei der Prüfung waren.

| Befund | Verhalten jetzt | Test |
|---|---|---|
| R5-BC-1 | Lift-Mehrheit in Vor- und Zwischenrunden steht als Hinweis im Schritt Qualifikation und als offener Punkt vor dem Abschluss, bis disqualifiziert ist. Kreuze bleiben unverändert | `tst_auswertung`: `liftMehrheitInDerVorrunde` |
| R5-WS-1 | Aufgabe oder Verletzung im ersten Tanz geht als „Present“ mit Platz und Runde zur WDSF | `tst_wdsf`: `hochladenStatusUndHindernisse` |
| R5-TL-1 | Eine gewertete Runde lässt sich weder im Ablauf noch auf der Rundenseite neu auslosen, ohne Wertung weiterhin | `tst_auswertung`: `gewerteteRundeBehaeltAuslosung`; Selbsttest `ablauffenster` |
| R5-NP-1 | Hat der Hauptrechner Flächen, Stammdaten oder Turnierliste während der Unterbrechung geändert, verliert der Arbeitsplatz die Sperre mit Meldung; seine Eingabe kommt in die Prüfliste | `tst_netzbetrieb`: `rueckkehrNachGeaendertenFlaechen` |
| R5-NP-2 | Lässt sich eine Eingabe nicht speichern, warnt das Turnierfenster, das Beenden fragt nach, und die Meldung sagt „verloren“ statt „gesichert“ | `tst_netzbetrieb`: `eingabeLaesstSichNichtSichern`, `ungesicherteEingabeKommtSpaeterAn` |

| | P0 | P1 | P2 | P3 | Summe |
|---|---|---|---|---|---|
| von den Prüfern gemeldet, Doppelte einmal (Statistik) | 1 | 9 | 62 | 83 | 155 |
| nach der Gegenprüfung, vier widerlegte weniger | 0 | 5 | 55 | 91 | 151 |
| **davon Befunde, ohne fünf bewusst so gewollte Punkte** | **0** | **5** | **52** | **89** | **146** |

Gemeldet wurden 159 Befunde, vier davon doppelt: R5-DZ-1 = R5-BC-2, R5-DZ-4 = R5-ES-2, R5-DZ-7 = R5-BC-10, R5-MT-4 = R5-MP-2. Vier sind widerlegt (Abschnitt 3).

| Einordnung nach dem Abgleich | P1 | P2 | P3 | Summe |
|---|---|---|---|---|
| neu | 4 | 28 | 59 | 91 |
| bekannt und offen | 1 | 22 | 29 | 52 |
| angeblich erledigt und wieder da | 0 | 2 | 1 | 3 |
| bewusst so, kein Befund (Abschnitt 4) | 0 | 3 | 2 | 5 |

Von den 91 neuen stammen 34 aus einer früheren Korrektur (Folge oder Lücke), 51 nicht, bei 6 ist es unklar.

**So lief die Runde:** Die Prüfer arbeiteten in einer Kopie ohne Git-Historie, alte Berichte und Befundlisten. Sie wussten nicht, was schon bekannt ist, und melden es deshalb auch. Erst danach wurden die schweren Befunde unabhängig nachgestellt und alle mit den früheren Runden abgeglichen.

## 1. Was zuerst ansteht

Fünf P1, alle bestätigt:

- **R5-NP-1, Arbeitsplatz überschreibt den Hauptrechner:** War ein Arbeitsplatz länger als 30 Sekunden getrennt, ersetzt seine nächste Eingabe still, was der Hauptrechner inzwischen an Flächen oder Stammdaten geändert hat. Neu, keine Korrektur als Ursache.
- **R5-NP-2, „gesichert“ stimmt nicht:** Kann ein getrennter Arbeitsplatz nicht auf die Platte schreiben, meldet er trotzdem „gesichert“. Nach einem Neustart sind die Wertungen weg. Bleibt das Programm offen, kommt alles an. Seit dem 31.12. als R2-NP-07 (P3) bekannt, dort zu niedrig eingestuft.
- **R5-BC-1, Lift-Mehrheit wird vergessen:** Erkennt die Mehrheit in Vor- oder Zwischenrunde einen Lift, gibt es danach weder Hinweis noch offenen Punkt noch Eintrag im Turnierbericht. Das Paar tanzt weiter. Lücke der Korrektur zu BC3-2, die nur die Endrunde abdeckt.
- **R5-WS-1, Platz fehlt bei der WDSF:** Wer in der ersten Runde ab dem ersten Tanz aufgibt oder sich verletzt, geht als „Withdrawn“ ohne Platz zur WDSF, obwohl das Programm einen Platz vergibt. Lücke der Änderung `9f91dad2`.
- **R5-TL-1, Neulosen nach der Wertung:** Im Ablauf lässt sich eine gewertete Runde nach „Zurück“ neu auslosen. Bei Formationen werden dabei auch die Gruppen der Wertungsrichter neu gelost; bei 3 zu 3 Stimmen tauschten zwei Teams die Plätze 6 und 7, ohne Hinweis und Vermerk. Lücke der Korrektur UX3-3, die nur den Reiter „Runden“ sperrt.

**Angeblich erledigt und wieder da** (nicht gegengeprüft; R5-FL-1 ist ein Ermessensfall, er galt als „trifft nicht zu“):

- **R5-FL-1 (P2):** Auf der Seite „Zeitplan“ wird die Statusmeldung neben der Überschrift zu einer schmalen Spalte gequetscht und bei großer Schrift abgeschnitten. Dort erledigt geführt: „trifft nicht zu: schon vorhanden: m_stand bricht seit 28223153 um“ (nicht wörtlich „behoben“, Ermessensfall). Der Test (ablauffensterselbsttest.cpp:540) prüft nur die Mindestbreite; der Standtext quetscht bei großer Schrift weiter den Zeitplan. (R2-FL-5 (p2-liste.md:115); bfced00c)
- **R5-MT-7 (P2):** Ohne Verbindung öffnet das Tablet keinen anderen Reiter, und das Tippen bleibt ohne Antwort. Als behoben geführt: „Bei gestörter Verbindung reagieren die Reiter des Tablets nicht“. 4081421b ergänzte nur Zeitgrenze (8 s) und Standzeit, der Reiterklick blieb unverändert; das Alter steht jetzt da. (R2-MT-13 (p2-liste.md:158, 4081421b))
- **R5-CH-3 (P3):** Wie viele Paare je Turnier fehlen, steht bei „Alle Tage“ oder einem Tag nur in der zugeklappten Auswahlliste. „Fehlende Paare je Turnier nicht auf einen Blick“ (pruefung-2026-12-31.md:294) gilt als behoben (:470); die Zahl je Turnier steht weiter nur in der zugeklappten Auswahl. Die Kopfsumme kam hinzu. (CH-3 (31.12.), 3d4a61e2; CI-08)

**Seit dem 30.12. gemeldet, ohne Vermerk einer Behebung:** R5-PF-1, R5-WR-2, R5-MP-3 und R5-WT-1 stehen schon in `pruefung-unabhaengig-2026-12-30.md`. `p2-liste.md` führt nur die P2 der Runden 2 und 3, in `offene-punkte.md` haben wir sie nicht gefunden. Die P2 jenes Berichts sollten einmal ganz gegen die Liste gehalten werden.

**Knapp unter P1** nach der Gegenprüfung: R5-SE-1 (Kreuzvorgabe der zusätzlichen 2. Zwischenrunde), R5-DR-1 (Basic Kombination) und R5-AA-2 (Sperre eines Paares nimmt Webseiten, Feed und TV das ganze Ergebnis).

## 2. Gemeldete Zahlen je Prüfer

Vor Gegenprüfung und mit Doppelten.

| Prüfer | Modell | P0 | P1 | P2 | P3 | Summe |
|---|---|---|---|---|---|---|
| BC, Beisitzer / Chairperson | opus | 0 | 1 | 5 | 4 | 10 |
| DS, Datenschutz und Sicherheit | opus | 0 | 0 | 1 | 1 | 2 |
| DR, DTV-Regelwerk | opus | 0 | 0 | 2 | 3 | 5 |
| DZ, DTV-Zertifizierer | opus | 0 | 0 | 4 | 4 | 8 |
| ES, ESV-Schnittstelle | opus | 0 | 0 | 5 | 3 | 8 |
| GV, Großveranstaltung | opus | 0 | 0 | 2 | 3 | 5 |
| MT, Moderation und Turnierleitung | opus | 0 | 0 | 8 | 3 | 11 |
| NP, Netzwerk-Pechvogel | opus | 0 | 2 | 2 | 2 | 6 |
| SE, Skating-Experte | opus | 0 | 0 | 1 | 1 | 2 |
| TQ, Testqualität | opus | 0 | 0 | 4 | 3 | 7 |
| WC, WDSF-Chairperson | opus | 0 | 0 | 2 | 3 | 5 |
| WR, WDSF-Regelwerk | opus | 0 | 0 | 4 | 4 | 8 |
| WS, WDSF-Schnittstelle | opus | 0 | 2 | 2 | 0 | 4 |
| AA, Abgleich der Ausgaben | sonnet | 0 | 1 | 1 | 2 | 4 |
| CH, Check-in-Helfer | sonnet | 0 | 0 | 1 | 6 | 7 |
| DB, Dauerbetrieb | sonnet | 0 | 0 | 1 | 4 | 5 |
| FL, Fensterlayout | sonnet | 0 | 0 | 4 | 4 | 8 |
| KW, Kassenwart | sonnet | 1 | 1 | 4 | 5 | 11 |
| MP, Moderator und Publikum | sonnet | 0 | 1 | 3 | 2 | 6 |
| PF, Protokollführer | sonnet | 0 | 1 | 1 | 2 | 4 |
| TL, Turnierleiter | sonnet | 0 | 0 | 1 | 3 | 4 |
| TV, Fernsehgrafik | sonnet | 0 | 0 | 1 | 4 | 5 |
| UX, UX Turnierpraxis | sonnet | 0 | 0 | 2 | 9 | 11 |
| VA, Vereins-Admin | sonnet | 0 | 0 | 1 | 1 | 2 |
| VW, Versionswechsel | sonnet | 0 | 0 | 0 | 2 | 2 |
| VL, Video-Laie | sonnet | 0 | 0 | 2 | 3 | 5 |
| WT, Wertungsrichter am Tablet | sonnet | 0 | 0 | 1 | 3 | 4 |
| **Gesamt** |  | **1** | **9** | **65** | **84** | **159** |

## 3. Gegenprüfung

Sechs unabhängige Prüfer (Opus) haben 37 Meldungen nachgestellt: alle P0 und P1 und dazu 27 P2, die schwerer hätten sein können. Sie kannten die gemeldeten Stufen nicht. **Alle übrigen Befunde sind nicht gegengeprüft.** Der Wortlaut steht in den Einzelberichten.

| Kennung | gemeldet | Ergebnis | Stufe danach | Art |
|---|---|---|---|---|
| R5-AA-1 | P2 | bestätigt | P2 | ausgeführt |
| R5-AA-2 | P1 | bestätigt | P2 | ausgeführt |
| R5-BC-1 | P1 | bestätigt | P1 | ausgeführt |
| R5-DR-1 | P2 | bestätigt | P2 | ausgeführt |
| R5-DZ-2 | P2 | teilweise | P2 | ausgeführt |
| R5-DZ-3 | P2 | bestätigt | P2 | ausgeführt |
| R5-DZ-4 | P2 | bestätigt | P2 | ausgeführt |
| R5-ES-2 | P2 | teilweise | P2 | ausgeführt |
| R5-ES-5 | P2 | bestätigt | P2 | ausgeführt |
| R5-KW-1 | P0 | widerlegt | – | ausgeführt |
| R5-KW-2 | P1 | widerlegt | – | ausgeführt |
| R5-KW-4 | P2 | bestätigt | P2 | ausgeführt |
| R5-KW-5 | P2 | bestätigt | P2 | ausgeführt |
| R5-MP-1 | P1 | bestätigt | P2 | ausgeführt |
| R5-MP-2 | P2 | bestätigt | P3 | ausgeführt |
| R5-MT-1 | P2 | teilweise | P3 | ausgeführt |
| R5-MT-2 | P2 | bestätigt | P3 | ausgeführt |
| R5-MT-11 | P2 | bestätigt | P3 | ausgeführt |
| R5-NP-1 | P1 | bestätigt | P1 | ausgeführt |
| R5-NP-2 | P1 | bestätigt | P1 | ausgeführt |
| R5-NP-3 | P2 | bestätigt | P2 | ausgeführt |
| R5-NP-4 | P2 | teilweise | P2 | ausgeführt |
| R5-PF-1 | P1 | bestätigt | P2 | ausgeführt |
| R5-PF-2 | P2 | bestätigt | P2 | ausgeführt |
| R5-SE-1 | P2 | bestätigt | P2 | ausgeführt |
| R5-TL-1 | P2 | bestätigt | P1 | ausgeführt |
| R5-UX-2 | P2 | bestätigt | P3 | ausgeführt |
| R5-VL-2 | P2 | widerlegt | – | ausgeführt |
| R5-WC-1 | P2 | bestätigt | P2 | ausgeführt |
| R5-WR-1 | P2 | bestätigt | P2 | ausgeführt |
| R5-WR-2 | P2 | bestätigt | P2 | ausgeführt |
| R5-WR-3 | P2 | bestätigt | P3 | ausgeführt |
| R5-WS-1 | P1 | bestätigt | P1 | ausgeführt |
| R5-WS-2 | P1 | teilweise | P3 | ausgeführt |
| R5-WS-3 | P2 | bestätigt | P2 | ausgeführt |
| R5-WS-4 | P2 | bestätigt | P2 | gelesen |
| R5-WT-1 | P2 | bestätigt | P3 | ausgeführt |

Widerlegt:

- **R5-KW-1 (gemeldet als P0) und R5-KW-2:** „Löschen …“ lehnt ein Paar mit Startgeld-Buchungen ab (`src/app/stammseiten.cpp:2048`). Der Prüfer hatte die Kernfunktion direkt aufgerufen. Es bleibt eine Lücke von Sekunden: Bucht eine andere Kasse, während die Rückfrage offen ist, wird trotzdem gelöscht. Für sich wäre das ein P3.
- **R5-VL-2:** Die eigene Videovorlage fehlt nach dem Neustart nur in der Probe `--video-bedienen`, nicht im normalen Betrieb.
- **R5-KW-3:** Erst beim Abgleich aufgefallen und am Quelltext bestätigt. Die Rückfrage nennt das bezahlte Startgeld (`src/app/einstellungsseiten.cpp:328-331`, seit R2-KW-6); `src/app/ablauffensterselbsttest.cpp:288` prüft das.

## 4. Kein Befund, bewusst so

- **R5-BC-3 (P2):** WDSF World Open mit drei Wertungsrichtern: nur ein grauer Hinweis, der die Regel nicht nennt, und keine Spur im Bericht. „Die 8 der Regeldatei ist keine genannte Mindestzahl, sondern das kleinste Gericht der absoluten Wertung: einfacher Hinweis.“ Ebenso docs/wdsf-regeln-abgleich.md (Zeile C.3.1). (src/kern/ablaufhinweise.cpp:142-143)
- **R5-DS-2 (P2):** Vorgabebetrieb „ohne Kopplungscode“ gibt jedem WLAN-Gerät die vollen Personendaten frei. „den kopplungscode brauchen wir aktuell nicht“ (Nutzervorgabe); P1-5 nennt schon das aus der Kennung abgeleitete Ersatzgeheimnis: „durch Entscheidung erledigt“ (pruefung-unabhaengig-2026-12-30.md:68-74). arc42 R21. (docs/architektur/mehrplatz.md:530; P1-5)
- **R5-DZ-2 (P2):** Von 97 bis 113 Paaren plant das Programm eine andere Kreuzvorgabe als die TSO-Tabelle. „annahme“: true, „Gedruckt ist 60. Rückmeldung ... richtig ist 97, 80, 48, 24, 12, 6“. (regelwerk/dtv-tso-2027.json:46; docs/tso-2027-abgleich.md, Punkt 5)
- **R5-NP-5 (P3):** Der Hauptrechner bleibt grün, wenn er alle Arbeitsplätze verloren hat. „Der Hauptrechner selbst ist grün, solange kein Konflikt besteht“. (docs/architektur/mehrplatz.md:227; src/netz/ampel.cpp:21)
- **R5-WS-2 (P3):** Nach einer Disqualifikation ab der zweiten Runde bleibt in der WDSF-Datenbank ein Platz leer, alle dahinter stehen einen Platz zu schlecht. „Entscheidung des Nutzers vom 2026-12-20 – Paar wird Letzter der Runde“; Aufrücken nur als Schalter. (regelwerk/wdsf-2027.json:134-135; offene-punkte.md:272)

Zu R5-BC-3: Bewusst ist nur, dass es ein einfacher Hinweis bleibt. Dass der Hinweis die Regel nicht nennt und im Bericht keine Spur bleibt, ist nicht entschieden.

## 5. Nebenbefund der Leitung: Zertifizierungsszenarien laufen auf GitHub nicht

Kein Prüfer hat das gemeldet, es zählt deshalb nicht in der Statistik. Der Linux-Container des Jobs „Tests“ enthält kein `playwright`. `tests/CMakeLists.txt` lässt dann alle Szenarien der Zertifizierung, der Großveranstaltung und der Webseiten weg und gibt nur eine Warnung aus. Der Lauf zu `470c2c4c` ist deshalb mit 206 von 206 Tests grün, ohne dass eines davon gelaufen ist.

Lokal nachgeholt: Großturnier 45 bestanden, 3 übersprungen; Zertifizierung 249 bestanden, 25 Abbrüche (24 ohne Browser, einer nur unter Linux prüfbar), 14 übersprungen und 1 fehlgeschlagen: „WDSF-Turnier, Wertungsrichter tanzt selbst“ (`wertungsrichterzahl.feature:121`). Nach Angabe des Prüfers liegt das an den Testdaten (Paar und Wertungsrichter haben verschiedene WDSF-Nummern), nicht am Programm. Nach der Stufendefinition wäre der Nebenbefund ein P2.

## 6. Vergleich mit Runde 4

| | Runde 4 | Runde 5 |
|---|---|---|
| P0 / P1 gemeldet | 0 / 2 | 1 / 9 |
| P0 / P1 nach Gegenprüfung | 0 / 1 | 0 / 5 |
| neue Befunde | 94 | 91 |
| Summe gemeldet | 97 | 155 |

- **Die Summe ist nicht vergleichbar.** In Runde 4 kannten die Prüfer die offenen Punkte und ließen sie weg, diesmal nicht.
- **P0/P1 und neue Befunde sind vergleichbar.** Die Zahl der bestätigten P1 stieg von 1 auf 5, die der neuen Befunde blieb fast gleich.
- Aus früheren Korrekturen stammen 34 der 91 neuen Befunde. In Runde 4 waren es nach Angabe der Prüfer 63 von 97.
- Drei der fünf P1 sind Lücken früherer Korrekturen, einer war bekannt und zu niedrig eingestuft, einer lag schon länger im Programm.
- **Modellwechsel:** Fensterlayout, Fernsehgrafik, UX und Video-Laie liefen diesmal mit Sonnet statt Opus. Sie meldeten 8, 5, 11 und 5 Befunde, in Runde 4 waren es 3, 4, 7 und 1.
- Das Ziel, zwei Runden hintereinander ohne P0 und P1, ist nicht erreicht. Die Zählung beginnt nach der Behebung neu.

## 7. Entscheidungen und Fragen

- **Nutzer, R5-WS-2:** Ein disqualifiziertes Paar ist nach deiner Entscheidung vom 20.12. Letzter der Runde. In der WDSF-Datenbank bleibt dadurch ein Platz leer. Soll das so bleiben?
- **Nutzer, R5-GV-1 und R5-GV-2:** Übernahme des Hauptrechners durch einen Arbeitsplatz und Digis am Arbeitsplatz sind als eigene Etappen zurückgestellt. Bei drei Sälen hängt daran viel.
- **Nutzer, R5-WC-1:** Sollen die Einzelkreuze im HTML-Export beim WDSF-Turnier bis zum Turnierende zurückgehalten werden? Nach E.8.6.1 ja.
- **ESV, R5-ES-2:** Wie geht die ESV damit um, wenn nach einer Disqualifikation ein Platz doppelt in der Datei steht?
- **DTV:** F III 71.1 und 73.2 nennen Senioren IV Latein, 73.3 und 73.4 nicht. Sind Landesmeisterschaften und offene Turniere zulässig?
- **DTV:** F III 71.1 führt Senioren V in der E-Klasse auch für Latein. Gibt es diese Klasse?
- **DTV, R5-DZ-2:** F I 6.5.4.6 führt bei 97 bis 113 Paaren mit 80 und 60 zu fünf Zwischenrunden, 6.5.1.1 nennt ab 80 Paaren die vierte. Was gilt?
- **DTV:** F I 5.3.2 und Anhang 6 Tabelle 4 widersprechen sich beim Start von Senioren I in der Hauptgruppe, ebenso 6.5.1.2 und 6.5.1.1 bei der Kombination ab 49 Paaren.

## 8. Alle Befunde

Die fünf bewusst so gewollten Punkte stehen der Vollständigkeit halber mit in der Liste.

Die Einordnung stammt aus dem Abgleich mit allen früheren Berichten, `p2-liste.md` und `offene-punkte.md`. Selbst nachgesehen sind „wieder da“, „bewusst so“ und die Widerlegungen; die übrigen Einordnungen sind nicht zweitgeprüft.

| Kennung | Stufe | Befund | Fundstelle | Einordnung | Bezug | Gegenprüfung |
|---|---|---|---|---|---|---|
| R5-BC-1 | P1 | Lift-Mehrheit in Vor- und Zwischenrunde wird nach der Runde vergessen: keine Sperre, kein offener Punkt, nichts im Turnierbericht | `src/kern/auswertung.cpp:1476`, `src/server/digianzeige.cpp:63` | neu, aus Korrektur | BC3-2, f30f2898 | bestätigt |
| R5-NP-1 | P1 | Nach einer längeren Unterbrechung überschreibt ein Arbeitsplatz still, was der Hauptrechner an Flächen oder Stammdaten geändert hat | `src/app/netzhauptrechner.cpp:85`, `src/app/netzbetrieb.cpp:315` | neu | – | bestätigt |
| R5-NP-2 | P1 | Ist die Platte am Arbeitsplatz voll oder der Ordner gesperrt, gehen offline erfasste Wertungen verloren, und das Programm behauptet, sie seien gesichert | `src/app/netzbetrieb.cpp:2972`, `src/app/netzbetrieb.cpp:3611` | bekannt und offen | R2-NP-07 | bestätigt |
| R5-TL-1 | P1 | Im Ablauf lässt sich eine schon getanzte und gewertete Runde neu auslosen, die Rückfrage sagt davon nichts | `src/app/ablaufseite.cpp:4324`, `src/app/runden.cpp:1044` | neu, aus Korrektur | UX3-3, 76f0efe4 | bestätigt, von P2 auf P1 |
| R5-WS-1 | P1 | Wer im ersten Tanz der ersten Runde aufgibt oder sich verletzt, geht als „Withdrawn“ ohne Platz zur WDSF, obwohl das Programm ihm einen Platz gibt | `src/wdsf/wdsfupload.cpp:526`, `src/kern/rundenablauf.cpp:732` | neu, aus Korrektur | 9f91dad2 | bestätigt |
| R5-AA-1 | P2 | Die Webseiten „Alle Paare“ und „Nach Vereinen“ nennen ein disqualifiziertes Paar mit gewöhnlichem Platz, ohne Vermerk | `src/html/paareseite.cpp:141` | neu, aus Korrektur | AA-6 (31.12., 2b35ec6b; pruefung-2026-12-31.md:511) | bestätigt |
| R5-AA-2 | P2 | Ein gesperrtes Paar, das die Vorrunde überstanden hat, macht auf Webseiten, Feed und TV-Export das ganze Turnier zu „Ergebnis wird geprüft“, während Saalmonitor, Web-Schnittstelle und Video das Ergebnis zeigen | `src/html/seitenbau.cpp:454`, `src/feed/feed.cpp:143` | neu, aus Korrektur | R4-MP-1/OP-1 (seitenbau.cpp:452 „R4-MP-1 (OP-1)“; feed.cpp:143) | bestätigt, von P1 auf P2 |
| R5-BC-2 | P2 | Vier Wertungsrichter beim offenen Turnier oder bei der Landesmeisterschaft starten ohne Genehmigung, drei nicht (auch R5-DZ-1) | `src/kern/sonderfaelle.cpp:654`, `src/kern/ablaufgericht.cpp:329` | bekannt und offen | BC3-5 | – |
| R5-BC-3 | P2 | WDSF World Open mit drei Wertungsrichtern: nur ein grauer Hinweis, der die Regel nicht nennt, und keine Spur im Bericht | `src/kern/ablaufhinweise.cpp:149` | bewusst so | src/kern/ablaufhinweise.cpp:142-143 | – |
| R5-BC-4 | P2 | Neun Wertungsrichter aus demselben Land bei einer WDSF-Weltmeisterschaft: weder Warnung noch Vermerk | `src/kern/sonderfaelle.cpp:338`, `docs/wdsf-regeln-abgleich.md:193` | bekannt und offen | docs/veranstaltung-pruefen.md:76, docs/wdsf-regeln-abgleich.md | – |
| R5-BC-5 | P2 | Der automatische Weiterschritt nach der Digi-Abgabe lässt den Vermerk über ein unzulässiges Wertungsgericht aus | `src/app/digiseite.cpp:1219`, `src/app/ablaufseite.cpp:7294` | neu | – | – |
| R5-BC-6 | P2 | Der WDSF-Turnierbericht nennt nach einem Ersatz nur das letzte Wertungsgericht; wer vorher gewertet hat, fehlt | `src/druck/wertungslisten.cpp:735` | neu | – | – |
| R5-CH-1 | P2 | Im Arbeitsbereich „ein Turnier“ zeigt der Paar-Dialog nicht, dass das Paar noch in einem zweiten Turnier startet | `src/app/paarcheckin.cpp:23`, `src/app/startgeld.cpp:369` | neu | – | – |
| R5-DB-1 | P2 | Das offene Fenster „Digi-Protokoll“ baut bei jedem neuen Eintrag die ganze Tabelle neu auf (je Eintrag 120 bis 200 ms) | `src/app/digiseite.cpp:151` | neu | – | – |
| R5-DR-1 | P2 | „Basic Kombination“ (Anhang 8) ist nur für D-Paare als errechnete Fassung möglich; C-Klasse und getanzte Fassung fehlen, und die Prüfung vor dem Start meldet die zulässigen Turniere als Regelverstoß | `regelwerk/dtv-tso-2027.js`, `src/kern/errechnetekombination.cpp:339` | bekannt und offen | docs/tso-2027-abgleich.md:148 und offene Frage 7 (Z. 374) | bestätigt |
| R5-DR-2 | P2 | Die drei ausländischen Wertungsrichter bei Deutschen Meisterschaften (D 8.1.1.4) prüft das Programm nicht | `regelwerk/dtv-tso-2027.js`, `src/kern/auswertung.cpp:1176` | bekannt und offen | R2-DTV-3 | – |
| R5-DS-2 | P2 | Vorgabebetrieb „ohne Kopplungscode“ gibt jedem WLAN-Gerät die vollen Personendaten frei | `src/app/netzbetrieb.cpp:1429`, `docs/architektur/mehrplatz.md:542` | bewusst so | docs/architektur/mehrplatz.md:530; P1-5 | – |
| R5-DZ-2 | P2 | Von 97 bis 113 Paaren plant das Programm eine andere Kreuzvorgabe als die TSO-Tabelle | `regelwerk/dtv-tso-2027.js` | bewusst so | regelwerk/dtv-tso-2027.json:46; docs/tso-2027-abgleich.md, Punkt 5 | teilweise |
| R5-DZ-3 | P2 | Erkennt die Mehrheit in der Endrunde einen Lift, geht es ohne Rückfrage mit Platz für das Paar weiter | `src/kern/auswertung.cpp:284`, `src/kern/abschluss.cpp:110` | neu, aus Korrektur | BC3-2, f30f2898 | bestätigt |
| R5-ES-1 | P2 | Die Ergebnisdatei überträgt für aus der ESV geladene Turniere keine Startgruppe, wenn der Starter keinen Startbucheintrag hat, bei Formationen nie | `src/esv/ergebnis.cpp:1093-1107`, `src/esv/ergebnis.cpp:1063` | neu, aus Korrektur | R2-ESV-4, 6fcd5c88 | – |
| R5-ES-2 | P2 | Jede Disqualifikation gilt als Fehler der Datei; der Ausweg „Trotzdem speichern“ gibt zugleich alle anderen Fehler frei, und der übertragene Platz kollidiert (auch R5-DZ-4) | `src/esv/ergebnis.cpp:1118-1129`, `src/app/exportdialoge.cpp:971-975` | bekannt und offen | docs/schnittstelle-esv.md:470-475 (8.7) | teilweise |
| R5-ES-3 | P2 | Wird der ESV-Dialog während des Sendens geschlossen, bricht das Programm ab, ohne zu sagen, dass das Ergebnis angekommen sein kann | `src/app/exportdialoge.cpp:926`, `src/app/esvausfaelle.cpp:151` | neu | – | – |
| R5-ES-4 | P2 | Nach einer Zeitüberschreitung oder einem Abriss steht „Nicht angenommen“ neben zwei einander widersprechenden Anweisungen | `src/app/exportdialoge.cpp:1365-1374`, `src/esv/esvclient.cpp:303-308` | bekannt und offen | R4-ESV-7 | – |
| R5-ES-5 | P2 | Wer nach der Annahme Angaben ändert, die in der Ergebnisdatei stehen, erfährt nicht, dass der Verband noch den alten Stand hat | `src/app/hauptfenster.cpp:555-561`, `src/kern/ablauf.cpp:220` | neu, aus Korrektur | R2-ESV-8, c213869e | bestätigt |
| R5-FL-1 | P2 | Auf der Seite „Zeitplan“ wird die Statusmeldung neben der Überschrift zu einer schmalen Spalte gequetscht und bei großer Schrift abgeschnitten | `src/app/zeitplanseite.cpp:139-163` | **wieder da** | R2-FL-5 (p2-liste.md:115); bfced00c | – |
| R5-FL-2 | P2 | Wird ein veröffentlichter Zeitplan geändert, macht die neue Statusmeldung das Hauptfenster bei großer Schrift breiter als den Bildschirm | `src/app/zeitplanseite.cpp:139-163` | neu | verwandt R2-FL-5 (p2-liste.md:115) | – |
| R5-FL-5 | P2 | Der Vorlagen-Editor der Videoausgabe ist bei großer Schrift höher als der Bildschirm, „Übernehmen und schließen“ und „Abbrechen“ liegen außerhalb | `src/app/videoeditor.cpp:511` | neu | – | – |
| R5-FL-7 | P2 | Im Fenster „KI-Assistent“ werden bei großer Schrift alle Texte rechts abgeschnitten, sobald der Assistent erlaubt wird | `src/app/assistentdialog.cpp:93-101` | neu | – | – |
| R5-GV-1 | P2 | Fällt der Hauptrechner ganz aus, kann kein Arbeitsplatz übernehmen | `src/app/netzdialoge.h:9`, `docs/hilfe-turniertag.md:308` | bekannt und offen | offene-punkte.md:23 | – |
| R5-GV-2 | P2 | Digital gewertet wird nur am Hauptrechner, bei drei Sälen laufen alle Digi-Turniere über einen Rechner | `src/app/turnierfenster.cpp:652` | bekannt und offen | offene-punkte.md:20; mehrplatz.md E8 | – |
| R5-KW-4 | P2 | Beim Nachtragen nach Hauptrechnerwechsel fallen Zahlung und Rücknahme verschiedener Tage und Kassen stillschweigend weg | `src/kern/startgeld.cpp:250-277`, `src/app/netzvergleich.cpp:308` | bekannt und offen | R4-KW-3 | bestätigt |
| R5-KW-5 | P2 | Nach „Sicherung wiederherstellen“ sind spätere Zahlungen aus den Büchern, die Liste dazu steht nur in der Rückfrage | `src/app/sicherungsdialog.cpp:292-330`, `src/daten/sicherung.cpp:542` | neu, aus Korrektur | R2-KW-9, 82cbb1f4 | bestätigt |
| R5-KW-6 | P2 | Für den Tagesabschluss fehlt die Summe je Kasse und Tag | `src/druck/startgeldlisten.cpp:380-387`, `src/kern/startgeld.cpp` | bekannt und offen | R2-KW-4 | – |
| R5-MP-1 | P2 | Die Urkunde schneidet Paarnamen schon bei gewöhnlicher Länge mit „…“ ab | `src/druck/urkunden.cpp:790`, `src/druck/zeichnen.cpp:1261-1262` | neu | docs/namenskuerzung.md:33 | bestätigt, von P1 auf P2 |
| R5-MP-3 | P2 | In der Endrunde und vor der Siegerehrung sagt der Saalmonitor nicht, welches Turnier läuft | `src/server/monitorfolge.cpp`, `src/kern/ablaufhindernis.cpp:293` | bekannt und offen | pruefung-unabhaengig-2026-12-30.md:240 | – |
| R5-MP-4 | P2 | Im Webexport sind zwei gleich benannte Turniere verschiedener Turnierform nicht zu unterscheiden | `src/html/seitenbau.cpp:174-175`, `src/server/monitorfolge.cpp` | bekannt und offen | R4-MP-2 (pruefung-2027-01-01-runde-4.md:145) | – |
| R5-MT-3 | P2 | Bei gemeinsam getanzten Turnieren sagt keine Liste zur Ansage, welches Paar in welchem Turnier startet | `src/server/leitungsdaten.cpp:326`, `src/server/leitungsdaten.cpp:128` | bekannt und offen | MOD3-2 (pruefung-2027-01-01.md:100); offene-punkte.md:128 | – |
| R5-MT-5 | P2 | Bei Solotänzen zeigt das Tablet nur Startnummern, die Namen stehen in anderer Reihenfolge in einem anderen Reiter | `src/server/leitungsdaten.cpp:362`, `src/server/web/app.js:980` | neu | verwandt R4-MT-6 | – |
| R5-MT-6 | P2 | Der Siegerehrung am Tablet fehlen die Vermerke der gedruckten Siegerehrungsliste | `src/server/leitungsdaten.cpp:775`, `src/druck/moderationslisten.cpp:120` | neu | – | – |
| R5-MT-7 | P2 | Ohne Verbindung öffnet das Tablet keinen anderen Reiter, und das Tippen bleibt ohne Antwort | `src/server/web/app.js:1135`, `src/server/web/app.js:1172` | **wieder da** | R2-MT-13 (p2-liste.md:158, 4081421b) | – |
| R5-NP-3 | P2 | Kann der Hauptrechner nicht speichern, erfährt es der Arbeitsplatz bei Check-in und Startgeld, bei Wertungen aber nicht | `src/app/netzbetrieb.cpp:3084`, `src/app/netzbetrieb.cpp:3053` | neu, aus Korrektur | GV-04 (2f29bfc7) | bestätigt |
| R5-NP-4 | P2 | Der abgelöste Hauptrechner wird zum Beenden aufgefordert, ohne Hinweis, dass seine eigenen Eingaben seit der Trennung am neuen fehlen | `src/app/netzstatus.cpp` | neu, aus Korrektur | 019f713c (P1-11/NP-1) | teilweise |
| R5-PF-1 | P2 | Ein schon übernommener Kreuzzettel lässt sich durch bloßes Tippen ändern; ein Kreuztausch verfälscht das Ergebnis ohne jeden Hinweis | `src/app/zetteltabelle.cpp:84`, `src/app/ablaufseite.cpp:5700` | bekannt und offen | pruefung-unabhaengig-2026-12-30.md:228 | bestätigt, von P1 auf P2 |
| R5-PF-2 | P2 | Die Warnung „Starterfeld passt nach einer Korrektur nicht mehr“ fehlt im Schritt Qualifikation, dort wird die nächste Runde ohne Rückfrage angelegt | `src/kern/ablaufhinweise.cpp:476` | neu, aus Korrektur | PF-3 (31.12.) | bestätigt |
| R5-SE-1 | P2 | Bei 13 bis 24 Paaren verlangt eine zusätzliche 2. Zwischenrunde die Hälfte der Paare als Kreuze statt sechs | `src/kern/ablauf.cpp:94`, `src/kern/qualifikation.cpp` | bekannt und offen | P3-1 (pruefung-2026-12-30.md:30) | bestätigt |
| R5-TQ-1 | P2 | Sieben wichtige Knöpfe können ohne Wirkung sein, ohne dass ein Test es merkt | `src/app/ablaufseite.cpp:291`, `src/app/ablaufseite.cpp:884` | neu, Herkunft unklar | R2-TQ-1 (bfced00c, 53d56313) | – |
| R5-TQ-2 | P2 | Zwei Schutzschritte beim Übernehmen vom Arbeitsplatz sind nicht getestet | `src/app/netzuebernahme.cpp:73`, `src/app/netzuebernahme.cpp:84` | neu | – | – |
| R5-TQ-3 | P2 | Wiederherstellen trotz misslungener Vorsicherung bliebe unbemerkt | `src/daten/sicherung.cpp:619` | neu | – | – |
| R5-TQ-5 | P2 | Unter Windows und macOS läuft die Testreihe nicht von selbst | `.github/workflows/paket.yml:49`, `.github/workflows/build.yml:1` | bekannt und offen | offene-punkte.md:156 | – |
| R5-TV-1 | P2 | Bei „Ausgeschiedene“ steht der erreichte Platz als kleinste Zeile unter dem Verein | `src/app/videoszene_einteilung.cpp:414`, `src/app/videozeichnen.cpp:921` | neu | – | – |
| R5-UX-1 | P2 | Druckdialog der Endrunde bietet Auslosungslisten gesperrt an und verlangt eine Auslosung auf einer „Runden-Seite“ (unklar) | `src/druck/listen.cpp:653` | bekannt und offen | R2-UX-13 | – |
| R5-VA-1 | P2 | Die Adresse für Anzeigen und in der Statuszeile kann eine nicht erreichbare Netzadresse sein | `src/app/serverbetrieb.cpp:27-35`, `src/app/displaysdialog.cpp:101-130` | neu | – | – |
| R5-VL-1 | P2 | Bei gewählter Gruppe zeigt der Reiter "Bewegung" nur die Werte eines Teils, und der farbige Grund fährt nicht mit dem Text herein | siehe Einzelbericht | neu, Herkunft unklar | – | – |
| R5-WC-1 | P2 | Der HTML-Export veröffentlicht beim laufenden WDSF-Turnier nach jeder Vorrunde die Kreuze jedes Wertungsrichters | `src/html/seitenbau.cpp:508-512`, `src/html/htmlexport.h:93` | neu | – | bestätigt |
| R5-WC-2 | P2 | Englische Listen und Webseiten nennen eine Weltmeisterschaft „WDSF WM“, die deutsche Webseite dagegen „WDSF World Championship“ | `src/html/seitenbau.cpp:866`, `src/druck/listen.cpp:129` | bekannt und offen | R2-WC-6 | – |
| R5-WR-1 | P2 | Endzeiten für Kinder und Junioren bei Stage und Disco sind eine Stunde zu spät | `src/kern/planregeln.cpp:45`, `src/kern/planregeln.cpp:210` | neu | – | bestätigt |
| R5-WR-2 | P2 | Solo ohne „Female“ oder „Male“ im Namen läuft als Paarturnier mit falschem Ablauf | `src/wdsf/wdsfimport.cpp:361`, `src/wdsf/wdsfimport.cpp:2142` | bekannt und offen | pruefung-unabhaengig-2026-12-30.md:264 | bestätigt |
| R5-WR-4 | P2 | Bei Open mit 137 bis 140 Paaren schlägt das Programm 16 statt 12 Freilose vor | `src/kern/rundenablauf.cpp:274`, `src/wdsf/wdsfrangliste.cpp:59` | bekannt und offen | R4-WR-3 | – |
| R5-WS-3 | P2 | Ein nie hochgeladenes WDSF-Ergebnis lässt sich ohne Erinnerung abschließen, auch nach einem Absturz mitten im Hochladen | `src/kern/auswertung.cpp:1500`, `src/app/verbandsaktionen.cpp:368` | bekannt und offen | offene-punkte.md:30; R4-WS-6 | bestätigt |
| R5-WS-4 | P2 | Kommt während des offenen Hochladen-Dialogs eine Korrektur von einem anderen Rechner, gilt sie als hochgeladen | `src/app/verbandsaktionen.cpp:368`, `src/kern/auswertung.cpp:1346` | bekannt und offen | R4-WS-6 | bestätigt |
| R5-AA-3 | P3 | Die gedruckte Siegerehrungsliste und die Urkunden weisen nicht darauf hin, dass ein Paar vorläufig gesperrt ist | `src/druck/urkunden.cpp:271`, `src/druck/unterlagen.cpp:395` | neu | docs/expertenmodus.md:19; src/druck/listen.cpp:3252,3328 | – |
| R5-AA-4 | P3 | Der TV-Export gibt geteilte Plätze nur als erste Zahl aus, alle anderen Ausgaben als Bereich | `src/tvexport/tvexport.h:19` | bekannt und offen | pruefung-2027-01-01-runde-4-einzelberichte.md:57 | – |
| R5-BC-7 | P3 | Der „Competition Report“ sagt nicht, dass Ersatz, Disqualifikationen vor dem Finale und Vorkommnisse nur im anderen Bericht stehen | `src/druck/wertungslisten.cpp:801` | neu | – | – |
| R5-BC-8 | P3 | „Paar fehlt auf dem Bogen“ öffnet bei WDSF-Turnieren abgegebene Bögen ohne das Kennwort der Chairperson | `src/app/digianbindung.cpp:149`, `src/app/digiseite.cpp:662` | bekannt und offen | pruefung-2027-01-01-runde-4-einzelberichte.md:87 (bei R4-BC-2) | – |
| R5-BC-9 | P3 | Entsperren eines DTV-Bogens geht ohne Namen; vorbelegt ist der Anmeldename des Rechners | `src/app/digiseite.cpp:678`, `src/server/digidienst.cpp:342` | neu | – | – |
| R5-BC-10 | P3 | Die Beispielausdrucke zeigen keine Regelwerksfassung, sondern „nach (nicht geladen)“ (auch R5-DZ-7) | `src/app/demo.cpp:7484`, `src/app/main.cpp:277` | bekannt und offen | R2-DTV-Z-06, Z7 | – |
| R5-CH-2 | P3 | Auf der Startseite ist der Weg zum Check-in nur ein kleiner grauer Verweis oder das Menü „Turnier“ | `src/app/uebersicht.cpp:879`, `src/app/hauptmenue.cpp:114` | bekannt und offen | pruefung-unabhaengig-2026-12-30.md:384 | – |
| R5-CH-3 | P3 | Wie viele Paare je Turnier fehlen, steht bei „Alle Tage“ oder einem Tag nur in der zugeklappten Auswahlliste | `src/app/checkin.cpp` | **wieder da** | CH-3 (31.12.), 3d4a61e2; CI-08 | – |
| R5-CH-4 | P3 | Der Text bei „Nichts gefunden“ sagt nicht, wo ein neues Paar oder ein Partnerwechsel erfasst wird, und passt am Hauptrechner selbst nicht | `src/app/checkintexte.cpp:285` | neu, aus Korrektur | 99154cf2 (CI-02 bis CI-06) | – |
| R5-CH-5 | P3 | Ein Tippfehler im Vereinsnamen findet nichts, ein Tippfehler im Nachnamen schon | `src/kern/checkin.cpp:406` | neu, aus Korrektur | CH-2 (31.12.), 3d4a61e2 | – |
| R5-CH-6 | P3 | Im Paar-Dialog stehen Fachbegriffe ohne Erklärung, und die Rückfrage zur Einstufung sagt nicht, wen man fragen soll | `src/app/checkin.cpp:431`, `src/app/checkin.cpp:510` | neu, aus Korrektur | R2-CH-2, b126910d | – |
| R5-CH-7 | P3 | Ein Helfer kann im Check-in ohne Rückfrage Regeln für die ganze Veranstaltung ändern | `src/app/checkin.cpp` | bekannt und offen | pruefung-unabhaengig-2026-12-30.md:385 | – |
| R5-DB-2 | P3 | Die Warnung „Platte fast voll“ verschwindet, sobald das zweite Sicherungsziel nicht erreichbar ist | `src/app/sicherungsanzeige.cpp:29-47`, `src/daten/sicherung.cpp:123` | neu, aus Korrektur | R2-DB-6 (bc60df7a) | – |
| R5-DB-3 | P3 | Saalmonitor und Webanzeigen bleiben nach einem einzelnen fehlgeschlagenen Abruf still auf dem alten Stand | `src/server/web/app.js:251-255` | neu | – | – |
| R5-DB-4 | P3 | Digi-Protokoll und Bögen wachsen im Arbeitsspeicher über die ganze Veranstaltung und liegen am Ende über den Speicherzielen aus arc42 | `src/server/digiprotokoll.cpp`, `src/server/digiablage.cpp` | neu | verwandt D3-2 | – |
| R5-DB-5 | P3 | In der wiederholten Stunde der Herbstumstellung gilt eine ältere Sicherung als die neueste | `src/daten/sicherung.h:4-5`, `src/daten/sicherung.cpp` | neu, aus Korrektur | R4-NP-3 | – |
| R5-DR-3 | P3 | Der offene Punkt „ESV-Ergebnisdatei nicht erstellt“ nennt mit TSO D 7.2 die falsche Regel | `src/kern/abschluss.cpp:137` | neu, aus Korrektur | d1f14d22 | – |
| R5-DR-4 | P3 | Die Zahl der Nationen bei internationalen Turnieren und Einladungsturnieren mit internationaler Beteiligung wird nicht geprüft | `src/kern/ablaufhinweise.cpp`, `regelwerk/dtv-tso-2027.js` | bekannt und offen | R2-DTV-4 | – |
| R5-DR-5 | P3 | Die Liste `nichtUmgesetzt` der Regeldatei verschweigt Lücken bei Breitensportpaaren und Breitensportwettbewerben | `regelwerk/dtv-tso-2027.js`, `src/kern/modell.h:84` | neu | verwandt: docs/wettbewerbsarten/README.md:6, R2-DTV-4 | – |
| R5-DS-1 | P3 | Doku nennt den unsicheren Zustand als Werkseinstellung, Code und restliche Doku das Gegenteil | `docs/architektur/digi-kommunikation.md:254`, `src/server/webserver.h:149` | neu, aus Korrektur | P1-7 (9eaca41a) | – |
| R5-DZ-5 | P3 | Der Turnierbericht nennt unentschuldigt fehlende Paare nur als Zahl | `src/druck/unterlagen.cpp:387` | neu | – | – |
| R5-DZ-6 | P3 | Die Checkliste auf dem Deckblatt lässt vorgeschriebene Unterlagen aus | `src/druck/unterlagen.cpp:1085` | neu | – | – |
| R5-DZ-8 | P3 | Einzahl falsch in zwei Listen | `src/druck/listen.cpp:2231`, `src/druck/veranstaltungslisten.cpp:332` | neu | – | – |
| R5-ES-6 | P3 | Der akademische Titel aus der ESV geht als Teil des Vornamens an den Verband zurück | `src/esv/esvimport.cpp:218` | neu | – | – |
| R5-ES-7 | P3 | Starter ohne ID in der Startliste bekommen alle die ID 0; beim erneuten Abruf verschwindet eines von zwei solchen Paaren | `src/esv/esvimport.cpp:290`, `src/abgleich/personenabgleich.cpp:83` | neu | – | – |
| R5-ES-8 | P3 | Lehnt die ESV eine Ausfallmeldung ab, fehlt im Dialog ihre nähere Angabe | `src/app/esvausfaelle.cpp:145`, `src/app/exportdialoge.cpp:1367-1369` | bekannt und offen | R4-ESV-6 | – |
| R5-FL-3 | P3 | Das Fenster „Serienwertung“ ist bei großer Schrift höher als der Bildschirm | `src/app/serienfenster.cpp:221-225` | neu | 51b22f48 | – |
| R5-FL-4 | P3 | In der Videosteuerung wird die Überschrift über dem Sendebild rechts mitten im Wort abgeschnitten | `src/app/videofenster.cpp:3229-3237` | neu | – | – |
| R5-FL-6 | P3 | Bei 144 dpi sind das Turnierfenster 6 Punkte zu hoch und die Layout-Designer in breiterer Schrift 53 Punkte zu breit; die eigene Layoutprüfung schlägt auf dem Mac fehl | `src/app/layoutselbsttest.cpp` | bekannt und offen | pruefung-2027-01-01-runde-4.md:211; runde-4-einzelberichte.md:863; G-A11 (pruefung-2027-01-01.md:185) | – |
| R5-FL-8 | P3 | Im HTML-Export sind bei großer Schrift die Einträge der schmalen Auswahlfelder abgeschnitten | `src/app/exportdialoge.cpp` | neu | verwandt R2-FL-11 (pruefung-2026-12-31-runde-2.md:631) | – |
| R5-GV-3 | P3 | Nach dem ersten Kreuz lässt sich am Check-in kein Paar mehr nachmelden, und das Fenster nennt weder den Grund noch den Weg der Turnierleitung | `src/app/checkin.cpp:588`, `src/kern/checkin.cpp:467` | neu, aus Korrektur | 019f713c | – |
| R5-GV-4 | P3 | Ein eingechecktes Paar, das nicht mittanzen durfte, steht nach der vorgeschlagenen Lösung als „fehlt“ da, ohne Spur im Turnierbericht | `src/kern/nachtrag.cpp:287` | neu, aus Korrektur | R4-GV-1 (33bd3c83) | – |
| R5-GV-5 | P3 | Das Digi sagt auf Deutsch nicht, was zu tun ist, wenn der Zettel schon von Papier eingegeben wurde | `src/app/digiabgabe.cpp:105`, `src/server/web/digi/digi.js:347` | neu | – | – |
| R5-KW-7 | P3 | „Je Verein“ geht nicht auf, sobald ein Paar überzahlt hat | `src/druck/startgeldlisten.cpp`, `src/kern/startgeld.h` | neu, aus Korrektur | R2-KW-4, ccc75718 | – |
| R5-KW-8 | P3 | Lücken im Beleg: keine fortlaufende Belegnummer, keine zahlende Person, kein Grund bei der Zahlung, keine Sammelquittung je Verein | `src/druck/startgeldlisten.cpp`, `src/app/startgeld.cpp` | bekannt und offen | R4 kassenwart „Quittung und Nachweis“; R2-KW-4 | – |
| R5-KW-9 | P3 | Eine beschädigte Buchung in der Datei wird teils ohne Meldung verworfen oder als bar gelesen | `src/daten/speicher.cpp:1756-1762` | neu, aus Korrektur | V-5 (31.12.) | – |
| R5-KW-10 | P3 | Auf der Quittung eines abgemeldeten Paares fehlt die Startnummer | `src/druck/startgeldlisten.cpp` | neu | – | – |
| R5-KW-11 | P3 | Im Reiter „Startgeld“ lässt sich die Gebühr nach Zahlungen ohne Rückfrage und ohne Spur ändern | `src/app/seiten.cpp:1701-1721` | bekannt und offen | R2-KW-11 | – |
| R5-MP-2 | P3 | Siegerehrungsliste und Ergebnisliste kürzen lange Namen und Vereine, die angesagt werden müssen (auch R5-MT-4) | `src/druck/zeichnen.cpp:158` | bekannt und offen | CP-6 (pruefung-2026-12-30.md:109) | bestätigt, von P2 auf P3 |
| R5-MP-5 | P3 | Ein paar lange Namen verkleinern die ganze Monitorliste auf aus der Ferne schwer lesbare Schrift | `src/server/web/app.js`, `src/server/monitorfolge.h` | bekannt und offen | R2-MOD-5 (pruefung-2026-12-31-runde-2.md:498) | – |
| R5-MP-6 | P3 | „Nationen und Vereine“ zählt fehlende Nationen als Nation | `src/druck/listen.cpp:2460-2474` | neu | – | – |
| R5-MT-1 | P3 | Rückt bei der WDSF ein Paar nach, nennen „Qualifizierte Paare“ auf Papier und Tablet das zurückgezogene weiter und zählen eines zu viel | `src/druck/listen.cpp:2108`, `src/server/leitungsdaten.cpp:531` | neu, aus Korrektur | TV3-2 (p2-liste.md:188, 434309a6) | teilweise, von P2 auf P3 |
| R5-MT-2 | P3 | Der Reiter „Wertung“ zeigt die Endplätze ohne den Hinweis „nicht verlesen“, den der Reiter „Ergebnis“ im selben Moment trägt | `src/server/web/app.js:1036`, `src/server/leitungsdaten.cpp:720` | neu, aus Korrektur | R2-MT-4 (8ae4fac7) | bestätigt, von P2 auf P3 |
| R5-MT-8 | P3 | Musikthema und Trainer einer Formation fehlen auf Vorstellungsliste und Tablet | `src/druck/moderationslisten.cpp:235`, `src/server/leitungsdaten.cpp:326` | neu | – | – |
| R5-MT-9 | P3 | Zeitplan und Besetzung am Tablet beginnen immer ganz oben, der laufende Punkt liegt weit unten | `src/server/web/app.js:785`, `src/server/web/app.js:849` | neu | – | – |
| R5-MT-10 | P3 | Bei gemeinsam getanzten Turnieren erklärt das Tablet die Plätze laut Gesamtergebnis nicht und zeigt eine leere Siegerehrung | `src/server/leitungsdaten.cpp:830`, `src/druck/listen.cpp:2816` | neu | – | – |
| R5-MT-11 | P3 | Reißt die Verbindung in den ersten Sekunden nach dem Verbinden lautlos ab, zeigt das Tablet den alten Stand dauerhaft ohne Hinweis | `src/server/web/app.js:238` | neu, aus Korrektur | MT3-2 (p2-liste.md:166, 5f31ad07) | bestätigt, von P2 auf P3 |
| R5-NP-5 | P3 | Der Hauptrechner bleibt grün, wenn er alle Arbeitsplätze verloren hat | `src/netz/ampel.cpp` | bewusst so | docs/architektur/mehrplatz.md:227; src/netz/ampel.cpp:21 | – |
| R5-NP-6 | P3 | Nach einem Stromausfall sagt das Programm nicht, dass es unterbrochen wurde und welcher Stand gilt | `src/app/diagnoseanbindung.cpp:349`, `src/diagnose/flugschreiber.h:37` | neu | – | – |
| R5-PF-3 | P3 | Der Bildschirmzettel steht gegenüber dem Papier gedreht, und die Summenzeile des Papiers hat kein Gegenstück | `src/app/zetteltabelle.h:18` | bekannt und offen | pruefung-unabhaengig-2026-12-30.md:231 | – |
| R5-PF-4 | P3 | Die Schnelleingabe nimmt bei einer zweimal getippten Startnummer das Kreuz ohne Meldung zurück | `src/app/tanzmaske.cpp:1053` | neu | – | – |
| R5-SE-2 | P3 | Vorrunde mit 11 Paaren und Gleichstand bis Platz 8: nach einer Disqualifikation wird eine Endrunde mit fünf als „nicht geregelt“ angeboten | `src/kern/qualifikation.cpp` | neu | – | – |
| R5-TL-2 | P3 | In der Turnierliste links brechen Turniernamen mitten im Wort ab („Hauptgru / D / Standarc“) | `src/app/seitenleiste.cpp:75` | neu, aus Korrektur | 1bc544fe | – |
| R5-TL-3 | P3 | Rückfrage beim Herausnehmen eines Wertungsrichters spricht eine Wertungsrichterin mit „ihn“ und „Seine“ an | `src/app/gerichtstext.cpp:104`, `src/app/ablaufseite.cpp:6566` | neu, aus Korrektur | 39fbd5af, 962144ca | – |
| R5-TL-4 | P3 | Rückfragen bei mehreren offenen Turnierfenstern nennen das Turnier nicht | `src/app/systemmeldung.cpp:85`, `src/app/ablaufseite.cpp:4325` | neu | – | – |
| R5-TQ-4 | P3 | Annahme eines Auftrags unter fremder Rechnerkennung ist nicht getestet | `src/netz/verbindung.cpp:493` | neu | – | – |
| R5-TQ-6 | P3 | Drei Testfälle fallen auf einem langsamen Rechner durch | `src/netz/tst_netzverbindung.cpp:505`, `src/netz/tst_netzverbindung.cpp:656` | neu, Herkunft unklar | – | – |
| R5-TQ-7 | P3 | Eine Prüfung ist immer wahr, ein Testfall prüft nichts | `tests/tst_ablaufplan.cpp:456`, `tests/tst_zeitplan.cpp:208` | bekannt und offen | R4-TQ-8 / R2-TQ-11 | – |
| R5-TV-2 | P3 | Der Zwischenstand nach Skating sagt nicht, dass die kleinste Summe führt | `src/app/videoszene_stand.cpp:608` | bekannt und offen | R2-TV-5 (pruefung-2026-12-31-runde-2.md:559) | – |
| R5-TV-3 | P3 | Das Podest schneidet lange Vereinsnamen mit „…“ ab, obwohl die Karte Platz für eine zweite Zeile hätte | `src/app/videozeichnen.cpp:1310` | neu | – | – |
| R5-TV-4 | P3 | Im DTV-Satz wird der Verein in der Bauchbinde sehr klein und am Ende abgeschnitten, obwohl der Balken darüber doppelt so breit ist | `src/app/assets/videosaetze/erzeugen.py:276` | bekannt und offen | TV-N5 (pruefung-2026-12-30.md:131) | – |
| R5-TV-5 | P3 | Die Selbstprüfung der Videobilder (`--video-beispiele`) schlägt wegen zweier veralteter Erwartungen fehl | `src/app/videozeichnen.cpp:3412`, `src/app/videoszene_stand.cpp:247` | bekannt und offen | TV3-4 (pruefung-2027-01-01.md:1133); runde-4.md:210 | – |
| R5-UX-2 | P3 | Ein Klick auf das Häkchen „Abweichende Zahl … genehmigt“ im Abschluss nimmt die Genehmigung ohne Rückfrage zurück (Gewohnheit) | `src/app/ablaufseite.cpp:2225-2238`, `src/kern/ablaufgericht.cpp:361` | neu | – | bestätigt, von P2 auf P3 |
| R5-UX-3 | P3 | „Angekreuzt steht die Nummer trotzdem auf dem gedruckten Zettel“ verwechselt Häkchen mit Wertungskreuz (unklar) | `src/app/ablaufseite.cpp:5101` | neu, aus Korrektur | UX3-1, dd8e17cd | – |
| R5-UX-4 | P3 | Das Kürzel „(A)“ für Ausfall steht neben dem Wertungsrichter A (unklar) | `src/app/ablaufseite.cpp:5142`, `src/app/tanzmaske.cpp:588` | neu | – | – |
| R5-UX-5 | P3 | Reiter und Überschrift nennen für dieselbe Runde verschiedene Paarzahlen (unklar) | `src/app/turnierfenster.cpp:516` | bekannt und offen | R2-TL-6, TL-12 | – |
| R5-UX-6 | P3 | Wertungszettel heißen mal „Zettel“, mal „Bogen“, auch auf derselben Seite (unklar) | `src/app/digiseite.cpp:888`, `src/app/digistand.cpp:232` | bekannt und offen | R4-UX-7 | – |
| R5-UX-7 | P3 | Für das Turnierende gibt es drei Namen: Reiter „Abschluss“, Schritt „Turnierende“, Plakette „fertig · Turnierende offen“ (unklar) | `src/app/turnierfenster.cpp:144`, `src/app/anzeigenamen.cpp:31` | neu, aus Korrektur | 7bb1d161 | – |
| R5-UX-8 | P3 | „1 Fehler (nicht mehr korrigierbar)“ steht neben einem Knopf, der genau diesen Punkt bearbeiten lässt (unklar) | `src/kern/ablaufhindernis.cpp:577`, `src/app/ablaufseite.cpp:7067` | neu, aus Korrektur | bcec2f01, 628d5a99 | – |
| R5-UX-9 | P3 | Das Menü „Turnier“ mischt Turniertag und Verwaltung, darunter „Startgeld …“ direkt vor „Startgelder festlegen …“ (zu viel) | `src/app/hauptmenue.cpp:105-147` | bekannt und offen | pruefung-unabhaengig-2026-12-30.md:400 | – |
| R5-UX-10 | P3 | Auf dem Hauptschirm stehen „Webserver: http://…“ und Zählzeilen mit „Turnier(e) … Fläche(n)“ (unklar) | `src/app/serverbetrieb.cpp:84`, `src/app/fassungstext.cpp:64` | neu | – | – |
| R5-UX-11 | P3 | Löschrückfragen antworten mit Ja/Nein statt mit dem Verb (unklar) | `src/app/einstellungsseiten.cpp:335`, `src/app/stammseiten.cpp:848` | neu, aus Korrektur | 4cb86136 | – |
| R5-VA-2 | P3 | Am Einzelplatz öffnet das Programm beim Start Netzdienste, und im Programm erklärt nichts vorab die Firewall-Frage | `src/app/main.cpp:418`, `src/app/serverbetrieb.cpp:65-91` | neu | – | – |
| R5-VL-3 | P3 | Die gelben Sicherheitsränder können für einen Teil der Einblendung gehalten werden | siehe Einzelbericht | neu, Herkunft unklar | – | – |
| R5-VL-4 | P3 | Die Vorschau springt senkrecht, weil der Hinweistext darüber verschieden viele Zeilen hat | siehe Einzelbericht | neu, Herkunft unklar | – | – |
| R5-VL-5 | P3 | "Baustein", "In Stützpunkte umwandeln" und die Zeiten in "ms" sind für Laien nicht verständlich | siehe Einzelbericht | neu, Herkunft unklar | – | – |
| R5-VW-1 | P3 | Der Stand vom 1.1. öffnet eine neue TSO-2027-Datei, rechnet nach seiner eigenen Revision 18 und sagt in der Rückfrage nicht, dass ein Update fehlt | `regelwerk/dtv-tso-2027.js`, `src/app/hauptfenster.cpp:3385` | neu | – | – |
| R5-VW-2 | P3 | Steht in einer von Hand geänderten Datei statt einer Wertungszeile ein anderer Wert, wird die Zeile ohne Meldung geleert | `src/daten/speicher.cpp:2356` | neu, aus Korrektur | 50e12acb | – |
| R5-WC-3 | P3 | Drucksprache und Sprache der Webseiten stehen auch beim WDSF-Turnier auf Deutsch | `src/app/druckoptionen.cpp:43-47`, `src/app/exportdialoge.cpp:651` | bekannt und offen | docs/anforderungen-wdsf.md:239; offene-punkte.md:155 | – |
| R5-WC-4 | P3 | Englische WDSF-Ausdrucke behalten Felder der deutschen Vordrucke | `src/druck/listen.cpp:126-132`, `src/druck/listen.cpp:2206` | bekannt und offen | R4-WC-5 | – |
| R5-WC-5 | P3 | Ein World Open der Jugend mit sieben Wertungsrichtern bekommt eine Warnung zur absoluten Wertung, die dort nicht gilt | `src/kern/ablaufhinweise.cpp:147-152` | neu | – | – |
| R5-WR-3 | P3 | Teacher & Student und Pro-Am können als gewöhnliches Paarturnier laufen | `src/wdsf/wdsfimport.cpp:1134`, `regelwerk/wdsf-2027.js` | bekannt und offen | R4 einzelberichte:1909; R2-WR-1 | bestätigt, von P2 auf P3 |
| R5-WR-5 | P3 | Unbekannte WDSF-Turnierformen starten ohne die Regeln der gemeinten Form | `src/wdsf/wdsfimport.cpp:60` | neu, aus Korrektur | WR-4 vom 31.12. (ed1407d1) | – |
| R5-WR-6 | P3 | Hip Hop Freestyle, Flamenco Duo und Flamenco Solo Triple Dance fehlen | `regelwerk/wdsf-2027.js` | bekannt und offen | offene-punkte.md:58 | – |
| R5-WR-7 | P3 | Stage Solo mit ein oder zwei Herren hat keine gemeinsame Wettbewerbsart | `regelwerk/wdsf-2027.js` | bekannt und offen | R2-WR-6 | – |
| R5-WR-8 | P3 | Die Regeldatei nennt den Startnummernbereich der WDSF „nicht belegt“, obwohl D.4.5 ihn festlegt | `regelwerk/wdsf-2027.js`, `src/kern/startnummern.h:25` | bekannt und offen | pruefung-unabhaengig-2026-12-30.md:280 | – |
| R5-WS-2 | P3 | Nach einer Disqualifikation ab der zweiten Runde bleibt in der WDSF-Datenbank ein Platz leer, alle dahinter stehen einen Platz zu schlecht | `regelwerk/wdsf-2027.js`, `src/wdsf/wdsfupload.cpp:311` | bewusst so | regelwerk/wdsf-2027.json:134-135; offene-punkte.md:272 | teilweise, von P1 auf P3 |
| R5-WT-1 | P3 | Am Gerät fehlt jeder Hinweis, dass eine ausstehende Abgabe nicht angekommen ist, wenn die Freigabe vor der Rückkehr ins Netz endet | `src/server/web/digi/digi.js:556-565`, `mobil/android/app/src/main/java/de/tanzturnier/digi/Wertung.kt:220-223` | bekannt und offen | pruefung-unabhaengig-2026-12-30.md:319 | bestätigt, von P2 auf P3 |
| R5-WT-2 | P3 | Das Merkpunkt-Feld liegt ohne Abstand unter dem Kreuzfeld und ist in der Platzzeile nur etwa 6 mm hoch | `Maske.kt:550` | bekannt und offen | R2-WT-2 (pruefung-2026-12-31-runde-2.md:575) | – |
| R5-WT-3 | P3 | Die Fußtasten („Tanz bestätigen“, „Absenden“, Gruppenwechsel) liegen in allen drei Fassungen knapp unter 12 mm | `mobil/android/app/src/main/java/de/tanzturnier/digi/Maske.kt:130`, `mobil/ios/Digi/Maske.swift:153` | neu | verwandt R2-WT-2; WT-3 (31.12., pruefung-2026-12-31.md:283) | – |
| R5-WT-4 | P3 | Die geloste Startfolge im Solo zeigt in der Platzierungswertung nur die Web-Seite, beide Apps nicht | `src/server/digiauftrag.cpp:168-171`, `src/server/web/digi/digi.js:1603` | bekannt und offen | WR-2 (pruefung-2027-01-01.md:117) | – |

## 9. Was nicht geprüft ist

Alles lief offscreen auf einem zeitweise stark ausgelasteten Mac. Allgemein fehlen Windows und Linux, echte Drucker, Tablets und Hallen-WLAN, die echten Server von ESV und WDSF sowie die Bedienung von Hand.

- **Beisitzer / Chairperson:** Bedienung mit echter Maus und Tastatur: keine sichtbaren Fenster erlaubt. Geprüft über eigene Programme gegen die fertigen Bibliotheken, Ausdrucke und Quelltext. Der vollständige Selbsttest und die vorhandenen Tests wurden nicht gestartet, um den Rechner zu schonen. Zettel und Abgabe an einem echten Digi, auch der Lift-Hinweis im Rundenstand: nur gelesen. Die Kette des Digi-Protokolls wurde nicht durch eigene Eingriffe geprüft. Formation, Solo, JMC und absolute Wertung (AJS): aus Zeitgründen nicht nachgestellt. Verwandtschaft im Wertungsgericht (D 8.3.4, 8.3.5, WDSF C.4.5): Daten dazu erfasst das Programm nicht.
- **Datenschutz und Sicherheit:** GUI-Bedienung (keine Fenster), Windows-Dateirechte, Ordner `mobil/` (Digi-App selbst), echter Mehrplatzlauf über zwei Rechner, Live-Manipulationstest mit Reload geänderter `.digi`/Veranstaltungsdatei (GUI-/Zustandsaufbau; R17 dokumentiert).
- **DTV-Regelwerk:** Teil I, JMC: laut Auftrag zurückgestellt. Teile H, O, P: laut Auftrag nicht gebaut. Diamond Cup: Ablauf gesehen (Vorrunde zwei Drittel, 1. Zwischenrunde die Hälfte, dann 14 und 6), die zugrunde liegenden Bestimmungen der Sportkommission (4.12.3) lagen nicht vor. Beschlüsse der Sportkommission und von SAS/Länderrat: nur die Titel lagen vor, nicht die PDF-Dateien. Nach den Titeln nichts Neueres als 17.11.2026 (SK) und 03.12.2026 (SAS/LR). Anhang 2 (Skating): Regeln und die Beispiele G bis N gelesen, aber nicht mit eigenem Programm nachgerechnet; das ist Sache eines anderen Prüfers. Anhang 5 (Beispiele kombinierter Turniere) und F I 7.1.10: nicht selbst nachgerechnet, nur der vorhandene Test `tst_kombiniert` ausgeführt (39 bestanden). Oberfläche und Ausdrucke: nicht bedient; geprüft wurde der Kern. ### Deckungstabelle | Ziffer | Status | Bemerkung | |---|---|---| | Glossar | stimmt | Ziffernwertung fehlt (R5-DR-5) | | A, B | nicht Programmaufgabe | Gremien, Amateurstatus; nur Überschriften gelesen | | C 12.3, 12.4 | teilweise | Nachmeldung von Doppelstartern ja, Meldeschluss führt die ESV | | C 14.1, 14.2 | stimmt | Höchstbeträge in `startgeld.cpp:71` | | C 16.2 bis 16.6 | stimmt | falsche Fundstelle am Turnierende (R5-DR-3) | | C 16.7, D 7.1 | nicht Programmaufgabe | Bestätigung in der ESV | | C 19 | stimmt | gelesen | | D 2.2, 4 bis 6 | stimmt | gelesen | | D 7.2 | stimmt | Unterschriften nur bei papierhafter Durchführung | | D 8.1.1 bis 8.1.3, 8.1.5 | stimmt | alle Zahlen verglichen und gerechnet; Ausnahme 8.1.1.4 | | D 8.1.1.4 | fehlt | R5-DR-2 | | D 8.1.4 | stimmt | 8.1.4.1 mit Hinweis | | D 8.1.6 | nicht Programmaufgabe | Mannschaft, nicht gebaut | | D 8.1.7 | teilweise | mehr Wertungsrichter werden zugelassen, der Hinweis nennt die Ziffer; dass am Tag einer Meisterschaft alle werten müssen, prüft nichts | | D 8.1.8, 8.1.9 | stimmt | ungerade bzw. gerade, mit Genehmigung | | D 8.2, 8.3.1, 8.3.3, 11.10 | stimmt | 8.3.1 gerechnet, Rest gelesen | | D 8.3.2, 8.3.4, 8.3.5 | nicht Programmaufgabe | Einsätze werden nicht zentral geführt | | E | nicht Programmaufgabe | Startbuch, Lizenz, Startruhe führt die ESV | | F I 1, 2.1, 3.2 bis 3.4 | stimmt | Zelle für Zelle mit dem Layouttext verglichen | | F I 2.6 | fehlt | in `nichtUmgesetzt` genannt | | F I 3.1 | nicht Programmaufgabe | Takte und Dauer überwacht der Beisitzer | | F I 4.1 | nicht Programmaufgabe | Nominierung | | F I 4.2 bis 4.10 | stimmt | Klassen, Formen, Sternchen | | F I 4.11, 4.14, 4.15 | teilweise | Nationen fehlen (R5-DR-4) | | F I 4.12, 4.13 | teilweise | Punkte stimmen; Startrecht 4.13.1.1/2 in `nichtUmgesetzt` | | F I 5.3 | Entscheidung gegen den Wortlaut | Senioren I nicht in der Hauptgruppe (Anhang 6 Tabelle 4); übrige Zellen stimmen | | F I 6.1, 6.2 | stimmt | Regeldaten gelesen | | F I 6.3 | nicht Programmaufgabe | Flächengröße | | F I 6.5.1 bis 6.5.3 | stimmt | gerechnet; 96er-Runde mit gleicher Auslosung für alle Tänze | | F I 6.5.4.1 bis 6.5.4.5 | stimmt | gerechnet; geteilte Endrunde in `nichtUmgesetzt` | | F I 6.5.4.6 | Entscheidung gegen den Wortlaut | bei 97 bis 113 Paaren 48 statt 60 für die 2. Zwischenrunde; übrige Zeilen stimmen | | F I 6.5.4.7 | stimmt | gerechnet | | F I 6.5.5, 6.5.6 | stimmt | gelesen, vorhandene Tests bestanden | | F I 6.6 bis 6.8 | stimmt | gelesen; verdeckte Platzwertung bei DM, DC, GM, RLT in `eingabemaske.cpp:317` | | F I 7 | stimmt | Aufstieg rechnet die ESV (E 8.3.1) | | F I 8 | nicht Programmaufgabe | Kleidung | | F I 9.1 | stimmt | Punkte 1 bis 80 verglichen; ausländische Paare (9.1.2) in der Serienwertung nicht geprüft | | F I 10 | stimmt | gelesen | | F II | nicht Programmaufgabe | leer | | F III 70 bis 73 | TSO unklar | Tabellen widersprechen sich (Fragen 1 und 2), sonst stimmt | | F III 74 bis 78 | stimmt | 74.3 Zelle für Zelle, 75.5 gerechnet, Umsetzung der Fundstellen geprüft | | F III 79 | nicht Programmaufgabe | Auslandsstarts | | G I 14, 15, 17 und G II 64, 65, 67 | stimmt | Liga, 1. Bundesliga, Aufstieg, DM mit 2 bis 14 Formationen gerechnet, Solo-Formation nur Liga und DM | | G I 18 bis 20, G II 68 bis 70 | stimmt | gelesen, `tst_formation` bestanden | | G I 21, G II 71 | fehlt | in `nichtUmgesetzt`, laut Auftrag nicht gebaut | | G übrige | nicht Programmaufgabe | Liga- und Kleidungsbestimmungen | | J bis N, Anhang 1, 3, 7 | nicht Programmaufgabe | Lizenzen, Proteste, Kodex, Kleidung, Doping, Werbung; nur Überschriften bzw. Anfang gelesen | | Anhang 4 | stimmt | alle 50 Werte „zwei Drittel“ sind kaufmännisch gerundet, wie im Programm; die „Annahme F-A3“ ist damit belegt | | Anhang 6 | stimmt | Doppelstart | | Anhang 8 Basic Kombination | teilweise | R5-DR-1 | | Anhang 8 Breitensport | teilweise | R5-DR-5 | | Anhang 8 Equality | stimmt | gelesen | ### Fragen an den DTV 1. F III: Senioren IV Latein steht in 71.1 und 73.2, fehlt aber in 73.3 und 73.4. Sind Landesmeisterschaften und offene Turniere zulässig? 73.2.1 verlangt die Landesmeisterschaft für die DM. 2. F III 71.1 führt Senioren V in der E-Klasse auch für Latein. Gibt es diese Klasse? Das Programm meldet sie als nicht vorgesehen. 3. F I 6.5.4.6: Bei 97 bis 113 Paaren führen 80 und 60 mit Halbierung zu fünf Zwischenrunden, 6.5.1.1 nennt ab 80 Paaren die vierte. Was gilt? 4. F I 5.3.2 und Anhang 6 Tabelle 4 widersprechen sich beim Start von Senioren I in der Hauptgruppe. 5. F I 6.5.1.2 (Kombination höchstens vier Runden) gegen 6.5.1.1 (dritte Zwischenrunde ab 49 Paaren). 6. Tote Verweise: F I 6.1.1 auf 7.1.7, F III 75.1.1 auf 76.1.7, Anhang 8 auf E 6.14.
- **DTV-Zertifizierer:** Tabelle aller Anforderungen mit Status und Beleg: `<Arbeitsordner>/w/DZ/DZ-tabelle.md`. „Belegt“ heißt dort teils nur, dass der genannte Herstellertest bestanden ist; die Spalte Beleg sagt, was zutrifft. Eingabe über Maske und Tastatur: Die Wertungen kamen über den Prüfstand ins Modell, der Ablauf lief über das echte Hauptfenster ohne sichtbare Oberfläche. Szenarien unter `tests/behave`: `behave` ist auf dem Rechner nicht installiert. Selbsttest nicht gestartet (Dauer); Punkte, die nur er belegt, stehen als „nicht nachgeprüft“. Echte ESV: verboten, nur der Nachbau. Dessen Annahme beweist nicht, dass die ESV die Datei annimmt. Formation, JMC, Kombinationen mehrerer Turniere, Stichrunden, Digi-Geräte und Mehrplatz: nur über Tests des Herstellers oder gar nicht, wegen des Umfangs. Die drei Anforderungskataloge liegen nur als Zusammenfassung des Herstellers vor, die Originale und die Beispiel-Layouts fehlen; ob die Zusammenfassung vollständig ist, kann ich nicht sagen. Ob sich bei R5-DZ-2 die Kreuzvorgabe der Zwischenrunde von Hand auf 60 stellen lässt.
- **ESV-Schnittstelle:** Fassung 1.6.2 und Prüfsumme: Das Programm schreibt nur noch Fassung 2.0. Echte ESV: verboten. Offen bleibt deshalb, wie sie Platz und `vd` bei Disqualifikation, die Einzel-Stichrunde und Code 603 (als Ablehnung behandelt, obwohl der Text auch eine Annahme für die nächste Woche bedeuten kann) wertet. Hoffnungsrunde: kommt bei Turnieren, die an die ESV gehen, nicht vor. Gesetzte Paare: nur Laden und erneutes Laden, nicht als eigenes Turnier nachgerechnet; Formation, absolute Wertung und Beschlussaufstieg nicht selbst nachgerechnet, nur die Tests ausgeführt. Zeitüberschreitung mit der echten Frist: nicht abgewartet, stattdessen Abriss nach vollständiger Ankunft. Aufzeichnung der ESV-Antworten und Fehlerberichte nur gelesen bzw. über die vorhandenen Tests.
- **Großveranstaltung:** Ein Teil der Störungen lief über einen eigenen Ersatz für behave, bevor behave da war; die Originalszenarien liefen danach mit dem echten behave noch einmal. Das Nachtragen aus „Nicht übertragene Eingaben …“: nur gesehen, dass die Einträge dort liegen, nicht übernommen. Simuliert waren: das Netz (Weiterleitung auf einem Rechner), alle Rechner (Prozesse auf einem Mac), die Drucker (PDF-Datei), die Digis (nur das Netzprotokoll). Echte Drucker, WLAN, Tablets und alte Laptops: nicht geprüft. Die Ankündigung im Netz und zwei gleichzeitige Hauptrechner: Der Prüfstand verbindet nur über die Adresse. Zertifizierungsszenarien (DTV, DTV 2014, WDSF, dazu `wertungsrichterzahl`): 249 bestanden, 1 fehlgeschlagen (siehe unten), 25 mit Abbruch aus der Umgebung: 24 brauchen Playwright für die Wertungsseite im Browser, eines (`1-sicherheit.feature:62`) bricht auf dem Mac beim Sperren der Datei mit `BlockingIOError` ab, laut README ist es nur unter Linux geprüft. Die übrigen Szenarien aus `ablauf/` liefen grün, von `esv15/` lief nur `5-nachmeldung` (4 bestanden). Mehr als drei Arbeitsplätze zugleich: Rechner geschont. Krankmeldung eines Wertungsrichters im Check-in, während ein Arbeitsplatz dessen Turnier führt: Dafür hat der Prüfstand keinen Befehl. Eine harte Abschaltung ist ein beendeter Prozess, kein Stromausfall. Was das Betriebssystem noch nicht auf die Platte geschrieben hatte, ist damit nicht geprüft.
- **Moderation und Turnierleitung:** Bedienung im Turnierfenster: Die Zustände habe ich mit den Kernfunktionen hergestellt, nicht durch Klicken. Stichrunde, Disqualifikation nach der Endrunde, getauschter Wertungsrichter, Duell-Finale: nur im Quelltext gelesen. Mein Fall zur Disqualifikation war ungültig aufgebaut. Echtes Tablet, schlechtes Licht, Bildschirmsperre, echter Drucker: hier nicht möglich. TAF-Battle: zurückgestellt.
- **Netzwerk-Pechvogel:** Echtes Hallennetz, WLAN, zwei Geräte, Windows, Firewall: laut Auftrag nur 127.0.0.1. Echtes UDP lief nur im vorhandenen Test `echteUdpSuche` auf diesem Rechner. Bedienung im Fenster: keine sichtbaren Fenster erlaubt, der Netzteil des Selbsttests lief nicht. Die Übernahme im Fenster ist aus dem Quelltext nachgebaut. Echter Stromausfall und wirklich volle Platte: nachgestellt durch Abbruch der Objekte und gesperrte Ordner. 30 Rechner gleichzeitig, Abbruch mitten in einer sehr großen Übertragung, Digi-Abgaben an einen abgelösten Hauptrechner: nicht nachgestellt, um den Aufwand zu begrenzen. In den Zufallsläufen wurde vor jedem Absturz des Arbeitsplatzes 0,45 s gewartet. Ob eine Eingabe unmittelbar vor dem Absturz bleibt, ist damit nicht geprüft (abgelegt wird gebündelt nach 0,3 s).
- **Skating-Experte:** Oberfläche, Digis und Ausdrucke: Die Prüfung lief am Rechenkern, nicht über Bildschirm oder Papier. Absolute Wertung (AJS), Formation, TAF, Hoffnungsrunde, Kleines Finale: nicht mein Auftrag. Schnittwahl der WDSF-Turniere (Entscheidung der Chairperson) und Lifts: nur gelesen, nicht nachgerechnet; errechnete Kombination nur über die vorhandenen Tests. Turniere mit zwei Sternen: nur der glatte Ablauf ohne Gleichstände.
- **Testqualität:** Videoausgabe, Druckbild, Assistent, Updates und mobile App: nicht im Schwerpunkt, keine Fehler eingebaut. Verhalten unter Windows und Linux: nur der Mac stand zur Verfügung. `tst_diagnose`, `tst_digiverbindungen`, `tst_tafarten` und die Videotests liefen nicht gegen die unbemerkten Fehler, `tst_netzbetrieb` nur gegen 30, 53 und 54. Die Tests in `mobil/` und die Node-Skripte (`digi-live.mjs` und andere) wurden nicht gegen eingebaute Fehler geprüft.
- **WDSF-Chairperson:** Oberfläche von Hand: keine sichtbaren Fenster erlaubt. Geprüft über eigene kleine Programme gegen die fertigen Bibliotheken, Ausdrucke, Tests und Quelltext. Anlegen eines WDSF-Turniers im Dialog samt Vorwahl der Regelfassung: nur die Fundstellen gesehen, nicht durchgespielt. In meinen Proben war die Fassung 2027 fest eingetragen. Echte WDSF-Server: verboten. Ob die WDSF die Annahmen der Schnittstelle bestätigt, bleibt offen. Hochladen mit Disqualifikation, Nichterscheinen, Freilosen und ausgefallenem Wertungsrichter: nicht selbst nachgerechnet, nur über die vorhandenen Tests abgedeckt. Digi-Seiten: Textliste der Wertungsseite auf fehlende englische Einträge geprüft (keine gefunden), nicht im Browser angesehen. Für Verwaltungs-, Check-in- und Zeitplanseite fand mein Skript keine Textliste, sie sind ungeprüft. Pause von 30 Minuten vor dem Finale, Felder ab 385 Paaren, Übernahme von Ländernamen: nicht ausgeführt. Selbsttest der WDSF-Teile: nicht gestartet.
- **WDSF-Regelwerk:** Abdeckung: Paare, PD, Smooth, Solo, Synchro, Choreographic, Formation, ShowDance, Team Match, Caribbean, Stage, Hip Hop Choreography, Folklore, Street und Disco sind vorhanden; Teacher & Student, Pro-Am, Hip Hop Freestyle, Flamenco Duo und Triple Dance fehlen. Breaking war ausgenommen. Stand 2027: Für Overview Judging Systems und Solo Dances lagen nur die Listen 2026 vor; Competition Management ist 2025 V2a, Synchro und Choreographic Stand 16.8.2023, Chairperson's Handbook 3.0 von Januar 2023. Ob sie 2027 gelten, ist offen. Quellen fehlten: Adjudicators Handbook, The Skating System, WRL Regulations 2024. Import gegen echte Antworten der WDSF für 2027 (Server verboten); die Bezeichnungen in den Proben sind angenommen. Oberfläche, Drucke und Zeitplan am Bildschirm; 193 bis 384 Paare nur als Vorschlag, weil die WDSF dort keine vollständige Tabelle hat; Auslosungsart ab 97 Paaren und Syllabus-Verwarnung (E.5.2) nicht ausgeführt.
- **WDSF-Schnittstelle:** Echte WDSF: verboten. Ob sie Plätze mit Lücke ablehnt oder nachrechnet, ist offen. Team Match: mein Testaufbau hat die Runde nicht vollständig gewertet. Lift und Abzüge: keine eigenen Fälle gerechnet; Redance: laut Regeldatei seit 2026 entfallen. Abbruch zwischen zwei Aufrufen bei Offiziellen und der Dialogablauf am Bildschirm: nur gelesen. WDSF-Turnier zusammen mit der ESV: nur über den vorhandenen Test, keine eigenen Fälle.
- **Abgleich der Ausgaben:** Per Skript verglichen wurde der Platz (alle oben genannten Ausgaben) und je Runde die Menge der Weiterkommenden (Druckliste, HTML, Feed, Video). Starterzahl, Namen, Verein, Vermerke, Punkte, Kreuze und Rundennamen nur stichprobenweise; Turniername und Land nicht gesondert. Deckung Platz: DTV-Paare mit Gleichstand, Stichrunde, DQ (Vorrunde, Endrunde), Aufgabe, Nichtantritt, Sperre (während und nach dem Turnier), Nachmeldung/Abmeldung, weggelassener Tanz, direkte Endrunde; WDSF Skating mit DQ; WDSF AJS im Endzustand; kombiniertes Turnier im Endzustand mit DQ (eigene Plätze von Hand gegen die Ausgaben gehalten). Solo und Formation: nur ein Paarturnier mit anderer Starterart, kein eigener Solo- oder Formationsablauf. WDSF-Upload: ohne WDSF-Nummer und Zuordnung entstanden keine Teilnehmerzeilen. Duell-Finale, Jack & Jill, Sichtung, Hoffnungsrunde, Redance, Formationsfinale: keine passenden Testturniere gebaut. JMC und TAF sind zurückgestellt. Fenster: nur die Endrundentabelle, nicht Ablauf, Rundenreiter und Kurzzeilen des Partnerturniers. Englische Videotexte: das Prüfprogramm lädt keine Übersetzungen, daher nicht bewertet. Korrektur nach dem Abschluss nur als getauschte Wertungen im Grundfall.
- **Check-in-Helfer:** Bedienung mit echter Maus und Tastatur in sichtbaren Fenstern (verboten); stattdessen Selbsttest-Teil „checkin“ (lief durch) und eigenes Prüfprogramm gegen die fertigen Objekte, offscreen. Englische Knöpfe („Cancel“) dort sind dem Prüfprogramm ohne Qt-Übersetzung geschuldet, kein Befund. Reiner Check-in-Platz im Netz, Terminal im Browser (kein Netz). Druckvorschau und Ausdruck der Startnummer. Ein abgeschlossenes Turnier am Check-in (Demo hat nur „Runden schon angelegt“).
- **Dauerbetrieb:** Echter Ruhezustand, Bildschirmsperre, nachts abgeschaltetes Netz (Rechner darf nicht verändert werden). Videoausgabe, Druck, Turnierfenster auf/zu und Mehrplatz-An/Abmeldungen über viele Durchläufe : aus Kostenrücksicht nicht gebaut (`--video-bedienen` deckt nur die Videofenster ab und braucht Bild für Bild Bedienung); nur die Dialoganlage per Suche gelesen. Anzeigeseiten über Stunden in einem echten Browser (nur JavaScript gelesen); Digi-Geräte am echten Gerät. Digi-An- und Abmeldungen unter Last (Last lief auf Anzeige-Wegen und WebSocket). Zeitumstellung und Jahreswechsel nicht ausgeführt (nur Fristen im Quelltext gesichtet); volle Platte nur über Schreibrechte. Länger als 25 Minuten echte Laufzeit. In Lauf 1 blieb das Lastwerkzeug nach 7 Minuten stehen (vermutlich gingen ihm die kurzlebigen Ports aus); Lauf 2 mit gedrosselter Last lief ohne einen Fehler durch.
- **Fensterlayout:** Windows- und macOS-Stil am echten Bildschirm, Fensterverwalter, maximierte Fenster, dunkles Schema, Tippen Zeichen für Zeichen (alles offscreen auf macOS). Kreuze umsetzen, Solotänze, Beschluss, Relegation, Nachrücken, Entscheidungs- und Abwägungsfragen, AJS-Ausfallfrage: der nötige Turnierzustand entstand in meinen Durchläufen nicht. Verwarnung (nur TAF, zurückgestellt). Netzstatus, Online-Tool, Update-Download und laufende Netzverbindung (brauchen Dienste). Zeitplanposition bei großer Schrift (mein Prüfprogramm stürzte beim Aufbau ab). Die Ablaufdialoge nicht eigens bei 144 dpi deutsch; WDSF-Turnier nur bis zum AJS-Halbfinale (mein Ablauf bestätigt die AJS-Eingabe nicht). Geprüft außerdem: Nachmelden, Rückzug, Ausfall/Disqualifikation, nicht angetreten, Wertungsrichter-Ausfall und -Gruppen, Schritt- und Trickbegrenzung, Startfolge, Tanzfolge, Tanz weglassen, Redance, Hoffnungsrunde, Stichrunde, Aufstellungen, AJS; Hauptfensterseiten, Turnierfenster, Check-in, Druck-, Export-, ESV-/WDSF-, Serien-, Liga- und Videofenster.
- **Kassenwart:** Klicken in der sichtbaren Oberfläche (Dialoge über Selbsttest und Quelltext). Gezeichnete Ausdrucke (Dokumentinhalt als Daten geprüft, Seitenbild nicht). Echter Mehrrechnerbetrieb über das Hallennetz und Hauptrechnerersatz mit zwei Geräten (nur vorhandene Tests). Gleichzeitiges Kassieren an zwei Plätzen bucht laut arc42 beides und warnt; nicht als Befund gewertet.
- **Moderator und Publikum:** arc42 und Abnahmedokument nur gezielt nach Fundstellen durchsucht, nicht vollständig gelesen. Oberfläche des Programms (Exportdialog, Druckvorschau): nur über Beispielausgaben und eigenes Prüfprogramm gegen die fertigen Bibliotheken. Laufender Webserver mit WebSocket und Seitenwechsel: Monitor nur als statische Seite mit echten Daten der Monitorfolge gerendert. Lesbarkeit an echtem Bildschirm in 15 m: nur aus Schriftgrößen abgeschätzt. Videoausgabe, TV-Export, eigenes Web-Layout, Hochladen, Formations- und Sichtungsansichten im Detail.
- **Protokollführer:** Echte Tastatur und echtes macOS-Fenster (Alt+Buchstabe, Fokus nach Systemdialogen): nur offscreen mit erzeugten Tastenereignissen; Alt+Kennung gar nicht, Pfeil und Tab nur am Rande. Platzmasken nach jedem Tanz (verdeckt, offen), zweistellige Plätze, nicht angetretene oder ausgeschiedene Paare, Zettelfolge bei mehreren Gruppen selbst am Papier (der Selbsttest „erfassung“ lief mit Exit 0 und prüft die Folge für 16 bis 76 Paare). Abgelehnter Wert (Chairperson-Freigabe, Nur-Ansicht) während des Tippens, AJS- und Formationsmasken, Digi, Netzbetrieb. Absturz oder Stromausfall während des Tippens.
- **Turnierleiter:** Echter Bildschirm: keine sichtbaren Fenster erlaubt; bedient offscreen mit eigenem Treiber aus den Programmobjekten, daher Fensterlage, Schriften und Blattdialoge ungeprüft. Beispielveranstaltung vom 19.12.2026 läuft unter TSO 2026; 2027er Abläufe nicht durchgespielt (die Beispieldaten bestimmen die Fassung über ihr Datum, ein 2027er Turnier wurde nicht angelegt). Urkunden und Siegerehrungsliste inhaltlich, Nachmeldung eines nicht gemeldeten Paars, „Nicht angetreten“: nicht durchgespielt, Schwerpunkt lag auf Rücknahmen und Auslosung. Digis, Netzbetrieb, Formation, WDSF: außerhalb des Blickwinkels. Selbsttest und Testprogramme: nicht zusätzlich gestartet, stattdessen Oberfläche direkt bedient. Wenn im gewerteten Fall ein spätes Paar doch tanzen soll: Der Hinweis nennt nur das Verwerfen, der Weg steht in `docs/hilfe-turniertag.md`; nicht durchgespielt.
- **Fernsehgrafik:** Bewegung im laufenden Bild (nur 12-Bilder-Bögen und Doku), Bildtakt bei 50 Hz, Rechenlast; Dauern nicht vollständig gegen den Code nachgerechnet. SDI, NDI, OMT, Browserquelle, Bedienseite, Automatik, abgezogener Ausgabebildschirm. Bedienung mit Maus im Steuerfenster (nur die Fotos der Beispielausgabe), Vorlageneditor, `tests/behave` nicht ausgeführt.
- **UX Turnierpraxis:** Keine Bedienung mit Maus und Tastatur am echten Bildschirm (kein sichtbares Fenster erlaubt): geprüft über den Selbsttest (bestanden), dessen Offscreen-Bildschirmfotos unter `<Arbeitsordner>/w/UX/foto/`, Druckbeispiele in Stichproben und Quelltext; Klicks und Tastenfolge nicht gezählt. Digi-Wertungsseite, Tablet-Seite und Check-in-Terminal nur als Texte im Quelltext (kein Browser), auch diese nur in Auszügen. Netz-, Sicherungs- und Startseitendialoge nur als Texte im Quelltext; Zeitplan, Personalplanung, Videoausgabe, Designer und Assistent nicht (keine Kernabläufe der Rolle).
- **Vereins-Admin:** Alles unter Windows (Installation, Firewall- und SmartScreen-Fragen, Update, Deinstallation, Umlaut im Benutzerkonto, Standardkonto): kein Windows; `build/windows-protokoll/` liegt nicht vor. Bezugsrechner (2 Kerne, 4 GB, Festplatte): nur auf einem ausgelasteten Mac gemessen. Q15 nicht gemessen; Q16 ohne Zeit fürs Öffnen; Q17 nur ersatzweise (alle Beispiel-PDFs zusammen in 1 s, nicht die Vorschau). Kein Drucker: gelesen ist nur, dass `src/app/vorschau.cpp:230-240` nicht auf eine leere Druckerliste prüft und bei abgelehntem Dialog ohne Meldung zurückkehrt; ob Windows dann etwas meldet, ist offen. Mein Versuch blieb hängen. Hinweis zu diesem Versuch: Das eigene Testprogramm hat `QPrintDialog::exec` aufgerufen; die Qt-Meldung in der Ausgabe spricht dafür, dass etwa zwei Minuten lang ein echtes macOS-Druckfenster auf dem Bildschirm stand (entgegen „keine sichtbaren Fenster“). Ich habe den Prozess beendet; gedruckt oder umgestellt wurde nichts. Sichtbare Bedienung; Linux- und Mac-Paket nicht installiert.
- **Versionswechsel:** Gemischtes Netz mit echten Programmen und ältere Digi-App auf einem Gerät (kein Netz, kein Emulator); gelesen: Digi-Schnittstelle beidseits 1, neu ist das Feld `merkKreuze`, ohne das eine ältere App nur eine Abkürzung beim Ankreuzen nicht anbietet. Update an Ort und Stelle nicht ausgeführt: Der alte Heimordner enthielt nach dem Lauf nichts Übertragbares (8 KB); verglichen sind nur Einstellungsschlüssel (keiner entfallen) und die Schlüssel der Digi-Ablage (keiner entfallen). Tausch der Programmdateien, Jahreswechsel zwischen zwei Fassungen und Veranstaltung über Silvester (nur den Hinweis im Quelltext gesehen), Sicherung auf einem anderen Rechner. `3df265a` nicht gebaut; Auslöser der Formate 4 bis 10 nicht einzeln erzeugt; vollständiger Selbsttest.
- **Video-Laie:** Datei auf einem anderen Rechner laden: nur auf demselben, dort mit Logo und Sponsorbild. Ausgabe auf echtem Bildschirm oder NDI: nur Probe. "Grafiken aus Ordner", Schriftdatei laden, Flagge, Tafel und Uhr, lange Namen.
- **Wertungsrichter am Tablet:** Apps nur am Code (vermutet), nichts gebaut: Neustart (`LaufendeWertungNachNeustart`), mehrere Rechner (`PinMehrfach…`, `ErsterBehaeltDasDigi`), Training (`TrainingTest`/`TrainingTests`; iOS ohne Gegenstück zu `liftInDerUebung`, `gruppenleiste`, `turnierleitungBeendetUebung`), ältere App (gleiche Versionsprüfung in `Wertung.kt:330` und `Wertung.swift:382`); Eingaben werden je Tipp atomar gespeichert. Hintergrund und Anruf: kein Test gefunden, auf Geräten nicht prüfbar. Browser nur Chrome headless mit Gerätenachbildung: kein Safari, keine Bildschirmsperre, kein echtes WLAN, kein Hallenlicht, Dunkeldarstellung nicht gemessen. Neuladen ohne Netz, Formation mit Punkten, Lift, Solotanz in der Platzierungswertung, ausgefallenes Paar, große Felder (ab etwa 24 Paaren) nicht selbst durchgespielt; Doppeltipp auf „Heat 2“ nahe „Tanz bestätigen“ nicht nachgestellt. Selbsttest und QtTest-Programme nicht gestartet.

## 10. Grenzen dieser Runde und Hinweise für die nächste

- **Nicht ganz blind:** Kennungen alter Befunde stehen weiter in Quelltext, Tests, `arc42.md`, `zeitplan.md` und `digitale-wertung.md`. Die Prüfer bekommen außerdem `CLAUDE.md` und den Namen des Arbeitsordners („pruefrunde-5“) von selbst in den Kontext, und einige Prüferbeschreibungen verweisen auf alte Berichte.
- **Regeltexte** waren Kopien vom 1.1.2027, nicht frisch von den Verbänden geladen.
- **Eigener Vergleichslauf:** 169 von 169 Tests auf dem Mac bestanden. Die Behave-Szenarien sind darin nicht enthalten.
- **Kosten:** Ein Kostenhinweis unterbrach zwei Prüfer. Der Nutzer entschied, vollständig weiterzumachen; beide haben ihre Prüfung danach beendet.
- **Druckfenster:** `QPrintDialog` erscheint auf dem Mac auch mit `offscreen` auf dem echten Bildschirm. Das ist einem Prüfer vermutlich passiert, gedruckt wurde nach seiner Angabe nichts. Systemdialoge gehören in den Auftrag als verboten.
- **Kernfunktionen nicht am Programm vorbei prüfen:** Der einzige gemeldete P0 entstand so. Ein Befund braucht den Weg, den der Anwender gehen kann.

Alle Einzelberichte samt Gegenprüfungen stehen in `pruefung-2027-01-02-runde-5-einzelberichte.md`.

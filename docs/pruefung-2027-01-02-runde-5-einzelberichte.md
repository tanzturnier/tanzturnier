# Prüfrunde 5 vom 2.1.2027, Einzelberichte

Die Berichte der 27 Prüfer und die Gegenprüfungen im Wortlaut, geprüfter Stand `470c2c4c`. Die Übersicht steht in `pruefung-2027-01-02-runde-5.md`.

**Die Stufen in den Berichten sind die, die der einzelne Prüfer gemeldet hat.** Wo die Gegenprüfung etwas anderes ergab, gilt die Übersicht. Widerlegt sind R5-KW-1, R5-KW-2, R5-KW-3 und R5-VL-2. Genannte Prüfprogramme lagen in einem Arbeitsordner und sind nicht im Projekt.

#### R5-BC-1, P1: Lift-Mehrheit in Vor- und Zwischenrunde wird nach der Runde vergessen: keine Sperre, kein offener Punkt, nichts im Turnierbericht
- **Was passiert:** Werten in einer Kreuzrunde mehr als die Hälfte der Wertungsrichter für dasselbe Paar „L“, muss der Turnierleiter disqualifizieren (TSO 2027 F I 6.7.2, Satz ohne Einschränkung auf das Finale). Das Programm zeigt das nur als Zeile im Digi-Rundenstand. Danach kommt das Paar normal weiter, der Schritt „Qualifikation“ sagt nichts, die Abschlussliste meldet nichts und der Turnierbericht schreibt „Besondere Vorkommnisse: Keine.“ In der Endrunde prüft das Programm genau das („Mehrheit erkannte Lift, das Paar ist aber nicht disqualifiziert“).
- **Auslösen:** DTV-Turnier OT, 8 Paare, 5 Wertungsrichter, Vorrunde digital. Drei Wertungsrichter werten Nr. 101 im Langsamen Walzer „L“. „Auswertung anzeigen“ klicken, Hinweise, Abschlussliste und Turnierbericht ansehen.
- **Fundstelle:** `src/kern/auswertung.cpp:1476` (`if (r.lifts.empty() || erfassungsart(r) != Erfassungsart::Plaetze) continue;`), einzige Anzeige in `src/server/digianzeige.cpp:63`
- **Beleg:** Eigenes Prüfprogramm gegen `libkern`/`libdruck` mit demselben Eintrag in beiden Runden. Endrunde: „offen Nr. 101: Die Mehrheit der Wertungsrichter erkannte Lift, das Paar ist aber nicht disqualifiziert“. Vorrunde: kein solcher Punkt, `schrittHinweise` in der Qualifikation leer, Bericht „Besondere Vorkommnisse: Keine.“ Annahme F6 deckt das nicht: Sie regelt nur, dass die Kreuze unverändert bleiben. `docs/tso-2027-abgleich.md:204` sagt selbst, dass die Majorität in jeder Runde zur Pflicht-Disqualifikation führt; die dort genannte Lücke betrifft nur Papierwertung, hier liegen die „L“ digital vor.
- **Art:** ausgeführt (Kern und Druck), Anzeige am Digi-Stand gelesen
- **Vorschlag:** Die Prüfung in `findeLiftOhneDisqualifikation` auch auf Kreuzrunden anwenden und im Schritt Qualifikation vor dem Festlegen der nächsten Runde nachfragen.

#### R5-BC-2, P2: Vier Wertungsrichter beim offenen Turnier oder bei der Landesmeisterschaft starten ohne Genehmigung, drei nicht
- **Was passiert:** Die Startsperre greift nur bei zu kleiner ungerader Zahl. Eine gerade Zahl unter dem Soll kann nach TSO D 8.1.8 gar nicht genehmigt werden („andere ungerade Anzahl“), läuft aber mit einem Hinweis durch. Der regelnähere Fall ist gesperrt, der unzulässige nicht. Auch eine Gebiets- oder Landesmeisterschaft mit 4 statt 7 oder 5 startet so.
- **Auslösen:** OT mit 4 Wertungsrichtern anlegen, Schritt Prüfung, „Turnier beginnen“.
- **Fundstelle:** `src/kern/sonderfaelle.cpp:654`, `pruefeWertungsrichterzahl`: `if (!gerade && (n > groesste || (genehmigung && n % 2 == 0))) return p;`, dadurch gibt `wrZahlHindernis` (`src/kern/ablaufgericht.cpp:329`) nichts zurück
- **Beleg:** `weiterGesperrt` im eigenen Prüfprogramm: OT 3 und LM 3 „Weniger Wertungsrichter als vorgesehen: Genehmigung nach TSO D 8.1.8 bestätigen (wer, wann).“; OT 4, LM 4, LM 6 leer. Bei DM und RLT sperrt dieselbe Lage (DM 8, RLT 6). Die Warnung vor dem Start und der Vermerk nach der ersten Runde sind da, deshalb P2.
- **Art:** ausgeführt
- **Vorschlag:** Gerade Zahl unter der Sollzahl bei Einzelturnieren wie „Unzulässig“ behandeln; ob es eine Ausnahme geben soll, ist eine Frage an den Verband.

#### R5-BC-3, P2: WDSF World Open mit drei Wertungsrichtern: nur ein grauer Hinweis, der die Regel nicht nennt, und keine Spur im Bericht
- **Was passiert:** Die WDSF Competition Rules 2027 C.3.1 verlangen für World Open mindestens sieben. Bei Weltmeisterschaft und International Open meldet das Programm das als Fehler und vermerkt es. Beim World Open (und jeder Form mit Mindestzahl 8, etwa Super Grand Prix) bleibt es auch mit drei Wertungsrichtern bei einem einfachen Hinweis. Er fehlt unter den Startwarnungen, in der Abschlussliste und im Turnierbericht.
- **Auslösen:** Turnierform „WDSF World Open“, 3 Wertungsrichter, Chairperson benannt, Turnier beginnen, erste Runde werten, Abschlussliste und Bericht ansehen.
- **Fundstelle:** `src/kern/ablaufhinweise.cpp:149`, `gerichtshinweise`: `form->wertungsrichterMin == 8 ? Pruefhinweis{Schwere::Warnung, …}`
- **Beleg:** WM mit 3: „Nur 3 Wertungsrichter; das Regelwerk verlangt … mindestens 7“ und Vermerk „Erste Runde mit abweichender Zahl gewertet“. World Open mit 3: nur „… ist mit absoluter Wertung und mindestens 8 vorgesehen“, keine Startwarnung, kein Vermerk, kein Abschlusspunkt.
- **Art:** ausgeführt
- **Vorschlag:** Unter sieben beim World Open denselben Fehler mit Fundstelle C.3.1 und denselben Vermerk wie bei der WM ausgeben.

#### R5-BC-4, P2: Neun Wertungsrichter aus demselben Land bei einer WDSF-Weltmeisterschaft: weder Warnung noch Vermerk
- **Was passiert:** C.3.6 der WDSF Rules 2027 verlangt bei Meisterschaften, Ranglistenturnieren, Cups und World Open, dass jeder Wertungsrichter aus einem anderen Land kommt. Die Nation ist erfasst und steht im Ausdruck, geprüft wird sie nicht. Als Chairperson unterschreibe ich ein unzulässiges Wertungsgericht ohne jeden Hinweis.
- **Auslösen:** „WDSF WM“ mit neun Wertungsrichtern, alle Nation ITA, Turnier beginnen und werten.
- **Fundstelle:** `src/kern/sonderfaelle.cpp:338`, Klasse `Gerichtspruefung` (die Länderprüfung `pruefeAusland` und die Verbandsprüfung gelten nur für die TSO); `docs/wdsf-regeln-abgleich.md:193` führt die Regel als „fehlt“, `docs/veranstaltung-pruefen.md:76` begründet das mit widersprüchlichen Fassungen. Der Widerspruch betrifft die Open-Turniere; für die Weltmeisterschaft nennt die Abgleichsdatei keinen
- **Beleg:** Prüfprogramm: keine Startwarnung, im Schritt Prüfung nur der Hinweis zu den Tänzen, kein Vermerk nach der ersten Runde, kein Abschlusspunkt zum Wertungsgericht.
- **Art:** ausgeführt
- **Vorschlag:** Doppelte Nationen bei den in C.3.6 genannten Formen als Warnung mit Vermerk melden; für „WDSF Open“, wo die WRL-Regeln weniger Länder zulassen, Frage an den Verband.

#### R5-BC-5, P2: Der automatische Weiterschritt nach der Digi-Abgabe lässt den Vermerk über ein unzulässiges Wertungsgericht aus
- **Was passiert:** Über „Auswertung anzeigen“ schreibt das Programm nach der ersten Runde in den Bericht, dass mit abweichender Zahl (oder mit einem tanzenden Wertungsrichter, einer Doppelrolle, falschen Landesverbänden) gewertet wurde. Ist „Nach vollständiger Digi-Abgabe automatisch zur Auswertung weitergehen“ an, entfällt dieser Vermerk und wird später nicht nachgeholt. Bei DTV-Turnieren bleibt für die Zahl noch ein Punkt in der Abschlussliste, bei WDSF-Turnieren bleibt nichts.
- **Auslösen:** Häkchen auf der Digi-Seite setzen, WDSF-WM mit 3 oder OT mit 4 Wertungsrichtern digital werten, alle Bögen absenden, Turnierbericht öffnen.
- **Fundstelle:** `src/app/digiseite.cpp:1219` (`r.beendet = …; schrittWeiter(*t);`), der Vermerk steht nur in `src/app/ablaufseite.cpp:7294`
- **Beleg:** Einziger Aufruf von `vermerkeAbweichendeWrZahl` außerhalb des Kerns ist `ablaufseite.cpp:7294`; das Signal `weitergegangen` ruft nur `AblaufSeite::aktualisiere`. Beide Wege im Kern nachgestellt: OT 4 mit Knopf „V Erste Runde mit abweichender Zahl gewertet …“, automatisch kein Vermerk.
- **Art:** ausgeführt (Kernaufrufe beider Wege), Verdrahtung gelesen
- **Vorschlag:** Beide Wege über eine gemeinsame Funktion „Runde auswerten“ führen, die den Vermerk setzt.

#### R5-BC-6, P2: Der WDSF-Turnierbericht nennt nach einem Ersatz nur das letzte Wertungsgericht; wer vorher gewertet hat, fehlt
- **Was passiert:** Setzt die Chairperson nach der ersten Runde einen Ersatz ein, steht im „Competition Report“ für die WDSF nur noch der Ersatz, als hätte er das ganze Turnier gewertet. Der ersetzte Wertungsrichter, dessen Wertungen in der ersten Runde zählen, kommt nicht vor, auch nicht mit Zusatz. Der allgemeine Turnierbericht macht es richtig („WR A (replaced)“).
- **Auslösen:** WDSF Open, 8 Paare, 7 Wertungsrichter, erste Runde werten, Wertungsrichter A durch Z ersetzen, Finale werten, Liste „WDSF-Turnierbericht“ öffnen.
- **Fundstelle:** `src/druck/wertungslisten.cpp:735`, `wdsfWertungsrichter`: `for (int id : t.wertungsrichterIds)`; die passende Hilfe `alleWertungsrichter` steht in derselben Datei
- **Beleg:** Prüfprogramm: „VR wertete A: 1, ER wertete Z: 1“, der Bericht listet Z, B, C, D, E, F, G, ohne A.
- **Art:** ausgeführt
- **Vorschlag:** Alle Wertungsrichter der gewerteten Runden aufführen und Ersatz samt Runden kennzeichnen.

#### R5-BC-7, P3: Der „Competition Report“ sagt nicht, dass Ersatz, Disqualifikationen vor dem Finale und Vorkommnisse nur im anderen Bericht stehen
- **Was passiert:** Die Liste „WDSF-Turnierbericht“ (laut Quelltext „geht an die WDSF“) enthält Wertungsrichter, Finalergebnis und Statistik. Eine Disqualifikation in der ersten Runde, ein Ersatz und ein eingetragenes Vorkommnis fehlen, ohne Verweis auf den allgemeinen Turnierbericht, der alles enthält. Ein Regelverstoß ist das nicht belegt: WDSF Rules C.2.9.2 verlangt die Vorkommnisse im Bericht, den die Chairperson selbst schreibt, und dafür gibt es ein eigenes Formular. Frage an den Verband: Gibt es für den „Competition Report“ der Auswertung eine Vorgabe zum Inhalt?
- **Auslösen:** WDSF Open, Nr. 107 nach der ersten Runde mit Begründung disqualifizieren, Ersatz einsetzen, Liste „WDSF-Turnierbericht“ öffnen.
- **Fundstelle:** `src/druck/wertungslisten.cpp:801` (`d.abschnitte << wdsfWertungsrichter(v, t) << wdsfFinale(v, t) << wdsfStatistik(v, t);`)
- **Beleg:** Prüfprogramm: nur die Abschnitte „Adjudicators“, „Result of the Final“, „Statistics“. Der allgemeine Bericht auf Englisch führt dieselben Angaben unter „Withdrawals and disqualifications“, „Decisions and notes“ und „Special incidents“. In den Regelunterlagen und `docs/` keine Vorlage für die Liste gefunden.
- **Art:** ausgeführt
- **Vorschlag:** Gibt es solche Einträge, einen Satz mit Verweis auf den allgemeinen Turnierbericht drucken.

#### R5-BC-8, P3: „Paar fehlt auf dem Bogen“ öffnet bei WDSF-Turnieren abgegebene Bögen ohne das Kennwort der Chairperson
- **Was passiert:** Jede andere Öffnung eines abgegebenen Bogens verlangt bei WDSF-Turnieren das Kennwort der Chairperson. Meldet ein Wertungsrichter ein fehlendes Paar, genügt am Turnierrechner ein Klick auf „Aufnehmen“, und die schon abgegebenen Bögen dieser Runde gehen zurück an die Geräte. Ein Vermerk entsteht, die Entscheidung der Chairperson ist nicht belegt.
- **Auslösen:** WDSF-Kreuzrunde digital, einige Bögen abgegeben, ein Gerät meldet ein fehlendes Paar, „Aufnehmen“.
- **Fundstelle:** `src/app/digianbindung.cpp:149` (`digi.entsperreBogen(…)` ohne `chairFreigabe`), zum Vergleich `src/app/digiseite.cpp:662`
- **Beleg:** `gibBogenErneutFrei` beginnt mit `if (!chairFreigabe(this, *m_k.v, *turnier())) return;`, `Digianbindung::nimmFehlendesPaarAuf` ruft für alle Wertungsrichter der Runde `entsperreBogen` ohne diese Abfrage auf.
- **Art:** gelesen
- **Vorschlag:** Vor dem Aufnehmen dieselbe Freigabe abfragen, sobald ein Bogen schon abgegeben ist.

#### R5-BC-9, P3: Entsperren eines DTV-Bogens geht ohne Namen; vorbelegt ist der Anmeldename des Rechners
- **Was passiert:** Die Begründung ist Pflicht, der Name nicht. Das Feld ist mit dem Benutzernamen des Betriebssystems gefüllt und darf geleert werden. Im Turnierbericht steht dann „(–)“ oder ein Rechnername statt der verantwortlichen Person. Beim Ersatz eines Wertungsrichters ohne Chairperson verlangt das Programm dagegen, wer entschieden hat.
- **Auslösen:** Digi-Seite, abgegebenen Bogen wählen, „Korrektur …“, Namen löschen, Begründung eintragen, „Erneut freigeben“.
- **Fundstelle:** `src/app/digiseite.cpp:678`, `gibBogenErneutFrei` (Knopf hängt nur an `grund`); `src/server/digidienst.cpp:342` prüft nur die Begründung
- **Beleg:** `auto *wer = new QLineEdit(qEnvironmentVariable("USER", …))`; `entsperreBogen` lehnt nur leere Begründungen ab; `nimmBogenHeraus` schreibt `wer.empty() ? "–" : wer`.
- **Art:** gelesen
- **Vorschlag:** Namen zur Pflicht machen und mit dem benannten Turnierleiter vorbelegen.

#### R5-BC-10, P3: Die Beispielausdrucke zeigen keine Regelwerksfassung, sondern „nach (nicht geladen)“
- **Was passiert:** `--druck-beispiele` erzeugt alle Listen ohne geladenes Regelwerk. Fußzeile „nach (nicht geladen)“, im Turnierbericht ist die Zeile „Regelwerk“ leer und die Regelgrundlage lautet „Regelwerk: , Revision 1“. Zum Vorzeigen oder Prüfen der Ausdrucke taugen sie so nicht. Mit geladenem Regelwerk steht die Fassung richtig da.
- **Auslösen:** `tanzturnier --druck-beispiele ORDNER`, `turnierbericht.pdf` und `wdsf-turnierbericht.pdf` öffnen.
- **Fundstelle:** `src/app/demo.cpp:7484`, `schreibeDruckBeispiele` (erzeugt ohne angemeldete Fassung, Aufruf in `src/app/main.cpp:277`); angemeldet werden die Fassungen sonst in `src/app/veranstaltungsregelwerk.cpp:30`
- **Beleg:** Beide PDF selbst erzeugt und angesehen.
- **Art:** ausgeführt
- **Vorschlag:** In diesem Zweig vor dem Drucken die mitgelieferten Regelwerke anmelden.

### Urteil
Mit Einschränkungen: Ein DTV-Turnier würde ich damit leiten, wenn ich Lift-Mehrheiten in Kreuzrunden und gerade Wertungsrichterzahlen selbst im Blick behalte; bei WDSF-Turnieren prüfe ich Zahl und Länder der Wertungsrichter selbst und gebe den „Competition Report“ nach einem Ersatz nicht ungeprüft weiter.

### Gut
- Ersatz-Wertungsrichter nach Beginn nur als Entscheidung der Chairperson oder mit Angabe, wer entschieden hat, immer mit Begründung und Vermerk (D 6.2, D 8.2). Gleicher Verein (D 8.3.3): vier Fälle ausgeführt, alle richtig gewarnt oder zugelassen.
- Disqualifikation nach C 19.1 in Vor-, Zwischen- und Endrunde nachgerechnet: Status D, Platz bleibt frei, Zahl der Geschlagenen ohne das Paar, Begründung im Bericht.
- Stichrunde zur Meisterschaft: Abschlussliste meldet sie als offen, der geteilte Platz bleibt stehen, nur die Berechtigung ändert sich (F I 6.5.6).
- Entsperren: Begründung in Oberfläche, Dienst und Webschnittstelle erzwungen, jede Öffnung steht im Turnierbericht.
- Turnier am 1.1.2027 in einer Veranstaltung ab 31.12.2026: Hinweis, dass am Turniertag die TSO 2027 gilt.

### Nicht geprüft
- Bedienung mit echter Maus und Tastatur: keine sichtbaren Fenster erlaubt. Geprüft über eigene Programme gegen die fertigen Bibliotheken, Ausdrucke und Quelltext.
- Der vollständige Selbsttest und die vorhandenen Tests wurden nicht gestartet, um den Rechner zu schonen.
- Zettel und Abgabe an einem echten Digi, auch der Lift-Hinweis im Rundenstand: nur gelesen. Die Kette des Digi-Protokolls wurde nicht durch eigene Eingriffe geprüft.
- Formation, Solo, JMC und absolute Wertung (AJS): aus Zeitgründen nicht nachgestellt.
- Verwandtschaft im Wertungsgericht (D 8.3.4, 8.3.5, WDSF C.4.5): Daten dazu erfasst das Programm nicht.

### Nebenbei gesehen
- Frage an den Verband: Wird ein Paar zwischen zwei Runden disqualifiziert und der Eintrag erst in der nächsten Runde „ab Tanz 1“ gemacht, steht es am Ende der Runde, die es nicht getanzt hat (C 19.1: zuletzt getanzte Runde). Mit „nach der Runde“ in der Runde davor stimmt es.
- Im Dialog „Ausfall / Disqualifikation“ passt der Satz „Sonst bekommt es die schlechteste Wertung“ nicht zur Disqualifikation.

## Prüfbericht DS – Datenschutz und IT-Sicherheit

Geprüft: `$S/p` (src/server, src/netz, src/html, src/daten, docs), Webserver auf 127.0.0.1 (digi_testserver), Code-Lesung. Grundlage R21–R23 und arc42 Abschnitt 8. Keine echten Personendaten.

### Befunde

#### R5-DS-1, P3: Doku nennt den unsicheren Zustand als Werkseinstellung, Code und restliche Doku das Gegenteil
- **Was passiert:** `docs/architektur/digi-kommunikation.md:254` schreibt, das Werten im Browser (unverschlüsselt, PINs/Wertungen mitlesbar) „steht ab Werk auf an“. Tatsächlich ist es ab Werk **aus**: `browserwertungErlaubt()` liest `QSettings(..., false)`, und `Serverbetrieb::starte` wendet diesen Wert vor der Ereignisschleife an. SECURITY.md und `digitale-wertung.md:3` sagen korrekt „ab Werk aus“. Die widersprüchliche Zeile kann eine Turnierleitung verunsichern oder zu falschen Annahmen über die Angriffsfläche führen.
- **Auslösen:** Doku lesen vs. `--demo` starten; `GET /api/digi/v1/start` über reines HTTP antwortet nur, wenn Browser erlaubt ist.
- **Fundstelle:** `docs/architektur/digi-kommunikation.md:254` gegen `src/server/webserver.h:149` (`m_browserwertung=true`) und `src/app/serverbetrieb.cpp:78`.
- **Beleg:** Member-Vorgabe `true` wird in `serverbetrieb.cpp:78` durch `setzeBrowserwertung(browserwertungErlaubt())` synchron überschrieben, bevor die Ereignisschleife eine Anfrage bearbeitet; QSettings-Vorgabe ist `false`. Testserver (Browser dort an) lieferte `/start` 200, sonst 403 `nur_app`.
- **Art:** ausgeführt (Vorgabe, Startreihenfolge gelesen; Default-aus über den eingebauten Selbsttest `demo.cpp:1913` belegt).
- **Vorschlag:** Die Zeile auf „ab Werk aus“ korrigieren.

#### R5-DS-2, P2: Vorgabebetrieb „ohne Kopplungscode“ gibt jedem WLAN-Gerät die vollen Personendaten frei
- **Was passiert:** Mehrplatz wird ab Werk „ohne Kopplungscode“ bereitgestellt. Der dabei benutzte „Code“ ist kein Geheimnis, sondern ein fester SHA-256-Wert allein aus der (öffentlich im Netz angekündigten) Veranstaltungskennung, den jedes Gerät selbst bildet. Damit kann jedes Gerät im selben WLAN, das dieses Programm/Protokoll spricht, den vollständigen Veranstaltungsabzug ziehen – Namen, Vereine und Lizenznummern (DTV-ID, WDSF-ID) der Sportler, auch Minderjähriger. TLS verschlüsselt nur die Strecke, beschränkt aber den Zugang nicht. Das ist R21 und in `mehrplatz.md` offen dokumentiert; neu ist die Feststellung, dass die **Vorgabe** keinerlei Zugangsschutz bietet und der „Code“ ableitbar ist.
- **Auslösen:** Veranstaltung bereitstellen (Vorgabe), zweites Gerät im Netz verbindet sich ohne Eingabe und erhält den Abzug.
- **Fundstelle:** `src/app/netzbetrieb.cpp:1429` (`offenerCode` = SHA-256 über Kennung), `docs/architektur/mehrplatz.md:542,636`.
- **Beleg:** `offenerCode` bildet den Kopplungscode deterministisch aus `"tanzturnier/stufe-2a/ohne-kopplungscode/"+veranstaltung`; kein Zufall, keine Eingabe. `oeffentlicheVeranstaltung` (HTTP-Port) zeigt nur Namen/Verein ohne IDs, der Netzabzug dagegen die ganze `Veranstaltung` inkl. `dtvId`/`wdsfId`.
- **Art:** gelesen (kein 2-Rechner-Netzlauf; nur Attrappe/Code).
- **Vorschlag:** Bei Bereitstellung im offenen WLAN „Kopplungscode verlangen“ voreinstellen oder deutlicher erzwingen; Empfehlung zum eigenen Turniernetz beibehalten.

### Urteil
Mit Einschränkungen: Zugangskontrolle der Geräteschnittstelle, Ratenbremse, TLS-App-Weg, Protokoll-Hashkette, Dateirechte (0600) und Web-Ausgabe über `textContent` sind sauber umgesetzt; die Restrisiken R5/R17/R21/R22/R23 sind real, aber in arc42/SECURITY.md korrekt beschrieben und wie dokumentiert gebaut (bestätigt, kein neuer Befund): Browserweg ohne TLS (abschaltbar, ab Werk aus), Klartext-PINs/Tokens in `.digi` (0600, Windows wirkungslos), Protokoll ohne Signatur (nur Einzeländerung tamper-evident), WLAN-Mitlesen ohne Kopplungscode.

### Gut
- Geräteschnittstelle: Sitzung per Bearer, Spalte allein aus der Sitzung, Ratenbremse je Adresse (nie durch gültige PIN gelöscht), eingegebene PINs/Tokens nie im Protokoll.
- Verwaltung/PIN-Liste nur über Loopback; Schreibaufrufe zusätzlich mit `X-Tz-Verwaltung:1`, DNS-Rebinding über Host-Prüfung geblockt (alles empirisch bestätigt: 403/200/403).
- Web-Seiten (app.js, digi.js, checkin.js, verwaltung.js, zeitplan.js) setzen Fremdtext ausschließlich per `textContent` – keine Skript-Einschleusung; feste Routen, Dateien nur aus der Ressource, `nosniff`+CSP.
- Modell führt gar keine Geburtsdaten; Lizenznummern erscheinen in keiner öffentlichen HTTP-Ausgabe, nur im Mehrplatzabzug.
- Datei- und Netz-Identität mit 0600 angelegt, zu offene Rechte werden nachgezogen; Protokoll-Hashkette mit Anker gegen abgeschnittenes Ende.

### Nicht geprüft
- GUI-Bedienung (keine Fenster), Windows-Dateirechte, Ordner `mobil/` (Digi-App selbst), echter Mehrplatzlauf über zwei Rechner, Live-Manipulationstest mit Reload geänderter `.digi`/Veranstaltungsdatei (GUI-/Zustandsaufbau; R17 dokumentiert).

### Nebenbei gesehen
- `sicherung.cpp` schützt Sicherungen über `nurFuerBesitzer` (0600) wie die Hauptdatei – Personendaten in Backups nicht offener als das Original.

## DR: DTV-Regelwerk gegen die gesamte TSO

#### R5-DR-1, P2: „Basic Kombination“ (Anhang 8) ist nur für D-Paare als errechnete Fassung möglich; C-Klasse und getanzte Fassung fehlen, und die Prüfung vor dem Start meldet die zulässigen Turniere als Regelverstoß
- **Was passiert:** Anhang 8 (S. 348 f.) lässt die Kombination in der D- und C-Klasse als Landesmeisterschaft und offenes Turnier zu, getanzt oder errechnet. In der D-Klasse sind es acht Tänze ohne Wiener Walzer und Paso Doble. Das Programm erklärt die Klassen für nicht vorgesehen und verlangt für D alle zehn Tänze. Bei der errechneten C-Kombination hängt es die D-Ergebnisse nicht hinter die C-Ergebnisse. Aus zwei reinen C-Turnieren angelegt, fehlen Paare mit D/C oder C/D im Ergebnis, ohne dass ein Hinweis erscheint. `nichtUmgesetzt` nennt nur die getanzte Fassung, nicht die C-Kombination.
- **Auslösen:** Turnier „Hauptgruppe D, Kombination, OT“ mit fünf Wertungsrichtern anlegen und die Prüfung vor dem Start ansehen; oder Hauptgruppe C Standard und Latein als errechnete Kombination verknüpfen.
- **Fundstelle:** `regelwerk/dtv-tso-2027.json:251` und `taenzeJeKlasse`/`startklassenJeGruppe` bei „Einzel“; `src/kern/errechnetekombination.cpp:339` (Hinweis nur bei verschiedenen Klassen)
- **Beleg:** Eigenes Prüfprogramm gegen `starthinweise`: „Klasse D ist in der Startgruppe Hauptgruppe nach dem Regelwerk nicht vorgesehen.“ und „D Kombination: Langsamer Walzer, Tango, Wiener Walzer, Slowfox, Quickstep, Samba, Cha-Cha-Cha, Rumba, Paso Doble, Jive“. Zur errechneten C-Kombination: Quelltext gelesen, `regelhinweise` prüft nur `gleicheKlasse`.
- **Art:** ausgeführt
- **Vorschlag:** D- und C-Kombination mit ihren Tänzen für LM und OT in die Regeldatei aufnehmen, die D-Liste bei der errechneten C-Kombination anhängen und bis dahin bei zwei C-Turnieren darauf hinweisen und die Lücke in `nichtUmgesetzt` nennen.

#### R5-DR-2, P2: Die drei ausländischen Wertungsrichter bei Deutschen Meisterschaften (D 8.1.1.4) prüft das Programm nicht
- **Was passiert:** D 8.1.1.4 (S. 28) verlangt bei den Deutschen Meisterschaften der Hauptgruppe S, Kinder, Junioren und Jugend je drei ausländische Wertungsrichter, ebenso bei den Meisterschaften anderer Altersgruppen derselben Veranstaltung am selben Wochenende. Beim internationalen Turnier gibt es die entsprechende Prüfung (D 8.1.4.1, zwei), bei der DM weder Wert noch Hinweis, und `offen`/`nichtUmgesetzt` nennen die Lücke nicht.
- **Auslösen:** DM Hauptgruppe S Standard mit neun deutschen Wertungsrichtern aus neun Landesverbänden ansetzen.
- **Fundstelle:** `regelwerk/dtv-tso-2027.json` Turnierform „DM“ bei „Einzel“ ohne `wertungsrichterAusland` (vorhanden nur in Zeile 554, 1370, 1627); ausgewertet in `src/kern/auswertung.cpp:1176` und `src/kern/sonderfaelle.cpp:487`
- **Beleg:** Eigenes Prüfprogramm: DM Hauptgruppe S mit 9 Wertungsrichtern, davon 0 ausländische, und DM Jugend A mit 2 ausländischen: kein Hinweis zum Gericht. Gegenprobe IT mit 1 ausländischen: „Ausländische Wertungsrichter: 1, vorgeschrieben sind mindestens 2 (TSO D 8.1.4.1).“
- **Art:** ausgeführt
- **Vorschlag:** Mindestzahl 3 für die betroffenen Startgruppen der DM in die Regeldatei aufnehmen und die Fundstelle im Hinweis aus den Daten nehmen.

#### R5-DR-3, P3: Der offene Punkt „ESV-Ergebnisdatei nicht erstellt“ nennt mit TSO D 7.2 die falsche Regel
- **Was passiert:** D 7.2 (S. 27) regelt die Unterschriften bei papierhafter Durchführung. Die Pflicht, das Endergebnis in der ESV bereitzustellen, steht samt Frist von 12 Stunden in C 16.5.3 (S. 22). Wer nachschlägt, findet die Pflicht nicht, und die Frist nennt das Programm nirgends.
- **Auslösen:** DTV-Turnier ohne ESV-Datei abschließen wollen.
- **Fundstelle:** `src/kern/abschluss.cpp:137` und `:141`
- **Beleg:** Quelltext: `satz("ESV-Ergebnisdatei nicht erstellt (TSO D 7.2)")`; dieselbe Ziffer steht richtig bei den Unterschriften in derselben Funktion (`:130`).
- **Art:** gelesen
- **Vorschlag:** C 16.5.3 nennen und die Frist von 12 Stunden dazuschreiben.

#### R5-DR-4, P3: Die Zahl der Nationen bei internationalen Turnieren und Einladungsturnieren mit internationaler Beteiligung wird nicht geprüft
- **Was passiert:** F I 4.11.4 (S. 50) verlangt beim internationalen Turnier Teilnehmende aus mindestens vier Nationen, 4.14.6 (S. 51) lässt beim Einladungsturnier mit internationaler Beteiligung höchstens drei zu. Danach richten sich Turnierform, Turnierrang und die Regel zu den ausländischen Wertungsrichtern. Das Programm kennt die Nation der Starter, prüft die Zahl aber nicht; auch `nichtUmgesetzt` nennt sie nicht.
- **Auslösen:** Internationales Turnier (IT) Hauptgruppe S mit zehn deutschen Paaren ansetzen und die Prüfung vor dem Start ansehen.
- **Fundstelle:** `src/kern/ablaufhinweise.cpp` (`klasseUndForm`), `regelwerk/dtv-tso-2027.json` Turnierformen „IT“ und „IET“ ohne Wert
- **Beleg:** Eigenes Prüfprogramm gegen `starthinweise`: IT mit zehn Paaren aus einer Nation und IET mit zehn Paaren aus fünf Nationen, je fünf Wertungsrichter: kein Hinweis zu den Nationen. Eine Suche nach „4.11.4“ und „4.14.6“ im Quelltext bleibt leer.
- **Art:** ausgeführt
- **Vorschlag:** Mindest- und Höchstzahl der Nationen je Turnierform in die Regeldatei aufnehmen und als Hinweis ausgeben.

#### R5-DR-5, P3: Die Liste `nichtUmgesetzt` der Regeldatei verschweigt Lücken bei Breitensportpaaren und Breitensportwettbewerben
- **Was passiert:** Anhang 8 (S. 350 f.) regelt Paare mit Breitensport ID-Karte in D-Turnieren: bei Landesmeisterschaften nicht startberechtigt (3.3), bei offenen LM wie Paare fremder Verbände (3.3.1), kein Mittanzen in der C-Klasse als Sieger (3.4), keine Erwähnung im Turnierbericht (3.6). Ein Kennzeichen dafür gibt es nicht, also auch keine Prüfung. Für Breitensportwettbewerbe empfehlen die Richtlinien (S. 353, III.3.2 und 3.3) die Ziffernwertung statt Kreuzen und Plätzen; auch sie fehlt. Beides steht nur in den Arbeitsdokumenten (`docs/wettbewerbsarten/README.md:6`, `breitensport-equality-kombination.md:96`), nicht in der Regeldatei, die als Verzeichnis der Lücken gilt.
- **Auslösen:** `regeln.nichtUmgesetzt` lesen; ein Breitensportpaar, das die D-Klasse gewonnen hat, in der C-Klasse als mittanzenden Sieger nachmelden: Das Programm kann den Unterschied nicht erfassen.
- **Fundstelle:** `regelwerk/dtv-tso-2027.json:247`, `src/kern/modell.h:84` (`Starter` ohne Kennzeichen)
- **Beleg:** Elf Einträge in `nichtUmgesetzt`, keiner nennt Breitensport. Suche nach „breitensport“ in `modell.h`, `src/app/nachmeldedialog.cpp` und `src/esv`: kein Treffer.
- **Art:** gelesen
- **Vorschlag:** Die Lücken eintragen und ein Kennzeichen „Breitensport ID-Karte“ am Starter mit Hinweisen zu LM und Mittanzen ergänzen.

### Urteil
Für Einzel, Solo und Synchro Duo sowie Formationen Standard/Latein ist das Regelwerk in den geprüften Teilen richtig hinterlegt und verdrahtet, ein falsches Ergebnis habe ich nicht gefunden; unvollständig ist es bei der Basic Kombination und einigen Besetzungs- und Teilnahmeregeln. Geprüft gegen die TSO „Stand: Dezember 2026“, gültig ab 01.01.2027; Regeldatei Fassung 2027, Stand 2027-01-02, Revision 19. Die lokal gespeicherte Seite der Satzungen und Ordnungen verweist auf dieselbe Fassung, keine neuere.

### Gut
- Rundenfolge für 1 bis 200 Starter und 32 Ketten mit Gleichstand (je 15 bei Einzel und Solo, zwei bei Kombination) entsprechen der TSO, auch der unveränderte Teiler nach 6.5.4.3.
- Sternchen: Tabelle und gekürzte Kreuzvorgabe stimmen an allen gerechneten Grenzen (17/18, 79/80, 113/114, 192).
- Jede in der Regeldatei (Ausnahme: der tote Verweis E 6.14 der TSO selbst) und im Quelltext genannte Ziffer aus C, D, E, F und G gibt es in der geltenden Fassung.
- Wo die TSO schweigt oder sich widerspricht, entscheidet das Programm nicht selbst, sondern fragt die Turnierleitung oder verweist auf den DTV-Sportwart.

### Nicht geprüft
- Teil I, JMC: laut Auftrag zurückgestellt. Teile H, O, P: laut Auftrag nicht gebaut.
- Diamond Cup: Ablauf gesehen (Vorrunde zwei Drittel, 1. Zwischenrunde die Hälfte, dann 14 und 6), die zugrunde liegenden Bestimmungen der Sportkommission (4.12.3) lagen nicht vor.
- Beschlüsse der Sportkommission und von SAS/Länderrat: nur die Titel lagen vor, nicht die PDF-Dateien. Nach den Titeln nichts Neueres als 17.11.2026 (SK) und 03.12.2026 (SAS/LR).
- Anhang 2 (Skating): Regeln und die Beispiele G bis N gelesen, aber nicht mit eigenem Programm nachgerechnet; das ist Sache eines anderen Prüfers.
- Anhang 5 (Beispiele kombinierter Turniere) und F I 7.1.10: nicht selbst nachgerechnet, nur der vorhandene Test `tst_kombiniert` ausgeführt (39 bestanden).
- Oberfläche und Ausdrucke: nicht bedient; geprüft wurde der Kern.

#### Deckungstabelle

| Ziffer | Status | Bemerkung |
|---|---|---|
| Glossar | stimmt | Ziffernwertung fehlt (R5-DR-5) |
| A, B | nicht Programmaufgabe | Gremien, Amateurstatus; nur Überschriften gelesen |
| C 12.3, 12.4 | teilweise | Nachmeldung von Doppelstartern ja, Meldeschluss führt die ESV |
| C 14.1, 14.2 | stimmt | Höchstbeträge in `startgeld.cpp:71` |
| C 16.2 bis 16.6 | stimmt | falsche Fundstelle am Turnierende (R5-DR-3) |
| C 16.7, D 7.1 | nicht Programmaufgabe | Bestätigung in der ESV |
| C 19 | stimmt | gelesen |
| D 2.2, 4 bis 6 | stimmt | gelesen |
| D 7.2 | stimmt | Unterschriften nur bei papierhafter Durchführung |
| D 8.1.1 bis 8.1.3, 8.1.5 | stimmt | alle Zahlen verglichen und gerechnet; Ausnahme 8.1.1.4 |
| D 8.1.1.4 | fehlt | R5-DR-2 |
| D 8.1.4 | stimmt | 8.1.4.1 mit Hinweis |
| D 8.1.6 | nicht Programmaufgabe | Mannschaft, nicht gebaut |
| D 8.1.7 | teilweise | mehr Wertungsrichter werden zugelassen, der Hinweis nennt die Ziffer; dass am Tag einer Meisterschaft alle werten müssen, prüft nichts |
| D 8.1.8, 8.1.9 | stimmt | ungerade bzw. gerade, mit Genehmigung |
| D 8.2, 8.3.1, 8.3.3, 11.10 | stimmt | 8.3.1 gerechnet, Rest gelesen |
| D 8.3.2, 8.3.4, 8.3.5 | nicht Programmaufgabe | Einsätze werden nicht zentral geführt |
| E | nicht Programmaufgabe | Startbuch, Lizenz, Startruhe führt die ESV |
| F I 1, 2.1, 3.2 bis 3.4 | stimmt | Zelle für Zelle mit dem Layouttext verglichen |
| F I 2.6 | fehlt | in `nichtUmgesetzt` genannt |
| F I 3.1 | nicht Programmaufgabe | Takte und Dauer überwacht der Beisitzer |
| F I 4.1 | nicht Programmaufgabe | Nominierung |
| F I 4.2 bis 4.10 | stimmt | Klassen, Formen, Sternchen |
| F I 4.11, 4.14, 4.15 | teilweise | Nationen fehlen (R5-DR-4) |
| F I 4.12, 4.13 | teilweise | Punkte stimmen; Startrecht 4.13.1.1/2 in `nichtUmgesetzt` |
| F I 5.3 | Entscheidung gegen den Wortlaut | Senioren I nicht in der Hauptgruppe (Anhang 6 Tabelle 4); übrige Zellen stimmen |
| F I 6.1, 6.2 | stimmt | Regeldaten gelesen |
| F I 6.3 | nicht Programmaufgabe | Flächengröße |
| F I 6.5.1 bis 6.5.3 | stimmt | gerechnet; 96er-Runde mit gleicher Auslosung für alle Tänze |
| F I 6.5.4.1 bis 6.5.4.5 | stimmt | gerechnet; geteilte Endrunde in `nichtUmgesetzt` |
| F I 6.5.4.6 | Entscheidung gegen den Wortlaut | bei 97 bis 113 Paaren 48 statt 60 für die 2. Zwischenrunde; übrige Zeilen stimmen |
| F I 6.5.4.7 | stimmt | gerechnet |
| F I 6.5.5, 6.5.6 | stimmt | gelesen, vorhandene Tests bestanden |
| F I 6.6 bis 6.8 | stimmt | gelesen; verdeckte Platzwertung bei DM, DC, GM, RLT in `eingabemaske.cpp:317` |
| F I 7 | stimmt | Aufstieg rechnet die ESV (E 8.3.1) |
| F I 8 | nicht Programmaufgabe | Kleidung |
| F I 9.1 | stimmt | Punkte 1 bis 80 verglichen; ausländische Paare (9.1.2) in der Serienwertung nicht geprüft |
| F I 10 | stimmt | gelesen |
| F II | nicht Programmaufgabe | leer |
| F III 70 bis 73 | TSO unklar | Tabellen widersprechen sich (Fragen 1 und 2), sonst stimmt |
| F III 74 bis 78 | stimmt | 74.3 Zelle für Zelle, 75.5 gerechnet, Umsetzung der Fundstellen geprüft |
| F III 79 | nicht Programmaufgabe | Auslandsstarts |
| G I 14, 15, 17 und G II 64, 65, 67 | stimmt | Liga, 1. Bundesliga, Aufstieg, DM mit 2 bis 14 Formationen gerechnet, Solo-Formation nur Liga und DM |
| G I 18 bis 20, G II 68 bis 70 | stimmt | gelesen, `tst_formation` bestanden |
| G I 21, G II 71 | fehlt | in `nichtUmgesetzt`, laut Auftrag nicht gebaut |
| G übrige | nicht Programmaufgabe | Liga- und Kleidungsbestimmungen |
| J bis N, Anhang 1, 3, 7 | nicht Programmaufgabe | Lizenzen, Proteste, Kodex, Kleidung, Doping, Werbung; nur Überschriften bzw. Anfang gelesen |
| Anhang 4 | stimmt | alle 50 Werte „zwei Drittel“ sind kaufmännisch gerundet, wie im Programm; die „Annahme F-A3“ ist damit belegt |
| Anhang 6 | stimmt | Doppelstart |
| Anhang 8 Basic Kombination | teilweise | R5-DR-1 |
| Anhang 8 Breitensport | teilweise | R5-DR-5 |
| Anhang 8 Equality | stimmt | gelesen |

#### Fragen an den DTV
1. F III: Senioren IV Latein steht in 71.1 und 73.2, fehlt aber in 73.3 und 73.4. Sind Landesmeisterschaften und offene Turniere zulässig? 73.2.1 verlangt die Landesmeisterschaft für die DM.
2. F III 71.1 führt Senioren V in der E-Klasse auch für Latein. Gibt es diese Klasse? Das Programm meldet sie als nicht vorgesehen.
3. F I 6.5.4.6: Bei 97 bis 113 Paaren führen 80 und 60 mit Halbierung zu fünf Zwischenrunden, 6.5.1.1 nennt ab 80 Paaren die vierte. Was gilt?
4. F I 5.3.2 und Anhang 6 Tabelle 4 widersprechen sich beim Start von Senioren I in der Hauptgruppe.
5. F I 6.5.1.2 (Kombination höchstens vier Runden) gegen 6.5.1.1 (dritte Zwischenrunde ab 49 Paaren).
6. Tote Verweise: F I 6.1.1 auf 7.1.7, F III 75.1.1 auf 76.1.7, Anhang 8 auf E 6.14.

### Nebenbei gesehen
- `src/server/digianzeige.cpp:93` nennt „TSO G 17.6“, gemeint ist G I 17.6.

#### R5-DZ-1, P2: Ein Turnier mit vier Wertungsrichtern beginnt ohne Rückfrage, mit dreien ist es gesperrt
- **Was passiert:** Beim offenen Turnier (Soll fünf) sperrt das Programm bei drei Wertungsrichtern, bis eine Genehmigung eingetragen ist. Bei vier (Landesmeisterschaft: vier oder sechs) steht nur ein Hinweis da. TSO D 8.1.8 lässt aber nur eine andere ungerade Zahl genehmigen; vier ist also nie zulässig. Der Vermerk entsteht erst nach der ersten Runde im Turnierbericht.
- **Auslösen:** OT mit 8 Paaren und 4 Wertungsrichtern laden, alle Rückfragen verneinen, „Weiter“.
- **Fundstelle:** `src/kern/ablaufgericht.cpp:329`, `src/kern/sonderfaelle.cpp:405`
- **Beleg:** OT 3: „Weniger Wertungsrichter als vorgesehen: Genehmigung nach TSO D 8.1.8 bestätigen (wer, wann).“ OT 4: frei, „Weiter“ ok, keine Frage gestellt; das Turnier ließ sich bis zum Ergebnis werten. `docs/abnahme-kleines-turnier.md` Zeile 14 nennt das Verhalten, begründet es aber nicht.
- **Art:** ausgeführt
- **Vorschlag:** Eine gerade Zahl im Einzel mindestens so sperren wie eine zu kleine ungerade, also mit ausdrücklicher Bestätigung (wer, wann).

#### R5-DZ-2, P2: Von 97 bis 113 Paaren plant das Programm eine andere Kreuzvorgabe als die TSO-Tabelle
- **Was passiert:** TSO F I 6.5.4.6 schreibt für 113 bis 97 Paare 80 Kreuze und danach 60 vor. Das Programm plant 80 und danach 48. Es weist vor dem Start darauf hin und verweist an den DTV-Sportwart, plant aber von sich aus die abweichende Zahl. Grundlage ist laut Regeldatei eine einzelne Rückmeldung, kein Beschluss. Der Katalog nennt dtv14-1.1 und dtv14-1.8 ohne Einschränkung „erfüllt“.
- **Auslösen:** Turnier mit 97 oder 113 Paaren anlegen, Vorrunde mit 80 Kreuzen werten, erste Zwischenrunde ansehen.
- **Fundstelle:** `regelwerk/dtv-tso-2027.json:46`
- **Beleg:** 23 Paarzahlen von 2 bis 192 gegen die Tabelle im PDF geprüft, 21 stimmen. 97: Vorrunde 97/80, Zwischenrunde 80/48; 113: ebenso. Gedruckt: „113 – 97“, 80, dann 60.
- **Art:** ausgeführt
- **Vorschlag:** Bis zu einer schriftlichen Bestätigung des DTV die gedruckte 60 vorgeben und 48 nur zur Wahl stellen.

#### R5-DZ-3, P2: Erkennt die Mehrheit in der Endrunde einen Lift, geht es ohne Rückfrage mit Platz für das Paar weiter
- **Was passiert:** TSO F I 6.7.2 verlangt dann die Disqualifikation. Der Hinweis steht nur im Schritt „Wertungen erfassen“. Nach „Weiter“ ist er weg, es kommt keine Frage. Ergebnisliste und Siegerehrungsliste führen das Paar mit Platz, der Turnierbericht schweigt. Erst die Abschlussliste am Turnierende hat dazu einen offenen Punkt.
- **Auslösen:** Endrunde mit 6 Paaren und 5 Wertungsrichtern; drei (oder alle) geben Nr. 11 ein „L“, die übrigen Plätze 1 bis 5; „Weiter“, dann Ergebnisliste und Siegerehrungsliste drucken.
- **Fundstelle:** `src/kern/auswertung.cpp:284` (Hinweis), `src/kern/abschluss.cpp:110` (erst am Ende)
- **Beleg:** Vor „Weiter“: „Mehrheit der Wertungsrichter erkennt Lift – Disqualifikation Pflicht“. Danach Schritt „Endrundenergebnis“, Hinweise leer, Fragen leer. Mit drei „L“ im ersten Tanz stand Nr. 11 auf Platz 2, mit „L“ von allen in allen Tänzen auf Platz 6; im Turnierbericht kein Wort zum Lift. Beim Abschluss 5 statt sonst 4 offene Punkte; dass der fünfte der Lift ist, ist aus dem Code gelesen.
- **Art:** ausgeführt
- **Vorschlag:** Beim Weiterschalten nachfragen und den Hinweis im Ergebnisschritt stehen lassen, solange die Disqualifikation fehlt.

#### R5-DZ-4, P2: Nach einer Disqualifikation meldet der ESV-Versand einen Fehler und überträgt einen Platz, den auch ein anderes Paar haben kann
- **Was passiert:** Ein disqualifiziertes Paar hat nach TSO C 19.1 keinen Platz. In die Ergebnisdatei kommt seine Zeilenposition. In meinem Lauf stand dort für das disqualifizierte Paar und für ein platziertes Paar jeweils Platz 6, Platz 5 fehlte. Das Programm stuft das selbst als Fehler ein („die ESV nimmt die Daten so voraussichtlich nicht an“); gesendet wird nur trotz Fehler. `docs/schnittstelle-esv.md` 8.7 nennt die Frage offen, die Kataloge führen Ergebnisversand (dtv-1.6) und Disqualifikation (dtv-2.5) als „erfüllt“.
- **Auslösen:** Turnier aus der nachgebauten ESV, in der Endrunde Nr. 3 disqualifizieren, abschließen, Endergebnis senden.
- **Fundstelle:** `src/esv/ergebnis.cpp:1125`
- **Beleg:** Rumpf: startNr 9 platzGesamtVon/Bis 6, vd 0; startNr 3 platzGesamtVon/Bis 6, vd 3. Befund: „Übertragen mit Platz 6 (Position am Ende der Runde, kann mit dem Platz anderer Paare zusammenfallen) und vd = 3; vor dem Upload klären.“
- **Art:** ausgeführt
- **Vorschlag:** Mit dem DTV klären, welcher Platz zu einer Disqualifikation gehört, und die Punkte bis dahin im Katalog als „teilweise“ führen.

#### R5-DZ-5, P3: Der Turnierbericht nennt unentschuldigt fehlende Paare nur als Zahl
- **Was passiert:** Unentschuldigtes Fehlen ist nach TSO C 12.5 ein Verstoß, Verstöße gehören nach C 16.3.2 in den Turnierbericht. Dort steht nur die Anzahl, unter „Besondere Vorkommnisse“: „Keine weiteren als die oben genannten.“ Wer gefehlt hat, steht in der korrigierten Startliste.
- **Auslösen:** Ein Paar im Check-in auf „unentschuldigt“ setzen, Turnier beenden, Turnierbericht drucken.
- **Fundstelle:** `src/druck/unterlagen.cpp:387`
- **Beleg:** „Nicht angetreten | 1 entschuldigt, 1 unentschuldigt“, sonst keine Angabe zum Paar.
- **Art:** ausgeführt
- **Vorschlag:** Startnummer und Namen der unentschuldigt Fehlenden im Turnierbericht aufführen.

#### R5-DZ-6, P3: Die Checkliste auf dem Deckblatt lässt vorgeschriebene Unterlagen aus
- **Was passiert:** dtv14-3.7 verlangt berichtigtes Programm, Wertungstabelle der Endrunde und gegebenenfalls Skatingtabelle. Unter „Inhalt der Unterlagen“ zum Abhaken fehlen diese drei. Laut Katalog fehlen sie auch im „Unterlagenpaket“ und sind einzeln zu drucken. Wer nach dem Deckblatt arbeitet, vergisst sie leicht.
- **Auslösen:** Deckblatt eines beendeten Turniers drucken.
- **Fundstelle:** `src/druck/unterlagen.cpp:1085`
- **Beleg:** Gedruckt werden Turnierbericht, Ergebnisliste, Startliste mit Ergebnis, Wertungstabelle gesamt, Qualifikationsübersicht, Wertungszettel.
- **Art:** ausgeführt
- **Vorschlag:** Die drei Listen in Checkliste und Paket aufnehmen, die Skatingtabelle nur, wenn sie verfügbar ist.

#### R5-DZ-7, P3: Die Beispielausdrucke entstehen ohne Regelwerk und tragen keinen Vermerk der Fassung
- **Was passiert:** `--druck-beispiele` druckt auf den gesehenen Turnierlisten „nach (nicht geladen)“. Im Turnierbericht ist „Regelwerk“ leer, und die Ergebnisliste nennt die Zahl der Geschlagenen „nach dieser TSO-Fassung keine Pflicht“. Als Muster für eine Zulassung taugen sie so nicht. Im bedienten Programm stimmt der Vermerk.
- **Auslösen:** `tanzturnier --druck-beispiele <ordner>`, Turnierbericht öffnen.
- **Fundstelle:** `src/app/main.cpp:275`
- **Beleg:** Turnierbericht: „Regelwerk: , Revision 1“. Derselbe Bericht aus dem Prüfstand: „Regelwerk: TSO 2027, Revision 19“.
- **Art:** ausgeführt
- **Vorschlag:** Vor den Beispielausdrucken die mitgelieferten Regelwerke laden.

#### R5-DZ-8, P3: Einzahl falsch in zwei Listen
- **Was passiert:** „1 Paare ausgeschieden; …“ auf dem Aushang der Ausgeschiedenen, „1 Turniere, 7 Meldungen.“ auf dem Programm.
- **Auslösen:** Runde mit genau einem Ausgeschiedenen; Veranstaltung mit einem Turnier.
- **Fundstelle:** `src/druck/listen.cpp:2231`, `src/druck/veranstaltungslisten.cpp:332`
- **Beleg:** Wortlaut wie oben aus den erzeugten Listen.
- **Art:** ausgeführt
- **Vorschlag:** Einzahl gesondert behandeln.

### Urteil
Mit Einschränkungen: Rechnung und Unterlagen eines kleinen Einzelturniers stimmen, vor einer Zulassung sind R5-DZ-1 bis R5-DZ-4 zu klären.

### Gut
- Ein Turnier mit 14 Paaren über Vorrunde (Gleichstand 12/13), Zwischenrunde (Gleichstand 6/7) und Endrunde mit Regel 10, Regel 11 und geteiltem Platz stimmt mit meiner eigenen Rechnung überein.
- 1362 Zufallsendrunden (3 bis 9 Wertungsrichter, 2 bis 8 Paare, 1 bis 5 Tänze) gegen eine eigene Rechnung nach Anhang 2: keine Abweichung.
- Beim DTV rechnet das Programm keine Aufstiegspunkte: In der ESV-Datei stehen Punkte und Platzierungen auf null, aufstieg auf 0; die Startbuchpunkte gelten laut Code nur für den TAF.
- Von Hand angelegte Turniere gehen nicht an die ESV; feste Gruppen bei 100 Paaren und zu kleine Wertungsgerichte bei DM, DC und RLT werden richtig behandelt.
- Zehn Testprogramme ganz, `tst_nachweis` und zehn weitere genannte Testfunktionen ausgeführt, alle bestanden.

### Nicht geprüft
- Tabelle aller Anforderungen mit Status und Beleg: `<Arbeitsordner>/w/DZ/DZ-tabelle.md`. „Belegt“ heißt dort teils nur, dass der genannte Herstellertest bestanden ist; die Spalte Beleg sagt, was zutrifft.
- Eingabe über Maske und Tastatur: Die Wertungen kamen über den Prüfstand ins Modell, der Ablauf lief über das echte Hauptfenster ohne sichtbare Oberfläche.
- Szenarien unter `tests/behave`: `behave` ist auf dem Rechner nicht installiert. Selbsttest nicht gestartet (Dauer); Punkte, die nur er belegt, stehen als „nicht nachgeprüft“.
- Echte ESV: verboten, nur der Nachbau. Dessen Annahme beweist nicht, dass die ESV die Datei annimmt.
- Formation, JMC, Kombinationen mehrerer Turniere, Stichrunden, Digi-Geräte und Mehrplatz: nur über Tests des Herstellers oder gar nicht, wegen des Umfangs.
- Die drei Anforderungskataloge liegen nur als Zusammenfassung des Herstellers vor, die Originale und die Beispiel-Layouts fehlen; ob die Zusammenfassung vollständig ist, kann ich nicht sagen.
- Ob sich bei R5-DZ-2 die Kreuzvorgabe der Zwischenrunde von Hand auf 60 stellen lässt.

### Nebenbei gesehen
- `regelwerk/dtv-tso-2027.json:51` nennt im Kommentar eine Person mit Namen.
- `docs/abnahme-kleines-turnier.md` Zeile 22 sagt, die feste Auslosung ab der 96er-Runde sei „nicht automatisch“; das Programm macht sie bei 100 Paaren von selbst.

## ES: Prüfer ESV-Schnittstelle

#### R5-ES-1, P2: Die Ergebnisdatei überträgt für aus der ESV geladene Turniere keine Startgruppe, wenn der Starter keinen Startbucheintrag hat, bei Formationen nie
- **Was passiert:** Der Import legt die Startgruppe in der Langform an („Hauptgruppe“). Der Export kennt nur Kürzel und die WDSF-Namen. Ohne Startbucheintrag (z. B. ausländische oder von Hand nachgemeldete Paare) geht `startgruppe: null` an den Verband, bei FormationStdLat für jedes Team. Mit Startbucheintrag fehlen Kin, U21, MCI, MCII, G55 und Ls66. Der Hinweis „hat keinen ESV-Schlüssel“ ist falsch, denn das Turnier kam mit genau diesem Schlüssel. Das Schema erlaubt `null`, die Datei wird also nicht deswegen abgelehnt.
- **Auslösen:** Turnier mit `startgruppe: "Hgr"` aus der ESV laden, Paar ohne `startbuch` oder eine Formation werten, Ergebnisdatei erzeugen.
- **Fundstelle:** `src/esv/ergebnis.cpp:1093-1107` (`einstufung`), `src/esv/ergebnis.cpp:1063` (`uebernimmStartbuch`, Liste `bekannt`), `src/esv/zuordnung.cpp:67`
- **Beleg:** Umlauf Import zu Ergebnisdatei mit allen 17 Gruppen. Einzel ohne Startbuch: alle `null`. Einzel mit Startbuch: KinI, KinII, JunI, JunII, Jug, Hgr, HgrII, SenI bis SenIV richtig, die sechs genannten `null`. FormationStdLat: immer `null`.
- **Art:** ausgeführt
- **Vorschlag:** In `einstufung()` die Gruppe des Turniers immer über `startgruppeKurz` führen und die Liste um die fehlenden Gruppen ergänzen, mit Umlauftest über alle Schlüssel.

#### R5-ES-2, P2: Jede Disqualifikation gilt als Fehler der Datei; der Ausweg „Trotzdem speichern“ gibt zugleich alle anderen Fehler frei, und der übertragene Platz kollidiert
- **Was passiert:** Ein regulär abgeschlossenes Turnier mit Disqualifikation lässt sich nur mit „Trotzdem speichern (die Datei würde so voraussichtlich nicht angenommen)“ abgeben. Der Haken gilt pauschal, auch für zugleich vorhandene echte Fehler. Der übertragene Platz ist die letzte Position der Runde und fällt mit dem eines anderen Paares zusammen, während der frei gewordene Platz leer bleibt. Nimmt die ESV die Datei an, steht das disqualifizierte Paar dort gleichauf mit einem gewerteten. Dass die Platzregel offen ist, steht in der Doku (8.7); neu sind die Kollision trotz freiem Platz und die pauschale Freigabe.
- **Auslösen:** Endrunde mit sechs Paaren, Nr. 3 nach dem ersten von zwei Tänzen disqualifizieren, ESV-Dialog öffnen.
- **Fundstelle:** `src/esv/ergebnis.cpp:1118-1129`, `src/app/exportdialoge.cpp:971-975`
- **Beleg:** Druckliste 1, 2, 3, 5, 6 und D (Platz 4 frei). Datei: Nr. 3 mit Platz 6–6 und `vd` 3, Nr. 6 ebenfalls 6–6. Beim Sieger als Disqualifiziertem: Platz 1 leer, er selbst 6–6 neben zwei Paaren mit 5–6. Gegen die Attrappe mit Haken gesendet: „Von der ESV angenommen“.
- **Art:** ausgeführt
- **Vorschlag:** Die Disqualifikation als eigene, einzeln zu bestätigende Rückfrage führen, echte Fehler davon getrennt halten und die Platzregel bei der Ergebnisstelle klären.

#### R5-ES-3, P2: Wird der ESV-Dialog während des Sendens geschlossen, bricht das Programm ab, ohne zu sagen, dass das Ergebnis angekommen sein kann
- **Was passiert:** „Schließen“ und Escape wirken auch bei laufender Übertragung. Die Meldung kann dann schon beim Verband sein. Es erscheint kein Hinweis, das Programm behandelt den Vorgang wie „nicht abgegeben“, und eine eben gesetzte Endzeit wird zurückgenommen. Der Dialog für Ausfallmeldungen sperrt genau das mit der Begründung „sonst wäre offen, was angekommen ist“.
- **Auslösen:** An die ESV senden, die Gegenstelle antwortet nicht, Dialog schließen.
- **Fundstelle:** `src/app/exportdialoge.cpp:926` (rejected direkt auf `QDialog::reject`), zum Vergleich `src/app/esvausfaelle.cpp:151`; Folge in `src/app/verbandsaktionen.cpp:243-246`
- **Beleg:** Schweigender lokaler Server: „POST angekommen 1, sendet 1, Status: Sende an die ESV …“, danach „reject geschlossen=1 gesendet=0 angenommen=0“.
- **Art:** ausgeführt (Dialog), gelesen (Rücknahme der Endzeit)
- **Vorschlag:** `reject()` während des Sendens sperren oder nachfragen und den offenen Ausgang am Turnier vermerken.

#### R5-ES-4, P2: Nach einer Zeitüberschreitung oder einem Abriss steht „Nicht angenommen“ neben zwei einander widersprechenden Anweisungen
- **Was passiert:** Ist das Ergebnis angekommen und nur die Antwort verloren, beginnt die Meldung mit „Nicht angenommen“, obwohl das offen ist. Danach folgt „im Vereinsportal nachsehen oder noch einmal senden“ und gleich darauf „im Portal nachsehen, bevor erneut gesendet wird“. Auch bei „nicht erreichbar“, wo gar keine Verbindung zustande kam, heißt es, die Ankunft sei offen.
- **Auslösen:** Gegenstelle nimmt den POST vollständig an und trennt ohne Antwort.
- **Fundstelle:** `src/app/exportdialoge.cpp:1365-1374`, `src/esv/esvclient.cpp:303-308`
- **Beleg:** Ein POST angekommen, Status wörtlich: „Nicht angenommen: Die ESV hat nicht geantwortet. Ob die Daten angekommen sind, ist offen; bitte im Vereinsportal nachsehen oder noch einmal senden. Ob die Daten ankamen, ist offen; bitte im Portal nachsehen, bevor erneut gesendet wird.“
- **Art:** ausgeführt
- **Vorschlag:** Bei offenem Ausgang „Keine Bestätigung“ und genau eine Anweisung zeigen, den Zusatz bei fehlender Verbindung weglassen.

#### R5-ES-5, P2: Wer nach der Annahme Angaben ändert, die in der Ergebnisdatei stehen, erfährt nicht, dass der Verband noch den alten Stand hat
- **Was passiert:** Die DTV-ID eines Wertungsrichters und der Name eines von Hand gemeldeten Starters lassen sich nach Abschluss und Annahme ändern. Die Datei wäre danach eine andere, das Turnier gilt aber weiter als von der ESV angenommen. Nur Änderungen an Wertung, Turnier- und Berichtsangaben setzen den Merker zurück.
- **Auslösen:** Ergebnis senden, Turnier abschließen, auf der Seite Wertungsrichter die DTV-ID berichtigen.
- **Fundstelle:** `src/app/hauptfenster.cpp:555-561` (`bearbeitet` setzt nur die Merker des Partnerturniers zurück), `src/kern/ablauf.cpp:220` (`unterlagenVeraltet` wird auf diesen Wegen nicht gerufen)
- **Beleg:** Im Hauptfenster nachgestellt: vorher, nach geänderter DTV-ID und nach geändertem Namen jeweils „erstellt 1 angenommen 1“, der Prüfwert der erzeugten Datei ist jedes Mal ein anderer.
- **Art:** ausgeführt
- **Vorschlag:** Mit der Annahme eine Prüfsumme der gesendeten Datei ablegen und bei Abweichung „noch einmal senden“ in die Abschlussliste stellen.

#### R5-ES-6, P3: Der akademische Titel aus der ESV geht als Teil des Vornamens an den Verband zurück
- **Was passiert:** Der Import fügt Titel und Vorname zusammen. Die Ergebnisdatei nennt dann einen anderen Vornamen als die Startliste der ESV.
- **Auslösen:** Starter mit `titel: "Dr."`, `vorname: "Max"` laden und die Ergebnisdatei erzeugen.
- **Fundstelle:** `src/esv/esvimport.cpp:218`
- **Beleg:** Datei enthält `"vorname": "Dr. Max"`.
- **Art:** ausgeführt
- **Vorschlag:** Den Titel getrennt speichern und nur in Anzeige und Druck voranstellen.

#### R5-ES-7, P3: Starter ohne ID in der Startliste bekommen alle die ID 0; beim erneuten Abruf verschwindet eines von zwei solchen Paaren
- **Was passiert:** Fehlt `id`, ist sie `null` oder zu groß, wird sie zu „0“. Beim nächsten Abruf gelten alle diese Paare als derselbe Starter, eines wird als „laut ESV nicht mehr gemeldet“ entfernt. Die Ergebnisdatei nennt `id` 0. Das Schema der Startliste verlangt eine ID, der Fall setzt also eine fehlerhafte Antwort voraus.
- **Auslösen:** Zwei Paare mit `id: null` laden, Startliste unverändert noch einmal abrufen.
- **Fundstelle:** `src/esv/esvimport.cpp:290`, `src/abgleich/personenabgleich.cpp:83`
- **Beleg:** Nach dem Import drei Meldungen, nach dem Abruf derselben Liste zwei („neu 0 entf 1“); Ergebnisdatei `id` 0 bei beiden Paaren ohne ID.
- **Art:** ausgeführt
- **Vorschlag:** Eine fehlende oder unlesbare ID leer lassen und im Bericht der Übernahme nennen.

#### R5-ES-8, P3: Lehnt die ESV eine Ausfallmeldung ab, fehlt im Dialog ihre nähere Angabe
- **Was passiert:** Der Ergebnisdialog zeigt Fehlertext und „Angabe der ESV“, der Dialog für Ausfallmeldungen nur den Fehlertext.
- **Auslösen:** Ausfallmeldung senden, die ESV lehnt mit Detailangabe ab.
- **Fundstelle:** `src/app/esvausfaelle.cpp:145`, zum Vergleich `src/app/exportdialoge.cpp:1367-1369`
- **Beleg:** `m_fehler << QStringLiteral("%1: %2").arg(name, e.fehler.text);`, `e.fehler.detail` wird dort nicht benutzt.
- **Art:** gelesen
- **Vorschlag:** Beide Dialoge denselben Text aus einer gemeinsamen Funktion nehmen lassen.

### Urteil
Die Plätze würde ich übernehmen, die Dateien aber nicht ungeprüft: Disqualifikation und Startgruppe brauchen einen Blick, und nach einem abgerissenen Senden muss jemand im Portal nachsehen.

### Gut
- Plätze gleich der Druckliste bei geteilten Plätzen, Ausfall in Vor- und Endrunde (Verletzung, nicht angetreten), Stichrunde um Platz 1, Nachmeldung, mittanzendem Sieger, Aufsteiger, Doppelstart, kombiniertem Turnier, Kreuzsummen, ausgefallenem Wertungsrichter und Zwischenstand.
- Alle erzeugten Dateien bestehen einen eigenen, vom Programm unabhängigen Schemaprüfer; Formation mit FA/FB, absolute Wertung und Beschlussaufstieg sind durch die vorhandenen Tests gedeckt, alle bestanden.
- Kein Fall sendet doppelt: je Klick genau ein POST, auch bei Abriss; Ablehnungen (401, 403, 404, 429, 500, 503, 600, 602 bis 604, 610, Fehler im Rumpf, leere und fremde Antwort) gelten nie als Annahme.
- Erneutes Laden hält Startnummer, Check-in, Sonderstart und eigene Abmeldung und nennt jede entfernte Meldung vorab; überlange Namen und fremde Schriften bleiben unversehrt.
- Zugangsdaten standen nach den Sendeversuchen weder in der Fehlerausgabe noch in den Ordnern des Programms.

### Nicht geprüft
- Fassung 1.6.2 und Prüfsumme: Das Programm schreibt nur noch Fassung 2.0.
- Echte ESV: verboten. Offen bleibt deshalb, wie sie Platz und `vd` bei Disqualifikation, die Einzel-Stichrunde und Code 603 (als Ablehnung behandelt, obwohl der Text auch eine Annahme für die nächste Woche bedeuten kann) wertet.
- Hoffnungsrunde: kommt bei Turnieren, die an die ESV gehen, nicht vor.
- Gesetzte Paare: nur Laden und erneutes Laden, nicht als eigenes Turnier nachgerechnet; Formation, absolute Wertung und Beschlussaufstieg nicht selbst nachgerechnet, nur die Tests ausgeführt.
- Zeitüberschreitung mit der echten Frist: nicht abgewartet, stattdessen Abriss nach vollständiger Ankunft. Aufzeichnung der ESV-Antworten und Fehlerberichte nur gelesen bzw. über die vorhandenen Tests.

### Nebenbei gesehen
- Die Datei prüft nicht, ob ein als fehlend geführtes Paar Wertungen hat (es ginge ohne Ergebnis und ohne Befund hinaus); die Oberfläche verhindert diesen Zustand nach Rundenbeginn.

#### R5-GV-1, P2: Fällt der Hauptrechner ganz aus, kann kein Arbeitsplatz übernehmen
- **Was passiert:** Jeder Arbeitsplatz hält die vollständige Kopie, trotzdem gibt es in der Oberfläche kein „Hauptrechner werden …“. Es bleibt nur: Sicherung (USB-Stick) auf einem Ersatzrechner öffnen, bereitstellen, an jedem Arbeitsplatz von Hand trennen und neu verbinden. Was nach der letzten Sicherung eingecheckt wurde, muss an jedem betroffenen Platz aus „Nicht übertragene Eingaben“ nachgetragen werden. Still verloren geht dabei nichts, aber bei drei Sälen und zwanzig Rechnern ist das viel Handarbeit unter Zeitdruck.
- **Auslösen:** Turniertag mit zwei Arbeitsplätzen, Datei sichern, danach fünf Paare einchecken. Hauptrechner hart beenden, Platz 1 wertet ohne Netz weiter. Ersatzrechner öffnet die Sicherung und stellt bereit, beide Plätze von Hand neu verbinden.
- **Fundstelle:** `src/app/netzdialoge.h:9` (in der Aufzählung genannt, als Menüpunkt nirgends vorhanden), `docs/hilfe-turniertag.md:308`
- **Beleg:** Die Wertung von Platz 1 kam am Ersatzrechner an, die fünf Check-ins nicht (`[false, false, false, false, false]`). Platz 2 meldete: „Am Hauptrechner fehlen 5 Check-in(s), die an diesem Rechner gemacht und schon bestätigt waren.“ Hatte der Ersatzrechner das Turnier schon weitergeführt, lag die Wertung von Platz 1 unter „Nicht übertragene Eingaben“. Der Grund des `@offen`-Szenarios in `3-rechnerausfall.feature` stimmt also noch.
- **Art:** ausgeführt
- **Vorschlag:** „Netzwerk → Hauptrechner werden …“ bauen und das `@offen`-Szenario freischalten.

#### R5-GV-2, P2: Digital gewertet wird nur am Hauptrechner, bei drei Sälen laufen alle Digi-Turniere über einen Rechner
- **Was passiert:** An einem Arbeitsplatz ist der Knopf „Digis“ gesperrt, dort geht nur Papier. Wer in drei Sälen gleichzeitig digital werten will, muss alle drei Turniere am Hauptrechner führen. Die Protokollteams in den anderen Sälen können ihr Turnier dann nicht selbst führen, und fällt dieser eine Rechner aus, steht die digitale Wertung in allen Sälen. Das Drehbuch nennt die Grenze bei S12, aber nicht diese Folge.
- **Auslösen:** Ein Turnier am Arbeitsplatz öffnen und den Knopf „Digis“ ansehen.
- **Fundstelle:** `src/app/turnierfenster.cpp:652`
- **Beleg:** `m_digiKnopf->setEnabled(!amArbeitsplatz());` und der Hinweis „Digital gewertet wird am Hauptrechner. An diesem Rechner werden die Wertungen von Papier eingegeben.“
- **Art:** gelesen
- **Vorschlag:** Digis am Arbeitsplatz des jeweiligen Saals zulassen; bis dahin die Grenze in der Hilfe beim Planen der Säle nennen. Szenario: Angenommen der Turniertag im Netz mit drei Arbeitsplätzen. Wenn jedes Protokollteam sein Turnier an seinem Rechner auf Digis freigibt. Dann werten die Wertungsrichter jedes Saals am Rechner ihres Saals.

#### R5-GV-3, P3: Nach dem ersten Kreuz lässt sich am Check-in kein Paar mehr nachmelden, und das Fenster nennt weder den Grund noch den Weg der Turnierleitung
- **Was passiert:** Ist in der Vorrunde ein einziges Kreuz erfasst, fehlt das Turnier in der Auswahl „Nachmelden zu“. Sind andere Turniere wählbar, wie an jedem großen Tag, steht dazu kein Wort da; ist es das einzige, heißt es nur, es gebe kein Turnier zum Nachmelden. Die Begründung im Kern („schon gewertet … kann nur noch die Turnierleitung entscheiden“) erscheint dort nicht und nennt auch keinen Schritt. Die Turnierleitung hat in der Rundenermittlung der ersten Runde „Sonderfall …“, „Paar nachmelden …“ (gelesen, nicht ausgeführt); darauf verweist niemand.
- **Auslösen:** Erste Runde auslosen, „Weiter“ zur Wertung, ein Kreuz setzen, im Check-in ein in der Veranstaltung geführtes, hier nicht gemeldetes Paar öffnen.
- **Fundstelle:** `src/app/checkin.cpp:588`, `src/kern/checkin.cpp:467`, `src/app/ablaufseite.cpp:2901`
- **Beleg:** Vor dem Kreuz kein Hinweis, nach einem Kreuz bei zwei Turnieren der Veranstaltung ebenfalls keiner, bei einem Turnier: „In diesem Bereich gibt es kein Turnier, zu dem das Paar noch nachgemeldet werden kann.“ Der Aufruf im Kern antwortet zugleich: „Das Turnier ist schon gewertet. Eine Nachmeldung kann nur noch die Turnierleitung entscheiden.“ Dass das Turnier in der Auswahl fehlt, folgt aus `nachmeldbareTurniere` (`src/kern/checkin.cpp:481`).
- **Art:** ausgeführt
- **Vorschlag:** Grund und Weg im Fenster nennen: schon gewertet, bitte zur Turnierleitung, dort „Sonderfall …“, „Paar nachmelden …“. Szenario: Angenommen eine Vorrunde, in der ein Zettel angefangen ist. Wenn am Check-in ein nicht gemeldetes Paar geöffnet wird. Dann nennt das Fenster das gewertete Turnier, den Grund und den Schritt der Turnierleitung.

#### R5-GV-4, P3: Ein eingechecktes Paar, das nicht mittanzen durfte, steht nach der vorgeschlagenen Lösung als „fehlt“ da, ohne Spur im Turnierbericht
- **Was passiert:** Ein Saalrechner lost ohne Netz aus und wertet, währenddessen wird ein dort als fehlend geführtes Paar an einem anderen Platz eingecheckt und bestätigt. Nach dem Verbinden warnt der Ablauf richtig, rät aber: „Bleibt es dabei, das Paar im Check-in auf „fehlt“ stellen“. Damit gilt ein anwesendes Paar als nicht angetreten, und der Turnierbericht erwähnt weder das Paar noch die Entscheidung.
- **Auslösen:** Platz 1 führt das Turnier, Kabel ziehen, ein Paar auf „fehlt unentschuldigt“, Runde auslosen und werten. Platz 2 checkt das Paar ein. Kabel stecken, der Anweisung folgen, Turnierbericht ansehen.
- **Fundstelle:** `src/kern/nachtrag.cpp:287` (Warnung)
- **Beleg:** Check-in `gebucht: true`; Warnung „Nr. 1048 … ist anwesend, tanzt aber nicht mit. Ohne das Paar gewertet: Vorrunde.“; nach der Umstellung (im Prüfstand über den Ablauf gesetzt; der Check-in lässt sie laut `src/kern/stammdaten.cpp:1012` ebenfalls zu) in allen Abschnitten des Turnierberichts kein Eintrag mit 1048.
- **Art:** ausgeführt
- **Vorschlag:** Statt der Umstellung eine Entscheidung mit Namen anbieten und sie im Turnierbericht vermerken. Szenario: Angenommen ein Saalrechner hat ohne Netz die Vorrunde ohne Paar 1048 gewertet und ein anderer Platz hat das Paar inzwischen eingecheckt. Wenn die Turnierleitung entscheidet, dass es dabei bleibt. Dann nennt der Turnierbericht das Paar, dass es anwesend war, und wer entschieden hat.

#### R5-GV-5, P3: Das Digi sagt auf Deutsch nicht, was zu tun ist, wenn der Zettel schon von Papier eingegeben wurde
- **Was passiert:** Ein Digi war weg, das Büro hat den Papierzettel eingetippt, dann ist das Digi wieder da und sendet. Der Bogen wird zu Recht abgelehnt und das Papier bleibt stehen. Der Wertungsrichter liest aber nur „Für diesen Zettel liegen bereits manuelle Eingaben vor.“ Die englische Fassung sagt zusätzlich, an wen er sich wenden soll.
- **Auslösen:** Wertungsrichter B wertet einen Tanz am Digi, am Turnierrechner seine Spalte von Hand ausfüllen, dann am Digi absenden.
- **Fundstelle:** `src/app/digiabgabe.cpp:105`, `src/server/web/digi/digi.js:347`
- **Beleg:** Antwort 409 mit genau diesem Text; englisch: „… Please contact the scrutineer.“ Der Text auf dem Gerät ist aus `digi.js:373` geschlossen, eine Browserseite lief nicht.
- **Art:** ausgeführt
- **Vorschlag:** Den deutschen Text ergänzen: „Es gilt der Papierzettel. Bitte im Turnierbüro Bescheid geben.“ Szenario: Angenommen eine Vorrunde auf Digis, der Zettel von B ist am Turnierrechner von Hand erfasst. Wenn B seinen Bogen doch noch absendet. Dann bleibt die Eingabe von Hand stehen, und das Digi sagt B auf Deutsch, was gilt und an wen er sich wendet.

### Urteil
Ja, mit Einschränkungen: Im simulierten Netz ging bei keiner Störung eine bestätigte Buchung still verloren (was am Hauptrechner fehlte, meldete der Platz und hielt es zum Nachtragen bereit), für drei Säle mit Digis und für den Totalausfall des Hauptrechners fehlt aber noch ein einfacher Weg.

### Gut
- Großturnier-Szenarien mit echtem behave: 45 bestanden, 0 fehlgeschlagen, 3 übersprungen (2 `@offen`, 1 `@vor_ort`).
- Zeiten: Check-in Mitte 0,05 s, 95 % unter 0,07 s; bei 0,4 bis 1,2 s Latenz langsamste Bestätigung 2,2 bis 2,4 s; Ampel rot nach 5,8 s; Neustart bis offen 0,6 bis 0,7 s; 194 Paare bis zur Endrunde 3,9 s.
- Zusammentreffen gespielt: Netz hängt im Ansturm (S1+S4); Neustart und Ersatzgerät (S5+S9); Paar dazu und Wertungsrichter weg bei offenen Digis (S8+S11); Strom in allen Sälen weg (nur eine Wertung unmittelbar davor fehlte, nach 1 s war sie gesichert); Platte nicht beschreibbar und danach Ausfall; Ausfall eines Paars während der Digi-Wertung.
- Zwei Läufe zu je 75 s mit zufälligen Störungen, drei Teams und einem Ausfall des Hauptrechners: 234 bestätigte Check-ins, keiner verloren, am Ende alle Rechner und die Datei gleich.
- Fast jede Meldung nennt, was gilt und was zu tun ist. Ohne Netz heißt es „Es wurde nichts gespeichert“.

### Nicht geprüft
- Ein Teil der Störungen lief über einen eigenen Ersatz für behave, bevor behave da war; die Originalszenarien liefen danach mit dem echten behave noch einmal.
- Das Nachtragen aus „Nicht übertragene Eingaben …“: nur gesehen, dass die Einträge dort liegen, nicht übernommen.
- Simuliert waren: das Netz (Weiterleitung auf einem Rechner), alle Rechner (Prozesse auf einem Mac), die Drucker (PDF-Datei), die Digis (nur das Netzprotokoll). Echte Drucker, WLAN, Tablets und alte Laptops: nicht geprüft.
- Die Ankündigung im Netz und zwei gleichzeitige Hauptrechner: Der Prüfstand verbindet nur über die Adresse.
- Zertifizierungsszenarien (DTV, DTV 2014, WDSF, dazu `wertungsrichterzahl`): 249 bestanden, 1 fehlgeschlagen (siehe unten), 25 mit Abbruch aus der Umgebung: 24 brauchen Playwright für die Wertungsseite im Browser, eines (`1-sicherheit.feature:62`) bricht auf dem Mac beim Sperren der Datei mit `BlockingIOError` ab, laut README ist es nur unter Linux geprüft. Die übrigen Szenarien aus `ablauf/` liefen grün, von `esv15/` lief nur `5-nachmeldung` (4 bestanden).
- Mehr als drei Arbeitsplätze zugleich: Rechner geschont.
- Krankmeldung eines Wertungsrichters im Check-in, während ein Arbeitsplatz dessen Turnier führt: Dafür hat der Prüfstand keinen Befehl.
- Eine harte Abschaltung ist ein beendeter Prozess, kein Stromausfall. Was das Betriebssystem noch nicht auf die Platte geschrieben hatte, ist damit nicht geprüft.

### Nebenbei gesehen
- `@offen` in `6-paar-in-der-tuer.feature` stimmt nur noch zum Teil. Nach der Auslosung nennt der Turnierbericht, wer zugelassen hat („Aufnahme von Nr. 1118 in die Vorrunde zugelassen von Turnierleiter C.“). Vor dem Start steht dort nur, dass die Nachmeldung ohne Freigabe der ESV bestätigt wurde, nicht von wem.
- Menge: Der Samstag mit 26 Turnieren und 71 Runden brauchte am Prüfstand rund 290-mal „Weiter“, 45-mal Losen, 26-mal „Alle anwesend“, ohne Drucken und Werten. Einige „Weiter“ am Turnierende waren wirkungslose Versuche meines Skripts. Das World Open ergibt in der Vorrunde 100 Wertungsrichterzettel, einer je Blatt. Ein kranker Wertungsrichter betraf 9 Turniere; im Personalplan gibt es dafür „Für den ganzen Tag ersetzen …“ (gelesen).
- Das Zertifizierungsszenario „WDSF-Turnier, Wertungsrichter tanzt selbst“ (`wertungsrichterzahl.feature:121`) schlägt hier bei jedem Lauf fehl. Die Testdaten geben Paar und Wertungsrichter gleiche Namen, aber verschiedene WDSF-Nummern; mit gleicher oder fehlender Nummer kommt der Hinweis auf C.4.5. Das hängt also an den Testdaten, nicht an Mac oder Last.
- Der Prüfstandbefehl `nachmelden` lässt die Einordnung ins Netz aus. Führt ein Arbeitsplatz das Turnier, geht die Meldung dort verloren, im echten Check-in-Fenster ist die Einordnung gesetzt (gelesen).

## MT: Informationen für Moderation und Turnierleitung

Grundlage: Demo-Turniertag (`--demo-turniertag 14:00`), daraus eigene Fälle in `w/MT/szen*.cpp`. Tablet-Seite im unsichtbaren Browser, 820×1180 und 1180×820, Ausdrucke als PDF.

#### R5-MT-1, P2: Rückt bei der WDSF ein Paar nach, nennen „Qualifizierte Paare“ auf Papier und Tablet das zurückgezogene weiter und zählen eines zu viel
- **Was passiert:** Die Liste zur Bekanntgabe führt das Paar, das nicht mehr antritt, ohne Vermerk und den Nachrücker ebenfalls ohne Vermerk. Die genannte Zahl der Endrundenpaare stimmt nicht. Die Vorstellungsliste derselben Runde hat sie richtig.
- **Auslösen:** WDSF World Open des Demo-Turniertags, Endrunde ohne Wertungen: Nr. 108 zieht vor der Endrunde zurück, Nr. 120 rückt nach. „Qualifizierte Paare“ des Halbfinales drucken, am Tablet „Zwischenstand“ öffnen.
- **Fundstelle:** `src/druck/listen.cpp:2108`, `src/server/leitungsdaten.cpp:531`, `src/kern/rundenablauf.cpp:1049`
- **Beleg:** Papier: 107, 108, 110, 113, 115, 116, 120, „7 von 10 Paaren erreichen die Endrunde.“ Tablet: dieselben sieben, `warnung` leer. Vorstellungsliste und Reiter „Vorstellung“: 107, 110, 113, 115, 116, 120, „6 Paare“. Den Rückzug habe ich mit der Kernfunktion `zieheVorRundeZurueck` eingetragen, nicht über den Dialog. Beim DTV rückt niemand nach (F5). Dort steht das zurückgezogene Paar ebenfalls ohne Vermerk in der Liste (6 genannt, 5 in der Vorstellung).
- **Art:** ausgeführt
- **Vorschlag:** Zurückgezogene in beiden Listen kennzeichnen und nicht mitzählen, Nachrücker als solche benennen.

#### R5-MT-2, P2: Der Reiter „Wertung“ zeigt die Endplätze ohne den Hinweis „nicht verlesen“, den der Reiter „Ergebnis“ im selben Moment trägt
- **Was passiert:** Ist der letzte Endrundenzettel erfasst, das Ergebnis aber noch nicht bestätigt, zeigt „Wertung“ Summe und Platz mit „Stand: ausgewertet“. Nichts sagt, dass die Plätze noch nicht gelten. Gerade diesen Reiter habe ich bei der offenen Wertung offen.
- **Auslösen:** Endrunde vollständig erfassen, im Schritt „Wertungen erfassen“ bleiben, am Tablet „Wertung“ und dann „Ergebnis“ öffnen.
- **Fundstelle:** `src/server/web/app.js:1036`, `src/server/leitungsdaten.cpp:720`
- **Beleg:** „Wertung“: „Stand: ausgewertet | Endrunde“, Plätze 1 bis 6, kein Hinweis. „Ergebnis“: „Ergebnis steht noch nicht fest – nicht verlesen und nicht veröffentlichen.“
- **Art:** ausgeführt
- **Vorschlag:** In Endrunden dieselbe Zeile wie im Reiter „Ergebnis“ über die Tabelle setzen, solange das Ergebnis nicht feststeht.

#### R5-MT-3, P2: Bei gemeinsam getanzten Turnieren sagt keine Liste zur Ansage, welches Paar in welchem Turnier startet
- **Was passiert:** Starter, Vorstellung und Zwischenstand am Tablet sowie Vorstellungsliste und Qualifizierte auf Papier mischen beide Felder. Das Papier trägt nur den Titel des führenden Turniers und nennt das andere gar nicht. Ich stelle damit leicht Paare der A-Klasse als B-Klasse vor. Auch die Kachel des führenden Turniers zählt beide Felder zusammen.
- **Auslösen:** Demo-Turniertag, „Hauptgruppe B Standard“ (gemeinsam mit „Hauptgruppe A Standard“), Zwischenrunde: „Vorstellung“ am Tablet, Vorstellungsliste drucken.
- **Fundstelle:** `src/server/leitungsdaten.cpp:326`, `src/server/leitungsdaten.cpp:128`, `src/druck/moderationslisten.cpp:235` (`vorstellungDerPaare`)
- **Beleg:** Vorstellungsliste „Hauptgruppe B Standard · 1. Zwischenrunde“, 12 Paare, Spalten Nr., Paar, Verein, LTV. Nr. 63, 68, 69 und 70 starten laut Teilergebnis in der Hauptgruppe A. Kacheln: Hauptgruppe B „19 Starter“ einschließlich der 9 aus der Hauptgruppe A, Junioren II B „14“ einschließlich der 7 aus der Jugend B. Für das Partnerturnier selbst kommt keine Vorstellungsliste: „Die Runde ist erst geplant und noch nicht angelegt.“
- **Art:** ausgeführt
- **Vorschlag:** Bei Kombinationen eine Spalte oder Zeile mit dem eigenen Turnier des Paares ausgeben und beide Turniere im Kopf nennen.

#### R5-MT-4, P2: Siegerehrungs- und Vorstellungsliste schneiden lange Namen ab
- **Was passiert:** Nach drei Zeilen endet die Zelle mit „…“. Betroffen ist immer das Ende, also der Nachname der Partnerin. Beim Sieger ist es wegen der Fettschrift am schlimmsten. Platz auf dem Blatt ist reichlich frei. `docs/drucklisten.md` beschreibt die Grenze von drei Zeilen für alle Listen. Für eine Liste „zum Ablesen am Mikrofon“ passt sie nicht, weil ich den Namen vorlesen muss.
- **Auslösen:** Paar „Maximilian-Alexander von Hohenstein-Muster / Anastasia-Ekaterina Kowalczewska-Probst“, Verein „Tanzsportclub Schwarz-Gold im ASC Beispielstadt von 1846 e.V.“, LTV „NTV“; Siegerehrungsliste drucken.
- **Fundstelle:** `src/druck/zeichnen.cpp:301` (`zellZeilen`), `src/druck/moderationslisten.cpp:194` und `:242` (Abschnitte ohne `vollstaendig`)
- **Beleg:** Platz 1: „Anastasia-Ekaterina Kowalczew…“ und „Beispielstadt von 1846 …“. Das Tablet zeigt dieselben Namen vollständig.
- **Art:** ausgeführt
- **Vorschlag:** Für beide Listen `vollstaendig` setzen, das Zeichnen kann es schon.

#### R5-MT-5, P2: Bei Solotänzen zeigt das Tablet nur Startnummern, die Namen stehen in anderer Reihenfolge in einem anderen Reiter
- **Was passiert:** Im Finale sage ich jedes Paar einzeln an. „Auslosung“ nennt die Startfolge nur als Nummern, „Vorstellung“ die Namen nur nach Startnummer. Ohne Ausdruck muss ich vor jedem Solo umschalten und suchen.
- **Auslösen:** Demo-Turniertag, „Adult Latein WDSF World Open“, Endrunde, „Auslosung“.
- **Fundstelle:** `src/server/leitungsdaten.cpp:362`, `src/server/web/app.js:980`
- **Beleg:** Tablet: „Samba (solo) | 1. | 108 | 2. | 116 | 3. | 115 …“. Papier „Startfolge der Solotänze“: Pos., Nr., Paar und Land.
- **Art:** ausgeführt
- **Vorschlag:** Bei Solotänzen Name und Verein oder Land neben die Nummer schreiben, wie auf dem Papier.

#### R5-MT-6, P2: Der Siegerehrung am Tablet fehlen die Vermerke der gedruckten Siegerehrungsliste
- **Was passiert:** Das Papier nennt den Sonderstart („mittanzender Sieger“, „Aufsteiger“) und laut Quelltext den „Aufstieg durch Beschluss“. Das Tablet zeigt zur selben Siegerehrung nur Platz, Nummer, Name und Verein und weist nicht darauf hin, dass etwas fehlt. Den Aufstieg durch Beschluss kann ich dann nicht ansagen.
- **Auslösen:** Zwei Meldungen mit Sonderstart, Turnier abschließen, Siegerehrungsliste drucken und „Ergebnis“ am Tablet öffnen.
- **Fundstelle:** `src/server/leitungsdaten.cpp:775`, Gegenstück `src/druck/moderationslisten.cpp:120` (`vermerk`)
- **Beleg:** Papier, Nr. 5: Spalte „Vermerk“ mit „mittanzender Sieger“, Nr. 1: „Aufsteiger“. Tablet: „2. | 5 | … | Casino Blau-Weiß Lindenau · LTV West“, sonst nichts. „Aufstieg durch Beschluss“ nur im Quelltext gelesen.
- **Art:** ausgeführt
- **Vorschlag:** Denselben Vermerk in `siegerehrungsfolge` mitgeben und unter dem Namen anzeigen.

#### R5-MT-7, P2: Ohne Verbindung öffnet das Tablet keinen anderen Reiter, und das Tippen bleibt ohne Antwort
- **Was passiert:** Nur die zuletzt geöffnete Ansicht bleibt. Tippe ich auf „Vorstellung“, bleibt „Ergebnis“ markiert und sichtbar. Hängt das Netz, kommt erst nach bis zu 8 Sekunden eine Meldung, und sie sagt nicht, dass der gewählte Reiter fehlt. Nach einem Neuladen ohne Server ist auch der alte Stand weg.
- **Auslösen:** „Ergebnis“ öffnen, Turnierrechner anhalten, „Vorstellung“ tippen; danach Server beenden und Seite neu laden.
- **Fundstelle:** `src/server/web/app.js:1135`, `src/server/web/app.js:1172`
- **Beleg:** 0,3 s und 9 s nach dem Tippen aktiv: „Ergebnis“, Adresse aber schon `r=vorstellung`. Dann „Keine Verbindung. Angezeigt ist der Stand von 11:25 Uhr.“ Nach dem Neuladen ist von der Seite nichts mehr da (im Prüfbrowser leer).
- **Art:** ausgeführt
- **Vorschlag:** Die Reiter des offenen Turniers im Gerät vorhalten und offline mit ihrer Uhrzeit zeigen, mindestens sofort melden, dass der Reiter gerade nicht geladen werden kann.

#### R5-MT-8, P3: Musikthema und Trainer einer Formation fehlen auf Vorstellungsliste und Tablet
- **Was passiert:** Beides ist am Team erfasst und steht in der Videoausgabe. Wer ansagt, sieht es nirgends.
- **Auslösen:** Formationsturnier mit gefülltem Musikthema und Trainer, erste Runde anlegen, Vorstellungsliste drucken, „Vorstellung“ öffnen.
- **Fundstelle:** `src/druck/moderationslisten.cpp:235`, `src/server/leitungsdaten.cpp:326`; vorhanden in `src/kern/modell.h` (`Starter::trainer`, `Starter::musikthema`)
- **Beleg:** Beide Ausgaben zeigen nur Nummer, Teamname und Verein. In `src/druck` und `src/server` kommen die Felder nicht vor.
- **Art:** ausgeführt
- **Vorschlag:** Thema und Trainer als zweite Zeile unter den Teamnamen setzen.

#### R5-MT-9, P3: Zeitplan und Besetzung am Tablet beginnen immer ganz oben, der laufende Punkt liegt weit unten
- **Was passiert:** Am Nachmittag scrolle ich erst an allen beendeten Blöcken vorbei. Die Besetzung zeigt auch aus einem Turnier heraus alle Turniere untereinander.
- **Auslösen:** Demo-Turniertag 14:00, Tablet hochkant, „Zeitplan“, dann aus einem Turnier „Besetzung“.
- **Fundstelle:** `src/server/web/app.js:785`, `src/server/web/app.js:849`
- **Beleg:** Sichtbar sind 1180 Pixel. Der laufende Block auf Fläche A beginnt bei 1725, der auf Fläche B bei 4061. Die Besetzung ist 8205 Pixel hoch.
- **Art:** ausgeführt
- **Vorschlag:** Zum laufenden Block springen oder Beendetes einklappen, „Besetzung“ beim gerade offenen Turnier öffnen.

#### R5-MT-10, P3: Bei gemeinsam getanzten Turnieren erklärt das Tablet die Plätze laut Gesamtergebnis nicht und zeigt eine leere Siegerehrung
- **Was passiert:** In einem Turnier mit sieben Paaren folgt auf Platz 2 gleich „7.–8.“. Das stimmt, wenn die Plätze laut Gesamtergebnis gelten, sieht aber wie ein Fehler aus. Papier und Webseite sagen es dazu. Ist kein Paar des Turniers in der Endrunde, steht „Siegerehrung (letzter Platz zuerst)“ über einer leeren Tabelle.
- **Auslösen:** Demo-Turniertag, „Junioren II B Latein“, „Ergebnis“, Abschnitt „Jugend B Latein“; leere Tabelle: Endrunde nur mit Paaren der Hauptgruppe B, abschließen.
- **Fundstelle:** `src/server/leitungsdaten.cpp:830`, Gegenstück `src/druck/listen.cpp:2816`
- **Beleg:** „Jugend B Latein: 2., 1., Weitere Plätze 7.–8., 7.–8., 10., 11.–12., 11.–12.“ ohne Hinweis.
- **Art:** ausgeführt
- **Vorschlag:** „Plätze laut Gesamtergebnis“ mit anzeigen und statt der leeren Tabelle „Kein Paar in der Endrunde“ schreiben.

#### R5-MT-11, P2: Reißt die Verbindung in den ersten Sekunden nach dem Verbinden lautlos ab, zeigt das Tablet den alten Stand dauerhaft ohne Hinweis
- **Was passiert:** Die Überwachung beginnt erst mit dem ersten „puls“ des Rechners, der alle 5 s kommt. Fällt das WLAN vorher aus, meldet das Tablet nichts und hält den alten Stand für aktuell. Laut Quelltext gilt das auch nach jedem Neuverbinden, also gerade bei wackligem WLAN. Erst ein Tippen, das neu lädt, bringt die Meldung.
- **Auslösen:** Tablet-Seite öffnen, den eigenen Testserver nach rund 1 s anhalten (`SIGSTOP`), warten.
- **Fundstelle:** `src/server/web/app.js:238`
- **Beleg:** Stopp 1,2 s nach dem Laden: zweimal nach 45 s kein Hinweis. Stopp nach 2,4 s und nach 8,9 s: Hinweis nach 11 bis 14 s. Quelltext: `if (!zuletzt || …) return;`, `zuletzt` wird nur beim „puls“ gesetzt (Zeile 253).
- **Art:** ausgeführt
- **Vorschlag:** `zuletzt` schon beim Anlegen und Öffnen der Verbindung setzen.

### Urteil
Einen gewöhnlichen Turniertag kann ich mit Ausdruck und Tablet führen und ansagen, aber beim Nachrücken, bei gemeinsam getanzten Turnieren, langen Namen und Solotänzen muss ich nachfragen oder sage etwas Falsches.

### Gut
- Siegerehrung auf Papier und Tablet vom letzten zum ersten Platz, mit demselben Ergebnis.
- Solange der Schnitt offen ist, zeigt das Tablet nur Kreuze und sagt das dazu.
- Das Tablet nennt die Wertungsrichter, deren Zettel fehlen, und die Verspätung je Fläche.
- Steht die Verbindung schon einige Sekunden, wird ein Abriss nach 11 bis 14 s gemeldet, mit Uhrzeit des Stands (Lücke: R5-MT-11).
- Englische Ansicht des WDSF-Turniers in den geöffneten Reitern ohne deutsche Reste.

### Nicht geprüft
- Bedienung im Turnierfenster: Die Zustände habe ich mit den Kernfunktionen hergestellt, nicht durch Klicken.
- Stichrunde, Disqualifikation nach der Endrunde, getauschter Wertungsrichter, Duell-Finale: nur im Quelltext gelesen. Mein Fall zur Disqualifikation war ungültig aufgebaut.
- Echtes Tablet, schlechtes Licht, Bildschirmsperre, echter Drucker: hier nicht möglich.
- TAF-Battle: zurückgestellt.

### Nebenbei gesehen
- Auf Listen von WDSF-Turnieren steht das Land doppelt: Spalte „Verein“ mit „Germany“, daneben „Nation“ mit „GER“.

### Informationstabelle
| Moment | Gebrauchte Angabe | Papier | Tablet | Rechtzeitig |
|---|---|---|---|---|
| Eröffnung | Veranstalter, Ausrichter, Programm | ja | ja | ja |
| Wertungsgericht, Offizielle | Name, Verein oder Nation, Aufgabe | ja | ja, lange Liste (R5-MT-9) | ja |
| Aufruf der Runde | Gruppen, Startnummern, Tänze | ja | ja, mit Zeit der Auslosung | ja |
| Vorstellung | Name, Verein, LTV oder Nation | ja, lange Namen gekürzt (R5-MT-4) | ja | ja |
| Vorstellung bei Kombination | Turnier des Paares | nein (R5-MT-3) | nein (R5-MT-3) | nein |
| Pause | geplanter und erwarteter Beginn, Verspätung | nur geplant | ja | ja |
| Qualifizierte | Nummer, Name, Zahl der Paare | ja, nach Nachrücken falsch (R5-MT-1) | ebenso | ja |
| Endrunde, Solotänze | Startfolge mit Namen | ja | nur Nummern (R5-MT-5) | ja |
| Offene Wertung | Plätze je Wertungsrichter | ja | ja, Endplatz ohne Warnung (R5-MT-2) | teils zu früh |
| Siegerehrung | letzter zuerst, geteilte Plätze | ja | ja | ja |
| Aufstieg | Vermerk | ja | nein (R5-MT-6) | nur Papier |
| Formation | Team, Thema, Trainer | nur Team (R5-MT-8) | nur Team (R5-MT-8) | nein |
| Nächstes Turnier | Beginn, Fläche | ja | ja | ja |
| Fehlende Zettel | Kennung der Wertungsrichter | nein | ja | ja |

## Prüfer NP: Netzwerk-Pechvogel

Gebaut ist Stufe 2b: Turniere, Check-in und Stammdaten am Arbeitsplatz. Digis am Arbeitsplatz und „Hauptrechner werden …“ fehlen bewusst und sind hier kein Befund. Alle Störfälle liefen simuliert in einem Prozess, mit TLS über 127.0.0.1 und einer eigenen Zwischenleitung, die je Richtung verstummt oder abreißt. Die Prüfprogramme (`zufall.cpp`, `faelle.cpp`, `faelle2.cpp`) liegen in `w/NP`.

#### R5-NP-1, P1: Nach einer längeren Unterbrechung überschreibt ein Arbeitsplatz still, was der Hauptrechner an Flächen oder Stammdaten geändert hat
- **Was passiert:** Ein Arbeitsplatz hält „Flächen“ (oder „Stammdaten“) und verliert das Netz. Nach 30 s verfällt die Sperre, der Hauptrechner ändert dieselben Daten und gibt sie frei. Kommt der Arbeitsplatz zurück, bekommt er die Sperre ohne Vergleich wieder. Er ist grün, zeigt aber weiter seine alte Liste. Seine nächste Eingabe ersetzt die Änderung des Hauptrechners in dessen Datei. Keine Meldung, kein Eintrag in der Prüfliste. Für Turniere gibt es diese Prüfung (`gleicheGehalteneAb`), für die Kopf-Ausschnitte nicht.
- **Auslösen:** 1. Arbeitsplatz klickt in „Flächen“ und trägt Fläche „AP“ ein, sie wird bestätigt. 2. Leitung weg, bis die Sperre verfällt (30 s) oder am Hauptrechner aufgehoben wird. 3. Hauptrechner ändert auf „HR-berichtigt“ und legt „HR-neu“ an, verlässt die Seite. 4. Leitung wieder da. 5. Arbeitsplatz ändert auf seiner Seite irgendetwas.
- **Fundstelle:** `src/app/netzhauptrechner.cpp:85` (der Bereichsstand wird nur hochgezählt, solange ein anderer die Sperre hält, nach dem Verfall also nicht), `src/app/netzbetrieb.cpp:315` (`kopfsperreAntwort`: wieder erteilt ohne Vergleich), `src/app/netzbetrieb.cpp:2253` (Vergleich nur für Turniere)
- **Beleg:** `faelle2 kopf`, Fall 4, drei von drei Läufen: „wieder verbunden, Ampel 0 [grün], haelt 1, AP zeigt AP, empfangen HR-berichtigt,HR-neu“, nach der nächsten Eingabe „Datei danach: AP-weiter“, „Liste: 0 Zeichen“, keine Meldung. Ebenso mit Eingabe während der Unterbrechung, nach Aufheben von Hand, mit verlorener Bestätigung und mit dem Titel der Veranstaltung. `docs/architektur/mehrplatz.md` §6 nennt nur die verlorene Bestätigung als offen; der Fehler tritt auch ohne sie auf, und §7.1 verspricht die Ablehnung.
- **Art:** ausgeführt (Netzbetrieb-Objekte mit verkürzten Zeiten, Übernahme nachgebaut wie `Netzansicht::uebernehme`; nicht im echten Fenster geklickt)
- **Vorschlag:** Beim Wiedererteilen einer Kopf-Sperre den empfangenen Ausschnitt mit der eigenen Grundlage vergleichen und bei Abweichung wie beim Turnier die Sperre abgeben und die eigene Eingabe in die Prüfliste legen.

#### R5-NP-2, P1: Ist die Platte am Arbeitsplatz voll oder der Ordner gesperrt, gehen offline erfasste Wertungen verloren, und das Programm behauptet, sie seien gesichert
- **Was passiert:** Ohne Verbindung soll jede Eingabe unter `laufend/` liegen. Schlägt das Schreiben fehl, steht es nur im Netzprotokoll; das Turnierfenster sagt weiter „Sie können hier weiterarbeiten“. Beim ordentlichen Beenden scheitert auch die Prüfliste, und der leere Pfad wird als „liegt auf der Platte“ gelesen. Nach dem nächsten Verbinden fehlen die Wertungen ohne Hinweis. Ebenso nach einem Absturz.
- **Auslösen:** 1. Turnier am Arbeitsplatz führen, Leitung weg. 2. `laufend/` und `nicht-uebertragen/` sind nicht beschreibbar (nachgestellt über Rechte; eine volle Platte müsste denselben Fehlerweg nehmen). 3. Werten. 4. Programm beenden, neu starten, verbinden.
- **Fundstelle:** `src/app/netzbetrieb.cpp:2972` (Ergebnis von `schreibeLaufend` wird nicht ausgewertet), `src/app/netzbetrieb.cpp:3611` (Text bei leerem Pfad), `src/app/turnierfenster.cpp:324`
- **Beleg:** `faelle2 ordner`: Meldung „… Was noch nicht übertragen war, ist an diesem Rechner gesichert und wird beim nächsten Verbinden mit der Veranstaltung übertragen.“, dabei „/laufend: 0 Dateien“, „/nicht-uebertragen: 0 Dateien“; danach „Datei T1: Turnier 1“, die Wertung W1 fehlt. `faelle ordner` (Absturz): drei Wertungen weg, einzige Spur im Protokoll „FEHLER Turnier 1: Stand nicht auf diesem Rechner gesichert: Permission denied“.
- **Art:** ausgeführt
- **Vorschlag:** Den Schreibfehler sofort im Turnierfenster rot anzeigen und beim Beenden „gesichert“ und „nicht gesichert“ unterscheiden, im zweiten Fall vor dem Schließen warnen.

#### R5-NP-3, P2: Kann der Hauptrechner nicht speichern, erfährt es der Arbeitsplatz bei Check-in und Startgeld, bei Wertungen aber nicht
- **Was passiert:** Der Hauptrechner schickt „ungesichert“ mit jeder Bestätigung. Für Turniere und Kopf-Ausschnitte wird das verworfen: Der Arbeitsplatz ist grün, meldet nichts und löscht seine Kopie unter `laufend/`. Fallen danach beide Rechner aus (Stromausfall), ist die Wertung weg, ohne Eintrag in der Prüfliste. Fällt nur der Hauptrechner aus oder war das Turnier schon geschlossen, rettet die Prüfliste sie.
- **Auslösen:** 1. Hauptrechner kann nicht speichern. 2. Arbeitsplatz wertet im offenen Turnier, Auftrag bestätigt. 3. Beide Rechner fallen aus und starten neu.
- **Fundstelle:** `src/app/netzbetrieb.cpp:3084` (`apErledigt` reicht `ungesichert` nur an Zahlung und Check-in weiter), `src/app/netzbetrieb.cpp:3053` (`turnierErledigt` löscht `laufend/`)
- **Beleg:** `faelle2 voll`: „Meldungen beim Werten: 0“; „beide weg, Turnier offen: Datei T1: Turnier 1, Liste 0 Zeichen, W1 in Liste: 0“. Gegenfälle „nur HR weg“ und „Turnier war zu“: W1 in Liste: 1.
- **Art:** ausgeführt
- **Vorschlag:** Bei `ungesichert` auch für Turniere und Kopf-Ausschnitte melden und die Datei unter `laufend/` behalten, bis der Hauptrechner wieder speichert.

#### R5-NP-4, P2: Der abgelöste Hauptrechner wird zum Beenden aufgefordert, ohne Hinweis, dass seine eigenen Eingaben seit der Trennung am neuen fehlen
- **Was passiert:** Der Hauptrechner verliert das Netz und arbeitet weiter, an einem zweiten Rechner wird eine Kopie bereitgestellt. Kommt der erste zurück, sagt er „Dort geht es weiter … Hier die Bereitstellung beenden“. Verbindet er sich danach als Arbeitsplatz, verschwinden seine Eingaben vom Bildschirm, ohne Meldung und ohne Eintrag in der Prüfliste. Sie stehen nur noch in seiner eigenen Datei, was ihm niemand sagt.
- **Auslösen:** 1. Hauptrechner vom Netz trennen. 2. Zweiter Rechner stellt eine Kopie bereit. 3. Am ersten in Turnier 1 weiterarbeiten. 4. Netz wieder da, am ersten „Bereitstellung beenden“, als Arbeitsplatz verbinden.
- **Fundstelle:** `src/app/netzstatus.cpp`, `rollenkonfliktText` (Text für den abgelösten Rechner)
- **Beleg:** `faelle2 teilung`: nach dem Verbinden „T1: Turnier 1 | Liste 0“, keine Meldung, obwohl vorher „ISOLIERT“ eingetragen und gespeichert war. Der geführte Wechsel ist laut §16.4 nicht gebaut. Der Befund betrifft nur den heutigen Text und das Schweigen danach.
- **Art:** ausgeführt (Netzbetrieb-Objekte, Text aus dem Programm)
- **Vorschlag:** Im Text sagen, dass Eingaben seit der Trennung nur in der hiesigen Datei stehen, und sie beim Verbinden gegen den neuen Stand vergleichen.

#### R5-NP-5, P3: Der Hauptrechner bleibt grün, wenn er alle Arbeitsplätze verloren hat
- **Was passiert:** Reißt die Leitung zum einzigen Arbeitsplatz, bleibt die Ampel am Hauptrechner grün. Nur die Zahl der Arbeitsplätze fällt nach 6 s auf 0. Die Regel „Hauptrechner ist grün ohne Konflikt“ ist so beschrieben, die Schwellen sind dort als Entwurf gekennzeichnet.
- **Auslösen:** Arbeitsplatz verbinden, Turnier führen, Leitung verstummen lassen, beide Ampeln beobachten.
- **Fundstelle:** `src/netz/ampel.cpp`, `ampel()`: „if (e.istHauptrechner) return Ampelfarbe::Gruen;“
- **Beleg:** `faelle ampel` mit echten Zeiten: „6145 ms: AP Ampel 2 [rot] … HR Ampel 0 [grün] zaehlt 0“.
- **Art:** ausgeführt
- **Vorschlag:** Gelb zeigen und den Rechner nennen, solange ein Arbeitsplatz fehlt, der ein Turnier führt.

#### R5-NP-6, P3: Nach einem Stromausfall sagt das Programm nicht, dass es unterbrochen wurde und welcher Stand gilt
- **Was passiert:** Der Hinweis „Unerwartet beendet“ erscheint nur, wenn ein Fehlerbericht mit Nummer entstand. Bei Stromausfall gibt es laut Quelltext keinen, also kommt kein Hinweis. Auch der Absturzhinweis nennt nur „bis zum letzten Speichern“, ohne Uhrzeit, und die Dateianzeige sagt nach dem Öffnen nur „Geöffnet“. Eigene Eingaben am Hauptrechner werden 1 bis höchstens etwa 3 s nach der Eingabe gespeichert.
- **Auslösen:** Rechner hart ausschalten, Programm neu starten, Veranstaltung öffnen.
- **Fundstelle:** `src/app/diagnoseanbindung.cpp:349` (`if (!nummer.isEmpty())`), `src/diagnose/flugschreiber.h:37` („leer: keiner entstanden (Stromausfall, Rechner aus)“), `src/app/veranstaltungsdatei.cpp:153`
- **Beleg:** Zitate aus dem Quelltext wie angegeben
- **Art:** gelesen
- **Vorschlag:** Auch ohne Berichtsnummer hinweisen und den Zeitpunkt der letzten Speicherung nennen.

### Urteil
Mit Einschränkungen: Wertungen überstanden in meinen Läufen alle Netzstörungen und Abstürze, solange die Platten beschreibbar waren; Flächen und Stammdaten sollte bis zur Behebung von R5-NP-1 nur der Hauptrechner ändern.

### Gut
- 33 Zufallsläufe mit Leitungsausfall je Richtung, Abriss, Absturz beider Seiten und aufgehobener Sperre: keine Wertung fehlte oder war doppelt, kein Platz blieb hängen. Gezählt wurde in der Datei des Hauptrechners und in der Prüfliste.
- Zahlung mit verlorener Antwort: genau einmal gebucht, auch nach Neustart des Arbeitsplatzes oder des Hauptrechners.
- Ampel am Arbeitsplatz mit echten Zeiten: bei Stille gelb nach 2,5 s, rot nach 6,0 s, bei Abriss sofort rot, wieder grün nach 0,5 bis 1,4 s.
- Zwei Hauptrechner: beide zeigen es mit Namen und Anweisung. Zwei Veranstaltungen im selben Netz: vorhandener Test ohne Fehler.
- `tst_netzverbindung`, `tst_netzlogik`, `tst_sicherung`, `tst_speicher`, `tst_sicherungsdialog` ohne Fehler.

### Nicht geprüft
- Echtes Hallennetz, WLAN, zwei Geräte, Windows, Firewall: laut Auftrag nur 127.0.0.1. Echtes UDP lief nur im vorhandenen Test `echteUdpSuche` auf diesem Rechner.
- Bedienung im Fenster: keine sichtbaren Fenster erlaubt, der Netzteil des Selbsttests lief nicht. Die Übernahme im Fenster ist aus dem Quelltext nachgebaut.
- Echter Stromausfall und wirklich volle Platte: nachgestellt durch Abbruch der Objekte und gesperrte Ordner.
- 30 Rechner gleichzeitig, Abbruch mitten in einer sehr großen Übertragung, Digi-Abgaben an einen abgelösten Hauptrechner: nicht nachgestellt, um den Aufwand zu begrenzen.
- In den Zufallsläufen wurde vor jedem Absturz des Arbeitsplatzes 0,45 s gewartet. Ob eine Eingabe unmittelbar vor dem Absturz bleibt, ist damit nicht geprüft (abgelegt wird gebündelt nach 0,3 s).

### Nebenbei gesehen
- Stürzt der Arbeitsplatz ab, bevor eine Zahlung den Hauptrechner erreicht, erinnert nach dem Neustart nichts an die offene Buchung (`faelle geld`). Bestätigt war sie nicht.

#### R5-SE-1, P2: Bei 13 bis 24 Paaren verlangt eine zusätzliche 2. Zwischenrunde die Hälfte der Paare als Kreuze statt sechs
- **Was passiert:** Endet die 1. Zwischenrunde mit Gleichstand über Platz 7 hinaus und lässt die Turnierleitung eine 2. Zwischenrunde mit 14 oder mehr Paaren tanzen, setzt das Programm die Kreuzvorgabe auf die Hälfte (14 Paare: 7, 16: 8, 19: 9). Nach TSO F I 6.5.4.3 gilt der ursprüngliche Teiler 6 weiter, nach 6.5.4.1 ist die Hälfte-Regel nach der 2. Zwischenrunde aufgehoben, und für die Endrunde sind sechs Paare zu ermitteln (6.7.3). Die Wertungsrichter kreuzen also zu viele Paare an, das kann andere Finalisten ergeben. Danach nennt das Programm eine „geplante Zwischenrunde mit 7 Paaren“, die es selbst als unzulässig führt (höchstens zwei Zwischenrunden); die reguläre Endrunde mit sechs braucht eine Begründung, und einen Vorschlag gibt es nicht. Milderung: Der Fall braucht zwei große Gleichstände nacheinander, und das Feld „Kreuzvorgabe“ ist im Ablauf änderbar. Ein Hinweis erscheint aber nicht.
- **Auslösen:** OT, ein Tanz, drei Wertungsrichter, 24 Paare. Vorrunde (Vorgabe 12): 10 Paare mit 3 Kreuzen, 6 mit 1, 8 mit 0, also 16 weiter. 1. Zwischenrunde (Vorgabe 6): 2 Paare mit 3, 12 mit 1, 2 mit 0, mögliche Schnitte 2, 14, 16; Turnierleitung wählt 14.
- **Fundstelle:** `src/kern/ablauf.cpp:94` (`zielgroesseFolgerunde`, letzte Zeile: Rückfall auf `anzahl / 2`, sobald die nächste Runde im Plan keine Zwischenrunde mehr ist); Folge in `src/kern/qualifikation.cpp` (`endrundenurteil`, Zweig `m_teiler > m_endrunde`)
- **Beleg:** Soll 6. Ausgabe: „2. Zwischenrunde: 14 Paare, Kreuzvorgabe 7“, „6 Endrunde Turnierleitung: Geplant ist eine Zwischenrunde mit 7 Paaren …“, „7 Zwischenrunde unzulaessig: Höchstens 2 Zwischenrunden bei 24 Paaren“, Vorschlag 0. Kein vorhandener Test dafür gefunden.
- **Art:** ausgeführt
- **Vorschlag:** Folgt auf die neue Runde nach Höchstzahl oder Plan nur noch die Endrunde, die Endrundengröße (6) als Kreuzvorgabe setzen und den Fall oben als Test übernehmen.

#### R5-SE-2, P3: Vorrunde mit 11 Paaren und Gleichstand bis Platz 8: nach einer Disqualifikation wird eine Endrunde mit fünf als „nicht geregelt“ angeboten
- **Was passiert:** Die TSO schreibt nach einer Vorrunde mit 11 oder 12 Paaren bei Gleichstand bis Platz 8 oder weiter eine Zwischenrunde vor (F I 6.5.4.4). Sind nach einer Disqualifikation nur noch 10 Paare übrig, ist die Hälfte-Regel mit fünf erfüllt, und das Programm bietet die Endrunde mit fünf als Entscheidung der Turnierleitung an, mit der falschen Begründung, 6.5.4.4 regle das nicht. Der Vorschlag (Zwischenrunde) ist richtig.
- **Auslösen:** 11 Paare, ein Tanz, drei Wertungsrichter, Vorgabe 6. Kreuze: 5 Paare mit 3, 3 Paare mit 1, 3 Paare mit 0; eines der letzten wird disqualifiziert.
- **Fundstelle:** `src/kern/qualifikation.cpp` (`kleineEndrunde`, letzte Rückgabe: `zwischenrundeBeiVorrunde` wird nicht geprüft)
- **Beleg:** Soll: 5 unzulässig, 8 oder 10 Zwischenrunde. Ausgabe: „5 Endrunde Turnierleitung: … von TSO F I 6.5.4.4 nicht geregelt …“, daneben „8 Zwischenrunde zulaessig: … Zwischenrunde ist Pflicht …“.
- **Art:** ausgeführt
- **Vorschlag:** In `kleineEndrunde` nach einer Vorrunde mit 11 oder 12 Paaren ohne Zwischenrunde „unzulässig“ mit der Fundstelle liefern.

### Urteil
Ja, damit würde ich arbeiten: Die Skatingrechnung ist in keinem Fall von meiner Rechnung abgewichen; offen ist nur ein seltener Fall bei der Kreuzvorgabe.

### Gut
- Regeln 5 bis 11: 60.000 zufällige Endrunden (2–8 Paare, 3–11 Wertungsrichter, auch gerade Zahlen, 1–10 Tänze) gegen eine eigene Rechnung nach TSO Anhang 2, keine Abweichung, auch nicht bei der genannten Regel; rund 8.500 mit Regel 11, 427 mit Rückkehr zu Regel 10, 1.509 mit geteiltem Platz.
- Ganze DTV-Turniere mit Ausfällen und Disqualifikationen: Plätze, freie Plätze und Zahl der Geschlagenen stimmen; Aushang der Ausgeschiedenen und Gesamtergebnis widersprechen sich nie. Ebenso 2.962 auswertbare WDSF-Turniere.
- Von Hand: Dreierkreis, 5:5 über zehn Tänze, Stichrunde mit Abbruch, späterer Disqualifikation und erneutem Gleichstand, Stichrunde zur Meisterschaft.
- Sternchentabelle 4.2.4.5 und Kreuzvorgaben mit Abzug 6.5.4.7 für 17 Feldgrößen von 18 bis 192 Paaren.

### Nicht geprüft
- Oberfläche, Digis und Ausdrucke: Die Prüfung lief am Rechenkern, nicht über Bildschirm oder Papier.
- Absolute Wertung (AJS), Formation, TAF, Hoffnungsrunde, Kleines Finale: nicht mein Auftrag.
- Schnittwahl der WDSF-Turniere (Entscheidung der Chairperson) und Lifts: nur gelesen, nicht nachgerechnet; errechnete Kombination nur über die vorhandenen Tests.
- Turniere mit zwei Sternen: nur der glatte Ablauf ohne Gleichstände.

### Nebenbei gesehen
- Lücke im Regelwerk: Gleichstand bis Platz 8 oder weiter nach genau einer Zwischenrunde regelt die TSO nicht; das Programm überlässt es richtig der Turnierleitung.

## Prüfbericht TQ, Testqualität

Geprüft mit 75 eingebauten Fehlern, einzeln schaltbar, gegen die passenden Testprogramme und den vollständigen Selbsttest (rund 4.900 Zeilen Ausgabe). R5-TQ-1 bis R5-TQ-4 sind Lücken der Tests: Der Code ist dort heute richtig, ein Fehler an der Stelle bliebe aber unbemerkt.

#### R5-TQ-1, P2: Sieben wichtige Knöpfe können ohne Wirkung sein, ohne dass ein Test es merkt
- **Was passiert:** Die Tests rufen die Funktion hinter dem Knopf direkt auf oder prüfen nur den Regelkern. Fällt die Verbindung des Knopfes weg, bleibt alles grün, und der Bediener steht am Turniertag vor einem toten Knopf.
- **Auslösen:** Das `connect` der Knöpfe abschalten, dann den vollen Selbsttest und rund 130 Testprogramme laufen lassen.
- **Fundstelle:** `src/app/ablaufseite.cpp:291` (Paar nachtragen), `src/app/ablaufseite.cpp:884` (Tanz weglassen), `src/app/ablaufseite.cpp:1713` (Redance), `src/app/digiseite.cpp:631` (Bogen erneut freigeben), `src/app/sicherungsdialog.cpp:97` (Sicherung wiederherstellen), `src/app/netzfenster.cpp:346` (Sperre aufheben), `src/app/checkin.cpp:287` (alle anwesend)
- **Beleg:** Fehler 72, 73, 76, 80, 81, 82, 87: kein zugehöriger Fehlschlag. Beispiele für den Umweg: `a->nimmNachtragAuf()` in `src/app/erfassungsselbsttest.cpp:1689`, `dlg->wiederherstellen(...)` in `src/app/demo.cpp:4522`, `hr.b->sperreAufheben(1)` in `src/app/tst_netzbetrieb.cpp:657`. 13 andere Knöpfe derselben Probe (17, 18, 71, 74, 75, 77, 78, 79, 83 bis 86, 88) wurden bemerkt.
- **Art:** ausgeführt
- **Vorschlag:** In diesen Tests `click()` auf den Knopf statt des direkten Aufrufs verwenden.

#### R5-TQ-2, P2: Zwei Schutzschritte beim Übernehmen vom Arbeitsplatz sind nicht getestet
- **Was passiert:** Löscht ein Arbeitsplatz Wertungen, legt der Hauptrechner vorher eine Sicherung an, und er speichert jede übernommene Turnieränderung sofort. Fehlt einer der beiden Aufrufe, merkt es kein Test.
- **Auslösen:** Fehler 33 (`speichereSofort` weg) und 34 (`sichereVorErsetzen` weg) einbauen, Selbsttest und Testprogramme starten.
- **Fundstelle:** `src/app/netzuebernahme.cpp:73`, `src/app/netzuebernahme.cpp:84`
- **Beleg:** Selbsttest Teil `netz` mit 33 und mit 34 je `rc=0`, im vollen Lauf kein zugehöriger Fehlschlag. Geprüft ist die Hilfsfunktion `verliertWertungen` (`src/app/tst_netzabgleich.cpp:44`), nicht ihr Aufruf. Das sofortige Speichern prüft der Selbsttest für Zahlungen, nicht für Turniere.
- **Art:** ausgeführt
- **Vorschlag:** Im Netz-Selbsttest eine Runde am Arbeitsplatz zurücknehmen und danach Sicherung und Datei am Hauptrechner prüfen.

#### R5-TQ-3, P2: Wiederherstellen trotz misslungener Vorsicherung bliebe unbemerkt
- **Was passiert:** Vor dem Wiederherstellen sichert das Programm den aktuellen Stand und bricht ab, wenn das misslingt. Ohne diesen Abbruch ginge der aktuelle Stand verloren; kein Test deckt den Zweig ab.
- **Auslösen:** Fehler 24 (`if (!vor.ok)` unwirksam) einbauen, Tests starten.
- **Fundstelle:** `src/daten/sicherung.cpp:619`
- **Beleg:** Rund 130 Testprogramme und voller Selbsttest ohne zugehörigen Fehlschlag. `tests/tst_sicherung.cpp:526` prüft nur die beschädigte Quelle, nicht einen Sicherungsordner, in den sich nicht schreiben lässt. Ebenso ohne Test ist das Prüflesen nach dem Schreiben (`src/daten/sicherung.cpp:91`, Fehler 25).
- **Art:** ausgeführt
- **Vorschlag:** Testfall mit schreibgeschütztem Sicherungsordner: Rückgabe falsch, Veranstaltungsdatei unverändert.

#### R5-TQ-4, P3: Annahme eines Auftrags unter fremder Rechnerkennung ist nicht getestet
- **Was passiert:** Der Hauptrechner lehnt Aufträge ab, deren Urheber nicht der angemeldete Rechner ist. Fiele die Prüfung weg, könnte ein gekoppelter Rechner mit fremder Kennung an dessen Sperre vorbei schreiben, und kein Test fiele durch.
- **Auslösen:** Fehler 30 einbauen (`a->urheber != s.rechner` unwirksam).
- **Fundstelle:** `src/netz/verbindung.cpp:493`
- **Beleg:** `tst_netzlogik`, `tst_netzverbindung`, `tst_netzbetrieb`, Selbsttest und die übrigen Programme ohne zugehörigen Fehlschlag.
- **Art:** ausgeführt
- **Vorschlag:** Testfall in `tst_netzverbindung`, der einen Auftrag mit der Kennung eines anderen Rechners sendet und „ungültig“ erwartet.

#### R5-TQ-5, P2: Unter Windows und macOS läuft die Testreihe nicht von selbst
- **Was passiert:** Der Lauf nach jedem Push führt Tests und Selbsttest nur im Linux-Container aus. Die Windows-Fassung wird gebaut und verpackt, aber nicht getestet; ihre eigenen Zweige, etwa die Erkennung beendeter Programme bei der Dateisperre, prüft dort kein Lauf.
- **Auslösen:** `.github/workflows` lesen.
- **Fundstelle:** `.github/workflows/paket.yml:49`, `.github/workflows/build.yml:1`, `src/daten/dateisperre.cpp:37`
- **Beleg:** In `paket.yml` startet nur der Job „Tests“ auf `ubuntu-24.04` mit `pruefen.sh pruefung amd64`. `build.yml` enthält Testläufe für Windows und macOS, startet aber nur von Hand und trägt den Kopf „noch nie von GitHub Actions ausgeführt“. `docs/bauen.md`: „MSVC x64 in der CI, ohne Testreihe“.
- **Art:** gelesen
- **Vorschlag:** Wenigstens `tst_dateisperre`, `tst_speicher`, `tst_sicherung`, `tst_ordner` und einen kurzen Teil des Selbsttests im Windows-Job mitlaufen lassen.

#### R5-TQ-6, P3: Drei Testfälle fallen auf einem langsamen Rechner durch
- **Was passiert:** Feste Wartezeiten und Fristen passen nur zu einem flotten Rechner. Ein roter Lauf sagt dann nichts über das Programm.
- **Auslösen:** `taskpolicy -b` (niedrige Priorität) vor das Testprogramm setzen; fünf Testprogramme gleichzeitig, je drei Läufe.
- **Fundstelle:** `src/netz/tst_netzverbindung.cpp:505`, `src/netz/tst_netzverbindung.cpp:656`, `src/app/tst_freiesfenster.cpp:49`
- **Beleg:** `grenzeJeAdresse` 2 von 3 Läufen rot („Actual (offen()): 0“ statt 40), allein mit niedriger Priorität einmal grün; `zweiAdressenTrennenDieVerbindungNicht` 1 von 3 rot; `vornAuchWennDasHauptfensterNachzieht` 5 von 5 rot, auch ohne die anderen Programme. Ohne gebremste Priorität waren alle grün (4, 4 und 3 Läufe). Vermutete Ursache beim ersten: Die 60 Verbindungen entstehen nacheinander, der Dienst trennt unangemeldete nach 5 s (`src/netz/verbindung.cpp:23`).
- **Art:** ausgeführt
- **Vorschlag:** Auf das Ereignis statt auf die Uhr warten und die Anmeldefrist im Test einstellbar machen.

#### R5-TQ-7, P3: Eine Prüfung ist immer wahr, ein Testfall prüft nichts
- **Was passiert:** Eine Prüfung im Ablaufplan endet auf `|| true`, und der Abgleich des Zeitplans mit dem Donnerstag der Excel-Vorlage besteht nur aus einem Überspringen. ctest zeigt beide Programme als bestanden.
- **Auslösen:** `|| true` entfernen und den Test starten; den Zeitplantest lesen.
- **Fundstelle:** `tests/tst_ablaufplan.cpp:456`, `tests/tst_zeitplan.cpp:208`
- **Beleg:** `QVERIFY(vorlagen.count("%1 Paare") == 0 || true);` Ohne den Zusatz besteht der Test ebenfalls (3 bestanden), er ist also unnötig.
- **Art:** ausgeführt (Ablaufplan), gelesen (Zeitplan)
- **Vorschlag:** Zusatz streichen; den leeren Zeitplantest entfernen oder mit Zahlen füllen.

### Urteil
Für Auswertung, Platzvergabe, Startgeld, Digi-Annahme und die Meldungen an ESV und WDSF darf man sich auf grüne Tests verlassen, für Knöpfe der Oberfläche, die Schutzschritte beim Übernehmen im Netz und Windows nur eingeschränkt.

### Gut
- Alle 13 Fehler in Auswertung, Schnitt, Stichrunde und Nachrücken fielen auf, jeder in mindestens einem gezielten Test und nicht nur in Vergleichsdateien.
- Dateisperre, Digi-Abgabe und Turniersperren haben Tests, die den Fehler beim Namen nennen.
- Der Selbsttest sendet an Nachbauten von ESV und WDSF und fand die drei toten Sendeknöpfe.
- Dass der Arbeitsplatz erfährt, wenn der Hauptrechner nicht speichern konnte, prüfen zwei Tests.

### Eingebaute Fehler
75 Fehler: 61 bemerkt, 13 unbemerkt, 1 gleichwertig (32: Den Zwilling gleicher Amtszeit meldet schon `m_zwilling`, das Verhalten bleibt gleich). Unbemerkt, aber ohne bleibende Folge ist 54: Der nächste Puls holt die Lücke ohnehin nach (`src/netz/verbindung.cpp:1071`).

„Bemerkt“ zählt auch Fehlschläge im Selbsttest; er läuft in der CI, aber nur unter Linux. Genannt sind höchstens zwei Tests. Die Fehler 17, 18, 20, 39, 46 und 71 bis 88 liefen im Selbsttest gebündelt und sind über die Meldung zugeordnet.

| Nr. | Stelle | Fehler | bemerkt | Test |
|---|---|---|---|---|
| 1 | `src/kern/skating.cpp:131` | Mehrheit bei gerader WR-Zahl (wr+1)/2 statt wr/2+1 | ja | tst_skating: b8Regel10Und11TeilweiseTrennung, tst_skatingbuch: gegenrechnungFellmann |
| 2 | `src/kern/skating.cpp:193` | Regel 10: < statt <= | ja | tst_skating: b1HalbePlaetzeInRegel10, tst_skatingbuch: boegen |
| 3 | `src/kern/skating.cpp:269` | Regel 11 beginnt bei Platz 1 statt beim strittigen Platz | ja | tst_skatingbuch: boegen |
| 4 | `src/kern/auswertung.cpp:55` | Aufrücken nach Herausnehmen eines Paares fehlt | ja | tst_auswertung: direkteEndrundeOhneAngetretene |
| 5 | `src/kern/auswertung.cpp:271` | Lift zählt als vorletzter Platz | ja | tst_auswertung: endrundeMitAusfallUndLift |
| 6 | `src/kern/auswertung.cpp:118` | Ausfall gilt erst ab dem Tanz danach | ja | tst_rundenablauf: nichtAngetretenHinterNullKreuzen, tst_auswertung: siebenPaareVonPruefungBisEnde |
| 7 | `src/kern/rundenablauf.cpp:564` | Schnitt: k > Teiler statt k >= Teiler | ja | tst_rundenablauf: gleichheitUnterhalbDesTeilersOhneFolgen, tst_auswertung: stichrundeZurMeisterschaftZaehltGleich |
| 8 | `src/kern/rundenablauf.cpp:575` | Endrunde mit 8 statt 7 bei Gleichstand | ja | tst_rundenablauf: endrundeMitSiebenNachKleinerVorrunde, tst_sonderfaelle: vorrunde12GleichstandBis7 |
| 9 | `src/kern/rundenablauf.cpp:577` | Grenze 12 Paare der Vorrunde ausgeschlossen | ja | tst_rundenablauf: endrundeMitSiebenZaehltGestartete, tst_sonderfaelle: vorrunde12GleichstandBis7 |
| 10 | `src/kern/rundenablauf.cpp:659` | Nicht Angetretene zählen am Schnitt mit | ja | tst_rundenablauf: nichtAngetretenHinterNullKreuzen, tst_auswertung: wdsfSchnittMitAbwesenden |
| 11 | `src/kern/stichrunde.cpp:1181` | Stichrunde: geteilter Platz verliert sein „bis“ | ja | tst_auswertung: stichrundeMitZweiAusfaellen, tst_esv: formationStichrundeMitAusfall |
| 12 | `src/kern/ablaufnachruecken.cpp:52` | Disqualifizierte rücken nach | ja | tst_ajs: ajsVorrundeDisqualifikationHinten |
| 13 | `src/kern/ablaufnachruecken.cpp:93` | Kreuzsummen beim Nachrücken nicht umsortiert | ja | tst_auswertung: nachrueckenMittenImFeld |
| 14 | `src/kern/startgeld.cpp:119` | Nachmeldezuschlag fehlt | ja | tst_startgeld: abrechnungOhneZahlung |
| 15 | `src/kern/startgeld.cpp:352` | Startgeld eines gesperrten Turniers wird gesetzt | ja | tst_startgeld: sammelnLaesstGesperrteVeralteteGeloeschteAus, tst_startgeldzuweisung: gesperrteTurniereBleiben |
| 16 | `src/kern/startgeld.cpp:505` | „12,5“ wird 12,05 | ja | tst_startgeld: betragEinUndAusgabe |
| 17 | `src/app/startgeld.cpp:225` | Knopf „Buchen“ ohne Wirkung | ja | Selbsttest: „Startgeld: … bucht bezahlt“ |
| 18 | `src/app/startgeld.cpp:233` | Knopf „Buchung zurücknehmen“ ohne Wirkung | ja | Selbsttest: R2-KW-5 Rücknahme |
| 19 | `src/app/startgeld.cpp:462` | Kein Schutz vor zweitem Kassieren bis zur Bestätigung | ja | Selbsttest: „Arbeitsplatz: nach Bezahlt buchen gesperrt bis zur Bestätigung“ |
| 20 | `src/app/startgeld.cpp:452` | Rückfrage bei Überzahlung entfällt | ja | Selbsttest: „über den offenen Betrag hinaus nur nach Rückfrage“ |
| 21 | `src/app/veranstaltungsdatei.cpp:81` | Fremd geänderte Datei wird still überschrieben | ja | tst_veranstaltungsdatei: fremdeAenderungNachEigenemSpeichern |
| 22 | `src/app/veranstaltungsdatei.cpp:65` | Automatisches Speichern tut nichts | ja | tst_veranstaltungsdatei: fortlaufendeEingabenHaltenNichtAuf |
| 23 | `src/daten/sicherung.cpp:436` | Dauerhafte Sicherungen werden ausgedünnt | ja | tst_sicherung: obergrenze |
| 24 | `src/daten/sicherung.cpp:619` | Wiederherstellen ohne gelungene Vorsicherung | nein | – |
| 25 | `src/daten/sicherung.cpp:91` | Prüflesen der Sicherung entfällt | nein | – |
| 26 | `src/daten/dateisperre.cpp:109` | Datei eines anderen Rechners wird ohne Frage übernommen | ja | tst_veranstaltungsdatei: sperreEinesAnderenRechners, tst_dateisperre: andererRechner |
| 27 | `src/netz/sperrverwaltung.cpp:54` | Fremder Rechner gibt Sperre frei | ja | tst_netzlogik: sperre_bereicheAlsText |
| 28 | `src/netz/sperrverwaltung.cpp:92` | Auch Turniersperren verfallen | ja | tst_netzlogik: sperre_verfallUndErzwungenesLoesen |
| 29 | `src/netz/verbindung.cpp:589` | Auftrag trotz fremder Sperre angenommen | ja | tst_netzverbindung: einHauptrechnerDreiArbeitsplaetze |
| 30 | `src/netz/verbindung.cpp:493` | Auftrag unter fremdem Namen angenommen | nein | – |
| 31 | `src/netz/aenderungsprotokoll.cpp:244` | Veralteter Stand überschreibt neueren | ja | tst_netzlogik: protokoll_verdichtenBehaeltVersionUndDoppelterkennung |
| 32 | `src/netz/rollenautomat.cpp:88` | Zwilling gleicher Amtszeit nicht als Konflikt | gleichwertig | – |
| 33 | `src/app/netzuebernahme.cpp:82` | Hauptrechner speichert Änderung eines Arbeitsplatzes nicht sofort | nein | – |
| 34 | `src/app/netzuebernahme.cpp:73` | Keine Sicherung, wenn ein Arbeitsplatz Wertungen löscht | nein | – |
| 35 | `src/server/digieingabe.cpp:369` | Abgesendeter Bogen lässt sich überschreiben | ja | tst_digi: alteAbgabeIstKeineKorrektur, tst_digidienst: protokollUndSignale |
| 36 | `src/server/digieingabe.cpp:204` | Alte Abgabe nach Freigabe zur Korrektur angenommen | ja | tst_digi: alteAbgabeIstKeineKorrektur, tst_digiajs: heatsBestaetigungUnterschrift |
| 37 | `src/server/digidienst.cpp:761` | Abgabe quittiert, obwohl nicht gespeichert | ja | tst_digiablage: abgabeErstNachDemSpeichern |
| 38 | `src/app/digiabgabe.cpp:104` | Digitale Abgabe überschreibt Eingabe von Hand | ja | tst_digiabgabe: englisch |
| 39 | `src/app/digianbindung.cpp:64` | Digitaler Bogen löst kein Speichern aus | ja | Selbsttest: „Zahl im Kopf der Runde folgt den Digi-Bögen“ |
| 40 | `src/server/digidienst.cpp:787` | Abgesendeter Bogen wird dem Programm nicht gemeldet | ja | tst_digi: kreuzrundeBisInsModell, tst_digidienst: protokollUndSignale |
| 41 | `src/esv/ergebnis.cpp:1132` | ESV: geteilter Platz ohne „bis“ | ja | tst_esv: formationMitStichrunde, tst_esvumbau: ergebnisdatei |
| 42 | `src/esv/ergebnis.cpp:861` | ESV: Kreuze nach dem Ausfall werden gemeldet | ja | tst_esv: inhaltDesErgebnisses, tst_esvumbau: ergebnisdatei |
| 43 | `src/wdsf/wdsfupload.cpp:525` | WDSF: entschuldigt und unentschuldigt vertauscht | ja | tst_wdsf: hochladenStatusUndHindernisse |
| 44 | `src/wdsf/wdsfupload.cpp:768` | WDSF: kein Abbruch nach drei Serverfehlern | ja | tst_wdsf: hochladenServerfehlerBeiEinem |
| 45 | `src/wdsf/wdsfupload.cpp:320` | WDSF: vorläufiger Platz wird bei offener Redance gesendet | ja | tst_wdsf: hochladenGesetzteUndRedance |
| 46 | `src/esv/ergebnis.cpp:1602` | ESV-Merker des Partnerturniers wird wieder gesetzt | ja | Selbsttest: „Änderung vom Arbeitsplatz verwirft auch die ESV-Datei des Partners“ |
| 47 | `src/esv/ergebnis.cpp:252` | ESV-Skatingtabelle mit falscher Mehrheit | ja | tst_esvumbau: ergebnisdatei |
| 51 | `src/netz/verbindung.cpp:1083` | Zurückgestellter Auftrag wird nicht erneut gesendet | ja | tst_netzverbindung: ausgangUndSperreNachAblehnung |
| 52 | `src/netz/verbindung.cpp:1092` | Abgelehnter Auftrag wird nicht gemeldet | ja | tst_netzverbindung: einHauptrechnerDreiArbeitsplaetze |
| 53 | `src/netz/verbindung.cpp:514` | Arbeitsplatz erfährt nicht, dass der Hauptrechner nicht speichern konnte | ja | tst_netzbetrieb: ungespeicherteBuchungIstKeineBestaetigung |
| 54 | `src/netz/verbindung.cpp:1150` | Lücke im Verlauf wird nicht nachgeholt | nein | – |
| 55 | `src/server/digiablage.cpp:293` | Nach Neustart fehlen abgesendete Bögen | ja | tst_digiablage: neustartRundgang |
| 56 | `src/server/digibogen.cpp:323` | Bogen mit anderen Startnummern wird eingetragen | ja | tst_digi: rundeGeaendert |
| 57 | `src/esv/ergebnis.cpp:159` | ESV-Endrundentabelle mit falscher Mehrheit | ja | tst_esvumbau: ergebnisdatei |
| 58 | `src/wdsf/wdsfupload.cpp:436` | WDSF: Abzug zehnfach | ja | tst_wdsf: hochladenAbsoluteWertung, tst_wdsfumbau: uploadAbsoluteWertung |
| 59 | `src/kern/abschluss.cpp:149` | Abschluss ohne Hinweis auf veralteten WDSF-Upload | ja | tst_wdsf: uploadErinnerungFolgtDerMeldung |
| 60 | `src/app/esvnachlauf.cpp:39` | Ausgefallenes Turnier als Endergebnis | ja | tst_esvnachlauf: ausgefallenesMitgefuehrtes |
| 71 | `src/app/ablaufseite.cpp:1020` | Knopf ohne Wirkung: Rückzug zurücknehmen | ja | Selbsttest: R2-TQ-1 |
| 72 | `src/app/ablaufseite.cpp:884` | Knopf ohne Wirkung: Tanz weglassen (WDSF) | nein | – |
| 73 | `src/app/ablaufseite.cpp:1713` | Knopf ohne Wirkung: Redance ansetzen | nein | – |
| 74 | `src/app/ablaufseite.cpp:2314` | Knopf ohne Wirkung: Trotzdem abschließen | ja | Selbsttest: R2-UX-6 |
| 75 | `src/app/ablaufseite.cpp:2315` | Knopf ohne Wirkung: Turnier wieder öffnen | ja | Selbsttest: R2-TQ-1 |
| 76 | `src/app/digiseite.cpp:631` | Knopf ohne Wirkung: Bogen zur Korrektur freigeben | nein | – |
| 77 | `src/app/esvausfaelle.cpp:56` | Knopf ohne Wirkung: ESV-Ausfallmeldungen senden | ja | Selbsttest: „ausgefallene Turniere gesammelt gemeldet“ |
| 78 | `src/app/wdsfhochladen.cpp:70` | Knopf ohne Wirkung: WDSF-Ergebnis hochladen | ja | Selbsttest: „WDSF-Hochladen“ |
| 79 | `src/app/wdsfoffiziellehochladen.cpp:69` | Knopf ohne Wirkung: WDSF-Offizielle hochladen | ja | Selbsttest: „WDSF-Offizielle“ |
| 80 | `src/app/sicherungsdialog.cpp:97` | Knopf ohne Wirkung: Sicherung wiederherstellen | nein | – |
| 81 | `src/app/netzfenster.cpp:346` | Knopf ohne Wirkung: Sperre aufheben | nein | – |
| 82 | `src/app/checkin.cpp:287` | Knopf ohne Wirkung: Alle anwesend | nein | – |
| 83 | `src/app/runden.cpp:402` | Knopf ohne Wirkung: Runde korrigieren | ja | Selbsttest: „Kreuze erst nach Korrigieren änderbar“ |
| 84 | `src/app/auswahl.cpp:271` | Knopf ohne Wirkung: Startseite: Sicherung wiederherstellen | ja | Selbsttest: „beschädigte Datei wiederherstellen“ |
| 85 | `src/app/seiten.cpp:2876` | Knopf ohne Wirkung: Endrunde korrigieren | ja | Selbsttest: „Beendete Endrunde: nach Korrigieren änderbar“ |
| 86 | `src/app/ajsdialog.cpp:230` | Knopf ohne Wirkung: AJS: Ausfall eintragen | ja | Selbsttest: „Rückzug von 206 ab Jive vermerkt“ |
| 87 | `src/app/ablaufseite.cpp:291` | Knopf ohne Wirkung: Paar nachtragen | nein | – |
| 88 | `src/app/ablaufseite.cpp:1019` | Knopf ohne Wirkung: Nachrücken zurücknehmen | ja | Selbsttest: „Nachrücken zurücknehmen“ |

### Nicht geprüft
- Videoausgabe, Druckbild, Assistent, Updates und mobile App: nicht im Schwerpunkt, keine Fehler eingebaut.
- Verhalten unter Windows und Linux: nur der Mac stand zur Verfügung.
- `tst_diagnose`, `tst_digiverbindungen`, `tst_tafarten` und die Videotests liefen nicht gegen die unbemerkten Fehler, `tst_netzbetrieb` nur gegen 30, 53 und 54.
- Die Tests in `mobil/` und die Node-Skripte (`digi-live.mjs` und andere) wurden nicht gegen eingebaute Fehler geprüft.

### Nebenbei gesehen
- Die „Umbau“-Tests, `tst_vergleichslauf` und `tst_kernabdruck` vergleichen mit Ausgaben, die das Programm selbst erzeugt hat. Sie merken Änderungen, aber keinen Fehler, der beim Erzeugen schon da war.

## WC: WDSF-Chairperson

#### R5-WC-1, P2: Der HTML-Export veröffentlicht beim laufenden WDSF-Turnier nach jeder Vorrunde die Kreuze jedes Wertungsrichters
- **Was passiert:** In der Voreinstellung steht auf der Seite der Runde eine Tabelle „Marks per adjudicator“, sobald die Folgerunde angelegt ist. WDSF Rules E.8.6.1 erlaubt in Vorrunden nur die Liste der Weitergekommenen und die Plätze der Ausgeschiedenen. Das Chairperson's Handbook 3.2 nennt Wertungen der ersten Runde ausdrücklich als Beispiel für das, was vor Ende des Turniers nicht veröffentlicht werden darf. Das Programm weist nicht darauf hin. Die Option „Ergebnis erst nach Abschluss“ hält nur die Endrunde zurück, der automatische Live-Export nutzt dieselben Vorgaben.
- **Auslösen:** WDSF Open, 20 Paare, 7 Wertungsrichter; erste Runde werten, zweite Runde anlegen, HTML mit Voreinstellungen exportieren (`ergebnisErstNachAbschluss` = ja).
- **Fundstelle:** `src/html/seitenbau.cpp:508-512`, Vorgabe `src/html/htmlexport.h:93`, `src/app/liveexport.cpp:132`; in `regelwerk/wdsf-2027.json` fehlt der Schalter `einzelwertungenVeroeffentlichen`
- **Beleg:** `turnier-1-runde-1.txt` des laufenden Turniers: „Marks per adjudicator … Samba … A B C D E F G Total“ mit allen Kreuzen. `einzelwertungen()` fragt nur Option und Regelschalter ab, nicht den Stand des Turniers. `docs/wdsf-regeln-abgleich.md:500` hält die Anforderung selbst fest („HTML-Export mit Einzelwertungen erst nach Turnierende“); unter `nichtUmgesetzt` steht nichts dazu.
- **Art:** ausgeführt
- **Vorschlag:** Einzelwertungen bei WDSF-Turnieren erst mit dem Abschluss des Turniers zeigen; ein fester Schalter „nein“ genügt nicht, weil E.8.6.4 sie nach dem Ende verlangt.

#### R5-WC-2, P2: Englische Listen und Webseiten nennen eine Weltmeisterschaft „WDSF WM“, die deutsche Webseite dagegen „WDSF World Championship“
- **Was passiert:** In der englischen Fassung steht hinter „Type“ das deutsche Kürzel der Turnierform. Aus dem Quelltext geschlossen gilt das auch für WDSF KM, SubKM, Open WM und Open KM. Der englische Name steht in der Regeldatei, die Webseite benutzt ihn aber nur in der deutschen Fassung. Im Ausdruck steht immer das Kürzel.
- **Auslösen:** Turnierform „WDSF WM“, Ergebnisliste mit Drucksprache Englisch drucken oder HTML auf Englisch exportieren.
- **Fundstelle:** `src/html/seitenbau.cpp:866`, `src/druck/listen.cpp:129`
- **Beleg:** Ergebnisliste, Deckblatt und Siegerehrungsliste (PDF, englisch): „Type: WDSF WM“. Quelltext HTML: `h(form && !en_ ? q(form->name) : begriff(t.turnierform))`. Regeldatei: `"kuerzel": "WDSF WM", "name": "WDSF World Championship"`.
- **Art:** ausgeführt
- **Vorschlag:** In beiden Ausgaben bei WDSF-Turnieren den Namen aus der Regeldatei nehmen.

#### R5-WC-3, P3: Drucksprache und Sprache der Webseiten stehen auch beim WDSF-Turnier auf Deutsch
- **Was passiert:** Digi-Seiten und Videoausgabe stellen sich bei einem WDSF-Turnier von selbst auf Englisch. Wertungsrichterzettel, Listen und HTML-Export nehmen dagegen die Einstellung des Rechners, Vorgabe Deutsch. Wer nicht daran denkt, gibt internationalen Wertungsrichtern deutsche Zettel. Für den Druck ist das in `docs/anforderungen-wdsf.md:239` als bekannt vermerkt („beim WDSF-Turnier nicht vorgewählt“), für HTML- und Live-Export habe ich keinen solchen Vermerk gefunden.
- **Auslösen:** Neuer Rechner, WDSF-Turnier, Zettel drucken oder exportieren, ohne die Sprache umzustellen.
- **Fundstelle:** `src/app/druckoptionen.cpp:43-47`, `src/app/exportdialoge.cpp:651`, `src/app/liveexport.cpp:142`
- **Beleg:** `QSettings().value("druck/sprache") == "en" ? Englisch : Deutsch`; `wert("sprache", HtmlSprache::Deutsch)`. Beide lesen nur die Einstellung, nicht das Turnier.
- **Art:** gelesen
- **Vorschlag:** Ohne eigene Wahl des Benutzers bei WDSF-Turnieren Englisch vorwählen.

#### R5-WC-4, P3: Englische WDSF-Ausdrucke behalten Felder der deutschen Vordrucke
- **Was passiert:** Das Deckblatt zeigt „Tournament Director“, „Assessor“ und „Regional association“, auch wenn nur eine Chairperson eingetragen ist. Die Urkunde hat nur die Unterschriftszeile „Tournament Director“. „Class:“ bleibt leer. Die Ergebnisliste führt die Spalte „Beaten“, obwohl die WDSF-Regeldatei sie nicht verlangt (`geschlageneAusweisen: false`). Das Land steht in der Spalte „Club“, auf der Siegerehrungsliste dadurch doppelt („DEN … DEN“).
- **Auslösen:** WDSF WM Adult Standard, nur Chairperson und Protokoll besetzt, Paare nur mit Land; Deckblatt, Urkunde, Ergebnisliste, Siegerehrungsliste englisch ausgeben.
- **Fundstelle:** `src/druck/listen.cpp:126-132` (Kopf); Spalte „Geschl.“ `src/druck/listen.cpp:2206`, `:2802`, `:2882`, `:3079`; der Schalter wirkt nur auf die Fußnote, `src/druck/uebersetzung.cpp:1308`
- **Beleg:** PDF-Text: „Tournament Director: –“, „Assessor: –“, „Club … Nation: DEN DEN“, „Beaten = number of competitors beaten (provided by the program)“.
- **Art:** ausgeführt
- **Vorschlag:** Bei WDSF-Turnieren leere DTV-Felder weglassen, „Country“ statt „Club“ und „Chairperson“ auf der Urkunde verwenden.

#### R5-WC-5, P3: Ein World Open der Jugend mit sieben Wertungsrichtern bekommt eine Warnung zur absoluten Wertung, die dort nicht gilt
- **Was passiert:** Gemeldet wird „Nur 7 Wertungsrichter; ‚WDSF World Open‘ ist mit absoluter Wertung und mindestens 8 vorgesehen.“ Die absolute Wertung gilt laut Regeldatei nur für Adult, und Rules C.3.1 verlangt sieben. Das Turnier lässt sich trotzdem beginnen.
- **Auslösen:** WDSF World Open, Youth, Latein, 20 Paare, 7 Wertungsrichter; Hinweise vor dem Start ansehen.
- **Fundstelle:** `src/kern/ablaufhinweise.cpp:147-152`
- **Beleg:** Ausgabe der Warnung für „World Open Youth 7 WR“, wortgleich mit der für Adult. Der Quelltext prüft nur `wertungsrichterMin == 8`, nicht die Startgruppe; `regeln.ajs.startgruppen` ist `["Adult", "PD Adult"]`.
- **Art:** ausgeführt
- **Vorschlag:** Die Warnung nur zeigen, wenn für das Turnier eine Runde nach absoluter Wertung vorgesehen ist, sonst gegen sieben prüfen.

### Urteil
Mit Einschränkungen ja: In meinen Proben stimmten Rechnung, Rundenfolge und Meldeplan, aber die Einzelwertungen auf den Webseiten muss ich bis zum Turnierende von Hand abschalten und die Sprache der Ausdrucke selbst umstellen.

### Gut
- Absolute Wertung: 1500 Zufallsfinale (AJS 24 und 3.0, auch mit ausgefallenem Wertungsrichter und Summengleichstand) unabhängig nachgerechnet, 9729 Paarergebnisse ohne Abweichung.
- Rundentabellen, Freilose (50 Paare mit 6, 4 und 0 gesetzten) und Gleichstand am Schnitt stimmen in den Proben mit den WDSF-Unterlagen überein.
- Übertragung: In fünf Turnieren stimmen alle Plätze im Meldeplan mit der Ergebnisliste überein, Wertungsarten und Rundennamen passen zur Schnittstellenbeschreibung; `tst_wdsf` (175) und `tst_wdsfumbau` (37) bestehen.
- Namen mit polnischen, isländischen, vietnamesischen, kyrillischen und chinesischen Zeichen sowie Datum und Dezimalpunkt in den englischen Ausgaben richtig; bei der Suche nach deutschen Wörtern blieben nur die Kürzel aus R5-WC-2.
- Chairperson und Protokoll in einer Person meldet „Veranstaltung prüfen“ als Fehler (C.2.5); dass die Länder der Wertungsrichter (C.3.6) nicht geprüft werden, sagt das Programm dort offen.

### Nicht geprüft
- Oberfläche von Hand: keine sichtbaren Fenster erlaubt. Geprüft über eigene kleine Programme gegen die fertigen Bibliotheken, Ausdrucke, Tests und Quelltext.
- Anlegen eines WDSF-Turniers im Dialog samt Vorwahl der Regelfassung: nur die Fundstellen gesehen, nicht durchgespielt. In meinen Proben war die Fassung 2027 fest eingetragen.
- Echte WDSF-Server: verboten. Ob die WDSF die Annahmen der Schnittstelle bestätigt, bleibt offen.
- Hochladen mit Disqualifikation, Nichterscheinen, Freilosen und ausgefallenem Wertungsrichter: nicht selbst nachgerechnet, nur über die vorhandenen Tests abgedeckt.
- Digi-Seiten: Textliste der Wertungsseite auf fehlende englische Einträge geprüft (keine gefunden), nicht im Browser angesehen. Für Verwaltungs-, Check-in- und Zeitplanseite fand mein Skript keine Textliste, sie sind ungeprüft.
- Pause von 30 Minuten vor dem Finale, Felder ab 385 Paaren, Übernahme von Ländernamen: nicht ausgeführt.
- Selbsttest der WDSF-Teile: nicht gestartet.

### Nebenbei gesehen
- Nach dem Turnierende zeigt der HTML-Export bei absoluter Wertung keine Einzelwertungen. Das ist die dokumentierte Annahme AJS-A6, sie stützt sich auf E.8.6.3; E.8.6.4 verlangt nach dem Ende die Wertungen jeder Runde.
- `regelwerk/wdsf-2027.json:140` und `:190` nennen den Startnummernbereich „nicht belegt“; `src/kern/startnummern.h:12` und `docs/wdsf-regeln-abgleich.md:227` führen dafür Rules D.4.5 an (10 bis 999).
- Der Schalter für Einzelwertungen in `src/feed/feed.cpp:659` ist genauso gebaut wie der in R5-WC-1; ob der öffentliche Feed Kreuze einer laufenden Vorrunde zeigt, habe ich nicht ausgeführt.

## WR: Prüfung gegen das WDSF-Regelwerk 2027

#### R5-WR-1, P2: Endzeiten für Kinder und Junioren bei Stage und Disco sind eine Stunde zu spät
- **Was passiert:** Für Stage und Disco müssen Finale und Siegerehrung vor 20 Uhr (Juvenile), 21 Uhr (Junior I) und 22 Uhr (Junior II) zu Ende sein. Das Programm nimmt für alle WDSF-Turniere 21, 22 und 23 Uhr. Die Zeitplanprüfung meldet ein verbotenes Ende als eingehalten, und die Zeitplanoptimierung plant mit der falschen Grenze.
- **Auslösen:** WDSF-Turnier „Stage Solo weiblich“ oder „Disco Dance Solo“, Startgruppe Juvenile I, Siegerehrung um 20:45 Uhr im Zeitplan, Regeln prüfen.
- **Fundstelle:** `src/kern/planregeln.cpp:45`, benutzt in `src/kern/planregeln.cpp:210` und `src/kern/planoptimierung.cpp:379`
- **Beleg:** `endzeitDesTurniers` aufgerufen: „Stage Solo weiblich Juvenile I -> 21:00“, „Disco Dance Solo Junior I -> 22:00“, „Stage Small Team Junior -> 22:00“. Regeln: Stage L.23.2 und Disco O.17.3 nennen 20:00, 21:00 und 22:00. Caribbean (21, 22, 23 Uhr) stimmt. Die Funktion wertet die Wettbewerbsart nicht aus. Die Prüfung im Zeitplan selbst ist gelesen, nicht ausgeführt.
- **Art:** ausgeführt
- **Vorschlag:** Endzeiten je Wettbewerbsart in die Regeldatei legen, mit den Fundstellen L.23.2 und O.17.3.

#### R5-WR-2, P2: Solo ohne „Female“ oder „Male“ im Namen läuft als Paarturnier mit falschem Ablauf
- **Was passiert:** Der Import legt einen solchen Wettbewerb als „Einzel“ an, gibt einen Hinweis und lässt ihn starten. Andere unklare Disziplinen (Jazz Solo, Salsa Shine, Synchro Duo) sperrt er dagegen. Bei einer WM Adult gilt dann der Ablauf der Paare mit absoluter Wertung und Solotänzen ab dem Viertelfinale. Juvenile I tanzt fünf statt drei Tänze.
- **Auslösen:** WDSF-Import, Disziplin `SOLO LATIN`, Art `WORLD CHAMPIONSHIP`, Altersgruppe `ADULT`, Name ohne Geschlecht; Hinweis übergehen und erste Runde anlegen. Ebenso `OPEN` mit `JUVENILE I`.
- **Fundstelle:** `src/wdsf/wdsfimport.cpp:361`, `src/wdsf/wdsfimport.cpp:2142`, `src/wdsf/wdsfimport.cpp:2152`
- **Beleg:** Ausgabe ohne Geschlecht: „Einzel | WDSF WM | Adult | Latein | START“; mit „Male“: „SoloMaennlich“. Juvenile I: „Einzel … Taenze 5 | START“, mit „Female“: „SoloWeiblich … Taenze 3“. Für Einzel, WDSF WM, Adult gibt der Kern absolute Wertung in Viertelfinale, Halbfinale und Finale aus. Solo Rules 11.1 verlangt Skating in allen Runden, 4.2 und 4.4 nennen für Juvenile I drei Tänze.
- **Art:** ausgeführt
- **Vorschlag:** Den Start sperren, bis „Solo weiblich“ oder „Solo männlich“ gewählt ist, wie bei den anderen unklaren Disziplinen.

#### R5-WR-3, P2: Teacher & Student und Pro-Am können als gewöhnliches Paarturnier laufen
- **Was passiert:** Steht „Teacher & Student“ in der Disziplin, ist der Start gesperrt. Steht es nur im Namen und die Disziplin heißt `LATIN` oder `SMOOTH`, startet das Turnier als Paarturnier. Der Importbericht nennt das und bittet um Prüfung; eine passende Wettbewerbsart gibt es nicht.
- **Auslösen:** WDSF-Import, Disziplin `LATIN`, Art `OPEN`, Name „WDSF PD Teacher & Student Latin“; erste Runde anlegen.
- **Fundstelle:** `src/wdsf/wdsfimport.cpp:1134`, `regelwerk/wdsf-2027.json` (`regeln.nichtUmgesetzt`: „Teacher & Student“)
- **Beleg:** Ausgabe: „Einzel | WDSF PD Open | PD Adult | Latein | Taenze 5 | START“ mit dem Hinweis „Er läuft als gewöhnliches Paarturnier; bitte prüfen.“ Die PD Supplementary Rules (Teil B) führen Teacher & Student als eigenen Wettbewerb.
- **Art:** ausgeführt
- **Vorschlag:** Auch bei Erkennung am Namen sperren, bis die Art gebaut ist oder der Nutzer das Paarturnier ausdrücklich wählt.

#### R5-WR-4, P2: Bei Open mit 137 bis 140 Paaren schlägt das Programm 16 statt 12 Freilose vor
- **Was passiert:** Für WDSF Open und International Open liest das Programm die Höchstzahl der Freilose aus der Tabelle der Meisterschaften. Bei 137 bis 140 Paaren sind es dort 16, in der eigenen Open-Tabelle 12. Der Abgleich mit der Weltrangliste nimmt diese Zahl als Obergrenze der Vorschläge, und ein Hinweis auf zu viele Freilose kommt erst ab 17. Bis zu vier Paare überspringen die erste Runde zu Unrecht.
- **Auslösen:** WDSF Open Latein Adult mit 138 Paaren, Freilose nach der Weltrangliste vorschlagen lassen.
- **Fundstelle:** `src/kern/rundenablauf.cpp:274`, benutzt in `src/wdsf/wdsfrangliste.cpp:59` und `src/kern/ablaufhinweise.cpp:526`
- **Beleg:** `wdsfHoechstensGesetzt` liefert für 138 Paare 16, bei Open wie bei International Open. Blatt „WDSF Open only“: 97 bis 140 Paare, „Stars max.“ 12. Der Kommentar im Quelltext beruft sich auf das Management-Dokument; auch dessen Abschnitt 1.9 (97 bis 140 Paare) nennt 12. Alle anderen Zahlen bis 192 stimmen überein. Der Vorschlag aus der Rangliste ist gelesen, nicht ausgeführt.
- **Art:** ausgeführt
- **Vorschlag:** Die Höchstzahl je Zeile in `runden.wdsfOpen` eintragen und für Open dort lesen.

#### R5-WR-5, P3: Unbekannte WDSF-Turnierformen starten ohne die Regeln der gemeinten Form
- **Was passiert:** Schreibt die WDSF eine Form anders als erwartet, legt der Import eine unbekannte Form an. Sie startet mit einem Hinweis. Der Hinweis nennt nur die ungeprüfte Zahl der Wertungsrichter, nicht, dass auch die an die Form gebundenen Regeln (etwa absolute Wertung und Solotänze beim Grand Slam) fehlen können.
- **Auslösen:** WDSF-Import mit Art `GRANDSLAM`, `GRAND SLAM FINAL` oder `RISING STARS`; erste Runde anlegen.
- **Fundstelle:** `src/wdsf/wdsfimport.cpp:60`
- **Beleg:** „WDSF Grandslam … START“ mit Hinweis „führt das Regelwerk im Programm nicht. Die Zahl der Wertungsrichter wird dort nicht geprüft.“ `GRAND SLAM` wird richtig erkannt. Die Regeln selbst schreiben „GrandSlam“ zusammen. Dass die WDSF-Schnittstelle diese Schreibweisen liefert, ist nicht belegt.
- **Art:** ausgeführt
- **Vorschlag:** „GRANDSLAM“ und „RISING STARS“ zuordnen und im Hinweis das Wertungssystem und die Solotänze nennen.

#### R5-WR-6, P3: Hip Hop Freestyle, Flamenco Duo und Flamenco Solo Triple Dance fehlen
- **Was passiert:** Diese Arten sind in den Regeln beschrieben und lassen sich anlegen und importieren, aber nicht starten. Sie laufen nicht still falsch.
- **Auslösen:** WDSF-Import „Hip Hop Freestyle 1v1“ oder „Flamenco Duo“; erste Runde anlegen.
- **Fundstelle:** `regelwerk/wdsf-2027.json` (`regeln.nichtUmgesetzt`, Status „offen“)
- **Beleg:** Beide Male: „kann nicht beginnen (für dieses Regelwerk noch nicht umgesetzt)“.
- **Art:** ausgeführt
- **Vorschlag:** Flamenco (K.17) ergänzen; für Freestyle im Handbuch sagen, dass es nicht unterstützt wird.

#### R5-WR-7, P3: Stage Solo mit ein oder zwei Herren hat keine gemeinsame Wettbewerbsart
- **Was passiert:** Nach L.4 tanzen Damen und Herren zusammen, wenn in einer Altersgruppe nur ein oder zwei Herren starten. Das Regelwerk kennt nur „Stage Solo weiblich“ und „Stage Solo männlich“ und weist auf die Regel nicht hin.
- **Auslösen:** Jazz Solo Adult mit 9 Damen und 2 Herren anlegen.
- **Fundstelle:** `regelwerk/wdsf-2027.json` (Wettbewerbsarten „Stage Solo weiblich“, „Stage Solo männlich“, ebenso Stage Show Dance Solo)
- **Beleg:** Die Artenliste enthält keine gemeinsame Art; die Suche nach L.4 in `src`, `docs` und `regelwerk` findet nichts.
- **Art:** gelesen
- **Vorschlag:** Gemeinsame Art „Stage Solo“ ergänzen und unter drei Herren darauf hinweisen.

#### R5-WR-8, P3: Die Regeldatei nennt den Startnummernbereich der WDSF „nicht belegt“, obwohl D.4.5 ihn festlegt
- **Was passiert:** Die Datei nennt 1 bis 999 als offene Vorgabe. Der Kern rechnet richtig mit 10 bis 999 aus einer festen Zahl im Quelltext. Regeldatei und Programm widersprechen sich.
- **Auslösen:** Regeldatei lesen.
- **Fundstelle:** `regelwerk/wdsf-2027.json:137`, `src/kern/startnummern.h:25`
- **Beleg:** „"von": 1 … nicht belegt … (offen)“ gegen `kWdsfStartnummerVon = 10`. Rules D.4.5 verlangt zwei bis drei Ziffern.
- **Art:** gelesen
- **Vorschlag:** In der Datei 10 bis 999 mit Fundstelle D.4.5 eintragen und den Punkt unter `offen` streichen.

### Urteil
Das Programm deckt die Wettbewerbe der Competition Rules 2027 bis auf wenige Arten ab und rechnet die geprüften Rundenfolgen richtig; falsch sind Endzeiten bei Stage und Disco, eine Freilosgrenze und der Start einiger unklarer Importe als Paarturnier.

### Gut
- Rundenfolgen erzeugt und gegen die Excel-Tabelle verglichen: 20 Turnierformen außer Open mit 2 bis 280 Startern gleich, Open bis 192 gleich; ab 385 ist der Start gesperrt.
- Gleichstand, Ten Dance (höchstens vier Runden), Schwellen für Formation, Synchro, Choreographic, ShowDance, Caribbean, Stage, Hip Hop und Disco stimmen.
- Absolute Wertung ab Viertelfinale (WM, KM, Grand Slam) und ab Halbfinale (World Open), Revised Format für Youth und Under 21 und die Solotänze stimmen mit den Listen 2026.
- Import mit 84 Bezeichnungen: unbekannte Disziplinen und unklare Kategorien sperren den Start, außer in R5-WR-2 und R5-WR-3.
- Mindestzahl der Wertungsrichter und Pausen vor dem Finale stimmen mit den gelesenen Regelstellen.

### Nicht geprüft
- Abdeckung: Paare, PD, Smooth, Solo, Synchro, Choreographic, Formation, ShowDance, Team Match, Caribbean, Stage, Hip Hop Choreography, Folklore, Street und Disco sind vorhanden; Teacher & Student, Pro-Am, Hip Hop Freestyle, Flamenco Duo und Triple Dance fehlen. Breaking war ausgenommen.
- Stand 2027: Für Overview Judging Systems und Solo Dances lagen nur die Listen 2026 vor; Competition Management ist 2025 V2a, Synchro und Choreographic Stand 16.8.2023, Chairperson's Handbook 3.0 von Januar 2023. Ob sie 2027 gelten, ist offen.
- Quellen fehlten: Adjudicators Handbook, The Skating System, WRL Regulations 2024.
- Import gegen echte Antworten der WDSF für 2027 (Server verboten); die Bezeichnungen in den Proben sind angenommen.
- Oberfläche, Drucke und Zeitplan am Bildschirm; 193 bis 384 Paare nur als Vorschlag, weil die WDSF dort keine vollständige Tabelle hat; Auslosungsart ab 97 Paaren und Syllabus-Verwarnung (E.5.2) nicht ausgeführt.

### Nebenbei gesehen
- Rules E.8.1.1 verlangt über 60 Paaren vier Tänze, Management Abschnitt 3 alle fünf; das Programm folgt dem dokumentierten Nutzerentscheid (fünf).
- Formation: F.7.7 mindestens 7 Wertungsrichter, C.3.2 bei Einladungsturnieren mindestens 5; F.7.1 und F.7.2 passen bei der Rundenzahl nicht zusammen.
- Chairperson's Handbook 1.13 und Rules E.8.1.2 nennen verschiedene Höchstzahlen bei Gleichstand ins Finale.
- PD-WRL-Regeln verlangen Skating, die Overview 2026 absolute Wertung beim PD Super Grand Prix.
- `docs/schnittstelle-wdsf.md` sagt an einer Stelle, das Regelwerk habe keine Wettbewerbsart Solo; das ist überholt.

## Prüfer WDSF-Schnittstelle (WS)

Geprüft nur gegen Attrappe und Testserver, nie gegen die echte WDSF. Alle Beispiele sind erfunden.

#### R5-WS-1, P1: Wer im ersten Tanz der ersten Runde aufgibt oder sich verletzt, geht als „Withdrawn“ ohne Platz zur WDSF, obwohl das Programm ihm einen Platz gibt
- **Was passiert:** Das Paar stand auf der Fläche und steht im Gesamtergebnis mit Platz. Gesendet wird „Withdrawn“ ohne Platz und ohne Runde. Programm und Datenbank widersprechen sich, der Platz fehlt bei der WDSF. Im Plan steht kein Hinweis, nur „zurückgezogen“ in der Zeile des Paares.
- **Auslösen:** WDSF Open, direktes Finale mit 6 Paaren oder Vorrunde mit 9 Paaren. „Ausfall / Disqualifikation“ mit Art „Verletzung“ oder „Aufgabe“, ab dem ersten Tanz. Dann „Ergebnisse hochladen“.
- **Fundstelle:** `src/wdsf/wdsfupload.cpp:526` (jede Art außer „nicht angetreten“ wird Withdrawn); dagegen `src/kern/rundenablauf.cpp:732` („Die Fläche war betreten, der Start erfolgt“) und der Hinweis im Dialog `src/app/ausfalldialog.cpp`
- **Beleg:** Finale: Programm `16=6`, WDSF `Withdrawn`, kein Platz, keine Runden. Vorrunde: Programm `17=9`, WDSF ebenso ohne alles. Gleicher Fall ab dem zweiten Tanz: `Present`, Platz 6 bzw. 9, Runde dabei. Chairperson's Handbook 1.22: Wer auch nur eine Sekunde auf der Fläche war, hat teilgenommen und wird platziert. `docs/schnittstelle-wdsf.md:466` nennt für einen Status ohne Platz nur „nicht angetreten“, fehlend oder abgemeldet.
- **Art:** ausgeführt
- **Vorschlag:** Aufgabe und Verletzung ab Tanz 1 wie ab Tanz 2 als „Present“ mit Platz und Runde senden.

#### R5-WS-2, P1: Nach einer Disqualifikation ab der zweiten Runde bleibt in der WDSF-Datenbank ein Platz leer, alle dahinter stehen einen Platz zu schlecht
- **Was passiert:** Das Paar belegt im Programm den letzten Platz seiner Runde, geht aber als „Disqualified“ ohne Platz hinaus. Die schon Ausgeschiedenen rücken nicht auf. Der Hinweis im Plan sagt nur, dass der Platz des disqualifizierten Paares offen ist, nicht, dass die übrigen Plätze eine Lücke haben.
- **Auslösen:** World Open AJS 24 mit 26 Paaren, ein Paar im Finale disqualifizieren, hochladen.
- **Fundstelle:** `regelwerk/wdsf-2027.json:134` (`dqPlatzEndrunde: letzterDerRunde`), `src/wdsf/wdsfupload.cpp:311` (`berechnePlaetze`) und `:519`
- **Beleg:** Gesendet wurden die Plätze 1–5 und 7–26, Platz 6 fehlt. OPEN mit Skating, Disqualifikation in Runde 2: Platz 24 fehlt, gesendet 25 und 26 statt 24 und 25. Handbook 1.4: Die dahinter Platzierten rücken auf; nach dem Finale wird das Paar je Tanz gestrichen und neu summiert. Im Skating-Finale vertauscht das sogar Plätze: gesendet Nr. 33 auf 3 und Nr. 31 auf 4, aus den bei der WDSF verbleibenden Wertungen folgt Nr. 31 vor Nr. 33.
- **Art:** ausgeführt
- **Vorschlag:** Für WDSF-Turniere nach Handbook 1.4 aufrücken und das Finale ohne das Paar neu rechnen. Zu beachten: „Letzter der Runde“ steht in der Regeldatei als Entscheidung des Nutzers vom 2026-12-20, die fehlende Neuberechnung dort als „nicht umgesetzt“. Zumindest für die Meldung muss sie neu entschieden werden.

#### R5-WS-3, P2: Ein nie hochgeladenes WDSF-Ergebnis lässt sich ohne Erinnerung abschließen, auch nach einem Absturz mitten im Hochladen
- **Was passiert:** Die Abschlussliste erinnert nur, wenn schon ein Hochladen vermerkt ist. Der Vermerk entsteht erst, nachdem der Dialog geschlossen ist. Stürzt das Programm beim Senden ab, ist ein Teil der Paare übertragen und die Chairperson erfährt davon nach dem Neustart nichts.
- **Auslösen:** WDSF-Turnier mit Wettbewerbsnummer fertig werten, nicht hochladen, Abschluss öffnen. Oder: beim Senden das Programm hart beenden und neu starten.
- **Fundstelle:** `src/kern/auswertung.cpp:1500` (`!x.wdsfHochgeladen.empty() && …`), `src/app/verbandsaktionen.cpp:368` (Vermerk erst nach `d.exec()`)
- **Beleg:** Offene Punkte ohne Hochladen: Chairperson, Ergebnisliste, Turnierbericht, Wertungszettel; die WDSF fehlt. Nach `merkeWdsfUpload(t, false)` steht zusätzlich „Ergebnis nicht vollständig oder vor einer Änderung zur WDSF hochgeladen“ da. Der Absturz selbst ist gelesen, nicht ausgeführt.
- **Art:** ausgeführt
- **Vorschlag:** Vor dem ersten Aufruf „offen“ vermerken und speichern, und bei WDSF-Turnieren mit Wettbewerbsnummer auch „noch nicht hochgeladen“ in die Abschlussliste nehmen.

#### R5-WS-4, P2: Kommt während des offenen Hochladen-Dialogs eine Korrektur von einem anderen Rechner, gilt sie als hochgeladen
- **Was passiert:** Der Plan entsteht beim Öffnen des Dialogs, der Abdruck nach dem Schließen vom dann aktuellen Turnier. Die Erinnerung ans erneute Hochladen bleibt aus, bei der WDSF steht der alte Platz.
- **Auslösen:** Mehrplatzbetrieb: am einen Rechner den Dialog öffnen und senden, vor dem Schließen am anderen eine Wertung desselben Turniers ändern.
- **Fundstelle:** `src/app/verbandsaktionen.cpp:368`, `src/kern/auswertung.cpp:1346`; der Aufschub für Netzstände greift nur bei Dialogen aus einem Turnierfenster (`src/app/netzdialoge.cpp:365`), dieser Dialog gehört dem Hauptfenster (`src/app/hauptfenster.cpp:238`)
- **Beleg:** Im Kern ausgeführt: Plan mit Platz 1 für Nr. 11, danach Wertungen geändert (jetzt Platz 2), dann `merkeWdsfUpload(t, true)`: Der Vermerk entspricht dem neuen Stand, nicht dem gesendeten. Dass der Netzstand bei diesem Dialog sofort übernommen wird, ist gelesen.
- **Art:** ausgeführt
- **Vorschlag:** Den Abdruck beim Erstellen des Plans bilden und nach dem Senden genau diesen vermerken.

### Urteil
Ungeprüft veröffentlichen würde ich die Meldungen nicht: Ohne Ausfall stimmten sie in jedem nachgerechneten Fall, bei Disqualifikation und bei Aufgabe im ersten Tanz stehen falsche oder fehlende Plätze in der Datenbank.

### Gut
- 68 Zufallsturniere hochgeladen, aus den gesendeten Wertungen unabhängig nachgerechnet und zurückgelesen: alle 1.506 Plätze gleich dem Gesamtergebnis des Programms.
- Medientyp, Tanznamen, Wertungsart, Kennungen und Status stimmen für Paare, Einzelne und Teams mit `docs/schnittstelle-wdsf.md` überein.
- Was die WDSF nicht abbilden kann, wird vor dem Senden mit Grund gesperrt statt falsch gesendet.
- Vorhandene Tests bestanden: `tst_wdsf` 175, `tst_wdsfumbau` 37, `tst_esvwdsf` 10. Sie decken auch 429, Zeitüberschreitung und abgeschlossenen Wettbewerb ab.
- Token nur im Kopf und im Geheimspeicher, in der Aufzeichnung verdeckt; Schreibanfragen werden nicht aufgezeichnet, Dateien nur für den Nutzer lesbar, Löschung nach 7 Tagen (gelesen).

#### Abdeckung
| Wertungssystem oder Sonderfall | Ergebnis |
|---|---|
| Skating (Open Latein, Ten Dance), AJS 3.0 und AJS 24 (World Open), AJS 24 (WM) | stimmt, je 12 Turniere |
| Formation AJS 3.0 | stimmt, 8 Turniere |
| Solo Latein, Solo Standard, Solo mit einem Tanz, Synchro Duo und Trio, Rising Stars | stimmt, je ein Finale mit 5 Startern |
| PD World Open (Skating), PD WM (AJS 24) | stimmt, je ein Finale |
| ShowDance, Synchro- und Choreographic-Teams, Hip Hop, Disco, Smooth | gesperrt mit Grund |
| Salsa, Pro-Am | erste Runde lässt sich nicht anlegen, mit Grund |
| Rückzug in und zwischen Runden, im und vor dem Finale | stimmt; Ausnahme R5-WS-1 |
| Nicht angetreten, Freilose | stimmt |
| Disqualifikation | angenommen, Plätze falsch (R5-WS-2) |
| Wertungsrichter ausgefallen oder ersetzt, vor und mitten in der Runde | stimmt |
| Ohne MIN und ohne WDSF-Kennung, kyrillische, chinesische, griechische, arabische Namen | richtig geladen, beim zweiten Laden nicht verdoppelt (nicht gespeichert und neu geöffnet) |
| Startnummer doppelt oder 0, geänderter Status, fehlender Eintrag, neue Partnerin mit neuer Meldung | geladen; gemeldet werden doppelte Nummer, Rückzug, Disqualifikation, fehlender Eintrag und doppelte Person; Nummer 0 wird ohne Hinweis ersetzt |

### Nicht geprüft
- Echte WDSF: verboten. Ob sie Plätze mit Lücke ablehnt oder nachrechnet, ist offen.
- Team Match: mein Testaufbau hat die Runde nicht vollständig gewertet.
- Lift und Abzüge: keine eigenen Fälle gerechnet; Redance: laut Regeldatei seit 2026 entfallen.
- Abbruch zwischen zwei Aufrufen bei Offiziellen und der Dialogablauf am Bildschirm: nur gelesen.
- WDSF-Turnier zusammen mit der ESV: nur über den vorhandenen Test, keine eigenen Fälle.

### Nebenbei gesehen
- Führt die WDSF denselben Wertungsrichter unter zwei Buchstaben, kommt er zweimal ins Gericht. Der Ladebericht nennt nur abweichende Buchstaben, das Hochladen scheitert dann mit Meldung 8007.

## Prüfbericht AA: Abgleich der Ausgaben

#### R5-AA-1, P2: Die Webseiten „Alle Paare“ und „Nach Vereinen“ nennen ein disqualifiziertes Paar mit gewöhnlichem Platz, ohne Vermerk
- **Was passiert:** Bei einem WDSF-Turnier (Disqualifizierte erhalten den letzten Platz der Runde) steht auf paare.html und vereine.html nur „Platz 6.“; Ergebnisliste, Turnierseite, Monitor, Leitung und Video zeigen „6. D“, der Feed „DSQ“. Bei DTV-Turnieren steht beim disqualifizierten Paar an derselben Stelle gar nichts (weder Platz noch „disqualifiziert“).
- **Auslösen:** WDSF-Turnier, im Finale ein Paar disqualifizieren, Turnier abschließen, HTML exportieren, „Alle Paare A–Z“ öffnen.
- **Fundstelle:** `src/html/paareseite.cpp:141`
- **Beleg:** paare.txt: „Herr02, Max / Dame02, Mia · TSC Verein02  102 Testklasse A Latein Platz 6.“; turnier-1.txt: „102 Herr02 / Dame02   6. D  …  disqualifiziert“. Die Schleife prüft `z.status` nicht.
- **Art:** ausgeführt
- **Vorschlag:** In `ausRangliste` bei `Ergebnisstatus::Disqualifiziert` denselben Vermerk wie auf der Turnierseite anhängen.

#### R5-AA-2, P1: Ein gesperrtes Paar, das die Vorrunde überstanden hat, macht auf Webseiten, Feed und TV-Export das ganze Turnier zu „Ergebnis wird geprüft“, während Saalmonitor, Web-Schnittstelle und Video das Ergebnis zeigen
- **Was passiert:** Nach „Vorläufig sperren“ steht auf den Webseiten „abgeschlossen – Ergebnis wird geprüft“ ohne Sieger, der Feed liefert die Rangliste als „live“ statt „official“ (Runden als „start_list“), die TV-Daten haben leere Plätze. Saalmonitor („Endergebnis“), Web-Schnittstelle (`vollstaendig: true`) und Video-Siegerehrung zeigen dagegen die Plätze. Der Zustand bleibt, solange die Sperre gilt.
- **Auslösen:** Turnier mit Vorrunde, Zwischenrunde, Endrunde; ein Paar, das mindestens die Vorrunde überstanden hat, vorläufig sperren (während des Turniers oder nach „Turnier abschließen“); alle Ausgaben erzeugen. Geprüft mit dem 1., 5. und 8. Platz; beim in der Vorrunde ausgeschiedenen Paar tritt es nicht auf.
- **Fundstelle:** `src/html/seitenbau.cpp:454`, `src/feed/feed.cpp:143`, `src/tvexport/tvexport.cpp:86`
- **Beleg:** `folgefeldWarnung` ist auf dem vollständigen Turnier für jede Runde leer, auf der öffentlichen Fassung (`OeffentlicheFassung`, gesperrtes Paar aus den Runden entfernt) meldet sie „Veraltet: Nach einer Korrektur ergeben die Wertungen von ‚Vorrunde‘ ein anderes Starterfeld …“. `docs/html-export.md` sagt dagegen: das Paar steht auf keiner Seite, die Plätze der übrigen bleiben. Intern erscheint keine Warnung, die Turnierleitung sieht also nicht, warum nichts erscheint.
- **Art:** ausgeführt (Sperre über `vermerkeSperre` und `gleicheSperrenAb`, dieselben Aufrufe wie `src/app/sperrtext.cpp:109`)
- **Vorschlag:** Die Folgefeld-Prüfung in allen Ausgaben auf `t.voll` (ungekürztes Turnier) rechnen.

#### R5-AA-3, P3: Die gedruckte Siegerehrungsliste und die Urkunden weisen nicht darauf hin, dass ein Paar vorläufig gesperrt ist
- **Was passiert:** Nach Sperre des Siegers beginnt die Video-Siegerehrung bei Platz 2, die Siegerehrungsliste für die Moderation nennt weiter „1. Platz“ mit Namen, ohne Kennzeichen; auch die Urkunde wird ohne Hinweis erzeugt. Nur der Turnierbericht vermerkt „Vorläufig gesperrt“.
- **Auslösen:** Turnier abschließen, Sieger vorläufig sperren, Siegerehrungsliste und Urkunden drucken.
- **Fundstelle:** `src/druck/urkunden.cpp:271`, `src/druck/unterlagen.cpp:395`
- **Beleg:** siegerehrung_de: „1. | 101 | Max Herr01 / Mia Dame01“; Video „SIEG p=0“ beginnt mit „2.“. Der Druck ist in `src/kern/paarsperre.h` nicht unter den öffentlichen Ausgaben genannt, die Liste wird aber laut vorgelesen.
- **Art:** ausgeführt
- **Vorschlag:** Auf der Siegerehrungsliste das gesperrte Paar als „gesperrt, nicht aufrufen“ kennzeichnen.

#### R5-AA-4, P3: Der TV-Export gibt geteilte Plätze nur als erste Zahl aus, alle anderen Ausgaben als Bereich
- **Was passiert:** Bei geteiltem Platz 1 und 3 steht in data.csv „1, 1, 3, 3“, überall sonst „1.–2.“ und „3.–4.“.
- **Auslösen:** Endrunde mit Gleichstand, abschließen, TV-Export.
- **Fundstelle:** `src/tvexport/tvexport.h:19` (eine Spalte `rank`, geteilte Plätze nicht beschrieben)
- **Beleg:** data.csv: „101,1,…“ und „102,1,…“; Ergebnisliste: „1.–2. | 101“ und „1.–2. | 102“.
- **Art:** ausgeführt
- **Vorschlag:** Mit der Sendergrafik klären, ob der Bereich oder ein Gleichstandskennzeichen gebraucht wird, und das Verhalten beschreiben.

### Urteil
Im normalen Ablauf zeigen alle geprüften Ausgaben dieselben Plätze, Namen und Vereine; auseinander laufen sie vor allem bei der vorläufigen Sperre (R5-AA-2), außerdem beim Disqualifikationsvermerk auf den Paare-/Vereinsseiten (R5-AA-1) und in zwei Kleinigkeiten (R5-AA-3, R5-AA-4).

### Gut
Gleichstand (auch um Platz 1), Stichrunde, Disqualifikation, Aufgabe, weggelassener Tanz, Nachmeldung und Nichtantritt stehen in Druck, Fenstertabelle, HTML, Feed, Monitor, Tablet, Web, Video, TV-Export und ESV übereinstimmend (ESV-Platz beim disqualifizierten Paar weicht wie in `docs/schnittstelle-esv.md` beschrieben ab).
Gründe von Disqualifikation und Ausfall erscheinen nur im Turnierbericht und in der ESV-Datei.
Vor „Turnier abschließen“ geben öffentlicher Feed, HTML mit Standardoptionen, Web, TV-Export und Monitor keine Endrundenplätze heraus.

### Nicht geprüft
- Per Skript verglichen wurde der Platz (alle oben genannten Ausgaben) und je Runde die Menge der Weiterkommenden (Druckliste, HTML, Feed, Video). Starterzahl, Namen, Verein, Vermerke, Punkte, Kreuze und Rundennamen nur stichprobenweise; Turniername und Land nicht gesondert.
- Deckung Platz: DTV-Paare mit Gleichstand, Stichrunde, DQ (Vorrunde, Endrunde), Aufgabe, Nichtantritt, Sperre (während und nach dem Turnier), Nachmeldung/Abmeldung, weggelassener Tanz, direkte Endrunde; WDSF Skating mit DQ; WDSF AJS im Endzustand; kombiniertes Turnier im Endzustand mit DQ (eigene Plätze von Hand gegen die Ausgaben gehalten).
- Solo und Formation: nur ein Paarturnier mit anderer Starterart, kein eigener Solo- oder Formationsablauf.
- WDSF-Upload: ohne WDSF-Nummer und Zuordnung entstanden keine Teilnehmerzeilen.
- Duell-Finale, Jack & Jill, Sichtung, Hoffnungsrunde, Redance, Formationsfinale: keine passenden Testturniere gebaut. JMC und TAF sind zurückgestellt.
- Fenster: nur die Endrundentabelle, nicht Ablauf, Rundenreiter und Kurzzeilen des Partnerturniers.
- Englische Videotexte: das Prüfprogramm lädt keine Übersetzungen, daher nicht bewertet.
- Korrektur nach dem Abschluss nur als getauschte Wertungen im Grundfall.

### Nebenbei gesehen
- Ist eine Stichrunde um Platz 1 nötig, aber noch nicht angesetzt, zeigt die Video-Siegerehrung zwei Paare als „Sieger“, während Urkunden und Siegerehrungsliste gesperrt sind (so in `docs/videoausgabe.md` beschrieben).

## Bericht CH: Check-in-Helfer ohne Einweisung

#### R5-CH-1, P2: Im Arbeitsbereich „ein Turnier“ zeigt der Paar-Dialog nicht, dass das Paar noch in einem zweiten Turnier startet.
- **Was passiert:** Steht „Arbeitsbereich“ auf einem einzelnen Turnier, listet der Dialog nur dieses. „In allen gelisteten Turnieren anwesend“ und „Speichern“ melden das Paar nur dort an; im anderen Turnier bleibt es offen. Ein Hinweis auf das zweite Turnier erscheint höchstens indirekt im Startgeld-Block („Enthält auch Turniere außerhalb des Arbeitsbereichs“), also nur, wenn Startgeld eingetragen ist.
- **Auslösen:** `--demo`, Check-in, Arbeitsbereich „Turnier: Hauptgruppe B Standard“, Paar Nr. 11 öffnen (ist auch in Hauptgruppe C gemeldet). Dieser Bereich ist auch voreingestellt, wenn der Check-in aus einem Turnierfenster geöffnet wird (`hauptfenster.cpp:312`).
- **Fundstelle:** `src/app/paarcheckin.cpp:23`, `src/app/startgeld.cpp:369`
- **Beleg:** Dialogtabelle im Bereich B: 1 Zeile („Hauptgruppe B Standard, 14:30, 11, bisher offen“); bei „Alle Tage“ 2 Zeilen (C und B).
- **Art:** ausgeführt
- **Vorschlag:** Im Dialog eine Zeile „Auch gemeldet in: … (hier nicht angezeigt)“ zeigen, unabhängig vom Startgeld.

#### R5-CH-2, P3: Auf der Startseite ist der Weg zum Check-in nur ein kleiner grauer Verweis oder das Menü „Turnier“.
- **Was passiert:** Seitenleiste und Kopfband haben keinen Eintrag „Check-in“. Wer das Programm nicht kennt, muss „5 noch offen ›“ als anklickbar erkennen oder im Menü „Turnier“ suchen; die Seitenleiste bietet stattdessen „Starter“ und „Turnier öffnen“ an.
- **Auslösen:** `--demo`, Startseite „Übersicht“ bei 1200 x 800.
- **Fundstelle:** `src/app/uebersicht.cpp:879`, `src/app/hauptmenue.cpp:114`
- **Beleg:** Bild der Startseite: nur „Eingecheckt 9 von 14 5 noch offen ›“, kein Knopf.
- **Art:** ausgeführt
- **Vorschlag:** Am Turniertag einen sichtbaren Knopf „Check-in“ in Übersicht oder Seitenleiste zeigen.

#### R5-CH-3, P3: Wie viele Paare je Turnier fehlen, steht bei „Alle Tage“ oder einem Tag nur in der zugeklappten Auswahlliste.
- **Was passiert:** Das Kopfband zeigt nur die Summe („9 von 14 Meldungen anwesend · 12 Paare · 5 offen“). Die Zahl je Turnier sieht man erst beim Aufklappen von „Arbeitsbereich“; „Meldungen“ gegen „Paare“ muss man sich selbst erklären.
- **Auslösen:** `--demo`, Check-in öffnen.
- **Fundstelle:** `src/app/checkin.cpp` (`zeigeZahl`, `beschrifteBereiche`)
- **Beleg:** Auswahleinträge „… Hauptgruppe B Standard, 14:30 · 5 offen“, Kopfband nur Summe.
- **Art:** ausgeführt
- **Vorschlag:** Unter dem Kopfband je Turnier des Bereichs eine kurze Zeile „offen: n“ zeigen.

#### R5-CH-4, P3: Der Text bei „Nichts gefunden“ sagt nicht, wo ein neues Paar oder ein Partnerwechsel erfasst wird, und passt am Hauptrechner selbst nicht.
- **Was passiert:** „… geht zur Turnierleitung: Neue Paare und Stammdaten werden am Hauptrechner erfasst“ erscheint auch, wenn der Helfer am Hauptrechner sitzt; die Seite (vermutlich „Starter“) wird nicht genannt, vom Check-in führt kein Knopf dorthin.
- **Auslösen:** Im Check-in des Demo-Programms nach „Xyz“ suchen.
- **Fundstelle:** `src/app/checkintexte.cpp:285`
- **Beleg:** Ausgegebener Text wie zitiert.
- **Art:** ausgeführt
- **Vorschlag:** Am Hauptrechner den Ort nennen („Seite Starter, danach hier suchen“).

#### R5-CH-5, P3: Ein Tippfehler im Vereinsnamen findet nichts, ein Tippfehler im Nachnamen schon.
- **Was passiert:** „Bergr“ zeigt das Paar als ähnlichen Treffer, „Blau-Gld“ oder „Muserstadt“ ergeben „Nichts gefunden“.
- **Auslösen:** Im Check-in des Demo-Programms diese Eingaben tippen.
- **Fundstelle:** `src/kern/checkin.cpp:406` (`sucheZumCheckin`)
- **Beleg:** „Blau-Gld“ -> 0 Zeilen, „Muserstadt“ -> 0 Zeilen, „Bergr“ -> 1 Zeile mit Hinweis „Kein genauer Treffer“.
- **Art:** ausgeführt
- **Vorschlag:** Die Ähnlichkeitssuche auch auf Vereinswörter anwenden.

#### R5-CH-6, P3: Im Paar-Dialog stehen Fachbegriffe ohne Erklärung, und die Rückfrage zur Einstufung sagt nicht, wen man fragen soll.
- **Was passiert:** „Einstufung prüfen“, „mittanzender Sieger“, „Aufsteiger“, „Startbuch“ werden nicht erklärt. Beim Nachmelden eines B-Paars in die C-Klasse heißt es nur „Bisher in der Klasse B gemeldet, dieses Turnier ist Klasse C. Trotzdem nachmelden?“ (Vorgabe „Nein“, gut), ohne „Turnierleitung fragen“.
- **Auslösen:** Demo mit noch nicht begonnenem C-Turnier, Paar nur aus B öffnen, „Nachmelden“.
- **Fundstelle:** `src/app/checkin.cpp:431`, `src/app/checkin.cpp:510`
- **Beleg:** Meldung und Auswahleintrag „Hauptgruppe C Standard, 10:00 – Einstufung prüfen“ ausgelesen.
- **Art:** ausgeführt
- **Vorschlag:** „Im Zweifel die Turnierleitung fragen“ in die Rückfrage aufnehmen und die Besonderheiten im Tooltip erklären.

#### R5-CH-7, P3: Ein Helfer kann im Check-in ohne Rückfrage Regeln für die ganze Veranstaltung ändern.
- **Was passiert:** „Einstellungen …“ neben der Suche bietet „Nachmeldungen“ (nicht erlauben / erlauben) und „Einchecken bereits entschuldigter Paare erlauben“; laut Text gelten Änderungen sofort für die ganze Veranstaltung.
- **Auslösen:** Check-in, „Einstellungen …“.
- **Fundstelle:** `src/app/checkin.cpp` (`baueEinstellungen`)
- **Beleg:** Dialoginhalt ausgelesen: Auswahl, Haken, „Änderungen gelten sofort für die ganze Veranstaltung.“, „Schließen“.
- **Art:** ausgeführt (am Hauptrechner; der reine Check-in-Platz wurde nicht geprüft)
- **Vorschlag:** Den Knopf mit „Für die Turnierleitung“ kennzeichnen oder vor der Änderung rückfragen.

### Urteil
Ja, mit dem Check-in selbst würde ich ohne Einweisung arbeiten (Suche, Anmelden, Rücknahme über „offen“, Startgeld und Sperren nach Rundenbeginn sind verständlich), solange der Arbeitsbereich nicht auf nur einem Turnier steht.

### Gut
- Suche findet Vorname, Nachname, Verein, Startnummer, beide Namen in beliebiger Folge, Umlaut-Ersatz; ähnliche Namen werden als solche gekennzeichnet und nie von selbst geöffnet.
- Wer in einer begonnenen Runde steht, lässt sich nicht als fehlend speichern; die Meldung nennt den Weg über die Turnierleitung.
- Rücknahme einer Abmeldung („offen“, dann „anwesend“) und einer Nachmeldung ist beschrieben bzw. als Knopf vorhanden; Geldrücknahme verlangt Betrag und Grund.
- Mehrere Treffer oder doppelte Startnummern führen nicht zum versehentlichen Öffnen des ersten.

### Nicht geprüft
- Bedienung mit echter Maus und Tastatur in sichtbaren Fenstern (verboten); stattdessen Selbsttest-Teil „checkin“ (lief durch) und eigenes Prüfprogramm gegen die fertigen Objekte, offscreen. Englische Knöpfe („Cancel“) dort sind dem Prüfprogramm ohne Qt-Übersetzung geschuldet, kein Befund.
- Reiner Check-in-Platz im Netz, Terminal im Browser (kein Netz).
- Druckvorschau und Ausdruck der Startnummer.
- Ein abgeschlossenes Turnier am Check-in (Demo hat nur „Runden schon angelegt“).

### Nebenbei gesehen
- Am Hauptrechner bleibt neben dem Check-in das ganze Hauptfenster (Turniere, Wertungen, Ablage) bedienbar; abschotten lässt sich ein Helferplatz laut Menü nur über „Netzwerk > Diesen Rechner nur für den Check-in nutzen“.

#### R5-DB-1, P2: Das offene Fenster „Digi-Protokoll“ baut bei jedem neuen Eintrag die ganze Tabelle neu auf (je Eintrag 120 bis 200 ms)
- **Was passiert:** Jeder Eintrag (auch jeder Entwurf, also fast jedes Antippen eines Wertungsrichters) löst `fuelle()` aus: alle Einträge filtern, jede Zelle neu setzen, Spaltenbreiten neu messen (`ResizeToContents`), ans Ende rollen. Die Kosten sind schon bei 1.000 Zeilen hoch, also ab dem ersten Tag. Bei mehreren Eingaben je Sekunde steht die Oberfläche einen großen Teil der Zeit; Webserver und Digi-Dienst laufen nach dem Quelltext im selben Faden (nicht gemessen).
- **Auslösen:** „Digis einrichten …“ → Protokoll öffnen und offen lassen, während eine Runde gewertet wird.
- **Fundstelle:** `src/app/digiseite.cpp:151` (Verbindung), `:201-217` (`fuelle`), `:124` (`ResizeToContents`), `:810` (`show`, nicht modal)
- **Beleg:** Nachbau der Tabelle (gleiche Kopfeinstellungen und Füllschleife, offscreen, schneller Mac, ohne Filtern und Datumsformat): 1.000 Zeilen 121 ms je neuem Eintrag, 10.000 Zeilen 150 ms, 50.000 Zeilen 200 ms. Nicht am echten Dialog gemessen.
- **Art:** ausgeführt (Nachbau)
- **Vorschlag:** Nur neue Zeilen anhängen, Aktualisierungen bündeln und die Spaltenbreiten nur beim Öffnen messen.

#### R5-DB-2, P3: Die Warnung „Platte fast voll“ verschwindet, sobald das zweite Sicherungsziel nicht erreichbar ist
- **Was passiert:** Die Statuszeile zeigt die Platzwarnung nur, wenn `zweitFehler` leer ist. Ist der USB-Stick abgezogen oder voll, steht dort nur „zweites Ziel fehlt!“, die fast volle Hauptplatte wird nicht genannt. Die Warnung entsteht zudem nur nach einer Sicherung und nur für den Datenträger der Veranstaltungsdatei.
- **Auslösen:** Zweites Ziel eingerichtet, Stick ziehen, unter 500 MB frei auf der Platte, sichern.
- **Fundstelle:** `src/app/sicherungsanzeige.cpp:29-47`, `src/daten/sicherung.cpp:123`
- **Beleg:** `if (r.zweitFehler.isEmpty() && !r.platzWarnung.isEmpty())`, der `else`-Zweig wertet `platzWarnung` nicht aus; `plattenWarnung` wird sonst nur für die Fehlermeldung nach einem schon gescheiterten Schreiben benutzt (`src/daten/speicher.cpp:2730`).
- **Art:** gelesen
- **Vorschlag:** Platzwarnung unabhängig vom zweiten Ziel anzeigen und vorrangig behandeln.

#### R5-DB-3, P3: Saalmonitor und Webanzeigen bleiben nach einem einzelnen fehlgeschlagenen Abruf still auf dem alten Stand
- **Was passiert:** Auf „geaendert“ lädt die Seite einmal nach; scheitert dieser Abruf (WLAN-Aussetzer, 503), wird der Fehler verschluckt. Solange der WebSocket seinen Puls bekommt, erscheint kein Hinweis und es gibt keinen neuen Versuch. Nur Folgen mit Zeitplanbildschirm laden alle 30 s von selbst.
- **Auslösen:** Monitorfolge ohne Zeitplan; genau den Abruf nach der letzten Änderung einer Runde scheitern lassen.
- **Fundstelle:** `src/server/web/app.js:251-255`, `:540-549`
- **Beleg:** `lade().catch(() => {})` an allen Aufrufstellen; Wiederholung nur `if (folge.some((b) => b.art === "zeitplan"))`.
- **Art:** gelesen
- **Vorschlag:** Nach Fehlschlag erneut versuchen oder in größerem Abstand immer nachladen.

#### R5-DB-4, P3: Digi-Protokoll und Bögen wachsen im Arbeitsspeicher über die ganze Veranstaltung und liegen am Ende über den Speicherzielen aus arc42
- **Was passiert:** Jede Protokollzeile bleibt doppelt im Speicher (Rohzeile und JSON-Objekt), alle Bögen aller Runden bleiben ebenfalls; nichts wird ausgelagert, nach einem Neustart wird alles wieder geladen.
- **Auslösen:** Dreitägige Veranstaltung mit Digis.
- **Fundstelle:** `src/server/digiprotokoll.cpp` (`DigiProtokoll::merke`, `setzeDatei`), `src/server/digiablage.cpp` (`zustandAlsJson`)
- **Beleg:** `digiprobe`, 120 Runden mit 7 WR: 10 Entwürfe je WR 9.400 Zeilen, 102 MB; 60 Entwürfe je WR 51.000 Zeilen, 235 MB (Start 13 MB). Daraus rund 3,1 KB je Zeile und 0,5 MB je Runde. Hochrechnung für 50.000 bis 150.000 Zeilen (Untergrenze: 24 Paare, 7 WR, nur Kreuze; Obergrenze angenommen für mehr WR, größere Felder, Korrekturen): etwa 230 bis 540 MB allein für den Digi-Dienst, dazu rund 85 MB Grundbedarf. Q14 nennt 150 MB im Leerlauf, Q16 400 MB.
- **Art:** ausgeführt (gerafft)
- **Vorschlag:** Ältere Protokollzeilen nur in der Datei halten und im Speicher nicht doppelt ablegen.

#### R5-DB-5, P3: In der wiederholten Stunde der Herbstumstellung gilt eine ältere Sicherung als die neueste
- **Was passiert:** Sicherungsnamen tragen Ortszeit ohne Zeitverschiebung. Zwischen 2 und 3 Uhr nach dem Zurückstellen sortieren die neu geschriebenen Sicherungen hinter die aus der ersten Stunde; „letzte lesbare Sicherung“ liefert bis zu eine Stunde alten Stand.
- **Auslösen:** Am 31.10.2027 nach 3 Uhr Sommerzeit weiterarbeiten (Ball über Nacht).
- **Fundstelle:** `src/daten/sicherung.h:4-5` (Namensschema), `src/daten/sicherung.cpp` (`sicherungsliste`, `letzteLesbareSicherung`)
- **Beleg:** `tzprobe` mit `TZ=Europe/Berlin`: 11 von 60 Sicherungen waren nach dem Schreiben nicht die neueste, z. B. geschrieben `20271031-020000-000_zeit~2.json`, als neueste gemeldet `20271031-025500-000_zeit.json`. 28.3. und Jahreswechsel: 0 Fälle, keine eben geschriebene Datei fehlte.
- **Art:** ausgeführt
- **Vorschlag:** Im Namen UTC verwenden oder die Zeitverschiebung mitführen.

### Urteil
Das Programm hält nach diesen Läufen drei Tage ohne Neustart durch (unter Anzeigenlast kein stetiges Wachstum, der Speicher wächst mit der Digi-Wertung linear auf einige hundert MB), echt gelaufen sind aber höchstens 25 Minuten am Stück; störend ist das offene Digi-Protokollfenster.

### Gut
Webserver unter rund 600.000 Anfragen ohne stetiges Wachstum und ohne Lecks.
Sicherungen werden auch im zweiten Ziel ausgedünnt; Flugschreiber und Bildspeicher sind begrenzt.
Netz-Fristen und Browser-Sitzungen rechnen mit monotoner Uhr; zurückgestellte Uhr löscht keine Sicherungen.
Änderungsprotokoll im Mehrplatzbetrieb wird verdichtet; Digi-Suche tritt nach Netzwechsel neu bei.

### Nicht geprüft
Echter Ruhezustand, Bildschirmsperre, nachts abgeschaltetes Netz (Rechner darf nicht verändert werden).
Videoausgabe, Druck, Turnierfenster auf/zu und Mehrplatz-An/Abmeldungen über viele Durchläufe : aus Kostenrücksicht nicht gebaut (`--video-bedienen` deckt nur die Videofenster ab und braucht Bild für Bild Bedienung); nur die Dialoganlage per Suche gelesen.
Anzeigeseiten über Stunden in einem echten Browser (nur JavaScript gelesen); Digi-Geräte am echten Gerät.
Digi-An- und Abmeldungen unter Last (Last lief auf Anzeige-Wegen und WebSocket).
Zeitumstellung und Jahreswechsel nicht ausgeführt (nur Fristen im Quelltext gesichtet); volle Platte nur über Schreibrechte.
Länger als 25 Minuten echte Laufzeit. In Lauf 1 blieb das Lastwerkzeug nach 7 Minuten stehen (vermutlich gingen ihm die kurzlebigen Ports aus); Lauf 2 mit gedrosselter Last lief ohne einen Fehler durch.

### Nebenbei gesehen
Der HTTP-Server erlaubt 512 Verbindungen (256 je Adresse), die Vorgabe für offene Dateien eines Mac-Programms liegt bei 256 (`src/http/httpserver.h:100-101`); der Testserver erholt sich nach dem Schließen, ob währenddessen das Speichern im Programm scheitert, ist nicht nachgestellt.

### Messwerte

| Größe | Anfang | Ende | Lauf | Hochrechnung 3 Tage und Annahmen |
|---|---|---|---|---|
| Programm `--demo`, Speicher (footprint) | 82 MB | Lauf 1 84,1 MB, Lauf 2 76,4 MB | Lauf 1: 10 min echt, 229.000 Anfragen. Lauf 2: 25 min echt, 110.000 Anfragen samt WebSocket-Auf/Ab, 0 Fehler, 0 Lecks | Lauf 1 in zwei Schritten +1,8 MB unter Last; Lauf 2 von Minute 3 bis 25 zwischen 75,5 und 76,4 MB, seit Minute 16 konstant; kein Wachstum je Anfrage |
| Monitor-Testserver, Speicher | 15,1 MB | 14,3 MB | ebenso, 270.000 Anfragen | flach |
| `leaks` nach der Last (beide Prozesse) | | 0 Lecks | | |
| Dateien laut lsof (mit eingeblendeten Dateien) / Threads | 102 / 3 | 101 bis 112 / 3 (unter Last bis 122 / 4) | ebenso | Sockets nach der Last wieder freigegeben |
| Prozessor im Leerlauf | | 0,0 % | Stichprobe | |
| Digi-Dienst, Speicher | 13 MB | 235 MB | gerafft: 120 Runden, 7 WR, je 60 Entwürfe | 51.000 Protokollzeilen, linear; siehe R5-DB-4 |
| Entwurf annehmen | 0,86 ms | 0,84 ms | ebenso | bleibt gleich |
| `.digi` speichern | 1 ms | 24 ms | ebenso | 3,8 MB, linear, unkritisch |
| Abgabe annehmen | 5 bis 14 ms | 26 ms | ebenso | linear ab Runde 20, unkritisch |
| `.digiprotokoll` auf der Platte / Kette prüfen | 0,2 MB | 29 MB / 264 ms | ebenso | unkritisch |
| Sicherungen je Ziel (angelegt / liegen) | 483 / 119 | 1449 / 245 | gerafft über die Zeitparameter: 3 Tage 9–22 Uhr, 40 Runden und 35 Abschlüsse je Tag | Bei höchstens 8,4 MB je Datei (Messveranstaltung: 820 Starter, 105 Turniere) bis rund 2 GB je Ziel; dauerhaft wachsen nur Abschluss- und „Vor …“-Sicherungen |
| Sicherungsordner ohne Schreibrecht | | `ok=0` mit Klartextfehler | | |
| `--messlauf` (große Veranstaltung) | alle Schritte unter 300 ms | nicht wiederholt (neuer Prozess sagt nichts über die Laufzeit) | einmal echt | |
| Flugschreiber | | | gelesen | 3 MB je Kanal mit Rotation, 15 Läufe, 14 Tage |
| Angehaltener Server (SIGSTOP 20 s) | | antwortet danach sofort | echt | ersetzt keinen Ruhezustand |
| Offene Dateien erschöpft (`ulimit -n 64`, 100 stumme Verbindungen) | 7 Deskriptoren | 64, neue Anfragen abgewiesen; 3 s nach dem Schließen wieder 7 und Antwort 200 | einmal echt, Testserver | Server erholt sich von selbst |

## Fensterlayout bei wechselndem Inhalt (FL)

Geprüft auf macOS, Qt „offscreen“, ohne Fensterverwalter, Bildschirm 1280 x 720 (logische Schrift 96/110/120/144 dpi, deutsch und englisch), mit einem eigenen Prüfprogramm unter w/FL, das die fertigen Objektdateien bindet. Stil von Windows und macOS-Fensterrahmen sind damit nicht geprüft.

#### R5-FL-1, P2: Auf der Seite „Zeitplan“ wird die Statusmeldung neben der Überschrift zu einer schmalen Spalte gequetscht und bei großer Schrift abgeschnitten.
- **Was passiert:** Die umbrechende Beschriftung teilt sich die Kopfzeile mit fünf Knöpfen und bekommt nur den Rest (rund 90 bis 210 Punkte); schon bei 110 dpi (etwa Windows-Schriftbreite) steht „Veröffentlicht am …“ neunzeilig da und drückt Tabelle und Vorrat zusammen, bei großer Schrift fehlen Zeilen.
- **Auslösen:** 1280 x 680, Seite „Zeitplan“; Beispielveranstaltung wie `--demo` mit leerem Zeitplan, Schrift 144 dpi (229 hoch, 242 nötig); Veranstaltung vom heutigen Tag mit leerem Zeitplan (längerer Text mit „Turniertag: …“): 120 dpi 242 statt 288, 144 dpi 229 statt 374.
- **Fundstelle:** `src/app/zeitplanseite.cpp:139-163` (Kopfzeile als QHBoxLayout), `:646-648` (setText + setWordWrap)
- **Beleg:** `STAND 96x229 noetig 242` (demo, 144 de); `STAND 93x242 noetig 288` (120 de) und `96x229 noetig 374` (144 de) am Turniertag; Bilder w/FL/b/zp120de/001.png, w/FL/b/zp110/002.png
- **Art:** ausgeführt
- **Vorschlag:** Die Statusmeldung in eine eigene Zeile unter die Überschrift setzen.

#### R5-FL-2, P2: Wird ein veröffentlichter Zeitplan geändert, macht die neue Statusmeldung das Hauptfenster bei großer Schrift breiter als den Bildschirm.
- **Was passiert:** Aus „Veröffentlicht am …“ wird „Geändert seit der Veröffentlichung …“; die Mindestbreite springt von 1277 auf 1302 Punkte, rechts ragt das Fenster über 1280 hinaus, und in der geschrumpften Seitenleiste sind die Turniernamen nicht mehr zu lesen (gleiche Ursache wie R5-FL-1: starre Kopfzeile).
- **Auslösen:** 1280 x 720, Schrift 144 dpi, deutsch, Turniertag-Demo mit veröffentlichtem Plan, eine Position gegenüber der Veröffentlichung verschoben, Seite „Zeitplan“.
- **Fundstelle:** `src/app/zeitplanseite.cpp:139-163`, `:646-648`
- **Beleg:** unverändert `min 1277x608`, geändert `1302x680 min 1302x608` (w/FL/g144.log); Seitenleiste im Bild w/FL/b/zpx/002.png (gleicher Zustand „Geändert seit“)
- **Art:** ausgeführt
- **Vorschlag:** Wie R5-FL-1; zusätzlich die Knöpfe der Kopfzeile in eine `Umbruchzeile` legen.

#### R5-FL-3, P3: Das Fenster „Serienwertung“ ist bei großer Schrift höher als der Bildschirm.
- **Was passiert:** Die Mindesthöhe der Serienwertung ist 707 Punkte, nutzbar sind auf 1280 x 720 rund 680; die unterste Knopfzeile (Öffnen, Speichern, Drucken, Schließen) liegt dann unter dem Bildschirmrand, ohne Rollbalken.
- **Auslösen:** Bildschirm 1280 x 720, Schrift 144 dpi, Serienwertung öffnen.
- **Fundstelle:** `src/app/serienfenster.cpp:221-225` (Aufbau ohne `rollbar`, `resize(1080, 760)`)
- **Beleg:** `#002 Serien 1080x716 min 998x707` (144 dpi, de); auch nach Verkleinern auf 680 bleibt das Fenster 707 hoch; bei 120 dpi passt es (min 599)
- **Art:** ausgeführt
- **Vorschlag:** Den Inhalt in `rollbar()` legen und die Knopfzeile außerhalb lassen.

#### R5-FL-4, P3: In der Videosteuerung wird die Überschrift über dem Sendebild rechts mitten im Wort abgeschnitten.
- **Was passiert:** „Output off, rehearsal: nothing“ endet als „… rehearsal: nothi“, ohne Auslassungspunkte (nur eine Sprechblase ist gesetzt); mit längeren Titeln („Auf Sendung: …, noch 5 s (1920×1080)“) fehlt entsprechend mehr.
- **Auslösen:** Videosteuerung, englisch, Schrift 144 dpi, 1280 x 720.
- **Fundstelle:** `src/app/videofenster.cpp:3229-3237`
- **Beleg:** Messung `QLabel(Output off, rehearsal: nothing) 240<264`, Bild w/FL/b/e144/126.png; deutsch bei 96 dpi passt der Text
- **Art:** ausgeführt
- **Vorschlag:** `Kurztext` statt `QLabel` für `m_sendetitel` verwenden.

#### R5-FL-5, P2: Der Vorlagen-Editor der Videoausgabe ist bei großer Schrift höher als der Bildschirm, „Übernehmen und schließen“ und „Abbrechen“ liegen außerhalb.
- **Was passiert:** Die Mindesthöhe ist 778 Punkte bei nutzbaren 680 (Bildschirm 720); die Knopfzeile unten liegt unter dem Bildschirmrand und ist ohne Rollbalken nicht erreichbar, die sechs Vorlagenknöpfe links sind zudem gequetscht (26 statt 36).
- **Auslösen:** 1280 x 720, Schrift 144 dpi (deutsch oder englisch), Videosteuerung → Vorlagen bearbeiten.
- **Fundstelle:** `src/app/videoeditor.cpp:511` (linke und mittlere Spalte ohne `rollbar`), `:585` und `:597` (feste Mindesthöhen)
- **Beleg:** `#001 Videoeditor 1264x778 min 958x778` (de), `min 886x778` (en); bei 120 dpi min 658, passt; Bild w/FL/b/ve_144/001.png (Knöpfe bei y = 735 bis 768)
- **Art:** ausgeführt
- **Vorschlag:** Linke und mittlere Spalte in `rollbar()` legen, die Knopfzeile außerhalb lassen.

#### R5-FL-6, P3: Bei 144 dpi sind das Turnierfenster 6 Punkte zu hoch und die Layout-Designer in breiterer Schrift 53 Punkte zu breit; die eigene Layoutprüfung schlägt auf dem Mac fehl.
- **Was passiert:** Das Turnierfenster braucht mindestens 686 statt 680 Punkte Höhe, Urkunden- und Startnummerndesigner brauchen in breiterer Schrift 1333 statt 1280 Punkte Breite.
- **Auslösen:** `TANZTURNIER_SELBSTTEST_TEIL=layout`, Bildschirm 1280 x 720 mit logicalDpi 144, deutsch.
- **Fundstelle:** `src/app/CMakeLists.txt:549` (`if(UNIX AND NOT APPLE)`: app_layout_* läuft auf dem Mac nicht), `src/app/layoutselbsttest.cpp`
- **Beleg:** `rc=1 fehler=17 ok=81` bei 144 dpi (96 dpi: 0 Fehler), u. a. `Urkundendesigner, breitere Schrift … mindestens 1333 x 444`, `Turnierfenster … mindestens 1105 x 686`; ein Teil der 17 Meldungen sind Symbolknöpfe (32 < 44), die im Bild heil aussehen
- **Art:** ausgeführt
- **Vorschlag:** Die beiden Mindestmaße nachziehen und die Prüfung auch auf dem Mac registrieren oder dort bewusst ausnehmen.

#### R5-FL-7, P2: Im Fenster „KI-Assistent“ werden bei großer Schrift alle Texte rechts abgeschnitten, sobald der Assistent erlaubt wird.
- **Was passiert:** Nach dem Haken bei „KI-Assistent erlauben“ braucht der Inhalt 722 Punkte, zu sehen sind 632; der waagerechte Rollbalken ist abgeschaltet, Datenschutzhinweis und Erklärungen zu den Rechten enden mitten im Wort, erst Ziehen am Fensterrand hilft.
- **Auslösen:** Hilfe → KI-Assistent einrichten, Schrift 144 dpi (deutsch 722, englisch 706 Punkte), Haken „KI-Assistent erlauben“ setzen.
- **Fundstelle:** `src/app/assistentdialog.cpp:93-101` (`resize(660, 560)`, `ScrollBarAlwaysOff`), `:408-412` (beim Anpassen nur die Höhe)
- **Beleg:** `ROLL-BREIT Inhalt 722 Sicht 632`, Bild w/FL/b/s_144de/010.png; bei 110 und 120 dpi kein Abschnitt
- **Art:** ausgeführt
- **Vorschlag:** Nach dem Aufklappen auch die Breite auf die Mindestbreite des Inhalts setzen (`setMinimumWidth`).

#### R5-FL-8, P3: Im HTML-Export sind bei großer Schrift die Einträge der schmalen Auswahlfelder abgeschnitten.
- **Was passiert:** Im Feld „Scope“ steht „One competitior“ statt „One competition“, im Farbschema „Custom colour“ ohne Rest; keine Auslassungspunkte, keine Sprechblase.
- **Auslösen:** Ergebnisse als Webseiten exportieren, englisch, Schrift 144 dpi.
- **Fundstelle:** `src/app/exportdialoge.cpp` (Auswahlfelder „Umfang“ und „Farbschema“ im Reiter Export)
- **Beleg:** Bilder w/FL/se1.png (Fenster 87) und w/FL/se_d2.png (Fenster 176), Qt-Stil offscreen; native Stile nicht geprüft
- **Art:** ausgeführt
- **Vorschlag:** `setSizeAdjustPolicy(QComboBox::AdjustToContents)` für beide Felder.

### Urteil
Mit Einschränkungen: Dialoge, Rückfragen, Seiten und der geführte Turnierablauf bleiben bei üblicher Schrift in den durchlaufenen Zuständen heil; Schwachstellen sind die Kopfzeile des Zeitplans und bei großer Schrift einzelne zu hohe, zu breite oder rechts abgeschnittene Fenster.

### Gut
- Turnierablauf mit 8, 24, 30 und 90 Startern, vor und zurück: nichts überdeckt oder unerreichbar, lange Vereinsnamen gekürzt; alle 15 Turniere der Turniertag-Demo ohne Befund.
- Ablaufdialoge und Rückfragen mit langen Namen und Eingaben (Einzel, Formation, WDSF; 96 dpi de, 144 dpi en) passen auf 1280 x 720, Paarnamen in Listen mit Auslassungspunkten.
- Netz-, Problem-, Update-Dialog und Freigabefrage bleiben auch bei 144 dpi heil; lange Warnkästen rollen.

### Nicht geprüft
- Windows- und macOS-Stil am echten Bildschirm, Fensterverwalter, maximierte Fenster, dunkles Schema, Tippen Zeichen für Zeichen (alles offscreen auf macOS).
- Kreuze umsetzen, Solotänze, Beschluss, Relegation, Nachrücken, Entscheidungs- und Abwägungsfragen, AJS-Ausfallfrage: der nötige Turnierzustand entstand in meinen Durchläufen nicht. Verwarnung (nur TAF, zurückgestellt). Netzstatus, Online-Tool, Update-Download und laufende Netzverbindung (brauchen Dienste). Zeitplanposition bei großer Schrift (mein Prüfprogramm stürzte beim Aufbau ab).
- Die Ablaufdialoge nicht eigens bei 144 dpi deutsch; WDSF-Turnier nur bis zum AJS-Halbfinale (mein Ablauf bestätigt die AJS-Eingabe nicht).
- Geprüft außerdem: Nachmelden, Rückzug, Ausfall/Disqualifikation, nicht angetreten, Wertungsrichter-Ausfall und -Gruppen, Schritt- und Trickbegrenzung, Startfolge, Tanzfolge, Tanz weglassen, Redance, Hoffnungsrunde, Stichrunde, Aufstellungen, AJS; Hauptfensterseiten, Turnierfenster, Check-in, Druck-, Export-, ESV-/WDSF-, Serien-, Liga- und Videofenster.

### Nebenbei gesehen
- WDSF-Dialoge rufen beim Öffnen sofort den Server ab (im Lauf durch die Sandbox gesperrt, nichts erreicht).
- Englische Oberfläche zeigt deutsche Reste: „… Wertung noch nicht vollständig eingegeben.“ im Stichrunden-Dialog, „obere (TS/CP)“ bei den Wertungsrichter-Gruppen.

#### R5-KW-1, P0: Ein neu angelegtes Paar erbt die Zahlung eines gelöschten Paares und steht als bezahlt da
- **Was passiert:** Beim Löschen eines Starters bleiben seine Buchungen stehen. Die nächste Starter-Nummer ist „größte + 1“. War der gelöschte Starter der mit der höchsten Nummer, bekommt das nächste neue Paar (z. B. eine Nachmeldung) dieselbe Nummer und damit das Geld: offen 0,00 €, Quittung auf seinen Namen über eine Zahlung, die es nie geleistet hat.
- **Auslösen:** Zuletzt angelegtes Paar kassieren (19,99 € bar), Seite „Starter“ → löschen (Rückfrage mit Ja; sie nennt keine Zahlung), neues Paar anlegen und melden.
- **Fundstelle:** `src/kern/stammdaten.cpp:190` (entferneStarter lässt `zahlungen` stehen), `src/kern/stammdaten.h:19` (naechsteId), `src/app/stammseiten.cpp:2070` (Rückfrage ohne Zahlungen), `src/app/ablaufseite.cpp:3707`
- **Beleg:** Eigenes Programm gegen die Bibliotheken: `entferneStarter(3)=1`, `neuer Starter id=3`, `neues Paar Delta: soll=19,99 € bezahlt=19,99 € offen=0,00 €`; Quittung „Delta“: `1 | 13.03.2027 10:00 | bar | 19,99 €`, offen 0,00 €. Kassenbuch: Delta Soll offen 19,99 €, Programm offen 0,00 €.
- **Art:** ausgeführt
- **Vorschlag:** Starter mit Buchungen nicht löschen lassen (erst erstatten) und Starter-Nummern nie wiederverwenden.

#### R5-KW-2, P1: Nach dem Löschen eines Paares mit Zahlung lässt sich das Geld nicht mehr zurückbuchen und es gibt keine Quittung mehr
- **Was passiert:** Die Buchung bleibt als Überzahlung eines „(Starter 3 gelöscht)“ in der Kasse. Eine Rücknahme wird abgelehnt, die Quittung verweigert. Wird das Geld bar zurückgegeben, fehlt es abends in der Kassette und lässt sich nicht verbuchen. Die Löschrückfrage erwähnt die Zahlung nicht.
- **Auslösen:** Paar mit Zahlung löschen, danach die Rücknahme buchen.
- **Fundstelle:** `src/kern/startgeld.cpp` bucheZahlung (Prüfung `starterVorhanden` auch für Rücknahmen), `src/app/stammseiten.cpp:2070`
- **Beleg:** `Ruecknahme danach: 'Der Starter ist nicht (mehr) in der Starterliste.'`; Abrechnung danach: Soll 48,32 €, bezahlt 19,99 €, überzahlt 19,99 €. Dass ein gelöschtes Paar im Übersichtsfenster nicht geöffnet werden kann, ist gelesen (`oeffneStarter` bricht ohne Starter ab).
- **Art:** ausgeführt
- **Vorschlag:** Beim Löschen Buchungen prüfen und die Erstattung erzwingen, Rücknahmen auch für gelöschte Starter zulassen.

#### R5-KW-3, P2: „Turnier löschen“ nennt die bezahlten Startgelder nicht
- **Was passiert:** Die Rückfrage spricht nur von wegfallenden Meldungen. Danach stehen die bezahlten Beträge dieses Turniers als Überzahlung da; wer erstatten muss, erfährt es nur aus der Übersicht. Geld geht dabei nicht aus den Büchern.
- **Auslösen:** Zwei Paare für T2 bezahlt, T2 löschen.
- **Fundstelle:** `src/app/einstellungsseiten.cpp:316` (Rückfragetext), `src/kern/stammdaten.cpp:316`
- **Beleg:** vorher überzahlt 0,00 €, nach dem Löschen überzahlt 39,98 €, Kasse unverändert 52,48 €. Rückfragetext gelesen.
- **Art:** ausgeführt
- **Vorschlag:** In der Rückfrage Anzahl der Paare und Summe nennen, die danach zu erstatten ist.

#### R5-KW-4, P2: Beim Nachtragen nach Hauptrechnerwechsel fallen Zahlung und Rücknahme verschiedener Tage und Kassen stillschweigend weg
- **Was passiert:** Fehlen beide im neuen Stand und haben sie dieselbe Zahlart, gelten sie als „hebt sich auf“ und kommen nicht in die Prüfliste. Die Gesamtsumme stimmt, aber je Tag und je Kasse fehlt in der ersten die Einnahme und in der zweiten die Auszahlung; beide Buchungen sind im Journal nicht mehr vorhanden.
- **Auslösen:** Zahlung 20 € an K1 am 13.03., Erstattung 20 € an K2 am 14.03., danach gilt am Hauptrechner eine ältere Fassung ohne beide.
- **Fundstelle:** `src/kern/startgeld.cpp:250-277` (nichtNachzutragen), `src/app/netzvergleich.cpp:308`
- **Beleg:** `nicht nachzutragen: 2 von 2`. Kassenkassette K1 +20,00 €, K2 −20,00 €; Programm danach je 0,00 €. Die Wirkung in der Oberfläche ist gelesen.
- **Art:** ausgeführt
- **Vorschlag:** Nur weglassen, wenn auch Buchungstag und Kasse gleich sind, sonst beide zum Nachtragen anbieten.

#### R5-KW-5, P2: Nach „Sicherung wiederherstellen“ sind spätere Zahlungen aus den Büchern, die Liste dazu steht nur in der Rückfrage
- **Was passiert:** Die Rückfrage nennt je fehlender Buchung Name und Betrag (ohne Zeit, Zahlart, Kasse). Danach gibt es am Einzelplatz keine Nachtragsliste; man müsste die Sicherung „vor dem Wiederherstellen“ öffnen und abschreiben, beim Neubuchen mit heutigem Datum.
- **Auslösen:** Sicherung anlegen, kassieren, Sicherung wiederherstellen.
- **Fundstelle:** `src/app/sicherungsdialog.cpp:292-330`, `src/daten/sicherung.cpp:542` (fehlendeZahlungen)
- **Beleg:** Eigenes Programm mit `legeSicherungAn`/`stelleSicherungWiederHer`: vorher 4 Buchungen, 80,49 €; Rückfrage `Buchung fehlt in der Sicherung: Formation Probe A, 25,50 €`; danach Datei mit 3 Buchungen, 54,99 € (Kassenkassette +25,50 € ohne Buchung); Vor-Sicherung enthält 4. Dass es am Einzelplatz keine Nachtragsliste gibt, ist gelesen.
- **Art:** ausgeführt
- **Vorschlag:** Beim Wiederherstellen die Buchungen behalten (sie werden ohnehin nur angehängt) oder zum Nachtragen mit Originaldaten anbieten.

#### R5-KW-6, P2: Für den Tagesabschluss fehlt die Summe je Kasse und Tag
- **Was passiert:** Die Abrechnung hat „je Tag“ und „je Kasse“ getrennt. Bei zwei Tagen und zwei Kassen steht nirgends, was Kasse K1 am 14.03. bar in der Kassette haben muss; man muss das Journal von Hand addieren. Das Übersichtsfenster zeigt weder Tag noch Kasse.
- **Auslösen:** An zwei Tagen an zwei Plätzen kassieren, Abrechnung drucken.
- **Fundstelle:** `src/druck/startgeldlisten.cpp:380-387`, `src/kern/startgeld.cpp` nimmZahlung
- **Beleg:** Abschnitte „Einnahmen je Tag“ (13.03. 35,83 €, 14.03. 25,00 €) und „Einnahmen je Kasse“ (K1 35,83 €, K2 25,00 €), keine Kreuzung.
- **Art:** ausgeführt
- **Vorschlag:** Eine Tabelle Tag × Kasse mit Zahlarten ergänzen.

#### R5-KW-7, P3: „Je Verein“ geht nicht auf, sobald ein Paar überzahlt hat
- **Was passiert:** Soll minus bezahlt ist nicht gleich offen, eine Spalte „überzahlt“ fehlt.
- **Auslösen:** Im selben Verein ein Paar überzahlen, ein anderes offen lassen.
- **Fundstelle:** `src/druck/startgeldlisten.cpp` startgeldJeVerein, `src/kern/startgeld.h` StartgeldVerein
- **Beleg:** `TC Muster | 3 | 68,31 € | 60,83 € | 12,49 €`; 68,31 − 60,83 = 7,48, gezeigt 12,49 (Differenz 5,01 € Überzahlung).
- **Art:** ausgeführt
- **Vorschlag:** Spalte „überzahlt“ ergänzen.

#### R5-KW-8, P3: Lücken im Beleg: keine fortlaufende Belegnummer, keine zahlende Person, kein Grund bei der Zahlung, keine Sammelquittung je Verein
- **Was passiert:** Die Quittung nummeriert nur je Paar (#1, #2) und nennt eine UUID. Zahlt ein Verein oder eine dritte Person für mehrere Paare, lässt sich das weder buchen noch bescheinigen; ein Vermerk ist nur bei der Rücknahme möglich. Es gibt keine Sammelzahlung je Verein.
- **Auslösen:** Für zwei Paare eines Vereins zusammen kassieren und eine Quittung verlangen.
- **Fundstelle:** `src/druck/startgeldlisten.cpp` startgeldquittung, `src/app/startgeld.cpp` buche (neueZahlung ohne Vermerk)
- **Beleg:** Quittungsabschnitte im Lauf: Starter, Verein, Startnummer, Meldungen, Buchungen, Kennung, Stand; kein Zahlender, keine veranstaltungsweite Nummer.
- **Art:** ausgeführt
- **Vorschlag:** Laufende Belegnummer je Veranstaltung, Feld „gezahlt von/Vermerk“ und Sammelbuchung mit gemeinsamem Beleg.

#### R5-KW-9, P3: Eine beschädigte Buchung in der Datei wird teils ohne Meldung verworfen oder als bar gelesen
- **Was passiert:** Hat eine Buchung `starter` 0 (oder keine Kennung, Betrag 0), fehlt sie nach dem Öffnen kommentarlos und beim nächsten Speichern endgültig. Eine unbekannte Zahlart wird zu „bar“. Nur bei falschem Betragstyp kommt eine Meldung.
- **Auslösen:** Veranstaltungsdatei von Hand verändern und öffnen (nur bei beschädigter Datei).
- **Fundstelle:** `src/daten/speicher.cpp:1756-1762` und `:2646`
- **Beleg:** `starter 0: ok=1 Buchungen=1 Summe=15,83 €` (vorher 2 Buchungen, 35,83 €), ohne Fehlertext; `art unbekannt: ok=1`, Art „bar“.
- **Art:** ausgeführt
- **Vorschlag:** Wie beim Betrag als beschädigt melden.

#### R5-KW-10, P3: Auf der Quittung eines abgemeldeten Paares fehlt die Startnummer
- **Was passiert:** Gerade beim Erstattungsfall steht „Startnummer:“ leer, obwohl die Zeile darunter die Nummer nennt; Überzahlungsliste und Journal bauen die Nummer mit derselben Funktion.
- **Auslösen:** Paar mit Zahlung abmelden, Quittung öffnen.
- **Fundstelle:** `src/druck/startgeldlisten.cpp` startnummernVon (abgemeldete Meldungen ausgenommen)
- **Beleg:** `Startnummer:` (leer), darunter `Solo | 2 | abgemeldet | 0,00 €`, überzahlt 4,99 €.
- **Art:** ausgeführt
- **Vorschlag:** Wenn keine aktive Meldung bleibt, die Nummern der abgemeldeten zeigen.

#### R5-KW-11, P3: Im Reiter „Startgeld“ lässt sich die Gebühr nach Zahlungen ohne Rückfrage und ohne Spur ändern
- **Was passiert:** Der Sammeldialog fragt nach, wenn schon bezahlt ist; der Reiter eines Turniers nicht. Ein leer geräumtes Feld setzt die Gebühr still auf 0. Paare werden dadurch offen oder überzahlt, und die Quittung zeigt nur das neue Soll.
- **Auslösen:** Kassieren, dann im Turnier das Startgeld ändern oder das Feld leeren.
- **Fundstelle:** `src/app/seiten.cpp:1701-1721` (startgeldUebernehmen)
- **Beleg:** `t->startgeld = *gebuehr;` ohne Rückfrage und Vermerk; `leseBetrag("")` ergibt 0 (ausgeführt), der Dialogablauf ist gelesen.
- **Art:** gelesen
- **Vorschlag:** Dieselbe Rückfrage wie im Sammeldialog stellen und die Änderung vermerken.

### Urteil
Im normalen Ablauf stimmen alle Summen auf den Cent, aber nach dem Löschen eines Paares mit Zahlung stimmt die Kasse am Abend nicht mehr verlässlich (R5-KW-1, R5-KW-2).

### Gut
Kassenbuch A (krumme Beträge, Teil-/Überzahlung, Nachmeldung): Soll 68,31 / bezahlt 60,83 / offen 12,49 / überzahlt 5,01 € = Programm, Quittung und Abrechnung, Abweichung 0. B (Paar löschen): siehe R5-KW-1/2. C (Turnier löschen): Kasse 52,48 € unverändert, Abweichung 0. D (Nachtrag): je Kasse ±20,00 € Abweichung, R5-KW-4. E (kombiniert, lösen, Partner/führendes löschen) und F (Formation, Solo, Teilerstattung bar auf Überweisung): Soll 84,49 / Kasse 54,99 / bar 46,00 / Überweisung 8,99 € = Programm, Abweichung 0. G (Wiederherstellen): −25,50 €, R5-KW-5.
Betragseingabe „12,5“, „12.50“, „0“, leer richtig; Buchungen werden nur angehängt, Rücknahme mit Pflichtgrund; zweites Enter bucht nicht; tst_startgeld 43/0, tst_checkin 24/0, tst_checkinseiten 32/0, tst_startgeldzuweisung 22/0, Zahlungsfälle tst_netzbetrieb 13/0, Selbsttest-Teile checkin, netz, kombiniert ohne Fehler.

### Nicht geprüft
Klicken in der sichtbaren Oberfläche (Dialoge über Selbsttest und Quelltext). Gezeichnete Ausdrucke (Dokumentinhalt als Daten geprüft, Seitenbild nicht). Echter Mehrrechnerbetrieb über das Hallennetz und Hauptrechnerersatz mit zwei Geräten (nur vorhandene Tests). Gleichzeitiges Kassieren an zwei Plätzen bucht laut arc42 beides und warnt; nicht als Befund gewertet.

### Nebenbei gesehen
Ein aus „12,50“ mit geschütztem Leerzeichen vor dem € kopierter Betrag wird abgelehnt.

#### R5-MP-1, P1: Die Urkunde schneidet Paarnamen schon bei gewöhnlicher Länge mit „…“ ab
- **Was passiert:** Der Name steht einzeilig in 20 pt und wird rechts gekürzt. Beim zweiten Namen fehlt dann der Nachname zum Teil, bei langen Namen fehlt die Partnerin ganz. Es gibt keine Meldung; nur wer in der Vorschau jedes Blatt ansieht, bemerkt es. P1 statt P2, weil schon übliche Namen betroffen sind, Urkunden stapelweise gedruckt werden und dem Paar ein Teil des Namens fehlt.
- **Auslösen:** Paar „Christopher Baumgartner / Katharina Westermann“ (46 Zeichen), Urkunden mit der Standarddarstellung erzeugen.
- **Fundstelle:** `src/druck/urkunden.cpp:790` (Namensfeld, 20 pt), `src/druck/zeichnen.cpp:1261-1262` (`elidedText`); der Zähler `gekuerzteTexte` wird in `src/app` nirgends ausgewertet und zählt diesen Weg nicht
- **Beleg:** PDF-Text: „Christopher Baumgartner / Katharina Wester…“; „Alexander-Konstantin Baumgartner-Schönfel…“. „Maximilian Schneider / Alexandra Zimmermann“ (43 Zeichen) passt noch. `docs/namenskuerzung.md` sagt, Urkunden zeigen den vollen Namen.
- **Art:** ausgeführt
- **Vorschlag:** Im Namensfeld die Schrift verkleinern oder auf zwei Zeilen umbrechen, nie kürzen, mit einem Test für lange Paarnamen.

#### R5-MP-2, P2: Siegerehrungsliste und Ergebnisliste kürzen lange Namen und Vereine, die angesagt werden müssen
- **Was passiert:** Nach drei Zeilen steht „Viktoria-Charlotte Wiedemann-L…“ bzw. „Niederhochstadt-Oberur…“. Der Moderator kann den Namen vom Blatt nicht vollständig vorlesen.
- **Auslösen:** Zwei Doppelnamen je Partner („Alexander-Konstantin Baumgartner-Schönfeld / Viktoria-Charlotte Wiedemann-Lautenbach“), Siegerehrungsliste oder Ergebnisliste drucken (Spalte LTV vorhanden).
- **Fundstelle:** `src/druck/zeichnen.cpp:158` und `:397`
- **Beleg:** PDF-Text der Siegerehrungsliste: „Alexander-Konstantin / Baumgartner-Schönfeld / / Viktoria-Charlotte Wiedemann-L…“. Die Vorstellungsliste zeigt dieselben Paarnamen vollständig, kürzt aber sehr lange Vereinsnamen.
- **Art:** ausgeführt
- **Vorschlag:** In Moderationslisten Namen und Vereine unbegrenzt umbrechen.

#### R5-MP-3, P2: In der Endrunde und vor der Siegerehrung sagt der Saalmonitor nicht, welches Turnier läuft
- **Was passiert:** Ein laufendes Turnier erscheint nur mit gespeicherter Auslosung oder mit Qualifizierten. Eine Endrunde braucht keine Auslosung; in der Wertung ohne Auslosung, beim Check-in und beim Endrundenergebnis gibt es keinen Bildschirm dazu. Läuft nur dieses Turnier, bleibt die leere Tafel mit Veranstaltungstitel und Uhr; sonst laufen nur Ergebnisse früherer Turniere.
- **Auslösen:** Turnier auf „läuft“, Schritt Wertung, Endrunde ohne Auslosung, und die Monitorfolge mit der Vorgabe (ohne Zeitplan) bilden.
- **Fundstelle:** `src/server/monitorfolge.cpp`, `laufendeBildschirme` und `auslosungsBildschirme`; `src/kern/ablaufhindernis.cpp:293` („Keine Auslosung nötig“)
- **Beleg:** Demo-Turniertag, „Hauptgruppe C Latein“ auf Endrunde in der Wertung gestellt (6 Paare, keine Auslosung): Folge leer. „Adult Standard“ im Halbfinale ohne Auslosung: ebenfalls leer. Dass vor der Siegerehrung nichts erscheint, ist laut `docs/saalmonitor.md` gewollt (kein Ergebnis); es fehlt aber auch der Hinweis, welches Turnier läuft. Abhilfe heute nur mit dem Parameter `listen=…,zeitplan` und gepflegtem Zeitplan (Vorgabe: aus). Die Einzelseite `/monitor?turnier=` zeigt beim laufenden Turnier „Startliste“ ohne Runde (gelesen, `app.js`, `seiteMonitor`).
- **Art:** ausgeführt
- **Vorschlag:** Für jedes laufende Turnier ohne andere Liste einen Bildschirm „Turnier, Runde läuft“ mit den Startnummern der Runde zeigen (ohne Ergebnisse).

#### R5-MP-4, P2: Im Webexport sind zwei gleich benannte Turniere verschiedener Turnierform nicht zu unterscheiden
- **Was passiert:** Übersicht, Paar- und Vereinsverzeichnis, Zeitplan, Brotkrumen und Seitentitel zeigen zweimal „Adult Latein“ (WDSF World Open und WDSF World Championship). Der Saalmonitor hängt in diesem Fall die Turnierform an, der Export nicht.
- **Auslösen:** `--demo-turniertag` speichern und als Webseiten exportieren; `index.html`, `zeitplan.html`, `turnier-10.html`, `turnier-14.html` ansehen.
- **Fundstelle:** `src/html/seitenbau.cpp:174-175` (nimmt `t.titel` unverändert); Gegenstück `src/server/monitorfolge.cpp`, `turnierTitel(v, t)`
- **Beleg:** Beide Dateien haben `<title>Adult Latein – Test: Demo-Turniertag`; in der Übersicht „10:00 Adult Latein abgeschlossen“ und „18:56 Adult Latein noch nicht begonnen“. Die Turnierform steht erst auf der Turnierseite.
- **Art:** ausgeführt
- **Vorschlag:** Auch im Export `turnierTitel(v, t)` verwenden.

#### R5-MP-5, P3: Ein paar lange Namen verkleinern die ganze Monitorliste auf aus der Ferne schwer lesbare Schrift
- **Was passiert:** Die Seite behält acht Zeilen je Bildschirm und schrumpft die Schrift, bis alles passt. Bei 1280×720 fällt die Listenschrift von etwa 35 auf etwa 21 Pixel.
- **Auslösen:** Ergebnisbildschirm mit Doppelnamen und langem Verein rendern (Chrome ohne Fenster, Daten aus `monitorJson`).
- **Fundstelle:** `src/server/web/app.js`, `seiteRotation`, Schleife um `--groesse`; `src/server/monitorfolge.h`, `kZeilenNamen`
- **Beleg:** Bildschirmfotos: mit kurzen Namen gut lesbar, mit langen Namen alle Zeilen zweizeilig und klein.
- **Art:** ausgeführt
- **Vorschlag:** Unter einer Mindestgröße weniger Zeilen je Bildschirm nehmen oder die Kurzformen aus `namensform.h` benutzen.

#### R5-MP-6, P3: „Nationen und Vereine“ zählt fehlende Nationen als Nation
- **Was passiert:** Bei Paaren ohne Nationenangabe steht eine Zeile „–“ und darunter „9 Paare aus 1 Nationen.“, ein Satz, den man so nicht ansagen kann.
- **Auslösen:** `--druck-beispiele`, `nationen-vereine.pdf` (DTV-Turnier).
- **Fundstelle:** `src/druck/listen.cpp:2460-2474`
- **Beleg:** „– 9 / 9 Paare aus 1 Nationen.“
- **Art:** ausgeführt
- **Vorschlag:** Den Nationenteil weglassen, wenn keine Nation erfasst ist, und die Einzahl beachten.

### Urteil
Mit Einschränkungen: Monitor und Export halten Ergebnisse bis zum Abschluss zuverlässig zurück, aber vor dem Druck der Urkunden und Siegerehrungslisten muss jemand auf abgeschnittene Namen achten.

### Gut
Vor dem Abschluss kein Sieger und keine Tanzplätze auf Monitor und Export; Finalisten nach Startnummer sortiert.
Webseiten in Handybreite gut lesbar, Erklärtexte zum Skating verständlich, keine toten Links; Vermerke im Export sind allgemein gehalten (keine Gründe, gelesen).
Siegerehrungsliste von hinten nach vorn, bei Kombination je Turnier, bei WDSF mit Nation.
Monitor mit normalen Namen und Startnummernraster groß und kontrastreich.
Sonderzeichen (Ł, Á, Ř, ß) in Web, Druck und Monitor sauber.

### Nicht geprüft
arc42 und Abnahmedokument nur gezielt nach Fundstellen durchsucht, nicht vollständig gelesen.
Oberfläche des Programms (Exportdialog, Druckvorschau): nur über Beispielausgaben und eigenes Prüfprogramm gegen die fertigen Bibliotheken.
Laufender Webserver mit WebSocket und Seitenwechsel: Monitor nur als statische Seite mit echten Daten der Monitorfolge gerendert.
Lesbarkeit an echtem Bildschirm in 15 m: nur aus Schriftgrößen abgeschätzt.
Videoausgabe, TV-Export, eigenes Web-Layout, Hochladen, Formations- und Sichtungsansichten im Detail.

### Nebenbei gesehen
In den PDFs aus `--druck-beispiele` steht in der Fußzeile „nach (nicht geladen)“ und im Turnierbericht „Regelwerk: , Revision 1“; vermutlich nur die Beispieldaten.

## Prüfbericht PF: Protokollführer an der Wertungserfassung

#### R5-PF-1, P1: Ein schon übernommener Kreuzzettel lässt sich durch bloßes Tippen ändern; ein Kreuztausch verfälscht das Ergebnis ohne jeden Hinweis
- **Was passiert:** Blättert man zum Gegenlesen mit Bild auf zurück, nimmt der übernommene Zettel jede Ziffer an (Marke im ersten Feld, auch Rücktaste/Entf). Werden zwei Felder gegenläufig geändert (Kreuz bei Nr. 112 weg, bei Nr. 113 dazu), bleiben Haken, Zettelleiste und Spaltenzahl gleich, es entsteht kein Vermerk und „Auswertung anzeigen“ geht ohne Rückfrage weiter. Ändert nur eine Taste die Summe, erscheinen „⚠ B“, „11 von 12“ und eine graue Zeile, „Weiter“ bleibt aber aktiv.
- **Auslösen:** Vorrunde 16 Paare, alle 5 Zettel übernehmen; Bild auf bis Zettel B; elfmal Pfeil ab; „0“, „1“; Weiter.
- **Fundstelle:** `src/app/zetteltabelle.cpp:84`, `src/app/ablaufseite.cpp:5700`
- **Beleg:** „WR B Tanz0: 112=0 113=1, vermerke=0“, haken=1, weiter()=1, Schritt Qualifikation. Einzeltaste: Spaltensummen „12 12 12 12 12“ zu „11 12 12 12 12“, weiter()=1. Dass dabei kein Ton kommt, ist aus dem Code gelesen. In der Endrunde fällt eine verirrte Ziffer als doppelter Platz auf und sperrt „Weiter“ (weiter()=0).
- **Art:** ausgeführt
- **Vorschlag:** Einen übernommenen Zettel erst nach einer bewussten Freigabetaste ändern lassen oder die erste Änderung mit Ton und Meldung „Zettel B war übernommen“ quittieren.

#### R5-PF-2, P2: Die Warnung „Starterfeld passt nach einer Korrektur nicht mehr“ fehlt im Schritt Qualifikation, dort wird die nächste Runde ohne Rückfrage angelegt
- **Was passiert:** Nach einer Korrektur der Vorrunde (jetzt 113 statt 112 weiter) steht die Warnung beim Werten der Zwischenrunde. Im folgenden Schritt Qualifikation ist sie weg; „Endrunde anlegen“ läuft auf dem falschen Feld ohne Rückfrage durch. Die Turnierleitung soll entscheiden, sieht den Anlass an der Entscheidungsstelle aber nicht.
- **Auslösen:** 24 Paare, Vorrunde beenden, Zwischenrunde anlegen; Vorrunde korrigieren (Platz 12 und 13 tauschen); Zwischenrunde erfassen; Weiter; „Endrunde anlegen“.
- **Fundstelle:** `src/kern/ablaufhinweise.cpp:476`
- **Beleg:** Bildschirm Qualifikation ohne jeden Hinweis auf das Starterfeld; weiter()=1, keine Rückfrage, Runde 2 angelegt. Die Bedingung nennt nur die Schritte Wertung und Endrundenergebnis.
- **Art:** ausgeführt
- **Vorschlag:** Den Hinweis auch in Rundenermittlung und Qualifikation der Folgerunde zeigen.

#### R5-PF-3, P3: Der Bildschirmzettel steht gegenüber dem Papier gedreht, und die Summenzeile des Papiers hat kein Gegenstück
- **Was passiert:** Der gedruckte Kreuzzettel führt die Paare als Spalten und die Tänze als Zeilen, mit einer Zeile „Summe“ je Paar. Am Bildschirm sind Paare Zeilen und Tänze Spalten; es gibt nur Kreuzzahlen je Tanz („12 von 12“), keine Summe je Paar. Die Tippfolge stimmt, beim Gegenlesen muss man aber umdenken und kann die Summenzeile nicht abhaken.
- **Auslösen:** `--druck-beispiele`, `wr-zettel-kreuzrunde.pdf` neben die Erfassung legen.
- **Fundstelle:** `src/app/zetteltabelle.h:18`
- **Beleg:** PDF Seite 1: Kopfzeile „Nr. 11 12 13 …“, Zeilen „Langsamer Walzer … Quickstep, Summe“.
- **Art:** ausgeführt
- **Vorschlag:** Eine Summenspalte je Paar in der Zetteltabelle zeigen.

#### R5-PF-4, P3: Die Schnelleingabe nimmt bei einer zweimal getippten Startnummer das Kreuz ohne Meldung zurück
- **Was passiert:** Dieselbe Nummer ein zweites Mal entfernt das Kreuz (so gewollt), die Standzeile zeigt aber weiter nur die Tastenhilfe. Bei doppelt diktierter Nummer fällt es erst am Ende über die Kreuzzahl auf, ohne die Nummer zu nennen.
- **Auslösen:** „Einzelkreuze nach jedem Tanz“; 101 Eingabe, 101 Eingabe.
- **Fundstelle:** `src/app/tanzmaske.cpp:1053`
- **Beleg:** „nach 101: 101“, „nach 101 erneut:“ (leer), Standzeile unverändert; doppelte 105: „11 Kreuze statt 12“.
- **Art:** ausgeführt
- **Vorschlag:** „Kreuz bei Nr. 101 zurückgenommen“ in der Standzeile melden.

### Urteil
Mit Einschränkungen: Tastaturführung, Fehlerhalte und Wiedereinstieg tragen, aber auf übernommenen Kreuzzetteln muss ich beim Zurückblättern die Finger stillhalten.

### Gut
- Ein Tastendruck je Feld in Zettelfolge (Blöcke zu 15), dann Eingabe: Endrunde 6 Paare 31, Kreuzrunde 16 Paare/5 Tänze 81 Tasten je Zettel, beim Abschreiben das Minimum.
- Falsche Kreuzzahl, doppelter Platz (sperrt „Weiter“), fremde Startnummer und unmögliche Summe werden sofort genannt; Gegenlese über „12 von 12“ je Tanz, Zettelleiste und Ausdruck „Wertungen der Runde“.
- Reiterwechsel hält das Feld, neu geöffnetes Fenster meldet „weiter bei Nr. …, Tanz“; Speichern beim Tippen spätestens nach etwa 2 s (gelesen).
- Korrektur nach Abschluss: je Feld ein Vermerk; vor dem Neuanlegen der Folgerunde Rückfrage mit Zahl der Wertungen, die gelöscht werden; „Zurück“ führt wieder zur Zettelansicht.

### Nicht geprüft
- Echte Tastatur und echtes macOS-Fenster (Alt+Buchstabe, Fokus nach Systemdialogen): nur offscreen mit erzeugten Tastenereignissen; Alt+Kennung gar nicht, Pfeil und Tab nur am Rande.
- Platzmasken nach jedem Tanz (verdeckt, offen), zweistellige Plätze, nicht angetretene oder ausgeschiedene Paare, Zettelfolge bei mehreren Gruppen selbst am Papier (der Selbsttest „erfassung“ lief mit Exit 0 und prüft die Folge für 16 bis 76 Paare).
- Abgelehnter Wert (Chairperson-Freigabe, Nur-Ansicht) während des Tippens, AJS- und Formationsmasken, Digi, Netzbetrieb.
- Absturz oder Stromausfall während des Tippens.

### Nebenbei gesehen
- Beispielausdruck WR-Zettel, Fußzeile: „nach (nicht gelad…“ statt einer Regelwerksfassung.

## Bericht TL (Turnierleiter)

#### R5-TL-1, P2: Im Ablauf lässt sich eine schon getanzte und gewertete Runde neu auslosen, die Rückfrage sagt davon nichts
- **Was passiert:** Vorrunde vollständig gewertet (5 von 5 Zetteln), Endrunde angelegt und teilweise gewertet; über „‹ Zurück“ zur Rundenermittlung der Vorrunde steht „Neu auslosen …“ bereit. Die Rückfrage nennt nur „bereits gedruckte Zettel und Listen werden ungültig“, nicht dass die Runde getanzt ist. Nach dem Bestätigen steht eine andere Gruppeneinteilung da als die getanzte; die alte ist weg.
- **Auslösen:** Turnier mit 12 Paaren, Vorrunde werten, Endrunde anlegen, zweimal bis viermal „‹ Zurück“ bis Vorrunde/Rundenermittlung, „Neu auslosen …“, bestätigen.
- **Fundstelle:** `src/app/ablaufseite.cpp:4324` (`AblaufSeite::lose`, prüft keine erfassten Wertungen); Gegenstück `src/app/runden.cpp:1044` („eine getanzte Runde wird nicht neu ausgelost“)
- **Beleg:** Ausgeführt: Gruppe 1 Langsamer Walzer vorher 11 15 18 19 …, nachher 12 14 17 18 20 22, bei 5/5 erfassten Zetteln der Vorrunde.
- **Art:** ausgeführt
- **Vorschlag:** Bei Runden mit erfassten Wertungen nicht neu losen (oder die Rückfrage deutlich „Diese Runde ist schon gewertet“ nennen und einen Vermerk im Turnierbericht schreiben).

#### R5-TL-2, P3: In der Turnierliste links brechen Turniernamen mitten im Wort ab („Hauptgru / D / Standarc“)
- **Was passiert:** Sobald die Liste „Turniere“ einen Rollbalken hat, stehen die Namen auf drei Zeilen zerhackt, der letzte Buchstabe ist abgeschnitten; bei Einträgen mit Uhrzeit und Zähler bleibt noch weniger Platz. Man muss zweimal lesen, welches Turnier gemeint ist.
- **Auslösen:** Beispieldaten, „Neues Turnier“, Seite Turnier › Wertungsrichter, Fensterbreite 1022 × 760.
- **Fundstelle:** Hauptfenster, Seitenleiste „Turniere“ (`src/app/seitenleiste.cpp:75`, `Namensumbruch`)
- **Beleg:** Bildschirmfoto der offscreen laufenden Oberfläche: „Hauptgru / B / Standarc | 14:30 · 0/5“. Auf echtem Bildschirm mit anderer Schrift nicht geprüft.
- **Art:** ausgeführt
- **Vorschlag:** Nur an Wortgrenzen umbrechen und sonst mit „…“ kürzen oder die Leiste etwas breiter machen.

#### R5-TL-3, P3: Rückfrage beim Herausnehmen eines Wertungsrichters spricht eine Wertungsrichterin mit „ihn“ und „Seine“ an
- **Was passiert:** „C Sabine Ostermann wird aus dem Wertungsgericht genommen. Die laufende Runde wird ohne ihn zu Ende gewertet; erfasst ist von ihm dort noch nichts.“ Ebenso „A Petra Lindner … Seine Wertungen … werden gestrichen“.
- **Auslösen:** „Sonderfall …“ › „Wertungsrichter: Ausfall / Tausch …“, Wertungsrichterin wählen, Haken „Auch in der laufenden Runde …“, „Ausfall eintragen“.
- **Fundstelle:** `src/app/gerichtstext.cpp:104`, `src/app/ablaufseite.cpp:6566`
- **Beleg:** Wortlaut wie oben aus der laufenden Oberfläche.
- **Art:** ausgeführt
- **Vorschlag:** Neutral formulieren („ohne diese Wertungen“, „die dort erfassten Wertungen“).

#### R5-TL-4, P3: Rückfragen bei mehreren offenen Turnierfenstern nennen das Turnier nicht
- **Was passiert:** „Neu auslosen: <Runde>“, „Storniert wird: Vorrunde, Endrunde“, „Die folgende Runde samt 56 erfasster Wertungen wird gelöscht“ sagen nicht, zu welchem Turnier sie gehören; die Meldung ist anwendungsweit modal und auf dem Mac kein Blatt am Turnierfenster.
- **Auslösen:** Zwei Turnierfenster offen, in einem „Runde stornieren …“ oder „Neu auslosen …“.
- **Fundstelle:** `src/app/systemmeldung.cpp:85` (`Qt::Sheet` aus, `ApplicationModal`), `src/app/ablaufseite.cpp:4325`
- **Beleg:** Wortlaute aus der laufenden Oberfläche; `box.setWindowFlag(Qt::Sheet, false); … box.setWindowModality(Qt::ApplicationModal);`. Lage der echten Mac-Meldung nicht gesehen.
- **Art:** gelesen
- **Vorschlag:** Den Turniernamen in die Überschrift jeder Rückfrage aus einem Turnierfenster setzen.

### Urteil
Ja, ich würde damit arbeiten: Der Ablauf führt Schritt für Schritt mit dem Weiter-Knopf unten rechts, die durchgespielten Fehlgriffe ließen sich abfangen oder zurücknehmen; nur das Neulosen einer schon getanzten Runde sollte nicht so leicht gehen.

### Gut
- Nächste Runde in drei bis vier Klicks; Zettel rein per Tastatur mit ⌘Eingabe.
- Richter- und Paarausfall samt erfasster Kreuze zurückgenommen und wieder da; Abschluss mit Begründung und Wiederöffnen gehen.
- Korrigierte Vorrunde: vor dem Ersetzen der Endrunde kommt eine Rückfrage mit Zahl der Wertungen.
- Spätes Paar vor der ersten Wertung: „In die Runde aufnehmen …“, die anderen behalten ihre Gruppen (laut Rückfrage).
- Gruppenzahl ändern lost nicht neu; Drucksymbol öffnet erst die Vorschau (`src/app/ablaufseite.cpp:3106`, gelesen).

### Nicht geprüft
- Echter Bildschirm: keine sichtbaren Fenster erlaubt; bedient offscreen mit eigenem Treiber aus den Programmobjekten, daher Fensterlage, Schriften und Blattdialoge ungeprüft.
- Beispielveranstaltung vom 19.12.2026 läuft unter TSO 2026; 2027er Abläufe nicht durchgespielt (die Beispieldaten bestimmen die Fassung über ihr Datum, ein 2027er Turnier wurde nicht angelegt).
- Urkunden und Siegerehrungsliste inhaltlich, Nachmeldung eines nicht gemeldeten Paars, „Nicht angetreten“: nicht durchgespielt, Schwerpunkt lag auf Rücknahmen und Auslosung.
- Digis, Netzbetrieb, Formation, WDSF: außerhalb des Blickwinkels.
- Selbsttest und Testprogramme: nicht zusätzlich gestartet, stattdessen Oberfläche direkt bedient.
- Wenn im gewerteten Fall ein spätes Paar doch tanzen soll: Der Hinweis nennt nur das Verwerfen, der Weg steht in `docs/hilfe-turniertag.md`; nicht durchgespielt.

### Nebenbei gesehen
- Beim offenen Turnier heißt es „Pause mindestens 10 Minuten“ mit F I 6.5.1.4; im TSO-2027-Text gilt die Stelle für vom DTV vergebene Turniere (Fassung 2026 nicht nachgeprüft).

#### R5-TV-1, P2: Bei „Ausgeschiedene“ steht der erreichte Platz als kleinste Zeile unter dem Verein
- **Was passiert:** Das Auge findet groß die Startnummer, dann Name und Verein; der Platz – der Anlass der Tafel – steht rechts außen in 28 px als zweite Zeile unter dem Verein (auf 640×360 etwa 9 px) und liest sich wie ein Zusatz zum Verein.
- **Auslösen:** Videoausgabe, Vorrunde mit angelegter Folgerunde, „Ausgeschiedene“ (bzw. `--video-beispiele`, Bild `08-ausgeschiedene.png`).
- **Fundstelle:** `src/app/videoszene_einteilung.cpp:414` (Platz nach `rechtsUnten`), `src/app/videozeichnen.cpp:921` (`listenverein`, Unterzeile 28 px, mindestens 24)
- **Beleg:** `08-ausgeschiedene.png`: „Tanzsportclub Am See“ groß, darunter klein „Platz 7“; in „Ergebnis“ steht der Platz dagegen groß im linken Feld.
- **Art:** ausgeführt
- **Vorschlag:** Platz („7.“, „8.–9.“) wie beim Ergebnis in das linke Feld setzen und die Startnummer daneben stellen oder weglassen.

#### R5-TV-2, P3: Der Zwischenstand nach Skating sagt nicht, dass die kleinste Summe führt
- **Was passiert:** Die Tafel zeigt Startnummern (an der Stelle, wo sonst Plätze stehen), Zahlen je Tanz und „Summe“ mit dem kleinsten Wert oben; die Kopfzeile nennt nur „Plätze je Tanz“. Ein Laie kann 5 gegenüber 23 nicht deuten und 11/13/12 für eine Rangangabe halten. „Wertung“ erklärt die Zählweise, der Zwischenstand nicht.
- **Auslösen:** Endrunde mit offenem letzten Tanz, „Zwischenstand“.
- **Fundstelle:** `src/app/videoszene_stand.cpp:608`
- **Beleg:** `19-zwischenstand.png`: „Hauptgruppe C Standard · Endrunde · Plätze je Tanz“, gegenüber `14-wertung.png`: „Niedrigste Summe gewinnt, …“.
- **Art:** ausgeführt
- **Vorschlag:** Untertitel „Plätze je Tanz · niedrigste Summe führt“.

#### R5-TV-3, P3: Das Podest schneidet lange Vereinsnamen mit „…“ ab, obwohl die Karte Platz für eine zweite Zeile hätte
- **Was passiert:** Bei einem Verein mit 60 Zeichen stehen auf allen drei Karten abgeschnittene Vereine; die Listen brechen lange Vereinsnamen auf zwei Zeilen um.
- **Auslösen:** `--video-pruefstand`: `neu`, `lage` „lange Namen“, `freigabe` an, `waehle` „Podest“, `bild`.
- **Fundstelle:** `src/app/videozeichnen.cpp:1310` (`podestkarte`: eine Zeile, mindestens 26 px)
- **Beleg:** Antwort des Prüfstands: `gekuerzt` enthält dreimal „Tanzsportgemeinschaft Blau-Weiß-Rot Beispielstadt-Nord e. V.“. Im neu gezeichneten Bild steht auf jeder Karte „Tanzsportgemeinschaft Blau-Weiß-Rot …“ mit rund 60 px freier Fläche darunter; ebenso in `wdsf-grandslam-podest-lang.png`.
- **Art:** ausgeführt
- **Vorschlag:** Den Verein wie in `listenverein` an der Wortgrenze auf zwei Zeilen umbrechen.

#### R5-TV-4, P3: Im DTV-Satz wird der Verein in der Bauchbinde sehr klein und am Ende abgeschnitten, obwohl der Balken darüber doppelt so breit ist
- **Was passiert:** Die Vereinszeile ist nur 620 px breit (Namenszeile 1240 px) und darf bis 21 px schrumpfen; bei 60 Zeichen steht sie in 24 px, ein noch längerer Name (76 Zeichen) endet im Bild mit „…“ bei rund 21 px (auf 640×360 etwa 7 px). Die WDSF-Sätze zeigen denselben Verein ganz.
- **Auslösen:** Vorlage „DTV“, „Paar“ mit langem Vereinsnamen.
- **Fundstelle:** `src/app/assets/videosaetze/erzeugen.py:276` (Feldbreite), `:74` (kleinste Größe) und `src/app/assets/videosaetze/dtv/*.json` (paar, „Unterzeile“: `groesse` 34, `kleinste` 21, `b` 620)
- **Beleg:** `dtv-paar-lang.png`: „Tanzsportgemeinschaft Schwarz-Weiß Oberhausen-Rheinhausen im TSV 1899 …“; Prüfstand mit `satz:dtv` und „lange Namen“: Unterzeile 24 px.
- **Art:** ausgeführt
- **Vorschlag:** Die Balkengrafik ist fest, deshalb für lange Vereine zwei Zeilen oder den Kurznamen verwenden, bevor verkleinert und abgeschnitten wird.

#### R5-TV-5, P3: Die Selbstprüfung der Videobilder (`--video-beispiele`) schlägt wegen zweier veralteter Erwartungen fehl
- **Was passiert:** Der Lauf endet mit Code 1, obwohl laut `docs/videoausgabe.md` 0 „alles in Ordnung“ heißt; ein echter Fehler in diesen Bildern fiele zwischen den stehenden Fehlmeldungen nicht mehr auf.
- **Auslösen:** `tanzturnier --video-beispiele <Ordner>`.
- **Fundstelle:** `src/app/videozeichnen.cpp:3412` (erwartet Rang 2, 3 …; `src/app/videoszene_stand.cpp:247` vergibt ab Platz 2 den neutralen Rang), `src/app/videozeichnen.cpp:3821` (erwartet „6.“, die Szene liefert „6. D“)
- **Beleg:** Ausgabe: „FEHLER: Zwischenstandprobe Ergebnis nach Tanz: Plätze wie in der Auswertung“ und „FEHLER: Wertungsprobe WDSF-Disqualifikation steht auf dem letzten Platz …“; eigenes Prüfprogramm mit geladenem Regelwerk zeigt als letzte Zeile „6. D“.
- **Art:** ausgeführt
- **Vorschlag:** Beide Erwartungen an das heutige Verhalten anpassen und den Lauf in ctest aufnehmen.

### Urteil
Mit Einschränkungen ja: Im Auslieferungszustand würde ich so auf Sendung gehen (Noten: Informationsgehalt 8, weil die Kernfragen beantwortet werden und nur Rang und Zählweise stellenweise unklar sind; Darstellung 7, ruhiges Paket mit sauberem Sicherheitsrand, aber kleine Nebenzeilen; Effekte 7, kurze Wisch- und Klappbewegungen mit Zweck, nur an Bildbögen beurteilt; Fahren 8, Sperren und Rücknahme auf Sendung hielten im Prüfstand, ab Werk geht ein Knopfdruck aber direkt auf Sendung).

### Gut
- Sperren im Prüfstand mit laufender Ausgabe ohne Freigabe: in fünf Lagen ging nichts auf Sendung, die Fernsteuerung antwortete mit 409; Korrekturen nahmen betroffene Ergebnisbilder weg.
- Sicherheitsrand 96 px seitlich, 64 px oben und unten (Auslieferungszustand), keine key-nahen Töne; Bauchbinden decken 6,5 bis 14 % des Bilds.
- Kontrast berechnet: Weiß auf dem Balken 7,4 bis 14,4, dunkle Ziffern auf Gold, Silber, Bronze 7,3 / 9,1 / 5,0.
- Beim Paarwechsel bleibt der Balken stehen, der Sieger hebt sich ab (Bildbögen); das Podest steigt laut Code vom dritten zum ersten Platz.

### Nicht geprüft
- Bewegung im laufenden Bild (nur 12-Bilder-Bögen und Doku), Bildtakt bei 50 Hz, Rechenlast; Dauern nicht vollständig gegen den Code nachgerechnet.
- SDI, NDI, OMT, Browserquelle, Bedienseite, Automatik, abgezogener Ausgabebildschirm.
- Bedienung mit Maus im Steuerfenster (nur die Fotos der Beispielausgabe), Vorlageneditor, `tests/behave` nicht ausgeführt.

### Nebenbei gesehen
- Drei „Zeichenwegprobe“-Fehler desselben Laufs unter offscreen auf dem Mac (einmal ausgeführt, nicht untersucht).
- Die Medaillenfelder unterscheiden sich fast nur im Farbton (Helligkeitskontrast untereinander 1,2 bis 1,8); die Platzziffer steht aber immer dabei.

## UX aus der Turnierpraxis

#### R5-UX-1, P2: Druckdialog der Endrunde bietet Auslosungslisten gesperrt an und verlangt eine Auslosung auf einer „Runden-Seite“ (unklar)
- **Was passiert:** In einer DTV-Endrunde, die keine Auslosung braucht, stehen „Rundenauslosung nach Gruppen“ und „… nach Paaren“ ausgegraut mit „Für die Runde liegt keine Auslosung vor (auf der Runden-Seite auslosen oder eine externe Auslosung übernehmen)“. Das Turnierfenster hat im Schritt dieser Runde kein „Auslosen“, und eine Seite „Runden“ gibt es nach der ersten Runde nicht (Reiter heißen „Vorrunde“, „Endrunde“). Wer das liest, glaubt, er habe die Auslosung vergessen.
- **Auslösen:** Turnier mit Endrunde, „Drucken …“, Runde „Endrunde“ wählen.
- **Fundstelle:** `src/druck/listen.cpp:653`
- **Beleg:** Bildschirmfoto `oberflaeche-druckdialog-endrunde.png` (beide Zeilen mit diesem Text); `oberflaeche-ablauf-7-runde-1-auslosung.png` (Endrunde ohne Auslosen-Knopf).
- **Art:** ausgeführt
- **Vorschlag:** In Endrunden ohne Auslosung die beiden Zeilen ausblenden (oder „In der Endrunde wird nicht ausgelost“) und den Verweis „Runden-Seite“ durch den Reiternamen der Runde ersetzen.

#### R5-UX-2, P2: Ein Klick auf das Häkchen „Abweichende Zahl … genehmigt“ im Abschluss nimmt die Genehmigung ohne Rückfrage zurück (Gewohnheit)
- **Was passiert:** Das Häkchen sieht wie eine Statusanzeige aus. Abwählen widerruft sofort und schreibt den Widerruf in den Turnierbericht; erneutes Anhaken verlangt „Genehmigt durch, am“ neu.
- **Auslösen:** Turnierende eines Turniers mit genehmigter Wertungsrichterzahl, Häkchen anklicken.
- **Fundstelle:** `src/app/ablaufseite.cpp:2225-2238`, `src/kern/ablaufgericht.cpp:361`
- **Beleg:** Vor dem Abschluss ist das Häkchen frei (`berichtsangabeErlaubt()`, `src/app/ablaufseite.cpp:5324`, sperrt nur nach dem Abschluss). `if (!an) { widerrufeGenehmigungWrZahl(*t, jetzt()); }` ohne Abfrage; dort `vermerke(… "zurückgenommen.")`.
- **Art:** gelesen
- **Vorschlag:** Als Textzeile anzeigen und den Widerruf unter „Sonderfall …“ legen, oder mit Verb rückfragen.

#### R5-UX-3, P3: „Angekreuzt steht die Nummer trotzdem auf dem gedruckten Zettel“ verwechselt Häkchen mit Wertungskreuz (unklar)
- **Was passiert:** In der Kreuzerfassung steht über der Tabelle „Nicht dabei. Angekreuzt steht die Nummer trotzdem auf dem gedruckten Zettel (F8 fragt neu):“ mit einem Kästchen „Nr. 105“. Für einen Wertungsrichter heißt „angekreuzt“ „hat ein Kreuz bekommen“; gemeint ist „Häkchen setzen, wenn die Nummer auf dem Papier gedruckt ist“.
- **Auslösen:** Paar nach dem Zetteldruck als nicht angetreten vermerken, Frage „Steht Nr. … auf dem gedruckten Zettel?“ mit Nein beantworten.
- **Fundstelle:** `src/app/ablaufseite.cpp:5101`
- **Beleg:** Bildschirmfoto `papier-fehlt.png`.
- **Art:** ausgeführt
- **Vorschlag:** „Auf dem gedruckten Zettel steht zusätzlich (Häkchen setzen):“.

#### R5-UX-4, P3: Das Kürzel „(A)“ für Ausfall steht neben dem Wertungsrichter A (unklar)
- **Was passiert:** Ausgefallene Paare erscheinen als „105 (A)“ mit „(A)“ in jeder Zelle, während oben der Wertungsrichter „A“ ausgewählt ist; eine Legende fehlt in der Maske.
- **Auslösen:** In einer Kreuzrunde ein Paar als „nicht angetreten“ vermerken, Wertungen erfassen.
- **Fundstelle:** `src/app/ablaufseite.cpp:5142`, `src/app/tanzmaske.cpp:588`
- **Beleg:** Bildschirmfotos `papier-frage.png`, `papier-fehlt.png`; erklärt nur mittelbar durch die Zeile „Nr. 105: nicht angetreten ab Langsamer Walzer“.
- **Art:** ausgeführt
- **Vorschlag:** In den Zellen „–“ oder „ausgef.“ statt „(A)“, oder eine Sprechblase „(A) = ausgefallen“.

#### R5-UX-5, P3: Reiter und Überschrift nennen für dieselbe Runde verschiedene Paarzahlen (unklar)
- **Was passiert:** Nach einem Ausfall steht im Reiter „Vorrunde (9)“, in der Überschrift „Vorrunde (8 Paare)“; der Turnierleiter muss raten, welche Zahl er ansagt.
- **Auslösen:** In der laufenden Runde ein Paar als nicht angetreten vermerken.
- **Fundstelle:** `src/app/turnierfenster.cpp:516`
- **Beleg:** Bildschirmfoto `papier-fehlt.png`.
- **Art:** ausgeführt
- **Vorschlag:** In beiden die angetretene Zahl nennen oder in der Überschrift „8 Paare, 1 ausgefallen“.

#### R5-UX-6, P3: Wertungszettel heißen mal „Zettel“, mal „Bogen“, auch auf derselben Seite (unklar)
- **Was passiert:** Im Kopf „5 von 5 Zettel erfasst“, darunter „Digis · 5 von 5 Bögen“ und „Wertungsbögen drucken …“, rechts „Wertungsrichterzettel“.
- **Auslösen:** Digitale Runde, Ansicht „Digis“.
- **Fundstelle:** `src/app/digiseite.cpp:888,999`, `src/app/digistand.cpp:232`
- **Beleg:** Bildschirmfoto `oberflaeche-digis.png`.
- **Art:** ausgeführt
- **Vorschlag:** Für die digitale Abgabe überall „Digi-Zettel“ (oder überall „Bogen“ nur für das digitale Dokument und im Kopf „abgegeben“ statt „Zettel erfasst“).

#### R5-UX-7, P3: Für das Turnierende gibt es drei Namen: Reiter „Abschluss“, Schritt „Turnierende“, Plakette „fertig · Turnierende offen“ (unklar)
- **Was passiert:** Das widerspricht der eigenen Regel „Ein Zustand hat eine Sprache“; „fertig“ und „offen“ stehen zugleich in einer Plakette.
- **Auslösen:** Endrunde auswerten, „Turnierende vorbereiten“.
- **Fundstelle:** `src/app/turnierfenster.cpp:144`, `src/app/anzeigenamen.cpp:31`
- **Beleg:** Im Bildschirmfoto `oberflaeche-ablauf-7-abschluss-offen.png` stehen „✓ fertig · Turnierende offen“, „● Abschluss“, „… › Turnierende“, „Turnier abschließen“.
- **Art:** ausgeführt
- **Vorschlag:** Reiter und Schritt „Abschluss“, Plakette „● Abschluss offen“.

#### R5-UX-8, P3: „1 Fehler (nicht mehr korrigierbar)“ steht neben einem Knopf, der genau diesen Punkt bearbeiten lässt (unklar)
- **Was passiert:** Die Statuszeile sagt, der Fehler sei nicht korrigierbar; in der Fehlerzeile (2 Wertungsrichter eines Vereins) steht „Angaben der Wertungsrichter …“. Man weiß nicht, ob sich ein Klick lohnt.
- **Auslösen:** Turnierende mit zwei Wertungsrichtern desselben Vereins.
- **Fundstelle:** `src/kern/ablaufhindernis.cpp:577`, `src/app/ablaufseite.cpp:7067`
- **Beleg:** Beide Texte gleichzeitig sichtbar in `oberflaeche-ablauf-7-abschluss-rest.png`.
- **Art:** ausgeführt
- **Vorschlag:** Knopf „Angaben prüfen (falls Verein falsch erfasst) …“ oder den Zusatz „nur noch mit Begründung abschließbar“.

#### R5-UX-9, P3: Das Menü „Turnier“ mischt Turniertag und Verwaltung, darunter „Startgeld …“ direkt vor „Startgelder festlegen …“ (zu viel)
- **Was passiert:** Rund 17 Einträge, darunter Ligatabelle, Serienwertung, Zugangsdaten, Chairperson-Kennwort, errechnete Kombination; die beiden Startgeld-Einträge unterscheiden sich kaum.
- **Auslösen:** Menü „Turnier“ öffnen.
- **Fundstelle:** `src/app/hauptmenue.cpp:105-147`
- **Beleg:** `turnier->addAction(Texte::tr("&Startgeld …"), …)` und unmittelbar darauf `tr("Startgelder festlegen …")`.
- **Art:** gelesen
- **Vorschlag:** „Startgeld kassieren …“ und „Gebühren festlegen …“; Auswertungen und Zugänge in ein Untermenü.

#### R5-UX-10, P3: Auf dem Hauptschirm stehen „Webserver: http://…“ und Zählzeilen mit „Turnier(e) … Fläche(n)“ (unklar)
- **Was passiert:** Die Statusleiste zeigt dauerhaft „Webserver: http://…“, ohne zu sagen, wofür die Adresse gut ist; unter den Veranstaltungsdaten steht eine Zählzeile in Klammerformen.
- **Auslösen:** Veranstaltung öffnen, Stammdaten „Veranstaltung“.
- **Fundstelle:** `src/app/serverbetrieb.cpp:84`, `src/app/fassungstext.cpp:64`
- **Beleg:** Bildschirmfoto `oberflaeche-veranstaltung-startnummern.png`.
- **Art:** ausgeführt
- **Vorschlag:** „Anzeigen im Netz: …“ mit Sprechblase, Zählzeile mit richtiger Ein- und Mehrzahl.

#### R5-UX-11, P3: Löschrückfragen antworten mit Ja/Nein statt mit dem Verb (unklar)
- **Was passiert:** „Turnier löschen“, „Starter löschen“, „Wertungsrichter entfernen“, „Sicherung wiederherstellen“ fragen Ja/Nein; im Ablauf heißen die Knöpfe dagegen wie die Aktion. Vorgabe ist „Nein“, also kein Datenverlust durch die Eingabetaste.
- **Auslösen:** Turnier oder Starter löschen.
- **Fundstelle:** `src/app/einstellungsseiten.cpp:335`, `src/app/stammseiten.cpp:848,2085`, `src/app/sicherungsdialog.cpp:328`
- **Beleg:** `Systemmeldung::question(…, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)`.
- **Art:** gelesen
- **Vorschlag:** `Systemmeldung::bestaetige` mit „Löschen“, „Entfernen“, „Wiederherstellen“.

### Urteil
Ein erfahrener Turnierpraktiker kommt ohne Einweisung durch den Ablauf vom Check-in bis zum Abschluss (ja); es bleiben Wortwahl- und Führungsschwächen in Sonderfällen und Nebenfenstern.

### Gut
- Schrittleiste, eine blaue Hauptaktion mit Zielnamen und Sperrgrund direkt daneben; Kürzel Strg/Cmd+Pfeil rechts steht in der Sprechblase.
- Große Zahl „x von y Zettel erfasst“, doppelte Plätze und falsche Kreuzzahl sofort mit Stelle benannt.
- „Unterlagen“ je Schritt mit Vorschau und Druck; Dialog nennt bei den meisten gesperrten Listen den Grund.

### Nicht geprüft
- Keine Bedienung mit Maus und Tastatur am echten Bildschirm (kein sichtbares Fenster erlaubt): geprüft über den Selbsttest (bestanden), dessen Offscreen-Bildschirmfotos unter `<Arbeitsordner>/w/UX/foto/`, Druckbeispiele in Stichproben und Quelltext; Klicks und Tastenfolge nicht gezählt.
- Digi-Wertungsseite, Tablet-Seite und Check-in-Terminal nur als Texte im Quelltext (kein Browser), auch diese nur in Auszügen.
- Netz-, Sicherungs- und Startseitendialoge nur als Texte im Quelltext; Zeitplan, Personalplanung, Videoausgabe, Designer und Assistent nicht (keine Kernabläufe der Rolle).

### Nebenbei gesehen
- In allen Druckbeispielen (`--druck-beispiele`) steht in der Fußzeile „nach  (nicht geladen)“ (`src/kern/regelfassung.cpp:448`); im Programm zeigt die Veranstaltung „TSO 2026“, ob echte Drucke betroffen sind, habe ich nicht verfolgt.
- Die Liste der Wertungsrichter auf der Digi-Seite (`src/app/digiseite.cpp:500`) zeigt in einem 924 Punkte breiten Offscreen-Foto die Spalte „Bogen“ erst nach waagerechtem Rollen; bei der Vorgabebreite 1100 nicht nachgemessen.

#### R5-VA-1, P2: Die Adresse für Anzeigen und in der Statuszeile kann eine nicht erreichbare Netzadresse sein
- **Was passiert:** Für den Anzeigen-Dialog und die Statuszeile nimmt das Programm die erste IPv4-Adresse, die nicht Loopback ist, auch die eines virtuellen bzw. VPN-Adapters oder eine 169.254.x.x. Eine Auswahl gibt es nicht; die Anzeige fände den Rechner dann nicht. Die Statuszeile wird zudem nur beim Start gesetzt: ohne Netz gestartet, bleibt dort „localhost“. Die Digi-Seite filtert und sortiert ihre Adressen dagegen.
- **Auslösen:** Laptop mit aktivem zweitem Adapter (VirtualBox, Hyper-V, VPN) im Hallen-WLAN, im Zeitplan den Dialog für die Anzeigen öffnen. Ob es trifft, hängt von der Reihenfolge der Adapter ab.
- **Fundstelle:** `src/app/serverbetrieb.cpp:27-35` und `:84`; `src/app/displaysdialog.cpp:101-130`; zum Vergleich `src/server/digidienst.cpp:68-100`
- **Beleg:** `for (… QNetworkInterface::allAddresses()) { if (IPv4 && !a.isLoopback()) return a.toString(); }` – kein `isLinkLocal`-Filter, keine Rangfolge; `digidienst.cpp` setzt virtuelle und Punkt-zu-Punkt-Adapter ans Ende und lässt 169.254 weg.
- **Art:** gelesen
- **Vorschlag:** Für Anzeigen und Statuszeile dieselbe gefilterte und sortierte Liste wie `digiAdressen` verwenden und alle Kandidaten zeigen.

#### R5-VA-2, P3: Am Einzelplatz öffnet das Programm beim Start Netzdienste, und im Programm erklärt nichts vorab die Firewall-Frage
- **Was passiert:** Beim Öffnen lauschen Webserver und Digi-App (je zwei TCP-Ports ab 8090 bzw. 8190) und die Gerätesuche (UDP 5353), auch wenn niemand Tablets oder Anzeigen nutzt; laut Quelltext kommt bei eingeschaltetem „Updates im lokalen Netz teilen“ (ab Werk an) Port 47802 dazu. Wer das ZIP nimmt oder in einem „öffentlichen“ Netz startet, bekommt unter Windows die Firewall-Frage (mit Administratorkennwort). Die Anleitung erklärt das, das Programm vorher nicht; einen Schalter für den Webserver habe ich nicht gefunden.
- **Auslösen:** `tanzturnier --demo` starten, nichts anklicken, offene Ports ansehen.
- **Fundstelle:** `src/app/main.cpp:418`, `src/app/serverbetrieb.cpp:65-91`, `src/app/updateanbindung.cpp:198`, `paket/windows/tanzturnier.nsi` (Regel nur `profile=private,domain`)
- **Beleg:** `lsof` (mit `TANZTURNIER_KEIN_NETZ=1`): `TCP *:8094, *:8095, *:8194, *:8195 (LISTEN)`, `UDP *:5353`. 47802 gelesen; 47800/47801 (Mehrplatz) und 8790 (Video-Fernsteuerung) erst bei Gebrauch (gelesen). Die Firewall-Frage ist aus Skript und Anleitung geschlossen, nicht unter Windows gesehen.
- **Art:** ausgeführt
- **Vorschlag:** Netzdienste erst beim ersten Gebrauch starten oder vorher in zwei Sätzen erklären, wozu die Frage kommt und dass „Abbrechen“ den Einzelplatz nicht stört.

### Urteil
Ja, mit diesem Stand würde ich arbeiten; vor dem Turniertag sollte ich die Firewall-Frage und die angezeigte Netzadresse in der Halle prüfen.

### Gut
- Q14 (Mac): Leerlauf 82 MB plus 5 MB Wächter (top, Grenze 150 MB; resident samt Systembibliotheken nach 20 s in zwei Läufen 124 und 170 MB), rund 0,05 s CPU in 60 s. Q16 (Mac): `--messlauf` längste Pause unter 200 ms, Spitze 259 MB (Grenze 400 MB).
- Demo aufbauen und speichern 1,2–1,7 s (Anhalt für Q13); Ordner und Datei mit Umlaut und Leerzeichen gehen (Mac); belegte Ports weichen selbst aus.
- Speicherfehler im Betrieb (gelesen): Dialog nennt Pfad, Ursache und „Speichern unter …“; beschädigte Datei bietet „Wiederherstellen …“ aus Sicherung.
- Windows-Paket legt Qt, OpenSSL, Microsoft- und WinUI-Laufzeit bei, der Paketbau startet es ohne Qt im Suchpfad; Daten unter „Dokumente“ bleiben bei Update und Deinstallation; Administratorrechte laut Installer nur für Installation und Update (Einstellungen in der Benutzer-Registry, Daten im Benutzerordner).

### Nicht geprüft
- Alles unter Windows (Installation, Firewall- und SmartScreen-Fragen, Update, Deinstallation, Umlaut im Benutzerkonto, Standardkonto): kein Windows; `build/windows-protokoll/` liegt nicht vor.
- Bezugsrechner (2 Kerne, 4 GB, Festplatte): nur auf einem ausgelasteten Mac gemessen. Q15 nicht gemessen; Q16 ohne Zeit fürs Öffnen; Q17 nur ersatzweise (alle Beispiel-PDFs zusammen in 1 s, nicht die Vorschau).
- Kein Drucker: gelesen ist nur, dass `src/app/vorschau.cpp:230-240` nicht auf eine leere Druckerliste prüft und bei abgelehntem Dialog ohne Meldung zurückkehrt; ob Windows dann etwas meldet, ist offen. Mein Versuch blieb hängen.
- Hinweis zu diesem Versuch: Das eigene Testprogramm hat `QPrintDialog::exec` aufgerufen; die Qt-Meldung in der Ausgabe spricht dafür, dass etwa zwei Minuten lang ein echtes macOS-Druckfenster auf dem Bildschirm stand (entgegen „keine sichtbaren Fenster“). Ich habe den Prozess beendet; gedruckt oder umgestellt wurde nichts.
- Sichtbare Bedienung; Linux- und Mac-Paket nicht installiert.

### Nebenbei gesehen
- Der Webserver ist auch am Einzelplatz aus demselben Netz erreichbar (Blick für den Prüfer Sicherheit/Datenschutz).

## Prüfbericht VW (Versionswechsel und Altdaten)

#### R5-VW-1, P3: Der Stand vom 1.1. öffnet eine neue TSO-2027-Datei, rechnet nach seiner eigenen Revision 18 und sagt in der Rückfrage nicht, dass ein Update fehlt
- **Was passiert:** Die Datei bleibt Format 3. Den eingebetteten Stand (Revision 19, neuer Block `regeln.turnierserien`) kann der ältere Leser nicht lesen. Er rechnet nach seiner installierten Revision 18 und fragt beim Öffnen, ob der gespeicherte Stand in der Datei bleiben soll. Bei „Nein“ ersetzt Revision 18 beim nächsten Speichern die Revision 19. Die Frage nennt nur „Feld … unbekannt“, nicht den neueren Programmstand. Rechenunterschiede durch Revision 19 habe ich nicht gesehen (der neue Block betrifft die Turnierserien).
- **Auslösen:** Im neuen Stand `--demo-turniertag 14:00 --speichern neu.json`, dann auf Stand `afb2bbd4` öffnen.
- **Fundstelle:** `regelwerk/dtv-tso-2027.json:12`; alter Stand `src/app/hauptfenster.cpp:3385`
- **Beleg:** Alter Lader mit angemeldeten eigenen Regelwerken auf `neu.json`: `fehlt=0 pruefsumme=d0739505 datei=9c8b88bd` (eigene Revision 18 gilt). Alter Regelwerksleser auf der neuen TSO: `ok=0 Feld regeln.turnierserien: unbekannt`. Beim Speichern fällt nur `tsoPruefsummeRechengrundlage` weg. Die Rückfrage selbst ist gelesen, nicht gesehen.
- **Art:** ausgeführt
- **Vorschlag:** In der Rückfrage bei unlesbarem Stand dazusagen, dass die Datei wahrscheinlich aus einem neueren Programmstand stammt und ein Update hilft.

#### R5-VW-2, P3: Steht in einer von Hand geänderten Datei statt einer Wertungszeile ein anderer Wert, wird die Zeile ohne Meldung geleert
- **Was passiert:** `laden=1` ohne Fehler, die Zeile ist leer und wird beim nächsten Speichern so festgeschrieben. Alle anderen probierten Typfehler (einzelne Wertung als Text, Startnummer als Text, Liste als Objekt) meldet das Programm mit Feldpfad.
- **Auslösen:** In einer Veranstaltungsdatei `turniere[0].runden[0].wertungen[0][0]` durch `"x"` ersetzen und öffnen.
- **Fundstelle:** `src/daten/speicher.cpp:2356`
- **Beleg:** `.turniere[0].runden[0].wertungen[0][0]: ["x"] -> [[]]`
- **Art:** ausgeführt
- **Vorschlag:** In der Aufbauprüfung auch verlangen, dass jede Wertungszeile eine Liste ist.

### Urteil
Ja, ein Verein kann mitten in der Saison aktualisieren: Alte Dateien öffnen sich stabil mit gleichen Referenzergebnissen, und ein älterer Stand weist Format 10 verständlich ab; ein Rückweg braucht allerdings eine vorher selbst angelegte Kopie.

### Gut
- Beschädigte, leere, abgeschnittene und zu neue Dateien: klare Meldung, Original beim Laden unverändert; unbekanntes Verfahren und unbekannte Rundenart werden abgelehnt.
- `bestand.txt` und die Referenzveranstaltungen gleich wie bei `afb2bbd4` (bestand auch wie bei `3df265a`); `tst_vergleichslauf` und `tst_kernabdruck` bestehen.
- Die eingebettete Revision 18 einer alten Datei gilt im neuen Stand weiter (ausgeführt).
- Der Dialog zum Zurückspielen nennt Zeitpunkt, Anlass und Unterschiede bis zu einzelnen Zahlungen (gelesen).
- Digi-Seiten werden mit `no-store` ausgeliefert (gelesen).

### Nicht geprüft
- Gemischtes Netz mit echten Programmen und ältere Digi-App auf einem Gerät (kein Netz, kein Emulator); gelesen: Digi-Schnittstelle beidseits 1, neu ist das Feld `merkKreuze`, ohne das eine ältere App nur eine Abkürzung beim Ankreuzen nicht anbietet.
- Update an Ort und Stelle nicht ausgeführt: Der alte Heimordner enthielt nach dem Lauf nichts Übertragbares (8 KB); verglichen sind nur Einstellungsschlüssel (keiner entfallen) und die Schlüssel der Digi-Ablage (keiner entfallen).
- Tausch der Programmdateien, Jahreswechsel zwischen zwei Fassungen und Veranstaltung über Silvester (nur den Hinweis im Quelltext gesehen), Sicherung auf einem anderen Rechner.
- `3df265a` nicht gebaut; Auslöser der Formate 4 bis 10 nicht einzeln erzeugt; vollständiger Selbsttest.

### Nebenbei gesehen
- Nichts außerhalb des Blickwinkels.

Verträglichkeit:

| von | nach | Datei | Netz | Einstellungen |
|---|---|---|---|---|
| afb2bbd4 (Format 9, Protokoll 12) | p (10, 13) | liest, stabil | abgelehnt mit Meldung (gelesen) | Schlüssel unverändert (gelesen) |
| p | afb2bbd4 | Format 10 abgelehnt mit Meldung; Format 3 öffnet mit Rückfrage (R5-VW-1) | abgelehnt mit Meldung (gelesen) | nicht ausgeführt |
| 3df265a (8, 8) | p | Beispieldateien laden stabil | abgelehnt (gelesen) | Schlüssel unverändert (gelesen) |
| p | 3df265a | nicht ausgeführt | abgelehnt (gelesen) | nicht geprüft |

## VL: Laie am Vorlageneditor

### Aufgaben
Fotos liegen unter <Arbeitsordner>/w/VL/.

1. Eigenes Aussehen anlegen: **geschafft**. "Darstellung" und "Vorlagen bearbeiten" gefunden, "Neue Vorlage" fragt nach dem Namen (0004, 0006).
2. Balken rot, Gold weiß: **geschafft**. Reiter "Stil", "Balken links/rechts" und "Akzent" wirken sofort (0015).
3. Vereinslogo: **geschafft**. Knopf "Logo …", erscheint sofort (0018).
4. Andere Schrift: **geschafft**. Auswahlliste "Schriftart" (0020).
5. Balken weiter oben: **geschafft**. Im Bild gezogen, ging beim ersten Versuch (0021).
6. "Heimturnier 2027" mit Hintergrund: **geschafft**. "Hinzufügen", "Text mit farbigem Hintergrund", gleich lostippen (0024).
7. Sponsorbild oben rechts, kleiner: **geschafft**. Kommt schon oben rechts an, an der Ecke verkleinert (0032).
8. Paarname größer und andere Farbe: **geschafft**. Der Hinweis führt zu "In einzelne Teile zerlegen" und zweitem Klick (0035, 0045).
9. Uhrzeit statt Vereinsname: **geschafft**. "Angabe aus dem Turnier einsetzen", "Uhrzeit" ersetzt den Verein (0049).
10. Text von links hereinfahren: **geschafft**. Richtung "von links" gewählt und abgespielt; die Schrift fährt herein, der farbige Grund nicht (R5-VL-1).
11. "Ergebnis" ansehen: **geschafft**. Farben, Schrift und Logo gelten dort (0063).
12. Änderung zurücknehmen: **geschafft**. "Rückgängig" stellt die grüne Farbe zurück (0068).
13. "Tanz" zurücksetzen: **geschafft**. Reiter "Einblendung", "Zurück zum Auslieferungszustand" mit Erklärung (0071, 0072).
14. Aussehen auf Sendung (Probe): **geschafft**. Vorlage war schon ausgewählt, "Paar (P)" zeigt sie (0074).
15. Als Datei weitergeben: **geschafft**. "Als Datei speichern", Pfad und Schrift-Hinweis werden angezeigt (0077).
16. Farbe ändern und verwerfen: **geschafft**. "Abbrechen" fragt nach, "Verwerfen" stellt Rot wieder her (0085, 0086).

### Befunde

#### R5-VL-1, P2: Bei gewählter Gruppe zeigt der Reiter "Bewegung" nur die Werte eines Teils, und der farbige Grund fährt nicht mit dem Text herein.
- **Was passiert:** "Heimturnier 2027" samt Grund ist als "2 Teile" gewählt, der Reiter zeigt "hereinschieben, von unten, 350 ms, 250 ms". Der Grund hat tatsächlich "aufwischen, von links, 0 ms, 350 ms", darauf weist nichts hin. Beim Abspielen mit Richtung "von links" steht der rote Grund schon fast fertig da, erst danach schiebt sich die Schrift in ihm herein.
- **Auslösen:** Paar, "Hinzufügen", "Text mit farbigem Hintergrund", Text anklicken (Gruppe), Reiter "Bewegung", Richtung "von links", "Abspielen"; dann links nur "Hintergrund" anklicken (den Text allein habe ich dort nicht angesehen).
- **Fundstelle:** Fenster "Videovorlagen", Reiter "Bewegung" bei gewählter Gruppe
- **Beleg:** Foto 0051 (Gruppe: hereinschieben), 0062 (Grund allein: aufwischen, 0 ms), 0054/0059 (Grund steht, Schrift fehlt bzw. erst halb da)
- **Art:** ausgeführt
- **Vorschlag:** Bei abweichenden Werten "verschieden" anzeigen, oder Text und Grund als Einheit gemeinsam bewegen.

#### R5-VL-2, P2: Das Programm meldet, Vorlagen würden auf diesem Rechner nicht gespeichert, und nach dem Neustart ist "TSC Rot-Weiß" aus der Liste verschwunden.
- **Was passiert:** Oben im Editor und unter "Darstellung" steht, Änderungen gälten nur, solange das Videofenster offen ist, dauerhafte Vorlagen seien "am Hauptrechner" anzulegen. Welcher Rechner das ist, weiß ich als Laie nicht. Nach Beenden und Neustart fehlt mein Aussehen; zurück kam es nur über "Datei laden" mit der vorher gespeicherten Datei. Ob das allein an der Startart der Probe liegt, lässt sich vom Bildschirm aus nicht entscheiden; vor dem Beheben am Quelltext klären.
- **Auslösen:** Vorlage anlegen, übernehmen, Programm beenden, neu starten, "Darstellung", Liste "Vorlage" öffnen.
- **Fundstelle:** Fenster "Videovorlagen" (Zeile ganz oben) und "Videoausgabe", Reiter "Darstellung"
- **Beleg:** Fotos 0003 und 0073 (Hinweis), 0089 (Liste ohne "TSC Rot-Weiß"), 0095 (nach "Datei laden" wieder da)
- **Art:** ausgeführt
- **Vorschlag:** Sagen, welcher Rechner der Hauptrechner ist, und beim Schließen anbieten, die Vorlage als Datei zu sichern.

#### R5-VL-3, P3: Die gelben Sicherheitsränder können für einen Teil der Einblendung gehalten werden.
- **Was passiert:** Nachdem die goldene Farbe auf Weiß gestellt ist, bleibt ein goldgelber Rahmen im Bild. Erst die Sprechblase am Häkchen sagt, dass er nicht gesendet wird. Hat mich nicht aufgehalten.
- **Auslösen:** Neue Vorlage, "Akzent" auf Weiß.
- **Fundstelle:** Fenster "Videovorlagen", Vorschau und Häkchen "Sicherheitsränder"
- **Beleg:** Fotos 0015 und 0098 (Sprechblase)
- **Art:** ausgeführt
- **Vorschlag:** Die Hilfslinien in einer Farbe zeichnen, die keine Vorlagenfarbe ist.

#### R5-VL-4, P3: Die Vorschau springt senkrecht, weil der Hinweistext darüber verschieden viele Zeilen hat.
- **Was passiert:** Das Bild rutscht um bis zu 15 Bildpunkte, sobald der Hinweis länger wird. Hat mich nicht aufgehalten.
- **Auslösen:** Auf den Balken klicken.
- **Fundstelle:** Fenster "Videovorlagen", Hinweistext über der Vorschau
- **Beleg:** Fotos 0006 und 0021 (Oberkante der Vorschaufläche 115 bzw. 130)
- **Art:** ausgeführt
- **Vorschlag:** Für den Hinweis eine feste Höhe von vier Zeilen vorhalten.

#### R5-VL-5, P3: "Baustein", "In Stützpunkte umwandeln" und die Zeiten in "ms" sind für Laien nicht verständlich.
- **Was passiert:** Ich konnte mit den Wörtern nichts anfangen, brauchte sie aber für keine Aufgabe.
- **Auslösen:** Einblendung als Ganzes verschieben; Reiter "Bewegung" ansehen.
- **Fundstelle:** Fenster "Videovorlagen", Elementliste und Reiter "Bewegung"
- **Beleg:** Fotos 0021 und 0062 (Sprechblasen dazu nicht geprüft)
- **Art:** ausgeführt
- **Vorschlag:** Zeiten in Sekunden angeben und die beiden Begriffe umschreiben.

### Urteil
Nicht zufrieden: alle 16 Aufgaben geschafft, nichts blockiert, aber R5-VL-1 und R5-VL-2 verwirren (dazu drei Kleinigkeiten).

### Gut
Hinweise über der Vorschau führen Schritt für Schritt, auch zum Zerlegen und zweiten Klick.
Ziehen, Eckgriffe, Rückgängig, Zurücksetzen und die Rückfrage beim Abbrechen tun, was man erwartet.
Sprechblasen erklären den Punkt in der Liste, die Sicherheitsränder und die grauen Knöpfe.
Die Speichermeldung nennt den Pfad und die nicht mitgelieferte Schrift; die Datei ließ sich wieder laden.

### Nicht geprüft
- Datei auf einem anderen Rechner laden: nur auf demselben, dort mit Logo und Sponsorbild.
- Ausgabe auf echtem Bildschirm oder NDI: nur Probe.
- "Grafiken aus Ordner", Schriftdatei laden, Flagge, Tafel und Uhr, lange Namen.

### Nebenbei gesehen
- Die Uhrzeit übernimmt Größe und Platz der Vereinszeile und ist auf Sendung sehr klein.
- Die Sprechblase am Punkt in der Liste benutzt das Wort "Layout".

## Bericht WT: Wertungsrichter am Tablet

#### R5-WT-1, P2: Am Gerät fehlt jeder Hinweis, dass eine ausstehende Abgabe nicht angekommen ist, wenn die Freigabe vor der Rückkehr ins Netz endet
- **Was passiert:** Ohne Netz sagt das Gerät „Noch nicht übertragen … wird von selbst gesendet“. Nimmt der Turnierrechner inzwischen die Freigabe zurück (PIN-Freigabe zurückgenommen oder Ablauf weitergeschaltet), zeigt es nach der Rückkehr „verbunden“ und die nächste freigegebene Runde, ohne ein Wort zur fehlenden Wertung. Kein Verlust: Der Bogen bleibt im Gerätespeicher und geht bei erneuter Freigabe derselben Runde von selbst hinaus; am Rechner hält „x von y erfasst“ den Ablauf an (`src/kern/ablaufhindernis.cpp:345-351`). Der Wertungsrichter glaubt aber, er sei fertig. Dass eine Runde das Gerät verlässt, ist gewollt (`docs/digitale-wertung.md`, Ablauf Nr. 5; Kommentar an `haeltFest`); es fehlt nur der Hinweis.
- **Auslösen:** Vorrunde werten, ab Tanz 2 Netz trennen, unterschreiben, „Absenden“; am Testserver `sperre 0`; Netz wieder an (Endrunde war dabei ebenfalls freigegeben).
- **Fundstelle:** `src/server/web/digi/digi.js:556-565` (`haeltFest`), `:820` (Abgleich nur über `runden()`), `:670-674` (Zahl „ungesendet“ nur, wenn offline); gleiche Logik in `mobil/android/app/src/main/java/de/tanzturnier/digi/Wertung.kt:220-223` und `mobil/ios/Digi/Wertung.swift:272-275`.
- **Beleg:** Nach der Rückkehr: „Hgr. C Standard | Endrunde | Start | Anna Probe | verbunden“. Im Speicher weiter `"abgesendet":false,"ausstehend":true`. Nach `frei 0` genau eine Anfrage an `/absenden` mit Status 200.
- **Art:** ausgeführt (Web); gelesen (Apps)
- **Vorschlag:** Solange ein ausstehender Bogen ohne Freigabe im Speicher liegt, Kopfzeile und Startbild mit „Wertung <Runde> nicht übertragen – Turnierleitung holen“ kennzeichnen.

#### R5-WT-2, P3: Das Merkpunkt-Feld liegt ohne Abstand unter dem Kreuzfeld und ist in der Platzzeile nur etwa 6 mm hoch
- **Was passiert:** Auf der Kreuzseite beginnt das Merkpunkt-Feld genau an der Unterkante des Nummernfelds; ein etwas zu tiefer Daumen setzt einen Merkpunkt statt des Kreuzes (die Zählleiste bleibt dann eins zu niedrig). In der Platzzeile ist das Feld 90×31 px (Handy 58×31).
- **Auslösen:** `/digi` im Tabletformat 810×1080, Vorrunde bzw. Endrunde, Felder messen.
- **Fundstelle:** `src/server/web/digi/digi.css:215` (`.merk`), `:228` (`.platzzeile .merk`); App `Maske.kt:550` (`merktaste(…, 1.8, …)`, rund 32 dp).
- **Beleg:** Nummernfeld y=189, Höhe 83; Merkfeld y=272, Höhe 54; Platzzeile `merk|90x31`.
- **Art:** ausgeführt (Web); gelesen (Apps)
- **Vorschlag:** Merkfeld durch einen Zwischenraum vom Kreuzfeld trennen und auf mindestens 12 mm Höhe bringen oder abschaltbar machen.

#### R5-WT-3, P3: Die Fußtasten („Tanz bestätigen“, „Absenden“, Gruppenwechsel) liegen in allen drei Fassungen knapp unter 12 mm
- **Was passiert:** Web 58 px, Apps bei Schriftgröße „A“ 56 dp/pt. Nennmaß: auf dem iPad (0,192 mm je px/pt) rund 11 mm, auf Android und Telefonen (0,16 mm) rund 9 mm; Handy quer in den Apps 49 dp, rund 8 mm. Dieselbe Rechnung für die AJS-Tasten im Querformat (Web): 59 × 92 px bei 1 px Abstand, also rund 11 mm statt der zugesagten 60 px.
- **Auslösen:** Kreuzrunde bzw. AJS quer öffnen, Maße nehmen.
- **Fundstelle:** `src/server/web/digi/digi.css` (`.knopf`, `.taste`); `mobil/android/app/src/main/java/de/tanzturnier/digi/Maske.kt:130,1219`; `mobil/ios/Digi/Maske.swift:153,1416`.
- **Beleg:** `knopf haupt|288x58`, `knopf|77x58`, AJS `taste|59x92`; Apps `if (quer) 2.7 else 3.1` mal 18. Auf echten Geräten nicht nachgemessen.
- **Art:** ausgeführt (Web-Maße); gelesen (Apps)
- **Vorschlag:** Fußtasten auf mindestens 64 px/dp auf dem Tablet und 75 dp auf kleinen Geräten anheben.

#### R5-WT-4, P3: Die geloste Startfolge im Solo zeigt in der Platzierungswertung nur die Web-Seite, beide Apps nicht
- **Was passiert:** Für Solotänze außerhalb der absoluten Wertung schickt der Rechner `solo` und `solofolge`. Die Seite zeigt „erst solo, dann in der Gruppe“ und „Startfolge im Solo: …“; die Apps lesen nur `solo`. Die Paare stehen in allen Fassungen nach Nummern, in der App fehlt damit die Auftrittsreihenfolge.
- **Auslösen:** Endrunde mit Solotanz und geloster Startfolge, dieselbe Runde in Browser und App öffnen.
- **Fundstelle:** `src/server/digiauftrag.cpp:168-171`, `src/server/web/digi/digi.js:1603`; in `mobil/android` und `mobil/ios` kein Vorkommen von `solofolge`, auch nicht in `mobil/gemeinsam/wertung.json`.
- **Beleg:** `grep -cw solofolge`: digi.js 3, Kotlin 0, Swift 0, wertung.json 0; `tst_digi::solofolgeImAuftrag` belegt das Feld im Auftrag.
- **Art:** gelesen
- **Vorschlag:** Die Zeile „Startfolge im Solo“ auch in beiden Apps anzeigen.

### Urteil
Mit Einschränkungen ja: Werten, Funkloch, Nachsenden (genau einmal), Doppelabgabe und Sperre trugen im Browser; bei einem Rundenwechsel während eines Funklochs muss die Turnierleitung aber selbst bemerken, dass eine Wertung noch im Gerät liegt.

### Gut
- Offline ehrlich angezeigt, Zurück-Taste und Drehen verlieren nichts; wiederholte Abgabe antwortet „wiederholt“, geänderte nach Absenden 409; Korrekturfreigabe am Gerät klar benannt.
- Fassungsvergleich: Kreuzzahl (weich/fest), doppelte Plätze, Kreuz je Begegnung, Ausfall, Lift und Punkte laufen über gemeinsame Testfälle (`tests/digi-regeln.json`); Auftragsfelder und Ablehnungscodes per Suche in allen drei Fassungen, Unterschied nur R5-WT-4.
- Tablet: Nummern 110×83, Plätze 113×76, AJS hoch 74×71 px; gemessene helle Seiten ohne Kontrast unter 4,5:1; WDSF-Gruppenseiten und „5 von 6“-Sperre wie beschrieben.
- Öffentliche Schnittstellen und WebSocket zeigen keine Wertungen (Ergebnis leer, nur „puls“); Aufträge nur mit eigener Spalte; PIN-Verwaltung von der LAN-Adresse 403; QR-Token wird aus der Adresse entfernt.
- `app-texte.mjs` und `digi-live.mjs` laufen durch.

### Nicht geprüft
- Apps nur am Code (vermutet), nichts gebaut: Neustart (`LaufendeWertungNachNeustart`), mehrere Rechner (`PinMehrfach…`, `ErsterBehaeltDasDigi`), Training (`TrainingTest`/`TrainingTests`; iOS ohne Gegenstück zu `liftInDerUebung`, `gruppenleiste`, `turnierleitungBeendetUebung`), ältere App (gleiche Versionsprüfung in `Wertung.kt:330` und `Wertung.swift:382`); Eingaben werden je Tipp atomar gespeichert. Hintergrund und Anruf: kein Test gefunden, auf Geräten nicht prüfbar.
- Browser nur Chrome headless mit Gerätenachbildung: kein Safari, keine Bildschirmsperre, kein echtes WLAN, kein Hallenlicht, Dunkeldarstellung nicht gemessen.
- Neuladen ohne Netz, Formation mit Punkten, Lift, Solotanz in der Platzierungswertung, ausgefallenes Paar, große Felder (ab etwa 24 Paaren) nicht selbst durchgespielt; Doppeltipp auf „Heat 2“ nahe „Tanz bestätigen“ nicht nachgestellt.
- Selbsttest und QtTest-Programme nicht gestartet.

### Nebenbei gesehen
- Nichts.

## Gegenprüfung im Wortlaut

### R5-AA-1: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** Eigenes Programm gegen die fertigen Objekte, 24 Paare, Ablauf bis zum Abschluss, HTML-Export. WDSF Open, Nr. 103 im Finale disqualifiziert: paare.html und vereine.html „Platz 6.“, Turnierseite „6. D … disqualifiziert (Endrunde)“. WDSF, Nr. 120 in der Vorrunde disqualifiziert: paare/vereine „Platz 24.“, Turnierseite und Monitor „24. D“, Feed irm DSQ. DTV (beide Fälle): auf paare/vereine steht hinter dem Turnier gar nichts, auf der Turnierseite „disqualifiziert“, am Monitor „D“. Video und Tablet der Leitung nicht nachgestellt.
- **Begründung:** Stört: Der Platz selbst stimmt, es fehlt nur der Vermerk, und die verlinkte Turnierseite nennt ihn. Sonderfall Disqualifikation, kein falsches Ergebnis, kein Verlust. Gegenbeleg gesucht: In docs/html-export.md steht nichts zu Disqualifikationen, was das Weglassen deckt. Der Anwender merkt es nur beim Vergleich der Seiten.
- **Ursache:** src/html/paareseite.cpp:141

### R5-AA-2: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** 24 Paare, drei Runden, Sperre über den echten Dialogweg (sperreDialog). Gesperrt nach dem Abschluss Nr. 101 (1.), 105 (5.), 108 (8.) und während der Endrunde Nr. 101: jedes Mal Webseiten „abgeschlossen – Ergebnis wird geprüft“ ohne Sieger und Rangliste, Feed ranking „live“, r2 und r3 „start_list“, TV data.csv mit leerem rank, final/results.csv fehlt. Gleichzeitig Monitor „Endergebnis / 23 Starter“ und Web-Schnittstelle mit Plätzen. Gegenproben: ohne Sperre und mit gesperrtem Vorrundenpaar Nr. 115 alles „official“ und vollständig. Ursache: folgefeldWarnung liefert auf der öffentlichen Fassung (ohne das Paar) einen Treffer, auf dem vollen Turnier keinen. Video nicht nachgestellt.
- **Begründung:** Widerspricht der eigenen Beschreibung (docs/expertenmodus.md: Die Plätze der übrigen Paare bleiben, wie sie sind). Die Rückfrage beim Sperren sagt nichts davon. Nicht P1: seltener Sonderfall, es wird kein falscher Platz gezeigt, intern und im Saal ist alles richtig, mit „Sperre aufheben“ ist es wieder da. Oberes Ende von P2, weil für das ganze Turnier das öffentliche Ergebnis fehlt, solange die Sperre gilt.
- **Ursache:** src/kern/ablaufqualifikation.cpp:394 (folgefeldWarnung auf der öffentlichen Fassung); Aufrufer src/html/seitenbau.cpp:454, src/feed/feed.cpp:143, src/tvexport/tvexport.cpp:86

### R5-BC-1: bestätigt, P1

- **Art:** ausgeführt
- **Nachgestellt:** Prüfstand (echtes Hauptfenster), DTV OT mit 8 Paaren und 5 Wertungsrichtern; in der Vorrunde steht für Nr. 11 im Langsamen Walzer dreimal „L“ in Runde::lifts (direkt eingetragen, so wie die Digi-Abgabe es ablegt; keine echten Geräte). „Weiter“ geht ohne Frage in „Qualifikation“, Hinweise leer. Schnitt 6, Nr. 11 tanzt die Endrunde und wird 1. Am Turnierende 4 offene Punkte, keiner zum Lift (die Endrunde mit Lift hat im gleichen Aufbau 5). Turnierbericht, „Besondere Vorkommnisse“: „Keine weiteren als die oben genannten.“, das Wort Lift kommt nirgends vor. „Veranstaltung prüfen“ meldet nichts. Auch mit 5 von 5 „L“ kein Hinweis. tst_digi liftInDerVorrunde läuft: der Kern erzeugt den Satz „Disqualifikation Pflicht“.
- **Begründung:** Die TSO F I 6.7.2 verlangt die Disqualifikation bei Mehrheit ohne Beschränkung auf das Finale. Gegenbelege: (1) Annahme F6 (annahmen.h:82) legt nur fest, dass ein Lift die Kreuze nicht ändert, nicht, dass die Pflicht entfällt. (2) Steht ein Befund im Digi-Rundenstand, geht die Digi-Seite nicht von selbst weiter (digiseite.cpp:1209); den Grund zeigt sie nicht. Es ist sogar schlechter als behauptet: Den Text der Befunde liest außer dem Prüfstand keine Stelle in src/app oder src/server aus (gesucht, nicht am Gerät gesehen). Sonderfall, selten, aber falsches Ergebnis (Paar hätte ausscheiden müssen) und die Meldung der Wertungsrichter geht still verloren: P1. Nicht P0, weil kein normaler Ablauf. Auf Papier sind Lifts vor der Endrunde gar nicht erfassbar, betroffen ist die digitale Wertung.
- **Ursache:** src/kern/auswertung.cpp:1476

### R5-DR-1: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** Prüfstand: „Hgr D, Kombination“ mit den acht Tänzen aus Anhang 8, als OT und als LM: „Klasse D … nicht vorgesehen“ und „Tänze weichen vom Regelwerk ab“ (verlangt alle zehn). „Hgr C, Kombination, OT“ mit zehn Tänzen: „Klasse C … nicht vorgesehen“. Beides sperrt nicht. Errechnete Kombination: je zwei gelaufene C- und D-Turniere, darin vier Paare C/C, eines D/C (Nr. 15), eines C/D (Nr. 16). Aus den beiden C-Turnieren errechnet: nur Nr. 11 bis 14, Nr. 15 und 16 fehlen ohne Hinweis. Die errechnete D-Kombination (D/D) stimmt: Nr. 17, 18, 19.
- **Begründung:** Anhang 8 lässt D/D sowie D/C, C/D und C/C als LM und OT zu. Gegenbelege: Die Warnungen sperren nicht, ein getanztes Turnier lässt sich also durchführen; die getanzte Fassung steht in nichtUmgesetzt; docs/wettbewerbsarten nennt auch die fehlende C-Kombination; der Ausdruck sagt allgemein, dass nur Paare aus beiden Turnieren zählen; bei verschiedenen Klassen kommt ein passender Hinweis. Genau im üblichen Fall (beide Turniere C) kommt er nicht. Dort ist das Ergebnis unvollständig, und bereinigte Plätze können sich verschieben. Das reicht an P1 heran; weil es ein Pilotprojekt ist, die Fassung nicht als unterstützt gilt und fehlende D/C-Paare beim Lesen der Liste auffallen, P2.
- **Ursache:** src/kern/errechnetekombination.cpp:338 (Hinweis nur bei ungleicher Klasse); regelwerk/dtv-tso-2027.json:251, 632, 660

### R5-DZ-2: teilweise, P2

- **Art:** ausgeführt
- **Nachgestellt:** Prüfstand: 97 Paare: Vorrunde 80 Kreuze, 1. Zwischenrunde 48. 113 Paare: 80, dann 48. Gegenprobe 114: 96, dann 60; 96: 60, dann 48. Gedruckte TSO-Tabelle F I 6.5.4.6 für 113 bis 97: 80, dann 60. Vor dem Start erscheint: „Bei 97 Paaren plant das Programm 97, 80, 48, 24, 12, 6. Die TSO nennt diese Folge nicht (F I 6.5.4.6); bitte vor dem Start mit dem DTV-Sportwart klären (F I 6.5.2).“ Der Hinweis sperrt nicht. Katalog 2014: 1.1 und 1.8 „erfüllt“ ohne Einschränkung.
- **Begründung:** Die Zahlen stimmen. Es ist aber kein Versehen, sondern eine in der Regeldatei als Annahme mit Herkunft gekennzeichnete Entscheidung, auch unter „offen“ geführt (nicht in annahmen.h). Gegenbeleg in der Sache: Mit 60 ergäbe die Folge 80, 60, 48, 24, 12 fünf Zwischenrunden, 6.5.1.1 nennt ab 80 Paaren nur eine vierte; mit 48 sind es vier, und die Hälfte ist eingehalten. In den geladenen Beschlusslisten habe ich nur Titel, keinen Beschluss zu dieser Zahl gefunden. Trotzdem weicht der Vorschlag vom gedruckten Text ab, zwölf Paare weniger kämen weiter. Selten, sichtbar, Vorgabe änderbar: P2. Der Katalog sollte die Abweichung nennen.
- **Ursache:** regelwerk/dtv-tso-2027.json:46

### R5-DZ-3: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** Prüfstand, Endrunde mit 6 Paaren, 5 Wertungsrichtern, Nr. 11 im ersten Tanz dreimal „L“. In „Wertungen erfassen“ steht: „Nr. 11, Langsamer Walzer: Mehrheit der Wertungsrichter erkennt Lift – Disqualifikation Pflicht (TSO F I 6.7.2)“. „Weiter“ geht ohne Rückfrage, danach ist der Hinweis weg. Ergebnis und Ergebnisliste: Nr. 11 auf Platz 2. Mit 5 von 5 „L“ ebenso ohne Rückfrage weiter. Siegerehrungsliste wird ohne Hinweis ausgegeben. Turnierbericht ohne Lift. Turnierende: 5 offene Punkte, der Abschluss ist gesperrt. Den Wortlaut des Punkts („Die Mehrheit der Wertungsrichter erkannte Lift, das Paar ist aber nicht disqualifiziert“) habe ich direkt am Kern ausgegeben.
- **Begründung:** Sonderfall. Anders als bei R5-BC-1 nennt das Programm die Pflicht rechtzeitig und mit Fundstelle im Erfassungsschritt, und der Abschluss bleibt gesperrt, bis der Punkt erledigt oder mit Begründung übergangen ist; dann steht er samt Text im Vermerk. Es geht also nichts still verloren. Es stört, weil die Siegerehrung vor dem Abschluss liegen kann und die Listen bis dahin einen falschen Platz zeigen: P2.
- **Ursache:** src/app/ablaufseite.cpp:7171 (weiter() fragt nicht nach); Hinweis aus src/kern/auswertung.cpp:284, Abschlusspunkt src/kern/abschluss.cpp:110

### R5-DZ-4: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** Dieselben Läufe wie R5-ES-2. Kollision auf dem letzten Platz nachgestellt, z. B. DQ von Nr. 3 nach Tanz 2 von 4: Nr. 6 und Nr. 3 beide platzGesamtVon/Bis 6, Platz 4 fehlt. Meldung vor dem Senden: „Die Prüfung meldet Fehler; die ESV nimmt die Daten so voraussichtlich nicht an.“ Der Versand geht nur trotz Fehler. In docs/anforderungen-dtv.md stehen 1.6 und 2.5 als „erfüllt“, ohne Hinweis auf 8.7.
- **Begründung:** Ja, R5-DZ-4 und R5-ES-2 beschreiben denselben Fehler und sollten als ein Befund zählen; nur bei R5-ES-2 steht zusätzlich die pauschale Freigabe, nur bei R5-DZ-4 der Katalogstand. Nach TSO C 19.1 hat das Paar keinen Platz und der frei gewordene bleibt unbesetzt. Das Schema verlangt aber eine ganze Zahl, die richtige Angabe kann nur der DTV nennen. Das Programm warnt deutlich und nennt den Platz, das Turnier ist nicht blockiert: P2.
- **Ursache:** src/esv/ergebnis.cpp:1122

### R5-ES-2: teilweise, P2

- **Art:** ausgeführt
- **Nachgestellt:** Prüfstand gegen den lokalen ESV-Nachbau, Endrunde mit 6 Paaren und 4 Tänzen, Nr. 3 disqualifiziert. Datei ausgelesen. DQ nach Tanz 1: übrige Plätze 1 bis 5, Nr. 3 mit Platz 6, KEINE Kollision. Nach Tanz 2: übrige 1, 2, 3, 5, 6, Nr. 3 ebenfalls 6, Platz 4 leer. Nach Tanz 3: übrige 1, 2, 4, 5, 6, Nr. 3 ebenfalls 6, Platz 3 leer. DQ in der Vorrunde (8 Paare): Nr. 7 und Nr. 8 beide Platz 8, Platz 7 leer. vd = 3 steht jeweils dabei. In jedem Fall genau ein Fehler-Befund, Versand nur mit „Trotzdem“. Mit zusätzlich fehlender DTV-ID eines Wertungsrichters: 2 Fehler, derselbe eine Haken gibt beide frei.
- **Begründung:** Selber Fehler wie R5-DZ-4 (Ursache und doppelter Platz), zusätzlich die pauschale Freigabe. Teilweise, weil die Kollision nicht immer eintritt, sondern davon abhängt, wo das Paar rechnerisch stand; und weil die Freigabe nicht still ist: Alle Fehler stehen einzeln mit Anzahl im Dialog, vor dem Senden kommt noch eine Rückfrage. Gegenbelege: Der Befund nennt den Platz und sagt, dass er mit dem eines anderen Paares zusammenfallen kann; die offene Regel steht in docs/schnittstelle-esv.md 8.7. Die gedruckte Ergebnisliste ist richtig („D“ ohne Platz). Sonderfall, nicht blockiert, nicht still: P2. Wie die echte ESV reagiert, ist offen; der Nachbau nimmt die Datei an.
- **Ursache:** src/esv/ergebnis.cpp:1122; Freigabe src/app/exportdialoge.cpp:974

### R5-ES-5: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** Echtes Hauptfenster, abgeschlossenes DTV-Turnier mit esvErstellt und esvAngenommen gesetzt (nicht wirklich gesendet). Auf den Seiten geändert und die ESV-Datei vorher und nachher verglichen: DTV-ID eines Wertungsrichters: Datei anders, beide Merker bleiben, kein Vermerk. Name eines Wertungsrichters von Hand: Datei anders, Merker bleiben, ein Vermerk. Nachname eines von Hand gemeldeten Starters: Datei anders, Merker bleiben. Die Abschlussliste meldet jedes Mal weiter „ESV-Ergebnis von der ESV angenommen“. Starter aus der ESV: Feld gesperrt, Datei gleich.
- **Begründung:** Kein Hinweis und keine Sperre auf diesen Wegen gefunden; aenderungGesperrt wird auf den Stammseiten nicht gefragt. Gegenbelege: Namen aus der ESV sind gesperrt, erneutes Senden ist jederzeit möglich, Plätze und Wertungen sind nicht betroffen. Sonderfall nach dem Abschluss, den der Anwender selbst auslöst; lokal geht nichts verloren, und das Ergebnis bleibt richtig. Beim Verband bleibt aber eine falsche ID oder ein falscher Name stehen, während das Programm „angenommen“ meldet. Deshalb P2, nicht P1. Bei der WDSF gibt es schon einen Vergleich (wdsfUploadVeraltet, auswertung.cpp), bei der ESV nicht.
- **Ursache:** src/app/stammseiten.cpp:728

### R5-KW-1: widerlegt

- **Art:** ausgeführt
- **Nachgestellt:** Eigenes Programm gegen die fertigen Objekte, echte Seite „Starter“, echter Knopf „Löschen …“. Paar 3 (höchste Nummer) mit 19,99 € bar bezahlt: Es kommt keine Rückfrage, sondern die Meldung „Für … sind Startgeld-Buchungen vorhanden. Das Paar kann deshalb nicht gelöscht werden; bitte stattdessen in den Turnieren abmelden.“ Danach 3 Starter, 1 Zahlung, nächste ID 4. Gegenprobe ohne Zahlung: Rückfrage kommt, Paar gelöscht, neues Paar bekommt ID 3, bezahlt 0,00 €, offen 19,99 €. Nur beim direkten Aufruf der Kernfunktion entferneStarter erbt das neue Paar mit ID 3 die 19,99 € (offen 0,00 €).
- **Begründung:** Die genannten Schritte führen nicht zum Fehler: StarterSeite::loesche sperrt bei vorhandenen Buchungen und der Kommentar dort nennt genau diesen Fall. Der einzige andere Aufrufer, der ESV-Abgleich (src/esv/esvimport.cpp:1343), löscht nur Starter ohne Buchungen (gelesen). Der Text steht auch im gebauten Programm. Rest, der bleibt: Die Sperre wird nur vor der Rückfrage geprüft, nicht noch einmal nach dem Ja. Bucht genau während der offenen Rückfrage eine Kasse im Netz für dieses Paar, wird trotzdem gelöscht (im Prüfprogramm simuliert, nicht über zwei echte Rechner). Das ist ein Fenster von Sekunden; ohne Verbindung nimmt ein Arbeitsplatz keine Zahlung an, es kann also keine später nachkommen. Für sich wäre das P3.
- **Ursache:** src/app/stammseiten.cpp:2048 (Sperre); Rest: src/app/stammseiten.cpp:2085-2092

### R5-KW-2: widerlegt

- **Art:** ausgeführt
- **Nachgestellt:** Dasselbe Programm: Das Löschen des Paares mit Zahlung wird abgelehnt, Starter und Buchung bleiben, die Lage entsteht nicht. Nur nach direktem Aufruf von entferneStarter im Kern: Rücknahme „Der Starter ist nicht (mehr) in der Starterliste.“, Quittung „Starter 3 gibt es nicht.“
- **Begründung:** Die beschriebenen Folgen im Kern stimmen, aber der Anwender kommt über „Löschen …“ nicht dorthin. Die Meldung verweist auf das Abmelden; dabei bleibt der Starter samt Buchung erhalten. Rest, der bleibt: Die Sperre wird nur vor der Rückfrage geprüft, nicht noch einmal nach dem Ja. Bucht genau während der offenen Rückfrage eine Kasse im Netz für dieses Paar, wird trotzdem gelöscht (im Prüfprogramm simuliert, nicht über zwei echte Rechner). Das ist ein Fenster von Sekunden; ohne Verbindung nimmt ein Arbeitsplatz keine Zahlung an, es kann also keine später nachkommen. Für sich wäre das P3.
- **Ursache:** src/app/stammseiten.cpp:2048 (Sperre); Folge im Kern: src/kern/startgeld.cpp bucheZahlung

### R5-KW-4: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** vergleicheZahlungen und berechneStartgeld aufgerufen, kein Aufbau mit zwei Rechnern. Zahlung 20 € bar an K1 am 13.03., volle Rücknahme 20 € bar an K2 am 14.03., älterer Stand ohne beide: 0 Buchungen nachzutragen. Abrechnung vorher: gesamt 0,00 €, 13.03. = 20,00 €, 14.03. = −20,00 €, K1 = 20,00 €, K2 = −20,00 €; nachher gibt es keine dieser Zeilen mehr. Gegenproben: andere Zahlart 2 nachzutragen, Teilerstattung 5 € 2 nachzutragen, Rechner kennt nur die Zahlung 1 nachzutragen.
- **Begründung:** Wörtlich gäbe „stiller Verlust“ P1: Zwei Geldbuchungen fehlen ohne Meldung im Journal. Dagegen steht: Gesamtsumme, Zahlart und Stand des Paares bleiben richtig, niemand zahlt doppelt oder zu wenig. Falsch ist nur die Aufteilung je Tag und Kasse, K1 hat 20 € mehr und K2 20 € weniger in der Kassette als gebucht. Der Auslöser ist selten: Hauptrechnerwechsel auf eine ältere Datei, beide Buchungen danach, volle Erstattung, gleiche Zahlart und dazu andere Kasse oder anderer Tag. Das Aufheben ist gewollt (src/kern/startgeld.h:124, tst_startgeld), Tag und Kasse sind dabei nicht bedacht. Deshalb P2.
- **Ursache:** src/kern/startgeld.cpp:263-273

### R5-KW-5: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** Echter SicherungsDialog, Sicherung ohne Zahlungen, danach 19,99 € bar an K1 und 15,00 € Überweisung an K2. Die Rückfrage nennt Anzahl (2 zu 0), Summe (34,99 € zu 0,00 €) und je Buchung Paar und Betrag, aber weder Zeit noch Zahlart noch Kasse. Danach 0 Zahlungen, Paar 1 offen 19,99 €; die Meldung nennt nur den Dateinamen des vorigen Stands. Dieser Stand (…_vor-wiederherstellen.json) enthält beide Buchungen und ließ sich zurückholen, samt Zeit und Kasse.
- **Begründung:** Kein stiller Verlust: Der Anwender ersetzt den Stand ausdrücklich, die Rückfrage nennt jede fehlende Buchung, und der vorige Stand wird vorher gesichert und laut Dokumentation nie aufgeräumt. Aus ihm lässt sich die Abrechnung mit Buchungsjournal drucken (Zeit, Zahlart, Kasse; gelesen), dafür muss man aber hin und her wiederherstellen. Der Vergleich mit Prüfliste gehört zum Netzbetrieb; am Einzelplatz fand ich keine Nachtragsliste, neu gebucht wird mit der aktuellen Zeit (gelesen). Das ist lästige Handarbeit und eine verschobene Tagesabrechnung, also P2.
- **Ursache:** src/daten/sicherung.cpp:541-553; src/app/sicherungsdialog.cpp:315-317

### R5-MP-1: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** Urkunden erzeugt, gemessen und als PDF angesehen: Feld 160 mm, 20 pt fett. 33 Zeichen = 119 mm und 39 Zeichen = 138 mm passen. „Christopher Baumgartner / Katharina Westermann“ (46 Zeichen) = 168 mm, auf dem Blatt „… / Katharina Wester…“. „Maximilian Mustermann-Beispiel / Anna-Katharina Musterfrau“ wird „… / Anna-Kath…“. 84 Zeichen: „Alexander-Konstantin Baumgartner-Schönfel…“, die Partnerin fehlt ganz. Druckstatistik gekuerzteTexte bleibt 0, Dokument ohne Fehler und Warnung.
- **Begründung:** Stört: Die Urkunde ist für diese Paare unbrauchbar, betroffen sind Namen ab etwa 43 Zeichen, also nicht der Regelfall, aber an vielen Turniertagen einer. Nicht P1: Es geht kein Datum verloren, das Ergebnis stimmt, der Druck führt immer über die Vorschau, das „…“ ist dort und auf dem Blatt zu sehen. Eine eigene Gestaltung ist vorgesehen, ob sie lange Namen besser setzt, habe ich nicht geprüft. Eine Meldung gibt es nicht.
- **Ursache:** src/druck/urkunden.cpp:790 (Feld einzeilig, 20 pt); src/druck/zeichnen.cpp:1262 (Kürzung, ungezählt)

### R5-MP-2: bestätigt, P3

- **Art:** ausgeführt
- **Nachgestellt:** Dieselben Namen in beiden Listen gedruckt. 46 und 58 Zeichen: nichts gekürzt (0). 84 Zeichen mit vier Doppelnamen: Siegerehrungsliste 6 Kürzungen („Viktoria-Charlotte Wiedemann-Lauten…“), Verein dort vollständig. Ergebnisliste 30 Kürzungen („Viktoria-Charlotte Wiedeman…“, „Niederhochstadt-Ober…“).
- **Begründung:** Kleinigkeit: Die Listen brechen auf drei Zeilen um, erst danach wird gekürzt; das steht so im Quelltext (zeichnen.cpp:300). Es trifft nur Paare, bei denen beide Partner doppelte Vor- und Nachnamen haben. Es fehlen die letzten Buchstaben eines Namens, die Kürzung ist auf dem Blatt zu sehen. Übliche und auch längere Namen stehen vollständig da.
- **Ursache:** src/druck/zeichnen.cpp:158 (Grenze von drei Zeilen: :300)

### R5-MT-1: teilweise, P3

- **Art:** ausgeführt
- **Nachgestellt:** 9 Paare, Finale mit 6, ohne Wertungen. Genannter Weg (erst Rückzug, dann Nachrücken): nachrueckKandidaten ist vorher {17}, nach dem Rückzug von Nr. 12 leer; der Rückzugsdialog bietet bei WDSF keinen Nachrücker (rueckzugdialog.cpp:27, gelesen), und bei absoluter Wertung ist „Nachrücken“ ausgeblendet (ablaufseite.cpp:2905, gelesen). Umgekehrte Reihenfolge (erst Nr. 17 nachrücken, dann Nr. 12 zurück) und Disqualifikation von Nr. 12 mit anschließendem Nachrücken: „Qualifizierte Paare“ und Tablet führen 7 Paare samt Nr. 12 ohne Vermerk, Druck „7 von 9 Paaren erreichen die Endrunde“. Die Vorstellungsliste nennt nach der umgekehrten Reihenfolge richtig 6 ohne Nr. 12.
- **Begründung:** Die falsche Zahl gibt es, der beschriebene Auslöser ist bei der WDSF aber gesperrt: Nach einem Rückzug rückt dort niemand nach (Handbook 1.22). Ohne Nachrücker ist die Liste richtig, auch das zurückgezogene Paar hatte sich qualifiziert. Es bleibt ein Umweg bei Turnieren ohne absolute Wertung, den das Handbuch nicht vorsieht. Kein falsches Ergebnis, die Vorstellungsliste stimmt: Kleinigkeit. Bei TAF wäre der Weg regulär, TAF ist zurückgestellt.
- **Ursache:** src/kern/rundenablauf.cpp:1049; src/druck/listen.cpp:2108

### R5-MT-2: bestätigt, P3

- **Art:** ausgeführt
- **Nachgestellt:** Endrunde mit 6 Paaren, 5 Wertungsrichtern, 2 Tänzen vollständig erfasst, Ablauf noch bei „Wertungen erfassen“. Serverantworten mit leitungTurnier/leitungTeil aus den fertigen Bibliotheken erzeugt und durch das echte app.js gezeichnet (nachgebautes DOM, kein Browser). Reiter Wertung: „Stand: ausgewertet“, Summen 2 bis 12, Plätze 1 bis 6, kein Hinweis. Reiter Ergebnis im selben Moment: „Ergebnis steht noch nicht fest – nicht verlesen und nicht veröffentlichen.“ (abgeschlossen=false, steht=false).
- **Begründung:** Normaler Ablauf, aber die Plätze sind aus den erfassten Zetteln richtig gerechnet; nichts geht verloren, nichts ist blockiert. Die Ansicht steht nur nach Kopplung der Turnierleitung offen. Zum Verlesen dienen Ergebnis und Siegerehrungsfolge, und dort steht die Warnung. Falsch würde eine Ansage nur, wenn jemand aus der Wertungstabelle vorliest und danach noch korrigiert wird. Deshalb Kleinigkeit und nicht P2. Gegenbeleg gesucht: Weder teilWertung (Server) noch teilWertung (app.js) kennt das Merkmal „steht“; docs/tablet-turnierleitung.md nennt den Hinweis nur beim Ergebnis.
- **Ursache:** src/server/leitungsdaten.cpp:749

### R5-MT-11: bestätigt, P3

- **Art:** ausgeführt
- **Nachgestellt:** Headless Chrome, echte Seite /tablet vom digi_testserver, ungekoppelt (die Überwachung halteVerbindung ist dieselbe). Server 0,5 s nach dem Laden mit SIGSTOP angehalten: in 45 s kein Hinweis (2 von 2 Läufen). Gegenprobe, 7 s nach dem Laden angehalten, also nach dem ersten „puls“: Hinweis nach 11 s. Das Neuverbinden ist nur gelesen: onclose und der Wächter setzen zuletzt auf 0, die Lücke beginnt also nach jedem Verbinden neu. Die Meldung beim Tippen ist ebenfalls nur gelesen (api bricht nach 8 s ab, zeigeAlter).
- **Begründung:** Sonderfall: Der Abriss muss lautlos sein und in das Fenster bis zum ersten puls fallen (höchstens 5 s, der Takt läuft am Server durch). Meldet der Browser das Ende der Verbindung, kommt der Hinweis sofort. Der Stand war beim Verbinden frisch geladen, kein Ergebnis wird falsch, kein Verlust; jeder Abruf (Tippen, im Zeitplan alle 30 s) deckt es auf. Tritt es ein, bleibt der alte Stand aber unbemerkt stehen, bei wackligem WLAN wiederholt möglich. Wegen des engen Fensters P3.
- **Ursache:** src/server/web/app.js:238

### R5-NP-1: bestätigt, P1

- **Art:** ausgeführt
- **Nachgestellt:** Eigenes Testprogramm (w/G2/g2.cpp) gegen die fertigen Bibliotheken: ein Hauptrechner, zwei Arbeitsplätze, TLS auf localhost, Sperrverfall auf 800 ms verkürzt (echt 30 s, netzbetrieb.cpp:85). Der Arbeitsplatz übernimmt Empfangenes wie Netzansicht::uebernehme über mitEmpfangenemKopf. Flächen: AP trägt „AP/Parkett“ ein, bestätigt; Netz weg, Sperre verfällt; HR ändert auf „AP/HR-berichtigt“, legt „HR-neu“ an, speichert, gibt frei. AP zurück: hält die Sperre, Ampel grün, zeigt „AP/Parkett“, obwohl empfangen() beide HR-Flächen enthält. Nächste Eingabe am AP: Die HR-Datei enthält nur noch „AP/Parkett“, HR-neu ist weg, auch am zweiten Arbeitsplatz. 0 Meldungssignale, Prüfliste AP 0, HR 0. Ebenso nach dem Aufheben der Sperre am HR und bei Stammdaten (HR-Titel fällt auf „Herbstpokal“ zurück). Hat der AP schon ohne Netz eingegeben, geschieht das beim Wiederverbinden, ohne weitere Eingabe.
- **Begründung:** P1, stiller Verlust im Sonderfall: nötig sind eine gehaltene Seite am AP, mehr als 30 s Unterbrechung (oder Aufheben am HR) und eine Änderung derselben Daten am HR in dieser Zeit. Kein P0, weil das nicht der normale Ablauf ist. Gegenbelege: Hält der HR die Seite beim Wiederkommen noch, wird der AP korrekt abgemeldet (1 Meldung, HR-Stand bleibt). Ohne Unterbrechung bekommt der HR die Sperre nicht. Für den freigegebenen Fall fängt nichts ab. Der HR zeigt laut Quelltext nur 6 s lang „Änderung von … übernommen“ (netzuebernahme.cpp, kopfteil), ohne zu sagen, dass seine eigene verschwunden ist. pruefeEigeneSperren sieht eine Meldung für die verfallene Sperre ausdrücklich vor, sie greift hier nicht, weil die Sperre beim Anmelden neu erteilt wird.
- **Ursache:** src/app/netzbetrieb.cpp:315 (kopfsperreAntwort: erneut erteilt ohne Vergleich); dazu src/app/netzhauptrechner.cpp:85

### R5-NP-2: bestätigt, P1

- **Art:** ausgeführt
- **Nachgestellt:** Turnier am AP gehalten, Netz weg, drei Eingaben, danach Ende, Neustart mit derselben Kennung, Verbinden. Vier Lagen mal drei Enden (12 Läufe). Volle Platte über RLIMIT_FSIZE=0 nachgestellt, keine echte volle Platte. Beide Ordner gesperrt oder Platte voll: während der Arbeit 0 Meldungen, Status nur „1 Eingabe(n) nicht übertragen“, laufend/ leer. Beim ordentlichen Beenden kommt die Meldung „ist an diesem Rechner gesichert und wird beim nächsten Verbinden … übertragen“ mit leerem Pfad; auf der Platte liegt nichts. Nach dem Verbinden: HR weiter „Turnier 1“, Prüfliste 0, keine Meldung. Nach einem Absturz dasselbe. Gegenprobe ohne Störung: „gewertet 3“ kommt jedes Mal an.
- **Begründung:** P1, stiller Verlust mit falscher Zusicherung, am unteren Rand: Netzausfall, nicht beschreibbarer Datenordner und Programmende müssen zusammentreffen. Gegenbelege: Bleibt das Programm offen, kommt nach der Rückkehr des Netzes alles an (in allen vier Lagen „gewertet 3“). Ist nur laufend/ gesperrt, rettet beim ordentlichen Beenden die Prüfliste die Eingabe (1 Eintrag, nach dem Neustart gemeldet); nach einem Absturz ist sie auch dann weg. Der einzige Hinweis während der Arbeit ist eine FEHLER-Zeile im Netzprotokoll. Nicht geprüft: ob die Meldung beim Schließen des ganzen Programms noch sichtbar wird; gemessen ist das Signal. Den Text des Turnierfensters habe ich nur gelesen.
- **Ursache:** src/app/netzbetrieb.cpp:2972 (Ergebnis von schreibeLaufend verworfen) und src/app/netzbetrieb.cpp:3507 mit 3610 (leerer Pfad nach gescheitertem sichereEingabe gilt als gesichert)

### R5-NP-3: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** HR meldet über setzeSpeicherpruefung „Kein Platz“ und schreibt nicht mehr; letzter Stand auf der Platte „gesichert“. AP bucht eine Zahlung und wertet „gewertet“, beides bestätigt: genau eine Meldung, für die Zahlung, keine für die Wertung; AP grün, laufend/ leer. Danach fünf Ausfälle. Beide aus, Turnier offen: HR „gesichert“, Prüfliste nur Startgeld, Wertung ohne Hinweis weg. HR aus, AP merkt es und stürzt dann ab: ebenso weg. Turnier vorher geschlossen, nur HR aus oder AP ordentlich beendet: „gewertet“ liegt jeweils mit Meldung in der Prüfliste. Kopf-Ausschnitte nur gelesen (kopfteilErledigt bekommt ungesichert nicht).
- **Begründung:** P2: Der Ausgangsfehler ist nicht still. Laut Quelltext zeigt der HR rot „Nicht gespeichert!“ und öffnet ein Fenster „Speichern fehlgeschlagen“ (veranstaltungsdatei.cpp, zeigeNichtGespeichert und meldeSpeicherfehler), der nächste Versuch folgt mit der nächsten Änderung. Verloren geht erst etwas, wenn das übergangen wird und danach HR und AP beide unsauber enden, während das Turnier offen ist. Drei von fünf Ausfallarten fängt die Prüfliste ab. Es fehlt der Hinweis am AP, den es für Check-in und Startgeld gibt. Wer den Verlust für sich gewichtet, käme auf P1; dagegen sprechen die deutliche Warnung am HR und die Kette der Bedingungen.
- **Ursache:** src/app/netzbetrieb.cpp:3084 (apErledigt gibt ungesichert nicht an turnierErledigt und kopfteilErledigt weiter)

### R5-NP-4: teilweise, P2

- **Art:** ausgeführt
- **Nachgestellt:** HR vom Netz getrennt, zweiter Rechner stellt die Kopie bereit, am alten Turnier 1 auf „am alten gewertet“ geändert, eine Zahlung gebucht, gespeichert. Netz zurück: alter Rechner abgelöst, Text „Dort geht es weiter … Hier die Bereitstellung beenden. Soll doch dieser Rechner Hauptrechner sein: dort beenden, dann hier neu bereitstellen.“, nichts über eigene Eingaben seit der Trennung. Danach beendet und als Arbeitsplatz verbunden: angezeigter Stand „Turnier 1“, 0 Zahlungen, Prüfliste 0, 0 Meldungen. In seiner Datei steht weiter „am alten gewertet“.
- **Begründung:** P2: Nichts wird gelöscht, der Stand bleibt in der Datei des alten Rechners, und ein Hinweis besteht, nur am anderen Gerät. Deshalb „teilweise“: Der neue HR zeigt „ACHTUNG: hat … abgelöst, Stand prüfen“ und erklärt „Wurde hier eine ältere Kopie geöffnet, fehlen die neueren Eingaben: Dann hier die Bereitstellung beenden und am anderen Rechner neu bereitstellen“. Dasselbe steht in docs/hilfe-turniertag.md:296, dort auch der Rat, den ausgefallenen alten HR ausgeschaltet zu lassen. Richtig bleibt: Am abgelösten Rechner, wo die Eingaben gemacht wurden, fehlt der Hinweis, und wer seiner Aufforderung folgt, lässt auch die Warnung am neuen verschwinden (danach Statuszeile normal, Konflikttext leer). Sonderfall: zwei bereitgestellte Rechner und Weiterarbeit am getrennten.
- **Ursache:** src/app/netzstatus.cpp:118 (rollenkonfliktText, Zweig hoechsteAmtszeit > eigeneAmtszeit)

### R5-PF-1: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** Vorrunde, 16 Paare, 5 Wertungsrichter, 12 Kreuze, alle 400 Felder über Tastenereignisse getippt und übernommen. Danach steht der Fokus auf „Weiter“. Bild auf bis Zettel B: Marke im ersten Feld, Fokus im Zettel. „0“ und „1“ bei Nr. 112 und 113: Haken, Zettelleiste (alle „erfasst“) und „12 von 12“ unverändert, Statuszeile leer, 0 Vermerke. In allen fünf Tänzen getauscht: Kreuze 112 von 15 auf 10, 113 von 10 auf 15, „Weiter“ geht ohne Rückfrage zur Qualifikation. Nur eine Taste „0“: „11 von 12“, Status „1 davon mit abweichender Kreuzzahl“, „Weiter“ bleibt aktiv und geht ohne Rückfrage.
- **Begründung:** Stört: Dass ein Zettel vor dem Ende der Runde änderbar ist, ist der vorgesehene Weg zum Berichtigen; im Feld sieht man die Änderung sofort. Ein falsches Weiterkommen braucht zwei gegenläufige Fehltasten im selben Tanz und Paare, die höchstens ein bis zwei Kreuze trennen; ein Tausch in einem Tanz ergab 14 zu 11 und änderte nichts. Eine einzelne Fehltaste wird angezeigt. Das Programm schützt an anderer Stelle selbst davor (Fokus auf „Weiter“, „Eine Taste soll keinen fertigen Zettel ändern“), nach Bild auf nicht mehr. Darum kein P3, aber auch nicht P1.
- **Ursache:** src/app/zetteltabelle.cpp:216 (eingetragen) ohne Prüfung auf übernommenen Zettel; src/app/ablaufseite.cpp:5700 (meldet nur die Kreuzzahl)

### R5-PF-2: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** 24 Paare, Zwischenrunde angelegt, dann in den Daten der beendeten Vorrunde die Kreuze von Platz 12 und 13 getauscht (Stand wie nach „Korrektur“ auf der Seite „Runden“, diesen Bedienweg selbst nicht durchgespielt). Hinweis sichtbar in Wertung der Zwischenrunde, auch nach vollständiger Erfassung. Im Schritt Qualifikation kein Hinweis; „Endrunde anlegen“ läuft mit 0 Rückfragen durch. Auch in der Rundenermittlung der Endrunde kein Hinweis. In Wertung und Ergebnis der Endrunde und als offener Punkt am Turnierende steht er wieder.
- **Begründung:** Stört: Der Hinweis fehlt genau an der Entscheidungsstelle, steht aber unmittelbar davor und danach wieder, und vor dem Abschluss als offener Punkt (TSO C 16.2). Ein falsches Ergebnis geht also nicht still hinaus. Der Schaden ist, dass die Endrunde mit falschem Feld getanzt sein kann, wenn der Hinweis vorher überlesen wurde. Sonderfall: Korrektur nach angelegter Folgerunde.
- **Ursache:** src/kern/ablaufhinweise.cpp:476 (nur Wertung und Endrundenergebnis); dazu src/app/ablaufseite.cpp:3982 (prüft nur die Runde unmittelbar davor)

### R5-SE-1: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** Prüfstand, 24 Paare, 5 Wertungsrichter, 4 Tänze (statt 1 Tanz und 3 Wertungsrichter). Vorrunde Vorgabe 12, 1. Zwischenrunde Vorgabe 6, großer Gleichstand, Turnierleitung wählt mit Begründung die 2. Zwischenrunde. Kreuzvorgabe dort: bei 13 Paaren 6, bei 14: 7, bei 16: 8, bei 19: 9. Kein Hinweis auf die Abweichung. Danach kein Vorschlag („Die Paarzahl der nächsten Runde ist nicht gewählt“). Schnittbewertung direkt am Kern, Teiler 7: Endrunde mit 6 nur als Entscheidung des Turnierleiters („Geplant ist eine Zwischenrunde mit 7 Paaren“), zugleich Zwischenrunde mit 7 „Höchstens 2 Zwischenrunden“. Mit Teiler 6: Endrunde mit 6 ist Pflicht und wird vorgeschlagen.
- **Begründung:** Regeltext stützt die Behauptung: F I 6.5.4.3 (mit dem ursprünglichen Teiler fortfahren, Kreuzvorgabe analog), 6.5.4.1 (Hälfte gilt nach zweiter Zwischenrunde nicht), 6.7.3 (sechs für die Endrunde). Milderung: braucht nach der 1. Zwischenrunde einen Gleichstand von Platz 6 oder besser bis mindestens 14, bei mehreren Tänzen und fünf Wertungsrichtern sehr unwahrscheinlich; die Vorgabe ist sichtbar und änderbar; die Endrunde mit sechs bleibt mit Begründung wählbar. Gerechnet wird richtig, nur die Vorgabe ist falsch. Grenzfall zu P1 (kann andere Finalisten ergeben), wegen der Seltenheit P2.
- **Ursache:** src/kern/ablauf.cpp:127

### R5-TL-1: bestätigt, P1

- **Art:** ausgeführt
- **Nachgestellt:** Einzel, 12 Paare: Vorrunde 5 von 5 Zetteln und beendet, Endrunde teilweise gewertet, mit „Zurück“ zur Rundenermittlung der Vorrunde: Knopf „Neu auslosen …“ sichtbar und aktiv. Rückfrage nur „Für diese Runde liegt bereits eine Auslosung vor. Sie wird ersetzt; bereits gedruckte Zettel und Listen werden ungültig.“ Danach andere Gruppen, Kreuze unverändert, 0 neue Vermerke. Zusätzlich, über die Behauptung hinaus, Formation Regionalliga (2 Teams im Kleinen Finale, 6 Wertungsrichter, Wertung 3 zu 3, ausgewertet): „Neu auslosen …“ lost auch die Gruppen der Wertungsrichter neu. Bei 8 Neulosungen wechselte das Ergebnis zwischen „84 Platz 6, 88 Platz 7“ und umgekehrt, je nach unterer Gruppe, ohne Hinweis und ohne Vermerk.
- **Begründung:** Falsches Ergebnis im Sonderfall: Bei Formationen entscheidet bei Gleichstand die untere Gruppe, und die Neulosung vertauscht nachträglich die Plätze der schon gewerteten Runde. Beim Einzel allein wäre es P2: Die Kreuze und Plätze bleiben, nur die getanzte Einteilung geht ohne Spur verloren. Gegenbelege: Man muss zurückblättern und die Rückfrage bestätigen, der Auslöser ist also unwahrscheinlich; die Rückfrage nennt aber weder Wertungen noch Ergebnis. Die Seite „Runden“ sperrt denselben Griff ausdrücklich (runden.cpp:1044).
- **Ursache:** src/app/ablaufseite.cpp:4324 (lose prüft weder Wertungen noch beendet; loseWrGruppen in :4331)

### R5-UX-2: bestätigt, P3

- **Art:** ausgeführt
- **Nachgestellt:** Turnier mit 3 und mit 4 Wertungsrichtern, Genehmigung in der Prüfung eingetragen, bis zum Turnierende gespielt, Häkchen angeklickt: 0 Rückfragen, abweichungGenehmigt sofort falsch, Vermerk „Bestätigung der Genehmigung der Wertungsrichterzahl zurückgenommen.“ Erneut angehakt: Eingabe „Genehmigt durch, am:“ verlangt, danach wieder genehmigt. Der Text neben dem leeren Häkchen lautet weiter „… genehmigt (Sportwart, 1.12.)“, die Zahl der offenen Punkte blieb gleich (4 bzw. 5).
- **Begründung:** Kleinigkeit: Ein Häkchen lässt sich durch Anklicken abwählen, das ist üblich. Der Name bleibt daneben stehen, erneutes Anhaken stellt alles in Sekunden her, Rücknahme und neue Bestätigung stehen nachvollziehbar im Bericht. Ergebnis und Ablauf sind nicht betroffen. Unschön ist, dass die Rücknahme nicht als offener Punkt erscheint.
- **Ursache:** src/app/ablaufseite.cpp:2225-2238

### R5-VL-2: widerlegt

- **Art:** ausgeführt
- **Nachgestellt:** Einzelplatz, echtes Hauptfenster in zwei getrennten Programmläufen mit derselben Veranstaltungsdatei. Lauf 1: Datei geöffnet, Videofenster geöffnet: keine Warnung, speichereVorlagen gesetzt; Vorlage „TSC Rot-Weiß“ über setzeVorlagen übernommen (nicht durch den Editor geklickt), Veranstaltung gilt als geändert, Datei geschlossen. Lauf 2: „TSC Rot-Weiß“ steht in der Liste und ist gewählt, keine Warnung. Hauptrechner nur gelesen: Videobetrieb::oeffne setzt speichereVorlagen immer, wenn nicht nurAnsicht; nurAnsicht schaltet im Betrieb nur NetzAnbindung::empfangen ein, und nur im Modus Arbeitsplatz (netzdialoge.cpp:1035-1037).
- **Begründung:** Die Vorlage fehlt nur in der Probe des Prüfers. --video-bedienen legt ein VideoSteuerung mit Beispieldaten im Speicher an, ohne Hauptfenster, ohne Datei und ohne speichereVorlagen (videobedienprobe.cpp:242-243); deshalb erscheint die Warnung und nach dem Neustart ist alles weg. Am Einzelplatz und am Hauptrechner liegen Vorlagen in der Veranstaltungsdatei und überstehen den Neustart. An einem Arbeitsplatz im Netz erscheint die Warnung zu Recht. Vorlagen gehören zur Veranstaltung: In einer anderen Veranstaltung stehen sie nicht von selbst. Kein Programmfehler; verbessern ließe sich nur die Probe (Rückruf setzen).
- **Ursache:** src/app/videobedienprobe.cpp:243

### R5-WC-1: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** WDSF Open, 20 Paare, 7 Wertungsrichter, 2 Tänze, Kreuzwertung; exportiereHtml mit Voreinstellungen (ergebnisErstNachAbschluss=ja), englisch. Nur erste Runde gewertet: keine Seite mit Einzelkreuzen. Erste Runde beendet und zweite angelegt, Turnier läuft noch: turnier-1-runde-1.html enthält „Marks per adjudicator“ mit 168 Kreuzen (12 Paare × 7 × 2). Ein DTV-Turnier verhält sich gleich. Der Live-Export ist nicht ausgeführt, nur gelesen: liveexport.cpp:132 hat dieselbe Vorgabe „wertungen“ = ja.
- **Begründung:** Die Regeltexte tragen die Behauptung: WDSF Rules E.8.6.1 lässt nach einer Vorrunde nur die Weitergekommenen und die Plätze der Ausgeschiedenen zu; Chairperson's Handbook 3.2 nennt Wertungen der ersten Runde als Beispiel. Gegenbelege gesucht: Der Schalter einzelwertungenVeroeffentlichen steht nur in taf-2027.json, der Dialog weist nur für TAF darauf hin, in annahmen.h gibt es nur die Festlegung für AJS (dort werden keine Einzelwertungen gezeigt). Abschaltbar ist es von Hand („Wertungen je Wertungsrichter zeigen“), und veröffentlicht wird nur, wenn jemand exportiert oder den automatischen Export einschaltet. Normaler Ablauf und Regelverstoß ohne Warnung, aber kein falsches Ergebnis, kein Verlust, nichts blockiert: P2. Zur Behebung: Nach dem Ende verlangt E.8.6.4 die Einzelwertungen, ein dauerhaftes Nein im Regelwerk wäre also auch falsch.
- **Ursache:** src/html/seitenbau.cpp:508

### R5-WR-1: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** endzeitDesTurniers liefert für Stage Solo weiblich Juvenile I und Disco Dance Solo Juvenile II 21:00, Disco Junior I 22:00, Junior II 23:00, genau wie für Einzel. Planprüfung mit Siegerehrung von 20:45 bis 20:55 bei Stage Solo weiblich Juvenile I: 1 Stelle geprüft, 0 Befunde. Ab 21:15: Verstoß „erlaubt ist bis 21:00 Uhr“. Regeltexte: Disco O.17.3 und Stage 23.2 nennen 20, 21 und 22 Uhr, E.9.2 der allgemeinen Regeln 21, 22 und 23 Uhr; Caribbean hat die allgemeinen Zeiten. Die Zeitplanoptimierung ruft dieselbe Funktion auf (gelesen).
- **Begründung:** Stört, daher P2: Die Prüfung bestätigt einen verbotenen Plan, der Anwender merkt es nicht. Es wird aber kein Ergebnis falsch, nichts geht verloren und nichts blockiert. Betroffen sind nur Kinder und Junioren bei Stage und Disco mit Ende in der letzten Stunde vor der allgemeinen Grenze. Gegenbeleg gesucht: Weder regeln.offen noch annahmen.h noch die Dokumentation nennen eine bewusste Abweichung.
- **Ursache:** src/kern/planregeln.cpp:45

### R5-WR-2: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** Import SOLO LATIN, WORLD CHAMPIONSHIP, ADULT ohne Geschlecht im Namen: Wettbewerbsart „Einzel“, keine Startsperre wegen der Art, erste Runde wird angelegt. Absolute Wertung gilt bei 24, 12 und 6 Startern als vorgesehen, bei 6 ist das Finale gleich so angelegt. Mit „Female“: SoloWeiblich, keine absolute Wertung. OPEN JUVENILE I: 5 Tänze ohne, 3 mit „Female“. Vergleich JAZZ SOLO: Start gesperrt. Solotänze ab dem Viertelfinale nicht eigens ausgeführt.
- **Begründung:** Der Ablauf wäre falsch, der Auslöser ist aber ein Sonderfall: Die Solo-Regeln I.5 kennen nur Female und Male, der Name nennt das normalerweise, und Solo-Titelturniere gibt es nur nach besonderem Beschluss. Der Importbericht sagt es ausdrücklich und verlangt, die Wettbewerbsart zu wählen; dafür gibt es passende Arten. Dazu fallen absolute Wertung oder fünf Tänze bei Juvenile I im Saal auf. Nicht still, daher P2 statt P1. Dass andere unklare Disziplinen sperren, diese nicht, bleibt eine Lücke.
- **Ursache:** src/wdsf/wdsfimport.cpp:361

### R5-WR-3: bestätigt, P3

- **Art:** ausgeführt
- **Nachgestellt:** Import „WDSF PD Teacher & Student Latin“ mit Disziplin LATIN: Einzel, WDSF PD Open, PD Adult, 5 Tänze, erste Runde wird angelegt; mit SMOOTH ebenso, 4 Tänze. Mit „TEACHER & STUDENT“ in der Disziplin: Start gesperrt. In allen drei Fällen nennt der Importbericht den Wettbewerb beim Namen, sagt, dass er als gewöhnliches Paarturnier läuft, und bittet um Prüfung.
- **Begründung:** Der Sachverhalt stimmt, ist aber offen ausgewiesen: Hinweis im Bericht und „Teacher & Student“ unter regeln.nichtUmgesetzt. Ein falscher Ablauf ist nicht belegbar, denn in den vorliegenden WDSF-Unterlagen steht für Teacher & Student kein eigenes Wertungs- oder Rundenverfahren, nur der Verweis auf gesonderte Regeln. Seltener Wettbewerb, nichts geschieht still: Kleinigkeit, nämlich die uneinheitliche Sperre je nach Datenfeld.
- **Ursache:** src/wdsf/wdsfimport.cpp:1134

### R5-WS-1: bestätigt, P1

- **Art:** ausgeführt
- **Nachgestellt:** Eigenes Programm gegen die fertigen Bibliotheken, planeWdsfUpload neben gesamtergebnisImTurnier. Finale mit 6 Paaren, Nr. 16 Verletzung bzw. Aufgabe ab dem ersten Tanz (abTanz 0): Programm Platz 6, nieGestartet = falsch, 6 gestartet; gesendet „Withdrawn“ ohne Platz und ohne Runden, kein Hinweis im Plan, nur die Zeile „zurückgezogen“. Vorrunde mit 9 Paaren, Nr. 18 verletzt ab Tanz 0: Programm Platz 9, gesendet „Withdrawn“ ohne Platz. Gegenprobe ab dem zweiten Tanz: „Present“, Platz 6, 1 Runde, mit Hinweis. Im Dialog ergibt „ab Tanz“ = erster Tanz abTanz 0 (ausfalldialog.cpp:90, gelesen).
- **Begründung:** Falsches Ergebnis im Sonderfall, daher P1 und nicht P0: Ausfall gerade im ersten Tanz der ersten Runde ist selten, am Turniertag aber real. Chairperson's Handbook 1.22 wertet jedes Paar, das auf der Fläche stand, als Teilnehmer mit Platz; der Dialog trennt genau das von „nicht angetreten“. Gegenbelege: Die Schnittstellenbeschreibung nennt Verletzung als Beispiel für „Withdrawn“ (docs/schnittstelle-wdsf.md:80), und die Zeile „zurückgezogen“ steht in der Vorschau, die bestätigt werden muss. Beides deckt den fehlenden Platz nicht: Schon ab dem zweiten Tanz sendet das Programm selbst „Present“ mit Platz. Ein Warnhinweis fehlt.
- **Ursache:** src/wdsf/wdsfupload.cpp:526

### R5-WS-2: teilweise, P3

- **Art:** ausgeführt
- **Nachgestellt:** 9 Paare, Kreuzrunde und Finale mit 6 (Skating statt der genannten World Open AJS 24 mit 26 Paaren; der AJS-Fall ist nicht nachgestellt). Nr. 13 im Finale disqualifiziert, einmal vor der Runde, einmal nach der Runde: Programm 1 bis 5, Nr. 13 Platz 6, Ausgeschiedene 7, 8, 9. Gesendet 1 bis 5, Nr. 13 „Disqualified“ ohne Platz, dann 7, 8, 9. Platz 6 fehlt also. Bei Disqualifikation in der Vorrunde keine Lücke (7, 8 gesendet, Nr. 17 ohne Platz am Ende).
- **Begründung:** Die Lücke stimmt. Nicht belegt ist „einen Platz zu schlecht“: Alle übrigen Paare gehen mit genau dem Platz hinaus, den das Programm zeigt. Dass das disqualifizierte Paar den letzten Platz der Runde behält, ist eine im Regelwerk festgehaltene Nutzerentscheidung vom 2026-12-20 (regelwerk/wdsf-2027.json:135 und regeln.offen); das Handbuch ist uneinheitlich (1.4 lässt aufrücken, 1.2 und 1.11 setzen ans Ende). Wie die WDSF die Plätze nach „Disqualified“ führt, ist dokumentiert offen, und der Plan weist auf die Disqualifikation hin. Übrig bleibt, dass dieser Hinweis die Lücke für die anderen nicht nennt: Kleinigkeit.
- **Ursache:** src/wdsf/wdsfupload.cpp:519

### R5-WS-3: bestätigt, P2

- **Art:** ausgeführt
- **Nachgestellt:** Fertiges WDSF-Turnier mit Wettbewerbsnummer 4711, offenePunkteImTurnier: ohne Vermerk vier offene Punkte, keiner zum Hochladen; mit Vermerk „offen“ und nach einer Korrektur erscheint „Ergebnis nicht vollständig oder vor einer Änderung zur WDSF hochgeladen“. Absturzteil nur gelesen: m_versucht steht allein im Dialog, merkeWdsfUpload läuft erst nach d.exec(); bei einem Absturz dazwischen bleibt der Vermerk leer, also wie „nie hochgeladen“. Ein anderer Hinweis ließ sich in Kern, Assistent und Ablaufseite nicht finden.
- **Begründung:** Stört, daher P2: Kein Ergebnis wird falsch, nichts geht im Programm verloren, und das Hochladen lässt sich jederzeit gefahrlos nachholen. Vergessen ist am Turnierende aber naheliegend, und die WDSF verlangt die Ergebnisse spätestens 12 Stunden nach dem Finale (docs/wdsf-regeln-abgleich.md:229). Für die ESV gibt es einen solchen Punkt. Der Absturz genau beim Senden ist selten und fällt dem Anwender auf.
- **Ursache:** src/kern/auswertung.cpp:1500; src/app/verbandsaktionen.cpp:382-387

### R5-WS-4: bestätigt, P2

- **Art:** gelesen
- **Nachgestellt:** Kern ausgeführt: Plan erstellt, danach im Finale die Wertungen von Nr. 11 und 12 getauscht, dann merkeWdsfUpload(vollständig). Gesendet war 11 = Platz 1, 12 = Platz 2, richtig wäre umgekehrt; die Abschlussliste erinnert nicht. Kommt dieselbe Korrektur nach dem Vermerk, erinnert sie. Netzweg gelesen, nicht mit zwei Rechnern ausgeführt: Der Aufschub greift nur bei Dialogen aus einem TurnierFenster (netzdialoge.cpp:366-371), dieser hat das Hauptfenster als Elternteil; am Hauptrechner übernimmt turnierEmpfangen das Turnier ohne Aufschub (netzdialoge.cpp:592). Der Dialog nimmt keine Sperre auf das Turnier.
- **Begründung:** Die Folge wäre ein stiller falscher Stand bei der WDSF und für sich P1. Der Auslöser ist aber sehr unwahrscheinlich: Ein zweiter Rechner muss das fertig gewertete Turnier genau zwischen Öffnen und Schließen des Dialogs ändern. Wer dort korrigiert, weiß von der Änderung, und erneutes Senden behebt sie. Im Programm selbst bleibt das Ergebnis richtig. Deshalb P2.
- **Ursache:** src/app/verbandsaktionen.cpp:386

### R5-WT-1: bestätigt, P3

- **Art:** ausgeführt
- **Nachgestellt:** Browserseite /digi in headless Chrome gegen digi_testserver. Bogen der Vorrunde über die Funktionen der Seite gefüllt (nicht getippt), Netz per Chrome getrennt, abgesendet: „offline – 1 ungesendet“, „Noch nicht übertragen … wird von selbst gesendet“. Dann (a) „sperre 0“, Netz an: Kopf „verbunden“, Startseite der Endrunde, Hinweise leer, intern ungesendet=1, am Rechner „keiner“. (b) „pins aus“, Netz an: „verbunden“, „Warte auf Freigabe einer Runde …“, ebenfalls kein Wort; nur der Knopf „Abmelden“ fehlt. Nach erneuter Freigabe der Vorrunde ging der Bogen ohne Zutun mit Unterschrift hinaus (Rechner: abgesendet). Die Apps für Android und iOS sind nur gelesen: ungesendet zählt dort nur vorhandene Runden.
- **Begründung:** Kein stiller Verlust: Der Bogen bleibt am Gerät und geht bei erneuter Freigabe hinaus; am Rechner fehlt der Zettel sichtbar („x von y erfasst“, ablaufhindernis.cpp:337, gelesen), dort fällt es also auf. Auslöser ist ein doppelter Sonderfall: Abgabe ohne Netz und zugleich Ende der Freigabe, bevor das Gerät zurück ist. Wurde der Zettel inzwischen auf Papier nachgetragen, ist das Weitergehen sogar richtig. Dass die Runde das Gerät verlässt, ist dokumentiert gewollt. Es fehlt nur der Hinweis, daher P3.
- **Ursache:** src/server/web/digi/digi.js:672

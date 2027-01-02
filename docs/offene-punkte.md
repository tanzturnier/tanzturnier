# Offene Punkte

## Vor dem Einsatz zu klären (nicht technisch)

- Zertifizierung durch den DTV: Abgleich, Lücken und Fragen an die Geschäftsstelle in `anforderungen-dtv-2014.md` (Stufe 1), `anforderungen-esv-2015.md` (Stufe 2, Fassung 1.6) und `anforderungen-dtv.md` (Entwurf 2017); alles zusammen in `nachweise/pruefprotokoll-dtv.md`. Offen: Probe der App-Sperre auf echten Geräten (2014, 4.1), Schema der digitalen Wertungszettel (2015, 1.7), Antwort des DTV zu Nachmeldungen von Hand (2015, 5.1).
- Zulassung durch die TAF: Nach L.1 des TAF-Reglements (Stand 27.08.2026) muss für TAF-Turniere „das lizensierte und von TAF genehmigte Ausrechenprogramm TopTurnier genutzt werden (über Ausnahmen entscheidet TAF)“. Frage an die TAF: Lässt sie dieses Programm zu, und welche Nachweise braucht sie? Bis zur Antwort nur mit einer Ausnahme der TAF einsetzen.
- Eigener Zugang zum DTV-ESV-Portal. Abruf und Versand sind gebaut, aber nie gegen die echte ESV getestet.
- Digitale Startaufstellung (`schnittstelle-esv.md` 9.5c): am Testsystem der ESV mit einem echten Turnier erproben, dabei auch den Kopf `X-Token`.
- Lizenz-Auflagen von Qt beim Ausliefern: LGPL 3 (`docs/lizenzen-dritter.md`).
- Nutzungsrecht der Nationenflaggen aus dem WDSF-Dokument.
- Grafiksätze der Videoausgabe: DTV und WDSF haben genehmigt, dass das Programm ihre Grafiken mitliefert. Seit 2026-12-31 gibt es dazu im DTV-Satz abgeleitete Fassungen (`*-grau.png`) und im Satz `wdsf-pd` eine etwas dunklere Farbe. Ob die Genehmigung das einschließt, ist mit beiden zu klären. Daran hängt auch das leere Feld am Zeilenende ohne Nation oder Landesverband (TV-10): Es ist Teil der Balkengrafik und bräuchte eine Fassung ohne dieses Feld; im WDSF-Kopf ebenso das Feld für das Land. Dasselbe gilt für das dunkle Feld der Einblendung „Paar“ in den WDSF-Sätzen, das ohne Nation leer bleibt. Der Reiter `dtv/ort-ohne-land.png` ist selbst gezeichnet, aber den Farben des DTV-Satzes nachempfunden; bei der Frage mitnennen.
- Endgültiger Programmname.
- HeatDraw (`heatdraw.md`): alle Dokumente gegen den echten Dienst geprüft. Offen: ein Testturnier in der App ansehen. Mit DTV und WDSF zu klären: Darf ein Wertungsgericht vor dem Turnier sichtbar sein (HeatDraw O28)? Bis dahin ist der Schalter für Offizielle aus. Festhalten, welche Gruppe gerade tanzt, fehlt im Programm; deshalb gibt es `current` nur bei Tänzen mit einer Gruppe.
- Live-Ergebnisdaten für Grafik und Medien (`live-ergebnisdaten.md`): Stufe 0 bis 3 umgesetzt, Dateien und Versand aber mit keinem echten Empfänger erprobt. Vor einer Veröffentlichung der XML-Nachrichten ist die Lizenz des ODF zu klären. Der TV-Export (`src/tvexport`) hält das Endergebnis seit 2026-12-29 bis „Turnier abschließen“ zurück; braucht eine Sendergrafik es schon zur Siegerehrung, fehlt dafür dort ein Schalter.

## Aus dem Großturnier-Szenario (2026-12-29)

Gefunden mit `grossturnier-szenario.md`; je Punkt gibt es ein Szenario mit `@offen` in `tests/behave/grossturnier/`.

- Jack & Jill (TAF) am Arbeitsplatz: „Partner losen“ ändert die Turniere der Leader und der Follower zugleich und geht nur am Hauptrechner. Ausweg: beide Turniere dort führen.
- Am Arbeitsplatz wird nur von Papier gewertet. Turniere mit Digis führt der Hauptrechner (`architektur/mehrplatz.md` 16.2 Nr. 7, entschieden 2026-12-29: eigene Etappe). Das Führen am Arbeitsplatz ist mit mehreren Prozessen auf einem Rechner geprüft, noch nicht mit echten Rechnern in einem Hallennetz (`mehrplatz-erprobung.md`).
- Nachmelden im Turnierfenster am Arbeitsplatz: Ein schon geführter Starter ohne gemeinsame Startnummer lässt sich dort nicht melden, die Nummer steht in der Starterliste des Hauptrechners. Ausweg: am Check-in nachmelden, solange kein Rechner das Turnier führt.
- Stürzt ein Arbeitsplatz ohne Verbindung ab und verbindet sich nie wieder mit derselben Veranstaltung, bleibt der Turnierstand mit Starterdaten unter `laufend/` in seinem Datenordner liegen. Angezeigt wird er nirgends. Bei geliehenen Rechnern den Datenordner nach der Veranstaltung löschen.
- „Hauptrechner werden …“ fehlt in der Oberfläche; im Netzmodul ist der Wechsel gebaut (Plan: `architektur/mehrplatz.md` 16.4, noch nicht beauftragt). Ausweg: Ersatzrechner öffnet die gesicherte Datei, jeder Arbeitsplatz verbindet sich von Hand neu. War er über den Verbindungstext verbunden, nennt die Meldung am Arbeitsplatz die Kennung des Hauptrechners statt seines Namens.
- Wer eine Nachmeldung erlaubt hat, fragt der Check-in nicht. Ausweg: von Hand unter „Vorkommnisse“ eintragen.

## Fachlich offen

- Serienwertung der Senioren-Cups (2027-01-02): Das Startrecht zum Abschlussturnier (TSO F I 4.13.1) wird nicht ermittelt. Mit dem DTV zu klären: Punkte bei Platzgleichheit, ausländische Paare und gleiche Punktzahl auf Platz 1 (`wettbewerbsarten/senioren-serien.md`, SW-1 bis SW-3).
- ESV, Solo und Synchro Duo Standard/Latein (2027-01-01): Ein **von Hand angelegtes** DTV-Turnier „SoloWeiblich“ oder „SoloMaennlich“ in Latein oder Standard schreibt in die Ergebnisdatei weiter Wertungstyp JK/JP und die Wettbewerbsart je Starter. Aus der ESV geladene Turniere gehen als Solo mit K/P und ohne Wettbewerbsart je Starter. Zu klären: Soll das von Hand angelegte genauso behandelt werden?
- WDSF, Abschlussliste (2027-01-01): Wurde ein Ergebnis noch nie zur WDSF hochgeladen, nennt die Liste das nicht; sie meldet nur unvollständige oder vor einer Änderung hochgeladene Ergebnisse. Sinnvoll wäre ein Punkt wie bei der ESV-Datei.
- Doppeltes Senden bei abgerissener Verbindung (2027-01-01): Für ESV und WDSF verhindert es `src/http/einmalsenden.h`. Mit dem älteren Qt unter Linux können Live-Feed, Online-Übertragung und Fehlerberichte weiter doppelt ankommen. Zu prüfen ist, ob die Gegenseiten das vertragen.
- ESV-Doku 2.0-wip: Die Abschnitte `#_inhalt` (`wettbewerbsart` je Starter nur bei Einzelwettbewerben JMD) und `#_wertungstyp` (K/P/JS) sind nicht am Original geprüft.

- Gleichstand nach Regel 11 (Stand 2026-12-19):
  - Stichrunde um Platz 1 wird angesetzt, erfasst und mit Skating gewertet; wer entscheidet, steht in der Regeldatei (TSO 2027: Veranstalter, TSO 2026: Turnierleiter, Annahme F7a).
  - Annahmen (Anhang 2 Regel 11 sagt dazu nichts): alle auf Platz 1 gleichstehenden Paare, alle Turniertänze, bei erneutem Gleichstand bleibt der Platz geteilt.
  - Annahme (2026-12-31): Fallen in der Stichrunde mehrere Paare aus, stehen sie wie in der Endrunde (F3, F I 6.7.5) gemeinsam auf dem letzten Platz. Gespeichert ist der Ausfall an der Stichrunde (`ausfaelle`), nur für diese Paare gilt der gemeinsame Platz. Wer nicht ausfiel, rückt in der Reihenfolge auf, in der ihn der Wertungsrichter gesetzt hat.
  - WDSF: weder Competition Rules 2027 noch The Skating System kennen eine Stichrunde; der Platz bleibt geteilt (`verfahren.stichrunde = keine`).
  - WDSF, Gleichstand am Finalschnitt ohne mögliche Zahl (etwa alle neun Paare gleich): Die Rules sagen nur, dass die Chairperson entscheidet. Annahme (2026-12-31): weitere Runde mit allen Gleichstehenden, mit Begründung. Nur angeboten, wenn sonst keine Zahl bleibt. Frage an die WDSF.
  - WDSF, Kreuz für ein Paar, das nicht getanzt hat: Das Chairperson's Handbook 3.6 (2023) lässt nach der Abgabe keine Änderung zu, in der Praxis lassen Chairpersons sie umsetzen. Annahme WDSF-K1 (2027-01-01): Das Programm bietet es an, nennt die Stelle und vermerkt, wer es angeordnet hat. Frage an die WDSF: Gilt HB 3.6 hier noch?
  - Gleichstand über den letzten Meisterschaftsplatz in der Endrunde: die TSO sieht dort keine Stichrunde vor (F I 6.5.6.1 nur Vor-/Zwischenrunden) – Frage an den DTV.
  - Freier Platz eines Disqualifizierten unter den zur Meisterschaft berechtigten Plätzen: Das Programm zählt ihn mit (Annahme F4, seit 2026-12-31 überall gleich), der nächste Ausgeschiedene rückt also nicht auf einen Startplatz nach. Frage an den DTV.
  - ESV: Einzel-Stichrunden sind laut Doku nicht übertragbar (PSR/RSR nur Gruppen/Formation). Nach einer Stichrunde um Platz 1 weichen übertragene Plätze und Endrundentabelle ab; der Export warnt. Klärung mit der Ergebnisstelle offen.
- Noch nicht umgesetzt (R18, Stand 2026-12-19), mit fehlenden Unterlagen:
  - WDSF: Rundentabellen für alle Paarformen und Ten Dance sind gebaut (2026-12-24, `wdsf-regeln-abgleich.md` N8). Heats nach Fläche und Losart großer Felder seit 2026-12-29. Offen: automatische Freilose nach der Weltrangliste, Bestätigung der Ten-Dance-Ableitung ab 33 Paaren. Redance entfällt seit 2026.
  - WDSF, vier Tänze in frühen Runden über 60 Paaren: entschieden 2026-12-30: Vorgabe sind alle fünf Tänze, vier legt die Chairperson unter „Tanz weglassen …“ fest. Nicht erprobt: ob die Datenbank der WDSF eine Runde mit vier Tänzen annimmt und wie die ESV das `null` an der Stelle des Tanzes liest.
  - Formation: umgesetzt 2026-12-24 für DTV und WDSF; Annahmen F-A1 bis F-A20 und F-W1 bis F-W9 in `wettbewerbsarten/formation.md`. Aufstellung mit Ersatz je Runde seit 2026-12-28 auch bei der WDSF und von Hand (Abschnitt 12 dort). ESV-Ergebnis mit A- und B-Finale und Stichrunden (PSR) seit 2026-12-28 (`schnittstelle-esv.md` 8.12). Offen: Solo-Formation bei der ESV, Startfolge der Stichrunde, Schlüssel der Stichrunde zur Meisterschaft (JMC), schriftliche Vorgaben der WDSF zu Toleranz und Rundengrößen bei Formationen.
  - Profi-Turniere (TSO Teil O): nicht umgesetzt, im Programm nicht anlegbar (`nichtUmgesetzt` in `regelwerk/dtv-tso-2027.json`).
  - Gemeinsame Landesmeisterschaft (F I 4.7.6.3, F III 73.3.5.3): Seit 2026-12-31 zählt beim Aufstieg durch Beschluss der Platz im eigenen Landesverband. Annahme AdB7 (`src/kern/beschluss.h`): Gemeinsam ist sie, sobald Paare aus mehreren Landesverbänden gemeldet sind. Eine eigene Wertung und Siegerehrung je Landesverband gibt es nicht.
  - Mannschaft (TSO Teil H): nicht umgesetzt (`nichtUmgesetzt` in `regelwerk/dtv-tso-2027.json`). Der Regeltext liegt vor und ist in `wettbewerbsarten/mannschaft.md` ausgewertet; es fehlen die Darstellung in der ESV, Beispieldaten und die Klärung des Bedarfs.
  - Breaking (TSO Teil P): nicht umgesetzt (`nichtUmgesetzt`).
  - Ligaranglisten Formation und Solo-Formation (G I 21, G II 71): nicht umgesetzt (`nichtUmgesetzt`). Die Ligatabelle rechnet nach I 23.1 (JMC): Summe der Platzziffern, dann Skating. G I 21.2 verlangt zuerst die absolute Mehrheit der Turnierplätze, danach Skating. Vor dem Bau beim DTV zu klären: Womit wird Regel 11 gerechnet (eine Umrechnung wie I 23.1.3 fehlt), wie zählen Plätze aus Großem und Kleinem Finale, und was entscheiden bei Solo-Formationen die unteren Wertungsrichter über mehrere Turniere? Bis dahin wird die Tabelle von Hand oder in der ESV geführt.
  - Formation, Endrunde nach der Zwischenrunde bei Gleichstand (G I 15.3.1 gegen 15.3.5, G II 65.3.1 gegen 65.3.5): Lässt der Gleichstand nur weniger als die Hälfte oder mehr als sechs zu, entscheidet die Turnierleitung mit Begründung; das Programm schlägt nichts vor (Annahme F-A24). Frage an den DTV: Was geht vor, die Hälfte oder die Höchstzahl sechs?
  - DM Synchro Duo: D 8.1.2.1 nennt sie, F III 73.2 nicht. Das Programm behandelt sie wie die DM Solo, auch bei den Doppelstartern (C 12.4.1; Annahme SD-3). Frage an den DTV: Fehlt sie in 73.2 nur versehentlich?
  - Paar, das schon getanzt hat, aus dem Turnier nehmen (etwa bei falscher Startklasse): Das Programm lässt seit 2026-12-31 nur „Ausfall / Disqualifikation“ zu. Vorsichtige Annahme, Frage an den DTV: Darf ein solches Paar ganz aus dem Turnier genommen werden?
  - Höchstes Startgeld für Kinder, Junioren und Jugend (C 14): nur Hinweis. Annahme: Der Nachmeldezuschlag zählt nicht mit, weil C 14 von der Start- oder Meldegebühr spricht. Grenzen der Landesverbände für Landesmeisterschaften kennt das Programm nicht.
  - Kombinierte Turniere: umgesetzt 2026-12-21 (TSO 2027 F I 6.1/6.2, 7.1.10; AP1.20–AP1.27). Offen: ein ESV-Beispiel für `kombiniertMit`, die Form ist angenommen (AP1.23).
  - Übrige WDSF-Disziplinen (ShowDance, Team Match, Professional Division, Caribbean, Stage, Hip Hop Choreography, Folklore, Street, Disco, Smooth): umgesetzt 2026-12-29, Annahmen V1 bis V9 in `wettbewerbsarten/wdsf-weitere-disziplinen.md`. Offen: Breaking, Hip Hop Freestyle, Flamenco Duo und Triple Dance, Hochladen dieser Arten zur WDSF, Rechenregel der absoluten Wertung außerhalb der Paare, Namen der Disziplinen in der API für 2027.
  - Solo, Synchro, Choreographic und Finale mit Solotänzen (WDSF): umgesetzt 2026-12-26, Annahmen W-S1 bis W-S7 in `wettbewerbsarten/wdsf-solo-synchro.md`. Offen: Liste der Solotänze und Overview für 2027, Auslosungsregel für die Solotänze (W-S7), Kennzeichen „kiss & cry“ je Solotanz, Dauer der Solos im Zeitplan (HB 4.2: 1:05 je Paar), Startfolge des Revised Format in den Apps für Android und iOS.
- Aufstiegspunkte werden vorerst nicht selbst berechnet (Nutzerentscheidung); die optionale Kernberechnung ist vorhanden.
- Doppelstart und kombinierte Turniere: umgesetzt 2026-12-21 (Paket 1).
- WR-Ausfall: im Ablauf vollständig bedienbar („Wertungsrichter: Ausfall / Tausch …“): weiterwerten, Ersatz einsetzen, nur vermerken, zurücknehmen. Derselbe Weg tauscht jemanden, der nicht ausgefallen ist. Ist keine Chairperson benannt, warnt das Programm und verlangt die Angabe, wer entschieden hat (seit 2026-12-29). Seit 2026-12-25 lässt sich dort auch eine Person eintragen, die noch nicht in der Liste steht. Im Netz geht das nur am Hauptrechner, weil die Wertungsrichterliste zu den Stammdaten gehört.
- Check-in: Der Selbst-Check-in steht unter „Zurückgestellte Vorhaben“.

## Zurückgestellte Vorhaben

Beides soll noch gebaut werden (Nutzerentscheidung 2026-12-29), ein Termin steht nicht fest.

- Meldeportal: Paare und Vereine melden online, das Programm übernimmt die Meldungen in die Startliste. Vor dem Bau zu klären: Betrieb und Datenschutz des Servers, Abgrenzung zu den Meldungen aus ESV und WDSF, Bezahlung des Startgelds.
- Self-Check-in: Paare melden sich mit einem Code (Bordkarte auf dem Handy oder Papier) selbst an und bekommen ihre Startnummer. Vorhanden sind die Check-in-Liste mit Codes und der Check-in-Platz (`tanzturnier --checkin`). Offen: Weg des Codes zum Paar, Gerät am Eingang, Ausgabe der Startnummer, offenes Startgeld, Nachmeldung.

## Vorgehen bis zur Freigabe (mit dem Nutzer am 2026-12-31 vereinbart)

- Erst vier feste Turnierabläufe als automatische Tests: DTV-Einzel, DTV-Formation, WDSF-Einzel, WDSF-Formation. Jeder geht vom Check-in bis zu Abschluss und Meldung, mit Ausfall, Disqualifikation, Gleichstand, Korrektur und Wechsel eines Wertungsrichters. Nach jedem Schritt müssen Fenster, Ausdruck, Tablet, Saalmonitor, Webseite und Meldung dasselbe zeigen; die Sollwerte sind von Hand gerechnet.
- Danach Prüfrunden mit denselben Prüfern. Nach jeder Runde werden P0 und P1 behoben und unabhängig gegengeprüft, P2 und P3 gesammelt. Bekannte Befunde bekommen die Prüfer als Liste mit.
- Fertig ist das, wenn zwei Runden hintereinander weder P0 noch P1 finden. Dann kommen die P2.
- TAF und JMC sind zurückgestellt: Auffälliges wird festgehalten, nicht behoben. Ihre Tests laufen weiter mit.

## Aus der Prüfrunde 3 (2027-01-01)

Die P2 der Runden 2 und 3 sind abgearbeitet (2027-01-01, auf `main` ab `808876b7`). Stand und Beleg je Befund: `p2-liste.md`. Die P3 stehen in `pruefung-2027-01-01.md`, Abschnitt 2 und 3. P0 und P1 sind keine bekannt offen. Runde 3 hatte selbst P1, es fehlen also noch zwei Runden hintereinander ohne P0 und P1. Die Prüfer der nächsten Runde bekommen `p2-liste.md` und `src/kern/annahmen.h` als bekannte Punkte mit.

Aus der P2-Arbeit offen oder zurückgestellt:

- R2-DS-3: Arbeitsplätze erhalten weiter den Prüfwert des Chairperson-Kennworts. Lösbar nur mit einer Änderung am Netzprotokoll. Zurückgestellt (Entscheidung des Nutzers vom 2027-01-01).
- R2-PF-2: zurückgestellt, Grund in `p2-liste.md`.
- R2-KW-4: Die Summen je Tag, Kasse und Verein sind da. Kassensturz und Sammelzahlung je Verein sind zurückgestellt, der Nutzer entscheidet.
- R2-DTV-Z-01: Die Plätze stimmen. Ob die Wertungstabelle bei Gleichstand so dargestellt wird wie in der TSO, ist ohne deren Beispiel nicht zu entscheiden.
- R2-TQ-4: Die Zertifizierungsszenarien (Behave) laufen auf GitHub nicht mit, im Bauabbild fehlt playwright.

Von Hand zu prüfen: Cmd+P und Cmd+Shift+H im Turnierfenster auf dem Mac, Option+Buchstabe zum Holen eines Wertungsrichters.

## Aus den Gegenprüfungen zur Prüfrunde 2 (2026-12-31)

- P2 Webseite, Saalmonitor, Feed, Video: nach Wertungskorrektur altes Feld mit neuen Kreuzen ohne Hinweis (htmlexport.cpp kreuzrundenseite, monitorfolge.cpp qualifikationsBildschirme, feed.cpp, videoszene.cpp); Druck und Tablet warnen (folgefeldWarnung). Webseite ausgeführt, Rest gelesen.
- P3 DQ wegen Schritt-/Trickbegrenzung nimmt das Paar nicht aus Vorstellung/Auslosung derselben Runde (antretendePaare liest nur ausfaelle); mit R2-MT-10 lösen.
- P3 Feed (feed.cpp:324) und TV-Export (tvexport.cpp:170): Gruppeneinteilung mit vor der Runde Ausgefallenen.
- P3 „Offizielle des Turniers“ beim Partnerturnier nimmt dessen eigene Besetzung (wertungslisten.cpp:630).
- Kasse: zwei Kassen buchen im selben Augenblick → beides wird gebucht, Arbeitsplatz meldet die Überzahlung; verhindern nur mit neuem Protokollfeld.
- WDSF: `WdsfClient::geaendert` (PUT) nimmt jede 2xx-Antwort ohne lesbaren Inhalt als Erfolg; Zusage der WDSF ungeklärt.
- Kombiniert: fällt das führende Turnier aus, wird der Partner nicht mitgemeldet (gelesen). `beschlusssperre` fragt nur nach der eigenen ESV-Datei (gelesen).
- Digi-PIN: keine Grenze über alle Adressen mit Warnung am Turnierrechner (R2-DS-1, zweiter Teil); Sperre könnte alle aussperren, deshalb eigene Aufgabe.
- GV-1 Grenzen: nach Neustart des Arbeitsplatzes kein Vergleich; am Hauptrechner selbst Eingechecktes meldet niemand; Übernehmen scheitert, wenn in der alten Kopie auch die Starter fehlen.
- Nicht geprüft: kombinierte Formationsturniere und Kombinationen WDSF/DTV bei ESV-2; Export am Hauptrechner, während ein Arbeitsplatz das führende Turnier hält.
- P3 Netz: Ampel zeitweise grün, obwohl der Platz bei großem Stand hinterherhinkt; Buchung im Test erst nach 41 s bestätigt (Layout-Bilder im Kopf, bekannt).
- P3 Netz: absichtliches Wiederherstellen einer alten Sicherung legt an jedem Platz einen eigenen Eintrag in die Prüfliste.
- P3 GV-1: alte Kopie mit gleichem Fortschritt, die der Platz nie sah, wird nicht erkannt.
- Prüfliste: Merker für Turnierbericht, Ergebnisliste und Unterschriften kommen bei der Übernahme ungeprüft aus dem gesicherten Stand.
- P3 Kasse am Arbeitsplatz: Kommt eine „unbestätigte“ Buchung doch an, sagt Enter im leeren Feld weiter „offen, ob gebucht“ (startgeld.cpp, m_unbestaetigt erst bei nächster Buchung gelöscht); gebucht wird nichts falsch. Vorschlag: Kennung merken, in aktualisiereStand löschen.
- P3 Netz, Startgeld: Bleibt ein Eintrag „fehlende Zahlung“ liegen, wird die Zahlung danach storniert und die alte Kopie ein zweites Mal geöffnet, trägt „Nachtragen“ die Zahlung ohne ihr Storno ein (pruefeBestaetigteZahlungen, Zweig zurueckgenommen beachtet inPruefliste nicht). Vorschlag: Eintrag erledigen, sobald der Hauptrechner die Zahlung wieder hat.
- P3 HTML-Ergebnisseite nennt den Ausfall in einer Stichrunde nicht (Plätze stimmen).

## Aus den festen Turnierabläufen (2026-12-31)

- P3 Turnierbericht: Bei angesetzter Stichrunde um Platz 1 steht „Entscheidung: Veranstalter, Veranstalter“ (stichrunde.cpp um Z. 886 setzt Zuständigen und `durch` ein, die Ablaufseite übergibt denselben Namen).
- P2 Regionalliga Formation nach „Finals anlegen“: Aushang „Weiter in das Große Finale“ (`qualifiziertePaare`, listen.cpp) und Saalmonitor (monitorfolge.cpp) nennen das Kleine Finale nicht; der Hinweis im Druck hängt an `folgtKleinesFinale` und fehlt bei der Liga. Im Ablauf dtv-formation als Ausnahme vermerkt.
- P3 Ergebnisliste Formation: Entscheidet die untere WR-Gruppe (19.3), steht dort als Begründung „R11: … alle Wertungen wie ein Tanz“; Plätze stimmen.
- P3 Formationen: „ist kein Formation ausgeschieden“ (Aushang), „5 Paare weiter in die Endrunde“ und „auf Platz 2.–4..“ (Vorkommnisse in der ESV-Datei, ablaufseite.cpp um Z. 8659).
- P3 Kein Fenster für die WDSF-Statusfolge (InProgress, Processing, Closed) gefunden; der Ablauf ruft sie über WdsfClient. Klären, ob gewollt.
- P2 Reiter „Runden“ kennt die Entscheidung der Chairperson am Finalschnitt nicht (runden.cpp um Z. 935–950): Halbfinale mit Gleichstand auf 6–7, 5 gewählt, Finale angelegt; dort stehen 7 statt 5 weiter. Im Ablauf wdsf-einzel als Ausnahme vermerkt.
- Ergänzung R2-AG-5: Auch der Zwischenstand auf dem Tablet nennt die Disqualifikation nicht; der geführte Ablauf zeigt das Paar ohne Platz.
- P2 WDSF-Formation (AJS): „Qualifizierte Formationen“ druckt bei allen 0 in der Spalte Kreuze, „Wertungstabelle gesamt“ für die 1. und 2. Runde bei allen 0,000.
- P2 WDSF-Formation: Rückzug und Disqualifikation in derselben Runde stehen in Rundenergebnis und Tablet-Wertung auf 8.–9., in allen Endergebnissen auf 8 und 9. Welche Regel gilt, ist offen.
- P2 Webseite: Die Finaltabelle rundet AJS-Punkte auf eine Stelle (34,063 → 34,1).
- P3 AJS: Feed lässt Zurückgezogene und Disqualifizierte in der Startfolge; Vermerke stehen im englischen Turnierbericht deutsch; Texte zu Kreuzen („Kreuzvorgabe“, „kein Kreuz“, „Regel 11“) auf Webseite, Qualifikationsübersicht und Turnierbericht; „Rückzug ab einem Tanz“ wird bei nur einem Tanz angeboten und tut nichts; „Paar 17“ statt „Formation 17“ im Dialog.
- P3 Drucke: Deutsche Startliste nennt die Spalte „Club“ statt „Verein“ (listen.cpp); Fehlertexte nicht verfügbarer Listen sind im englischen Druck deutsch.
- P2 Kombiniertes Turnier, Klassen A und B aus der ESV: „Turnier beginnen“ nennt jedes Paar des Partners als „abweichende Klassenangabe“, weil `abweichendeKlassen` (startbuch.cpp) alle mit der Klasse des führenden Turniers vergleicht. Echte Abweichungen gehen darin unter. Ebenso in der Veranstaltungsprüfung.
- P3 Kombiniertes Turnier: Die Übersicht auf dem Tablet zählt im führenden Turnier die Paare beider (wie MOD3-1 auf der Webseite). Im Ablauf dtv-kombiniert als Ausnahme vermerkt, ebenso TV3-1, MT3-3, MT3-8, MOD3-1 und MOD3-2.
- P3 Kombiniertes Turnier am Arbeitsplatz, nur bei einer Datei von vor dem 1.1.2027: Steht vor „Turnier beginnen“ noch eine Meldung im Partner, bleibt der Start gesperrt, bis der Hauptrechner sie übernimmt; ohne Verbindung geht es dort nicht weiter. Nach „Turnier beginnen“ fragt das Programm nur noch.
- P3 Kombiniertes Turnier, WDSF: Die Startliste der WDSF zum Partner legt keine neuen Meldungen an, sondern nennt die Paare. Sie sind von Hand zu melden.
- P3 WDSF (Gegenprüfung zu R2-WR-3, 1.1.2027): Eine in einer älteren Datei schon absolut angelegte erste Runde bleibt absolut, bis die Chairperson auf Kreuze stellt; der Bericht kann dort „abweichend von der Vorgabe“ melden (ajs.cpp, ajs24.cpp).
- P3 WDSF-Tests: Wertungssystem der Runden bei 48/49 Paaren, Super Grand Prix, EM, ShowDance und gesetzten Paaren ohne eigenen Test (tst_ajs24.cpp).
- P3 WDSF: geteilter letzter Platz „8.–9.“ aus Rückzug und Disqualifikation ist im Chairperson's Handbook (1.4, 1.11, 1.22) nicht eindeutig; die Meldung an die WDSF mit Platz 8 stimmt.
- P3 KG-7: „Vorbereitung zurücknehmen“ im Assistenten lässt eine errechnete Kombination stehen, die auf das gelöschte Turnier verweist (assistentvorbereitung.cpp).
- P3 Video: Im Partnerturnier eines kombinierten Turniers bleiben Tanz, Einteilung, Qualifizierte, Ausgeschiedene und Zwischenstand leer, im führenden nicht.
- P3 Netz: Zwei geklonte reine Arbeitsplätze erkennen die gleiche Rechnerkennung nicht.
- P3 Einsatzplan: personalplan.cpp vergleicht Starter und Wertungsrichter nur nach Namen, nicht nach Nummer.
- Verdacht, nicht nachgestellt: Ein von Hand nachgemeldetes Team könnte beim nächsten Laden von der WDSF doppelt erscheinen.

## Technisch offen

- Fehlerberichte (`docs/diagnose.md`), vor dem ersten Einsatz:
  - Privaten Schlüssel und Zugangswort in den Passwortspeicher legen.
  - Absturz unter Windows und auf dem Mac einmal auslösen und den Stapel auflösen; geprüft ist das nur unter Linux.
- Nicht gebaut: Funk-Wertungsbögen, Ansteuerung eines Beamers.
- Druck: Ein Deckblatt-Designer fehlt.
- Kein Autodruck und keine Autodruck-Profile (Nutzerentscheidung); auch beim Check-in immer Vorschau vor dem Druck.
- Druckdialog: Namen und Gründe in der Spalte „Listen“ einmal unter Windows 11 ansehen, hell und dunkel; geprüft ist das nur unter Linux mit nachgestelltem Stil.
- Druckeinstellungen (Nutzerentscheidung 2026-12-29): Drucker, Sprache, Zettel je Blatt, Reihenfolge der Zettel und der Siegerehrung merkt sich das Programm je Rechner für alle Druckwege. Exemplare und Format nicht, sie beginnen bei jedem Druck neu. Offen: den voreingestellten Drucker mit echten Druckern unter Windows und macOS prüfen.
- Druck: Seitenzählung läuft über das ganze Dokument; bei WR-Zetteln wäre „Seite x von y“ je
  Wertungsrichter schöner.
- Gespeicherte Auslosung: Eingabe (losen, anpassen, extern übernehmen) auf der Runden-Seite und im geführten Ablauf für
  Kreuzrunden. Eine Startreihenfolge für Endrunden/Formationen lässt sich im Modell speichern
  (Gruppen zu je einem Paar), aber auf der Endrunden-Seite noch nicht eingeben.
- Vorlagen-Sprache für den Export.
- Windows: Das Paket wird in der CI gebaut, ohne Testreihe. Auf einem Rechner ohne Visual Studio ist es nicht geprüft.
- Mac: Ein eigenes Einstellungen-Fenster (⌘,) fehlt; die Einstellungen liegen verteilt in den Menüs.
- Fensterwechsel (2026-12-29) unter Windows ungeprüft: Hauptfenster bei offenem Turnier per Klick, Taskleiste und Alt+Tab nach vorn holen; nach einer Meldung im Turnierfenster bleibt dieses vorn.

## Vor dem ersten echten Turnier von Hand zu prüfen

- Digi-Verwaltung und Wertung auf echten Geräten.
- ESV- und HTML-Export am echten Bildschirm bedienen.
- Mehrplatzbetrieb mit echten Rechnern im Hallennetz (`mehrplatz-erprobung.md`).

## ESV-Ergebnisdatei (2026-12-19)

- Datei wird erzeugt (`src/esv`). Details und Quellen: `docs/schnittstelle-esv.md` Abschnitt 8.
- Abruf und Versand über das Netz sind seit 2026-12-24 gebaut, seit 2026-12-29 nur noch für die Fassung 2.0 (Abschnitt 9). Bisher nur gegen einen Nachbau geprüft; offen sind der erste Lauf gegen das Testsystem und die Punkte in Abschnitt 9.7. Der Import legt auch Formationen und JMC-Turniere an.
- Kennschlüssel der ESV: kommt seit 2026-12-29 beim Bauen aus dem Secret `TANZTURNIER_ESV_TOKEN` ins Programm, die Felder im Zugangsdialog entfallen dann. Offen: mit der ESV klären, ob er mitgeliefert werden darf und wie er bei Missbrauch getauscht wird (ADR-26).
- Unklar laut Doku, vor dem ersten echten Upload klären:
  - Platz bei Disqualifikation
  - `aufstieg`/`laufzettel` ohne eigene Berechnung (ab 2027 rechnet die ESV)
  - Stichrunde nach F I 6.5.5
  - Skatingtabellen ohne Skating
  - Prüfsummen-Details
- Ohne echten Server nicht prüfbar:
  - Annahme durch die ESV
  - Prüfsumme gegen die ESV
  - Fristen, Sandbox
- Modellbedarf (Liste in Abschnitt 8.9):
  - getrennte Vor-/Nachnamen der Offiziellen
  - ESV-IDs als Zahlen
  - Kreuzsumme je WR
  - Startgruppe/-klasse je Starter
- Oberfläche: „Turnier → ESV-Ergebnisdatei speichern …“ und „ESV-Ausfallmeldung speichern …“ sowie Knopf im Ablauf-Schritt Turnierende (`src/app/exportdialoge.*`). Der Versand steht in `schnittstelle-esv.md` Abschnitt 9.

## HTML-Ergebnisexport (2026-12-19)

- Oberfläche: „Datei → Ergebnisse als Webseiten exportieren …“ und Knopf im Ablauf-Schritt Turnierende (Umfang dieses Turnier). Logo-Datei und die Phasen-Schalter (`HtmlPhasen`, `zwischenstaende`) sind im Dialog noch nicht einstellbar (Vorgaben der Bibliothek). Seit 2026-12-20 merkt der Dialog alle Optionen samt Titel/Untertitel je Veranstaltung auf diesem Rechner (QSettings unter der Kennung, nicht in der Veranstaltungsdatei, siehe docs/html-export.md „Automatisch nach jeder Runde“).
- Datenschutz: Vermerke werden neutral gezeigt (nicht angetreten, Aufgabe, disqualifiziert); Begründungen und „Verletzung“ nie. Klären, ob Ausfälle überhaupt öffentlich erscheinen sollen und ob eine Einwilligung zur Veröffentlichung von Namen/Vereinen abgefragt werden muss.
- Automatischer Export nach jeder Runde (2026-12-20): gebaut – Schalter im Exportdialog, Auslöser nach entschiedener Runde, Endrundenergebnis und Abschluss, nur das Turnier mit „nur geänderte“, dieselbe Freigabe wie von Hand, Schreiben im Arbeits-Thread, Fehler als Hinweis in der Statuszeile. Seit 2026-12-25 auch nach Korrekturen, „Zurück“, Ausfall und neuen Meldungen, mit Neuversuch und Daueranzeige in der Statusleiste. Offen: Bedienprüfung am echten Bildschirm; im Netzbetrieb löst nur der Rechner aus, auf dem die Runde entschieden wird (und nur mit eingeschaltetem Schalter dort).
- Hochladen per SFTP/FTPES (2026-12-21): gebaut – `ServerZiel` (src/upload) mit Abgleichstand je Server, libcurl mit libssh2 als neue Abhängigkeit (optional beim Bauen), Hostschlüssel nach Trust on first use, TLS-Prüfung ohne Abschaltung, Kennwort nur im Schlüsselspeicher des Systems oder für die Sitzung (docs/html-export.md „Hochladen“). Offen: FTPES gegen einen echten Server erproben; SFTP mit Kennwort-Anmeldung gegen einen echten Server; Bedienprüfung des Reiters am Bildschirm; Windows- und Linux-Pakete mit libcurl ungetestet (Skripte angepasst); Linux-Distributionen, deren libcurl SFTP über libssh statt libssh2 baut, laden nicht hoch.
- Endrundenfoto und ein dauerhafter Vermerk je Paar („Namen nicht veröffentlichen“, das Paar tanzt weiter) fehlen im Export. Die vorläufige Sperre (`kern/paarsperre.h`, 2026-12-29) nimmt ein Paar aus allen öffentlichen Ausgaben, dann tanzt es aber nicht weiter. Rundenauslosung und Aufstiegspunkte bewusst nicht (docs/html-export.md „Bewusste Abgrenzung“).
- Kern-Vorschlag: `gesamtergebnisImTurnier` platziert bei laufendem Turnier die Paare der unfertigen letzten Runde (nicht auswertbare Endrunde fällt weg, Paare stehen nach Kreuzen der Vorrunde). Der Export rechnet den Zwischenstand deshalb selbst über `setzeGesamtergebnis`; besser eine Kernfunktion `zwischenstandImTurnier`.
- Kern-Vorschlag: Rundennamen nach Lage, Turnierbezeichnung, Tanzkürzel und Skating-Zwischenwerte (Spalten 1, 1–2, …) liegen doppelt in src/druck und src/html; gehören in den Kern.
- Textexport (2026-12-20): gebaut – dieselben Seiten als .txt (UTF-8 mit BOM, feste Spalten), im Dialog wählbar, aus den HTML-Seiten abgeleitet (gleiche Freigabe). Weitere Exportarten: Pressebericht, XML – nicht gebaut.
- Eigenes Layout (2026-12-20): gebaut – eigenes CSS, Kopf-/Fußzeile als HTML-Schnipsel mit Platzhaltern, Vorlagenordner mit Bildern. Offen: Vorlage je Sprache; Vorschau der Vorlage im Dialog.
- Alle Runden je Paar auf einen Blick: Seite „Wertungen je Paar“ (2026-12-25).

## Digitale Wertung

Details in `digitale-wertung.md`.

- „L“ in Vor- und Zwischenrunden vom Papier (am Digi geht es seit 2026-12-28).
- WDSF-Gerätevorgaben (umgesetzt 2026-12-25 für alle Wertungsarten, Stand in `anforderungen-wdsf.md` Abschnitt 7). Offen: ob die Merkpunkte als Helpmarks genügen, zentrale Weiterschaltung der AJS-Gruppen.
- Echte Geräte ungeprüft.
- Annahme (2027-01-01): Fällt ein Paar ganz aus, ohne dass jemand Lift wertet, endet die Auswahl am Gerät weiter bei der Zahl der übrigen Paare. Nur neben einem „L“ gibt es den letzten Platz der Runde zusätzlich. Sonst würde aus einem regulären letzten Platz durch einen späteren Ausfall ein geteilter.
- Digi-Apps (WT-7 der Prüfrunde 2026-12-31): Kreuz- und Platzfelder teilen sich dort noch eine Linie, auf der Webseite haben sie seit 2026-12-31 Abstand und auf dem Handy mindestens 70 Punkte Breite. Nötig in `Maske.kt` und `Maske.swift`: Abstand statt gemeinsamer Linie, Plätze auf dem Handy zweireihig, Größentest in `ProbelaufTest.kt`. iOS lässt sich nur auf einem Mac bauen und prüfen.
- iOS-App: Die Änderungen vom 2026-12-31 (geteilter letzter Platz, Rückfrage beim Übernehmen) sind weder gebaut noch getestet.

## Antworten des Nutzers vom 2026-12-20

- **TSO 2026, Sternchen und Pause nach dem General Look** (Befund RW-6, entschieden 2026-12-31): In `regelwerk/dtv-tso-2026.json` fehlen beide (F I 4.2.4.1, 4.4.4.1). Die Datei bleibt so. Die TSO 2026 gilt nur bis zum 31.12.2026, neue Turniere laufen nach der TSO 2027, die beides hat; eine neue Revision würde nur noch bei alten Veranstaltungen als Abweichung gemeldet.
- **Turniere vor 2026:** werden nicht unterstützt. Die ältere TSO ist für das Programm ohne Belang; die TSO 2026 braucht deshalb kein Gültigkeitsdatum und keinen Ersatzhinweis für frühere Jahre.
- **Redance (WDSF):** entfällt, laut Nutzer gibt es seit 2026 kein Redance mehr. Alte Dateien mit Hoffnungsrunden werden weiter nachgerechnet.
- **Gleichstand am Meisterschaftsplatz in der Endrunde:** bleibt offen, Platz bleibt geteilt; Frage an den DTV.

## Absolute Wertung WDSF AJS (2026-12-20)

- Gebaut: Kern, Regeldatenblock mit eigener AJS-Fassung, Speicherung, Dialog, Druck, HTML (nur Punkte), Tests, Selbsttest (`docs/wdsf-ajs-berechnung.md` Abschnitt 7).
- Annahmen AJS-A1 bis AJS-A9 bestätigen lassen.
- Bericht der Wertungsabweichungen je Wertungsrichter gebaut 2026-12-29 (`docs/wertungsabweichung.md`). Auch für Endrunden mit Plätzen. Offen: Schwellen bestätigen.
- AJS auf dem Tablet ist gebaut (`docs/digitale-wertung.md`). Nicht gebaut: Export der Einzelwertungen an die WDSF.

## AJS 24 (2026-12-29)

- Gebaut und Vorgabe im Regelwerk WDSF 2027 ab Revision 9, AJS 3.0 bleibt wählbar. Rechenweg, Nachrechnung und Entscheidungen: `docs/wdsf-ajs24.md`.
- Offen: Eine Regelschrift der WDSF liegt nicht vor; die Rechnung stützt sich auf veröffentlichte Ergebnisse. Die Annahme einer Meldung mit `onScaleSkating` ist nicht gegen die echte API erprobt. Auf echten Geräten nicht erprobt.

## Antworten des Nutzers vom 2026-12-20 (AJS)

- AJS 3.0 ist die aktuell gültige Fassung.
- Grand Slam, Kontinentalmeisterschaft und Super Grand Prix als WDSF-Turnierformen mit AJS-Geltung anlegen (Nutzer: „vermute ja“). Umgesetzt 2026-12-20.
- Rückzug oder Disqualifikation in einer AJS-Runde: Das Paar erhält den letzten Platz der laufenden Runde. Umgesetzt 2026-12-20, präzisiert nach HB 1.22 (Rückzug mitten in der Runde: Platz nach den bisherigen Wertungen).
  - Offen: mehrere betroffene Paare in derselben Runde (geteilter letzter Platz als Annahme), und ob dasselbe für WDSF-Skating-Runden gelten soll.

## Aus den Chairperson-Unterlagen folgt (2026-12-20)

Grundlage: `wdsf-regeln-abgleich.md`, Nachtrag 2026-12-20 (N1–N6). Die Vorschläge 1, 2, 3, 5 und 6 sind umgesetzt, siehe unten. Offen sind:

4. **Mehrere Paare Letzter in einem Finaltanz** (Handbuch 1.11, 1.15, 1.8): erfassen und rechnen können, statt auf Papier auszuweichen. Verpasste bzw. abgebrochene Finaltänze als „Letzter“ markieren; in Vorrunden keine Kreuze im Tanz.
7. **WR-Ausfall erweitern** (F2, Handbuch 2.2–2.4):
   - Erledigt 2026-12-29: Die Zahl bleibt bei WDSF-Turnieren gleich (Annahme aus der Praxis, die WDSF beschreibt es nicht). Der Dialog bietet zuerst den Ersatz an, warnt beim Weiterwerten, und für einen Ausgefallenen kann später noch jemand einrücken. **Offen:** Ob die WDSF eine Endrunde ohne die Plätze des Ausgefallenen annimmt, zeigt erst ein Versuch gegen die echte API (`docs/schnittstelle-wdsf.md`, Annahme 9). Ebenfalls offen: Kommt der Ausgefallene selbst zurück, geht das nur über die Rücknahme, solange das kleinere Gericht nichts gewertet hat.
   - Fällt ein WR mitten in einem Tanz aus, alle seine Wertungen dieses Tanzes streichen.
   - Wertungsgericht per Los auf die nächstniedrigere ungerade Zahl bzw. AJS-taugliche Zahl verkleinern (12 → 10, Gruppen gleich groß), mit Vermerk.
   - Ersatz-WR: Hinweis „aktive Lizenz prüfen“.
8. **Runde wiederholen** (Handbuch 1.7, 3.3, 3.4): Wertungen einer Runde bzw. eines Tanzes verwerfen, Paarliste korrigieren, neu werten, mit Vermerk. Gilt bei verlorenen Wertungen und bei falsch aufgerufenen Paaren.
9. **Entwurf des Chairperson Report** aus dem Protokoll:
   - Kopf, Auswertungssystem, Zeitplan Soll/Ist
   - Vorfälle: DQ, Rückzug, Abbruch, WR-Ersatz und -Verkleinerung, wiederholte Runden, Freilose, Startnummernwechsel
   - Feldliste im Nachtrag N5
   - Dazu Druck „alle Wertungen aller Runden“ für die Chairperson (OP 2018, 4.1).
10. **Abschluss je Fassung:** Upload mit „Turnier schließen“, Bögen 48 h, Bericht 7 Tage, Aufbewahrung 30 Tage. Meldeprüfung gegen die WDSF-Datenbank vor dem Turnier und am Turniertag. Beides gehört zur API-Anbindung.
11. **Kleinere Punkte:**
    - Status „nicht erschienen“ und „entschuldigt“ getrennt exportieren (1.24).
    - Verspätete Paare in der ersten Runde nur zum letzten Tanz aufnehmen (1.14).
    - Pause 30 Minuten HF → F als Datum.
    - Vorschlag „mehr als 8 im Finale → beste 5“ in der Finalauswahl (1.13).
    - Ten-Dance-Disziplinfolge je Runde (3.16).
    - Digi-Entwurf ergänzen: Bestätigen erst nach allen Paaren, Scrutineer bestätigt jeden Heat, Paar aus fremdem Heat nachtragen, Hinweis „nur Presentation“ bei CP im VF/HF.

**Offene Fragen** (Nummern wie in den Entscheidungen unten):

4. **Mehrere Letzte im Finaltanz:** Wie gehen sie in die Rechnung ein? Bei 6 Paaren und zwei Letzten: beide Platz 6 oder je 5,5? Das steht nicht in den Unterlagen.
5. **„Letzter im Tanz“ unter AJS** (abgebrochenes Solo, Handbuch 1.9): niedrigster Wert, Tanzergebnis 0 oder Rang hinter allen?
7. **AJS 3.0:** Das Handbuch trägt „Version 3.0“ als eigene Fassungsnummer. Eine AJS-Versionsnummer nennt keine der Unterlagen. Ist „AJS 3.0“ die Bezeichnung aus den Excel-Tabellen bzw. dem Adjudicators Handbook? Für die Datei `fassung` bleibt sie bis dahin unbelegt.

## Entscheidungen des Nutzers vom 2026-12-20 zu den Chairperson-Unterlagen

- Grundsatz: Bei WDSF-Turnieren gelten die WDSF-Vorgaben; Angaben des Nutzers können falsch sein und treten dahinter zurück.
- Frage 1 (Disqualifikation bei WDSF): Paar wird Letzter der Runde (HB 1.2/1.11); das Aufrücken nach HB 1.4 als Schalter in der Regelwerksdatei vorsehen, weil das Handbuch uneinheitlich ist.
- Frage 2 (Rückzug mitten in einer Runde): nach Handbuch 1.22 – Wertungen bis zur Meldung bleiben, Platz danach; Rückzug vor/zwischen Runden: Letzter der nicht mehr getanzten Runde, niemand rückt nach.
- Frage 3 (Ausfall eines AJS-Wertungsrichters): bei unserer Lösung bleiben (als ausgefallen markieren, keine 0). Nur beim Hochladen steht für ihn 0, das heißt bei der WDSF „nicht gewertet“ (seit 2026-12-29).
- Frage 6 (Super Grand Prix): Zahl der Wertungsrichter und AJS-Toleranz „definiert die Chairperson“. Umgesetzt als `festlegung: "chairperson"` in `ajs.geltung` (keine Vorgabe, ausdrückliche Wahl im Dialog, Vermerk im Ausdruck) und `wertungsrichterZulaessig` [8, 10, 12]. Nutzerangabe, WDSF-Fundstelle fehlt.
- Frage 7 (Herkunft „AJS 3.0“): weiß der Nutzer nicht. Fassungskennung „3.0“ bleibt; die Herkunft bleibt offen.
- Offen bleiben Frage 4, 5 und 7 (mehrere Letzte im Finaltanz, „Letzter im Tanz“ unter AJS, Herkunft „AJS 3.0“).

### Umsetzung vom 2026-12-20 (Chairperson-Unterlagen)

- [x] Vorschlag 1 AJS-Toleranz je Turnierform und Rundentyp vorbelegt (`ajs.geltung[].toleranz`, `ajsToleranzvorgabe`), Abweichung im Ausdruck vermerkt (`ajsVermerke`). Ersetzt AJS-A1.
- [x] Vorschlag 2 Rückzug nach HB 1.22 für AJS-Runden (`Runde::ausfaelle`, `werteAjs`, Dialog „Rückzug / Disqualifikation …“, zurücknehmbar nach HB 1.23). Wer sich trotz Rückzug qualifiziert, steht mit Rückzug vor der Runde in der Folgerunde.
- [~] Vorschlag 2 für Skating-Runden: Die Ausfall-Erfassung rechnet schon nach HB 1.22 (Kreuze der getanzten Tänze zählen, im Finale ab dem Tanz letzter Platz). **Offen:** Das TSO-Nachrücken (Annahme F5) wird auch bei WDSF angeboten; HB 1.22 sagt „niemand rückt nach“. Liegt in der Oberfläche des Rundenablaufs, nicht in diesem Auftrag.
- [~] Vorschlag 3 Disqualifikation: `schalter.dqPlatzEndrunde` = `letzterDerRunde` (WDSF-Vorgabe, Nutzerentscheidung) oder `aufruecken` (HB 1.4). **Offen:** Neuberechnung je Tanz nach Skating ohne das Paar (HB 1.4); heute rücken nur die Plätze auf. Aufrufer ohne Regelwerk (Video, Monitor, Druck, HTML) nehmen für WDSF die Fassung zum Turnierdatum.
- [x] Vorschlag 5 Rundentyp: in einer Folgerunde 25–28 Paare = Viertelfinale, 13–14 = Halbfinale, wenn die Geltung das vorsieht (`ajsRundentypImTurnier`, AJS-A8).
- [x] Vorschlag 6 Turnierformen ergänzt: Grand Slam, Kontinentalmeisterschaft (`WDSF KM`), Super Grand Prix, World Cup, Continental Cup (AJS nach Ermessen), Subkontinentalmeisterschaft (`WDSF SubKM`). WM/World Open mit AJS-tauglichen WR-Zahlen; Prüfung beim Anlegen warnt (`ajsWertungsrichterHinweis`), gerade zulässige Zahlen sind kein Fehler mehr.
- [x] AJS-A2: an der Grenze kommen alle Gleichstehenden weiter (HB 3.11, Rules E.8.1.2); nur beim Schnitt ins Finale wählt die Chairperson.
- [x] `abzug: "keiner"`: Kern nimmt keinen Abzug mehr an (`setzeAjsAbzug`), alte Abzüge werden nicht gerechnet und nicht gedruckt, Hinweis in der Auswertung.
- Finalgröße: Rules E.8.1.2 (höchstens 6, sonst Chairperson 3–6) bleibt vor HB 1.13 (höchstens 8, sonst beste 5); Vorschlag „beste 5“ in der Finalauswahl weiter offen (Vorschlag 11).
- Weiter offen: Vorschläge 4, 7–11 sowie Chairperson-Bericht, Solo/Duel-Finalformat, gesetzte Paare/Freilose, Datenlieferung an die WDSF.

## Entscheidung des Nutzers vom 2026-12-20 (abends): WDSF-Fassungen 2025/2026

- `regelwerk/wdsf-2025.json` und `wdsf-2026.json` bleiben **vorerst** im Programm („Vorerst behalten“).
- Ihre Quellen sind nicht belegt; beide tragen in `offen` den Eintrag „Annahme – Herkunft unbelegt“.
- Vor einer Abnahme/Zertifizierung erneut entscheiden: belegen oder streichen (dann auch den Eintrag in `src/app/CMakeLists.txt` und die Erwartungen in `tst_rundenablauf::regelfassung` und im Selbsttest „Regelwerk: Anlegen …“ zurückstellen).

## Urkunden- und Startnummerndesigner (2026-12-20)

- Mehrplatz: Layout-Bilder liegen im Kopf der Veranstaltung (ADR-19).
  - Jede Kopfänderung (z. B. Startgeld-Buchung) schickt die Bilder mit an alle Arbeitsplätze.
  - Vorschlag: `layoutBilder` in `netzbetrieb` als eigenen Teil verteilen, nur bei Änderung.
  - Bis dahin: Bilder beim Einlesen verkleinert (2000 bzw. 2480 Bildpunkte, JPEG 85).
- Behoben 2026-12-24: eigene Menüpunkte „Drucken → Gestaltung → Urkundendesigner … / Startnummerndesigner …“ (`Hauptfenster::oeffneDesigner`). Der Weg über „Designer …“ in „Urkunden drucken“ / „Startnummern drucken“ bleibt. Über das Menü angelegte Layouts werden nicht von selbst zum gewählten Layout; gewählt wird weiter im Druckdialog.
- Startnummern-Vorlagen (2026-12-25): die Werbefläche nimmt ein Bild oder einen Text auf; mehrere Sponsoren in einem Bild zusammenstellen. Kein Vorschlag der Kinderkarte nach Altersgruppe, die Wahl trifft der Nutzer im Druckdialog.
- Startnummern-Vorlagen: Ziffernform aus Arial Narrow, ersatzweise Arial, Helvetica oder Liberation Sans, auf die WDSF-Maße gebracht. Ohne Arial (übliches Linux) hat die 1 einen Fußstrich; für WDSF-Turniere auf einem Rechner mit Arial drucken.
- Layout je Turnier (Urkunden-/Startnummernlayout im Turnier) fehlt; heute ein gewähltes Layout je Veranstaltung und Art, im Dialog umstellbar.
- Check-in-Nachdruck der Startnummer nimmt das gewählte Layout der Veranstaltung; eine Auswahl im Check-in selbst fehlt.
- Druckvorschau „A4 hoch/quer“ wirkt bei Layouts mit eigener Blattgröße nicht (die Größe kommt aus dem Layout).
- Designer: eine Auswahl zur Zeit (keine Mehrfachauswahl, kein Ausrichten mehrerer Objekte); Linien nur waagrecht über den Griff, schräge Linien über Breite/Höhe im Eigenschaftsfeld.
- Bedienprüfung am echten Bildschirm steht aus (Selbsttest und Bildschirmfotos offscreen).
- Behoben 2026-12-20: Selbsttest mit `--bildschirmfoto` stürzte ab (rc 139). Ursache (mit QPointer nachgewiesen): `s`/`rs` in `demo.cpp` zeigten in ein Turnierfenster, das mit `tf->close()` (`WA_DeleteOnClose`) gelöscht war; jetzt werden sie nach dem erneuten Öffnen neu geholt.
- Druck auf echten Drucker (macOS, gefunden 2026-12-20): `QPrinter::setPageLayout` mit Rand 0 schlägt am nativen Drucker immer fehl (auch A4 quer), das Blatt bleibt A4 hoch mit Druckerrändern.
  - Für Designer-Layouts mit eigener Blattgröße umgangen (Vollseite, Größe/Lage/Ränder einzeln: `zeichnen.cpp`, `vorschau.cpp`).
  - Querformatige Listen am echten Drucker vermutlich betroffen, nicht geändert; mit einem echten Ausdruck prüfen.
- Mehrplatz: Nachrichtengrenze 64 MB (`src/netz/verbindung.cpp`); verkleinerte Layout-Bilder liegen weit darunter, viele große Hintergründe in einer Veranstaltung wären aber im Kopf jeder Kopfänderung.
- Entschieden 2026-12-20 (Nutzer): „Zwei je Paar“ = zweimal dasselbe Blatt mit beiden Namen. `{name}` liefert dabei das Paar; wer je Person verschieden gestalten will, nutzt `{name1}`/`{name2}` in einem eigenen Layout (dann aber auf beiden Blättern gleich). Einzelstarter und Teams bekommen ein Blatt.

## Aufträge vom 2026-12-26

- **Nicht angetretene Paare nachträglich austragen (Wunsch aus der Praxis):** umgesetzt. „Sonderfall … → Nicht angetreten …“ in der Wertung und bei der Qualifikation, mehrere auf einmal, Paare ganz ohne Kreuz als Vorschlag, zurücknehmbar. Wer die Fläche nie betreten hat, zählt nicht zum Starterfeld: kein Platz, nicht als geschlagen gezählt, an die ESV als „fehlt“. Das gilt in allen Wettbewerbsarten und auch in einer direkten Endrunde (Entscheidung des Nutzers 2026-12-30: angetreten ist, wer zum ersten Tanz die Fläche betritt, F I 6.5.1.5). Wer im ersten Tanz aufgibt oder sich verletzt, ist gestartet und wird platziert. Wer früher getanzt hat und zur Endrunde fehlt, behält nach F I 6.7.5 seinen Platz (schlechteste Wertung).
- **Lehrbuch von M. Williams, Prüfung 5P Aufgabe 5:** Der Nutzer hat den vermuteten Fehler am 2026-12-26 per E-Mail an Dallas Williams gemeldet; Antwort steht aus.
- **Redance:** bleibt entfallen. In den WDSF Competition Rules 2026 und 2027 kommt sie nicht vor. Das am 2026-12-26 vorgelegte „Management of the WDSF World Ranking Tournaments (2020)“ (Kennung 191110, Datei von August 2023) schreibt sie für GrandSlam und World Open vor, stellt sie beim Open frei und verbietet sie bei PD-Turnieren. Es ist die ältere Fassung: Rules 2026 E.8.1.2 verweist auf das „Management for all WDSF Competitions“, und dessen aktuelle Tabelle (`CompetitionManagement-2025V2a.xlsx`, Februar 2026) enthält keine Redance. Zur Sicherheit in die E-Mail an die WDSF aufnehmen, weil die Zertifizierung (2.3, 5.6) sie noch verlangt.
- **WDSF-Testzugang:** gibt es zurzeit nicht.
- **Auskunft aus der Praxis (2026-12-29)** zu Fragen aus der E-Mail an Dallas Williams: Nur das GrandSlam-Finale in Schanghai wird im Duell-Modus getanzt, immer zwei Paare auf der Fläche, gerechnet wie bei den anderen Turnieren. Gruppentänze gibt es dabei wohl nicht („glaub ich“). GrandSlams rechnen alle mit AJS 24, nicht mit 3.0; das ist im Regelwerk 2027 schon die Vorgabe. Duell-Finale umgesetzt, Annahmen in `wdsf-ajs24.md`, Abschnitt 7. Noch bestätigen lassen: keine Gruppentänze, Auslosung jeder gegen jeden, Vorgehen bei mehr oder weniger als sechs Finalpaaren.
- **Offene Fragen an die WDSF:** ganz am Ende gesammelt per E-Mail an die WDSF bzw. Dallas Williams, nur was die Dokumente nicht beantworten.
- **WDSF 2.1:** Bis Testfälle der WDSF vorliegen, prüft `tst_skatingbuch` gegen 173 Beispiele aus dem Lehrbuch von Martha Williams (Version 8, August 2024).

## Bewusst so

- Die Erfassung folgt dem Zettel, den dieses Programm druckt: 15 Paare je Seite, Tanz für Tanz. Wer fremde Zettel verwendet, kann mit den Pfeiltasten anders gehen.
- Einzelne Korrekturen werden vermerkt, aber nicht einzeln begründet.
- Abbruch innerhalb eines Tanzes der Endrunde: Die TSO regelt nicht, wie ein halb gewerteter Tanz zählt. Die Turnierleitung entscheidet.
- Zeigt das Turnierfenster „Nur Ansicht“ und wird das Turnier frei, übernimmt es das Bearbeiten erst auf Knopfdruck.
- Ein Paar, das nicht antritt, zählt bei der Obergrenze von zwölf Paaren (TSO F I 6.5.4.4) mit. Die TSO sagt nicht, ob gemeldete oder angetretene Paare gemeint sind.

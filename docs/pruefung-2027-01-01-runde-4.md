# Prüfrunde 4 vom 1.1.2027, Befundliste

Geprüft wurde `afb2bbd4` (`origin/main` am Abend des 1.1.2027) mit allen 27 Prüfern. `taf-regelwerk` lief nicht mit, weil die TAF zurückgestellt ist. Nichts ist behoben.

`main` ist seitdem weitergelaufen. Ob ein Befund dort noch besteht, ist vor dem Beheben nachzusehen; die Fundstellen gelten für `afb2bbd4`.

| | P0 | P1 | P2 | P3 | Summe |
|---|---|---|---|---|---|
| Doppelte einmal, nach der Gegenprüfung | 0 | 1 | 46 | 50 | 97 |
| wie von den Prüfern gemeldet | 0 | 2 | 47 | 49 | 98 |

Die Prüfer kannten die offenen Punkte der früheren Runden und haben sie nicht noch einmal gemeldet. Vergleichbar ist die Zahl deshalb nur mit Runde 3.

Herkunft nach Angabe der Prüfer: 68 sind Folge oder Lücke einer früheren Korrektur, 26 sind neu gefunden, 3 standen schon in einem Bericht.

## 1. Was zuerst ansteht

- **R4-SE-1 (P1):** Gemeinsame Landesmeisterschaft. Sind ein Paar aus dem eigenen und eines aus einem anderen Landesverband disqualifiziert, kann der Platz im eigenen Landesverband zu schlecht sein. Ein zulässiger Aufstieg durch Beschluss wird abgelehnt, ein schon erfasster geht als „kein Aufstieg“ an die ESV. Die Endplätze stimmen.
- **Als erledigt geführt, besteht aber noch:** OP-1 (R4-MP-1), R2-DTV-1 (R4-DTV-2) und R2-FL-1 (R4-FL-1). Die Einträge in `p2-liste.md` sind zu berichtigen.
- **Für das Büro am Turniertag spürbar:** R4-PF-1 (falscher Zettel nach dem Neuöffnen), R4-GV-1 (Warnung zum fehlenden Paar verschwindet), R4-MT-3 (Siegerehrungsliste gesperrt), R4-VA-1 und R4-DB-1 (Turnierrechner kann einschlafen).

## 2. Gegenprüfung

Zwei unabhängige Prüfer haben zwölf Fälle mit eigenen Programmen nachgestellt: die beiden gemeldeten P1 und zehn P2, die P1 sein könnten. Keiner ist ganz widerlegt. Alle übrigen Befunde sind **nicht** gegengeprüft.

| Kennung | Ergebnis |
|---|---|
| R4-BC-2 | teilweise bestätigt |
| R4-ESV-1 | bestätigt |
| R4-ESV-2 | bestätigt |
| R4-KW-3 | bestätigt, von P2 auf P3 |
| R4-MP-1 | bestätigt, von P1 auf P2 |
| R4-MT-3 | bestätigt |
| R4-PF-1 | teilweise bestätigt |
| R4-SE-1 | bestätigt, von P2 auf P1 |
| R4-VW-1 | bestätigt, von P1 auf P2 |
| R4-WS-1 | teilweise bestätigt |
| R4-WS-2 | bestätigt |
| R4-WT-2 | bestätigt |

- R4-VW-1: stiller Verlust, aber nur ohne Netz bei gemischten Programmständen. Kein Platz ändert sich.
- R4-KW-3: Die Gesamtsumme stimmt, abweichen kann nur die Aufteilung je Tag und je Kasse.
- R4-MP-1: Betroffen ist der öffentliche Zwischenstand, nicht das Endergebnis. Die Turnierleitung sieht eine Warnung.
- R4-WS-1: Die Zeile „Schrittvermerk“ ist widerlegt, den Menüpunkt gibt es nur bei DTV-Turnieren.
- R4-PF-1: Der angefangene Zettel bleibt erhalten, er ist nicht verloren. Es steht nur der falsche da.
- R4-BC-2: Eine Sperre ist nur bei disqualifizierten Paaren klar richtig. Ein ausgeschiedenes Paar darf nachgetragen werden (Anforderung 7.21), dort reicht ein Hinweis.

## 3. Kein Befund, bewusst so

- **Abzug der Chairperson (AJS):** R4-WC-1 und R4-WS-5 meldeten, dass ein übernommener Abzug abgezogen, aber nirgends gezeigt wird. Das ist so gewollt (Nutzer, 1.1.2027), weil ein Abzug in einem Turnier praktisch nicht vorkommt.
- **Zurückgezogen:** R4-WT-1 (QR-Film bei laufender Abfrage) war ein Lesefehler.

## 4. Entscheidungen und Fragen

- **R4-KW-2, Nutzer:** Soll eine Barauszahlung zu einer Überweisung buchbar sein? Bisher ist es als Festlegung ausgeschlossen.
- **WDSF, Abzüge:** Die Regeln für Caribbean Dances 2025 (Tabelle der Strafen, S. 32 und 33) nennen Abzüge von einzelnen Kriterien. Rechnen die Wertungsrichter sie schon in ihre Note ein? Dann braucht das Programm nichts. Der Kommentar an `kAjsAbzugSichtbar`, kein Regelwerk kenne einen Abzug, stimmt so nicht.
- **WDSF, R4-BC-2:** Darf ein ausgeschiedenes Paar über „Paar fehlt auf dem Bogen“ wieder aufgenommen werden?
- **DTV, R4-TV-4:** Gilt das Verbot der Startnummern vor dem Start einer Meisterschaft auch für die Videoübertragung?
- Weitere Fragen stehen bei den einzelnen Befunden in Abschnitt 7.

## 5. Alle Befunde

| Kennung | Stufe | Befund | Fundstelle | Prüfer | Herkunft | Gegenprüfung |
|---|---|---|---|---|---|---|
| R4-SE-1 | P1 | Gemeinsame Landesmeisterschaft: Disqualifiziertes Paar hinter einem Paar verschiebt dessen Platz im eigenen Landesverband | `src/kern/beschluss.cpp:282` | skating-experte | aus Korrektur | bestätigt, von P2 auf P1 |
| R4-BC-1 | P2 | Wer das Turnier leitet, kann darin werten, ohne Warnung beim Start und ohne Spur im Bericht | `src/kern/ablauf.cpp:2132`, `src/kern/personalplan.cpp:878` | beisitzer-chairperson | aus Korrektur | – |
| R4-BC-2 | P2 | „Paar fehlt auf dem Bogen“ (WDSF) nimmt auch ausgeschiedene und disqualifizierte Paare wieder auf | `src/kern/ablauf.cpp:2922`, `src/app/hauptfenster.cpp:725`, `src/server/digidienst.cpp:712` | beisitzer-chairperson | neu gefunden | teilweise bestätigt |
| R4-BC-3 | P2 | Wertungsrichter tanzt am selben Tag: bei gleicher DTV-Nummer, aber anderer Schreibweise des Namens keine Warnung | `src/kern/auswertung.cpp:992` | beisitzer-chairperson | aus Korrektur | – |
| R4-CH-1 | P2 | Mit "Nur offene" heißt ein schon eingechecktes Paar "Nichts gefunden" und "nicht gemeldet" | `src/app/checkin.cpp:1944-1951` | checkin-helfer | aus Korrektur | – |
| R4-CH-2 | P2 | Nachmeldung nicht zurücknehmbar, weil das Startgeld des regulären Starts ihr zugerechnet wird | `src/kern/checkin.cpp:521-523`, `src/kern/startgeld.cpp` | checkin-helfer | aus Korrektur | – |
| R4-DB-1 | P2 | Mit verbundenen Check-in-Terminals darf der Turnierrechner weiter einschlafen (D3-1 besteht dafür noch) | `src/app/wachhalten.cpp:64`, `src/server/web/checkin.js:343`, `src/server/webserver.cpp:763` | dauerbetrieb | aus Korrektur | – |
| R4-DTV-1 | P2 | „Optimieren“ verschachtelt JMC-Formationsturniere, die Regelprüfung meldet nichts | `src/kern/planoptimierung.h:4`, `src/kern/planregeln.cpp`, `docs/wettbewerbsarten/jmc.md:170` | dtv-regelwerk | neu gefunden | – |
| R4-DTV-2 | P2 | Startnummern stehen vor dem Start weiter in den Verweisen der Paarliste (Lücke von R2-DTV-1) | `src/html/htmlexport.cpp:1207` | dtv-regelwerk | schon berichtet | – |
| R4-DTV-Z-01 | P2 | Aushang der Ausgeschiedenen nennt bei gemeinsam getanzten Turnieren eine andere Zahl geschlagener Paare als das Teilergebnis | `src/druck/listen.cpp:1983`, `src/druck/listen.cpp:160` | dtv-zertifizierer | aus Korrektur | – |
| R4-DTV-Z-02 | P2 | „In andere Turniere kopieren“ setzt Turnierleiter, Beisitzer und Chairperson ohne Lizenzwarnung | `src/app/seiten.cpp:2345`, `src/kern/personalplan.cpp:809`, `src/app/seiten.cpp:2571` | dtv-zertifizierer | neu gefunden | – |
| R4-ESV-1 | P2 | Erneuter Abruf setzt die gewählte Aufstellung eines Teams ohne Hinweis zurück, auch für eine getanzte Runde | `src/esv/esvimport.cpp:230-237` | esv-schnittstelle | neu gefunden | bestätigt |
| R4-ESV-2 | P2 | Ummeldung im kombinierten Turnier hebt eine Abmeldung im Programm still auf | `src/esv/esvimport.cpp:969` | esv-schnittstelle | aus Korrektur | bestätigt |
| R4-ESV-3 | P2 | Vom Summenzettel gehen die erfassten Summen je Wertungsrichter als null hinaus | `src/esv/ergebnis.cpp:759`, `docs/schnittstelle-esv.md:413` | esv-schnittstelle | neu gefunden | – |
| R4-FL-1 | P2 | Am Turnierende sind die Knöpfe der offenen Punkte rechts abgeschnitten (R2-FL-1 besteht noch) | `src/app/ablaufseite.cpp:2425` | fensterlayout | schon berichtet | – |
| R4-FL-2 | P2 | Bei 150 % Schrift lässt ein nicht angetretenes Paar in der Tanzmaske keine Zeile übrig, und das Fenster wird höher als der Bildschirm | `src/app/ablaufseite.cpp:660` | fensterlayout | aus Korrektur | – |
| R4-GV-1 | P2 | Anwesendes Paar fehlt in der Runde: Die Warnung verschwindet mit dem ersten Wertungsbogen, danach erinnert im Ablauf nichts mehr daran | `src/kern/nachtrag.cpp:141`, `src/kern/ablauf.cpp:2220` | grossveranstaltung | aus Korrektur | – |
| R4-GV-2 | P2 | Ein Saal fällt aus: Nach dem Umplanen zeigt der Saalmonitor das Turnier weiter im alten Saal, im neuen bleibt er leer | `src/server/monitorfolge.cpp:613`, `src/server/leitungsdaten.cpp:786`, `src/app/zeitplanseite.cpp:1109` | grossveranstaltung | neu gefunden | – |
| R4-KW-1 | P2 | Partnerturnier löschen ändert das Soll seiner Paare still auf die Gebühr des führenden | `src/kern/stammdaten.cpp:319-327`, `src/app/einstellungsseiten.cpp:321-331`, `src/kern/startgeld.cpp:124-132` | kassenwart | aus Korrektur | – |
| R4-KW-2 | P2 | Eine Barauszahlung zu einer Überweisung lässt sich nicht buchen | `src/app/startgeld.cpp:455-490`, `src/app/startgeld.cpp:504`, `src/kern/startgeld.cpp` | kassenwart | neu gefunden | – |
| R4-MT-1 | P2 | Große Schrift kürzt Landesverband und Nation auf den Moderationslisten, auch bei normalen Namen | `src/druck/zeichnen.cpp:55`, `src/druck/moderationslisten.cpp:172` | moderation-turnierleitung | aus Korrektur | – |
| R4-MT-2 | P2 | Siegerehrung am Tablet nennt weder Nation noch Landesverband, bei WDSF bleibt die Spalte leer | `src/server/leitungsdaten.cpp:92`, `src/server/web/app.js:1089` | moderation-turnierleitung | aus Korrektur | – |
| R4-MT-3 | P2 | Überholte Stichrunde um Platz 1 sperrt Siegerehrungsliste und Urkunden, obwohl der Ablauf weitergeht | `src/kern/stichrunde.cpp:1260`, `src/kern/ablauf.cpp:2084` | moderation-turnierleitung | aus Korrektur | bestätigt |
| R4-MT-4 | P2 | Bei Eingabe als Kreuzsumme nennt das Tablet alle Wertungsrichter als fehlend | `src/server/leitungsdaten.cpp:180`, `src/server/web/app.js:1154` | moderation-turnierleitung | aus Korrektur | – |
| R4-MT-5 | P2 | Englisches Tablet nennt die Tänze in der Tanzfolge auf Deutsch | `src/server/antwortsprache.cpp`, `src/server/leitungsdaten.cpp:335` | moderation-turnierleitung | aus Korrektur | – |
| R4-MP-1 | P2 | Nach einer Wertungskorrektur zeigen Turnierseite, „Alle Paare“, „Nach Vereinen“ und „Wertungen je Paar“ Plätze und „noch im Turnier“ zum veralteten Feld | `src/html/htmlexport.cpp:1914` | moderator-publikum | schon berichtet | bestätigt, von P1 auf P2 |
| R4-NP-1 | P2 | Aufstellung zweimal geändert, Hauptrechner neu gestartet: falsche Meldung „ältere Fassung“, und „Übernehmen“ holt die überholte Aufstellung zurück | `src/app/netzbetrieb.cpp:1653-1680` | netzwerk-pechvogel | aus Korrektur | – |
| R4-NP-2 | P2 | Zurückgenommene Nachmeldung wird nach älterer Fassung als fehlend gemeldet; „Nachtragen“ kehrt den letzten Stand um | `src/app/netzbetrieb.cpp:1900` | netzwerk-pechvogel | aus Korrektur | – |
| R4-NP-3 | P2 | Nach dem Zurückstellen einer vorgehenden Uhr bietet „Wiederherstellen …“ eine ältere Sicherung als „neueste“ an | `src/daten/sicherung.cpp:397-409`, `src/app/auswahl.cpp:713-721` | netzwerk-pechvogel | aus Korrektur | – |
| R4-PF-1 | P2 | Nach dem Neuöffnen des Fensters steht ohne Meldung der falsche Zettel da, weitere Tasten landen dort | `src/app/ablaufseite.cpp` | protokollfuehrer | aus Korrektur | teilweise bestätigt |
| R4-TQ-2 | P2 | Erinnerung ans erneute WDSF-Hochladen ist für Disqualifikation und Rückzug ungetestet | `src/kern/auswertung.cpp:1040`, `src/wdsf/tst_wdsf.cpp:3476` | testqualitaet | aus Korrektur | – |
| R4-TQ-3 | P2 | Ummeldung in der ESV nach Turnierbeginn ist ungetestet | `src/esv/esvimport.cpp:963`, `src/druck/tst_kombimeldungen.cpp:262` | testqualitaet | aus Korrektur | – |
| R4-TQ-4 | P2 | Bar, Überweisung und Sonstige je Tag und je Kasse prüft kein Test | `src/kern/startgeld.cpp:137`, `src/druck/startgeldlisten.cpp:304` | testqualitaet | aus Korrektur | – |
| R4-TQ-5 | P2 | Verlorene Rücknahme einer Nachmeldung nach Öffnen einer älteren Fassung ist ungetestet | `src/app/netzbetrieb.cpp:1937` | testqualitaet | aus Korrektur | – |
| R4-TQ-6 | P2 | Abgebrochenes WDSF-Hochladen wird über das Fenster nicht geprüft | `src/app/hauptfenster.cpp:3979`, `src/app/wdsfselbsttest.cpp:1441` | testqualitaet | aus Korrektur | – |
| R4-TL-3 | P2 | Wechsel des Wertungssystems im Finale verwirft eine vorhandene Startfolge ohne Rückfrage | `src/app/ablaufseite.cpp:4973-4995`, `src/kern/ajs.cpp:871` | turnierleiter | neu gefunden | – |
| R4-TV-1 | P2 | Zeitplan, „Als Nächstes“, Eröffnung und Pausentafel nennen bei gemeinsam getanzten Turnieren nur eine Klasse | `src/app/videoszene.cpp:934`, `src/app/videoszene.cpp:1355`, `src/app/videofenster.cpp:1662` | tv-grafik | aus Korrektur | – |
| R4-UX-1 | P2 | Nach der Endrunde lässt sich nicht disqualifizieren, der Weg dorthin steht nirgends | `src/app/ablaufseite.cpp:3021`, `docs/hilfe-turniertag.md:212` | ux-turnierpraktiker | aus Korrektur | – |
| R4-VA-1 | P2 | Unter Windows heben sich die beiden Wachhalter gegenseitig auf, der Turnierrechner kann trotz verbundener Tablets einschlafen | `src/app/wachhalten.cpp:25-31`, `src/app/videofenster.cpp:3491`, `src/app/hauptfenster.cpp:566` | vereins-admin | aus Korrektur | – |
| R4-VW-1 | P2 | Älterer Stand löscht beim Speichern still `esvWettbewerbsart`, `abmeldungAusEsv`, `esvAngenommen`, `wdsfHochgeladen` | `src/daten/speicher.cpp:1987`, `src/daten/speicher.h:36-37` | versionswechsel | aus Korrektur | bestätigt, von P1 auf P2 |
| R4-WC-2 | P2 | In mehreren Listen fehlt bei WDSF-Turnieren das Land | `src/druck/unterlagen.cpp:744`, `src/druck/listen.cpp:2248-2263`, `src/druck/veranstaltungslisten.cpp:108` | wdsf-chairperson | aus Korrektur | – |
| R4-WR-1 | P2 | Sternpaare der Professional Division werden in der falschen Weltrangliste gesucht | `src/wdsf/wdsfrangliste.cpp:30-32` | wdsf-regelwerk | neu gefunden | – |
| R4-WR-2 | P2 | Importiertes Einladungsturnier der Formationen läuft mit absoluter Wertung statt Kreuzen und Plätzen | `src/wdsf/wdsfimport.cpp:156`, `regelwerk/wdsf-2027.js` | wdsf-regelwerk | aus Korrektur | – |
| R4-WS-1 | P2 | Nach vielen Korrekturen fehlt die Erinnerung, erneut zur WDSF zu senden | `src/kern/auswertung.cpp:1021` | wdsf-schnittstelle | aus Korrektur | teilweise bestätigt |
| R4-WS-2 | P2 | „WDSF aktualisieren“ holt einen ausgefallenen Wertungsrichter zurück ins Wertungsgericht | `src/wdsf/wdsfimport.cpp:1307` | wdsf-schnittstelle | aus Korrektur | bestätigt |
| R4-WS-3 | P2 | „Alle Einträge angenommen“, obwohl bei der WDSF Teilnehmer offen bleiben | `src/wdsf/wdsfupload.cpp:456` | wdsf-schnittstelle | neu gefunden | – |
| R4-WT-2 | P2 | Nach verlorener Quittung schließt das Gerät den zur Korrektur geöffneten Bogen mit den alten Werten wieder | `src/server/digidienst.cpp:1000`, `src/server/web/digi/digi.js:815`, `Regeln.kt` | wertungsrichter-tablet | neu gefunden | bestätigt |
| R4-AA-1 | P3 | Rückzug in der Endrunde steht auf der Webseite und im Feed, nicht auf der gedruckten Ergebnisliste (Skating) | `src/druck/listen.cpp:2561` | ausgaben-abgleich | neu gefunden | – |
| R4-BC-4 | P3 | Fällt ein Wertungsrichter in der Stichrunde aus, führt kein sichtbarer Weg zum Ausfalldialog | `src/app/ablaufseite.cpp:3030` | beisitzer-chairperson | aus Korrektur | – |
| R4-CH-3 | P3 | Grünes "Gespeichert: <Paar>", obwohl niemand eingecheckt wurde | `src/app/checkin.cpp:1870-1874`, `src/kern/checkin.cpp:174-183` | checkin-helfer | aus Korrektur | – |
| R4-DS-1 | P3 | Exportierte Veranstaltung und erledigte Eingaben sind für andere Benutzerkonten lesbar | `src/app/ordner.cpp:401`, `src/app/pruefliste.cpp:778`, `src/app/netzbetrieb.cpp:3609` | datenschutz-sicherheit | aus Korrektur | – |
| R4-DB-2 | P3 | Fehlermeldung zum Digi-Protokoll bleibt stehen und nennt keine Ursache | `src/server/digiprotokoll.cpp:118`, `src/server/digiablage.cpp:157`, `src/app/digiseite.cpp:1215` | dauerbetrieb | aus Korrektur | – |
| R4-DB-3 | P3 | Nach voller Platte gehen die gepufferten Protokollzeilen beim Beenden verloren | `src/server/digiprotokoll.cpp:109` | dauerbetrieb | aus Korrektur | – |
| R4-DB-4 | P3 | Nach Mitternacht verschwindet ein laufendes Turnier aus der Tablet-Übersicht | `src/server/leitungsdaten.cpp:763` | dauerbetrieb | aus Korrektur | – |
| R4-DTV-3 | P3 | Verdeckte Startliste ist bei Umlauten und kleinen Namenszusätzen nicht alphabetisch | `src/html/htmlexport.cpp:1870`, `src/feed/feed.cpp:211`, `src/server/monitorfolge.cpp:445` | dtv-regelwerk | aus Korrektur | – |
| R4-DTV-4 | P3 | Pflichtpause von zehn Minuten gilt nicht, wenn Gold oder Diamond Cup als Einladungsturnier kommt | `regelwerk/dtv-tso-2027.js` | dtv-regelwerk | aus Korrektur | – |
| R4-DTV-5 | P3 | Höchstzahl 11 in der Landesliga Formation und Solo-Formation fehlt | `regelwerk/dtv-tso-2027.js`, `src/kern/ablauf.cpp:2278`, `docs/wettbewerbsarten/formation.md:55` | dtv-regelwerk | neu gefunden | – |
| R4-DTV-Z-03 | P3 | „Offizielle des Turniers“ lässt ersetzte und ausgefallene Wertungsrichter weg, wenn nicht absolut gewertet wird | `src/druck/wertungslisten.cpp:665` | dtv-zertifizierer | aus Korrektur | – |
| R4-ESV-10 | P3 | Nach einer Korrektur sagt die Abschlussliste nicht, dass die ESV den alten Stand hat | `src/kern/abschluss.cpp:101`, `src/app/hauptfenster.cpp:3810-3820` | esv-schnittstelle | aus Korrektur | – |
| R4-ESV-4 | P3 | Zwischenstand bei tanzweiser Eingabe meldet Gesamtsumme 0 | `src/esv/ergebnis.cpp:774` | esv-schnittstelle | aus Korrektur | – |
| R4-ESV-5 | P3 | Gewählte Bundesliga-Staffel gilt bei jedem Abruf als Abweichung | `src/esv/esvimport.cpp:502` | esv-schnittstelle | aus Korrektur | – |
| R4-ESV-6 | P3 | Dialog für Ausfallmeldungen verschweigt die Angabe `detail` der ESV | `src/app/esvausfaelle.cpp:145`, `src/app/exportdialoge.cpp:1334` | esv-schnittstelle | aus Korrektur | – |
| R4-ESV-7 | P3 | Text nach Verbindungsfehler widerspricht sich | `src/app/exportdialoge.cpp:1332-1337`, `src/esv/esvclient.cpp:306` | esv-schnittstelle | neu gefunden | – |
| R4-ESV-8 | P3 | Spiegelt die ESV Zugangsdaten zurück, zeigt das Programm sie an | `src/esv/esvclient.cpp:347` | esv-schnittstelle | neu gefunden | – |
| R4-ESV-9 | P3 | Fehlt `meldung` in der Startliste, gilt das Paar als abgemeldet | `src/esv/esvjson.cpp:201` | esv-schnittstelle | neu gefunden | – |
| R4-FL-3 | P3 | Langer Name eines Wertungsrichters macht das Turnierfenster breiter als 1280 | `src/app/ablaufseite.cpp:5828` | fensterlayout | neu gefunden | – |
| R4-GV-3 | P3 | WDSF neben DTV: Der Check-in zweifelt bei jeder DTV-Nachmeldung eines WDSF-Paars die Einstufung an | `src/kern/checkin.cpp:467`, `src/app/checkin.cpp` | grossveranstaltung | aus Korrektur | – |
| R4-GV-4 | P3 | „Für den ganzen Tag ersetzen“: Bei vielen Turnieren mit Bedenken wird die Rückfrage höher als der Bildschirm, „Ersetzen“ liegt außerhalb | `src/app/personalplanseite.cpp:924`, `src/kern/personalplan.cpp:876` | grossveranstaltung | aus Korrektur | – |
| R4-KW-3 | P3 | Nachtragen nach altem Stand lässt Zahlung und Erstattung weg, auch wenn sie an verschiedenen Tagen oder Kassen lagen | `src/kern/startgeld.cpp`, `src/app/netzbetrieb.cpp:1737-1751` | kassenwart | aus Korrektur | bestätigt, von P2 auf P3 |
| R4-KW-4 | P3 | Befreiung und abweichender Betrag nach der Zahlung sind nicht nachvollziehbar | `src/app/startgeld.cpp`, `src/kern/modell.h` | kassenwart | aus Korrektur | – |
| R4-MT-6 | P3 | Tanzfolge verschweigt am Tablet, welche Tänze solo getanzt werden | `src/server/leitungsdaten.cpp:279`, `src/druck/moderationslisten.cpp` | moderation-turnierleitung | aus Korrektur | – |
| R4-MP-2 | P3 | Auf der Webseite heißen zwei Turniere mit gleichem Titel und verschiedener Turnierform gleich | `src/html/htmlexport.cpp:468`, `src/server/monitorfolge.cpp:73` | moderator-publikum | aus Korrektur | – |
| R4-SE-2 | P3 | Meisterschafts-Stichrunde mit teilweisem Gleichstand verfällt weiter, wenn ein Nichtberechtigter disqualifiziert wird | `src/kern/stichrunde.cpp:415` | skating-experte | aus Korrektur | – |
| R4-SE-3 | P3 | Hinweis zur Kreuzvorgabe und Schnitt zählen die Hälfte nach 6.5.4.1 verschieden | `src/kern/auswertung.cpp:582`, `src/kern/qualifikation.cpp:267` | skating-experte | aus Korrektur | – |
| R4-TQ-1 | P3 | Selbsttest stürzt ab, wenn der Assistent seinen Zugang nicht öffnen kann | `src/app/assistentselbsttest.cpp:1170` | testqualitaet | neu gefunden | – |
| R4-TQ-7 | P3 | Weitere unbemerkte Fehler in neuen Korrekturen | `src/kern/auswertung.cpp:1132`, `src/kern/auswertung.cpp:585`, `src/esv/esvimport.cpp:539` | testqualitaet | aus Korrektur | – |
| R4-TQ-8 | P3 | Eine Prüfung ist immer wahr | `tests/tst_ablaufplan.cpp:456` | testqualitaet | neu gefunden | – |
| R4-TL-1 | P3 | "Turnierleitung kopieren" ersetzt im Zielturnier eingetragene Personen, ohne sie zu zeigen | `src/app/seiten.cpp:2277-2290`, `src/kern/personalplan.cpp:816-836` | turnierleiter | neu gefunden | – |
| R4-TL-2 | P3 | Hinweis "Als abgemeldet vermerkt (Wertungsrichter)" nennt keinen nächsten Schritt | `src/kern/checkin.cpp:729-758`, `src/kern/ablauf.cpp` | turnierleiter | aus Korrektur | – |
| R4-TV-2 | P3 | Nach dem Wechsel zum nächsten Solotanz steht das letzte Paar des vorigen Tanzes in der Auswahl | `src/app/videofenster.cpp:1147-1156` | tv-grafik | aus Korrektur | – |
| R4-TV-3 | P3 | „47.–48. D“ wird in allen vier WDSF-Sätzen abgeschnitten | `src/app/videoszene.cpp:263`, `src/app/assets/videosaetze/erzeugen.py` | tv-grafik | aus Korrektur | – |
| R4-TV-4 | P3 | „Paar“ zeigt bei Meisterschaften schon vor dem Start die Startnummer | `src/app/videoszene.cpp`, `src/kern/kombiniert.cpp:191` | tv-grafik | aus Korrektur | – |
| R4-UX-2 | P3 | In der Qualifikation eingetragene Disqualifikation ist dort nicht zurückzunehmen | `src/app/ablaufseite.cpp:1614` | ux-turnierpraktiker | aus Korrektur | – |
| R4-UX-3 | P3 | Zwei gleich beschriftete Knöpfe „Alle offenen anwesend“ im Check-in, nur einer fragt nach | `src/app/checkin.cpp:1401`, `src/app/ablaufseite.cpp:1042` | ux-turnierpraktiker | aus Korrektur | – |
| R4-UX-4 | P3 | Frage nach dem gedruckten Zettel erscheint auch bei rein digitaler Wertung | `src/app/ablaufseite.cpp:5961` | ux-turnierpraktiker | aus Korrektur | – |
| R4-UX-5 | P3 | J, N und F8 fehlen in „Hilfe → Tastenkürzel“ und hinter „?“ | `src/app/hauptfenster.cpp:4760`, `src/app/ablaufseite.cpp:412` | ux-turnierpraktiker | aus Korrektur | – |
| R4-UX-6 | P3 | Kurzanleitung und Hilfe beschreiben nicht, was auf dem Bildschirm steht | `src/app/hauptfenster.cpp:4749`, `docs/hilfe-turniertag.md:51` | ux-turnierpraktiker | aus Korrektur | – |
| R4-UX-7 | P3 | Derselbe Stand heißt auf einer Seite „Zettel“ und „Bögen“ | `src/app/digiseite.cpp:814` | ux-turnierpraktiker | neu gefunden | – |
| R4-VA-2 | P3 | Bleibt beim Windows-Update ein zweites Fenster (Check-in) offen, verschwindet das Programm ohne Meldung | `src/update/installation.cpp:83`, `src/app/updateanbindung.cpp:509-531` | vereins-admin | aus Korrektur | – |
| R4-VW-2 | P3 | `docs/updates.md` nennt Netzprotokoll 9 und kein Dateiformat 9 | `docs/updates.md:124-125` | versionswechsel | neu gefunden | – |
| R4-VL-1 | P3 | Nach „In einzelne Teile zerlegen“ fährt das Paar anders herein, die Logofläche steht kurz losgelöst neben dem Balken | siehe Text | video-laie | neu gefunden | – |
| R4-WC-3 | P3 | Deutsches Wort im englischen Vermerk zur Toleranz | `src/kern/ajs.cpp:1662` | wdsf-chairperson | neu gefunden | – |
| R4-WC-4 | P3 | Interne Nummer eines Wertungsrichters und interne Prüfhinweise auf der Ergebnisliste AJS | `src/kern/ajs.cpp:1157`, `src/druck/listen.cpp` | wdsf-chairperson | neu gefunden | – |
| R4-WC-5 | P3 | Begriffe des deutschen Verbands in WDSF-Unterlagen | `src/druck/unterlagen.cpp:306`, `src/druck/listen.cpp:2218`, `src/kern/abschluss.cpp` | wdsf-chairperson | neu gefunden | – |
| R4-WR-3 | P3 | Bei Open mit 137 bis 140 Paaren schlägt das Programm 16 statt 12 Freilose vor | `src/kern/rundenablauf.cpp:269-276` | wdsf-regelwerk | aus Korrektur | – |
| R4-WS-4 | P3 | Nach Ausfall mitten in einer AJS-Runde meldet „WDSF aktualisieren“ fälschlich „andere Wertungen“ | `src/wdsf/wdsfimport.cpp:1032` | wdsf-schnittstelle | aus Korrektur | – |
| R4-WS-6 | P3 | Merker zum Hochladen entsteht erst beim Schließen des Dialogs | `src/app/hauptfenster.cpp:3973-3981`, `src/app/wdsfhochladen.cpp:24` | wdsf-schnittstelle | aus Korrektur | – |

Derselbe Befund kam zweimal: Der Prüfer datenschutz-sicherheit meldete R4-DTV-2 als Rest von R2-DTV-1 und fand die Nummern zusätzlich in der Schnittstelle `/api/veranstaltung` (`src/server/leitungsdaten.cpp:955-961`).

## 6. Was nicht geprüft ist

Alles lief offscreen auf einem stark ausgelasteten Mac. Allgemein fehlen Windows und Linux, echte Drucker, Tablets und Hallen-WLAN, die echten Server von ESV und WDSF sowie die Bedienung von Hand. Mehrere Prüfer haben überwiegend gelesen statt ausgeführt, vor allem die UX-Prüfung; sie war kein voller Durchgang.

- **ausgaben-abgleich:** Video (`videoszene.cpp`, `videoautomatik.cpp`) und Fenster: Teil der Anwendung, nicht als Bibliothek bindbar; Bildschirmaufnahmen sind nicht erlaubt. JMC, Duell-Finale, Hoffnungsrunde, weggelassener Tanz, absolute AJS-Wertung mit Punkten, WDSF-Upload-Inhalt; TAF, Battle, Jack & Jill, Sichtung zurückgestellt. Punkte, Kreuze, Rundennamen und Starterzahlen nur stichprobenweise, nicht per Skript; Kreuze je Wertungsrichter nicht.
- **beisitzer-chairperson:** Bedienung der Oberfläche und Digis im echten Ablauf, der volle Selbsttest: Rechnerlast, keine sichtbaren Fenster. Ob das Digi-Protokoll gegen Änderungen an der Datei gesichert ist; Formationen mit Gruppenwertung; kombinierte Turniere; TAF (zurückgestellt). Regelwerksfassung auf anderen Ausdrucken als dem Turnierbericht: `--druck-beispiele` läuft ohne geladenes Regelwerk, die Angabe ist dort leer (bekannt, `pruefung-unabhaengig-2026-12-30.md:248`). Disqualifikation im Schritt Qualifikation (R2-UX-3): Dialog und Eintrag gelesen, nicht ausgeführt. Ebenso ein Paar, das vor der Stichrunde disqualifiziert wird und dort noch im Feld steht. Regeltexte von TSO und WDSF im Original: Im Prüfstand habe ich nur die Abgleiche und Regeldateien benutzt.
- **checkin-helfer:** Keine Bedienung von Hand (offscreen, eigene Prüfprogramme), --selbsttest und Testprogramme nicht ausgeführt, Check-in am Arbeitsplatz über das Netz, Startgeldfenster, Druckvorschau.
- **datenschutz-sicherheit:** Selbsttest nicht zu Ende: nach gut acht Minuten bei Last über 120 selbst beendet. Was nach einem ganzen Turnier auf dem Rechner liegt, ist deshalb nur über Code und Einzelproben geprüft. Oberfläche, Windows-Dateirechte, echtes Hallen-WLAN, echte Tablets und die Digi-Apps: hier nicht verfügbar. Ausdrucke für den Aushang: nicht erzeugt. Mehrplatz-Verbindung: nur Änderungen gelesen und `tst_netzlogik` gestartet, `tst_netzverbindung` nicht. Antwortzeiten nicht mit laufenden Turnieren und vielen gleichzeitigen Anfragen gemessen.
- **dauerbetrieb:** Echter Ruhezustand, Sperrbildschirm, Netz über Nacht; Zettel bestätigen und Rundenende unter Last; echter Druck (endet am Optionsdialog); Digi-App-Server, An- und Abmeldungen von Digis, Videoausgabe; Mehrplatzbetrieb; Flugschreiber und Wächter; Plattenwachstum über die Zeit (Sicherungen, Protokolle, Feed); Browserseite über Stunden; Jahreswechsel und Zertifikatsablauf; zweites Sicherungsziel und Upload bei voller Platte; Windows und Linux.
- **dtv-regelwerk:** F II, M, N, O und P sowie die Anhänge 1, 2, 3, 6 und 7: nicht gelesen. Anhang 5: nur der Anfang. Beschlüsse der Sportkommission und des Länderrats: nicht auf neuere Einträge als die in `sk-beschluesse.md` abgeglichen. Oberfläche: nicht bedient. Alle Befunde stammen aus Aufrufen der Bibliotheken, nicht aus Klicks im Programm.
- **dtv-zertifizierer:** Oberfläche und Selbsttest: Um 21:44 Uhr verschwand die Programmdatei aus `pruefstand/build/mac/src/app/tanzturnier.app/Contents/MacOS`, der Ordner ist leer. Ursache unbekannt; ich habe dort nichts gelöscht. Die Beispielausdrucke entstanden vorher. Anforderungen, die nur ein Selbsttest belegt, sind deshalb nicht nachgeprüft. Digitale Wertung auf echten Geräten, echte ESV, Druck auf Papier. Formation und JMC habe ich nicht nachgerechnet.
- **esv-schnittstelle:** Echte ESV und ihre Annahmeprüfung: nicht erlaubt. Zweite Fassung 1.6.2 und Prüfsumme: im Programm entfallen. Stichrunde, Aufstieg, Doppelstart, absolute Wertung und Formationsplätze selbst nachrechnen: Die eigenen Testturniere enthalten sie nicht, dafür liefen nur die vorhandenen Tests. Dialoge durch Bedienen; Texte und Abläufe dort nur gelesen. Inhalt von Endrunden- und Skatingtabellen, Druckbild langer Namen (Name mit 306 Zeichen und fremde Schriften kamen nur in der Datei unverändert an).
- **fensterlayout:** Echte Fenster unter Windows, Linux und macOS samt Fensterverwalter: keine sichtbaren Fenster erlaubt. Dunkles Schema. Digis, Netzdialoge, Video, AJS, Formation, ESV- und WDSF-Dialoge in wechselnden Zuständen: nicht mehr durchlaufen. Ergebnisdaten, Zugangsdaten, Displays und Videosteuerung nur über den vorhandenen Layouttest.
- **grossveranstaltung:** Echte Drucker, WLAN, Tablets, Windows-Rechner: nicht vorhanden. Bedienung mit Maus und Tastatur: nur über den Prüfstand und den Code. Reine Netzstörungen: siehe `netzwerk-pechvogel.md`. Hochladen zu ESV und WDSF aus der großen Veranstaltung: nicht gespielt. Die Zeiten entstanden auf einem stark ausgelasteten Rechner, sie sind eher zu hoch. Gelesen wurden nur Teile von arc42 und der Abnahmeliste.
- **kassenwart:** Fenster und Quittung/Abrechnung als Druckbild, zwei echte Rechner (Verbindungsabbruch, Hauptrechnertausch), Sicherung zurückspielen ausgeführt, --selbsttest und die Testprogramme: Rechnerlast und Sitzungskosten. Formationen und Einzelstarter nur gelesen (gleiche Rechnung je Starter). Bekannte offene KW3-3, R2-KW-11, R2-KW-12 nicht erneut geprüft.
- **moderation-turnierleitung:** Ein einziges Turnier durchgehend vom Aufruf bis zur Siegerehrung: Der Testserver zeigt feste Stände. Geprüft wurden die Momente an verschiedenen Turnieren. Endrunde und Siegerehrung einer Formation (nur Vorstellung vor der ersten Runde), „Start melden“ im Zeitplan, echtes Tablet, echter Drucker, echtes WLAN. TAF laut Auftrag ausgenommen.
- **moderator-publikum:** Tablet-Oberfläche im Browser (Anmeldung; Bereich von moderation-turnierleitung), Stichrunde auf der gedruckten Vorstellungsliste, `--demo` und `--selbsttest`, Wirkung aus 15 m im Saal.
- **netzwerk-pechvogel:** Echtes Netz (WLAN, Kabel, Firewall, mehrere Geräte) und UDP-Ankündigung: Vorgabe des Auftrags. Alle Rechner waren Objekte in einem Prozess, Abstürze wurden durch Zerstören des Objekts nachgestellt, kein SIGKILL und kein Stromausfall. Ampel in den ersten Sekunden mit den echten Zeiten: unter der Last nicht verlässlich messbar. Die Zeiten in den eigenen Prüfungen waren verkürzt. Oberfläche der Prüfliste: nur gelesen, nicht bedient. Die Meldungen sind über die Signale belegt. Die zufälligen Abläufe enthalten keine Teams, Stammdaten, Nachmeldungen und keinen Wechsel auf ältere Fassungen.
- **protokollfuehrer:** Bedienung von Hand an der sichtbaren Oberfläche (nur Tastenereignisse an den fertigen Objekten, offscreen). Nachdruck während der Erfassung und mehr als 15 Paare je Zettel nicht selbst nachgestellt (dafür gibt es Selbsttests; ich habe sie nicht neu laufen lassen). AJS-Eingabe, Formation, Mehrplatzbetrieb, echtes Papier und echter Drucker.
- **skating-experte:** Oberfläche, Ausdrucke und Selbsttest: nur der Kern wurde ausgeführt, der Rechner war stark ausgelastet. Absolute Wertung, Formation mit Wertungsrichtergruppen, Ligatabelle, errechnete Kombination und Vielzahlrunden des Diamond Cup: gelesen oder gar nicht, keine Gegenrechnung. Wortlaut der TSO lag nicht vor; Grundlage sind Regeldateien und die Auszüge in `docs/`. Lifts in der Zufallsrechnung: nicht enthalten.
- **testqualitaet:** Ganze Testreihe und voller Selbsttest je Fehler (Rechnerlast); Windows und Linux, Digi-Apps, Druckbild, Video, Webseiten. Der Schutz vor doppeltem Senden (`src/http/einmalsenden.h`): Der Fehler zeigt sich laut P2-Liste nur unter Linux mit Qt 6.8. Wacklige Tests wurden nicht eigens vielfach wiederholt. Die vorhandenen Tests zu den Korrekturen wurden nicht einzeln gegen den alten Stand laufen gelassen.
- **turnierleiter:** Bedienung mit Maus und Tastatur, Klick- und Fensterzahl bis zur nächsten Runde, Übersicht bei zwei offenen Turnierfenstern (nur offscreen; Fenstertitel nur im Code gelesen). Wertungsrichter-Ausfall, Wertungsrichter-Check-in, Abschluss und Wiederöffnen: im Code gelesen und durch den vollen Selbsttest abgedeckt (Exit 0, 2133 Zeilen "ok", keine Fehlerzeile), nicht von Hand durchgespielt. Ausgeführt: tst_personalplan 17, tst_rundenablauf 104, tst_sonderfaelle 38, tst_auswertung 140, tst_checkin 23, alle ohne Fehler; eine Kernprobe zu R4-TL-3. Keine Ausdrucke angesehen und keine eigene Probe zu Rückzug/Storno/Nachtrag (dafür die Tests oben); Neuanlegen der ersten Runde aus dem Check-in nicht nachverfolgt.
- **tv-grafik:** Bewegung in Echtzeit, Ruckeln und Rechenlast: Rechner ausgelastet, nur Bögen mit 12 Bildern angesehen. SDI, NDI, OMT, Browserquelle, Hintergrundvideo, zweiter Bildschirm: keine Geräte oder nicht Teil dieser Runde. Kontraste und Sicherheitsabstände nicht neu nachgerechnet; lange Namen in drei WDSF-Sätzen nicht einzeln angesehen. Behave-Szenarien nicht gestartet. Vorlageneditor und Bedienseite nicht geprüft.
- **ux-turnierpraktiker:** Keine Bedienung von Hand; Zahl der Klicks und Fensterwechsel nicht gemessen. Videoausgabe, Liga, AJS-Dialog, Zeitplan im Einzelnen, Personalplanung und Lizenzdialoge höchstens an einem Bild oder an Textänderungen. Digi- und Tabletseiten nur im Änderungsvergleich, nicht im Browser. Druckvorschau und Ausdrucke nicht angesehen. Windows nicht geprüft.
- **vereins-admin:** Ports nur aus dem Code gelistet (HTTP, WebSocket auf Port+1, Digi, Rundruf, Netzverbindung, Update-Spiegel), Firewall-Abfrage und Texte dazu nicht erneut geprüft. Windows selbst (Installer, Firewall-Abfrage, Standby, Drucker, Umlaut im Kontonamen): kein Windows; `build/windows-protokoll/` liegt nicht im Prüfstand. Paketinhalt nur am Skript; Q13, Q15 und Q17 nicht gemessen (Bezugsrechner fehlt, Last über 100). Keine neuen Versuche mit beschädigten Einstellungen oder gesperrten Ordnern (frühere Runden), keine Bedienung der Oberfläche.
- **versionswechsel:** Ob sich Ergebnisse abgeschlossener Turniere gegenüber 3df265a geändert haben: Die Referenzen in `tests/daten/vergleichslauf` wurden seither angepasst (u. a. 21f3994e, cee12925, e0b3b237; z. B. `lage=27/0` jetzt `26/0`), die Eingabedateien nicht. Ich habe das nicht Zeile für Zeile gegen `docs/updates.md` abgeglichen. Mein Rundlauf zeigt nur, dass zweimaliges Speichern stabil ist. Netzverbindung alt gegen neu mit zwei laufenden Programmen (Code gelesen, Netztests nicht ausgeführt). Update während einer Runde: `laufend/`, Prüfliste, Kopplungen, PINs; ungesendete Teamänderungen über einen Neustart. Digi-App alt/neu (QR-Film nur serverseitig überflogen; Webseiten werden mit `no-store` ausgeliefert). Sicherung zurückspielen am zweiten Rechner, Installation des Updates, Windows. Vom alten Stand nur kern/daten gebaut, nicht das ganze Programm; ohne installierte Regelwerke.
- **video-laie:** Echte Ausgabe an OBS, SDI oder NDI; Öffnen der gespeicherten Datei auf einem anderen Rechner; native Datei- und Farbfenster des Mac (offscreen erscheinen die von Qt); dauerhaftes Speichern am Hauptrechner. Der Hinweis „Auf diesem Rechner werden Videovorlagen nicht gespeichert“ stand in der Probe durchgehend da; ob er nur zur Probe gehört, ist nicht geklärt.
- **wdsf-chairperson:** Oberfläche (Anlegen von Hand, Dialoge) und der Selbsttest: nicht bedient. Digi-Seiten nur gelesen: jeder deutsche Text hat einen englischen. Übertragung zur WDSF: eigener Prüfer (wdsf-schnittstelle). Rundenfolgen, Freilose: wdsf-regelwerk. AJS 24 nicht unabhängig nachgerechnet (nur die vorhandenen Tests und Durchläufe). Solo, Formation, ShowDance und PD; gedruckte Seiten nicht als Bild angesehen, nur ihr Inhalt.
- **wdsf-regelwerk:** Echte Antworten der WDSF-Schnittstelle (nicht erlaubt), Oberfläche und Ausdrucke. Adjudicators Handbook: auf der Regelseite nicht als Dokument gefunden. Breaking-Handbuch, Hip-Hop Freestyle und Stage geladen, aber nicht inhaltlich abgeglichen; Teile K, M, N nur als Gliederung, Disco nur teilweise. Rechnung von AJS 24 (Sache des Skating-Prüfers).
- **wdsf-schnittstelle:** Die echte API und damit die Annahmen 1 bis 10 in `docs/schnittstelle-wdsf.md`: nur gegen die Attrappe erlaubt. Ausdrucke: verglichen ist das Gesamtergebnis, aus dem sie entstehen, nicht das PDF. Dialoge per Klick, Netzbetrieb, Zeitüberschreitung und 429 in eigenen Läufen, Namen in anderen Schriften, Laden zusammen mit der ESV: aus Aufwandsgründen ausgelassen.
- **wertungsrichter-tablet:** Apps nur am Quelltext (kein Emulator/Simulator); Bedienmaße und Kontrast nicht neu gemessen (bekannte Befunde R2-WT-2 bis -4, WT-7). QR-Anmeldung und Kamera, App im Hintergrund/Anruf, mehrere Hauptrechner, Training, ältere App an neuerem Rechner. Kein vollständiger Dreiervergleich je Wertungsart; gemeinsame Regelfälle nur im Web ausgeführt.

## 7. Einzelheiten je Prüfer

Die Befundtexte stammen unverändert von den Prüfern. Die Stufe ist die nach der Gegenprüfung. Genannte Prüfprogramme lagen in einem Arbeitsordner und sind nicht im Projekt.

### ausgaben-abgleich

#### R4-AA-1, P3: Rückzug in der Endrunde steht auf der Webseite und im Feed, nicht auf der gedruckten Ergebnisliste (Skating)
- Schritte: DTV-Einzelturnier, Vorrunde und Endrunde, Paar 5 in der Endrunde ab dem 2. Tanz „Verletzung“, Paar 2 disqualifiziert, Turnier abgeschlossen.
- Erwartet: Alle Ergebnisausgaben tragen denselben Vermerk oder erklären die Platzziffern.
- Tatsächlich: Webseite „(Aufgabe ab Tango …)“, Feed `irm: "DNF"`, Turnierbericht „Verletzung“. Die Ergebnisliste zeigt bei Nr. 5 die Tanzplätze „4 | 5,5 | 5,5“ ohne Hinweis; erklärt wird darunter nur „D = disqualifiziert“. Die Ergebnisliste AJS nennt einen Rückzug dagegen (vgl. WC3-3).
- Fundstelle: `src/druck/listen.cpp:2561` ff. (`ergebnisliste`, Endrundenabschnitt).
- Belegt (ausgeführt, Fall `dq-fertig`: `t1/druck/ergebnisliste.txt` gegen `html/turnier-1-wertungen.html` und `feed/t1.ranking.json`).
- Herkunft: neu (übersehen). `docs/drucklisten.md` nennt keine Absicht dafür.
- Vorschlag: Unter der Ergebnisliste je Rückzug eine Zeile mit dem neutralen Vermerk wie auf der Webseite.

### beisitzer-chairperson

#### R4-BC-1, P2: Wer das Turnier leitet, kann darin werten, ohne Warnung beim Start und ohne Spur im Bericht
- **Schritte:** (a) WDSF-Turnier mit neun Wertungsrichtern, die Chairperson ist zugleich Wertungsrichter A (gleicher Name, gleiche DTV- und WDSF-ID). (b) DTV-Turnier, der Beisitzer ist zugleich Wertungsrichter A. (c) Beisitzer als Ersatz für Wertungsrichter A, einzeln und mit „Für den ganzen Tag ersetzen …“.
- **Erwartet:** Warnung vor dem Start, beim Einsetzen und Vermerk im Turnierbericht. WDSF Competition Rules C.2.5: Die Chairperson hat keine Stimme (`docs/wdsf-regeln-abgleich.md:28` und `:195`, dort „Chairperson nie als WR-Spalte“ als fehlend geführt).
- **Tatsächlich:** (a), (b) `starthindernisse`, `starthinweise` und `startwarnungen` liefern dasselbe wie ohne Doppelrolle. In (b) nach gewerteter Runde 0 Vermerke, kein offener Punkt beim Abschluss. „Veranstaltung prüfen …“ und die Personalplanung sagen „Wertung und Leitung zugleich geht nicht“; im geführten Ablauf habe ich keine weitere Prüfung gefunden (gelesen). Weil es diese Warnung gibt, P2 und nicht P1. (c) `verstoesseNachErsatz` leer, also keine Rückfrage und kein Vermerk; der Sammelersatz nennt nur die Lizenz, obwohl `Personalplan::pruefe` für dieselbe Person den Verstoß meldet. Beim Einzelersatz steht er als Eignungshinweis am Kandidaten (gelesen).
- **Fundstelle:** `src/kern/ablauf.cpp:2132` (`gerichtshinweise` kennt die Rollen nicht); `src/kern/personalplan.cpp:878` (Sammelersatz lässt alle Regelbefunde weg, in der Annahme, `verstoesseNachErsatz` nenne sie).
- **Belegt:** ausgeführt im Kern (`rollen`).
- **Herkunft:** Startprüfung und Bericht neu; Sammelersatz Lücke der Korrektur zu R2-GV-5.
- **Vorschlag:** Doppelrolle in `gerichtshinweise` mit Vermerk aufnehmen, dann erscheint sie an allen drei Stellen.
- **Frage an den Verband (DTV):** Im Projekt ist keine Fundstelle der TSO genannt, die Werten und Leiten im selben Turnier verbietet. Ist es untersagt?

#### R4-BC-2, P2: „Paar fehlt auf dem Bogen“ (WDSF) nimmt auch ausgeschiedene und disqualifizierte Paare wieder auf
- **Schritte:** Vorrunde mit 13 Paaren, Nr. 106 disqualifiziert, Nr. 110 ausgeschieden, Halbfinale mit 6 Paaren angelegt. Ein Wertungsrichter meldet am Gerät Nr. 106 oder 110 (Zahlendreher), der Turnierrechner bestätigt „Aufnehmen“.
- **Erwartet:** Ablehnung, mindestens der Hinweis „disqualifiziert“ oder „in der Vorrunde ausgeschieden“. Der Weg ist für Fehler des Veranstalters gedacht (WDSF-Anforderung 7.21, `docs/anforderungen-wdsf.md:130`), nicht für ausgeschiedene Paare. Frage an die WDSF: Darf ein ausgeschiedenes Paar so überhaupt zurückkommen?
- **Tatsächlich:** `paarFehltHindernis` ist für beide leer, beide kommen ins Feld (`100 … 105 106` bzw. `… 110`). Die Rückfrage sagt nur „Nr. … tanzt, steht aber nicht auf dem Bogen“. Nr. 110 kam im Versuch bis in die Endrunde. Danach steht der Hinweis „Starterfeld passt nach einer Korrektur nicht mehr“, der die Ursache nicht nennt, auch als offener Punkt beim Abschluss; deshalb P2. Nr. 106 schied beim nächsten Schnitt wieder aus.
- **Fundstelle:** `src/kern/ablauf.cpp:2922`; Rückfrage `src/app/hauptfenster.cpp:725`; gleiche Prüfung am Gerät `src/server/digidienst.cpp:712`.
- **Belegt:** Aufnahme und Folgen im Kern ausgeführt (`fehlt`); Weg über Gerät und Rückfrage gelesen.
- **Herkunft:** neu.
- **Dazu gelesen, nicht ausgeführt:** Derselbe Weg öffnet alle schon abgegebenen Bögen der Runde wieder (`hauptfenster.cpp`, `nimmFehlendesPaarAuf`) und verlangt dafür kein Kennwort der Chairperson, anders als jeder andere Weg bei der WDSF (vgl. R2-BC-2). Jede Öffnung steht mit Grund im Bericht. Ob die Auswertung das allein darf, ist schon Frage 10 in `docs/anforderungen-wdsf.md:325`.
- **Vorschlag:** In `paarFehltHindernis` Disqualifizierte ablehnen und bei Ausgeschiedenen ab der zweiten Runde in der Rückfrage die Runde des Ausscheidens nennen.

#### R4-BC-3, P2: Wertungsrichter tanzt am selben Tag: bei gleicher DTV-Nummer, aber anderer Schreibweise des Namens keine Warnung
- **Schritte:** Wertungsrichter „Hans-Peter Muster“ und Starter „Hans Peter Muster“, beide mit DTV-ID DE100000050 (erfunden), am selben Tag.
- **Erwartet:** „tanzt am selben Tag aktiv (TSO D 11.10)“ vor dem Start und als Vermerk im Bericht.
- **Tatsächlich:** Startprüfung und Startwarnung schweigen; mit gleicher Schreibweise melden sie den Fehler. „Veranstaltung prüfen …“ erkennt den Fall, weil die Personalplanung auch die Nummer vergleicht. Weil der Vermerk aus derselben Prüfung stammt, fehlt er ebenfalls (gelesen).
- **Fundstelle:** `src/kern/auswertung.cpp:992`, `wertungsgerichtslage` (sucht Aktive nur über den Namen).
- **Belegt:** ausgeführt (`rollen`, letzte zwei Fälle).
- **Herkunft:** Lücke der Korrektur zu R3-GV-1: Verschiedene Nummern entlasten jetzt, gleiche Nummern belasten aber nicht. Verwandt, aber umgekehrt: „P3 Einsatzplan: personalplan.cpp vergleicht … nur nach Namen“ (`docs/offene-punkte.md:135`). Dort geht es um einen Fehlalarm, hier um einen Verstoß, der vor dem Start und im Bericht fehlt; deshalb P2.
- **Vorschlag:** Gleiche DTV- oder WDSF-Nummer als dieselbe Person werten, unabhängig vom Namen.

#### R4-BC-4, P3: Fällt ein Wertungsrichter in der Stichrunde aus, führt kein sichtbarer Weg zum Ausfalldialog
- **Schritte:** Stichrunde um Platz 1, erster Tanz gewertet, Wertungsrichter B fällt aus.
- **Erwartet:** „Wertungsrichter: Ausfall / Tausch …“ im Schritt Endrundenergebnis oder ein Hinweis auf den Weg.
- **Tatsächlich:** Der Menüpunkt ist nur beim Festlegen der Runde und in der Wertung sichtbar. Man muss mit „‹ Zurück“ in die Wertung der Endrunde. Dort klappt es: Stichrunde mit vier Wertungsrichtern, Endrunde unverändert. Genannt wird der Weg nur bei Formationen mit ungerader Zahl; im Stichrundendialog und in `docs/hilfe-turniertag.md` habe ich ihn nicht gefunden.
- **Fundstelle:** `src/app/ablaufseite.cpp:3030`.
- **Vermutet:** Die fehlende Sichtbarkeit ist nur gelesen. Ausgeführt ist der Rückweg im Kern (`weg`).
- **Herkunft:** Lücke der Korrektur zu BC3-4.
- **Vorschlag:** Den Menüpunkt bei laufender Stichrunde auch im Endrundenergebnis zeigen.

### checkin-helfer

#### R4-CH-1, P2: Mit "Nur offene" heißt ein schon eingechecktes Paar "Nichts gefunden" und "nicht gemeldet"
- Schritte: Check-in, "Nur offene" anhaken, ein vollständig eingechecktes Paar nach Nachname oder Startnummer suchen (auch um einen versehentlichen Check-in zurückzunehmen).
- Erwartet: Hinweis, dass das Paar schon eingecheckt ist und nur durch den Filter fehlt.
- Tatsächlich: 0 Zeilen und der Text "Nichts gefunden. Schreibweise prüfen oder „Alle Tage“ wählen. Wer nicht gemeldet ist ... geht zur Turnierleitung: Neue Paare ..." ohne Wort zum Filter.
- Fundstelle: src/app/checkin.cpp:1944-1951 (Filter), :2053 und :1701 (Meldung)
- belegt: eigenes Prüfprogramm mit dem echten CheckinFenster auf den Demodaten, Suche "Berger" und "11" (checkin-helfer/probe.cpp).
- Herkunft: Folge der Korrektur R2-UX-8 ("Nur offene").
- Vorschlag: Wenn nur der Filter die Treffer entfernt, "Schon eingecheckt, durch „Nur offene“ ausgeblendet" melden (oder die Treffer bei Sucheingabe trotzdem zeigen).

#### R4-CH-2, P2: Nachmeldung nicht zurücknehmbar, weil das Startgeld des regulären Starts ihr zugerechnet wird
- Schritte: Paar regulär in Turnier 2 der Liste gemeldet, 15 € bezahlt; am Check-in versehentlich in Turnier 1 nachgemeldet (direkt einchecken); "Nachmeldung zurücknehmen".
- Erwartet: Rücknahme möglich, die Zahlung gehört zum regulären Start.
- Tatsächlich: "Für diese Nachmeldung ist schon bezahlt. Bitte zuerst an der Kasse die Zahlung zurücknehmen (Erstattung)." Die 15 € zählen jetzt zur Nachmeldung (bezahlt 15, offen 0), der reguläre Start steht mit 15 € offen. Ein unerfahrener Helfer erstattet Geld oder lässt die falsche Meldung stehen.
- Fundstelle: src/kern/checkin.cpp:521-523; Verteilung nach Turnierreihenfolge in src/kern/startgeld.cpp (rechneStarter, stable_sort nach turnier).
- belegt: eigenes Prüfprogramm, Demodaten, Startgeld 15 €, Turnier 0 ohne Runden (Ausgabe: "Meldung T0 status=1 soll=1500 bezahlt=1500; Meldung T1 status=0 soll=1500 bezahlt=0").
- Herkunft: Folge der Korrektur R2-CH-4.
- Vorschlag: Für die Rücknahme prüfen, ob das Bezahlte nach Abzug der Nachmeldung das übrige Soll übersteigt (oder Nachmeldungen in der Verteilung zuletzt bedienen).

#### R4-CH-3, P3: Grünes "Gespeichert: <Paar>", obwohl niemand eingecheckt wurde
- Schritte: Mehrtägige Veranstaltung, Bereich "Alle Tage", Turniere nicht von heute; Paar öffnen, "Nur speichern" (bzw. Vorgabeknopf).
- Erwartet: Bestätigung, die sagt, dass nichts geändert wurde bzw. das Paar offen bleibt.
- Tatsächlich: Im Dialog steht unten "Nicht heute, bleibt offen: ..."; danach meldet das Fenster grün "Gespeichert: Lukas Berger / Mia Vogt", beide Meldungen bleiben offen.
- Fundstelle: src/app/checkin.cpp:1870-1874 (bestaetige), Vorschlagslogik src/kern/checkin.cpp:174-183
- belegt: checkin-helfer/probe2.cpp (echtes CheckinFenster mit Dialog, Uhr 18.12.), Ausgabe "anwesenheit=0" nach dem Speichern.
- Herkunft: Folge der Korrektur CH3-1 (kein Vorschlag mehr für andere Tage).
- Vorschlag: Bleibt alles offen, "Nichts eingecheckt: <Paar> ist weiter offen" melden.

### datenschutz-sicherheit

#### R4-DS-1, P3: Exportierte Veranstaltung und erledigte Eingaben sind für andere Benutzerkonten lesbar

- Schritte: Eigenes Prüfprogramm mit `umask 022`: Veranstaltung gespeichert, umbenannt, importiert, über `ordner::exportiere` exportiert; eine gesicherte Eingabe (0600) über `legeGesicherteEingabeAb` als übernommen abgelegt.
- Erwartet: Rechte nur für das eigene Konto, wie nach R2-DS-4 bei Veranstaltung und Sicherungen.
- Tatsächlich: Gespeichert, umbenannt und importiert 0600. Der Export hat 0644. Die abgelegte Eingabe hat ebenfalls 0644, obwohl die Ausgangsdatei mit dem Vermerk „enthält Starterdaten“ bewusst 0600 bekam.
- Wer, Aufwand, Schaden: ein anderes Konto auf demselben Rechner, und nur wenn es den Ordner selbst öffnen darf. Lesbar sind Starterdaten, beim Export die ganze Veranstaltung.
- Fundstelle: `src/app/ordner.cpp:401`, `src/app/pruefliste.cpp:778` (Gegenstück mit Rechten: `src/app/netzbetrieb.cpp:3609`). Gleiches Muster, nur gelesen: unverschlüsselt gespeicherter Problembericht `src/app/problemdialog.cpp:189`.
- Belegt für Export und abgelegte Eingabe (ausgeführt), vermutet für den Problembericht. Widerlegungsversuch: Beim Umbenennen übernimmt `QSaveFile` die Rechte der alten Datei, dort besteht die Lücke nicht.
- Herkunft: Lücke der Korrektur von R2-DS-4 (82cbb1f4).
- Vorschlag: Auch dort `nurFuerBesitzer` nach dem Öffnen aufrufen.

### dauerbetrieb

#### R4-DB-1, P2: Mit verbundenen Check-in-Terminals darf der Turnierrechner weiter einschlafen (D3-1 besteht dafür noch)
- Schritte: Check-in nur über Web-Terminals (`/checkin`), am Turnierrechner niemand, keine Digi-Runde frei, kein Monitor oder Tablet.
- Erwartet: Wie in D3-1 beschrieben („Check-in nur am Terminal“) bleibt der Rechner wach.
- Tatsächlich: `mussWachBleiben` zählt Arbeitsplätze, Freigaben, Browser-Digis, WebSocket-Gegenstellen und verbundene Digis. Das Terminal fragt nur per HTTP alle 8 s und öffnet keinen WebSocket.
- Fundstelle: `src/app/wachhalten.cpp:64`, `src/server/web/checkin.js:343`, `src/server/webserver.cpp:763`.
- Belegt: ausgeführt. Terminal gekoppelt, `/api/terminal/start` abgefragt: `HTTP 200, gegenstellen 0, browserDigis 0, mussWachBleiben=0`. Der Ruhezustand selbst nicht nachgestellt.
- Herkunft: Lücke der Korrektur D3-1 (bc60df7a). `p2-liste.md` nennt nur „Digis oder Arbeitsplätze“; eine bewusste Ausnahme für Terminals habe ich nicht gefunden (p2-liste, offene-punkte, hilfe-turniertag, arc42).
- Vorschlag: Terminal-Abfragen wie Browser-Digis mit Frist merken und mitzählen.

#### R4-DB-2, P3: Fehlermeldung zum Digi-Protokoll bleibt stehen und nennt keine Ursache
- Schritte: Platte voll, Protokollzeilen scheitern, Platz freigeben, weiterwerten.
- Erwartet: Meldung nennt die volle Platte (wie R2-DB-6) und verschwindet, sobald nachgeschrieben ist.
- Tatsächlich: „Protokoll nicht schreibbar: Unknown error“; auch nachdem alle Zeilen in der Datei stehen und die Kette in Ordnung ist, liefert `fehler()` den Text weiter (geleert wird er erst beim Wechsel der Datei). Die Digi-Seite zeigt ihn an (gelesen).
- Fundstelle: `src/server/digiprotokoll.cpp:118`, `:124`, `:129`; `src/server/digiablage.cpp:157`; `src/app/digiseite.cpp:1215`.
- Belegt: ausgeführt auf 16-MB-Abbild, zweimal gleich.
- Herkunft: Lücke der Korrekturen R2-DB-5 (bc60df7a) und R2-DB-6 (82cbb1f4); das Stehenbleiben gab es schon vorher.
- Vorschlag: Bei Erfolg `m_fehler.clear()`, beim Fehler `mitPlattenursache` anhängen.

#### R4-DB-3, P3: Nach voller Platte gehen die gepufferten Protokollzeilen beim Beenden verloren
- Schritte: Platte voll, 40 Protokollzeilen fallen an, Platz freigeben, Programm beenden, ohne dass eine weitere Zeile entsteht.
- Erwartet: Die gepufferten Zeilen werden beim Beenden nachgeschrieben.
- Tatsächlich: Nachgeschrieben wird nur mit der nächsten Zeile. Vor dem Beenden Nr. 41, neu geladen Nr. 12; die Prüfung gegen den Anker 41 meldet „das Ende fehlt“.
- Fundstelle: `src/server/digiprotokoll.cpp:109` bis `:130` (`m_offen` nur in `schreibe`, kein Nachschreiben beim Beenden).
- Belegt: ausgeführt mit `DigiProtokoll` auf 16-MB-Abbild. Ob `.digi` im echten Programm den Anker 41 speichert und damit beim Neustart warnt, ist nicht ausgeführt.
- Herkunft: Lücke der Korrektur R2-DB-5.
- Vorschlag: Beim Beenden und im Ablage-Takt `m_offen` erneut schreiben.

#### R4-DB-4, P3: Nach Mitternacht verschwindet ein laufendes Turnier aus der Tablet-Übersicht
- Schritte: Turnier vom 02.07. läuft noch, am 03.07. steht ein weiteres an; Tablet der Turnierleitung nach 00:00.
- Erwartet: Wie beim Saalmonitor (R2-DB-4) bleibt das laufende Turnier sichtbar.
- Tatsächlich: `leitungUebersicht` zeigt am 03.07. nur das Turnier des 03.07.
- Fundstelle: `src/server/leitungsdaten.cpp:763` (`leitungsTag`), `:779`.
- Belegt: ausgeführt: `am 2027-07-02 … Turniere 1`, `am 2027-07-03 … Turniere 2`.
- Herkunft: Lücke der Korrektur R2-DB-4 (6bdb6458, nur Monitor).
- Vorschlag: Laufende Turniere des Vortags zusätzlich in die Übersicht nehmen.

### dtv-regelwerk

#### R4-DTV-1, P2: „Optimieren“ verschachtelt JMC-Formationsturniere, die Regelprüfung meldet nichts

- **Regel:** I 16.2 (S. 121): Formationsturniere dürfen nicht geschachtelt werden. Ausnahmen entscheidet der Gebietsbeauftragte, bei Bundesliga-Turnieren der DTV-Beauftragte JMC.
- **Schritte:** Zwei Ligaturniere FormationJMC mit je 9 Formationen (Jugend Landesliga und Hauptgruppe Regionalliga) nacheinander auf einer Fläche einplanen, dann „Optimieren …“. Wiederholt mit 1. Bundesliga als zweitem Turnier.
- **Erwartet:** Die Runden eines Formationsturniers bleiben beieinander, oder das Programm weist auf I 16.2 und die nötige Genehmigung hin. Auch die Regelprüfung meldet einen verschachtelten Plan.
- **Tatsächlich:** Der Vorschlag lautet T1 Vorrunde, T2 Vorrunde, T1 Platzierungsrunde, T2 Platzierungsrunde, T1 Endrunde, T2 Endrunde. Danach: „0 Verstöße, 0 Hinweise“.
- **Fundstelle:** `src/kern/planoptimierung.h:4` (Zweck: Pausen mit Runden anderer Turniere füllen), `src/kern/planregeln.cpp` (keine Regel dazu). `docs/wettbewerbsarten/jmc.md:170` nennt die Regel, weder `offen` noch `nichtUmgesetzt` führt sie als Lücke.
- **Belegt:** ausgeführt, `dtv-regelwerk/pruef/schacht.cpp`.
- **Herkunft:** neu.
- **Vorschlag:** Beim Optimieren JMC-Formationsturniere als zusammenhängenden Block behandeln und in der Regelprüfung einen Hinweis mit I 16.2 ergänzen.

#### R4-DTV-2, P2: Startnummern stehen vor dem Start weiter in den Verweisen der Paarliste (Lücke von R2-DTV-1)

- **Regel:** C 9.2 (S. 18): Bei DM, Deutschland-Cup und Ranglistenturnier dürfen Startlisten vorab nur alphabetisch und ohne Startnummern veröffentlicht werden.
- **Schritte:** Ranglistenturnier mit drei Paaren (Nr. 41 bis 43), noch keine Runde, Webseiten mit den Vorgaben exportieren, `paare.html` öffnen.
- **Erwartet:** Keine Startnummer in der Datei.
- **Tatsächlich:** Die sichtbare Nummer fehlt, der Verweis nennt sie: `<a href="turnier-1-startliste.html#t1-sl-42">`. Beim Zeigen auf den Verweis steht sie in der Statuszeile, nach dem Klick in der Adresszeile. Das Sprungziel gibt es in der verdeckten Startliste nicht, der Verweis springt also auch nicht zum Paar.
- **Fundstelle:** `src/html/htmlexport.cpp:1207` (`paarVerweis`), aufgerufen in `:1515`.
- **Belegt:** ausgeführt, `dtv-regelwerk/pruef/c92.cpp`.
- **Herkunft:** Lücke der Korrektur R2-DTV-1 (448174a2, e20b1710).
- **Vorschlag:** `paarVerweis` liefert bei verdeckten Nummern den Verweis ohne Sprungmarke; der Test sucht die Nummern in allen erzeugten Dateien.

#### R4-DTV-3, P3: Verdeckte Startliste ist bei Umlauten und kleinen Namenszusätzen nicht alphabetisch

- **Regel:** C 9.2 (S. 18), „nur in alphabetischer Reihenfolge“.
- **Schritte:** Ranglistenturnier mit den Herren Zander, Ähre, Muster, von Adel, Öder exportieren.
- **Erwartet:** Ähre vor Muster, Öder vor Zander.
- **Tatsächlich:** Muster, Zander, von Adel, Ähre, Öder. `paare.html` sortiert dieselben Namen richtig.
- **Fundstelle:** `src/html/htmlexport.cpp:1870` ff. Derselbe Bytevergleich steht in `src/feed/feed.cpp:211` und `src/server/monitorfolge.cpp:445`; der Saalmonitor vergleicht dabei den ganzen Anzeigenamen.
- **Belegt:** Webseite ausgeführt (`liga.cpp`), Feed und Saalmonitor nur gelesen.
- **Herkunft:** Folge der Korrektur R2-DTV-1.
- **Vorschlag:** Den Sortierschlüssel der Paarliste (`schluesselAus`) für alle drei Ausgaben nehmen.

#### R4-DTV-4, P3: Pflichtpause von zehn Minuten gilt nicht, wenn Gold oder Diamond Cup als Einladungsturnier kommt

- **Regel:** F I 6.5.1.4 (S. 56): mindestens zehn Minuten zwischen den Runden bei allen vom DTV vergebenen Turnieren, auch bei DTV-Serienturnieren.
- **Schritte:** Cup mit 24 Paaren ohne Pausen einplanen, einmal als SQ, einmal als EL. Nach `docs/wettbewerbsarten/diamond-cup.md` liefert die ESV die Cups als EL.
- **Erwartet:** In beiden Fällen Verstoß.
- **Tatsächlich:** SQ: 3 Verstöße beim Diamond Cup, 2 beim Gold Cup („0 von 10 Minuten Pflichtpause“). EL: 0 Verstöße, nur Hinweise („empfohlen“).
- **Fundstelle:** `regelwerk/dtv-tso-2027.json:131` (`pflichtFormen`), daneben `:351` (Ablauf schon für EL).
- **Belegt:** ausgeführt, `dtv-regelwerk/pruef/pause.cpp`.
- **Herkunft:** beim Diamond Cup Lücke der Revision 18 (Ablauf auch für EL, Pause nicht); beim Gold Cup neu.
- **Vorschlag:** Die Pflichtpause auch an die Startgruppen Senioren Gold und Senioren Diamond in der Form EL knüpfen.

#### R4-DTV-5, P3: Höchstzahl 11 in der Landesliga Formation und Solo-Formation fehlt

- **Regel:** G I 5.1.1 (S. 91), G II 55.1.1 (S. 103): Landesliga höchstens 11 Formationen je Ligagruppe.
- **Schritte:** Ligaturnier Landesliga mit 12 und 16 Formationen, Hinweise vor dem Start ansehen.
- **Erwartet:** Ein Hinweis wie bei JMC („16 am Start, vorgesehen sind höchstens 15 (TSO I 5.3)“).
- **Tatsächlich:** Bei Formation und Solo-Formation kein Hinweis, bei JMC erscheint er.
- **Fundstelle:** `regelwerk/dtv-tso-2027.json`, Wettbewerbsarten „Formation“ und „Solo-Formation“ ohne `starterzahlen`; Lesestelle `src/kern/ablauf.cpp:2278`. `docs/wettbewerbsarten/formation.md:55` nennt die Zahl, als Lücke steht sie nirgends.
- **Belegt:** ausgeführt, `dtv-regelwerk/pruef/liga.cpp`.
- **Herkunft:** neu.
- **Vorschlag:** `starterzahlen` mit 11 für LT, Landesliga, in beiden Wettbewerbsarten eintragen.

### dtv-zertifizierer

#### R4-DTV-Z-01, P2: Aushang der Ausgeschiedenen nennt bei gemeinsam getanzten Turnieren eine andere Zahl geschlagener Paare als das Teilergebnis

- **Schritte:** Hgr C und Hgr II C gemeinsam getanzt (TSO 2027), 29 Paare. Nach der Vorrunde „Ausgeschiedene Paare“ erzeugt, nach dem Turnier die „Ergebnisliste“.
- **Erwartet:** Dieselbe Zahl in beiden Listen, für die jüngere Gruppe nur die Paare der eigenen Gruppe (F I 7.1.10.x.3, so rechnet auch das Teilergebnis).
- **Tatsächlich:** Nr. 128 steht im Aushang mit Platz 19, „Geschl.“ 10 und „Platz eigene Gruppe“ 19. Im Teilergebnis steht 19. Platz, „Geschl.“ 5. Der Aushang sagt nicht, dass seine Zahl für das gemeinsame Feld gilt. Über alle kombinierten Zufallsturniere weichen 1513 von 3836 Zeilen ab.
- **Fundstelle:** `src/druck/listen.cpp:1983` (Zahl aus `ergebnisstand`, `src/druck/listen.cpp:160`); das Teilergebnis nimmt sie aus `endstandDesTurniers`.
- **Belegt** (ausgeführt, `z.cpp` Fall 2). Welche Zahl der Aushang nach C 16.2.2 nennen muss, folgt aus dem Verweis dort auf die kombinierten Turniere (`docs/tso-2027-abgleich.md:191`); den Wortlaut der TSO hatte ich nicht.
- **Herkunft:** Lücke der Korrektur von R2-DTV-Z-02. Sie ergänzte Platz und Teilergebnis, nicht die Zahl im Aushang.
- **Vorschlag:** Im Aushang auch die geschlagenen Paare aus `endstandDesTurniers` nehmen oder die Spalte als „gemeinsam“ kennzeichnen.

#### R4-DTV-Z-02, P2: „In andere Turniere kopieren“ setzt Turnierleiter, Beisitzer und Chairperson ohne Lizenzwarnung

- **Schritte:** Turnierleiter mit ESV-Lizenz „TL“ in einem Standardturnier. Reiter „Turnierleitung“, „In andere Turniere kopieren …“, Ziel ein JMC-Turnier aus der ESV, das „TL-JMC“ verlangt. Ebenso „Turnierleitung mitkopieren“ beim Kopieren der Wertungsrichter.
- **Erwartet:** Die deutliche Warnung wie bei der Auswahl im Turnier (Katalog 2017, 1.4.2). `docs/anforderungen-dtv.md` sagt zu: „`warneLeitungslizenz` bei jeder Wahl von TL, BS und Chairperson“.
- **Tatsächlich:** Die Person ist eingetragen, ohne Warnung. Auch die Hinweise vor dem Start nennen die Lizenz nicht (1 Hinweis, 0 zur Lizenz). Sichtbar wird es nur, wenn jemand freiwillig den Personalplan oder „Veranstaltung prüfen …“ öffnet.
- **Fundstelle:** `src/app/seiten.cpp:2345`, `src/kern/personalplan.cpp:809`; zum Vergleich `src/app/seiten.cpp:2571`.
- **Belegt** für Kern und Starthinweise (ausgeführt, `l.cpp`); dass der Dialog nicht warnt, ist gelesen.
- **Herkunft:** neu, durch `666a3fd7`. `docs/personalplanung.md:122` beschreibt das Verhalten als gewollt, es widerspricht aber der Zusage im Anforderungskatalog.
- **Vorschlag:** Nach dem Kopieren je Zielturnier `warneLeitungslizenz` aufrufen und die Texte in einer Meldung sammeln.

#### R4-DTV-Z-03, P3: „Offizielle des Turniers“ lässt ersetzte und ausgefallene Wertungsrichter weg, wenn nicht absolut gewertet wird

- **Schritte:** Hgr C Standard, nach der Vorrunde Wertungsrichter C durch Z ersetzt; zweites Turnier: C fällt ohne Ersatz aus. „Offizielle des Turniers“, Deckblatt und Turnierbericht erzeugt.
- **Erwartet:** C steht gekennzeichnet in der Liste, denn er hat die Vorrunde gewertet.
- **Tatsächlich:** Deckblatt und Turnierbericht nennen „Richter C (ersetzt)“ und „(ausgefallen)“, „Offizielle des Turniers“ nennt C in beiden Fällen nicht.
- **Fundstelle:** `src/druck/wertungslisten.cpp:665`: Gekennzeichnet wird nur nach `ajsAusgefallen`, das gibt es nur bei absoluter Wertung.
- **Belegt** (ausgeführt, `w.cpp`).
- **Herkunft:** Lücke der Korrektur von MT3-3.
- **Vorschlag:** Wie im Deckblatt `ehemaligeWertungsrichter` anhängen.

### esv-schnittstelle

#### R4-ESV-1, P2: Erneuter Abruf setzt die gewählte Aufstellung eines Teams ohne Hinweis zurück, auch für eine getanzte Runde

- **Schritte:** Formation aus der ESV laden. Vor der ersten Runde unter „Aufstellungen …“ andere Aktive ankreuzen. „Startliste aktualisieren“, unveränderte Daten der ESV.
- **Erwartet:** Der Abruf nennt die Abweichung, und eine getanzte Runde bleibt, wie sie war. Dass die Aufstellung überschrieben wird, ist dokumentiert (`docs/schnittstelle-esv.md:712`), deshalb P2 und nicht P1. Dort steht aber nichts vom fehlenden Hinweis, und begonnene Turniere sollen ihr Starterfeld behalten (`:714`). Ankreuzen von Hand ist ausdrücklich vorgesehen (`:744`).
- **Tatsächlich:** Es gilt wieder die Vorgabe der ESV, kein Hinweis zum Team. Ist das Turnier schon begonnen und der Meldestand noch nicht final, ändert sich rückwirkend auch, wer getanzt hat.
- **Ausgabe** (`auf.cpp`, begonnenes Turnier): Team 1 gewählt 4, nach Abruf 3, Personen in der ESV-Datei 4 → 3. Team 2 gewählt 2, nach Abruf 3, Personen 2 → 3. Vor Beginn dieselbe Rücksetzung.
- **Ursache:** Vor der ersten Runde steht die Auswahl nur am Starter (`src/kern/aufstellung.cpp:100-104`), der Abruf leert diese Liste. Beim Anlegen der ersten Runde (`src/kern/ablauf.cpp:557`) wird keine Kopie an der Runde festgehalten (gelesen: `ablauf.cpp` fasst `aufstellungen` nirgends an).
- **Grenze:** Bei finalem Meldestand und begonnenem Turnier ist der Abruf gesperrt (`src/esv/esvimport.cpp:862`). Vor Beginn greift die Sperre nicht.
- **Fundstelle:** `src/esv/esvimport.cpp:230-237`
- **Beleg:** belegt (ausgeführt über die Programmfunktionen, nicht durch Klicken im Dialog). Im begonnenen Fall hat das Prüfprogramm die Runde selbst angelegt. Ein Vergleich der ganzen Veranstaltung vor und nach dem Abruf (`voll.cpp`) zeigt dieselbe Rücksetzung.
- **Herkunft:** neu. R3-NP-1 beschreibt einen ähnlichen Verlust, aber am Arbeitsplatz im Netz und mit anderer Ursache.
- **Vorschlag:** Abweichende Auswahl beim Abruf behalten und nennen, und die Aufstellung beim Anlegen der ersten Runde an der Runde festhalten.

#### R4-ESV-2, P2: Ummeldung im kombinierten Turnier hebt eine Abmeldung im Programm still auf

- **Schritte:** Zwei Turniere kombinieren. Ein Paar des Partnerturniers im Programm abmelden. In der ESV wird es in das führende Turnier umgemeldet. Startliste aktualisieren.
- **Erwartet:** Die Abmeldung bleibt, mit Hinweis. So verhält sich der Abruf ohne Ummeldung („die Abmeldung bleibt“, Gegenprobe ausgeführt). So auch `docs/schnittstelle-esv.md:714` und `docs/anforderungen-dtv.md:31` (1.2.3).
- **Tatsächlich:** Status wechselt von abgemeldet auf regulär, kein Hinweis, alle Zähler 0. Aus „nachgemeldet“ wird ebenso „regulär“.
- **Fundstelle:** `src/esv/esvimport.cpp:969`
- **Beleg:** belegt (`imp.cpp`, Fälle 1 bis 3).
- **Herkunft:** Lücke der Korrektur zu ESV-2.
- **Vorschlag:** Nur eine Abmeldung aufheben, die selbst aus der ESV kam, und die Ummeldung nennen.

#### R4-ESV-3, P2: Vom Summenzettel gehen die erfassten Summen je Wertungsrichter als null hinaus

- **Schritte:** Vorrunde mit der Maske „Summenzettel“ erfassen, drei Wertungsrichter, vier Tänze. Ergebnisdatei erzeugen.
- **Erwartet:** Je Wertungsrichter Tänze `null` und seine Summe, wie im Beispiel `vr-summen.json`, also `[null,null,null,null,4]`.
- **Tatsächlich:** `[[null,null,null,null,null], … ,12]` mit dem Hinweis „nur Kreuzsummen je Paar erfasst“. Das trifft nicht zu, die Summen stehen in `Runde::zettelsummen`.
- **Folge:** Gesamtsumme und Plätze stimmen. Ob die ESV die Datei ablehnt, ist ohne sie nicht prüfbar.
- **Fundstelle:** `src/esv/ergebnis.cpp:759`, Hinweis `:598`; überholte Angabe „Die hat das Modell nicht“ in `docs/schnittstelle-esv.md:413`.
- **Beleg:** belegt (`imp.cpp`, Zwischenstand 0).
- **Herkunft:** neu; in der Schnittstellendoku als Modellbedarf geführt, der seit 2026-12-25 (`ade274ad`) erfüllt ist.
- **Vorschlag:** Summen aus `zettelsumme()` schreiben, wo sie vorliegen.

#### R4-ESV-4, P3: Zwischenstand bei tanzweiser Eingabe meldet Gesamtsumme 0

- **Schritte:** Vorrunde tanzweise erfassen, drei von vier Tänzen vollständig, dann Zwischenstand erzeugen.
- **Erwartet:** Die erfassten Tänze, oder keine Gesamtsumme, oder ein Hinweis.
- **Tatsächlich:** Alle Zettel `null`, Gesamtsumme `0`, kein Hinweis. Alle Befunde der Datei wurden durchgesehen. (Dass ein ganz fehlender Zettel als `null` hinausgeht, ist zu R2-ESV-5 vermerkt und hier nicht gemeint.)
- **Fundstelle:** `src/esv/ergebnis.cpp:774`
- **Beleg:** belegt (`imp.cpp`, Zwischenstand 1).
- **Herkunft:** Lücke der Korrektur zu R2-ESV-5.
- **Vorschlag:** Je Tanz entscheiden, ob er erfasst ist.

#### R4-ESV-5, P3: Gewählte Bundesliga-Staffel gilt bei jedem Abruf als Abweichung

- **Schritte:** Turnier der „2BL“ laden. Das Programm bittet, Liga oder Staffel zu wählen. „2. Bundesliga Süd“ wählen, erneut abrufen.
- **Erwartet:** Kein Hinweis, die Wahl war verlangt.
- **Tatsächlich:** „Startklasse laut ESV jetzt ‚2. Bundesliga‘, eingetragen ist ‚2. Bundesliga Süd‘; bitte prüfen.“
- **Fundstelle:** `src/esv/esvimport.cpp:502`; Aufforderung `:797`
- **Beleg:** belegt (`imp.cpp`).
- **Herkunft:** Folge der Korrektur zu R2-ESV-9.
- **Vorschlag:** Eine Staffel der genannten Liga als gleich behandeln.

#### R4-ESV-6, P3: Dialog für Ausfallmeldungen verschweigt die Angabe `detail` der ESV

- **Schritte:** Ausfall melden, die ESV antwortet 604 mit `fehler` und `detail`.
- **Erwartet:** Beides sichtbar, wie im Dialog für Ergebnisse.
- **Tatsächlich:** Nur `fehler.text`.
- **Fundstelle:** `src/app/esvausfaelle.cpp:145`; im Ergebnisdialog vorhanden (`src/app/exportdialoge.cpp:1334`)
- **Beleg:** Antwort des Clients ausgeführt, Anzeige im Dialog gelesen, daher vermutet.
- **Herkunft:** Lücke der Korrektur zu R2-ESV-6.
- **Vorschlag:** `detail` auch hier anhängen.

#### R4-ESV-7, P3: Text nach Verbindungsfehler widerspricht sich

- **Schritte:** Ergebnis senden, die Verbindung bricht nach dem Empfang ab. Zweiter Fall: Verbindung wird abgelehnt.
- **Erwartet:** Eine klare Anweisung; bei abgelehnter Verbindung die Aussage, dass nichts ankam.
- **Tatsächlich:** „Nicht angenommen: … ist offen; bitte im Vereinsportal nachsehen oder noch einmal senden. Ob die Daten ankamen, ist offen; bitte im Portal nachsehen, bevor erneut gesendet wird.“ Bei abgelehnter Verbindung heißt es ebenfalls, das Ankommen sei offen.
- **Fundstelle:** `src/app/exportdialoge.cpp:1332-1337`, `src/esv/esvclient.cpp:306`
- **Beleg:** Texte des Clients ausgeführt, Zusammensetzung im Dialog gelesen und nachgebildet.
- **Herkunft:** neu; ESV-4 betrifft nur 502/504.
- **Vorschlag:** Den Satz nur an einer Stelle bilden, und nur wenn die Anfrage hinausging.

#### R4-ESV-8, P3: Spiegelt die ESV Zugangsdaten zurück, zeigt das Programm sie an

- **Schritte:** Die Attrappe antwortet 403 mit Kennwort oder Kennschlüssel im Fehlertext, oder 604 mit dem Kennschlüssel in `detail`.
- **Erwartet:** Verdeckt, laut `docs/schnittstelle-esv.md:633` stehen sie „in keiner Meldung“.
- **Tatsächlich:** Im Klartext in `fehler.text` beziehungsweise `detail`. 409 und unbekannte Codes gehen denselben Weg (gelesen).
- **Fundstelle:** `src/esv/esvclient.cpp:347` (401/403), `:363` (409), `:381` (übrige) und `:326` (`detail`)
- **Beleg:** belegt (`imp.cpp`). Dass die echte ESV so antwortet, ist nicht bekannt.
- **Herkunft:** neu.
- **Vorschlag:** `fehler` und `detail` einmal am Anfang durch `ohneZugangsdaten` führen.

#### R4-ESV-9, P3: Fehlt `meldung` in der Startliste, gilt das Paar als abgemeldet

- **Schritte:** Startliste ohne das Feld `meldung` bei einer Meldung erneut laden.
- **Erwartet:** Hinweis auf das fehlende Pflichtfeld; `null` gilt als gemeldet.
- **Tatsächlich:** Status abgemeldet, im Zähler enthalten, kein Hinweis auf das fehlende Feld. Ebenso bei einem unerwarteten Text.
- **Fundstelle:** `src/esv/esvjson.cpp:201`
- **Beleg:** belegt (`imp.cpp`).
- **Herkunft:** neu.
- **Vorschlag:** Fehlende und unlesbare Werte nennen, statt abzumelden.

#### R4-ESV-10, P3: Nach einer Korrektur sagt die Abschlussliste nicht, dass die ESV den alten Stand hat

- **Schritte:** Ergebnis senden, angenommen. Danach das Ergebnis ändern.
- **Erwartet:** Hinweis, dass bei der ESV noch der frühere Stand liegt.
- **Tatsächlich:** Nur „ESV-Ergebnisdatei nicht erstellt“. Speichern der Datei erledigt den Punkt.
- **Fundstelle:** `src/kern/abschluss.cpp:101`, `src/app/hauptfenster.cpp:3810-3820`
- **Beleg:** vermutet (gelesen).
- **Herkunft:** Lücke der Korrektur zu R2-ESV-8. Dass eine gespeicherte Datei den Punkt erledigt, ist dort bekannt.
- **Vorschlag:** Bei zuvor angenommenem Ergebnis „geändert, Korrektur an die ESV senden“ anzeigen.

### fensterlayout

#### R4-FL-1, P2: Am Turnierende sind die Knöpfe der offenen Punkte rechts abgeschnitten (R2-FL-1 besteht noch)

- **Schritte A (normale Schrift):** Turnierfenster mit 1280 Breite, Schritt „Turnierende“, Fenster um 60 Punkte schmaler machen.
- **Schritte B (ohne jedes Ziehen):** Fenster 1100 breit, Schritt für Schritt bis „Turnierende“.
- **Erwartet:** Knöpfe ganz zu sehen.
- **Tatsächlich:** Die Zeilen behalten die alte Breite, die Liste ist schmaler. Querrollen ist abgeschaltet. Alle vier Knöpfe sind abgeschnitten („Ergebnisliste erste“, „ESV-Ergebnisdatei speich“). Der sichtbare Teil liegt noch im Fenster.

| Fall | Listenbreite | rechter Knopfrand | fehlt |
|---|---|---|---|
| A, 96 dpi | 918 | 962 | 44 |
| B, 96 dpi | 802 | 818 | 16 |
| B, 110 dpi, Fenster 1280 | 960 | 962 | 2 |
| B, 144 dpi englisch, Fenster 1280 | 879 | 962 | 83 |

- Nach 1,5 Sekunden unverändert, auch nach Zurück/Weiter und `auffrischen()`. Erst Ziehen am Fenster (schmaler und wieder breiter) stellt das Bild her.
- **Fundstelle:** `src/app/ablaufseite.cpp:2425` (`Adjust`), `:2426` (`Breitenwache`), `:8634` (`passeOffeneAn`).
- **Ursache (vermutet, nur gelesen):** `passeOffeneAn` läuft im Filter, bevor die Liste ihre eigene Größenänderung verarbeitet; die Zeilen bleiben eine Änderung zurück.
- **Belegt:** ausgeführt (`p4.cpp`); Bilder `bilder/p4-96-de/offen_1280_3_schmaler.png`, `bilder/p3-144-en/S6R3.png`.
- **Herkunft:** R2-FL-1, in `docs/p2-liste.md` als „trifft nicht zu“ geführt. Der Test dazu prüft die Ablaufseite allein und einen einzigen Sprung auf 640 Breite; dort war er grün.
- **Vorschlag:** Zeilenbreite nach der Größenänderung eingereiht neu setzen und den Test im ganzen Turnierfenster führen (1100 breit durchlaufen, 1280 auf 1220).

#### R4-FL-2, P2: Bei 150 % Schrift lässt ein nicht angetretenes Paar in der Tanzmaske keine Zeile übrig, und das Fenster wird höher als der Bildschirm

- **Schritte:** 144 dpi, 1280 x 720, Vorrunde, Eingabe „nach jedem Tanz“, ein oder mehrere Paare als nicht angetreten vermerken.
- **Erwartet:** Das Fenster passt, mindestens die gewählte Zeile ist zu sehen.
- **Tatsächlich:** Mindesthöhe 564 ohne Vermerk, 685 mit einem, 716 mit zwei, 747 ab drei (Ziel 680). Auf Deutsch ist mit 5 Wertungsrichtern noch eine Zeile zu sehen, ab zwei Vermerken keine; mit 11 Wertungsrichtern schon beim ersten keine. Das Turnierfenster ist kein Dialog und rückt nicht nach. Ab drei Vermerken liegen „Zurück“ und „Auswertung anzeigen“ am oder unter dem Bildschirmrand.
- **Nicht betroffen:** 96, 110 und 120 dpi (höchstens 656, mindestens 2 Zeilen). Zettel- und Summenansicht passen auch bei 144 dpi in der Höhe.
- **Fundstelle:** `src/app/ablaufseite.cpp:660` (einziger Schritt ohne Rollfläche), `:1639` (neue Zeile „Steht Nr. … auf dem gedruckten Zettel?“), `:5857` (Vermerkliste bis drei Zeilen).
- **Belegt:** ausgeführt (`p6.cpp`, `p6-144de.txt`); Bild `bilder/p5-144-de/n30w11_Maske_Ende.png` (dort mit zusätzlicher Testmodus-Zeile, deshalb 789 hoch).
- **Herkunft:** Lücke; die neue Papierfrage (UX3-1, PF3-1) kostet weitere Höhe.
- **Vorschlag:** Der Tabelle eine Mindesthöhe von Kopf und zwei Zeilen geben und den Rest des Schritts rollen lassen, oder die Vermerkliste bei Platzmangel auf eine Zeile kürzen.

#### R4-FL-3, P3: Langer Name eines Wertungsrichters macht das Turnierfenster breiter als 1280

- **Schritte:** 30 Paare, Schritt „Wertungen erfassen“, Zettelansicht.
- **Erwartet:** höchstens 1280 breit. **Tatsächlich:** Die Mindestbreite richtet sich nach dem längsten Namen in Titelschrift:

| Schrift | Name | Mindestbreite |
|---|---|---|
| 110 dpi deutsch | 47 Zeichen | 1296 bis 1301 |
| 144 dpi englisch | 33 Zeichen | 1289 bis 1294 |
| 144 dpi englisch | 47 Zeichen | 1478 bis 1483 |

- Bei 96 dpi passt auch der lange Name (1177).
- **Fundstelle:** `src/app/ablaufseite.cpp:5828` (`setMinimumWidth`), Kopfzeile ab `:1455`.
- **Belegt:** ausgeführt (`p2.cpp`, Zeilen „BREITE“); Bild `bilder/p1-110-de/n30a0_4_Wertung.png`.
- **Herkunft:** neu gefunden, älter als die Korrekturen dieser Runde.
- **Vorschlag:** `Kurztext` mit Sprechblase statt fester Mindestbreite.

### grossveranstaltung

#### R4-GV-1, P2: Anwesendes Paar fehlt in der Runde: Die Warnung verschwindet mit dem ersten Wertungsbogen, danach erinnert im Ablauf nichts mehr daran
- **Schritte:** Hauptgruppe C Latein, Vorrunde ausgelost und für die Digis offen. Paar in der Tür, am Check-in nachgemeldet und anwesend. Check-in sagt: „Bitte gleich der Turnierleitung sagen; der nächste Schritt steht dort im Ablauf“. Der Ablauf warnt richtig und bietet „In die Runde aufnehmen …“ an. Bevor jemand klickt, sendet ein Wertungsrichter seinen Bogen.
- **Erwartet:** Der Ablauf sagt weiter, dass Nr. 1072 da ist, aber nicht mittanzt, und was zu entscheiden ist. Spätestens „Weiter“ fragt nach.
- **Tatsächlich:** Warnung und Knopf sind weg, kein Hinweis. „Weiter“ führt bis zum Turnierende. Die einzige Frage lautet „Nachmeldung bestätigen?“ und klingt, als hätte das Paar getanzt. Im Turnierbericht steht „Die Nachmeldung wurde nachträglich bestätigt“, aber nicht, dass das Paar nie auf der Fläche war. Die Startliste mit Ergebnis nennt das anwesende Paar „nicht angetreten“. Erst die ESV-Ergebnisdatei weist darauf hin (gelesen, `src/esv/ergebnis.cpp`, „anwesend, stand aber in keiner Runde“), bei der WDSF fand ich nichts.
- **Ausgabe** (`s12.py`): `vor dem ersten Bogen | Warnung: Nr. 1072 … steht aber in keiner Gruppe …`, `nach dem ersten Bogen | Warnung: KEINE | Hinweise: (leer)`, `weiter true Qualifikation`, `weiter true Rundenermittlung`.
- **Fundstelle:** `src/kern/nachtrag.cpp:141` (`fehltInErsterRunde` liefert nichts, sobald `wertungsgerichtGesperrt`), verwendet in `src/kern/ablauf.cpp:2220`.
- **Belegt** (ausgeführt, Digis simuliert; ESV-Hinweis nur gelesen).
- **Herkunft:** Lücke der Korrektur R2-GV-3 (77959580): Sie meldet es dem Helfer am Check-in, nicht der Turnierleitung im Ablauf.
- **Vorschlag:** Nach dem ersten Bogen die Warnung in „Nr. … ist anwesend und tanzt nicht mit, bitte entscheiden“ ändern, bis jemand sie bestätigt, und das im Turnierbericht vermerken.
- **Szenario:** Angenommen eine ausgeloste Vorrunde auf Digis und ein danach nachgemeldetes, anwesendes Paar. Wenn der erste Bogen eingeht, ohne dass das Paar aufgenommen ist, dann nennt der Ablauf das Paar weiter, „Weiter“ fragt nach, und der Turnierbericht nennt es als nicht gestartet.

#### R4-GV-2, P2: Ein Saal fällt aus: Nach dem Umplanen zeigt der Saalmonitor das Turnier weiter im alten Saal, im neuen bleibt er leer
- **Schritte:** Oberer Saal fällt aus. Alle seine Blöcke im Zeitplan auf die Fläche Mittlerer Saal gesetzt, „Hauptgruppe C Latein“ läuft dort in der Vorrunde. Saalmonitor und Zeitplananzeige je Fläche abgerufen.
- **Erwartet:** Beide Anzeigen nennen denselben Saal, oder ein Schritt zieht die Turnierdaten nach.
- **Tatsächlich:** Die Zeitplananzeige führt das Turnier im Mittleren Saal. Der Monitor dort hat keinen Bildschirm, der Monitor im gesperrten Oberen Saal zeigt es. Auch das Tablet der Turnierleitung filtert nach der alten Fläche (gelesen). Der Zeitplan nennt je Turnier den Hinweis „In den Turnierdaten steht noch … Der Zeitplan ändert sie nicht“, ohne Knopf und ohne zu sagen, was davon abhängt. Im Beispiel sind es bis zu 13 Turniere, jedes einzeln auf der Seite „Turniere“ umzustellen.
- **Ausgabe** (`s7.py`): `Flaeche 2 api/monitor … "bildschirme":[]`, `Flaeche 2 api/zeitplan … True`, `Flaeche 3 api/monitor … True`, `Flaeche 3 api/zeitplan … False`.
- **Fundstelle:** `src/server/monitorfolge.cpp:613`, `src/server/leitungsdaten.cpp:786` (beide nach `Turnier::flaecheId`), Hinweis `src/app/zeitplanseite.cpp:1109`. Gleiche Ursache: `heathinweis` rechnet mit der Fläche des Turniers, der Gruppenvorschlag mit der des Plans (`src/kern/zeitplan.cpp:330`, gelesen).
- **Belegt** für Monitor und Zeitplananzeige (ausgeführt; der umgestellte Plan kam als Datei, nicht durch Ziehen mit der Maus), Tablet und Heathinweis nur gelesen.
- **Herkunft:** neu. Dass Verschieben die Turnierdaten nicht ändert, ist so festgelegt (`docs/zeitplan.md`, „Umsetzung Schritt 2“); die Folge für Monitor und Tablet steht dort nicht.
- **Vorschlag:** Am Hinweis ein Knopf „Turnierdaten angleichen“, für alle betroffenen Turniere auf einmal.
- **Szenario:** Angenommen ein Turniertag mit veröffentlichtem Zeitplan in drei Sälen. Wenn alle Turniere des Oberen Saals in den Mittleren verlegt werden, dann zeigen Saalmonitor, Tablet und Zeitplananzeige des Mittleren Saals dieselben Turniere.

#### R4-GV-3, P3: WDSF neben DTV: Der Check-in zweifelt bei jeder DTV-Nachmeldung eines WDSF-Paars die Einstufung an
- **Schritte:** Paar ohne Startbuchdaten ist im „Open Senior I Standard“ der WDSF gemeldet und wird für „Senioren I A Standard“ des DTV nachgemeldet.
- **Erwartet:** Keine Rückfrage, „Senior I“ und „Senioren I“ sind nur zwei Schreibweisen.
- **Tatsächlich:** „Bisher in der Startgruppe Senior I gemeldet, dieses Turnier ist Senioren I.“ Ebenso „Adult“ gegen „Hauptgruppe“. In der Auswahl trägt das Turnier dazu den Zusatz „– Einstufung prüfen“ (gelesen). Bei einer gemischten Veranstaltung kommt die Frage so oft grundlos, dass sie weggeklickt wird, wenn sie einmal stimmt.
- **Ausgabe** (`gv3`): fünf von fünf geprüften Wegen WDSF → DTV mit Bedenken, auch bei gleicher Altersgruppe.
- **Fundstelle:** `src/kern/checkin.cpp:467` (vergleicht Meldungen aller Verbände), Rückfrage in `src/app/checkin.cpp`.
- **Belegt** für die Bedenken (ausgeführt), Dialog nur gelesen.
- **Herkunft:** Folge der Korrektur R2-CH-2.
- **Vorschlag:** Nur Meldungen in DTV-Turnieren vergleichen.
- **Szenario:** Angenommen ein Paar ohne Startbuchdaten, gemeldet im WDSF Open Senior I. Wenn es für das DTV-Turnier Senioren I nachgemeldet wird, dann fragt der Check-in nicht nach der Einstufung.

#### R4-GV-4, P3: „Für den ganzen Tag ersetzen“: Bei vielen Turnieren mit Bedenken wird die Rückfrage höher als der Bildschirm, „Ersetzen“ liegt außerhalb
- **Schritte:** Wertungsrichter mit 8 Turnieren am Samstag fällt aus, Ersatz mit je mehreren Bedenken (Lizenz, gleichzeitig, tanzt selbst).
- **Erwartet:** Lange Listen rollen, die Knöpfe bleiben sichtbar.
- **Tatsächlich:** Alle Bedenken stehen als Fließtext in einem Meldungsfenster ohne Rollbalken. Bei 1366 × 728 nutzbaren Punkten: 8 Turniere, 38 Zeilen, Fenster 1051 hoch, Unterkante des Knopfs bei 1031. Mit sechs Turnieren und 29 Zeilen 811 hoch. Die Begrenzung auf den Bildschirm (`begrenzeAufBildschirm`) wirkt auf Meldungsfenster nicht.
- **Einschränkung:** Der Testbestand hat ungewöhnlich viele Namensgleichheiten. Ohne diese Zeilen passte das Fenster bis auf einen Grenzfall (8 Turniere, 721 hoch ohne Titelleiste). Aufgeführt werden auch Verstöße anderer Wertungsrichter, die mit dem Ersatz nichts zu tun haben; das verlängert die Liste.
- **Fundstelle:** `src/app/personalplanseite.cpp:924`, Bedenken aus `src/kern/personalplan.cpp:876`.
- **Belegt** für die Höhe (nachgebautes Qt-Meldungsfenster mit dem Text des Kerns, Schrift 12 Punkte), Aussehen unter Windows und im Systemdialog des Mac vermutet.
- **Herkunft:** Folge der Korrektur R2-GV-5 (74cc70c3).
- **Vorschlag:** Die Vorschau als rollbare Liste zeigen und nur Bedenken nennen, die erst durch den Ersatz entstehen.
- **Szenario:** Angenommen ein Wertungsrichter mit acht Turnieren am Tag und ein Ersatz mit Bedenken in jedem. Wenn er für den ganzen Tag ersetzt wird, dann sind auf einem Bildschirm mit 768 Punkten Höhe beide Knöpfe sichtbar.

### kassenwart

#### R4-KW-1, P2: Partnerturnier löschen ändert das Soll seiner Paare still auf die Gebühr des führenden
- Schritte: "Hgr A Latein" 15,00 und "Hgr S Latein" 20,00 kombinieren (A führt); Turnier S löschen.
- Erwartet: Die S-Paare schulden weiter 20,00, oder die Rückfrage nennt die neue Gebühr.
- Tatsächlich: Soll der S-Paare 20,00 -> 15,00. Bezahltes Paar: 5,00 "überzahlt". Offenes Paar: Gesamtsoll 35,00 -> 30,00. Die Rückfrage sagt nur, die Meldungen blieben dort stehen, und (falls bezahlt) "Die Buchungen bleiben stehen; zurückgezahlt wird nichts von selbst" – nichts zur Gebühr.
- Fundstelle: `src/kern/stammdaten.cpp:319-327` (setzt ursprungTurnierId auf 0), `src/app/einstellungsseiten.cpp:321-331` (Rückfrage), `src/kern/startgeld.cpp:124-132`.
- belegt: `kassenwart/probe.cpp` (S2): "kombiniert: soll 3500 bez 2000 ... Partnerturnier geloescht: soll 3000 bez 2000 offen 1500 ueber 500"; ohne Zahlung "soll 3500 -> 3000". Dialogtext gelesen, nicht am Fenster ausgeführt.
- Herkunft: Lücke der Korrektur KW3-2 (im Zusammenspiel mit KG-1).
- Vorschlag: Beim Löschen die bisherige Gebühr der betroffenen Meldungen festhalten (abweichender Betrag) oder die Änderung samt Beträgen in der Rückfrage nennen.

#### R4-KW-2, P2: Eine Barauszahlung zu einer Überweisung lässt sich nicht buchen
- Schritte: Zahlung 20,00 per Überweisung buchen; Turnier fällt aus; am Platz bar erstatten, "Buchung zurücknehmen".
- Erwartet: Zahlart der Auszahlung wählbar, Bar-Summe sinkt um 20,00.
- Tatsächlich: Der Dialog fragt nur Betrag und Grund; die Rücknahme trägt die Zahlart der Zahlung. "bar" bleibt um 20,00 höher als die Kassette, "Überweisung" um 20,00 zu niedrig.
- Fundstelle: `src/app/startgeld.cpp:455-490` (Dialog), `src/app/startgeld.cpp:504` und `src/kern/startgeld.cpp` (`ruecknahmeVon`, `r.art = original.art`).
- belegt nach Code nachgerechnet; nicht am Fenster ausgeführt.
- Herkunft: bestehende Festlegung (`startgeld.h`, Hinweis im Druck), nicht als offener Punkt geführt; Entscheidung des Nutzers nötig.
- Vorschlag: Im Rücknahme-Dialog die Zahlart der Auszahlung wählen lassen, vorbelegt mit der ursprünglichen.

#### R4-KW-3, P3: Nachtragen nach altem Stand lässt Zahlung und Erstattung weg, auch wenn sie an verschiedenen Tagen oder Kassen lagen
- Schritte: Samstag Kasse A nimmt 20,00; Sonntag Kasse B erstattet 20,00; Hauptrechner öffnet eine Fassung ohne beide.
- Erwartet: Beide Buchungen werden zum Nachtragen angeboten (die Laden haben +20,00 bzw. -20,00).
- Tatsächlich: `nichtNachzutragen` streicht das Paar; es kommt nicht in die Prüfliste. Gesamtsumme stimmt, "Einnahmen je Tag" und "je Kasse" weichen um je 20,00 ab, das Journal kennt den Vorgang nicht, die ausgegebene Quittung hat keinen Beleg mehr.
- Fundstelle: `src/kern/startgeld.cpp` (`nichtNachzutragen`), `src/app/netzbetrieb.cpp:1737-1751`.
- belegt: `probe.cpp` (S3) "nicht nachzutragen: 2"; Folge in Summen und Journal nachgerechnet, Netzfall nicht mit zwei Programmen nachgestellt.
- Herkunft: Lücke der Korrektur R2-KW-4 (Summen je Tag/Kasse) zum älteren Verfahren aus NP-2.
- Vorschlag: Nur weglassen, wenn Zahlung und Rücknahme denselben Tag, dieselbe Kasse und Zahlart haben, sonst beide nachtragen.

#### R4-KW-4, P3: Befreiung und abweichender Betrag nach der Zahlung sind nicht nachvollziehbar
- Schritte: Paar zahlt 20,00; im Startgelddialog "befreit" wählen.
- Erwartet: Vermerk, wer wann aus welchem Grund erlassen hat (wie bei der Rücknahme).
- Tatsächlich: Nur der neue Zustand wird gespeichert (`Meldung::gebuehr`); die Abrechnung zeigt "überzahlt" ohne Urheber, Zeit, Grund. Ein Erlass bei einem offenen Paar verschwindet ganz aus den offenen Posten.
- Fundstelle: `src/app/startgeld.cpp` (`StartgeldStarterDialog`), `src/kern/modell.h` (Gebuehr).
- vermutet (gelesen).
- Herkunft: neu (Lücke im Nachweis).
- Vorschlag: Änderungen der Gebühr mit Zeit, Kasse und Grund festhalten und in der Abrechnung auflisten.

### moderation-turnierleitung

#### R4-MT-1, P2: Große Schrift kürzt Landesverband und Nation auf den Moderationslisten, auch bei normalen Namen
- Schritte: Endrunde mit 6 Paaren, übliche Namen („Thomas Beispiel / Julia Probemann“, „TC Rot-Weiß Beispielhausen“), LTV TBW, TNW, HATV, HTV, LTVB, NTV. Siegerehrungs- und Vorstellungsliste mit 13 Punkt (wie ausgeliefert) und zur Gegenprobe mit 9 Punkt.
- Erwartet: nichts gekürzt.
- Tatsächlich, gekürzte Zellen laut Druckstatistik:

| Liste | 13 Punkt | 9 Punkt |
|---|---|---|
| Siegerehrung, nur LTV | 0 | 0 |
| Siegerehrung, zwei Nationen | 1 | 0 |
| Siegerehrung, ein Paar mit Vermerk | 4 | 0 |
| Siegerehrung, zwei Nationen und Vermerk | 11 | 0 |
| Vorstellung, nur LTV | 0 | 0 |
| Vorstellung, zwei Nationen | 1 | 0 |

  Mit Vermerk steht „T…“ für TBW und TNW sowie „H…“ für HATV, mit Nation und Vermerk auch „H…“ für HTV und „G…“ für GER. Was gemeint ist, lässt sich nicht erkennen. Sehr lange Paarnamen („Katharina-Elisabeth von Testenberg-Platzhalter“) enden ebenfalls mit „…“.
- Fundstelle: `src/druck/zeichnen.cpp:55` (13 statt 9 Punkt), Spaltenbreiten unverändert in `src/druck/moderationslisten.cpp:172` und `:239` (LTV, Nation je 0,9).
- Belegt: ausgeführt, `moderation-turnierleitung/normal-*-13.pdf` gegen `normal-*-9.pdf`, `sieg4.pdf`.
- Herkunft: Folge der Korrektur R2-MT-9 (Commit 51de267d; deren Test prüft laut P2-Liste die Einstellung, nicht das Druckbild).
- Vorschlag: Bei großer Schrift LTV und Nation auf Inhaltsbreite setzen; Test auf `gekuerzteTexte` gleich 0 mit Nation und Vermerk.

#### R4-MT-2, P2: Siegerehrung am Tablet nennt weder Nation noch Landesverband, bei WDSF bleibt die Spalte leer
- Schritte: WDSF Open, Endrunde mit 6 Paaren aus 6 Nationen ohne Verein, ausgewertet. Tablet-Daten „Ergebnis“ und Siegerehrungsliste vergleichen.
- Erwartet: wie auf Papier DEN, ROU, FRA, POL, ITA, GER.
- Tatsächlich: Die Zeilen enthalten nur `"verein":""`, kein `land`; die Seite zeigt dafür eine leere Spalte „Verein“. Der Reiter „Vorstellung“ desselben Turniers nennt die Nation.
- Fundstelle: `starterJson` in `src/server/leitungsdaten.cpp:92` liefert kein Land; `platzliste` in `src/server/web/app.js:1089` zeigt nur den Verein. Zwischenstand und Stichrunden nutzen dieselbe Funktion (gelesen).
- Belegt: ausgeführt (Serverdaten, PDF `sieg1.pdf`, Browserbild `t-wdsf-erg.png`).
- Abgrenzung: Steht das Land im Feld Verein wie im Demo-Turniertag („Slovenia“), ist es zu sehen. Der WDSF-Import füllt den Verein laut Code nur bei Teams (`src/wdsf/wdsfimport.cpp:571`).
- Herkunft: Lücke der Korrektur R2-MT-7 (Commit a378f145), die nur Vorstellung und Besetzung ergänzt.
- Vorschlag: `land` in `starterJson` aufnehmen und in Ergebnis, Zwischenstand und Stichrunden anzeigen.

#### R4-MT-3, P2: Überholte Stichrunde um Platz 1 sperrt Siegerehrungsliste und Urkunden, obwohl der Ablauf weitergeht
- Berichtigung: Die erste Fassung nannte die offene Platzierungsrunde zur Qualifikation als Auslöser. Mit vollständigen Angaben trifft das nicht zu, das Tablet sagt dort richtig „steht noch nicht fest“.
- Schritte: Gleichstand um Platz 1, Stichrunde angesetzt, danach eine Wertung korrigiert; der Gleichstand ist weg, die Stichrunde steht noch im Turnier. Nachgestellt als Endstand: eindeutige Plätze 1 bis 6, dazu die ungewertete Stichrunde 101 gegen 102.
- Erwartet: Die überholte Stichrunde zählt nicht, oder der Ablauf hält an und sagt, dass sie zu entfernen ist.
- Tatsächlich: `weiterGesperrt` im Schritt „Endrundenergebnis“ ist leer, „Weiter“ geht also. Siegerehrungsliste und Urkunden verweigern: „Die Stichrunde um Platz 1 ist noch nicht ausgewertet; das Endergebnis steht noch nicht fest.“ Die Serverdaten fürs Tablet enthalten `steht: true` samt Aufruffolge und dieselbe Warnung, nennen aber keine Stichrunde.
- Ausweg: „Sonderfall …“, „Stichrunde entfernen …“ (gelesen); die Meldung nennt ihn nicht.
- Fundstelle: `src/kern/stichrunde.cpp:1260` (`stichrundeHaeltErgebnisAuf` fragt nicht `stichrundeUeberholt`), dagegen `src/kern/ablauf.cpp:2084`.
- Belegt: ausgeführt (Kern, Listen, Serverdaten). Die Korrektur am Bildschirm selbst nicht durchgespielt.
- Herkunft: neu für Liste und Urkunden; der Widerspruch am Tablet ist eine Lücke der Korrektur R2-MT-4 (Commit 8ae4fac7).
- Vorschlag: In `stichrundeHaeltErgebnisAuf` überholte Stichrunden überspringen, wenn kein Gleichstand mehr offen ist.

#### R4-MT-4, P2: Bei Eingabe als Kreuzsumme nennt das Tablet alle Wertungsrichter als fehlend
- Schritte: Vorrunde mit 12 Paaren, 5 Wertungsrichter, Eingabeart Kreuzsumme, 11 von 12 Summen eingetragen.
- Erwartet: keine Namen von Wertungsrichtern, allenfalls „1 Summe offen“.
- Tatsächlich: `stand: "Wertung läuft (Kreuzsummen offen)"` und `fehlen: "A, B, C, D, E"`; die Seite macht daraus „Es fehlen die Wertungsrichter: A, B, C, D, E“. Ich würde Zettel suchen lassen, die längst im Büro liegen.
- Fundstelle: `fehlendeZettel` in `src/server/leitungsdaten.cpp:180`, Anzeige `src/server/web/app.js:1154`.
- Belegt: ausgeführt (Serverdaten und Browser). Die Eingabemaske „Summenzettel“ ist nicht geprüft.
- Herkunft: Folge der Korrektur R2-MT-11 (Commit ea17fe11).
- Vorschlag: Bei Kreuzsummen je Paar das Feld weglassen.

#### R4-MT-5, P2: Englisches Tablet nennt die Tänze in der Tanzfolge auf Deutsch
- Schritte: Demo-Turniertag, WDSF World Open Adult Standard, Sprache English, Reiter „Draw“; außerdem Abruf von Vorstellung und Auslosung mit `?sprache=en`.
- Erwartet: „Dances: Slow Waltz, Tango, …“ wie bei den übrigen Feldern.
- Tatsächlich: „Dances: Langsamer Walzer, Tango, Wiener Walzer, Slowfox, Quickstep“. Die Überschriften der Tänze darunter übersetzt dieselbe Antwort („Cha Cha Cha“).
- Fundstelle: `src/server/antwortsprache.cpp`, Liste `kSaetze`: `tanzfolge` fehlt; gefüllt in `src/server/leitungsdaten.cpp:335` und `:349`.
- Belegt: ausgeführt (Browser und Abruf).
- Herkunft: Folge der Korrektur R2-MT-6 (Commit 8eb72d4e).
- Vorschlag: `tanzfolge` als Feld von Tanznamen senden, sodass jeder einzeln übersetzt wird.

#### R4-MT-6, P3: Tanzfolge verschweigt am Tablet, welche Tänze solo getanzt werden
- Schritte: WDSF-Endrunde mit Solotänzen Tango und Slowfox, Startfolge gelost. Tablet „Auslosung“ und Druck „Startfolge der Solotänze“ vergleichen.
- Erwartet: wie auf Papier „1. Langsamer Walzer (Gruppe) · 2. Tango (Solo) · …“.
- Tatsächlich: Tablet „Tänze: Langsamer Walzer, Tango, Wiener Walzer, Slowfox, Quickstep“. In der Auslosung stehen die Solotänze immerhin darunter; in Vorstellung und gedruckter Vorstellungsliste fehlt der Hinweis ganz (gelesen).
- Fundstelle: `src/server/leitungsdaten.cpp:279`, `src/druck/moderationslisten.cpp` (Zeile „Tänze: %1“ der Vorstellungsliste).
- Belegt: ausgeführt (Auslosung); Vorstellung gelesen.
- Herkunft: Lücke der Korrektur R2-MT-6.
- Vorschlag: überall `auftrittsfolge` aus dem Druck verwenden.

### moderator-publikum

#### R4-MP-1, P2: Nach einer Wertungskorrektur zeigen Turnierseite, „Alle Paare“, „Nach Vereinen“ und „Wertungen je Paar“ Plätze und „noch im Turnier“ zum veralteten Feld
- Schritte: Kreuzrunde, 8 Paare, 3 sollen weiter, Kreuze eindeutig für 201, 202, 203 (je 6). Angelegte Endrunde hat das Feld 201, 202, 204 (Zustand nach Korrektur, 204 hat 0 Kreuze). HTML-Export mit Standardphasen.
- Erwartet (OP-1): öffentlich nichts vom widersprüchlichen Stand, Hinweis „Das Ergebnis wird geprüft“.
- Tatsächlich: `turnier-1-runde-1.html` und der Monitor zeigen den Hinweis. `turnier-1.html` nennt ohne Hinweis unter „noch im Turnier“ 201, 202, 204 und „ausgeschieden in der Vorrunde: 4. 203“ (6 Kreuze, „4 Paare geschlagen“). `paare.html`, `vereine.html`, `turnier-1-wertungen.html`: 203 „Platz 4.“, 204 „noch im Turnier“.
- Fundstelle: `src/html/htmlexport.cpp:1914` (Warnung nur in der Kreuzrundenseite; `feldZurueckgehalten` sonst nur :1909 und :2350).
- belegt (Prüfprogramm `moderator-publikum/probe.cpp`, Fall A, Ausgabe in `moderator-publikum/a/`). Dass der automatische Live-Export diesen Stand hochlädt, ist vermutet.
- Herkunft: OP-1 besteht noch (in `p2-liste.md` als behoben geführt).
- Vorschlag: Bei `folgefeldWarnung` auch Turnierseite, Paar-/Vereinsverzeichnis und Wertungsseite ohne Plätze und „weiter/ausgeschieden“ aus dieser Runde schreiben, mit Test über alle erzeugten Dateien.

#### R4-MP-2, P3: Auf der Webseite heißen zwei Turniere mit gleichem Titel und verschiedener Turnierform gleich
- Schritte: zwei Turniere „Hauptgruppe II S Standard“, eines ohne Turnierform, eines „RLT“; HTML-Export.
- Erwartet: wie auf Saalmonitor und Tablet mit Turnierform unterschieden.
- Tatsächlich: Die Übersicht (`index.html`) führt zweimal „Hauptgruppe II S Standard“, nur Stand und Paarzahl unterscheiden sie; der Monitor nennt „… Standard RLT“. Erst die Turnierseite zeigt die Zeile „Turnierform“.
- Fundstelle: `src/html/htmlexport.cpp:468` (`turnierName` kennt die Veranstaltung nicht), Gegenstück `src/server/monitorfolge.cpp:73`.
- belegt (`moderator-publikum/lang-html/index.html`).
- Herkunft: Lücke der Korrektur R2-MT-14 (cdebc413, nur Monitor und Tablet).
- Vorschlag: `turnierName` der Webseite nach derselben Regel ergänzen.

### netzwerk-pechvogel

#### R4-NP-1, P2: Aufstellung zweimal geändert, Hauptrechner neu gestartet: falsche Meldung „ältere Fassung“, und „Übernehmen“ holt die überholte Aufstellung zurück
- **Schritte:** Arbeitsplatz ändert die Aufstellung eines Teams (Neu statt Alt), bestätigt. Danach ändert er sie zurück (Alt statt Neu), bestätigt. Hauptrechner fällt aus und öffnet denselben, aktuellen Stand.
- **Erwartet:** Keine Meldung, es fehlt nichts.
- **Tatsächlich:** Der Arbeitsplatz meldet Bestätigtes als fehlend, Grund „Dort ist eine ältere Fassung geöffnet“, und legt die erste Änderung in die Prüfliste. Übernommen stellt sie die überholte Aufstellung wieder her. Dasselbe geschieht, wenn nach dem Arbeitsplatz der Hauptrechner das Team ändert.
- **Ausgabe** (`netzwerk-pechvogel/np2`, `startendeZweimal`): vorher `Alt* Bleibt* Neu`, nach Neustart `Alt* Bleibt* Neu`, Meldungen 1, Prüfliste 1, Übernehmen ergibt `Alt Bleibt* Neu*` (* = aufgestellt). Gegenprobe `np1`, eine einzige Änderung: keine Meldung.
- **Fundstelle:** `src/app/netzbetrieb.cpp:1653-1680` (jeder gemerkte Eintrag wird einzeln gegen den Stand geprüft); gemerkt in `schliesseTeamsAb`, `:2158`. Check-ins kennen dafür „letzte Buchung“ und „gesehen“ (`:1859`), Teams nicht.
- **Belegt** (ausgeführt, simuliert).
- **Herkunft:** Folge der Korrektur G-V5 (4395a41f).
- **Vorschlag:** Je Turnier und Team nur die letzte Änderung prüfen und wie bei den Check-ins festhalten, welche Bereitstellung sie schon enthielt.

#### R4-NP-2, P2: Zurückgenommene Nachmeldung wird nach älterer Fassung als fehlend gemeldet; „Nachtragen“ kehrt den letzten Stand um
- **Schritte a:** Nachmeldung am Arbeitsplatz, dann „Nachmeldung zurücknehmen“, beides bestätigt. Hauptrechner öffnet eine Sicherung von davor.
- **Schritte b:** Nachmeldung, Rücknahme, erneute Nachmeldung. Hauptrechner öffnet eine Sicherung aus der Zeit nach der ersten Nachmeldung.
- **Erwartet:** Keine Buchung fehlt, der Stand entspricht schon dem zuletzt Gewollten.
- **Tatsächlich:** a) In der Prüfliste steht nur die Nachmeldung; nachgetragen ist das Paar wieder gemeldet. b) In der Prüfliste steht nur die Rücknahme; nachgetragen verschwindet das gemeldete Paar.
- **Ausgabe** (`np2`, `nachtragen`): `zuletzt gemeldet: false … am Hauptrechner gemeldet: true` und `zuletzt gemeldet: true … am Hauptrechner gemeldet: false`. Gegenprobe ohne ältere Fassung: nichts in der Prüfliste.
- **Fundstelle:** `src/app/netzbetrieb.cpp:1900` (`stelle`: Nachmeldung und Rücknahme haben getrennte Plätze, `e.nachmeldung + 2 * e.ruecknahme`), Auswertung `:1931-1937`.
- **Belegt** (ausgeführt, simuliert).
- **Herkunft:** Lücke der Korrektur R2-CH-4 (d068c475).
- **Vorschlag:** Nachmeldung und Rücknahme desselben Paars im selben Turnier teilen sich einen Platz, es gilt die letzte.

#### R4-NP-3, P2: Nach dem Zurückstellen einer vorgehenden Uhr bietet „Wiederherstellen …“ eine ältere Sicherung als „neueste“ an
- **Schritte:** Uhr des Hauptrechners geht 3 Stunden vor, eine Sicherung entsteht. Uhr gestellt, weitergewertet, neue Sicherung. Danach ist die Veranstaltungsdatei beschädigt (Stromausfall), Startseite, „Wiederherstellen …“.
- **Erwartet:** Der zuletzt gesicherte Stand.
- **Tatsächlich:** Angeboten wird die Sicherung mit dem Zeitstempel in der Zukunft, also der ältere Stand. Der Dialog nennt sie „Neueste lesbare Sicherung“ und die Uhrzeit, aber keinen Hinweis auf neuere. Auch die Liste „Sicherungen …“ führt sie oben. Das gilt, bis die falsche Zeit erreicht ist.
- **Ausgabe** (`netzwerk-pechvogel/np4`): zuerst `20270102-011732…`, danach `20270101-221732…`, als neueste angeboten `20270102-011732…` mit dem Inhalt „ALT“.
- **Fundstelle:** `src/daten/sicherung.cpp:397-409` (sortiert nur nach der Zeit im Namen), `:383`; Dialog `src/app/auswahl.cpp:713-721`.
- **Belegt** für die Auswahl der Sicherung (ausgeführt), Dialog nur gelesen.
- **Herkunft:** Lücke der Korrektur R2-DB-2 (82cbb1f4): Die Zukunftssicherungen bleiben jetzt liegen, die Auswahl kennt sie nicht.
- **Vorschlag:** Sicherungen mit Zeit in der Zukunft hinter alle anderen sortieren und im Dialog kennzeichnen.

### protokollfuehrer

#### R4-PF-1, P2: Ein halb getippter Zettel, der nicht der erste offene ist, geht nach dem Neuöffnen unbemerkt verloren
- Schritte: Turnier mit 9 Paaren, 5 Tänzen, 5 Wertungsrichtern, Eingabe Vorgabe (Zettel für Zettel). Alt+C (Zettel A fehlt noch oder C liegt obenauf), 12 Felder tippen (6 Kreuze). Turnierfenster schließen, neu öffnen, 6-mal Kreuz tippen.
- Erwartet (`docs/eingabemasken.md`, „Fenster geschlossen und neu geöffnet“): Marke auf dem nächsten offenen Feld des angefangenen Zettels mit „Angefangener Zettel, weiter bei Nr. …“.
- Tatsächlich: Zettel A, Zeile 101, Spalte LW, keine Meldung. Die weiteren Tasten landen bei A (danach WR A = 6, WR C = 6 halb). C trägt in der Zettelleiste denselben leeren Kreis wie ein unberührter Zettel.
- Fundstelle: `src/app/ablaufseite.cpp`, `AblaufSeite::beginneErfassung` (ab :2688; wählt den ersten nicht erfassten Zettel, nicht den angefangenen).
- Beleg: belegt, eigenes Prüfprogramm gegen die fertigen Objekte mit Tastenereignissen (`protokollfuehrer/probe.cpp`, Bildschirmfoto `protokollfuehrer/wieder.png`). Ausgabe: „Fenster neu geoeffnet: Zettel 0, Zeile 0, Spalte 0, keine Meldung; WR0=6 WR2=6“.
- Herkunft: Lücke der Korrektur zu PF-1 (`docs/pruefung-2026-12-31.md`); nicht G-A15 (dort nach J/N).
- Nachgeprüft (Stand `stand/`, `protokollfuehrer/p2.cpp`, Szenarien A, B, D), belegt auch für: „Einzelkreuze nach jedem Tanz“ (Alt+C, 4 Kreuze, neu geöffnet: Wertungsrichter A, 5 weitere Kreuze landen bei A), Kreuzsummen je Wertungsrichter (C halb, neu geöffnet: die nächste Summe steht bei A) und Endrundenzettel (C mit 9 Plätzen, neu geöffnet: „4 5 6“ steht bei A in LW Zeile 1 bis 3). In keinem Fall eine Meldung (`Tanzmaske::beginne`, erster nicht fertiger Wertungsrichter).
- Vorschlag: Beim Wiederbeginn zuerst einen angefangenen (teilweise gefüllten, nicht erfassten) Zettel wählen oder ihn in Leiste und Standzeile nennen.

### skating-experte

#### R4-SE-1, P1: Gemeinsame Landesmeisterschaft: Disqualifiziertes Paar hinter einem Paar verschiebt dessen Platz im eigenen Landesverband

- Schritte: LM Hauptgruppe A, direkte Endrunde, ein Tanz, drei Wertungsrichter einig. Nr. 1 (Süd) 1., Nr. 2 bis 5 (Nord) 2. bis 5., Nr. 6 (Süd) 6. Nach dem Tanz Nr. 1 und Nr. 5 disqualifizieren.
- Erwartet (von Hand): Im Norden ist Nr. 2 Erster, Nr. 3 Zweiter, Nr. 4 Dritter. Der frei bleibende Platz 1 gehört Süd, der von Nr. 5 liegt dahinter. Nr. 4 darf durch Beschluss aufsteigen (A-Klasse, Plätze 1 bis 3).
- Tatsächlich: `beschlussplatz` liefert 2., 3., 4. Nr. 4 wird abgelehnt: „zulässig sind dort nur die Plätze 1 bis 3“. Mit nur einer der beiden Disqualifikationen stimmt es (1., 2., 3.).
- Ursache: Die Lücken im Gesamtergebnis vor dem Paar werden mit der Zahl aller Disqualifizierten des eigenen Landesverbands verrechnet, auch wenn diese hinter dem Paar stehen.
- Fundstelle: `src/kern/beschluss.cpp:282` (`beschlussplatz`)
- Belegt: `ltv.cpp`. Im Zufallslauf `turnier.cpp` traf es 1.699 Paare in 8.715 Meisterschaften mit mehreren Landesverbänden (dort sind Disqualifikationen absichtlich häufig).
- Herkunft: neu (übersehen). Lücke der Korrektur BC3-1: Seitdem nennt `Ergebniszeile::freierPlatz` den frei gebliebenen Platz genau, `beschlussplatz` benutzt ihn nicht.
- Warum P2: braucht zwei Disqualifikationen in einer gemeinsamen LM; das Turnierergebnis stimmt, falsch sind nur Ablehnung und angezeigter Platz im Landesverband.
- Vorschlag: eigene Disqualifizierte nur mitzählen, wenn ihr `freierPlatz` vor dem Platz des Paares liegt. Test: obiger Fall in `tst_beschluss::gemeinsameLandesmeisterschaft`.

#### R4-SE-2, P3: Meisterschafts-Stichrunde mit teilweisem Gleichstand verfällt weiter, wenn ein Nichtberechtigter disqualifiziert wird

- Schritte: LM, 11 Paare, 8 berechtigte Plätze. Nr. 7 bis 10 mit gleicher Kreuzsumme auf 7. bis 10., zwei Plätze frei. Stichrunde, zwei Tänze, drei Wertungsrichter einig: LW 7-8-9-10, TG 7-9-8-10. Ergebnis: Nr. 7 berechtigt, Nr. 8 und 9 weiter geteilt um den letzten Platz, Nr. 10 Letzter. Danach Nr. 10 disqualifizieren.
- Erwartet nach der Annahme zu BC3-3 (Kommentar an `meisterschaftGiltWeiter`: Wird nur ein Nichtberechtigter disqualifiziert, „gilt die getanzte Reihung für die übrigen weiter“): Nr. 7 bleibt berechtigt, Nr. 8 und 9 bleiben geteilt.
- Tatsächlich: überholt, „passt nicht mehr zum Ergebnis und zählt nicht“, niemand berechtigt. Nach dem Entfernen stehen Nr. 7, 8 und 9 wieder zur Stichrunde an, Nr. 7 müsste den gewonnenen Platz noch einmal ertanzen. Wird stattdessen das unbeteiligte Paar Nr. 11 disqualifiziert, gilt die Stichrunde weiter.
- Fundstelle: `src/kern/stichrunde.cpp:415` (`!a.ergebnis.weiterGeteilt.empty()` bricht ab)
- Belegt: `weiter.cpp`; in `meister.cpp` 17 von 2.273 Fällen, in denen ein Nichtberechtigter disqualifiziert wurde.
- Herkunft: Lücke der Korrektur BC3-3. Die TSO schweigt; gemessen ist nur an der eigenen Annahme des Programms.
- Vorschlag: den Abbruch nur anwenden, wenn der Disqualifizierte selbst zu den weiter Geteilten gehört, oder die Ausnahme in der Annahme nennen.

#### R4-SE-3, P3: Hinweis zur Kreuzvorgabe und Schnitt zählen die Hälfte nach 6.5.4.1 verschieden

- Schritte: OT, Vorrunde mit 13 Paaren, Kreuzvorgabe 6, kein Gleichstand. Nr. 13 als „Aufgabe“ ab dem ersten Tanz vermerken.
- Erwartet: beide Stellen nehmen dieselbe Paarzahl.
- Tatsächlich: `kreuzvorgabeHinweis` sagt „Weniger als die Hälfte der 13 Paare der Runde (TSO F I 6.5.4.1)“, die Schnittanalyse derselben Runde führt die Endrunde mit 6 als Pflicht (sie rechnet mit 12). Ebenso bei „Verletzung“ ab dem ersten Tanz und bei Disqualifikation ab jedem Tanz. Aufgabe erst ab dem zweiten Tanz: beide zählen 13, 6 ist unzulässig.
- Regel: Nach der Festlegung in `nieGestartet` (`src/kern/rundenablauf.cpp:687`) ist die Aufgabe ab dem ersten Tanz ein Start. Danach wären 13 Paare gestartet und 6 zu wenig. Ob 6.5.4.1 die gestarteten oder die verbliebenen Paare meint, ist hier nicht am Wortlaut geprüft: Unsicherheit, kein nachgewiesener falscher Schnitt.
- Fundstelle: `src/kern/auswertung.cpp:582` (`gestarteteDerRunde`) gegen `src/kern/qualifikation.cpp:267` (`reihenfolge.size() - abwesend`)
- Belegt: `weiter.cpp` im Kern; die Anzeige in `src/app/ablaufseite.cpp:4665` nur gelesen.
- Herkunft: Lücke der neuen Korrektur, die den Hinweis eingeführt hat.
- Vorschlag: die Paarzahl an einer Stelle bestimmen und in beiden verwenden.

### testqualitaet

#### R4-TQ-2, P2: Erinnerung ans erneute WDSF-Hochladen ist für Disqualifikation und Rückzug ungetestet
- Schritte: In `ergebnisAbdruck` die Ausfälle weglassen, Tests laufen lassen.
- Erwartet: ein Test wird rot. Tatsächlich: 11 Testprogramme (darunter `tst_wdsf`, `tst_auswertung`) und Selbsttest-Teil `wdsf` grün.
- Fundstelle: `src/kern/auswertung.cpp:1040`; der Test `src/wdsf/tst_wdsf.cpp:3476` ändert nur eine Wertung.
- Belegt. Gegenprobe: um eine Disqualifikation nach dem Hochladen ergänzt, wird der Test mit dem Fehler rot und ohne ihn grün.
- Herkunft: Lücke der Korrektur R2-WS-3. Ergänzt R4-WS-1 (dort fehlen andere Felder im Abdruck wirklich).
- Vorschlag: Diese Prüfung in `uploadErinnerungNachKorrektur` aufnehmen.

#### R4-TQ-3, P2: Ummeldung in der ESV nach Turnierbeginn ist ungetestet
- Schritte: In `aktualisiereAusEsv` bei der Ummeldung zwischen gemeinsam getanzten Turnieren die Bedingung „noch nicht gestartet“ entfernen.
- Erwartet: rot. Tatsächlich: `tst_esvclient`, `tst_esv`, `tst_kombimeldungen` und Selbsttest-Teil `esv` grün. Im laufenden Turnier wechselte das Paar damit still das Ursprungsturnier.
- Fundstelle: `src/esv/esvimport.cpp:963`; der Test `src/druck/tst_kombimeldungen.cpp:262` prüft nur vor dem Beginn.
- Belegt. Gegenprobe: Mit begonnenem Turnier wird der Test bei dem Fehler rot, sonst grün.
- Herkunft: Lücke der Korrektur ESV-2.
- Vorschlag: Den Fall zusätzlich mit begonnenem führendem Turnier prüfen.

#### R4-TQ-4, P2: Bar, Überweisung und Sonstige je Tag und je Kasse prüft kein Test
- Schritte: Die Aufteilung nach Zahlart für „je Tag“ und „je Kasse“ weglassen; diese Spalten der Startgeldliste stehen dann auf null, die Summe stimmt.
- Erwartet: rot. Tatsächlich: `tst_startgeld`, `tst_druck`, `tst_kombimeldungen`, `tst_checkin`, `tst_startgeldzuweisung` und Selbsttest-Teil `checkin` grün.
- Fundstelle: `src/kern/startgeld.cpp:137`, Ausgabe `src/druck/startgeldlisten.cpp:304`; `summenJeTagKasseVerein` prüft nur `bezahlt`.
- Belegt. Herkunft: Lücke der Korrektur R2-KW-4. Mit der Spalte „bar“ gleicht die Kasse ihr Bargeld ab.
- Vorschlag: Im Test je Kasse eine Bar- und eine Überweisungsbuchung anlegen und beide Spalten vergleichen.

#### R4-TQ-5, P2: Verlorene Rücknahme einer Nachmeldung nach Öffnen einer älteren Fassung ist ungetestet
- Schritte: In `pruefeBestaetigteCheckins` die Prüfung für `ruecknahme` abschalten.
- Erwartet: rot. Tatsächlich: `tst_netzbetrieb` grün. Öffnet der Hauptrechner eine ältere Fassung, bliebe das Paar unbemerkt gemeldet.
- Fundstelle: `src/app/netzbetrieb.cpp:1937`.
- Belegt, dass der Fehler unbemerkt bleibt; die Folge ist nur gelesen. Herkunft: Lücke der Korrektur R2-CH-4.
- Vorschlag: Den Fall wie bei bestätigten Zahlungen mit einer älteren Fassung am Hauptrechner prüfen.

#### R4-TQ-6, P2: Abgebrochenes WDSF-Hochladen wird über das Fenster nicht geprüft
- Schritte: In `Hauptfenster` nach dem Hochladen immer „vollständig“ merken.
- Erwartet: rot. Tatsächlich: Selbsttest-Teil `wdsf` grün. Er klickt nur den gelungenen Fall; den Merker „offen“ prüft `tst_wdsf` nur über die Funktion.
- Fundstelle: `src/app/hauptfenster.cpp:3979`, Test `src/app/wdsfselbsttest.cpp:1441`.
- Belegt. Herkunft: Lücke der Korrektur R2-WS-3, gleiche Art wie R2-TQ-7.
- Vorschlag: Im Selbsttest einen zweiten Lauf mit Serverfehler ergänzen, der Merker muss „offen“ sein.

#### R4-TQ-7, P3: Weitere unbemerkte Fehler in neuen Korrekturen
Belegt ist, dass die Tests grün bleiben; die Folgen sind gelesen.
- Lift-Mehrheit: Ein Rückzug zählt als Disqualifikation, der Hinweis entfällt (`src/kern/auswertung.cpp:1132`, BC3-2).
- Kreuzvorgabe unter der Hälfte: Gesetzte der nächsten Runde zählen nicht mit, falscher Hinweis (`src/kern/auswertung.cpp:585`, UX3-5).
- ESV-Abgleich nennt einen geänderten Beisitzer nicht (`src/esv/esvimport.cpp:539`, R2-ESV-9).
- Zugangsdaten in „Grund laut ESV“ würden nicht verdeckt, falls die ESV sie zurückschickt (`src/esv/esvclient.cpp:329`, R2-ESV-6).
- Wiederherstellen: Disqualifikation wegen Trickbegrenzung fehlt in der Verlustliste (`src/daten/sicherung.cpp:486`, R2-BC-5).
- Ausfall in der Stichrunde: Der Wertungsrichter bleibt in seiner Gruppe stehen (`src/kern/ablauf.cpp:1400`, BC3-4).
- Pflichtaufstieg des Partnerturniers fehlt im gemeinsamen Rahmen (`src/kern/beschluss.cpp:197`, R3-DTV-3); betrifft nur den Hinweistext, Lage kaum zu erwarten.
- Vorschlag: Je Punkt eine Prüfung im vorhandenen Test ergänzen.

#### R4-TQ-1, P3: Selbsttest stürzt ab, wenn der Assistent seinen Zugang nicht öffnen kann
- Schritte: `TANZTURNIER_SELBSTTEST_TEIL=assistent` mit langem Heimordner (siehe oben).
- Erwartet: Fehler gemeldet, übrige Prüfungen laufen weiter. Tatsächlich: 4 Fehler, dann Rückgabe 139 (Absturz). Im ganzen Selbsttest fehlen damit alle Teile nach dem Assistenten.
- Fundstelle: vermutlich `src/app/assistentselbsttest.cpp:1170`, dort wird ohne Verbindung auf `da.last()` zugegriffen (gelesen). Der Absturz ist belegt.
- Herkunft: neu.
- Vorschlag: Den Block nach fehlgeschlagener Verbindung verlassen und die Pfadlänge in der Meldung nennen.

#### R4-TQ-8, P3: Eine Prüfung ist immer wahr
- `QVERIFY(vorlagen.count("%1 Paare") == 0 || true);` in `tests/tst_ablaufplan.cpp:456`. Gelesen, eindeutig. Herkunft: neu gefunden, Zeile vom 23.12.2026.
- Vorschlag: `|| true` entfernen oder die Zeile löschen.

### turnierleiter

#### R4-TL-1, P3: "Turnierleitung kopieren" ersetzt im Zielturnier eingetragene Personen, ohne sie zu zeigen
- Schritte: Turnierseite, Reiter "Turnierleitung", "In andere Turniere kopieren …"; Zielturnier ankreuzen, in dem schon ein anderer Turnierleiter oder Beisitzer steht; "Kopieren".
- Erwartet: Die Liste nennt, wo schon jemand eingetragen ist, oder es wird vor dem Ersetzen gefragt.
- Tatsächlich: Die Liste zeigt nur den Turniertitel (und "hat begonnen"); abweichende Einträge werden überschrieben, beim Beisitzer die ganze Liste. Begonnene Turniere sind richtig gesperrt.
- Fundstelle: src/app/seiten.cpp:2277-2290, src/kern/personalplan.cpp:816-836
- vermutet (gelesen, nicht ausgeführt); nach dem Kopieren folgt auch keine Meldung (seiten.cpp, accepted-Handler des Kopierdialogs)
- Herkunft: neu (Commit 666a3fd7)
- Vorschlag: Je Zielturnier den bisherigen Namen dazuschreiben.

#### R4-TL-2, P3: Hinweis "Als abgemeldet vermerkt (Wertungsrichter)" nennt keinen nächsten Schritt
- Schritte: Wertungsrichter beim Check-in als abgemeldet vermerken; im Turnierablauf Schritt Prüfung, Check-in oder Rundenermittlung ansehen.
- Erwartet: Der Hinweis sagt, was zu tun ist (Ersatz eintragen bzw. "Sonderfall …", "Wertungsrichter: Ausfall / Tausch …").
- Tatsächlich: Nur "Als abgemeldet vermerkt (Wertungsrichter): Kennung Name." Dass Ersatz nötig ist, steht nur im Kommentar des Quelltexts.
- Fundstelle: src/kern/checkin.cpp:729-758, eingebunden in src/kern/ablauf.cpp (wrAnwesenheitsHinweis)
- Wortlaut belegt durch Quelltext und tests/tst_checkin.cpp:499-501 (Test nicht ausgeführt); ob die Oberfläche daneben einen Weg anbietet, ist nicht gesehen: vermutet
- Herkunft: Lücke der Korrektur R2-GV-2
- Vorschlag: Einen Satz mit dem Bedienweg anhängen.

#### R4-TL-3, P2: Wechsel des Wertungssystems im Finale verwirft eine vorhandene Startfolge ohne Rückfrage
- Schritte: WDSF-Finale mit absoluter Wertung (AJS), Schritt Rundenermittlung; auslosen; danach das Auswahlfeld für das Wertungssystem auf Kreuze/Skating stellen (oder umgekehrt von Skating auf AJS).
- Erwartet: Rückfrage wie bei "Solotänze" und "Tanz weglassen" ("Die Startfolge entfällt ... Wirklich ändern?").
- Tatsächlich: Auslosung und eigene Tanzfolge werden geleert; es gibt nur den Vermerk "Runde auf Kreuze/Skating zurückgestellt", keine Frage. Zurückstellen bringt die Startfolge nicht wieder; neu auslosen ergibt eine andere, gedruckte Listen stimmen nicht mehr.
- Fundstelle: src/app/ablaufseite.cpp:4973-4995 (kein frage), src/kern/ajs.cpp:871 (AJS nach Kreuze) und :818 (nach AJS)
- belegt für den Kern: Probe turnierleiter/probe.cpp, Endrunde AJS mit ausgeloster Folge, stelleRundeAufKreuzeUm: "vorher Auslosung=1 / umgestellt=1 nachher Auslosung=0". Der Bedienweg (welche Turnierform beide Systeme im Finale anbietet) ist nur gelesen: vermutet
- Herkunft: in den Dokumenten der Runden 1 bis 3 nicht gefunden; kein Fund einer Korrektur
- Vorschlag: Bei vorhandener Auslosung vor dem Wechsel fragen.

### tv-grafik

#### R4-TV-1, P2: Zeitplan, „Als Nächstes“, Eröffnung und Pausentafel nennen bei gemeinsam getanzten Turnieren nur eine Klasse
- **Schritte:** „Junioren II B Standard“ (führend) und „Jugend B Standard“ gemeinsam, Zeitplan veröffentlicht, noch keine Runde; führendes Turnier wählen.
- **Erwartet:** „Junioren II / Jugend B Standard“ wie in „Tanz“, „Qualifizierte“ und der Ansage der Automatik.
- **Tatsächlich:** „Als Nächstes“: `14:00 | Junioren II B Standard`. „Zeitplan“: dreimal nur `Junioren II B Standard` (Vorrunde, Endrunde, Siegerehrung), Jugend fehlt ganz, weil Partnerturniere nicht eigens eingeplant werden (`src/kern/zeitplan.cpp:367`; zweiter Aufruf von `planeTurnierEin` = false). „Eröffnung“: nur Junioren II. Vorschlagsliste der Pausentafel: `Junioren II B Standard · Endrunde`. Auch die Automatik sendet „Als Nächstes“ so, ohne Bediener. Paare und Zuschauer der Jugend erfahren nicht, dass ihre Klasse dran ist.
- **Fundstelle:** `src/app/videoszene.cpp:934`, `src/app/videoszene.cpp:1355`, `src/app/videofenster.cpp:1662`. Gelesen, nicht ausgeführt: Platzhalter `{turnier}` der stehenden Tafel in eigenen Vorlagen, `src/app/videofenster.cpp:2793`.
- **Belegt:** ausgeführt.
- **Herkunft:** Lücke der Korrektur TV3-1 (ab6e57b2).
- **Vorschlag (klein):** An diesen Stellen `videoKlassenName` statt `videoTurnierName`, in der Pausenliste nur für die Einträge mit Runde.

#### R4-TV-2, P3: Nach dem Wechsel zum nächsten Solotanz steht das letzte Paar des vorigen Tanzes in der Auswahl
- **Schritte:** Endrunde mit Solotänzen Samba (Folge 3, 1, 2, 4, 6, 5) und Rumba (6, 2, 5, 1, 3, 4). „Paar“ bis zum Ende der Samba blättern, dann Tanz weiter, dann Paar weiter.
- **Erwartet:** Nach dem Tanzwechsel Nr. 6, die in der Rumba beginnt; danach Nr. 2. Die Gruppe springt beim Tanzwechsel auch auf 1.
- **Tatsächlich:** Nach dem Tanzwechsel bleibt Nr. 5 gewählt, „nächstes Paar“ führt zu Nr. 1. Nr. 6 und Nr. 2 sind übersprungen.
- **Fundstelle:** `src/app/videofenster.cpp:1147-1156`, `:1736` (`waehleNachDaten(m_paar, altPaar, 0)`).
- **Belegt:** ausgeführt.
- **Herkunft:** Lücke der Korrektur TV3-3 (05834de6).
- **Vorschlag (klein):** Beim Wechsel in einen Solotanz das erste Paar der Folge wählen, solange „Paar“ nicht auf Sendung ist.

#### R4-TV-3, P3: „47.–48. D“ wird in allen vier WDSF-Sätzen abgeschnitten
- **Schritte:** „Ergebnis“ mit dem Platzfeld „47.–48. D“ zeichnen (zwei Disqualifizierte in einer Runde teilen die letzten Plätze).
- **Erwartet:** Ganzer Text wie im DTV-Satz.
- **Tatsächlich:** Die Kürzungsmeldung nennt „47.–48. D“ für `wdsf-world-european`, `-grandslam`, `-open` und `-pd`; im Bild fehlt das Ende samt „D“. „47.–48.“, „48. D“, „101. D“ und „8.–9. D“ passen. Dass zwei Disqualifizierte einen Bereich mit „D“ bekommen, ist ausgeführt („8.–9. D“); der zweistellige Bereich wurde von Hand in die Szene gesetzt.
- **Fundstelle:** `src/app/videoszene.cpp:263`, Platzfeld in `src/app/assets/videosaetze/erzeugen.py`.
- **Belegt:** ausgeführt, mit dem genannten Eingriff.
- **Herkunft:** Folge der Korrektur R2-AG-5.
- **Vorschlag (klein):** In den WDSF-Sätzen den Platz ohne Punkte setzen („47–48 D“) oder das Feld enger schreiben lassen.

#### R4-TV-4, P3: „Paar“ zeigt bei Meisterschaften schon vor dem Start die Startnummer
- **Schritte:** Turnierform DM, noch keine Runde (`startnummernVerdeckt` = 1), „Paar“ für Nr. 3 wählen.
- **Erwartet:** Name und Verein ohne Nummer, wie auf Webseite, Saalmonitor, im Feed und in den TV-Dateien.
- **Tatsächlich:** Die Bauchbinde zeigt die 3. Es braucht einen Handgriff des Bedieners; die Automatik sendet „Paar“ hier nicht.
- **Fundstelle:** `src/app/videoszene.cpp` (kein Aufruf von `startnummernVerdeckt` in `src/app/video*.cpp`), Regel in `src/kern/kombiniert.cpp:191`.
- **Belegt:** ausgeführt. Ob die TSO auch die Übertragung meint, habe ich nicht nachgelesen.
- **Herkunft:** Lücke der Korrektur R2-DTV-1.
- **Vorschlag (klein):** Kennung leer lassen, solange `startnummernVerdeckt` gilt.

### ux-turnierpraktiker

#### R4-UX-1, P2: Nach der Endrunde lässt sich nicht disqualifizieren, der Weg dorthin steht nirgends
- Schritte: Endrunde auswerten, im Schritt „Endrundenergebnis“ oder „Turnierende“ das Menü „Sonderfall …“ öffnen.
- Erwartet: „Ausfall / Disqualifikation …“ wie in der Qualifikation, mit „nach der Runde“ vorgewählt.
- Tatsächlich: Der Eintrag ist nur in „Wertungen erfassen“ und „Qualifikation“ sichtbar. Man muss selbst darauf kommen, mit „‹ Zurück“ zur Wertung zu gehen. Die Hilfe sagt nur, der Eintrag stehe „während der Wertung“, und „Fehlt einer, sind Sie im falschen Schritt“.
- Fundstelle: `src/app/ablaufseite.cpp:3021` (`m_ausfallPaar->setVisible(wertung || quali)`), `docs/hilfe-turniertag.md:212`
- vermutet (nur gelesen, Bedingung eindeutig)
- Herkunft: Lücke der Korrektur R2-UX-3
- Vorschlag: Eintrag auch in „Endrundenergebnis“ zeigen, wenigstens mit Weg-Hinweis wie beim Rückzug.

#### R4-UX-2, P3: In der Qualifikation eingetragene Disqualifikation ist dort nicht zurückzunehmen
- Schritte: Qualifikation, „Ausfall / Disqualifikation …“, falsches Paar vermerken.
- Erwartet: Rücknahme an derselben Stelle oder ein Hinweis darauf.
- Tatsächlich: Liste der Vermerke und „Vermerk entfernen …“ gibt es nur auf der Seite „Wertungen erfassen“.
- Fundstelle: `src/app/ablaufseite.cpp:1614`, `:5854`
- vermutet (nur gelesen)
- Herkunft: Folge der Korrektur R2-UX-3
- Vorschlag: Im Menü der Qualifikation „Vermerk entfernen …“ anbieten, sobald es einen gibt.

#### R4-UX-3, P3: Zwei gleich beschriftete Knöpfe „Alle offenen anwesend“ im Check-in, nur einer fragt nach
- Schritte: Turnierfenster, Schritt „Check-in“, solange Wertungsrichter offen sind.
- Erwartet: Beschriftung nennt, wen sie betrifft; gleiches Verhalten.
- Tatsächlich: Der obere gilt den Wertungsrichtern und bucht sofort, für den ganzen Turniertag und alle ihre Turniere (steht nur im Tooltip). Der untere gilt den Paaren und fragt mit Anzahl nach. Zurück geht es bei den Wertungsrichtern nur einzeln.
- Fundstelle: `src/app/checkin.cpp:1401`, `src/app/ablaufseite.cpp:1042` und `:1068`; Bild `ux-turnierpraktiker/st/oberflaeche-ablauf-14-checkin-teilweise.png`
- Beschriftung belegt (Bild), fehlende Rückfrage gelesen
- Herkunft: Folge der neuen Wertungsrichterliste im Ablauf (Rückmeldung 2027-01-01)
- Vorschlag: „Alle Wertungsrichter anwesend“ und „Alle Paare anwesend“ beschriften.

#### R4-UX-4, P3: Frage nach dem gedruckten Zettel erscheint auch bei rein digitaler Wertung
- Schritte: Kreuzrunde mit Digis, ein Paar nicht angetreten, auf „Erfassung“ umschalten, um einen Zettel zu berichtigen.
- Erwartet: keine Frage nach Papier, oder nur für Wertungsrichter ohne Digi.
- Tatsächlich: „Steht Nr. 105 auf dem gedruckten Zettel?“ steht oben, und Kreuztasten werden bis zur Antwort abgelehnt. Geprüft werden Rundenart und Maske, nicht ob digital abgegeben wurde oder alle Zettel schon übernommen sind. In der Ansicht „Digis“ stört es nicht.
- Fundstelle: `src/app/ablaufseite.cpp:5961` ff. (`papierfrage`), `:6111` ff. (`zeigePapierwahl`)
- vermutet (nur gelesen)
- Herkunft: Folge der Papierfrage (G-A7 bis G-A9)
- Vorschlag: Nicht fragen, solange der gewählte Zettel digital abgegeben ist.

#### R4-UX-5, P3: J, N und F8 fehlen in „Hilfe → Tastenkürzel“ und hinter „?“
- Erwartet: Alle Tasten der Zettelerfassung stehen in der Liste.
- Tatsächlich: Sie stehen nur in der Frage- und Hinweiszeile und in der Hilfe zum Turniertag.
- Fundstelle: `src/app/hauptfenster.cpp:4760` ff., `src/app/ablaufseite.cpp:412` ff.
- vermutet (nur gelesen)
- Herkunft: Lücke der Papierfrage
- Vorschlag: Eine Zeile „J, N, F8“ ergänzen.

#### R4-UX-6, P3: Kurzanleitung und Hilfe beschreiben nicht, was auf dem Bildschirm steht
- Tatsächlich: Die Kurzanleitung verweist auf den „Kasten Nächster Schritt“; eine solche Beschriftung gibt es im Turnierfenster nicht (Statuszeile und Knopf unten rechts). `hilfe-turniertag.md` kennt „Vorkommnis notieren …“, „Nur offene“, „Nachmeldung zurücknehmen“ und die Disqualifikation in der Qualifikation nicht.
- Fundstelle: `src/app/hauptfenster.cpp:4749`, `docs/hilfe-turniertag.md:51` ff. und `:212`
- vermutet (Textsuche ohne Treffer)
- Herkunft: Kurzanleitung schon älter; Hilfe Lücke von R2-UX-2, R2-UX-3, R2-UX-8
- Vorschlag: „der blaue Knopf unten rechts“ schreiben, vier Sätze in der Hilfe ergänzen.

#### R4-UX-7, P3: Derselbe Stand heißt auf einer Seite „Zettel“ und „Bögen“
- Tatsächlich: Oben „5 von 5 Zettel erfasst“, darunter „Digis · 5 von 5 Bögen“ und „5 von 5 Bögen erfasst“. Die eigene Gestaltungsregel verlangt ein Wort je Zustand.
- Fundstelle: `src/app/digiseite.cpp:814`, `:1213`; Bild `ux-turnierpraktiker/st/oberflaeche-digis.png`
- belegt (Bild)
- Herkunft: neu
- Vorschlag: Im Stand überall „Zettel“; „Wertungsbogen“ nur für den Ausdruck.

### vereins-admin

#### R4-VA-1, P2: Unter Windows heben sich die beiden Wachhalter gegenseitig auf, der Turnierrechner kann trotz verbundener Tablets einschlafen
- Schritte: Digitale Wertung läuft (Tablets verbunden), Videoausgabe wird geöffnet und später geschlossen. Oder umgekehrt: Videoausgabe läuft, dann verbindet sich das erste Tablet.
- Erwartet: Rechner bleibt wach, solange Tablets/Arbeitsplätze verbunden sind; Bildschirm bleibt an, solange die Videoausgabe läuft.
- Tatsächlich (aus dem Code): `SetThreadExecutionState` gilt je Thread, jeder Aufruf mit `ES_CONTINUOUS` ersetzt den vorherigen Zustand. Beide Wachhalter laufen im GUI-Thread. Der Destruktor ruft `SetThreadExecutionState(ES_CONTINUOUS)` und löscht damit auch die Anforderung des anderen. Nach dem Schließen der Videoausgabe setzt `Wachbedarf::pruefe` nichts neu (`m_wach` ist noch belegt): Standby nach Windows-Zeitgrenze, Tablets verlieren den Server. Umgekehrt nimmt der `Wachbedarf` (nur `ES_SYSTEM_REQUIRED`) der laufenden Videoausgabe die Bildschirmanforderung.
- Fundstelle: `src/app/wachhalten.cpp:25-31`, `:84-90`; `src/app/videofenster.cpp:3491`; `src/app/hauptfenster.cpp:566`
- Beleg: vermutet (gelesen; Windows hier nicht ausführbar; Microsoft-Dokumentation nachgeschlagen: die Angabe gilt für „the thread“, ein Zustand mit `ES_CONTINUOUS` bleibt bis zum nächsten Aufruf mit `ES_CONTINUOUS`; dass nicht gezählt wird, ist daraus geschlossen). macOS und Linux nicht betroffen (eigene Anforderung je Objekt).
- Herkunft: Folge der Korrektur D3-1 (bc60df7a, zweiter Nutzer des Wachhalters); D3-1 selbst ist als behoben geführt, dieser Konflikt steht in keinem Bekannt-Dokument.
- Vorschlag: Unter Windows die Anforderungen zählen (ein gemeinsamer Zustand, bei jedem Anlegen/Freigeben die Vereinigung setzen); Test über eine ersetzbare Funktion statt `SetThreadExecutionState`.

#### R4-VA-2, P3: Bleibt beim Windows-Update ein zweites Fenster (Check-in) offen, verschwindet das Programm ohne Meldung
- Schritte: Am selben Rechner Hauptfenster und „Tanzturnier Check-in“ offen; im Hauptfenster „Jetzt aktualisieren“. Nachgestellt: Windows-Updateskript mit `pwsh` und Attrappen für `Get-Process`, `Start-Process`, `New-Object`; Wartezeit von 60 auf 2 s verkürzt.
- Erwartet: Meldung „Update nicht installiert, bitte alle Fenster schließen“ (oder Neustart der alten Version mit Hinweis), Download bleibt erhalten.
- Tatsächlich: Hauptfenster ist beendet, nach 60 s passiert nichts: kein Installer, keine Meldung, kein Neustart; der Ordner mit dem heruntergeladenen Installer wird gelöscht. Ausgabe nur „Skript beendet“, danach fehlt `tanzturnier-update-abc`.
- Fundstelle: `src/update/installation.cpp:83` und `:95` (`kWindowsSkript`); `starteTausch` (`:261-283`) und `src/app/updateanbindung.cpp:509-531` prüfen vorher nicht auf ein zweites Exemplar (`if (-not $offen.Count)` um die Meldung; Löschen des Download-Ordners ohne diese Bedingung)
- Beleg: belegt am nachgestellten Skript (nicht auf Windows).
- Herkunft: Lücke der Korrektur R2-VA-2 (597aec85); das Verhalten bei offenem zweitem Fenster bestand schon vorher.
- Vorschlag: Im Zweig „läuft noch“ eine Meldung zeigen und den Download behalten; Test in `tst_update` am Skripttext oder mit `pwsh`.

### versionswechsel

#### R4-VW-1, P2: Älterer Stand löscht beim Speichern still `esvWettbewerbsart`, `abmeldungAusEsv`, `esvAngenommen`, `wdsfHochgeladen`
- Schritte: `dateiformat/beispiele/einzelturnier.json` um die vier Felder ergänzt, mit dem aktuellen Stand geladen und gespeichert (Format 8 wegen `dqPlatzFrei` im Beispiel), dann mit dem aus `git archive 3df265a src/kern src/daten src/texte` gebauten Lader geöffnet und gespeichert, danach wieder aktuell geöffnet.
- Erwartet: Der ältere Stand lehnt ab (neue Formatnummer) oder behält die Felder.
- Tatsächlich: Er öffnet ohne Meldung und speichert ohne alle vier Felder; sie bleiben weg. Ausgabe: `e_neu.json format 8 {esvAngenommen, wdsfHochgeladen, esvWettbewerbsart, abmeldungAusEsv}` / `e_alt.json format 3 {}` / `e_wieder.json format 8 {}`. Die Formatwahl in `nachJson` berücksichtigt keines der vier Felder.
- Folgen (gelesen): Solo/Duo Standard/Latein geht als „Solo“/„Duo“ statt der ESV-Kennung an die ESV (`src/esv/esvimport.cpp:1101-1107`); eine in der ESV zurückgenommene Abmeldung kommt nicht mehr an (`src/esv/esvimport.cpp:1010`); ohne `wdsfHochgeladen` entfällt der Punkt „Ergebnis … vor einer Änderung zur WDSF hochgeladen“ (`src/kern/auswertung.cpp:1155`, `src/kern/abschluss.cpp:114`), ohne `esvAngenommen` heißt es nur noch „Datei erstellt“ (`src/kern/abschluss.cpp:151`).
- Fundstelle: `src/daten/speicher.cpp:1987` (Formatwahl), `src/daten/speicher.h:36-37` (Regel).
- belegt (Rundlauf ausgeführt); Folgen vermutet (gelesen). Im Netz sind die Felder geschützt: Protokoll 11 und 12 wurden dafür vergeben (`src/netz/protokoll.h:39-45`).
- Herkunft: neue Fälle des bekannten R2-VW-2 (P3, `docs/pruefung-2026-12-31-runde-2.md:657`); Lücke der Korrekturen R2-ESV-8, R2-WS-3, ESV-1 und der Solo/Duo-Kennung. Neue Erkenntnis: Die festgehaltene Regel erlaubt additive Felder nur, „solange ein älterer Stand sie gefahrlos übergehen kann“ (`speicher.h:36-37`); das trifft hier nicht zu. P1 als stiller Verlust (gleiche Mechanik wie R3-VW-1), eintretend nur beim Rückweg auf einen älteren Stand.
- Vorschlag: Bei gesetzten Feldern eine neue Formatnummer 10 schreiben; 9 genügt nicht, weil Zwischenstände (z. B. 48e44eec) Format 9 lesen und `esvWettbewerbsart` noch nicht kennen.

#### R4-VW-2, P3: `docs/updates.md` nennt Netzprotokoll 9 und kein Dateiformat 9
- Schritte: „Was sich mit der Version ändert“ lesen.
- Erwartet: Protokoll 12 und Format 9 (Diamond Cup).
- Tatsächlich: „seit dem 1.1.2027 Nummer 9“, die Formatliste endet bei 8. Code: `kProtokollVersion = 12`, `kFormatZielzahl = 9`.
- Fundstelle: `docs/updates.md:124-125`. belegt (mit dem Code verglichen).
- Herkunft: neu; gleiche Art wie R3-VW-2.
- Vorschlag: Beide Zeilen nachziehen.

### video-laie

#### R4-VL-1, P3: Nach „In einzelne Teile zerlegen“ fährt das Paar anders herein, die Logofläche steht kurz losgelöst neben dem Balken
- Schritte: Neue Vorlage, Logo laden, Einblendung „Paar“. Schieber unter dem Bild etwa auf ein Drittel. Dann „In einzelne Teile zerlegen“, sonst nichts ändern, Schieber auf dieselbe Stelle.
- Erwartet: derselbe Ablauf wie vorher; zerlegt wird nur, um Teile ändern zu können.
- Tatsächlich: Vorher ist die Startnummer schon da und noch keine Logofläche zu sehen (q/0041). Nachher fehlt die Startnummer noch, und die weiße Logofläche steht mit Lücke rechts neben dem noch wachsenden Balken (q/0045). Mit Namensgröße 80 ebenso (q/0051, p/0054). Das Endbild stimmt.
- Fundstelle: Vorlageneditor, Einblendung „Paar“; Quelltext auftragsgemäß nicht gelesen.
- belegt (ausgeführt, im Editor; der Ablauf in der Probe wurde nicht Bild für Bild verglichen).
- Herkunft: neu, in den bekannten Listen nicht gefunden.
- Vorschlag: Beim Zerlegen die Zeiten der mitgelieferten Einblendung übernehmen und die Logofläche erst zeigen, wenn der Balken sie erreicht.

### wdsf-chairperson

#### R4-WC-2, P2: In mehreren Listen fehlt bei WDSF-Turnieren das Land
- **Schritte:** Veranstaltung nur mit WDSF-Turnieren, Paare und Offizielle mit Nation, ohne Verein und Landesverband; alle Listen englisch erzeugen.
- **Erwartet:** Land wie in Startliste, Ergebnisliste und Siegerehrung.
- **Tatsächlich:**
  - „Complete start list“ und „Officials“: Spalten „Club“ und „Regional association“, beide leer, kein Land.
  - „Qualification overview“: Spalte „Club“ leer, kein Land.
  - „Corrected start list“, Abschnitt „Not starting“: Spalte „Club“ leer, kein Land.
- **Fundstelle:** `src/druck/unterlagen.cpp:744,780` (Qualifikationsübersicht), `src/druck/listen.cpp:2248-2263` (Nicht startend), `src/druck/veranstaltungslisten.cpp:108` (Offizielle) und `:242` (Gesamte Startliste).
- **Beleg:** belegt (ausgeführt), außer „Not starting“ (nur gelesen).
- **Herkunft:** Lücke der Korrekturen WC-2 und R2-WC-4 (Nation statt leerer Vereinsspalte).
- **Vorschlag:** Überall `vereinUndLtv` oder `vereinOderNation` verwenden.

#### R4-WC-3, P3: Deutsches Wort im englischen Vermerk zur Toleranz
- **Schritte:** AJS 3.0, WDSF Grand Slam, Finale, Toleranz 1,5 statt der Vorgabe 1,0; „Result list AJS“ englisch.
- **Erwartet:** „(final, Chairperson's Handbook 4.2)“.
- **Tatsächlich:** „Tolerance: 1.5 – different from the default 1.0 for WDSF Grand Slam (finale, Chairperson's Handbook 4.2)“. Der Wert ist die interne Kennung des Rundentyps; in den Runden davor stünde dort „viertelfinale“ oder „halbfinale“.
- **Fundstelle:** `src/kern/ajs.cpp:1662`
- **Beleg:** „finale“ belegt (ausgeführt), die beiden anderen vermutet.
- **Herkunft:** neu.
- **Vorschlag:** Den Rundennamen statt der Kennung einsetzen.

#### R4-WC-4, P3: Interne Nummer eines Wertungsrichters und interne Prüfhinweise auf der Ergebnisliste AJS
- **Schritte:** World Open, Finale nach AJS 24, Wertungsrichter C für die Runde ausgefallen, Paar 102 ab dem vierten Tanz zurückgezogen, danach noch Wertungen erfasst; „Result list AJS“ englisch.
- **Erwartet:** je Ereignis eine Zeile mit Kennbuchstaben.
- **Tatsächlich:** Ausfall und Rückzug stehen doppelt: „Adjudicator C out for this round“ und „Adjudicator (ID 3) out for this round …“. Dazu „22 mark(s) entered after withdrawal or disqualification – not counted (the Chairperson checks, HB 1.22)“, ein Hinweis an mich, nicht für den Aushang.
- **Fundstelle:** `src/kern/ajs.cpp:1157,1160`, gedruckt über die Hinweise der Auswertung in `src/druck/listen.cpp`
- **Beleg:** belegt (ausgeführt).
- **Herkunft:** neu.
- **Vorschlag:** Auf dem Aushang nur `ajsVermerke` drucken.

#### R4-WC-5, P3: Begriffe des deutschen Verbands in WDSF-Unterlagen
- **Schritte:** wie WC-2, Turnierbericht, Deckblatt, „Result by regional federation“ und „Nations and clubs“ englisch.
- **Erwartet:** Die WDSF kennt weder Beisitzer noch Landesverband; die Unterschriftszeilen und die Abschlussprüfung lassen den Beisitzer schon weg.
- **Tatsächlich:** „Assessor: –“ in Competition report und Cover sheet; „Regional association“ bei Veranstalter und Ausrichter und in der Tabelle der Vereine; die nach Nationen gruppierte Ergebnisliste heißt „Result by regional federation“. Bei papierhafter Durchführung verlangt der Abschluss laut Code auch bei der WDSF „Unterschriften von Turnierleiter und Beisitzer“.
- **Fundstelle:** `src/druck/unterlagen.cpp:306,827,847`, `src/druck/listen.cpp:2218`, `src/kern/abschluss.cpp` (Punkt Unterschriften, Zweig `!tso`)
- **Beleg:** Ausdrucke belegt (ausgeführt), Abschlusspunkt vermutet.
- **Herkunft:** neu; verwandt mit WC-4 vom 31.12. und R2-TAF-06 (dort TAF).
- **Vorschlag:** Die Zeile „Beisitzer“ wie beim TAF nur drucken, wenn einer eingetragen ist.

### wdsf-regelwerk

#### R4-WR-1, P2: Sternpaare der Professional Division werden in der falschen Weltrangliste gesucht
- **Schritte:** PD World Open oder PD Super Grand Prix Latein mit 60 Paaren aus der WDSF laden, Menü „WDSF: Weltrangliste und Sternpaare …“.
- **Erwartet:** Abfrage der PD-Rangliste (Division Professional). Nach PD WRL Regulations § 9 gelten für Super Grand Prix, World Open und Open die Regeln der Ranglistenturniere, also bei 60 Paaren 6 Freilose.
- **Tatsächlich:** Das Programm fragt `ageGroup=PD Adult`, `division=General`. Diese Kombination gibt es nach der Beschreibung der Schnittstelle nicht; der Dialog lässt sie nicht ändern. Die Chairperson muss die Freilose von Hand setzen.
- **Fundstelle:** `src/wdsf/wdsfrangliste.cpp:30-32`
- **Beleg:** Filter belegt (ausgeführt, Ausgabe `ageGroup=PD Adult discipline=Latin division=General`). Die leere oder abgelehnte Antwort der WDSF ist vermutet, die API wurde nicht gefragt.
- **Herkunft:** neu. `docs/schnittstelle-wdsf.md:413` nennt als nicht gebaut nur Teams und Solo.
- **Vorschlag:** Bei PD-Startgruppen `division=Professional` und die Altersgruppe ohne „PD“ abfragen.

#### R4-WR-2, P2: Importiertes Einladungsturnier der Formationen läuft mit absoluter Wertung statt Kreuzen und Plätzen
- **Schritte:** Wettbewerb „FORMATION LATIN“, Art „INTERNATIONAL INVITATIONAL“, 8 Teams, 7 Wertungsrichter laden und die erste Runde anlegen.
- **Erwartet:** Kreuze, im Finale Plätze (F.7.5, F.7.8), mindestens 7 Wertungsrichter (F.7.7). So läuft es, wenn man die Form „WDSF Invitational“ wählt.
- **Tatsächlich:** Der Import setzt „WDSF International Invitational“. Diese Form führt die Art Formation nicht, es greift der Vorgabe-Ablauf `formation-ajs`; die erste Runde ist absolut gewertet, auch mit 7 Wertungsrichtern. Der einzige Hinweis betrifft die Zahl der Wertungsrichter, nicht das Wertungssystem.
- **Fundstelle:** `src/wdsf/wdsfimport.cpp:156`, `regelwerk/wdsf-2027.json:846`
- **Beleg:** belegt (ausgeführt mit 7, 9 und 10 Wertungsrichtern; importierte Form: absolut, „WDSF Invitational“: Kreuze). Die Schreibweise der API ist vermutet.
- **Herkunft:** Lücke der Korrektur zu R2-WC-2. Dort ist nur ein „ungenauer Hinweis“ vermerkt, nicht das falsche Wertungssystem.
- **Vorschlag:** Im Import bei Formation auf „WDSF Invitational“ abbilden.

#### R4-WR-3, P3: Bei Open mit 137 bis 140 Paaren schlägt das Programm 16 statt 12 Freilose vor
- **Schritte:** WDSF Open Latein mit 138 Paaren, Sternpaare nach der Weltrangliste vorschlagen lassen.
- **Erwartet:** höchstens 12 (Competition Management, Blatt „WDSF Open only“, Zeile 97–140; ebenso Management of the World Ranking Tournaments 1.9 mit Abschnitt 2).
- **Tatsächlich:** 16 vorgeschlagen; eine Warnung kommt erst ab 17. Erste Runde mit 122 Paaren und 64 Kreuzen statt 126 und 68. Gilt auch für International Open, Rising Stars, PD Open und PD Open Master Class.
- **Fundstelle:** `src/kern/rundenablauf.cpp:269-276` (nimmt für Open die Zahlen des Blatts „Any WDSF Competition“, dort 16 ab 137)
- **Beleg:** belegt (2 bis 192 Paare verglichen; nur 137, 138, 139 und 140 weichen ab).
- **Herkunft:** Folge der Korrektur f30f2898 (R2-WR-2). `tst_rundenablauf::wdsfTabelle` prüft 60, 96 und 192, nicht 137 bis 140.
- **Vorschlag:** Höchstzahl der Gesetzten in die Tabelle `wdsfOpen` aufnehmen.

### wdsf-schnittstelle

#### R4-WS-1, P2: Nach vielen Korrekturen fehlt die Erinnerung, erneut zur WDSF zu senden

- **Schritte:** Turnier mit absoluter Wertung vollständig hochladen (Merker gesetzt). Danach im Finale einen Wertungsrichter als ausgefallen markieren, die Toleranz ändern oder „nicht erschienen“ auf „entschuldigt“ berichtigen. Abschlussliste ansehen.
- **Erwartet:** „Ergebnis nicht vollständig oder vor einer Änderung zur WDSF hochgeladen“, sobald die Meldung anders ausfiele.
- **Tatsächlich:** Die Meldung ändert sich, die Erinnerung bleibt aus:

| Änderung nach dem Hochladen | Meldung ändert sich | Erinnerung |
|---|---|---|
| Kontrolle: Platz im Finale geändert | ja | ja |
| AJS 3.0: ein Wertungsrichter ausgefallen | ja, bei 4 von 10 tauschen Platz 1 und 2 | nein |
| AJS 3.0: Toleranz 1,2 auf 0,8 | ja, Plätze 1/2 und 4/5 tauschen | nein |
| AJS 24: ein Wertungsrichter ausgefallen | ja, im Probefall ohne Platzwechsel | nein |
| Ausfall in Runde 1 oder Anwesenheit: Noshow auf Excused | ja | nein |
| Disqualifikation als Schrittvermerk | ja, der Sieger fällt heraus, alle rücken auf | nein |

- **Fundstelle:** `src/kern/auswertung.cpp:1021` (`ergebnisAbdruck`): es fehlen `ajs.ausgefallen`, `ajs.toleranz`, `Rundenausfall::entschuldigt`, `Meldung::anwesenheit`, `schrittvermerke` und `trickvermerke`.
- **Belegt:** ausgeführt (`wsErinnerung`, `wsSonder`), am Modell, nicht im Fenster geklickt. Ob ein Schrittvermerk in einem WDSF-Turnier vorkommt, habe ich nicht geprüft.
- **Herkunft:** Lücke der Korrektur zu R2-WS-3.
- **Vorschlag:** Den Abdruck aus dem bilden, was gesendet wird (`planeWdsfUpload` mit `schreibeWdsfTeilnehmer`), statt aus einer Feldliste.

#### R4-WS-2, P2: „WDSF aktualisieren“ holt einen ausgefallenen Wertungsrichter zurück ins Wertungsgericht

- **Schritte:** World Open, 24 Paare, 10 Wertungsrichter. Nach Runde 1 (Kreuze) fällt einer ohne Ersatz aus (`nimmWertungsrichterHeraus`). Runde 2 nach AJS 24 mit 9 werten, hochladen, dann „WDSF aktualisieren“ mit den Vorgaben, Finale anlegen.
- **Erwartet:** Nichts ändert sich, es ist der eigene Stand.
- **Tatsächlich:** Das Wertungsgericht hat wieder 10, der Ausgefallene ist dabei. Im Finale steht er als wertend (`ausgefallen` leer), also wird auf seine Wertungen gewartet. Unter den Hinweisen steht nichts; die Vorschau enthält nur die allgemeine Zeile „Wertungsgericht: wird nach der WDSF zugeteilt“. Mit einer Kreuzrunde 2 bleibt es richtig bei 9.
- **Ursache:** Für ihn gehen bei AJS 24 Nullen hinaus. Zurückgelesen steht er mit im Gericht der Runde, die Runde gilt deshalb als geändert, und das Gericht der WDSF bleibt am Turnier stehen.
- **Fundstelle:** `src/wdsf/wdsfimport.cpp:1307` (`nichtsNeues`, Vergleich des Gerichts) und `:1414-1418` (Gericht nur zurück, wenn alles gleich ist); Zuteilung `:541`.
- **Belegt:** ausgeführt mit Hochlader und Lader über HTTP (`wsGericht`).
- **Herkunft:** neu, Lücke der Korrekturen zu R3-WS-1/G-V1; verwandt mit G-V12, dort geht es um frühere Runden.
- **Vorschlag:** Wer laut `gerichtswechsel` ohne Ersatz ausfiel, beim Übernehmen nicht wieder zuteilen und im Rundenvergleich nicht zählen.

#### R4-WS-3, P2: „Alle Einträge angenommen“, obwohl bei der WDSF Teilnehmer offen bleiben

- **Schritte:** Startliste übernehmen. Danach meldet die WDSF ein weiteres Paar (Present), das im Programm fehlt. Turnier werten, hochladen.
- **Erwartet:** Hinweis, dass die WDSF einen Teilnehmer führt, der nicht in der Meldung steht.
- **Tatsächlich:** 9 von 9 angenommen, `ganz()` wahr, kein Hinweis. Der zusätzliche Teilnehmer bleibt Present mit Rang 0; der Wechsel auf „Processing“ scheitert an der Attrappe mit 3012. Ebenso ein Paar, das nach einem ersten Hochladen aus dem Programm verschwindet: Es behält bei der WDSF Platz 7.
- **Fundstelle:** `src/wdsf/wdsfupload.cpp:456` (`pruefeStartnummern` hat die Liste der WDSF, vergleicht aber nur Nummern), `:515` (`starte`).
- **Belegt:** ausgeführt (`wsNurDort`). Das zweite Paar habe ich am Modell entfernt, nicht über die Oberfläche.
- **Herkunft:** neu. R2-WS-4 betrifft das Laden.
- **Vorschlag:** Vor dem Senden Teilnehmer der WDSF nennen, die nicht im Plan stehen und dort Registered oder Present sind.

#### R4-WS-4, P3: Nach Ausfall mitten in einer AJS-Runde meldet „WDSF aktualisieren“ fälschlich „andere Wertungen“

- **Schritte:** Im AJS-Finale hat ein Wertungsrichter schon gewertet und wird dann als ausgefallen markiert. Hochladen, aktualisieren.
- **Erwartet:** keine Abweichung, es ist der eigene Stand.
- **Tatsächlich:** „Hier steht etwas anderes als bei der WDSF (andere Wertungen: Nr. 11, 12, 13, 14, 15, 16)“. Die Runden bleiben richtig stehen, neue der WDSF kämen aber erst nach dem Ankreuzen von „Auch Turniere ersetzen …“.
- **Fundstelle:** `src/wdsf/wdsfimport.cpp:1032` (`andereWertungen` zählt Werte ausgefallener Wertungsrichter mit, die als 0 gesendet werden).
- **Belegt:** ausgeführt bei AJS 3.0, AJS 24 und Formation (`wsDraht`, „WR aus“).
- **Herkunft:** Folge der Korrektur zu R3-WS-2.
- **Vorschlag:** Wertungen ausgefallener Wertungsrichter im Vergleich auslassen.

#### R4-WS-6, P3: Merker zum Hochladen entsteht erst beim Schließen des Dialogs

- **Schritte:** Programm endet mitten im Lauf; oder eine Wertung trifft ein, während der Dialog offen ist.
- **Erwartet:** Im ersten Fall bleibt „unvollständig“ stehen, im zweiten wird erinnert.
- **Tatsächlich:** `merkeWdsfUpload` läuft erst nach `d.exec()`: Nach einem Absturz fehlt jeder Merker. Im zweiten Fall wird der neue Stand als hochgeladen vermerkt, gesendet wurde der Plan vom Öffnen des Dialogs.
- **Fundstelle:** `src/app/hauptfenster.cpp:3973-3981`, `src/app/wdsfhochladen.cpp:24`.
- **Vermutet:** nur gelesen.
- **Herkunft:** Lücke der Korrektur zu R2-WS-3.
- **Vorschlag:** Beim Start „offen“ speichern und den Abdruck des Plans beim Öffnen merken.

### wertungsrichter-tablet

#### R4-WT-2, P2: Nach verlorener Quittung schließt das Gerät den zur Korrektur geöffneten Bogen mit den alten Werten wieder
- Schritte: Absenden; der Turnierrechner speichert, die Antwort geht verloren (Gerät zeigt „Wird abgesendet …“). Bevor das Gerät wieder Verbindung hat, öffnet das Büro den Bogen zur Korrektur (mit Begründung). Verbindung kommt zurück.
- Erwartet: Der Bogen bleibt offen, das Gerät zeigt den Korrekturhinweis.
- Tatsächlich: Das Gerät sendet die alte Abgabe erneut, der Rechner nimmt sie an. Der Bogen ist wieder „abgesendet“ mit alten Werten und alter Unterschrift, am Gerät erscheint kein Hinweis.
- Belegt (echtes `digi.js` gegen `digi_testserver`, `wertungsrichter-tablet/korr.mjs`): „Antwort auf absenden geht verloren, Rechner hatte 200 / Büro entsperrt: ok / Rechner danach: abgesendet true, Gerät: abgesendet true ausstehend false, Hinweis {}“. Auch per HTTP: dieselbe Revision wird nach dem Entsperren mit 200 angenommen.
- Fundstelle: `src/server/digidienst.cpp:1000` (`entsperreBogen`: setzt `korrektur`, aber keinen Zähler, an dem `sendeAb` eine alte Abgabe erkennt); `src/server/web/digi/digi.js:815,836` (`ausstehend` übergeht den offenen Stand); Apps gleich: `Regeln.kt` `gleicheAb` (`if (s == null || ausstehend) return`), für die Apps gelesen, nicht ausgeführt.
- Stufe: P2, weil der Fall eng ist und das Büro den Bogen wieder als abgesendet sehen kann; wer das nicht ansieht, wertet die unkorrigierten Werte (dann wäre es P1).
- Herkunft: neu (in den Listen nicht gefunden).
- Vorschlag: Beim Entsperren wie beim Verwerfen einen Zähler erhöhen und eine Abgabe mit älterem Zähler ablehnen.

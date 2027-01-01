# P2-Liste vom 1.1.2027

Alle P2 aus den Prüfrunden 2 und 3, den Gegenprüfungen und den festen Turnierabläufen, abgeglichen mit dem Stand `931c97cb`.

**142 verschiedene Befunde:** 64 behoben, 6 zurückgestellt, 2 trifft nicht zu, 70 offen.

## Wie gezählt ist

- 99 aus `pruefung-2026-12-31-runde-2.md`, 37 aus `pruefung-2027-01-01.md` (dort als offen oder teilweise behoben geführt), 7 aus `offene-punkte.md` (hier OP-1 bis OP-7).
- Zusammengelegt: OP-7 ist derselbe Befund wie KO-5. Verwandte Befunde mit eigener Ursache zählen einzeln, etwa MT3-5 und OP-4 oder R2-KW-5 und R2-CH-3.
- KG-7 hatte keine Stufe und ist jetzt P3: Das Zurücknehmen im Assistenten verweigert Partnerturniere schon (`src/app/assistentvorbereitung.cpp:968-992`, mit Selbsttest). Offen bleibt, dass dabei eine errechnete Kombination stehen bleiben kann, die auf das gelöschte Turnier zeigt.
- Teilweise behobene zählen als offen.
- Punkte ohne Stufe in `offene-punkte.md` zählen nicht mit.

Beim Abgleich fiel ein P1 auf und ist behoben (`e830e2cf`): „Turnier löschen …“ auf der Turnierseite löschte mit dem führenden Turnier einer Kombination auch die Paare des Partners. K-9 war nur für die Turnierliste behoben. Test im Selbsttest, Gegenprobe rot. Die Gegenprüfung fand denselben Fehler im Mehrplatzbetrieb, wenn ein Arbeitsplatz löscht; auch das ist behoben (`957c1389`, tst_netzbetrieb::kombiniertesTurnierAmArbeitsplatzGeloescht).

## Befunde

### Regelkern und Auswertung

| Kennung | Befund | Fundstelle | Stand |
|---|---|---|---|
| R2-BC-3 | Verstößt ein Ersatz-Wertungsrichter gegen die Regeln zu Landesverband oder Auslandsanteil, fehlen eigene Rückfrage und Vermerk im Turnierbericht. | `src/app/ablaufseite.cpp`, `src/kern/ablauf.cpp`, `src/kern/sonderfaelle.cpp` | behoben: f30f2898: Rückfrage und Vermerk im Turnierbericht, wenn der Ersatz gegen Landesverbands- oder Auslandsanteil verstößt; tst_auswertung::ersatzGegenLandesverbandUndAuslandsanteil, Gegenprobe rot |
| R2-BC-4 | Ein internationales Turnier ohne ausländische Wertungsrichter wird vor dem Start angemahnt, im Turnierbericht steht davon nichts. | `src/kern/sonderfaelle.cpp` | behoben: f30f2898: Auslandsanteil steht im Turnierbericht; tst_auswertung::auslandsanteilImTurnierbericht, Gegenprobe rot |
| BC3-2 | Lift-Mehrheit ohne Disqualifikation hinterlässt keine Spur | `src/kern/abschluss.cpp`, `src/kern/abschluss.h`, `src/kern/auswertung.cpp` | behoben: f30f2898: Abschluss meldet Lift-Mehrheit ohne Disqualifikation; tst_auswertung::liftMehrheitOhneDisqualifikation, Gegenprobe rot |
| BC3-3 | Meisterschafts-Stichrunde verfällt ganz, wenn danach ein Beteiligter disqualifiziert wird | `src/kern/stichrunde.cpp`, `tests/tst_auswertung.cpp` | behoben: f30f2898: Meisterschaftsstichrunde gilt weiter, wenn nur Nichtberechtigte disqualifiziert werden (Annahme, TSO schweigt); tst_auswertung::meisterschaftsstichrundeUeberholt, Gegenprobe rot |
| BC3-4 | Wertungsrichter fällt mitten in einer Stichrunde aus | `src/kern/ablauf.cpp`, `src/kern/stammdaten.cpp`, `src/kern/stichrunde.cpp` | behoben: f30f2898: fällt ein Wertungsrichter in der laufenden Stichrunde aus, wird sie ohne ihn zu Ende gewertet; tst_auswertung::ausfallInDerStichrunde, Gegenprobe rot |
| R3-DTV-3 | Aufstieg durch Beschluss kennt in kombinierten Landesmeisterschaften nur das führende Turnier | `src/app/ablaufseite.cpp`, `src/esv/ergebnis.cpp`, `src/kern/beschluss.cpp`, `src/kern/beschluss.h` | behoben: 897b38c3: Beschluss nach Klasse und Platz des eigenen Turniers; tst_beschluss::gemeinsamGetanzteMeisterschaften, Gegenprobe rot |
| R3-GV-1 | Wertungsrichter mit gleichem Namen wie ein Starter gilt als „tanzt am selben Tag aktiv“, auch bei verschiedenen DTV-Nummern | `src/kern/auswertung.cpp`, `src/kern/sonderfaelle.cpp`, `src/kern/sonderfaelle.h`, `src/kern/veranstaltungspruefung.cpp` | behoben: f30f2898: verschiedene Nummern heißen verschiedene Personen; tst_auswertung::namensvetterTanzt, Gegenprobe rot |
| KO-5 | „Turnier beginnen“ nennt jedes Paar des Partners als „abweichende Klassenangabe“ | `src/kern/startbuch.cpp` | behoben: f30f2898: Klasse im Hinweis nach dem eigenen Turnier; tst_kombiniert::klassenangabeNachDemEigenenTurnier, Gegenprobe rot |
| OP-5 | WDSF-Formation: Rückzug und Disqualifikation in derselben Runde auf 8.–9., Endergebnis 8 und 9 | `src/kern/ajs.cpp`, `src/kern/gesamtergebnis.cpp` | behoben: f30f2898 und b36d41e4: Gesamtergebnis teilt den letzten Platz wie die Rundenwertung (HB 1.22, 1.11); tst_gesamtergebnis::platzDesDisqualifiziertenInSpaetererRunde und tst_ajs::letzterPlatzGeteiltInAllenErgebnissen, Gegenprobe rot |
| R2-DTV-2 | Ab der 96er-Runde schlägt das Programm nicht die vorgeschriebene gemeinsame Gruppeneinteilung für alle Tänze vor. | `regelwerk/dtv-tso-2027.json`, `tests/tst_regelpruefsummen.cpp`, `tests/tst_rundenablauf.cpp` | behoben: f30f2898: Gruppen gemeinsamer Turniere ab der 96er-Runde, Regeldatei Revision 17; tst_rundenablauf::gemeinsameGruppenAbDer96erRunde, Gegenprobe rot |
| R2-WR-2 | Bei WDSF Open und International Open kennt das Programm keine Höchstzahl der Freilose und warnt nicht vor zu vielen. | `regelwerk/wdsf-2027.json`, `src/kern/ablauf.cpp`, `src/kern/rundenablauf.cpp` | behoben: f30f2898: Höchstzahl der Gesetzten auch bei Open und International Open; tst_rundenablauf::wdsfTabelle, Gegenprobe rot |
| R2-WR-3 | Bei kleinen WDSF-Feldern wird schon die erste Runde absolut gewertet, obwohl Viertel- oder Halbfinale laut Plan erst folgen. | `src/kern/ajs.cpp` | behoben: cee12925: kleine WDSF-Felder beginnen mit Kreuzen statt absoluter Wertung (war P1), Gegenprobe rot |
| R2-WC-2 | Vor dem Start behauptet das Programm bei WDSF-Turnieren fälschlich, das Regelwerk kenne die Turnierform nicht. | `src/kern/ablauf.cpp` | behoben: f30f2898: „kennt das Regelwerk nicht“ nur noch, wenn es stimmt; tst_rundenablauf::turnierformNurUnbekanntWennUnbekannt, Gegenprobe rot; der gemeldete Auslöser ist im Prüfbericht nicht beschrieben, importierte Formations-Einladungsturniere („WDSF International Invitational“, im Regelwerk „WDSF Invitational“) bekommen weiter einen ungenauen Hinweis (src/wdsf) |
| R2-WC-3 | Bei absoluter Wertung schlägt das Programm Heats mit bis zu acht Paaren vor; zulässig sind in der Regel höchstens sechs. | `src/kern/zeitplan.cpp`, `src/kern/zeitplan.h` | behoben: f30f2898: bei absoluter Wertung höchstens 6, nach Gleichstand 7 Paare je Heat (HB 4.2); tst_wdsfarten::heatsBeiAbsoluterWertung, Gegenprobe rot |
| R2-WC-5 | Nach einem Abschluss trotz offener Punkte enthält der englische Turnierbericht einen halb deutschen Satz. | `src/kern/ablauf.cpp`, `src/texte/kernsaetze.cpp` | behoben: f30f2898: Hinweis bei Kreuzvorgabe unter der Hälfte; tst_einzelzulassung::kreuzvorgabeUnterDerHaelfte, Gegenprobe rot |
| KG-3 | Im Partner abgemeldetes ESV-Paar lässt sich vor Ort nicht ins andere Turnier setzen | `src/kern/kombiniert.cpp` | behoben: f30f2898: im Partnerturnier Abgemeldete wechseln nach Rückfrage das Turnier; tst_kombiniert::abgemeldeteWechselnDasTurnier, Gegenprobe rot; die Rückfrage selbst (Dialog) ist nicht automatisch getestet |
| R2-MT-5 | Vergangene Pausen lassen sich am Tablet noch starten; ein Tipp verschiebt den ganzen Zeitplan um Stunden. | `src/kern/zeitplan.cpp` | behoben: f30f2898: vergangene Pause ist nicht mehr startbar; tst_zeitplan::vergangenePauseNichtStartbar, Gegenprobe rot |
| R2-TQ-10 | Die Plätze nach einer Disqualifikation in einer späteren Runde prüft kein Kerntest. | `tests/tst_gesamtergebnis.cpp` | behoben: f30f2898: Testlücke geschlossen, das Programm rechnete richtig; tst_gesamtergebnis::platzDesDisqualifiziertenInSpaetererRunde, Gegenprobe rot (eigener Platz in der Zwischenrunde falsch gesetzt) |
| R2-PF-2 | Die voreingestellte Eingabe der Endrunde geht Wertungsrichter für Wertungsrichter, gedruckt und eingesammelt wird aber je Tanz ein Zettel. | `docs/eingabemasken.md`, `src/kern/ablauf.cpp`, `src/kern/eingabemaske.cpp` | zurückgestellt: in b36d41e4 zurückgenommen: Beim Anlegen der Endrunde steht nicht fest, ob digital gewertet wird; fällt dort ein Gerät aus, läge der Papierzettel in der Maske je Tanz, und Vorbelegung und eigene Wahl sind ohne neues gespeichertes Feld nicht zu unterscheiden; aus dem Code gelesen, nicht eigens nachgestellt. Beobachtet: mit der Vorbelegung scheiterten sechs Selbsttest-Teile (Papierzettel nicht zu sehen, Digi-Prüfung im Großen Finale, Ausfalldialog blieb offen), ohne sie keiner; nicht je Fehler geklärt. Umsetzung in f30f2898 |
| UX3-5 | Kreuzvorgabe unter der Hälfte: kein Hinweis beim Festlegen, später eine falsche Begründung | `src/app/ablaufseite.cpp`, `src/app/runden.cpp`, `src/kern/qualifikation.cpp` | behoben: f30f2898: Vermerk zum Abschluss trotz offener Punkte in beiden Sprachen richtig; tst_sprache::abschlussTrotzOffenerPunkte, Gegenprobe rot |
| G-A14 | Ein angehaltener Summenzettel gilt als erfasst, sobald alle Felder gefüllt sind; „Weiter“ geht ohne Rückfrage | `src/app/tanzmaske.cpp`, `src/kern/eingabemaske.cpp` | behoben: f30f2898: Summenzettel mit falscher Summe zählt erst nach Bestätigung als erfasst; tst_eingabemaske::falscheSummeZaehltErstBestaetigt, Gegenprobe rot |

### ESV und WDSF

| Kennung | Befund | Fundstelle | Stand |
|---|---|---|---|
| R2-ESV-3 | Die Sendesperre vor Hoffnungsrunde oder Kleinem Finale greift beim Partnerturnier einer Kombination nicht. | `src/app/exportdialoge.cpp`, `src/esv/ergebnis.cpp` | behoben: 6fcd5c88, tst_esv::sendesperreBeimPartnerturnier, Gegenprobe rot. (1 Zeile src/app/exportdialoge.cpp). |
| R2-ESV-4 | Die Startgruppe geht bei Startern ohne passendes Startbuch ohne Hinweis leer an die ESV. | `src/esv/ergebnis.cpp` | behoben: 6fcd5c88, tst_esv::startgruppeOhneSchluesselGemeldet, Gegenprobe rot. Nachgebessert in 1a4a554d (volle Testreihe). |
| R2-ESV-5 | Ein Zwischenstand mitten in der Runde meldet fehlende Wertungszettel der ESV als null Kreuze. | `src/esv/ergebnis.cpp` | behoben: 6fcd5c88, tst_esv::fehlenderZettelIstNull, Gegenprobe rot. In der offenen letzten Kreuzrunde geht ein fehlender Zettel als null hinaus. |
| R2-ESV-6 | Lehnt die ESV eine Meldung ab, zeigt das Programm den genannten Grund nicht an. | `src/esv/esvclient.cpp` | behoben: da371fd7, tst_esvclient::ablehnungNenntGrund, Gegenprobe rot. |
| R2-ESV-7 | Bricht die Verbindung nach dem Empfang ab, geht dieselbe Meldung ein zweites Mal an die ESV. | `src/esv/esvclient.cpp`, `src/esv/tst_esvclient.cpp` | trifft nicht zu: da371fd7, tst_esvclient::meldungNurEinmal besteht schon ohne Änderung (Qt auf dem Mac sendet den POST nicht doppelt); unter Linux/Windows nicht geprüft. |
| R2-ESV-8 | Das Programm unterscheidet nicht, ob eine ESV-Datei nur gespeichert oder von der ESV angenommen wurde. | `src/app/hauptfenster.cpp`, `src/daten/speicher.cpp`, `src/kern/abschluss.cpp`, `src/kern/modell.h` | behoben: c213869e, ca68f52b, be551e27; Merker jetzt ablauf.esvAngenommen; Tests tst_esvclient::angenommenStehtInDerAbschlussliste, tst_netzbetrieb::esvUndWdsfMerkerVomArbeitsplatz, Selbsttest esvselbsttest (Hauptfenster), Gegenprobe rot. Eine nur gespeicherte Datei erledigt den Punkt weiterhin. |
| R2-ESV-9 | Erneutes Laden aus der ESV verschweigt geänderte Startzeiten, Klassen, Wertungsrichter und Turnierleitungen. | `src/esv/esvimport.cpp` | behoben: c213869e, tst_esvclient::geaenderteTurnierangabenGenannt, Gegenprobe rot. Nur Hinweise, nichts wird überschrieben. |
| R2-WS-2 | Bricht beim Melden eines Offiziellen die Verbindung ab, geht die Meldung unbemerkt ein zweites Mal an die WDSF. | `src/wdsf/tst_wdsf.cpp`, `src/wdsf/wdsfclient.cpp` | trifft nicht zu: fb4bda8f, tst_wdsf::offizielleNurEinmalGemeldet besteht schon ohne Änderung (Mac); andere Systeme nicht geprüft. |
| R2-WS-3 | Nach einer Korrektur oder einem abgebrochenen Hochladen erinnert nichts daran, das Ergebnis erneut zur WDSF zu senden. | `src/app/hauptfenster.cpp`, `src/app/wdsfhochladen.cpp`, `src/daten/speicher.cpp`, `src/kern/abschluss.cpp` | behoben: c213869e, 5cec6122, ca68f52b; Merker jetzt ablauf.wdsfHochgeladen; Tests tst_wdsf::uploadErinnerungNachKorrektur, tst_netzbetrieb::esvUndWdsfMerkerVomArbeitsplatz, Selbsttest wdsfselbsttest (Hauptfenster und strittige Startnummer), Gegenprobe rot. |
| R2-WS-4 | Zieht die WDSF ein schon gemeldetes Paar zurück oder disqualifiziert es, bleibt das beim erneuten Laden ohne Hinweis. | `src/wdsf/wdsfimport.cpp` | behoben: fb4bda8f, tst_wdsf::gemeldetesPaarZurueckgezogen, Gegenprobe rot. Nur Hinweis, die Meldung bleibt. |
| R2-WS-5 | Ein dauerhafter Serverfehler bei einem Teilnehmer stoppt das Hochladen aller folgenden, ohne den betroffenen zu nennen. | `src/wdsf/wdsfupload.cpp` | behoben: fb4bda8f, tst_wdsf::hochladenServerfehlerBeiEinem, Gegenprobe rot. |
| R2-WR-1 | Teacher-and-Student- und Pro-Am-Turniere starten nach dem Import ohne Hinweis als gewöhnliches Paarturnier, wenn nur der Name sie verrät. | `src/wdsf/wdsfimport.cpp` | behoben: fb4bda8f, tst_wdsf::teacherStudentUndProAm, Gegenprobe rot. Nur Hinweis. |
| ESV-1 | Eine in der ESV zurückgenommene Abmeldung kommt nie an | `src/daten/speicher.cpp`, `src/esv/esvimport.cpp`, `src/kern/modell.h` | behoben: c213869e, 5cec6122, ca68f52b; Merker jetzt an der Meldung (abmeldungAusEsv); Tests tst_esvclient::abmeldungDerEsvZurueckgenommen, Selbsttest esvselbsttest (Handeingabe, seiten.cpp), Gegenprobe rot. |
| ESV-2 | Umgemeldetes Paar fällt aus dem kombinierten Turnier | `src/esv/esvimport.cpp:891` | behoben: src/esv/esvimport.cpp:888-895 eine Ummeldung setzt ursprungTurnierId um; Test tst_kombimeldungen::esvNachladenOhneDoppelte (src/druck/tst_kombimeldungen.cpp:260-265, prüft die neue Herkunft, nicht die Startnummer) |
| R3-WR-1 | WDSF-Solo geht als JMC-Solo an die ESV | `src/esv/ergebnis.cpp`, `src/esv/zuordnung.cpp`, `src/esv/zuordnung.h` | behoben: 6fcd5c88, tst_esv::wdsfSoloUndDuoStdLat, Gegenprobe rot. ESV-Schlüssel für WDSF-Solo nicht dokumentiert (Annahme). Nachgebessert in 1a4a554d (volle Testreihe). |
| R3-WR-2 | WDSF-Synchro-Duo lässt sich nicht an die ESV melden | `src/esv/ergebnis.cpp`, `src/esv/zuordnung.cpp` | behoben: 6fcd5c88, tst_esv::wdsfSoloUndDuoStdLat, Gegenprobe rot. ESV-Schlüssel für WDSF-Duo nicht dokumentiert (Annahme). |
| R3-WR-3 | Widerspruch zwischen ESV und WDSF bei Solo und ShowDance bleibt ohne Warnung | `src/wdsf/wdsfimport.cpp` | behoben: fb4bda8f, tst_wdsf::soloOderShowDanceStattEinzel, Gegenprobe rot. |
| KG-2 | „WDSF aktualisieren“ gleicht bei kombinierten Turnieren nicht je Turnier ab: Nummern bleiben alt, WDSF-IDs der Partnerpaare werden gelöscht | `src/wdsf/tst_wdsf.cpp`, `src/wdsf/wdsfimport.cpp` | behoben: fb4bda8f, tst_wdsf::kombiniertesTurnierAktualisieren, Gegenprobe rot. |
| G-V14 | Disqualifikation bei der WDSF: übernommener Stand gilt danach als „nur hier gestartet“ | `src/wdsf/tst_wdsf.cpp`, `src/wdsf/wdsfimport.cpp` | behoben: fb4bda8f, tst_wdsf::disqualifikationDerWdsfIstKeineEigeneEingabe, Gegenprobe rot. |
| R2-TQ-8 | Die Skatingtabelle für die ESV ist bei einer Entscheidung nur nach Regel 10 ungetestet. | `tests/tst_esv.cpp` | behoben: 6fcd5c88, reiner Testbefund: tst_esv::skatingtabelleNurRegel10; rot bei absichtlich verstellter Grenze (>= 11). |

### Netz, Dateien, Server, Installation

| Kennung | Befund | Fundstelle | Stand |
|---|---|---|---|
| R2-DB-5 | Eine volle Platte beschädigt das Digi-Protokoll dauerhaft. | `src/server/digiprotokoll.cpp`, `src/server/tst_digiablage.cpp` | behoben: bc60df7a: Protokollzeilen bleiben bei voller Platte im Speicher und werden nachgeschrieben; tst_digiablage::vollePlatte, Gegenprobe rot. |
| R2-KW-9 | Nach dem Zurückspielen einer Sicherung fehlen spätere Zahlungen; welche Paare betroffen sind, sagt das Programm nicht. | `src/app/sicherungsdialog.cpp`, `src/daten/sicherung.cpp`, `tests/tst_sicherung.cpp` | behoben: 82cbb1f4: Der Vergleich vor dem Zurückspielen nennt fehlende Buchungen mit Paar; tst_sicherung::wiederherstellenNenntVerluste, Gegenprobe rot. |
| R2-GV-4 | Nach dem Wechsel auf eine ältere Fassung nennt die Meldung fälschlich eine Bearbeitung an einem anderen Rechner. | `src/app/netzbetrieb.cpp`, `src/app/netzbetrieb.h`, `src/app/netzdialoge.cpp` | behoben: ef9ee695: Meldung nennt beide Möglichkeiten (anderer Rechner oder ältere Fassung), unterschieden wird nicht; Netz-Selbsttest prüft den neuen Wortlaut, ausgeführte Gegenprobe betraf nur das Ausbleiben des Fensters (R2-TQ-5). |
| R2-NP-03 | Zwei Hauptrechner aus demselben Rechnerabbild erkennen sich nicht. | `src/app/netzbetrieb.cpp`, `src/netz/protokoll.h`, `src/netz/rollenautomat.cpp` | behoben: 1fc118ac und Folgecommit: Laufwert in der Ankündigung, Warnung und neue Kennung ab nächster Teilnahme; zweiHauptrechnerMitGleicherKennung, gleicheKennungFaelltAuf, eigeneAdresseIstKeinAbbild, Gegenprobe rot. Grenzen: zwei geklonte reine Arbeitsplätze erkennen sich nicht; beide Seiten können die Kennung wechseln, Bindungen an die alte gehen verloren (ungetestet); der Laufwert ist nicht signiert (P3). |
| R2-BC-5 | Das Wiederherstellen einer Sicherung löscht Disqualifikationen und Vermerke, ohne dass Vergleich oder Turnierbericht darauf hinweisen. | `src/app/sicherungsdialog.cpp`, `src/daten/sicherung.cpp`, `src/daten/speicher.cpp`, `src/kern/modell.h` | behoben: 82cbb1f4: fehlende Disqualifikationen und Vermerke werden genannt, Wiederherstellung wird dauerhaft vermerkt; tst_sicherung::wiederherstellenNenntVerluste, Gegenprobe rot. |
| R2-VA-1 | Unter Windows fehlt der Eintrag in „Apps“, das Programm lässt sich dort nicht deinstallieren. | `paket/windows/tanzturnier.nsi`, `tests/windows-installer.py` | behoben: 597aec85: Apps-Eintrag im Installer; tst_update::installerTraegtSichEin (Textprüfung), Gegenprobe rot; tests/windows-installer.py ergänzt, hier nicht gelaufen. |
| R2-VA-2 | Ein abgelehntes oder gescheitertes Update startet unter Windows wortlos die alte Version. | `src/update/installation.cpp`, `src/update/tst_update.cpp` | behoben: 597aec85: Meldung bei abgelehntem oder gescheitertem Update; tst_update::windowsMeldetAbgelehntesUpdate (Textprüfung), Gegenprobe rot; auf Windows nicht ausgeführt. |
| R2-VA-3 | Für ein als öffentlich eingestuftes Hallen-WLAN beschreibt die Hilfe Standardbenutzern keinen Ausweg aus der Firewall-Sperre. | `docs/hilfe-turniertag.md` | behoben: 597aec85: Hilfe nennt den Ausweg ohne Administratorkonto; reiner Hilfetext, kein automatischer Test sinnvoll. |
| R2-DS-2 | Mehrplatz-Dienst und App-Kanal begrenzen die Zahl der Verbindungen nicht ausreichend. | `src/netz/verbindung.cpp`, `src/server/digiverbindungen.cpp` | behoben: b07c83d9: 200 Rechner, 40 unangemeldete je Adresse, Digi 100 ohne Anmeldung je Adresse; grenzeJeAdresse in tst_netzverbindung und tst_digiverbindungen (300 angemeldete hinter einer Adresse gehen), Gegenprobe rot. Nur nacheinander verbundene Geräte geprüft. |
| R2-DS-3 | Der Prüfwert des Chairperson-Kennworts geht an alle Arbeitsplätze und in jeden Export. | `src/app/netzbetrieb.cpp`, `src/daten/speicher.cpp` | offen |
| R2-DS-4 | Die Veranstaltungsdatei ist für andere Benutzerkonten desselben Rechners lesbar. | `src/daten/speicher.cpp`, `tests/tst_speicher.cpp` | behoben: 82cbb1f4 (bc60df7a Digi-Protokoll): Dateien nur für das eigene Konto, unter Windows unverändert; tst_sicherung::volleUndFremdeKonten, Gegenprobe rot. Nachtrag: auch ein vorhandenes Digi-Protokoll; tst_digiablage::vorhandenesProtokollNurFuerBesitzer, Gegenprobe rot. |
| R2-DB-2 | Nach dem Zurückstellen einer vorgehenden Uhr wird jede neue Sicherung sofort gelöscht, gemeldet wird Erfolg. | `src/daten/sicherung.cpp`, `tests/tst_sicherung.cpp` | behoben: 82cbb1f4: Sicherungen mit Zeitstempel in der Zukunft werden nicht mehr gelöscht; tst_sicherung::uhrZurueckgestellt, Gegenprobe rot. |
| R2-DB-6 | Vor einer vollen Platte warnt das Programm nicht, die spätere Meldung nennt die Ursache nicht. | `src/app/hauptfenster.cpp`, `src/daten/sicherung.cpp`, `src/daten/speicher.cpp` | behoben: 82cbb1f4, bc60df7a: Warnung unter 500 MB und volle Platte als Ursache in der Meldung; tst_sicherung::volleUndFremdeKonten, Gegenprobe rot (Statuszeile im Hauptfenster selbst ohne Test). |
| R2-TQ-2 | Kein Test prüft, was geschieht, wenn das Speichern erst beim Abschließen der Datei scheitert. | `tests/tst_speicher.cpp` | behoben: 82cbb1f4: volle Platte wird mit Dateigrößengrenze nachgestellt; tst_sicherung::volleUndFremdeKonten, Gegenprobe rot. |
| R2-TQ-4 | 63 von 189 Tests laufen auf GitHub nicht mit, weil Python mit behave, Node und makensis im Container fehlen; ein grüner Lauf sagt darüber nichts. | `paket/linux/Dockerfile` | offen |
| R2-TQ-5 | Kein Test prüft, ob die Warnungen im Mehrplatzbetrieb wirklich am Bildschirm erscheinen. | `src/app/netzselbsttest.cpp` | behoben: ef9ee695: Netz-Selbsttest prüft eine Warnung wirklich am Bildschirm, Gegenprobe rot; nur dieser eine Meldungsweg. |
| D3-1 | Der Turnierrechner kann mitten im Betrieb einschlafen | `docs/hilfe-turniertag.md`, `src/app/digiseite.cpp`, `src/app/netzbetrieb.cpp`, `src/app/wachhalten.cpp` | behoben: bc60df7a: Rechner bleibt wach, solange Digis oder Arbeitsplätze verbunden sind; tst_digiablage::rechnerBleibtWach, Gegenprobe rot (echte Wirkung unter Windows/macOS nicht geprüft). |
| G-V5 | Bestätigte Teamänderung fehlt nach Wechsel auf eine ältere Sicherung | `src/app/netzbetrieb.cpp`, `src/app/netzbetrieb.h`, `src/app/tst_netzbetrieb.cpp` | behoben: 4395a41f: bestätigte Teamänderungen kommen auf die Prüfliste; tst_netzbetrieb::aufstellungNachAeltererSicherung, Gegenprobe rot. |
| R2-BC-2 | Über die Verwaltungsseite am Turnierrechner lässt sich ein abgegebener WDSF-Bogen ohne das Kennwort der Chairperson wieder öffnen. | `src/app/hauptfenster.cpp`, `src/server/digidienst.cpp`, `src/server/webserver.cpp` | behoben: db376575: Verwaltungsseite lehnt bei WDSF ab und verweist auf das Programm; tst_digi::doppeltUndSperre, Gegenprobe rot. Die Seite zeigt die Ablehnung an (JavaScript ohne eigenen Test). |

### Bedienung: Turnierablauf und Fenster

| Kennung | Befund | Fundstelle | Stand |
|---|---|---|---|
| R2-UX-2 | Vorkommnisse lassen sich erst im Schritt Turnierende eintragen. | `src/app/ablaufseite.cpp` | offen |
| R2-UX-3 | Im Schritt Qualifikation fehlen Disqualifikation und Rückzug, angeboten wird nur „Nicht angetreten“. | `src/app/ablaufseite.cpp` | offen |
| R2-UX-4 | Dasselbe Turnier gilt in Übersicht und Liste zugleich als „erledigt“ und „läuft“. | `src/app/uebersicht.cpp`, `src/kern/uebersicht.cpp`, `tests/tst_stammdaten.cpp` | offen |
| R2-UX-5 | Eine leere Veranstaltung verweist auf den nicht vorhandenen Knopf „Turnier hinzufügen“. | `src/app/seiten.cpp` | offen |
| R2-UX-6 | „Trotzdem abschließen“ ohne Begründung schließt den Dialog und tut ohne Meldung nichts. | `src/app/ablaufseite.cpp` | offen |
| R3-DTV-Z-02 | Formation: „Mit den verbliebenen Wertungsrichtern weiterwerten“ führt vor der nächsten Runde in eine Sperre | `src/app/ablaufseite.cpp` | teilweise: Sperrtext nennt die Auswege (src/kern/formation.cpp:1233-1234); der Ausfalldialog src/app/ablaufseite.cpp:7901-7931 warnt vorher nur vor der Zahl, nicht vor der Formationssperre |
| G-A12 | Nach „Zurück“ zum Check-in meldet das Programm bei Freilosen und Sternchenpaaren immer „Anwesenheit hat sich geändert“ | `src/app/ablaufseite.cpp` | offen |
| UX3-2 | Ergebnisliste und ESV-Datei gelten nach einer Klassenänderung weiter als erledigt | `src/app/seiten.cpp` | offen |
| UX3-3 | „Neu auslosen …“ ist in einer getanzten, beendeten Runde aktiv | `src/app/runden.cpp` | offen |
| UX3-4 | Wettbewerbsart lässt sich im laufenden, gewerteten Turnier ohne Rückfrage ändern | `src/app/seiten.cpp` | offen |
| OP-3 | Reiter „Runden“ kennt die Entscheidung der Chairperson am Finalschnitt nicht | `src/app/runden.cpp` | offen |
| R2-FL-1 | Am Turnierende rutschen die Knöpfe der offenen Punkte beim Verschmälern oder bei größerer Schrift aus der Liste. | `src/app/ablaufseite.cpp`, `src/app/layoutselbsttest.cpp` | offen |
| R2-FL-2 | Der Dialog „Wertungsrichter: Ausfall / Tausch“ wird bei großer Schrift höher als der Bildschirm. | `src/app/ablaufseite.cpp`, `src/app/layoutselbsttest.cpp` | offen |
| R2-FL-3 | Wächst ein Dialog durch Qt selbst, rückt er nicht nach oben und ragt unten hinaus. | `src/app/fenstergroesse.cpp` | offen |
| R2-FL-4 | Bei 150 % Schrift zeigt die Rundenansicht keine Zeile der Auswertung, und das Fenster ist zu hoch. | `src/app/layoutselbsttest.cpp`, `src/app/runden.cpp` | offen |
| R2-FL-5 | Bei 150 % Schrift quetscht der Standtext den Zeitplan, die unteren Knöpfe sind abgeschnitten. | `src/app/zeitplanseite.cpp` | offen |
| R2-FL-6 | Bei 150 % Schrift macht „Starter“, „Nach Turnieren“ das Hauptfenster breiter als den Bildschirm. | `src/app/layoutselbsttest.cpp`, `src/app/seiten.cpp`, `src/app/stammseiten.cpp` | teilweise: src/app/stammseiten.cpp:1035-1136 und seiten.cpp:2478 Knopfzeilen brechen um (6232d3b3, nach e245890); layoutselbsttest.cpp:241-250 „Starter nach Turnieren, breitere Schrift“ prüft nur ca. 5 % breiter, nicht 150 % (ob Code noch fehlt, ungeprüft) |
| R2-MOD-4 | Beim Abschließen fehlt der Hinweis, dass das Ergebnis sofort auf dem Saalmonitor erscheint. | `src/app/ablaufseite.cpp`, `src/app/uebersetzungen/tanzturnier_en.ts` | offen |
| R2-KW-6 | Beim Löschen eines Turniers mit bezahlten Meldungen erwähnt die Rückfrage das Geld nicht. | `src/app/seiten.cpp` | offen |
| R2-DB-3 | Jedes offene Turnierfenster belegt rund 18 MB, nichts schließt sie oder warnt. | `src/app/hauptfenster.cpp` | offen |
| R2-TQ-1 | 26 von 54 geprüften Knöpfen und Feldern im Turnierablauf löst kein Test aus, darunter Ausfall, Rückzug, Nachrücken und Wieder öffnen. | `src/app/ablaufseite.h`, `src/app/ablaufwerkzeugselbsttest.cpp`, `src/app/erfassungsselbsttest.cpp` | teilweise: Seit dem Befund neu bedient: „Ausfall / Disqualifikation“ (src/app/ablaufwerkzeugselbsttest.cpp:313, rundenselbsttest.cpp:77), (Hoffnungsrunde samt Zurücknehmen, hoffnungsrundenselbsttest.cpp:189-209, war schon vorher bedient). Kein Test drückt (Zeilen src/app/ablaufseite.cpp): „Korrektur: Turnier wieder öffnen“ :2307, „Paar zieht zurück“ :1151, „Paar nachrücken lassen“ :1152, „Rückzug zurücknehmen“ :1194 und „Ausfall/Tausch zurücknehmen“ :1495 (nur Funktion, erfassungsselbsttest.cpp:2139,2152), „Nachrücken zurücknehmen“ :1196, „Vermerk entfernen“ :1498, „Stichrunde entfernen“ :1810, „Kleines Finale zurücknehmen“ :1770, „Trotzdem abschließen“ :2311, „Wertungsrichter einchecken“ :616 |
| R2-TQ-3 | Kein Test schließt das Programm mit offener Veranstaltung. | `src/app/erfassungsselbsttest.cpp` | offen |
| R2-TQ-6 | Sperrabgleich und Aufstellungsprüfung vor dem Rundenstart sind nur im Kern getestet, nicht über den Knopf. | `src/app/ablaufformationselbsttest.cpp`, `src/app/erfassungsselbsttest.cpp` | offen |
| R2-TQ-7 | Einige Tests zu behobenen Befunden prüfen nur die Funktion, nicht den Weg über die Oberfläche; ein Rückbau dort fiele nicht auf. | `src/app/erfassungsselbsttest.cpp` | offen |
| R2-TQ-9 | Weitere Bedienelemente wie Kreuzvorgabe, Genehmigung und „läuft“ können ausfallen, ohne dass ein Test anschlägt. | `src/app/erfassungsselbsttest.cpp` | offen |

### Check-in, Startgeld, Personal

| Kennung | Befund | Fundstelle | Stand |
|---|---|---|---|
| R2-GV-2 | Ein krank abgemeldeter Wertungsrichter erscheint in der Startwarnung nur als „noch nicht eingecheckt“. | `src/kern/checkin.cpp` | offen |
| R2-GV-3 | Checkt ein gemeldetes Paar nach dem ersten Zettel ein, meldet niemand, dass es nicht mittanzt. | `src/kern/nachtrag.cpp` | offen |
| R2-GV-5 | Ein kranker Wertungsrichter muss in jedem Turnier einzeln ersetzt werden. | `src/app/personalplanseite.cpp`, `src/kern/personalplan.cpp`, `src/kern/personalplan.h` | offen |
| R2-CH-2 | Der Check-in bietet Paaren zum Nachmelden auch Formationsturniere und fremde Startgruppen oder Klassen ohne Hinweis an. | `src/app/checkin.cpp`, `src/kern/checkin.cpp` | offen |
| R2-CH-3 | „Buchung zurücknehmen“ bleibt grau, obwohl die Buchung markiert ist. | `src/app/startgeld.cpp` | offen |
| R2-CH-4 | Eine versehentliche Nachmeldung lässt sich am Check-in nicht zurücknehmen; das Startgeld bleibt offen. | `src/app/checkin.cpp`, `src/kern/checkin.cpp`, `src/kern/checkin.h`, `src/netz` | offen |
| R2-UX-8 | Der Check-in hat keine Ansicht „nur offene“, und gleichnamige Turniere sind nicht zu unterscheiden. | `src/app/checkin.cpp`, `src/app/checkin.h` | offen |
| CH3-2 | Abmeldung nach angelegter, noch nicht begonnener erster Runde bleibt ohne Hinweis an den Helfer | `src/app/checkin.cpp`, `src/kern/nachtrag.cpp` | offen |
| R2-KW-4 | Der Abrechnung fehlen Summen je Tag, Kasse und Verein, ein Kassensturz und eine Sammelzahlung. | `src/app/checkin.cpp`, `src/druck/startgeldlisten.cpp`, `src/kern/startgeld.cpp`, `src/kern/startgeld.h` | offen |
| R2-KW-5 | Buchungen lassen sich ohne Rückfrage und Grund zurücknehmen; eine Teilerstattung ist nicht buchbar. | `src/app/startgeld.cpp`, `src/app/startgeld.h`, `src/kern/startgeld.cpp`, `src/kern/startgeld.h` | offen |
| R2-KW-7 | Überzahlungen durch Tippfehler, etwa 1250 statt 12,50, werden ohne Rückfrage gebucht. | `src/app/startgeld.cpp:328` | behoben: src/app/startgeld.cpp:375-380 Betrag über dem offenen verlangt „Trotzdem buchen“ (c2276434, nach e245890); Test: checkinselbsttest.cpp:452-453 „Startgeld: über den offenen Betrag hinaus nur nach Rückfrage“ |
| R2-KW-8 | Die Suche im Startgeldfenster filtert die Zeilen, die Summe darunter gilt aber weiter für alle. | `src/app/startgeld.cpp` | offen |
| R2-KW-10 | Wählt man die Gebühr „abweichend“, gilt sofort 0,00 Euro, bevor ein Betrag eingetragen ist. | `src/app/startgeld.cpp` | offen |
| R3-FL-2 | Meldungen der Kasse im Check-in liegen außerhalb des sichtbaren Bereichs | `src/app/checkin.cpp`, `src/app/layoutselbsttest.cpp`, `src/app/startgeld.cpp` | offen |
| R2-WC-4 | Bei WDSF-Turnieren zeigen Check-in und Wertungsrichterauswahl statt der Nation nur eine leere Vereinsspalte. | `src/app/ablaufseite.cpp`, `src/app/checkin.cpp` | offen |

### Druck, Web, Saalmonitor, Moderation

| Kennung | Befund | Fundstelle | Stand |
|---|---|---|---|
| R2-MT-4 | Das Tablet warnt vor jeder Siegerehrung gleich, ob das Ergebnis feststeht oder nicht, und listet von Platz 1 abwärts. | `src/server/leitungsdaten.cpp`, `src/server/web/app.js` | teilweise: src/server/web/app.js:1043 nur „nicht abgeschlossen“ (auch bei feststehendem Ergebnis), neu ist die Stichrundenwarnung :1044; Liste weiter ab Platz 1 (:1049) |
| R2-MT-6 | Die Tanzfolge der Endrunde steht weder auf dem Tablet noch auf einer Moderationsliste. | `src/druck/moderationslisten.cpp`, `src/server/leitungsdaten.cpp`, `src/server/web/app.js` | offen |
| R2-MT-7 | Auf dem Tablet fehlen Nation und Landesverband der Paare und Wertungsrichter, die das Papier nennt. | `src/server/leitungsdaten.cpp`, `src/server/web/app.js` | offen |
| R2-MT-8 | In der Vorrunde abgehakte Paare erscheinen auf dem Tablet auch zur Endrunde schon als vorgestellt. | `src/server/web/app.js:913` | behoben: src/server/web/app.js:929 Häkchenschlüssel enthält die Runde (bee135fe); Test tests/behave/webseiten/turnierleitung.feature:56 „Häkchen gelten je Runde“ |
| R2-MT-9 | Vorstellungs- und Siegerehrungsliste sind zum Ablesen am Mikrofon mit 9 Punkt zu klein gedruckt. | `src/druck/druck.h`, `src/druck/kombinationslisten.cpp`, `src/druck/moderationslisten.cpp`, `src/druck/zeichnen.cpp` | offen |
| R2-MT-10 | Fällt ein Paar mitten in der Runde aus, steht es auf Tablet und Nachdruck in den späteren Tänzen ohne Kennzeichen. | `src/druck/listen.cpp`, `src/server/leitungsdaten.cpp`, `src/server/web/app.js` | offen |
| R2-MT-11 | Das Tablet nennt nur die Zahl der erfassten Wertungszettel, nicht, welche Wertungsrichter noch fehlen. | `src/server/leitungsdaten.cpp`, `src/server/web/app.js` | offen |
| R2-MT-12 | Das Tablet nennt keine Zeit der Auslosung; ein überholter Papierzettel ist deshalb nicht zu erkennen. | `src/server/leitungsdaten.cpp`, `src/server/web/app.js` | offen |
| R2-MT-13 | Bei gestörter Verbindung reagieren die Reiter des Tablets nicht, und das Alter des angezeigten Standes fehlt. | `src/server/web/app.js` | offen |
| R2-MT-14 | Tablet, Programm und Zeitplan nennen die Turnierform nicht; zwei verschiedene Turniere heißen dort gleich. | `src/server/monitorfolge.cpp` | offen |
| R2-MOD-3 | Ein einziges WDSF-Turnier stellt Saalmonitor, Zeitplan und Tablet für alle Turniere auf Englisch. | `src/kern/stammdaten.cpp`, `src/server/webserver.cpp`, `tests/tst_stammdaten.cpp` | offen |
| R2-AG-5 | Bei WDSF-Disqualifikation fehlt das „D“ am Platz in Ausgeschiedenenliste, Qualifikationsübersicht, Video und TV-Datei. | `src/app/videoszene.cpp`, `src/druck/listen.cpp`, `src/druck/unterlagen.cpp`, `src/tvexport/tvexport.cpp` | offen |
| R2-UX-7 | Der gedruckte Turnierbericht enthält interne Programmkennungen wie „skating@1“. | `src/druck/uebersetzung.cpp`, `src/druck/unterlagen.cpp` | offen |
| R2-DB-4 | Der Saalmonitor wird um Mitternacht leer, auch bei laufendem Turnier. | `src/server/monitorfolge.cpp` | offen |
| AA3-1 | Feed einer AJS-24-Endrunde nennt als Wertung jedes Wertungsrichters "0" | `src/feed/feed.cpp`, `tests/tst_feed.cpp` | offen |
| MT3-1 | Siegerehrungsliste und Urkunden drucken „1.–2.“, obwohl über die Stichrunde noch nicht entschieden ist | `src/druck/moderationslisten.cpp`, `src/druck/urkunden.cpp`, `src/kern/stichrunde.cpp` | offen |
| MT3-2 | Reißt das WLAN lautlos ab, zeigt das Tablet keinen Hinweis | `src/server/web/app.js`, `src/server/webserver.cpp` | offen |
| MT3-3 | Nach Ausfall oder Tausch nennen Besetzung und „Offizielle des Turniers“ den falschen Wertungsrichter | `src/druck/wertungslisten.cpp`, `src/server/leitungsdaten.cpp` | offen |
| MT3-4 | Stichrunde um einen Meisterschaftsplatz: Das Tablet weiß nichts davon, und kein Ausdruck nennt vorab die Namen | `src/druck/moderationslisten.cpp`, `src/kern/vorstellung.cpp`, `src/server/leitungsdaten.cpp`, `src/server/web/app.js` | offen |
| MT3-5 | „Qualifizierte Paare“ zählt Freilose mit und nennt „0“ Kreuze; bei absoluter Wertung steht bei allen „0“ | `src/druck/listen.cpp`, `src/druck/tst_druck.cpp` | offen |
| MT3-6 | Wer einmal eine Runde antippt, bleibt am Tablet auf ihr stehen | `src/server/web/app.js` | offen |
| MT3-7 | Siegerehrungsliste einer Formation endet beim Großen Finale | `src/druck/moderationslisten.cpp`, `src/kern/kombiniert.cpp` | offen |
| OP-1 | Webseite, Saalmonitor, Feed, Video: nach Wertungskorrektur altes Feld mit neuen Kreuzen ohne Hinweis | `src/app/videoszene.cpp`, `src/feed/feed.cpp`, `src/html/htmlexport.cpp`, `src/server/monitorfolge.cpp` | offen |
| OP-2 | Regionalliga Formation nach „Finals anlegen“: Aushang und Saalmonitor nennen das Kleine Finale nicht | `src/druck/listen.cpp`, `src/server/monitorfolge.cpp` | offen |
| OP-4 | WDSF-Formation (AJS): „Qualifizierte Formationen“ druckt 0 Kreuze, „Wertungstabelle gesamt“ 0,000 | `src/druck/listen.cpp`, `src/druck/wertungslisten.cpp` | offen |
| OP-6 | Webseite: Finaltabelle rundet AJS-Punkte auf eine Stelle | `src/html/htmlexport.cpp` | offen |
| R2-DTV-1 | Die Webseite zeigt bei Deutschen Meisterschaften, Deutschland-Cups und Ranglistenturnieren schon vor dem Start Startnummern, was die TSO verbietet. | `src/html/htmlexport.cpp`, `src/html/htmlexport.h` | offen |
| R2-DTV-Z-01 | Die gedruckte Wertungstabelle der Endrunde zeigt bei Gleichstand einen anderen Rechenweg als die TSO; die Plätze stimmen. | `src/druck/listen.cpp`, `src/druck/tst_druck.cpp` | offen |
| R2-DTV-Z-02 | Bei kombinierten Turnieren fehlen im Teilergebnis die Zahl der geschlagenen Paare und im Aushang der Platz in der eigenen Startgruppe. | `src/druck/listen.cpp`, `src/kern/auswertung.cpp` | offen |
| R2-DTV-Z-03 | Bei papierhafter Durchführung fehlt auf den DTV-Unterlagen die Unterschriftslinie für die Chairperson. | `src/druck/unterlagen.cpp` | offen |

### Video und Digi-Apps

| Kennung | Befund | Fundstelle | Stand |
|---|---|---|---|
| R2-TV-1 | Die Einblendungen „Zeitplan“ und „Als Nächstes“ zeigen bei WDSF-Turnieren deutsche Rundennamen. | `src/app/videoszene.cpp` | behoben: Zeitplan/Als Nächstes rechnen in der Sendesprache (34c24b4c); tst_videotexte::zeitplanBeiDerWdsfEnglisch, Gegenprobe rot. |
| R2-TV-2 | Der Spaltenkopf „Cha Cha Cha“ ist in englischen Wertungstafeln oben und unten abgeschnitten. | `src/app/videozeichnen.cpp` | behoben: Spaltenkopf höchstens zwei Zeilen (05834de6); Selbsttest videofolge, Gegenprobe rot. |
| TV3-1 | Kombinierte Turniere laufen unter nur einer Klasse, und Plätze widersprechen dem späteren Ergebnis | `src/app/videoautomatik.cpp`, `src/app/videopruefstand.cpp`, `src/app/videoszene.cpp` | behoben: Runden-Einblendungen und Automatik nennen beide Klassen, Paar die eigene, Ausgeschiedene „gemeinsam Platz“, Wertung „gemeinsam gewertet“ (ab6e57b2); tst_endstand::videoNenntBeideKlassen, Gegenprobe rot. Offen bleibt der Teilpunkt: im Partnerturnier selbst bleiben Tanz/Einteilung/Qualifizierte/Ausgeschiedene/Zwischenstand leer. |
| TV3-2 | Nach einem Rückzug nennt die Einblendung zu viele Paare | `src/app/videopruefstand.cpp`, `src/app/videoszene.cpp` | behoben: Tanz zählt antretende Paare, Qualifizierte ohne Zurückgezogene (434309a6); tst_endstand::videoZaehltNachRueckzug, Gegenprobe rot. |
| TV3-3 | Im Solotanz blättert „nächstes Paar“ nach Startnummer statt nach der Startfolge | `src/app/videofenster.cpp` | behoben: Paarliste im Solotanz nach Startfolge, Neufüllen beim Tanzwechsel (05834de6); Selbsttest videofolge, Gegenprobe rot. |
| R2-WT-1 | Die Digi-Apps verschieben die Wertungsfelder schon nach einer einzigen verlorenen Abfrage; ein Tipp kann das falsche Paar treffen. | `mobil/android/app/src/main/java/de/tanzturnier/digi/Wertung.kt`, `mobil/ios/Digi/Wertung.swift` | behoben: Apps: Hinweis erst nach 5 s Fehler bzw. 9 s Stille wie Web, danach 350 ms kein Tipp (164acb5e); Szenario in tests/digi-ablauf.json (Kotlin und Swift), Gegenprobe rot; die Tipp-Sperre in der Ansicht selbst ist nur übersetzt, nicht am Gerät geprüft. |
| WR-1 | Nach einem Ausfall in der Endrunde steht "5 von 5 Plätzen", ein Paar hat aber keinen Platz und "Tanz bestätigen" bleibt grau | `mobil/android/app/src/main/java/de/tanzturnier/digi/Regeln.kt`, `mobil/ios/Digi/Regeln.swift`, `src/server/web/digi/digi.js`, `tests/digi-regeln.json` | behoben: vergeben zählt nur 1..n in Web, Kotlin, Swift (fa01c9c7); tests/digi-regeln.json, Web-Läufer neu in tests/digi-live.mjs, Gegenprobe rot in allen dreien. |

### TAF

| Kennung | Befund | Fundstelle | Stand |
|---|---|---|---|
| R2-AG-6 | Das Web-Endergebnis eines TAF-Battles zeigt nur Platz 1 und 2; Platz 3 und 4 fehlen. | `src/server/webserver.cpp:248` | zurückgestellt: TAF ist zurückgestellt (Nutzer, 31.12.2026) |
| R2-TAF-01 | Im Orientalischen Tanz lässt das Programm für Kinder und Junioren Klassen und Tanzarten zu, die das TAF-Reglement ausschließt. | `regelwerk/taf-2027.json:8599` | zurückgestellt: TAF ist zurückgestellt (Nutzer, 31.12.2026) |
| R2-TAF-02 | Beim All-Style-Battle lassen sich höchstens 16 Starter in die K.-o.-Runden übernehmen, obwohl das Reglement größere Runden nennt. | `regelwerk/taf-2027.json:15671` | zurückgestellt: TAF ist zurückgestellt (Nutzer, 31.12.2026) |
| R2-TAF-03 | Der vorgeschriebene Showtitel fehlt auf Startliste und Vorstellungsliste; bei Solo und Duo lässt er sich nicht eingeben. | `src/kern/modell.h:92` | zurückgestellt: TAF ist zurückgestellt (Nutzer, 31.12.2026) |
| R2-TAF-04 | Ausdrucke von Battle-Vorrunden nennen Kreuze und Kreuzvorgabe, obwohl dort mit Punkten gewertet wird. | `src/druck/listen.cpp:1639` | zurückgestellt: TAF ist zurückgestellt (Nutzer, 31.12.2026) |

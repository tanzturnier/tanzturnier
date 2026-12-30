# Unabhängige Prüfung vom 30.12.2026

Geprüft wurde der Stand `02ec91cac12d9b53e0221dc36e4a2d662557412f` (main) mit allen 22 Prüfern aus `.claude/agents`. Bei der Prüfung wurde am Programm nichts geändert. Was danach behoben wurde, steht im Nachtrag zu Abschnitt 1.

## 1. Ergebnis

| Schwere | Anzahl |
|---|---|
| P0 | 1 |
| P1 | 19 |
| P2 | 90 |
| P3 | 48 |

Die Rechnung selbst hält: Skating, absolute Wertung und Rundenpläne stimmen mit den Gegenrechnungen der Prüfer ohne Abweichung überein (Abschnitt 7). Die schweren Befunde liegen in den Ausgaben kombinierter Turniere, im Mehrplatzbetrieb bei Störungen und in Eingaben, die still verloren gehen.

Der P0 und alle P1 sind selbst nachgestellt oder am Code belegt; die Zeile „Beleg“ sagt, was davon zutrifft. P2 und P3 stehen so, wie die Prüfer sie belegt haben, sie sind nicht noch einmal nachgestellt.

### Nachtrag: Stand der Behebung (2026-12-30)

Der P0 und die P1 sind behoben, jeder mit einem automatischen Test. Ausgenommen sind P1-5 und P1-6: Das Netz ohne Kopplungscode ist eine Entscheidung des Nutzers (`architektur/mehrplatz.md`). Zu P1-2 gilt bis zu einer anderen Auskunft: Der Platz des disqualifizierten Paares bleibt frei (Regelfrage 1). Zu P1-3 steht die Annahme TAF-A51 in `wettbewerbsarten/taf-disziplinen.md`. Zu P1-7 ist das Werten im Browser ab Werk aus; verschlüsselt ist es weiterhin nicht. Die iOS-Änderung zu P1-9 prüft erst die CI. P2 und P3 sind nicht bearbeitet.

## 2. P0

### Kombiniertes Turnier: Urkunden, Siegerehrung, Video und Medaillenspiegel nennen die falschen Sieger

- **Ablauf:** Demo-Turniertag, Junioren II B Latein zusammen mit Jugend B Latein getanzt, beide abgeschlossen.
- **Erwartet:** je Startgruppe eigene Plätze (TSO F I 7.1.10). Sieger der Junioren II B ist Nr. 20, Sieger der Jugend B ist Nr. 27.
- **Tatsächlich:** Die Urkunde „Junioren II B, 1. Platz“ geht an Nr. 27, also an ein Paar der Jugend B. Nr. 20 bekommt den 4. Platz. Siegerehrungsliste, Video und Medaillenspiegel folgen derselben gemeinsamen Rangliste. Für die Jugend B gibt es weder Urkunden noch Siegerehrungsliste. Keine Warnung.
- **Gegenprobe:** Teilergebnis in der Ergebnisliste, Saalmonitor, `paare.html`, Live-Feed und ESV-Datei sind richtig.
- **Fundstelle:** `src/druck/urkunden.cpp:606`, `src/druck/moderationslisten.cpp:51`, `:141`, `:260`, `src/app/videoszene.cpp:1313`, `:1424`. Sie nutzen nur das Gesamtergebnis, nie `teilergebnisse` (`src/kern/kombiniert.cpp:563`).
- **Beleg:** ausgeführt, selbst nachgestellt. Gefunden von ausgaben und publikum.
- **Abgleich:** neu.

## 3. P1

### P1-1 Webübersicht nennt bei kombinierten Turnieren den falschen Sieger

HTML-Export des Demo-Turniertags, `index.html`: „Junioren II B Latein … Platz 1“ nennt Nr. 27, den Sieger der Jugend B. Die Zeile der Jugend B nennt niemanden. Gleiche Ursache wie beim P0.

- **Fundstelle:** `src/html/htmlexport.cpp:1351`
- **Beleg:** ausgeführt, im Export selbst nachgesehen. Gefunden von publikum.
- **Abgleich:** neu.

### P1-2 DTV: Nach einer Disqualifikation in Vor- oder Zwischenrunde rücken die Paare dahinter auf

10 Paare, Endrunde mit 6, Nr. 8 nach der Vorrunde disqualifiziert: Nr. 9 wird 8., Nr. 10 wird 9. Nach TSO C 19.1, letzter Satz, bleibt der Platz unbesetzt. In der Endrunde macht das Programm es so. Derselbe Absatz sagt aber auch „als hätte es nicht am Turnier teilgenommen“, siehe Regelfrage 1.

- **Fundstelle:** `src/kern/gesamtergebnis.cpp:99`, `src/kern/rundenablauf.cpp:801`; `tests/tst_gesamtergebnis.cpp:144` schreibt das Aufrücken fest
- **Beleg:** ausgeführt. Gefunden von dtv-regelwerk, skating, beisitzer.
- **Abgleich:** neu. Festlegung F4 und Fund A1 in `pruefung-regelkern.md` betreffen nur die Endrunde.

### P1-3 TAF: Vorschlag lässt Starter mit Majorität ausscheiden, ohne darauf hinzuweisen

Eigene Musik, 20 Starter, 14 mit Majorität: Vorbelegt sind 12. Dass Nr. 13 und 14 eine Majorität haben, steht nirgends. 14 läge im Spielraum (L.3.2) und ist von Hand wählbar.

- **Fundstelle:** `src/kern/formation.cpp:404-470`
- **Beleg:** Vorschlag ausgeführt, Vorbelegung im Fenster gelesen. Gefunden von taf-regelwerk.
- **Abgleich:** neu. Die Annahmen TAF-A1 und A47 regeln diesen Fall nicht; die dort offene TAF-Frage zu L.3.2 b ist eine andere.

### P1-4 WDSF-Import verwirft alle Teams außer bei „Formation“

EM Hip Hop Choreography Small Team mit 14 Teams: Die Art wird erkannt, 0 Meldungen kommen an. Ebenso Synchro, Choreographic, Stage, Disco und Team Match. Von Hand angelegte Teams haben keine WDSF-Kennung, damit hält das Hochladen an.

- **Fundstelle:** `src/wdsf/wdsfimport.cpp:518`, `:772`; `src/wdsf/wdsfupload.cpp:389`
- **Beleg:** am Code belegt; Import vom Prüfer mit erfundenen Daten ausgeführt. Gefunden von wdsf-regelwerk.
- **Abgleich:** neu. `wdsf-wettbewerbsarten-pruefung-2027.md` führt W6 (Zuordnung der Art) als behoben, die Teams fehlen weiter.

### P1-5 Netz ohne Kopplungscode: Jeder im selben Netz kann die ganze Veranstaltung lesen

Das Programm stellt eine gespeicherte Veranstaltung ab Werk von selbst bereit. Das Ersatzgeheimnis ergibt sich aus der angekündigten Kennung. Wer das Programm hat, bekommt Namen, auch von Kindern, Zahlungen und laufende Wertungen.

- **Fundstelle:** `src/app/netzbetrieb.cpp:490`, `:1283`, `:1379`
- **Beleg:** am Code belegt, kein Angriff ausgeführt. Gefunden von datenschutz.
- **Abgleich:** durch Entscheidung erledigt: Nutzervorgabe vom 20.12.2026 (mehrplatz.md 15). Nicht in den vier Dateien.

### P1-6 Netz ohne Kopplungscode: Auch Änderungen sind möglich

Turnierliste, Stammdaten, Flächen und Check-in nimmt der Hauptrechner ohne Freigabe an. Für Turniere mit Wertungen fragt er, die Rechnerkennung nennt der Anfragende aber selbst.

- **Fundstelle:** `src/app/netzbetrieb.cpp:924`, `:2688`
- **Beleg:** am Code belegt, kein Angriff ausgeführt. Gefunden von datenschutz.
- **Abgleich:** durch Entscheidung E7 vom 29.12.2026 erledigt (mehrplatz.md 16.6, Grenze in 16.7 genannt). Nicht in den vier Dateien.

### P1-7 Wertung im Browser läuft unverschlüsselt und ist ab Werk an

PIN, Sitzung und Wertung gehen offen durchs WLAN. Wer die Sitzung mitliest, kann als dieser Wertungsrichter abgeben. Die App verschlüsselt.

- **Fundstelle:** `src/app/hauptfenster.cpp:2377`; `src/server/digidienst.cpp:1892`
- **Beleg:** am Code belegt, kein Mitschnitt. Gefunden von datenschutz.
- **Abgleich:** neu gegenüber den vier Dateien. Offengelegt in `SECURITY.md`, TLS steht in `digitale-wertung.md` als offen; eine Entscheidung zur Vorgabe „an“ fand ich nicht.

### P1-8 Entscheidungen des Turnierleiters fehlen ohne Hinweis in der ESV-Datei

`vorkommnisse` enthält von den Vermerken nur „Wertungsgericht“ und „Chairperson“. Schnitt, Entscheidung, Korrektur, Ausfall und Nachrücken fehlen, der gedruckte Bericht hat sie. TSO C 16.3.2, C 16.5.1.

- **Fundstelle:** `src/esv/ergebnis.cpp:1258`
- **Beleg:** am Code belegt; vom Prüfer ausgeführt. Gefunden von dtv-zertifizierer.
- **Abgleich:** neu.

### P1-9 Team Match lässt sich in keiner der beiden Digi-Apps werten

Android und iOS kennen `notensumme@1` nicht und raten zum Aktualisieren, was nicht hilft. Im Browser geht es.

- **Fundstelle:** `mobil/android/app/src/main/java/de/tanzturnier/digi/Regeln.kt:104`, `mobil/ios/Digi/Regeln.swift:121`
- **Beleg:** am Code belegt, Apps nicht gestartet. Gefunden von tablet.
- **Abgleich:** neu. W2 (Team Match) gilt dort als behoben.

### P1-10 Stichrunde zur Meisterschaftsqualifikation bleibt gültig, obwohl ihre Grundlage entfallen ist

Nach einer Disqualifikation oder einer Kreuzkorrektur nennt der Turnierbericht weiter „Berechtigt: Nr. 107, 108“, obwohl 107 disqualifiziert oder nur noch Neunter ist. Kein Hinweis, „Weiter“ ist frei. TSO F I 6.5.6.1.

- **Fundstelle:** `src/kern/stichrunde.cpp:389`, `src/kern/modell.h:697`, `src/kern/ablauf.cpp:1920`
- **Beleg:** ausgeführt. Gefunden von beisitzer.
- **Abgleich:** neu.

### P1-11 Abgelöster alter Hauptrechner ernennt sich selbst neu und verdrängt den Ersatz

Hört der alte Rechner den Ersatz rund 5 Sekunden nicht, stellt er mit höherer Amtszeit neu bereit. Die Arbeitsplätze wechseln zu ihm und zeigen grün den alten Stand.

- **Fundstelle:** `src/app/netzbetrieb.cpp:3705-3712`
- **Beleg:** ausgeführt (5,2 s nach Beginn des Aussetzers). Gefunden von netzwerk.
- **Abgleich:** neu; verwandt mit NP-1 und NP-6 in `pruefung-2026-12-30.md`.

### P1-12 Korrektur am Hauptrechner wird nach verlorener Bestätigung still überschrieben

Verbindung reißt vor der Bestätigung, der Hauptrechner korrigiert, der Arbeitsplatz kommt zurück und gibt weiter ein: Die Korrektur ist weg, Ampel grün. Bei 5 und 15 ms Verzögerung richtig, bei 30, 50, 100 und 200 ms falsch.

- **Fundstelle:** `src/app/netzbetrieb.cpp:2186`, `:2951`
- **Beleg:** ausgeführt. Gefunden von netzwerk.
- **Abgleich:** neu.

### P1-13 Mit Kopplungscode arbeiten zwei Hauptrechner derselben Veranstaltung grün nebeneinander

Beide nehmen Eingaben an, dasselbe Turnier hat danach zwei Stände. Die Statuszeile nennt den Konflikt nicht, obwohl mehrplatz.md 15 Nr. 7 das zusagt.

- **Fundstelle:** `src/netz/knoten.cpp:290-293`, `src/app/netzbetrieb.cpp:3554`
- **Beleg:** ausgeführt. Gefunden von netzwerk.
- **Abgleich:** neu.

### P1-14 Gedruckter Turnierbericht schneidet Vorkommnisse und Vermerke ab

Vorkommnisse enden nach einer Zeile, Vermerke nach drei. Dabei fällt auch weg, wer entschieden hat. TSO C 16.3.2.

- **Fundstelle:** `src/druck/unterlagen.cpp:480`, `src/druck/zeichnen.cpp:282-295`, `:536`
- **Beleg:** am Bildschirmfoto des Prüfers und am Code belegt. Gefunden von turnierleiter.
- **Abgleich:** neu.

### P1-15 Korrektur erzeugt Gleichstand am Schnitt, die Folgerunde wird nicht als abweichend erkannt

Platz 6 und 7 haben nach der Korrektur gleich viele Kreuze, einer steht in der Endrunde, der andere nicht. Die vorgesehene Warnung bleibt aus. TSO F I 6.5.4.3.

- **Fundstelle:** `src/kern/ablauf.cpp:144-158`, `:1047`, `:1084`; `src/app/runden.cpp:895`
- **Beleg:** am Bildschirmfoto des Prüfers und am Code belegt. Gefunden von turnierleiter.
- **Abgleich:** neu.

### P1-16 Bestätigte Check-ins verschwinden still, wenn am Hauptrechner ein älterer Stand geöffnet wird

60 Paare gebucht und bestätigt, Absturz, Sicherung geöffnet: 0 von 60 sind noch da, alle Ampeln grün, keine Meldung. Für Turniere gibt es diese Prüfung, für Check-ins nicht.

- **Fundstelle:** `src/app/netzbetrieb.cpp:1115`
- **Beleg:** ausgeführt. Gefunden von grossveranstaltung.
- **Abgleich:** neu.

### P1-17 Große Kreuzrunde: Eingabereihenfolge passt nicht zum gedruckten Zettel

60 Paare, 5 Tänze: Gedruckt wird je Tanz ein Blatt mit allen Nummern. Am Bildschirm springt die Marke nach 15 Paaren zum nächsten Tanz, Kreuze landen im falschen Tanz. Nach den Zettelmaßen betrifft das 5 Tänze ab 46 Paaren und 10 Tänze ab 31.

- **Fundstelle:** `src/app/ablaufseite.cpp:296`, `src/druck/listen.cpp:851`
- **Beleg:** am Bildschirmfoto des Prüfers und am Code belegt. Gefunden von protokoll.
- **Abgleich:** neu. „Bewusst so“ in `offene-punkte.md` sagt, die Eingabe folge dem gedruckten Zettel; für große Felder stimmt das nicht.

### P1-18 Programm zweimal gestartet: Eingaben überschreiben sich still

Beide Fenster öffnen dieselbe Veranstaltung ohne Hinweis. Drei Check-ins aus dem zweiten Fenster waren weg, sobald das erste gespeichert hatte.

- **Fundstelle:** `src/app/hauptfenster.cpp:2896`, `src/daten/speicher.cpp:2340`
- **Beleg:** ausgeführt, ohne Netz. Gefunden von vereins-admin.
- **Abgleich:** neu.

### P1-19 Mausrad über der Startliste verstellt Anwesenheit und Meldung

Zwei Raststufen setzten ein Finalpaar auf „fehlt unentschuldigt“ und ein anderes auf „abgemeldet“, ohne Rückfrage. Bericht und Startliste mit Ergebnis übernehmen es. Vor dem Start entstand die Vorrunde mit 10 statt 11 Paaren. Gesehen unter Linux.

- **Fundstelle:** `src/app/seiten.cpp:2391-2415`, `:1225`; vorhandene Sperre `src/app/ablaufseite.cpp:158`
- **Beleg:** am Bildschirmfoto des Prüfers und am Code belegt. Gefunden von ux.
- **Abgleich:** neu.

## 4. Zurückgestuft, zusammengeführt, verworfen

- **Neue Felder ohne neue Formatnummer (P1 auf P2):** Der Leser verhält sich wie gemeldet. Die Versionsgeschichte grenzt es aber ein: Der Paketlauf vom 29.12., 17:34 UTC, kannte die neuen Felder nicht, der nächste erfolgreiche vom 30.12., 01:21 UTC, schon. `begegnungen`, `siegerWeiter` und `partner` stehen nur in TAF-Dateien, und die lehnt der ältere Stand wegen Format 5 ab. Übrig bleiben Relegation und Stichrunden bei JMC und Formation. Ob die Pakete je auf Turnierrechnern liefen, ist nicht bekannt.
- **Nachmelden ohne Prüfung des Turniers (P1 auf P2):** Die Tatsache ist belegt. Der Fehler ist vor dem Start sichtbar und am Hauptrechner zu berichtigen.
- **Zusammengeführt:** Disqualifikation (drei Prüfer), kombiniertes Turnier (zwei), beschädigte Datei (drei), Wertungsrichterzahl, Silvester, Standardsatz im Bericht, erneutes Auslosen, Digi-Protokoll (je zwei). Bei verschiedener Einstufung gilt die höhere.
- **Verworfen:** Fehlschlag des Selbsttests „Speichern in schreibgeschützten Ordner scheitert sichtbar“. Er lief hier als root, dem der Schreibschutz nicht gilt; das ist die Vermutung dreier Prüfer, nicht nachgeprüft. Ebenso verworfen: Einzelbilder des Fensterprüfers, die am stehenden Fenster nicht auftraten, und die nicht auswertbare AJS-Formation im Zufallslauf, vermutlich eine Grenze des Prüfprogramms.

## 5. P2 und P3 nach Gruppen

„Dort“ meint in der Spalte Abgleich die vier älteren Dokumente: `pruefung-2026-12-30.md`, `offene-punkte.md`, `pruefung-regelkern.md`, `wdsf-wettbewerbsarten-pruefung-2027.md`. An den Schweregraden wurde nach deren Lektüre wegen des Inhalts nichts geändert. Die Rückstufung zum Dateiformat stützt sich auf die Versionsgeschichte, die ebenfalls erst danach gelesen wurde.

### DTV-Regeln und Turnierablauf

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **Aufstieg durch Beschluss bei gemeinsamer und kombinierter Landesmeisterschaft falsch**<br>Das Programm prüft nur den Gesamtplatz und die Klasse des führenden Turniers. B-Paare in der Endrunde werden abgelehnt, ein A-Paar auf Platz 5 oder 6 wird angenommen und mit `aufstieg=2` an die ESV geschrieben. TSO F I 4.7.6.3, 7.2.4.1, 7.1.10. | `src/kern/beschluss.cpp:148`, `:203`<br>`src/esv/ergebnis.cpp:1005` | teils ausgeführt | neu |
| P2 | **4, 6 oder 7 Wertungsrichter: der größere Verstoß hat die kleinere Hürde**<br>Mit 3 ist der Start bis zur Genehmigung gesperrt. Mit 4 oder 6 genügt „Trotzdem beginnen“, mit 7 kommt nur ein Hinweis ohne Vermerk. TSO D 8.1.7, 8.1.8. | `src/kern/sonderfaelle.cpp:442`<br>`src/kern/ablauf.cpp:2010` | ausgeführt | 4 und 6: als Absicht in der Abnahmeliste beschrieben; 7 ohne Vermerk: neu |
| P2 | **Liste der nicht umgesetzten Regeln ist unvollständig**<br>Es fehlen Mannschaft (H), Profi-Turniere (O), Breaking (P), die Ligatabellen für Formation und Solo-Formation und F I 4.7.6.3. | `regelwerk/dtv-tso-2027.json:235` | gelesen | Mannschaft: dort schon offen; Rest neu |
| P2 | **Veranstaltung über Silvester: Turnier am Neujahrstag läuft ohne Hinweis nach TSO 2026**<br>Maßgeblich ist der erste Veranstaltungstag, die Prüfung vergleicht nur diesen. | `src/kern/regelfassung.cpp:272`<br>`src/kern/veranstaltungspruefung.cpp:158` | ausgeführt | Wahl nach dem ersten Tag ist entschieden (arc42); fehlender Hinweis neu |
| P2 | **„Stichrunde Pflicht“, obwohl alle Gleichen weitertanzen**<br>24 Paare, Gleichstand auf 8/9 nach der Vorrunde, 12 kommen weiter. Der Abschluss meldet dauerhaft eine offene Stichrunde, die sich nicht ansetzen lässt. Es bleibt „Trotzdem abschließen“. TSO F I 6.5.6.1. | `src/kern/rundenablauf.cpp:470`<br>`src/kern/auswertung.cpp:985` | ausgeführt | neu |
| P2 | **Gedruckte Skatingtabelle lässt Zeilen der Regel 11 weg**<br>Beim amtlichen Beispiel P steht nur die Zeile des Siegers. Die Plätze stimmen, lassen sich aber nicht nachrechnen. | `src/druck/wertungslisten.cpp:298` | ausgeführt | neu |
| P2 | **Umstellen der Regelfassung nach gewerteten Runden hinterlässt keinen Vermerk**<br>Der Bericht nennt danach nur die neue Fassung. TSO C 16.3.2. | `src/app/seiten.cpp:981` | teils ausgeführt | neu |
| P2 | **Beendete, getanzte Runde lässt sich neu auslosen, ohne Vermerk**<br>Die alte Auslosung wird ersetzt, die Rückfrage sagt nicht, dass die Runde beendet ist. Auch „Nächste Runde anlegen“ bleibt frei und würde die laufende Endrunde nach einer Rückfrage löschen. Gefunden von Turnierleiter und UX. | `src/app/runden.cpp:1090`, `:736`, `:942` | ausgeführt | neu |
| P2 | **Wertungsrichter bricht ab, Ersatz ist eingesetzt, die Runde steht trotzdem**<br>4 von 5 Zetteln liegen vor, „Weiter“ bleibt gesperrt. Der Ausweg, ein Häkchen im selben Dialog, wird nicht genannt. | `src/app/ablaufseite.cpp:7112`, `:7268` | teils ausgeführt | verwandt mit TL-8 (dort offen, Texte beim Ausfall); die Sperre selbst neu |
| P2 | **„Turnier beginnen“ öffnet nur den Check-in, schreibt aber die Beginnzeit**<br>Bericht und ESV-Datei nennen den Knopfdruck als Beginn, nicht den ersten Tanz. Ein Feld zum Berichtigen fand sich nicht. | `src/kern/ablauf.cpp:248`<br>`src/druck/unterlagen.cpp:228`<br>`src/esv/ergebnis.cpp:1264` | teils ausgeführt | neu |
| P2 | **„Runde stornieren“ fragt mit dem Knopf „Runde ersetzen“**<br>Text und Knopf sagen Verschiedenes, obwohl Wertungen gelöscht werden. | `src/app/seiten.cpp:312` | ausgeführt | neu |
| P2 | **Abschlussliste sagt nicht, welcher Punkt der Fehler ist**<br>„6 Punkte offen, davon 1 Fehler“, alle Zeilen sehen gleich aus. „Ohne Begründung“ nennt keine Runde. | `src/kern/abschluss.cpp:92` | ausgeführt | neu |
| P3 | **Ab 96 Paaren fehlt die Vorgabe gleicher Gruppen in allen Tänzen**<br>TSO F I 6.5.3.2; von Hand wählbar. | `src/kern/auslosung.cpp:124` | ausgeführt | neu |
| P3 | **Pflichthinweis nach Lift-Mehrheit verschwindet nach dem Schritt „Wertung“**<br>Abschluss ist ohne Hinweis möglich. TSO F I 6.7.2. | `src/kern/ablauf.cpp:2382` | ausgeführt | neu |
| P3 | **Alte Genehmigung „3 Wertungsrichter“ bleibt stehen**<br>Auch nachdem auf 5 erhöht wurde, steht sie im Bericht. | `src/app/ablaufseite.cpp:8130` | ausgeführt | neu |
| P3 | **Abgeschlossenes Turnier wirkt im Rundenreiter bearbeitbar**<br>Knöpfe aktiv, die Leertaste ändert nichts und springt weiter. | `src/app/runden.cpp:713` | ausgeführt | neu |
| P3 | **Widersprüchliche Wegweiser bei Nachzügler und Wertungsrichterausfall**<br>Banner und blauer Knopf nennen verschiedene nächste Schritte. | Turnierfenster, Ablauf | ausgeführt | dort schon offen (TL-8, TL-9) |
| P3 | **Reiter „Ergebnis“ zeigt nur die Endrunde**<br>Ausgeschiedene fehlen ohne Hinweis. | `src/app/seiten.cpp:3531` | ausgeführt | dort schon offen (TL-13) |
| P3 | **Abschlusspunkt „Beisitzer nicht benannt“ ohne Knopf zum Eintragen** | `src/kern/abschluss.cpp:29` | ausgeführt | neu |

### Erfassung von Papierzetteln

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **Geöffnetes Turnierfenster nimmt keine Tasten an, angefangener Zettel wird nicht gefunden**<br>Fokus liegt außerhalb der Tabelle. Nach dem Wiederöffnen steht die Marke wieder am Anfang, wer weitertippt, überschreibt. | `src/app/ablaufseite.cpp:2424` | ausgeführt | neu |
| P2 | **Fertiger Zettel wird durch eine einzige Taste still geändert**<br>Ein `-` löscht ein Kreuz, der Haken „vollständig“ bleibt. | `src/app/ablaufseite.cpp:5894` | ausgeführt | „Bewusst so“ regelt nur Korrekturen mit Vermerk; dieser Fall neu |
| P2 | **Endrunde: Vorgabemaske passt nicht zu den gedruckten Zetteln**<br>Gedruckt wird je Wertungsrichter und Tanz, eingegeben je Wertungsrichter über alle Tänze. | `src/druck/listen.cpp:846`<br>`docs/eingabemasken.md:19` | ausgeführt | „Bewusst so“ setzt voraus, dass die Eingabe dem Zettel folgt; das trifft hier nicht zu |
| P2 | **„Zettel nach Gruppen“: Bildschirm bleibt nach Startnummern sortiert**<br>Es erscheint nur eine Warnung. | `src/app/ablaufseite.cpp:5649`<br>`src/druck/listen.cpp:871` | gelesen | neu |
| P3 | **Gegenlesen: keine Summe je Paar, Tabelle gegenüber dem Zettel gedreht** | Zettelmaske | ausgeführt | neu |

### Ausdrucke, Web, Saalmonitor

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **Kombination: Ausgeschiedenenliste ohne Platz der eigenen Startgruppe**<br>Auch die Zahl der geschlagenen Paare fehlt im Teilergebnis. TSO C 16.2.2, F I 7.1.10.2. | `src/druck/listen.cpp:2406`, `:2438` | ausgeführt | neu |
| P2 | **„Korrigierte Startliste“ führt noch offene Paare als startend**<br>1 von 5 eingecheckt, die Liste sagt „5 von 5 gemeldeten Paaren starten“. | `src/druck/listen.cpp:2123` | ausgeführt | neu |
| P2 | **TAF-Sichtung: Webseite zeigt Plätze, die es nicht gibt**<br>Dazu ein Hinweis auf die absolute Wertung der WDSF. | `src/html/htmlexport.cpp:1668` | ausgeführt | neu |
| P2 | **DTV-Endrunde fehlt am Saalmonitor**<br>Gezeigt wird in der Wertung nur eine Auslosung, Endrunden haben keine. | `src/server/monitorfolge.cpp:213`, `:337` | ausgeführt | neu |
| P2 | **Monitorschrift für 15 m zu klein**<br>Bei 12 Zeilen wird schon im Normalfall auf 36 von 47 Bildpunkten verkleinert. | `src/server/web/app.css:54` | ausgeführt | dort schon offen (M-5, als P3) |
| P2 | **Ein WDSF-Turnier macht den Monitor für DTV-Klassen englisch**<br>Aus „Hauptgruppe B Standard“ wird „Adult B Standard“. Programmheft und Monitor nennen verschiedene Klassen. | `src/kern/stammdaten.cpp:70` | ausgeführt | Englisch je Veranstaltung ist in mehrsprachigkeit.md beschlossen, saalmonitor.md sagt das Gegenteil; Widerspruch neu |
| P2 | **„Turnier abschließen“ zeigt das Ergebnis sofort im Saal, ohne Hinweis**<br>Die Rückfrage spricht nur von Korrekturen. | `src/app/ablaufseite.cpp:2312`, `:8428` | teils ausgeführt | Freigabe mit dem Abschluss ist entschieden (arc42); fehlender Hinweis neu |
| P3 | **Deutsche Rundennamen in englischen TAF-Ausgaben**<br>„eliminated in the Achtelfinale“. | `regelwerk/taf-2027.json:6093` | ausgeführt | neu |
| P3 | **Disqualifikation heißt je nach Liste D, disq., DQ oder DSQ** | Ergebnislisten, HTML | ausgeführt | neu |
| P3 | **Leitungsansicht zeigt nach gewerteter Stichrunde weiter „1,5*“**<br>Nur intern sichtbar. | Leitungsansicht, Skatingtabelle | ausgeführt | neu |
| P3 | **Toter Sprung aus „Alle Paare“ und „Nach Vereinen“**<br>Bei nicht gestarteten Paaren. | `src/html/htmlexport.cpp:1440` | ausgeführt | neu |
| P3 | **Beispielausdrucke tragen „nach (nicht geladen)“**<br>Betrifft nur `--druck-beispiele`. | `src/app/main.cpp:199` | ausgeführt | dort schon offen (Z7) |

### Turnierbericht und ESV

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **Falscher Standardsatz in jedem DTV-Turnierbericht**<br>„Disqualifizierte oder ausgefallene Paare der Endrunde bleiben Letzte … (Festlegung des Veranstalters)“ steht auch ohne Ausfall da und widerspricht F I 6.7.5. Zertifizierer: P3, Beisitzer: P2. | `src/druck/unterlagen.cpp:486` | ausgeführt | neu |
| P2 | **Disqualifiziertes Paar wird mit einem Platz übertragen**<br>Doppelt mit dem echten Sechsten. Das Programm meldet es, senden geht nur mit „trotzdem“. | `src/esv/ergebnis.cpp:978` | ausgeführt | dort schon offen (Klärung mit der ESV) |
| P2 | **Falsche Auskunft vor dem Senden: Korrektur angeblich unmöglich**<br>Laut Schnittstelle ist erneutes Hochladen vier Stunden lang erlaubt. | `src/app/exportdialoge.cpp:1293` | ausgeführt | neu |
| P2 | **Chairperson fehlt bei Unterschrift und Bestätigung**<br>TSO D 7.1, D 7.2, C 16.7.1. | `src/druck/unterlagen.cpp:150`<br>`src/kern/abschluss.cpp:94` | teils ausgeführt | neu |

### WDSF

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **Team Match „Ten Dance“ läuft als Zehn-Tänze-Paarturnier**<br>Kein Hinweis, Start möglich. | `src/wdsf/wdsfimport.cpp:232` | ausgeführt | neu |
| P2 | **Solo-WM ohne „Female/Male“ im Namen wird mit absoluter Wertung geführt**<br>Vorgesehen ist Skating (Solo Rules I.11.1). Der Importbericht bittet, die Art zu wählen. | `src/wdsf/wdsfimport.cpp:279` | ausgeführt | Abhängigkeit vom Namen dort in der Abdeckungstabelle genannt; Folge neu |
| P2 | **Open und International Open: Höchstzahl der Freilose fehlt**<br>30 statt höchstens 12 Freilose werden ohne Meldung angenommen. | `src/kern/rundenablauf.cpp:221` | teils ausgeführt | verwandt: automatische Freilose dort offen; Höchstzahl neu |
| P2 | **„Junior I/II“: Endzeit 23:00 statt 22:00 Uhr**<br>E.9.2.2. | `src/kern/planregeln.cpp:23` | ausgeführt | neu |
| P2 | **„Choreogr. Latin“ wird nicht als Choreographic erkannt**<br>So schreibt der WDSF-Kalender die Disziplin. Der Start ist gesperrt, die Art von Hand wählbar. | `src/wdsf/wdsfimport.cpp:230` | ausgeführt | Rest von W6 (dort als behoben geführt) |
| P2 | **Breaking, Hip Hop Freestyle, Flamenco Duo und Triple Dance u. a. fehlen**<br>Start ist gesperrt, ab 385 Paaren gibt es keinen Rundenplan. | `regelwerk/wdsf-2027.json` (nichtUmgesetzt) | ausgeführt | dort schon offen |
| P2 | **Webseiten ohne Einzelwertungen der absoluten Wertung nach Turnierende**<br>E.8.6.4. Der Ausdruck hat sie. | `src/html/htmlexport.cpp:719`, `:1119` | teils ausgeführt | Annahme AJS-A6, dort „bestätigen lassen“ |
| P2 | **Zusammengesetzte Meldungen bleiben im englischen Betrieb halb deutsch**<br>Sobald ein Rundenname davorsteht. | `src/texte/kernsaetze.cpp` | ausgeführt | verwandt mit CP-5 (Sprachreste); dieser Fall neu |
| P2 | **Deutscher Satz im gedruckten englischen Turnierbericht**<br>Beim Abschluss mit offenen Punkten. | `src/kern/ablauf.cpp:346` | ausgeführt | neu |
| P2 | **Abschlussliste ohne WDSF-Fristen**<br>Upload in 12 Stunden, Bögen in 48 Stunden, Aufbewahrung 30 Tage. | `src/kern/abschluss.cpp:86` | teils ausgeführt | dort schon offen (Vorschlag 10) |
| P2 | **Kennwort der Chairperson öffnet zehn Minuten lang alle Wertungen des Turniers**<br>Der Bericht nennt weder Wertungsrichter noch Grund. | `src/app/chairfreigabe.cpp:34`, `:136` | gelesen | neu |
| P3 | **PD Master Class gilt nicht als Meisterschaft oder Cup**<br>Pause 20 statt 30 Minuten, 24 statt mindestens 25 Kreuze. | `src/kern/rundenablauf.cpp:92` | ausgeführt | neu |
| P3 | **Unbekannte Turnierformen laufen ohne Hinweis**<br>Etwa „World Challenge Cup“. | `src/wdsf/wdsfimport.cpp` | ausgeführt | verwandt mit WR-6 (dort offen) |
| P3 | **Check-in-Hinweis nennt „Tournament Director“ statt Chairperson** | Hinweise im Schritt Check-in | ausgeführt | neu |
| P3 | **Land der Wertungsrichter fehlt in Bericht, Deckblatt und HTML** | Druck und HTML-Export | ausgeführt | neu |
| P3 | **Turnierbericht druckt interne Kennungen**<br>„einzel-tso-schnitt@1“ in einem WDSF-Bericht. | `src/druck/uebersetzung.cpp:632` | ausgeführt | teils dort offen (CP-5) |
| P3 | **Upload sendet `isGroupDance` auch bei Kreuzrunden**<br>Ob die WDSF es ignoriert, ist offen. | `src/wdsf/wdsfupload.cpp` | ausgeführt | neu |
| P3 | **Startnummernbereich widersprüchlich hinterlegt**<br>1 bis 999 in der Regeldatei, 10 bis 999 im Abgleich. | `regelwerk/wdsf-2027.json:137` | gelesen | neu |

### TAF

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **Turnierbericht meldet eine fehlende Entscheidung zu Unrecht**<br>Runden mit nur einem Tanz sind nach F.2.5 vorgesehen, der Bericht nennt sie einen Mangel. | `src/druck/unterlagen.cpp:271` | ausgeführt | neu |
| P2 | **Sichtung mit 3 oder 4 Wertungsrichtern ohne Hinweis**<br>Verlangt sind mindestens 5 (F.2.8.10, F.5.7.4). | `src/kern/ablauf.cpp:1984`<br>`regelwerk/taf-2027.json:15731` | teils ausgeführt | neu |
| P2 | **Angezeigt wird „Endrunde“, angelegt ein Semifinale**<br>20 Starter, 7 mit Majorität. | `src/kern/formation.cpp:446` | ausgeführt | neu |
| P2 | **HipHop All Style Battle auf 16 Starter begrenzt**<br>E.6.7.4 nennt größere Runden; die Meldung zitiert Breaking-Ziffern. | `regelwerk/taf-2027.json:6250` | ausgeführt | neu |
| P3 | **WDSF-Fundstellen und „Paar“ in Listen der TAF-Sichtung** | `src/kern/ajs.cpp:1138` | ausgeführt | verwandt mit P3-6 (ux, dort offen) |
| P3 | **Falsche Ziffern in der TAF-Regeldatei**<br>D.9.7.4 und E.1.6/E.1.7.4. | `regelwerk/taf-2027.json:2233`, `:6250` | teils ausgeführt | neu |

### Videoausgabe

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **WDSF: Video zeigt ein disqualifiziertes Paar als regulären 6. Platz**<br>Alle anderen Ausgaben kennzeichnen es. | `src/app/videoszene.cpp:218` | ausgeführt | neu |
| P2 | **DTV-Satz: Im Zwischenstand steht die Startnummer im Platzfeld**<br>Das fünfte Paar mit Nr. 1 sieht aus wie der Erste. | `src/app/videoszene.cpp:1620` | ausgeführt | neu |
| P2 | **WDSF: Zeitplan und „Als Nächstes“ mischen Englisch und Deutsch** | `src/app/videoszene.cpp:786` | ausgeführt | neu |
| P2 | **Spaltenkopf „Cha Cha Cha“ abgeschnitten**<br>In jeder WDSF-Lateinendrunde im Auslieferungszustand. | `src/app/videozeichnen.cpp:776` | ausgeführt | neu |
| P2 | **Kiss and Cry im Satz „WDSF Open“ mit AJS 24: leere Felder, Tanz fehlt**<br>„Place 2“ liest sich wie der Gesamtplatz. | `src/app/videoszene.cpp` (punkteszene) | ausgeführt | neu |
| P2 | **Verbandssätze: Einteilung als weiße Schrift ohne Fläche**<br>Auf hellem Parkett Kontrast 1,8 zu 1. | `src/app/videozeichnen.cpp:966` | ausgeführt | Aussehen als gewollt dokumentiert (videoausgabe.md); Lesbarkeit neu |
| P2 | **Verbandssätze lassen Inhalte weg**<br>Platz bei Ausgeschiedenen, „Sieger“ und Turnier bei der Siegerehrung, Runde und Tanzzahl. | `src/app/assets/videosaetze/erzeugen.py` | teils ausgeführt | Siegerehrung dort schon offen (B9); Rest neu |
| P2 | **DTV-Satz, Formation: Zahlen auf der Kante, Erklärung abgeschnitten**<br>Der sechste Wertungsrichter steht allein im Summenkästchen. | `src/app/assets/videosaetze/erzeugen.py` (tabelle) | ausgeführt | neu |
| P2 | **Zehn Tänze: Summe passt nicht zu den sichtbaren Spalten**<br>Fünf Tänze zu sehen, die Summe gilt für zehn. | `src/app/videoszene.cpp:308` | ausgeführt | neu |
| P2 | **Vorlageneditor: „Key-Farbe“ und Rosa werden nicht erklärt**<br>Laie, 16 von 16 Aufgaben geschafft. | Videofenster, Reiter Darstellung | ausgeführt | neu |
| P2 | **Hinweis „nicht gespeichert … Hauptrechner“ nennt keinen Ausweg** | Videofenster, Vorlageneditor | ausgeführt | neu |
| P3 | **Medaillenfarben schon im Ergebnis eines einzelnen Tanzes** | `src/app/videoszene.cpp` (tanzergebnis) | ausgeführt | neu |
| P3 | **Kleine Schrift der Verbandssätze am Handy nicht lesbar** | erzeugen.py | ausgeführt | dort schon offen (B10) |
| P3 | **Platz 3 mit rotem Balken schlecht lesbar** | Vorlage „Ergebnis“ | ausgeführt | neu |
| P3 | **Punkt hinter dem Namen einer Einblendung unerklärt** | Vorlageneditor | ausgeführt | neu |
| P3 | **Lange, unsortierte Liste „Angabe aus dem Turnier einsetzen“** | Vorlageneditor | ausgeführt | neu |

### Digitale Wertung

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **„Tanz bestätigen“ sperrt mit einem Tipp**<br>Ein Doppeltipp auf „Heat 2“ bestätigt den Tanz. Zurück geht es erst nach dem Absenden. | `src/server/web/digi/digi.js:2025` | teils ausgeführt | neu |
| P2 | **Hängende Abgabe verschwindet, das Gerät zeigt „verbunden“**<br>Wenn die Runde inzwischen gesperrt wurde. | `src/server/web/digi/digi.js:534` | teils ausgeführt | verwandt mit WR-6 Tablet; dieser Fall neu |
| P2 | **Tastfelder am Handy zu klein und ohne Abstand**<br>Bei 8 Paaren 6 mm breit. | `src/server/web/digi/digi.css:203` | ausgeführt | dort schon offen (WR-7, als P3) |
| P2 | **„Abmelden“ warnt nicht vor Ungesendetem**<br>Der Entwurf geht erst hinaus, wenn dieselbe Person sich dort wieder anmeldet. | `src/server/web/digi/digi.js:2414` | teils ausgeführt | neu |
| P3 | **Browser: verlorene Bestätigung überspringt die Quittung** | `src/server/web/digi/digi.js:805` | teils ausgeführt | neu |
| P3 | **Browser: Offline-Anzeige unauffällig, Neuladen ohne Netz leer** | `src/server/web/digi/digi.js` | ausgeführt | neu |

### Mehrplatzbetrieb

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **Hauptrechner zeigt Grün, obwohl kein Arbeitsplatz erreichbar ist**<br>Nach 150 s ohne Netz noch „verbunden“. | `src/netz/verbindung.cpp:217` | ausgeführt | neu |
| P2 | **Nach stillem Ausfall bleibt der Arbeitsplatz rund eine Minute rot**<br>51 und 69 s gemessen. | `src/netz/verbindung.cpp:719` | ausgeführt | neu |
| P2 | **Turnierfenster verschweigt den stillen Ausfall**<br>Auch Startgeld würde trotz Rot gebucht. | `src/app/turnierfenster.cpp:280` | teils ausgeführt | neu |
| P2 | **Konflikt hält Eingaben am abgelösten Hauptrechner nicht auf**<br>Am Arbeitsplatz steht dazu die falsche Erklärung. | `src/app/netzbetrieb.cpp:1521`<br>`src/app/netzdialoge.cpp:765` | teils ausgeführt | neu |
| P2 | **Zwei Rechner mit gleicher Kennung werfen sich gegenseitig hinaus**<br>Etwa nach dem Klonen eines Laptops; keine Meldung nennt den Grund. | `src/netz/verbindung.cpp:349` | ausgeführt | neu |
| P2 | **„Gespeichert“ am Check-in, obwohl der Hauptrechner nicht speichern konnte**<br>5 von 5 bestätigten Paaren fehlen nach dem Neustart. | `src/app/hauptfenster.cpp:1813` | ausgeführt | neu |
| P2 | **Zwei Hauptrechner bleiben unbemerkt, wenn das Netz keine Rundrufe durchlässt** | `src/app/netzbetrieb.cpp:3587` | ausgeführt | neu |
| P2 | **Paar in der Tür bei geführtem Turnier: Meldung nennt den umständlichen Weg**<br>Einfacher wäre „Paar nachmelden …“ am führenden Rechner. | `src/app/checkin.cpp:921` | gelesen | Einschränkung dort beschrieben, mit anderem Ausweg; die Meldung neu |
| P3 | **Gelb heißt immer „holt Stand nach“**<br>Auch wenn keine Antwort kommt. | `src/netz/ampel.cpp:11` | teils ausgeführt | neu |
| P3 | **Ersatzrechner: Meldung nennt eine Kennung statt des Namens** | `src/app/netzbetrieb.cpp:762` | ausgeführt | dort schon offen |
| P3 | **Vorgemerkter Check-in überlebt den Absturz des Platzes nicht** | `src/app/checkin.cpp:1432` | teils ausgeführt | neu |

### Dateien, Versionen, Installation

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **Neue Felder ohne neue Formatnummer: ein älterer Stand löscht sie still**<br>Betroffen sind `relegation` und die Stichrunden-Zwecke „Relegation“ und „Qualifikation“ (JMC, Formation). Zurückgestuft, siehe Abschnitt 4. | `src/daten/speicher.cpp:1271`, `:1906` | teils ausgeführt | neu; das gleiche Muster wurde für Sperre und Duell schon behoben (VA-1) |
| P2 | **Falsche Typen in der Datei werden still zu 0**<br>Kreuze und Startnummern als Text gelten als 0, ohne Meldung. | `src/daten/speicher.cpp:2023` | ausgeführt | neu |
| P2 | **Beschädigte Datei: kein Weg zu den Sicherungen**<br>„Sicherungen …“ ist grau, der Startbildschirm sagt nur „nicht lesbar“, „In den Papierkorb“ nähme die Sicherungen mit. Gefunden von drei Prüfern. | `src/app/hauptfenster.cpp:1307`<br>`src/app/auswahl.cpp:474` | ausgeführt | neu |
| P2 | **Windows-Installer prüft nicht, ob das Programm noch läuft**<br>Es droht eine halbe Installation. | `paket/windows/tanzturnier.nsi:80` | gelesen | neu |
| P3 | **Installer prüft weder 64 Bit noch Windows-Stand** | `paket/windows/tanzturnier.nsi:12` | gelesen | neu |
| P3 | **Keine Installationsanleitung für Anwender** | README.md<br>`docs/hilfe-turniertag.md` | gelesen | neu |
| P3 | **Firewall in einem „öffentlichen“ Hallennetz: Ausweg fehlt in der Hilfe** | `docs/hilfe-turniertag.md:59` | gelesen | neu |
| P3 | **Wiederherstellen vergleicht nur Anzahlen**<br>Zahlungen und Check-ins fehlen im Vergleich. | `src/daten/sicherung.cpp` (standUnterschiede) | gelesen | neu |
| P3 | **Keine Sicherung vor einem Formatwechsel** | `src/daten/speicher.cpp:1906` | teils ausgeführt | neu |

### Datenschutz und Sicherheit

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **WebSocket ohne Obergrenzen**<br>Weder Höchstzahl noch Nachrichtengrenze. | `src/server/webserver.cpp` (neueVerbindung) | gelesen | neu |
| P2 | **Unangemeldete können das Digi-Protokoll aufblähen** | `src/server/digidienst.cpp:1912` | gelesen | neu |
| P2 | **PIN-Bremse gilt nur je Adresse**<br>Von einer Adresse aus praktisch aussichtslos. | `src/server/digidienst.cpp:1912` | gelesen | neu |
| P2 | **Digi-Protokoll erkennt eine vollständige Neuschreibung nicht**<br>Datenschutz: P2, Beisitzer: P3. | `src/server/digiprotokoll.cpp` | teils ausgeführt | nicht in den vier Dateien; als Grenze dokumentiert (arc42 R17) |
| P2 | **Veranstaltungsdatei für andere Benutzer des Rechners lesbar**<br>Rechte 644. | `src/daten/speicher.cpp:2340` | ausgeführt | neu |
| P2 | **Kein Aufräumen nach dem Turnier**<br>Keine Löschfrist, keine Erinnerung. | `src/app/ordner.cpp:342` | gelesen | verwandt: Rest unter `laufend/` dort offen; Gesamtkonzept in arc42 offen |
| P3 | **Export gibt interne Daten vollständig weiter** | `src/app/ordner.cpp:283` | gelesen | neu |
| P3 | **Dokumentation nennt Geburtsdaten, die es im Modell nicht gibt** | `docs/mehrplatz-erprobung.md:13` | gelesen | neu |

### Check-in

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **Nachmelden prüft nicht, ob das Turnier zum Paar passt**<br>Ein Seniorenpaar steht nach einem Klick in der Formationsmeisterschaft. Von P1 zurückgestuft, siehe Abschnitt 4. Auch vom Fensterprüfer gesehen. | `src/kern/checkin.cpp:362`<br>`src/app/checkin.cpp:465` | ausgeführt | neu |
| P2 | **Nachmeldung lässt sich im Check-in nicht zurücknehmen**<br>Das Startgeld-Soll steigt mit. | `src/app/checkin.cpp:453` | ausgeführt | neu |
| P2 | **Zwei Turniere heißen beide „Adult Latein“**<br>Einzel und Formation sind nicht zu unterscheiden. | `src/app/checkin.cpp:1351`, `:465` | ausgeführt | verwandt mit CI-09 (dort offen) |
| P2 | **Paar-Dialog bucht „anwesend“ schon mit Enter oder dem nächsten Scan** | `src/app/checkin.cpp:291`, `:353` | ausgeführt | dort schon offen (CI-07, als P3); Scan neu |
| P2 | **Suche verzeiht keinen Tippfehler**<br>„Somer“ statt „Sommer“: nichts gefunden. | `src/kern/checkin.cpp:234` | ausgeführt | neu |
| P2 | **Fehlende Paare je Turnier nicht auf einen Blick** | `src/app/checkin.cpp:1640` | ausgeführt | dort schon offen (CI-08, als P3) |
| P2 | **Partnerwechsel oder falscher Verein: beim gefundenen Paar kein Weg** | `src/app/checkin.cpp:1298` | ausgeführt | neu |
| P2 | **Sperre bei „entschuldigt“ ist über „offen“ umgehbar, die Meldung nennt keinen Ausweg** | `src/kern/checkin.cpp:330` | ausgeführt | neu |
| P2 | **Nach jedem Startnummerndruck liegt das Hauptfenster vorn**<br>Ein zusätzlicher Fensterwechsel je Paar. | `src/app/hauptfenster.cpp:755` | ausgeführt | neu; dass immer eine Vorschau kommt, ist entschieden |
| P2 | **„Paare gemeldet“ heißt je Reiter etwas anderes**<br>12 gemeldet in der Startliste, 10 im Check-in. | `src/app/ablaufseite.cpp:2530` | ausgeführt | verwandt mit TL-12 (dort offen) |
| P3 | **Begriffe und Abkürzungen ohne Erklärung** | Check-in-Fenster | ausgeführt | dort schon offen (CI-09) |
| P3 | **Startgeld wird sofort gebucht, der Knopf heißt weiter „Abbrechen“** | `src/app/checkin.cpp:150` | ausgeführt | nicht in den vier Dateien; so dokumentiert (arc42 8.11) |
| P3 | **Check-in vom Start aus schwer zu finden** | Hauptfenster | ausgeführt | neu |
| P3 | **Helfer kann am Hauptrechner die Check-in-Regeln ändern** | Check-in, Einstellungen | ausgeführt | neu |
| P3 | **Wertungsrichter-Check-in: Arbeitsbereich passt nicht zur Liste** | `src/app/checkin.cpp` | ausgeführt | neu |

### Fenster und Bedienung

| Schwere | Befund | Fundstelle | Beleg | Abgleich |
|---|---|---|---|---|
| P2 | **Urkundendesigner breiter als der Bildschirm**<br>Bei 1280 Punkten sind „Übernehmen“ und „Abbrechen“ unerreichbar. | `src/app/designer.cpp:392`, `:573` | ausgeführt | neu |
| P2 | **„Regelwerke verwalten“ schiebt das Hauptfenster aus dem Bild**<br>Das Fenster bleibt auch danach zu hoch. | `src/app/hauptfenster.cpp:1032` | ausgeführt | neu |
| P2 | **Hauptfenster schon beim Start höher als 1280 x 720 mit Taskleiste**<br>Nachgebildete Windows-Schrift, kein echtes Windows. | `src/app/hauptfenster.cpp:1143` | ausgeführt | neu |
| P2 | **Paar-Check-in: Speichern-Knöpfe ragen hinter die Taskleiste**<br>Gleiche Umgebung; 16 von 31 Startern betroffen. | `src/app/checkin.cpp:202` | ausgeführt | neu |
| P2 | **„Mit anderem Turnier kombinieren …“ scheint nichts zu tun**<br>Der neue Kasten entsteht unterhalb des sichtbaren Bereichs. | `src/app/ablaufseite.cpp:775` | ausgeführt | neu |
| P3 | **Zugangsdaten DTV/WDSF: Felder und Hinweise gequetscht** | `src/app/zugangsdialog.cpp:19` | ausgeführt | neu |
| P3 | **Statuszeile und Ordnerpfad werden ohne Auslassungspunkte abgeschnitten** | `src/app/netzdialoge.cpp:730`<br>`src/app/auswahl.cpp:333` | ausgeführt | neu |
| P3 | **Hinweis nennt einen Knopf, den es nicht gibt**<br>„Turnier hinzufügen“ in einer neuen Veranstaltung. | `src/app/seiten.cpp:863` | ausgeführt | neu |
| P3 | **Menü „Turnier“ mit 27 Einträgen**<br>Sieben davon WDSF, auch beim reinen DTV-Turnier. | `src/app/hauptfenster.cpp:1376` | ausgeführt | neu |

## 6. Offene Regelfragen

### DTV

1. **C 19.1:** Bleibt nach einer Disqualifikation in Vor- oder Zwischenrunde der Platz des Paares frei oder der letzte der Runde, oder rücken alle auf („als hätte es nicht teilgenommen“)? Davon hängt P1-2 ab.
2. **C 19.1, Endrunde:** Wird das Skating ohne das disqualifizierte Paar neu gerechnet? In 20 000 simulierten Endrunden änderte das in 5,3 % die Reihenfolge der übrigen. Das Programm rechnet nicht neu (F4).
3. **F I 6.5.4.4:** Was gilt bei Gleichstand bis Platz 8 nach einer Vorrunde mit 7 bis 10 Paaren? Das Programm gibt an die Turnierleitung ab.
4. **F I 6.5.1.2 gegen 6.5.4.6:** Rundenfolge der Kombination ab 49 Paaren und aller Turniere ab 97 Paaren. In der Regeldatei als offen vermerkt.
5. **F I 7.2.4 mit 7.1.10:** Zählt beim Aufstieg durch Beschluss in einer kombinierten Landesmeisterschaft der eigene Platz?
6. **F I 6.5.6:** Rückt bei Disqualifikation eines Berechtigten der Nächste nach?
7. **D 8.2:** Darf nach dem Ausfall eines Wertungsrichters mit gerader Zahl weitergewertet werden?
8. **D 8.1.4.4 gegen 8.1.5.2:** Zahl der Wertungsrichter beim Einladungsturnier JMC.
9. **C 17.1:** Welche Uhrzeit ist der „Beginn“, das Öffnen des Check-ins oder der erste Tanz?

Schon entschieden: Senioren IV Latein im Solo und Duo (F III 71.1 gegen 73.3 und 73.4), `pruefung-2026-12-30.md`. Dieses Dokument nennt für den DTV „keine offene Frage mehr“; die Fragen 1 bis 9 sind dort nicht beantwortet.

### TAF

1. **L.3.2:** Müssen alle mit Majorität weiterkommen, solange der Spielraum reicht, auch bei Ausrichtermusik? Davon hängt P1-3 ab.
2. **L.3.2 b:** Folgt direkt das Finale, wenn nur 7 oder 8 eine Majorität haben?
3. **E.6.7.4:** Gibt es K.-o.-Runden mit 32 oder mehr Startern?
4. **K.8 und F.2.8.15:** Gelten Starter des Kleinen Finales als Finalteilnehmer?
5. **A.2:** Welche Regeln gelten für K-Pop?

### WDSF

1. **AJS 24:** Eine veröffentlichte Rechenregel fehlt. Dort schon offen.
2. **F.7.1 gegen F.7.2** bei Formationen und die Reihenfolge der Solotänze (Overview gegen Solo-Dances-Blatt).
3. **Folklore und Street:** Die Regeln nennen kein Wertungsverfahren, Kreuze und Plätze sind eine Annahme.

Schon entschieden: fünf Tänze auch über 60 Paaren (E.8.1.1) und PD Super Grand Prix mit AJS, beide vom 30.12.2026. Für die Finalgröße geht E.8.1.2 dem Handbuch 1.13 vor.

## 7. Was geprüft wurde und stimmt

- **Bau und Tests:** 904 von 904 Bauschritten, 118 von 118 Tests bestanden. Die behave-Szenarien liefen in ctest nicht mit, weil die Python-Module fehlten. Das Großturnier-Szenario lief gesondert: 45 bestanden, 3 übersprungen.
- **Skating:** 240 000 Zufallsfälle und 60 992 vollständig durchgezählte Fälle, dazu 60 000 Endrunden eines zweiten Prüfers, keine Abweichung.
- **Absolute Wertung:** AJS 3.0 mit 600 Zufallsrunden, AJS 24 mit 296 Auswahlrunden und 4 804 Finals, keine Abweichung. Für AJS 24 gibt es nur die Beschreibung im Projekt als Maßstab.
- **WDSF-Rundenpläne:** 62 190 Pläne gegen die Tabelle der WDSF, keine Abweichung.
- **Kreuzvorgabe der TSO:** 2 bis 192 Paare stimmen mit F I 6.5.4.6 überein.

## 8. Annahmen und Ungeprüftes

**Annahmen.** Bei kombinierten Turnieren hat jede Startgruppe eigene Sieger und Urkunden. Das Hallen-WLAN ist für Zuschauer offen. Papierzettel der Endrunde werden nach jedem Tanz eingesammelt. Für die Fensterhöhe gehen 48 Punkte an eine Taskleiste.

**Nicht geprüft:**

- Windows und macOS: alles lief unter Linux. Installer, Firewall und Druckertreiber sind nur gelesen.
- Echte Geräte: Drucker, Tablets, Hallen-WLAN, Scanner, Mischer. Die Digi-Apps sind nur am Code geprüft.
- Echte Server von ESV und WDSF. Die ESV war ein Nachbau.
- Netz: alle Rechner als Prozesse auf einem Gerät. Angriffe auf Netz und PINs wurden nicht ausgeführt.
- Mehr als 12 Arbeitsplätze, dunkle Darstellung, ältere Programmfassungen.
- Alle Regeltexte: Von TSO, WDSF und TAF sind Teile ungelesen, die WDSF-Quellen für 2027 liegen teils nur in älteren Fassungen vor.

**Einschränkungen der Unabhängigkeit:**

- Die Prüfer arbeiteten in einer Kopie ohne Git-Historie und ohne die vier älteren Dokumente. Fünf von ihnen (dtv-regelwerk, taf-regelwerk, wdsf-regelwerk, skating, netzwerk) riefen vor dem Lesen ihres Auftrags im Repository fünf Commit-Titel ab, einer davon lautete „P3 aus Runde 3 behoben …“. Damit war erkennbar, dass es frühere Runden gab. Einige sahen Dateinamen. Kein Prüfer gab an, eines der vier Dokumente geöffnet zu haben.
- Kommentare im Quelltext, die frühere Funde erwähnen, blieben in der Kopie stehen.
- Beim Datenschutzprüfer brach eine Antwort ab, seine Netzbefunde sind nur gelesen. Die drei P1 daraus habe ich am Code belegt.

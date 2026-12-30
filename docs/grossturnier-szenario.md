# Großturnier: Szenario und Drehbuch

Eine wiederholbare Probe für die größte Veranstaltung, die das Programm aushalten soll: drei Tage, drei Säle, WDSF- und DTV-Turniere nebeneinander, über 1.000 Paare, dazu die Störungen, die an solchen Wochenenden vorkommen.

Es gibt drei Wege, sie zu spielen:

| Weg | Womit | Dauer | Findet |
|---|---|---|---|
| Automatisch | `ctest -R behave_grossturnier` ([README](../tests/behave/grossturnier/README.md)) | wenige Minuten | falsches Verhalten, Datenverlust, Zeiten |
| Prüfer | „Lass den Prüfer Großveranstaltung das Drehbuch spielen“ (`pruefer-grossveranstaltung`) | eine Sitzung | Umwege, unklare Meldungen, Störungen, die zusammenkommen |
| Von Hand | dieses Drehbuch mit echten Rechnern, Druckern und Tablets | ein halber Tag | alles, was nur Geräte und Menschen zeigen |

## 1. Vorbilder

Abgerufen im Dezember 2026.

| | danceComp Wuppertal 2026 | Dance Sport Festival Bremen 2026 |
|---|---|---|
| Dauer | 4 Tage, 2. bis 5. Juli | 3 Tage, 26. bis 28. Juni |
| Turniere | 20 WDSF und 67 offene DTV-Turniere | 41 in der Ergebnisliste |
| Säle | 3 in der Historischen Stadthalle | 3 (20,5 × 15 m, 13 × 14 m, 21 × 19 m) |
| Starter | nicht veröffentlicht gefunden | fast 800 Paare, über 175 Solistinnen, über 1.400 Starts |
| Größtes Feld | nicht veröffentlicht gefunden | WM Senioren IV Standard, 201 Paare |
| Wertungsrichter | 26 bei der WDSF, dazu 2 Chairpersons | rund 60 |
| Check-in | schließt 30 Minuten vor Turnierbeginn, eine Startnummer fürs ganze Wochenende | auch am Vorabend |
| Quellen | [Zeitplan](https://dancecomp.de/teilnehmen/zeitplan/), [Anmeldung](https://dancecomp.de/teilnehmen/anmeldung/), [Funktionäre](https://dancecomp.de/teilnehmen/funktionaere/), [Ergebnisse](https://ergebnisse.dancecomp.de/2026/index.htm) | [Festival](https://dsf.ggcbremen.de/), [Fragen und Antworten](https://www.dsf.ggcbremen.de/de/faq), [Ergebnisse](https://ergebnisse.ggcbremen.de/2026-06-26.DSF/) |

Nicht gefunden: Zahl der Protokollteams, Aufbau des Netzes, Starter je Turnier bei der danceComp. Was das Szenario dazu festlegt, ist angenommen.

## 2. Die Veranstaltung

`tests/behave/grossturnier/szenario.py` erzeugt sie, jedes Mal gleich. Alle Namen sind erfunden.

| | |
|---|---|
| Titel, Datum | „Test: Großturnier Musterstadt“, 2. bis 4. Juli 2027 |
| Umfang | 75 Turniere, 1.120 Paare, 98 Solistinnen, 1.460 Starts |
| Säle | Großer Saal (Fläche 1), Mittlerer Saal (2), Oberer Saal (3) |
| Größtes Feld | World Open Adult Latein, Samstag 13:00 im Großen Saal, 194 Paare |
| Wertungsrichter | 26 WDSF, 21 DTV |
| Turnierleitung | je Saal Turnierleiter, Beisitzer und Protokoll, dazu 2 Chairpersons |
| Startnummern | eine je Starter für alle Turniere, WDSF höchstens dreistellig |

Der Titel beginnt mit „Test:“. Damit bietet das Programm im Ablauf Zufallswertungen an (`testmodus.md`), und niemand muss 194 Paare von Hand werten.

```bash
python3 tests/behave/grossturnier/szenario.py grossturnier.json
```

## 3. Aufbau für die Probe von Hand

- Ein Hauptrechner, drei weitere Rechner: zwei am Check-in, einer im zweiten Saal. Für S5 ein fünfter als Ersatz.
- Ein eigener Router ohne Internet, wie das temporäre Netz in der Halle. Ein Arbeitsplatz hängt am Kabel, einer am WLAN.
- Zwei Drucker verschiedener Hersteller. Zwei Tablets als Digis, eins in Reserve.
- Eine Person spielt die Störungen und sagt sie nicht an. Eine zweite stoppt die Zeit und schreibt mit.
- Jede Probe beginnt mit einer frisch erzeugten Datei. So lassen sich zwei Programmversionen vergleichen.

## 4. Ablauf

Die Zeiten sind die der gespielten Veranstaltung. Freitag und Sonntag laufen bei der Probe im Testmodus durch, die Störungen liegen auf dem Samstag.

| Zeit | Was läuft | Störung |
|---|---|---|
| Fr 17:00 | Check-in für den Samstag öffnet | |
| Sa 08:00 | Ansturm am Check-in, drei Plätze | S1, S2 |
| Sa 08:45 | Erste Turniere im Mittleren und Großen Saal | S3 |
| Sa 11:30 | Schlange am Check-in für das World Open | S4 |
| Sa 12:45 | World Open: Startliste und Rundenauslosung | S6, S7, S8 |
| Sa 13:00 | World Open, erste Runde auf Digis | S9, S11 |
| Sa 15:00 | World Open, Zwischenrunden, in den anderen Sälen DTV-Turniere | S5, S12 |
| Sa 17:00 | Siegerehrungen in zwei Sälen | S10 |

## 5. Störfälle

„Automatisch“ nennt die Datei in `tests/behave/grossturnier/`. Stand: 2026-12-29.

| Nr. | Störung | So wird sie ausgelöst | Erwartet | Automatisch | Stand |
|---|---|---|---|---|---|
| S1 | Stau am Check-in | 150 Paare in schneller Folge an drei Plätzen | 95 % der Buchungen in höchstens 2 s bestätigt, keine fehlt, keine doppelt | G8 | erfüllt |
| S2 | Wertungsrichter meldet sich morgens krank | im Check-in für den Tag abmelden | jedes seiner Turniere warnt vor dem Start mit Namen, die anderen nicht | G2 | erfüllt |
| S3 | Netz träge | Latenz 0,4 bis 1,2 s je Richtung (von Hand: weit entferntes WLAN) | jede Buchung kommt genau einmal an | G4 | erfüllt |
| S4 | Netz hängt | Netzstecker des Routers ziehen, nach 30 s wieder ein | Ampel in 10 s rot, Buchung wird abgelehnt statt verschluckt, danach von selbst grün | G4 | erfüllt |
| S5 | Hauptrechner fällt aus | Netzstecker und Akku weg, dann a) Neustart, b) Ersatzrechner | a) höchstens die letzten Sekunden fehlen, Arbeitsplätze kommen zurück; b) ein Arbeitsplatz übernimmt | G3, G4 | a) erfüllt; b) offen, nur mit gesicherter Datei und Verbinden von Hand; Plan: `architektur/mehrplatz.md` 16.4 |
| S6 | Paare treten nicht an | 9 von 194 fehlen, 4 weitere erst nach der Auslosung | Rundenfolge nach den Anwesenden; ausgehängte Gruppen bleiben, wie sie sind | G1 | erfüllt |
| S7 | Nur vier Tänze in der Vorrunde | Chairperson streicht einen Tanz („Tanz weglassen …“ beim Festlegen der Runde) | Zettel, Digis und Bericht zeigen vier Tänze, die nächste Runde hat wieder fünf oder einen anderen weniger | G1 | erfüllt |
| S8 | Paar steht in der Tür | gemeldet, nicht auf der Startliste, Bundessportwart erlaubt den Start; a) vor, b) nach der Auslosung | a) tanzt mit; b) Check-in und Ablauf sagen, dass eine Gruppe fehlt, und nennen den nächsten Schritt; „In die Runde aufnehmen …“ setzt es in jedem Tanz in die letzte Gruppe, die anderen bleiben; der Bericht nennt, wer entschieden hat | G6 | a) erfüllt; b) erfüllt; Bericht offen |
| S9 | Digi spinnt | Tablet ausschalten, WLAN aus, doppelt senden, Ersatzgerät nehmen | Zwischenstand bleibt, der Bogen zählt einmal, das alte Gerät ist gesperrt | G5 | erfüllt |
| S10 | Drucker streikt bei den Urkunden | a) Drucker aus, b) Papier mitten im Auftrag herausnehmen, dann zweiter Drucker | a) Meldung, zweiter Drucker druckt alles; b) nur die fehlenden Plätze nachdrucken | G7 | a) erfüllt; b) nur vor Ort zu prüfen |
| S11 | Wertungsrichter bricht in der laufenden Runde ab | nach drei von fünf Zetteln ausfallen lassen, Ersatz einsetzen | Wertungen der anderen bleiben, der Bericht nennt beide und wer entschieden hat | G2 | erfüllt |
| S12 | Drei Protokollteams zugleich | jedes Team öffnet ein Turnier in seinem Saal | jedes führt seins und sieht die anderen | G4 | erfüllt (`4-netz.feature`), auch mit gezogenem Kabel, Absturz und Übernahme durch einen anderen Rechner; am Arbeitsplatz nur Wertung von Papier |

In den automatischen Szenarien steht eine PDF-Datei für den Drucker: Lässt sie sich nicht schreiben, ist er ausgefallen. Die Digis sprechen dort nur das Netzprotokoll, die Seite auf dem Tablet prüfen die Szenarien der Zertifizierung.

Dazu spielt G9 alle 75 Turniere bis zur Endrunde und vergleicht den gespeicherten mit dem laufenden Stand.

Zu S7: Die WDSF Competition Rules (E.8.1.1) sehen über 60 Paaren vier Tänze in den frühen Runden vor. Die Chairperson wählt, der ausgelassene Tanz wechselt je Runde, ab der Runde mit 48 Paaren sind es alle fünf. Das WDSF-Dokument zum Turniermanagement (§ 3) verlangt dagegen bei Ranglistenturnieren immer alle fünf Tänze; die Rules sind jünger. Vorgabe im Programm sind alle fünf Tänze (Entscheidung des Nutzers 2026-12-30). Will die Chairperson auf vier gehen, legt sie das je Runde unter „Tanz weglassen …“ fest; vorbelegt ist der Tanz, der nach dem Wechsel an der Reihe ist, ihr Name steht im Turnierbericht. Weicht sie von E.8.1.1 ab (höchstens 60 Paare, ab der 48er-Runde, zweimal derselbe Tanz), weist es darauf hin und sperrt nicht. In der TSO fand sich keine solche Regel, bei DTV-Turnieren gibt es die Wahl nicht.

### Zusammentreffen

Einzeln übersteht ein Team fast jede Störung. Von Hand deshalb auch diese Paare spielen:

- S1 und S4: Das Netz hängt, während draußen 60 Paare warten. Weiß das Team am Check-in, wer schon eingecheckt ist und wer nicht?
- S5 und S9: Der Turnierrechner startet neu, während ein Wertungsrichter auf ein Ersatzgerät wechselt.
- S8 und S11: Ein Paar kommt dazu und ein Wertungsrichter geht, beides zwischen Auslosung und erster Gruppe.

## 6. Messlatte

| Frage | Bestanden, wenn |
|---|---|
| Ist etwas verloren? | Keine bestätigte Buchung und kein abgesendeter Bogen fehlt. Nach einem Stromausfall fehlen höchstens Eingaben der letzten 5 s |
| Hat das Programm etwas Falsches behauptet? | Was als gespeichert gilt, liegt am Hauptrechner. Kein Stand sieht aktuell aus, der es nicht ist |
| Wusste das Team weiter? | Zu jeder Störung nennt das Programm in seiner Meldung den nächsten Schritt |
| Ging es weiter? | Der Saal steht wegen des Programms nie länger als 5 Minuten |

Gemessen am 2026-12-29 auf einem Rechner mit simuliertem Netz: Check-in im Mittel 0,14 s, 95 % unter 0,3 s; Neustart bis zur geöffneten Veranstaltung unter 1 s; älteste verlorene Eingabe nach hartem Ausfall 2,8 s; Ampel rot nach 6 s. Ein echtes Hallennetz und ein alter Laptop sind langsamer.

## 7. Nach der Probe

1. Jeden Fehler zuerst als Szenario in `tests/behave/grossturnier/` nachstellen, dann beheben.
2. Was das Programm nicht kann: Szenario mit `@offen`, Eintrag in `offene-punkte.md`, Stand in der Tabelle oben.
3. Ist es behoben: `@offen` entfernen, Stand ändern.

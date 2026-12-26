# Anforderungen der WDSF an Turniersoftware (Zertifizierung)

Abrufdatum: 2026-12-19. Nur gelesen, in eigenen Worten zusammengefasst. Keine Zugangsdaten übernommen.
Nutzerhinweis: „für die wdsf ist das hier wichtig“ – Requirements-Seite des Zertifizierungs-Wikis.

## Quellen

- Q-REQ: https://github.com/jaykay-design/WDSF-Competition-Software-Certification/wiki/Requirements (zuletzt geändert 2021-11-16)
- Q-HOME: https://github.com/jaykay-design/WDSF-Competition-Software-Certification/wiki (Home, Zertifizierungsablauf)
- Q-CHK: https://github.com/jaykay-design/WDSF-Competition-Software-Certification/wiki/Scoring-checksum
- Q-README: https://github.com/jaykay-design/WDSF-Competition-Software-Certification (nur Verweis aufs Wiki, MIT-Lizenz)
- Q-API: https://github.com/jaykay-design/WDSF-API/wiki (Home, Accessing-the-service, Authentication, Scoring-methods, Competition-lifetime, Media-Types, Implementing-scrutiny-applications)
- Nicht abgerufen: Excel „WDSF scrutiny software certification.xlsx“ und `World_Dance_Tree.zip` (liegen im Repo unter `documents/`), API-Seiten Resource hierarchy, Link relations, Rate limiting, Examples, Competition example, API Client, API changes, Localisation, Access for member federations (nicht gelesen; zwei weitere Seiten im Wiki-Menü nicht benannt).
- WDSF-Testfälle für die Skating-Berechnung (Req. 2.1): nirgends öffentlich gefunden, kommen laut Q-REQ von der WDSF.

## Zweck und Ablauf der Zertifizierung

Quelle: Q-HOME, Q-REQ

- Seit 2013 darf bei WDSF-Veranstaltungen nur zertifizierte Auswertungssoftware („scrutineering software“) eingesetzt werden.
- Gilt auch für PDA-/Tablet-Software der Wertungsrichter, wenn sie eingesetzt wird.
- Zertifizierte Software muss die WDSF-Ergebnis-API bedienen (Ergebnisse zurückmelden).
- Ablauf:
  1. Hersteller prüft die eigene Software gegen die Anforderungen.
  2. Hersteller schickt Software + kurze Installationsanleitung an den technischen Kontakt der WDSF (Sport Commission, Technical Department).
  3. Optional Fernsitzung (TeamViewer) zur Beschleunigung.
  4. Test gegen die Anforderungen, möglichst aus der Ferne.
  5. Bei Spezialhardware (PDA) ggf. Termin vor Ort beim Hersteller.
  6. Technischer Kontakt berichtet an den Sport Director; dieser stellt den „proof of certification“ aus.
- Kommunikation ausschließlich auf Englisch.
- Prioritäten in Q-REQ:
  - „must“ = Pflicht; fehlt eines, keine Zertifizierung.
  - „should“ = empfohlen.
  - „action“ = Hersteller muss vorab Information liefern.
  - „optional“ = freiwillig.
  - Ohne Angabe = Priorität nicht genannt.

## Anforderungen (nahe am Original)

Quelle: Q-REQ. „Alle“ = alle Turnierarten, sofern nichts anderes steht. Das Wertungssystem ist, wo nicht genannt, nicht eingeschränkt.

### 1 Sicherheit

1. 1.1 Auswerter („scrutineer“) darf Wertungen („markings“) nicht ändern können. Pflicht.
2. 1.2 Nur der Vorsitzende („chairman“) kann per PIN/Passwort entsperren, um Wertungen zu ändern. Pflicht.
3. 1.3 Passwort setzt der Vorsitzende vor der Veranstaltung; nicht im Klartext speichern. Pflicht.
4. 1.4 Sicherung aller Daten während des Turniers, ohne dass die Software Dateien sperrt. Pflicht.
5. 1.5 Weitere Sicherheitsfunktionen beschreiben. Action.

### 2 Berechnung / Skating

6. 2.1 Korrektheit der Skating-Berechnung mit WDSF-Testfällen nachweisen. Pflicht, alle.
7. 2.2 Skating-Regeln 1–11 umsetzen. Pflicht, alle.
8. 2.3 WDSF-Regeln unterstützen, ausdrücklich Redance, Star-Couples („gesetzte Paare“), Disqualifikation. Pflicht, alle.
9. 2.4 Platzberechnung nach WDSF-Regeln. Pflicht, alle.
10. 2.5 Eingabemodus „nach jedem Tanz, Einzelwertung“: jede Wertung jedes Richters je Tanz erfassen, nicht nur Summen. Priorität nicht genannt, alle.
11. 2.6 Bei WDSF-Turnieren nur diesen Einzelwertungsmodus erlauben. Should, nur WDSF-Turniere.

### 3 Ausdrucke

12. 3.1 Liste der tanzenden Paare. Pflicht.
13. 3.2 Rundenauslosung nach Gruppen (Heats), dann nach Nummern sortiert. Pflicht.
14. 3.3 Rundenauslosung nach Paaren sortiert mit Heat und Tanz je Paar. Priorität nicht genannt.
15. 3.4 Wertungen einer Runde („markings“). Pflicht.
16. 3.5 Liste ausgeschiedener Paare mit Namen und Platz, nach Platz sortiert. Pflicht.
17. 3.6 Leere Wertungsbögen mit den Nummern der tanzenden Paare. Pflicht.
18. 3.7 Paarnummern aufsteigend. Pflicht.
19. 3.8 Nummern wahlweise nach Heats sortiert (erst Heat, dann Nummer). Should.
20. 3.9 Alle Ausdrucke englisch in lateinischer Schrift. Pflicht.
21. 3.10 Liste der Offiziellen (Wertungsrichter, Vorsitzender usw.). Pflicht.
22. 3.11 Ergebnisse der Qualifikationsrunden (Plätze, Wertungen). Pflicht.
23. 3.12 Endergebnis mit Berechnung und Skating-Tabelle. Pflicht.
24. 3.13 Liste fehlender oder entschuldigter Paare. Pflicht.
25. 3.14 Prüfsummen-Bericht („scoring checksum“) in 3 Exemplaren, je mit Unterschriftsfeldern für Wertungsrichter, Auswertung, Vorsitzenden; Turnier und Offizielle eindeutig benannt. Pflicht.

### 4 Datenexport

26. 4.1 WDSF-API zur Ergebnisübermittlung unterstützen. Pflicht.
27. 4.2 Ergebnisse als HTML exportieren. Should.
28. 4.3 Fehlende Paare über die API melden (siehe 5.11). Pflicht.

### 5 Allgemein

29. 5.1 Zufällige Rundenauslosung, je Tanz getrennt. Pflicht, alle.
30. 5.2 Zufällige Rundenauslosung, für alle Tänze gleich. Pflicht, alle.
31. 5.3 Auslosung in festen Heats, nach Nummern sortiert. Pflicht, alle.
32. 5.4 Tanzreihenfolge änderbar. Pflicht, WDSF-Solo-Finals.
33. 5.5 Regeln aller relevanten WDSF-Turniere unterstützen. Pflicht, alle WDSF.
34. 5.6 Redance unterstützen. Pflicht, alle.
35. 5.7 Disqualifikation nach WDSF-Regeln. Pflicht, alle.
36. 5.8 Gesetzte („Star“-)Paare. Pflicht, alle.
37. 5.9 Anzahl der Kreuze für die nächste Runde frei einstellbar und auf dem Wertungsbogen gedruckt. Pflicht, alle.
38. 5.10 Oberfläche englisch, lateinische Schrift. Pflicht, alle.
39. 5.11 Nichterschienene als „missing“ (ohne Nachricht) oder „excused“ (Veranstalter informiert) markieren. Pflicht, alle.
40. 5.12 Tanzreihenfolge im Finale ändern (Solo-Tänze). Pflicht, WDSF International Open.
41. 5.13 PDA-Lösung erforderlich. Priorität nicht genannt, alle WDSF.
42. 5.14 Intern verwendete Richterkennzeichen (A, B, C …) müssen mit den an die WDSF übermittelten übereinstimmen. Priorität nicht genannt.

### 6 Neues Wertungssystem „Judging System 2.1“ (JS 2.1)

43. 6.1 Unterstützung insgesamt optional; wenn umgesetzt, gelten 6.2–6.6 als „should“.
44. 6.2 Paare, Heats, Punkte im Format des WDSF-Media-Teams schreiben (Format: `World_Dance_Tree.zip` im Repo, nicht gelesen).
45. 6.3 Ergebnisse aus der offiziellen WDSF-Wertungssoftware zurücklesen; Punkte nicht selbst berechnen (Berechnung kann kurzfristig ändern).
46. 6.4 Modus JS 2.1: jeder Richter bewertet je Paar eine Komponente.
47. 6.5 Modus JS 2.1: jeder Richter bewertet je Paar alle Komponenten (Formation, Show Dance).
48. 6.6 Variable Zahl von Komponenten (z. B. niedrige Klassen ohne Choreografie).

### 7 Mobilgerät / PDA

49. 7.1 Datenrettung nach Absturz des Geräts. Pflicht.
50. 7.2 Sprache mindestens Englisch, weitere optional. Pflicht.
51. 7.3 Richter signiert nach jeder Runde. Pflicht.
52. 7.4 Signatur erscheint auf den gedruckten Wertungsbögen. Pflicht.
53. 7.5 Digitale Signatur erlaubt, wenn Infrastruktur vorhanden. Optional.
54. 7.6 „Helpmarks“ (Paar vormerken ohne zu werten). Optional.
55. 7.7 Helpmarks werden nicht zu Kreuzen, wenn weniger Kreuze als verlangt gesetzt sind. Pflicht.
56. 7.8 Paare nach Heat, dann Nummer sortiert. Pflicht.
57. 7.9 Heats auf getrennten Seiten, Wechsel klar und einfach. Should.
58. 7.10 Richter bestätigt seine Wertung nach jedem Tanz. Pflicht.
59. 7.11 Nach Bestätigung kein Zurück in diesen Tanz. Pflicht.
60. 7.12 Bis zur Bestätigung sind Änderungen frei möglich. Pflicht.
61. 7.13 Beschreiben, wie die vollständigen Wertungen auf den PC übertragen werden. Action.
62. 7.14 Richter am Gerät namentlich identifiziert (fest oder aus Richterliste), Turnier auf dem Bildschirm erkennbar. Pflicht.
63. 7.15 Zu früheren Heats desselben Tanzes zurückkehren. Pflicht.
64. 7.16 Anzeige: Zahl der Paare und Zahl der Weiterkommenden. Pflicht.
65. 7.17 „Remember points“ für unsichere Entscheidungen. Pflicht.
66. 7.18 Nächster Tanz erst bei richtiger Anzahl gewählter Paare. Pflicht.
67. 7.19 Doppelte Platzvergabe im Finale klar als Fehler zeigen oder sperren. Pflicht.
68. 7.20 Im Finale mehrere Paare auf dem letzten Platz zulassen, wenn zwei oder mehr aufhören zu tanzen. Pflicht.
69. 7.21 Fehlendes Paar (Veranstalterfehler) am PDA einfach nachtragen. Pflicht.
70. 7.22 Prüfsumme einer Runde am Gerät berechnen und anzeigen, nur aus lokal gespeicherten Daten. Pflicht.
71. 7.23 Bei geteilten Geräten alle Rundenprüfsummen jederzeit abrufbar; auf einem Server mit dem Richterpasswort verschlüsselt gespeichert. Should.

**Umsetzungsstand (2026-12-25), gilt für Kreuze, Plätze und AJS, auch bei DTV-Turnieren:**

- Umgesetzt: 7.1, 7.2, 7.3, 7.4, 7.8, 7.9, 7.10, 7.11, 7.12, 7.13 (Beschreibung in `digitale-wertung.md`), 7.14, 7.15, 7.16, 7.19, 7.22 und 7.23 bis auf die verschlüsselte Ablage auf einem Server.
- 7.15 gilt nicht für AJS: Dort zeigt das Gerät nach dem Handbuch nur die laufende Gruppe.
- Abweichend: 7.18. Eine falsche Kreuzzahl führt zu einer Warnung, das Bestätigen bleibt möglich (Entscheidung des Nutzers, TSO).
- Offen: 7.6 und 7.7 Helpmarks, 7.17 Remember points, 7.20 mehrere Paare auf dem letzten Platz, 7.21 Paar am Gerät nachtragen, 7.5 qualifizierte digitale Signatur, 3.14 Vereinbarung der Prüfsummen als Ausdruck.
- Aus dem Chairpersons’ Handbook 4.1 umgesetzt: Komponente groß, Hinweis „nur Presentation“, Countdown mit roten letzten 15 Sekunden, Bestätigen erst mit allen Paaren. Offen: Der Turnierrechner schaltet die Gruppen nicht zentral weiter.

## Prüfsumme (Scoring checksum)

Quelle: Q-CHK

- Zweck: Jeder Wertungsrichter bekommt je Runde eine ganze Zahl, mit der er prüft, dass seine Wertungen beim Hochladen auf die WDSF-Seite nicht verändert wurden.
- Beispiel: Turnier mit Runden 1, Redance, 2, 3, 4, Finale ergibt sechs Zahlen je Richter.
- Berechnung Runden mit Kreuzen:
  - Je Tanz SHA-1 über die aufsteigend sortierten Startnummern der Paare mit Kreuz; durch Star-Regel gesetzte Paare bleiben außen vor.
  - Dann SHA-1 über die aneinandergehängten Tanz-Digests (rohe Bytes, nicht Hex), Reihenfolge nach Tanzname.
  - Prüfsumme = letzte 2 Bytes, big-endian unsigned, modulo 10000.
- Skating-Finale: wie oben, aber Startnummern in der Reihenfolge der vom Richter vergebenen Plätze.
- Judging-System-2-Runden: je Tanz Startnummer + Punktzahl, nach Startnummer sortiert, dann wie oben kombiniert.
- Verwendung:
  - PDA zeigt die Zahl sofort nach jeder Runde; bleibt bis Veranstaltungsende auf dem Gerät.
  - Richter vergleicht auf der WDSF-Turnierseite (Spalte „Verification“ im Untermenü „Adjudicators“).
  - Am Ende wird je Richter eine Vereinbarung gedruckt (Prüfsummen je Runde, z. B. „1:2517, R:2216, 2:… F:998“), von Vorsitzendem, Auswerter, Richter unterschrieben, je Partei eine Kopie.
- Das Beispiel der Seite (Runde 1 ergibt 74) taugt als Testfall für unsere Implementierung.

## Schnittstellen zur WDSF (nur Beschreibung)

Quelle: Q-API. Nichts gegen echte Server aufgerufen.

- Zweck: standardisierter Austausch von Turnierdaten; zertifizierte Software muss Ergebnisse zurückmelden.
- Als erfolgreiche Anwender gelistet (Stand Seite 2020-04, Auswahl): DAnCE, Skating System, TPS, Dance2000, TAS, WDSScore, DanceWork, ProDance, MasterDance.
- Basis-URLs:
  - Produktion v1 (stabil): `https://services.worlddancesport.org/api/1`
  - v2 (vorläufig): `https://api.wdsf.org/api/2`
  - Sandbox v1 zum Testen: `https://sandbox.worlddancesport.org/api/1`; Sandbox/Staging werden auf Anfrage beim WDSF-Webmaster für 16 Stunden über eine Entwicklerkonsole freigeschaltet.
- Authentifizierung:
  - Nur TLS 1.1 oder neuer; Serverzertifikat prüfen.
  - v1: HTTP Basic; Zugang aus einer Nur-Lese-„Service-Consumer“-Registrierung im WDSF-SSO.
  - v2: Token im Header `X-WDSF-API-KEY`, im WDSF-Profil erzeugt.
  - Stellvertretung per Header `X-OnBehalfOf` (MIN der Person) nur auf Anfrage beim WDSF-Webmaster.
  - Schreibzugriff läuft über API-Konsumenten; Browser-Zugriff ist nur lesend, Listen auf 100 Einträge begrenzt.
- Format: XML oder JSON, UTF-8; Datum GMT `YYYY-MM-DDThh:mm:ss`; Dezimalpunkt; `Accept`-Header Pflicht; gzip/deflate möglich; `Content-Length` bei POST/PUT; Listen filterbar (z. B. `from`/`to` bei `/competition`).
- Medientypen: `application/vnd.worlddancesport.<name>+xml|+json`; Hauptressourcen competition, participant, round, result, couple, team, official, person, ranking, schedule, status.
- Turnier (competition): id, discipline, age, coefficient, date, division, country, location, type, status; schreibbar ist nur der Status.
- Status-Ablauf: PreRegistration → Registering → RegistrationClosed → InProgress → Processing → Closed (oder Cancelled).
  - InProgress: mind. ein Teilnehmer, ein Wertungsrichter, ein Vorsitzender; Auswertung trägt nach jeder Runde Platz/Ergebnis der ausgeschiedenen Paare ein.
  - Processing/Closed: alle anwesenden Paare müssen einen Platz haben; Closed sperrt das Turnier, WRL-Punkte und Koeffizient werden berechnet.
  - Die Auswertung darf in Registering/RegistrationClosed Teilnehmer und Offizielle hochladen oder ändern.
- Teilnehmer (participant): id, number (schreibbar), Status (Registered, Present, Noshow, Excused, Disqualified, Withdrawn), rank (schreibbar, 0 löscht), rounds (schreibbar).
- Runde: name (Standard/Latein: 1, R, 2–9, F), maxDeviation, recalls, marksRequested (optional), dances (Tanzname, isGroupDance, scores).
- Ergebnis-Upload: Ressource „result“, nur schreibbar, Stapel aus Teilnehmer-id, rank, rounds; Antwort OK oder Conflict (zeilenweise, Mischung aus Erfolg und Fehler möglich).
- Score-Typen (Auswahl):
  - Marks: Richter + gesetzte Paare (Kreuze).
  - Final: Richter + Platz je Tanz.
  - On-Scale (JS 2.0/2.1/3.0/Skating): Richter, tq, mm, ps, cp, reduction (Abzug vom Vorsitzenden).
  - Weitere Systeme (IDO, Disco, MTC, TCPS, TVOEM, Breaking, e-Sports) für Nicht-Standard/Latein-Sparten.
- Wertungsmethoden laut API-Wiki:
  - Skating: `mark` (Vorrunden, Kreuze) und `final` (Plätze je Tanz, Regeln 5–11).
  - AJS-Familie: Komponentenwerte je Richter und Tanz, Nullen ignorieren, Median, Werte weiter als `maxDeviation` vom Median verwerfen, Rest mitteln (3 Nachkommastellen), Multiplikatoren, Tanzwert = Summe der Komponenten minus Abzug des Vorsitzenden, Rundenwert = Summe der Tänze.
  - „OnScale 3“ (TQ, MM, PS, CP) ist das aktuelle AJS 3.0 (seit 2017); „OnScale Skating“ wandelt vier Komponentenwerte in Plätze um, braucht `recalls` in Vorrunden, für Standard/Latein seit 2024.
- Details zu Endpunkten (Ressourcenhierarchie, Linkrelationen, Rate Limiting) nicht gelesen.

## Abgleich mit dem Code (2026-12-26)

Punkt für Punkt im Code nachgesehen, nichts davon ausgeführt. Zeilennummern sind ungefähr; ein `*` am Test heißt: nur nach dem Namen zugeordnet.

### Tabelle

Abkürzungen:
- P = Pflicht, S = Should, O = optional, A = Action, – = keine Priorität genannt, „S*" = Should nur bei Umsetzung von JS 2.1
- `tst_druck` = `src/druck/tst_druck.cpp`, `tst_wdsf` = `src/wdsf/tst_wdsf.cpp`, `tst_digi`, `tst_digiablage`, `tst_digiajs` = `src/server/`, übrige `tst_*` = `tests/`, sofern kein Pfad dabeisteht
- `digi.js` = `src/server/web/digi/digi.js`

#### 1 Sicherheit
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 1 (1.1) | P | fehlt | `src/app/ablaufseite.cpp:setzeWertung`, `src/app/runden.cpp:kreuzGeaendert`; Protokoll `src/kern/ablauf.cpp:vermerkeKorrektur` | keiner für eine Sperre (`tst_rundenablauf:korrekturNachRundenende`* betrifft das Protokoll) | Wertungen sind bis zum Abschluss des Turniers frei änderbar, nur protokolliert. Digi-Bögen sind nach Abgabe zu, die Korrektur am Rechner verlangt aber nur Name und Grund. |
| 2 (1.2) | P | fehlt | `src/server/leitungszugang.h` ist nur der Koppelcode des Tablets | keiner | PIN/Passwort der Chairperson zum Entsperren |
| 3 (1.3) | P | fehlt | – | keiner | Passwort und Hash. Nebenbefund: WR-PINs stehen im Klartext in `<name>.digi` (dokumentiert). |
| 4 (1.4) | P | erfüllt | `src/daten/sicherung.*:legeSicherungAn, Sicherungsdienst`; `src/daten/speicher.cpp` (QSaveFile) | `tst_sicherung:anlegenUndPruefen, dienstZeitUndEreignis, zweitesZiel, wiederherstellen` | Keine Dateisperre im Code gefunden; dass Dateien frei bleiben, prüft kein Test. |
| 5 (1.5) | A | teilweise | `docs/digitale-wertung.md`, `docs/architektur/arc42.md` | entfällt | Zusammenhängende englische Beschreibung für die WDSF |

#### 2 Berechnung
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 6 (2.1) | P | nur mit WDSF klärbar | `src/kern/skating.cpp:werteEndrunde` | `tst_skating:einzeltanz, platztabelle, endrunde` (TSO-, dancepartner- und Wikipedia-Beispiele) | Die Testfälle der WDSF liegen nicht vor. |
| 7 (2.2) | P | erfüllt | `skating.cpp:werteTanz, werteSumme, werteEndrunde, pruefeEndrunde` | dieselben, dazu `regel11BleibtGeteilt, pruefeEndrunde` | Regel 1 (genaue Kreuzzahl) nur als Warnung, siehe 7.18. Laut `docs/wdsf-regeln-abgleich.md` sind einzelne Beispiele des WDSF-Dokuments noch keine Testfälle. |
| 8 (2.3) | P | teilweise | `src/kern/rundenablauf.cpp:wdsfGesetztePaare, wdsfRundenfolge`; `src/kern/gesamtergebnis.cpp` | `tst_rundenablauf:wdsfOpenTabelle, wdsfTabelle`; `tst_auswertung:wdsfDisqualifikationInDerEndrunde, hoffnungsrundeUndGesetztePaare` | Redance lässt sich nicht anlegen (5.6); Sternpaare und DQ sind da. |
| 9 (2.4) | P | erfüllt | `gesamtergebnis.cpp:gesamtergebnisImTurnier` | `tst_auswertung:wdsfRueckzugVerhindertNachruecken, wdsfRueckzugHinterNullKreuzen, wdsfSchnittMitAbwesenden`; `tst_wdsf:ergebnisse*` | Offen bei der WDSF: mehrere Paare Letzte in einem Finaltanz |
| 10 (2.5) | – | erfüllt | `src/kern/eingabemaske.cpp`, `src/app/tanzmaske.cpp` | `tst_eingabemaske:tanzzettelErgebenDenZettel` | – |
| 11 (2.6) | S | fehlt | `ablaufseite.cpp` ~3093 | keiner | Die Eingabearten „Kreuzsumme(n)" sind bei WDSF-Turnieren weiter wählbar. Digi-Freigabe und Upload lehnen Summenrunden ab. |

#### 3 Ausdrucke
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 12 (3.1) | P | erfüllt | `src/druck/listen.cpp:startliste, korrigierteStartliste, qualifiziertePaare` | `tst_druck:pdfStartlisteMitUmbruch, korrigierteStartliste, qualifizierteUndAusgeschiedene` | – |
| 13 (3.2) | P | erfüllt | `listen.cpp:auslosungGruppen` | `tst_druck:auslosungslisten`; `tst_rundenablauf:jedesPaarGenauEinmalJeTanz` | – |
| 14 (3.3) | – | erfüllt | `listen.cpp:auslosungPaare` | `tst_druck:auslosungslisten` | – |
| 15 (3.4) | P | erfüllt | `listen.cpp:wertungenDerRunde, ajsEinzelwertungen` | `tst_druck:wertungenKreuzrunde`; AJS nur Selbsttest `src/app/demo.cpp` ~4262 | – |
| 16 (3.5) | P | erfüllt | `listen.cpp:ausgeschiedenePaareDok` | `tst_druck:qualifizierteUndAusgeschiedene, ausgeschiedeneOhneKreuze` | Erst druckbar, wenn die Folgerunde steht |
| 17 (3.6) | P | erfüllt | `listen.cpp:wrZettel, ajsZettel` | `tst_druck:wrZettelKreuzrunde, wrZettelEndrunde, wrZettelFortsetzung`; AJS nur Selbsttest | – |
| 18 (3.7) | P | erfüllt | `listen.cpp:wrZettel` (`sortiert`) | keiner für die Reihenfolge | – |
| 19 (3.8) | S | teilweise | `listen.cpp:wrZettel` | `tst_druck:wrZettelKreuzrunde` (nur Heat-Ziffer) | Wahl „erst Heat, dann Nummer"; heute steht nur die Heat-Ziffer klein im Feld. |
| 20 (3.9) | P | erfüllt | `src/druck/uebersetzung.cpp`; `src/app/druckoptionen.cpp:druckSprache` | `tst_druck:englischeAusdrucke` | Sprache ist eine Rechnereinstellung (Vorgabe Deutsch), beim WDSF-Turnier nicht vorgewählt. Eingaben in nichtlateinischer Schrift werden nicht geprüft. |
| 21 (3.10) | P | teilweise | `src/druck/veranstaltungslisten.cpp:offizielle, wertungsrichterliste`; `src/druck/wertungslisten.cpp:wdsfTurnierbericht` | `tst_druck:veranstaltungslisten, wdsfTurnierbericht` | Eine Liste je Wettbewerb mit allen Offiziellen, Funktion, Buchstabe, Land. Der Turnierbericht kommt erst nach dem Finale und ohne Scrutineer. |
| 22 (3.11) | P | erfüllt | `src/druck/unterlagen.cpp:wertungstabelleGesamt, qualifikationsuebersicht` | `tst_druck:wertungsmatrixen` | – |
| 23 (3.12) | P | erfüllt | `listen.cpp:wertungstabelle, ergebnisliste` | `tst_druck:skatingTabelle, wertungstabelleInhalt, ergebnislisteStimmtMitSkating` | – |
| 24 (3.13) | P | erfüllt | `listen.cpp:korrigierteStartliste`, Abschnitt „Nicht startend" | `tst_druck:korrigierteStartliste` (nur entschuldigt, abgemeldet) | Keine eigene Liste; wer erst zu einer Runde nicht antritt, steht nicht darin; Englisch „absent without excuse" statt „missing". |
| 25 (3.14) | P | fehlt | Vorstufe `src/druck/digilisten.cpp:digiWertungsboegen` | keiner | Beleg je WR über alle Runden, dreifach, mit Unterschriften von WR, Scrutineer und Chairperson. Prüfsummen gibt es nur für Digi-Bögen (`digidienst.cpp:wdsfPruefsummeDerRunde`), nicht für Papier-Runden. |

#### 4 Export
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 26 (4.1) | P | teilweise | `src/wdsf/wdsfupload.cpp:planeWdsfUpload`; `src/app/wdsfhochladen.*`; Schalter `src/app/hauptfenster.h:221 kWdsfHochladenFreigegeben = false` | `tst_wdsf:hochladenHinUndZurueck, hochladenAbsoluteWertung, hochladenFormation, hochladenZwischendurch, schreibenIstAbgeschaltet` (nur Attrappe) | Abgeschaltet, nie gegen die echte Schnittstelle erprobt. Offizielle, Teilnehmer und Wettbewerbsstatus melden: im Client vorhanden, ohne Bedienung. |
| 27 (4.2) | S | erfüllt | `src/html/htmlexport.cpp:exportiereHtml` | `tst_html:dateienUndLinks, platzierungenWieKern, skatingRechenweg, optionen` | – |
| 28 (4.3) | P | teilweise | `wdsfupload.cpp` ~318–332 (Excused/Noshow/Withdrawn) | `tst_wdsf:hochladenStatusUndHindernisse` | Wirkt erst mit freigegebenem Upload |

#### 5 Allgemein
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 29 (5.1) | P | erfüllt | `src/kern/auslosung.cpp:loseGruppen`; `ablaufseite.cpp:lose` | `tst_rundenablauf:jeTanzNeuGemischt, jedesPaarGenauEinmalJeTanz` | – |
| 30 (5.2) | P | teilweise | `loseGruppen(…, jeTanzNeu=false)` | `tst_rundenablauf:jeTanzNeuGemischt` (Kern) | Auswahl in der Oberfläche. Beide Losknöpfe losen je Tanz neu; Umweg nur über „Auslosung eingeben, für alle Tänze gleich". |
| 31 (5.3) | P | fehlt | nur Eintippen: `runden.cpp:uebernehmeExtern` | keiner (`externeAuslosung` prüft nur das Eintippen) | Feste Heats nach Startnummer auf Knopfdruck |
| 32 (5.4) | P | fehlt | `src/app/seiten.cpp` ~1598 (nur an-/abwählen); `Runde::taenze` könnte es tragen | keiner | Reihenfolge der Tänze im Finale ändern |
| 33 (5.5) | P | teilweise | `regelwerk/wdsf-2025/2026/2027.json`; `rundenablauf.cpp:wdsfRundenfolge` | `tst_rundenablauf:wdsfTabelle, wdsfOpenTabelle, wdsfGleichstand`; `tst_ajs:neueTurnierformenUndWertungsrichter`* | Rundentabellen über 192 (Open) bzw. 280 Paare, onScaleSkating, Solo/Synchro/Choreographic, Solo-/Duell-Finale. Quellen der Regelwerke 2025/2026 unbelegt. |
| 34 (5.6) | P | abweichend | Regelwerk-Schalter `redance: false`; `istHoffnungsrunde` | `tst_auswertung:hoffnungsrundeUndGesetztePaare`; `tst_wdsf:ergebnisseRedance, hochladenGesetzteUndRedance` | Bewusst nicht gebaut (Entscheidung 20.12.2026). Vorhandene Redance-Runden werden importiert, gerechnet und gesendet. |
| 35 (5.7) | P | erfüllt | `Ausfallart::Disqualifikation`, `dqPlatzEndrunde` | `tst_auswertung:wdsfDisqualifikationInDerEndrunde, wdsfAufrueckenSkatetOhneDisqualifiziertesPaar`; `tst_ajs:disqualifikationWdsfImGesamtergebnis`* | Das Handbuch widerspricht sich (1.2/1.11 gegen 1.4): bestätigen lassen |
| 36 (5.8) | P | erfüllt | `rundenablauf.cpp:wdsfGesetzteInFolgerunde`; `src/wdsf/wdsfrangliste.cpp:wdsfSternpaare` | `tst_rundenablauf:wdsfOpenTabelle`; `tst_wdsf:sternpaareNachRangliste, ergebnisseGesetztePaare` | Freilose für Runde 3 nicht im Ranglisten-Dialog |
| 37 (5.9) | P | erfüllt | `ablaufseite.cpp:m_vorgabe` → `Runde::zuQualifizieren`; `wrZettel` | `tst_druck:wrZettelKreuzrunde` (Druck) | Kreuzzahl und Zahl der Weiterkommenden sind ein Feld; die API trennt sie. |
| 38 (5.10) | P | erfüllt | `src/app/sprache.*`, `src/app/uebersetzungen/tanzturnier_en.ts` | `src/app/tst_sprache.cpp:alleVorlagen, texteUndFormate, kernsaetze` | Prüfmeldungen zu Regeldateien bleiben deutsch (dokumentiert) |
| 39 (5.11) | P | erfüllt | `Anwesenheit::FehltEntschuldigt/FehltUnentschuldigt`; `ablaufseite.cpp:setzeAnwesenheit`; `src/app/checkin.cpp` | indirekt `tst_druck:korrigierteStartliste`, `tst_wdsf:hochladenStatusUndHindernisse` | – |
| 40 (5.12) | P | fehlt | wie 5.4 | keiner | wie 5.4 |
| 41 (5.13) | – | erfüllt | `src/server/digidienst.*`, `digi.js`, `mobil/android`, `mobil/ios` | `tst_digi`, `tests/digi-live.mjs` | Echte Geräte laut Doku nicht erprobt |
| 42 (5.14) | – | teilweise | `src/wdsf/wdsfimport.cpp` ~281–313 | `tst_wdsf` (Übernahme der Buchstaben beim Import); für den Hinweis bei Abweichung keiner gefunden | Ein Buchstabe je Person für die ganze Veranstaltung; Abweichung nur als Hinweis. Der Buchstabe wird nicht gesendet, Wertungen gehen über die WDSF-Kennung. |

#### 6 Judging System 2.1
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 43 (6.1) | O | abweichend | `src/kern/ajs.*` (AJS 3.0) | `tst_ajs:testvektoren` u. a. | JS 2.1 selbst |
| 44 (6.2) | S* | fehlt | `src/tvexport` ahmt das Altprogramm nach | keiner | Format des WDSF-Medienteams |
| 45 (6.3) | S* | abweichend | `ajs.cpp:werteAjs` rechnet selbst; Vergleich mit WDSF-Plätzen beim Import | `tst_ajs`, `tst_wdsf:ergebnisse*` | Rücklesen aus der offiziellen WDSF-Software |
| 46 (6.4) | S* | teilweise | AJS 3.0: ein Wert für zwei Komponenten (Gruppentanz), zwei Werte im Solo | `tst_ajs` | Regelwerk „eine Komponente je WR" |
| 47 (6.5) | S* | fehlt | `AjsEintrag wert1/wert2` | keiner | Vier Komponenten je WR |
| 48 (6.6) | S* | teilweise | `AjsRegeln::komponenten` (Liste aus der Regeldatei) | keiner | Regelwerk mit weniger Komponenten |

#### 7 Gerät
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 49 (7.1) | P | erfüllt | `digi.js:speichereBogen`; `src/server/digiablage.cpp` | `tst_digiablage:neustartRundgang, getauschtesDigiMachtWeiter`; `digi-live.mjs` | – |
| 50 (7.2) | P | erfüllt | `digi.js:TEXTE.en` | `tst_digi:sprachen`; `digi-live.mjs`; `tests/app-texte.mjs` | – |
| 51 (7.3) | P | erfüllt | `digi.js:unterschriftsfeld, unterschriftGueltig` | `tests/digi-regeln.json` (unterschrift); `tst_digiablage:bestaetigungUnterschriftPruefsumme` | Nur das Gerät erzwingt sie; der Server nimmt Bögen ohne Unterschrift an. |
| 52 (7.4) | P | erfüllt | `digilisten.cpp:digiWertungsboegen` | `src/druck/tst_digilisten.cpp:wertungsboegen` | – |
| 53 (7.5) | O | fehlt | – | keiner | Qualifizierte Signatur |
| 54 (7.6) | O | fehlt | – | keiner | Helpmarks |
| 55 (7.7) | P | fehlt | hängt an 7.6 | keiner | Ohne Helpmarks gegenstandslos; bestätigen lassen |
| 56 (7.8) | P | teilweise | `digi.js:heats`; `digidienst.cpp` ~2029 | `tst_digi:auftragKreuzrunde` | Geloste Heats sind sortiert. Eingetippte Heats behalten die Tippreihenfolge, eingefügte Paare stehen am Heat-Ende (`auslosung.cpp:passeAuslosungAn`); weder Server noch Gerät sortiert nach. |
| 57 (7.9) | S | erfüllt | `digi.js:ansichtKreuze` | keiner gefunden | – |
| 58 (7.10) | P | erfüllt | `digi.js:bestaetigeTanz` | `tst_digiablage:bestaetigungUnterschriftPruefsumme` | – |
| 59 (7.11) | P | erfüllt | Server 409 `tanz_bestaetigt` | dito; `tst_digiajs:heatsBestaetigungUnterschrift` | – |
| 60 (7.12) | P | erfüllt | `digi.js`, `digidienst.cpp` | `tst_digi:kreuzrundeBisInsModell`; `digi-live.mjs` | – |
| 61 (7.13) | A | teilweise | `docs/digitale-wertung.md` | entfällt | Englische Fassung für die WDSF |
| 62 (7.14) | P | erfüllt | `digi.js` (Kopfzeile), PIN je WR | `tst_digi:anmeldungPin, auftragKreuzrunde` (Daten) | – |
| 63 (7.15) | P | erfüllt | `digi.js:fussNavigation`, Heat-Reiter | keiner gefunden | Bei AJS absichtlich nur der laufende Heat |
| 64 (7.16) | P | erfüllt | `digi.js:tanzkopf` | nur Daten (`auftragKreuzrunde`) | Bei AJS mit mehreren Heats steht dort „Heat x von y", beide Zahlen fehlen. |
| 65 (7.17) | P | fehlt | – | keiner | Remember points |
| 66 (7.18) | P | abweichend | `digi.js:frageBestaetigen` („Trotzdem bestätigen"); Server 409 `warnung` | `tst_digi:kreuzrundeBisInsModell` hält die Abweichung fest | Harte Sperre bei falscher Kreuzzahl (Entscheidung 2026-12-26: bei WDSF-Turnieren sperren, bei DTV-Turnieren weiter nur warnen; noch zu bauen) |
| 67 (7.19) | P | erfüllt | `digi.js:platzStand, ansichtPlaetze`; Server 422 `plaetze` | `digi-regeln.json` („doppelt und fehlend"); `tst_digi:endrunde`* | – |
| 68 (7.20) | P | teilweise | Ausfall wird am Rechner markiert; `skating`/`sonderfaelle` setzen die Paare ans Ende | `tst_digi:endrundeMitAusfall`; `tst_sonderfaelle:ausfallEndrundeZweiPaare` | Der WR kann den letzten Platz nicht selbst mehrfach vergeben. Der Server lehnt doppelte Plätze ab. |
| 69 (7.21) | P | fehlt | – | keiner | Fehlendes Paar am Gerät nachtragen |
| 70 (7.22) | P | erfüllt | `digi.js:wdsfPruefsumme`; `digidienst.cpp:wdsfPruefsumme`; Kotlin/Swift `Regeln` | `digi-regeln.json` (WDSF-Beispiele 74, 2776, 6206); `tst_digiablage:bestaetigungUnterschriftPruefsumme` | Gerät zeigt „74", Druck „0074" |
| 71 (7.23) | S | teilweise | `digi.js:pruefsummen, merkePruefsumme` | keiner für die Liste | Nur auf dem benutzten Gerät abrufbar, unverschlüsselt |

### Lücken nach Priorität
Umfang geschätzt aus dem Code: klein = eine Stelle, mittel = mehrere Schichten, groß = eigenes Paket.

#### Pflicht, ohne Vorarbeit der WDSF machbar
| Punkt | Umfang |
|---|---|
| 1.1–1.3 Chairperson-Passwort, Sperre auf allen Wegen (Ablauf, Rundenseite, Digi-Korrektur, Netzarbeitsplätze) | groß |
| 3.14 Vereinbarung der Prüfsummen, dazu Prüfsumme für Papier-Runden | mittel |
| 5.4 und 5.12 Tanzreihenfolge im Finale | mittel |
| 5.2 gleiche Auslosung für alle Tänze (Kern kann es) | klein |
| 5.3 feste Heats nach Startnummer | klein |
| 7.8 Heats immer sortieren (Formation ausnehmen) | klein |
| 3.10 Offiziellenliste je Wettbewerb | klein |
| 7.17 Remember points (Web, Android, iOS) | mittel |
| 7.21 Paar am Gerät nachtragen | mittel bis groß |
| 5.5 fehlende Wettbewerbsarten und Rundentabellen | groß |

#### Pflicht, zuerst Entscheidung oder WDSF nötig
| Punkt | Wer | Umfang |
|---|---|---|
| 7.18 harte Sperre bei falscher Kreuzzahl, nur für WDSF-Turniere | Auftraggeber | klein |
| 5.6 und 2.3 Redance | WDSF, dann Auftraggeber | groß |
| 4.1 und 4.3 Upload erproben und freigeben, Bedienung für Offizielle/Status | WDSF (Testzugang) | groß |
| 7.20 mehrere Letzte am Gerät | WDSF (Rechenweise) | mittel |
| 7.7 (mit 7.6) Helpmarks | WDSF | mittel |
| 2.1 Testfälle der WDSF | WDSF | klein bis mittel |

#### Action und ohne Priorität
- 1.5 und 7.13 englische Beschreibungen: je klein
- 5.14 Buchstabe je Wettbewerb statt je Veranstaltung: mittel

#### Empfohlen (Should)
- 2.6 Summeneingabe bei WDSF ausblenden: klein
- 3.8 Zettel nach Heats sortieren: klein bis mittel
- 7.23 Prüfsummen verschlüsselt und geräteunabhängig: mittel

#### Optional
- 6.1–6.6 JS 2.1: groß; erst fragen, ob AJS 3.0 es ersetzt
- 7.6 Helpmarks: mittel; 7.5 qualifizierte Signatur: groß

**Empfohlene Reihenfolge:** zuerst die kleinen Pflichtpunkte 5.2, 5.3, 7.8 und 3.10, dann 1.1–1.3 und 3.14. Die Fragen an die WDSF parallel stellen.

### Erfüllt, aber ohne (vollständigen) Test

**Kein Test gefunden**
- 3.7 Reihenfolge der Nummern auf dem Zettel
- 7.9 Wechsel zwischen den Heats
- 7.15 Rückkehr zu früheren Heats

**Nur teilweise geprüft**
- 1.4: dass Dateien nicht gesperrt sind
- 3.4 und 3.6: AJS-Ausdrucke nur im Selbsttest
- 3.13: Fall „unentschuldigt"
- 5.9: Ändern der Kreuzzahl in der Oberfläche
- 5.11: Status nur indirekt über Druck und Upload
- 7.14 und 7.16: nur die Daten, nicht die Anzeige

Der Android-`ProbelaufTest` blättert zwischen Heats vorwärts. Er braucht einen Testserver und prüft weder die Rückkehr noch diese Anzeigen ausdrücklich.

### Fragen an die WDSF
1. Gibt es die Testfälle (2.1) und einen Testzugang zur API (4.1)?
2. Ist Redance noch Pflicht, obwohl es sie nach unserem Stand seit 2026 nicht mehr gibt?
3. Welcher Platz gilt bei DQ im Finale (Handbuch 1.2/1.11 gegen 1.4)?
4. Wie zählen mehrere Letzte in einem Finaltanz: 6/6 oder 5,5/5,5?
5. Entfällt 7.7, wenn es keine Helpmarks gibt?
6. Ersetzt AJS 3.0 den Abschnitt 6 (JS 2.1)?
7. Genügt die Browserseite als Gerät?

## Offene Fragen

- Welche Turnierarten will das Programm bei der WDSF abdecken (Standard/Latein mit Skating, AJS 3.0, Solo, Formation, Show)? Q-REQ nennt nur Teile.
- Wie kommen wir an die WDSF-Testfälle (2.1) und an die Excel-Anforderungsliste? Kontakt zum technischen Kontakt der WDSF nötig; Sprache Englisch.
- Die Requirements-Seite ist von 2021-11 und erwähnt AJS 3.0 nicht (nur „New Judging System 2.1“); gibt es einen aktuelleren Stand?
- Eigener API-Zugang: v1 (Basic, Service-Consumer) oder v2 (Token)? Sandbox beim WDSF-Webmaster anfragen (16-Stunden-Fenster).
- Welche der gelisteten Anforderungen gelten offiziell bei „WDSF International Open“ gegenüber anderen Rängen (5.4 vs. 5.12 widersprüchlich beschrieben)?
- Muss die PDA-Lösung (5.13) nativ sein oder genügt eine Webseite im Browser der Tablets?
- Gilt die Prüfsumme auch für Redance- und Skating-Finalrunden mit unseren Rundenbezeichnungen (1, R, 2–9, F)?
- Passwort des Vorsitzenden (1.3): Verfahren fürs Speichern (gesalzener Hash) festlegen; Verhalten bei Verlust.
- Rechte/Lizenz: Zertifizierung kann an einen Hersteller-Kontakt gebunden sein.
- Reihenfolge: zuerst Pflichtanforderungen mit hoher Wirkung (API, Redance, Prüfsumme, Sicherheit) oder zuerst DTV-Betrieb?

Details zur API-Nutzung (Endpunkte, Felder, Ablauf, Modell-Zuordnung): siehe `docs/schnittstelle-wdsf.md`.

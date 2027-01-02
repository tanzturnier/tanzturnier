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

- Umgesetzt: 7.1, 7.2, 7.3, 7.4, 7.8, 7.9, 7.10, 7.11, 7.12, 7.13 (Beschreibung in `digitale-wertung.md`), 7.14, 7.15, 7.16, 7.19, 7.22 und 7.23.
- 7.15 gilt nicht für AJS: Dort zeigt das Gerät nach dem Handbuch nur die laufende Gruppe.
- 7.18: Bei WDSF-Turnieren sperrt eine falsche Kreuzzahl, bei DTV-Turnieren warnt sie nur (Entscheidung 2026-12-26).
- Seit 2026-12-26 dazu: 3.14 Prüfsummenbeleg, 7.7 und 7.17 Merkpunkte, 7.21 fehlendes Paar melden.
- Offen: 7.5 qualifizierte digitale Signatur.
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

Punkt für Punkt im Code nachgesehen. Zeilennummern sind ungefähr. Spalte „Test“: was den Punkt prüft; `tests/tst_nachweis.cpp` schlägt an, wenn ein erfüllter Punkt keinen Test hat oder ein genannter Test fehlt.

### Tabelle

Abkürzungen:
- P = Pflicht, S = Should, O = optional, A = Action, – = keine Priorität genannt, „S*" = Should nur bei Umsetzung von JS 2.1
- `tst_druck` = `src/druck/tst_druck.cpp`, `tst_wdsf` = `src/wdsf/tst_wdsf.cpp`, `tst_digi`, `tst_digiablage`, `tst_digiajs` = `src/server/`, übrige `tst_*` = `tests/`, sofern kein Pfad dabeisteht
- `digi.js` = `src/server/web/digi/digi.js`

#### 1 Sicherheit
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 1 (1.1) | P | erfüllt | `src/kern/ablaufnachruecken.cpp:wertungGesperrt`, `src/app/chairfreigabe.*`; Sperre in `ablaufseite.cpp`, `runden.cpp`, `seiten.cpp`, `digiseite.cpp` | `tst_rundenablauf::wertungsSperreDerWdsf`, Selbsttest „WDSF: Abgegebene Wertungen ändert nur die Chairperson mit Kennwort“ | Auslegung, bei der WDSF zu bestätigen: gesperrt ab dem Rundenende, digitale Bögen sofort nach der Abgabe; Tippfehler vom Papier bis dahin frei. Nur WDSF-Turniere |
| 2 (1.2) | P | erfüllt | `chairfreigabe.cpp:chairFreigabe`; gilt je Turnier zehn Minuten, Vermerk im Turnierbericht | `tst_speicher::kennwortDerChairperson`, Selbsttest „WDSF: Abgegebene Wertungen ändert nur die Chairperson mit Kennwort“ | – |
| 3 (1.3) | P | erfüllt | `src/daten/chairkennwort.*` (PBKDF2-HMAC-SHA256, eigenes Salz); Menü „Turnier“, „Kennwort der Chairperson …“; Hinweis vor dem Start | `tst_speicher::kennwortDerChairperson`, `tst_auswertung::wdsfKennwortHinweisVorDemStart` | Die PINs der Wertungsrichter stehen weiter im Klartext in `<name>.digi` (dokumentiert, nicht Teil dieses Punkts) |
| 4 (1.4) | P | erfüllt | `src/daten/sicherung.*:legeSicherungAn, Sicherungsdienst`; `src/daten/speicher.cpp` (QSaveFile) | `tst_sicherung::anlegenUndPruefen`, `tst_sicherung::dienstZeitUndEreignis`, `tst_sicherung::zweitesZiel`, `tst_sicherung::wiederherstellen` | Keine Dateisperre im Code gefunden; dass Dateien frei bleiben, prüft kein Test. |
| 5 (1.5) | A | beschrieben | `docs/wdsf-system-description.md` (englisch) | entfällt | – |

#### 2 Berechnung
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 6 (2.1) | P | teilweise | `src/kern/skating.cpp:werteEndrunde` | `tst_skatingbuch::einzeltaenze`, `tst_skatingbuch::summen`, `tst_skatingbuch::boegen`, `tst_skatingbuch::gegenrechnungFellmann`, `tst_skating::endrunde` | Beispiele und Aufgaben des Lehrbuchs „The Skating System“ (WDSF) sind Testfälle; dazu Gegenrechnung mit einem fremden Programm (`docs/pruefung-regelkern.md`). Eine Lösung im Buch halten wir für einen Druckfehler, die Antwort der WDSF steht aus. Amtliche Testfälle für die Zertifizierung liegen nicht vor |
| 7 (2.2) | P | erfüllt | `skating.cpp:werteTanz, werteSumme, werteEndrunde, pruefeEndrunde` | `tst_skating::einzeltanz`, `tst_skating::platztabelle`, `tst_skating::endrunde`, `tst_skating::regel11BleibtGeteilt`, `tst_skating::pruefeEndrunde`, `tst_skatingbuch::vollstaendig`, `tst_skatingbuch::boegen`, `tst_digi::kreuzzahlMussBeiWdsfStimmen` | – |
| 8 (2.3) | P | teilweise | `src/kern/rundenablauf.cpp:wdsfGesetztePaare, wdsfRundenfolge`; `src/kern/gesamtergebnis.cpp` | `tst_rundenablauf::wdsfOpenTabelle`, `tst_rundenablauf::wdsfTabelle`, `tst_auswertung::wdsfDisqualifikationInDerEndrunde`, `tst_auswertung::hoffnungsrundeUndGesetztePaare` | Redance lässt sich nicht anlegen (5.6); Sternpaare und DQ sind da. |
| 9 (2.4) | P | erfüllt | `gesamtergebnis.cpp:gesamtergebnisImTurnier` | `tst_auswertung::wdsfRueckzugVerhindertNachruecken`, `tst_auswertung::wdsfRueckzugHinterNullKreuzen`, `tst_auswertung::wdsfSchnittMitAbwesenden`, `tst_wdsf::ergebnisseAbgeschlossen` | Offen bei der WDSF: mehrere Paare Letzte in einem Finaltanz |
| 10 (2.5) | – | erfüllt | `src/kern/eingabemaske.cpp`, `src/app/tanzmaske.cpp` | `tst_eingabemaske::tanzzettelErgebenDenZettel` | – |
| 11 (2.6) | S | erfüllt | `ablaufseite.cpp` (Auswahl der Eingabe) | Selbsttest „WDSF: Kreuzsummen sind nicht wählbar“ | – |

#### 3 Ausdrucke
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 12 (3.1) | P | erfüllt | `src/druck/listen.cpp:startliste, korrigierteStartliste, qualifiziertePaare` | `tst_druck::pdfStartlisteMitUmbruch`, `tst_druck::korrigierteStartliste`, `tst_druck::qualifizierteUndAusgeschiedene` | – |
| 13 (3.2) | P | erfüllt | `listen.cpp:auslosungGruppen` | `tst_druck::auslosungslisten`, `tst_rundenablauf::jedesPaarGenauEinmalJeTanz` | – |
| 14 (3.3) | – | erfüllt | `listen.cpp:auslosungPaare` | `tst_druck::auslosungslisten` | – |
| 15 (3.4) | P | erfüllt | `listen.cpp:wertungenDerRunde, ajsEinzelwertungen` | `tst_druck::wertungenKreuzrunde`, Selbsttest „AJS-Druck: Wertungsrichterzettel, Ergebnisliste (Toleranz, Gruppen, Fassung, kein Abzug), Einzelwertungen“ | – |
| 16 (3.5) | P | erfüllt | `listen.cpp:ausgeschiedenePaareDok` | `tst_druck::qualifizierteUndAusgeschiedene`, `tst_druck::ausgeschiedeneOhneKreuze` | Erst druckbar, wenn die Folgerunde steht |
| 17 (3.6) | P | erfüllt | `listen.cpp:wrZettel, ajsZettel` | `tst_druck::wrZettelKreuzrunde`, `tst_druck::wrZettelEndrunde`, `tst_druck::wrZettelFortsetzung`, Selbsttest „AJS-Druck: Wertungsrichterzettel, Ergebnisliste (Toleranz, Gruppen, Fassung, kein Abzug), Einzelwertungen“ | – |
| 18 (3.7) | P | erfüllt | `listen.cpp:wrZettel` (`sortiert`) | `tst_druck::wrZettelReihenfolge` | – |
| 19 (3.8) | S | erfüllt | `listen.cpp:wrZettel` (`Druckauftrag::nachGruppen`); Druckdialog „Zettel erst nach Gruppe“ | `tst_druck::wrZettelReihenfolge` | – |
| 20 (3.9) | P | erfüllt | `src/druck/uebersetzung.cpp`; `src/app/druckoptionen.cpp:druckSprache` | `tst_druck::englischeAusdrucke` | Sprache ist eine Rechnereinstellung (Vorgabe Deutsch), beim WDSF-Turnier nicht vorgewählt. Eingaben in nichtlateinischer Schrift werden nicht geprüft. |
| 21 (3.10) | P | erfüllt | `src/druck/wertungslisten.cpp:offizielleDesTurniers` („Officials of the Competition“) | `tst_druck::offizielleDesTurniers` | – |
| 22 (3.11) | P | erfüllt | `src/druck/unterlagen.cpp:wertungstabelleGesamt, qualifikationsuebersicht` | `tst_druck::wertungsmatrixen` | – |
| 23 (3.12) | P | erfüllt | `listen.cpp:wertungstabelle, ergebnisliste` | `tst_druck::skatingTabelle`, `tst_druck::wertungstabelleInhalt`, `tst_druck::ergebnislisteStimmtMitSkating` | – |
| 24 (3.13) | P | erfüllt | `listen.cpp:korrigierteStartliste`, Abschnitt „Nicht startend" | `tst_druck::korrigierteStartliste` | Keine eigene Liste; wer erst zu einer Runde nicht antritt, steht nicht darin; Englisch „absent without excuse" statt „missing". |
| 25 (3.14) | P | erfüllt | `wertungslisten.cpp:wdsfPruefsummen` („Scoring Checksum Agreement“, je Wertungsrichter dreifach); `src/daten/wdsfpruefsumme.*` rechnet auch Papier-Runden | `tst_druck::wdsfPruefsummen` | Den Aufbau des Belegs gibt die WDSF nicht vor: bestätigen lassen |

#### 4 Export
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 26 (4.1) | P | teilweise | `src/wdsf/wdsfupload.cpp:planeWdsfUpload`; `src/app/wdsfhochladen.*`; Menü Turnier | `tst_wdsf::hochladenHinUndZurueck`, `tst_wdsf::hochladenAbsoluteWertung`, `tst_wdsf::offizielleHochladen`, `tst_wdsf::hochladenFormation`, `tst_wdsf::hochladenZwischendurch`, `tst_wdsf::schreibenIstAbgeschaltet` | Seit 2026-12-28 freigeschaltet, nie gegen die echte Schnittstelle erprobt. Fehlende Offizielle meldet das Menü seit 2026-12-29. Teilnehmer und Wettbewerbsstatus melden: im Client vorhanden, ohne Bedienung. |
| 27 (4.2) | S | erfüllt | `src/html/htmlexport.cpp:exportiereHtml` | `tst_html::dateienUndLinks`, `tst_html::platzierungenWieKern`, `tst_html::skatingRechenweg`, `tst_html::optionen` | – |
| 28 (4.3) | P | erfüllt | `wdsfupload.cpp` ~318–332 (Excused/Noshow/Withdrawn) | `tst_wdsf::hochladenStatusUndHindernisse` | Mit dem Upload seit 2026-12-28 freigeschaltet, nie gegen die echte Schnittstelle erprobt |

#### 5 Allgemein
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 29 (5.1) | P | erfüllt | `src/kern/auslosung.cpp:loseGruppen`; `ablaufseite.cpp:lose` | `tst_rundenablauf::jeTanzNeuGemischt`, `tst_rundenablauf::jedesPaarGenauEinmalJeTanz`, `tst_rundenablauf::auslosungsartenDerWdsf` | – |
| 30 (5.2) | P | erfüllt | `auslosung.cpp:loseRunde` (`Losart::AlleTaenzeGleich`); Auswahl neben dem Losknopf | `tst_rundenablauf::auslosungsartenDerWdsf` | – |
| 31 (5.3) | P | erfüllt | `auslosung.cpp:festeGruppen` (`Losart::FesteGruppen`) | `tst_rundenablauf::auslosungsartenDerWdsf` | – |
| 32 (5.4) | P | erfüllt | `src/kern/ablaufnachruecken.cpp:setzeTanzfolge`; „Tanzfolge ändern …“ bei der Runde, bis etwas erfasst ist | `tst_rundenablauf::tanzfolgeDerRunde` | – |
| 33 (5.5) | P | teilweise | `regelwerk/wdsf-2025/2026/2027.json`; `rundenablauf.cpp:wdsfRundenfolge`; `solofinale.cpp` | `tst_rundenablauf::wdsfTabelle`, `tst_rundenablauf::wdsfOpenTabelle`, `tst_rundenablauf::wdsfGleichstand`, `tst_ajs::neueTurnierformenUndWertungsrichter`, `tst_wdsfarten::soloDuoTrioNurSkating`, `tst_wdsfarten::synchroPlan`, `tst_wdsfarten::choreographicAbsolut`, `tst_wdsfarten::solofinale`, `tst_wdsfarten::solofinaleAbsolut`, `tst_wdsfarten::startfolgeDerSolotaenze`, `tst_wdsfarten::grosseFelder` | Solo, Synchro und Choreographic seit 2026-12-26 in der Fassung 2027 (Annahmen: `wettbewerbsarten/wdsf-solo-synchro.md`). Über 192 (Open) bzw. 280 Paare bis 384 nur ein gekennzeichneter Vorschlag. Duell-Finale seit 2026-12-29 (`tst_wdsfarten::duellfinale`, Annahmen in `wdsf-ajs24.md`, Abschnitt 7). Ohne Regelschrift: onScaleSkating. Quellen der Regelwerke 2025/2026 unbelegt. |
| 34 (5.6) | P | abweichend | Regelwerk-Schalter `redance: false`; `istHoffnungsrunde` | `tst_auswertung::hoffnungsrundeUndGesetztePaare`, `tst_wdsf::ergebnisseRedance`, `tst_wdsf::hochladenGesetzteUndRedance` | Bewusst nicht gebaut: Das WDSF-Dokument „Competition Management 2025 V2a“ kennt keine Redance mehr, die Zertifizierung verlangt sie. Frage an die WDSF. Vorhandene Redance-Runden werden importiert, gerechnet und gesendet |
| 35 (5.7) | P | erfüllt | `Ausfallart::Disqualifikation`, `dqPlatzEndrunde` | `tst_auswertung::wdsfDisqualifikationInDerEndrunde`, `tst_auswertung::wdsfAufrueckenSkatetOhneDisqualifiziertesPaar`, `tst_ajs::disqualifikationWdsfImGesamtergebnis` | Das Handbuch widerspricht sich (1.2/1.11 gegen 1.4): bestätigen lassen |
| 36 (5.8) | P | erfüllt | `rundenablauf.cpp:wdsfGesetzteInFolgerunde`; `src/wdsf/wdsfrangliste.cpp:wdsfSternpaare` | `tst_rundenablauf::wdsfOpenTabelle`, `tst_wdsf::sternpaareNachRangliste`, `tst_wdsf::ergebnisseGesetztePaare` | Freilose für Runde 3 nicht im Ranglisten-Dialog |
| 37 (5.9) | P | erfüllt | `ablaufseite.cpp:m_vorgabe` → `Runde::zuQualifizieren`; `wrZettel` | `tst_druck::wrZettelKreuzrunde`, `tst_digi::auftragKreuzrunde` | Kreuzzahl und Zahl der Weiterkommenden sind ein Feld; die API trennt sie. |
| 38 (5.10) | P | erfüllt | `src/app/sprache.*`, `src/app/uebersetzungen/tanzturnier_en.ts` | `tst_sprache::alleVorlagen`, `tst_sprache::texteUndFormate`, `tst_sprache::kernsaetze` | Prüfmeldungen zu Regeldateien bleiben deutsch (dokumentiert) |
| 39 (5.11) | P | erfüllt | `Anwesenheit::FehltEntschuldigt/FehltUnentschuldigt`; `ablaufseite.cpp:setzeAnwesenheit`; `src/app/checkin.cpp` | `tst_druck::korrigierteStartliste`, `tst_wdsf::hochladenStatusUndHindernisse` | – |
| 40 (5.12) | P | erfüllt | wie 5.4 | `tst_rundenablauf::tanzfolgeDerRunde` | – |
| 41 (5.13) | – | erfüllt | `src/server/digidienst.*`, `digi.js`, `mobil/android`, `mobil/ios` | `tst_digi::kreuzrundeBisInsModell`, `tst_digi::endrunde`, `ctest digi_live` | Echte Geräte laut Doku nicht erprobt |
| 42 (5.14) | – | teilweise | `src/wdsf/wdsfimport.cpp` ~281–313 | `tst_wdsf::zuordnungBeiDerUebernahme` | Ein Buchstabe je Person für die ganze Veranstaltung, so gewollt und in der Praxis üblich; Abweichung nur als Hinweis. Der Buchstabe wird nicht gesendet, Wertungen gehen über die WDSF-Kennung. |

#### 6 Judging System 2.1
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 43 (6.1) | O | abweichend | `src/kern/ajs.*` (AJS 3.0), `src/kern/ajs24.*` (AJS 24) | `tst_ajs::testvektoren`, `tst_ajsskating`, `tst_ajs24` | JS 2.1 selbst |
| 44 (6.2) | S* | fehlt | `src/tvexport` schreibt das bestehende Dateiformat der Sendergrafik, `src/feed` ein eigenes JSON-Format (`live-ergebnisdaten.md`) | keiner | Format des WDSF-Medienteams |
| 45 (6.3) | S* | abweichend | `ajs.cpp:werteAjs` rechnet selbst; Vergleich mit WDSF-Plätzen beim Import | `tst_ajs::testvektoren`, `tst_wdsf::ergebnisseAbsoluteWertung` | Rücklesen aus der offiziellen WDSF-Software |
| 46 (6.4) | S* | teilweise | AJS 3.0: ein Wert für zwei Komponenten (Gruppentanz), zwei Werte im Solo; AJS 24: im Gruppentanz ein Wert für alles wählbar | `tst_ajs::zettelstandJeWertungsrichterUndTanz`, `tst_ajs24` | Regelwerk „eine Komponente je WR" |
| 47 (6.5) | S* | teilweise | AJS 24: im Solotanz vier Werte je WR (`AjsRunde::kriterien`, `ajsSpalten`) | `tst_ajs24`, `tst_digiajs::skatingFinaleSolo` | Rechenregel von JS 2.1 |
| 48 (6.6) | S* | teilweise | `AjsRegeln::komponenten` (Liste aus der Regeldatei) | `tst_ajs::regeldatei` | Regelwerk mit weniger Komponenten |

#### 7 Gerät
| Nr. | Prio | Stand | Fundstelle | Test | Was fehlt |
|---|---|---|---|---|---|
| 49 (7.1) | P | erfüllt | `digi.js:speichereBogen`; `src/server/digiablage.cpp` | `tst_digiablage::neustartRundgang`, `tst_digiablage::getauschtesDigiMachtWeiter`, `ctest digi_live` | – |
| 50 (7.2) | P | erfüllt | `digi.js:TEXTE.en` | `tst_digi::sprachen`, `ctest digi_live`, `ctest app_texte` | – |
| 51 (7.3) | P | erfüllt | `digi.js:unterschriftsfeld, unterschriftGueltig` | `tst_digiablage::bestaetigungUnterschriftPruefsumme`, `ctest digi_live` | Nur das Gerät erzwingt sie; der Server nimmt Bögen ohne Unterschrift an. |
| 52 (7.4) | P | erfüllt | `digilisten.cpp:digiWertungsboegen` | `tst_digilisten::wertungsboegen` | – |
| 53 (7.5) | O | fehlt | – | keiner | Qualifizierte Signatur |
| 54 (7.6) | O | teilweise | Merkpunkte (7.17) | `ctest digi_live` | Merkpunkte erfüllen den Zweck: ein Paar vormerken, ohne zu werten. Eine eigene Funktion neben 7.17 gibt es nicht |
| 55 (7.7) | P | erfüllt | `digi.js:merkpunkte`: eigener Speicherplatz, wird nie gesendet. Von selbst wird kein Merkpunkt zum Kreuz: Fehlen Kreuze, fragt das Gerät und nennt die Paare; erst der Tipp des Wertungsrichters kreuzt sie an (`merkKreuze`) | `ctest digi_live`, `tst_digi::fehlendesPaarMelden`, `behave @wdsf-7.7` | Auslegung (Entscheidung des Nutzers, 2027-01-01): 7.7 verbietet nur das Umwandeln von selbst. Bei der WDSF nachzufragen |
| 56 (7.8) | P | erfüllt | `auslosung.cpp:sortiereGruppen` bei jeder Änderung der Auslosung; `digi.js:heats` | `tst_rundenablauf::auslosungsartenDerWdsf`, `tst_digi::auftragKreuzrunde`, `ctest digi_live` | Formation und andere Einzelvorträge: Startfolge statt Sortierung |
| 57 (7.9) | S | erfüllt | `digi.js:ansichtKreuze` | `ctest digi_live` | Bei WDSF (feste Kreuzzahl) je Heat eine Seite, sonst alle Heats untereinander; ohne feste Kreuzzahl (weniger tanzende Paare als verlangt) auch bei WDSF |
| 58 (7.10) | P | erfüllt | `digi.js:bestaetigeTanz` | `tst_digiablage::bestaetigungUnterschriftPruefsumme` | – |
| 59 (7.11) | P | erfüllt | Server 409 `tanz_bestaetigt` | `tst_digiablage::bestaetigungUnterschriftPruefsumme`, `tst_digiajs::heatsBestaetigungUnterschrift` | – |
| 60 (7.12) | P | erfüllt | `digi.js`, `digidienst.cpp` | `tst_digi::kreuzrundeBisInsModell`, `ctest digi_live` | – |
| 61 (7.13) | A | beschrieben | `docs/wdsf-system-description.md` (englisch), ausführlich `docs/digitale-wertung.md` | entfällt | – |
| 62 (7.14) | P | erfüllt | `digi.js` (Kopfzeile), PIN je WR | `tst_digi::anmeldungPin`, `tst_digi::auftragKreuzrunde` | – |
| 63 (7.15) | P | erfüllt | `digi.js:ansichtKreuze` (alle Heats auf einer Seite, bei fester Kreuzzahl je Heat eine Seite), `digi.js:fussNavigation` | `ctest digi_live` | Bei AJS absichtlich nur der laufende Heat |
| 64 (7.16) | P | erfüllt | `digi.js:tanzangaben` | `tst_digi::auftragKreuzrunde`, `ctest digi_live` | Bei AJS mit mehreren Heats steht dort „Heat x von y“ mit den tanzenden Paaren der Gruppe; die Zahl der Weiterkommenden fehlt. |
| 65 (7.17) | P | erfüllt | `digi.js:merkpunkte, merkfeld` (Tipp auf die drei Kreise unter der Nummer, 0 bis 3 Punkte je Tanz); ebenso Android und iOS | `ctest digi_live`, `tst_digi::fehlendesPaarMelden` | – |
| 66 (7.18) | P | erfüllt | `DigiDienst::kreuzzahlFest`: Server lehnt auch bestätigte Bögen ab (422); `digi.js:frageBestaetigen`, Apps | `tst_digi::kreuzzahlMussBeiWdsfStimmen`, `ctest digi_live` | Nur WDSF-Turniere; bei DTV-Turnieren weiter Warnung (Entscheidung 2026-12-26) |
| 67 (7.19) | P | erfüllt | `digi.js:platzStand, ansichtPlaetze`; Server 422 `plaetze` | `ctest digi_live`, `tst_digi::endrunde` | – |
| 68 (7.20) | P | erfüllt | Am Gerät: `digi.js:platzStand` und Apps lassen den letzten Platz mehrfach zu, mit Rückfrage; `digiregeln.cpp:mehrereLetzte`. Am Rechner: Ausfall markieren, `skating`/`sonderfaelle` | `tst_digi::mehrereLetzte`, `ctest digi_live`, `tst_digi::endrundeMitAusfall`, `tst_sonderfaelle::ausfallEndrundeZweiPaare` | Gerechnet wird erst, wenn die Turnierleitung den Ausfall einträgt (Handbook 1.11). Wie mehrere Letzte zählen, ist bei der WDSF angefragt |
| 69 (7.21) | P | erfüllt | `digi.js:paarFehltKnopf`, `DigiDienst::meldePaar`; `Hauptfenster::nimmFehlendesPaarAuf` | `tst_digi::fehlendesPaarMelden`, `ctest digi_live` | Der Turnierrechner bestätigt die Aufnahme, damit ein Tippfehler nicht bei allen erscheint. Nur Kreuzrunden |
| 70 (7.22) | P | erfüllt | `digi.js:wdsfPruefsumme`; `digibogen.cpp:wdsfPruefsummeDerRunde`; Kotlin/Swift `Regeln` | `ctest digi_live`, `tst_digiablage::bestaetigungUnterschriftPruefsumme`, `tst_druck::wdsfPruefsummen` | Gerät zeigt „74", Druck „0074" |
| 71 (7.23) | S | erfüllt | `src/server/summenschutz.cpp`, `digiablage.cpp:zustandAlsJson`; `digi.js:alleSummen`, `DigiDienst::auftrag` (`pruefsummen`); Apps | `tst_digiablage::bestaetigungUnterschriftPruefsumme`, `tst_druck::wdsfPruefsummen` | Alle eigenen Runden jederzeit auf jedem Gerät nach Anmeldung mit PIN, dazu druckbar (3.14). Auf dem Turnierrechner je Wertungsrichter mit AES-256-GCM verschlüsselt, Schlüssel aus seiner PIN. Der Turnierrechner vergibt die PINs und kennt die Wertungen: kein Schutz gegen den, der ihn bedient |

### Offene Punkte (2026-12-26)

- **WDSF entscheidet:** 2.3 und 5.6 Redance, 2.1 amtliche Testfälle, 7.20 Zählweise mehrerer Letzter, 4.1 und 4.3 Upload (gebaut, ohne Testzugang nicht erprobt).
- **5.5:** Solo, Synchro, Choreographic und das Finale mit Solotänzen sind gebaut, mit Annahmen (`wettbewerbsarten/wdsf-solo-synchro.md`). Ohne Quelle sind die Rundentabellen über 192 (Open) bzw. 280 Paare (Vorschlag bis 384). Das Duell-Finale ist seit 2026-12-29 gebaut (`wdsf-ajs24.md`, Abschnitt 7).
- **5.14:** Bleibt so (Entscheidung des Auftraggebers, 2026-12-26): Der Buchstabe gilt für die ganze Veranstaltung, wie in der Praxis üblich. Kein eigener Buchstabe je Wettbewerb. Nennt die WDSF für dieselbe Person verschiedene, steht ein Hinweis im Importbericht.
- **Optional oder nur mit JS 2.1:** 6.1 bis 6.6, 7.5; erst fragen, ob AJS 24 das JS 2.1 ersetzt.

### Fragen an die WDSF
1. Gibt es die Testfälle (2.1) und einen Testzugang zur API (4.1)?
2. Ist Redance noch Pflicht, obwohl es sie nach unserem Stand seit 2026 nicht mehr gibt?
3. Welcher Platz gilt bei DQ im Finale (Handbuch 1.2/1.11 gegen 1.4)?
4. Wie zählen mehrere Letzte in einem Finaltanz: 6/6 oder 5,5/5,5?
5. Genügen Merkpunkte (7.17) auch als Helpmarks (7.6, 7.7)? Dürfen sie bei zu wenigen Kreuzen nach Nachfrage und Bestätigung durch den Wertungsrichter zu Kreuzen werden (7.7)? So ist es gebaut.
6. Ersetzt AJS 3.0 den Abschnitt 6 (JS 2.1)?
7. Genügt die Browserseite als Gerät?
8. Ab wann muss eine Wertung für den Auswerter gesperrt sein (1.1): ab der Eingabe, ab dem Rundenende oder ab der Abgabe?
9. Gibt es ein Muster für die Vereinbarung der Prüfsummen (3.14)?
10. Darf der Turnierrechner die Aufnahme eines am Gerät gemeldeten Paares bestätigen (7.21)?
11. Woher stammen die Rundentabellen über 192 bzw. 280 Paare (5.5), und welche Wettbewerbsarten sind für die Zertifizierung Pflicht?
12. Genügt für 7.23 die PIN des Wertungsrichters als Kennwort, obwohl der Turnierrechner sie vergibt?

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

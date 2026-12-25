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

## Abgleich: was unser Programm vermutlich schon abdeckt / was fehlt

Grundlage: README, `docs/offene-punkte.md` und die Vorgabe zum Stand.

Abgedeckt oder nahe dran:
- 2.2 Skating-Regeln 5–11 vorhanden; Regeln 1–4 (Wertungsabgabe/Grundsätze) einzeln prüfen.
- 2.4 Platzberechnung nach DTV/Skating; WDSF-Abweichungen offen.
- 3.1, 3.2, 3.4, 3.12 teilweise über Start-/Ergebnisliste und Wertungstabelle; Rundenauslosung und Wertungsbögen fehlen oder unklar.
- Vor-/Zwischenrunden mit Kreuzen (3.4, 5.9 teilweise); freie Kreuzzahl je Runde prüfen.
- Eine Datei je Veranstaltung, offline: günstig für Sicherung (1.4), aber keine Sperrfreiheit geprüft.

Fehlt (vermutlich):
- 4.1/4.3 WDSF-API-Anbindung (Pflicht); bisher nie gegen echte Server getestet, kein Zugang.
- 2.3/5.6/5.7/5.8 Redance, Disqualifikation, gesetzte Paare (Redance, Stichrunden in `offene-punkte.md` ausdrücklich offen).
- 6.x WDSF-Wertungssystem (AJS / JS 2.x/3.0): fehlt vollständig; JS 2.1 optional, aber AJS 3.0 ist laut API-Wiki das aktuelle System.
- 1.1–1.3 Rollen/Passwort des Vorsitzenden, Sperre gegen Änderung durch Auswerter.
- 2.5/2.6 Einzelwertung je Richter und Tanz mit Sperre anderer Modi bei WDSF-Turnieren.
- 3.3, 3.5–3.14 viele Ausdrucke: Auslosung nach Paaren, ausgeschiedene Paare, leere Wertungsbögen, Offizielle, fehlende/entschuldigte Paare, Prüfsummenbericht in 3 Exemplaren; englische Ausdrucke.
- 5.1–5.3 Auslosungsvarianten (je Tanz zufällig / gleich / feste Heats); „Auslosung“ steht in den nächsten Schritten.
- 5.4/5.12 Tanzreihenfolge im Finale ändern (Solo).
- 5.10 englische Oberfläche; 5.11 Status missing/excused; 5.14 Richterkennzeichen-Abgleich.
- 3.14 Vereinbarungsdruck der Prüfsummen; 7.x siehe Umsetzungsstand unter Abschnitt 7.
- 4.2 HTML-Export.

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

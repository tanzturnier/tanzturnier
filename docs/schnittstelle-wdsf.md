# WDSF-Ergebnis-API: Zusammenfassung der öffentlichen Doku

Abrufdatum: 2026-12-19. Nur die öffentliche Doku gelesen, in eigenen Worten und knapp. Keine Anfrage an WDSF-Server, kein Konto, keine Zugangsdaten. Beispiel-Personen und -IDs der Wiki nicht übernommen.

**Zuerst lesen:** Was gebaut ist, steht in Abschnitt 7. Die Abschnitte 4 bis 6 sind die Vorüberlegung vom 2026-12-19, vor dem Bau; was dort „fehlt“, ist zum großen Teil gebaut (MIN der Offiziellen, Redance, absolute Wertung).

## Quelle und Stand

- Quelle: Wiki des Repos `jaykay-design/WDSF-API` (https://github.com/jaykay-design/WDSF-API/wiki), als Git-Klon der Wiki gelesen.
- Gelesen: 17 Seiten: Home, Accessing the service, Authentication, Media Types, Scoring methods, Link relations, Resource hierarchy, Competition lifetime, Examples, Competition example, Registration example, API changes, API Client, Rate limiting, Localisation (v2 API only), Implementing scrutiny applications, Access for member federations.
- Nicht gelesen: die verlinkten XML-Schemas/-Beispiele (`services.worlddancesport.org/files/...`), `Result_model.pdf`, das PHP-Beispiel und der Quelltext des .NET-Clients (nur öffentliche Dateien, aber nicht abgerufen).
- Stand: Letzte Änderung der Wiki 2026-12-13 (Eintrag „marksRequested“), erster Commit 2020-04-16, 114 Commits. Media Types zuletzt 2026-12-13, Scoring methods 2026-11-23, Accessing the service 2026-11-09, Rate limiting 2026-10-29, Authentication 2025-12-15, Competition lifetime unverändert seit 2020-04-16 (Git-Historie der Wiki).
- Kürzel der Fundstellen: [Home] [Access] [Auth] [Media] [Score] [Links] [Hier] [Life] [Ex-C] [Ex-R] [Changes] [Rate] [L10n] [Impl] [NMB] (jeweils Wiki-Seite des Titels).

## 1 Überblick

### Basis-URLs [Access]

- v1 (Produktion, „aktuell“): `https://services.worlddancesport.org/api/1`.
- v2 (Produktion, „vorläufig“): `https://api.wdsf.org/api/2`. Die Wiki nennt v2 weiter provisorisch, beschreibt aber ausführlich v2-Neuerungen ([Changes] seit 2026-07).
- Sandbox v1: `https://sandbox.worlddancesport.org/api/1`, Kopie der Webseite unter `staging.worlddancesport.org`. Freischaltung für 16 Stunden über die Entwicklerkonsole, Anfrage beim WDSF-Webmaster nötig. Ob es eine v2-Sandbox gibt: unklar.
- Einstiege v1: `person`, `couple`, `team`, `competition`, `ranking`, `country`, `age`. Weitere Pfade nur in [Media]/[Rate]/[Changes] erwähnt (v2): `participant`, `official`, `group`, `schedule`, `person/export`, `couple/export`, `age/CheckForCompetition`, `participant/{id}/music`.
- Browser-Zugriff ist nur lesend (max. 100 Listeneinträge), Schreiben nur über API-Konsumenten [Access].

### Authentifizierung [Auth]

- Nur TLS (1.1 oder neuer), Zertifikat prüfen.
- v1: HTTP Basic. Lesezugang über Registrierung als „Service Consumer“ im WDSF-SSO; Schreibrechte: Vergabe unklar (nicht beschrieben).
- v2: Header `X-WDSF-API-KEY` mit einem Token aus dem eigenen WDSF-Profil.
- Stellvertretung: Header `X-OnBehalfOf` mit der MIN der Person, nur auf Anfrage beim Webmaster. Zweck: Software-Hersteller oder Ergebnisdienste laden im Namen eines Auswerters („scrutiny“) hoch, ohne selbst als Auswerter im Turnier zu stehen.
- Auswerter-Rechte hängen an einer Auswerter-Lizenz mit Grad; fehlende Lizenz oder zu niedriger Grad liefert Fehler 9500–9503 [L10n]. Wie die Lizenz zum Token kommt: unklar.
- Mitgliedsverbände (NMB) bekommen nur: Personen listen/ändern, Paare listen/anlegen/ändern, Länder, Altersgruppen [NMB]. Teams legen nur Verbände an [Ex-R].

### Formate [Access, Media]

- XML oder JSON, UTF-8. Datum/Zeit „GMT“, `YYYY-MM-DDThh:mm:ss`; Dezimalpunkt.
- Request: `Content-Type: application/vnd.worlddancesport.<typ>+xml` oder `+json`; `Accept: application/xml` oder `application/json` ist Pflicht; optional gzip/deflate (`Content-Encoding`, `Accept-Encoding`); `Content-Length` bei POST/PUT.
- XML-Namespace `http://services.worlddancesport.org/api`; zu jedem Medientyp gibt es ein XSD, gemeinsame Typen (Tanznamen, Divisionen, Länder) in `wds-commonTypes.xsd`.
- Jede Ressource trägt `link`-Elemente (rel, href, type). Beim Senden nicht nötig. Linkarten: self, competition, competition/participants, competition/officials, participant, participant/competition|couple|team, couple, couple/man|woman, team, person, official, official/person|competition, person/couples|participations|partner [Links]. Weitere kommen „ohne Ankündigung“ dazu [Hier] – also nur über Links navigieren, nicht URLs bauen.
- Jede Eigenschaft ist lesbar, nur eine Teilmenge schreibbar; Spalten „Writable“/„Creatable“ je Medientyp [Media].

### Statusantworten und Fehler [Access, Media, L10n]

- Erfolg: 200 OK, 201 Created (neue Ressource, `id` und Link in der Antwort), 202 Accepted (v1-Doku: Ressource aktualisiert; die v2-Tabelle nennt für Update 200 – unklar, welche Version was liefert).
- Fehler: 401 (Authentifizierung fehlt, ohne Body), 403, 404, 409 (Konflikt, nahezu alle fachlichen Fehler), 415 (Content-Type/Accept fehlt), 400 (v2: Listen ohne Pflichtfilter, Paginierung), 429, 500.
- Medientyp `status` (v1 und v2): `code`, `message`, `id`; nur v2 zusätzlich `messageId` (Zahl) und `error` (Freitext, nicht parsen).
- v2-Regeln für Clients [L10n]: nach `messageId` verzweigen, nie nach Text; unbekannte IDs hinnehmen (neue werden am Ende der Bereiche ergänzt); IDs werden nie umnummeriert. Die API antwortet nur englisch. 111 IDs gelistet; Bereiche: 1–8 allgemein, 100–101 Berechtigung, 1000–1027 Teilnehmer, 2000–2003 Zeitplan, 3000–3020 Wettbewerb, 4000er Paare, 5000er Teams, 6000er Offizielle, 7000–7003 Ergebnis-Upload, 8000–8009 Wertungen, 9000er Person/Auswerter/Altersprüfung/Rangliste, 10000–10001 interne Fehler, 10100 Ratenbegrenzung.
- Für uns wichtige IDs: Teilnehmer 1013 bereits gemeldet, 1014 Startnummer vergeben, 1020 Status ungültig, 1021 Rang unbekannt; Wettbewerb 3004–3005 Status ungültig/nicht erlaubt, 3006 keine Teilnehmer, 3007 kein Vorsitzender, 3008 keine Wertungsrichter, 3009 kein DJ, 3010 Richterbuchstaben fehlen, 3011–3013 Ränge fehlen, 3014 Panel ungültig, 3017–3020 Abschluss/Änderung läuft gerade; Ergebnisse 7000–7003 (leer, doppelte IDs, gemischte Arten, Teilfehler); Wertungen 8000–8009 (unbekannte Runde/Tanz/Offizielle, Richter doppelt, falsche Anzahl, Wert außerhalb 0–100).

### Ratenbegrenzung (nur v2) [Rate]

- Je Token: Exporte 1/min je Export-Endpunkt; gefilterte Listen 3/s; ungefilterte Listen 1/s; Detail-Lesen 20/s; Schreiben unbegrenzt.
- Überschreiten: 429 mit `Retry-After`, `messageId` 10100. Bis zu zwei Listenanfragen über dem Limit werden gequeued.
- Empfehlung: Filter nutzen, `country`/`age` eine Stunde cachen, Exporte höchstens einmal je Lauf.

### Versionierung [Access, Changes]

- v1 und v2 laufen parallel; einige Änderungen gelten für beide, andere nur v2 (z. B. Coaches, Athleten-Liste, Musik-Download, Zeitplan, Ratenbegrenzung).
- „API changes“ führt jede Änderung der v2 mit Datum, neueste zuerst; vor Updates prüfen [Home].
- Für Ergebnis-Upload relevante Änderungen: 2026-12-13 `marksRequested`; 2026-11-10 Breaking-Vorauswahl in bis zu drei Runden; 2026-10-04 leerer `rank` lässt Rang unverändert (0 setzt zurück), Abschluss wird bei laufenden Änderungen abgelehnt; 2026-10-13 couple muss am Turniertag aktiv sein; 2026-09-26 Grand Slams nur noch über das CRS; 2026-09-29 Meldungen werden nach CRS-Zulassungsregeln geprüft; 2026-08-27 `coupleId` muss `rls-<n>` oder `wdsf-<n>` sein; 2026-07-03 spezifische Meldungs-IDs.

## 2 Ressourcen

Schreibbar/anlegbar je Feld wie in [Media]. „Pflicht“ ist in der Wiki nicht ausdrücklich angegeben; hier nur „anlegbar“/„schreibbar“. Enums, wo genannt.

### Wettbewerb (`competition`, Liste `competitions`) [Media]

- Liste: `id` (int), `name`, `lastmodifiedDate`. Filter u. a. `from`/`to` (Datum) [Access, Ex-C].
- Detail: `id`, `discipline`, `age`, `coefficient` (decimal), `date`, `division`, `country`, `location`, `type`, `lastmodifiedDate`, `status`. Nur `status` ist schreibbar; Wettbewerbe werden nicht über die API angelegt (3016 „reserviert“) [L10n].
- `status`-Enum: PreRegistration, Registering, RegistrationClosed, InProgress, Processing, Closed, Canceled [Media] (die Lifetime-Seite schreibt „Cancelled“ und „PreRegsitration“ – Schreibweise bei Senden: unklar, XSD prüfen).
- Ab „RegistrationClosed“ wird der Koeffizient berechnet, bei „Closed“ die WRL-Punkte [Media].
- Wettbewerb-ID: per Liste mit Datumsfilter oder aus der Kalender-URL [Ex-C].

### Teilnehmer (`participant`, Medientypen `.couple`, `.team`, `.single`; Liste `participants`) [Media]

- Liste: `id`, `name`, `country`, `number` (Startnummer); v2 zusätzlich `coach` (No/Yes/Blocked). Filter `competitionId` ist Pflicht (1000).
- Detail, schreibbar/anlegbar: `number` (Startnummer), `status`, `rank`, `rounds`.
- Nur beim Anlegen: `competitionId`, je nach Art `coupleId` (String, `rls-<n>` oder `wdsf-<n>`), `teamId`, `personId` (MIN, nur Einzel). Nicht lesbar.
- Nur lesbar: `basepoints` (WRL-Basispunkte), `name`, `country`; v2: `performanceName`, `coaches` (Liste), `athletes` (Name, Nachname, MIN, Land, `yearOfBirth`, E-Mail nur für Auswerter-Token).
- `status`-Enum: Registered, Present, Noshow (nicht erschienen, keine Nachricht), Excused (nicht erschienen, entschuldigt), Disqualified, Withdrawn (freiwillig zurückgezogen, z. B. Verletzung).
- `rank`: bei geteilten Plätzen den besten gemeinsamen Platz senden (Plätze 15–19 → 15); `0` löscht, leer lässt unverändert.
- Methoden (v1-Beispiele, URL-Form „illustrativ“ [Ex-C]): `POST …/participant` zum Melden, `PUT …/participant/{id}` zum Ändern/Ergebnis, löschen möglich (1023 Löschfehler).
- Prüfungen beim Melden (nur Auswahl, [L10n]): WDSF-Turniere verlangen gültige MIN, Altersgruppe/Division müssen passen, Paar am Turniertag aktiv, nicht am selben Datum anderswo gemeldet, Sperren nach Vereinswechsel, Staatsangehörigkeit bei Meisterschaften.

### Paare (`couple`, Liste `couples`, Export `couples.export`) [Media, Ex-R]

- Felder: `id` (Präfix `rls-` für im RLS registrierte, `wdsf-` für sonstige; die API mappt generische IDs auf RLS-IDs), `name`, `country`, `age`, `division` (General/Professional), `status` (z. B. ACTIVE), `nationalReference` (schreibbar), `retireOn` (schreibbar), `wrlBLockedUntil`, `cupOrChampionshipBlockedUntil`, `man`/`woman` (MIN), `customManName`/`customWomanName` (nur anlegbar; für Nicht-WDSF-Turniere, ohne WRL-Punkte, „Nachname, Vorname“ durch Komma).
- Anlegen mit zwei MIN; Alter und Division ergeben sich aus den Athleten, übergebene Werte werden ignoriert; unverträgliche Paarung liefert Fehlertext.
- Teams: `team` (`id`, `name`, `country`, `status`, `division`, `members`), nur von Verbänden verwaltbar; Mitglieder `teamMember`.

### Offizielle / Wertungsrichter (`official`, Liste `officials`) [Media, Ex-C]

- Anlegen: `task` (Enum: Adjudicator, Chairman, Scrutiny, Invigilator, HeadJudge, DJ), `letter` (Kennbuchstabe der Wertungsrichter, für Vorsitzenden nicht nötig), `min` (MIN der Person), `competitionId`.
- Nur lesbar: `id`, `name`, `country`. Die zurückgegebene Offiziellen-`id` ist der Schlüssel für alle Wertungen (`adjudicator`-Feld). Lokal speichern.
- Filter `competitionId` ist Pflicht für die Liste (6005).

### Personen (`person`, Liste `persons`, Export `persons.export`) [Media, Changes]

- Felder: `id` (MIN), `nickname`, `name`, `surname`, `title`, `sex` (Male/Female/leer), `country`, `nationality`, `ageGroup`, `nationalReference` (schreibbar), `licenses`, `emails` (nur Auswerter-/Dienstleister-Token). Lizenztypen u. a. ITC (Instructor/Trainer/Coach, Status Provisional möglich).
- Wertungsrichter ermitteln: Listenfilter `type=Adjudicator` und `name` [Ex-C].

### Ranglisten, Länder, Altersgruppen [Media, Rate, L10n]

- `ranking` (Paare), `ranking.teams`, `ranking.singles`: Felder `name`, `country`, `rank`, `points`, `manMin`, `womanMin`, `coupleId`. Alle drei Filter (ageGroup, discipline, division) Pflicht, optional `date` (9700–9702).
- `country`: Name, v2 zusätzlich `iso2Code`, `isActiveNMB`; `age`: Altersgruppen; `age/CheckForCompetition` prüft einen oder zwei MIN gegen einen Wettbewerb (v2). Beide Listen eine Stunde cachebar.

### Zeitplan (`schedule`, `group`; nur v2) [Media, Changes]

- Eintrag: `id` (GUID), `groupId`, `competitionid`, `time`, `expectedMinutes`, `text`, `round`, `dances`, `heats`, `participants` (Startnummern), `participantIds`; nur für Auswerter-Token. Spielt für unsere Ergebnismeldung keine Rolle.

### Sammel-Ergebnis (`result`, nur schreibbar) [Media]

- Ein Request lädt Ergebnisse mehrerer bestehender Teilnehmer: je Eintrag `id` (Teilnehmer-ID), `rank`, `rounds`.
- Antwort OK, oder 409 mit einer Zeile je Teilnehmer; gemischter Erfolg ist möglich (7003). Alle Teilnehmer müssen dieselbe Art sein (7002), keine doppelten IDs (7001).

## 3 Ablauf aus Sicht der Turniersoftware

### Vor dem Turnier [Ex-C, Ex-R, Life]

1. Wettbewerb-ID bestimmen (Liste mit `from`/`to`, nach Ort/Disziplin zuordnen).
2. Wertungsrichter, Vorsitzenden, Auswerter, ggf. DJ als Offizielle melden (`POST official`); Offiziellen-IDs speichern. Buchstaben für alle Wertungsrichter nötig (3010).
3. Paare als Teilnehmer melden (`POST participant`) mit Startnummer; Teilnehmer-IDs speichern. Neue Paare vorher mit zwei MIN anlegen. Einzel: MIN; Team: Team-ID.
4. Die Wiki sieht vor: Auswerter darf in „Registering“ und „RegistrationClosed“ Teilnehmer und Offizielle hochladen/ändern [Life]. Auf „Registering“ wechselt der Wettbewerb entweder durch Paar-Selbstanmeldung (CRS) oder durch den Upload des Auswerters.

### Statusablauf [Life, Media]

- PreRegistration (WDSF-Büro legt an) → Registering → RegistrationClosed (mind. 1 Teilnehmer) → InProgress (mind. 1 Teilnehmer, 1 Wertungsrichter, 1 Vorsitzender) → Processing (alle anwesenden Teilnehmer haben einen Platz) → Closed (gesperrt, WRL-Punkte und Koeffizient). Cancelled jederzeit, gesperrt.
- InProgress: nach jeder Runde meldet die Software die Ausgeschiedenen mit Platz und Ergebnis. Sichtbar auf der Webseite: Platzierte und noch nicht Platzierte.
- Processing: Marks, Finalrunde und Ergebnisse sind öffentlich; alle Teilnehmer noch änderbar.
- Wer den Status von InProgress auf Processing setzt, ob Sprünge erlaubt sind (3005 „nicht auf diesen Status setzbar“): unklar.
- Abschluss: `PUT competition/{id}` mit Status Closed [Ex-C]. Bei gleichzeitigen Änderungen 409 (3017–3020). Danach unveränderlich (3003).

### Meldung der Ergebnisse [Media, Ex-C]

- Nach jeder Runde: `PUT participant/{id}` mit Rang (für Ausgeschiedene) und allen Runden. Beim Ändern immer alle Runden und Tänze des Teilnehmers vollständig senden. Alternativ Sammel-Upload `result`.
- Rundenobjekt: `name` (Standard/Latein: 1, R, 2 bis 9, F; Redance = R), `maxDeviation`, `recalls`, `marksRequested`, `dances`.
- Tanzobjekt: `name` (laut commonTypes-XSD), `isGroupDance` (nur OnScale3/OnScaleSkating), `scores`.
- Das Scoring-Feld `adjudicator` ist immer die Offiziellen-ID (nicht MIN).

### Abbildung der Wertungssysteme [Score, Media]

- Kreuze (Skating, Vor-/Zwischenrunden), Score-Art `mark`: je Richter und Tanz ein Eintrag für jedes Paar, das ein Kreuz hat; Feld `set` (bool) markiert „gesetzt“: Paar musste nicht tanzen (Runde 1/2 Sternregel, Redance); ein gesetztes Paar braucht von jedem Richter für jeden Tanz der Runde einen Eintrag. Ob Paare ohne Kreuz gar keinen Eintrag haben: unklar (aus „Marks“-Beschreibung abgeleitet).
- Skating-Endrunde, Art `final`: je Richter und Tanz `rank` (1, 2, 3 …); Auswertung nach Skating-Regeln 5–11 (API rechnet selbst, siehe unten).
- Punktwertung (AJS), Art `onScale3` (seit 2017, Standard/Latein): je Richter Komponenten `tq`, `mm`, `ps`, `cp`, `reduction` (Abzug des Vorsitzenden; `adjudicator` dann = Vorsitzender); `isGroupDance` entscheidet, ob TQ/PS bzw. MM/CP zusammengefasst sind. Berechnung: pro Komponente Median, Werte jenseits `maxDeviation` verwerfen, Rest mitteln (3 Nachkommastellen), Faktoren, Summe minus Abzug [Score].
- `onScaleSkating` (Standard/Latein seit 2024): gleiche Felder wie onScale3; jeder Richter bewertet vier Komponenten, daraus werden Plätze und nach Skating ausgewertet (Kreuze/`recalls` in Vorrunden, Skating-Regeln im Finale). `recalls` = wie viele Paare weiterkommen, `marksRequested` = wie viele Kreuze jeder Richter vergeben musste, nur wenn abweichend (Gleichstand an der Grenze) [Media, Changes]. Rechenweg, an öffentlichen Ergebnissen nachgerechnet: `docs/wdsf-ajs24.md`. Das Programm sendet und übernimmt diese Art für Runden nach AJS 24.
- Weitere Arten (nur genannt): `onScale` (AJS 1.0, nur 2012), `onScale2` (2013–2017), `onScaleIdo`, `onScaleDisco`, `onScaleDisco3`, `onScaleMtc`, `onScaleTcps`, `onScaleTvoem`, `discoTieBreak`, Breaking (`trivium`, `threefold`, `wdsfbreaking`, `breakingseed`, `breakingseedbyscore`), `esportsAI`. Ohne Bedeutung für Standard/Latein im DTV; Felder nicht übernommen.
- Wertebereich: 0–100, höchstens 3 Nachkommastellen (8009 für esportsAI genannt, Meldung gilt allgemein).
- Wer rechnet: Rangberechnung und WRL-Punkte macht die WDSF bei Statuswechsel; die Software sendet Rohwertungen plus den von ihr berechneten Platz. Ob die API die Plätze aus den Rohwertungen prüft und bei Abweichung ablehnt: unklar.

### Sonderfälle

- Disqualifikation: Teilnehmerstatus `Disqualified`; welcher Rang dann gilt und ob Wertungen bleiben: unklar.
- Nicht angetreten: `Noshow` (ohne Nachricht) oder `Excused` (entschuldigt); Rang bleibt leer. Die Zertifizierung verlangt diese Meldung ausdrücklich [anforderungen-wdsf 4.3/5.11].
- Zurückgezogen/verletzt: `Withdrawn`.
- Redance: Runde mit Namen `R` (Rundennamen 1,R,2–9,F). Gesetzte Paare in Redance/Runde 1–2 mit `set=true` bei Kreuzen [Media]. Weitere Einzelheiten (z. B. wie Redance-Wertungen von den Hauptrunden getrennt werden): unklar.
- Geteilte Plätze: bestes gemeinsames Rang-Wert, z. B. 15 für Platz 15–19 [Media].
- Ausscheiden mehrerer Paare im selben Tanz der Endrunde: nicht beschrieben, unklar.
- Rang zurücksetzen mit `0`, leer = unverändert (seit 2026-10-04).

## 4 Zuordnung zu unserem Datenmodell (`src/kern/modell.h`)

| API-Feld | Quelle im Modell | Lücke / Hinweis |
|---|---|---|
| Wettbewerb-`id` | nicht vorhanden | seit 2026-12-24 `Turnier::wdsfNummer`; `turnierNummer` bleibt die Nummer des eigenen Verbands |
| `discipline`, `age`, `division`, `type`, `coefficient`, `location`, `date` | `Turnier::turnierart`, `startgruppe`/`startklasse`, `datum`, `Turnierstaette::ort` | Abbildung DTV→WDSF-Begriffe fehlt (Disziplin, Altersgruppe, Division); nur lesen, nicht schreibbar |
| Wettbewerb-`status` | `Turnierablauf::zustand`, `Ablaufschritt` | Kein WDSF-Status; Zuordnung Ablaufzustand→Status (Registering … Closed) neu |
| Teilnehmer-`id` | nicht vorhanden | Rückgabe aus `POST participant` speichern (je `Meldung`) |
| `number` | `Meldung::startnummer` | passt |
| Teilnehmer-`status` | `Meldung::anwesenheit` (Anwesend, FehltEntschuldigt, FehltUnentschuldigt, Offen), `Meldestatus::Abgemeldet`, `Rundenausfall::art` | Registered ≈ Offen/Regulaer, Present ≈ Anwesend, Excused ≈ FehltEntschuldigt, Noshow ≈ FehltUnentschuldigt, Withdrawn ≈ Abgemeldet; Aufgabe und Verletzung bleiben Present mit Platz; Disqualified ≈ `Ausfallart::Disqualifikation`. Der Ausfall gehört zur Runde, der WDSF-Status zum Turnier: Verdichtung nötig |
| `rank` | nicht gespeichert (wird berechnet) | Rechenergebnis muss als Zahl bereitstehen; geteilte Plätze → bester gemeinsamer Wert |
| `coupleId` | `Starter::wdsfKennung` (bis 2026-12-28 `paarId`) | passt als `rls-`/`wdsf-`; Format prüfen |
| `personId` (Einzel) | `Person::wdsfId` | passt (MIN) |
| `teamId` | `Starter::wdsfKennung` bei `StarterArt::Team` | nur indirekt |
| Paar `man`/`woman` (MIN) | `Starter::partner.wdsfId` / `partnerin.wdsfId` | passt; Geschlecht ist in `Person` nicht vorhanden, Rolle ergibt sich aus Feldern |
| `country`, Land | `Verein::nation` | passt, evtl. Dreibuchstaben-Kürzel der WDSF-Länderliste |
| Offizieller `min` | `Wertungsrichter::verbandsId` / `Funktionaer::verbandsId` | Es gibt kein `wdsfId`; MIN-Feld für Offizielle fehlt (verbandsId ist DTV-ID?) |
| Offizieller `letter` | `Wertungsrichter::kennung` | passt |
| Offizieller `task` | `Rollen` (Turnierleiter, Beisitzer, Protokoll, Chairman, Musik/DJ) und Wertungsrichter | Zuordnung Chairman→Chairman, Wertungsrichter→Adjudicator, Beisitzer/Turnierleiter→Scrutiny?; DJ→Musik/DJ (Übernahme von der WDSF); HeadJudge, Invigilator nicht modelliert |
| Offiziellen-`id` (Antwort) | nicht vorhanden | speichern je Turnier und Wertungsrichter |
| Runde `name` (1, R, 2–9, F) | `Runde` (Index + `Rundenart`) | Rundenname fehlt; Redance gibt es als Rundenart nicht (offener Punkt) |
| Runde `recalls` | `Runde::zuQualifizieren` / `schnitt` | passt für onScaleSkating; `marksRequested` entspricht der Kreuzzahl ohne Gleichstandsaufschlag: Kreuzzahl-Feld fehlt getrennt |
| Tanz `name` | `Turnier::taenze`, `Runde::taenze` | Zuordnung zu den Namen aus `wds-commonTypes.xsd` fehlt |
| Mark `adjudicator` | Spalte in `wertungen[tanz][starter][wr]` über `wertungsrichterIds` | Offiziellen-ID der API statt interner ID |
| Mark `set` | `Meldung::gesetztFuerRunde` | passt für Sternregel; Redance-Sätze fehlen |
| Final `rank` (je Tanz) | `Runde::wertungen` der Endrunde (Platz 1..n) | passt; Lift (`L`, `Liftwertung`) hat keine API-Entsprechung (unklar) |
| onScale-Komponenten `tq,mm,ps,cp,reduction` | `AjsRunde` | umgesetzt für `onScale3` (AJS 3.0) und `onScaleSkating` (AJS 24); `reduction` und `maxDeviation` nur bei AJS 3.0 |
| Aufstieg/WRL-Punkte, `basepoints` | `aufstiegBerechnen` (DTV) | WRL-Punkte berechnet die WDSF; wir lesen nur |
| `performanceName`, `coach`, `athletes` | nicht vorhanden | nur lesen, nicht nötig |

Fehlt im Modell insgesamt: WDSF-Wettbewerb-ID und Teilnehmer-/Offiziellen-IDs aus den Antworten, Rundenname, Statusabbildung, MIN der Offiziellen, Komponentenwertungen, Gruppentanz-Kennzeichen, getrennte Kreuzzahl (`marksRequested`), Geschlecht/Rolle der Personen, Disziplin-/Altersgruppen-Zuordnung, Zugangsdaten-Konfiguration.

## 5 Abgleich mit `docs/anforderungen-wdsf.md`

- Pflicht 4.1: Ergebnisse über die WDSF-API melden. Die API-Doku beschreibt dafür `participant` (Rang, Runden) und `result`; unser Modell kann die Rohwertungen der Skating-Runden (Kreuze, Plätze) prinzipiell liefern, AJS nicht.
- Pflicht 4.3/5.11: Nichterschienene als „missing“ oder „excused“. API: `Noshow` und `Excused`; Modell: `FehltUnentschuldigt`/`FehltEntschuldigt`. Passend.
- 5.14: interne Richterkennzeichen müssen mit den gemeldeten übereinstimmen. API: `letter` je Offiziellem; Modell: `kennung`. Passend, Eindeutigkeit erzwingen (3010).
- 2.3/5.6–5.8 Redance, Disqualifikation, gesetzte Paare: API kennt Rundenname `R`, `set` und Status `Disqualified`; im Modell fehlt Redance noch.
- 6.x JS 2.1/AJS: API-Doku führt `onScale3`/`onScaleSkating` als aktuelle Systeme; Requirements-Seite (2021) nennt diese nicht. Der Widerspruch bleibt offen.
- Die API-Wiki verlangt selbst keine Zertifizierung; „Implementing scrutiny applications“ listet nur Software, die die API erfolgreich nutzt [Impl]. Die Pflicht stammt aus der Requirements-Seite des Zertifizierungs-Wikis.
- Aus der API folgende Voraussetzungen für Zertifizierung: Offizielle und Teilnehmer vorab hochladen, Statuswechsel InProgress → Processing → Closed durchführen, nach jeder Runde Ausgeschiedene mit Platz melden, Konflikt-Antworten (409, `messageId`) anzeigen statt ignorieren, 429/`Retry-After` beachten (v2).
- Prüfsumme (Req. 3.14, 7.22): in der API-Wiki nicht erwähnt; die WDSF-Seite „Verification“ vergleicht sie mit den hochgeladenen Wertungen. Nur über Rohwertungen in `final`/`mark` sinnvoll.

## 6 Offene Punkte / unklar

- Version: entschieden für v2 (Abschnitt 7). Offen bleibt für das Schreiben: Sandbox und Token-Rechte für Auswerter sind für v2 nicht beschrieben.
- Wie bekommt ein Hersteller Auswerter-Rechte (Lizenz, Token, `X-OnBehalfOf`)? Nur Hinweis „auf Anfrage beim Webmaster“.
- Schreibweise Status (`Canceled`/`Cancelled`) und `PreRegistration`/`PreRegsitration`: XSD maßgeblich.
- Geschlossene Fragen zu Sonderfällen: Rang bei Disqualifikation, mehrere Ausfälle im selben Endrundentanz, Redance-Datenmodell, Lift.
- Genaue JSON-/XML-Beispiele (verlinkte Beispieldateien) und Tanznamen aus dem XSD nicht gelesen.
- Ob das WDSF-System Plätze selbst aus Rohwertungen nachrechnet und abweichende Plätze ablehnt, geht aus der Doku nicht hervor.
- Hinweis zum Datenschutz: Personen-/Paardaten (E-Mail, Geburtsjahr) kommen nur mit Auswerter-Token; Umgang festlegen, bevor Anbindung gebaut wird.

## 7 Zugriff im Programm (lesend gebaut 2026-12-24, schreibend 2026-12-25)

Anbindung an die API v2: zuerst lesend, das Hochladen von Ergebnissen ist gebaut (Unterabschnitt „Ergebnisse hochladen“; nur gegen den Nachbau erprobt). Quelle neben der Wiki ist das OpenAPI-Dokument der WDSF (`https://api.wdsf.org/openapi/v2.json`, ohne Anmeldung abrufbar, Stand 2026-12-24); aus ihm stammen Pfade, Filter und Feldnamen. Die Tests laufen gegen einen Nachbau (`wdsfattrappe`). Am 2026-12-24 liefen dazu alle Aufrufe einmal lesend gegen die echte API, Ergebnis unter „Befund gegen die echte API“.

### Aufbau

- `src/wdsf/wdsftypen.h`: Strukturen der Antworten (`WdsfWettbewerb`, `WdsfTeilnehmer`, `WdsfOffizieller`, `WdsfPerson`, `WdsfPaar`, `WdsfTeam`, `WdsfRanglistenplatz`, `WdsfLand`, `WdsfAltersgruppe`, `WdsfStartpruefung`). Bezeichner der WDSF (Altersgruppe, Disziplin, Status) bleiben Text, weil die Listen ohne Ankündigung wachsen.
- `src/wdsf/wdsfjson.*`: liest JSON in diese Strukturen. Zahlen kommen laut OpenAPI als Zahl oder als Text, beides wird gelesen. Namen werden von Zeilenumbrüchen und Steuerzeichen befreit.
- `src/wdsf/wdsfclient.*`: `WdsfClient`, Qt Network. Die Klasse sendet an genau einer Stelle. Lesende Aufrufe sind GET; die schreibenden stehen getrennt davon und sind abgeschaltet, bis der Aufrufer sie mit `setzeSchreibenErlaubt` freigibt.
- `src/wdsf/wdsfupload.*`: baut aus einem Turnier, was gesendet würde, und schickt es auf Aufruf ab.
- `src/app/wdsfdialog.*`: Reiter „WDSF“ im Dialog „Zugangsdaten DTV/WDSF …“ (`src/app/zugangsdialog.*`; Menü Turnier und Knopf in der Veranstaltungsauswahl), Token eintragen, prüfen, entfernen.
- Zum Ausprobieren, nur mit `BUILD_TESTING`, nicht im Paket: `wdsf_abfrage` (Abfragen von der Kommandozeile) und `wdsf_testserver` (Nachbau der API auf diesem Rechner).

### Zugangsdaten

- Ein API-Token je Rechner. Die v2 kennt keinen Benutzernamen; das Token geht im Kopf `X-WDSF-API-Key` mit.
- Es liegt nur im Geheimspeicher (`upload/zugangsdaten.h`, Konto `wdsf-api|token`), nie in der Veranstaltungsdatei, nie in den Einstellungen, nie in einer Meldung.
- Nur https; http nur zu diesem Rechner (Tests). Weiterleitungen werden nicht befolgt. Ohne Token geht keine Anfrage hinaus.
- Eine Sandbox-Einstellung gibt es nicht: Die Wiki beschreibt eine Sandbox nur für v1, und gelesen wird ohnehin aus dem echten Bestand.
- „Verbindung prüfen“ ruft die Länderliste ab. Die darf jedes Token lesen.

### Antworten aufzeichnen (2026-12-30)

Zur Fehlersuche, wie bei der ESV (`schnittstelle-esv.md` 9.2a). Schalter „Antworten der WDSF aufzeichnen“ im Dialog „Zugangsdaten DTV/WDSF“, Reiter „WDSF“, wirksam mit OK für Dialoge, die danach geöffnet werden; Vorgabe: aus. „Ordner öffnen“ daneben zeigt die Dateien. Code: `src/wdsf/wdsfaufzeichnung.*` (was abgelegt wird), `src/abgleich/antwortaufzeichnung.*` (Dateien, Ablauf), `WdsfClient::setzeAufzeichnung`, `richteWdsfEin` in `src/app/wdsfdialog.*`.

- Je Antwort eine Datei mit dem Wortlaut im Ordner `wdsf/antworten` der lokalen Programmdaten, z. B. `2026-12-30_141502-123_participant-competitionId-4711_200.json` (Ortszeit, Pfad mit kennzeichnenden Filtern, HTTP-Code). Bei Listen mit Seiten ist jede Seite eine Datei. Gesuchte Namen stehen nicht im Dateinamen. Frühere Abrufe bleiben daneben.
- Fehlerantworten kommen mit, auch ein 429, das der Client gleich wiederholt. Eine ausgebliebene Antwort hinterlässt keine Datei. „Verbindung prüfen“ zeichnet nicht auf, wie bei der ESV.
- Nicht festgehalten ist der `Content-Type`. Ob eine Teilnehmerliste Paare, Einzelne oder Teams nennt, steht nur dort.
- Nach sieben Tagen gelöscht: beim Programmstart, auch bei ausgeschaltetem Schalter, und beim Aufzeichnen, höchstens einmal in der Stunde.
- Die Dateien enthalten Namen, MIN, Geburtsjahre, Lizenzen und Sperren, mit einem Auswerter-Token auch E-Mail-Adressen (`person/{min}`, `athletes`), unverschlüsselt und nur für den angemeldeten Benutzer lesbar. In Problemberichte (`diagnose.md`) kommen sie nicht.
- Token: Laut OpenAPI (geprüft 2026-12-30) liefert kein Abruf ein Token oder andere Zugangsdaten; es geht nur im Kopf der Anfrage hinaus. Wiederholt die WDSF es trotzdem einmal, steht dort `***`, auch in den Schreibweisen von JSON und Adressen.
- Nie abgelegt: Gesendetes samt Antwort darauf und die Gesamtlisten der Personen und Paare, also `person/export`, `couple/export` sowie `person` und `couple` ohne Filter nach Name oder MIN. Von ihnen bleibt nur eine Fehlerantwort. Der eigene Bestand daraus (`wdsf/bestand.tzb`) ist anders als bei der ESV nur gepackt, nicht verschlüsselt; ausgenommen sind die Listen, weil sie rund 23 500 Unbeteiligte nennen und je Abruf 13 MB belegen.

### Aufrufe

| Aufruf in `WdsfClient` | Pfad unter `/api/2` | Wofür |
|---|---|---|
| `personenExport`, `paareExport` | `person/export`, `couple/export` | DB herunterladen |
| `personen`, `paare` | `person`, `couple` (Filter Name, MIN, Land, Altersgruppe, Division, Lizenzart; Name auch phonetisch) | Person in DB suchen, Starter ohne MIN prüfen (dort offline, hier auch online möglich) |
| `person`, `paar` | `person/{min}`, `couple/{id}` | Onlineprüfung Lizenzen: Lizenzart, Status, Ablauf, Sperren |
| `startpruefung` | `age/CheckForCompetition/{min}/{wettbewerbe}` | – (Startberechtigung eines Paars oder einer Person für Wettbewerbe) |
| `rangliste` | `ranking` | Weltranglisten herunterladen, Sternpaare zuordnen |
| `gruppen`, `gruppe` | `group`, `group/{id}` | – (ganze Veranstaltung finden, siehe „Veranstaltung laden“) |
| `wettbewerbe`, `wettbewerb` | `competition`, `competition/{id}` | Wettbewerb zum Turnier finden |
| `offizielle`, `offizielleGanz`, `offizieller` | `official?competitionId=`, `official/{id}` | Zugeordnete Officials herunterladen |
| `teilnehmerliste`, `teilnehmer` | `participant?competitionId=`, `participant/{id}` | Startlisten vom Meldesystem herunterladen |
| `teams`, `team` | `team`, `team/{id}` | – |
| `laender`, `altersgruppen` | `country`, `age` | – |

Nicht gebaut, weil für Standard und Latein ohne Nutzen: `schedule`, `participant/{id}/music`.

Die Liste der Offiziellen nennt nur Kennung, Name und Land. Aufgabe, Buchstabe und MIN stehen im Einzelabruf; `offizielleGanz` holt deshalb jeden einzeln nach und liefert entweder alle oder einen Fehler.

### Verhalten

- Alles läuft asynchron im Thread der Oberfläche. Es läuft immer eine Anfrage, die übrigen warten in der Reihenfolge der Aufrufe.
- Abstände je Token nach [Rate], mit etwas Luft: Exporte 61 s je Export-Pfad, Listen ohne Filter 1,1 s, mit Filter 0,35 s, Einzelabrufe 0,06 s. Ein wartender Export hält andere Abrufe nicht auf.
- 429: nach `Retry-After` wiederholen, höchstens zweimal und nur, wenn die Wartezeit 90 s nicht übersteigt. Sonst Fehler `ZuVieleAnfragen`.
- Länder und Altersgruppen gelten eine Stunde und werden so lange nicht neu geholt (je Token).
- Fehler kommen als `WdsfFehler` mit Art, HTTP-Status, `messageId` der WDSF und einem Satz für die Oberfläche. Verzweigt wird nach Art und Nummer, nie nach dem englischen Text. Netzfehler werden nicht von selbst wiederholt, weil jemand vor dem Dialog sitzt.
- Antworten über 256 MB werden abgebrochen. Frist 30 s ohne ein Byte, bei Exporten 120 s.

### Seiten

`competition`, `person`, `couple` und `team` blättern mit `page` und `pageSize` (bei `competition` großgeschrieben). Weder Wiki noch OpenAPI sagen, ob die erste Seite 0 oder 1 heißt und wie groß eine Seite höchstens ist. Fest steht nur [Changes 2026-10-04]: negative Seiten, `pageSize` unter 1 und Seiten hinter dem Ende ergeben 400 mit Meldung 8.

Der Client nimmt deshalb nichts an. Er beginnt mit Seite 0 und Größe 100; lehnt die API Seite 0 ab, mit 1. Eine Seite, die der vorigen Byte für Byte gleicht, zählt nicht (die API hat 0 wie 1 behandelt); kommt sie zweimal, blättert die API nicht. Schluss ist bei einer leeren Seite, bei Meldung 8 oder wenn eine Seite kürzer ist als die längste bisher. Nach 500 Seiten bricht er mit der Bitte ab, die Suche einzugrenzen. Der Test `seiten` prüft alle drei Zählweisen mit 0 bis 250 Einträgen und zwei Seitengrößen.

### Veranstaltung laden

Die WDSF fasst alle Wettbewerbe an einem Ort über ein oder mehrere Tage zu einer Gruppe zusammen. Damit lässt sich eine Veranstaltung im Programm aus den Daten der WDSF anlegen:

1. `gruppen(ort, von, bis)` findet die Gruppe. Der Ort muss genau stimmen („Cluj Napoca“, nicht „Cluj“); ohne Ort kommen alle Gruppen im Zeitraum. Der Einzelabruf eines Wettbewerbs nennt seine Gruppe ebenfalls (`groupId`).
2. `wettbewerbe` mit dem Filter `gruppe` liefert alle Wettbewerbe mit Datum, Altersgruppe, Disziplin, Division, Art und Status.
3. Je Wettbewerb `offizielleGanz` (Wertungsrichter mit Buchstabe und MIN, Chairman) und `teilnehmerliste` (Startnummer, Name, Land, Status).
4. Namen und MIN der einzelnen Tänzerinnen und Tänzer stehen nur im Einzelabruf `teilnehmer` (Feld `athletes`), also eine Anfrage je Paar; bei 20 je Sekunde sind das für 300 Paare rund 20 Sekunden.

Probe 2026-12-24 an einer abgeschlossenen Veranstaltung: eine Gruppe mit 9 Wettbewerben an zwei Tagen, im geprüften Wettbewerb 51 Teilnehmer und die Offiziellen mit Buchstaben. Was die WDSF nicht liefert: Zeitplan (nur für Auswerter unter `schedule`, nicht gebaut), Flächen, Rundenzahl und Vereine; als Herkunft gibt es nur das Land.

### Veranstaltung aus der WDSF-Datenbank anlegen

In der Veranstaltungsauswahl steht neben „Neue Veranstaltung …“ der Knopf „Aus WDSF-Datenbank …“ (`app/wdsfveranstaltung.h`). Fehlt das Token, öffnet sich zuerst der Dialog „Zugangsdaten DTV/WDSF“ mit dem Reiter „WDSF“. Danach: Zeitraum und wahlweise Ort eingeben, suchen, eine Veranstaltung auswählen, Wettbewerbe an- oder abwählen, Titel prüfen, „Anlegen und öffnen“. Wettbewerbe in Deutschland gehören zuerst aus der ESV angelegt (`schnittstelle-esv.md` 9.5b): Der Dialog weist darauf hin und lädt sie erst nach einer Rückfrage (Vorgabe: Abbrechen). Das Laden übernimmt `WdsfVeranstaltungslader`, die Abbildung ins Datenmodell `veranstaltungAusWdsf` (beide `wdsf/wdsfimport.h`, ohne Oberfläche testbar).

Was übernommen wird:

| WDSF | Programm |
| --- | --- |
| Gruppe: Ort, erster und letzter Tag | Turnierstätte Ort, `datumVon`, `datumBis` |
| Wettbewerb | Turnier, Wettbewerbsart „Einzel“ oder „Formation“, Zulassung „WDSF“; die Nummer des Wettbewerbs steht in `wdsfNummer` (eigenes Feld „WDSF-Nummer“ in den Turnierdaten). `turnierNummer` bleibt frei für die Nummer des DTV, die ein WDSF-Turnier in Deutschland zusätzlich hat. Dateien vom 2026-12-24 mit der WDSF-Nummer in `turnierNummer` liest `wdsfWettbewerbsnummer` weiter; die nächste Übernahme trägt sie um |
| `discipline` STANDARD, LATIN, TEN DANCE | Turnierart Standard, Latein, Kombination mit den fünf bzw. zehn Tänzen |
| `discipline` FORMATION LATIN, FORMATION STANDARD | Wettbewerbsart Formation, Turnierart Latein bzw. Standard, ein Tanz „Vortrag“ |
| `age` („JUNIOR II“) | Startgruppe („Junior II“) |
| `competitionType` | Turnierform: OPEN → WDSF Open, INTERNATIONAL OPEN, WORLD OPEN (auch „NS“), GRAND SLAM, WORLD CHAMPIONSHIP → WDSF WM, WORLD CUP; Kontinent + CHAMPIONSHIP → WDSF KM, andere Region + CHAMPIONSHIP → WDSF SubKM, Kontinent + CUP → WDSF Continental Cup. Unbekanntes bleibt als „WDSF <Art>“ stehen und gilt damit weiter als WDSF-Turnier |
| Offizielle mit Aufgabe „Adjudicator“ | Wertungsrichter (Buchstabe, Name, Land, MIN als Verbands-ID), je Turnier in der Reihenfolge der Buchstaben |
| übrige Offizielle | Offizielle; die Chairperson wird dem Turnier als Rolle zugeteilt |
| Teilnehmer mit `athletes` | Starter (Paar; Vor- und Nachname, MIN je Person, `coupleId` als WDSF-Kennung, Land), Meldung mit der Startnummer der WDSF |
| `discipline` SOLO LATIN, SOLO STANDARD | Wettbewerbsart „Einzel“ mit Turnierart Latein bzw. Standard und fünf Tänzen; der Titel des Turniers ist der Name der WDSF ohne Ort und Datum („WDSF Open Solo Latin Female Junior I“) |
| Teilnehmer `participants.single` (Solo) | Starter der Art Einzel: Vor- und Nachname, MIN; dieselbe Person im Paar ist ein eigener Starter |
| Team (alle Wettbewerbsarten mit Teams: Formation, Gruppen, Synchro Trio, Team Match …) | Starter der Art Team: Teamname, `performanceName` als Thema, `teamId` als WDSF-Kennung, Land; `athletes` der Meldung als Aktive mit MIN, dazu Geschlecht und Nationalität aus `team/{id}`; wer tanzt, wird je Runde aufgestellt (`wettbewerbsarten/formation.md` Abschnitt 12) |
| Status Excused, Noshow, Withdrawn | Meldung fehlt entschuldigt, fehlt unentschuldigt, abgemeldet |

Regeln der Übernahme: Dasselbe Paar in mehreren Wettbewerben ist ein Starter (erkannt an `coupleId`, sonst an den beiden MIN). Dieselbe Person als Wertungsrichter in mehreren Wettbewerben steht einmal in der Liste; hat sie dort verschiedene Buchstaben, behält sie den ersten und der Bericht nennt die Abweichungen je Turnier in einer Zeile. Das ist bei der WDSF der Normalfall (Probe Riga 2026: 8 Turniere, 22 Wertungsrichter, in jedem Turnier andere Buchstaben); solange das Programm nur einen Buchstaben je Person führt, stimmen die Buchstaben auf Ausdrucken nicht in jedem Turnier mit denen der WDSF überein, die Reihenfolge im Wertungsgericht schon. Der Bericht erscheint in einem Fenster mit Rollbereich. Die Startnummern gelten je Turnier (`StartnummernModus::JeTurnier`), weil die WDSF sie je Wettbewerb vergibt. Ländernamen werden auf das Kürzel des Programms abgebildet („Germany“ → „GER“), zuerst über die eigene Länderliste, sonst über `/country`. Nicht übernommen werden Disziplinen, die das Programm nicht führt (Breaking, Stage), abgesagte Wettbewerbe, Ergebnisse und Wertungen; der Bericht nach dem Anlegen zählt das auf. Flächen, Zeitplan, Runden, Turnierleitung und Startgeld liefert die WDSF nicht.

Probe 2026-12-24 mit `wdsf_abfrage uebernahme 8643` (Cluj Napoca, zwei Tage): 9 Turniere, 188 Paare mit 342 Meldungen, 35 Wertungsrichter, 5 weitere Offizielle, alle Paare mit beiden MIN, Dauer 78 Sekunden.

Solo: Das WDSF-Regelwerk im Programm (`regelwerk/wdsf-2027.json`) hat keine eigene Wettbewerbsart Solo. Solo-Wettbewerbe werden deshalb als Einzelturnier mit Solistinnen und Solisten angelegt, der Bericht weist darauf hin; ob Tänze und Rundenablauf der WDSF für Solo davon abweichen, ist nicht belegt und offen. Probe 2026-12-24 mit `wdsf_abfrage uebernahme 8787` (Wuppertal, drei Tage): 19 Turniere, davon 9 Solo, 62 Starter mit 107 Meldungen; Wertungsrichter standen bei der WDSF noch nicht.

Probe Formation 2026-12-24 mit `wdsf_abfrage uebernahme 8891` (Weltmeisterschaft Formation Latein, Bremen): ein Turnier „WDSF WM“, 14 Formationen, 10 Wertungsrichter, Chairperson. Die Teilnehmerliste eines Formationswettbewerbs kommt als `participants.team`; im Einzelabruf steht der Name unter `team` und die Kennung unter `teamId`.

### Offizielle und Startliste in ein bestehendes Turnier

Menü „Turnier“ → „WDSF: Offizielle und Startliste übernehmen …“ (`app/wdsfturnier.h`) wirkt auf das links gewählte Turnier. Der Dialog nimmt die Nummer des Wettbewerbs aus dem Feld „WDSF-Nummer“ des Turniers oder sucht die Wettbewerbe am Tag des Turniers mit gleicher Wettbewerbsart, Turnierart und Startgruppe; gibt es genau einen (oder genau einen am Ort der Veranstaltung), ist er vorgeschlagen. Offizielle und Startliste lassen sich einzeln wählen. „Abrufen und vergleichen“ holt die Daten und zeigt, was sich ändern würde; geändert wird erst mit „Übernehmen“, und zwar am dann aktuellen Stand der Veranstaltung. Im Netzbetrieb hält der Hauptrechner dabei die Sperre der Turnierliste; am Arbeitsplatz ist der Eintrag gesperrt.

Nur die Offiziellen holt „WDSF: Offizielle herunterladen …“ (seit 2026-12-29): derselbe Dialog, angekreuzt sind nur sie.

Die Arbeit macht `uebernimmWdsfWettbewerb` (`wdsf/wdsfimport.h`), dieselbe Funktion wie beim Anlegen einer Veranstaltung:

- Wertungsrichter und Offizielle werden an der MIN wiedererkannt, ohne MIN an ihrer Kennung im Wettbewerb vom letzten Abruf, nie am Namen. Fehlende MIN und fehlendes Land werden nachgetragen, Name und Buchstabe bleiben. Neue kommen in die zentrale Liste. Das Wertungsgericht des Turniers wird in der Reihenfolge der Buchstaben der WDSF zugeteilt, die Chairperson als Rolle gesetzt; wer bei der WDSF „Scrutiny“ oder „DJ“ ist, kommt zu Protokoll bzw. Musik/DJ (Scrutiny seit 2026-12-29).
- Paare werden an der `coupleId` wiedererkannt, sonst an den MIN; Teams an der `teamId`, sonst an den MIN ihrer Mitglieder; ohne beides an der Teilnehmer-ID vom letzten Abruf. Namen zählen seit 2026-12-28 nicht mehr. Wer im Programm keine MIN hat, steht im Bericht, weil er sonst doppelt sein könnte. Zusammenspiel mit der ESV: `schnittstelle-esv.md` 9.5b. Fehlende MIN, Kennung, Thema und Land werden nachgetragen. Neue Paare kommen in die Starterliste und werden gemeldet.
- Die Startnummer der WDSF wird gesetzt, wenn sie frei ist, auch bei schon gemeldeten Paaren; bei einheitlichen Startnummern gilt sie dann in allen Turnieren des Paares, bei Nummern je Turniertag in denen desselben Tages. Ein Solist kann dieselbe Nummer tragen wie ein Paar. Ist sie vergeben, bleibt die Nummer des Programms und der Bericht nennt es. Dasselbe gilt für Nummern über 999 und für Starter, die schon eingecheckt sind oder in einem Turnier derselben Reichweite in einer Runde stehen.
- Niemand wird entfernt oder abgemeldet. Wer im Programm gemeldet ist und in der Liste der WDSF fehlt, steht im Bericht.
- Hat das Turnier schon Runden, bleiben Wertungsgericht, Chairperson, Meldungen und Startnummern stehen; der Bericht nennt, was die WDSF anders führt. Fehlende Kennungen bekannter Paare werden trotzdem nachgetragen.
- Ein zweiter Lauf mit denselben Daten ändert nichts.

### Ergebnisse übernehmen (Runden mit Wertungen)

Gebaut 2026-12-24 in `src/wdsf/wdsfergebnisse.cpp` (`uebernimmWdsfErgebnisse`, darüber `uebernimmWdsf`). Anlass: Bei WDSF-Turnieren geht nach jeder Runde der Zwischenstand an die WDSF. Wird die Software mitten im Turnier gewechselt, holt das Programm die schon gewerteten Runden von dort und macht mit der nächsten Runde weiter. Dasselbe dient dazu, ein abgeschlossenes Turnier mit seinem Ergebnis anzulegen.

Drei Wege in der Oberfläche:

- „Aus WDSF-Datenbank …“ in der Veranstaltungsauswahl: Ankreuzfeld „Runden mit Wertungen mit übernehmen“, vorbelegt.
- Menü Turnier, „WDSF: Offizielle, Startliste und Ergebnisse übernehmen …“: Ankreuzfeld „Ergebnisse“ für ein einzelnes Turnier.
- Knopf „WDSF aktualisieren“ unten in der Statusleiste der geöffneten Veranstaltung (auch Menü Turnier, „WDSF: Alle Turniere aktualisieren …“, Strg+Umschalt+W): holt für alle Turniere mit Wettbewerbsnummer der WDSF den aktuellen Stand, zeigt je Turnier die Änderungen und übernimmt auf Knopfdruck. Der Abruf beginnt beim Öffnen des Dialogs und lässt sich beliebig oft wiederholen. Der Knopf erscheint nur, wenn die Veranstaltung ein WDSF-Turnier mit Nummer hat. Für Turniere in Deutschland, die nicht aus der ESV stammen, fragt „Übernehmen“ vorher nach (`schnittstelle-esv.md` 9.5b).

Zuordnung:

| WDSF (`participant/{id}`, `rounds[]`) | Programm |
|---|---|
| Runden gleichen Namens über alle Teilnehmer | eine `Runde`; Reihenfolge 1, R, 2 … 9, F |
| wer die Runde in seinen `rounds` hat | `Runde::startnummern` |
| `kind: mark` (ein Eintrag je Kreuz, kein Eintrag = kein Kreuz) | `wertungen[tanz][starter][wr] = 1` |
| Runde mit lauter `set: true` | das Paar musste die Runde nicht tanzen und steht nicht in ihrem Feld |
| gesetzt in Runde 1, oder in Runde 1 und 2 (Sternregel) | Freilos: `Meldung::gesetztFuerRunde = 2` bzw. `3` |
| Runde `R` (Redance); gesetzt sind dort die direkt Qualifizierten und die Freilose | eigene Runde zwischen Runde 1 und 2 mit Bezeichnung „Redance“, Feld nur die Paare, die sie tanzen; das Programm erkennt sie als Hoffnungsrunde. `schnitt` der Runde 1 = direkt Qualifizierte |
| `kind: final`, `rank` | Platz in `wertungen` der Endrunde |
| `kind: onScale…` mit `tq`, `mm`, `ps`, `cp` | `AjsRunde::wertungen` in Hundertsteln; Gruppe 0 wertet TQ (Solotanz dazu PS), Gruppe 1 MM (dazu CP); Formation: Gruppe 0 TQ und MM, Gruppe 1 `ps` (im Programm TS) und CP |
| `kind: onScaleSkating` mit denselben Feldern | Runde nach AJS 24, jeder Wertungsrichter mit allen vier Komponenten. Sind TQ und PS sowie MM und CP überall gleich, zählen zwei Werte je Gruppentanz; sind alle vier gleich, einer (`AjsRunde::kriterien`) |
| `recalls`, `marksRequested` (nur `onScaleSkating`) | verlangte Kreuze: `marksRequested`, wenn genannt, sonst `recalls` |
| `isGroupDance` | `AjsRunde::tanzarten` |
| `maxDeviation` (1.5, 1.2, 1.0) | `AjsRunde::toleranz` (150, 120, 100) |
| `reduction` | `AjsAbzug`, mit Hinweis im Bericht |
| `adjudicator` (Kennung des Offiziellen im Wettbewerb) | Wertungsrichter über die Zuordnung aus der Übernahme der Offiziellen |
| Zahl der Paare, die in der nächsten Runde stehen | `Runde::schnitt` |
| `rank` des Teilnehmers | wird nicht gespeichert, nur gegen das nachgerechnete Ergebnis verglichen |

Regeln:

- Die Runden entstehen über den Ablauf des Programms (`legeErsteRundeAn`, `legeNaechsteRundeAn`, `legeFolgerundeNachAjsAn`), damit Phase, Bezeichnung und Regelstand stimmen. Führt die WDSF eine Runde anders, als der Rundenplan des Regelwerks sie vorsieht (andere Paarzahl, Redance), steht die Runde so wie bei der WDSF, und der Bericht nennt es. Die Tatsachen der WDSF gehen dem Plan vor.
- Der Ablauf steht danach an der letzten übernommenen Runde bei der Wertung. Von dort legt die Turnierleitung die nächste Runde an.
- Abschluss (seit 2026-12-25): Liegt das Endergebnis vor und ist der Wettbewerb vorbei (WDSF-Status „Closed“ oder Turniertag um, gerechnet bis 6 Uhr des Folgetags), steht das Turnier auf „abgeschlossen“. Beginn und Ende bleiben leer, die WDSF nennt sie nicht. Vorher bleibt „Turnier abschließen“ von Hand, weil es das Ergebnis am Saalmonitor freigibt; die Listen zeigen „fertig“, und der Bericht nennt den offenen Schritt. Kennt das Programm nur die Nummer des Wettbewerbs („WDSF aktualisieren“), ruft es den Status eigens ab. Früher übernommene Turniere zeigen die Listen gleich als „fertig“; abgeschlossen sind sie nach einmaligem „WDSF aktualisieren“ mit „ersetzen“.
- Ohne vollständiges Endergebnis (Wertung fehlt, Ausfall im Finale, Wertungsart, die der Regelstand des Turniers nicht kennt) bleibt das Turnier offen, und der Bericht nennt den Grund. Wie die WDSF einen Ausfall im Finale meldet, ist nicht bekannt.
- Eine Runde „F“ mit absoluter Wertung ist immer die Endrunde, auch wenn der Rundenplan im Programm für diese Starterzahl eine Vorrunde vorsähe (Formationen, Paare mit sieben bis neun Startern).
- Ist der Wettbewerb bei der WDSF zu Ende (Runde F vorhanden), rechnet das Programm das Gesamtergebnis nach und vergleicht die Plätze mit `rank`. Abweichungen stehen mit Startnummer im Bericht.
- Ein Turnier, das im Programm schon Runden hat, bleibt unberührt, solange „ersetzen“ nicht angekreuzt ist. Mit „ersetzen“ kommt der Stand der WDSF an ihre Stelle (außer der ist unvollständiger: Fehlten danach Runden, Wertungen, das Endergebnis oder der Abschluss, bleibt das Turnier unverändert und der Bericht sagt es), vorher legt das Hauptfenster eine Sicherung an (Anlass „vor dem Ersetzen von Runden“). Hat das Turnier im Programm mehr Runden als die WDSF, bleibt es in jedem Fall stehen: Dann ist das Programm weiter.
- Was nur das Programm kennt, bleibt dabei (seit 2027-01-01). Hat die WDSF zu einer Runde dasselbe Feld und dieselben Wertungen, bleibt die Runde, wie sie hier steht; gilt das für alle, bleiben auch Ablauf und Wertungsgericht. Bei einer geänderten Runde gehen Auslosung, Ist-Zeiten, Rundenende, Begründung der Paarzahl, Aufstellungen, Verwarnungen, Vermerke und Lifts mit, soweit Feld, Tänze und Wertungsgericht noch dazu passen. Was nicht mehr passt, nennt der Bericht (`nimmHiesigesMit`, `mitHiesigem` in `wdsfimport.cpp`).
- Steht hier etwas anderes als bei der WDSF, nennt der Bericht die Startnummern: Ausfälle, Disqualifikationen, gestartete Paare oder Stichrunden nur hier, andere Plätze oder Wertungen. Das Programm erkennt nicht, ob hier jemand nach dem Hochladen korrigiert hat oder die WDSF. „WDSF aktualisieren“ lässt die Runden eines solchen Turniers deshalb stehen, bis „Auch Turniere ersetzen, die hier anders stehen“ angekreuzt ist. Verglichen werden die Wertungen selbst, nicht Summen oder Kreuze, denn bei AJS 24 hängen die vom ganzen Feld ab; Plätze nur, wenn hier keine Paare oder Wertungen fehlen, die erst jetzt dazukommen. Was hier leer ist, zählt nicht als eigene Eingabe. Nimmt jemand hier alle Kreuze eines Paares oder einen einzelnen Wert zurück, erkennt das Programm das deshalb nicht. Ein unveränderter Stand, zu dem bei der WDSF nur Runden oder Wertungen dazugekommen sind, frischt sich ohne das Kästchen auf. Im Dialog für ein einzelnes Turnier genügt „ersetzen“, dort ist es nicht vorbelegt.
- Redance (bis 2018 bei World Open und Grand Slam): Die Runde `R` steht in den Antworten der WDSF hinter dem Finale und wird zwischen Runde 1 und 2 einsortiert. Wer in der Redance ausscheidet, endet dort und wird nach seinen Kreuzen der Redance platziert, wie bei der WDSF. Ist die Redance die letzte übernommene Runde, nennt der Bericht, dass das Feld der nächsten Runde von Hand zu prüfen ist: Das Regelwerk im Programm führt seit 2026 keine Redance mehr.
- Stichrunden gibt es in der Schnittstelle nicht. Rundennamen sind 1, R, 2 bis 9 und F; bei Gleichstand teilen sich die Teilnehmer den besten gemeinsamen Platz (`rank` 15 für die Plätze 15 bis 19, Wiki „Media Types“). Es gibt dazu nichts zu übernehmen. `Turnier::stichrunden` bleibt leer; die Stichrunden des Programms (Meisterschaft, Platz 1) gehören zur TSO.
- Die verlangte Kreuzzahl nennt die WDSF beim Lesen nicht (`marksRequested` leer). Für entschiedene Kreuzrunden steht in `zuQualifizieren` die Zahl der Weitergekommenen.
- Nicht übernommen: Auslosung und Heats. Trifft die Übernahme auf eine Runde, die sie nicht führen kann, endet sie dort mit Hinweis; die Runden davor bleiben.

Probe gegen die echte API am 2026-12-24 (`wdsf_abfrage uebernahme <gruppe> ergebnisse`): Cluj Napoca (Gruppe 8643), 9 Wettbewerbe, 39 Runden, darunter World Open mit Kreuzrunden, gesetzten Paaren und absoluter Wertung in Halbfinale und Finale; 4 Runden weichen vom Rundenplan ab (die Chairperson ließ mehr Paare weiter als die Tabelle). Nachgerechnet 332 von 332 Plätzen wie bei der WDSF. World Open Standard 2016 mit Redance (Wettbewerb 49370, `uebernahme wettbewerb <nummer>`): 6 Runden, 58 von 58 Plätzen. Grand Slam Stuttgart 2019 (53997) mit Freilosen für Runde 2 und 3 und absoluter Wertung ab dem Viertelfinale: 7 Runden, 220 von 220 Plätzen. Formations-WM Bremen (Gruppe 8891): 3 Runden absolute Wertung, 14 von 14 Plätzen wie bei der WDSF.

### Disziplinen (Stand 2026-12-29)

`wdsfArtDesWettbewerbs`, `wdsfFormUndGruppe`, `wdsfTurnierart`, `wdsfEinzeltanz` in `wdsf/wdsfimport.cpp`. Übernommen wird jeder Wettbewerb mit einer Disziplin; nur abgesagte bleiben außen vor.

| Disziplin bei der WDSF | Im Programm |
|---|---|
| `STANDARD`, `LATIN`, `TEN DANCE` | Turnierart Standard, Latein, Kombination mit ihren Tänzen |
| `SOLO …` | Solo weiblich oder männlich, wenn der Name „Female“ oder „Male“ nennt; sonst Einzel mit Hinweis |
| `PD …` (Professional Division), `RISING STAR …` | Einzel mit den Turnierformen und Altersgruppen der PD („WDSF PD WM“, „PD Adult“) bzw. „WDSF Open Rising Stars“ |
| Synchro, Choreographic, ShowDance, Team Match, Caribbean, Stage, Hip Hop, Folklore, Street, Smooth (Fassung 2027) | eigene Wettbewerbsart, wenn Disziplin und Name die Kategorie eindeutig nennen („Duo Female“, „Small Team“). Übersicht: `docs/wettbewerbsarten/wdsf-weitere-disziplinen.md` |
| ein einzelner Tanz: `SAMBA`, `CHA CHA CHA`, `RUMBA`, `PASO DOBLE`, `JIVE`, `WALTZ`, `TANGO`, `VIENNESE WALTZ`, `SLOW FOXTROT`, `QUICKSTEP`, auch mit `SOLO` | Turnierart des Tanzes, als Tänze nur dieser eine |
| `FORMATION LATIN`, `FORMATION STANDARD` | Wettbewerbsart Formation |
| alles andere, etwa `MODERN PERFOMING DANCE`, `SALSA` ohne 1 oder 2, und in der Fassung 2026 jede Disziplin außer Paaren und Formation | Turnierart mit dem Namen der Disziplin, ein Tanz dieses Namens, Hinweis im Bericht. In der Fassung 2027 beginnt das Turnier erst, wenn Wettbewerbs- und Turnierart gewählt sind |

Teams der Bühnendisziplinen nennt die Disziplin nicht; sie stehen in der Altersgruppe (`JUVENILE T`) und im Namen („Small Team“). Sind nur Teams gemeldet oder trägt der Wettbewerb diese Zeichen, wird das Turnier als Formation angelegt, sofern keine eigene Wettbewerbsart passt. Die Zuordnung der neuen Arten beruht auf den Bezeichnungen der Rules und der Veranstaltungen von 2026; gegen Antworten der API für 2027 ist sie nicht erprobt. Das Hochladen hält bei der Darbietung „Vortrag“ weiter an, weil die Schnittstelle dafür keinen Tanz nennt.

Probe 2026-12-24: Athen (8960) 159 von 159 Wettbewerben statt 57; Bachata Shine (65764) vier Runden, Plätze 37 von 37 gleich; Salsa One (68843) zwei Runden, 9 von 9. Grenzen: Die Professional Division wertet mit `onScaleSkating`, das führt das Programm nicht, die Runden bleiben dort weg. Die absolute Wertung der Bühnendisziplinen (Jazz, Show Dance, Modern) kommt mit Noten ins Turnier, das Programm rechnet daraus aber kein Ergebnis.

### Weltrangliste und Sternpaare

Gebaut 2026-12-24: `src/wdsf/wdsfrangliste.cpp` (`wdsfRanglisteZumTurnier`, `wdsfSternpaare`, `uebernimmSternpaare`), Dialog `src/app/wdsfrangliste.*`, Menü Turnier, „WDSF: Weltrangliste und Sternpaare …“.

- Abruf `ranking?ageGroup=…&discipline=…&division=General&date=…` für das gewählte Turnier. Altersgruppe ist die Startgruppe, Disziplin Standard, Latin oder Ten Dance. Startgruppen mit „PD“ fragen `division=Professional` ab, die Altersgruppe dann ohne „PD“. Vorbelegt ist der Erste des Turniermonats (WRL-Regeln § 7, Competition Management 1.13), höchstens der laufende Monat; das Datum lässt sich im Dialog ändern.
- Die Tabelle zeigt die ganze Rangliste mit Platz, Punkten, Paar und Land, daneben Startnummer und Ankreuzfeld „Freilos“ für die Paare, die im Turnier gemeldet sind. Zugeordnet wird über die Kennung des Paares (`coupleId`), sonst über beide MIN.
- Vorschlag: die bestplatzierten startenden Paare bis zur Höchstzahl der Rundentabelle des Regelwerks (`wdsfHoechstensGesetzt`), nur Plätze 1 bis 50. Hat das Turnier schon Freilose, bleiben diese angekreuzt. Für WDSF Open und International Open nennt die Tabelle keine Zahl; dort kreuzt die Turnierleitung von Hand an.
- Übernehmen schreibt `Meldung::weltranglistenplatz` und `Turnier::weltranglisteStand` (neu im Modell und im Speicherformat, additiv) und setzt `Meldung::gesetztFuerRunde` auf 2 bzw. 0. Hat das Turnier schon Runden, bleiben die Freilose stehen und nur die Plätze werden eingetragen. Der Platz erscheint in der Meldeliste als Hinweis am Auswahlfeld für gesetzte Paare.
- Probe 2026-12-24: World Open Standard Cluj (65310), Rangliste Adult Standard vom 2026-11-01 mit 706 Paaren. 41 der 49 startenden Paare stehen darin; die sechs bestplatzierten (Plätze 12, 13, 16, 27, 28, 33) sind genau die sechs, die dort gesetzt waren.
- Nicht gebaut: Freilose für Runde 3 (zweite Stufe der Sternregel), Schwellen nach Meldezahl am Vorabend (6 ab 55, 12 ab 68, 16 ab 150 Meldungen), Sperre gegen das Zurücknehmen veröffentlichter Freilose, Ranglisten für Teams und Solo.

### Bestand herunterladen und Lizenzen prüfen

Gebaut 2026-12-24: `src/wdsf/wdsfbestand.*` (`WdsfBestand`, `WdsfBestandLader`, `pruefeWdsfLizenzen`, `ergaenzeWdsfKennungen`, `WdsfLizenzabruf`), Dialog `src/app/wdsflizenzen.*`, Menü Turnier, „WDSF: Bestand und Lizenzen …“.

- Bestand: `person/export` und `couple/export` liefern in zwei Abrufen alle aktiven Personen mit Lizenzart und Division und alle aktiven Paare mit beiden MIN (2026-12-24: 23 519 Personen, 6 044 Paare, zusammen 13 MB, fünf Sekunden). Abgelegt wird gepackt in einer Datei im Datenordner des Programms (`wdsf/bestand.tzb`, rund 640 KB), eine für alle Veranstaltungen.
- Gültigkeit: sieben Tage ab Abruf (`WdsfBestand::gueltigTage`). Der Dialog zeigt „gültig bis“. Ein abgelaufener Bestand sperrt die Prüfung ohne Internet, bis er neu geholt ist; die Suche bleibt möglich.
- Prüfung ohne Internet: für alle WDSF-Turniere der Veranstaltung jedes Paar, jeder Solist, jeder Wertungsrichter, die Chairperson und jeder DJ (`Rollen::musikIds`). Die MIN der Offiziellen kommt aus dem Feld WDSF-ID, ersatzweise aus der DTV-ID (ältere Dateien). Fehler: MIN fehlt, Person steht nicht im Bestand (keine aktive Lizenz), keine Lizenz der verlangten Art (Athlete, Adjudicator, Chairperson, DJ), die beiden sind nicht als aktives Paar geführt, Paarkennung und MIN passen nicht zusammen. Hinweise: Name zur MIN weicht ab, Lizenz nur in einer anderen Division.
- DJ: Bei WDSF-Turnieren braucht er eine WDSF-Lizenz. Wer im Turnier unter Musik/DJ neu gewählt wird, löst sofort eine Warnung aus, wenn die MIN fehlt oder der gültige Bestand keine Lizenz führt (`warneDjLizenz`). Die Lizenzart ist als `DJ` angenommen, wie `task` beim Offiziellen; an echten Daten noch zu prüfen. Ob Grad A oder B reicht, prüft das Programm nicht, der Bestand nennt keinen Grad.
- Starter ohne MIN: Steht genau ein Paar mit beiden Namen im Bestand (Schreibweise, Akzente und Reihenfolge egal), schlägt die Prüfung MIN und Paarkennung vor. „Gefundene MIN und Paarkennungen eintragen“ füllt nur leere Felder.
- Onlineprüfung: `person/{min}` und `couple/{id}` je Person und Paar. Nur dort stehen Status, Ablaufdatum und Sperren für Ranglistenturniere, Meisterschaften und Cups; geprüft wird gegen den Turniertag. Probe Cluj (8643): 414 Personen und 188 Paare, gut drei Minuten.
- Suche im Bestand nach Name, MIN oder Paarkennung, ohne Internet.
- Stammdaten (2026-12-26): Wertungsrichter und Turnierleitung zeigen die Spalte „Lizenzen (WDSF)“, dazu die Personalplanung in ihrer Spalte „Lizenzen“. Abgefragt wird mit `person/{min}` (`WdsfMinPruefer`, `WdsfLizenzspalte`):
  - von selbst, sobald eine WDSF-ID eingetragen und das Feld verlassen ist, und nach der Antwort der ESV zu einer DTV-ID, wenn die Person danach eine MIN hat;
  - für die ganze Liste mit „Lizenzen aus der WDSF“ und im Hintergrund, wenn eine Veranstaltung frisch aus der WDSF-Datenbank angelegt ist;
  - Ganze Liste, Bestand zuerst (2026-12-26): Ab zwei Personen sortiert der Bestand vor. Fehlt er oder ist er älter als sieben Tage, wird er einmal geladen (`WdsfMinPruefer::sorgeFuerBestand`). Online gefragt wird nur, wer darin eine andere Lizenz als Athlete hat, wegen Ablauf und Sperren, und wer hier zuletzt eine gültige hatte, aber im Bestand fehlt. Alle anderen stehen ohne Anfrage als „keine aktive Offiziellenlizenz“ da.
  - Preis dafür: Ob die Lizenz abgelaufen oder die MIN der WDSF unbekannt ist, zeigt die ganze Liste nicht mehr, denn der Bestand führt nur Aktive. Ein früherer Onlineabruf, der das wusste, bleibt stehen. Das Eintragen einer MIN fragt weiter immer online.
  - Lässt sich der Bestand nicht laden, fragt das Programm wie früher jede Person einzeln.
  - beim Starter nach dem Eintragen der WDSF-ID, nur als Meldung und ohne Speichern.
  - Ohne Token oder ohne Netz antwortet der gültige Bestand auf dem Rechner (nur Art und Division). Fehlt beides, geschieht beim Eintragen nichts.
  - Name und Nation der WDSF füllen nur leere Felder. Weicht der Nachname ab, steht es in der Meldung. Umlaute und ß zählen nicht als Abweichung: „Müller“, „Mueller“ und „Muller“ sind gleich, auch in der Lizenzprüfung, bei den Vorschlägen für Paare und in der Suche.
  - Gespeichert an der Person (`wdsfLizenzen`: MIN, Lizenzen mit Status, Ablauf und Sperren, Tag des Abrufs), additiv in der Datei. Der Stand gilt nur für die MIN, zu der er geholt wurde. Beim Öffnen wird nicht abgefragt.
  - Athletenlizenzen zählen bei Wertungsrichtern und Turnierleitung nicht (2026-12-26): Sie werden weder angezeigt noch gemeldet, gespeichert bleiben sie. Wer nur solche hat, steht als „keine aktive Offiziellenlizenz“ da, ohne Farbe. Beim Starter bleibt die Athletenlizenz maßgeblich.
  - Rot ist „unbekannt“ oder eine Lizenz als Offizieller, die am letzten Tag der Veranstaltung nicht mehr gilt, aber nur, wenn sie ein WDSF-Turnier hat. Antwortet der Bestand auf dem Rechner, fällt eine abgelaufene nicht auf: Er führt nur aktive. Ob die Lizenz zur Aufgabe passt, beurteilen weiterhin die Lizenzprüfung und die Personalplanung; diese nimmt den gespeicherten Stand bis sieben Tage nach dem Abruf, sofern kein neuerer Bestand da ist.
- Probe 2026-12-24 mit `wdsf_abfrage bestand <datei>` und `wdsf_abfrage lizenzen 8643 <datei>|online`: 446 Starter und Offizielle geprüft. Ohne Internet ein Paar mit Fehler (Herr nicht mehr im Bestand), online derselbe Fall mit Grund (Lizenz „Expired“ seit 2026-11-01, Paar „Retired“) und zusätzlich eine Sperre für Meisterschaften.
- Nicht gebaut: Formationen (der Bestand führt keine Teams), Prüfung von Altersgruppe und Staatsangehörigkeit, Beisitzer und Auswerter, Lizenzgrad der Wertungsrichter.

### Ergebnisse hochladen

Stand 2026-12-28: freigeschaltet, Menü Turnier, „WDSF: Ergebnisse hochladen …“ (Entscheidung des Nutzers). Gesperrt ist das Senden ohne Programmlizenz mit dem Modul WDSF und in Testveranstaltungen (`testmodus.md`); dazu kommen Hindernisse, bei denen der Schnittstelle Angaben fehlen (unten).

Gebaut 2026-12-25: `src/wdsf/wdsfupload.*` (`planeWdsfUpload`, `WdsfHochlader`), Dialog `src/app/wdsfhochladen.*`, Menü Turnier, „WDSF: Ergebnisse hochladen …“ für das gewählte Turnier. **Erprobt nur gegen den Nachbau (`wdsfattrappe`), noch nie gegen die echte API.**

Schreibende Aufrufe im Client:

| Aufruf in `WdsfClient` | Anfrage | Oberfläche |
|---|---|---|
| `aendereTeilnehmer` | `PUT participant/{id}`, `participant.couple\|team\|single+json` | „Ergebnisse hochladen“ |
| `sendeTeilnehmer` | `POST participant`, dieselben Medientypen | keine |
| `meldeOffiziellen` | `POST official`, `official+json` | „Offizielle hochladen“ |
| `setzeWettbewerbStatus` | `PUT competition/{id}`, `competition+json` | keine |

- Schalter `setzeSchreibenErlaubt`, Voreinstellung aus. Ohne ihn antwortet jeder dieser Aufrufe mit `SchreibenGesperrt` und sendet nichts. Ein anderes Token oder eine andere Adresse schaltet ihn ab; Abschalten stoppt auch wartende Aufträge. Der Dialog schaltet ihn nur für die Dauer eines Laufs ein.
- Fachliche Ablehnungen (409, 415) kommen als `Abgewiesen` mit der `messageId`, fehlende Rechte als `Verboten`. Bei einem Netzfehler ist offen, ob die Daten angekommen sind, und der Satz sagt das. Von selbst wiederholt wird nur nach 429. `PUT` lässt sich gefahrlos wiederholen, `POST` nicht.
- `competitionId` geht bei jeder Änderung mit: Gehört der Teilnehmer zu einem anderen Wettbewerb, weist die WDSF sie ab (1003).

Kennungen: Die Wertungen nennen die Kennung des Offiziellen im Wettbewerb, die Änderung die des Teilnehmers. `uebernimmWdsfWettbewerb` hält beide am Turnier fest (`Meldung::wdsfTeilnehmer`, `Turnier::wdsfZuordnung`; additiv im Speicherformat, nur geschrieben, wenn gesetzt). Vor dem ersten Hochladen müssen also Offizielle und Startliste übernommen sein, auch bei Turnieren aus älteren Dateien. `wdsfZuordnung.wettbewerb` hält fest, wozu die Kennungen gehören; passt die WDSF-Nummer des Turniers nicht mehr dazu, ist das Hochladen gesperrt. Beim Duplizieren eines Turniers fallen sie weg.

Was gesendet wird: je gemeldetem Teilnehmer eine Änderung mit Startnummer, Status, Platz und Runden, in der Abbildung aus „Ergebnisse übernehmen“, nur umgekehrt.

- Runden von vorn, so weit sie im Programm vollständig gewertet sind; eine angefangene geht nicht mit. General Look entfällt, eine Redance geht erst mit, wenn die Runde danach angelegt ist.
- Einen Platz bekommt, wer ausgeschieden ist, nach der gewerteten Endrunde alle. Sonst wird „0“ gesendet, das löscht einen früheren Platz.
- Status: in einer Runde oder mit Freilos → Present; disqualifiziert → Disqualified; vor dem ersten Tanz der ersten Runde nicht angetreten oder als fehlend vermerkt → Excused bzw. Noshow; abgemeldet → Withdrawn. Wer aufgibt oder sich verletzt, auch schon im ersten Tanz, war angetreten und bleibt Present mit Platz und Runden (seit 2027-01-02, R5-WS-1). Außer bei Present gehen weder Platz noch Runden mit, weil die WDSF sie bei jedem anderen Status löscht.
- Hindernisse sperren den ganzen Lauf, damit kein halber Stand entsteht: keine WDSF-Nummer, fehlende oder fremde Kennungen, kombiniertes Turnier, nur Kreuzsummen erfasst, Tanz ohne Namen bei der WDSF, mehr als eine Endrunde, mehr als neun Runden davor, Abzüge ohne zugeordnete Chairperson, noch keine fertige Runde.
- Gesendet wird ein Teilnehmer nach dem anderen. Lehnt die WDSF einen ab, geht es mit dem nächsten weiter, und der Bericht nennt ihn. Bei Token, Rechten, Netz, Serverfehler, abgeschlossenem Wettbewerb (3002, 3003) und fehlender Auswerterlizenz (9500 bis 9503) endet der Lauf.
- Startnummern (seit 2026-12-31): Vor dem ersten Senden holt das Programm die Startliste der WDSF (`GET participant`) und vergleicht die Nummern (`pruefeStartnummern`), denn eine vergebene Nummer lehnt sie ab (1014).
  - Sind Nummern nur verschoben, sendet es in einer Reihenfolge, in der jede Nummer schon frei ist.
  - Bei getauschten Nummern oder solchen fremder Teilnehmer geht nichts hinaus. Der Dialog nennt die Nummern und den Weg: hier und bei der WDSF in Übereinstimmung bringen, Dialog neu öffnen. Die übrigen Einträge gehen nach neuer Bestätigung hinaus.
  - Zwischennummern setzt das Programm nicht. Ob die echte WDSF einen Tausch anders behandelt als der Nachbau, ist ungeklärt.
  - Lässt sich die Startliste nicht holen, wird nichts gesendet.
  - Führt die WDSF Teilnehmer als Registered, Present oder mit Platz, die in der Meldung fehlen, nennt der Dialog sie nach dem Lauf (`nurBeiDerWdsf`, seit 2027-01-01). Das Hochladen gilt dann als unvollständig, denn nach den Statusregeln der WDSF lässt sich ein Wettbewerb mit offenen Teilnehmern nicht abschließen (im Nachbau Fehler 3012).
- Nach vollständigem Hochladen merkt das Turnier einen Abdruck (`ergebnisAbdruck`). Darin steht alles, was in die Meldung eingeht; ändert sich davon etwas, erinnert die Abschlussliste ans erneute Hochladen. Wer `planeWdsfUpload` um eine Angabe erweitert, nimmt sie dort auf.
- Der Wettbewerb selbst wird nicht verändert, insbesondere nicht abgeschlossen: „Closed“ ist bei der WDSF endgültig.
- Der Dialog zeigt Zieladresse und Wettbewerb, Hindernisse, Hinweise und je Teilnehmer eine Zeile. Senden geht erst nach dem Häkchen „Ich habe die Vorschau geprüft …“ und dem Knopf; jeder weitere Lauf braucht ein neues Häkchen. Ohne Programmlizenz mit dem Modul WDSF am Turniertag geht nichts hinaus (seit 2026-12-28, `docs/lizenzschluessel.md`). Am Arbeitsplatz im Netz ist der Eintrag gesperrt.

Annahmen, die Wiki und OpenAPI nicht klären und die ein Versuch gegen die echte API bestätigen muss:

1. `kind` steht in jeder Wertung als erstes Feld. Das OpenAPI-Dokument deutet auf .NET; dort muss das Kennzeichen in der Voreinstellung vorn stehen. Schadet nicht, falls die WDSF es nicht verlangt.
2. Ein Tanz ohne Kreuz geht mit leerer Liste `scores` hinaus statt zu fehlen. Der Typ `nomark` kommt nicht vor.
3. `recalls` und `marksRequested` werden nur bei `onScaleSkating` gesendet; das OpenAPI nennt sie nur dort.
4. Gesetzte Paare bekommen `set: true` von jedem Wertungsrichter für jeden Tanz (`mark`, in Runden nach absoluter Wertung `onScale3`).
5. Abzüge der absoluten Wertung gehen als eigener `onScale3`-Eintrag mit `reduction` und der Kennung der Chairperson.
6. Disqualifizierte: Die WDSF löscht mit dem Status Platz und Wertungen. Wie sie dort trotzdem geführt oder platziert werden, ist unklar.
7. Lift („L“) und Ausfall in der Endrunde kennt die Schnittstelle nicht; gesendet wird der letzte Platz, wie das Programm ihn rechnet. In Kreuzrunden und bei absoluter Wertung fehlen die Wertungen der nicht getanzten Tänze.
8. „Withdrawn“ steht nur in der Wiki, nicht im OpenAPI-Dokument.
9. **Zahl der Wertungsrichter:** Nach Erfahrung aus der Praxis nimmt die WDSF innerhalb eines Turniers keine wechselnde Zahl an. Wiki und OpenAPI sagen dazu nichts; die Fehler 8008 („The number of submitted scores is invalid.“) und 3014 („The adjudicators panel is not valid.“) haben keine beschriebenen Bedingungen. Das Programm hält die Zahl deshalb fest (seit 2026-12-29): Wer ohne Ersatz ausfällt, bleibt gemeldet, auch als Offizieller.
   - Absolute Wertung: Für ihn geht in jedem Tanz der Runde 0 hinaus. Belegt ist, dass 0 „not scored“ heißt und nicht mitzählt (Wiki, Scoring-methods); das Ergebnis ist dasselbe wie im Programm. Beim Übernehmen gilt umgekehrt als ausgefallen, wer in einer Runde nur Nullen hat. Ist der Ausfall hier schon vermerkt, kommt er durch „WDSF aktualisieren“ nicht ins Wertungsgericht zurück (seit 2027-01-01).
   - Kreuzrunden: Ohne Kreuz gibt es keinen Eintrag, bei gesetzten Paaren steht `set: true` auch von ihm.
   - Endrunde nach Plätzen: Seine Plätze fehlen. Ob die WDSF das annimmt, ist offen; einen Wert für „kein Platz“ beschreibt sie nicht.
   - Wer schon vor der ersten gesendeten Runde ausfiel, zählt nicht dazu, die Zahl ist dann von Anfang an kleiner.
10. Ob das Hochladen einen bestimmten Status des Wettbewerbs voraussetzt (etwa InProgress), ist nicht beschrieben. Das Programm setzt und prüft ihn nicht; lehnt die WDSF deshalb ab, steht ihr Grund im Bericht.

Beim Bauen geändert, auch fürs Übernehmen: Eine Runde nach absoluter Wertung richtet sich jetzt nach dem Rundennamen der WDSF (F = Endrunde), auch wenn der Rundenplan des Programms für diese Paarzahl etwas anderes vorsieht. Vorher wurde eine Formations-Endrunde ohne Vorrunde als Vorrunde angelegt.

### Offizielle hochladen

Gebaut 2026-12-29: `src/wdsf/wdsfoffizielle.*` (`planeWdsfOffizielle`, `WdsfOffiziellenmelder`), Dialog `src/app/wdsfoffiziellehochladen.*`, Menü Turnier, „WDSF: Offizielle hochladen …“ für das gewählte Turnier. **Erprobt nur gegen den Nachbau, noch nie gegen die echte API.**

- Beim Öffnen ruft der Dialog Wettbewerb und Offizielle ab und vergleicht. Gemeldet werden nur die Fehlenden, denn `POST` ist nicht wiederholbar. Schlägt der Abruf fehl, bleibt das Senden gesperrt. Nach jedem Lauf wird neu abgerufen.
- Aufgaben: Wertungsgericht samt Ersatz aus den Runden → `Adjudicator` mit Buchstabe, Chairperson → `Chairperson`, Protokoll → `Scrutiny`, Musik → `DJ`. Turnierleiter und Beisitzer haben bei der WDSF keine Entsprechung und gehen nicht mit.
- Erkannt wird an MIN und Aufgabe („Chairman“ gilt als „Chairperson“), ohne MIN an der Kennung vom letzten Abruf.
- Nicht gesendet, mit Grund in der Vorschau: wer keine MIN hat, Wertungsrichter ohne Buchstabe, mit mehr als zwei Zeichen oder mit einem im Wettbewerb schon vergebenen Buchstaben. Die übrigen gehen trotzdem hinaus.
- Es wird nur ergänzt. Abweichende Buchstaben und Personen, die nur bei der WDSF stehen, nennt der Dialog, ändert sie aber nicht. Die API kann beides (`PUT` und `DELETE official/{id}`); gebaut ist es nicht.
- Gesperrt bei abgeschlossenem oder abgesagtem Wettbewerb und in Testveranstaltungen. Bestätigung und Programmlizenz wie bei „Ergebnisse hochladen“.
- Die Kennungen kommen nach dem Schließen ans Turnier (`uebernimmWdsfKennungen`), das Hochladen der Ergebnisse kann sie gleich verwenden.
- Laut OpenAPI trägt die WDSF beim ersten `POST official` den Inhaber des Tokens selbst als Auswerter des Wettbewerbs ein. Steht dieselbe Person im Programm unter Protokoll, könnte sie doppelt erscheinen; das klärt erst ein Versuch.
- Bei geheimer Nominierung zeigt die WDSF die Offiziellen erst einen Tag vorher. Ist die Liste früher leer, warnt der Dialog vor doppelten Meldungen.

### Befund gegen die echte API (2026-12-24)

- Token im Kopf `X-WDSF-API-Key` wird angenommen; `Accept: application/json` genügt, der `Content-Type` der Antwort nennt den Medientyp wie erwartet.
- Seiten zählen ab 0. Je Seite gibt es höchstens 100 Einträge, auch wenn mehr verlangt sind. Hinter dem Ende kommt eine leere Liste mit 200, nicht die Meldung 8.
- Länder stehen überall als englischer Name („Germany“, „Romania“), nicht als Kürzel; das Kürzel gibt es nur als `iso2Code` in der Länderliste. Die Zuordnung zu `Verein::nation` läuft also über diese Liste.
- Bezeichner kommen groß geschrieben: Altersgruppe „ADULT“, Disziplin „STANDARD“, Tänze „SLOW FOXTROT“. Die Rangliste nimmt „Adult“, „Standard“ auch in gemischter Schreibweise an.
- Der Einzelabruf eines Wettbewerbs nennt die Art unter `type`, die Liste unter `competitionType`. Beides wird gelesen.
- Teilnehmer: `rank` ist Text („1“, ohne Platz „0“). Vorrunden kommen als `mark` mit `set`, Semifinale und Finale des geprüften World Open als `onScale3` mit einer Komponente je Wertungsrichter und `maxDeviation` 1,5. Jede Wertung trägt einen Link auf den Offiziellen.
- Exporte: 6.044 Paare in 2 s, 23.518 Personen in 27 s.
- Nicht geprüft: Teams und Formationswettbewerbe, `startpruefung`, das Verhalten bei 429.

Probe von der Kommandozeile, Token nur über die Umgebung:

```
WDSF_API_KEY=… build/linux/src/wdsf/wdsf_abfrage pruefen
WDSF_API_KEY=… build/linux/src/wdsf/wdsf_abfrage wettbewerbe 2027-03-01 2027-03-31
WDSF_API_KEY=… build/linux/src/wdsf/wdsf_abfrage offizielle <wettbewerb>
```

### Was fehlt

- Schreibend nur im Client, ohne Oberfläche: Teilnehmer melden, Status des Wettbewerbs setzen. Gar nicht gebaut: Zeitplan, Löschen, Sammel-Ergebnis (`PUT result/{id}`: kennt keinen Status, und Teilfehler wären einzeln zuzuordnen).
- Ein Versuch gegen die echte API steht für alles Schreibende aus. Vorher gehört ein Wettbewerb dafür mit der WDSF abgesprochen; eine Sandbox für v2 beschreibt die Wiki nicht.

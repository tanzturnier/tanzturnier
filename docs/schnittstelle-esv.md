# Schnittstelle zur ESV (Deutscher Tanzsportverband)

Stand der Recherche: Abrufdatum 2026-12-19. Nur öffentliche Dokumentationsseiten gelesen, **keine** API-Endpunkte der ESV aufgerufen.
Alles muss auch von Hand anlegbar bleiben.

**Zuerst lesen:** Was gebaut ist, steht in Abschnitt 9. Abruf und Versand gehen über das Netz, gegen die echte ESV sind sie ungeprüft. Die Abschnitte davor sind Recherche und Zuordnung der Felder.

**Stand 2026-12-29:** Nur noch Fassung 2.0. Was in den Abschnitten 1 bis 8 zu 1.6.2 (Level 1, Prüfsumme) steht, ist Rechercheergebnis und nicht mehr im Programm. Der Kennschlüssel kommt beim Bauen ins Programm (9.2).

**Stand 2026-12-26:** Jazz und Modern/Contemporary heißt hier durchgehend JMC, auch in den Schlüsseln (`FormationJMC`, `JMC`, `TL-JMC`). Die bisher veröffentlichten Fassungen 1.6.2 und 2.0.0-wip schreiben an diesen Stellen noch „JMD“; laut Auftraggeber stellt die nächste Fassung um. Die Schemakopie in `tests/daten/esv/schema/common.json` ist deshalb an diesen Stellen vorweggenommen. Gelesen wird beides, gesendet nur JMC.

Quellen (im Folgenden mit Kürzel):
- [D162] https://tanzsport.github.io/esv-docs/api/1.6.2/api-scrutiny/index.html
- [D200] https://tanzsport.github.io/esv-docs/api/2.0.0-wip/api-scrutiny/index.html
- [SCH] https://tanzsport.github.io/esv-json-schema/ (Unterseiten `schema/definitionen.html`, Bundles `schema-bundles/v1/{veranstaltung,ergebnis-level2,startliste-level2}.json`)

**Stand 2026-12-19, nachgeprüft:** Für die Ergebnis-Schnittstelle gilt Abschnitt 8. Er beruht auf dem Rohtext der Doku und den Schema-Dateien. Wo die Abschnitte 1–7 abweichen, hat Abschnitt 8 Vorrang.

Hinweis zur Zuverlässigkeit (Abschnitte 1–7): Die Quellen wurden über einen Zusammenfassungs-Abruf gelesen (kein Rohtext). Typen/Pflicht stammen für 1.6.2 großteils nicht aus der Doku („nicht angegeben"), sondern nur aus den Schemata (Level 2, Draft-06).

## 1. Zweck, Versionen, Authentifizierung
Quelle: [D162], [D200]

- Zweck: Turnierprogramm ↔ ESV. Lesen: Veranstaltungen, Startlisten, Ranglisten, Funktionäre, Aufstiegstabellen. Schreiben: Ergebnisse, ausgefallene Turniere, Wertungsrichterzettel (PDF, digital).
- Versionen: 0.7, 1.0 … 1.6.0, 1.6.1, **1.6.2** (Doku-Stand 19.05.2015), **2.0.0-wip** (ausdrücklich noch nicht final). URL-Basis in beiden: `/api/v1/…` (Host wird nicht genannt).
- Authentifizierung: HTTP Basic mit den Vereinsportal-Zugangsdaten (nur Verfahren, keine Daten hier).
- Kopfzeilen:

| Header | Inhalt | 1.6.2 | 2.0.0-wip |
|---|---|---|---|
| `Authorization` | `Basic <base64(user:pass)>` | Pflicht | Pflicht |
| `User-Agent` | `Software/Version; Token=<Kennschlüssel>` – Kennschlüssel je Schnittstelle mit Lese-/Schreib-/kein Zugriff | Pflicht | Pflicht |
| `Accept` / `Content-Type` | Media-Type `application/vnd.tanzsport.esv.v1.<ressource>.l1+json` bzw. `.l2+json` | – | ab Level 2 Pflicht, Level 1 optional (`*/*`, `application/json`) |
| `Accept-Encoding` / `Content-Encoding` | gzip, deflate | sollen unterstützt werden | optional |
| `X-DTV-Pruefsumme` | erste 6 Stellen SHA-1 des JSON-Stroms, nur nach Turnierende | optional | **entfernt** (nur noch für Level-1-Tokens gelesen); ersetzt durch `endergebnis: true` |

- Kodierung: JSON (RFC 4627), Zeichen außerhalb BMP als Surrogate Pairs; `"`, `\`, U+0000–U+001F escapen. Zeiten ISO 8601.
- Länderkürzel: 3 Buchstaben (Olympic-Code, sonst ISO-3). Nicht belegte optionale Felder: Einfachtypen/Objekte `null`, Arrays leer.
- Antwortobjekt bei allen Schreibzugriffen: `code` (= HTTP-Code), `fehler`, `detail` (optional).
- Ergebniscodes: 200 OK; 400 ungültig; 403 Login falsch; 404 nicht gefunden; 601 Token abgelehnt; 602 Veranstaltung bereits hochgeladen; 603 Upload nach Frist (zählt zur nächsten Woche); 604 Ergebnis unvollständig; 605 Starter nicht startberechtigt; 606 Datenempfang unvollständig; 610 Sandbox abgelehnt (Live-Turnier-ID benutzt). Neu in 2.0.0: 405 (Ergebnis erst ab Turnierbeginn), 406 (Media-Type nicht unterstützt), 415 (neuere Programmversion nötig).
- Reihenfolge laut Doku: Veranstaltungsliste → Veranstaltungsdetails → Startlisten. Im Live-Modus sind Einzelstarter-Abfragen beliebig oft möglich. Startdaten ab Meldebeginn (ca. 21. des Vormonats-minus-1 laut 2.0.0), finaler Meldestand frühestens am Vortag.

## 2. Endpunkte Version 1.6.2
Quelle: [D162]. Typen/Pflicht dort meist „nicht angegeben"; Ergänzung aus [SCH] (Level 2) in Klammern, wo belegt.

### 2.1 Lesend

| Methode | Pfad | Zweck |
|---|---|---|
| GET | `/api/v1/veranstaltungen` | Veranstaltungen mit Zugriff (Verein: nächste 2 Monate; Landesverband: alle) |
| GET | `/api/v1/turniere/{veranstaltungsId}` | Veranstaltung samt Turnieren (Pfadname `turniere`, nicht `veranstaltung`) |
| GET | `/api/v1/startliste/veranstaltung/{veranstaltungsId}` | Startliste einer Veranstaltung (mit Namen) |
| GET | `/api/v1/startliste/wettbewerbsart/{wettbewerbsart}` | Gesamtstartliste je Wettbewerbsart (Namen NULL, `meldungen` leer, `status` NULL) |
| GET | `/api/v1/ranglisten/{id1},{id2},…` und `/api/v1/ranglisten/{stichtag}/{ids}` | Ranglisten, Stichtag `ttmmjjjj`, sonst letzter Stand |
| GET | `/api/v1/aufstiegstabelle/{wettbewerbsart}/{jahr}` | Aufstiegstabellen, derzeit nur Einzel |
| GET | `/api/v1/funktionaer/{personenId}` | Funktionär/Lizenzträger einzeln |
| GET | `/api/v1/funktionaere` | Gesamtliste Funktionäre (Namen/Titel NULL; Programm löscht Liste nach 7 Tagen) |

**Veranstaltungsliste** (Antwort Array): `id`, `datumVon`, `datumBis`, `ort`, `titel` (optional).

**Veranstaltung**: `id`, `datumVon`, `datumBis`, `turnierstaette{name, anschrift, plz, ort}`, `veranstalter{id, name, ltv?{id,name}}`, `ausrichter{… + kontaktTelefon, kontaktEmail}`, `titel?`, `bemerkungen?` (2.0: `bemerkung`), `wertungsrichter[]?`, `funktionaere[]?` (TL/BS/CHM), `flaechen[{id (eindeutig in Veranstaltung), typ, laenge, breite (m, Komma, Länge ≥ Breite)}]`, `turniere[]`:
- Turnier: `id`, `datumVon`, `datumBis`, Startzeit Plan (Tanzspiegel; Schema: `startzeitPlan`), Startzeit korrigiert (Schema: `startzeitPlanKorrigiert`, null-bar), `titel?`, `veranstalter`, `ausrichter`, `flaechenID`, `wettbewerbsart`, `turnierform`, `startgruppe`, `startklasseLiga`, `turnierart`, `zulassung[]` (WDSF, EU, DTV, LTV-Namen), `wanderpokal` bool, `turnierrang` (Schema: int 1–2), `aufstiegsturnier` bool, Ranglisten-ID?, `wdsfTurnierId?`, `startgebuehr?` (Zahl oder Freitext, EUR), `bemerkungen?`, `wertungsrichter[]?` (Personen-IDs), `turnierleiter?`, `beisitzer?`, `chairman?` (Personen-IDs).

**Startliste** (global): `status` (0 nicht gestartet / 1 nicht final / 2 final), `nachmeldungen[]` (Turnier-IDs), `starter[]`:
- `id` (Starter-ID = tänzerische Einheit), `team?{name, Kapitän, Trainer}` (nur Formation/Small Group/Mannschaft),
- `personen[]{id (DTV-Nr.), titel, vorname, nachname, geschlecht (nur Einzelabruf Veranstaltung, sonst NULL), wdsfMin?, nationalitaet}`,
- `club{id, name, ltv{id,name}}` (bei deutschen Paaren Pflicht), `staat`,
- `meldungen[]{Turnier-ID, meldung (true=Meldung/false=Abmeldung), bestaetigt (Datum), startNr?, startsperre}`,
- `startbuch[]?` (nur Einzel Std/Lat und JMC): `turnierart`, `startgruppe`, Ist-Liga, `startklasse`, Ziel-Startklasse, `punkte{ist,ziel}`, `platzierungen{ist,ziel}`, `regeln{minPunkte, platzierungBis}`, `flags{Laufzettel, Verwarnung Figurenbegrenzung}`.

**Ranglisten** (je Liste): `id`, `stand`, `starter[]{id, rang{rl, dm}, personen[]{id,titel,vorname,nachname}, club, punkte, anzahlTurniere}`.

**Aufstiegstabelle** (Array): `ltv[]`, `minPunkte`, `tabellen[]{startgruppen[], turnierart, kriterien[]{klasse, zielklasse (NULL = kein Aufstieg), punkte, plaetze, bisPlatz, doppelstart}}`.

**Funktionär**: `id`, `wdsfMin?`, `lizenzNr?`, `titel`, `vorname`, `nachname` (Doku-Tippfehler `nachame`), `club`, `staat`, `lizenzen[]` (Lizenz-IDs).

### 2.2 Schreibend

| Methode | Pfad | Zweck |
|---|---|---|
| POST | `/api/v1/ergebnis/{turnierId}` | Ergebnis-Upload (beliebig oft, jeder Upload ersetzt den vorigen vollständig; Starterliste immer komplett inkl. Abwesender; Korrektur bis 4 h nach Turnierende) |
| POST | `/api/v1/ausgefallen/{turnierId}` | Turnier ausgefallen; Body: `vorkommnisse?`; startet 4-h-Frist, echtes Ergebnis danach weiter möglich |
| POST | `/api/v1/wrzettelpdf/{turnierId}` | WR-Zettel als PDF, `multipart/form-data`, beliebig viele `application/pdf`-Teile mit `filename` |
| POST | `/api/v1/wrzetteldigi/{turnierId}/{runde}` | WR-Zettel digital (nur bei echtem Einsatz digitaler Geräte) |

**Ergebnis-Body 1.6.2**
- Übergreifend: `taenze[]` (max. 10), `wr[]{id (Pflicht DTV-WR, NULL Ausländer), vorname, nachname, club{name, ltv}, staat}`, `tl[]` (min. 1), `bs[]` (min. 1), `ch[]?`, `vorkommnisse?`, `beginn`, `ende` (ISO 8601), `ablauf[]{runde, typ}` (NULL bei reinem Startlisten-Upload), `kombiniertMit?`, `zuschauer`.
- `starter[]`: `id` (Pflicht bei DTV-/Grenzverkehrspaaren), `startNr`, `personen[]{id, vorname, nachname, wdsfMin (Pflicht bei WDSF-Paaren)}`, `staat`, `status` (1 teilgenommen / 2 fehlt entschuldigt / 3 fehlt unentschuldigt), `meldungsTyp` (1 regulär / 2 Nachmeldung / 3 Nachmeldung Sieger / 4 Nachmeldung Aufsteiger), `sterne`,
  - `ergebnis` (NULL bei Status 2/3): `platzGesamtVon/Bis`, `platzTurnierVon/Bis`, `punkte`, `platzierungenGesamt`, Punkte gesamt (Prüffelder, Admin-Alarm bei Abweichung), `aufstieg` (0/1/2 = nein/ja/ja per Beschluss), Laufzettel-Flag, `vd` (0 keine / 1 verwarnt / 2 disqualifiziert Schrittbegrenzung / 3 gewöhnliche Disqualifikation),
  - `wertung[]` je Runde: Vorrunde = je WR Array Tänze+1 (Kreuze, letzte Zahl Summe); JS = Summe (Float); Endrunde = je Tanz Array WR+2 (Platz je WR, Platzziffer, Platzziffer-Summe).
- Einmalig: `endrundentabellen` (nur P/FP/JP; vor Turnierende NULL), `skatingtabellen` (nur B/A-Finals; `regel10`, `regel11?`).
- Starter fremder Staaten ohne ID: nur Namen, ggf. Club, Staat.

**WR-Zettel digital**: Array über alle WR (Element NULL, wenn nicht rein digital): `kreuzvorgabeVon/Bis` (bei Finale NULL), `starter[]{startNr, Werte je Tanz (Float oder „L" = Lift, NULL = nicht getanzt), summe}`, Unterschrift (Base64-PNG, 1 Bit, max. 400×200). Formation/JMC: 5 bzw. 4 virtuelle Tänze.

### 2.3 Schlüsselverzeichnis (1.6.2)
- Wettbewerbsarten: Einzel, FormationStdLat, Mannschaft, Solo, SoloMaennlich, SoloWeiblich, Duo, SmallGroup, FormationJMC.
- Turnierformen: DM, DP, DC, RLT, RSRLT, GM, LM, OT, ET, IET, IM, IT, PDT, LT, IMK, MK, RM.
- Startgruppen: KinI, KinII, Kin, JunI, JunII, Jug, Hgr, HgrII, SenI–SenIV, U21, MCI, MCII (Kombinationen wie Jug/Hgr möglich).
- Startklassen/Ligen: BSW, D, C, B, A, S, PD, 1BL, 2BL, RL, OL, LL, VL.
- Turnierarten: Std, Lat, Kmb, JMC, SD-Std, SD-Lat.
- Tänze: LW, TG, WW, SF, QU, SB, CC, RB, PD, JV, STD, LAT, JMC, DF, SA.
- Runden: 1, R, 2–9, F (Redance R; 1. VR = 1A, 2. VR = 1B; Formation FA/FB).
- Wertungstypen: K (Kreuze), M (Mannschaftspunkte), P (Platzwertung), FK/FP (Formation), JK/JP (JMC), JS (Judging System).
- Landesverbände: HATV, HTV, LTVBerlin, LTVBr, LTVBremen, LTVB, LTVS, NTV, SLT, TBW, TMV, TNW, TRP, TSH, TTSV, LTVSA.
- Lizenzen: TL, TL-JMC; WR-D, WR-C, WR-B-Std/Lat, WR-A-Std/Lat, WR-S-Std/Lat, WR-S-RL-…, WR-S-DM-…; WR-F1, WR-F2, WR-F-BL, WR-F-DM; WR-J1, WR-J2, WR-J1-DM, WR-J2-DM.
- Ranglisten-IDs: JunII-Std/Lat, Jug-Std/Lat, Hgr-Std/Lat, Hgr-RS-Std/Lat, SenI-Std, SenII-Std, G55-Std, LS66-Std, Jug/Hgr-SoloM/SoloW/Duo/SG-JMC.

## 3. Unterschiede 2.0.0-wip gegenüber 1.6.2
Quelle: [D200], [SCH]. 2.0.0 ist „work in progress", Details können sich ändern.

- **Levels und Content Negotiation**: Level 1 = kompatibel zu 1.6.2, Level 2 = zusätzliche Felder bei gleichen URLs; Media-Types `…v1.<ressource>.l1|l2+json`; JSON-Schemata (Draft-06) je Endpunkt.
- **Pfade**: `funktionaer/{personenId}/{jahr}` und `funktionaere/{jahr}` (Jahr `JJJJ`, laut Changelog optional, Default aktuelles Jahr; Gesamtliste liefert jetzt auch Namen). Übrige Pfade unverändert.
- **Neue Codes**: 405, 406, 415. `X-DTV-Pruefsumme` entfällt → `endergebnis` (bool) im Ergebnis.
- **Formation/JMC/Gruppen**: nur noch über Level 2 abrufbar (Veranstaltung, Startlisten).
- **Veranstaltung**: Feld heißt `bemerkung` (nicht `bemerkungen`).
- **Startliste Level 2**: `team.trainer`, `team.musikTitel`, `team.kapitaen`; `personen[].startaufstellung`; `aufstellung{min,max,ausland}`; `startbuch` immer gefüllt und mit `wettbewerbsart`; `naechsteStartklasse`, `startliga`; Meldung: `turnierId`, `startNr` (ESV-vergeben, nur Formation/Gruppen). Changelog: Trainer bei Gruppen/Formationen entfernt – Widerspruch zum Schema, unklar.
- **Ergebnis Level 2**: Pflichtfelder jetzt alle vorhanden (null-bar), `additionalProperties:false`; neu `endergebnis`, `moderatoren[]`, `protokoll[]`, `wr[].kuerzel` (max. 3 Zeichen), `ablauf[].platz`, `ablauf[].startreihenfolge`, `ablauf[].kreuzvorgabe{von,bis}`, `stichrunden[]` (Rundenschlüssel **PSR**, **RSR**), `starter[].startgruppe/startklasse/wettbewerbsart` (**korrigiert 2026-12-19:** `ergebnis.punkteGesamt`/`laufzettel` sind nicht neu, sie stehen über `starter-ergebnis` auch im Level-1-Schema), `stichrundenwertung{stichrunde, wertung}`, `stichrundentabellen`. tl/bs/ch: nur erster Eintrag wird verarbeitet.
- **Schlüssel neu**: Tanz JAZZ, Turnierart Jazz, Turnierformen RS/RT/AT, Startgruppen G55/Ls66, Runden 1A/1B/FA/FB/PSR/RSR.
- **WR-Zettel digital Level 2**: zusätzlich `wr{id, vorname, nachname}` je Element.
- Widersprüche in der Quelle: Gesamtstartliste „enthält jetzt alle Namen" (Changelog) vs. „Namen NULL" (Text); `startmeldungen` vs. `meldungen`.

## 4. JSON-Schemata (Level 2, Bundles)
Quelle: [SCH] https://tanzsport.github.io/esv-json-schema/schema/definitionen.html – Schema-URIs `http://schema.tanzsport.de/json/esv/v1/<name>.json` (**korrigiert 2026-12-19**, vorher fälschlich `…/esv/json/v1/…`; belegt durch `$id` in `schema/v1/*.json`) (`common`, `veranstaltungsliste`, `veranstaltung`, `funktionaer`, `funktionaere`, `aufstiegstabellen`, `ranglisten`, `startliste-level1|2`, `ergebnis-level1|2`; Quellen auch auf GitHub `tanzsport/esv-json-schema`). Nicht gelesen: `common.json`, Level-1-Schemata, `ranglisten`, `aufstiegstabellen`, `funktionaer(e)`, `veranstaltungsliste`, `turnierausfall`, `wrzettel-*` (nur aus [D200] bekannt). Seite „Validator" nur als Name vorhanden. Schema-News: Update 18.09.2018 (`stichrunden`, PSR/RSR ergänzt).

Gemeinsam: alle Objekte `additionalProperties:false`; „Pflicht, aber null-bar" ist häufig. Datumsangaben `date-time` (`YYYY-MM-DDTHH:MM:SS` + `Z`/Offset; **korrigiert 2026-12-19:** Zone ist nur in der null-baren Variante `iso8601-date-time-nullable` optional, z. B. `beginn`/`ende` im Ergebnis). Staat: genau 3 Zeichen (IOC).

### Veranstaltung (`veranstaltung.json`)
| Objekt | Felder (Typ, Pflicht) |
|---|---|
| Veranstaltung | `id` int, `datumVon/Bis` date-time, `turnierstaette`, `veranstalter` (null/Obj.), `ausrichter`, `titel` (null/string), `bemerkung` (null/string), `wertungsrichter[]`, `funktionaere[]`, `flaechen[]`, `turniere[]` – alle Pflicht |
| Turnierstaette | `name`, `anschrift`, `plz`, `ort` (string, Pflicht) |
| VeranstalterAusrichter | `id` int, `name` Pflicht; optional `ltv` (null/Landesverband), `kontaktTelefon`, `kontaktEmail` |
| Landesverband | `id` int, `name` Enum (16 LTVs) |
| Lizenzträger | Pflicht: `id` string (DTV-Nr.), `vorname`, `nachname`, `club` (null/Verein), `staat`, `lizenzen[]` (Enum Lizenztypen); optional `wdsfMin` (null/int/string), `lizenzNr`, `titel` |
| Verein | `id` (null/int; null bei Ausland), `name`, `ltv` (null/Landesverband) |
| Fläche | `id` **string**, `typ` string, `laenge`, `breite` number |
| Turnier | Pflicht: `id` int, `datumVon/Bis`, `startzeitPlan` string, `wettbewerbsart`, `turnierform`, `startgruppe`, `startklasseLiga`, `turnierart`, `zulassung[]`, `wanderpokal` bool, `turnierrang` int 1–2, `aufstiegsturnier` bool; optional: `startzeitPlanKorrigiert`, `titel`, `veranstalter`, `ausrichter`, `flaechenId`, `ranglistenId`, `wdsfTurnierId` (null/int), `startgebuehr` (null/number/string), `bemerkungen`, `wertungsrichter[]` (DTV-Nrn.), `turnierleiter`, `beisitzer`, `chairman` (DTV-Nr.) |

Aufzählungen Turnier: wettbewerbsart (9 Werte s. 2.3); turnierform: DM, DP, DC, RLT, RS, GM, LM, OT, ET, IET, IM, IT, PDT, LT, IMK, Mk, RM, AT, RT; startgruppe inkl. G55, Ls66; startklasseLiga: null, BSW … PD, 1BL, 2BL, RL, OL, LL, VL; turnierart: Std, Lat, Kmb, JMC, SD-Std, SD-Lat, Jazz; zulassung: WDSF, EU, DTV + LTV-Namen; ranglistenId: null, "" (ESV liefert leeren String statt null) oder Rangliste.

### Startliste Level 2 (`startliste-level2.json`)
| Objekt | Felder |
|---|---|
| Wurzel | `status` int 0–2, `nachmeldungen[]` int, `starter[]` (alle Pflicht) |
| Starter | `id` int, `team` (null/Team), `personen[]`, `club` (null/Verein), `staat`, `meldungen[]`, `startbuch[]`, `aufstellung` (null/Aufstellung) – alle Pflicht |
| Team | `name`, `kapitaen`, `trainer`, `musikTitel` (letztere null-bar) |
| Person | `id` string, `titel`, `vorname`, `nachname`, `geschlecht` Enum `m`/`w`, `wdsfMin`, `nationalitaet`, `startaufstellung` bool – alle Pflicht |
| Meldung | `turnierId` int, `meldung` bool, `startNr` (null/int), `startsperre` bool Pflicht; `bestaetigt` ZonedDateTime optional |
| Startbuch | `wettbewerbsart`, `turnierart`, `startgruppe`, `startliga` (null/1BL…VL), `startklasse` (null/BSW…PD), `naechsteStartklasse`, `punkte`, `platzierungen` (je null/{ist,ziel} int), `regeln{minPunkte, platzierungBis}` (int/string), `flags{laufzettel, verwarnungSchrittbegrenzung}` (bool/int) |
| Aufstellung | `min`, `max` int, `ausland` (null/int) |

### Ergebnis Level 2 (`ergebnis-level2.json`)
| Objekt | Felder |
|---|---|
| Wurzel (alle 19 Pflicht) | `endergebnis` bool, `taenze[]` (≤10), `wr[]`, `tl[]`, `bs[]` (je min. 1), `ch[]`, `moderatoren[]`, `protokoll[]`, `vorkommnisse` (null/string), `beginn`, `ende` (null/string, Sekunden Pflicht), `ablauf[]`/`stichrunden[]` (null/Rundenablauf), `kombiniertMit` (null/int), `zuschauer` (null/int), `starter[]`, `endrundentabellen`, `skatingtabellen`, `stichrundentabellen` |
| Funktionaer | `kuerzel` 1–3 Zeichen, `id` (null/string), `vorname`, `nachname`, `club` (null/{name null-bar, ltv null/Enum}), `staat` ≤3 |
| Rundenablauf | `runde` Enum (1, 1A, 1B, R, 2–9, F, FA, FB, PSR, RSR), `typ` Enum (K, M, P, FK, FP, JK, JP, JS), `platz` (null/int), `startreihenfolge` (null/int[]), `kreuzvorgabe` (null/{von, bis}) |
| ErgebnisStarter | `id` (null/int), `startNr` (null/int), `personen[]`, `staat`, `status` Enum 1–3 (T/FE/FU), `meldungsTyp` Enum 1–4 (R/NM/NMS/NMA), `sterne`, `startgruppe`, `startklasse` (null/BSW…PD), `wettbewerbsart`, `ergebnis` (null/StarterErgebnis), `wertung[]` (je null / Vorrundenmatrix / Zahl bei JS / Endrundenmatrix; **korrigiert 2026-12-19:** Stichrundenwertung ist kein `wertung`-Element, sondern nur das eigene Feld), `stichrundenwertung` (null/{stichrunde int 0-basiert, wertung}) |
| ErgebnisPerson | `id` (null/string), `vorname`, `nachname`, `wdsfMin` (null/string/int) |
| StarterErgebnis | `platzGesamtVon/Bis` int, `platzTurnierVon` (null/int), `platzTurnierBis` (optional), `punkte`, `platzierungenGesamt`, `punkteGesamt` (null/int), `aufstieg` Enum 0/1/2 (KEIN/REGULAER/BESCHLUSS), `laufzettel` bool, `vd` Enum 0–3 (OHNE/VSB/DSB/DSQ) |
| Tabellenzelle | `anzahl` int, `summe` (null/int); Schachtelung Tabelle → Tänze → Starter → Plätze → Zelle |
| SkatingTabelle | `regel10`, `regel11` (null/…), letztes Element je Zeile = Platz |

Schemabekannte Unstimmigkeiten: `wdsfMin` String-oder-Zahl („FIXME"), `platzTurnierBis` nicht in Pflichtliste, Beispiel nutzt `startersperre`, ranglistenId mit leerem String.

## 5. Abbildung auf unser Datenmodell

> Teilweise überholt (2026-12-19): Inzwischen hat das Modell `Turnierablauf::beginn/ende/zuschauer/vorkommnisse`. Die aktuelle Zuordnung für das Ergebnis steht in Abschnitt 8.3/8.4, der Modellbedarf in 8.9.
Quelle: `src/kern/modell.h` (nur gelesen; wird gerade umgebaut – Stand beim Lesen, ggf. veraltet).

Legende: ✔ vorhanden, ~ teilweise, ✘ fehlt.

### Veranstaltung / Turnier
| ESV-Feld | Unser Feld | Status |
|---|---|---|
| Veranstaltung.id | – | ✘ (nur Index; Portal-ID aufnehmen) |
| datumVon / datumBis | `Veranstaltung::datumVon/datumBis` (ISO-Datum) | ✔ (ESV: date-time) |
| titel | `Veranstaltung::titel` | ✔ |
| bemerkung(en) | – | ✘ |
| turnierstaette (name, anschrift, plz, ort) | `Turnierstaette` | ✔ |
| veranstalter / ausrichter (id, name, ltv) | `Verein` (name, ltv, nation) | ~ (keine ID; Kontakt Telefon/E-Mail fehlt) |
| flaechen (id string, typ, laenge, breite) | `Flaeche` (id int, kuerzel, belag, laenge, breite, halle) | ~ (ESV-ID ist String → `kuerzel`? klären) |
| wertungsrichter / funktionaere (Lizenzträger) | `Wertungsrichter`, `Funktionaer` | ~ (Name ungetrennt; ESV: vorname/nachname/titel, lizenzen[], wdsfMin, lizenzNr, staat fehlen) |
| Turnier.id | `Turnier::id` (lokal); Portal-ID | ✘ (Portal-`turnierId` separat nötig) |
| datumVon/Bis, startzeitPlan | `datum`, `uhrzeit` | ~ (kein Ende, keine korrigierte Zeit) |
| titel | `Turnier::titel` | ✔ |
| wettbewerbsart | `wettbewerbsart` (Freitext) | ~ (ESV-Enum, Abbildung nötig) |
| turnierform | `turnierform` | ✔ (Enum-Werte abgleichen) |
| startgruppe | `startgruppe` („Hgr.") | ~ (ESV-Kürzel „Hgr" ohne Punkt) |
| startklasseLiga | `startklasse` | ✔ |
| turnierart | `turnierart` („Standard") | ~ (ESV: Std/Lat/Kmb/JMC/…) |
| zulassung[] | `zulassung` (ein String) | ~ (ESV: Array) |
| wanderpokal, turnierrang, aufstiegsturnier | – | ✘ |
| wdsfTurnierId | `Turnier::wdsfNummer` | ✔ (seit 2026-12-28) |
| startgebuehr | `Turnier::startgeld` | ✔, Freitext nur als Hinweis |
| ranglistenId | `Turnier::esvRanglistenId` | ✔ (seit 2026-12-30, für die Sterne) |
| bemerkungen | – | ✘ |
| flaechenId | `flaecheId` | ✔ |
| wertungsrichter[] / turnierleiter / beisitzer / chairman | `wertungsrichterIds`, `Rollen` (+ `protokollIds`, `musikIds`) | ✔ (Protokoll = ESV Level 2; Moderatoren fehlen) |
| turnierNummer, kuerzel | `turnierNummer`, `kuerzel` | ✔ (kein ESV-Pendant) |

### Starter / Meldung
| ESV-Feld | Unser Feld | Status |
|---|---|---|
| starter.id | `Starter::paarId` (Text) | ~ (lokale `id` int getrennt, gut; die Paarkennung der WDSF steht seit 2026-12-28 getrennt in `Starter::wdsfKennung`) |
| personen[].id (DTV-Nr.) | `Person::dtvId` | ✔ |
| personen[].vorname/nachname | `Person` | ✔ |
| titel, geschlecht, nationalitaet, startaufstellung | – | ✘ |
| wdsfMin | `Person::wdsfId` | ✔ |
| team (name, kapitaen, trainer, musikTitel) | `Starter::teamname`, `trainer`, `musikthema` (ESV-Datei noch nicht) | ~ |
| aufstellung (min, max, ausland) | – | ✘ |
| club (id, name, ltv{id,name}) | `Verein` (name, ltv, nation) | ~ (keine IDs) |
| staat | `Verein::nation` | ~ (am Verein statt am Starter) |
| meldungen[].turnierId | `Turnier::meldungen` (Zuordnung über Turnier) | ✔ (Portal-Turnier-ID nötig) |
| meldung (bool) | `Meldestatus::Abgemeldet` | ✔ |
| bestaetigt | `Meldung::meldedatum` | ~ (Meldedatum ≠ Bestätigung) |
| startNr | `Meldung::startnummer` | ✔ |
| startsperre | – | ✘ |
| startbuch (Klasse, Punkte, Platzierungen, Regeln, Flags, nächste Klasse, Liga) | – | ✘ |
| ergebnis.status (1/2/3) | `Meldung::anwesenheit` | ✔ |
| meldungsTyp (1–4) | `Meldestatus` (Regulaer/Nachgemeldet) | ~ (Sieger/Aufsteiger fehlen) |
| sterne | `gesetztFuerRunde` | ✔ (Runde 2 = 1 Stern, Runde 3 = 2 Sterne) |

### Ergebnis / Runden
| ESV-Feld | Unser Feld | Status |
|---|---|---|
| taenze | `Turnier::taenze` | ✔ (ESV-Kürzel nötig) |
| ablauf[].runde / typ | `Runde::art` (Vor/Zwischen/Endrunde) | ~ (Schlüssel 1A/1B/F, Typ K/P nötig; Redance, Stichrunde fehlen) |
| ablauf.kreuzvorgabe | `Runde::zuQualifizieren` | ~ |
| ablauf.startreihenfolge | `startfolge()` | ✔ |
| wertung (Kreuze / Plätze je WR und Tanz) | `Runde::wertungen[tanz][starter][wr]` | ✔ |
| wr[].kuerzel | `Wertungsrichter::kennung` | ✔ |
| tl/bs/ch/moderatoren/protokoll | `Rollen` | ~ (Moderatoren fehlen) |
| beginn / ende | – | ✘ |
| vorkommnisse, zuschauer, kombiniertMit | – | ✘ |
| endergebnis | – | ✘ |
| ergebnis.platzGesamt/TurnierVon/Bis, punkte, aufstieg, vd, laufzettel | – (abgeleitet/Auswertung) | ✘ als Daten; berechenbar teils aus `skating.h` |
| endrundentabellen / skatingtabellen | – (Berechnung in `skating.cpp`) | ~ (Ausgabeformat fehlt) |
| digitale WR-Zettel (Unterschrift, Float/„L") | `Eingabeweg::Digital` | ~ |

Aus dem Gesehenen ableitbarer Bedarf: eigene Felder für Portal-IDs (Veranstaltung, Turnier, Starter, Verein, LTV), Person (Titel, Geschlecht, Nation), Startbuch je Starter und Turnierart, Startsperre, Anfang/Ende/Zuschauer/Vorkommnisse, Zulassung als Liste, Rundenschlüssel nach ESV, Funktionäre mit Vor-/Nachname und Lizenzen.

## 6. Mindestablauf (Schrittfolge, nur als Schnittstelle)
### 6.1 Turniere und Starter abrufen
1. Zugang konfigurieren (Benutzer, Passwort, Kennschlüssel; im Programm sicher speichern, nie in Projektdateien).
2. `GET /veranstaltungen` → Liste anzeigen, Nutzer wählt Veranstaltung.
3. `GET /turniere/{id}` → Veranstaltung, Fläche(n), Turniere, WR/Funktionäre anlegen oder abgleichen (Portal-IDs merken).
4. `GET /startliste/veranstaltung/{id}` → Starter, Personen, Vereine, Meldungen je Turnier (Status 0/1/2 beachten, Abmeldungen, Startsperre, Nachmeldungen).
5. Optional: Funktionäre (`/funktionaer…`), Aufstiegstabellen, Ranglisten.
6. Abgleich mit lokalen Daten; Konflikte anzeigen statt überschreiben; manuell angelegte Starter behalten.
7. Offline: Antworten lokal sichern, erneuter Abruf jederzeit.

### 6.2 Ergebnis übermitteln
1. Voraussetzung: Portal-Turnier-ID, `ablauf` und Starterliste vollständig; Sandbox-ID vs. Live-ID beachten (Code 610).
2. Body bauen (siehe 2.2/4): Kopf (taenze, wr, tl, bs, ch, beginn, ende, zuschauer …), alle Starter inkl. Abwesender, Ergebnisse, Wertungen, bei Level 2 `endergebnis`.
3. Zwischenstände ab Turnierbeginn zulässig (jeder Upload ersetzt den vorherigen).
4. Nach Turnierende: vollständiger Upload mit `endergebnis:true` (1.6.2: Prüfsummen-Header).
5. Antwort auswerten (`code`, `fehler`, `detail`), Fehler 601–606 verständlich anzeigen.
6. Korrektur nur bis 4 h nach Turnierende; ausgefallene Turniere über `POST /ausgefallen/{id}`.
7. Optional: WR-Zettel (PDF/digital).

## 7. Offene Fragen

> Teilweise überholt (2026-12-19): `common.json` und die Ergebnis-Schemata Level 1/2 sind jetzt gelesen (Abschnitt 8). Offen für das Ergebnis: siehe 8.7.
- Basis-URL, Sandbox-URL und Kennschlüssel-Vergabe: in der Doku nicht genannt; wer vergibt Token für ein neues Programm?
- Soll Level 1 (1.6.2) oder Level 2 (2.0.0-wip) umgesetzt werden? 2.0 ist noch nicht final; Formation/JMC gibt es nur in Level 2.
- Fehlende Schemata/Quellen: `common.json`, Level-1-Schemata und weitere Level-2-Schemata (Funktionäre, Ranglisten, Aufstiegstabelle, Ausfall, WR-Zettel) nicht gelesen; Datentypen fehlen in 1.6.2 weitgehend.
- Widersprüche in der Doku (Namen in Gesamtstartliste, Trainer bei Gruppen, `bemerkung`/`bemerkungen`, `meldungen`/`startmeldungen`) → bei Umsetzung gegen Schema/Praxis prüfen.
- Dokument nennt Stand 2015–2020; aktuelle ESV-Praxis (z. B. Authentifizierungsverfahren, neue Turnierformen) ungeprüft.
- Zuordnung `Fläche.id` (ESV: String) fachlich klären.
- Wie verhalten sich Rundenschlüssel (1A/1B/FA/FB, Redance, Stichrunden) zu unseren Rundenarten?
- WDSF-Turniere: eigene Anforderungen (Wiki des Nutzers, siehe separate Analyse), `wdsfTurnierId` nur Verweis.
- Datenschutz: Namen/Titel/Geschlecht nur im Einzelabruf bzw. je nach Doku-Stand; lokale Speicherung und Löschfristen (Funktionärsliste 7 Tage) klären.

## 8. Ergebnisdatei (am Original geprüft, 2026-12-19)

Stand: Rohtext der Doku-Seiten und Schema-Dateien selbst gelesen (nicht über Zusammenfassungen), keine ESV-Server angefragt.
Umsetzung: `src/esv/` (Bibliothek `esv`), Tests `tests/tst_esv.cpp`, Schemata und offizielle Fragmente in `tests/daten/esv/` (Apache-2.0, siehe README dort).

Quellen:
- [D162-E] [D162] Abschnitt „Ergebnisse (schreibend)“ mit „Aufruf“ und „Inhalt“, Anhang „Schlüsselverzeichnis“, „Ergebniscodes“ und „API-Responses“.
- [D200-E] [D200] dieselben Abschnitte, dazu „Content Negiotation und Schnittstellen-Level“ und „Änderungshistorie“ (Version 2.0.0, nicht final).
- [S-COMMON] https://github.com/tanzsport/esv-json-schema, `schema/v1/common.json` (Commit 8596590, 2018-12-15), Definitionen `ergebnis-l1`, `ergebnis-l2` und die dort referenzierten.
- [S-ROOT] `schema/v1/ergebnis-level1.json` und `ergebnis-level2.json` (nur `$ref` auf `common.json`).
- [S-BSP] Beispielfragmente `java-model-jackson/src/test/resources/…/jackson/{er,vr-einzelkreuze,vr-summen,stichrunde}.json` und `java-schema/src/test/resources/…/v1/common-ergebnis-*-valid.json`.
- [S-DESER] `java-model-jackson/…/jackson/WertungModelDeserializer.java`: So unterscheidet die Gegenseite die Wertungsarten.
  - Letztes Element eine Zahl: Kreuzwertung.
  - Sonst: Platzwertung.
  - Nur eine Zahl: JS-Wertung.

### 8.1 Aufruf

| | 1.6.2 [D162-E] | 2.0.0-wip [D200-E] |
|---|---|---|
| Endpunkt | `POST /api/v1/ergebnis/{turnierId}` | gleich |
| Medientyp | nicht genannt | Level 1: `*/*`, `application/json`, `application/vnd.tanzsport.esv.v1.ergebnis.l1+json`; Level 2: `application/vnd.tanzsport.esv.v1.ergebnis.l2+json` (Content-Type ab Level 2 Pflicht) |
| Schema | – | `http://schema.tanzsport.de/json/esv/v1/ergebnis-level1.json` bzw. `-level2.json` (draft-06) |
| Endergebnis | Header `X-DTV-Pruefsumme`, „Erst nach Turnierende muss/darf die Prüfsumme enthalten sein“ | Feld `endergebnis: true`; Header entfernt, wird von der ESV nur noch für Level-1-Tokens gelesen |
| Mehrfach-Upload | ja, jeder ersetzt den vorigen vollständig; Starter-Array immer komplett inkl. Abwesender; Korrektur bis 4 h nach Endergebnis | gleich |

Folgerung, nicht belegt: 1.6.2 entspricht dem Level-1-Schema.
- [D200-E] sagt nur, Level 1 sei die bisherige, kompatible Struktur.
- Für 1.6.2 selbst gibt es kein Schema.

### 8.2 Prüfsumme (nur 1.6.2)

Was belegt ist:
- [D162-E]: „Die Prüfsumme besteht aus den ersten 6 Stellen des SHA-1-Hashs des JSON-Datenstreams.“
- Beispiel aus [D162-E]: `X-DTV-Pruefsumme: ff621b`, also kleingeschriebenes Hex.

Was unklar ist:
- Kanonisierung.
- Ob vor oder nach gzip gerechnet wird.
- Zeichenkodierung.
- Das Beispiel hat keinen Rumpf, lässt sich also nicht nachrechnen.

Umsetzung:
- SHA-1 über genau die gespeicherten Bytes (kompaktes JSON, UTF-8, unkomprimiert).
- Davon die ersten 6 Hex-Zeichen in Kleinbuchstaben.
- Datei und Prüfsumme entstehen zusammen (`Ergebnisdatei::daten`/`pruefsumme`).

Test:
- Nur der Algorithmus ist geprüft (SHA-1-Testvektor „abc“ → `a9993e`).
- Gegen eine Referenz der ESV ist das **nicht geprüft**.

### 8.3 Felder Wurzel

Pflicht laut Schema heißt: Das Feld muss vorhanden sein, oft mit `null` als Wert. L1/L2 = Level 1/Level 2. Quelle: [S-COMMON], Text aus [D162-E]/[D200-E].

| Feld | Typ (Schema) | L1 | L2 | Doku-Text | Unser Modell (`src/esv/ergebnis.cpp`) |
|---|---|---|---|---|---|
| `endergebnis` | boolean | – | Pflicht | ab Level 2 | Option, sonst `turnierstand()` = abgeschlossen |
| `taenze` | Enum `tanz`[], max. 10 | Pflicht | Pflicht | LW … SA | `Turnier::taenze` über `tanzKuerzel()` |
| `wr` | Funktionär[], min. 1 | Pflicht | Pflicht | ID Pflicht für DTV-WR, Ausländer NULL | `Turnier::wertungsrichterIds` → `Wertungsrichter` |
| `tl`, `bs` | Funktionär[], min. 1 | Pflicht | Pflicht | ID Pflicht (Ausnahmen bei der ESV); L2: nur erster Eintrag verarbeitet | `Rollen::turnierleiterId`, `beisitzerIds` |
| `ch` | Funktionär[] | Pflicht | Pflicht | optional | `Rollen::chairmanId` |
| `moderatoren` | Funktionär[] | – | Pflicht | ID nicht verpflichtend | immer `[]` (Modellbedarf) |
| `protokoll` | Funktionär[] | – | Pflicht | ID nicht verpflichtend | `Rollen::protokollIds`; Musik/DJ kennt die ESV nicht |
| `vorkommnisse` | null/string | Pflicht | Pflicht | optional | `Turnierablauf::vorkommnisse`, dazu Disqualifikationen und je Zeile die Entscheidungen und Vermerke des Turnierberichts (Schnitt, Entscheidung, Korrektur, Ausfall, Nachrücken, Wertungsgericht, Turnierleitung …; TSO C 16.3.2). Nicht dabei: Vermerke zur Bedienung (Testmodus, Regelstand, Assistent, Sterne, Aufstellung) und der gewöhnliche Abschluss |
| `beginn`, `ende` | null/ISO 8601 (Sekunden Pflicht, Zone optional) | Pflicht | Pflicht | Beginn-/Endzeit | `Turnierablauf::beginn/ende` (`HH:MM` → `:00` ergänzt) |
| `ablauf` | null/Rundenablauf[] | Pflicht | Pflicht | NULL nur bei reiner Startliste | `Turnier::runden` |
| `stichrunden` | null/Rundenablauf[] | – | Pflicht | nur PSR/RSR, Gruppen/Formation | Formation und Gruppen: PSR (8.12); sonst `null` (8.7) |
| `kombiniertMit` | null/int | Pflicht | Pflicht | optional | kombiniertes Turnier (seit 2026-12-21): ESV-ID (`turnierNummer`) des anderen Turniers; sonst `null` (AP1.23) |
| `zuschauer` | null/int | Pflicht | Pflicht | Zuschauerzahl | `Turnierablauf::zuschauer` (0 → null) |
| `starter` | Starter[] | Pflicht | Pflicht | alle inkl. Abwesender | Meldungen des Turniers |
| `endrundentabellen` | null/Tabelle[] | Pflicht | Pflicht | nur P/FP/JP; vor Turnierende NULL; 1.6.2 zusätzlich „nur bei B/A-Finals relevant“ | eigene Ausrechnung, gegen `werteTanz()` geprüft |
| `skatingtabellen` | null/Skatingtabelle[] (Element **nicht** null-bar) | Pflicht | Pflicht | vor Turnierende leeres Array; ohne Skating Element NULL | `[]`, wenn Regel 10/11 nicht nötig (siehe 8.7) |
| `stichrundentabellen` | null/Tabelle[] | – | Pflicht | NULL ohne Stichrunden | wie `stichrunden` |

Funktionär (`ergebnis-funktionaer-l1/-l2`):
- `kuerzel`: nur L2, 1–3 Zeichen. Laut Doku für WR eindeutig, alphanumerisch.
- `id`: null oder string.
- `vorname`, `nachname`: string.
- `club`: null oder `{name: null/string, ltv: null/LTV-Enum}`.
- `staat`: string, höchstens 3 Zeichen.
- Alle Felder Pflicht, `additionalProperties:false`.
- Unsere Zuordnung:
  - WR-Kürzel = `Wertungsrichter::kennung`.
  - TL/BS/CH/PR-Kürzel = `TL`, `BS`/`BS1…`, `CH`, `PR` (Annahme).
  - Der Name ist im Modell nur ein Feld. Letztes Wort = Nachname (Modellbedarf: getrennte Felder).

Rundenablauf (`ergebnis-rundenablauf-l1/-l2`):
- `runde`, Enum `rundentyp`:
  - Die Werte `1, 2 … 9` sind **Zahlen**.
  - `"1A", "1B", "R", "F", "FA", "FB", "PSR", "RSR"` sind Zeichenketten.
  - Doku 2.0: PSR/RSR nur in `stichrunden`.
- `typ`: K, M, P, FK, FP, JK, JP, JS.
- Nur L2:
  - `platz`: nur PSR/RSR, sonst null.
  - `startreihenfolge`: nur Gruppen/Formation und JMC-Einzel.
  - `kreuzvorgabe`: `{von, bis}` bei K/FK/JK, sonst null.
- Unsere Zuordnung:
  - Kreuzrunden zählen 1, 2, …; die Endrunde ist `"F"`.
  - `kreuzvorgabe` = `Runde::zuQualifizieren` als von = bis (Annahme).
  - `startreihenfolge` = Startnummern in ausgeloster Folge, nur Gruppen, Formationen und JMC-Einzel (Annahme: Startnummern).

Starter (`ergebnis-starter-l1/-l2`), alle Felder Pflicht:

| Feld | Typ | Doku | Modell |
|---|---|---|---|
| `id` | null/int | Pflicht bei DTV-/Grenzverkehrspaaren | `Starter::paarId` als Zahl |
| `startNr` | null/int | | `Meldung::startnummer` |
| `personen[]` | `{id null/string, vorname, nachname, wdsfMin null/string/int}` | ID Pflicht bei DTV-Paaren | `Person::dtvId`, `wdsfId` |
| `staat` | string, genau 3 Zeichen | | `Verein::nation` |
| `status` | 1 T / 2 FE / 3 FU | | `Meldung::anwesenheit`; offen + in einer Runde → 1; abgemeldet → 2 (Annahme) |
| `meldungsTyp` | 1 R / 2 NM / 3 NMS / 4 NMA | | `Meldestatus` (nur 1/2) |
| `sterne` | null/int | gesetzte Paare | `Meldung::gesetztFuerRunde`: Runde 2 → 1, Runde 3 → 2, sonst `null` |
| `startgruppe`, `startklasse` (L2) | Enum/null | ursprüngliche Werte des **Starters** laut Startliste | eigene Einstufung laut Startbuch zur Turnierart (z. B. Doppelstart, seit 2026-12-21), je Wert nur, wenn ESV-Schlüssel; sonst vom Turnier übernommen, wenn eindeutig (Senioren V: Hinweis) |
| `wettbewerbsart` (L2) | Enum/null | nur JMC-Einzel | nur bei Solo*/Duo |
| `ergebnis` | null/Objekt | NULL bei Status 2/3 oder reiner Startliste | `gesamtergebnisImTurnier()` |
| `wertung` | null/Array je Runde | nicht getanzte Runde null, Runden nach Ausscheiden weglassen, nicht getanzter Tanz null | `Runde::wertungen`, `effektiveKreuze`, `werteEndrundeImTurnier` |
| `stichrundenwertung` (L2) | null/`{stichrunde (0-basiert), wertung}` | | `null` |

`ergebnis` (`starter-ergebnis`, gleich in L1 und L2):

| Feld | Typ | Pflicht im Schema | Wert bei uns |
|---|---|---|---|
| `platzGesamtVon`, `platzGesamtBis` | int | ja | `Platzbereich` |
| `platzTurnierVon` | null/int | ja | kombiniertes Turnier: Platz im Teilergebnis nach F I 7.1.10 (seit 2026-12-21); sonst `null` (Anhang 5 offen) |
| `platzTurnierBis` | null/int | nein | wie `platzTurnierVon` |
| `punkte` | null/int | ja | `null` (rechnet die ESV) |
| `platzierungenGesamt` | null/int | ja | `null` |
| `punkteGesamt` | null/int | ja | `null` |
| `aufstieg` | 0 KEIN / 1 REGULAER / 2 BESCHLUSS | ja | `2` bei erfasstem und weiterhin zulässigem Aufstieg durch Beschluss (`Meldung::beschluss`, `kern/beschluss.h`, TSO F I 7.2.4 bzw. Solo/Synchro Duo F III 76.2.4; 2026 F I 7.2.3 / F III 76.2.3), sonst `0`; `1` nie (rechnet die ESV, E 8.3.1; siehe 8.7) |
| `laufzettel` | boolean | ja | `false` |
| `vd` | 0 OHNE / 1 VSB / 2 DSB / 3 DSQ | ja | `3` bei Disqualifikation, sonst `0` |

Wertungsformen ([D162-E]/[D200-E], [S-BSP]):
- Kreuzrunde: `[[Tanz1 … TanzN, Summe WR] je WR …, Gesamtsumme]`.
  - Die Tänze laufen über alle Tänze des Turniers; nicht getanzt oder ab Ausfall ist `null`.
  - Bei Kreuzsummen-Eingabe ohne Einzelkreuze sind die Tänze `null`.
  - Laut Beispiel `vr-summen.json` gehört dann je WR eine Summe dazu. Sie kommt vom Summenzettel (`Runde::zettelsummen`, seit 2027-01-01). Ist nur die Summe je Paar erfasst, wird sie `null`, mit Hinweis. Auch wer mitten in der Runde ausfiel, steht dort mit `null`; seine Summe zählt in der Gesamtsumme nicht mit.
- Endrunde: je Tanz `[WR1 … WRn, Platzziffer, Platzziffer-Summe]`.
  - Die Summe ist laufend (Beispiel `er.json`: 1, 3, 6).
- Endrundentabelle: `[Tanz][Starter][Spalte] = {anzahl, summe}`.
  - `null`, sobald die Ausrechnung des Starters in einer früheren Spalte endete.
  - `summe` nur, wo sie gebraucht wurde.
  - Zeilen in der Reihenfolge des Starter-Arrays (Doku 2.0).
- Skatingtabelle: `{regel10, regel11}`, je Starter `[[Zellen je Platz], Platz oder null]` (Beispiel `common-ergebnis-skatingtabelle-valid.json`).

### 8.4 Zuordnung unserer Begriffe (eine Stelle: `src/esv/zuordnung.cpp`)

| Unser Begriff | ESV |
|---|---|
| Tänze „Langsamer Walzer, Tango, Wiener Walzer, Slowfox, Quickstep, Samba, Cha-Cha-Cha, Rumba, Paso Doble, Jive“ | LW, TG, WW, SF, QU, SB, CC, RB, PD, JV |
| Rundenart Vorrunde/Zwischenrunde (n-te Kreuzrunde) | `n` (Zahl 1–9), Typ K (Einzel), FK (Formation Std/Lat), JK (JMC) |
| Rundenart Endrunde | `"F"`, Typ P / FP / JP; Großes und Kleines Finale `"FA"`, `"FB"` (8.12) |
| Tanz „Vortrag“ nach Turnierart Standard, Latein, JMC, Jazz | STD, LAT, JMC, JAZZ |
| Anwesenheit Anwesend / FehltEntschuldigt / FehltUnentschuldigt | status 1 / 2 / 3 |
| Meldestatus Regulär / Nachgemeldet | meldungsTyp 1 / 2 |
| Ausfallart Disqualifikation | vd 3 und `platzGesamt` = Position (siehe 8.7) |
| Ausfallart NichtAngetreten/Aufgabe/Verletzung | kein eigener Wert; Kreuzrunde: Tänze ab Ausfall `null`; Endrunde: schlechteste Wertung wie gerechnet |
| Startgruppe „Hgr.“, „Hgr. II“, „Sen. I“ … | Hgr, HgrII, SenI … (Punkte/Leerzeichen entfernt) |
| Wettbewerbsart leer/„Einzel“/„Paar“ | Einzel |
| „Formation“ mit Turnierart Standard oder Latein | FormationStdLat; andere Turnierart oder „Solo-Formation“ → Fehler |
| Landesverband | LTV-Enum, sonst `null` mit Hinweis |

### 8.5 Unterschiede 1.6.2 → 2.0.0-wip (Ergebnis)

Belegt durch [D200-E] (Änderungshistorie und Text) und [S-COMMON]:
- Neue Wurzel-Felder:
  - `endergebnis` ersetzt den Prüfsummen-Header.
  - Dazu `moderatoren`, `protokoll`, `stichrunden`, `stichrundentabellen`.
- Neu je Funktionär: `kuerzel`.
- Neu im Rundenablauf: `platz`, `startreihenfolge`, `kreuzvorgabe`, dazu die Rundentypen PSR/RSR.
- Neu je Starter: `startgruppe`, `startklasse`, `wettbewerbsart`, `stichrundenwertung`.
- Text der Doku:
  - JS gilt für alle Judging-System-Varianten inkl. AJS.
  - `vd` ist kein Flag mehr, sondern ein Wert.
  - In den Tabellen gilt die Reihenfolge der Starter aus dem Starter-Array.
  - Skatingtabellen nur noch bei Wertungstyp P (1.6.2: „B/A-Finals“).
- Neue Ergebniscodes:
  - 405 (erst mit Turnierbeginn) und 415 (neuere Programmversion) stehen in der 2.0-Liste, nicht in der 1.6.2-Liste.
  - 406 steht ausdrücklich in der Änderungshistorie.

### 8.6 Korrekturen an früheren, ungeprüften Angaben dieser Notiz

- Schema-URI: `…/json/esv/v1/…`, nicht `…/esv/json/v1/…` (Abschnitt 4, korrigiert).
- `punkteGesamt` und `laufzettel` sind nicht neu in Level 2. Sie stehen im gemeinsamen `starter-ergebnis`, also auch in Level 1 (Abschnitt 3, korrigiert).
- `stichrundenwertung` ist kein Element von `wertung[]` (Abschnitt 4, korrigiert).
- Pflicht-Zeitzone: Nur in der null-baren Variante darf die Zone fehlen (Abschnitt 4, korrigiert).
- Bestätigt:
  - Prüfsummen-Text.
  - Header-Wegfall in 2.0.
  - Codes 405/406/415.
  - tl/bs/ch nur erster Eintrag (2.0).
  - Rundenschlüssel und Wertungstypen.

### 8.7 Unklar (aus der Doku nicht ableitbar)

- **Platz bei Disqualifikation:**
  - Das Schema verlangt ganze Zahlen in `platzGesamtVon/Bis`.
  - Die TSO (C 19.1) gibt keinen Platz.
  - Übertragen wird die Position der D-Zeile im Gesamtergebnis. Das kann sich mit dem Platz der nächsten Runde überschneiden.
  - Mit Endergebnis ist das ein **Fehler-Befund**, vorher nur ein Hinweis.
- **Kreuze eines disqualifizierten Paares:**
  - Die Tänze ab dem Ausfall stehen als `null` da, also wie „nicht getanzt“.
  - Ob die ESV hier die tatsächlich vergebenen Kreuze erwartet, ist unklar.
- **`aufstieg`, `laufzettel`:**
  - Beide sind nicht null-bar.
  - Ohne Berechnung wird `0`/`false` übertragen.
  - Ausnahme seit 2026-12-20: Aufstieg durch Beschluss (TSO D 5.5.6, F I 7.2.4) → `aufstieg = 2`. Die Zulässigkeit wird beim Schreiben neu geprüft; passt der Beschluss nicht mehr zum Ergebnis (Korrektur, Stichrunde), wird `0` geschrieben, mit Fehler-Befund (Endergebnis) bzw. Hinweis. Beim Deutschland-Cup Hgr A meldet die Datei einen Hinweis, wenn Platz 1–3 ohne Beschluss sind (7.2.4.2).
  - Dass ab 2027 die ESV rechnet, steht nicht in der öffentlichen Doku (Angabe des Nutzers). Wie die ESV `0` dann deutet, ist offen.
- **Stichrunde nach F I 6.5.5 (Einzel):**
  - PSR/RSR sind laut Doku nur für Gruppen/Formation.
  - Wird nicht übertragen, mit Hinweis.
- **`skatingtabellen` ohne Skating:**
  - Doku: Element NULL. Schema: Element nicht null-bar.
  - Gewählt: Element weglassen, also `[]` bei einer Endrunde ohne Regel 10/11.
  - 1.6.2 nennt zusätzlich „nur bei B/A-Finals relevant“, Bedeutung unklar.
- **Skatingtabelle, Spaltenumfang:**
  - Zellen nur dort, wo die Ausrechnung (Spiegel von `kern::werteSumme`) sie betrachtet; `summe` nur bei gleicher Anzahl.
  - Reproduziert das offizielle Beispiel `common-ergebnis-skatingtabelle-valid.json` exakt (Test).
  - Die Regel selbst ist nicht dokumentiert.
  - Bei Regel 11 mit drei oder mehr Paaren nicht gegen ein Beispiel geprüft.
  - Regel-10-`summe` ist bei halben Tanzplätzen keine ganze Zahl; dann `null`, weil das Schema `integer` verlangt.
- **`Veranstaltung::aufstiegBerechnen = true`:** wird für die Datei ignoriert; Punkte und Aufstieg werden nie eingetragen.
- **Abmeldungen und offene Anwesenheit:** im Ergebnis nicht geregelt. Abgemeldet → 2 (Annahme), offen und nicht getanzt → Fehler.
- **Kürzel der Offiziellen** (TL/BS/CH/PR): Format nur „1–3 Zeichen“, Inhalt nicht vorgegeben.
- **`kreuzvorgabe` von/bis:** bei DTV-Einzel von = bis angenommen.
- **`1A`/`1B`** („bei 1. VR / 2. VR“): Bedeutung bei Einzelturnieren unklar, nicht verwendet. Auch nicht beim Diamond Cup, obwohl dort zwei Runden mit allen Paaren getanzt werden: Die Ausschreibung nennt die zweite „1. Zwischenrunde“, gemeldet werden 1, 2, 3 und F (Annahme). Jede Runde trägt ihre eigenen Kreuze, `kreuzvorgabe` ist die Kreuzvorgabe und nicht die Zahl der Weiterkommenden.
- **Prüfsumme:** Kanonisierung, gzip, Kodierung (siehe 8.2).

### 8.8 Grundsätzlich ohne echten Server nicht prüfbar

- ob die ESV die Datei annimmt (604 unvollständig, 605 nicht startberechtigt, Plausibilitäten, „Adminalarm“)
- Prüfsumme gegen die ESV-Berechnung
- Deutung von `null`-Feldern und `aufstieg = 0`
- Fristen (4 h, 603)
- Content Negotiation (406/415)
- Sandbox und Live (610)

### 8.9 Modellbedarf (für `src/kern/modell.h`, nicht von hier geändert)

- `Funktionaer`/`Wertungsrichter`: Vorname, Nachname, Titel getrennt; Kürzel für Offizielle.
- `Starter`: ESV-Starter-ID als Zahl; ursprüngliche Startgruppe/Startklasse/Wettbewerbsart laut Startliste (Startbuch).
- `Meldung`: Meldungstyp Nachmeldung Sieger/Aufsteiger.
- `Turnier`: ESV-Turnier-ID als eigenes Feld (heute `turnierNummer` als Text); Moderatoren. (`kombiniertMit` erledigt 2026-12-21: `Turnier::kombination`, AP1.20/AP1.23.)
- `Runde`: Kreuzsumme je Wertungsrichter bei Eingabeart Kreuzsumme; Redance (`R`).
- Kreuzvorgabe:
  - Heute `zuQualifizieren` = „Kreuze je WR und Tanz“ laut `kern/rundenablauf.h`.
  - Getrennte Werte von/bis fehlen.
- Ausfall: Verwarnung/Disqualifikation Schrittbegrenzung (vd 1/2).
- Ergebnis: Platz eigenes Turnier für Anhang 5 (für kombinierte Turniere erledigt 2026-12-21: `platzTurnierVon/Bis` aus dem Teilergebnis).

### 8.9a Kombiniertes Turnier (seit 2026-12-21, AP1.23)

- Je Ursprungsturnier eine Ergebnisdatei; aufgerufen für das führende oder das Partnerturnier, `erzeugeErgebnis` leitet das Partnerturnier auf das führende um.
- Starter: nur die eigenen (`Meldung::ursprung`), `startgruppe`/`startklasse` des Ursprungsturniers bzw. laut Startbuch.
- `ablauf`, `wr`, `tl`, `bs`, `taenze`: aus dem führenden Turnier.
- `platzGesamtVon/Bis` = gemeinsames Ergebnis, `platzTurnierVon/Bis` = Teilergebnis (F I 7.1.10).
- `endrundentabellen`/`skatingtabellen`: über alle Starter gerechnet, auf die eigenen gekürzt.
- `kombiniertMit` = ESV-ID des anderen Turniers; Fehler, wenn nicht genau ein Partner oder keine Zahl.
- `vorkommnisse`: Vermerk „Kombiniertes Turnier … Genehmigt von …“ angehängt (F I 6.2.7).
- Kein Beispiel in der ESV-Doku; Form angenommen (offen bis zur ersten echten Übertragung).

### 8.10 Aufruf aus der Oberfläche (eingebunden, `src/app/exportdialoge.*`)

Menüpunkt „ESV-Ergebnisdatei speichern …“ im Turnierfenster:
1. `esv::pruefeErgebnis(v, turnierIndex, optionen)` aufrufen. Befunde anzeigen: Fehler rot, Hinweise grau. Bei Fehlern nur „trotzdem speichern“ anbieten.
2. Mit `esv::erzeugeErgebnis(...)` `Ergebnisdatei::daten` unverändert schreiben (`QFile::write`), Dateiname z. B. `ergebnis-<turnierId>.json`.

### 8.11 ESV-Funktionen ↔ Endpunkte ↔ bei uns

Grundlage:
- Funktionen: Vorgabe des Nutzers.
- Endpunkte: [D162]/[D200].

Stand im Programm: Gesendet wird nur mit Lizenzmodul DTV, siehe Abschnitt 9.

| Funktion | ESV-Endpunkt | bei uns |
|---|---|---|
| Ergebnisse hochladen (ggf. inkl. Digi-WR-Zettel) | `POST /api/v1/ergebnis/{turnierId}`, dazu je Runde `POST /api/v1/wrzetteldigi/{turnierId}/{runde}` | Ergebnis: gebaut, als Datei und Versand. Digi-WR-Zettel: nur im Client, der Erzeuger fehlt |
| Ausgefallene Turniere hochladen | `POST /api/v1/ausgefallen/{turnierId}`, Rumpf `{vorkommnisse}` | gebaut, als Datei und Versand (`esv::erzeugeAusfallmeldung`; Schema `turnierausfall.json` öffentlich nicht vorhanden) |
| Startliste hochladen | kein eigener Endpunkt. Laut Doku ist es ein Ergebnis-Upload mit `ablauf: null` und `ergebnis: null` („nur-Startliste“) | Datei: `erzeugeErgebnis` ohne Runden liefert genau das (`ablauf` = null) |
| WR-Zettel (PDF) hochladen | `POST /api/v1/wrzettelpdf/{turnierId}`, `multipart/form-data`, beliebig viele PDF-Teile | nur im Client, kein Dialog |
| Lizenzen von Funktionären prüfen | `GET /api/v1/funktionaer/{personenId}` (2.0: `/{jahr}`), `GET /api/v1/funktionaere` | gebaut („ESV: Lizenzträger suchen …“, 9.8) |
| Turniere aktualisieren/nachladen (Startzeiten, Startgelder, fehlende Turniere) | `GET /api/v1/veranstaltungen`, `GET /api/v1/turniere/{veranstaltungsId}` | gebaut (9.5) |
| Startlisten, Aufstiegstabellen + Lizenzen herunterladen | `GET /api/v1/startliste/veranstaltung/{id}`, `GET /api/v1/aufstiegstabelle/{wettbewerbsart}/{jahr}`, `GET /api/v1/funktionaere` | Startliste gebaut („ESV: Startliste aktualisieren …“); Aufstiegstabelle nur im Client, das Programm nutzt die eigene Datei `regelwerk/dtv-aufstieg.json` |

#### Digitale WR-Zettel und Ergebnis

Laut Doku 1.6.2/2.0.0, Abschnitt „Wertungsrichterzettel digital“:
- Getrennter Upload je Runde: `{runde}` ist der Rundenschlüssel aus `ablauf`.
- Seit 1.0 sind die Zettel aus dem Ergebnisdatensatz herausgenommen (Änderungshistorie: „Ist getrennt zu übertragen“).
- Nur zulässig, wenn tatsächlich digitale Wertungsgeräte eingesetzt wurden.
- Das Array läuft über alle WR, in der Reihenfolge von `wr` im Ergebnis.
  - Das Element ist `null`, wenn ein WR nicht vollständig digital gewertet hat.
  - Je Element: `kreuzvorgabeVon/Bis` (Finale null) und `starter[]{startNr, Wertungen je Tanz (Zahl oder „L“ für Lift, null = nicht getanzt), summe}`.
  - Dazu die Unterschrift als Base64-PNG, 1 Bit, höchstens 400×200 Pixel.
  - Level 2 zusätzlich `wr{id, vorname, nachname}`.
- Formation/JMC: 5 bzw. 4 virtuelle Tänze (Wertungsgebiete).

Zusammenhang mit der Ergebnisdatei:
- Das Ergebnis enthält die ausgewerteten Wertungen, also Kreuze bzw. Plätze nach Lift-Ersatz.
- Der Digi-Zettel enthält die Rohwerte des Geräts, mit „L“ und Unterschrift.
- Beide müssen dieselbe WR-Reihenfolge und dieselben Startnummern haben.

Bei uns:
- `Runde::eingabe = Eingabeweg::Digital` und `Runde::lifts` gibt es.
- Unterschriften und Rohwerte je Gerät fehlen im Modell (Modellbedarf).
- Ein Erzeuger für `wrzetteldigi` ist noch nicht gebaut.
- Schema `wrzettel-level1/2.json` ist öffentlich nicht im Repository.

### 8.12 Formation und Gruppen (seit 2026-12-28)

Belegt in 2.0.0-wip, Abschnitt Ergebnis: „bei Formations A-Finale = FA, bei B-Finale = FB“, PSR für Stichrunden mit Wirkung auf das Ergebnis, RSR ohne.

- Großes und Kleines Finale stehen als `FA` und `FB` im Ablauf, in der getanzten Folge (das Kleine zuerst). Gibt es nur ein Finale, ist es `F`. Annahme: Bei JMC gilt das auch für Endrunde und Platzierungsrunde; das Programm weist vor dem Senden darauf hin.
- `endrundentabellen` nennt beide Finals in der Folge des Ablaufs. `skatingtabellen` ist leer, sie gilt nur für Typ P.
- Lösen die unteren Wertungsrichter einen Gleichstand (TSO G I 19.3), zeigt die Endrundentabelle den geteilten Platz davor, Platzziffer und `platzGesamt` den endgültigen. Ein Hinweis nennt die Startnummer. Wie die ESV das erwartet, ist nicht dokumentiert.
- Stichrunde um einen Platz: `stichrunden` mit `PSR` und dem umstrittenen Platz, `stichrundentabellen`, je Starter `stichrundenwertung` mit dem Index ab 0. `startreihenfolge` ist dort null, das Programm lost für Stichrunden keine Folge. Eine unvollständige Stichrunde sperrt das Endergebnis.
- Nicht übertragen, mit Hinweis: Stichrunde zur Meisterschaft (JMC-Regionalmeisterschaft). Bei uns ändert sie keinen Platz, das wäre RSR; die ESV nennt Regionalmeisterschaften aber als Beispiel für PSR.
- Als Fehler gemeldet: Solo-Formation (kein Schlüssel). Absolute Wertung: 8.13.

### 8.13 Absolute Wertung, Typ JS (Annahme, seit 2026-12-28)

Eine Runde mit absoluter Wertung geht als Typ `JS` an die ESV, in jeder Wettbewerbsart: je Starter die Summe der Punkte über alle Tänze der Runde nach Abzügen, mit bis zu drei Nachkommastellen; ohne Kreuzvorgabe, Endrunden- und Skatingtabelle. Sind die Wertungen unvollständig, steht dort `null`. Gesperrt ist nichts, die Prüfung weist nur auf die Annahme hin (Entscheidung des Nutzers: Das Senden sperrt nur die fehlende Programmlizenz, dazu die Vorgaben 1.1, 1.7.2 und 1.7.3 des DTV).

Belegt: Typ `JS` für alle Fassungen einschließlich AJS, je Starter und Runde eine Zahl („JS-Score“). Offen, Frage an die ESV:

- Ist die Zahl die Summe über alle Tänze der Runde, und mit wie vielen Nachkommastellen?
- Gilt `JS` auch für das Finale, und was steht dann in `endrundentabellen` (laut Doku nur P, FP, JP)?
- Dürfen in einem Turnier Runden mit Kreuzen und Runden mit `JS` gemischt vorkommen?
- Gilt `JS` auch für Formationen?

## 9. Netzanbindung im Programm (gebaut 2026-12-24)

Das Programm liest und sendet selbst, seit 2026-12-29 nur noch in der Fassung 2.0. Quelle ist allein die Dokuseite (2.0.0-wip). **Gegen die echte ESV ist nichts davon erprobt:** Beim Bau gab es keinen Kennschlüssel. Geprüft ist gegen einen Nachbau (`esvattrappe`), der nur abbildet, was die Doku sagt.

### 9.1 Aufbau

- `src/esv/esvtypen.h`: Strukturen der Antworten (`EsvVeranstaltung`, `EsvTurnier`, `EsvStartliste`, `EsvStarter`, `EsvLizenztraeger`, `EsvRangliste`, `EsvAufstiegstabellen`, `EsvAntwort`). Schlüssel der ESV (Startgruppe, Turnierart, Lizenz) bleiben Text.
- `src/esv/esvjson.*`: liest JSON in diese Strukturen. Zahlen als Zahl oder Text, Kommazahlen auch mit Komma. Namen ohne Zeilenumbrüche und Steuerzeichen.
- `src/esv/esvclient.*`: `EsvClient`, Qt Network. Eine Anfrage zugleich, die übrigen warten. Nichts wird von selbst wiederholt.
- `src/esv/esvimport.*`: `EsvVeranstaltungslader` und `veranstaltungAusEsv` bauen aus Veranstaltung und Startliste eine Veranstaltung des Programms.
- Bibliothek `esvnetz` (Qt Network); `esv` selbst bleibt ohne Netz und erzeugt weiter die Dateien.
- `src/app/esvzugang.*`: Reiter „DTV (ESV)“ im Dialog „Zugangsdaten DTV/WDSF …“ (`src/app/zugangsdialog.*`; Menü Turnier und Knopf in der Veranstaltungsauswahl). `src/app/esvveranstaltung.*`: Auswahl → „Aus der ESV …“. Senden im ESV-Dialog (`exportdialoge.*`).
- Zum Ausprobieren, nur mit `BUILD_TESTING`, nicht im Paket: `esv_testserver` (Nachbau auf Port 8097, Zugang `test`/`test`, Kennschlüssel `test`) und `esv_abfrage` (Abfragen und Uploads von der Kommandozeile; Zugang über `ESV_BASIS`, `ESV_BENUTZER`, `ESV_KENNWORT`, `ESV_TOKEN`).

### 9.2 Zugang

- Die Doku nennt keinen Host. Die Adressen stammen vom Anwender:
  - Arbeitssystem `https://ev.tanzsport-portal.de` (`kEsvArbeitssystem`). Ohne Anmeldung antwortet `GET /api/v1/veranstaltungen` dort mit HTTP 403 und `{"code":403,"fehler":"Kein gültiges API-Token","detail":null}`; Host, Pfad und Antwortobjekt stimmen also.
  - Testsystem (QA) `https://ev-qa.tanzsport-portal.de` (`kEsvTestsystem`), Auskunft der ESV vom 2026-12-26; vom Programm aus noch nicht erprobt. Die bis dahin hinterlegte Adresse `dtv-esv-qa.azurewebsites.net` ist alt und liegt hinter dem Lastverteiler; ist sie noch gespeichert, benutzt das Programm die neue.
- Der Zugangsdialog bietet „Arbeitssystem“, „Testsystem (QA)“ und „Andere Adresse“. Ist noch nichts eingetragen, steht das Arbeitssystem als Vorschlag im Feld; gespeichert und benutzt wird eine Adresse erst nach OK. Wird mit OK nur das Token der WDSF eingetragen, bleibt der Vorschlag ungespeichert. Eingetragen wird ohne `/api/v1` (ein angehängtes wird abgeschnitten).
- Die ESV meldet einen fehlenden oder falschen Kennschlüssel mit 403 und dem Wort „Token“ im Text, nicht nur mit 601. Der Client meldet das als abgelehnten Kennschlüssel und zeigt den Wortlaut der ESV.
- Anmeldung: HTTP Basic mit den Zugangsdaten des Vereinsportals, dazu `User-Agent: <Kennung>; Token=<Kennschlüssel>` und seit 2026-12-28 `X-Token: <Kennschlüssel>`.
- Eingebauter Kennschlüssel (seit 2026-12-29): Ist beim Bauen `TANZTURNIER_ESV_TOKEN` gesetzt (`bauen.md`), steckt er im Programm. Er gilt für Arbeits- und Testsystem und geht einem früher eingetragenen vor. Die Felder für Kennung und Kennschlüssel und die Zeile mit dem Kopf sind dann ausgeblendet, gesendet wird die Vorgabe der Kennung. Einzutragen bleiben Benutzer und Kennwort des Vereinsportals. Gespeichert oder angezeigt wird er nirgends; aus einem Paket auslesen lässt er sich trotzdem (ADR-26).
- Ohne eingebauten Kennschlüssel (selbst gebaut) sind Kennung und Kennschlüssel Felder im Zugangsdialog. Die Kennung („Name/Version“) hat die Vorgabe `Tanzturnier/<Programmversion>` und steht in den Einstellungen (`esvNetz/userAgent`), der Kennschlüssel im Geheimspeicher. Der Dialog zeigt den Kopf so, wie er hinausgeht, mit verdecktem Kennschlüssel. Für `esv_abfrage`: `ESV_USERAGENT`.
- Benutzer, Kennwort und Kennschlüssel liegen nur im Geheimspeicher (`upload/zugangsdaten.h`, Konto `esv-api|zugang`). Die Adresse steht in den Einstellungen (`esvNetz/adresse`).
- Nur https; http nur zu diesem Rechner (Tests). Weiterleitungen werden nicht befolgt. Ohne vollständigen Zugang geht keine Anfrage hinaus. Kennwort und Kennschlüssel stehen in keiner Meldung.
- „Verbindung prüfen“ ruft die Veranstaltungsliste ab.
- Offen, Frage an die ESV: Darf der Kennschlüssel im Paket mitgeliefert werden, wie wird er bei Missbrauch getauscht, und gilt derselbe für das Testsystem?

### 9.2a Antworten aufzeichnen (2026-12-30)

Zur Fehlersuche, etwa wenn die ESV etwas anders liefert als dokumentiert. Schalter „Antworten der ESV aufzeichnen“ im Dialog „Zugangsdaten DTV/WDSF“, Reiter „DTV (ESV)“, wirksam mit OK; Vorgabe: aus. „Ordner öffnen“ daneben zeigt die Dateien (`src/esv/esvaufzeichnung.*`, gemeinsam mit der WDSF `src/abgleich/antwortaufzeichnung.*` und `src/app/aufzeichnungskasten.*`).

- Je Abruf eine Datei mit dem Wortlaut der Antwort im Ordner `esv/antworten` der lokalen Programmdaten, z. B. `2026-12-30_141502-123_turniere-4711_200.json` (Ortszeit, Pfad, HTTP-Code). Frühere Abrufe bleiben daneben, zum Vergleichen. Fehlerantworten kommen mit, eine ausgebliebene Antwort hinterlässt keine Datei.
- Die Dateien enthalten Namen und DTV-Nummern der Gemeldeten, unverschlüsselt und nur für den angemeldeten Benutzer lesbar. Wer sie weitergibt, gibt diese Daten weiter. In Problemberichte (`diagnose.md`) kommen sie nicht.
- Nach sieben Tagen werden sie gelöscht: beim Programmstart, auch bei ausgeschaltetem Schalter, und beim Aufzeichnen, höchstens einmal in der Stunde. Es zählt der Zeitpunkt im Namen; andere Dateien im Ordner bleiben.
- Nie abgelegt: Zugangsdaten (wiederholt die ESV sie in einer Meldung, steht dort `***`), Gesendetes und die Gesamtlisten `/funktionaere` und `/startliste/wettbewerbsart/…`, die das Programm sonst nur verschlüsselt hält. Von diesen beiden bleibt nur eine Fehlerantwort.

### 9.3 Fassung 2.0

Seit 2026-12-29 kennt das Programm nur noch die Fassung 2.0 (Level 2); 1.6.2 nimmt die ESV nach Auskunft des Auftraggebers nicht mehr an. Eine Wahl gibt es weder im Zugangsdialog noch im ESV-Dialog.

- Pfade: `/api/v1/…`, die Fassung steckt nur im Medientyp.
- `Accept` beim Lesen: `application/vnd.tanzsport.esv.v1.<name>.l2+json`.
- `Content-Type` beim Senden: derselbe Typ (`ergebnis`, `turnierausfall`, `wrzettel`).
- Endergebnis: Feld `endergebnis` im Rumpf, der Kopf `X-DTV-Pruefsumme` ist entfallen.
- Funktionäre: `/funktionaer/{id}/{jahr}`, `/funktionaere/{jahr}`.
- Jahr abgelehnt (seit 2027-01-01): Antwortet die ESV auf einen dieser beiden Abrufe mit 400, fragt `EsvClient` genau einmal ohne Jahr. Nur bei 400 und nur mit Jahr im Pfad, nicht bei Anmeldung, Kennschlüssel, Netz oder anderen Codes. Es ist die einzige Anfrage, die das Programm von selbst wiederholt.
  - Ohne Jahr gilt die Antwort nach der Doku für das laufende Kalenderjahr. `EsvErgebnis::jahr` nennt das Jahr der Antwort, `ablehnung` den Text der ersten 400. Was das Programm daraus macht, steht in 9.8.
  - Lehnt die ESV auch ohne Jahr ab, steht der Wortlaut der ersten Antwort in der Meldung, dazu dass es ohne Jahr ebenso war. Dann ist das Jahr nicht (allein) der Grund.
  - **Belegt am Testsystem (QA, 2027-01-01, Abruf von Hand mit curl):** `/funktionaere/2027` und `/funktionaere/2026` antworten mit 400 „Keine passende Aktion gefunden“ (`detail` leer), `/funktionaere` mit 200, 2027 auch mit `Accept: */*`. Auslöser ist also das Jahr im Pfad überhaupt, nicht ein bestimmtes Jahr und nicht der Medientyp. Die Doku 2.0.0-wip beschreibt den Pfad mit Jahr trotzdem.
  - **Weiter Annahme:** Das Arbeitssystem und die Einzelabfrage `/funktionaer/{id}/{jahr}` verhalten sich genauso. Beides ist nicht erprobt, ebenso wenig das Programm selbst gegen die echte ESV.
- Bei 400 nennt die Meldung den Wortlaut der ESV: `fehler`, beim Lesen auch `detail`; kommt kein Antwortobjekt der Doku, den Anfang der Antwort (kein HTML). Zugangsdaten darin werden zu `***`.
- Antwortet die ESV mit 406, meldet das Programm, dass sie die Fassung 2.0 an dieser Stelle nicht unterstützt.

### 9.4 Aufrufe

| Aufruf in `EsvClient` | Methode und Pfad | Name im Medientyp |
|---|---|---|
| `veranstaltungen` | `GET /veranstaltungen` | `veranstaltungsliste` |
| `veranstaltung` | `GET /turniere/{veranstaltungsId}` | `veranstaltung` |
| `startliste` | `GET /startliste/veranstaltung/{id}` | `startliste` |
| `startaufstellung` | `GET /startaufstellung/{turnierId}/{mannschaftId}` | – |
| `startlisteWettbewerbsart` | `GET /startliste/wettbewerbsart/{art}` | `startliste` |
| `ranglisten` | `GET /ranglisten/{ids}` bzw. `/ranglisten/{ttmmjjjj}/{ids}` | `ranglisten` |
| `funktionaer`, `funktionaere` | `GET /funktionaer/{id}[/{jahr}]`, `GET /funktionaere[/{jahr}]` | `funktionaer`, `funktionaere` |
| `aufstiegstabellen` | `GET /aufstiegstabelle/{wettbewerbsart}/{jahr}` | `aufstiegstabellen` |
| `sendeErgebnis` | `POST /ergebnis/{turnierId}` | `ergebnis` |
| `sendeAusfall` | `POST /ausgefallen/{turnierId}` | `turnierausfall` |
| `sendeWrZettelPdf` | `POST /wrzettelpdf/{turnierId}`, `multipart/form-data` | – |
| `sendeWrZettelDigital` | `POST /wrzetteldigi/{turnierId}/{runde}` | `wrzettel` |

Gesendet werden genau die Bytes, die `esv::erzeugeErgebnis` bzw. `erzeugeAusfallmeldung` liefern. Fehler kommen als `EsvFehler` mit Art, Code und einem Satz für die Oberfläche; das Feld `detail` der ESV wird mit angezeigt. Antwortet die ESV mit HTTP 200 und einem Fehlercode im Rumpf, gilt der Code im Rumpf.

Beim Senden gilt nur ein lesbares Antwortobjekt mit `code` 200 bis 299 als Annahme (seit 2026-12-31). HTTP 200 mit einer Wartungsseite, leerem, abgeschnittenem oder zu großem Rumpf ist ein `EsvFehler` der Art `Antwort`: Ob die Daten ankamen, ist offen. **Annahme** nach Abschnitt 1 (Antwortobjekt bei allen Schreibzugriffen); an der echten ESV nicht erprobt. Lesende Aufrufe sind davon nicht betroffen.

In der Oberfläche benutzt sind bisher Veranstaltungsliste, Veranstaltung, Startliste, Startaufstellung, Funktionäre (9.8), Ergebnis und Ausfallmeldung. Ranglisten, Aufstiegstabellen und die beiden Zettel-Uploads sind im Client und in `esv_abfrage` vorhanden, aber an keinen Dialog angeschlossen. Für die digitalen Zettel fehlt weiter der Erzeuger (Abschnitt 8.11).

### 9.5 Veranstaltung laden

Auswahl → „Aus der ESV …“: Liste der freigegebenen Veranstaltungen, nach der Wahl Veranstaltung und Startliste, Turniere ankreuzen, anlegen.

- Beim Laden steht unter der Meldung ein Balken (`src/app/esvwartebalken.*`, auch in 9.5a): Er füllt sich, solange die ESV schweigt, und ist voll, wenn das Programm abbricht (60 s ohne ein Byte, `EsvClient::frist`). Kommen Daten an, beginnt die Frist von vorn; der Balken zeigt dann nur Bewegung und die empfangene Menge. Die Meldung nennt den Schritt (Turniere, Startliste, Lizenzträger, Nachmeldungen), jeder ist eine eigene Anfrage mit eigener Frist (seit 2026-12-29).

- Übernommen: Titel, Datum, Turnierstätte, Ausrichter, Flächen, Turniere mit ESV-Turnier-ID (Feld Turniernummer, Schlüssel für den Upload), Startgruppe, Klasse, Turnierart, Startzeit (die korrigierte hat Vorrang), Startgebühr, Wertungsrichter mit DTV-Nummer, Turnierleiter, Beisitzer, Chairperson, Starter mit DTV-Nummern und Startbuch, Meldungen. Abmeldungen kommen als abgemeldet.
- Einzelwettbewerbe Standard, Latein und Kombination.
- Formation Standard/Latein (`FormationStdLat`): Wettbewerbsart „Formation“ des Regelwerks, Liga ausgeschrieben (`1BL` → „1. Bundesliga“ … `LL` → „Landesliga“), ein Vortrag je Runde. Starter sind Teams mit Name, Verein, Trainer, Musiktitel und der Starter-ID der ESV. `LT` in der 1. Bundesliga wird zur Form `LT1`. Breitensportwettbewerbe kommen nie aus der ESV; das Programm legt sie von Hand an (Form `BSW`) und bietet für sie keine ESV-Datei an.
- JMC (`FormationJMC`, `SmallGroup`, `Solo`, `SoloMaennlich`, `SoloWeiblich`, `Duo`, Turnierart `JMC` oder `Jazz`): Die Wettbewerbsart behält den Schlüssel der ESV, so kennt ihn auch die Ergebnisdatei. Formation und Small Group kommen als Team, Solisten als Einzelstarter, Duos als zwei Personen. Den Ablauf führt das Regelwerk TSO 2027 ab Revision 4 (`docs/wettbewerbsarten/jmc.md` Abschnitt 8). Die TSO 2026 führt JMC nicht: Dort sind die Turniere nur angelegt, und der Bericht sagt das. Offen: Die ESV nennt keinen Schlüssel für das Qualifikationsturnier Solo/Duo (`QT` im Regelwerk).
- Solo und Synchro Duo Standard/Latein (seit 2026-12-27; Entscheidung 2027-01-01): `Solo`, `SoloMaennlich`, `SoloWeiblich` oder `Duo` mit Turnierart `Std` oder `Lat`. Die ESV gibt die Kennung mit dem Turnier vor; sie steht am Turnier (`esvWettbewerbsart`) und geht unverändert zurück, auch wenn danach Angaben der WDSF dazukommen. Die Ergebnisse gehen dann an beide Verbände, nur die WDSF bekommt ein Turnier, das nicht aus der ESV kommt: dafür gibt es keine ESV-Datei. Wertungstyp K/P wie Einzel, `wettbewerbsart` je Starter `null`. Einzelheiten: `docs/wettbewerbsarten/solo-synchro-dtv.md`.
- Aufstellung einer Formation oder Gruppe (Aktive, Startaufstellung, Mindest-, Höchst- und Ausländerzahl) steht seit 2026-12-26 am Starter; der Kapitän fällt weg. Nennt die ESV niemanden, bleiben von Hand eingetragene Aktive bei einem erneuten Abruf stehen (seit 2026-12-28).
- Grenzen: Die ESV kennt bei der 2. Bundesliga keine Staffel; das Regelwerk führt Nord, Süd und West, der Bericht bittet um die Wahl. Die Solo-Formation Standard/Latein hat in der ESV keinen eigenen Schlüssel und kommt als „Formation“.
- Mannschaftswettbewerbe bleiben weg und stehen im Bericht.
- Das Einladungsturnier heißt bei der ESV `ET`, im Regelwerk `EL` (`ET` ist dort der Einzeltanzwettbewerb); der Import setzt es um.
- Meldungen mit Startsperre werden nicht angelegt, der Bericht nennt sie.
- Startnummern der ESV (nur Formationen und Gruppen) gelten je Turnier. Überschneiden sie sich zwischen den Turnieren, legt der Import die Veranstaltung mit Startnummern „je Turnier“ an, der Bericht sagt das in einer Zeile. Sonst bleibt es bei einheitlichen Nummern. Starter ohne Nummer der ESV bekommen danach eine freie (seit 2026-12-29).
- Bericht nach dem Anlegen (`EsvImportbericht::punkte`, Fenster `src/app/importbericht.*`, seit 2026-12-29): je Sorte eine Zeile, erst was fehlt (Startsperren, nicht übernommene Starter, abweichende Startnummern), dann was zu tun ist, dann der Stand. Bis zu drei Turniere stehen beim Namen, sonst die Anzahl. Die Liste der Turniere mit Tag, Beginn und ESV-Nr. und der Wortlaut der Bemerkungen stehen unter „Einzelheiten“, zum Kopieren. Gespeichert wird der Bericht nicht: Bemerkungen, Startgebühren als Freitext und Startsperren (DTV-Turniere) sind nach dem Schließen nur noch bei der ESV zu finden.
- Solo und Synchro Duo mit Nummer der WDSF rechnen nach dem Regelwerk der WDSF. Der Bericht bittet dort um Wettbewerbsart und Tänze; der Rat „TSO 2027 wählen“ gilt nur für Turniere des DTV.
- Beim Anlegen und Öffnen zeigt die Startseite einen Balken mit vier Schritten (speichern, Liste lesen, Datei lesen, Seiten aufbauen; `AuswahlSeite::naechsterSchritt`). Er rückt je Schritt vor, weil alles im Thread der Oberfläche läuft.
- Die Tänze kommen aus dem Regelwerk (Turnierart und Klasse) und sind je Turnier zu prüfen. Klasse E (berichtigt 2026-12-30, am echten System gesehen): Die ESV führt je Tanz ein Turnier mit `startklasseLiga` `E` und dem Tanz als `turnierart` (`LW`, `TG`, `QU` …). Beides steht nicht im veröffentlichten Schema. Der Import setzt Turnierart Standard oder Latein und den einen Tanz, auch bei Solo und Synchro Duo (dort angenommen). Nur wenn doch `Std` oder `Lat` kommt, bleibt der Tanz leer und der Bericht bittet um die Wahl. Offen: ob die Ergebnisdatei `startklasse` `E` tragen darf; gesendet wird wie bisher `null`.

### 9.5a Startliste erneut laden (2026-12-26)

Menü Turnier → „ESV: Startliste aktualisieren …“, nur für Veranstaltungen, die aus der ESV angelegt wurden (`Veranstaltung::esv`: ID, Meldestand, Zeitpunkt). Der Dialog lädt, zeigt die Änderungen und übernimmt erst auf Knopfdruck (`aktualisiereAusEsv`).

- Überschrieben: Stammdaten, Startbuch, Meldungen, Nachmelde-Kennzeichen, Meldestand.
- Die Aktiven eines Teams kommen aus der ESV, wer davon aufgestellt ist, bestimmt das Programm (seit 2027-01-01, `behalteAufstellung`). Die hiesige Auswahl bleibt, soweit die ESV die Personen noch nennt; weicht sie danach von der ESV ab, nennt der Bericht das Team. Neue Startende der ESV rücken nur vor Beginn ein und nur, wenn die Auswahl damit ihrer Vorgabe entspricht (Austausch einer Person ohne eigene Wahl). Hat ein Turnier des Teams begonnen, bleibt in der Liste, wer schon getanzt hat, auch wenn die ESV ihn nicht mehr führt.
- Ob jemand hier umgestellt oder die ESV ihre Vorgabe geändert hat, ist nicht zu erkennen: In beiden Fällen bleibt die Auswahl, mit Hinweis.
- Ummeldung zwischen gemeinsam getanzten Turnieren: Die Meldung wechselt das Ursprungsturnier und behält ihren Stand (abgemeldet, nachgemeldet), mit Hinweis.
- Entfernt: Meldungen mit Startsperre und Meldungen aus der ESV, die sie nicht mehr nennt. Wer hier schon eingecheckt ist, bleibt mit Hinweis stehen.
- Es bleiben: Startnummern, Check-in, von Hand Gemeldete, Abmeldungen im Programm (auch wenn die ESV den Starter als gemeldet führt) und das Starterfeld begonnener Turniere.
- Eine Abmeldung, die aus der ESV kam, nimmt die ESV auch wieder zurück (`abmeldungAusEsv` an der Meldung).
- Startzeit, Datum, Startgruppe, Startklasse, Wertungsrichter und Turnierleitung eines Turniers ändert der Abruf nicht. Weicht die ESV ab, nennt der Bericht das zum Prüfen.
- Eine leere Startliste ändert nichts.
- Nach dem finalen Meldestand geht es nur, solange kein Turnier begonnen hat.
- Beim Öffnen am Vortag und an den Veranstaltungstagen warnt das Programm, solange der Meldestand nicht final ist, und bietet den Abruf an.

### 9.5b WDSF-Turniere in Deutschland: ESV und WDSF zusammen (2026-12-28)

Ein WDSF-Turnier in Deutschland steht in beiden Systemen. Nach Anforderung 1.1 des DTV beziehen nur Turniere aus der ESV Startlisten und laden Ergebnisse hoch. Vorgesehen ist deshalb diese Reihenfolge:

1. Zuerst die ESV: Veranstaltung mit „Aus der ESV …“ anlegen. Nennt sie `wdsfTurnierId`, steht die Nummer danach im Feld „WDSF-Nummer“, sonst wird sie dort von Hand eingetragen. Das Turnier gilt als WDSF-Turnier, seine Startgruppe heißt wie bei der WDSF („Hauptgruppe“ → „Adult“).
2. Danach die WDSF: „WDSF aktualisieren“ holt Offizielle und Startliste dazu und setzt die Turnierform der WDSF. Beide lassen sich später beliebig oft neu laden.

Nennt die WDSF als Land Deutschland (`wdsfErstEsvGrund`), warnt „Aus WDSF-Datenbank …“ und legt die Veranstaltung erst an, wenn die Rückfrage mit „Trotzdem herunterladen“ bestätigt ist (`WdsfUebernahme::ohneEsv`). Solche Turniere stammen nicht aus der ESV: Sie beziehen keine Startliste von dort und laden keine Ergebnisse hoch. „WDSF aktualisieren“ zeigt für sie die Vorschau und übernimmt erst nach einer zweiten Rückfrage („Trotzdem übernehmen“, bei jedem Lauf neu). Gesperrt bleibt „WDSF: Offizielle, Startliste und Ergebnisse übernehmen …“ für ein einzelnes Turnier ohne ESV; der Dialog nennt den Grund. Turniere im Ausland betrifft das nicht.

Starter und Offizielle werden nur an Kennungen wiedererkannt, nie am Namen (`src/abgleich/personenabgleich.h`):

- Die ESV nennt Starter-ID, DTV-Nummern und, wenn vorhanden, die MIN. Die WDSF nennt Paarkennung und MIN, aber keine Nummer des DTV. Gemeinsam ist also nur die MIN.
- Ein Paar gilt als dasselbe, wenn beide Personen an einer Nummer übereinstimmen, auch in getauschter Reihenfolge. Ist nur eine Person belegt und fehlt bei der anderen die gemeinsame Nummer, zählt das innerhalb desselben Turniers, mit Hinweis. Widerspricht eine Nummer, sind es zwei Paare.
- Teams haben keine gemeinsame Kennung. Sie werden erkannt, wenn mehr als der halbe kleinere Kader an den MIN übereinstimmt, sonst über die von Hand eingetragene „WDSF-Kennung“.
- Fehlt die MIN, wird der Starter neu angelegt. Die Vorschau nennt diese Starter vor dem Übernehmen; mit nachgetragener Nummer passt der Abgleich. Dieselbe Person zweimal in einem Turnier steht nach jedem Abruf im Bericht.
- Stammdaten der ESV gelten. MIN, WDSF-Kennung und Startnummer bleiben, auch wenn die ESV sie nicht nennt.
- Nennt die ESV einen Starter nicht mehr, der bei der WDSF noch steht, bleibt er mit Hinweis gemeldet.
- Startsperre der ESV: Der Starter steht in `Turnier::esvGesperrt`, damit ihn die Startliste der WDSF nicht wieder meldet.

Nicht am echten Arbeitssystem geprüft: ob und wie oft die ESV `wdsfTurnierId` und `wdsfMin` tatsächlich füllt.

### 9.5c Digitale Startaufstellung (2026-12-28)

Quelle: „Digitale Startaufstellung: API für Turnierprogramme“ (Hanno, 2026-12-28). Formationen und Small Groups legen online fest, wer startet; das Programm holt die Aufstellung vor jeder Runde. Ein Zusatz: Von Hand ankreuzen geht vor jeder Runde und dazwischen wie bisher, auch nach einem Abruf.

`GET /startaufstellung/{turnierId}/{mannschaftId}?startkarte=N[&gelesen=VR][&zeitpunkt=…]` (`EsvClient::startaufstellung`). `turnierId` ist die Turniernummer, `mannschaftId` die Starter-ID der ESV. Alle Anfragen an die ESV tragen den Kennschlüssel jetzt zusätzlich im Kopf `X-Token`, wie es diese Beschreibung verlangt; der bisherige `User-Agent` mit `Token=` bleibt.

Aus der Startliste (nur 2.0.0-wip, Level 2):

- `digitaleStartaufstellung` (Turnier-IDs) → `Turnier::digitaleAufstellung`. Jeder neue Abruf der Startliste setzt es neu. Ohne das Kennzeichen lässt sich seit 2026-12-29 trotzdem nachsehen und übernehmen, wenn Turnier und Team aus der ESV stammen: Eine Startliste von vor der Einführung kennt es nicht, und nach Turnierbeginn lässt sie sich nicht immer neu laden. Ob es eine Aufstellung gibt, sagt dann die Antwort. Turniere ohne ESV fragen nichts ab.
- `team.aufstellungVersion` → `Starter::startkarte`, nur beim ersten Laden. Lädt jemand die Startliste erneut und die ESV führt eine neuere, bleibt die alte in Kraft, und der Bericht nennt das Team. Ersetzt wird sie nur mit „Neue Startkarte geprüft …“ im Dialog und einer Rückfrage (`Turnier::startkarten`, mit Vermerk im Turnierbericht). Eine Version aus der Antwort oder nach einem 409 übernimmt das Programm nie.
- `personen[].startaufstellung` ist bei der neuen Schnittstelle immer `false`; vorab ist also niemand angekreuzt. Die Prüfung vor dem Turnierbeginn entfällt deshalb bei digitalen Turnieren, die vor jeder Runde bleibt.

Bedienung: Im Turnierfenster steht vor dem Turnier und vor jeder Runde neben „Aufstellungen …“ der Knopf „Aufstellungen aus der ESV …“ (seit 2026-12-29). Er öffnet denselben Dialog und sieht gleich für alle Teams nach. Im Kasten „Digitale Startaufstellung (ESV)“:

- „Alle Teams nachsehen“ fragt jedes Team ohne `gelesen` ab. Danach steht am Team „online“, „nicht online“ (404) oder „bitte klären“ (409), nach einer Übernahme mit neuerer Version „online geändert“. „Alle Teams übernehmen …“ fragt dann nur noch die Teams, die online sind; die übrigen werden von Hand angekreuzt.
- „Alle Teams übernehmen …“ und „Dieses Team übernehmen …“ rufen mit `gelesen` ab. Das legt die Teams unwiderruflich auf diese Personen fest, deshalb fragt das Programm vorher. Es geht nur für die anstehende oder laufende Runde und nie in einer Veranstaltung „Test: …“.
- „Vorschau“ fragt ohne `gelesen` ab und zeigt Einsatz und Ersatz in der Liste. Bei einer früheren Runde heißt der Knopf „Stand zu Rundenbeginn“ und schickt deren Beginn als `zeitpunkt`.
- Ohne Klick fragt das Programm nie ab.
- Kürzel (`aufstellungskuerzel`): `VR`, `HR`, `ZR1`, `ZR2` …, `KF`, `ER`.

| Antwort | Folge |
|---|---|
| 200 | Haken wie `einsatz`. Steht jemand nicht in der geladenen Startliste oder ist niemand im Einsatz, wird nichts übernommen (wie 409). Mindest- und Höchstzahl prüft das Programm wie bei Eingabe von Hand. |
| 404 | Text der ESV, Hinweis auf den Papierausdruck; die Haken bleiben. |
| 409 | Warnzeichen am Team, Text der ESV, nichts übernommen. „Alle Teams“ lässt das Team danach aus; nach der Klärung einzeln abrufen oder von Hand ankreuzen. |
| Netz, 5xx | Der Abruf hält an, die übrigen Teams werden nicht mehr gefragt. Es gilt der letzte bekannte Stand, wenn er neuer ist als der übernommene oder niemand aufgestellt ist, als „nicht aktuell“ gekennzeichnet. |
| 400, 401, 403, 601 | Der Abruf hält an, nichts ändert sich. |

Gespeichert werden die Antworten in der Veranstaltungsdatei: je Runde (`digitaleAufstellungen`) und je Team die letzte (`letzteAufstellungen`). Übernahme und Ablehnung stehen als Vermerk im Turnier. Vor dem Rundenbeginn weist das Programm auf Teams hin, die weder abgerufen noch von Hand aufgestellt sind; fortfahren geht trotzdem.

Erprobung (seit 2026-12-28): Die Schnittstelle ist freiwillig und wird noch getestet. Solange `kDigitaleAufstellungErprobung` (`kern/aufstellung.h`) gesetzt ist, bleiben fehlende und gescheiterte Abrufe ohne Folgen, abweichend von der Tabelle: kein Warnzeichen, keine Rückfrage vor dem Rundenbeginn, kein Vermerk über eine Ablehnung, und auch ohne Netz bleiben die Haken, wie sie sind. Der Text der ESV steht nur im Kasten.

Nicht gegen die echte ESV erprobt, nur gegen den Nachbau (`esvattrappe`).

### 9.6 Senden

Im ESV-Dialog steht neben „Datei speichern …“ der Knopf „An die ESV senden …“. In Testveranstaltungen ist er gesperrt, ebenso das Melden ausgefallener Turniere (`testmodus.md`). Er verlangt eine Programmlizenz mit dem Modul DTV für den Tag des Turniers (`lizenzschluessel.md`); ohne sie bleibt nur das Speichern der Datei. Vor jedem Senden kommt eine Rückfrage mit Turnier-ID und Adresse; beim Endergebnis mit dem Hinweis, dass es sich bis vier Stunden nach Turnierende korrigieren und noch einmal hochladen lässt, solange es in der ESV nicht bestätigt ist. Ohne ESV-Turniernummer oder ohne Zugang geht nichts hinaus. Bleibt die Antwort aus oder ist sie nicht lesbar, sagt die Meldung, dass offen ist, ob die Daten ankamen. Der Punkt am Turnierende und die Liste der ausgefallenen Turniere bleiben dann offen, und es lässt sich noch einmal senden. Bestätigt die ESV auf Dauer nicht lesbar, erledigt „Datei speichern …“ den Punkt.

Kombiniertes Turnier: Jedes Turnier hat seine eigene Datei. Die Abschlussliste des führenden Turniers nennt auch die der mitgetanzten DTV-Turniere (seit 2026-12-31). Ändert sich im führenden Turnier etwas, das die Unterlagen ungültig macht, gelten auch deren Dateien als nicht erstellt (`setzePartnermerkerZurueck`). Kommt die Änderung von einem Arbeitsplatz, vergleicht der Hauptrechner die Dateien vorher und nachher (`esv::partnerdateiVeraltet`), weil der Arbeitsplatz nur das führende Turnier überträgt; ebenso bei einer Übernahme aus „Nicht übertragene Eingaben“ (`esv::ersetzeTurnier`). Ist der Partner ausgefallen, braucht er keine Ergebnisdatei, und seine Ausfallmeldung bleibt gültig.

### 9.8 Lizenzen und Stammdaten der Wertungsrichter und der Turnierleitung

- Wertungsrichter und Personen der Turnierleitung führen zwei Nummern: die DTV-ID (Personen-ID der ESV, im Modell und in der Datei weiter `verbandsId`) und die WDSF-ID (MIN, `wdsfId`, additiv). Beide stehen als Spalten auf den Seiten „Wertungsrichter“ und „Turnierleitung und Offizielle“. Dateien aus dem WDSF-Abruf vor dieser Änderung tragen die MIN noch in `verbandsId`; der WDSF-Abruf erkennt sie dort wieder.
- Drucke nennen die Nummer beim Verband des Turniers (`verbandsnummer`): bei einem WDSF-Turnier die MIN, sonst die DTV-ID, fehlt sie, die jeweils andere. Die Ergebnisdatei für die ESV nimmt immer die DTV-ID.
- Knopf „Lizenzen und Stammdaten aus der ESV …“ auf beiden Seiten (`src/app/esvlizenzen.*`): jede Person mit DTV-ID wird in der Gesamtliste der Lizenzträger gesucht (nächster Punkt), gezeigt werden Name, Verein und Lizenzen laut ESV. Personen ohne Lizenz und der ESV unbekannte IDs sind hervorgehoben. „Stammdaten übernehmen“ schreibt Name, Verein, LTV, Nation und WDSF-ID in die Veranstaltung; was die ESV nicht nennt, bleibt stehen.
- Gesamtliste statt Einzelabfragen (2026-12-26): Ab zwei Personen gilt `GET /funktionaere` (`EsvIdPruefer::pruefeAlle`), ein Abruf für alle. Die Liste bleibt sieben Tage im verschlüsselten Bestand (`esv/esvbestand.*`), in dieser Zeit wird sie nicht neu geladen, auch nicht beim nächsten Import; „Erneut abrufen“ im Dialog lädt sie neu. Einzeln mit `GET /funktionaer/{id}` gefragt wird nur, wen die Liste nicht führt. Gibt die ESV die Liste nicht heraus, fragt das Programm wie früher einzeln.
  - Schon gespeicherte Starterlisten für Nachmeldungen bleiben beim Neuladen erhalten und behalten ihre eigene Frist; danach richtet sich, wann die Datei gelöscht wird. Der Tag des Abrufs an der Person ist der, an dem die Liste geladen wurde.
  - Lizenzjahr (seit 2027-01-01): Gefragt wird nach dem Jahr der Veranstaltung. Gibt die ESV dafür nichts heraus und antwortet nur für das laufende Jahr (9.3), steht dieses am Stand (`esvLizenzen.jahr`), am Bestand und hinter den Lizenzen im Dialog; ein Hinweis nennt beide Jahre und den Wortlaut der ESV. Ein Stand, der schon für das Jahr der Veranstaltung da ist, wird davon nicht überschrieben. Die Warnung zur Turnierleiterlizenz stützt sich nie auf ein anderes Jahr, sondern bittet, selbst zu prüfen.
  - Der Bestand merkt sich dazu das gefragte Jahr (`EsvBestand::beantwortet`) und gilt sieben Tage als Antwort, damit nicht jeder Vorgang neu lädt; mit dem Jahreswechsel endet das, weil die ESV dann für das neue Jahr antwortet.
  - Nennt die Liste keine Namen, wird der Name nicht verglichen, und die Stammdaten bleiben änderbar; wer hier noch keinen Namen hat, wird einzeln gefragt.
- Von selbst: Wird auf einer der beiden Seiten eine DTV-ID eingetragen oder geändert und das Feld verlassen, fragt das Programm die ESV zu dieser einen Person ab (`EsvIdPruefer`), sofern Adresse und Zugangsdaten hinterlegt sind. Die Lizenzen stehen danach unter der Tabelle und als Hinweis am Feld, eine fehlende Lizenz oder unbekannte ID in Rot. Name, Verein, LTV, Nation und WDSF-ID kommen dabei aus der ESV und sind außer der WDSF-ID danach gesperrt (seit 2026-12-26); mit einer anderen DTV-ID sind die Felder wieder frei. Ohne Zugang geschieht nichts, es gibt weder Rückfrage noch Meldung.
- „Wertungsrichter hinzufügen“ und „Person hinzufügen“ beginnen deshalb bei der ID (seit 2027-01-01): bei der DTV-ID, wenn die Veranstaltung ein DTV-Turnier oder noch kein Turnier hat; bei der WDSF-ID, wenn es kein DTV-, aber ein WDSF-Turnier gibt; sonst (nur TAF) beim Namen. Ist noch kein Name da und keine Abfrage unterwegs, führt Tab aus der ID zum Namen.
- Danach die WDSF: Hat die Person nach der Antwort der ESV eine WDSF-ID, folgt die Abfrage ihrer WDSF-Lizenzen (`schnittstelle-wdsf.md` „Bestand herunterladen und Lizenzen prüfen“).
- Gespeichert: Jeder Abruf (von selbst oder über den Knopf) legt den Stand an der Person ab (`esvLizenzen`: Lizenzen, Tag des Abrufs, Lizenzjahr, „der ESV unbekannt“), additiv in der Datei. Beide Seiten zeigen ihn in der Spalte „Lizenzen (ESV)“, der Tag des Abrufs steht als Hinweis am Feld. Beim Öffnen wird die ESV nicht gefragt, gezeigt wird der gespeicherte Stand. Mit einer geänderten DTV-ID verfällt er; ein Netz- oder Anmeldefehler lässt ihn unberührt.
- Nicht gebaut: eine Beurteilung, ob die Lizenz zum Turnier passt (Lizenzart gegen Turnierart und Klasse). Die Lizenzschlüssel der ESV sind dafür noch nicht am echten System gesehen worden.

### 9.9 Wertungsrichter aus dem ZWE-Portal

Das ZWE-Portal (Wertungsrichtereinsatz) gibt die Wertungsrichter einer Veranstaltung als Datei `*.zwex` aus. Knopf „Aus dem ZWE-Portal importieren …“ auf der Seite „Wertungsrichter“ (`src/esv/zweimport.*`), ohne Netz und ohne Zugangsdaten.

- Aufbau, abgelesen an einer einzigen Datei (`20260702-…_Export.zwex`, eine Beschreibung kennen wir nicht): JSON-Liste von Personen mit den Feldern der Lizenzträger der ESV: `id` (DTV-ID, bei Ausländern `null`), `wdsfMin`, `titel`, `vorname`, `nachname`, `club` (`name`, `ltv` als Schlüssel), `staat`, `lizenzen`, dazu `turniere`.
- Neue Personen kommen in der Reihenfolge der Datei dazu, mit der nächsten freien Kennung. Wer schon in der Liste steht (gleiche DTV-ID, ohne sie gleicher Name), wird ergänzt und behält Kennung und Zuteilungen. Entfernt wird niemand.
- Angaben aus der ESV gehen vor: Stammdaten mit `ausEsv` bleiben stehen, Lizenzen auch, wenn die ESV sie für dasselbe oder ein späteres Jahr nannte. Die übrigen Felder bleiben von Hand änderbar.
- Lizenzen stehen an der Person wie nach einem Abruf (`esvLizenzen`), mit `quelle` = `ZWE` (additiv in der Datei); der Hinweis am Feld nennt Herkunft und Tag des Einlesens. Das Lizenzjahr nennt die Datei nicht: Es gilt das Jahr des Datums am Anfang des Dateinamens, sonst das der Veranstaltung.
- Bei Ausländern steht im Export das Land als Verein. Es wird nicht übernommen, sonst gälten zwei Richter eines Landes als Richter desselben Vereins (TSO D 8.3.3).
- Danach die ESV (2026-12-26): Sind Adresse und Zugangsdaten hinterlegt, fragt das Programm alle eingelesenen Personen mit DTV-ID in einem Abruf ab: über die Gesamtliste der Lizenzträger, sieben Tage aus dem örtlichen Bestand (9.8). Es gelten die Angaben der ESV wie beim Eintragen einer DTV-ID (9.8), die Felder sind danach gesperrt. Die Meldung unter der Tabelle nennt, wer vom Export abweicht, der ESV unbekannt ist oder dort keine Lizenz hat; alle Namen stehen im Hinweis zur Meldung. Lehnt die ESV den Zugang ab oder ist sie nicht erreichbar, endet die Prüfung mit der ersten Antwort und der Import bleibt stehen. Ohne Zugang gibt es weder Anfrage noch Meldung.
- `turniere` war in der gesehenen Datei bei allen leer. Ist etwas eingetragen, sagt das die Meldung; die Zuteilung wird nicht übernommen.
- Geprüft: `tst_zweimport`, Selbsttest. Mit einer echten Datei: `TZ_ZWEX=<Pfad> tst_zweimport echteDatei`. Echte Exporte enthalten Personendaten und gehören nicht ins Repository.

### 9.7 Geprüft und nicht geprüft

Geprüft gegen den Nachbau (`tst_esvclient`, Selbsttest der Oberfläche): Pfade, Köpfe und Medientypen, alle Fehlercodes der Doku, `multipart`, Schutz der Zugangsdaten, Import.

Nicht geprüft, weil nur mit Kennschlüssel und echter Gegenstelle möglich:

- Das Testsystem und jeder Aufruf mit Anmeldung.
- Die tatsächliche Form der Antworten. Die Doku zeigt keine Beispiele; wo Text und Schema sich widersprechen (`flaechenID`/`flaechenId`, `nachame`/`nachname`, `bemerkung`/`bemerkungen`, `meldungen`/`startmeldungen`, `startsperre`/`startersperre`), liest das Programm beide Schreibweisen.
- Bedeutung von Code 603 für den Ablauf (das Programm meldet ihn als Fehler mit dem Text der Doku).
- Verhalten bei Zwischenständen in 2.0.0-wip und Grenzen für Größe und Häufigkeit der Anfragen (die Doku nennt keine).

Erster Schritt mit Kennschlüssel: `ESV_BASIS=https://ev-qa.tanzsport-portal.de`, dann `esv_abfrage pruefen`, `veranstaltungen`, `veranstaltung`, `startliste` gegen das Testsystem, danach ein Ergebnis mit einer Turnier-ID des Testsystems.

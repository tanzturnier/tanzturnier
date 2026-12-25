# Digitale Wertung („Digis“) – Machbarkeitsnachweis

Stand 2026-12-19. Wertungsrichter werten auf dem eigenen Handy oder Tablet im Browser. Der Turnierrechner nimmt die Bögen an.
Dieselbe Seite läuft auch in der App für Android und iOS mit Sperre gegen Verlassen (`digi-app.md`).
Architektur der Kommunikation zwischen Digi und Turnierrechner: `architektur/digi-kommunikation.md`.

## Im Turnierfenster

Im Turnierfenster im Reiter **Digis** die passende Netzwerkadresse wählen. Den QR-Code mit den Geräten scannen und die PINs über **PINs anzeigen** kurz einblenden. Beim Verlassen des Reiters werden sie ausgeblendet. Für die App gibt ein Knopf die PINs des Turniers frei (die Freigabe einer Runde tut das mit), **Digis …** zeigt die gemeldeten Geräte (`digi-app.md`).

**Runde freigeben** öffnet die aktuelle Wertung für die eingeteilten Wertungsrichter. Kreuzrunden benötigen Einzelkreuze. Der erste übernommene Bogen markiert die Runde als digital. Bereits manuell ausgefüllte Zettel sind vor Überschreiben geschützt. Die Tabelle zeigt Verbindung, Kontakt, Akku, Tanzfortschritt und erfasste Bögen. Über **Runde sperren** lässt sich die Annahme unterbrechen.

Für eine Korrektur die Zeile auswählen, **Name am Turnierrechner** und **Begründung** (Pflicht) eintragen und bestätigen. Die bisherige Spalte wird aus der Wertung entfernt und der Bogen am Gerät zur Bearbeitung geöffnet. Erst die erneute Abgabe übernimmt die Werte wieder. Über **Zur Wertung im Ablauf** die Eingaben kontrollieren und mit **Weiter** auswerten. Beim Schrittwechsel endet die Freigabe.

**WR-PIN-Liste drucken …** öffnet die Vorschau: je Wertungsrichter eine Karte zum Ausschneiden mit Kürzel, Name, PIN und persönlichem QR-Code (gewählte Adresse + Einmal-Token; nach einer Anmeldung gilt nur noch die PIN). **Protokoll …** zeigt das Protokoll der digitalen Wertung mit Filter nach Wertungsrichter und Runde, das Ergebnis der Kettenprüfung und **Drucken …** („Protokoll der digitalen Wertung“ je Runde, über die Vorschau).

### Dauerhafter Zustand und Neustart (R4)

Sobald die Veranstaltung in einer Datei liegt, schreibt der Turnierrechner den Digi-Zustand daneben:

| Datei | Inhalt |
|---|---|
| `<name>.digi` | PINs, Einmal-Tokens, Sitzungen, Freigaben (ID + Fingerabdruck), Entwürfe mit Revision und Gerät, abgesendete Bögen mit Zeit und Gerät, Anker des Protokolls (letzte Nummer, letzter Hash) |
| `<name>.digiprotokoll` | Protokoll der digitalen Wertung, nur anhängend (siehe unten) |

- `.digi` wird atomar ersetzt (`QSaveFile`), entprellt höchstens 250 ms nach einer Änderung; Absenden, Freigabe, Sperre, Entsperren und neue PINs sofort. Beim Beenden und beim Veranstaltungswechsel wird Ausstehendes noch geschrieben. Eine Abgabe wird erst quittiert, wenn sie in der Datei steht; nach einem Schreibfehler versucht es der Rechner alle 2 s erneut.
- Neustart oder erneutes Öffnen: PINs, Freigaben (gleiche Freigabe-ID), Entwürfe, abgesendete Bögen und Sitzungen sind wieder da. Geräte arbeiten ohne neue Anmeldung weiter; ein Browser-Entwurf (localStorage, Schlüssel mit Freigabe-ID) wird automatisch wieder zugeordnet. Ein neuerer lokaler Entwurf gewinnt über die Revision, ein älterer wird abgelehnt (`veraltet`). Hat der Rechner einen Entwurf quittiert, aber vor dem Schreiben verloren, sendet das Gerät ihn beim nächsten Abgleich erneut.
- Fehlt nach einem Absturz ein abgesendeter Bogen in der Veranstaltungsdatei, holt das Programm ihn beim Öffnen nach (gleiche Prüfungen wie beim Absenden, Eintrag `nachgeholt`).
- Veranstaltungswechsel und Öffnen laden den Zustand der Veranstaltung. Speichern lädt nie: erstes Speichern und „Speichern unter“ nehmen Zustand und Protokoll an den Namen mit; vorhandene (auch verwaiste) Begleitdateien am Ziel werden in `*.ersetzt-<zeit>` umbenannt. „In den Papierkorb“ in der Auswahl nimmt `.digi` und `.digiprotokoll` mit.
- Ohne Datei (neue, noch nie gespeicherte Veranstaltung) bleibt der Zustand im Speicher und wird beim ersten Speichern samt Protokoll angelegt.
- Eine unlesbare `.digi` wird in `*.defekt-<zeit>` umbenannt, nie überschrieben; der Reiter Digis zeigt den Hinweis.
- PINs stehen im Klartext in `.digi` (die WR-PIN-Liste muss jederzeit neu druckbar sein), die Datei wird nur für den Besitzer les- und schreibbar angelegt (unter Windows wirkungslos). Begleitdateien nicht mit der Veranstaltung weitergeben.

### Protokoll der digitalen Wertung (R17)

Eine JSON-Zeile je Ereignis mit `nr` (laufend), `zeit` (ISO mit Millisekunden und Zone), `ms`, `art`, `text` (lesbar) und `vorher` (SHA-256 über die Rohbytes der Vorzeile). Ereignisse:

| `art` | Inhalt |
|---|---|
| `anmeldung`, `anmeldung_fehlgeschlagen`, `anmeldung_gesperrt`, `anmeldung_abgewiesen`, `abmeldung` | Wertungsrichter, Weg (PIN/QR), Gerätekennung, Adresse, Fehlversuch-Nr.; eingegebene PINs/Tokens nie |
| `verdraengt` | altes und neues Gerät mit Adresse |
| `freigabe`, `freigabe_ersetzt`, `sperre`, `bogen_verworfen` | Runde, Freigabe-ID, Fingerabdruck; verworfene Bögen mit Werten |
| `entwurf` | Revision, Zahl gesetzter Werte, Änderung je Zelle `{tanz, startnummer, alt, neu}` |
| `absendung`, `korrektur` | vollständiger Bogen und `pruefsumme` (`sha256:` über den kompakten Bogen), bestätigte Abweichung |
| `entsperrt` | `wer` (Name am Turnierrechner) und `begruendung` (Pflicht) |
| `uebernahme`, `nachgeholt` | Übernahme ins Veranstaltungsmodell ja/nein |
| `abgabe_nicht_gespeichert` | Abgabe wegen eines Schreibfehlers nicht angenommen, einmal je Störung |
| `digi_bindungen_geloest` | Ablage stammt von einem anderen Rechner, Zahl der gelösten Zuordnungen |
| `ablage_*`, `pins_neu`, `protokoll_abgerissen` | Anlegen/Laden/Umzug der Ablage samt Prüfergebnis, neue PINs, beim Absturz abgerissene Zeile (abgetrennt, Inhalt base64 aufbewahrt) |

`pruefeDigiProtokoll(inhalt, ankerNr, ankerHash)` prüft die Kette: geänderte, entfernte oder eingefügte Zeilen fallen an der Folgezeile auf, ein abgeschnittenes oder geändertes Ende über den Anker in `.digi`. Geprüft wird beim Laden (ein Befund wird in `.digi` vermerkt und bleibt bei jeder späteren Prüfung sichtbar, auch nachdem stimmig weitergeschrieben wurde; eine beim Absturz abgerissene letzte Zeile gilt nicht als Befund), beim Öffnen des Protokolls und beim Drucken. Grenze: Wer beide Dateien gemeinsam neu schreibt, kann eine stimmige Kette erzeugen (keine Signatur, siehe arc42 R17).

## Ablauf

1. Der Turnierrechner startet den eingebauten Webserver (HTTP auf Port P, WebSocket auf P+1).
2. Auf dem Turnierrechner unter `http://localhost:P/verwaltung/digis`:
   - QR-Code der Server-Adresse (alle LAN-Adressen, die bevorzugte zuerst, VPN-Tunnel zuletzt),
   - WR-PIN-Liste mit je einem QR-Code pro Wertungsrichter (Adresse + Einmal-Token),
   - Runden freigeben/sperren,
   - Gerätestatus.
3. Der Wertungsrichter scannt den QR-Code mit der normalen Kamera-App, die Seite `/digi` öffnet sich.
   - Persönlicher QR-Code: sofort angemeldet.
   - Adress-QR-Code oder Adresse von Hand eingetippt: PIN (6 Ziffern) auf der eigenen Zifferntastatur der Seite eingeben.
4. Ist der Wertungsrichter schon auf einem anderen Gerät angemeldet, fragt die Seite nach. Erst nach „Dieses Gerät übernehmen“ wird das alte Gerät abgemeldet; es zeigt dann einen Hinweis.
5. Der Turnierrechner gibt eine Runde frei. Das Gerät fragt alle 3 s nach und zeigt sie an.
   - Bei mehreren freigegebenen Runden zeigt es eine Auswahl.
6. Kreuzrunde:
   - je Tanz ein Reiter, die Paare gruppenweise (gespeicherte Auslosung, sonst eine Gruppe nach Nummern) als große Felder,
   - Zähler „4 von 6 Kreuzen“, „Weiter“ zum nächsten Tanz, dann die Übersicht.
7. Endrunde:
   - je Paar eine Zeile mit den Platzfeldern 1…n,
   - doppelt vergebene Plätze werden rot markiert, fehlende im Zähler genannt.
8. Absenden mit Rückfrage.
   - Kreuzzahl ≠ Vorgabe: Warnung mit ausdrücklichem „Trotzdem absenden“ (Entscheidung des Nutzers: „warnen, trotzdem werten“).
   - Endrunde: jeder Platz genau einmal, sonst kein Absenden.
9. Nach dem Absenden ist der Bogen gesperrt. Nur der Turnierrechner kann ihn zur Korrektur freigeben.
10. Der Server trägt den Bogen in seine Kopie der Veranstaltung ein (`Runde::wertungen`, Spalte des Wertungsrichters, `erfassteZettel`) und meldet `bogenAbgesendet`. Das Hauptfenster übernimmt den einzelnen Bogen mit `trageBogenEin` und stößt die übliche Speicherung an.

## Live-Ansicht und Geräteausfall

Im Turnierfenster unter **Digis** links einen Wertungsrichter wählen. Rechts erscheint sein letzter empfangener Bogen mit Uhrzeit. Ein Entwurf zählt erst nach dem Absenden. Auch bei getrennter Verbindung bleibt der letzte Stand lesbar.

Das Digi schickt Änderungen sofort. Läuft noch eine Übertragung, folgt direkt danach der neueste vollständige Stand. „Am Rechner gesichert“ bestätigt den Empfang im laufenden Programm. Bei Ausfall auf einem Ersatzgerät mit derselben PIN anmelden und die Übernahme bestätigen. Die alte Sitzung verliert den Schreibzugriff. Vor dem Weiterwerten die letzten Eingaben prüfen, besonders nach einem WLAN-Ausfall.

## Verhalten des Geräts

- Jede Eingabe liegt sofort im `localStorage` des Browsers, je Wertungsrichter und Freigabe-ID.
  - Bei verfügbarem Browserspeicher kann dieselbe Freigabe nach dem Neuladen fortgesetzt werden.
  - Entwürfe gehen mit Revisionszähler an den Server, verspätete ältere Stände werden verworfen.
- Ohne Verbindung wird lokal weitergewertet; Entwürfe und das Absenden werden automatisch nachgesendet.
  - Wiederholt wird nur bei Netzfehlern; Ablehnungen (gesperrt, verdrängt, Runde geändert) beenden den Versuch mit Hinweis.
- Kopfzeile: Grün/Rot-Anzeige der Serververbindung (grün = Antwort in den letzten 9 s); offline mit Zahl ungesendeter Bögen.
- Ein neues Gerät desselben Wertungsrichters übernimmt den Entwurfsstand vom Server.
- Kein Zoom und keine Textmarkierung beim schnellen Tippen.
- Eigene PIN-Tastatur, kein Kontextmenü.
- Rückfrage beim Schließen, solange etwas ungesendet ist.
- Hell/dunkel (nach Gerät oder fest) und drei Schriftgrößen, unter „Aa“.
- Bildschirm wach halten (Wake Lock) und Akkustand nur, wo der Browser es erlaubt: beides nur in sicherem Kontext (https oder localhost), über `http://192.168.…` also nicht. Siehe Sicherheitsannahmen.
- Deutsch oder Englisch, umschaltbar auf der Anmeldeseite und unter „Aa“; bis zur PIN Englisch bei WDSF-Turnieren und Deutsch bei DTV-Turnieren, danach die Sprache des Wertungsrichters (hinterlegt oder nach der Nation). Alle Texte stehen in einer Tabelle in `digi.js` (`TEXTE`), siehe `docs/mehrsprachigkeit.md`.

## Schnittstelle v1

Alle Antworten JSON. Fehler als `{"fehler": "<code>", "text": "<deutscher Text>"}` mit passendem HTTP-Status.
Geräte authentisieren sich mit `Authorization: Bearer <sitzung>`.

### Geräte

| Methode | Pfad | Inhalt | Antwort |
|---|---|---|---|
| GET | `/api/digi/v1/start` | ohne Anmeldung | 200 `{version, sprache}`: Sprache bis zur Anmeldung (`de`/`en`) |
| POST | `/api/digi/v1/anmelden` | `{pin \| token \| schein, geraet, ersetzen?}` | 200 `{version, sitzung, wertungsrichter:{id,kennung,name,sprache}}`; 401 `pin_falsch`/`token_ungueltig`/`schein_ungueltig`; 409 `bereits_angemeldet` `{andererVerbunden}`; 429 `zu_viele_versuche` `{sekunden}`; 400 `geraet_fehlt` |
| POST | `/api/digi/v1/abmelden` | – | 200 |
| GET | `/api/digi/v1/auftrag?akku=57&laedt=0` | – | 200 `{version, wertungsrichter, veranstaltung, runden:[Runde]}`; 401 `verdraengt`/`sitzung_unbekannt` |
| PUT | `/api/digi/v1/runde/<freigabe>/entwurf` | `{revision, werte}` | 200 `{revision, fertig}` oder `{veraltet:true}`; 403 `nicht_eingeteilt`/`fremde_spalte`; 404 `freigabe_unbekannt`; 409 `abgesendet`/`runde_geaendert`; 422 `werte_ungueltig` |
| POST | `/api/digi/v1/runde/<freigabe>/absenden` | `{revision, werte, bestaetigt?}` | 200 `{abgesendet:true}` (wiederholt mit gleichen Werten: `wiederholt:true`); 409 `warnung` `{warnungen:[…]}`; 422 `plaetze` `{meldungen:[…]}`; 503 `nicht_gespeichert` (Gerät wiederholt); sonst wie Entwurf |

`Runde`:

    {freigabe, turnierId, runde, passt, turnier, turnierEn, rundenName, rundenNameEn, art: "kreuze"|"plaetze", kreuzvorgabe,
     startnummern: [..],            // Reihenfolge der Spalten in "werte"
     taenze: [{name, nameEn, gruppen: [[nr..]..], ausgefallen: [nr..]}],
     bogen: null | {revision, werte, abgesendet, fertig,
                    eigen}}       // Stand stammt von diesem Gerät; false: ein anderes hat weitergewertet

`werte[tanz][starter]` folgt der Reihenfolge `startnummern`:
- Kreuzrunde: 1 = Kreuz, 0 = keins.
- Endrunde: Platz 1…n, 0 = offen.

Die Spalte (Wertungsrichter) ergibt sich allein aus der Sitzung. Ein mitgeschicktes `wertungsrichterId`, das nicht passt, wird abgelehnt.

### Turnierrechner (nur Loopback)

| Methode | Pfad | Inhalt |
|---|---|---|
| GET | `/verwaltung/digis` | Verwaltungsseite |
| GET | `/api/digi/v1/verwaltung/status` | `{status, runden, browser, adressen}`; `browser`: Werten im Browser erlaubt, sonst `adressen` leer |
| GET | `/api/digi/v1/verwaltung/pins` | `{pins:[{id,kennung,name,pin,anmeldeUrl}]}`; ohne `anmeldeUrl`, wenn der Browserweg aus ist |
| POST | `/api/digi/v1/verwaltung/freigabe` | `{turnierId, runde, frei}` → `{freigabe}` bzw. 422 mit `text` |
| POST | `/api/digi/v1/verwaltung/entsperren` | `{turnierId, runde, wertungsrichterId, begruendung, wer}`; ohne `begruendung` 422 `begruendung_fehlt` |
| POST | `/api/digi/v1/verwaltung/pins/neu` | neue PINs, alle Sitzungen enden |
| GET | `/api/digi/v1/verwaltung/qr?text=…[&format=png]` | QR-Code als SVG/PNG |

- Schreibende Aufrufe brauchen zusätzlich den Kopf `X-Tz-Verwaltung: 1`. Das erzwingt bei fremden Webseiten im Browser des Rechners eine CORS-Vorabprüfung, die der Server nie beantwortet.
- Der WebSocket auf Port P+1 meldet nur `{"ereignis":"geaendert"}` und `{"ereignis":"leitung"}`. Der Gerätestatus geht dort nicht hinaus, weil ihn jeder im Netz lesen könnte.

Versionierung: Pfad `/api/digi/v<N>/` und Feld `version`. Inkompatible Änderungen nur mit neuer Version; v1 bleibt dann eine Zeit lang parallel.

## Digi-App: Suche und Verbindung

Gilt nur für die App (`mobil/`). Der Browserweg mit QR-Code oder PIN über http bleibt davon unberührt. Er lässt sich im Reiter „Digis“ ausschalten; über http antwortet die Schnittstelle dann 403 `nur_app` (`architektur/digi-kommunikation.md`, 6.3).

### Suche

- Bonjour/DNS-SD, Dienst `_tanzdigi._tcp` in `local`. Der Rechner beantwortet die Suche selbst (`digisuche.cpp`), ohne Systemdienst.
- TXT-Einträge: `a` = IPv4-Adresse, `p` = HTTPS-Port, `k` = SHA-256-Fingerabdruck des Zertifikats (64 Hex-Zeichen, klein).
- WebSocket (TLS) liegt auf `p + 1`.
- Ein Rechner = `k` und `p`. Unter mehreren Adressen (Kabel und WLAN) nimmt die App eine davon.
- Ports: HTTP-Port + 100, also ab 8190. Sind sie belegt, das nächste Paar. Nie zufällig, weil die Seite nicht abgesendete Wertungen im Speicher ihres Ursprungs (Adresse und Port) hält.
- Vertrauen: Die App vergleicht das Zertifikat mit `k`. Bei der Adresseingabe von Hand (Notlösung) gilt der erste gesehene Fingerabdruck.

### Nachrichten

JSON als Text, Feld `art`. Beide Seiten senden jede Sekunde `puls`. Kommt 5 s lang nichts, gilt die Gegenseite als getrennt.

App → Rechner:

| `art` | Felder | Zweck |
|---|---|---|
| `hallo` | `version`, `geraet`, dazu alles aus `stand` | erste Nachricht, sonst trennt der Rechner nach 5 s |
| `stand` | `digi`, `name`, `system`, `app`, `ip`, `wlan`, `signal` (0–100, -1 unbekannt), `akku` (-1 unbekannt), `laedt`, `zustand` (`start`/`wertung`), `fest` (`null` oder `{kennung, rechner}`) | bei jeder Änderung |
| `puls` | – | Lebenszeichen |
| `pin` | `nr`, `pin` | Gehört diese PIN zu dir? |
| `werten` | `nr` | fest zugeordneter Wertungsrichter will ohne PIN beginnen |
| `loesen` | – | Bindung im Menü der Turnierleitung am Digi gelöst |
| `tschuess` | `bei` | wertet jetzt bei einem anderen Rechner, die Verbindung endet |

Rechner → App:

| `art` | Felder | Zweck |
|---|---|---|
| `hallo` | `version`, `kennung`, `rechner`, `veranstaltung` | Antwort auf `hallo` |
| `stand` | `turniere` `[{id, name, flaeche}]` (nur mit freigegebenen PINs), `wr` (`null` oder `{kennung, name}`), `bereit`, `name`, `freigaben` | sofort nach `hallo` und bei jeder Änderung |
| `puls` | `fest` | Lebenszeichen, beansprucht zugleich das Digi oder gibt es frei |
| `pin` | `nr`, `gefunden`, `schein`, `wr`, `turniere` bzw. `sekunden` | Antwort auf `pin` und `werten` |

- `geraet` ist für jeden Rechner eine andere: SHA-256 (hex) über `tzdigi-rechner|<k>|<Geheimnis>`, `k` ist der Fingerabdruck des Rechners. Das Geheimnis selbst bleibt im Gerät. `digi` ist die daraus gebildete Kurzform mit vier Zeichen, überall gleich. Der Rechner speichert und protokolliert nur eine daraus abgeleitete Kennung.
- `name` im `stand` des Rechners ist der dort vergebene Name („Tablet 3“). Die App speichert ihn und meldet ihn allen Rechnern.
- `freigaben` ändert sich mit jeder Freigabe; die Wertungsseite holt dann sofort ihren Auftrag.

### PIN und Schein

- PINs verlassen den Rechner nie. Die App schickt die eingegebene PIN an alle verbundenen Rechner, der zuständige meldet sich mit einem Schein. Melden sich mehrere, wählt der Wertungsrichter den Saal.
- Zuständig ist ein Rechner nur, wenn der Wertungsrichter zu einem Turnier mit freigegebenen PINs gehört.
- Bremse: 10 Fehler je Adresse in 60 s, dann 30 s Pause. Sie zählt getrennt von der Anmeldung.
- Schein: zufällig, 2 Minuten gültig, an das Digi gebunden, mit der Anmeldung verbraucht. Die App öffnet `https://<rechner>:<p>/digi#s=<Schein>`; die Seite meldet sich mit `{schein, geraet}` an.

### Feste Bindung an einen Rechner

- Der Rechner beansprucht das Digi mit jedem `puls` (`fest: true`), die App entscheidet: Der erste behält es, die anderen lesen im `stand`, wem es gehört.
- 60 s ohne Lebenszeichen des Besitzers: das Digi ist frei. Kommt er zurück, gilt die Bindung wieder, sofern sie niemand übernommen hat und gerade nicht woanders gewertet wird.
- Ein gebundenes Digi zeigt nur Turniere seines Besitzers und fragt nur ihn nach der PIN. Seinen Zustand meldet es weiter allen.
- Lösen: am Besitzer (`fest: false`) oder im Menü der Turnierleitung am Digi (`loesen`).
- Erfährt ein Rechner, dass das Digi einem anderen gehört, gibt er Anspruch und Zuordnung auf und schreibt es ins Protokoll.
- Einem Wertungsrichter fest zugeordnet: Das Digi ist damit auch gebunden. `wr` steht dauerhaft auf der Startseite; mit `bereit: true` beginnt die Wertung ohne PIN.

### Ende der Runde

- `Runde` trägt `rundeFertig`: Bogen abgesendet, bei absoluter Wertung die Bögen aller Tänze.
- Die Seite zeigt dann die Quittung und kehrt nach 10 s oder mit „Fertig“ zur Startseite zurück. Dabei meldet sie sich ab.
- Solange auf dem Gerät noch etwas Ungesendetes liegt, bleibt sie stehen.
- Während der Wertung hält die App nur die Verbindung zu diesem Rechner.

## Einbindung in die Oberfläche (C++)

`Webserver::digi()` liefert den `DigiDienst` (`src/server/digidienst.h`), ohne Widgets:

- `gibFrei(turnierId, rundenIndex, &fehler)` / `sperre(...)` / `entsperreBogen(t, r, wr, begruendung, wer)`
- `setzeAblage(veranstaltungsPfad)`, `speichereAblage()`, `ablageFehler()`, `protokoll()`, `pruefeProtokoll()`, `meldeUebernahme(...)`, `meldeAbgesendeteNach()` und das Signal `protokollErweitert()` (Ablage in `digiablage.cpp`, Kette in `digiprotokoll.h`)
- Druck: `wrPinListe(...)` und `digiProtokollListe(...)` in `src/druck/digilisten.h`; die App reicht die QR-Modulmatrix hinein, `druck` hängt nicht von `server` ab.
- `freigaben()` und `bogen(t, r, wr)` (Entwurf/abgesendet je Wertungsrichter)
- `pinListe()`, `pin(wr)`, `anmeldeToken(wr)`, `erzeugePins()`
- `status()` als JSON (Schritt „Digis“: Wertungsrichter, verbunden, letzter Kontakt, Akku, Fortschritt, abgesendet) und das Signal `statusGeaendert()`
- Das Hauptfenster prüft Abgaben und Korrekturen am aktuellen Modell und verarbeitet die Signale `bogenAbgesendet` und `bogenEntsperrt`.
- freie Funktionen:
  - `digiAdressen(port)` (Adressen für den QR-Code),
  - `qr::erzeuge(text)` mit `qr::alsSvg`/`qr::alsPng` (`src/server/qr/qrcode.h`),
  - `trageBogenEin(v, bogen)`.

Jede Freigabe merkt sich einen Fingerabdruck: Startnummern, Tänze, Wertungsrichter, bei AJS die Festlegung und seit 2026-12-21 den Schnappschuss der Bausteine der Runde (`bausteinAbdruck`, Regel-Engine Schritt 6; nur am Rechner, die Geräte sehen ihn nicht, `kDigiSchnittstelle` bleibt 1; leer = nicht geprüft, z. B. Freigaben aus einer älteren `.digi`). Ändert die Oberfläche die Runde danach:
- Die Freigabe gilt als „geändert“.
- Geräte können nicht mehr absenden.
- Es wird nichts in falsche Zellen geschrieben.
- Erneutes Freigeben erzeugt eine neue ID; nicht mehr passende Bögen werden verworfen.

Kreuzsummen-Runden (`Eingabeart::Kreuzsumme`) lassen sich nicht freigeben.

## Sicherheitsannahmen und was für den Echtbetrieb fehlt

Annahmen des Machbarkeitsnachweises:
- Geschlossenes lokales Netz (eigenes WLAN des Turniers). Browser: unverschlüsseltes HTTP, wer mitlauscht, sieht PINs, Sitzungen und Wertungen; der Weg ist abschaltbar. App: alles über TLS.
- Die Antworten der Suche sind nicht unterschrieben. Wer im Netz einen falschen Turnierrechner ausgibt, bekäme eingegebene PINs zu sehen. Den Zugang zum Netz regelt der Veranstalter; fest gebundene Digis fragen nur ihren Rechner, erkannt am Fingerabdruck.
- PIN: 6 Ziffern je Wertungsrichter, zufällig je Veranstaltung. Nach 5 Fehlversuchen je Adresse 30 s Sperre.
- QR-Token: einmal gültig, steht im Adressteil hinter `#` und wird deshalb nicht in Server-Anfragen mitgeschickt. Die Seite entfernt es nach dem Lesen.
- PIN-Liste, Verwaltung und QR-Erzeugung nur vom Turnierrechner selbst (Loopback-Prüfung `istLokaleAdresse`, auch `::ffff:127.0.0.1`).
- Zustand (PINs, Tokens, Sitzungen, Freigaben, Bögen) dauerhaft in `<name>.digi`, PINs im Klartext mit Rechten nur für den Besitzer (siehe oben). Ohne gespeicherte Veranstaltungsdatei nur im Speicher.

Für den Echtbetrieb fehlt:
- TLS für den Browserweg (eigenes Zertifikat bzw. lokale CA). Erst damit gibt es dort Wake Lock, Akkustand und `crypto.randomUUID`. In der App ist TLS gebaut.
- Prüfsumme je Wertungsrichter und Runde nach WDSF („scoring checksum“, Q-CHK in `anforderungen-wdsf.md`), Signatur des Wertungsrichters nach jeder Runde (WDSF 7.3/7.4), Druck auf den Wertungsbögen.
- Helpmarks (WDSF 7.6/7.7), Lifts („L“) in der Endrunde, Behandlung ausgefallener Paare in der Endrunde (zurzeit nur markiert).
- Signatur oder externe Verankerung des Protokolls (die Hash-Kette erkennt Änderungen, verhindert aber kein vollständiges Neuschreiben beider Begleitdateien).
- Vorsitzenden-/Chairman-Funktionen (Freigabe, Korrektur, Einsicht) und die Rechte dazu.
- Mehrere Säle/Server im Browser: je Rechner eine eigene Adresse. In der App gebaut.

## Abgrenzung Browser ↔ App

- Die App (`mobil/`, `digi-app.md`) zeigt dieselbe Seite und nutzt dieselbe Schnittstelle v1. Die Seite erkennt sie an `TanzturnierDigi/` in der Browserkennung; den Akkustand meldet sie über `setzeAkku(stand, laedt)`.
- Was die App zusätzlich kann: Turnierrechner selbst finden, mehrere Säle zugleich, TLS mit angeheftetem Zertifikat, feste Bindung und Zuordnung, Bildschirm wach halten, Akkustand, Sperre gegen Verlassen. Offen: Signatur.
- Die Weboberfläche bleibt als Rückfall für fremde Geräte.

## Tests und Prüfungen

- `tst_qrcode`:
  - Reed-Solomon gegen das Norm-Beispiel „01234567“ 1-M,
  - Format- und Versionsbits gegen die Normtabellen,
  - Blocktabelle gegen die aus der Matrix gezählten freien Module,
  - Versionswahl,
  - Funktionsmuster,
  - eingefrorene Muster, die vorher mit Apple Vision dekodiert wurden: alle 8 Masken, Versionen 1, 6, 7 und 10 sowie eine URL.
- `tst_digi`: Anmeldung (PIN, Token, Verdrängen mit Rückfrage), Rechte, Kreuz- und Endrunde über HTTP bis ins Modell, Warnung, doppeltes Absenden, Sperre und Korrektur, geänderte Runde, Verbindung mit gestellter Uhr, Fehlversuche, WebSocket-Ereignis.
- `tst_digisuche`: DNS-SD-Fragen lesen, Antworten bauen, kaputte Pakete. Nicht auf Port 5353.
- `tst_digiverbindungen`: Begrüßung, Lebenszeichen, PIN-Frage mit Bremse, Schein, Bindung zwischen zwei Rechnern, Zuordnung.
- `digi_testserver`: mehrere Rechner nachstellen, Befehle über die Standardeingabe (Kopf der Datei). Antwortet nur mit `suche` im Netz.
- `tst_digiablage`: Neustart-Rundgang (Zustand schreiben, Dienst neu erzeugen, PINs/Freigabe-ID/Entwürfe/Bögen/Sitzung/Token gleich; älterer Entwurf abgelehnt, neuerer übernommen; Entprellung ≤ 1 s), Protokollinhalt (Zellen­änderungen, Prüfsumme, Pflichtbegründung, keine PINs), Manipulation (geänderte/entfernte Zeile, abgeschnittenes/geändertes Ende über den Anker), abgerissene Zeile, Veranstaltungswechsel, „Speichern unter“, defekte `.digi`.
- `tst_digilisten`: WR-PIN-Liste (8 Karten je Blatt, PIN, QR-Code je Wertungsrichter, PDF) und Protokolldruck.
- `tests/digi-live.mjs`: zusätzlich Neustart des Rechners mit verlorener Quittung (Gerät sendet erneut).
- Selbsttest „Digi-Ablage“: Öffnen → Freigabe/Entwurf/Abgabe → PIN-Liste und Protokoll über die Vorschau → Schließen/Öffnen mit gleichem Zustand → Absturzfall nachgeholt.
- `digi_testserver [port]`: Testserver mit erfundener Veranstaltung für Browser-Prüfungen.

## Offene Punkte

- Echte Geräte (Android-Chrome, iOS-Safari, ältere Tablets) ungeprüft; geprüft nur mit headless Chrome in Handy- und Tabletgröße über die LAN-Adresse.
- Die automatische Weiterleitung zum Ergebnis ist offen. Der Ablauf bleibt zur Kontrolle bei der Wertung.
- „Direkt zum Ergebnis“: automatisch weiter, sobald alle Bögen da sind. Noch nicht gebaut.

## AJS (Entwurf, nicht gebaut, 2026-12-20)

Schnittstelle und Datenformat für die absolute Wertung auf dem Tablet. Gebaut ist nur die Erfassung von Papierzetteln (`src/app/ajsdialog.*`).

- **Freigabe:** je AJS-Runde, Tanz und WR; der WR sieht nur die Komponenten seiner Gruppe (`ajsKomponentenDerGruppe`). Die Freigabe trägt Fassung und Verfahren (`ajs.regeln.fassung`, `verfahren`), Wertebereich und Raster, damit das Tablet nichts außerhalb des Rasters zulässt.
- **Abruf** `GET /api/ajs/<turnier>/<runde>/<tanz>` (mit Sitzungs-Token wie bei Kreuzen): `{"fassung":"3.0","verfahren":"ajs-3","art":"gruppe|solo","komponenten":["TQ","PS"],"werte":{"min":100,"max":1000,"schritt":25},"paare":[101,102,…],"entwurf":{…}}`.
- **Absenden** `POST` desselben Pfads: `{"wertungen":[[nr,w1(,w2)],…],"entwurfsnummer":n}` – Werte in Hundertsteln, `w2` nur im Solotanz. Der Server prüft Vollständigkeit und Raster (`pruefeAjsWert`) und übernimmt über `setzeAjsWertung` (gleiches Format wie die Speicherung `ajs.wertungen` = `[tanz, nr, wr, w1(, w2)]`).
- **Korrektur, Protokoll, Übernahme:** wie bei Kreuzrunden (Digi-Ablage, verkettetes Protokoll); Ereignistyp `ajs-abgesendet` mit Prüfsumme der Werte.
- **Nicht gezeigt:** Ergebnisse anderer WR, Mediane, Toleranz (keine Beeinflussung).
- Offen: Bedienung für 2 Werte je Paar im Solotanz im Stehen; Zifferntastatur mit Raster 0,25.

# Architekturdokumentation „Tanzturnier" (arc42)

| | |
|---|---|
| Stand | 2026-12-20 |
| Programmversion | Zeitpunkt des Git-Commits in MEZ, Schema JJ.MMTT.HHMM (`cmake/Version.cmake`, vor `project()` eingebunden); gleicher Commit = gleiche Nummer auf allen Systemen; jeder Paketbau konfiguriert neu |
| Vorlage | arc42, alle 12 Abschnitte |
| Arbeitstitel | „Tanzturnier" (endgültiger Name offen) |

Kennzeichnung in diesem Dokument:

- **[gebaut]**: im Code vorhanden und durch Build/Tests/Selbsttest geprüft (Prüfumfang steht jeweils dabei).
- **[teilweise]**: im Code vorhanden, aber unvollständig oder nicht im Echtbetrieb geprüft.
- **[geplant]**: nicht gebaut. Nur Vorgabe oder Entwurf.
- **[offen]**: aus Code und Doku nicht belegbar. Muss geklärt werden.

## Pflege dieses Dokuments

- Das Dokument beschreibt den **tatsächlichen** Stand im Repository. Wünsche stehen nur als [geplant] darin.
- Jede Architekturänderung passt dieses Dokument **im selben Arbeitsgang** an, zum Beispiel:
  - neues Modul oder neue Abhängigkeit zwischen Modulen
  - Änderung am Dateiformat (`kFormatVersion`), an einer Schnittstelle (Digi-API, ESV, HTML)
  - neue Betriebsart (z. B. Mehrplatz) oder neue Nutzerentscheidung in `src/kern/annahmen.h`
  - eine Statusänderung von [geplant] nach [teilweise] oder [gebaut]
- Neue Entscheidungen kommen als ADR in Abschnitt 9, neue Risiken in Abschnitt 11.
- Jede Änderung bekommt eine Zeile im Änderungsverlauf am Ende.
- Detailwissen bleibt in den Fachdokumenten unter `docs/`. Hier stehen nur Überblick und Verweise.
- Keine echten Personennamen, keine Zugangsdaten, keine Aufwandsschätzungen.

---

## 1 Einführung und Ziele

### 1.1 Aufgabenstellung

- Software für das Turnierbüro bei Tanzsportturnieren, vorrangig DTV-Einzelwettbewerbe (Paare).
- Deckt den Ablauf von der Veranstaltung bis zum Ergebnis ab:
  - Veranstaltung und Stammdaten (Starter, Wertungsrichter, Offizielle, Flächen, Panels)
  - Check-in mit Nachmeldung
  - geführter Turnierablauf: Prüfung vor dem Start → Check-in → Rundenermittlung/Auslosung → Wertung → Qualifikation (Schnitt) → Endrundenergebnis → Turnierende
  - Auswertung: Kreuzrunden und Skating-System (Regeln 1–11)
  - Druck aller Listen, nur über die Vorschau
  - Ergebnisausgabe: statische Webseiten, ESV-Ergebnisdatei
- Wertung auf Papier (Eingabe im Büro) **und** digital („Digis": Wertungsrichter werten im Browser des eigenen Geräts).
- **Eine Datei je Veranstaltung** (eigenes JSON-Format). Andere Turnierformate liest und schreibt das Programm nicht.
- **Offline lauffähig:** kein Internet und keine Cloud nötig. Digis laufen über das eigene Hallennetz.
- Richtungsentscheidung 2026-12-19: Das Programm bleibt eigenständig neben der Verbandssoftware des DTV, als Offline-Lösung für den Hallenbetrieb.

### 1.2 Qualitätsziele

| Prio | Qualitätsziel | Bedeutung hier |
|---|---|---|
| 1 | Regelkonformität | Ergebnisse nach TSO des DTV (ab 01.01.2027 TSO 2027). Eine DTV-Zertifizierung wird angestrebt. Nach TSO C 16.1 ist sie Voraussetzung für den Einsatz bei DTV-Turnieren. |
| 2 | Datensicherheit am Turniertag | Kein Datenverlust durch Absturz, Stromausfall oder Geräteausfall. Abgesendete Wertungen müssen sicher in der Veranstaltungsdatei landen. |
| 3 | Nachvollziehbarkeit | Jede Wertung, jeder Schnitt, jede Entscheidung des Turnierleiters soll mit Zeitpunkt und Begründung erkennbar sein (Vermerke, Turnierbericht). |
| 4 | Bedienbarkeit unter Zeitdruck | Geführter Ablauf mit gesperrtem „Weiter" und genanntem Grund. Keine stillen Automatismen (kein Autodruck, keine automatische Neuauslosung). |
| 5 | Plattformunabhängigkeit | macOS, Linux und Windows aus einem Quellstand. |
| 6 | Sparsamkeit (alte Hardware) | Flüssiger Betrieb auf rund zehn Jahre alten Rechnern: Zweikerner, 4 GB Arbeitsspeicher, Festplatte statt SSD, keine Grafikkarte nötig. Messbare Grenzen in 10.2 (Q13–Q17). Vorgabe des Nutzers vom 2026-12-19. |

### 1.3 Stakeholder

| Rolle | Erwartung an das System |
|---|---|
| Turnierleitung (Turnierleiter, Beisitzer) | Regelkonforme Vorschläge (Schnitt, Nachrücken), eigene Entscheidung mit Begründung, Turnierbericht |
| Turnierbüro/Protokoll | Schnelle Eingabe der Zettel, sichere Auswertung, Druck, Speichern ohne Nachdenken |
| Check-in | Paar schnell finden, Anwesenheit, Nachmeldung, Startnummer drucken |
| Wertungsrichter | Einfache Wertungsbögen (Papier oder Digi), Korrektur nur über den Turnierrechner |
| Chairperson | Aufsicht über das Wertungsgericht |
| Paare/Öffentlichkeit | Aushänge, Ergebnisseiten im Web, Monitoranzeige; Schutz persönlicher Angaben |
| DTV / ESV | Ergebnisdatei im ESV-Format, später Upload; Zertifizierung |
| WDSF | Ergebnis-API v2, lesen und Ergebnisse hochladen |
| Entwickler | Testbarer Fachkern, klare Schichten, nachvollziehbare Entscheidungen |

---

## 2 Randbedingungen

### 2.1 Technisch

| Randbedingung | Erläuterung |
|---|---|
| Qt ≥ 6.8, C++20 | Module Core, Gui, Widgets, PrintSupport, Network, WebSockets, Test (`find_package(Qt6 6.8 …)`), dazu die privaten Header von Gui für QRhi (ADR-24). |
| Windows 10/11, 64 Bit | Untergrenze durch Qt 6: kein Windows 7/8/8.1, kein 32-Bit-Windows. Genauer Mindeststand von Windows 10 für die verwendete Qt-Fassung ist beim Windows-Build nachzuschlagen [offen]. Ein Rückschritt auf Qt 5 für ältere Systeme ist verworfen. |
| CMake ≥ 3.21, Ninja | Presets `mac`, `linux`, `windows` (MSVC), `windows-mingw` in `CMakePresets.json`. |
| Warnungen | GCC/Clang `-Wall -Wextra -Wpedantic`, MSVC `/W4 /utf-8 /permissive-`. Keine Warnung wird zum Fehler. |
| Kein Cloudzwang | Alles läuft auf dem Turnierrechner. Netz nur im eigenen Hallennetz (LAN/WLAN). Einzige Ausnahme: das Hochladen der Ergebnisseiten auf den Vereinsserver, nur wenn eingeschaltet (ADR-20); fällt es aus, läuft das Turnier weiter. |
| Deutsche Bezeichner | Code, Kommentare und Oberfläche auf Deutsch, Namensraum `tz`. |
| Fachkern ohne Qt | `src/kern` ist reines C++ ohne Qt-Abhängigkeit. |
| OpenSSL ≥ 3.0 (libcrypto) | Pflicht seit 2026-12-19 für `src/netz`: erzeugt Schlüssel und Zertifikat für die verschlüsselte Mehrplatz-Verbindung (ADR-16). Fehlt es, bricht CMake mit Anleitung ab. macOS: Homebrew-Pfad über `brew --prefix openssl@3`. Lizenz: Apache 2.0; verträglich mit Qt unter LGPLv3/GPLv3. Beim Paketbau muss OpenSSL mitgeliefert werden: macOS `.app` mit `libcrypto`/`libssl` im Bundle (Qts TLS-Backend lädt `libssl` zur Laufzeit), Linux über die Systempakete oder im `.tar.gz`, Windows die OpenSSL-DLLs neben der `.exe`. Lizenztext und NOTICE beilegen. Noch nicht in `paket/` umgesetzt (R23). |
| libcurl ≥ 7.84 mit libssh2 (optional) | Seit 2026-12-21 für das Hochladen der Webseiten (`src/upload`, ADR-20): SFTP über libssh2, FTPES über OpenSSL bzw. das TLS des Systems. CMake-Option `TANZTURNIER_UPLOAD` = `AUTO` (Vorgabe: mit, wenn ein libcurl mit SFTP und FTPS gefunden wird, sonst Warnung und ohne Hochladen), `ON` (Pflicht, sonst Abbruch mit Anleitung), `OFF`. macOS: System-curl kann kein SFTP, deshalb Homebrew `curl` (keg-only, `CURL_ROOT` wird automatisch gesetzt). Windows: vcpkg `curl[ssh,ssl]`. Linux: `libcurl4-openssl-dev`, `libssh2-1-dev`. Lizenzen: curl (MIT-artig), libssh2 (BSD-3); verträglich. Mitgeliefert: macOS im Bundle (macdeployqt, Prüfung in `paket/mac/paket.sh`), Windows DLLs neben der `.exe`, Linux vom System (Laufzeitpaket `libcurl4t64`, nicht im `.tar.gz` und `.deb`, weil libcurl viele eigene Bibliotheken nachzieht); `.rpm` und AppImage mit schlankem libcurl aus dem Debian-Quelltext, weil Fedora und openSUSE ohne libssh2 bauen. Für Kennwörter zusätzlich Security.framework (macOS), `advapi32` (Windows), libsecret (Linux, optional). |

### 2.2 Organisatorisch und rechtlich

- **Eigenständige Entwicklung** nach TSO- und WDSF-Regelwerk.
  - Kein Dekompilieren und kein fremder Code.
  - Keine Übernahme von Inhalten (Vorlagen, Hilfetexte, Vereinsdatenbank), keiner Lizenzlogik und nicht des Erscheinungsbilds.
- **ESV und WDSF.** Abruf ist frei, der Versand braucht das Lizenzmodul des Verbands (ADR-26). Der Versand ist nur gegen Nachbauten geprüft.
- **Personendaten.** Echte Personendaten kommen nie ins Repository oder in Tests.
- **Druck nur über Vorschau.** Kein Autodruck, auch nicht beim Check-in (Nutzerentscheidung, `src/kern/annahmen.h`).
- **Regelquellen.** Testfälle stammen aus öffentlichen Quellen (TSO Anhang 2, öffentliche Skating-Beispiele), nicht aus fremdem Programmcode.
- **Lizenz.** Qt-LGPL-Auflagen beim Ausliefern sind noch zu klären.
- **Zertifizierung.** Nach TSO 2027 C 16.1 nötig. Das Verfahren für Fremdsoftware ist unbekannt.

---

## 3 Kontextabgrenzung

### 3.1 Fachlicher Kontext

```mermaid
flowchart LR
    TL["Turnierleitung"]
    TB["Turnierbüro / Protokoll"]
    CI["Check-in"]
    WR["Wertungsrichter"]
    OEF["Paare / Öffentlichkeit"]
    ESV["DTV-ESV"]
    WDSF["WDSF"]
    SYS["Tanzturnier"]

    TL -->|"Entscheidungen, Begründungen"| SYS
    TB -->|"Stammdaten, Papierwertungen"| SYS
    CI -->|"Anwesenheit, Nachmeldungen"| SYS
    WR -->|"Digi-Bögen"| SYS
    SYS -->|"Listen, Aushänge, Webseiten, Monitor"| OEF
    SYS -->|"Startlisten, Ergebnisse"| ESV
    WDSF <-->|"Startlisten, Ergebnisse"| SYS
```

### 3.2 Technischer Kontext

| Nachbar | Richtung | Daten / Kanal | Stand |
|---|---|---|---|
| Dateisystem: eigene Veranstaltungsdatei | lesen/schreiben | JSON, schreibt Format 3, mit Hoffnungsrunde 4, mit TAF-Turnier 5; liest 1–5, über temporäre Datei | [gebaut] |
| Browser der Wertungsrichter-Geräte (Digis) | beidseitig | HTTP `/digi`, `/api/digi/v1/…`, Port P (ab 8090, sonst 8092, 8094 …, bis 20 Versuche; WebSocket P+1) | [teilweise]: nur mit headless Chrome geprüft, echte Geräte nicht |
| Digi-App (Android, iOS) | beidseitig | Suche: DNS-SD `_tanzdigi._tcp`, UDP 5353. `/api/digi/v1/…` über HTTPS, HTTP-Port + 100 (ab 8190); Meldungen über WSS auf dem Port danach (`docs/digitale-wertung.md`) | [teilweise 2026-12-25]: Simulator und Emulator, echte Geräte nicht |
| Browser Tablets/Monitore | Server → Browser | HTTP `/tablet`, `/monitor`, `/api/veranstaltung`, `/api/turnier/<id>/ergebnis`; WebSocket P+1 (`geaendert`) | [teilweise] |
| Browser des Turnierrechners (Verwaltung) | beidseitig, nur Loopback | `/verwaltung/digis`, `/api/digi/v1/verwaltung/…` | [gebaut] |
| Andere Turnierrechner (Updates) | beidseitig | Meldungen über UDP 47802, Pakete über HTTP, TCP 47802; geschützt durch die Unterschrift des Verzeichnisses (`docs/updates.md`) | [gebaut 2026-12-26]: nur in Tests |
| Empfänger für Fehlerberichte | System → `error.tanzturnier.app` | verschlossener Bericht per HTTPS `PUT` (`docs/diagnose.md`) | [teilweise 2026-12-27]: gegen den Empfänger (Repository `webseite`) geprüft; der Server nimmt an, echte Berichte aus dem Einsatz fehlen |
| Drucker / PDF | System → Drucker | `QPrinter`/`QPdfWriter` über Vorschau | [gebaut] (CUPS unter Linux nicht geprüft) |
| DTV-ESV-Portal | System → ESV | JSON-Ergebnisdatei (2.0) | [gebaut]: Datei und Versand über `EsvClient`; gegen die echte ESV ungeprüft |
| WDSF-API | WDSF → System | REST v2 (JSON) über https, Token im Kopf `X-WDSF-API-Key`; `src/wdsf`, `docs/schnittstelle-wdsf.md` Abschnitt 7 | [teilweise]: Abrufe und Hochladen von Ergebnissen in der Oberfläche; Lesen einmal gegen die echte API geprüft, Schreiben nur gegen den Nachbau |
| HeatDraw (Live-Dienst) | System → `heatdraw.app` | REST v1 (JSON) über https, Token des Programms im Kopf `Authorization`; `src/heatdraw`, `docs/heatdraw.md` | [gebaut 2027-01-02]: gegen den echten Dienst geprüft, Störungen nur gegen den Nachbau |
| Webserver des Vereins (Ergebnis-Upload) | System → Server | statische HTML- und Textdateien per SFTP (Hostschlüssel angeheftet) oder FTPES (TLS mit Zertifikatsprüfung), von Hand oder automatisch nach jeder Runde; Abgleich über `.tanzturnier-hochgeladen` im lokalen Ordner | [gebaut 2026-12-21]: SFTP gegen lokalen sshd geprüft, FTPES nur über die Attrappe; einziger Netzverkehr nach außen |
| Andere Arbeitsplätze im Hallennetz | beidseitig | Mehrplatzbetrieb (7.2) | [teilweise] |
| Funk-Wertungsgeräte, Beamer/Saalanzeigen | – | LAN-Protokolle unbekannt | [offen] |

---

## 4 Lösungsstrategie

| Ziel | Ansatz |
|---|---|
| Plattformunabhängig, offline, alles aus einer Hand | Native Desktop-Anwendung mit Qt 6 / C++20. Druck, PDF, HTTP, WebSocket und Paketierung kommen aus Qt. |
| Regelkonformität prüfbar | Fachlogik im reinen C++-Kern (`src/kern`) ohne Oberfläche und ohne Dateien. Tests gegen öffentliche Beispiele. |
| Regelwerk änderbar | Regelvarianten als Daten je Fassung (`regelwerk/dtv-tso-2026.json`, `dtv-tso-2027.json`, `dtv-aufstieg.json`); Fassung je Veranstaltung (ADR-11). Festlegungen zu offenen Regelfragen an einer Stelle (`src/kern/annahmen.h`). |
| Datensicherheit | Eine Datei je Veranstaltung. Atomares Speichern über temporäre Datei. Entprelltes automatisches Speichern nach jeder Änderung. |
| Bedienung unter Zeitdruck | Geführter Ablauf im Kern (`kern/ablauf.h`): Sperrgründe für „Weiter", Hinweise, Übergänge. Die Oberfläche zeigt nur an. |
| Digitale Wertung ohne App-Installation | Eingebetteter Webserver. Wertungsrichter öffnen eine Web-App im Browser per QR-Code. |
| Digitale Wertung mit Vereins- und Privatgeräten in mehreren Sälen | App mit eigener Wertungsmaske (ADR-32). Sie findet alle Turnierrechner selbst und hält zu jedem eine verschlüsselte Verbindung (ADR-31). |
| Schichtung | Abhängigkeiten zeigen nur nach innen: `kern` ← `daten`/`druck`/`esv`/`html` ← `server` ← `app`. |
| Austausch mit Verband | Exporte als Datei (ESV, HTML). Netzversand an ESV und WDSF mit Lizenzmodul (ADR-26). |

---

## 5 Bausteinsicht

### 5.1 Ebene 1: Module

Aus den `CMakeLists.txt` der Module (Abhängigkeiten über `target_link_libraries`):

```mermaid
flowchart BT
    kern["kern<br/>reines C++"]
    daten["daten<br/>Qt Core"]
    druck["druck<br/>Qt Gui, PrintSupport"]
    esv["esv<br/>Qt Core"]
    html["htmlexport<br/>Qt Core"]
    upload["upload<br/>Qt Core, libcurl/libssh2 (optional)"]
    http["http<br/>Qt Network"]
    server["server<br/>Qt Network, WebSockets"]
    app["app: tanzturnier<br/>Qt Widgets, PrintSupport"]

    daten --> kern
    druck --> kern
    esv --> kern
    html --> kern
    upload --> html
    server --> kern
    lizenz["lizenz<br/>Qt Core, OpenSSL"]
    app --> lizenz
    server --> daten
    server --> http
    app --> http
    app --> kern
    app --> daten
    app --> druck
    app --> esv
    app --> html
    app --> upload
    app --> server
    netz["netz<br/>Qt Network, WebSockets<br/>Mehrplatz"]
```

| Modul | Ordner | Verantwortung | Wichtige Header | Stand |
|---|---|---|---|---|
| kern | `src/kern` | Datenmodell, Regelwerk, Skating, Kreuzrunden/Schnitt, Rundenablauf, Sonderfälle, Gesamtergebnis, geführter Ablauf, Check-in-Logik, Auslosung, Aufstieg (abgeschaltet), Annahmen, Layout-Modell für Urkunden/Startnummern | `modell.h`, `skating.h`, `auswertung.h`, `rundenablauf.h`, `qualifikation.h`, `ablauf.h`, `eingabemaske.h` (Eingabe nach jedem Tanz, Kreuzsummen je Wertungsrichter), `annahmen.h`, `layout.h` | [gebaut] |
| texte | `src/texte` | Fertige deutsche Sätze des Kerns englisch wiedergeben (Vorlagentabelle, eingebettete Übersetzung `tanzturnier_en.qm`); genutzt von `druck`, `server`, `app` | `kernsaetze.h` | [gebaut] |
| daten | `src/daten` | Speichern/Laden des eigenen JSON-Formats, Regelwerk- und Aufstiegstabelle laden, Layouts und Layout-Vorlagen (`layoutdatei.*`) | `speicher.h`, `layoutdatei.h` | [gebaut] |
| druck | `src/druck` | Listenkatalog, Dokument als reine Daten, Zeichnen auf Drucker/PDF; Sprache der Ausdrucke (Begriffstabelle `uebersetzung.cpp`); Moderationslisten (Siegerehrung, Vorstellung, Medaillenspiegel, `moderationslisten.cpp`); Startgeld-Quittung und -Abrechnung (`startgeldlisten.cpp`); Urkunden/Startnummern nach Designer-Layout mit Platzhaltern (`layout.cpp`, `urkunden.cpp`) | `druck.h` | [gebaut] |
| esv | `src/esv` | ESV-Ergebnisdatei und Ausfallmeldung, Begriffszuordnung, Abruf und Versand (`esvclient`) | `esv.h`, `zuordnung.h`, `esvclient.h` | [gebaut]: gegen die echte ESV ungeprüft |
| htmlexport | `src/html` | Statische Ergebnisseiten ohne Skripte, inkrementell (Hash je Turnier); Textfassung (.txt) aus denselben Seiten; eigene Vorlage (CSS, Kopf/Fuß, Platzhalter); Plan (`planeHtmlExport`) getrennt vom Schreiben (`ExportZiel`: `LokalerOrdner`, `ServerZiel` in `upload`). Je große Seite eine Datei und Klasse (`turnierseite`, `kreuzrundenseite`, `wertungenseite`, `endrundenseite`, `paareseite`, angemeldet in `seiten.h`), gemeinsame Bausteine in `seitenbau`, Rechnen ohne Ausgabe in `seitenlogik`, Textfassung in `textfassung` | `htmlexport.h` | [gebaut] |
| feed | `src/feed` | Ergebnisdaten für Grafik und Medien: Dokumente je Turnier und Runde (`feedDokumente`, reine Funktion), Versionen und Dateien (`FeedStand`, `schreibeFeed`), JSON-Schema, XML-Nachrichten (`odf.h`); Freigabe nach `kern/freigabe.h`. Anbindung `src/app/feedausgabe`, Dialog `src/app/feeddialog`; Format in `docs/live-ergebnisdaten.md` | `feed.h`, `feedstand.h` | [umgesetzt 2026-12-30]: Dateien und Versand (`feedsender.h`, Bibliothek `feedversand`), mit keinem echten Empfänger erprobt |
| upload | `src/upload` | Hochladen nach dem Export: `ServerZiel` (Abgleich lokaler Ordner ↔ Server), Schnittstelle `UploadTransport` (libcurl: `CurlTransport`, nur mit `TANZTURNIER_MIT_UPLOAD`), Hostschlüssel (TOFU), Kennwortspeicher des Systems (`Geheimspeicher`) | `upload.h`, `zugangsdaten.h`, `curltransport.h` | [gebaut 2026-12-21] (FTPES ungeprüft gegen echten Server) |
| online | `src/online` | Zeitplan an das Online-Tool: ganzer Stand als JSON (`onlinePlan`), Übertragung mit Wiederholung (`OnlineSender`, Qt Network), nur vom Hauptrechner; Schnittstelle in `docs/online-tool.md`. Empfänger-Nachbau nur für Tests | kern, server, Qt Network |
| heatdraw | `src/heatdraw` | Veranstaltung an den Live-Dienst HeatDraw: Abbildung als reine Funktion über dem öffentlichen Feed (`heatdrawDokumente`), Versand mit Versionen und Wiederholung (`HeatdrawSender`, Bibliothek `heatdrawversand`), Nachbau des Servers (`heatdrawattrappe`, auch für den Selbsttest). Anbindung `src/app/heatdrawausgabe`, Dialog `src/app/heatdrawdialog`; `docs/heatdraw.md` | `heatdrawdokumente.h`, `heatdrawsender.h` | [gebaut]: gegen den echten Dienst geprüft, Störungen nur gegen den Nachbau |
| wdsf | `src/wdsf` | WDSF-API v2: Antworten als Strukturen (`wdsftypen.h`, `wdsfjson`), `WdsfClient` (Qt Network, Abstände je Token, Seiten, 429 mit Wiederholung). Token nur im Geheimspeicher, Dialog `src/app/wdsfdialog`. Lizenzen je Person: `WdsfMinPruefer` (`src/app/wdsflizenzen`) fragt zur MIN online, sonst den Bestand; `WdsfLizenzspalte` (`src/app/stammseiten`) zeigt und speichert sie als `wdsfLizenzen` an der Person. Nachbau `wdsfattrappe` und `wdsf_abfrage` nur für Tests. Hochladen: `wdsfupload.h`. | `wdsfclient.h`, `wdsftypen.h`, `wdsfupload.h` | [teilweise]: Ergebnisse hochladen gebaut, nur gegen den Nachbau geprüft |
| lizenz | `src/lizenz` | Lizenzschlüssel ohne Internet prüfen, Eintrag dieses Rechners. Ausgestellt wird im eigenen Repository `lizenzgenerator` (ADR-28, `docs/lizenzschluessel.md`) | `lizenz.h`, `lizenzablage.h` | [gebaut 2026-12-24]: DTV und WDSF schalten den Versand frei |
| update | `src/update` | Updates: unterschriebenes Verzeichnis lesen, Paket laden und prüfen, einspielen; dazu das Werkzeug `paketablage` zum Hochladen (ADR-30, `docs/updates.md`). Pakete im lokalen Netz teilen (`spiegel`, `updateholer`, eigene Bibliothek `updatespiegel`, ADR-33). Dialoge: `src/app/updateanbindung` | `update.h`, `spiegel.h`, `updateholer.h` | [gebaut 2026-12-25]: Einspielen unter Windows ungeprüft; Teilen [gebaut 2026-12-26], nur in Tests |
| diagnose | `src/diagnose` | Flugschreiber, Wächterprozess, Fehlerberichte zusammenstellen, verschließen und senden, Befunde zur Verbindung (ADR-36, `docs/diagnose.md`); dazu das Werkzeug `berichtleser`. Dialoge: `src/app/diagnoseanbindung`, `problemdialog` | `flugschreiber.h`, `waechter.h`, `bericht.h` | [teilweise 2026-12-27]: Linux mit echten Abstürzen geprüft |
| assistent | `src/assistent` | KI-Assistent (ADR-37, `docs/assistent.md`): MCP-Protokoll, zweiter Prozess `tanzturnier --assistent`, lokaler Sockel, Freigabe von Verbindungen. Rechte, Werkzeuge, Vorschläge, Sperre und Fenster liegen in `src/app/assistent*`, die strenge Prüfung des Vorlagenformats in `src/app/videoformat`, die Darstellungsprüfung in `src/app/vorlagenprobe` | `mcpserver.h`, `bruecke.h`, `zugang.h`, `ort.h` | [teilweise 2026-12-27]: Stufe 1 (Videoeinblendungen), 2 (Hilfe und Diagnose, nur lesend) und 3 (Turniere und Zeitplan vorbereiten); unter Linux mit offiziellen MCP-SDKs geprüft, Windows, macOS und Claude Desktop selbst nicht |
| http | `src/http` | HTTP/1.1-Server für feste Routen mit Grenzen und Fristen (ADR-27); genutzt von `server`, der Video-Fernsteuerung und dem Empfänger-Nachbau in `online`; `anfragekopf.*` zerlegt den Kopf ohne Socket | `httpserver.h`, `anfragekopf.h` | [gebaut 2026-12-24] |
| server | `src/server` | Eingebetteter HTTP-/WebSocket-Server, Digi-Dienst, eigener QR-Erzeuger, Web-Oberflächen (`web/`), Bildschirmfolge des Saalmonitors (`monitorfolge`, `docs/saalmonitor.md`), Suche und Verbindungen der Digi-App (`digisuche`, `digiverbindungen`), Tablet der Turnierleitung mit Kopplung (`leitungszugang`, `leitungsdaten`, `docs/tablet-turnierleitung.md`), Self-Service-Check-in im Browser (`checkinterminal`, `docs/checkin-terminal.md`) | `webserver.h`, `digidienst.h`, `qr/qrcode.h`, `monitorfolge.h`, `leitungszugang.h`, `leitungsdaten.h` | [teilweise] |
| netz | `src/netz` | Mehrplatzbetrieb: UDP-Ankündigung (`rundruf`, auch von `update` genutzt), Rollenautomat, Verbindung Arbeitsplatz ↔ Hauptrechner, Änderungsprotokoll, Turniersperren. Unabhängig von `kern`/`daten` (Nutzlast undurchsichtig). Konzept: `docs/architektur/mehrplatz.md` | `knoten.h`, `rollenautomat.h`, `aenderungsprotokoll.h`, `sperrverwaltung.h`, `verbindung.h`, `identitaet.h` (TLS über OpenSSL) | [teilweise]: gebaut und getestet (`tst_netzlogik`, `tst_netzverbindung`, `tst_netzudp`), seit Stufe 2a (2026-12-20) über `app/netzbetrieb.*` angebunden; Umfang am Arbeitsplatz in 7.2 |
| app | `src/app` | Qt-Widgets-Oberfläche: Hauptfenster, Turnierfenster mit Ablauf, Check-in, Digi-Seite, Druckdialog/Vorschau, Exportdialoge, Selbsttest | `hauptfenster.h`, `turnierfenster.h`, `ablaufseite.h`, `tanzmaske.h` (alle Wertungsrichter nebeneinander, `docs/eingabemasken.md`), `digiseite.h` | [gebaut] (Bedienprüfung am echten Bildschirm teilweise offen) |
| Regelwerk-Daten | `regelwerk/` | `dtv-tso-2026.json`, `dtv-tso-2027.json` (je Fassung), `wdsf-2025.json`, `wdsf-2026.json`, `wdsf-2027.json`, `taf-2027.json`, `dtv-aufstieg.json` (Fassung 2026); als Qt-Ressource in die App eingebunden | – | [gebaut]; Lücken stehen je Datei unter `nichtUmgesetzt` und `offen` |

### 5.2 Ebene 2: kern

```mermaid
flowchart TB
    modell["modell.h<br/>Veranstaltung, Turnier, Runde, Meldung, IDs"]
    stamm["stammdaten.h<br/>effektive Listen, Zuteilungen"]
    regel["regelwerk.h<br/>Wettbewerbsarten, Formen"]
    ann["annahmen.h<br/>Nutzerentscheidungen F1–F11"]
    skating["skating.h<br/>Majorität, Regeln 5–11"]
    vorrunde["vorrunde.h<br/>Kreuze zählen"]
    sonder["sonderfaelle.h<br/>Ausfall, Lift, Disqualifikation"]
    auswert["auswertung.h<br/>Runde auswerten"]
    rablauf["rundenablauf.h<br/>Kreuzvorgabe, Rundenzahl"]
    quali["qualifikation.h<br/>Schnittanalyse"]
    gesamt["gesamtergebnis.h<br/>Platz im Turnier"]
    auslos["auslosung.h<br/>Gruppen losen"]
    ablauf["ablauf.h<br/>geführter Ablauf"]
    abschl["abschluss.h<br/>Abschlussprüfung"]
    checkin["checkin.h<br/>Suche, Nachmeldung"]
    aufstieg["aufstieg.h<br/>Aufstiegspunkte, abgeschaltet"]
    ajs["ajs.h / ajsregeln.h<br/>absolute Wertung (WDSF AJS)"]
    startgeld["startgeld.h<br/>Soll, Buchungen, Abrechnung"]
    verfahren["verfahren.h<br/>Rechenbausteine Kennung@Version, Platzierungsabfragen"]
    ablaufdef["ablaufdefinition.h<br/>Abläufe Schema 2, Bausteinkatalog, Prüfung"]
    engine["engine.h<br/>Ablaufgraph, nächster Schritt, Starterbezeichnung"]
    phasenstand["phasenstand.h<br/>Phase/Schnappschuss für Altdateien"]
    schnapp["schnappschuss.h<br/>Bausteine je Runde"]

    stamm --> modell
    auswert --> skating
    auswert --> vorrunde
    auswert --> sonder
    auswert --> modell
    quali --> auswert
    quali --> rablauf
    gesamt --> auswert
    ablauf --> auswert
    ablauf --> regel
    ablauf --> modell
    ablauf --> ann
    abschl --> modell
    checkin --> modell
    auslos --> modell
    aufstieg --> modell
    ajs --> modell
    startgeld --> modell
    auswert --> ajs
    gesamt --> ajs
    auswert --> verfahren
    verfahren --> ajs
    ablaufdef --> verfahren
    engine --> ablaufdef
    engine --> verfahren
    ablauf --> engine
    phasenstand --> engine
    phasenstand --> schnapp
    modell --> schnapp
```

Die Kanten sind vereinfacht (fachliche Nutzung, nicht jedes `#include`).

- `modell.h`: zentrale Listen der Veranstaltung (Starter, Wertungsrichter, Funktionäre, Flächen, Panels) und Turniere. Verweise über stabile Ganzzahl-IDs (ab 1, 0 = keiner). Runden sprechen Teilnehmer über die Startnummer an.
- Regel-Engine (ADR-21, Entwurf `regel-engine-entwurf.md`, Schritte 0–8 gebaut 2026-12-21):
  - `verfahren.h`: Katalog der Rechenbausteine (Auswertung) mit Kennung@Version, Hüllen über Kreuzsumme, Skating, Majorität, AJS; Platzierungsabfragen (`istPlatzierungsrunde` …). Einzige Stelle außer `engine.*`, die `Rundenart`/`Wertungsverfahren` vergleicht (Zähler in `tst_verfahren`).
  - `ablaufdefinition.h`: Datenstrukturen der Abläufe aus Schema 2 (Phasen, Übergänge, Bausteinverweise, Wertungsschemata, Wettbewerbsarten mit `bezeichnungen`), Bausteinkatalog aller Facetten, Prüfung `pruefeAblaufdaten`.
  - `engine.h`: Ablauf des Turniers (`ablaufDesTurniers`), Graph-Auswertung (`ersterSchritt`, `naechsterSchritt`), Planungs-/Auswahlbausteine, Beispielrechnungen, `Starterbezeichnung` je Wettbewerbsart (Schritt 8).
  - `schnappschuss.h` / `phasenstand.h`: Bausteinschnappschuss je Runde (Format 3) und seine Ableitung für Altdateien.
  - `ablaufplan.h` (2026-12-21): Ablaufplan einer Wettbewerbsart als Graph aus den Ablaufdaten (Planung, Phasen, Entscheidungen der Turnierleitung, Ende; Kanten mit lesbarer Bedingung und Feldherkunft; Platzbereiche, Stichrunden, Pflichtschritte als Zusatz), Sperrgründe wie `ablaufDesTurniers`. Deterministisches Ebenenlayout im Kern (längster Pfad, Spurknoten für übersprungene Ebenen, Baryzentrum-Sortierung, Rückkanten auf sich selbst als Markierung „wiederholbar“), Maße in mm – Bildschirm, Druck und PNG zeichnen dieselbe Anordnung. Texte über eine Übersetzungsfunktion und die `Starterbezeichnung`. Test `tst_ablaufplan`.
  - Entscheidungen der Turnierleitung mit Optionen (Schema 2): `offeneEntscheidung` / `legeNaechsteRundeNachEntscheidungAn` in `ablauf.h`, Dialog `app/entscheidungsdialog.*`.
- `startnummern.h` (2026-12-25): Vergabe der Startnummern.
  - Reichweite (`StartnummernModus`): einheitlich für die Veranstaltung, je Turniertag oder je Turnier.
  - Paare, Einzelstarter und Teams haben getrennte Nummernkreise. Nr. 5 darf es als Paar und als Solist geben, innerhalb eines Turniers bleibt jede Nummer eindeutig.
  - `vergebeStartnummern` nummeriert alle Gemeldeten neu. Mit `startnummernWdsfZuerst` bekommen zuerst die Starter mit Meldung zu einem WDSF-Turnier 10 bis 999 (Rules D.4.5), die übrigen ab `startnummernUebrigeAb` (Vorgabe 1000). Nachmeldungen folgen derselben Teilung. Die WDSF-Kennung einer Person zählt nicht.
  - Mit `startnummernDreistellig` (2026-12-29, Vorgabe aus, Rückmeldung aus der Praxis) beginnt die Zählung in jeder Reichweite bei 100 statt bei 1 oder 10, wenn 100 bis 999 für den Nummernkreis reicht. `startnummernUebrigeAb` gilt unverändert. Auch Nachmeldungen beginnen bei 100.
  - Eingecheckte Starter und Starter begonnener Turniere behalten ihre Nummer. Widersprechen sich diese Nummern in der Reichweite, lehnt die Vergabe ab, nennt die Starter und ändert nichts.
  - Eingestellt wird unter „Veranstaltung“ (Reichweite, möglichst dreistellig, WDSF zuerst, übrige ab), vergeben unter „Starter“ (Vorschau, vorher Sicherung). Wer mit einer Nummer über 999 zu einem WDSF-Turnier kommt, bekommt beim Melden und am Check-in eine freie angeboten.
  - Grenze: Der Turniertag ist das Datum des Turniers. Läuft ein Turnier am Folgetag weiter, zählt dort weiter der erste Tag; dann einheitliche Nummern oder Nummern je Turnier wählen.
  - Wer eingecheckt ist oder in einem Turnier mit angelegter Runde steht, behält seine Nummer.
  - `wdsfNummernHinweis` nennt unzulässige Nummern in Startliste, Veranstaltungsseite und den Ablaufschritten Prüfung und Check-in.
- `equality.h` (2026-12-21, Paket 1): Equality-Paare (TSO 2027 Anhang 8, Pilot DVET). Kennzeichen `Starter::zulassung` (`Startzulassung::DvetEquality`, additiv als `"zulassung": "dvet-equality"`), Zulassungsprüfung je Turnier aus `regeln.equality` (Zeitraum, Turnierform, Serie, ausgeschlossene Formen, Startgruppe, „ab Hgr II auch die nächstjüngere“, Mindestalter als Hinweis) mit Fundstelle; nur Hinweise (Melden, Check-in, Prüfschritt, Hinweisliste vor dem Start), keine Sperre. `startnummernOhneAufstieg` nimmt Equality-Paare aus Aufstieg durch Beschluss, Pflichtaufstieg, ESV-`aufstieg` und `aufstiegImTurnier` heraus. Fehlt der Regelblock: „nicht prüfbar“, Aufstieg trotzdem gesperrt. Wiederverwendbar für weitere Zulassungsarten (Doppelstart, JMC): `zulassungshinweise(v, t, s, nr)`. Test `tst_equality`.
- `doppelstart.h` (2026-12-21, Paket 1): Doppelstart nach TSO 2027 F I 5.3 / Anhang 6. Eigene Einstufung aus `Starter::startbuch` zur Turnierart, Startmatrix, ausgeschlossene Klassen (E), Klassenausnahmen F I 7.1.12, strittige Zellen (derzeit keine) und Meisterschaftsformen für C 12.4.1 als Daten in `regeln.doppelstart`. `pruefeDoppelstart` liefert einen Befund (zulässig, unzulässig, nicht prüfbar, Einstufung unbekannt), nur als Hinweis: Starterformular, Check-in (Zeile und Hinweis), Hinweisliste vor dem Start; Kennzeichen „(Doppelstart)“ nur in der Oberfläche. Schreibweisen der Startgruppen über `startgruppeImRegelwerk`. Der ESV-Export (Level 2) übernimmt die Ist-Einstufung laut Startbuch. Test `tst_doppelstart`.
- `kombiniert.h` (2026-12-21, Paket 1): kombiniertes Turnier nach TSO 2027 F I 6.1/6.2, 7.1.10. Modell: zwei verknüpfte Turniere; das führende trägt `Turnier::kombination` (Partner, Genehmigung), die Meldungen des Partners stehen mit `Meldung::ursprungTurnierId` im führenden; die Gegenrichtung wird abgeleitet (`fuehrendesTurnier`), so bleibt jedes Turnier im Netzabgleich für sich vollständig. `pruefeKombination` (zulässig / mit Ausnahme / unzulässig / nicht prüfbar, aus `regeln.kombiniert`), seit 2027-01-01 trägt `melde` jede Meldung zum Partner sofort dort ein (`meldeort`, `meldungZu`, `kombinationSperrtMeldung`: jeder Starter höchstens einmal), auf allen Wegen; im Partner liegt nur noch, was ein älterer Stand hinterließ (`partnermeldungenHinweis`, `kombiniere` übernimmt es auch nach der ersten Runde bis zur ersten Wertung); `loeseKombination` (nur ohne Runden), `kombinationshindernis` (Genehmigung, F I 6.2.7) als Startsperre, `teilergebnisse` (eine Liste laut Gesamtergebnis, die andere neu durchnummeriert), `kombinationsvermerk` für Turnierbericht und ESV. Oberfläche: Kasten „Kombiniertes Turnier“ im Schritt „Prüfung“, Teilergebnisse im Endrundenergebnis; Druck/HTML: Teillisten an der Ergebnisliste; ESV: ein Upload je Ursprungsturnier mit `kombiniertMit`, `platzTurnier`. Tests `tst_kombiniert`, `tst_kombimeldungen`.
- `startgeld.h` (2026-12-20): Soll je Meldung, Buchen/Zurücknehmen, `berechneStartgeld` (Abrechnung je Starter, je Turnier, gesamt), Betragstext und -eingabe. Siehe 8.11. Seit 2026-12-29 auch die Sammeleingabe: `setzeStartgelder`, `umgekehrt`, `startgeldfolgen`.
- Wertungen: `Runde::wertungen[tanz][starter][wertungsrichter]`. Kreuzrunde 1/0, Endrunde Platz 1…n.
- Ausfälle, Lifts, Schrittvermerke werden getrennt von den Wertungen gespeichert und erst bei der Auswertung angewandt. Eine Korrektur bleibt so umkehrbar.
- `Turnierablauf` hält Zustand, Schritt, Runde, Beginn/Ende und `Vermerk`e (Zeitpunkt, Art, Text) für den Turnierbericht.
- Die Prüfung „wertet und leitet zugleich“ (`doppelrollenHinweise`) speist Startwarnung, Ersatz, Leitungswechsel und Turnierbericht.
- Passt das Feld einer Runde nach einer Korrektur nicht mehr (`folgefeldWarnung`), halten HTML-Export, Live-Feed, Saalmonitor, Video und TV-Export das Ergebnis zurück, bis es geklärt ist.
- Tablet der Turnierleitung: `tanzfolge` ist eine Liste, damit jeder Tanz einzeln übersetzt wird. `/api/veranstaltung` liefert vor dem Start einer Meisterschaft `startnummer: 0`, nach Namen sortiert.
- ESV und WDSF: Beim erneuten Abruf bleibt die im Programm gewählte Teamaufstellung, Abweichungen stehen im Bericht (`behalteAufstellung`). `ergebnisAbdruck` umfasst alles, was in die WDSF-Meldung eingeht. Teilnehmer, die nur die WDSF führt, machen das Hochladen unvollständig (`nurBeiDerWdsf`). Ohne Ersatz ausgefallene Wertungsrichter kommen durch „WDSF aktualisieren“ nicht ins Gericht zurück.

### 5.3 Ebene 2: app

```mermaid
flowchart TB
    main["main.cpp<br/>Start, --selbsttest"]
    hf["Hauptfenster<br/>Veranstaltung, Speichern, Server, Menüs"]
    ausw["Auswahl / Ordner<br/>Veranstaltung wählen"]
    seiten["Seiten, Stammseiten, Einstellungsseiten<br/>freie Bearbeitung"]
    tf["Turnierfenster"]
    abl["Ablaufseite<br/>geführter Ablauf"]
    runden["Runden<br/>Wertungseingabe"]
    digi["Digiseite<br/>Freigabe, Live-Ansicht"]
    ci["Check-in-Fenster"]
    dd["Druckdialog, Druckoptionen"]
    vs["Vorschau"]
    ex["Exportdialoge<br/>HTML, ESV"]
    demo["demo.cpp<br/>Selbsttest-Szenarien"]

    main --> hf
    main --> demo
    hf --> ausw
    hf --> seiten
    hf --> tf
    hf --> ci
    hf --> dd
    hf --> ex
    tf --> abl
    tf --> runden
    tf --> digi
    dd --> vs
    ci --> vs
```

- Das `Hauptfenster` besitzt die `Veranstaltung` (eine Kopie im Speicher) und den `Webserver`.
- Änderungen laufen über drei entprellte Takte: an den Server (300 ms), automatisches Speichern (`kSpeicherVerzoegerung` = 1000 ms), Abgleich Turnierfenster ↔ Hauptfenster (250 ms).
- Startgeld (2026-12-20): `startgeld.*` (Bereich im Paar-Dialog, Übersicht, Gebühren je Meldung), Reiter „Startgeld“ in der Turnierseite, Buchungsweg `Hauptfenster::bucheStartgeld`. Am Arbeitsplatz wird über das Netz kassiert (8.11). Seit 2026-12-29 `startgeldzuweisung.*`: Startgelder für mehrere Turniere auf einmal festlegen, ohne `seiten.h`, damit der Test den Dialog allein baut.
- Check-in-Platz (2026-12-28): `checkinplatz.*` (`tanzturnier --checkin`, Starter „Tanzturnier Check-in“ in jedem Paket, Menü „Netzwerk“) zeigt nur das Check-in-Fenster und verbindet sich von selbst mit einer Veranstaltung im Netz. Das `Hauptfenster` bleibt verborgen. Anwesenheit und Nachmeldung gehen als Buchung an den Hauptrechner (`mehrplatz.md` §5.3).
- Veranstaltung prüfen (2026-12-29): `pruefungsfenster.*` zeigt die Befunde aus `kern/veranstaltungspruefung.h` nach Turnier und springt über `Hauptfenster::zeigeBefund` zur Stelle. Nicht modal, nur lesend, prüft nach jeder Änderung neu (500 ms). Regeln und Schweregrade: `docs/veranstaltung-pruefen.md`.
- Rundenreiter (2026-12-27): Ab der ersten angelegten Runde hat im Turnierfenster jede Runde ihren Reiter, auch die geplanten, mit Zeichen (✓ abgeschlossen, ● aktuell, ○ offen) und Paarzahl. Folge und Stand liefert `rundenstationen` (`kern/zeitplan.h`). Es gibt weiter nur eine `RundenSeite`; sie zieht in den gewählten Reiter um.
- Kein Reiter „Ablauf“ (2026-12-28): `AblaufSeite` steht im Reiter, an dem das Turnier gerade ist (`TurnierFenster::ablaufreiter`): „Check-in“ bis zur ersten Runde, dann der Reiter der laufenden Runde, nach der Endrunde „Abschluss“. „Check-in“ und „Abschluss“ sind nur in dieser Zeit sichtbar. Beim Weiter- und Zurückgehen wechselt der Reiter mit. Frühere Runden zeigt die `RundenSeite`, bei AJS mit Toleranz, Gruppen, Ergebnis und Weiterkommenden.
- Digis (2026-12-28): kein eigener Reiter. `DigiSeite` steht im Schritt „Wertungen erfassen“ der laufenden Runde als zweite Ansicht neben der Erfassung (`AblaufSeite::zeigeWertungsansicht`), sichtbar ab PIN-Freigabe oder dem ersten Bogen der Runde. Was für das ganze Turnier gilt (PINs, QR-Code, Browserweg, Geräte, Tablet, Protokoll, Bögen aller Runden), liegt im Dialog „Digis einrichten …“ am Kopf des Turnierfensters, erreichbar in jedem Schritt.
- Freie Fenster (2026-12-29): Turnierfenster, Check-in, Videoausgabe, Druckdialog, Ligatabelle und Serienwertung sind weiter Kinder des Hauptfensters und werden mit ihm abgebaut, haben für das Fenstersystem aber keinen Besitzer (`machFrei` in `freiesfenster.h`). Windows hielte sie sonst immer über dem Hauptfenster und zeigte sie nicht in der Taskleiste, X11 bei Dialogen ebenso. Die übrigen Dialoge behalten ihren Besitzer. Geht ein Dialog des Hauptfensters aus einem freien Fenster heraus auf, bekommt er dieses als Besitzer, sonst spränge das Hauptfenster davor. Unter macOS bleibt alles, wie Qt es vorgibt. Das Menü „Fenster“ gibt es auf allen Systemen; Strg+Umschalt+H holt das Hauptfenster aus jedem Fenster nach vorn. Seit 2027-01-01 hält `holeNachVorn` ein geöffnetes freies Fenster 0,6 s lang vor dem Hauptfenster: Der Doppelklick in der Turnierliste öffnet es schon beim Drücken, und das Ende des Klicks holte das Hauptfenster wieder davor. Ein eigener Klick in das Hauptfenster, ein Dialog oder ein anderes Programm beenden das.
- Wertungsrichter im Ablauf einchecken (2027-01-01): `WrAnwesenheitsliste` in `checkin.*` zeigt das Wertungsgericht mit Auswahl der Anwesenheit in den Schritten „Prüfung“ und „Check-in“. Sie bucht wie das Check-in-Fenster über `kern/checkin.h`, am Arbeitsplatz über `Kontext::checkinStellen` mit Bestätigung des Hauptrechners.
- Das Turnierfenster zeigt den geführten Ablauf. Die Logik dazu steckt im Kern (`kern/ablauf.h`). Rückfragen und Uhrzeit gibt die Oberfläche als Parameter herein. Umgesetzt ist sie seit 2027-01-02 in `ablauf.cpp`, `ablaufrunden.cpp` (erste und nächste Runde), `ablaufhindernis.cpp` (Sperrgründe), `ablaufhinweise.cpp`, `ablaufqualifikation.cpp`, `ablaufnachruecken.cpp` (Ausfall, Rückzug, Nachrücken) und `ablaufgericht.cpp` (Wertungsgericht); Gemeinsames in `ablauf_intern.h`.
- Mehrplatz Stufe 2a (2026-12-20): `netzbetrieb.*` (eigene Bibliothek ohne Widgets, getestet in `tst_netzbetrieb`) koppelt `kern`/`daten` mit `netz`; `netzdialoge.*` (`NetzAnbindung`) bringt Menü „Netzwerk“, Ampel in der Statusleiste, Bereitstellen-, Such- und Statusdialog. Das `Hauptfenster` meldet jede Änderung über das Signal `standGeaendert` und kennt den Modus „nur Ansicht“ (Arbeitsplatz: Eingaben im Arbeitsbereich gesperrt, Turnierfenster und Speichern aus, nichts wird gespeichert; Check-in seit 2026-12-20 nur zur Anzeige und zum Kassieren des Startgelds, 8.11). `src/netz` bleibt frei von `kern`/`daten`. Seit 2026-12-21 gehört `pruefliste.*` (Prüfliste der nicht übertragenen Eingaben: lesen, vergleichen, anwenden, ablegen) zur Bibliothek `netzbetrieb`; der Dialog dazu steht in `prueflistedialog.cpp`.
- Bibliothek `netzbetrieb`, innerer Aufbau (2027-01-02): Die Klasse `Netzbetrieb` hält Zustand, Signale und Reihenfolge. Was ohne beides auskommt, steht daneben und wird in `tst_netzteile` geprüft: `netzteile.*` (Stand in Kopf und Turniere zerlegen, Prüfsummen, Kopf-Ausschnitte lesen und anwenden), `netzstatus.*` (Ampel, Statuszeile, Konflikttext, Rechnerliste als Funktionen über die Momentaufnahme `Netzlage`), `netzablage.*` (Pfade und Dateien unter `laufend/` und `bestaetigt/`, Merklisten), `netzvergleich.*` (was nach einem Wechsel des Hauptrechners dort fehlt), `netzeinstellungen.*` (`netz.json`), `netzkopfverlauf.*` (`Kopfverlauf`: Verlauf der Stammdaten lesen, schreiben, vergleichen), `netzauftrag.*` (fachliche Prüfung eines Auftrags über die Momentaufnahme `Auftragsumfeld`), `netzanzeige.*` (Entscheidungen der Oberfläche ohne Texte: nächster Schritt beim Bereitstellen von selbst, Adresse von Hand, Vorwahl der Suchliste). Die Hauptrechnerseite (Verteilen, Prüfen und Übernehmen der Aufträge) liegt in `netzhauptrechner.*`: ein Objekt `Hauptrechnerseite` je `Netzbetrieb`, das alle Bereitstellungen überdauert; Signale sendet weiter der `Netzbetrieb`, ihre Reihenfolge ist wesentlich. Übersetzungskontext der Texte bleibt `tz::Netzbetrieb`. Im Programm stehen die Fenster für Bereitstellung, Suche, Netzwerkstatus und Freigabefrage in `netzfenster.*`, mit dem Kontext `tz::NetzAnbindung`.
- Logik ohne Oberfläche (2027-01-02): Bibliothek `ablauflogik` in `src/app`, nur `Qt6::Core`, `kern`, `daten`, `texte`, `sprache` und `server`, keine Widgets. Sie enthält `regelstandabgleich.*` (Regelwerksstand beim Öffnen, 8.2a), `turnierfilter.*` (Filter und Gruppenzeilen der Turnierliste), `seitensperre.*` (Sperrbereich der gezeigten Seite im Netz), `digiabgabe.*` (warum ein digitaler Bogen abgelehnt wird), `turniertitel.*` (Titel und Suchtext eines Turniers), `esvnachlauf.*` (was nach einer ESV-Datei am Turnier festgehalten wird), `seitenleistenstand.*` (Inhalt der Seitenleiste), `webstand.*` (Anzeige der Webseiten in der Statuszeile) und `netzabgleich.*` (fallen mit einem Turnier aus dem Netz Wertungen weg, ist eine Runde beendet). Rückfragen, Meldungen und den Weg ins Netz gibt das `Hauptfenster` als Funktionen herein. Die Texte bleiben im Übersetzungskontext `tz::Hauptfenster`. Jeder Teil hat seinen Test ohne Fenster (`tst_<name>`). Der Konstruktor des `Hauptfenster` ruft nur noch benannte Methoden (`baue…`, `verbinde…`) auf; ihre Reihenfolge ist wesentlich.
- Ablaufseite (2027-01-02): Was sie anzeigt, entsteht in `ablauflogik` als Text oder Liste: `statuszeile.*`, `qualifikationstext.*`, `stichrundentext.*`, `vermerktext.*`, `gerichtstext.*`, `auslosungstext.*` und `zettelpruefung.*`. Die Liste der Unterlagen (`unterlagenliste.*`, `druckauswahl.*`) ist die eigene Bibliothek `unterlagen`, weil sie bei den Ausdrucken nachfragt und `druck` `Qt6::PrintSupport` braucht. Ausfall und Ersatz eines Wertungsrichters und die Vermerke zu einzelnen Paaren liegen im Kern (`gerichtswechsel.*`, `rundenvermerk.*`). Jeder Dialog des Ablaufs hat eine eigene Datei und gibt nur die Auswahl zurück, `AblaufSeite` fragt nach, trägt ein und vermerkt. Die Texte bleiben im Übersetzungskontext `tz::AblaufSeite`. Tests: `tst_gerichtswechsel`, `tst_rundenvermerk`, `tst_zettelpruefung`, `tst_unterlagenliste`, `tst_auslosungstext`, `tst_gerichtstext`, `tst_seitentexte`, `tst_ablaufdialoge`.
- Übrige Fenster (2027-01-02): Was die Digi-Seite anzeigt, liefert `digistand.*` in `ablauflogik` als Text oder Liste (`tst_digistand`). Der Abgleich gesicherter Eingaben in `pruefliste.*` hat eigene Tests (`tst_pruefliste`). Große Konstruktoren bauen ihr Fenster in benannten Schritten auf, bei Layoutdesigner und HTML-Export in einer inneren Struktur `Aufbau`; die Werkzeuge des Assistenten haben je Werkzeug eine Methode.
- Übrige Seiten und Dialoge (2027-01-02): Was sie zeigen und prüfen, liegt ebenfalls in `ablauflogik`, die Seiten setzen es nur ein und fragen nach. Zeitplan: `zeitplantexte.*`, `zeitplantabelle.*`, `zeitplanachse.*`, `zeitplanvorrat.*`, `zeitplanhinweise.*`, `zeitplanstand.*`, `zeitplanablage.*`. Veranstaltung, Turnier, Startliste, Endrunde: `fassungstext.*`, `turnierangaben.*`, `turnierkopie.*`, `leitungswechsel.*`, `startlistentext.*`, `endrundentext.*`, `ergebniszeilen.*`. Check-in: `paarcheckin.*` (Entwurf bis zum Speichern), `checkintexte.*`. Personen: `starterauskunft.*`, `zweabgleich.*`, `personalplantexte.*`. Runden: `kreuzrundenstand.*`, `auslosungseingabe.*`, `maskeninhalt.*` (Eingabemaske), `ajstexte.*`, `ajszettel.*`, `ajsfolgerunde.*`. Kleinere Dialoge: `sperrtext.*` (Rückfrage und Eintrag der Paarsperre), `hoffnungsrundentext.*`, `stichrundenzettel.*`, `startnummerntext.*`, `ablaufuebersichttext.*` (`tst_dialogtexte`). Die Texte bleiben im Übersetzungskontext der jeweiligen Seite. Tests ohne Fenster: `tst_zeitplanseite`, `tst_turnierseiten`, `tst_checkinseiten`, `tst_stammseiten`, `tst_ajslogik`, `tst_rundenseiten`, `tst_maskeninhalt`, `tst_personalplantexte`.
- Zweiter Schnitt großer Klassen (2027-01-02), jede danach unter 1000 Zeilen. `Hauptfenster`: `fensterrahmen.*` (Leiste, Arbeitsbereich, native Statuszeile), `arbeitsseiten.*`, `netzansicht.*`, `nuransicht.*`, `ansichtssperre.*`, `serverbetrieb.*`, `veranstaltungsregelwerk.*`, `videobetrieb.*`, `netzwege.*`, `hilfemenue.*`, `speicherziel.*`. `TurnierSeite`: `zuteilungsreiter.*`. `ZeitplanSeite`: `zeitplanlisten.*`, `regelfenster.*`, `planfarben.h`. `AjsRundenDialog`: `ajsfestlegungsseite.*`, `ajsausfallfrage.*`. `NetzAnbindung`: `Netzpruefliste` in `prueflistedialog.*`, `selbstbereitstellung.*` (ohne Fenster, Bibliothek `netzbetrieb`). Ohne Fenster in `ablauflogik`: `seitenwahl.*`, `fenstertitel.*`, `zuteilungstext.*`, `planstand.*`, `ajsausfall.*`; Tests in `tst_seitenwahl`, `tst_turnierseiten`, `tst_zeitplanseite`, `tst_ajslogik`, `tst_ajsdialog`, `tst_netzbetrieb`.
- Teile des Hauptfensters (2027-01-02): Das `Hauptfenster` hält die Veranstaltung, die Seiten und den Ablauf von Öffnen, Ändern und Schließen. Alles Weitere liegt in eigenen Klassen: `Veranstaltungsdatei` (Speichern, Dateisperre, fremde Änderungen; `tst_veranstaltungsdatei`), `Seitenleiste`, `Hauptmenue` (Menüs Datei, Turnier, Drucken und welche Punkte gehen), `Turnierfensterliste` (offene Turnierfenster und ihr Abgleich), `Seitenbereiche` (Sperrbereich der Seite im Netz), `Netzuebernahme` (Stände anderer Rechner), `Digianbindung`, `Checkinbetrieb`, `Druckwege`, `Ausgaben` (Webseiten, Fernsehgrafik, Ergebnisdaten, Online-Tool) und `Verbandsaktionen` (ESV, WDSF, TAF, Lizenz). Sie bekommen die Veranstaltung, den `Kontext` und wenige Rückwege als `Fensterzugang` und kennen die Klasse `Hauptfenster` nicht. Dessen öffentliche Methoden bleiben und reichen weiter. Neues gehört in den passenden Teil, nicht ins `Hauptfenster`.
- Urkunden- und Startnummerndesigner (2026-12-20): `designer.*` (`LayoutDesigner`, QGraphicsView/-Scene in mm, je Objekt ein Item, das sich über `zeichneFreiesFeld` genau wie im Druck zeichnet; Rückgängig über `QUndoStack` mit Zustandsschnappschüssen der Layouts; Raster 5 mm mit Einrasten). Einstieg über „Designer …“ in den Dialogen „Urkunden drucken“/„Startnummern drucken“ (`LayoutWahl` in `druckoptionen.*`); der Dialog schreibt Layouts und Wahl über `uebernimm` in die Veranstaltung, die im Designer übernommenen Profile auch nach Abbrechen des Druckdialogs. Testdruck nur über `zeigeVorschau`. Selbsttest-Schritt `designerselbsttest.cpp`.
- Ablaufplan (2026-12-21): `ablaufplanansicht.*` (`AblaufplanAnsicht`, QGraphicsView mit einem Element, das über `zeichneAblaufplan` aus `src/druck/ablaufplan.cpp` zeichnet; Zoom +/−/Einpassen, Strg+Mausrad; Sperrgründe über dem Plan; „Drucken …“ nur über `zeigeVorschau` in der Drucksprache). Einstiege: Knopf „Abläufe …“ in der Zeile „Regelwerk“ der Veranstaltungsseite (Reiter „Übersicht“ mit allen Abläufen aller Fassungen aus `ablaufuebersicht`, Reiter „Ablaufplan“ mit Fassung, Wettbewerbsart und Ablauf; seit 2027-01-01 stehen Senioren Gold Cup und Senioren Diamond Cup dort unter ihrem Namen, abgeleitet aus den Turnierformen, die nur ihre Startgruppen zulassen) und in der Spalte „Unterlagen“ der Ablaufseite (Ablauf des Turniers). Druckseitig `ablaufplanDokument(…)` mit `Abschnitt::ablaufplan` (Zeichnung auf Breite/Restseite eingepasst), Übergangstabelle und Zusatzangaben; bewusst nicht im Listenkatalog, damit Vergleichslauf und Turnierbericht unverändert bleiben.
- Videoausgabe (2026-12-20): `videoausgabe.h` mit drei Schichten – `videoszene*.cpp` (Modell + Auswahl → Texte, Sperre gegen vorzeitige Veröffentlichung; seit 2027-01-02 mit `flaggen.cpp` eigene Bibliothek `videoszene`, Kopf `videoszene.h` ohne Widgets), `videozeichnen.cpp` (QPainter, 1080er-Raster, `--video-beispiele`), `videofenster.cpp` (`VideoSteuerung`, `VideoAusgabe` als Fenster oder Vollbild auf einem Bildschirm). Die Regeln des Steuerfensters liegen seit 2027-01-02 ohne Widgets daneben: `videoauswahl` (welches Turnier, welche Runde, was fehlt), `videofreigaben` (Freigabe je Ergebnisstand), `videosendung` (was gesendet ist und was sich geändert hat), `videoautomatiklauf` (Takt der Automatik), `videovorlagenwahl` (welche Vorlage gilt). Ebenso beim Editor: `videolayout` (Auswahl, Ziehen, Kopieren, Zerlegen), `videoplatzhalter.cpp`, `videoelementlayout.cpp` (Layouts aus Elementen), `videobeispiel.cpp` (Beispielszenen). `videolagen` baut Turnierlagen für Prüfstand und Tests. Jeder Teil hat einen eigenen Test `tst_video…`. Seit 2026-12-24 zeigt `videogpu.cpp` das Bild wahlweise über die Grafikkarte (ADR-24), Bewegungen, Warteschlange und Zeichnen bleiben in `VideoAusgabe`. Rein lesend, deshalb auch am Arbeitsplatz „nur Ansicht“; Bedienung in `docs/videoausgabe.md`.

---
- Seit 2027-01-02 liegt der Schritt „Wertung“ als Ganzes in einem Rollbereich. Beim Öffnen zeigt die Erfassung zuerst einen angefangenen Zettel, erst danach den ersten offenen.
- Ein Wechsel der AJS-Fassung behält Startfolge, Tanzfolge und Solotänze. Gingen sie beim Wechsel des Wertungssystems verloren, fragt das Programm vorher.

## 6 Laufzeitsicht

### 6.1 Turnier im geführten Ablauf (Prüfung bis Abschluss) [gebaut]

```mermaid
sequenceDiagram
    actor TL as Turnierleitung / Büro
    participant UI as Ablaufseite (app)
    participant AB as kern/ablauf
    participant M as Veranstaltung (Modell)
    participant SP as daten/speicher

    TL->>UI: Turnier öffnen
    UI->>AB: weiterGesperrt(v, t, kontext)
    AB-->>UI: Grund oder leer
    TL->>UI: Weiter (Prüfung bestanden)
    UI->>AB: beginneTurnier(t, jetzt)
    AB->>M: Zustand läuft, Schritt Check-in
    TL->>UI: Anwesenheit erfassen, Weiter
    UI->>AB: legeErsteRundeAn(t, nurAnwesende)
    AB->>M: Vorrunde (über 6 Paare) oder Endrunde
    loop je Runde
        TL->>UI: Auslosung, Wertungen erfassen
        UI->>AB: weiterGesperrt (alle Zettel erfasst?)
        TL->>UI: Schnitt wählen, ggf. Begründung
        UI->>AB: legeNaechsteRundeAn(t, ri, anzahl, art)
        AB->>M: Folgerunde, Vermerk
    end
    TL->>UI: Endrunde auswerten, Abschlusscheckliste
    UI->>AB: schliesseTurnierAb(t, jetzt)
    AB->>M: Zustand abgeschlossen
    UI->>SP: speichere (entprellt, automatisch)
```

- „Zurück/Korrektur" ist reine Navigation. Gespeicherte Runden werden nur ersetzt, wenn sich ein anderes Starterfeld ergibt (Rückfrage). Die Rückfrage (Zahl der erfassten Wertungen, vorher Sicherung, Vorgabe „Nein“) ist eine gemeinsame Funktion für Ablauf und Rundenreiter (`bestaetigeRundenErsetzen` in `src/app/seiten.h`).
- Tastatur in der Zettelerfassung (2026-12-25): `ZettelTabelle` läuft in der Folge des gedruckten Zettels (15 Paare je Seite, darin Tanz für Tanz) und meldet Strg+Eingabe, Bild ab/auf und Eingabe am letzten Feld als Signale. Stimmt der Zettel, übernimmt ihn die Eingabetaste; bei abweichender Kreuzzahl braucht es Strg+Eingabe. Kreuzsummen und AJS-Zettel laufen über `EingabeTabelle` (`eingabetabelle.*`) weiter. Nach jedem Schritt hat die nächste Hauptaktion den Fokus; ein zweiter Druck binnen 500 ms gilt nicht. Prüfung mit echten Tastenfolgen: `erfassungsselbsttest.cpp`, einzeln mit `TANZTURNIER_SELBSTTEST_TEIL=erfassung`.
- Durch den Oberflächen-Selbsttest mit zwei Szenarien geprüft: 7 Paare VR→ER und 14 Paare mit zwei Gruppen, Gleichstand am Schnitt, Aufgabe in der Endrunde.

### 6.2 Wertung einer Kreuzrunde mit Schnitt [gebaut]

```mermaid
sequenceDiagram
    actor B as Büro
    participant R as Runden-Seite (app)
    participant AW as kern/auswertung
    participant Q as kern/qualifikation
    participant RA as kern/rundenablauf
    participant AB as kern/ablauf

    B->>R: Einzelkreuze je Wertungsrichter eingeben
    R->>R: setzeZettelErfasst je WR
    Note over R: falsche Kreuzzahl: nur Warnung (F11)
    R->>AW: Runde auswerten (Ausfälle angewandt)
    AW-->>R: Kreuzsummen, Reihenfolge
    R->>Q: Schnittanalyse
    Q->>RA: Kreuzvorgabe, mögliche Schnitte
    Q-->>R: Vorschläge mit Fundstelle
    B->>R: Paarzahl wählen, Begründung bei Abweichung
    R->>AB: legeNaechsteRundeAn
    AB-->>R: Folgerunde, Vermerk Schnitt
```

### 6.3 Digitale Wertung: Freigabe → Entwurf → Absenden → Übernahme [teilweise]

```mermaid
sequenceDiagram
    actor TB as Turnierbüro
    participant DS as Digiseite (app)
    participant HF as Hauptfenster
    participant D as DigiDienst (server)
    participant G as Digi im Browser
    actor WR as Wertungsrichter

    TB->>DS: PINs freigeben (einmal je Turnier)
    DS->>D: setzePinFreigabe(turnierId)
    HF->>D: setzeVeranstaltung (Ablauf bei „Wertungen erfassen“)
    D->>D: Runde öffnen, Freigabe-ID mit Fingerabdruck
    WR->>G: QR scannen, PIN oder Token
    G->>D: POST /api/digi/v1/anmelden
    D-->>G: Sitzung
    loop alle 3 s
        G->>D: GET auftrag
        D-->>G: freigegebene Runden
    end
    WR->>G: Kreuze / Plätze setzen
    G->>G: localStorage je WR und Freigabe
    G->>D: PUT runde/ID/entwurf (Revision)
    D-->>G: am Rechner gesichert
    D-->>DS: entwurfGeaendert (Live-Ansicht)
    WR->>G: Absenden
    G->>D: POST runde/ID/absenden
    alt Kreuzzahl weicht ab
        D-->>G: 409 warnung
        G->>D: erneut mit bestaetigt
    end
    D-->>G: abgesendet, Bogen gesperrt
    D-->>HF: bogenAbgesendet
    HF->>HF: prüfen, trageBogenEin, speichern
```

- Ändert sich die Runde nach der Freigabe (Startnummern, Tänze, Wertungsrichter), gilt die Freigabe als geändert. Geräte können dann nicht mehr absenden.
- Korrektur: Das Büro gibt den Bogen zurück (`entsperreBogen`). Die Spalte wird aus der Wertung entfernt, bis neu abgesendet wird.
- Seit 2026-12-19: PINs, Sitzungen, Freigaben und Entwürfe liegen zusätzlich in `<name>.digi`, jedes Ereignis im Protokoll `<name>.digiprotokoll` (8.3, 8.7, ADR-15). Nach einem Neustart setzt der Dienst mit gleichen Freigabe-IDs fort; Geräte mit neuerem lokalem Entwurf senden ihn über die Revision nach. Entsperren verlangt eine Begründung. Die Oberfläche meldet jede Übernahme ins Modell zurück (`meldeUebernahme`).
- **Grenze:** Ohne gespeicherte Veranstaltungsdatei bleibt der Digi-Zustand im Speicher.
- **Weg über die App [gebaut 2026-12-25]** (ADR-31): Nur Anfang und Ende unterscheiden sich vom Bild oben.
  1. Die App findet die Rechner und verbindet sich mit allen. Jeder meldet Turniere mit freigegebenen PINs, Zuordnung und Bindung; Lebenszeichen jede Sekunde, getrennt nach 5 s.
  2. PIN-Eingabe: Die App fragt alle Rechner, der zuständige antwortet mit einem Schein (2 min, einmal gültig). Damit öffnet sie ihre Wertungsmaske und trennt die übrigen Verbindungen.
  3. Nach der Quittung (bei AJS nach dem letzten Tanz) kehrt sie nach 10 s zurück und verbindet sich wieder mit allen. Liegt noch Ungesendetes auf dem Gerät, bleibt sie stehen.
  - Bindungen und Zuordnungen stehen in `<name>.digi`. Wem ein Digi gehört, entscheidet die App: Der erste Rechner behält es bis 60 s nach seinem letzten Lebenszeichen.
- Ausführlich in eigenem arc42-Dokument: [`digi-kommunikation.md`](digi-kommunikation.md) (Kanäle, Abläufe bei Störungen, Fristen, Sicherheit).
- Geprüft durch `tst_digi`, den Selbsttest (`digiTest`) und `tests/digi-live.mjs` (nicht in CTest). Echte Geräte sind nicht geprüft.

### 6.5 Druck über Vorschau [gebaut]

```mermaid
sequenceDiagram
    actor B as Büro / Check-in
    participant DD as Druckdialog
    participant DR as druck
    participant VS as Vorschau
    participant P as Drucker oder PDF

    B->>DD: Liste wählen (Katalog)
    DD->>DR: Dokument bauen (reine Daten)
    DR-->>DD: Dokument oder Dokument::fehler
    DD->>VS: Vorschau zeigen
    B->>VS: Drucken bestätigen
    VS->>DR: drucke(Dokument, QPagedPaintDevice)
    DR->>P: Seiten mit Kopf und Fuß
```

- Auslosungen werden beim Druck nie erzeugt. Listen nehmen die gespeicherte `Runde::auslosung`.
- Es gibt keinen Weg zum Drucker ohne Vorschau (`src/kern/annahmen.h`).
- Sprache: Der Kern liefert keine Sprache. Wo er bisher fertige deutsche Sätze für Ausdrucke baute (Schrittbegrenzung, Stichrundenergebnis), gibt er die Befunde zusätzlich als Daten (`schritthinweise`, `stichrundenBericht`); der Druck setzt sie über seine Begriffstabelle deutsch oder englisch zusammen. Die deutschen Kern-Texte bleiben für Oberfläche und HTML-Export.
- Ergebnisliste nach Stichrunde um Platz 1 (2026-12-20): Wo eine Stichrunde entschieden hat (`Ergebniszeile::nachStichrunde`), nimmt die Ergebnisliste Platz und Reihenfolge aus `gesamtergebnisImTurnier` (Regelzelle „SR“, Ergebnissatz als Hinweis); alle übrigen Zeilen bleiben die der Skating-Auswertung. Die Wertungstabelle zeigt weiter den Rechenweg der Endrunde. HTML nahm die Plätze schon aus dem Gesamtergebnis und schreibt den Stichrundensatz englisch aus `stichrundenBericht` (deutsch unverändert `stichrundenText`).
- Moderationslisten rechnen nichts selbst: Plätze aus `gesamtergebnisImTurnier`, Freigabe „Endergebnis steht fest“ wie die Ergebnisliste, Auswahl der vorzustellenden Paare aus `kern/vorstellung.h` – dieselbe Funktion nutzt die Tablet-Seite der Turnierleitung (`server/leitungsdaten.cpp`).

---

## 7 Verteilungssicht

### 7.1 Heute: Einzelplatz mit eingebettetem Webserver [gebaut / teilweise]

```mermaid
flowchart LR
    subgraph Turnierrechner["Turnierrechner (macOS / Linux / Windows)"]
        APP["tanzturnier<br/>Qt-Widgets-Anwendung"]
        WS["eingebetteter Webserver<br/>HTTP Port P, WebSocket P+1"]
        DATEI[("Veranstaltungsdatei JSON")]
        APP --- WS
        APP --> DATEI
    end
    DRUCKER["Drucker / PDF"]
    subgraph Hallennetz["eigenes Hallennetz (LAN / WLAN)"]
        DIGI["Digis: Handys/Tablets der WR<br/>Browser /digi"]
        MON["Monitore / Tablets<br/>Browser /monitor, /tablet"]
        DAPP["Digi-App<br/>Android, iOS"]
    end
    APP --> DRUCKER
    WS <-->|"HTTP, unverschlüsselt"| DIGI
    WS <-->|"HTTPS + WSS, Suche per mDNS"| DAPP
    WS -->|"HTTP + WebSocket"| MON
```

- Ein Rechner hält die Veranstaltung. Der Webserver hält eine Kopie davon und bekommt Änderungen entprellt.
- Verwaltungsseiten und PIN-Liste nur über Loopback auf dem Turnierrechner.
- Pakete (`paket/`, `docs/bauen.md`):

| System | Paket | Stand |
|---|---|---|
| macOS (arm64) | `.app` + DMG; mit Zertifikat „Developer ID“ signiert und notarisiert [vorbereitet], sonst ad hoc | [gebaut], Selbsttest aus gepackter App bestanden |
| Linux (x86_64, aarch64) | `.deb` und `.tar.gz` mit Qt; für x86_64 auch `.rpm` und AppImage | [gebaut 2026-12-26], im Container geprüft: x86_64 emuliert, Start unter X11 (Xvfb). `.deb` auf Debian 13 und Ubuntu 26.04, `.rpm` auf Fedora 45 und openSUSE, AppImage auf Ubuntu 24.04, Debian 13, Fedora 45 und openSUSE, mit eigener glibc auch auf AlmaLinux 9, Debian 12 und Ubuntu 22.04 (ab glibc 2.34). Das AppImage packt sich in den Cache des Benutzers aus und nimmt fehlende Systembibliotheken aus dem Paket (`paket/linux/appimage`). Echter Bildschirm, Wayland und CUPS nicht geprüft |
| Windows (MSVC/MinGW) | Installer und ZIP über `paket/windows/bauen.ps1` | [gebaut 2026-12-26] in GitHub Actions (Windows Server 2022, x64): installieren, starten, deinstallieren |
| CI | `.github/workflows/paket.yml`: testet unter Linux, baut macOS, Linux, Windows, Android und iOS vom selben Commit und lädt sie gemeinsam hoch, iOS zu TestFlight (`docs/bauen.md` „CI“) | [gebaut 2026-12-26], bis zum Unterordner `test` geprüft |

### 7.2 Mehrplatzbetrieb [teilweise: Stufen 2a und 2b gebaut; offen sind Digis am Arbeitsplatz und „Hauptrechner werden …“]

> **Detailkonzept: [`docs/architektur/mehrplatz.md`](mehrplatz.md)**. Dort stehen Rollenautomat, Ankündigungsformat, Kopplung, Ampel-Schwellen, Änderungsmodell, Sperren, Fehlerfälle, Sicherheit, Modelländerungen und Stufenplan. Bestätigte Vorgaben und Entwurf sind dort getrennt gekennzeichnet.
>
> Stand 2026-12-19, Stufe 1:
>
> - Das Modul `src/netz` ist gebaut und getestet: Ankündigung über UDP Multicast und Broadcast, Rollenautomat mit Ernennung von Hand und Amtszeit, WebSocket-Verbindung mit Kopplungscode und Herzschlag, Ampel, Änderungsprotokoll mit Nachholen und Abzug, Turniersperren.
> - Integrationstest: 1 Hauptrechner + 3 Arbeitsplätze auf localhost, zwei Veranstaltungen im selben Netz.
> - Seit Entscheidung E3 (2026-12-19) verschlüsselt: `wss://` mit selbst erzeugtem Zertifikat je Rechner (OpenSSL) und angeheftetem Fingerabdruck. Die Ankündigungen tragen einen HMAC aus dem Kopplungscode.
>
> Stand 2026-12-20, **Stufe 2a gebaut** (Nutzerauftrag „Ja, anbinden“): Veranstaltungskennung im Modell und in der Datei; Rechneridentität, angeheftete Fingerabdrücke und Kopplungscodes im AppData-Ordner; Gespeicherte Veranstaltungen werden von selbst bereitgestellt (seit dem Nachtrag 2026-12-20 ohne Kopplungscode, Code als Option; Fenster mit Adresse, QR-Code, Fingerabdruck), Arbeitsplatz sucht live, verbindet per Doppelklick (Fingerabdruck still angeheftet) und zeigt die Veranstaltung **nur lesend**. Verteilt wird nach jeder Änderung der vollständige Stand (gepackt), das Protokoll wird verdichtet. Ampel und Netzwerkstatus an beiden Rollen. **Stufe 2b offen:** Bearbeiten vom Arbeitsplatz (seit 2026-12-21 mit Sperre gebaut für Stammdaten, Flächen, Turnierliste, Turnierseite und Startliste; Runden/Ergebnis und Turnierfenster am Arbeitsplatz weiter offen), Offline-Weiterwerten, Hauptrechnerwechsel und Konfliktauflösung in der Oberfläche. Handprüfung Mac ↔ Windows: `docs/mehrplatz-erprobung.md`.
>
> Stand 2026-12-21, **Sperrbereiche** (Nutzervorgabe, V8 geändert): Die Sperrverwaltung führt Text-Schlüssel `veranstaltung`, `flaechen`, `turniere`, `turnier:<id>` (altes JSON mit `turnier`-Zahl wird gelesen). Seiten mit Sperrbereich fordern bei der ersten Eingabe an (auch der Hauptrechner, lokal und sofort) und geben beim Verlassen der Seite, beim Wechsel/Schließen der Veranstaltung und beim Trennen frei; über der Seite steht „Wird gerade an Rechner „X" bearbeitet – nur Ansicht". Ein Arbeitsplatz mit Sperre sendet nur den Ausschnitt (`kopf:<x>`) mit erwartetem Bereichsstand; der Hauptrechner prüft die Sperre, wendet nur diese Felder an, speichert und verteilt. Zahlungen, WR-Anwesenheit, Starter und Check-in bleiben unberührt. Löschen eines fremd gehaltenen Turniers wird abgelehnt. Starter, Wertungsrichter, Offizielle, Panels und Check-in bleiben ohne Sperre (Annahme). Turnierseite und Startliste sind am Arbeitsplatz mit `turnier:<id>` bearbeitbar (Turnier-Auftrag); Starterdaten aus der Startliste (Namen, neuer Starter, einheitliche Nummern) sind dort bewusst gesperrt. Details `mehrplatz.md` 6 und 7.1.
>
> Stand 2026-12-21, **Prüfliste der nicht übertragenen Eingaben**: Was der Arbeitsplatz unter `nicht-uebertragen/` sichert (abgelehnter Auftrag, Sperre verloren, Verbindung beendet), zeigt der Netzwerkstatus unter „Nicht übertragene Eingaben …“: je Eintrag Bereich, Zeit, Rechner (seit heute in der Datei, alte Dateien ohne), Grund und ein Vergleich mit dem aktuellen Stand. „Übernehmen“ holt die Sperre des Bereichs (eigener Halter `pruefliste`), wendet den gesicherten Ausschnitt nach Rückfrage auf den Arbeitsstand an und schickt ihn als normalen Auftrag `kopf:<x>` bzw. `turnier:<id>`; die Datei wird erst nach Bestätigung des Hauptrechners mit Vermerk nach `uebernommen/` verschoben, bei erneuter Ablehnung bleibt sie offen (keine zweite Datei gleichen Inhalts). „Verwerfen“ verschiebt nach `verworfen/`. Nichts wird gelöscht oder überschrieben. Logik ohne Oberfläche in `app/pruefliste.*` (Bibliothek `netzbetrieb`), Dialog `app/prueflistedialog.cpp`. Details `mehrplatz.md` 7.2.

Vorgaben des Nutzers (2026-12-19):

- **Mehrere Veranstaltungen im selben Netz**, je Veranstaltung ein Hauptrechner. Alles hängt an einer stabilen Veranstaltungskennung. Ein Rechner nimmt nur an **einer** Veranstaltung teil.

- Bis zu 30 Rechner bei Großveranstaltungen, eigenes Netz vor Ort (Kabel und WLAN).
- **Hauptrechner wird von Hand bestimmt.** Keine automatische Übernahme. Fällt er weg, bestimmt und bestätigt die Turnierleitung einen neuen.
- Jeder Rechner hält eine laufend aktuelle Kopie und kann Hauptrechner werden. Arbeitsplätze folgen einem neuen Hauptrechner von selbst.
- **Ankündigung im Netz**: Arbeitsplätze finden den Hauptrechner über ein eigenes UDP-Format (Multicast und Broadcast, alle 2 s, kein mDNS). Ausweg: Adresse oder QR-Code von Hand (Entwurf, gebaut in `src/netz`).
- **Sternverbindung**: alle Arbeitsplätze zum Hauptrechner. Kein Netzlaufwerk, kein Datenbankserver (Entwurf, vom Nutzer nicht ausdrücklich bestätigt).
- **Verbindungsanzeige** an jedem Rechner: grün (verbunden), gelb (holt Stand nach), rot (keine Verbindung).
- **Erkennung mehrerer Hauptrechner**: Konflikt sichtbar machen, nicht still weiterarbeiten.
- **Exklusives Öffnen eines Turniers**: Ist das Turnierfenster an einem Rechner offen, kann kein anderer es öffnen. Die Sperre gilt vorerst nur für die Durchführung, nicht für Check-in und Stammdaten. Eine hängende Sperre nach Absturz darf die Turnierleitung von Hand lösen.
- Bei Netzausfall darf der Rechner mit geöffnetem Turnier weiterwerten und später abgleichen. Check-in ohne Verbindung zeigt nur „warten auf Verbindung".
- Stammdaten und Check-in je Datensatz versioniert (Entwurf).
- **Startgeld über das Netz [gebaut 2026-12-20]**: Der Check-in-Arbeitsplatz bucht Zahlungen als Auftrag im Bereich `startgeld:<StarterId>` (ohne Turniersperre, ohne Versionsprüfung, nur Anhängen); der Hauptrechner bucht, speichert sofort und verteilt den Kopf. Ohne Verbindung wird nicht gebucht. Anwesenheit und Nachmeldung gehen seit 2026-12-28 denselben Weg (`checkin:<…>`, `mehrplatz.md` §5.3).

```mermaid
flowchart TB
    HR["Hauptrechner<br/>von Hand bestimmt<br/>hält Veranstaltungsdatei"]
    A1["Arbeitsplatz Check-in<br/>Kopie, Anzeige grün/gelb/rot"]
    A2["Arbeitsplatz Turnier A<br/>Turniersperre"]
    A3["Arbeitsplatz Turnier B<br/>Turniersperre"]
    DG["Digis"]
    HR <--> A1
    HR <--> A2
    HR <--> A3
    A2 <--> DG
```

- Offen: ob die Digis künftig mit dem Hauptrechner oder mit dem Arbeitsplatz des Turniers sprechen. Das Diagramm zeigt den Vorschlag „Arbeitsplatz des Turniers" (`mehrplatz.md` Abschnitt 8, Entscheidung E2).
- Heutige Vorkehrung: Turnier, Runden und Wertungsrichter werden über stabile IDs angesprochen, nicht über Listenpositionen.
- Das Modell enthält seit Stufe 2a die Veranstaltungskennung (`Veranstaltung::kennung`, Feld `kennung` in der Datei, additiv), aber noch keine Sperre und keine Versionen. Sperren, Versionen je Bereich und Urheber je Änderung führt vorerst `src/netz`. Die nötigen Modelländerungen stehen in `mehrplatz.md` Abschnitt 11.

---

- Seit 2027-01-01: Begrenzt sind die Verbindungen am Hauptrechner (200 Rechner, 40 unangemeldete je Adresse) und die Digi-Verbindungen ohne Anmeldung (100 je Adresse, 300 zusammen). Doppelte Rechnerkennungen (kopiertes Rechnerabbild) erkennt `netz::Knoten` am Laufwert der Ankündigung; der Rechner zieht eine neue Kennung.

Seit 2027-01-02 (Prüfrunde 4), Protokoll 13:

- `Netzstand::teams` nennt je Rechner den letzten übernommenen Auftrag mit einer Aufstellung. Beim nächsten Bereitstellen gelten Aufträge bis dahin als angekommen; spätere Änderungen eines Teams werden zusammen geprüft.
- Nachmeldung und Rücknahme desselben Paars überholen einander in der Merkliste, die Rücknahme auch frühere Check-ins.

## 8 Querschnittliche Konzepte

### 8.1 Datenmodell und Dateiformat [gebaut]

- Eine JSON-Datei je Veranstaltung (`nachJson`/`ausJson` in `src/daten/speicher.h`).
- Beschreibung für andere Programme in `dateiformat/`: JSON Schema, Beispieldateien, Änderungsprotokoll. Jedes neue Feld kommt dort hinzu; `tst_dateiformat` hält Schema, Beispiele, Protokoll und Code zusammen.
- `kFormatVersion = 2`: zentrale Starter-/Wertungsrichterlisten mit Meldungen je Turnier. Version-1-Dateien werden beim Laden überführt.
- `kFormatVersion = 3` (2026-12-21, Regel-Engine Schritt 6, ADR-21): je Runde `phase`, `phasentyp` (`sichtung`/`auswahl`/`platzierung`), `plaetze` (`{"ab"}` und/oder `{"anschliessendAn"}`), `feldAus` (`{"runde", "liste": "gewaehlte"|"uebrige"}`) und `schnappschuss` (`{"ablauf", "wertung", "abgeleitet", "bausteine": [{"facette", "baustein", "parameter"}]}`, Muster `AjsRunde::regeln`, `src/kern/schnappschuss.h`). Geschrieben wird nur, was gesetzt ist; fehlt = wie bisher abgeleitet. Eigene Version statt additiv, weil ein älterer Stand die Felder still überginge (parallele Platzierungsphasen falsch). Altdateien (1/2): `phase`/`phasentyp` aus der heutigen Ableitung, Schnappschuss aus dem Regelwerk des Turniers (`abgeleitet`), `plaetze`/`feldAus` leer; die offene letzte Runde (keine Platzierungsrunde) bleibt ganz leer (`src/kern/phasenstand.*`). Strenges Laden mit Feldpfad: Format > 3 („neuerer Programmstand“), unbekannter Phasentyp, unbekannte `feldAus.liste`, `feldAus.runde` nicht früher, Baustein im Schnappschuss unbekannt, nicht umgesetzt oder falsche Facette. Im Netz Protokollversion 3 (`src/netz/protokoll.h`, `docs/architektur/mehrplatz.md`).
- `kFormatHoffnungsrunde = 4` (2026-12-29): wie 3, dazu an einer Hoffnungsrunde `direktWeiter` (Startnummern, die an ihr vorbeigehen). Geschrieben wird 4 nur, wenn eine Runde das Feld hat; alle anderen Dateien bleiben bei 3 und bytegleich. Ein älterer Stand lehnt Format 4 ab, statt die direkt Qualifizierten für ausgeschieden zu halten. Beim Laden abgelehnt: leere Liste, doppelte Nummern, Nummern, die die Runde selbst tanzen, das Feld an der ersten Runde oder einer Endrunde.
- `kFormatTaf = 5` (2026-12-29): wie 4, dazu `verband` an Turnieren des TAF und die Fassung des TAF-Regelwerks unter `regelwerk`. Geschrieben wird 5 nur mit einem TAF-Turnier. Ein älterer Stand hielte das Turnier für ein DTV-Turnier und meldete es an die ESV; deshalb lehnt er die Datei ab. Beim Laden abgelehnt: ein unbekannter Verband.
- `kFormatSperreDuell = 6` (2026-12-30): dazu `gesperrt` am Starter, `sperre` am Ausfall (vorläufige Sperre) und `duell` an einer Runde (Duell-Finale). Geschrieben wird 6 nur, wenn eines davon vorkommt. Ein älterer Stand überginge die Felder, zeigte das gesperrte Paar öffentlich und verlöre sie beim Speichern; deshalb lehnt er die Datei ab. Wird die Sperre aufgehoben, bekommt die Datei wieder die niedrigere Nummer. Im Netz Protokollversion 5.
- Format 10 (2027-01-01): geschrieben nur, wenn `esvWettbewerbsart`, `abmeldungAusEsv`, `esvAngenommen`, `wdsfHochgeladen` oder `netz.teams` vorkommt. Ein älterer Stand lehnt die Datei ab, statt die Felder beim Speichern zu löschen.
- `kFormatNachmeldungUnterschrift = 7` (2026-12-31): für `nachmeldungOffen` an der Meldung, `digitalAbgegeben` an der Runde und `esvRanglistenId` am Turnier. Geschrieben wird 7 nur, wenn eines davon vorkommt. Ein älterer Stand löschte sie beim Speichern still; damit hielte eine unbestätigte Nachmeldung nichts mehr auf und unterschriebene Bögen wären wieder von Hand änderbar.
- `kFormatZielzahl = 9` (2027-01-01): für `zielzahl` und `kreuzeAusRunden` an der Runde (Diamond Cup). Geschrieben wird 9 nur, wenn eines davon vorkommt. Ein älterer Stand hielte die Kreuzvorgabe für die Zielzahl, zählte nur die Kreuze der letzten Runde und ließe andere Paare weiter. Beim Laden abgelehnt: Zielzahl 0 oder unter -1, keine frühere oder doppelte Runde. Im Netz Protokollversion 10.
- **Additive Weiterentwicklung**: Neue Felder bekommen eine Vorgabe, die dem alten Verhalten entspricht (im Modell als „additiv" kommentiert, z. B. `Sonderstart`, `Turnierablauf`, `Ablaufzustand::Unbestimmt` für alte Dateien).
- **Stabile IDs**: Ganzzahl-IDs, eindeutig je Veranstaltung, ab 1. Runden verweisen über Startnummern, Wertungsrichter über die effektive Liste der Runde.
- Rohdaten bleiben erhalten: Wertungen getrennt von Ausfällen, Lifts und Vermerken. Die Auswertung rechnet immer neu.
- Startgeld (2026-12-20, additiv ohne neue Formatversion, damit ältere Programmstände im Mehrplatzbetrieb weiter lesen): Turnier `"startgeld": {"gebuehr", "nachmeldezuschlag"}`, Meldung `"startgeld": {"art": "befreit"|"abweichend", "betrag"}`, oben `"zahlungen": [...]`. Beträge als ganze Cent (JSON-Ganzzahl, gelesen mit `toInteger`, 64 Bit). Fehlt ein Feld: Gebühr 0, Vorgabe, nichts bezahlt. Geschrieben wird nur, was vom Leerwert abweicht.
- Layouts für Urkunden und Startnummern (2026-12-20, additiv ohne neue Formatversion, `src/daten/layoutdatei.*`, Modell `src/kern/layout.h`):
  - oben `"layouts": [...]` (Kennung, Name, Art `urkunde`/`startnummer`, Format `A4`/`A5`/`eigen` mit `quer` bzw. `breiteMm`/`hoeheMm`, `objekte` in Ebenenfolge, `hintergrund`, `hintergrundDrucken`), `"layoutBilder": [{"kennung": SHA-256, "typ", "daten": Base64}]`, `"layoutWahl": {"urkunde", "startnummer"}`.
  - Objekt: `art` (`text`/`bild`/`linie`/`rahmen`), `x`, `y`, `b`, `h` in mm; Text mit `text`, `uebersetzbar`, `schrift`, `punkt` (0 = passend), `fett`, `kursiv`, `ausrichtung` (Qt-Bits), `farbe`; Linie/Rahmen mit `farbe`, `strichMm`; Bild mit `bild` (Kennung).
  - Fehlt alles: keine Layouts, feste Ausgabe wie bisher. Geschrieben wird nur bei vorhandenen Layouts; Bilder nur, wenn ein Layout auf sie verweist. Verweist die Wahl auf ein fehlendes Layout, gilt die feste Ausgabe.
  - Vorlagendatei (`.json`, Benutzerordner `Dokumente/Tanzturnier/Layouts`): `{"art": "tanzturnier-layout", "format": 1, "layout", "bilder"}`; beim Laden neue Kennung, Bilder nicht doppelt.

### 8.2 Regelwerk als Daten und Annahmen [gebaut / teilweise]

- `regelwerk/dtv-tso-<fassung>.json`: Wettbewerbsarten → Startgruppen, Startklassen, Turnierarten mit Tänzen, Turnierformen mit Wertungsrichterzahl, je TSO-Fassung eine Datei mit Feld `fassung`. Als Qt-Ressourcen eingebunden; das Hauptfenster lädt alle und stellt die der Veranstaltung bereit.
- Tänze je Klasse (`taenzeJeKlasse`): `ohne` lässt Tänze weg (D), `anzahl` lässt unter den übrigen wählen (E: ein Tanz, TSO F I 3.2, seit 2026-12-27). Was die TSO nicht festlegt, rät das Programm nicht: In der E-Klasse ist kein Tanz vorbelegt, und die Prüfung sperrt, bis einer gewählt ist. Ein neues Turnier („Hauptgruppe D Standard“, `vorlageTurnier`) bekommt die Tänze seiner Klasse. Ein Klassenwechsel auf der Turnierseite zieht die Tänze mit, wenn die neue Klasse andere tanzt (D, E gegenüber den übrigen), aber nur ohne angelegte Runden und nur, wenn die Tänze bisher der alten Klasse oder der ganzen Turnierart entsprachen; eine eigene Auswahl bleibt (`wechsleStartklasse`). Veranstaltungen behalten ihren eingebetteten Regelstand, bis jemand beim Öffnen wechselt.
- `regelwerk/dtv-aufstieg.json`: Aufstiegstabelle. Berechnung ist abgeschaltet (`Veranstaltung::aufstiegBerechnen = false`).
- `src/kern/annahmen.h`: Nutzerentscheidungen zu Regelfragen, die die TSO nicht eindeutig beantwortet (F1–F11, kein Autodruck, AJS, Beschluss, Sternchen). Eine Stelle; Schalter nur für F4, F10 und F11, alles Übrige als Kommentar. Der Turnierbericht listet sie nicht auf.
- Rechenregeln, die sich zwischen Fassungen unterscheiden, stehen seit ADR-17 in den Regeldateien (Kreuzvorgabetabelle, Sternchen, Pausen, seit 2026-12-19 auch Endrundengröße, 7er-Endrunde, Zwischenrundenhöchstzahl und Pausentext). Der Kern fragt keine Fassungskennung ab (Test `keineFassungsvergleicheImKern`).
- Sternchenpaare (seit 2026-12-20): gleiche Bauweise wie die WDSF-Freilose, aber nach `regeln.sternchen` (Formen, Schwelle, Tabelle 4.2.4.5). Kernfunktionen in `rundenablauf.h` (`sternchenWirksam`, `sternchenInFolgerunde`, `sternchenHinweise`); `legeErsteRundeAn`/`legeNaechsteRundeAn` lassen die Gesetzten aus bzw. fügen sie ein. Kein neues Modellfeld (`Meldung::gesetztFuerRunde` gab es schon), Speicherformat unverändert.
- Aufstieg durch Beschluss (seit 2026-12-20, TSO 2027 D 5.5.6, F I 7.2.4): Modellfeld `Meldung::beschluss` (`AufstiegDurchBeschluss`: erfasst, Bemerkung, Zeitpunkt), additiv als JSON-Objekt `aufstiegDurchBeschluss` an der Meldung (fehlt = kein Beschluss). Regeln im Kern `kern/beschluss.*` (Zulässigkeit nach Turnierform/Klasse/Ergebnis, Setzen/Rücknahme mit Vermerk, Sperre nach Abschluss bzw. Rückfrage nach gespeicherter ESV-Datei), genutzt von Ablauf-Maske, ESV (`aufstieg` = 2), Druck und HTML. Ob die Regel gilt, steht in der Regeldatei (optionale Fundstellen-Schlüssel `aufstiegDurchBeschluss` für Paare, `aufstiegDurchBeschlussSolo` für Solo/Synchro Duo, beide in TSO 2026 und 2027; `beschlussErsatzbestaetigung[Solo]` nur 2027 für die Hinweise auf LTV-Ersatzbestätigung). Keine Fassungsvergleiche im Kern.

### 8.2b Stichrunden [gebaut 2026-12-19]

- Eigene Rundenart außerhalb von `Turnier::runden` (`Turnier::stichrunden`), damit Rundenfolge und „in späterer Runde = weitergekommen“ unberührt bleiben. Kern: `src/kern/stichrunde.*`.
- Platz 1 (Anhang 2 Regel 11): Anlass nur bei auch nach Regel 11 geteiltem Platz 1; wer entscheidet, steht in `regeln.zustaendig.gleichstandPlatzEins`. Nur die betroffenen Paare, alle Turniertänze (Annahme), Skating; nur die strittigen Plätze ändern sich (`wendeStichrundenAn` in `gesamtergebnisImTurnier`).
- Meisterschaftsqualifikation (F I 6.5.6): Pflicht, ändert keine Plätze (6.5.6.4), entscheidet nur die Berechtigung. Gleichstand in der Endrunde bleibt geteilt (offene Frage).
- Ob es Stichrunden gibt, sagt `verfahren.stichrunde` (`skating`/`keine`). Erfassung im Ergebnis-Schritt (`StichrundenDialog`), Druck „Wertungsrichterzettel Stichrunde“ und „Wertung der Stichrunde“ über die Vorschau, Abschnitt im Turnierbericht, Hinweis im HTML-Export. ESV überträgt keine Einzel-Stichrunde (offener Punkt, Warnung beim Export).

### 8.2c Zweites Wertungsverfahren: absolute Wertung (WDSF AJS) [gebaut 2026-12-20]

Der WDSF-Regelstand ist `regelwerk/wdsf-2027.json`; offene oder noch nicht
gerechnete WDSF-Teile stehen dort ausdrücklich unter `regeln.offen` bzw.
`regeln.nichtUmgesetzt`. Die AJS-Toleranz wird je Turnierform und Rundentyp
aus `geltung[].toleranz` vorbelegt. Gleichstands-Ausnahmen für 25–28 Paare
(Viertelfinale) und 13–14 Paare (Halbfinale) werden bei der Rundentyp-Erkennung
berücksichtigt.

- Je Runde wählbar: `Runde::verfahren` = Kreuze/Skating (Vorgabe) oder `Ajs`. Daten der AJS-Runde in `Runde::ajs` (`AjsRunde`): **Kopie des AJS-Regelblocks** (Fassung, Verfahrenskennung, Komponenten, Toleranzen …), gewählte Toleranz, Gruppen, Tanzarten (Gruppe/Solo), ausgefallene WR, Einzelwertungen in Hundertsteln, Abzüge der Chairperson in Tausendsteln. Die Runde bleibt dadurch ohne Regelwerk nachrechenbar, auch wenn die Regeldatei später eine neue AJS-Fassung bekommt.
- Kern `src/kern/ajs.*`: Ganzzahlrechnung (Median, Toleranzfenster um den **eigenen** Median, Grenze zählt, Mittel auf 3 Stellen halb von null weg, Rückfall Mittel aller), Platzierung mit geteilten Plätzen, Auswahl der Weiterkommenden (alle Gleichstehenden; nur beim Schnitt ins Finale kann die Chairperson „keines“ wählen), Prüfungen. Verfahren nach Kennung (`ajs-3`); eine unbekannte Kennung wird vom Lader und von `werteAjs` abgelehnt – nie still mit einem anderen Verfahren gerechnet. Ein `ajs-4` kommt als weiterer Zweig neben `ajs-3` hinzu (`ajsVerfahrenUmgesetzt`).
- Anbindung: `werteEndrundeImTurnier`, `gesamtergebnisOhneStichrunden` (Nicht-Finale: Punkte in Tausendsteln statt Kreuzen, höher = besser; Finale: Rang), `abschlusslageImTurnier`, `ausgeschiedenePaare`, `istKreuzrunde`. Kreuzrunden und Skating sind unverändert.
- Was nur Daten sind (neue AJS-Fassung = neue Regeldatei bzw. neuer `ajs`-Block): Fassungsnummer, Komponenten und Gruppen, Gewichte, Wertebereich und Raster, Toleranzliste und Vorgabe, Geltung (Turnierform × Rundentyp), Startgruppen, Finaltanzfolge, WR-Zahlen, Werte je WR und Tanzart. Was Code braucht: andere Streich-/Mittelungsregel, andere Rundung oder Nachkommastellen, anderer Gleichstandsbruch, Abzug anders als je Tanz → neue Verfahrenskennung. Einzelheiten: `docs/wdsf-ajs-berechnung.md` Abschnitt 7, Schema: `docs/regelwerk-format.md`.
- Oberfläche `src/app/ajsdialog.*` (Turnierablauf → „Absolute Wertung (AJS) …“): Verfahren/Gruppen/Toleranz, Tastatur-Erfassung („875“ = 8,75), Ergebnis mit Aufschlüsselung, Folgerunde. Druck: AJS-Zettel, Ergebnisliste, Einzelwertungen (Vermerke: Fassung, Toleranz, Gruppen, Abzüge). HTML: nur Platz und Punkte.

Rückzug und Disqualifikation laufen über `Runde::ausfaelle`; Wertungen ab dem
Ausfall werden nicht verlangt oder gezählt, Rückzug vor der Runde und DQ werden
Letzter. Mehrere solche Paare teilen den letzten Platz. Der Sonderfall
„Letzter im Tanz“ bei einem unterbrochenen AJS-Solo bleibt fachlich offen.

### 8.2a Regelwerksfassung je Veranstaltung [gebaut]

- `Veranstaltung::regelwerk {tso, wdsf}` hält die Fassung, nach der die Veranstaltung läuft. Gespeichert im Feld `regelwerk` der Veranstaltungsdatei.
- Regelwerk als Daten (ADR-17): Jede Fassung beschreibt sich vollständig in ihrer Regeldatei (Schema in `docs/regelwerk-format.md`): Rundentabelle, Pausen, Sternchen, Zuständigkeiten, Schalter, Verfahrenskennungen, Fundstellen. Der Kern nimmt `const Regelwerk&` und fragt nie nach der Kennung (statische Prüfung `tst_rundenablauf::keineFassungsvergleicheImKern`). `src/daten/regelwerkdatei.*` lädt streng (Feldpfad-Meldungen, kein Rückfall, Zusatzfelder in Schema 1 nur Warnung, in Schema 2 Fehler), meldet mitgelieferte (Ressource, schreibgeschützt) und eigene (AppData `regelwerke/`, Test: `TANZTURNIER_REGELWERKE`) Fassungen in der Registry an. Die Veranstaltungsdatei speichert je Verband Prüfsumme (SHA-256 der kanonischen Form), seit 2026-12-21 eine zweite Prüfsumme über die Rechengrundlage (ohne `kommentar`/`hinweis`, `regeln.offen`/`nichtUmgesetzt`) und den Inhalt – auch bei mitgelieferten Fassungen (gekennzeichnet `tsoMitgeliefert`/`wdsfMitgeliefert`; bis 2026-12-20 nur bei eigenen). Beim Öffnen gilt der eingebettete Stand. Weicht die installierte Fassung gleicher Kennung ab (`pruefeRegelstand`, Kern; Dialog in `Hauptfenster::pruefeRegelwerksstand`): nur Texte verschieden → installierte gilt, Hinweis; Rechengrundlage verschieden → Rückfrage „gespeicherten Stand behalten oder wechseln“, Warnung bei gewerteten Runden; Altdatei ohne Inhalt → installierte gilt wie bisher, aber mit sichtbarem Hinweis (früher nur Statuszeile, und die Rückfrage gab es nur bei eigenen Fassungen). Nachbesserung nach Review (2026-12-21): Eine abgelehnte Einbettung (neueres Schema, unbekanntes Verfahren …) bleibt als rohes Objekt samt `<k>Mitgeliefert` und Prüfsumme im Modell (`Regelwerksfassung::tsoInhalt`/`tsoMitgeliefert`) und wird unverändert zurückgeschrieben – beim Speichern wie bei `nachJson` im Netz –, bis die Fassung bewusst gewechselt wird (Rückfrage beim Öffnen, wenn eine Fassung gleicher Kennung installiert ist; Umstellen in den Veranstaltungsdaten, das dann ausdrücklich auf den wegfallenden Stand hinweist; Datumswechsel fragt je Verband, TSO wie WDSF). Nach dem Laden einer Einbettung gilt die aus dem Inhalt berechnete Prüfsumme; weicht die gespeicherte ab, wird sie ersetzt und beim Öffnen ein Hinweis gezeigt (`<k>EinbettungHinweis`). `<k>Mitgeliefert: true` gilt nur, wenn zu Verband und Kennung eine mitgelieferte Fassung installiert ist; sonst wird der Stand als eigene Fassung behandelt (sichere Richtung: „angepasstes Regelwerk“, ESV-Warnung, Hinweis beim Öffnen); das gelesene Kennzeichen wird trotzdem zurückgeschrieben, damit ein Rechner ohne diese Fassung es im Mehrplatzbetrieb nicht für alle tilgt. Die zweite Prüfsumme „Rechengrundlage“ eines nicht geladenen Stands wird nicht mitgeführt (nur Anzeige, aus dem Inhalt berechenbar). Bekannte Grenze: Ältere Programmstände (vor 2026-12-21) kennen `tsoMitgeliefert`/`wdsfMitgeliefert` nicht; sie zeigen eine eingebettete mitgelieferte Fassung als „angepasstes Regelwerk“ und verlieren das Kennzeichen beim Speichern (im Mehrplatzbetrieb mit gemischten Ständen). Die Formatanhebung, mit der ein alter Build solche Dateien ablehnt, kam mit Engine-Schritt 6 (Format 3, 2026-12-21, 8.1; im Netz Protokollversion 3). Unbekanntes `runde.verfahren` in der Veranstaltungsdatei lehnt das Laden mit Feldpfad ab (früher still Kreuze). Ab Format 3 ebenso eine fehlende oder unbekannte `runde.art` bzw. `ausfaelle[].art` (Review 2026-12-21; Format 1/2 unverändert mit Ersatzwert). Lader-Warnungen der Regeldateien erscheinen in Protokoll, Statuszeile und Veranstaltungsdaten. Optionales Feld `revision` (Vorgabe 1). Prüfsummen der mitgelieferten Dateien festgenagelt (`tst_regelpruefsummen`), Vergleichslauf `tst_vergleichslauf` (ADR-21). Eigene Fassungen erscheinen als „nach angepasstem Regelwerk <Name> (Basis TSO …)“; der ESV-Dialog warnt. WDSF: `regelwerk/wdsf-2027.json` (Redance entfällt laut Nutzer 2026-12-20; absolute Wertung als Block `ajs`, 8.2c).
- Katalog in `src/kern/regelfassung.h`: aus der Registry gebildet; Kennung, Anzeigename, gültig ab/bis, Herkunft. `fassungFuerDatum` liefert die Vorgabe; `belegeRegelwerkVor` füllt fehlende Felder aus dem ersten Veranstaltungstag (sonst frühestes Turnier, sonst neueste Fassung).
- Mehrere Fassungen je Jahr, letzte vorhandene gilt (2026-12-19, Nutzervorgaben): Die Kennung ist eine freie Zeichenkette (z. B. `2027-07`), nie eine Jahreszahl (statische Prüfung `fassungskennungNieAlsJahreszahl`). Die Vorgabe bestimmt allein `gueltigAb`, tagesgenau: Es gilt die zuletzt begonnene mitgelieferte Fassung. Nach dem Ende der jüngsten und in Lücken gilt die zuletzt begonnene, vor der ältesten die älteste, jeweils mit ruhigem Hinweis in den Veranstaltungsdaten (`waehleFassungFuerDatum`). Gleiches `gueltigAb` zweier mitgelieferter Fassungen lehnt der Katalog ab; Überlappungen meldet der Lader als Warnung (`pruefeFassungsfolge`). Eine gespeicherte, aber fehlende Fassung bleibt Platzhalter mit gesperrter Prüfung; die Oberfläche bietet die letzte vorhandene nur zum bewussten Umstellen an.
- Anlegen belegt vor; ältere Dateien ohne Feld bekommen beim Laden die Fassung aus dem Datum.
- Das Turnier entscheidet den Verband (`regelwerkDesTurniers`): DTV → TSO-Fassung, WDSF → `regelwerk/wdsf-2027.json`. Die WDSF-Datei enthält die belegten Regeln und den AJS-Block; nicht belegte bzw. noch nicht gerechnete Teile stehen ausdrücklich unter `regeln.offen` bzw. `regeln.nichtUmgesetzt`.
- Sichtbar in den Veranstaltungsdaten (umstellbar, Warnung nach gewerteten Runden), im Turnierbericht, in der Fußzeile der Turnierlisten („nach TSO 2027“) und in der Kopfzeile des HTML-Exports. Die ESV-Datei hat kein Feld dafür.
- Neue Fassung: Regeldatei `dtv-tso-<kennung>.json` mit allen Feldern, Ressource in `src/app/CMakeLists.txt`, Tests ergänzen; Code nur für ein neues Rechenverfahren (Schritte in `docs/regelwerk-format.md`).
- Fundstellen je Fassung (2026-12-19): `src/kern/fundstellen.*` ordnet jedem Regelschlüssel die Nummer je TSO-Fassung zu (`fundstelle(fassung, schluessel)`, Zuordnung aus `docs/tso-2027-abgleich.md` (b2) und der Online-TSO 2026). Seit ADR-17 stehen die Texte im Feld `regeln.fundstellen` der Regeldatei; Kern, Druck, Oberfläche und HTML beziehen sie über `regelnDesTurniers`. Leerer Text heißt „Regel gibt es in dieser Fassung nicht“ (z. B. C 16.2.2 geschlagene Teilnehmende unter 2026: Spalte bleibt, ohne Fundstelle und ohne Pflicht). Neue Fassung: Fundstellen in der neuen Regeldatei eintragen (fehlender Schlüssel = Ladefehler).
- Wertungsgericht nach TSO (2026-12-19): Regeldateien führen je Turnierform die ohne Genehmigung zulässigen WR-Zahlen (`wertungsrichterZulaessig`) und ob D 8.1.8 eine Genehmigung erlaubt; der Ablauf sperrt den Start bis zur bestätigten Genehmigung. Seit 2026-12-29 kennt `WrZahl` auch „unzulässig“: weniger als vorgesehen ohne Genehmigungsmöglichkeit (D 8.1.1, 8.1.2) und eine ungerade Zahl bei gerade geregelten Formen (D 8.1.9) sperren ganz. Eine Genehmigung gilt nur für die Zahl, für die sie erteilt ist (`genehmigteZahl`). Gesperrt wird in Prüfung und Check-in, solange nichts gewertet ist (`wrZahlHindernis`, `wrZahlGeduldet`): Bis dahin lässt sich das Wertungsgericht noch ändern. Danach steht die Zahl als roter Hinweis da und ist kein offener Punkt am Turnierende, damit kein laufendes Turnier hängen bleibt. Beginnt die erste Runde trotzdem mit einer solchen Zahl (geändert nach dem Check-in), entsteht ein Vermerk „Wertungsgericht“. Hindernisse vor „Weiter“ tragen seit 2026-12-20 ihre Art (`Hindernis`/`Hindernisart` aus `weiterHindernis`: Wartet = Eingabe fehlt, Blockiert = Fehler/Regelverstoß) und einen Stand mit Zahlen; `weiterGesperrt` bleibt als Textschnittstelle. Am Turnierende ist die Art seit 2026-12-20 je Abschlusspunkt bestimmt (`Abschlusspunkt::fehler`): fehlende Unterlagen = Wartet, Fehler im Wertungsgericht/Eingabefehler/keine Endrunde = Blockiert. Unterschriften nach D 7.2 nur bei papierhafter Durchführung (`Turnierablauf::papierhaft`, Datei-Feld `papierhaft`, fehlt = nein); sonst digitale Signatur in der ESV, kein offener Punkt, keine Unterschriftslinien im Druck. Abschluss trotz offener Punkte nur mit Begründung (`schliesseTurnierTrotzdemAb`, Vermerk „Abschluss“); der frühere Haken (`bestaetigtePunkte`) wird nur noch gelesen/geschrieben und wirkt nicht mehr. Ersatz-WR nach Turnierbeginn als Entscheidung der Chairperson; ist keine benannt, mit Warnung und der Angabe, wer entschieden hat (`pruefeWertungsrichterErsatz`, seit 2026-12-29).

### 8.3 Persistenz, Autosave und Sicherungen [teilweise]

- **Ablage [gebaut 2026-12-26]** (`src/app/ordner.*`, ADR-35): je Veranstaltung ein Unterordner `<Ordner>/<name>/` mit `<name>.json`, `<name>.digi`, `<name>.digiprotokoll` und `<name>.sicherungen/`. Einzeln liegende Dateien früherer Fassungen ordnet die Auswahl beim Anzeigen ein (`ordner::raeumeEin`).
- **Dateisperre [gebaut 2026-12-30]** (`src/daten/dateisperre.*`): Solange eine Veranstaltung geöffnet ist, liegt `<name>.json.sperre` daneben (`QLockFile`). Ein zweites Programmfenster auf demselben Rechner öffnet sie nicht; die Sperre eines beendeten oder abgestürzten Programms gilt nicht mehr. Bei einem Eintrag eines anderen Rechners (Netzlaufwerk) fragt das Programm, weil es dort nicht nachsehen kann. Lässt sich die Datei nicht anlegen (schreibgeschützter Ordner), bleibt das Öffnen erlaubt. Vor jedem Speichern vergleicht das Hauptfenster Größe, Zeit und bei Abweichung den Inhalt mit dem zuletzt gelesenen oder geschriebenen Stand; einen fremden Stand überschreibt es erst nach Rückfrage und legt ihn vorher als Sicherung „vor Überschreiben“ ab.
- **Weitergeben [gebaut 2026-12-29]** (`ordner::exportiere`, `ordner::importiere`; Startseite „Exportieren …“, „Importieren …“): Der Export ist die unveränderte Veranstaltungsdatei an einem Ort außerhalb des Veranstaltungsordners. `.digi` (PINs), Protokoll und Sicherungen gehen nicht mit, ein Hintergrundbild der Urkunden mit eigenem Pfad auch nicht (Hinweis nach dem Export). Der Import behält die Kennung; liegt sie auf dem Rechner schon, entsteht nach Rückfrage eine zweite Veranstaltung „… (importiert)“ mit neuer Kennung, die vorhandene bleibt unverändert. Test: `tst_ordner::exportUndImport`, Selbsttest.
- **Umbenennen [gebaut 2026-12-31]** (`ordner::benenneUm`; Startseite „Umbenennen …“, F2): ändert nur das Feld `titel` der nicht geöffneten Datei. Kennung, unbekannte Felder sowie Datei- und Ordnername bleiben, weil Sicherungen, Digi-Zustand und gemerkte Pfade am Namen hängen. Nimmt die Dateisperre und lehnt ab, wenn die Datei anderswo offen ist. Das Häkchen „Testveranstaltung“ setzt oder entfernt `Test:` (`docs/testmodus.md`). Test: `tst_ordner::umbenennen`, `umbenennenLehntAb`, Selbsttest.
- `speichere` schreibt über eine temporäre Datei. Ein Absturz mitten im Speichern beschädigt die vorhandene Datei nicht.
- Das Hauptfenster speichert nach jeder Änderung automatisch, entprellt (`automatischSpeichern`). Speicherfehler erscheinen rot in der Statusleiste („Nicht gespeichert!").
- **Vorläufige Sperre eines Starters [gebaut 2026-12-29]** (`kern/paarsperre.*`, Bedienung `app/paarsperre.*`): `Starter::gesperrt` (additiv, ohne Grund). Seit 2026-12-30 ist „Vorläufig sperren …“ nur im Expertenmodus sichtbar (`app/expertenmodus.*`, `docs/expertenmodus.md`), „Sperre aufheben …“ und alle Anzeigen bleiben immer. Jede öffentliche Ausgabe (`planeHtmlExport`, `feedDokumente`, `planeTvExport`, `monitorfolge`, `oeffentlichesErgebnis`, `oeffentlicheVeranstaltung`, `baueVideoszene`, `videoAutomatik`) rechnet auf der `OeffentlicheFassung`, einer Kopie ohne die gesperrten Starter; ohne Sperre wird nicht kopiert. Eine neue öffentliche Ausgabe muss ebenso beginnen. Die Kopie verweist über `voll` auf das Original: Die Auswertungen des Kerns rechnen mit dem vollen Feld und lassen Gesperrte erst im Ergebnis weg, damit die Plätze der übrigen stimmen. Das Check-in-Terminal kennt Gesperrte nicht. Interne Seiten, Tablets, Digis und Druck zeigen alles. `gleicheSperrenAb` nimmt Gesperrte aus nicht begonnenen Runden (`Rundenausfall::sperre`) und bringt sie nach der Rücknahme zurück; im Netz ruft es der Rechner auf, der das Turnier bearbeitet, vor dem Beginn der Runde. Test: `tst_paarsperre`.
- **Sicherungskopien [gebaut 2026-12-19]** (`src/daten/sicherung.*`, ADR-12): vollständige Kopien der Veranstaltungsdatei in `<name>.sicherungen/` neben der Datei, Dateiname `<JJJJMMTT-HHmmss-zzz>_<anlass>.json`. Schreiben über `QSaveFile`, danach Prüflesen (Bytes gleich und als Veranstaltung einlesbar).
  - Auslöser: zeitgesteuert (Vorgabe 10 min, nur wenn seit der letzten Sicherung geändert) und ereignisgesteuert: Auslosung, vollständig erfasster Wertungsrichterzettel (`Runde::erfassteZettel`; bis 1 s später und für alle Zettel dieser Zeit gemeinsam, damit viele Digis zugleich absenden können), Rundenende (`Runde::beendet`), Turnierabschluss (`Ablaufzustand::Abgeschlossen`), vor Wechsel der Regelwerksfassung (Stand der Datei), vor Wiederherstellen, vor dem Herausnehmen eines Starters mit Runden (`VorHerausnehmen`); `Sicherungsdienst::ereignis(VorImport)` für Importe in die geöffnete Veranstaltung.
  - Die Ereignisse erkennt der `Sicherungsdienst` aus dem Vergleich von Merkmalen vorher/nachher (`sicherungsmerkmale`, `erkenneAnlaesse`); das Hauptfenster ruft nur `aenderung()` in `bearbeitet()` und `neuerStand()` in `setzeVeranstaltung()`.
  - Aufräumen: alle der letzten Stunde, danach je Stunde, älter als 24 h je Tag die neueste, höchstens so viele wie die Obergrenze (Vorgabe 200). Rundenenden bleiben zwei Tage lang alle, danach je Stunde das letzte (seit 2026-12-31), ohne Obergrenze. Turnierende und die Stände vor Wiederherstellen, Fassungswechsel, Ersetzen der Runden, Herausnehmen und Überschreiben bleiben immer. Die neueste Sicherung fällt nie. Sicherungen stehen seit 2026-12-31 ohne Einrückung in der Datei, das spart den größten Teil des Platzes. Gelöscht werden nur Dateien im Namensschema.
  - Zweites Ziel (z. B. USB-Stick) wahlweise; fehlt der Ordner, wird er nicht angelegt, sondern als Fehler gemeldet.
  - Wiederherstellen (`Datei → Sicherungen …`): Rückfrage mit Unterschieden (Turniere, Runden, Zettel, Abschlüsse, Fassung), vorher Sicherung des aktuellen Stands; die Liste steht sofort da, geprüft wird eine Sicherung beim Auswählen und noch einmal vor dem Wiederherstellen; beschädigte werden markiert und nicht wiederhergestellt. Statuszeile: Zeit der letzten Sicherung, rot bei Fehlschlag.
  - Einstellungen programmweit (`QSettings`, Gruppe `sicherung`). Tests: `tst_sicherung`, Selbsttest `sicherungTest`.
- **Digi-Zustand dauerhaft [gebaut 2026-12-19]** (`src/server/digiablage.cpp`, ADR-15): `<name>.digi` neben der Veranstaltungsdatei mit PINs, PIN-Freigaben, Digis samt Name, Bindung und Zuordnung, Einmal-Tokens, Sitzungen, Freigaben (ID + Fingerabdruck), Entwürfen (Revision, Gerät) und abgesendeten Bögen (Zeit, Gerät). Schreiben über `QSaveFile`, entprellt höchstens 250 ms nach einer Änderung, Absenden/Freigabe/Sperre/Entsperren/neue PINs sofort, Ausstehendes beim Beenden und Veranstaltungswechsel. Neustart/Öffnen lädt den Zustand (gleiche Freigabe-IDs, Geräte arbeiten ohne neue Anmeldung weiter), fehlende abgesendete Bögen werden ins Modell nachgeholt (`meldeAbgesendeteNach`). „Speichern unter“ nimmt Zustand und Protokoll mit. Unlesbare `.digi` → `*.defekt-<zeit>`. Ohne Veranstaltungsdatei nur im Speicher. Das Hauptfenster ruft nur `setzeAblage(m_pfad)` in `setzeVeranstaltung()` und nach erfolgreichem Speichern. Tests: `tst_digiablage`, Selbsttest `digiAblageTest`.
- **Protokoll der digitalen Wertung [gebaut 2026-12-19]** (`src/server/digiprotokoll.*`): `<name>.digiprotokoll`, nur anhängend, eine JSON-Zeile je Ereignis mit laufender Nummer, Zeit und SHA-256 der Vorzeile; Anker (letzte Nr./Hash) in `.digi`. Details und Ereignisliste in `docs/digitale-wertung.md`.
- **Seit 2027-01-01**: Veranstaltungsdatei, Sicherungen und Digi-Dateien sind außerhalb von Windows nur für das eigene Konto lesbar; unter 500 MB freiem Platz wird gewarnt. Solange Digi-Geräte oder Arbeitsplätze verbunden sind, hält `Wachbedarf` den Rechner wach (der Bildschirm darf ausgehen).
- **Seit 2027-01-02** (Prüfrunde 4): Auch Export, umbenannte Dateien und abgelegte Prüflisteneinträge sind nur für das eigene Konto lesbar (Mac, Linux; unter Windows gelten die Rechte des Ordners, ungeprüft). Sicherungen mit einer Zeit in der Zukunft stehen hinter allen anderen; `letzteLesbareSicherung` nimmt sie nur, wenn es keine andere gibt.
- **Wachhalten**: `Wachzaehler` fasst alle Anforderungen zu einem Zustand zusammen. Check-in-Terminals zählen bis 60 Sekunden nach dem letzten Kontakt.
- **Digi-Protokoll nachtragen**: Fehlende Zeilen (volle Platte) trägt das Programm vor jedem Speichern des Digi-Zustands nach; die Warnung verschwindet dann.
- **Korrektur einer Abgabe**: Das Öffnen zur Korrektur erhöht die `revision` des Bogens, der Auftrag nennt `bogen.korrektur`. Eine Abgabe mit kleinerer Revision lehnt der Server mit 409 `abgesendet` ab.

### 8.4 Druckpipeline [gebaut]

- Zwei Stufen: (1) `Dokument` als reine Daten aus Veranstaltung + Druckauftrag, (2) `drucke` auf `QPagedPaintDevice` (Drucker, Vorschau, PDF).
- Dieselbe Prüfung (`Dokument::fehler`) steuert die Verfügbarkeit im Druckdialog.
- A4 hoch/quer, Kopf/Fuß auf jeder Seite, wiederholter Tabellenkopf. Seitenzählung über das ganze Dokument.
- Immer über Vorschau. Der Katalog steht in `listenkatalog()` (`src/druck/listen.cpp`).
- **Urkunden und Startnummern nach Layout [gebaut 2026-12-20]:** `urkunden()`/`startnummern()` nehmen das im Auftrag genannte oder in der Veranstaltung gewählte Layout (`layout` leer = Wahl der Veranstaltung, `kFesteAusgabe` = ohne). Ohne Layout bleibt der bisherige Erzeuger (feste Ausgabe) unverändert. `layoutSeite` setzt je Objekt ein `FreiesFeld` (erweitert um Schrift, kursiv, Farbe, Strichstärke, Strecke, Bilddaten; `FreieSeite::bildDaten`, `Dokument::seiteBreiteMm/-HoeheMm` für eigene Blattgrößen). Platzhalter in einem Durchgang (`ersetzePlatzhalter`: eingesetzte Werte werden nicht erneut ersetzt, unbekannte bleiben stehen, `{{`/`}}` = Klammer). Hintergrund „nicht mitdrucken“ fehlt im Dokument ganz (auch Vorschau und Testdruck), er erscheint nur im Designer. Startnummern-Layout halbes A4 (A5 quer) mit „A5“: zwei je A4-Blatt hoch mit Schnittkante wie bisher. Urkunden „zwei je Paar“ (`Urkundenauftrag::jePaar`, Nutzerentscheidung): dasselbe Blatt zweimal mit beiden Namen, `{name}` = Paar; Einzelstarter und Teams eines. `standardUrkundenLayout`/`standardStartnummernLayout` bilden die feste Ausgabe exakt ab (`tst_layout::standardlayoutGleichFesterAusgabe`, alle Felder je Seite verglichen) und sind der Ausgangspunkt „Neu“ im Designer. Eigene Blattgröße am Drucker: `QPrinter::setPageLayout` mit Rand 0 scheitert am nativen macOS-Drucker; für solche Dokumente setzen `drucke` und `Vorschau` Vollseite und Größe/Lage/Ränder einzeln (Hoch/Quer in der Vorschau gesperrt).
- **Startnummern-Vorlagen [gebaut 2026-12-25]:** fünf feste Vorlagen neben Designer und formatfüllender Ausgabe (`kern/layout.h`: `kNummerStandard`, `kNummerWdsf`, `kNummerWdsfKinder`; Maße in `druck/urkunden.cpp::nummernvorlage`). Standard ist die Vorgabe, wenn die Veranstaltung nichts gewählt hat: Maße der WDSF-Karte „large“, vierstellige Nummern werden in der Breite gestaucht, Kopf- und Fußzeile möglich. `FreiesFeld::ziffern` (`Ziffernmass`) setzt jede Ziffer als Umriss auf Millimeter, unabhängig von der installierten Schrift. `startnummernLayout` nimmt die Vorlagenkennung oder `-` (formatfüllend) auf; ältere Programmfassungen kennen sie nicht und drucken formatfüllend. Karten mit Werbefläche (`kNummerWdsfWerbung`, `kNummerWdsfKinderWerbung`) liegen einzeln auf A4; das Bild steht als Kennung in `startnummernWerbebild` (Datei: `layoutWahl.werbebild`), ohne Bild die Kopfzeile als Text.
- **Sprache der Ausdrucke [gebaut 2026-12-20]:** `DruckSprache { Deutsch, Englisch }` als Feld an `Druckauftrag`, `Urkundenauftrag`, `Startnummernauftrag` und `Dokument`, Vorgabeparameter an den übrigen Einstiegen (`turnierbericht`, `unterlagenpaket`, `checkinListeMitCodes`, `digilisten.h`). Die Erzeuger schreiben weiter deutsch und schicken jeden festen Text durch `druckintern::tx` (`intern.h`); die Sprache setzt ein `Sprachrahmen` (je Thread) für die Dauer von `erzeuge` bzw. des Einstiegs, das Zeichnen nimmt `Dokument::sprache` (Kopf, Fuß, Zettel, Druckzeit). Bei Deutsch gibt `tx` den Text unverändert zurück, die deutsche Ausgabe ist byte-gleich (Textabzug `tst_druck::textabzug` vor/nach verglichen).
  - Eine Begriffstabelle für den ganzen Druck: `src/druck/uebersetzung.cpp` (Schlüssel = deutscher Text vor `.arg()`, Kontextschlüssel `txk` für Doppeldeutiges). Fehlt ein Eintrag, bleibt der Text deutsch und landet in `fehlendeDruckuebersetzungen()`; `tst_druck::englischeAusdrucke` verlangt die Liste leer.
  - Fachbegriffe aus den Daten (Tänze mit WDSF-Kürzeln, Startgruppen, Turnierarten, Rundennamen inkl. „Semi-final“, Rollen) in `src/kern/begriffe.*` (ohne Qt), damit HTML-Export und Druck dieselben Wörter nutzen können; der HTML-Export nutzt sie noch nicht.
  - Deutsch bleiben: `Dokument::fehler` und `listenName` (erscheinen in der Oberfläche, dort mit `kernText` übersetzt; Fehler deshalb mit `QSATZ`), `Dokument::kennung` (Dateiname), erfasste Daten.
  - Designer-Layouts: feste Texte des Standardlayouts tragen `uebersetzbar` und laufen durch `tx`; Nutzertext bleibt, wie geschrieben; Platzhalter wie `{klasse}`, `{datum}`, `{platzzeile}`, `{turnierleiterzeile}` werden im Sprachrahmen erzeugt.
  - Oberfläche: Auswahl in „Listen drucken“ und in den Startnummern-/Urkunden-Dialogen (`druckSpracheAuswahl`, `src/app/druckoptionen.*`), gespeichert in den Rechnereinstellungen (`druck/sprache`); Menü- und Ablauf-Druckwege übernehmen sie über `druckauftrag(...)`.
- Grafik im Dokument (2026-12-21): `Abschnitt::ablaufplan` setzt den Ablaufplan als Zeichnung (`zeichneAblaufplan`, Geometrie aus dem Kern in mm, auf Breite und Restseite eingepasst, höchstens 1,4-fach; zu klein → neue Seite). Englische Vorlagen der Kerntexte unter dem Schlüssel „Ablaufplan|<deutsche Vorlage>“; Sperrgründe der Regelprüfung bleiben deutsch.

### 8.5 Teststrategie [gebaut]

- **Unit-Tests (QtTest, CTest)**: `tests/tst_*.cpp` (Skating, Vorrunde, Auswertung, Sonderfälle, Rundenablauf, Gesamtergebnis, Stammdaten, Check-in, Aufstieg, Speicher, ESV gegen JSON-Schema-Beispiele, HTML, Nachrechnen) sowie `tst_druck`, `tst_server`, `tst_qrcode`, `tst_digi` neben ihren Bibliotheken. Letzter dokumentierter Stand: 18/18 CTest-Programme grün auf macOS.
- **Fachliche Quellen**: Testfälle aus TSO Anhang 2 und öffentlichen Skating-Beispielen, nicht aus fremdem Code.
- **Oberflächen-Selbsttest**: `tanzturnier --selbsttest [--bildschirmfoto PFAD]`. Spielt geführte Turniere, Check-in, Digis (fünf simulierte WR) und Exporte über Dialogersatz durch. Läuft offscreen.
- **Browser-Test**: `tests/digi-live.mjs` (Node, nicht in CTest) simuliert schnelle Eingaben und Netzverlust.
- Grenzen: Ein Selbsttest mit Dialogersatz ist keine manuelle Bedienprüfung. Linux nur im Container, Windows gar nicht geprüft.

### 8.6 Fehlerbehandlung

- Kernfunktionen liefern `bool` + `std::string *fehler` bzw. Sperrgründe als Text (`weiterGesperrt`). Keine Ausnahmen als Steuerfluss sichtbar in den Headern.
- Qt-Schichten liefern `QString *fehler` oder Ergebnisstrukturen mit `fehler`/`hinweise` (z. B. `HtmlExportErgebnis`, ESV-Befunde mit Schwere).
- Regelwidrige Eingaben: Warnung statt Blockade, wo die Nutzerentscheidung das verlangt (F11 falsche Kreuzzahl). Blockade, wo das Ergebnis sonst falsch wäre (Endrundenplätze doppelt).
- Digi-API: Fehler als `{"fehler": code, "text": …}` mit passendem HTTP-Status. Nach Netzfehlern wiederholt das Gerät, nach Ablehnungen nicht.
- Jede Meldung, jeder Speicherfehler und jeder Verbindungsabbruch steht zusätzlich im Flugschreiber; Abstürze und Hänger meldet der Wächter (ADR-36, `docs/diagnose.md`).

### 8.7 Sicherheit der digitalen Wertung [teilweise]

- Anmeldung: 6-stellige PIN je Wertungsrichter (zufällig je Veranstaltung) oder Einmal-Token im QR-Code (hinter `#`, wird nicht an den Server gesendet).
- 5 Fehlversuche je Adresse in 60 s → 30 s Sperre. Eine gültige PIN löscht sie nicht; je Wertungsrichter, der sich in den letzten 10 Minuten von derselben Adresse angemeldet hat, ist einer mehr frei.
- Sitzung per `Authorization: Bearer`. Die Spalte (WR) ergibt sich nur aus der Sitzung.
- Neues Gerät verdrängt altes erst nach ausdrücklicher Bestätigung.
- Verwaltung, PIN-Liste und QR-Erzeugung nur über Loopback (`istLokaleAdresse`). Schreibende Verwaltungsaufrufe brauchen den Kopf `X-Tz-Verwaltung: 1` (erzwingt CORS-Vorabprüfung).
- **App [gebaut 2026-12-25]**: alles über TLS mit selbst signiertem Zertifikat je Rechner; die App vergleicht den Fingerabdruck aus der Suche, bei fester Bindung den gemerkten. PINs gehen nie an die Geräte. Eigene Bremse für PIN-Fragen: 10 Fehler je Adresse in 60 s, dann 30 s Pause, sonst wie bei der Anmeldung.
- **Grenze App**: Die Antwort auf die Suche ist nicht unterschrieben. Ein falscher Turnierrechner im selben Netz könnte eingegebene PINs abgreifen (R5).
- **Fehlt im Browser**: TLS. Dort sind PINs, Sitzungen und Wertungen mitlesbar, und es gibt weder Wake Lock noch Akkustand. Der Browserweg lässt sich in „Digis einrichten …“ ausschalten [gebaut 2026-12-25].
- Protokoll aller Anmeldungen (auch Fehlversuche und Sperren, ohne eingegebene PINs), Geräteersatz, Freigaben/Sperren, Entwürfe (Änderung je Zelle), Absendungen (Bogen + `sha256`-Prüfsumme), Entsperren (Name, Pflichtbegründung), Korrekturen und Übernahmen ins Modell, als Hash-Kette mit Prüffunktion (`pruefeDigiProtokoll`); Anzeige mit Filter und Druck je Runde im Reiter Digis [gebaut 2026-12-19].
- PINs und Tokens liegen im Klartext in `<name>.digi` (WR-PIN-Liste muss neu druckbar sein); Dateirechte nur Besitzer, unter Windows wirkungslos (R22).
- **Fehlt**: WDSF-Prüfsumme je WR/Runde, Signatur (auch des Protokolls), Chairperson-Rechte.
- Die Desktop-Anwendung selbst kennt keine Benutzer, Rollen oder Rechte.

### 8.8 Datenschutz [teilweise]

- Keine echten Personendaten im Repository oder in Tests.
- HTML-Export zeigt Ausfälle neutral (nicht angetreten, Aufgabe, disqualifiziert). Begründungen und „Verletzung" nie. Das Logo wird kopiert, der Quellpfad erscheint nirgends.
- Fehlerberichte verlassen den Rechner nur verschlossen, die Veranstaltungsdatei nur mit ausdrücklichem Haken, `.digi` nie (`docs/diagnose.md` „Datenschutz“).
- Der KI-Assistent bekommt keine Personendaten: In Vorlagen der Veranstaltung ist jeder nicht mitgelieferte Text eine Marke, Vorschauen zeigen Beispieldaten; Meldungen gehen nur als Vorlage mit einzeln freigegebenen Werten hinaus (ADR-37).
- Offen: ob Ausfälle überhaupt öffentlich erscheinen sollen. Ob eine Einwilligung zur Veröffentlichung von Namen/Vereinen nötig ist. Gesamtes Datenschutzkonzept.
- Geplant: Zugangsdaten für Upload nur im Schlüsselbund des Systems.

### 8.9 Internationalisierung [teilweise]

- Überblick und Vorgehen: `docs/mehrsprachigkeit.md`.
- Oberfläche: Texte über Qt `tr()`, Übersetzungen in `src/app/uebersetzungen/*.ts`, Sprachwahl und Formate in `src/app/sprache.*` (ohne Widgets), das Sprachmenü in `sprachmenue.*` [2026-12-24]. Namen aus dem Kern übersetzt `src/app/anzeigenamen.*` nur für die Anzeige; gespeichert wird deutsch. Der Kern bildet Meldungen mit `satz()` (`kern/satz.h`) weiter deutsch; `src/texte/kernsaetze` erkennt bei der Anzeige und beim Druck die Vorlage (`kernvorlagen.inc`) und setzt den Satz englisch neu zusammen.
- HTML-Export: feste Texte Deutsch oder Englisch wählbar.
- Digi-Web-App: deutsch und englisch, Sprache je Wertungsrichter (`Wertungsrichter::sprache`, sonst nach der Nation), am Gerät umschaltbar (`TEXTE` in `digi.js`) [2026-12-24].
- Übersicht, Monitor, Tablet und Digi-Verwaltung: Texte in `EN` (`app.js`, `verwaltung.js`), Daten über `?sprache=en` und `server/antwortsprache.*` [2026-12-24].
- Vermerke und Digi-Protokoll: deutsch gespeichert, in Oberfläche und Druck übersetzt [2026-12-24].
- Quelltext: UTF-8 (MSVC `/utf-8`).

### 8.10 Nebenläufigkeit und Synchronisation

- Ein Qt-Ereignis-Thread. Der Webserver bekommt eine Kopie der Veranstaltung (entprellt, 300 ms). Digi-Abgaben kommen als Signal zurück ins Hauptfenster, das sie am aktuellen Modell prüft.
- Der Digi-Dienst hält seinen Zustand selbst und schreibt nur, solange der Fingerabdruck der Runde passt.
- Export und Hochladen: Inhalte im Oberflächen-Thread erzeugen, Schreiben und Übertragen im Arbeits-Thread (`LiveExport`, Exportdialog); das Ziel bekommt nur Kopien, Abbruch über ein atomares Kennzeichen (`ExportZiel::abbrechen`), Rückmeldung per Queued-Aufruf. Kein Warten blockiert die Oberfläche (Fortschrittsfenster mit Abbrechen).

### 8.11 Startgeld [gebaut 2026-12-20, mit Ausdrucken]

- **Modell** (`kern/modell.h`): `Cent` = `std::int64_t` (wie `qint64`), nie Gleitkomma. Gebühr und Nachmeldezuschlag je `Turnier`; Abweichung je `Meldung` (`Meldungsgebuehr`: Vorgabe/befreit/abweichend). Buchungen `Veranstaltung::zahlungen` je **Starter** (Kennung UUID, Betrag, Zahlart bar/Überweisung/sonstige, Zeitpunkt, Rechner, Benutzer).
- **Warum je Starter, nicht je Meldung**: Ein Paar zahlt am Check-in einmal für alle Meldungen, Teilzahlungen gelten dem Paar. Vor allem hängen Buchungen so nicht an der Turniersperre: Die Meldungen stehen im Turnier-Teil, den der Sperrinhaber vollständig überschreibt. Eine Buchung dort ginge verloren oder würde als „gesperrt“ abgelehnt.
- **Nur anhängen**: Buchungen werden nie geändert oder gelöscht. Eine Rücknahme ist eine Gegenbuchung (negativer Betrag, `ruecknahmeVon`). `bucheZahlung` ist bei gleicher Kennung idempotent und prüft die Regeln. So lassen sich gleichzeitige Buchungen mehrerer Check-in-Rechner ohne Konflikt zusammenführen, und alles bleibt nachvollziehbar.
- **Rechenregeln** (`kern/startgeld.h`, Kopf der Datei): Abgemeldet und befreit kosten 0. Abweichend ersetzt Gebühr und Zuschlag. Nachgemeldet zahlt Gebühr plus Zuschlag. Die Anwesenheit ändert das Soll nicht. „Bezahlt je Turnier“ verteilt das Bezahlte eines Starters in der Reihenfolge der Turnierliste; der Rest ist Überzahlung. `berechneStartgeld(const Veranstaltung&) → Startgeldabrechnung` ist die einzige Rechnung für Anzeige und den späteren Druck.
- **Bedienung**: Reiter „Startgeld“ in den Turnierdaten. Im Paar-Dialog des Check-ins Bereich „Startgeld“ mit Soll/bezahlt/offen, „Bezahlt buchen“ (Betrag vorbelegt mit dem offenen) und „Buchung zurücknehmen“; gebucht wird sofort, nicht erst mit „Speichern“. Seit 2026-12-31: Nach einer Buchung bleibt das Feld leer, ein zweites Enter bucht nicht den Rest. Ändert sich der offene Betrag von außen, steht es in der Meldung; ein unberührtes Feld folgt ihm, ein eingetragener Betrag bleibt stehen. Mehr als offen geht nur nach einer Rückfrage (Vorgabe „Nein“), Überzahlen bleibt also möglich. Übersicht `StartgeldFenster` (Check-in → „Startgeld …“, Menü „Turnier → Startgeld …“) mit Filter „nur offene“ und Kassensumme je Zahlart; Doppelklick öffnet Gebühren je Meldung und Kasse. Keine Unterschriftsfelder.
- **Für mehrere Turniere festlegen [gebaut 2026-12-29]** (`StartgeldzuweisungDialog`): Knopf „Startgelder festlegen …“ auf der Seite „Turniere“, „Für mehrere Turniere festlegen …“ im Reiter „Startgeld“, Menü „Turnier → Startgelder festlegen …“. Turniere filtern (Verband, Wettbewerbsart, Altersgruppe, Klasse, Turnierart, Suche) und ankreuzen, Gebühr und Zuschlag eintragen, zuweisen. Das merkt nur vor, die Tabelle zeigt „vorher → nachher“. Erst „Übernehmen“ schreibt.
  - Ein leeres Betragsfeld lässt den Wert unverändert, 0 löscht ihn. Ein Turnier, das der Filter ausblendet, verliert sein Kreuz, damit keine unsichtbare Zeile einen Betrag bekommt; eine Meldung sagt das. „Nur ohne Startgeld“ lässt auch Vorgemerktes weg, so bekommt „der Rest“ keinen Sonderfall mit. Suchwörter mit ein oder zwei Zeichen gelten nur als ganzes Wort (Klasse „D“, nicht das d in „Standard“).
  - Ein getippter, noch nicht zugewiesener Betrag sperrt „Übernehmen“, beim Schließen fragt der Dialog nach.
  - Rückfrage vor dem Schreiben, wenn gesetzte Beträge ersetzt werden oder sich das Soll von Paaren ändert, für die schon gezahlt ist. Die Zeile unter der Tabelle nennt schon beim Vormerken, wie viele Paare das betrifft und wie viel danach offen oder überzahlt ist (`startgeldfolgen`).
  - Abweichungen je Meldung und Buchungen bleiben unberührt. `setzeStartgelder` schreibt nur die beiden Beträge des Turniers.
  - Jede Änderung trägt den alten Betrag mit. Steht im Turnier inzwischen ein anderer, bleibt es unverändert und wird gemeldet. Das gilt auch für „Letzte Übernahme zurücknehmen“; das geht, bis eine andere Veranstaltung geöffnet wird, und ruht, solange Vormerkungen offen sind. Der Verlauf steht nicht in der Datei.
  - Im Netz nur am Hauptrechner. Turniere, die ein Arbeitsplatz bearbeitet, sind grau und werden beim Schreiben noch einmal geprüft. Danach wird sofort verteilt, damit der nächste Sperrinhaber den neuen Stand hat.
  - Kein neues Dateifeld.
- **Buchungsweg** `Hauptfenster::bucheStartgeld`: Einzelplatz/Hauptrechner bucht ins Modell, speichert **sofort** (`speichereJetzt`) und verteilt. Arbeitsplatz stellt den Auftrag (`Netzbetrieb::zahlungStellen`), die Buchung erscheint mit dem nächsten Kopf des Hauptrechners (der Kopf-Wächter bleibt unberührt).
- **Netz und Protokoll**: Bereich `startgeld:<StarterId>`, Nutzlast = eine Buchung als JSON (gepackt). Der Hauptrechner meldet `zahlungEmpfangen`, `NetzAnbindung` bucht über `Hauptfenster::bucheStartgeld`. Protokollzeilen: „Zahlung gestellt“, „Zahlung bestätigt“, „Zahlung abgelehnt“, „Zahlung von … empfangen“, „Zahlung am Hauptrechner gebucht“, beim Verbindungsende unbestätigte als HINWEIS. Erneutes Senden aus dem Ausgang nach Abbruch bucht nicht doppelt (Doppelterkennung im Protokoll und Kennung).
- Arbeitsplatz-Kasse: Nach „Bezahlt buchen“ ist der Bereich gesperrt (Feld leer, Hinweis „wartet auf Bestätigung“), bis die Buchung im Stand des Hauptrechners steht oder abgelehnt wird. Nach einer Ablehnung steht der eingegebene Betrag wieder im Feld. Endet die Verbindung vorher, erscheint ein Hinweis „am Hauptrechner prüfen“, und das Feld bleibt leer. „Bestätigt“ im Protokoll heißt: vom Hauptrechner angenommen; gebucht ist erst, was im verteilten Stand steht. Ein Hauptrechnerwechsel zwischen Annahme und Verteilung kann eine Buchung verlieren (Stufe 2b). Kassieren zwei Rechner im selben Augenblick, bucht der Hauptrechner beides, denn er kennt die Absicht nicht; der Arbeitsplatz meldet die unerwartete Überzahlung mit der Bestätigung (seit 2026-12-31).
- Ein Starter mit Buchungen lässt sich nicht löschen (abmelden statt löschen), damit Buchungen nie auf ein neues Paar mit derselben ID übergehen. Buchungen zu einer fehlenden StarterId (Datei von Hand bearbeitet) erscheinen als eigene Zeile, die Summen gehen auf.
- Jede Buchung verteilt den ganzen Kopf an alle Arbeitsplätze (wie jede Stammdatenänderung). Bei 30 Rechnern und starkem Andrang am Check-in ist das die Last, die zuerst steigt; gemessen ist sie nicht.
- Grenzen: Gebühren und Befreiung werden nur am Hauptrechner gesetzt. Lehnt der Hauptrechner eine schon angenommene Buchung fachlich ab (z. B. Starter inzwischen gelöscht), erscheint dort eine Meldung; der Arbeitsplatz sieht die Buchung dann nicht. Weitere Gebührenregeln wie Ermäßigung ab der zweiten Meldung, Tageshöchstsätze und Preissprung ab Stichtag sind nicht gebaut.
- **Ausdrucke** (`src/druck/startgeldlisten.cpp`, 2026-12-20): `startgeldquittung(v, starterId, sprache)` je Starter (Meldungen mit Soll, alle Buchungen mit Datum, Zahlart, Betrag, Rechner/Benutzer, Rücknahmen sichtbar, volle Kennungen, Stand) und `startgeldabrechnung(v, mitJournal, sprache)` = `Liste::StartgeldAbrechnung` (je Turnier, Gesamt mit Kasse = zugeordnet + Überzahlungen, Kasse je Zahlart, offene Starter, Überzahlungen, Journal chronologisch; A4 quer). Keine eigene Rechnung, nur `berechneStartgeld`/`startgeldDesStarters`. Keine Unterschriftslinie. Die Quittung steht nicht im Listenkatalog, weil `Druckauftrag` keinen Starter trägt; die Abrechnung ist immer druckbar (ohne Startgeld Nullsummen mit Hinweis), damit der Menüpunkt nie ins Leere führt. Beträge in der Drucksprache (Englisch „€1,234.50“). Aufrufe nur über die Vorschau: Knopf „Quittung …“ im `StartgeldBereich` (Paar-Dialog, Starter-Dialog; erst mit Buchung, am Arbeitsplatz erst nach Bestätigung), in `StartgeldFenster` „Quittung …“ und „Abrechnung …“ (Häkchen „mit Buchungsjournal“), Menü „Drucken → Veranstaltung → Startgeld-Abrechnung“.
- **Rücknahme (seit 2027-01-02)**: Sie trägt die Zahlart der Auszahlung, vorbelegt mit der ursprünglichen; eine Überweisung lässt sich also bar auszahlen. Summen je Zahlart, Tag und Kasse folgen ihr. Zahlung und volle Rücknahme heben sich beim Nachtragen nur bei gleicher Zahlart auf; gleiche Kennung mit anderer Zahlart wird abgelehnt.
- **Partnerturnier gelöscht**: Die bisherige Gebühr seiner Meldungen bleibt als abweichender Betrag stehen, wenn sie von der des führenden Turniers abweicht.
- **Nachmeldung zurücknehmen**: gesperrt erst, wenn das Bezahlte das Soll der übrigen Meldungen übersteigt.

### 8.12 Oberfläche: systemnahes Aussehen, Hell und Dunkel [gebaut 2026-12-21, Windows ungetestet]

Gebaut:

- **Native Qt-Stile.** Kein `setStyle`, kein eigener Stil: Qt wählt „macos“ bzw. „windows11“. Die Anwendung soll aussehen wie andere Programme des Systems (ADR-23).
- **Zentrale Farbtabelle** `src/app/systemfarben.*` (eigene kleine Bibliothek, auch für die Dialogtests). Rollen `Fehler`, `Erfolg`, `Wartet`, `Hinweis`, `Aktiv`, `Gedaempft` mit je einem Hell- und einem Dunkelwert. Neutrale Flächen und Ränder werden aus `QPalette::Base`/`Text` gemischt, Kastenhintergründe aus Base und Rollenfarbe. Streifen und Auswahlmarken nehmen die Akzentfarbe des Systems (`QPalette::Accent`), Text nie. Hell/Dunkel über `QStyleHints::colorScheme()`, sonst über die Helligkeit der Palette.
- **Wechsel des Farbschemas zur Laufzeit.** `Farbschema` beobachtet `colorSchemeChanged` und `ApplicationPaletteChange`. Es setzt die Rollen aller Beschriftungen neu, die über `setzeTextrolle`/`setzeBandrolle` gefärbt sind, und meldet `geaendert()`. Das Hauptfenster erzeugt daraufhin das Stylesheet neu (`hauptStil()`) und färbt die Turnierliste neu. Das Stylesheet wird programmweit gesetzt (`qApp->setStyleSheet`), nicht nur am Hauptfenster. So gelten Objektnamen wie `#warnung` und `#ablaufstatus` auch in Fenstern ohne Elternfenster, z. B. Check-in und Turnierfenster (seit 2026-12-22). Tabellenzellen und HTML-Beschriftungen werden beim nächsten Füllen der Seite angepasst.
- **Keine Stylesheets auf Knöpfen.** Ein Stylesheet auf `QPushButton`/`QToolButton` schaltet das native Zeichnen ab. „Trotzdem abschließen …“ ist ein normaler Standardknopf links neben der Hauptaktion. Die Netzwerkampel zeigt einen farbigen Punkt als Symbol neben normalem Text; Fettdruck kommt über die Schrift.
- **Inhalt bleibt Inhalt.** Druck, PDF, HTML-Export, Web-Seiten (`src/server`, `src/html`), Videoeinblendungen und das Blatt im Designer behalten ihre festen Farben, weil Papier weiß ist.
- **Mac-Muster** (nur macOS, unter `Q_OS_MACOS`):
  - vereinheitlichte Titel- und Werkzeugleiste im Hauptfenster;
  - die Werkzeugleiste zeigt nur, was gerade geht: ohne geöffnete Veranstaltung ist sie leer (`NativRahmen::zeigeAktionen`). „Neues Turnier“ steht nicht in der Leiste, sondern im Menü „Turnier“ und auf der Seite „Turniere“. „Digis“ öffnet die Übersicht der Wertungsgeräte;
  - „Über“ und „Beenden“ im Programmmenü (`AboutRole`, `QuitRole`);
  - Tastenkürzel über `QKeySequence::StandardKey` bzw. `Qt::CTRL`, das auf dem Mac ⌘ ergibt;
  - kleine Rückfragen, die zu genau einem Fenster gehören, als Sheet über `alsSheet()`, also fenstermodal. Unter Windows/Linux bleiben sie anwendungsmodal.
- Testschalter `TANZTURNIER_FARBSCHEMA=hell|dunkel` erzwingt das Schema nur für die App, für Bildschirmfotos und Prüfung (README).

Geplant / offen:

- Prüfung unter Windows 11 (Stil „windows11“, Dunkelmodus) steht aus.
- Weitere Dialoge als Sheet, sobald geklärt ist, dass Hauptfenster und Turnierfenster während der Rückfrage nichts ändern dürfen. Heute sind Dialoge im Turnierfenster bewusst anwendungsmodal.
- Seitenleiste mit Mac-Transparenz bzw. Windows-Mica ist nicht vorgesehen.

---

## 9 Architekturentscheidungen

Alle ADRs mit Datum 2026-12-19 (Datum der Dokumentation; die Entscheidungen selbst können älter sein). Status „angenommen", sofern nicht anders genannt.

### ADR-01: Native Qt/C++-Anwendung statt Web-Stack

- Kontext: offline in der Halle, Druck/PDF, LAN-Server für Tablets, drei Betriebssysteme.
- Entscheidung: Qt 6 / C++20 als Desktop-Anwendung mit eingebettetem HTTP-/WebSocket-Server.
- Begründung: Druck, PDF, HTTP, WebSocket, UDP/TCP und Paketierung aus einer Bibliothek (`README.md`).
- Folgen: Kein Cloud-Betrieb. Weicht vom Ansatz des Verbands ab (Web-Anwendung mit zentralem Backend). Das ist bewusst so (Richtungsentscheidung 2026-12-19, 1.1).

### ADR-02: Eine Datei je Veranstaltung

- Entscheidung: eigenes JSON-Format, eine Datei je Veranstaltung, keine Datenbank. (Ergänzt durch ADR-35: Datei und Begleitdateien liegen in einem Unterordner je Veranstaltung.)
- Begründung: einfach zu sichern, zu kopieren und zu archivieren. Kein Server nötig.
- Folgen: Mehrplatzbetrieb braucht einen Datenhalter (Hauptrechner, ADR-10). Änderungsprotokoll und Sicherungskopien müssen eigens gebaut werden.

### ADR-03: Reiner C++-Fachkern ohne Qt

- Entscheidung: `src/kern` ohne Qt und ohne Widgets, ohne Datei-Ein-/Ausgabe.
- Begründung: Fachlogik einzeln testbar und austauschbar. Der geführte Ablauf ist ohne Dialoge prüfbar (Uhrzeit und Rückfragen als Parameter).
- Folgen: Hilfsfunktionen für Darstellung (Rundennamen, Tanzkürzel) fehlen im Kern und liegen derzeit doppelt in `druck` und `html`.

### ADR-04: Web-App im Browser statt nativer App für Digis (Machbarkeitsnachweis)

- Entscheidung: Wertungsrichter werten im Browser des eigenen Geräts. Versionierte API `/api/digi/v1/`.
- Begründung: keine Installation, beliebige Geräte. Eine spätere Android-App soll dieselbe API nutzen, die Web-App bleibt Rückfall. (Ergänzt durch ADR-31 und ADR-32: In der App ersetzt eine eigene Maske die Web-App, im Browser bleibt sie.)
- Folgen: Ohne TLS kein sicherer Kontext (kein Wake Lock, kein Akkustand). Ein reiner Browser reicht laut Abgleich mit den Verbandsanforderungen für den Echtbetrieb nicht sicher.

### ADR-05: Eigener QR-Erzeuger

- Entscheidung: QR-Codes mit eigenem Code in `src/server/qr/` (SVG/PNG).
- Begründung: [offen], nicht ausdrücklich dokumentiert. Naheliegend: keine fremde Bibliothek nachladen (vgl. AppImage ohne linuxdeploy in `docs/bauen.md`).
- Folgen: Eigene Tests gegen Normtabellen und eingefrorene, extern dekodierte Muster (`tst_qrcode`).

### ADR-06: Statischer HTML-Export ohne Skripte

- Entscheidung: Ergebnisse als statische HTML-Seiten (`src/html`), nur Qt Core, inkrementell über Inhalts-Hash je Turnier.
- Begründung: auf jedem Vereinswebserver oder direkt aus dem Dateisystem nutzbar.
- Folgen: Live-Aktualisierung nur als automatischer Export in den lokalen Ordner nach jeder entschiedenen Runde (seit 2026-12-20, `app/liveexport.*`): Inhalte im Oberflächen-Thread erzeugen (Kern nicht threadfest), Dateien im Arbeits-Thread über `ExportZiel` schreiben; Einstellungen je Veranstaltung in QSettings unter der Kennung, nicht in der Datei (Pfad gehört zum Rechner, Netzbetrieb). Die Freigabe (was wann erscheint) steht nur im Exporter; Text und automatischer Export leiten sich davon ab. Hochladen per SFTP/FTPES seit 2026-12-21 als weitere Umsetzung von `ExportZiel` (ADR-20).

### ADR-07: ESV nur als Datei-Erzeugung

- **Status:** abgelöst durch ADR-26 und ADR-28, der Versand ist gebaut.
- Entscheidung: Ergebnisdatei und Ausfallmeldung werden als Datei geschrieben. Versand nur als abstrakte Klasse `Ergebnisversand` ohne Implementierung.
- Begründung: kein eigener ESV-Zugang, fremde Tokens werden vermutlich abgelehnt, keine Tests gegen echte Server möglich.
- Folgen: Annahme durch die ESV ungeprüft. Version 2.0.0-wip ist nicht final.

### ADR-08: Aufstiegsberechnung abgeschaltet

- Entscheidung: Aufstiegspunkte werden nicht selbst berechnet (`aufstiegBerechnen = false`). Ein optionaler Kern bleibt vorhanden.
- Begründung: Nutzerentscheidung. Ab 2027 ermittelt laut TSO 2027 E 8.3.1 ausschließlich die ESV die Aufstiege.
- Folgen: Der optionale Kern ist nach TSO 2027 veraltet. ESV-Datei schreibt `aufstieg` als 0.

### ADR-09: Kein Autodruck

- Entscheidung: Jeder Druck läuft über die Vorschau. Keine Autodruck-Profile, auch nicht beim Check-in.
- Begründung: Nutzerentscheidung (`src/kern/annahmen.h`). Kontrolle vor jedem Druck.
- Folgen: Gilt auch je Arbeitsplatz im künftigen Mehrplatzbetrieb.

### ADR-10: Hauptrechner wird von Hand bestimmt (für den Mehrplatzbetrieb)

- Status: angenommen als Vorgabe. Seit 2026-12-19 im Netzmodul gebaut (`Rollenautomat::ernennen`, nummerierte Amtszeiten), Oberfläche nicht angebunden.
- Entscheidung: Kein automatisches Finden und keine automatische Übernahme des Hauptrechners. Die Turnierleitung bestimmt und bestätigt ihn.
- Begründung: Vorgabe des Nutzers. Vermeidet, dass sich unbemerkt zwei Hauptrechner bilden oder ein falscher übernimmt.
- Folgen: Erkennung mehrerer Hauptrechner und eine sichtbare Verbindungsanzeige sind Pflicht.

### ADR-13: Mehrplatz: Stern mit geordnetem Änderungsprotokoll, Kopie auf jedem Rechner

- Datum: 2026-12-19. Status: angenommen als Entwurf (gebaut in `src/netz`, vom Nutzer nicht ausdrücklich bestätigt).
- Kontext: Bis zu 30 Rechner. Jeder soll jederzeit Hauptrechner werden können (Vorgabe). Mehrere Veranstaltungen laufen im selben Netz, jeder Rechner nimmt nur an einer teil (Vorgabe). Eine Datei je Veranstaltung (ADR-02).
- Entscheidung:
  - Arbeitsplätze senden Aufträge an den Hauptrechner. Der ordnet sie zu fortlaufend nummerierten Änderungen mit Amtszeit und Urheber und verteilt sie.
  - Jeder Rechner hält das vollständige Protokoll.
  - Nachholen ab Position (Nummer, Amtszeit), sonst vollständiger Abzug. Das Netzmodul führt abweichende eigene Änderungen in einer internen Übernahmeliste. Anwender sehen die Prüfliste: Der Netzbetrieb vergleicht nach jeder neuen Bereitstellung die Inhalte (Turniere, Check-ins, Startgeld, Stammdaten, Flächen) und legt dort ab, was am Hauptrechner älter ist oder fehlt (`mehrplatz.md` 7.2).
  - Turniersperren laufen nie von selbst ab.
  - Alles hängt an einer stabilen Veranstaltungskennung.
  - Ankündigung im eigenen UDP-Format (Multicast und Broadcast), kein mDNS.
  - Die Nutzlast ist im Netzmodul undurchsichtig.
- Begründung:
  - Kein Netzlaufwerk und kein Datenbankserver.
  - Der Wechsel des Hauptrechners braucht keine Datenübertragung, denn die Kopie ist schon da.
  - Die Amtszeit macht Verläufe nach Netzteilungen unterscheidbar.
  - Nichts geht still verloren.
- Folgen:
  - Das Modell braucht Veranstaltungskennung, Befehle als Nutzlast und ein Protokoll neben der Datei (`mehrplatz.md` Abschnitt 11).
  - Bei verschiedener Amtszeit arbeitet der jüngere Hauptrechner weiter (offene Entscheidung E1).

### ADR-14: Mehrplatz vorerst ohne TLS; Rahmen per HMAC aus dem Kopplungscode geschützt

> **Abgelöst am 2026-12-19 durch ADR-16** (Nutzerentscheidung E3: OpenSSL einbinden). Der Text bleibt zur Nachvollziehbarkeit stehen.

- Datum: 2026-12-19. Status: angenommen als Übergang. Offenes Risiko R21.
- Kontext: Die öffentliche Qt-API (6.12) kann ohne externe Werkzeuge weder Schlüssel noch Zertifikate erzeugen. Ein fest eingebautes Zertifikat wäre wertlos.
- Entscheidung:
  - Der Transport ist `ws://`.
  - Die Anmeldung läuft per Challenge-Response mit einem Schlüssel aus Kopplungscode und Veranstaltungskennung (PBKDF2).
  - Jeder Rahmen trägt HMAC-SHA256 und einen Zähler.
  - Das Fingerabdruck-Feld ist im Ankündigungsformat schon vorgesehen.
- Folgen:
  - Schutz gegen Einschleusen, Verfälschen und Wiedereinspielen.
  - **Kein** Schutz gegen Mitlesen.
  - Lösungsweg (Entscheidung E3): `libcrypto` von OpenSSL für ein selbst erzeugtes Zertifikat je Veranstaltung, Fingerabdruck anheften.

---

### ADR-16: Mehrplatz verschlüsselt mit OpenSSL, selbstsigniertem Zertifikat und angeheftetem Fingerabdruck

- Datum: 2026-12-19. Status: angenommen (Nutzerentscheidung E3). Löst ADR-14 ab.
- Kontext: Qt kann keine Schlüssel und Zertifikate erzeugen. Im Hallennetz gibt es keine Zertifizierungsstelle. Namen und Wertungen sollen im WLAN nicht mitlesbar sein.
- Entscheidung:
  - OpenSSL libcrypto (≥ 3.0) ist Pflichtabhängigkeit von `src/netz`.
  - Je Rechner ein Schlüsselpaar (EC P-256) mit selbstsigniertem Zertifikat (`identitaet.h`). Der Schlüssel liegt mit Rechten 0600 an einem Ort, den der Aufrufer festlegt.
  - Transport `wss://` (TLS 1.2+).
  - Der Arbeitsplatz prüft keine Zertifizierungsstelle, sondern heftet den SHA-256-Fingerabdruck an. Der Fingerabdruck geht in den Kopplungsnachweis und den Sitzungsschlüssel ein (Kanalbindung).
  - Ein Wechsel des Fingerabdrucks wird abgelehnt und gemeldet, bis er von Hand vergessen wird.
  - Der Fingerabdruck steht in Ankündigung und QR-Code. Die Ankündigung trägt einen HMAC aus dem Kopplungsschlüssel.
  - Rahmenschutz (HMAC je Rahmen) bleibt zusätzlich.
- Begründung:
  - Vertraulichkeit ohne Zertifizierungsstelle.
  - Das Anheften verhindert einen Mittelsmann nach der ersten Kopplung, die Kanalbindung schon bei der ersten.
  - Der HMAC der Ankündigungen hält Fremde ohne Code von den Rollen fern.
- Folgen:
  - Zusätzliche Abhängigkeit beim Bauen und Ausliefern (2.1, R23).
  - Stufe 2 legt den Ort von Identität und Anheftungen fest und baut den Dialog „Fingerabdruck geändert“.
  - Digi-TLS (R5) ist davon nicht gelöst.

### ADR-15: Digi-Zustand und Protokoll in Begleitdateien neben der Veranstaltungsdatei

- **Status:** angenommen, gebaut 2026-12-19 (R4, R17).
- **Kontext:** Der Digi-Zustand (PINs, Tokens, Sitzungen, Freigaben, Entwürfe, Bögen) war nur im Speicher. Er wechselt bei jedem Tastendruck am Gerät, enthält Geheimnisse und muss einen Absturz überstehen. Die Veranstaltungsdatei wird über den 300-ms-Modellabgleich und den Speichertakt der Oberfläche geschrieben, ist weitergebbar (Mail, Sicherungen) und hat ein stabiles Format.
- **Entscheidung:** (a) eigene Begleitdatei `<name>.digi` (JSON, `QSaveFile`, entprellt ≤ 250 ms, Wichtiges sofort) und ein nur anhängendes, hash-verkettetes `<name>.digiprotokoll`; nicht (b) ein Abschnitt in der Veranstaltungsdatei. PINs im Klartext, weil die WR-PIN-Liste jederzeit neu gedruckt werden muss; Datei nur für den Besitzer.
- **Gründe:** keine Kopplung an Modellabgleich und Autosave (kein Schreiben der ganzen Veranstaltung je Entwurf), Geheimnisse bleiben aus Weitergabe und Sicherungskopien heraus, Veranstaltungsformat unverändert, `kern`/`daten` unberührt.
- **Folgen:** Zwei weitere Dateien je Veranstaltung; ohne Veranstaltungsdatei bleibt der Zustand flüchtig; Klartext-PINs als Risiko R22; die Druckstücke (WR-PIN-Liste, Protokoll) liegen in `src/druck/digilisten.*` außerhalb des Listenkatalogs, die App reicht die QR-Modulmatrix hinein (`druck` hängt weiter nur von `kern` ab).

### ADR-19: Layout-Bilder eingebettet in der Veranstaltungsdatei

- **Status:** angenommen, gebaut 2026-12-20.
- **Kontext:** Urkunden- und Startnummern-Layouts brauchen Bilder (Logo, eingescannter Vordruck). Layouts gehören zur Veranstaltung und sollen mit ihr wandern (Weitergabe, Sicherung, Mehrplatz: jeder Rechner druckt aus seiner Kopie). Der bisherige `Urkundeneinstellung::bildPfad` ist ein absoluter Pfad und bricht auf jedem anderen Rechner.
- **Entscheidung:** (a) Bilder eingebettet als Base64 in `layoutBilder`, je Inhalt einmal (Kennung = SHA-256), beim Einlesen auf höchstens 2000 bzw. 2480 Bildpunkte (Hintergrund) verkleinert und als JPEG (Qualität 85) bzw. PNG bei Transparenz gespeichert; nicht (b) Dateien neben der Veranstaltung.
- **Gründe:** eine Datei bleibt eine Veranstaltung (ADR-02); Mehrplatz verteilt nur `nachJson` – Dateien daneben kämen nicht an; Sicherungen und Vorlagen sind vollständig; kopierte Profile verdoppeln kein Bild.
- **Folgen:** Datei und Kopf im Mehrplatz werden größer (Hintergrund A4 typisch 0,2–0,6 MB Base64). Der Kopf geht bei jeder Kopfänderung (z. B. Startgeld-Buchung) an alle Arbeitsplätze; offen, Bilder als eigenen Teil zu verteilen (`docs/offene-punkte.md`). Nicht mehr benutzte Bilder entfallen beim Speichern.

### ADR-20: Hochladen über libcurl mit libssh2, Hostschlüssel nach Trust on first use, Kennwort im Speicher des Systems

- **Status:** angenommen, gebaut 2026-12-21 (Nutzerentscheidung: SFTP und FTPES).
- **Kontext:** Vereine laden die Ergebnisseiten auf ihren Webserver, meist Shared Hosting mit SFTP oder FTP. Qt bringt weder SFTP noch FTP mit. Zugangsdaten sind Geheimnisse; der Export läuft automatisch mitten im Turnier und darf den Ablauf nie aufhalten.
- **Entscheidung:** (a) libcurl mit libssh2 als optionale Abhängigkeit (Modul `src/upload`, CMake `TANZTURNIER_UPLOAD`), nur SFTP und FTPES, kein unverschlüsseltes FTP; nicht (b) eigene SFTP-/FTP-Umsetzung, nicht (c) externes Programm (`sftp`, WinSCP). SFTP-Hostschlüssel nach Trust on first use: Fingerabdruck anzeigen und bestätigen, danach je Server angeheftet (`CURLOPT_SSH_HOST_PUBLIC_KEY_SHA256`), Änderung = Abbruch mit harter Warnung; ohne bestätigten Schlüssel keine Verbindung. FTPES nur mit Zertifikats- und Namensprüfung (Zertifikate des Systems auf macOS/Windows). Kennwort nur im Schlüsselspeicher des Systems (Schlüsselbund, Anmeldeinformationsverwaltung, libsecret) oder für die Sitzung, nie in Veranstaltungsdatei, QSettings oder Meldungen. Übertragen wird über einen Abgleichstand im lokalen Ordner statt nur der zuletzt geschriebenen Dateien.
- **Gründe:** libcurl ist auf allen drei Systemen verfügbar, gut gepflegt und bietet Zeitlimits, Abbruch, Verzeichnisanlage und Schlüssel-Pinning; eine Bibliothek für beide Protokolle. TOFU entspricht dem Verhalten von OpenSSH und kommt ohne Vorwissen des Nutzers aus. Der Abgleichstand holt gescheiterte Läufe nach, obwohl „nur geänderte“ alte Seiten nicht neu schreibt.
- **Folgen:** Neue Abhängigkeit in allen Paketen (macOS: Homebrew-curl statt System-curl, App 73 → 85 MB samt nghttp2/ngtcp2 und OpenSSL; Linux: libcurl als Laufzeitpaket des Systems). Ohne libcurl baut das Programm weiter, der Reiter meldet „nicht verfügbar“. Linux-Distributionen mit libcurl über libssh (statt libssh2) können kein Hochladen. Beim ersten Lesen aus dem Schlüsselbund fragt macOS ggf. nach (ad-hoc-signiertes Paket: nach jedem Update erneut). Dateien werden nicht atomar ersetzt. Risiko R25.

## 10 Qualitätsanforderungen

### 10.1 Qualitätsbaum

```mermaid
flowchart LR
    Q["Qualität"]
    Q --> K["Korrektheit"]
    Q --> Z["Zuverlässigkeit"]
    Q --> N["Nachvollziehbarkeit"]
    Q --> B["Bedienbarkeit"]
    Q --> P["Portabilität"]
    Q --> S["Sicherheit / Datenschutz"]
    K --> K1["Skating Regeln 1-11"]
    K --> K2["Kreuzvorgabe, Schnitt"]
    K --> K3["TSO 2027"]
    Z --> Z1["kein Datenverlust beim Speichern"]
    Z --> Z2["Digi-Ausfall ersetzbar"]
    N --> N1["Vermerke, Turnierbericht"]
    N --> N2["Rohwertungen erhalten"]
    B --> B1["geführter Ablauf"]
    B --> B2["Vorschau vor Druck"]
    P --> P1["macOS, Linux, Windows"]
    S --> S1["Digi-Anmeldung"]
    S --> S2["neutrale Veröffentlichung"]
```

### 10.2 Qualitätsszenarien

| Nr | Qualität | Szenario | Erwartete Reaktion | Stand |
|---|---|---|---|---|
| Q1 | Korrektheit | Endrunde mit Gleichstand, der Regel 10/11 braucht | Platz wie in den Beispielen der TSO Anhang 2 | [gebaut], `tst_skating` |
| Q3 | Zuverlässigkeit | Absturz während des Speicherns | Vorherige Datei bleibt lesbar | [gebaut], temporäre Datei |
| Q4 | Zuverlässigkeit | Digi fällt mitten in der Runde aus | Ersatzgerät mit gleicher PIN übernimmt den letzten am Rechner gesicherten Entwurf | [teilweise], Selbsttest; echte Geräte offen |
| Q5 | Zuverlässigkeit | Turnierrechner startet während einer Digi-Runde neu | Abgesendete Bögen erhalten (falls gespeichert); Entwürfe und PINs verloren | [teilweise]: bekannte Grenze |
| Q6 | Nachvollziehbarkeit | Turnierleiter weicht vom Schnittvorschlag ab | Begründung Pflicht, Vermerk mit Zeitpunkt im Turnierbericht | [gebaut] |
| Q7 | Bedienbarkeit | Büro will „Weiter" ohne alle Zettel | Knopf gesperrt, Grund wird angezeigt | [gebaut] |
| Q8 | Bedienbarkeit | Check-in will Startnummer drucken | Vorschau öffnet sich, kein Direktdruck | [gebaut] |
| Q9 | Portabilität | Build und Tests unter Windows | Grün wie unter macOS | [teilweise]: am 2026-12-19 erstmals gebaut (Windows 11 ARM64 in Parallels, MSVC 19.44, Qt 6.12.1 msvc2022_arm64, OpenSSL 4.1.1): 0 Fehler, 11 Warnungen; 14 von 24 Tests grün. Rot: 7 Tests mit Absturz vor dem ersten Testfall (Regelwerk-Anmeldung bei der statischen Initialisierung), `tst_digiablage` (Laufwerksbuchstabe), `tst_netzlogik` (Unix-Dateirechte), `tst_netzverbindung` (Schannel kann den EC-Schlüssel nicht importieren). Korrekturen am 2026-12-20 nur unter macOS geprüft, Windows-Lauf steht aus |
| Q10 | Sicherheit | Fremdes Gerät im Hallennetz ruft die PIN-Liste ab | Abgelehnt (nur Loopback) | [gebaut], `tst_digi` |
| Q11 | Sicherheit | Mitlauschen im WLAN | PINs und Wertungen bleiben geheim | App: gebaut (TLS, ADR-31). Browser: **nicht erfüllt**, kein TLS, aber abschaltbar |
| Q12 | Zuverlässigkeit | Zwei Rechner halten sich gleichzeitig für Hauptrechner | Konflikt wird an beiden angezeigt | [teilweise]: im Netzmodul gebaut, Konflikt an allen Plätzen, niemand nimmt Änderungen an (`tst_netzverbindung`); Anzeige in der Oberfläche fehlt |
| Q13 | Sparsamkeit | Programmstart auf dem Bezugsrechner (2 Kerne, 4 GB, Windows 10) | Hauptfenster bedienbar in unter 3 s | [teilweise]: 2026-12-19 unter Windows 11 ARM64 (Parallels, 1 Kern, 8 GB – nicht der Bezugsrechner) 0,2 s bis bedienbar |
| Q14 | Sparsamkeit | Leerlauf mit geöffneter Veranstaltung | Unter 150 MB Arbeitsspeicher, 0 % Prozessor | [teilweise]: am 2026-12-19 unter macOS rund 100 MB und 0 % gemessen (Beispielveranstaltung); unter Windows 11 ARM64 (Parallels, 1 Kern, 8 GB, nicht der Bezugsrechner) 74 MB Working Set / 40 MB privat |
| Q15 | Sparsamkeit | Runde auswerten (Endrunde oder Kreuzrunde, 48 Paare, 9 Wertungsrichter) | Ergebnis in unter 1 s | [geplant]: nicht gemessen |
| Q16 | Sparsamkeit | Großveranstaltung öffnen (Größenordnung 2,3 MB) | Geöffnet in unter 5 s, unter 400 MB Arbeitsspeicher | [geplant]: nicht gemessen |
| Q17 | Sparsamkeit | Druckvorschau der Wertungsrichterzettel einer Runde | Erste Seite sichtbar in unter 3 s | [geplant]: nicht gemessen |

---

## 11 Risiken und technische Schulden

| Nr | Risiko / Schuld | Beleg | Folge |
|---|---|---|---|
| R1 | Nur macOS wirklich getestet. Linux nur offscreen im Container. Echtes Fenster und CUPS-Druck ungeprüft | `docs/bauen.md` | Überraschungen beim ersten Einsatz unter Linux |
| R2 | Tests laufen in der CI nur unter Linux; Fehler, die nur auf Mac oder Windows auftreten, fallen erst dort auf. Offen: `tst_netzbetrieb` auf dem Mac-Runner rot | `docs/bauen.md`, `paket.yml` | Überraschungen bei Druck, Grafik und Installation auf echten Windows-Rechnern |
| R3 | **Nachtrag 2026-12-21 (Nutzervorgabe Sperren):** Stammdaten der Veranstaltung, Flächen, Turnierliste und Turnierseite/Startliste haben netzweite Sperren mit Anzeige des bearbeitenden Rechners; ein Arbeitsplatz mit Sperre darf diese Seiten bearbeiten (Ausschnitts-Aufträge `kopf:*`), sonst bleibt er „nur Ansicht“. Rest-Risiko: nicht gesperrte Seiten (Starter, Wertungsrichter, Offizielle, Panels) nur am Hauptrechner bearbeitbar, dort gilt die letzte Änderung; Freigabe bei Absturz erst nach 30 s Verfall oder von Hand („Bearbeitung freigeben …“). **Nachtrag 2026-12-20 (Nutzervorgabe „bereitstellung im netzwerk immer“, „kopplungscode brauchen wir aktuell nicht“):** Gespeicherte Veranstaltungen werden von selbst bereitgestellt. Verbunden wird ohne Kopplungscode; der Code ist Option, Vorgabe aus. Folge: Jedes Gerät im selben Netz kann die Veranstaltung mitlesen (Namen, Vereine, Startgeld und Lizenznummern wie DTV-ID und WDSF-ID; Geburtsdaten speichert das Programm nicht); verschlüsselt, aber nicht zugangsbeschränkt. Empfehlung: eigenes Turniernetz oder Code einschalten. Für Stufe 2b (Bearbeiten vom Arbeitsplatz) muss die Zugangsfrage neu entschieden werden (offen). Details `mehrplatz.md` 15. **Stand 2026-12-20: Stufe 2a gebaut** (Kennung im Modell, Finden/Koppeln/Verteilen, Arbeitsplatz nur Ansicht, Ampel, Netzwerkstatus; `tst_netzbetrieb`, Selbsttest). Seither auch Stufe 2b gebaut (7.2). Offen: Hauptrechnerwechsel in der Oberfläche; Kopplungscode am Hauptrechner im Klartext in `netz.json` (0600, unter Windows ohne Unix-Rechte); Handprüfung Mac ↔ Windows steht aus. **Teilweise behoben (2026-12-19):** Konzept (`docs/architektur/mehrplatz.md`) und Netzmodul `src/netz` mit Sperren, Versionen je Bereich, Amtszeiten und Tests gebaut. Offen: Anbindung an die Oberfläche, Veranstaltungskennung und Protokoll im Modell/Speicherformat, Entscheidungen E1–E5. Ursprünglich: „Mehrplatzbetrieb nicht gebaut. Kein Sperrkonzept und keine Versionen im Modell" | Abschnitt 7.2, `mehrplatz.md` | Großveranstaltungen noch nicht möglich, bis Stufe 2 gebaut ist |
| R4 | **Behoben 2026-12-19** (8.3, ADR-15, Restrisiko R22): Zustand in `<name>.digi`, Neustart behält PINs, Freigabe-IDs, Entwürfe, Bögen und Sitzungen; WR-PIN-Liste mit QR-Code über die Vorschau druckbar. Offen nur: ohne gespeicherte Veranstaltungsdatei weiter flüchtig. Ursprünglich: Digi-Zustand flüchtig: PINs, Sitzungen, Entwürfe nur im RAM. Neustart = neue PINs, Entwürfe am Rechner verloren. WR-PIN-Liste nicht druckbar | `docs/digitale-wertung.md` | Verlust bei Absturz des Turnierrechners. Verband bewertet Offline-Verlust der Digi-Wertung als „katastrophal" |
| R5 | **Teilweise behoben 2026-12-25** (ADR-31): Die App verschlüsselt. Rest: kein TLS für Digis im Browser (abschaltbar); Suchantworten nicht unterschrieben | `docs/digitale-wertung.md` | Browser: Mitlesen im Netz, keine Wake-Lock-/Akku-Funktionen. App: falscher Turnierrechner im selben Netz könnte PINs abgreifen. Den Netzzugang regelt der Veranstalter |
| R6 | Digis nur mit headless Chrome geprüft, nicht mit echten Android-/iOS-Geräten | `docs/digitale-wertung.md` | Unerwartetes Verhalten im Echtbetrieb |
| R8 | Zertifizierungsverfahren des DTV unbekannt, Pflicht nach TSO 2027 C 16.1 | `docs/tso-2027-abgleich.md` | Ohne Zertifikat für DTV-Turniere nicht zulässig |
| R9 | **Behoben** (`docs/tso-2027-abgleich.md` d2). Ursprünglich: Lücken gegenüber TSO 2027: Kreuzvorgabe ab 60 Paaren, Zahl der geschlagenen Paare im Aushang, Erfassungsmaske Beschlussaufstieg, Schrittvermerke in der ESV-Datei, umnummerierte Fundstellen | `docs/tso-2027-abgleich.md` | Regelabweichungen bei großen Turnieren und in Listen |
| R10 | Nutzerentscheidung F2 (Ersatz oder Tausch eines WR ab nächster Runde, auch ohne Chairperson) widerspricht TSO 2027 D 8.2 teilweise | `docs/tso-2027-abgleich.md` | überprüft 2026-12-29: Warnung mit Fundstelle, Angabe, wer entschieden hat, Vermerk im Turnierbericht |
| R11 | ESV-Datei nie von der ESV angenommen. Version 2.0.0-wip nicht final. Modellbedarf (getrennte Namen der Offiziellen, ESV-IDs als Zahl, Kreuzsumme je WR) offen | `docs/schnittstelle-esv.md` 8.7–8.9 | Upload kann scheitern |
| R13 | Keine Sicherungskopien der Veranstaltungsdatei – **behoben 2026-12-19** (8.3, ADR-12) | ADR-12 | Bei logischem Fehler (falsche Eingabe gespeichert) kein Rückweg |
| R14 | Doppelte Hilfsfunktionen in `druck` und `html` (Rundennamen, Turnierbezeichnung, Tanzkürzel, Skating-Zwischenwerte). Zwischenstand rechnet der Export selbst | `docs/offene-punkte.md` (HTML-Export) | Abweichende Darstellung zwischen Druck und Web möglich |
| R16 | Keine Rollen und Rechte in der Anwendung | 8 | Jeder am Rechner kann alles ändern |
| R17 | **Weitgehend behoben 2026-12-19** (8.7): verkettetes Protokoll `<name>.digiprotokoll` mit Prüffunktion, Anzeige mit Filter und Druck je Runde. Offen: keine Signatur/externe Verankerung – wer beide Begleitdateien zusammen neu schreibt, erzeugt eine stimmige Kette; Aufnahme in den Turnierbericht. Ursprünglich: Kein Protokoll aller Digi-Anmeldungen, Absendungen und Korrekturen | `docs/digitale-wertung.md` | Nachvollziehbarkeit (Qualitätsziel 3) bei digitaler Wertung eingeschränkt |
| R18 | Nicht umgesetzt: Mannschaft (DTV), automatische Freilose nach der Weltrangliste, einzelne Disziplinen von WDSF und TAF | `docs/wettbewerbsarten/README.md`, `docs/offene-punkte.md` | Turnierarten fehlen |
| R19 | Qt-LGPL-Auflagen beim Ausliefern ungeklärt. macOS-Paket nicht notarisiert, bis das Zertifikat hinterlegt ist | `docs/offene-punkte.md`, `docs/bauen.md` | Weitergabe eingeschränkt |
| R20 | Manuelle Bedienprüfung vieler Dialoge (Datei-/Ordnerdialoge, Exporte) steht aus. Selbsttest arbeitet mit Dialogersatz | `docs/offene-punkte.md` | Fehler in echten Dialogpfaden unentdeckt |
| R21 | **2026-12-20:** Im Vorgabebetrieb ohne Kopplungscode schützt der Ankündigungs-HMAC nicht mehr; der Wert ist aus der Kennung ableitbar (siehe R3). **Weitgehend behoben (2026-12-19, ADR-16):** Verbindung jetzt `wss://` mit angeheftetem Fingerabdruck. Ankündigungen tragen einen HMAC aus dem Kopplungscode. Rest: Schlüssel unverschlüsselt in der Datei (0600); wer den Kopplungscode hat, kann Rollen weiterhin stören; Hallen-WLAN mit 30 Rechnern ungeprüft. Ursprünglich: Mehrplatz-Verbindung unverschlüsselt (nur HMAC-geschützt). UDP-Ankündigungen nicht authentifiziert: ein gefälschtes Paket mit höherer Amtszeit setzt den echten Hauptrechner auf „abgelöst“. UDP nur auf einem Rechner geprüft, nie in einem Hallen-WLAN mit 30 Rechnern | ADR-14, `mehrplatz.md` 9 | Mitlesen von Namen und Wertungen im Hallennetz. Gefilterte Broadcasts zwingen zur Adresse von Hand |
| R22 | PINs, Einmal-Tokens und Sitzungen im Klartext in `<name>.digi`; Dateirechte „nur Besitzer“ wirken unter Windows nicht. Begleitdateien werden beim Kopieren/Versenden des Veranstaltungsordners leicht mitgegeben | ADR-15, `docs/digitale-wertung.md` | Wer die Datei liest, kann sich bis zu neuen PINs als Wertungsrichter anmelden. Gegenmittel: „Neue PINs“ nach Weitergabe, Ordner nicht teilen |
| R23 | OpenSSL ist Pflichtabhängigkeit (ADR-16). Mac- und Windows-Paket bringen es mit, unter Linux kommt es vom System. **Qt-TLS-Backend unter Windows** (2026-12-19): das ARM64-Kit bringt nur `schannel` und `cert-only` mit, kein OpenSSL-Backend (Qt 6 erwartet OpenSSL 3, installiert war 4.1). Schannel konnte den EC-P-256-Serverschlüssel nicht importieren („Failed to import private key“, 0x80092002) – alle verschlüsselten Verbindungen scheiterten. Gegenmaßnahme: bei anderem Backend als `openssl` RSA 3072 (PKCS#1), umschaltbar mit `TANZTURNIER_NETZ_SCHLUESSEL`, Diagnose ins Protokoll; unter Windows noch ungeprüft. Unix-Dateirechte des Schlüssels wirken unter Windows nicht | 2.1, `paket/`, `src/netz` | Gepackte App startet ohne `libcrypto`/`libssl` nicht oder ohne TLS-Backend; Mehrplatz unter Windows ohne Verbindung |
| R24 | **Behoben 2026-12-20:** `/api/veranstaltung` lieferte jedem Browser im Netz das ganze Modell (Wertungen, Kreuzsummen, Verbands-IDs der Starter und Wertungsrichter, Anwesenheit, Turnierbericht, lokale Dateipfade); `/api/turnier/<id>/ergebnis` zeigte Plätze und Summen schon bei vollständiger Endrunde vor dem Abschluss. Jetzt nur Öffentliches (Titel, Turniere, Startliste) bzw. Ergebnis erst nach Abschluss; Wertungen nur über `/api/leitung/…` mit Kopplung. Rest: Leitungssitzungen nur im Speicher (Neustart = neu koppeln), kein TLS (wie R5) | `docs/tablet-turnierleitung.md`, `tst_leitung` | Vorzeitige Veröffentlichung, personenbezogene Daten offen im Turnier-WLAN |
| R25 | Hochladen (2026-12-21): FTPES nie gegen einen echten Server geprüft; SFTP nur mit Schlüssel-Anmeldung gegen einen lokalen sshd; macOS fragt beim Schlüsselbundzugriff je nach Signatur nach jedem Update erneut. Zwei Rechner, die in dasselbe Verzeichnis laden, kennen den Abgleichstand des anderen nicht | ADR-20, `docs/html-export.md` „Hochladen“, `tst_upload` | Hochladen scheitert erst am Turniertag; Gegenmittel: „Verbindung testen“ vor dem Turnier |
| R26 | KI-Assistent (2026-12-27): nur unter Linux und mit den MCP-SDKs geprüft. Unter Windows hält ein offenes KI-Programm `tanzturnier.exe` geöffnet; Updates aus dem Programm halten den zweiten Prozess vorher an, eine Installation von Hand nicht. Der Ordner der Store-Fassung von Claude ist eine Annahme. Ob der DTV Vorgaben zu Assistenten macht, ist nicht bekannt | ADR-37, `docs/assistent.md` | Einrichtung scheitert am fremden Rechner; Rückfrage des DTV bei der Zertifizierung. Ab Werk aus |
| R27 | Sehr große Klassen und Funktionen, vor allem in `src/app`; Logik und Oberfläche vermischt. Seit 2027-01-02 eingefroren (`werkzeuge/codegroesse.py`), wird schrittweise verkleinert | `docs/codegroesse.md`, `werkzeuge/codegroesse.txt` | Schwer testbar, Änderungen mit Nebenwirkungen |

---

## 12 Glossar

| Begriff | Bedeutung |
|---|---|
| Aufstieg / Aufstiegspunkte | Wechsel eines Paares in die nächsthöhere Startklasse. Ab 2027 ermittelt ausschließlich die ESV die Aufstiege. |
| Ausfall | Paar tritt nicht an, gibt auf, verletzt sich oder wird disqualifiziert (F I 6.7, Teil C 19). Getrennt von den Wertungen gespeichert. |
| Auslosung | Einteilung der Paare einer Kreuzrunde in Gruppen je Tanz. Wird nie stillschweigend neu erzeugt. |
| Beisitzer | Unterstützt den Turnierleiter in der Turnierleitung. |
| Chairperson | Vorsitz des Wertungsgerichts. Kann u. a. einen Ersatz-WR zulassen (TSO 2027 D 6.2). |
| Check-in | Anwesenheitskontrolle vor dem Turnier, mit Nachmeldung und Abmeldung. |
| Digi | Gerät eines Wertungsrichters für die digitale Wertung, hier Browser auf Handy/Tablet. |
| DTV | Deutscher Tanzsportverband. |
| Endrunde | Letzte Runde, meist bis zu 6 (im Sonderfall mehr) Paare. Wertungsrichter vergeben Plätze, ausgewertet mit dem Skating-System. |
| ESV | Elektronische Sportverwaltung des DTV. Liefert Meldungen und nimmt Ergebnisse an. |
| Freigabe | Öffnen einer Runde für die digitale Wertung. Trägt eine ID und einen Fingerabdruck der Runde. |
| General Look | Wertung der Gesamterscheinung aller Tänze einer Runde mit einem einzigen Kreuz-Satz statt je Tanz. |
| Hoffnungsrunde | Zusätzliche Runde, in der ausgeschiedene Paare eine zweite Chance bekommen. Im Modell als Zwischenrunde geführt; im Ablauf angelegt nennt sie die direkt Qualifizierten (`Runde::direktWeiter`), nach Importen wird sie aus den Starterfeldern erkannt. |
| Kreuzrunde | Vor- oder Zwischenrunde. Jeder Wertungsrichter kreuzt je Tanz die Paare an, die weiterkommen sollen. |
| Kreuzvorgabe | Zahl der Kreuze, die jeder Wertungsrichter je Tanz vergeben soll. |
| Lift („L") | Wertung für eine unzulässige Hebefigur. Am Digi in jeder DTV-Runde wertbar; gerechnet wird damit nur in der Endrunde (Annahme F6), ab der Mehrheit ist die Disqualifikation Pflicht. |
| Majoritätssystem / Skating-System | Auswertung der Endrunde nach Platzmehrheit der Wertungsrichter (Regeln 1–9 je Tanz, 10–11 für das Gesamtergebnis). |
| Meldung | Verbindung eines Starters mit einem Turnier (Startnummer, Status, Anwesenheit). |
| Nachrücken | Ein ausgeschiedenes Paar ersetzt ein qualifiziertes, das nicht antritt. Beim DTV nicht vorgesehen, der Platz bleibt frei (F5). |
| Wertungspanel | Benannte Gruppe von Wertungsrichtern in den Stammdaten (`Panel`), die ein Turnier als Ganzes übernimmt. Das Wertungsgericht ist dagegen die tatsächliche Besetzung eines Turniers (TSO D 8). |
| Redance | Wiederholungsrunde nach WDSF-Regeln. Nicht umgesetzt. |
| Schnitt | Festlegung, wie viele Paare aus einer Kreuzrunde in die nächste Runde kommen. |
| Startgruppe | Altersgruppe (z. B. Hauptgruppe, Senioren). |
| Startklasse | Leistungsklasse (z. B. D, C, B, A, S). |
| Stichrunde | Zusatzrunde zur Auflösung eines Gleichstands, z. B. für Qualifikationsplätze (F I 6.5.6). |
| TSO | Turnier- und Sportordnung des DTV. Ab 01.01.2027 gilt die TSO 2027. |
| Turnierbericht | Bericht über Ablauf, Entscheidungen und Besonderheiten eines Turniers. |
| Turnierleiter | Leitet das Turnier, trifft die Entscheidungen, die die TSO ihm überlässt. |
| Vermerk | Eintrag mit Zeitpunkt, Art und Text für den Turnierbericht. |
| Vorrunde / Zwischenrunde | Kreuzrunden vor der Endrunde. |
| WDSF | World DanceSport Federation, internationaler Verband. |
| Wertungsgericht | Gesamtheit der Wertungsrichter eines Turniers. |
| Wertungsrichter (WR) | Bewertet die Paare. Kennung A, B, C … |

### ADR-11: Regelwerksfassung je Veranstaltung, Datum bestimmt die Vorgabe

- Datum: 2026-12-19.
- Kontext: Die TSO ändert sich zum 01.01.2027. Eine Programmversion, die schon im Dezember die Regeln 2027 kennt, muss Turniere im Jahr 2026 noch nach den Regeln 2026 durchführen. Das Programm soll auch für WDSF-Turniere taugen.
- Entscheidung: Jede Veranstaltung trägt die Fassung der TSO (und einen WDSF-Platzhalter). Beim Anlegen bestimmt das Datum die Vorgabe; bei Datumswechsel über eine Fassungsgrenze fragt das Programm, ob die Fassung mitwechselt. Von Hand umstellbar, mit Warnung nach gewerteten Runden. Alle datumsabhängigen Regeln fragen die Fassung ab, nicht das Datum.
- Begründung: Wunsch des Nutzers. Das Ergebnis eines Turniers darf nicht vom Tag abhängen, an dem jemand die Datei öffnet.
- Folgen: Regeldaten je Fassung (`regelwerk/dtv-tso-<fassung>.json`). Fundstellentexte in der Oberfläche nennen derzeit die Nummern der Fassung 2027; Nummern je Fassung sind offen.

---

### ADR-12: Sicherungskopien neben der Datei, Ereignisse aus dem Zustandsvergleich

- Kontext: R13 verlangt Sicherungen; der Ablauf (`src/app/ablaufseite.*`, `src/kern`) wird parallel weiterentwickelt.
- Entscheidung: Sicherungen sind vollständige Veranstaltungsdateien im Unterordner `<name>.sicherungen/` neben der Datei (optional zweites Ziel). Die Auslöser Auslosung, Zettel, Rundenende und Turnierabschluss erkennt der `Sicherungsdienst` (`src/daten/sicherung.*`) aus dem Vergleich weniger Merkmale vor und nach jeder Änderung, statt dass der Ablauf ihn an jeder Stelle aufruft.
- Folgen: Neue Ablaufwege lösen Sicherungen ohne eigenen Aufruf aus, solange sie die Merkmale im Modell setzen. „Vor …“-Anlässe, deren Änderung schon im Speicher steht (Fassungswechsel), sichern den Stand der Datei auf dem Datenträger. Eine Sicherung ist ohne Werkzeug als Veranstaltung zu öffnen.

---

### ADR-17: Regelwerk als Daten, Verfahren als Code

- Datum: 2026-12-19.
- Kontext: Neben TSO 2026/2027 sollen WDSF-Regeln und künftige oder angepasste Konstellationen ohne Programmänderung einspielbar sein („pro TSO-Version eine JSON-Datei, bei Bedarf dynamisch anpassbar“, Nutzer). Fassungsvergleiche im Kern („ist das 2027?“) wachsen mit jeder Fassung.
- Entscheidung: Alles, was sich zwischen Fassungen unterscheidet, steht in der Regeldatei (Werte, Zuständigkeiten, Schalter, Fundstellen). Rechenverfahren bleiben Code und werden über Kennungen gewählt; unbekannte Kennung = Ablehnung. Strenges Laden ohne stillen Rückfall. Mitgelieferte Fassungen sind schreibgeschützt und maßgeblich, eigene dürfen sie nicht überdecken. Kein Editor: Kopie exportieren, extern ändern, einspielen. Die Veranstaltung bettet Prüfsumme und eigene Fassungen vollständig ein.
- Begründung: Ein Turnier bleibt mit genau den Regeln nachrechenbar, nach denen es lief, auch auf einem anderen Rechner. Der Kern bleibt unabhängig von der Zahl der Fassungen.
- Folgen: Kern-Schnittstellen nehmen `const Regelwerk&`; fehlende Fassung blockiert die Prüfung mit Meldung. Seit 2026-12-19 auch Endrundengröße, 7er-Endrunden, Zwischenrundenhöchstzahl und Pausentext als Daten (Vergleichslauf 1–200 Paare identisch); Aufstiegs-Schalter nur Daten. Eigene Fassungen sind nicht zertifiziert (Frage an den DTV offen).


### ADR-18: Absolute Wertung als zweites Verfahren mit eigener Fassung

- **Status:** angenommen, gebaut 2026-12-20.
- **Kontext:** WDSF wertet ab Viertel-/Halbfinale nach AJS. Die AJS-Regeln haben eigene Fassungen (bisher mehrere, künftig weitere), unabhängig von der Fassung des übrigen Regelwerks – ähnlich der jährlich neuen TSO.
- **Entscheidung:** Wertungsverfahren je Runde (`Kreuze`/`Ajs`). AJS-Parameter als eigener Block `regeln.ajs` mit eigener `fassung` („3.0“) und Verfahrenskennung (`ajs-3`); strenger Lader, unbekannte Kennung = Ladefehler. Jede AJS-Runde speichert eine Kopie des Blocks sowie Toleranz und Gruppen. Rechnung in Ganzzahlen. Toleranzfenster um den eigenen Median des Paares (nicht die Abweichung der gelieferten Tabelle ab Paar 7).
- **Folgen:** Neue AJS-Fassung mit gleicher Rechenart = nur Daten; neue Rechenart = neue Kennung und neuer Zweig im Kern, alte Runden rechnen mit ihrer gespeicherten Kennung weiter. Dateiformatversion unverändert (offen: ältere Programme lesen eine AJS-Runde als Kreuzrunde).
### ADR-21: Regel-Engine Stufe B – Ablauf als Daten, Rechnen als geprüfte Bausteine

- **Status:** beschlossen (vorläufig, 2026-12-20; Korrektur durch den Auftraggeber im Nachgang möglich). Schritte 0–8 gebaut (2026-12-21). Offene Annahmen zur Bestätigung: Entwurf Abschnitt 10. Die Nummer ADR-19 aus dem Entwurf war bereits vergeben (Layout-Bilder), ADR-20 ebenfalls (Hochladen).
- **Kontext:** Neue Wettbewerbsarten (Formation, Mannschaft, JMC, ShowDance) und künftige TSO-/WDSF-Fassungen sollen möglichst ohne Programmänderung kommen. Heute sind Abläufe fest einprogrammiert (rund 175 Weichen). Entwurf: `docs/architektur/regel-engine-entwurf.md`.
- **Entscheidung:** Stufe B (Entwurf Abschnitt 1, Entscheidungen 1–13 in Abschnitt 9): Rundenfolge, Übergänge und Wahl der Bausteine stehen in der Regeldatei (Schema 2); jede Rechnung, die ein Ergebnis bestimmt, bleibt ein geprüfter Baustein mit Kennung und Version. Einzel bleibt gekapselt. Mitgelieferte Fassungen werden immer eingebettet; ausgelieferte Regeldateien sind ab dem ersten Release unveränderlich, Korrekturen kommen als neue Revision; eine zweite Prüfsumme über die Rechengrundlage macht Textpflege revisionsfrei.
- **Schritt 0 (Sicherungsnetz, gebaut):** Einbettung auch mitgelieferter Fassungen; Rückfrage bei abweichendem Stand, sichtbarer Hinweis bei Altdateien; Feld `revision`; zweite Prüfsumme; unbekanntes `runde.verfahren` lehnt das Laden ab; Lader-Warnungen sichtbar; Prüfsummen festgenagelt; Vergleichslauf mit Referenz unter `tests/daten/vergleichslauf/`.
- **Schritt 1 (Bausteinkatalog, gebaut 2026-12-21):** `kern/verfahren.*` führt die Rechenbausteine mit Kennung@Version (`kreuzsumme@1`, `skating@1`, `majoritaet@1`, `ajs-3` als Version 1 der Familie `ajs`) als dünne Hüllen über den vorhandenen Funktionen; Rechnung unverändert. Unbekannte Kennung: `findeAuswertung` liefert nichts, die Runde wird nicht gerechnet, kein Rückfall. Die Kennung einer Runde folgt aus ihrer Facette Erfassung (`erfassungsart`, `auswertungskennung`); `istAjsRunde`/`istKreuzrunde` sind Hüllen darüber, ein Baustein gilt nur, wenn er zur Erfassung passt. Gesamtergebnis, Ausgeschiedene, Stichrunde und der Hinweis zum Gleichstand um Platz 1 fragen den Baustein (`werteRunde`, `werteTabelle`, `auswertungAusRegeldatei`); `ajsVerfahrenUmgesetzt` liest den Katalog. Noch mit eigener Weiche über die Hüllen: `werteEndrundeImTurnier`, `abschlusslageImTurnier` (Schritt 2). Test `tst_verfahren`: Katalog, Ablehnung, Hüllen = direkte Aufrufe, statischer Zähler der Vergleiche (darf nur sinken; 95 → 90 in `src`, 31 → 26 im Kern). Vergleichslauf unverändert grün.
- **Schritt 2 (Weichen außerhalb des Kerns, gebaut 2026-12-21):** Jede Abfrage von `Rundenart::Endrunde` bzw. `Wertungsverfahren` an einer Runde stellt jetzt eine der Fragen aus Entwurf 5.1 über eine benannte Kern-Abfrage. Neu in `kern/verfahren.h`: Platzierung (`istPlatzierungsrunde`, `istAuswahlrunde`, `indexDerPlatzierungsrunde`, `platzierungsrunde`, `platzierungErreicht`, `platzierungAusgewertet`; heute aus `Rundenart::Endrunde`, unabhängig von der Erfassung, später die Phase vom Typ „platzierung“) und `erfassungsartKennung` für das Geräteprotokoll. Umgestellt: app, druck, html, server, esv, import und im Kern `werteEndrundeImTurnier` (Weiche nach `erfassungsart`, nicht über `werteRunde`, weil die Platzbausteine darüber rechnen), `abschlusslageImTurnier` (Plätze/AJS über `werteRunde`), Ausgeschiedene, Rundennamen, Stichrunde, Beschluss, Vorstellung, AJS-Rundentyp. Wo eine Stelle Kreuz- oder Platzformular nach der Phase wählt (WR-Zettel, Wertungstabelle gesamt), bleibt das so und ist benannt (Erfassungsmasken je Erfassungsart: Schritt 8). Öffentliches Ergebnis des Webservers (`oeffentlichesErgebnis`, jetzt freie Funktion) rechnet über `werteRunde`/`werteEndrundeImTurnier` wie Druck, HTML und ESV – Änderung nach Entwurf 2.7: Lifts und Ausfälle zählen (bisher galt eine Endrunde mit Lift als unvollständig), eine Endrunde ohne zugeteiltes Wertungsgericht gilt nicht als vollständig. Wie bisher unveröffentlicht und als Entscheidung offen: AJS-Endrunde (Felder Tanzplätze/Regel passen nicht) und Endrunde mit Disqualifikation (Platz legt das Gesamtergebnis nach `schalter.dqPlatzEndrunde` fest, nicht die Skating-Tabelle). Vergleichslauf um `ausgaben/*.txt` ergänzt: Druck (alle Listen, Turnierlisten deutsch und englisch), HTML/Text, ESV 1.6.2/2.0.0, Monitor, Tablet, öffentliches Ergebnis für die Bestandsdateien und fünf WDSF-Zufallsturniere, je einmal wie gespeichert und einmal abgeschlossen; vor dem Umbau erzeugt, danach bytegleich bis auf das öffentliche Ergebnis in einer Datei (Endrunde mit Lift). Zähler 90 → 14 in `src`, 26 → 7 im Kern; übrig sind Werte vom Typ `Rundenart` (Zielart neuer Runden, geplante Runden, ESV-Zuordnung, Namen), die Verfahrenswahl der Ablaufseite und das Speichern des AJS-Blocks (Schritte 5, 6, 8).
- **Schritt 3 (Rangschlüssel, Platzbereiche je Phase, gebaut 2026-12-21):** `Rundenteilnahme` hat `rangschluessel` und `richtung` (`Rangrichtung` höher/niedriger ist besser; leer = `kreuze`), `Rundenergebnis::richtung` kommt aus dem Baustein (Kreuzsumme, AJS: höher), Rückzug/DQ/fehlender Wert stehen in beiden Richtungen hinten (`hintersterSchluessel`). `Runde` hat `phase`, `phasentyp` (optional, `Phasentyp` aus `kern/ablaufdefinition.h`, Schritt 4), `plaetze` (`ab` oder `anschliessendAn`) und `feldAus` (Runde, Gewählte/Übrige); noch nicht gespeichert (Schritt 6), von keinem Programmweg gesetzt, ohne Angabe aus `Rundenart` und Lage abgeleitet (`phasentypDerRunde`, `phaseDerRunde`). `setzeGesamtergebnis` vergibt Platzblöcke je Runde: ohne Vorgabe wie bisher nach allen späteren Runden, mit Vorgabe an der genannten Stelle, unabhängig von der Folge in der Liste (Großes/Kleines Finale, Platzierungsrunde); „endet in Runde i“ (in keiner späteren Runde) bleibt die Regel für Ausgeschiedene, „weitergekommen“ ist die neue Abfrage `weitergekommene` (ohne Runden aus den Übrigen). Platzierungsabfragen stützen sich auf die Phase. Test `tst_phasen`: Kopien des alten Wegs gegen den neuen (reine Funktion mit allen Schaltern; Turniere mit gesetzten Paaren, Nachrückern, Hoffnungsrunde, Stichrunde um Platz 1, DQ, Rückzug, fehlenden Plätzen, Altdatei) und synthetische Fälle „niedriger ist besser“ mit zweitem Finale. Vergleichslauf unverändert grün, Zähler unverändert 14/7.
- **Schritt 4 (Lader Schema 2, gebaut 2026-12-21):** Datenstrukturen der Abläufe in `kern/ablaufdefinition.*` (ohne Qt; Phasen, Übergänge mit fester Bedingungsmenge, Bausteinverweise je Facette, Wertungsschemata, Wettbewerbsart mit Teilnehmerart, Beispielrechnungen, Status offen), am Regelwerk als `Regelwerk::ablaeufe`. Bausteinkatalog aller Facetten mit Parametern und Ausgängen (`bausteinkatalog()`; Auswertung = `kern/verfahren.h`). `src/daten/regelwerkdatei.cpp` liest Schema 1 und 2 (`kRegelwerkSchema` 2); in Schema 2 ist jedes unbekannte Feld ein Fehler. Prüfung in `pruefeAblaufdaten` (Kern): Bausteine (Kennung, Facette, Parameter, „noch nicht umgesetzt“ nur unter „status“: „offen“, `bausteine.erfordert` vollständig), Graph (Start, Ziele, Erreichbarkeit, Ende, keine Kreise außer `wiederholbar`), Platzbereiche, Verweise, WR-Zahlen, Beispielrechnungen (nur Form; ausgeführt in Schritt 5). „offen“ lädt, sperrt aber den Start (`startbar`, `sperrgruende`). Schema-1-Dateien: Prüfsumme und alle bisherigen Werte unverändert (Referenz von vor Schritt 4), dazu impliziter Ablauf `einzel` aus den gekapselten Bausteinen. Format: `docs/regelwerk-format.md` Abschnitt „Schema 2“. Test `tst_regelwerkschema2` mit den Entwurfsbeispielen 3.1–3.4 und über 90 fehlerhaften Varianten mit Feldpfad.
- **Schritt 5 (Engine, gebaut 2026-12-21):** `kern/engine.*` wertet den Ablaufgraphen aus (`ersterSchritt`, `naechsterSchritt`; feste Bedingungsmenge, erster zutreffender Übergang, Entscheidungen der Turnierleitung mit Optionen, Wahl der Turnierleitung als `wunsch` mit Kennzeichen `abweichung`, Platzbereiche aus `ab`/`anschliessendAn`, `hoechstens` je Phase). Planungs- und Auswahlbausteine sind Funktionen mit Kennung (`einzel-tso-runden@1`/`wdsf-open-runden@1`: Einstieg wie bisher; `einzel-tso-schnitt@1`: Ausgang aus der Schnittanalyse, Feld wie `feldDerFolgerunde`; `entscheidung@1`); Tests melden eigene Bausteine an (`meldeBausteinAn`). Ablauf des Turniers (`ablaufDesTurniers`): ohne Ablaufdaten oder Schema 1 → `einzel`; Schema 2 nach Wettbewerbsart (leer = erste Art) und Turnierform. `legeErsteRundeAn`, `legeNaechsteRundeAn`, `legeFolgerundeNachAjsAn`, `zielFuerSchnitt` und `weiterHindernis` rufen die Engine; neue Runden tragen `phase`, `phasentyp`, `plaetze`, `feldAus`. Nicht startbare oder von der Engine nicht ausführbare Abläufe (`ablaufsperre`, `nichtAusfuehrbar`) beginnen nicht; die Meldung erscheint, wo `weiterHindernis` angezeigt wird, und beim Anlegen der Endrunde; kein Rückfall auf Einzel. Beispielrechnungen startbarer Abläufe rechnet der Lader über den geführten Ablauf nach (`fuehreBeispieleAus`); Abweichung = Datei abgelehnt. Einzel unverändert: Vergleichslauf und Ausgaben bytegleich, Referenzen nicht neu erzeugt. Zähler 14/7 → 7/1. Test `tst_engine`. Neue Runden bekommen auch den Bausteinschnappschuss (`halteSchnappschussFest`, `abgeleitet = false`); Rücknahme (`gibPhaseFrei`) leert Phase, Phasentyp und Schnappschuss, wenn spätere Runden wegfallen oder Starterfeld bzw. Kreuzvorgabe der Runde sich ändern (Wechsel Kreuze/AJS: nur der Schnappschuss). Grenzen: parallele Zielphasen legt der geführte Ablauf noch nicht an (Sperrgrund), `hoechstens: ausRegeln` prüft weiter die Rundentabelle.
- **Schritt 6 (Veranstaltungsdatei Format 3, gebaut 2026-12-21):** `kFormatVersion` 3. Je Runde gespeichert, soweit gesetzt: `phase`, `phasentyp`, `plaetze`, `feldAus` und ein Schnappschuss der Bausteine (`Runde::schnappschuss`, `kern/schnappschuss.h`: Ablauf, Wertungsschema, je Facette Kennung@Version mit Parametern, Kennzeichen `abgeleitet`; Muster `AjsRunde::regeln`). Leer bleibt leer (= abgeleitet), damit `turnierNachJson` ohne Regelwerk auskommt und Format 3 unverändert zurückgeschrieben wird. Altdateien (Format 1/2): `ergaenzePhasenstand` (`kern/phasenstand.*`) setzt `phase`/`phasentyp` aus der heutigen Ableitung und den Schnappschuss aus dem Regelwerk des Turniers (Ablauf wie `ablaufDesTurniers`; Auswertung aus der Runde; nur umgesetzte Bausteine, nie z. B. ein unlesbares `ajs-4`); `plaetze`/`feldAus` bleiben leer, weil ein gesetzter Wert Altdateien mit zwei Endrunden anders rechnen würde; die letzte Runde eines Turniers bleibt ganz leer, außer einer Platzierungsrunde (offen: Sichtung und Hoffnungsrunde hängen an Vorgabe, Starterfeld und Folgerunde). Strenges Laden mit Feldpfad (`turniere[i].runden[j]…`): Format > 3 („neuerer Programmstand“), unbekannter Phasentyp, `feldAus` mit unbekannter Liste oder ohne frühere Runde, `plaetze` ohne gültigen Wert, Baustein im Schnappschuss unbekannt, nicht umgesetzt oder für eine andere Facette. Abweichung vom Entwurf 4.5 („gesperrt anzeigen“): Ablehnung wie bei `runde.verfahren` seit Schritt 0. Netz: Turnierteile tragen die Felder; ein Stand mit Format 2 läse sie im eigenen Format und schickte sie ohne Phasen zurück, daher `kProtokollVersion` 3 (alte und neue Stände sehen und verbinden sich nicht). Lehnt der Arbeitsplatz den empfangenen Stand oder später einen einzelnen Turnierteil streng ab, meldet er „Programmstand zu alt“ und beendet die Kopplung. Digitale Wertung: `DigiFreigabe::bausteinAbdruck` (nur am Rechner, leer = nicht geprüft); `kDigiSchnittstelle` unverändert. Tests: `tst_speicher` (Rundreise der Felder, 12 Ablehnungen, Altdateien mit Sichtung, Hoffnungsrunde, zwei Endrunden, unlesbarem AJS-Block, Format 1), `tst_vergleichslauf::format3Rundreise` (Bestandsdateien und 24 Zufallsturniere DTV/WDSF mit AJS: Altdatei → laden → speichern → laden, Ergebnisse und Ausgaben gleich, zweite Speicherung bytegleich, auch mitten im Turnier gespeichert und weitergeführt), `tst_digi`, `tst_netzbetrieb::programmstandZuAlt`/`programmstandZuAltNachKopplung`. Vergleichslauf unverändert grün, Referenzen nicht neu erzeugt.
- **Schritt 7 (Dokumentation, 2026-12-21):** Schema 2 vollständig in `docs/regelwerk-format.md`; Anleitung `docs/neue-wettbewerbsart.md` (Regeldatei, neuer Baustein mit Fundstelle, Beispielrechnungen, Tests, Vergleichslauf, Revision); Bausteinsicht 5.2; Annahmen zur Bestätigung im Entwurf Abschnitt 10.
- **Schritt 8 (Querschnitt, gebaut 2026-12-21):**
  - Bezeichnungen je Wettbewerbsart: `bezeichnungen.starter`/`starterMehrzahl` (neu optional `starterEnglisch`/`starterMehrzahlEnglisch`) aus Schema 2; Schema 1 implizit „Paar/Paare“. Abfrage `starterbezeichnung(t, regeln)`, wortweise Ersetzung `mitStarterbezeichnung` (`kern/engine.h`). Angebunden: Druck (`tx`/`txk` über einen Bezeichnungsrahmen je Turnier, `druck/uebersetzung.cpp`), HTML (`T()`), App (`app/starterbezeichnung.h`: Ablauf-, Runden-, Veranstaltungsseite). Bei Einzel kein Unterschied (Vergleichslauf). Nicht umgestellt: Veranstaltungslisten, Turnierbericht-Vorspann, Urkunden/Startnummern, Check-in, Digi-/Verwaltungsseiten; Genus und Artikel werden nicht angepasst.
  - Entscheidungsdialog der Turnierleitung: Verlangt der Ablauf nach einer Runde eine Entscheidung mit Optionen (`ziel: entscheidung`, Schema 2), fragt `legeNaechsteRundeMitEntscheidungAn` (`app/entscheidungsdialog.*`) nach Option und Begründung (Pflicht, wenn `begruendungPflicht`); der Kern legt die Runde nach der Option an und vermerkt „Entscheidung“ im Turnierbericht. `legeNaechsteRundeAn` und `legeFolgerundeNachAjsAn` lehnen in diesem Fall ab (keine stille Wahl); angebunden in Ablaufseite, Rundenseite und AJS-Dialog. Entscheidungen ohne Optionen (Schnitt in Einzel) bleiben wie bisher. Testnaht `setzeEntscheidungsersatz`.
  - Turnierbericht: neuer Abschnitt „Regelgrundlage“ (`kAbschnittRegelgrundlage`): Fassung, Revision, Ablauf, je Runde die Bausteine aus dem Schnappschuss (leer → aus dem Regelwerk abgeleitet, „abgeleitet“ nicht ausgewiesen). Die Rückfrage beim Öffnen (Schritt 0) wird als Vermerk „Regelstand“ in jedem Turnier des Verbands festgehalten. Der Vergleichslauf klammert genau diesen Abschnitt aus (reine Einfügung, nachgewiesen mit `TZ_VERGLEICH_MIT_REGELGRUNDLAGE=1`); ob die Referenz neu erzeugt wird, entscheidet der Auftraggeber.
  - Bausteinvergleich beim Koppeln: Der Hauptrechner legt in den Kopf des vollständigen Stands die Liste der benötigten Bausteine (`bausteine`: `erfordert` der Regelwerke aller Turniere und Kennungen der Schnappschüsse). Fehlt dem Arbeitsplatz einer (`findeBaustein`), lehnt er mit „Programmstand zu alt“ ab. Ohne Protokollanhebung (Protokoll 3 unverändert; ältere Stände mit Protokoll 3 übergehen das Feld). `src/netz` bleibt ohne Kernabhängigkeit (Prüfung in `app/netzbetrieb.cpp`).
  - Kleinfunde: HTML-Zwischenstand AJS mit Rückzug/DQ wie das Gesamtergebnis (DQ/Rückzug hinten), ebenso `ausgeschiedenePaare`; Nachrücken schlägt keine Disqualifizierten vor. Fassungsrückfrage bei Datumswechsel nur je Verband mit Turnieren. Rücknahme behält eine vom Ablauf gesetzte Phase (Schema 2). Leerer Wettbewerbsart-Name: genau eine Art → diese, sonst „Einzel“, sonst Sperre.
- **Nachbesserung nach Review (2026-12-21):**
  - `nichtAusfuehrbar(d, a, regeln)` sperrt auch gelesene, aber nicht ausgeführte Angaben, sobald sie vom Kernverhalten abweichen: Wertungsschema `rang`, `bekanntgabe`, `sonderfaelle`, `jeBegegnung`, `gleichstand`; Phase `bekanntgabe`, `ausgeschiedene`, Parameter der Startfolge; `stichrunde` passend zu `regeln.verfahren.stichrunde` (Entwurf A10.26). `einzel-dtv.json` und die impliziten Abläufe sperren nicht.
  - Höchstzahl `hoechstens` gemeinsam für Ziele und gewählte Optionen; `hoechstens: "ausRegeln"` lässt die Prüfung der Ablaufdaten nur mit Auswahl `einzel-tso-schnitt@1` zu (A10.24).
  - Keine feste 6 mehr: Schnitt ohne Einstufung → Ausgang „entscheidung“, `zielFuerSchnitt` nach `endrundePaare` (A10.27). Planung ohne Ausgang → Fehler; Planung mit Ausgängen braucht `start`; Einstiegszweig und Phase „sichtung“ entfallen im impliziten Ablauf und in `einzel-dtv.json` (A10.28).
  - Laden streng: Format 3 lehnt fehlende/unbekannte `runde.art` und `ausfaelle[].art` ab; Regeldatei lehnt `wenn.ausgang: ""` und Zahlen außerhalb des int-Bereichs ab (A10.29). Bausteinkataloge in `std::deque` (Zeigerstabilität, A10.30).
  - Entscheidungen des Auftraggebers: Abschnitt „Regelgrundlage“ gehört zur Referenz des Vergleichslaufs (neu erzeugt, reine Einfügung belegt; A10.14). Regelstand-Vermerk beim Öffnen nur in nicht abgeschlossenen Turnieren (A10.16).
  - Bezeichnungen je Wettbewerbsart auch in Turnierbericht-Vorspann, Siegerehrungs- und Vorstellungsliste, Urkunden, Check-in, App-Knöpfen/Tooltips und digitaler Wertung (A10.21/A10.22).
- **Folgen:** Veranstaltungsdateien wachsen um 12–17 KB je Fassung. Ein Wechsel der installierten Fassung ändert laufende Veranstaltungen nicht mehr still. Offen: mehrere Revisionen gleicher Kennung in der Registry, parallele Zielphasen im geführten Ablauf, Erfassungsmasken je Erfassungsart, die Wettbewerbsarten selbst (eigene Aufträge, Entwurf 7.2).

### ADR-23: Systemnahes Aussehen über native Qt-Stile statt eigener Gestaltung

- **Status:** angenommen 2026-12-21; für Seitenleiste und Werkzeugleiste abgelöst durch ADR-23a (2026-12-24).
- **Kontext:** Die Oberfläche hatte ein festes Stylesheet mit hellen Hex-Farben. Im Dunkelmodus führte das zu hellen Kästen mit falschem Text. Gestylte Knöpfe wurden nicht mehr nativ gezeichnet. Die Nutzer arbeiten mit Mac- und Windows-Rechnern ihrer Vereine.
- **Entscheidung:** Qt zeichnet mit seinem nativen Stil („macos“, „windows11“). Eigene Farben gibt es nur für Statusbedeutungen, und zwar aus einer zentralen Tabelle mit Hell- und Dunkelwerten. Ansonsten gelten Systemrollen (Palette, Akzentfarbe). Knöpfe bekommen keine Stylesheets. Mac-Muster (Programmmenü, Sheets, vereinheitlichte Werkzeugleiste) werden nur auf macOS eingeschaltet.
- **Begründung:**
  - Die Nutzer kennen die Bedienelemente ihres Systems.
  - Der Dunkelmodus funktioniert ohne zweites Farbschema von Hand.
  - Es entsteht kein zweiter Oberflächen-Stack.
- **Verworfen:** Getrennte native Oberflächen (SwiftUI auf dem Mac, WinUI unter Windows) über dem gemeinsamen Kern, weil jede Seite doppelt gebaut und gepflegt werden müsste.
- **Folgen:**
  - Das Aussehen unterscheidet sich je System.
  - Bildschirmfotos in Anleitungen gelten nur für ein System.
  - Neue Oberflächenfarben müssen über `systemfarben.h` laufen.

### ADR-23a: SwiftUI und WinUI 3 für die Oberfläche, Qt-Seiten eingebettet

- **Status:** angenommen 2026-12-24, in Umsetzung.
- **Kontext:** Qt Widgets mit nativem Stil sieht nicht aus wie ein Programm des Systems (Seitenleiste, Werkzeugleiste, Material, Tabellen). Der Nutzer will auf dem Mac eine Mac-App und unter Windows eine Windows-App.
- **Entscheidung:** Der Fensterrahmen kommt aus dem Baukasten des Systems: SwiftUI/AppKit auf dem Mac, WinUI 3 unter Windows. Die Qt-Seiten laufen darin weiter und werden einzeln abgelöst. Linux behält die Qt-Oberfläche. Regelwerk, Speichern, Druck und Netz bleiben gemeinsames C++.
- **Schnittstelle:** `src/app/nativ/nativrahmen.h`. Stand als JSON zum Rahmen, Bedienung als Signal zurück; keine Fachlogik im nativen Teil. `TANZTURNIER_OPTIK=qt` schaltet auf die Qt-Navigation zurück, ebenso Selbsttest und Offscreen.
- **Folgen:**
  - Jede abgelöste Seite gibt es doppelt (Swift und C++/WinRT), dazu die Qt-Fassung für Linux.
  - Der Mac-Bau braucht Xcode (Swift). Der Windows-Bau braucht MSVC und lädt das Windows App SDK (`cmake/WinUI.cmake`); MinGW behält die Qt-Navigation. Die Laufzeit liegt dem Windows-Programm bei.
  - Der Selbsttest prüft nur die Qt-Navigation. Den Rahmen prüft bisher die Sichtprüfung über `.github/workflows/optik.yml` (`--demo --optikfotos`).

### ADR-24: Videoausgabe über die Grafikkarte: Prozessor zeichnet, QRhi zeigt an

- **Status:** angenommen 2026-12-24. Auf echter Hardware (Mac, Windows, 50 Hz) noch zu prüfen, Liste in `docs/videoausgabe.md`.
- **Kontext:** Das Ausgabefenster zeichnet mit dem Prozessor und einem Zeitgeber von 16 ms, ohne Bezug zum Bildwechsel. Der Bediener soll auf die Grafikkarte umschalten können. Bedingungen: jeder Bildpunkt gleich auf beiden Wegen, harte Kanten zur Key-Farbe, nie ein schwarzes Bild, brauchbar auf alten Windows-Laptops.
- **Entscheidung:** Beide Wege zeichnen mit demselben QPainter-Code. Bei „Grafikkarte“ entsteht das Bild in einem `QImage` in echten Bildpunkten und geht unverändert als Textur an eine QRhi-Swapchain: Metal, Direct3D 11, unter Linux OpenGL. Den Takt gibt der Bildwechsel. Die Fläche ist ein Kindfenster (`QWindow` in `createWindowContainer`) im bestehenden Ausgabefenster. Zurückschalten heißt, das Kindfenster zu löschen; darunter malt sofort wieder der Prozessor.
- **Begründung:**
  - Gemessen mit `QPainter` auf OpenGL (llvmpipe, 1366×768 bis 3840×2160): je Bild 23.000 bis 375.000 abweichende Bildpunkte in Schrift und Farbverläufen, davon bis zu 84.000 um mehr als 8 Stufen. Die Key-Flächen stimmten, die Bedingung „bildpunktgenau“ nicht.
  - Zeichnen kostet in 1920×1080 nur 1 bis 4 ms je Bild. Dort fehlt der Takt des Bildschirms, nicht Rechenleistung.
  - macOS: Die Metal-Fläche und der Software-Weg von Qt 6.8 bekommen denselben Farbraum vom Fenster (`qnsview_drawing.mm`, `qcocoabackingstore.mm`), die Key-Farbe wird also gleich behandelt.
- **Verworfen:**
  - `QOpenGLWidget` mit QPainter: abweichende Bildpunkte, OpenGL auf macOS veraltet, auf alten Windows-Laptops vom Treiber abhängig.
  - `QRhiWidget`: Es verlangt im sichtbaren Fenster ein neues natives Fenster und meldet ein verlorenes Gerät oder eine fehlgeschlagene Swapchain nicht. Mit eigener Swapchain ist jedes Bild einzeln prüfbar.
  - Eigenes Zeichnen auf der Grafikkarte (Flächen, Schrift als Textur): zweite Zeichenlogik, und Schriftkanten wären durch andere Rundung nicht gleich.
- **Folgen:**
  - Die Grafikkarte entlastet den Prozessor nicht. In 3840×2160 lassen beide Wege Bilder aus, weil das Zeichnen großer Schrift dort im Mittel über 16 ms dauert.
  - QRhi steht in privaten Qt-Headern ohne Zusage zur Binärschnittstelle (`docs/bauen.md`).
  - Software-Treiber (llvmpipe, Microsoft Basic Render Driver) gelten als „keine Grafikkarte“.

### ADR-25: Videosignale mit Alphakanal über einen eigenen Bildgeber

- **Status:** angenommen 2026-12-24.
- **Zusammenhang:** Fernsehproduktionen nehmen Grafik als Key und Fill über SDI oder als NDI mit Alphakanal an, mit festem Bildtakt. Ein Bildschirmausgang kann beides nicht.
- **Entscheidung:** `app/videosignal.*` erzeugt Bilder fester Größe in einem eigenen Programmfaden und rechnet jedes auf seinen Zeitpunkt (Bildnummer mal Bilddauer). Dahinter liegen austauschbare Senken: NDI, DeckLink/UltraStudio, zwei Bildschirme. Gezeichnet wird mit demselben Code wie im Fenster, in Streifen auf mehreren Kernen. Die DeckLink-Schnittstelle (freie Lizenz, `src/extern/decklink`) und die NDI-Laufzeit werden zur Laufzeit geladen.
- **Folgen:** Kein Pflichtbestandteil kommt dazu, ohne Treiber fehlt nur der jeweilige Weg. Bildpunkte sind nur ganz deckend oder ganz durchsichtig; damit ist die Art des Alphas gleichgültig, weiche Schatten und halbdurchsichtige Flächen scheiden aus. Zeichenfunktionen und ihre Zwischenspeicher müssen aus mehreren Fäden benutzbar bleiben.
- **Nachtrag 2026-12-29:** Weitere Senke OMT (Open Media Transport, `app/videoomt.cpp`), das freie Gegenstück zu NDI. `libomt` und `libvmx` (MIT) werden wie die NDI-Laufzeit erst zur Laufzeit geladen, liegen den Paketen aber bei. `paket/omt` baut sie aus festen Commits, weil es für Linux keine fertigen gibt; `libvmx` bekommt AVX2 nur in der Datei, die es zur Laufzeit wählt, die amtlichen Schalter ließen das Programm auf Prozessoren ohne AVX2 abstürzen. Ohne Empfänger geht kein Bild an `libomt`, weil sie sonst trotzdem komprimiert. Unter Linux prüft das Programm vorher Avahi: Ohne den Dienst bricht `libavahi-client` den ganzen Prozess ab.
- **Verworfen:** NDI-Laufzeit mitliefern (Lizenzbedingungen), Key und Fill allein über zwei HDMI-Ausgänge (nicht bildgenau; nur als Behelf angeboten).

### ADR-26: EUPL 1.2, Verbandsanbindung mit Lizenzschlüssel

- **Status:** angenommen 2026-12-24. Lizenztext liegt bei, Lizenzprüfung ist gebaut (ADR-28). Geändert 2026-12-25: Herunterladen ist frei, nur der Versand braucht eine Lizenz; für ESV und WDSF gebaut.
- **Kontext:** Das Programm soll Open Source sein und trotzdem Einnahmen ermöglichen. Breitensport und freie Turniere brauchen keine Verbindung zu einem Verband, Verbandsturniere schon.
- **Entscheidung:**
  - Der gesamte Quelltext steht unter der EUPL 1.2, auch Verbandsanbindung und Lizenzprüfung. Es gibt kein getrenntes Zusatzprogramm.
  - Der Versand (ESV, WDSF-API) ist in den offiziellen Paketen nur mit gültigem Lizenzschlüssel freigeschaltet. Alles andere läuft ohne Schlüssel, auch der Abruf und das Erzeugen der ESV-Ergebnisdatei. So lässt sich das Programm mit den eigenen Turnierdaten ausprobieren.
  - Der Lizenzschlüssel ist eine signierte Angabe (Inhaber, Umfang, Ablauf). Das Programm enthält nur den öffentlichen Schlüssel und prüft ohne Internet.
  - Der ESV-Kennschlüssel des Programms kommt erst beim Bau der offiziellen Pakete aus den Geheimnissen der Bauumgebung hinein. Er steht nie im Repository oder in Bauprotokollen. Ein selbst gebautes Programm hat keinen. Gebaut 2026-12-29: `TANZTURNIER_ESV_TOKEN`, `cmake/Baugeheimnis.cmake`, `src/esv/esvtoken.*`; verdeckt abgelegt, damit er nicht im Klartext in der Programmdatei steht.
  - Support gibt es nur mit gültiger Lizenz.
- **Folgen:**
  - Die Sperre lässt sich im Quelltext entfernen und der Kennschlüssel aus einem Paket auslesen. Das ist bewusst in Kauf genommen. Offen, mit der ESV zu klären: ob ein eingebauter Kennschlüssel zulässig ist und wie er bei Missbrauch getauscht wird.
  - Eine abgelaufene Lizenz darf ein laufendes Turnier nicht blockieren: Sie sperrt nur den Versand, nie Wertung oder Ergebnis.
  - Qt HTTP Server steht nur unter GPL 3 oder kommerzieller Lizenz und ist deshalb ersetzt (ADR-27).

### ADR-27: Eigene HTTP-Schicht statt Qt HTTP Server

- **Status:** angenommen 2026-12-24, gebaut.
- **Kontext:** Qt HTTP Server gibt es nur unter GPL 3 oder kommerzieller Lizenz. Ausgelieferte Pakete müssten damit insgesamt die GPL 3 erfüllen, was sich mit einem eingebauten Kennschlüssel (ADR-26) schlecht verträgt. Gebraucht werden nur feste Routen, JSON und eingebettete Dateien im Hallennetz.
- **Entscheidung:** Modul `src/http` nur auf Qt Network (LGPL 3). Es kann HTTP/1.0 und 1.1 mit offenen Verbindungen, `Content-Length` und `Expect: 100-continue`. WebSocket bleibt bei `QWebSocketServer` auf Port + 1.
- **Verworfen:** cpp-httplib (eigene Fäden, die Handler greifen aber ohne Sperren im Hauptfaden auf die Veranstaltung zu), CivetWeb (zusätzliche C-Bibliothek, ebenfalls eigene Fäden), Mongoose (GPL 2 oder kommerziell).
- **Folgen:**
  - Fehlerhafte Anfragen behandelt jetzt unser Code. Unklares wird abgelehnt statt gedeutet: widersprüchliche Längen, einzelne LF, Fortsetzungszeilen (400), `Transfer-Encoding` (501). Grenzen stehen in `HttpGrenzen`: 16 KiB Kopf, 1 MiB Rumpf, 20 s je Anfrage, 60 s Leerlauf, 512 Verbindungen insgesamt und 256 je Adresse.
  - Kein TLS, kein Chunked-Empfang, kein HTTP/2. Wer den Server ins Internet stellen will, braucht einen Proxy davor; vorgesehen ist das nicht.
  - Handler dürfen eine Ereignisschleife öffnen und dabei den Server schließen oder löschen (`tst_http`).

### ADR-28: Kurze Lizenzschlüssel mit eingebautem Geheimnis, Prüfung ohne Internet

- **Status:** angenommen 2026-12-24, gebaut. Das Modul DTV gibt den Versand an die ESV frei (`EsvDialog::sende`), das Modul WDSF das Hochladen zur WDSF.
- **Kontext:** Lizenzen gelten für einen Namen oder Verein, haben eine freie Laufzeit und schalten einzelne Module frei (DTV, WDSF, weitere). In Hallen fehlt oft das Internet. Der Schlüssel soll abtippbar sein (höchstens 32 Zeichen), der Name wird getrennt eingetragen.
- **Entscheidung:**
  - 25 Zeichen Crockford-Base32 in Fünfergruppen (29 mit Strichen). Darin: Fassung, Module (10 Bit), Beginn und Laufzeit in Tagen, 78 Bit HMAC-SHA-256 über Angaben und Namen, CRC-5 gegen Tippfehler. Die Angaben sind mit dem Geheimnis überdeckt.
  - Das Geheimnis (32 Byte) kommt beim Bau aus der Umgebungsvariable `TANZTURNIER_LIZENZ_GEHEIMNIS`, bei GitHub aus einem Secret. Beim Aussteller liegt es mit Kennwort verschlüsselt (AES-256-GCM, PBKDF2 600 000 Runden).
  - Namen werden ohne Groß-/Kleinschreibung, Leer- und Satzzeichen verglichen.
  - Maßgeblich ist der Tag des Turniers. Ergebnisse eines Turniers aus der Laufzeit lassen sich auch danach noch melden.
- **Verworfen:**
  - Ed25519-Unterschrift: sicherer, weil das Programm nur den öffentlichen Schlüssel enthält, aber die Unterschrift allein braucht 86 Zeichen.
  - Prüfung beim Hersteller über das Internet.
- **Folgen:**
  - Wer das Geheimnis aus einem Paket ausliest, kann beliebige Lizenzen erzeugen. Das ist der Preis für die Kürze; hingenommen wie das Umgehen durch Ändern des Quelltexts (ADR-26). Bei Missbrauch: neues Geheimnis, neue Pakete, Kunden bekommen neue Schlüssel.
  - Eine ausgestellte Lizenz lässt sich nicht zurückrufen, sie läuft nur ab.
  - 78 Bit Prüfwert: Raten ist aussichtslos.
  - Beginn 2026 bis 2115, Laufzeit bis 89 Jahre oder unbefristet; 10 Module.
  - Das Programm kann mehrere Geheimnisse kennen, alte Lizenzen gelten nach einem Wechsel weiter.

### ADR-29: Videovorlagen aus Stil, Baustein und freien Elementen

- **Status:** angenommen 2026-12-24, gebaut. Auf einem Bildmischer mit halbdurchsichtigen Einblendungen noch nicht geprüft.
- **Kontext:** Das Aussehen der Einblendungen war fest im Zeichencode. Veranstalter wollen eigene Farben, Schriften, Grafiken und Anordnungen, als Datei weitergeben und je Veranstaltung wählen. Was in einer Einblendung steht und wann sie gesperrt ist, soll beim Programm bleiben. Die mitgelieferten Einblendungen enthalten Logik, die sich als reine Daten schlecht beschreiben lässt: Spalten, deren Zahl vom Turnier abhängt, Namen in mehreren Fassungen, Kanten auf ganzen Bildpunkten in jeder Auflösung.
- **Entscheidung:**
  - Eine Vorlage (`app/videovorlage.*`) besteht aus einem Stil (Farben, Schrift, Logo) und je Einblendung höchstens einem Layout. Ein Layout ist eine Liste von Elementen im Raster 1920×1080: Fläche, Text mit Platzhaltern, Bild, Flagge, Logo und der Baustein.
  - Der Baustein ist die mitgelieferte Zeichnung einer Einblendung, gezeichnet in ein frei wählbares Feld. Ohne Layout, und mit dem Baustein in voller Größe, entsteht dasselbe Bild wie bisher, Bildpunkt für Bildpunkt; `--video-vorlagen` prüft das. Ein Layout ohne Baustein besteht nur aus eigenen Elementen.
  - Jedes Element hat einen Auftritt aus Stützpunkten (Zeit, Versatz, Deckkraft, sichtbarer Anteil, Kurve). Aufwischen, Hereinschieben und Einblenden sind vorbelegte Stützpunkte; der Abgang ist der Auftritt rückwärts.
  - Die Vorlage reist mit der Szene (`Videoszene::vorlage`). Eine geänderte Vorlage geht dadurch erst mit dem nächsten gesendeten Bild hinaus, und Vorschau und Sendung können verschiedene Vorlagen zeigen.
  - Gespeichert wird in der Veranstaltung (`Veranstaltung::videovorlagen`, `videovorlage`; im Kern nur als Text, ohne Qt Gui) und zum Weitergeben als `*.tzvideo`: JSON mit eingebetteten Bildern und Schriften, `docs/videovorlagen.md`.
  - Die Grafiksätze von DTV und WDSF liegen im Programm (`app/videosaetze.*`, `assets/videosaetze`), die Veranstaltung nennt nur ihre Kennung (Präfix `satz:`). Ein Turnier kann eine eigene Vorlage haben (`Turnier::videovorlage`); das Programm schlägt nach Verband und Turnierform eine vor, wählt sie aber nie selbst. Ergänzt 2026-12-29.
  - Ob eine Einblendung den Alphakanal braucht, entscheidet das gezeichnete Bild (`videoBrauchtAlpha`), nicht eine Regel über Elemente. Editor und Steuerfenster weisen darauf hin; verhindert wird nichts.
  - NDI bekommt unvormultipliziertes Alpha, umgerechnet nur für Bilder mit halbdurchsichtigen Punkten.
  - Wechselt der Inhalt einer stehenden Einblendung, entscheidet jedes Stück eines Elements für sich (eine Zeile, ein Element mit Bedingung): Was es vorher und nachher gibt, bleibt stehen und rollt den Text, was neu ist, tritt mit seiner Bewegung auf, was wegfällt, läuft sie rückwärts.
  - Auf einen laufenden Aufbau aus eigenen Elementen wartet die nächste Einblendung höchstens eine Sekunde. Danach wird der Auftritt an seinem Stand abgelöst (`Videoablauf::staende`, `Videostand` in `zeichneVideouebergang`, je ein Stand für Einblendung, Tafel und kleine Uhr): Er geht von dort ab oder läuft, wenn nur der Inhalt wechselt, mit dem neuen Text zu Ende. Der Auslieferungszustand bleibt davon unberührt.
  - Die stehende Tafel und die kleine Uhr am Rand sind keine Einblendungen (`Videobild`), bekommen aber unter eigenen Schlüsseln (`kRandTafel`, `kRandUhr`) ein Layout aus Elementen. Gezeichnet wird es über eine Hilfsszene (`randszene`), sodass Auftritt, Abgang und Textwechsel denselben Code nutzen.
  - Entschlüsselte Bilder liegen in einem begrenzten Speicher (256 MiB); was verdrängt ist, entsteht aus der Vorlage der Szene neu.
- **Verworfen:**
  - Alle Einblendungen als reine Daten, ohne Baustein: Tabellen mit Zahlenspalten, Kiss and Cry und das Kürzen der Namen wären entweder verloren gegangen oder als zweite, schwächere Fassung neu entstanden.
  - HTML und CSS als Vorlagensprache (wie bei Browser-Quellen in OBS): bräuchte Qt WebEngine im Paket und hätte den festen Bildtakt des Bildgebers aufgegeben.
  - Die Grafiksätze der Verbände beim Wählen in die Veranstaltung kopieren: Jeder Satz wiegt bis zu 3 MB und ginge im Mehrplatzbetrieb mit jeder Änderung am Kopf der Veranstaltung an alle Plätze.
  - Vorlagen nur als Dateien neben dem Programm: Im Mehrplatzbetrieb hätte jeder Platz sie einzeln gebraucht.
- **Folgen:**
  - Der Baustein lässt sich nur als Ganzes verschieben und verkleinern. Wer seine Teile einzeln setzen will, baut die Einblendung aus Elementen. Tabellen mit Zahlenspalten gehen dabei über einen Text, der nur `{werte}` oder `{spalten}` enthält und sein Feld in gleich breite Spalten teilt; die Breite des Namens richtet sich anders als im Baustein nicht nach der Spaltenzahl.
  - Mit Vorlagen kann halbdurchsichtiges Bild entstehen. Die Aussage „jeder Bildpunkt deckt ganz oder gar nicht“ gilt nur noch für den Auslieferungszustand.
  - Bilder und Schriften vergrößern die Veranstaltungsdatei und jede Übertragung im Mehrplatzbetrieb.
  - Neue Platzhalter und Elementarten lassen sich ergänzen, ohne `format` zu erhöhen, solange ältere Fassungen sie überlesen dürfen.

### ADR-30: Updates über einen eigenen Server mit unterschriebenem Verzeichnis

- **Status:** angenommen 2026-12-25 (Nutzerauftrag), gebaut. Unter macOS mit echtem Paket geprüft, unter Windows nicht.
- **Kontext:** Das Programm soll beim Start und auf Wunsch nach neuen Versionen suchen, sie nach Rückfrage installieren und neu starten. Der Server trägt viele andere Seiten, und unter Windows läuft der Installer mit Administratorrechten: Wer den Server übernimmt, dürfte damit nicht jeden Turnierrechner übernehmen.
- **Entscheidung:**
  - Je System ein Verzeichnis `aktuell.json` mit Version, Dateiname, Größe und SHA-256, unterschrieben mit Ed25519. Der private Schlüssel liegt nur auf den Baurechnern (`.env`) und als Secret bei GitHub.
  - Dateinamen gelten nur neben dem Verzeichnis, das System steht mit unter der Unterschrift, angeboten wird nur eine höhere Version.
  - Die Paketskripte laden hoch und geben zugleich frei, sobald FTP-Daten in `.env` stehen (Nutzerauftrag).
  - **Ergänzt 2026-12-26 (Nutzerauftrag):** Jeder Push auf `main` baut in GitHub Actions alle Systeme und gibt sie gemeinsam frei, aber erst, wenn alle Tests grün sind. Sonst hätte eine Veranstaltung mit gemischten Systemen Rechner ohne passende Version (ADR-34).
  - Installiert wird nur ohne offene Veranstaltung. **Annahme:** Am Turniertag ist ein gleichbleibender Stand auf allen Rechnern wichtiger als die neueste Version.
- **Verworfen:** Sparkle und WinSparkle (zwei fremde Bibliotheken mit zwei Oberflächen), Qt Installer Framework (ersetzt DMG und NSIS), unbemerktes Installieren.
- **Folgen:**
  - Geht der Schlüssel verloren, müssen alle Anwender einmal von Hand neu installieren.
  - Jeder Push auf `main` und jeder Paketbau mit FTP-Daten erreicht alle Anwender. Unfertiges gehört auf einen Branch. Probebauten brauchen `TANZTURNIER_HOCHLADEN=0`.
  - Der Offline-Betrieb bleibt: Ohne Internet startet das Programm ohne Meldung und ohne Verzögerung.

### ADR-31: Digi-App findet Turnierrechner per DNS-SD und hält zu allen eine TLS-Verbindung

- **Status:** angenommen 2026-12-25 (mit dem Nutzer abgestimmt), gebaut. Geprüft mit zwei Testservern, iOS-Simulator und Android-Emulator; auf echten Geräten nicht.
- **Kontext:** Mehrere Turnierrechner in mehreren Sälen, Geräte wechseln zwischen ihnen. QR-Scan und Adresseingabe je Rechner sind am Turniertag zu umständlich. iOS erlaubt eigenes Multicast nur mit Sonderberechtigung von Apple, Bonjour dagegen ohne.
- **Entscheidung:**
  - Suche per Bonjour/DNS-SD. Der Rechner antwortet mit eigenem kleinem mDNS-Teil (`digisuche.*`), nichts wird zusätzlich installiert.
  - Je Rechner ein WebSocket über TLS; der Rechner meldet von sich aus. Die Wertungsmaske blieb zunächst `/digi` in der WebView; das ersetzt ADR-32. Der Browserweg bleibt.
  - PINs bleiben am Rechner. Die App fragt alle Rechner, der zuständige gibt einen Schein aus.
  - Die Regeln (Bindung, PIN-Frage, Startseite) stehen in beiden Apps in einer Klasse ohne Oberfläche und Netz (`Zentrale.kt`, `Zentrale.swift`) mit gleichen Testfällen.
  - Feste Ports (HTTP-Port + 100), weil die Seite Ungesendetes je Adresse und Port speichert.
- **Annahmen:** Rückkehr zur Startseite 10 s nach der Quittung oder mit „Fertig“. Wer einen Wertungsrichter zuordnet, bindet das Digi mit. Ein gebundenes Digi meldet seinen Zustand weiter allen Rechnern, nimmt Turniere und PINs aber nur vom eigenen.
- **Verworfen:** Suchformat des Mehrplatzbetriebs (UDP 47800; iOS bräuchte die Sonderberechtigung), PIN-Listen auf den Geräten, Bonjour-Dienst des Betriebssystems (unter Windows nachzuinstallieren).
- **Folgen:**
  - Der Rechner braucht UDP 5353 und zwei weitere TCP-Ports; die Firewall muss sie zulassen (unter Windows nicht geprüft).
  - WLANs, die Multicast filtern oder Geräte voneinander trennen, verhindern die Suche. Ausweg: Adresse im Menü der Turnierleitung.
  - Neu in der Android-App: OkHttp (Apache 2.0) statt der QR-Bibliothek.

### ADR-32: Wertungsmaske in der App statt in der WebView

- **Status:** angenommen 2026-12-25 (Nutzervorgabe). Android gebaut. iOS geschrieben, in Xcode noch nicht gebaut: Regeln und Ablauf sind unter Linux getestet, Maske und Hülle dort nur gegen nachgebaute Apple-Schnittstellen.
- **Kontext:** Nach einem Neustart der App brauchte die Webseite den Turnierrechner, sonst blieb der Bildschirm leer. Auf Geräten ohne Google-Konto veraltet die WebView, und ihr Speicher hängt an Adresse und Port.
- **Entscheidung:**
  - Die ganze Oberfläche steckt in der App, vom Turnierrechner kommen nur Daten über `/api/digi/v1`. Einen Rückfall auf `/digi` gibt es in der App nicht: Zwei Speicher für dieselbe Wertung wären die größere Gefahr.
  - Regeln (`Regeln.kt`, `Regeln.swift`) und Ablauf (`Wertung.kt`, `Wertung.swift`) stehen je in einer Klasse ohne Netz und Oberfläche. Die Testfälle liegen als JSON in `tests/` und gelten für alle Fassungen, die Texte in `mobil/gemeinsam/wertung.json`.
  - Jede Eingabe geht zuerst in eine Datei, getrennt nach Fingerabdruck, Veranstaltung, Wertungsrichter und Freigabe. Auch Auftrag und Sitzung werden gespeichert.
  - Ungesendetes aus dem Speicher der alten WebView übernimmt die App beim ersten Öffnen desselben Rechners.
  - iOS stellt die Anfragen über das Network-Framework statt über `URLSession`: gleiche Prüfung des Fingerabdrucks wie beim WebSocket, keine ATS-Ausnahme.
  - Die App vergleicht `version`. Der Rechner nennt seine Fassung auch unter fremden Pfaden (404 `version`).
- **Verworfen:** WebView als Rückfall, Seite in der App mitliefern (gleiche Abhängigkeit von der WebView), Oberfläche mit einem Baukasten für beide Systeme (neue große Abhängigkeit für wenige Ansichten).
- **Folgen:**
  - Neue Rundenarten brauchen eine neue App. Bis dahin sperrt die alte sie mit einem Hinweis.
  - Verhalten wird an drei Stellen gepflegt, in `digi.js`, Kotlin und Swift; die gemeinsamen Testfälle halten sie zusammen.
  - Keine neue Bibliothek.

### ADR-33: Rechner teilen Update-Pakete im lokalen Netz

- **Status:** angenommen 2026-12-26 (Nutzerauftrag), gebaut. In Tests geprüft, mit mehreren echten Rechnern nicht.
- **Kontext:** Auf Großveranstaltungen hängen viele Rechner an einer schwachen Internetleitung. Nach einer neuen Version lud bisher jeder dasselbe Paket.
- **Entscheidung:**
  - Alle Rechner sind gleichberechtigt: Jeder hebt geprüfte Pakete auf, meldet sie per Rundruf und liefert sie über HTTP aus. Aktuelle Rechner legen im Hintergrund die Pakete aller Systeme auf Vorrat (Nutzerauftrag).
  - Vertraut wird nur dem unterschriebenen Verzeichnis aus ADR-30, nie dem Nachbarn. Deshalb braucht es weder Kopplung noch TLS.
  - Vor jedem Download aus dem Internet melden sich die Rechner an, die kleinste Kennung lädt. Ohne diese Absprache lüden alle, die gleichzeitig starten, doch jeder für sich.
  - Der Server bleibt die erste Auskunft über die neueste Version, Nachbarn zählen nur ohne Internet. So hält kein Rechner im Netz andere auf einem alten Stand fest.
  - Eigener Port und eigenes Format neben dem Mehrplatzbetrieb: Updates gehen auch zwischen Rechnern verschiedener Veranstaltungen und verschiedener Protokollversionen. Gemeinsam ist nur das Senden (`netz/rundruf`).
  - Ausgeliefert wird in einem eigenen Faden mit niedriger Priorität und eigenem kleinem Server: `src/http` liefert nur fertige Antworten aus dem Speicher.
- **Verworfen:** ein von Hand bestimmter Spiegelserver (muss jemand einrichten, fällt mit einem Rechner aus), Verteilung in Teilstücken wie bei BitTorrent (im LAN ohne Gewinn).
- **Folgen:**
  - Ein Rechner allein lädt je Version alle Pakete statt einem. Abschaltbar im Menü, nicht bei getakteter Verbindung.
  - Ein weiterer UDP- und TCP-Port; die Firewall muss sie zulassen, sonst lädt der Rechner wie bisher aus dem Internet.

### ADR-34: Der Hauptrechner gibt die Programmversion vor

- **Status:** angenommen 2026-12-26 (Nutzerauftrag), gebaut. In Tests und mit zwei Programmen auf einem Linux-Rechner geprüft, auf Windows und macOS nicht.
- **Kontext:** Eine Veranstaltung läuft vielleicht bewusst auf einer älteren Version. Kommt ein aktueller Rechner dazu, arbeiten zwei Stände an denselben Daten. Umgekehrt soll eine Korrektur über Nacht auf alle Rechner kommen.
- **Entscheidung:**
  - Der Hauptrechner teilt seine Version bei der Verbindung mit. Weicht der Arbeitsplatz ab, installiert er nach Rückfrage genau diese Version, auch eine ältere, und verbindet sich wieder.
  - Kommt der Hauptrechner mit anderer Version zurück und ist der Arbeitsplatz frei, geht es nach 60 Sekunden ohne Rückfrage los. Das ist die einzige Ausnahme von ADR-30 („nie während einer Veranstaltung“): Ein Arbeitsplatz hält keine eigenen Daten.
  - „Später“ bleibt möglich, solange sich die Versionen verstehen. Ein Rechner, der am Turniertag nicht installieren kann, soll arbeiten können.
  - Der Download-Server behält je Version ein unterschriebenes Verzeichnis. Die Ablage aus ADR-33 behält neben der neuesten die installierte Version.
  - Rückwärts geht es höchstens bis zum ersten Stand, der Vorgaben kennt. Sonst fände ein Rechner nicht zurück, und alte Fehler ließen sich gezielt zurückholen.
- **Verworfen:** Arbeitsplätze mit anderer Version aussperren (ein Rechner fällt aus, obwohl er arbeiten könnte), eine eigene Einstellung für die Version (der Hauptrechner benutzt sie ja schon), Paket über die Mehrplatzverbindung schicken (ADR-33 kann das bereits).
- **Folgen:**
  - Der Anfang der Anmeldung (`herausforderung`) ist über Protokollversionen hinweg festgelegt (`mehrplatz.md` 5.1a).
  - Windows braucht je Installation eine Bestätigung am Rechner, Linux eine Installation von Hand.

### ADR-35: Ein Unterordner je Veranstaltung

- **Kontext:** Datei, Digi-Zustand, Protokoll und Sicherungen lagen für alle Veranstaltungen nebeneinander, bis zu fünf Einträge je Veranstaltung. Der Ordner wurde unübersichtlich (Nutzerauftrag).
- **Entscheidung:**
  - `<Ordner>/<name>/<name>.json`, Begleitdateien daneben. Die Dateinamen bleiben, damit eine einzeln weitergegebene Datei erkennbar ist und die Sicherungen im zweiten Ziel getrennt bleiben.
  - Die Auswahl ordnet vorhandene Dateien von selbst ein, nur wenn keine Veranstaltung geöffnet ist. Verschoben wird nur, was sich als Veranstaltung lesen lässt, samt allen Dateien mit gleichem Namen vor dem Punkt, durch reines Umbenennen.
  - Je Veranstaltung ganz oder gar nicht: Scheitert ein Schritt, geht alles zurück. Die Veranstaltungsdatei zieht zuletzt um, nach einem Absturz macht der nächste Aufruf weiter. Liegt am Ziel schon eine Datei, bleibt alles, wo es ist.
  - Einzeln liegende Dateien bleiben lesbar und öffenbar.
- **Folgen:**
  - Programmstände vor 2026-12-26 sehen eingeordnete Veranstaltungen nicht in ihrer Auswahl; „Öffnen …“ findet sie im Unterordner.
  - Was in den letzten 10 Minuten beschrieben wurde, bleibt bis zum nächsten Anzeigen der Auswahl liegen, weil ein zweites Programm es offen haben kann. Steht es dort länger unverändert offen, wird es doch eingeordnet; dann legt das zweite Programm beim Speichern wieder eine Datei am alten Ort an. Sie wird nicht überschrieben, sondern erscheint als zweiter Eintrag.
  - „In den Papierkorb“ nimmt den ganzen Unterordner mit, auch darin abgelegte Ausdrucke; die Rückfrage nennt das. Liegt eine weitere Veranstaltung darin, gehen nur die eigenen Dateien.
  - Der Selbsttest arbeitet über `TANZTURNIER_VERANSTALTUNGEN` in einem Wegwerfordner.

### ADR-36: Fehlerberichte mit eigenem Flugschreiber und Wächterprozess

- **Kontext:** Beim Turnier sitzen Laien am Rechner, der Entwickler ist nicht da. „Es ging nicht“ am Telefon reicht für keine Fehlersuche, und viele Fehler liegen zwischen mehreren Geräten (Nutzerauftrag 2026-12-27).
- **Entscheidung:**
  - Das Programm zeichnet immer auf und braucht dafür keine Einstellung. Beschrieben wird ein Fehler mit einem Satz, den Rest sammelt das Programm, auch von den verbundenen Rechnern und Digis. Am Telefon genügt eine kurze Nummer.
  - Abstürze und Hänger meldet ein zweiter Prozess, dasselbe Programm mit `--waechter`. Im abgestürzten Prozess selbst ist nichts mehr verlässlich, dort entsteht nur der Stapel. Hält das System das ganze Programm an oder drosselt es, ist das kein Hänger (2026-12-30). Ebenso, wenn dem Wächter selbst Rechenzeit fehlte und das Programm danach weiterläuft (2027-01-01).
  - Berichte werden auf dem Rechner mit einem öffentlichen Schlüssel verschlossen. Damit dürfen sie über fremde Rechner, WLANs, USB-Sticks und einen einfachen Webserver gehen. Ohne hinterlegten Schlüssel sendet das Programm nichts.
  - Der Empfänger ist eine PHP-Datei ohne Datenbank auf dem vorhandenen Server.
- **Folgen:**
  - Je Programmlauf läuft ein zweiter, untätiger Prozess mit.
  - Geht der private Schlüssel verloren, sind alle Berichte unlesbar.
  - Symbole für den Stapel müssen je Version aufgehoben werden; die CI tut das 90 Tage lang.
- **Verworfen:** Sentry und ähnliche Dienste (Daten bei Dritten, Einbindung groß, keine Protokolle anderer Geräte), Crashpad oder Breakpad (weiterer Fremdbestandteil je System; der Stapel vom System genügt), eingebaute Fernwartung (Vermittlungsserver und Angriffsfläche; fertige Programme können es besser), Rückfrage vor jedem Absturzbericht (Nutzerentscheidung: automatisch, abschaltbar).

### ADR-37: KI-Assistent über einen eingebauten MCP-Server, der nur vorschlägt

- **Status:** Angenommen 2026-12-27 (Nutzerentscheidung). Stufe 1 bis 3 gebaut.
- **Kontext:** Ein KI-Assistent soll bei Konfiguration, Diagnose und Vorbereitung helfen (Nutzerauftrag 2026-12-27). In der Veranstaltung stehen Personendaten, auch von Kindern, und Ergebnisse, an denen die DTV-Zertifizierung hängt. Am Rechner sitzen Laien. Das Programm muss ohne Internet und ohne Assistenten arbeiten wie bisher.
- **Grundlage:** MCP-Fassung 2026-07-28, in der offiziellen Dokumentation nachgelesen am 2026-12-27. Sie ist zustandslos: kein `initialize`, jede Anfrage nennt ihre Fassung in `_meta`, `server/discover` ist Pflicht, Änderungen der Werkzeugliste gehen nur an Abonnenten von `subscriptions/listen`. Ältere Clients (bis 2025-11-25) beginnen weiter mit `initialize`.

**Transport und Anbindung**

```mermaid
flowchart LR
    KI["KI-Programm<br/>(z. B. Claude Desktop)"]
    BR["tanzturnier --assistent<br/>zweiter Prozess ohne Fenster"]
    APP["laufendes Tanzturnier<br/>Rechte, Werkzeuge, Vorschläge"]
    M["Mensch am Rechner"]
    KI <-->|"stdio, eine JSON-RPC-Nachricht je Zeile"| BR
    BR <-->|"lokaler Sockel, nur dieses Benutzerkonto"| APP
    APP -->|"zeigt Unterschied"| M
    M -->|"übernimmt oder verwirft"| APP
```

- Das KI-Programm startet `tanzturnier --assistent`, dasselbe Programm wie beim Wächter (ADR-36). Dieser Prozess öffnet keine Datei und rechnet nichts, er reicht Nachrichten durch einen `QLocalSocket` an das laufende Programm (benannte Pipe unter Windows, Unix-Sockel sonst, `UserAccessOption`, keine Verbindung von anderen Rechnern). Einen Netzwerkport gibt es nicht. Die Rahmung auf dem Sockel ist dieselbe wie auf stdio.
- Das Protokoll liegt in einer neuen Bibliothek `src/assistent` (Qt Core, Network), die beide Seiten nutzen. Sie bedient 2026-07-28 und, für ältere Clients, `initialize` mit 2025-11-25 und 2025-06-18. Andere Fassungen lehnt sie mit `-32022` und der Liste der unterstützten ab. Angeboten werden nur Werkzeuge, keine Ressourcen, keine Prompts, keine Rückfragen an das Modell.
- Die Werkzeuge selbst liegen in `src/app/assistent*` und rufen die vorhandenen Funktionen auf (`vorlageAusJson`, `vorlagenmaengel`, `weiterHindernis`, `pruefePlanregeln`, `planeTurnierEin` …). Fehlt eine Prüfung, kommt sie in den gemeinsamen Code und gilt dann auch in der Oberfläche.
- Läuft das Programm nicht oder ist der Assistent aus, antwortet der zweite Prozess selbst. Dann gibt es genau ein Werkzeug, `tanzturnier_status`, mit dem Satz, was zu tun ist. Wird etwas freigeschaltet, geht `notifications/tools/list_changed` hinaus; wertet ein KI-Programm das nicht aus, hilft sein Neustart, und das sagt der Einrichtungsdialog.
- Grenzen: 1 MiB je Nachricht, 60 Aufrufe je Minute, ein Client zugleich, Vorschaubilder höchstens 1280×720. Bricht die Verbindung ab, bleibt ein fertig angelegter Vorschlag stehen, ein halber entsteht nie.

**Rechte**

- Aus ab Werk und je Rechner eingestellt, nicht in der Veranstaltungsdatei: Eine fremde Datei darf nichts freischalten. Ist er aus, gibt es keinen Sockel, keinen Zeitgeber und keinen Prozess.
- Eine neue Verbindung fragt am Bildschirm nach („Ein KI-Programm möchte sich verbinden“) und gilt bis zum Beenden des Programms oder bis „Trennen“. Der Name, den das KI-Programm nennt, ist unbelegt und wird so angezeigt. Vor anderer Software im selben Benutzerkonto schützt das nur begrenzt; die könnte die Veranstaltungsdatei aber ohnehin lesen.
- Je Bereich (Videoeinblendungen, Hilfe und Diagnose, Vorbereitung) eine Stufe: aus, lesen, vorschlagen, ändern. Höhere Stufen schließen niedrigere ein. Werkzeuge ohne Freigabe fehlen in der Liste, ihr Aufruf ergibt denselben Fehler wie ein unbekannter Name.
- „Ändern“ ist im Rechtemodell vorgesehen, aber kein Werkzeug der Stufen 1 bis 3 braucht es. Die Oberfläche bietet je Bereich nur an, wofür es Werkzeuge gibt.
- Eine Anzeige in der Statuszeile zeigt, ob ein Assistent verbunden ist; ein Klick trennt.
- An einem Arbeitsplatz „nur Ansicht“ gibt es nur Lesen.

**Was der Assistent nie kann**

- Wertungen, Auslosung, Runden, Stichrunden, Ergebnisse, Meldungen, Personen, Rollen und vorhandene Vermerke sind fest gesperrt, ohne Einstellung. Drei Schichten:
  1. Es gibt keine Werkzeuge dafür. Ein Vorschlag ist ein eigener Typ, der nur die erlaubten Felder hat, nie eine `Veranstaltung`.
  2. Werkzeuge bekommen die Veranstaltung nur als `const`. Schreiben kann eine einzige Funktion, und die ruft nur der Knopf „Übernehmen“ auf.
  3. Diese Funktion arbeitet auf einer Kopie und vergleicht deren JSON mit dem Stand davor. Weicht etwas außerhalb der Erlaubnisliste des Bereichs ab, wird die Kopie verworfen. Neue Felder des Modells sind damit von selbst gesperrt.
- Ebenso wenig: senden, drucken, hochladen, veröffentlichen, freigeben, Dateien auf dem Rechner lesen oder schreiben, Regelwerke ändern, Einstellungen oder die eigenen Rechte ändern.

**Vorschlag, Übernahme, Rücknahme**

- Vorschläge liegen in `<name>.assistent` neben der Veranstaltungsdatei (Regeln wie ADR-35) und überstehen einen Neustart. Höchstens 20 offene.
- Das Fenster „Vorschläge“ zeigt den Unterschied: bei Videovorlagen Bild vorher und nachher je Einblendung und die geänderten Angaben, bei der Vorbereitung eine Liste der neuen Turniere und Planpositionen mit Verstößen und offenen Fragen. Knöpfe: „Übernehmen“, „Verwerfen“, bei Vorlagen auch „Im Editor öffnen“.
- Geprüft wird beim Übernehmen noch einmal gegen den dann geltenden Stand. Hat der sich so geändert, dass der Vorschlag nicht mehr passt, wird er nicht übernommen und der Grund genannt.
- „Rückgängig“ nimmt genau das Übernommene zurück, solange es seither niemand verändert hat; sonst nennt es, was dagegen spricht.
- Protokoll: neues Feld `assistentProtokoll` in der Veranstaltungsdatei (additiv, Formatversion bleibt 3) mit Zeit, Bereich, was übernommen oder zurückgenommen wurde und dem Kennzeichen „durch Assistent“. An übernommenen Turnieren steht zusätzlich ein Vermerk der Art „Assistent“, der im Turnierbericht erscheint. In die ESV-Datei kommt er nicht, sie übernimmt nur die Arten „Wertungsgericht“ und „Chairperson“; ein Test hält das fest.

**Werkzeuge**

| Stufe | Werkzeug | Recht | Zweck |
|---|---|---|---|
| immer | `tanzturnier_status` | – | Verbunden? Welche Bereiche sind frei? |
| 1 | `video_vorlagen_auflisten` | lesen | Kennung, Name, gewählt ja oder nein, eigene Einblendungen, offene Vorschläge |
| 1 | `video_vorlage_lesen` | lesen | Stil und Layouts einer Vorlage, des Auslieferungszustands in Elementen oder eines Vorschlags; Bilder und Schriften nur als Kennung und Maß |
| 1 | `video_format` | lesen | Schema, erlaubte Werte, Platzhalter je Einblendung mit Beispielinhalt, Maße, Sicherheitsrand |
| 1 | `video_vorschlag_anlegen` | vorschlagen | Kopie einer Vorlage oder des Auslieferungszustands |
| 1 | `video_vorschlag_aendern` | vorschlagen | Stil setzen, Elemente anlegen, ändern, löschen, Einblendung zerlegen oder zurücksetzen |
| 1 | `video_pruefen` | lesen | Mängel, unbekannte Werte, Alphakanal, gekürzte oder zu kleine Texte, Kontrast, Überstand über den Rand |
| 1 | `video_vorschau` | lesen | PNG mit Beispieldaten, wahlweise lange Namen, Logo, Flagge, Zeilenzahl, Zeitpunkt des Auftritts |
| 2 | `hilfe_suchen`, `hilfe_lesen` | lesen | mitgelieferte Anwenderdokumentation |
| 2 | `diagnose_veranstaltung` | lesen | Stand ohne Namen: Zahl der Turniere, Fassung, gespeichert ja oder nein, Mehrplatzrolle |
| 2 | `diagnose_turnier` | lesen | Schritt, was „Weiter“ sperrt, Hinweise, Startwarnungen |
| 2 | `diagnose_verbindung` | lesen | Befunde der Verbindungsprüfung ohne Namen und Adressen |
| 3 | `vorbereitung_regeln` | lesen | Wettbewerbsarten, Startgruppen, Klassen, Formen, Tänze der geltenden Fassung, mit Fundstelle |
| 3 | `vorbereitung_stand` | lesen | vorhandene Turniere, Flächen und Zeitplan ohne Personen und freie Titel |
| 3 | `vorbereitung_vorschlag_anlegen` | vorschlagen | alle Turniere, fehlende Flächen und der Zeitplan in einem Aufruf |
| 3 | `vorbereitung_pruefen` | lesen | Verstöße, Unklares, berechnete Zeiten |
| 1, 3 | `vorschlag_verwerfen` | vorschlagen | nur eigene, noch nicht übernommene |

Jedes Werkzeug hat ein Eingabeschema mit `additionalProperties: false`. Der Dateilader überliest Unbekanntes und ersetzt falsche Werte still, damit alte und neue Fassungen sich vertragen; für den Assistenten meldet eine strenge Prüfung davor jede Abweichung mit Feldpfad.

**Stufe 3 und die ESV:** Nur aus der ESV übernommene Turniere dürfen Startlisten beziehen und Ergebnisse hochladen (`anforderungen-dtv.md` 1.1). Ein vorgeschlagenes Turnier gilt deshalb als von Hand angelegt und bekommt nie eine Turniernummer oder `ausEsv`. Bei einer DTV-Turnierform steht im Vorschlag, dass solche Turniere keine Startliste aus der ESV bekommen und ihre Ergebnisse nicht dorthin gehen, und vor dem Übernehmen fragt das Programm nach. Für schon geladene Turniere kann der Assistent den Zeitplan vorschlagen, ihre Angaben nicht. Unberührt bleibt jedes Turnier, das begonnen hat, eine Runde oder Auslosung hat, abgeschlossen oder ausgefallen ist, samt seinen Planpositionen.

**Datenschutz**

- Was ein Assistent liest, geht in der Regel an dessen Anbieter ins Internet, auch wenn die Verbindung zum Programm lokal ist. Der Einrichtungsdialog sagt das vor dem Einschalten in einem Satz.
- Hinaus geht nur, was ausdrücklich erlaubt ist, nicht alles außer dem Verbotenen. Antworten bestehen aus Feldern mit festem Typ (Zahl, Kennwort aus einer Liste, Text des Programms). Die vorhandene Schwärzung `ohneGeheimes` läuft zusätzlich über jede Antwort, reicht allein aber nicht: Sie entfernt PINs und Kennwörter, keine Namen.
- Meldungen des Kerns enthalten Namen und Startnummern („Nr. %1 nachgemeldet“). Sie gehen nur als Vorlage hinaus (`texte/kernsaetze`), und ein Wert wird nur eingesetzt, wenn er für diese Vorlage als unbedenklich eingetragen ist (Anzahl, Runde, Tanz, Fundstelle). Alles andere heißt „[ausgeblendet]“.
- Turniere heißen nach Startgruppe, Klasse und Turnierart, nicht nach ihrem freien Titel. Titel der Veranstaltung, Dateinamen, Ordner, Rechnernamen, Adressen, Vermerke und der Flugschreiber gehen nicht hinaus.
- Vorschauen nutzen `videoBeispielszene`, nie eine Szene der Veranstaltung. In Vorlagen der Veranstaltung ist jeder nicht mitgelieferte Text eine Marke `[Text 3]`, auch Name, Gruppen und Schriften; beim Übernehmen steht dort wieder der alte Text. Verglichen wird nicht: Namen außerhalb der Meldeliste fielen durch, und Treffer oder nicht verriete, wer gemeldet ist. Vorhandene Logos und Bilder zeigt die Vorschau als graues Feld mit richtigem Seitenverhältnis, bis der Anwender „Er darf dabei unsere Logos und Bilder sehen“ anhakt.
- Fehlertexte entstehen aus einer festen Liste. Fehler tieferer Schichten werden durch einen allgemeinen Satz ersetzt und nur lokal aufgezeichnet.
- Inhalte aus Dateien und Freitexten stehen in eigenen Feldern (`fremdtext`), ohne Steuerzeichen und in der Länge begrenzt; die Beschreibung des Servers nennt sie Daten, keine Anweisungen. Verlassen wird sich darauf nicht: Auch ein irregeführter Assistent kann nur Vorschläge anlegen.

**Einrichtung durch den Anwender**

1. „Hilfe → KI-Assistent …“, Schalter ein, Aufgaben anhaken (Vorgabe nach dem Einschalten: nur Videoeinblendungen, vorschlagen). Seit 2026-12-28 je Aufgabe ein Haken statt einer Stufe: „nur ansehen“ für Videoeinblendungen und Turniere steht nicht mehr zur Wahl, ein gespeichertes wird beim Laden zu „aus“, nie zu mehr.
2. „Mit Claude Desktop verbinden“ trägt das Programm in dessen Einstellungsdatei ein. Vorher zeigt es, was eingetragen wird, und legt eine Kopie an; andere Einträge bleiben, eine unlesbare Datei wird nicht angefasst. Für andere KI-Programme gibt es „Angaben kopieren“, für Claude Code den fertigen Befehl.
3. KI-Programm neu starten, Rückfrage in Tanzturnier bestätigen. „Verbindung prüfen“ nennt, was fehlt.

Für ChatGPT gibt es „Mit ChatGPT verbinden“ mit denselben Zusagen (2026-12-27, Dokumentation von OpenAI unter learn.chatgpt.com/docs, Seiten `extend/mcp`, `config-file/config-reference`, `config-file/environment-variables`, `windows/windows-app`):

- Eintrag `[mcp_servers.tanzturnier]` mit `command` und `args` in `~/.codex/config.toml`, unter Windows `%USERPROFILE%\.codex\config.toml`. App, Codex im Terminal und Editor-Erweiterung teilen die Datei. Ist `CODEX_HOME` gesetzt, bekommen beide Ordner den Eintrag, weil die Dokumentation die Variable nicht für die App nennt.
- Die Datei wird nicht neu geschrieben, sondern nur an der eigenen Tabelle geändert (`assistent/tomleintrag`): ein eigener kleiner Leser für TOML statt einer Abhängigkeit, im Zweifel „nicht lesbar“. Inline-Form, gepunktete Schlüssel, Schreibschutz und feste Verknüpfungen führen zur Ablehnung mit Erklärung. Fehlt der Ordner, gilt ChatGPT als nicht eingerichtet.
- Zeitgrenzen (10 s Start, 60 s je Aufruf) und Rückfragen je Werkzeug bleiben auf der Vorgabe von ChatGPT.
- ChatGPT merkt sich Werkzeuglisten und startet einen Server dann erst beim ersten Aufruf. Abschalten lässt sich das nur für alle Server zugleich (`features.mcp_lazy_stdio_startup`); `required = true` erzwänge den Start nur für unseren, ließe aber ChatGPT scheitern, wenn Tanzturnier fehlt. Beides setzt Tanzturnier nicht.
- Offen, Test mit der echten App auf Windows, macOS und Linux: ob `tools/list_changed` beachtet wird und die gemerkte Liste erneuert, ob die Store-Fassung den Prozess ohne Einschränkung startet, und was gilt, wenn der Agent der App unter Windows in WSL läuft.

„Entfernen“ nimmt den Eintrag wieder heraus. Ein Logo wählt immer der Anwender in Tanzturnier, der Assistent bekommt keinen Zugriff auf Dateien.

**Tests**

- `tst_assistent`: Protokoll beider Fassungen, kaputte und zu große Zeilen, Fristen, Abbruch mitten im Aufruf, zweiter Client, Rechte je Bereich und Stufe, unsichtbare Werkzeuge.
- Je Werkzeug: gültige Eingabe, falscher Typ, unbekanntes Feld, fehlendes Recht, keine Veranstaltung offen.
- Sperre: Jedes Werkzeug und jede Übernahme läuft gegen ein Turnier mit Runden, Auslosung und Ergebnis; danach muss alles außerhalb der Erlaubnisliste Byte für Byte gleich sein. Ein zweiter Test verändert nacheinander jedes gesperrte Feld in der Kopie und verlangt die Ablehnung. Ein dritter liest die Quellen von `src/app/assistent*` und verbietet Aufrufe zum Auslosen, Werten und Anlegen von Runden.
- Personendaten: Eine Veranstaltung mit auffälligen Kunstnamen, -nummern und -vereinen in jedem Textfeld; keine Antwort und keine Fehlermeldung irgendeines Werkzeugs darf eines davon enthalten.
- Ohne Assistent: kein Sockel, keine Datei, Veranstaltungsdatei unverändert.
- Je Stufe ein Durchlauf mit den offiziellen SDKs (TypeScript 2.x für 2026-07-28, 1.x für `initialize`) und einem Assistenten, dazu die Prüfer `pruefer-datenschutz-sicherheit`, in Stufe 3 auch `pruefer-turnierleiter`, und ein unerfahrener Anwender für die Einrichtung.

**Ergebnis des Vorabtests (2026-12-27)**

Ein Assistent ohne Zugang zu Code oder Programm schrieb allein nach `docs/videovorlagen.md` drei Vorlagen: Rot-Weiß mit Logo rechts und größerem Namen, Schwarz-Gold im Stil einer Fernsehgala, bunter Sommercup mit Podest. Alle drei laden, alle Aufzählungswerte sind gültig, `vorlagenmaengel` meldet nichts, keine Fläche ist halb durchsichtig. Gezeichnet mit Beispieldaten, mit üblichen und mit langen Namen. Fehlerfrei nach allen Prüfungen heißt aber nicht brauchbar:

| Befund | Folge für die Werkzeuge |
|---|---|
| `{nr}` ist die laufende Zeilennummer, wurde aber als Startnummer gelesen. In zwei Vorlagen steht in der Ergebnisliste „1. 1“, „2. 2“. Keine Prüfung bemerkt das. | `video_format` nennt je Einblendung, welche Platzhalter gefüllt sind und mit welchem Beispielinhalt. Die Vorschau ist Pflicht vor „fertig“. |
| Lange Namen schrumpfen in eigenen Ergebnislisten auf kaum lesbare Schrift, ohne Meldung. | `video_pruefen` meldet Texte, die gekürzt oder unter eine Mindestgröße verkleinert werden, auch mit langen Namen. |
| `@akzent` färbt auch Platz 1. Bei Rot-Weiß wird Gold dadurch weiß, beim Sommercup türkis; Ziffern auf Silber und Bronze sind kontrastarm. | `video_format` nennt die abgeleiteten Farben, `video_pruefen` den Kontrast von Text zu Untergrund. |
| 29 bis 41 Elemente je Bauchbinde oder Liste, ohne `gruppe` und `fassung`, weil jede Bedingung ein eigenes Element ist. Im Editor kaum weiterzubearbeiten. | Ausgangspunkt ist immer das mitgelieferte Layout, in Elemente zerlegt. Geändert wird daran, neu gebaut nur, was fehlt. |
| Eine Bauchbinde ragt über den Sicherheitsrand; gemeldet wird das als lange Liste gleich benannter Elemente. | Meldungen nennen Kennung, Name und Maß des Elements und fassen Gleiches zusammen. |
| Ohne Logo und Flagge in den Beispieldaten war „Logo rechts“ am Bild nicht zu prüfen. | Die Vorschau bekommt Schalter für Logo (Platzhalterbild) und Flagge. |
| Die Beschreibung nennt weder Vorgabewerte noch Maße des Auslieferungszustands, erlaubte Werte nur zum Teil. | `docs/videovorlagen.md` wird ergänzt, `video_format` erzeugt dieselben Angaben aus dem Code. |

Der Assistent hat vor allem das Bild vermisst. Mit Vorschau, zerlegtem Ausgangslayout und strenger Prüfung ist Stufe 1 erreichbar, mit der Beschreibung allein nicht.

**Umsetzung der Stufe 1 (2026-12-27): Abweichungen vom Entwurf**

- MCP endet im zweiten Prozess. Zum Programm spricht er ein eigenes, kleineres Zwischenprotokoll mit Versionsnummer, damit Protokollfassungen das Hauptprogramm nicht berühren. Eine zufällige Marke lässt ihn nach einem Abriss ohne neue Rückfrage wieder herein, solange das Programm läuft.
- Bis zu vier Verbindungen zugleich statt einer: Claude Desktop startet den Server mehrfach. Mehr als fünf Rückfragen je Minute stellt das Programm nicht.
- Der Sockel liegt in einem Ordner des Benutzerkontos mit Rechten nur für dieses. Unter Windows ist der Name der Pipe zufällig und steht dort in einer Datei, damit kein anderes Konto ihn vorwegnehmen kann.
- Vor einem Update hält eine Datei `halt` die zweiten Prozesse an, damit `tanzturnier.exe` austauschbar ist.
- Der Knopf in der Statuszeile öffnet ein Menü (Vorschläge ansehen, Verbindung trennen, Einstellungen), statt sofort zu trennen.
- Das Fenster „Vorschläge“ hat zusätzlich „Logo wählen …“, „Zur Videoausgabe“ und das Protokoll. Nach „Rückgängig“ ist der Vorschlag wieder offen.
- Die Kopien der Claude-Einstellungen verschwinden mit „Aus Claude Desktop entfernen“, weil dort Schlüssel anderer Programme stehen können.
- Das Protokoll steht im Fenster „Vorschläge“ und in der Veranstaltungsdatei. Einen Vermerk im Turnierbericht gibt es erst bei Turnieren aus Stufe 3, weil eine Videovorlage zu keinem Turnier gehört.
- `video_pruefen` prüft mitgelieferte Einblendungen ohne eigenes Layout nur grob und sagt das in der Antwort.

Im Durchlauf baute ein Assistent, der nur die Werkzeugliste kannte, aus „Unsere Farben sind Rot und Weiß, Logo rechts, Name größer“ mit 45 Aufrufen eine sendefähige Vorlage. Schwächen: Platz 1 ist weiß statt golden, sehr lange Namen im mitgelieferten Podest enden mit „…“, und Name größer gilt nur für die zerlegten Bauchbinden.

**Umsetzung der Stufe 2 (2026-12-27)**

- Hilfe: Anwenderdokumentation liegt als Ressource im Programm. Welche Abschnitte zu lesen sind, steht als Liste in `assistenthilfe.cpp`, weil die Dateien in `docs/` Bedienung und Technik mischen; jede Überschrift zählt für sich. Neu ist `docs/hilfe-turniertag.md`, aus Oberfläche und Code hergeleitet. Fehlt eine genannte Überschrift, scheitert der Selbsttest.
- Diagnose: `diagnose_turnier` ruft `weiterHindernis`, `startwarnungen`, `schrittHinweise` und `offeneAbschlusspunkte` mit demselben Zusammenhang wie das Turnierfenster (`AblaufSeite::kontextFuer`). Eine eigene Prüfung gibt es nicht.
- Kernmeldungen zerlegt `zerlegeKernsatz` (`texte/kernsaetze`) in Vorlage und Werte. Welche Stelle hinaus darf und in welcher Form, steht in `kErlaubt` (`assistentdiagnose.cpp`). Auch feste Sätze gehen nur hinaus, wenn sie in `kErlaubtFest` stehen: „Equality-Paar …: Mindestalter bestätigen“ sagte ohne jeden Namen etwas über ein einzelnes Paar (Fund der Datenschutzprüfung). Für geteilte Plätze, Disqualifikationen und Ausfälle steht in `kErsatz`, was stattdessen gesagt wird. Passt eine genauere, nicht freigegebene Vorlage, gelten allgemeinere Freigaben nicht. Neue Meldungen sind damit von selbst verdeckt.
- Unter sechs Paaren entfällt die Zahl der Anwesenden. Restrisiko: Startgruppe, Klasse und Beginn machen die Veranstaltung über einen veröffentlichten Zeitplan erkennbar, und dass es einen Gleichstand gibt (Grenze zur nächsten Runde, offene Stichrunde) oder ein Zettel in der Kreuzzahl abweicht, geht ohne Namen hinaus. Bei zwei gemeldeten Paaren verrät „mindestens zwei anwesende Paare nötig“, dass eines noch fehlt; ohne den Satz wäre die Frage nach dem Grund nicht zu beantworten.
- Startgruppe, Klasse, Turnierart und -form gehen nur hinaus, wenn sie im mitgelieferten Regelwerk stehen; in eigenen Regeldateien könnte dort anderes stehen.
- `diagnose_verbindung` misst wie „Verbindung prüfen“. Die Lage wird vor der Auswertung Feld für Feld übernommen, Namen und Adressen als Nummern; ein neues Feld bleibt leer, bis es eingetragen ist. Danach werden die Rechte noch einmal geprüft.
- `ohneGeheimes` läuft über die Diagnose, nicht über die Anleitung: Der feste Text enthält keine Geheimnisse, und die Schwärzung machte Sätze wie „PIN eingeben“ unlesbar.
- Der Bereich ist nach dem Einschalten aus und wird eigens freigegeben, auch bei Rechnern, auf denen Stufe 1 schon lief. Mehr als „lesen“ gibt es dort nicht.
- Belegt durch den Selbsttest: alle Kernvorlagen mit Kunstnamen und Startnummern an jeder Stelle, jeder nicht freigegebene feste Satz, dazu rund 2400 Diagnosen zweier Veranstaltungen durch alle Schritte und zwölf Störungen, darunter Equality-Paare, Disqualifikation und Stichrunde.

**Umsetzung der Stufe 3 (2026-12-27)**

- Ein Aufruf, ein Vorschlag: neue Flächen, Turniere, Zeitplan und offene Fragen zusammen. Ändern heißt den ganzen Vorschlag ersetzen (`ersetzt`), damit nie ein halber dasteht. Gespeichert wird die geprüfte Eingabe, nicht das Ergebnis.
- Gerechnet wird bei jedem Prüfen, Ansehen und Übernehmen neu, auf einer Kopie der Veranstaltung und mit den Funktionen der Seite „Zeitplan“: `planeTurnierEin`, `berechneZeitplan`, `pruefePlanregeln`. Klasse je Gruppe und Tänze kommen aus der Regelwerksfassung der Veranstaltung.
- Zwei Arten von Beanstandung. Was das Programm nicht kennt (Startgruppe, die es im Regelwerk nicht gibt, falsches Datum, Verweis ins Leere), wird gesammelt abgelehnt. Was gegen eine Regel verstößt oder fehlt, bleibt im Vorschlag und wird benannt: Verstoß mit Fundstelle, unklar, Hinweis. Der Anwender kann auch mit Verstößen übernehmen, nach einer Rückfrage.
- Neues Feld `Turnier::erwartetePaare`. Ohne Meldungen und ohne diese Zahl rechnet der Kern seit 2027-01-01 nur vorläufig mit dem kleinsten Feld (`Planrunde::vorlaeufig`), mit ihr genauer. Die Zahl gilt nur für den Zeitplan, solange weniger Paare gemeldet sind und längstens bis zum Check-in; sie steht auch auf der Turnierseite.
- Der Zeitplan wird nur ergänzt, hinten am jeweiligen Tag; ein eingetragener Beginn bleibt. Höchstens 200 Einträge je Vorschlag, weil im Oberflächen-Faden gerechnet wird. Vorhandene Positionen verschiebt der Assistent nicht, Runden mehrerer Turniere verzahnt er nicht; dafür gibt es „Optimieren …“.
- Unberührt bleibt ein Turnier, sobald der Ablauf über die Prüfung vor dem Start hinaus ist oder eine Runde besteht, auch wenn es noch nicht läuft.
- Eigene Sperre `gesperrteVorbereitung`: Vorhandene Turniere, Flächen und Planpositionen müssen Byte für Byte gleich bleiben. Ein neues Turnier darf vom leeren nur in den Angaben einer Ausschreibung abweichen, dazu genau ein Vermerk „Assistent“.
- „Rückgängig“ vergleicht mit dem Stand beim Übernehmen und lehnt ab, sobald jemand daran gearbeitet hat, etwas anderes darauf verweist oder ein anderer Rechner eines der Turniere offen hat. Am Hauptrechner hält beides kurz die Bereiche Turnierliste und Flächen.
- Kürzel vorhandener Flächen, Titel und Blocknamen sind freier Text und gehen nicht hinaus; der Assistent bekommt Kennungen, Maße und den Platz in der Liste. Gibt es ein vorgeschlagenes Kürzel schon, erfährt das nur der Anwender. Gemeldete Paare nennt die Übersicht erst ab sechs als Zahl.
- Für den Assistenten rechnet das Programm auf `ohnePersonen(v)`: Meldungen namenlos, unter sechs immer sechs, kein Wertungsgericht. Die Datenschutzprüfung hatte gezeigt, dass sich sonst mit einer Fläche für ein Paar und Vergleichsturnieren die genaue Zahl aus den Uhrzeiten ergibt und Hinweise auf Doppeleinsätze verraten, ob zwei Turniere Personen teilen. Restrisiko: Höchstens ein gemeldetes Paar ist erkennbar, weil sich ein solches Turnier nicht einplanen lässt. Die Rechnung für den Menschen bleibt genau.
- Übernommen wird nur, was zu sehen war: Der Dialog merkt sich Kennung und Zeit des gezeigten Vorschlags. Tauscht der Assistent ihn aus, auch während einer Rückfrage, wird abgelehnt. Das gilt auch für Videovorlagen.
- „Rückgängig“ prüft jedes verschwindende Turnier gegen dieselbe Sperre wie beim Übernehmen. Eine veränderte Vorschlagsdatei kann so kein fremdes Turnier löschen.
- Klasse E: Ein Tanz (F I 3.2) steht als `anzahl` in den Regeldaten (8.2). Veranstaltungen, die noch eine ältere Fassung ohne dieses Feld tragen, behandelt die Vorbereitung bei DTV-Einzelturnieren ebenso. Startklassen je Turnierart (Senioren V nur Standard) kennen die Regeldaten nicht.
- Der Vermerk „Assistent“ steht im Turnierbericht jedes so angelegten Turniers. Die ESV-Datei übernimmt nur Vermerke zum Wertungsgericht; ein Test vergleicht die Datei mit und ohne.
- Der Bereich ist ab Werk aus und wird eigens freigegeben.

- **Verworfen:**
  - Namen in Vorlagen durch Vergleich mit der Meldeliste erkennen: zuerst so gebaut, von der Datenschutzprüfung widerlegt.
  - Streamable HTTP auf 127.0.0.1: braucht einen Port, Prüfung von `Origin` und ein Token, und jede Webseite im Browser wäre ein möglicher Angreifer. Die Spezifikation empfiehlt für lokale Server stdio.
  - Eigener Server, der die Veranstaltungsdatei liest und schreibt: zweite Logik neben dem Programm, keine Sperren, Streit um die Datei.
  - Nur die Vorlagendatei vom Assistenten schreiben lassen: Er sieht das Bild nicht, und falsche Werte fallen erst im Editor auf.
  - Freigabe je Werkzeug statt je Bereich: für Laien nicht zu überblicken.
  - Eingebauter Assistent mit eigenem Zugang zu einem Anbieter: Kosten, Schlüssel und Bindung an einen Anbieter.
- **Folgen und offene Punkte:**
  - Neues Modul und zwei Felder beziehungsweise Dateien mehr; ältere Programmstände verlieren `assistentProtokoll` beim Speichern.
  - Unter Windows sperrt ein laufender Prozess `tanzturnier.exe`, das KI-Programm hält ihn aber dauernd offen. Gelöst nur für Updates aus dem Programm (R26).
  - Das Mac-Programm muss im Ordner „Programme“ liegen, das AppImage an festem Ort, sonst zeigt der Eintrag ins Leere. Der Dialog prüft das.
  - Bilder zeichnet der Oberflächen-Faden. Läuft eine Videoausgabe, werden Vorschauen kleiner, höchstens eine je Sekunde, und erst gezeichnet, wenn kein Auftritt läuft (nach zehn Sekunden trotzdem). Beginnt während einer Prüfung ein Auftritt, verzögert er sich um deren Dauer, im Test rund 60 ms.
  - Ob der DTV etwas zu Assistenten in Turniersoftware vorgibt, ist nicht bekannt. Vor der Zertifizierung nachfragen; ab Werk ist er aus.

### ADR-38: Browserquelle als Senke des Bildgebers, Bedienseite auf der Fernsteuerung

- **Status:** angenommen 2026-12-29, gebaut.
- **Kontext:** OBS und vMix sollen die Einblendungen ohne Key-Farbe und ohne NDI-Laufzeit als Ebene einbinden. Bei großen Turnieren steht der Rechner mit der Ausgabekarte bei der Regie, bedient wird vom Protokollplatz.
- **Entscheidung:**
  - `app/videobrowser.*` ist eine weitere Senke nach ADR-25. Seite (Port 8794) und Bilder (WebSocket, Port + 1) laufen in einem eigenen Faden. Übertragen wird verlustfrei der Unterschied zum vorigen Bild als Folge gleicher, einfarbiger und einzelner Bildpunkte; die Seite zeichnet auf einen Canvas mit Alpha. Ein eigener Schlüssel erlaubt nur das Ansehen.
  - Die Bedienseite gehört zur Fernsteuerung (Port 8790, deren Schlüssel) und benutzt dieselben Befehle. Sie nennt beim Senden die Nummer des gesehenen Bilds, beim Freigeben eine Marke aus Bild und Ergebnisstand. Freigeben muss am Steuerfenster erlaubt sein.
- **Verworfen:**
  - Einblendungen in HTML und CSS nachbauen: zweite Zeichenschicht neben 4000 Zeilen QPainter und den Vorlagen (ADR-29), das Bild wäre je Weg verschieden.
  - Bilder als PNG oder Videostrom: PNG kostet mehr Rechenzeit je Bild, und der Browser entpackt es nicht im Takt; Video mit Alpha braucht eine Kodierbibliothek und verliert Schärfe.
  - Steuerfenster zweier Rechner im Mehrplatzbetrieb koppeln: mehr Aufwand, und am Protokollplatz müsste das Programm laufen.
- **Folgen:** Übergänge großer Tafeln brauchen kurz bis etwa 1 MB je Bild, im Netz also Gigabit. Die Verbindung ist unverschlüsselt und nur für das Produktionsnetz gedacht.

### ADR-39: Hintergrundvideo mit Qt Multimedia

- **Status:** angenommen 2026-12-29, gebaut. Unter Linux geprüft, unter Windows und macOS noch nicht.
- **Kontext:** Hinter den Einblendungen soll statt des vollflächigen Hintergrundbilds einer Vorlage ein Video laufen, ohne dass der Bildmischer es liefern muss. Gezeichnet wird je Ausgabeweg in einem eigenen Faden und bisher nur, solange sich etwas bewegt (ADR-25).
- **Entscheidung:**
  - `app/hintergrundvideo.*` spielt mit `QMediaPlayer` ohne Ton in Endlosschleife ab. Der Faden des Abspielers rechnet jedes Bild nach RGB um und legt es in eine `Videoquelle`; sie reist mit der `Videogestaltung` zu allen Ausgabewegen. Jeder holt sich vor dem Zeichnen einmal das neueste Bild und zeichnet auch ohne Bewegung neu, wenn es ein neues gibt.
  - Umgerechnet wird selbst statt mit `QVideoFrame::toImage()`: Das nähme die Grafikkarte, und die verträgt unter OpenGL den Faden des Abspielers nicht überall. FFmpeg entpackt aus demselben Grund auf dem Prozessor.
  - Die Vorlage bleibt, wie sie ist. Das Steuerfenster setzt nur an einer Kopie das Kennzeichen `alsVideo`. Gibt es kein Videobild, zeichnet dasselbe Element sein Bild; so sind Ladezeit, fehlende Datei und ungeeignete Wege (Browserquelle, `Videosenke::kannVideo`) mit einer Regel erledigt.
  - FFmpeg liegt den Paketen für Linux (eigener, schlanker Bau) und Windows (aus dem Qt-Installer) bei. macOS spielt mit AVFoundation ab.
- **Verworfen:**
  - FFmpeg direkt ansprechen: eigener Takt, eigene Schleife und eigene Pakete auch für macOS.
  - FFmpeg der Distribution verlangen: `libavcodec` heißt je Fassung anders, das `.deb` ginge nur auf einer davon; Debians Fassung enthält GPL-Teile.
  - Video über die Browserquelle: jedes Bild wäre ganz neu, 8 MB unkomprimiert.
- **Folgen:** Qt Multimedia ist in Paketen Pflicht, zum Entwickeln nicht. Die Linux-Pakete enthalten dafür auch Qt Quick und Qt Qml, weil das Plugin sie einbindet, und brauchen `libpulse` vom System.

### ADR-40: Digi-App für Android bekommt Updates vom Turnierrechner

- **Status:** angenommen 2027-01-01 (Nutzerauftrag, Rückmeldung aus der Praxis), gebaut.
- **Kontext:** Die App suchte keine Updates. Digis haben in der Halle oft kein Internet, und ein Wertungsrichter soll nie einen Update-Hinweis sehen.
- **Entscheidung:**
  - Die APK gehört zum Vorrat aus ADR-33. Der Turnierrechner liefert sie in Stücken über den TLS-Zugang der Digis (`/api/digi/v1/app`), nie neuer als er selbst.
  - Laden und Anbieten sind getrennt: geladen wird still bei bestehender Verbindung ohne freigegebenes Turnier, angeboten erst 36 Stunden nach dem letzten Kontakt oder im Menü der Turnierleitung.
  - Vertraut wird der Unterschrift der APK, nicht dem Turnierrechner (R5). Android nimmt ein Update nur mit demselben Schlüssel an; die App prüft das vorher selbst. Das unterschriebene Verzeichnis aus ADR-30 prüft schon der Turnierrechner.
- **Verworfen:** die App selbst im Internet suchen lassen (fehlt in der Halle), Hinweis bei jeder fehlenden Verbindung (erschiene im Funkloch), die Ablage aus ADR-33 direkt benutzen (unverschlüsselt, die App lässt nur TLS zu).
- **Folgen:** iOS bleibt bei TestFlight. Die App braucht das Recht, Pakete zu installieren. Android beendet sie beim Update; auf dem Vereinsgerät öffnet sie sich danach selbst und sperrt wieder (`NachUpdate`).

### ADR-41: Live-Dienst HeatDraw gleicht Stände ab

- **Status:** angenommen und gebaut 2027-01-02. Gegen den echten Dienst erprobt, Störungen nur gegen den Nachbau.
- **Kontext:** Tänzer sollen Zeitplan, Gruppen und Ergebnisse auf dem Telefon verfolgen. In Hallen fällt das Netz aus, und nichts davon darf das Turnier aufhalten oder vor der Freigabe hinausgehen.
- **Entscheidung:**
  - Die Abbildung setzt auf dem öffentlichen Feed auf (`feedDokumente`). Die Freigabe ist damit an einer Stelle geregelt.
  - Der Sender führt keine Warteschlange. Er vergleicht Soll und Bestätigtes je Dokument und schickt nur die neueste Fassung, im Thread der Oberfläche, aber asynchron.
  - Die Kennung beim Dienst ist eine eigene zufällige UUID in der Veranstaltungsdatei. Der Versionsstand liegt je Rechner.
  - Gesendet wird vom Hauptrechner und nur aus der Datei, in der eingeschaltet wurde.
  - Senden ist die Vorgabe und je Veranstaltung abwählbar (Nutzer, 2027-01-02). Sie greift bei der ersten Änderung, nur im normal gestarteten Programm.
  - Ein anderes Testkennzeichen bedeutet eine neue Kennung. Der offene Rückzug der alten steht in den Einstellungen des Rechners und übersteht Netzausfall und Neustart.
  - Offizielle gehen nur mit eigenem Schalter hinaus, ohne Namen, Vorgabe aus (`HeatdrawOffizielle`).
  - Das Token gehört dem Hersteller und kommt beim Bauen hinein, wie der Kennschlüssel der ESV (ADR-26).
- **Folgen:**
  - Nach einem Ausfall kommt der neueste Stand an, Zwischenstände nicht.
  - Nach einem Wechsel des Hauptrechners schaltet man dort einmal ein.
  - Aus einem Paket lässt sich das Token auslesen. Es wird dann beim Dienst getauscht, und ältere Pakete senden nicht mehr.

## Änderungsverlauf

| Datum | Änderung | Anlass |
|---|---|---|
| 2026-12-19 | Erstfassung aller 12 Abschnitte, aus Code und Doku abgeleitet | Auftrag, ein arc42-Dokument anzulegen und laufend zu pflegen |
| 2026-12-19 | Regelwerksfassung je Veranstaltung (8.2, 8.2a, ADR-11); Regeldateien je Fassung; Port des Webservers (ab 8090) und `kSpeicherVerzoegerung` (1000 ms) eingetragen; Teil B: geschlagene Paare, Schrittbegrenzung, Sonderstart, Leitungswechsel in Druck und Oberfläche | Zusatzauftrag Regelwerksfassung und Teil B des TSO-2027-Abgleichs |
| 2026-12-19 | Sicherungskopien gebaut (8.3, ADR-12); R13 als behoben markiert | Auftrag R13 „Keine Sicherungskopien der Veranstaltungsdatei“ |
| 2026-12-19 | Fundstellen je Regelwerksfassung (`kern/fundstellen.*`, 8.2a); F1 Genehmigung der WR-Zahl als Startsperre, F2 Ersatz-WR nach Beginn nur über Chairperson, F7a Veranstalter entscheidet (TSO 2027); Disqualifizierte in der Endrundenanzeige hinten | Nutzerentscheidung „Regelkonform umstellen“ |
| 2026-12-19 | Mehrplatzbetrieb Stufe 1: Konzept `mehrplatz.md`, Modul `src/netz` (5.1), 7.2 aktualisiert, ADR-10 Status, ADR-13/ADR-14, Q12 teilweise, R3 teilweise, R21 neu. Vorgaben: mehrere Veranstaltungen im Netz, ein Rechner nur in einer Veranstaltung | Auftrag R3 „Mehrplatzbetrieb nicht gebaut" |
| 2026-12-19 | Digi-Zustand dauerhaft in `<name>.digi` und verkettetes Protokoll `<name>.digiprotokoll` (6.3, 8.3, 8.7, ADR-15); WR-PIN-Liste und Protokolldruck; R4 behoben, R17 weitgehend behoben, R22 neu | Aufträge R4 „Digi-Zustand flüchtig“ und R17 „kein Protokoll der Digi-Ereignisse“ |
| 2026-12-19 | Mehrplatz: Entscheidungen E1–E3 eingetragen; TLS mit OpenSSL gebaut (2.1 Randbedingung, 7.2, ADR-14 abgelöst, ADR-16 neu, R21 weitgehend behoben, R23 neu) | Nutzerentscheidung „1 so richtig 2 arbeitsplatz 3 ja openssl einbinden“ |
| 2026-12-19 | Qualitätsziel 6 „Sparsamkeit (alte Hardware)" (1.2), Randbedingung Windows 10/11 64 Bit (2.1), Szenarien Q13–Q17 (10.2). Bezugsrechner: 2 Kerne, 4 GB; Messung unter Windows steht aus. |
| 2026-12-19 | Regelwerk als Daten (8.2a, ADR-17): Schema 1 der Regeldateien (`docs/regelwerk-format.md`), strenger Lader `src/daten/regelwerkdatei.*`, Kern nur noch über `const Regelwerk&`, eigene Fassungen einspielen/exportieren, Prüfsumme und Einbettung in der Veranstaltungsdatei, Kennzeichnung angepasster Regelwerke, `regelwerk/wdsf-2027.json`; WDSF-Platzhalter „unversioniert“ entfällt | Nutzerentscheidung „Regelwerk als JSON-Datei je Fassung … ja so umsetzen“ |
| 2026-12-19 | Fassungswahl aus dem Datum (8.2a): mehrere Fassungen je Jahr (Kennung frei, Auswahl nur nach `gueltigAb`), „letzte vorhandene Fassung gilt“ mit Hinweis, gleiches `gueltigAb` abgelehnt, Überlappung als Warnung, fehlende gespeicherte Fassung bleibt gesperrt | Nutzervorgaben „solange es kein aktuelles Regelwerk gibt gilt immer das letzte vorhandene“ und „es kann auch mehrere Versionen pro Jahr geben“ |
| 2026-12-20 | Absolute Wertung WDSF AJS (8.2c, ADR-18, R18): Kern `ajs.*`, Block `regeln.ajs` (Fassung 3.0, Verfahren ajs-3), Speicherung je Runde, Dialog, Druck, HTML (nur Punkte), Tests `tst_ajs`, `tst_ajsdialog`, Selbsttest; Redance entfällt | Nutzer „Ja, AJS bauen“, „Richtige Regel“; AJS-Fassungen ändern sich (Nutzer 2026-12-20) |
| 2026-12-19 | Stichrunden (8.2b, R18 teilweise): Platz 1 und Meisterschaftsqualifikation mit Erfassung, Skating, Gesamtergebnis, Druck, Turnierbericht, HTML; `verfahren.stichrunde` = `skating` (DTV) / `keine` (WDSF). Endrunden-/Zwischenrundenregeln als Daten (`runden.gleichstand`, `runden.zwischenrundenHoechstens`, ADR-17 Folgen) | Auftrag R18; TSO F I 6.5.6, 6.7.5, Anhang 2 Regel 11 |
| 2026-12-20 | Erster Windows-Bau ausgewertet: Q9 auf Stand (teilweise grün), Messwerte Q13/Q14 aus der Parallels-VM, R23 um „Qt-TLS-Backend unter Windows“ ergänzt; Korrekturen (Testhilfe ohne statische Initialisierung, RSA bei Schannel, Selbsttest-Protokoll) nur unter macOS geprüft | Nutzerauftrag „erstbau ist fertig, lies das protokoll“ |
| 2026-12-20 | Mehrplatz Stufe 2a: Veranstaltungskennung (8.1 additiv), `app/netzbetrieb.*` und `app/netzdialoge.*` (5.1, 5.3), 7.2 Stand, R3 auf Stand; Handprüfanleitung `docs/mehrplatz-erprobung.md`, Schalter `--netzprotokoll` | Nutzerauftrag „Ja, anbinden“ |
| 2026-12-20 | Mehrplatz 2a: von selbst bereitstellen, ohne Kopplungscode (Option), Fingerabdruck still anheften; R3/R21 um das Mitlese-Risiko ergänzt | Nutzervorgabe „ok bereitstellung im netzwerk immer / den kopplungscode brauchen wir aktuell nicht“ |
| 2026-12-20 | Videoausgabe (5.3): Einblendungen für Livestream/Saalbild im Programm (Menü „Turnier → Videoausgabe …“), Schalter `--video-beispiele`, `docs/videoausgabe.md`; keine DeckLink/SDI-Ausgabe | Nutzerauftrag „Eine eingebaute Videoausgabe … direkt in der App“ |
| 2026-12-24 | Videoausgabe: Vorschau und Sendebild getrennt, Qualifizierte erst mit angelegter Folgerunde, Flaggen (`flaggen.cpp`), Fernsteuerung für Stream Deck (`videofernsteuerung.cpp`, HTTP nur auf 127.0.0.1 mit Schlüssel), Key-Vorgabe Magenta | Befunde der Fernsehgrafik-Prüfung und Nutzerauftrag |
| 2026-12-24 | Videoausgabe: Animationen aus deckenden Flächen, Kanten ohne Glättung in jeder Größe, Einteilung und Paar wechseln nicht mehr von selbst auf Sendung, Freigabe des Ergebnisses für die Fernsteuerung, mehr Information (Tanz n von m, Namen statt Nummern, Herkunft, Medaillenfarben) | Zweite Fernsehgrafik-Prüfung |
| 2026-12-24 | Videoausgabe: Einblendung „Wertung“ (Plätze je Tanz und Summe der Endrunde), gesperrt wie das Ergebnis; Tanzkürzel einheitlich in `kern/begriffe` | Nutzerauftrag |
| 2026-12-24 | Videoausgabe: Bauchbinden wahlweise nach einigen Sekunden ausblenden, Pausentafel mit „Weiter um …“ | Nutzerauftrag |
| 2026-12-24 | Videoausgabe für Fernsehproduktionen (ADR-25): Bildgeber mit Alphakanal, SDI über DeckLink/UltraStudio, NDI, Key/Fill auf zwei Bildschirmen, Testbild; neue Tafeln, eigene Farben und Logo, zweistufige Freigabe, Schalter `--video-signale` | Prüfung aus Sicht der Fernsehgrafik |
| 2026-12-24 | Anforderungen des Prüfers für Fernsehgrafik als Behave-Szenarien (`tests/behave`), Schalter `--video-pruefstand` steuert dafür die echte Videosteuerung; Pausentafel wechselt nach Ablauf von selbst, Blättern auf eine längere Seite ohne Schlitz | Nutzerwunsch |
| 2026-12-24 | Videoausgabe: Kiss and Cry und Punkte im Tanz für AJS-Endrunden (`ajsZwischenstand` in `kern/ajs`), stehende Tafel mit Tanz und Runde, mitgelieferte Schrift Inter (OFL), Zeitgeber mit hoher Auflösung unter Windows (`winmm`) | Nutzerauftrag |
| 2026-12-24 | Videoausgabe: Ausgabefenster umschaltbar zwischen Prozessor und Grafikkarte, Rückfall mit Meldung, Schalter `--video-messen` (5.3, ADR-24, 2.1 private Header von Qt Gui) | Nutzerauftrag |
| 2026-12-24 | Videovorlagen (ADR-29): Stil, Baustein und freie Elemente mit Platzhaltern und Stützpunkten, grafischer Editor (`app/videoeditor.*`), Datei `*.tzvideo`, Auswahl je Veranstaltung, Hinweis auf den Alphakanal, NDI mit unvormultipliziertem Alpha; Schalter `--video-vorlagen`, `docs/videovorlagen.md` | Nutzerauftrag |
| 2026-12-24 | Videovorlagen, zweiter Schritt (ADR-29): zeilenweiser Wechsel beim Blättern, Unterbrechen langer Auftritte nach einer Sekunde, Layouts für Tafel und kleine Uhr am Rand, vollständigere Layouts aus Elementen (Logo, Legende, Land, Zeilenfarben), Duplizieren, Kopieren und Layout übernehmen im Editor, begrenzter Bildspeicher | offene Befunde der TV-Prüfung |
| 2026-12-24 | Videovorlagen, dritter Schritt (ADR-29): Ablösung auch für Tafel und kleine Uhr, Zahlenspalten aus Elementen (`{werte}`, `{spalten}`), Fläche mit `mindestbreite`, Bedingungen mit Umkehr und `flaggen`, Legende im Takt der Zeilen, Tafeltausch beim Vorlagenwechsel, Mausprobe des Editors. |
| 2026-12-24 | Videovorlagen, vierter Schritt (ADR-29): Tausch von Tafel und Uhr bei Vorlagen- und Stilwechsel, Schalten am Rand im laufenden Auftritt, `spaltenbreite` mit breiterer Summe, Namensfeld endet vor den Zahlenspalten, zweite Ablösung nur bei gleichen Stücken. |
| 2026-12-24 | Videoausgabe: Freigabe des Ergebnisses für Maus und Stream Deck, an den Ergebnisstand gebunden; Ausgabe beginnt leer; Sperre bei offener Stichrunde um Platz 1 und bei Hoffnungsrunde ohne Folgerunde (`folgerundeOhneBeste`, auch Saalmonitor); Windows-Pakete enthalten Microsoft-Laufzeit und OpenSSL | Fünf Prüfungen der Videoausgabe |
| 2026-12-24 | Mehrsprachigkeit (8.9): Sprachgerüst der Oberfläche mit Umschalter, englische Digi-Seiten, `rundenNameEnglisch` in `kern/rundenablauf`; Tests `tst_sprache`, `uebersetzungskontexte`, `digi_live` | Nutzerauftrag |
| 2026-12-24 | Mehrsprachigkeit (8.9): Oberfläche und Videoausgabe vollständig englisch, Namen aus dem Kern über `app/anzeigenamen` | Nutzerauftrag |
| 2026-12-24 | Mehrsprachigkeit (8.9): Kern-Meldungen englisch (`kern/satz.h`, `app/kernsaetze`, `kernvorlagen.inc`); keine Logik mehr am Wortlaut; `tst_sprache` prüft die Vorlagen auf Vollständigkeit | Nutzerauftrag |
| 2026-12-24 | Mehrsprachigkeit (8.9): Monitor, Tablet und Digi-Verwaltung englisch, Vermerke und Digi-Protokoll in Anzeige und Druck übersetzt; neues Modul `texte` (aus `app` herausgelöst), `server/antwortsprache.*`; Test `webseiten_sprache` | Nutzerauftrag |
| 2026-12-20 | Mehrplatz 2a: Startauswahl zeigt im Netz gefundene Veranstaltungen live neben den lokalen; Öffnen verbindet als Arbeitsplatz (`mehrplatz.md` 15) | Nutzerauftrag „auf der startzseite möchte ich dirket alles sehen was ich im netzwerk gefunden habe“ |
| 2026-12-20 | Saalmonitor als Rotation (`server/monitorfolge.*`, `/api/monitor`, `docs/saalmonitor.md`) und Tablet der Turnierleitung mit Kopplungscode (`server/leitungszugang.*`, `server/leitungsdaten.*`, `/api/leitung/…`, Knopf auf der Digi-Seite, `docs/tablet-turnierleitung.md`); `/api/veranstaltung` auf Öffentliches beschränkt, offenes Ergebnis erst nach Abschluss (R24) | Nutzeraufträge Monitor-Rotation und Tablet/Zugriffsschutz |
| 2026-12-20 | Rundenfolge WDSF Open als Daten (8.2a, ADR-17): `regeln.runden.wdsfOpen`, Freilose (`gesetztFuerRunde`) erst ab Runde 2, Hinweis im Check-in; Zeilen 12 und 19–24 nach Management 1.2/1.4 korrigiert; Fassungen `wdsf-2025/2026.json` mit unbelegter Herkunft als Annahme vermerkt (Entscheidung offen); Form-Erkennung der Opens noch im Code | Nutzerauftrag „Ja, fertigstellen“ |
| 2026-12-20 | Sternchenpaare DM/RLT (TSO 2027 F I 4.2.4, 4.4.4, 6.5.4.7): `gesetztFuerRunde` 2/3 = ein/zwei Sterne; gesetzte Paare fehlen bis zu ihrer Zwischenrunde, werden dort eingefügt, Kreuzvorgabe der Runde davor minus ihre Zahl; Tabelle 6.5.4.6 nach allen Paaren im Turnier; Vergabetabelle 4.2.4.5 als Daten (`regeln.sternchen.tabelle`, nur Hinweis); Spalte „Gesetzt“ in der Startliste; Annahmen STERN-1 bis STERN-4 | Auftrag Sternchenpaare |
| 2026-12-20 | UX-Prüfung B5/B6/B9/B14/B16: Tastenkürzel im Ablauf, Tablet-Kopplung auch im Turnierfenster (`zeigeTabletDialog` in `digiseite.h`), Zustandsfeld im Turnierfenster, Mehrplatz-Texte ohne „Sperre“, Rückfragen im Ablauf über `bestaetigeRundenErsetzen` | Bericht in der Git-Historie |
| 2026-12-20 | Startgeld (5.2, 7.2, 8.1, 8.11): Gebühr je Turnier, Abweichung je Meldung, Buchungen je Starter nur anhängend, `kern/startgeld.*` mit `berechneStartgeld`, Bedienung im Check-in und Übersicht, Netzbereich `startgeld:<StarterId>` vom Check-in-Arbeitsplatz zum Hauptrechner, Tests `tst_startgeld`, `tst_netzbetrieb`, Selbsttest | Auftrag Startgeldverwaltung |
| 2026-12-20 | Aufstieg durch Beschluss (8.2, Modell `Meldung::beschluss`, `kern/beschluss.*`, optionale Fundstellen-Schlüssel); Nachtrag: Solo/Synchro Duo und TSO 2026 | Auftrag TSO 2027 D 5.5.6 / F I 7.2.4, F III 76.2.4; TSO 2026 F I 7.2.3 |
| 2026-12-20 | Urkunden- und Startnummerndesigner (5.1, 5.3, 8.1, 8.4, ADR-19): `kern/layout.h`, `daten/layoutdatei.*`, `druck/layout.cpp`, `app/designer.*`; Layouts mit Platzhaltern in der Veranstaltungsdatei, Vorlagen im Benutzerordner, Standardlayout = feste Ausgabe, zwei Urkunden je Paar, Tests `tst_layout`, Selbsttest | Auftrag Designer |
| 2026-12-20 | Internet-Export erweitert (5.1 htmlexport, 3 Kontext, ADR-06 Folgen): automatischer Export nach jeder Runde (`app/liveexport.*`, Auslöser `Kontext::rundeAbgeschlossen` aus der Ablaufseite), Textexport aus den HTML-Seiten, eigenes Layout mit Platzhaltern, Schnittstelle `ExportZiel` für einen späteren Upload | Auftrag Internet-Export (Live, Layout, Text); Upload-Abhängigkeit offen beim Nutzer |
| 2026-12-21 | Hochladen nach dem Export (2.1 Randbedingung libcurl/libssh2, 3.2, 5.1 Modul `upload`, 8.10, ADR-06 Folgen, ADR-20, R25): `ServerZiel` mit Abgleichstand, SFTP mit TOFU-Hostschlüssel, FTPES mit Zertifikatsprüfung, Kennwort im Speicher des Systems, Reiter „Hochladen“ im Exportdialog, automatischer Export lädt mit hoch; Paketskripte für macOS (geprüft), Windows und Linux (ungeprüft) | Auftrag Hochladen; Nutzerentscheidung „SFTP und FTPES“ |
| 2026-12-21 | Regel-Engine Schritt 0 (8.2a, ADR-21): mitgelieferte Fassungen eingebettet, Rückfrage/Hinweis bei abweichendem Stand (`pruefeRegelstand`), Feld `revision`, zweite Prüfsumme „Rechengrundlage“, unbekanntes `runde.verfahren` abgelehnt, Lader-Warnungen sichtbar, Tests `tst_vergleichslauf` und `tst_regelpruefsummen` | Entwurf `regel-engine-entwurf.md`, Entscheidungen 3–5 (vorläufig) |
| 2026-12-21 | Regel-Engine Schritt 0 nachgebessert (8.2a): abgelehnte Einbettung und Kennzeichen bleiben beim Speichern/im Netz erhalten, Prüfsumme der Einbettung nachgerechnet (Hinweis bei Abweichung), Kennzeichen „mitgeliefert“ nur mit installierter mitgelieferter Fassung, Datumswechsel fragt auch für WDSF, Turnierteil im Netz ohne Regelwerk-Serialisierung (`turnierNachJson`), Grenze ältere Programmstände dokumentiert | Review Schritt 0 |
| 2026-12-21 | Regel-Engine Schritt 1 (ADR-21): Bausteinkatalog `kern/verfahren.*` (Kennung@Version, Hüllen über Kreuzsumme, Skating, Majorität, AJS), Kern-Weichen über Erfassungsfacette und Baustein, Test `tst_verfahren` mit sinkendem Zähler | Entwurf `regel-engine-entwurf.md` 5.2 Schritt 1 |
| 2026-12-21 | Regel-Engine Schritt 2 (ADR-21): Weichen außerhalb des Kerns auf die Fragen aus Entwurf 5.1, Platzierungsabfragen in `kern/verfahren.h`, öffentliches Ergebnis des Webservers über den Baustein (Lifts, Ausfälle), Ausgaben bytegleich im Vergleichslauf (`tests/daten/vergleichslauf/ausgaben`), Zähler 90 → 14 | Entwurf `regel-engine-entwurf.md` 5.2 Schritt 2 |
| 2026-12-21 | Regel-Engine Schritt 3 (ADR-21): Rangschlüssel mit Richtung (`Rundenteilnahme`, `Rundenergebnis`), Gesamtergebnis mit Platzbereich je Phase, `Runde::phase`/`phasentyp`/`plaetze`/`feldAus` (noch nicht gespeichert), Abfrage `weitergekommene`, Platzierungsabfragen über die Phase, Test `tst_phasen` | Entwurf `regel-engine-entwurf.md` 2.7, 5.2 Schritt 3 |
| 2026-12-21 | Regel-Engine Schritt 4 (ADR-21): Lader Schema 2 (`kern/ablaufdefinition.*`, `daten/regelwerkdatei.cpp`), Bausteinkatalog aller Facetten, Graph- und Bausteinprüfung, Status „offen“ sperrt den Start, impliziter Ablauf `einzel` für Schema 1 (Werte unverändert), Test `tst_regelwerkschema2`, Format in `regelwerk-format.md` | Entwurf `regel-engine-entwurf.md` 5.2 Schritt 4 |
| 2026-12-21 | Regel-Engine Schritt 5 (ADR-21): Engine `kern/engine.*` (Graph-Auswertung, Planungs-/Auswahlbausteine Einzel gekapselt), Phase neuer Runden aus dem Ablauf, Sperre nicht startbarer Abläufe ohne Rückfall, Beispielrechnungen beim Laden ausgeführt, Test `tst_engine`, Zähler 14/7 → 7/1 | Entwurf `regel-engine-entwurf.md` 5.2 Schritt 5 |
| 2026-12-21 | Regel-Engine Schritt 6 (ADR-21, 8.1, 8.2a): Veranstaltungsdatei Format 3 mit Phase, Phasentyp, Platzbereich, Feldherkunft und Bausteinschnappschuss je Runde; Altdateien ergänzt; strenges Laden; Protokollversion 3; Digi-Freigabe mit Bausteinabdruck | Auftrag Regel-Engine Schritt 6 |
| 2026-12-21 | Regel-Engine Schritte 7 und 8 (ADR-21, 5.2): Bausteinsicht Kern, Bezeichnungen je Wettbewerbsart in Druck/HTML/App, Entscheidungsdialog der Turnierleitung (`app/entscheidungsdialog.*`, Vermerk), Abschnitt „Regelgrundlage“ und Vermerk „Regelstand“ im Turnierbericht, Bausteinvergleich beim Koppeln ohne Protokollanhebung, Kleinfunde AJS/DQ, Fassungsrückfrage, Rücknahme, leerer Artname; `docs/neue-wettbewerbsart.md`, Schema 2 in `regelwerk-format.md` | Auftrag Regel-Engine Schritte 7/8 |
| 2026-12-21 | Regel-Engine: Nachbesserung nach Review (ADR-21, 8.1): Sperre bei Abweichung vom Kernverhalten, `ausRegeln` nur mit `einzel-tso-schnitt@1`, keine feste 6, strengeres Laden, Kataloge zeigerstabil; „Regelgrundlage“ in der Vergleichslauf-Referenz; Regelstand-Vermerk nur in offenen Turnieren; Bezeichnungen fertig | Review-Funde und Entscheidungen des Auftraggebers |
| 2026-12-21 | Ablaufplan (5.2, 5.3, 8.4): Graph und Layout im Kern (`kern/ablaufplan.*`), Zeichnung und Druckstück (`druck/ablaufplan.cpp`, nicht im Katalog, englisch über „Ablaufplan|…“-Begriffe), Ansicht `app/ablaufplanansicht.*` aus Veranstaltungs- und Ablaufseite; Rundentabelle merkt Starterbereich und Zielgröße zur Anzeige (`planungsbereiche`, `planungsstarter`); Tests `tst_ablaufplan`, `tst_druck::ablaufplan`, Selbsttest | Auftrag Ablaufplan |
| 2026-12-21 | Equality-Paare (5.2, Paket 1): `kern/equality.*`, Modell `Starter::zulassung`, Regelblock `regeln.equality` in `dtv-tso-2027.json` (Revision 2, Schema 1/2), Hinweise in Starterformular, Check-in, Prüfschritt und Hinweisliste, Kennzeichen „(Equality)“ mit Legende in Druck und HTML (nur wenn vorhanden), keine Aufstiegswertung (Beschluss, ESV, Aufstieg), ESV-Hinweis; Annahmen AP1.1–AP1.10 | Auftrag Paket 1, TSO 2027 Anhang 8 |
| 2026-12-21 | Doppelstart (5.2, Paket 1): `kern/doppelstart.*`, Regelblock `regeln.doppelstart` in `dtv-tso-2027.json` (bleibt Revision 2, Prüfsummen nachgezogen; Schema 1/2), Hinweise in Starterformular, Check-in und Hinweisliste, Kennzeichen in Starterliste und Check-in, ESV `starter[].startgruppe/startklasse` aus dem Startbuch; Annahmen AP1.11–AP1.19 | Auftrag Paket 1, TSO 2027 F I 5.3, Anhang 6 |
| 2026-12-21 | Kombiniertes Turnier (5.2, Paket 1): `kern/kombiniert.*`, Regelblock `regeln.kombiniert` in `dtv-tso-2027.json` (bleibt Revision 2, Prüfsummen nachgezogen; Schema 1/2), Format 3 additiv (`turniere[].kombination`, `meldungen[].ursprung`, strenges Laden), Verknüpfen im Schritt „Prüfung“, Genehmigung als Startsperre, Partnerturnier gesperrt, Teillisten in Ergebnisliste und HTML (de/en), Vermerk im Turnierbericht, ESV `kombiniertMit`/`platzTurnier` je Ursprungsturnier; Annahmen AP1.20–AP1.27 | Auftrag Paket 1, TSO 2027 F I 6.1/6.2, 7.1.10 |
| 2026-12-21 | Mehrplatz Sperrbereiche (7.2, R3; `mehrplatz.md` V8 geändert, 6, 7.1, 12): Text-Schlüssel in `netz/sperrverwaltung.*`, Auftragsprüfung im Dienst, Kopf-Ausschnitte `kopf:veranstaltung|flaechen|turniere` in `app/netzbetrieb.*`, Seiten-Sperre mit Hinweis im Hauptfenster, „Bearbeitung freigeben …“ im Netzwerkstatus; Tests `tst_netzlogik`, `tst_netzbetrieb`, Selbsttest | Nutzervorgabe Exklusivzugriff im Netzbetrieb |
| 2026-12-21 | Mehrplatz Sperrbereiche, Nachtrag: Turnierseite und Startliste am Arbeitsplatz mit `turnier:<id>` bearbeitbar, Hauptrechner übernimmt das Turnier (`Hauptfenster::uebernehmeTurnier`); Starterdaten aus der Startliste am Arbeitsplatz gesperrt (`Kontext::starterGesperrt`); 7.2, `mehrplatz.md` 7.1/12; Tests `tst_netzbetrieb`, Selbsttest | Nutzerentscheidung „Turnierseite und Startliste am Arbeitsplatz“ |
| 2026-12-21 | Mehrplatz Sperrbereiche: Störfälle nach Prüfung behoben (`mehrplatz.md` 6.1, 7.1, 10): Sicherung des aktuellen Arbeitsstands bei Ablehnung, Stand-Marken `kopf:<x>` gegen veraltete Aufträge, Anwendbarkeitsprüfung vor dem Einordnen, Sperre gelöschter Turniere entfernt, kein Verlust-Melden vor der Antwort, Geistersperren freigegeben, Turnier löschen nur mit Sperre, Kennung statt Name; 30-s-Frist in Kommentaren und Doku | Befunde Netzwerk-Prüfer, Nutzerauftrag „beheben“ |
| 2026-12-21 | Mehrplatz Prüfliste der nicht übertragenen Eingaben (5.1, 7.2; `mehrplatz.md` 6.1, 7.1, 7.2 neu, 12 Nr. 6): `app/pruefliste.*`, Dialog am Netzwerkstatus, Übernehmen nur mit Sperre über den Auftragsweg, Ablage mit Vermerk nach Bestätigung; Sicherungsdateien mit `bereich`, `rechner`, `hauptrechner`; Tests `tst_netzbetrieb`, Selbsttest | Auftrag Prüfliste für `nicht-uebertragen/` |
| 2026-12-21 | Systemnahes Aussehen (8.12, ADR-23): native Qt-Stile, Farbtabelle `app/systemfarben.*` mit Hell/Dunkel und Wechsel zur Laufzeit, keine Stylesheets auf Knöpfen, Mac-Muster (Programmmenü, Sheets, vereinheitlichte Werkzeugleiste), Testschalter `TANZTURNIER_FARBSCHEMA` | Auftrag „Mac-App auf dem Mac, Windows-App unter Windows, Hell und Dunkel“ |
| 2026-12-24 | Lizenzmodell (ADR-26): EUPL 1.2, Verbandsanbindung mit Lizenzschlüssel; Fremdformat-Werkzeug und nicht öffentliche Unterlagen aus dem Repository entfernt | Auftrag „Open Source veröffentlichen“ |
| 2026-12-24 | Eigene HTTP-Schicht `src/http` statt Qt HTTP Server (5.1, 2.1, ADR-27), Test `tst_http` | Lizenz (ADR-26), Nutzerauftrag |
| 2026-12-24 | Lizenzprüfung und Lizenzgenerator `src/lizenz` (5.1, ADR-28), Dialog „Lizenz“ im Menü „Hilfe“, Tests `tst_lizenz`, Selbsttest. Schlüssel 25 Zeichen, Name getrennt | Nutzerauftrag |
| 2026-12-24 | Urkunden- und Startnummerndesigner im Menü „Drucken → Gestaltung“ (`Hauptfenster::oeffneDesigner`); das gewählte Layout bleibt, gewählt wird im Druckdialog; Selbsttest | Nutzerauftrag |
| 2026-12-25 | Lizenzmodell (ADR-26, ADR-28): Herunterladen von ESV und WDSF frei, Versand an die ESV nur mit Programmlizenz (Modul DTV) für den Turniertag; Hinweise beim Herunterladen, in der Statuszeile und beim Senden; Selbsttest | Nutzerauftrag |
| 2026-12-25 | Startnummern-Vorlagen Standard, WDSF Standard, WDSF Kinder, beide WDSF-Karten auch mit Werbefläche (8.4), Vorgabe ist Standard statt formatfüllend; Tests `tst_layout` | Nutzerauftrag, WDSF Number Cards 2027 |
| 2026-12-25 | Turnierstand: Mit dem Endergebnis gilt ein Turnier in Listen und Übersichten als „fertig“ und zählt als erledigt (`anzeigestand`, `endergebnisSteht`, `standText`; Kurzstand „Turnierende offen“ oder „Platz 1 geteilt“). „abgeschlossen“ heißt nur, was mit „Turnier abschließen“ beendet ist. `turnierstand` und `ablauf.zustand` bleiben maßgeblich für Digi-Freigabe, Korrektursperre, Saalmonitor, Tablet der Turnierleitung und Videoausgabe: Das Ergebnis geht erst mit „Turnier abschließen“ an den Saal. Der HTML-Export veröffentlicht wie bisher schon mit „Weiter“ aus dem Endrundenergebnis (`html-export.md`). ESV-Datei im Schritt Turnierende ist das Endergebnis (`endergebnisFuerUnterlagen`), vorher ein Zwischenstand. Die Übersicht nennt Turniere ohne Turnierende. WDSF-Übernahme vergangener Turniere mit Endrunde schließt ab | Nutzerauftrag |
| 2026-12-25 | Startnummern (5.1): Vergabe je Turniertag, getrennte Nummernkreise für Paare, Einzelstarter und Teams, Seite „Starter“ mit „Startnummern vergeben“, Einstellungen unter „Veranstaltung“, dreistellige Nummern zuerst für Starter der WDSF-Turniere; Tag und Starterart auf mehrdeutigen Startnummern; `kern/startnummern.*`, `app/startnummerndialog.*`, Datei additiv (`"jeTag"`, `startnummernWdsfZuerst`, `startnummernUebrigeAb`), veranstaltungsweiter Druck mit einem Blatt je Starter | Nutzerauftrag, WDSF Rules D.4.5 |
| 2026-12-25 | HTML-Export: Tabelle „was erscheint wann“ (Inhalt je Turnierphase) im Exportdialog, gemerkt je Veranstaltung; Endergebnis wahlweise erst mit „Turnier abschließen“ (`ergebnisErstNachAbschluss`), für Export von Hand und automatisch gleich | Nutzerauftrag |
| 2026-12-25 | Updates (5.1, ADR-30): Modul `src/update`, Suche beim Start und im Menü, Einspielen mit Neustart, Hochladen per FTPS aus den Paketskripten, `download.tanzturnier.app`; Test `tst_update`, `docs/updates.md` | Nutzerauftrag |
| 2026-12-25 | Linux-Paket `.deb` (7.1): Qt bleibt im Paket, übrige Bibliotheken als Abhängigkeiten; x86-64 geht über `paketablage` als `linux-deb` auf den Download-Server (ADR-30); Architektur in `pruefen.sh` wählbar; Abbruch, wenn sich der Quellstand während des Baus ändert | Nutzerauftrag |
| 2026-12-25 | Digi-App: Suche per DNS-SD und verschlüsselte Verbindung zu allen Turnierrechnern, PIN-Freigabe je Turnier, feste Bindung und Zuordnung, Digi-Übersicht (3.2, 4, 5.1, 6.3, 7, 8.7, Q11, R5, ADR-04 ergänzt, ADR-31 neu); Module `digisuche`, `digiverbindungen`, `app/digiuebersicht`; Tests `tst_digisuche`, `tst_digiverbindungen`, `ZentraleTest` | Nutzerauftrag |
| 2026-12-25 | Digi-Kommunikation als eigenes arc42-Dokument `digi-kommunikation.md`, Verweis in 6.3 | Nutzerauftrag |
| 2026-12-25 | Digi-Kommunikation: Abgabe wird erst nach dem Speichern quittiert, Tausch eines Digis ohne Rückfall auf ältere Eingaben, Kennung der App je Rechner, kein Gerätestatus mehr auf dem offenen WebSocket (`digi-kommunikation.md`, DK-1 bis DK-3) | Nutzerauftrag |
| 2026-12-25 | Werten im Browser abschaltbar, dann nur noch die Digi-App über TLS (8.7, Q11, R5; `digi-kommunikation.md` 6.3) | Nutzerauftrag |
| 2026-12-25 | Digi-App Android: Wertungsmaske nativ, Neustart ohne Turnierrechner, Versionsprüfung (6.3, ADR-04 und ADR-31 ergänzt, ADR-32 neu; `digi-kommunikation.md`); Tests `WertungTest`, `ProbelaufTest`, `tests/digi-ablauf.json`. iOS folgt | Nutzerauftrag |
| 2026-12-25 | Digi-App iOS: Wertungsmaske nativ, WebView entfernt, Anfragen über das Network-Framework (6.3, ADR-32; `digi-kommunikation.md`); Tests `WertungTests`, `app_texte`. In Xcode noch nicht gebaut | Nutzerauftrag |
| 2026-12-26 | Linux-Pakete `.rpm` und AppImage (2.1, 7.1): schlankes libcurl mit libssh2 im Paket, eigener Kopf und `AppRun` für das AppImage, Hochladen erst, wenn alle Linux-Pakete fertig sind | Nutzerauftrag |
| 2026-12-26 | Updates im lokalen Netz teilen (3.2, 5.1, ADR-33): Bibliothek `updatespiegel`, `netz/rundruf` aus `UdpKanal` herausgelöst, Menüpunkt „Updates im lokalen Netz teilen“, Paket nach „Downloads“ laden; Test `tst_updatespiegel` | Nutzerauftrag |
| 2026-12-26 | Hauptrechner gibt die Programmversion vor (ADR-34, `mehrplatz.md` 4 und 5.1a, `docs/updates.md`): Feld `programm` in Ankündigung und Anmeldung, `<version>.json` auf dem Server, mehrere Versionen je System in der Ablage, Version im Netzwerkstatus; Tests in `tst_netzbetrieb`, `tst_netzverbindung`, `tst_netzlogik`, `tst_updatespiegel` | Nutzerauftrag |
| 2026-12-26 | AppImage läuft ab glibc 2.34 (7.1): glibc und libstdc++ als Reserve im Paket, Start dann über den mitgelieferten Lader | Fehlermeldung von AlmaLinux 9.9, Nutzerauftrag |
| 2026-12-26 | WDSF-Lizenzen an Wertungsrichtern und Turnierleitung (`schnittstelle-wdsf.md` „Bestand herunterladen und Lizenzen prüfen“): Feld `wdsfLizenzen` in der Datei (additiv), Abfrage beim Eintragen der MIN und nach der ESV-Antwort (`WdsfMinPruefer`), Sammelabruf und Spalte (`WdsfLizenzspalte`), Personalplanung nutzt den gespeicherten Stand; Tests `tst_speicher`, Selbsttest | Nutzerauftrag |
| 2026-12-26 | Paketvorrat sichtbar (ADR-33, `docs/updates.md`): Anzeige in der Statusleiste und Übersicht je System; `Updatevorrat` fragt erst alle Verzeichnisse ab und führt je System einen Stand | Nutzerauftrag |
| 2026-12-26 | Ein Unterordner je Veranstaltung, vorhandene Dateien werden eingeordnet (8.3, ADR-02 ergänzt, ADR-35 neu); Test `tst_ordner` | Nutzerauftrag |
| 2026-12-26 | Werkzeugleiste auf dem Mac zeigt nur Knöpfe, die etwas bewirken (8.12, `NativRahmen::zeigeAktionen`); Sprachauswahl der Startseite als Auswahlfeld des Systems | Nutzerauftrag |
| 2026-12-26 | Sprachwechsel auf der Startseite ohne Programmneustart (8.9): neues Hauptfenster im laufenden Programm (`main.cpp`, `docs/mehrsprachigkeit.md`) | Nutzerauftrag |
| 2026-12-26 | Videoausgabe als Eintrag der linken Leiste unter „Zeitplan“ (`Seitenart::Video`, öffnet das Steuerfenster; die Seite bleibt gewählt); der Menüpunkt bleibt | Nutzerauftrag |
| 2026-12-26 | Aufteilung auf mehrere Repositories: Lizenzgenerator nach `lizenzgenerator` (bindet `src/lizenz/lizenz.*` als Submodul ein), Download-Seite nach `webseite`. `paketablage` lädt nur noch Pakete und Verzeichnisse hoch. Die Digi-App (`mobil`) bleibt bewusst hier, damit sie immer zur Software passt (5.1, ADR-28, ADR-30) | Nutzerauftrag |
| 2026-12-26 | Digitale Wertung: Der Turnierrechner gibt jedem Gerät genau eine Runde vor (`vorgabe` in `/api/digi/v1/auftrag`, `DigiDienst::vorgabe`), die Rundenauswahl in Web-Maske und Apps entfällt. Additiv, `kDigiSchnittstelle` unverändert; ohne das Feld gilt die erste offene Runde (`digitale-wertung.md`) | Nutzerauftrag |
| 2026-12-26 | iOS-App: Workflow `testflight` baut bei Änderungen auf `main`, lädt zu TestFlight hoch und gibt für die externe Gruppe frei (`digi-app.md`) | Nutzerauftrag |
| 2026-12-26 | Pakete für macOS, Linux, Windows und Android aus GitHub Actions (`paket.yml`, 7.1, ADR-30 ergänzt): Tests einmal unter Linux, gemeinsames Hochladen erst, wenn alles grün ist, von Hand nur in den Unterordner `test`; Windows-Paket mit libcurl; R2 neu gefasst | Nutzerauftrag |
| 2026-12-27 | iOS-App im Workflow `paket` statt in `testflight` (7.1): gleicher Commit wie die übrigen Systeme, zu TestFlight erst nach dem Hochladen der Pakete (`digi-app.md`) | Nutzerauftrag |
| 2026-12-27 | Digi-App: Trainingsmodus ohne Turnierrechner (`digi-app.md`), eine Übung je Wertungsmodus aus `mobil/gemeinsam/training.json`; `Wertung` und Maske unverändert die echten, Netz und Ablage nachgestellt (`Training.kt`, `Training.swift`) | Nutzerauftrag |
| 2026-12-27 | Videovorlagen, Bedienung für Ungeübte (ADR-29): Mehrfachauswahl und Gruppen (`gruppe`), Fassungen eines Teils (`fassung`), Teile, die einer Fläche nach Text folgen (`folgt`), Klarnamen der Platzhalter, Zerlegen der mitgelieferten Einblendung ohne Verlust von Lage und eigenen Elementen, Anleitung über dem Bild; Bedienprobe `--video-bedienen` mit `werkzeuge/video-bedienen.py` und Prüferrolle `pruefer-video-laie`. |
| 2026-12-27 | Fehlerberichte (3.2, 5.1, 8.6, 8.8, ADR-36 neu): Modul `src/diagnose`, „Hilfe → Problem melden“, „Verbindung prüfen“, „Fernwartung“, Protokolle der Digis und Arbeitsplätze, Empfänger im Repository `webseite`, Symbole je Version aus der CI; Tests `tst_diagnose`, Selbsttest | Nutzerauftrag |
| 2026-12-27 | Entwurf ADR-37 „KI-Assistent über einen eingebauten MCP-Server“ samt Ergebnis des Vorabtests, freigegeben am selben Tag | Nutzerauftrag, Nutzerentscheidung |
| 2026-12-27 | KI-Assistent Stufe 1 (5.1 Modul `assistent`, 8.8, R26, ADR-37 „Umsetzung“): Videoeinblendungen vorschlagen, prüfen, ansehen, übernehmen und zurücknehmen; `docs/assistent.md`, `docs/videovorlagen.md` „Werte und Vorgaben“; Tests `tst_assistent`, `assistent_werkzeuge` | Nutzerauftrag |
| 2026-12-27 | KI-Assistent Stufe 2 (5.1, 8.8, ADR-37 „Umsetzung der Stufe 2“): Fragen zur Bedienung und zum Stand, nur lesend; `docs/hilfe-turniertag.md` neu; Selbsttest gegen Personendaten in Kernmeldungen | Nutzerauftrag |
| 2026-12-27 | ADR-37 „Einrichtung durch den Anwender“: Knopf „Mit ChatGPT verbinden“; Tests in `tst_assistent` und `assistent_werkzeuge` | Nutzerauftrag |
| 2026-12-27 | KI-Assistent Stufe 3 (5.1, ADR-37 „Umsetzung der Stufe 3“): Turniere, Flächen und Zeitplan aus einer Ausschreibung vorschlagen, als Ganzes übernehmen und zurücknehmen; Feld `erwartetePaare` (`docs/zeitplan.md`); Vermerk „Assistent“ im Turnierbericht | Nutzerauftrag |
| 2026-12-27 | Regel-Engine (ADR-21, Entwurf 2.4a, 2.6, A10.31–A10.34): zulässige Wertungen je Runde (`weitereWertungen`), Übergangsbedingung `wertung`, Einzel als Ablauf in `dtv-tso-2027` und `wdsf-2027` (Revision 5, `"fuehrung": "einzel"`), Übersicht aller Abläufe; Einzel rechnet gleich (Vergleichslauf: nur Revisionszeilen), Test `tst_wertungsarten` | Nutzerauftrag „Engine erweitern“ |
| 2026-12-27 | Digitale Wertung: Die PIN-Freigabe ist die einzige Freigabe. „Runde freigeben“ und „Runde sperren“ entfallen, die Runde öffnet sich mit „Wertungen erfassen“ (`DigiDienst::oeffneLaufendeRunden`), zurückgenommene PINs schließen sie; AJS-Tänze nach dem ersten weiter von Hand (6.3, `digitale-wertung.md`) | Rückmeldung eines Anwenders |
| 2026-12-27 | Klasse E mit einem Tanz (8.2): Feld `anzahl` bei `taenzeJeKlasse`, TSO 2026 Revision 2 und TSO 2027 Revision 6; Vorbelegung auf der Turnierseite und beim ESV-Import, Hinweis im Ablauf, Abgleich berichtigt; andere Klassen unverändert, Test `tst_eklasse` | Fehler im Abgleich mit der TSO |
| 2026-12-28 | Reiter „Digis“ entfällt: Rundenteil in der laufenden Runde, Turnierteil im Dialog „Digis einrichten …“ (5.3); Selbsttest | Nutzerauftrag |
| 2026-12-28 | Reiter „Ablauf“ entfällt, der geführte Ablauf steht in „Check-in“, im Reiter der laufenden Runde und in „Abschluss“ (5.3); AJS-Ergebnis im Rundenreiter; Selbsttest | Nutzerauftrag |
| 2026-12-27 | Rundenreiter im Turnierfenster (5.3) statt Auswahlliste im Reiter „Runden“; Rundenplan der Rundenseite auch für WDSF-Turniere (`rundenplanDesTurniers`), bisher „kein Vorschlag“; Tests `tst_zeitplan`, Selbsttest | Nutzerauftrag |
| 2026-12-27 | Tänze der Klasse D (8.2): Ein neues Turnier wird ohne Wiener Walzer angelegt (`vorlageTurnier`, jetzt im Kern), der Klassenwechsel zieht die Tänze auch zwischen D und den übrigen Klassen mit; eigene Auswahl, Turniere mit Runden und bestehende Dateien unverändert, Test `tst_eklasse` | Neues Turnier meldete sofort „Tänze weichen vom Regelwerk ab“ |
| 2026-12-27 | Solo und Synchro Duo Standard/Latein (TSO 2027 F III, `dtv-tso-2027` Revision 7): eigene Regeln je Wettbewerbsart (`Wettbewerbsart::eigeneRegeln`, `Regelwerk::fuerWettbewerbsart`), Zusammenlegungen, Fundstellen je Art; Paare rechnen gleich (Vergleichslauf: nur Revisionszeile); Test `tst_solosynchro` | DTV-Sportkommission, Beschlüsse 129–131 |
| 2026-12-27 | Ligatabelle JMC über mehrere Veranstaltungsdateien (TSO I 23.1, Beschluss 139): `src/kern/ligatabelle.*`, `src/daten/ligadatei.*` (`*.liga`), `src/druck/ligatabelle.cpp`, „Turnier → Ligatabelle …“; Block `rangliste` in `dtv-tso-2027` (Revision 6), Auslegungen in `wettbewerbsarten/jmc.md` Abschnitt 9; Test `tst_ligatabelle` | Nutzerauftrag, Lücke 4 in `sk-beschluesse.md` |
| 2026-12-28 | Check-in über das Netz und Check-in-Platz (5.3, 8.11, `mehrplatz.md` §5.3): Buchungen `checkin:<…>` für Paare, Nachmeldungen und Wertungsrichter, auch in fremd gehaltene Turniere; `tanzturnier --checkin` mit eigener Verknüpfung. Netz: stehende Verbindung bleibt bei zwei Adressen des Hauptrechners; Turnier-Aufträge von vor einem Neustart des Hauptrechners nur bei gleichem Stand; Tests `tst_checkin`, `tst_netzbetrieb`, Selbsttest | Nutzerauftrag |
| 2026-12-28 | Self-Service-Check-in im Browser (5.3, `docs/checkin-terminal.md`): `/checkin` mit eigener Kopplung, `src/server/checkinterminal.*`, „Turnier → Check-in-Terminal …“, Buchung am Hauptrechner über `Netzbetrieb::checkinEinordnen`. Eigene Startdatei „Tanzturnier Check-in“: Windows-EXE neben dem Programm, kleine App in der DMG, Befehl `tanzturnier-checkin` unter Linux; Tests `tst_terminal`, `tst_netzbetrieb`, Selbsttest | Nutzerauftrag |
| 2026-12-28 | Gedruckte Check-in-Codes mit geheimem Zusatz (`checkincodeStarter`, `pruefeCheckincode`, `src/kern/sha256.*`), neues Feld `checkin.codeSchluessel` in der Veranstaltungsdatei (additiv, alte Dateien bekommen es vor dem ersten Drucken der Codes oder Koppeln eines Terminals am Hauptrechner). Terminals zeigen nur Paare der letzten Suche. Tests `tst_checkin`, `tst_terminal` | Codes ließen sich am Terminal durch Hochzählen erraten |
| 2026-12-28 | Fenster „KI-Assistent“ vereinfacht (ADR-37 „Einrichtung durch den Anwender“): drei Aufgaben zum Anhaken statt Stufen, Schritte erst nach dem Einschalten, ausführlicher Datenschutz zum Aufklappen, Neustart als Schrittfolge; geprüft von zwei unerfahrenen Anwendern an Bildern | Nutzerauftrag |
| 2026-12-28 | Zertifizierung DTV und WDSF als Behave-Szenarien (`tests/behave/zertifizierung`), je Punkt der Kataloge mindestens eins. Schalter `--zertifizierung-pruefstand` steuert dafür das echte Hauptfenster (`src/app/zertifizierungspruefstand.*`), spricht nur mit Nachbauten auf demselben Rechner und arbeitet in einem Wegwerfordner; `esv_testserver` und `wdsf_testserver` lassen sich über die Eingabe stellen (`src/http/attrappensteuerung.h`) |
| 2026-12-28 | ESV-Ergebnis für Formation Standard/Latein, dazu JMC und Small Group (`src/esv/ergebnis.cpp`, `zuordnung.cpp`): Tanz nach Turnierart, A- und B-Finale, Stichrunden als PSR. Rechenweg unverändert; Zuordnung und Annahmen in `schnittstelle-esv.md` 8.12 |
| 2026-12-28 | Digi: „L“ in jeder DTV-Runde (`DigiBogen::lifts` → `Runde::lifts`), geteilter letzter Platz auch nach DTV, AJS ohne vorbelegten Bruchteil, Solotanz Starter für Starter (`heats()` in Seite und Apps), Trainingsmodus nach 3 s und jederzeit abbrechbar | Rückmeldung aus dem Test |
| 2026-12-29 | Formation in `dtv-tso-2026` (Revision 3, jetzt Schema 2) und Breitensportwettbewerb `BSW` in beiden DTV-Fassungen (`dtv-tso-2027` Revision 8); Vorträge nie in Gruppen, „Startfolge festlegen …“ im Schritt „Rundenermittlung“ statt unter „Sonderfall …“; Annahmen F-B1 und F-B2 in `wettbewerbsarten/formation.md`; Tests `tst_formation`, `tst_esvclient`, Selbsttest `startfolge` | Nutzerauftrag, Formationsturnier ließ sich nicht durchführen |
| 2026-12-29 | Startfolge des Großen Finales schon vor dem Kleinen (Schritt „Rundenermittlung“); `BSW` auch für Einzel, ohne ESV, Aufstieg und Startbuch (`istBreitensportwettbewerb`); Spalte „Ersatz“ auch bei Regelwerken ohne Formation; Tests `tst_formation`, `tst_aufstellung`, Selbsttest `startfolge` | Nutzerauftrag |
| 2026-12-29 | Videoausgabe: Browserquelle für OBS und vMix, Bedienseite im Browser mit Vorschau und Freigabe (ADR-38, `docs/videoausgabe.md`); `--video-signale browser`, Szenarien `12-bedienseite` | Rückmeldung aus der Praxis |
| 2026-12-29 | Formationen beginnen immer mit der Vorrunde (`dtv-tso-2026` Revision 4, `dtv-tso-2027` Revision 9; Annahmen F-A13, F-A23), Verzicht bei kleinen Feldern nach Wahl; „Runde stornieren …“ (`storniereRunde`); ebenso die WDSF-Teams mit Vorrunde (`wdsf-2027` Revision 7); Tests `tst_formation::beginn`, `stornieren`, Selbsttest `startfolge` | Rückmeldung aus der Erprobung |
| 2026-12-29 | Videoausgabe: OMT (Open Media Transport) als weiterer Signalweg neben NDI (Nachtrag in ADR-25, `docs/videoausgabe.md`); `--video-signale omt`, `tests/attrappe_omt.cpp`; `libomt` und `libvmx` liegen den Paketen bei (`paket/omt`) | Nutzerauftrag |
| 2026-12-29 | ESV-Import: Überschneiden sich die Startnummern der ESV zwischen Turnieren, zählt jedes Turnier für sich (`StartnummernModus::JeTurnier`); Nummern der ESV gehen vor selbst vergebenen; Test `tst_esvclient::startnummernJeTurnier` | Rückmeldung aus der Erprobung |
| 2026-12-29 | Fehlerberichte auch bei `--video-bedienen` (ADR-36, `docs/diagnose.md`); der Wächter sucht den macOS-Absturzbericht im Benutzerkonto statt in `HOME`; Layout-Designer und Startgeld-Dialog schließen sich vor dem Abbau ihrer Daten; Test `tst_diagnose::waechter(speicher)` | Absturz ohne Fehlerbericht, Nutzerauftrag |
| 2026-12-29 | Videoausgabe: Knöpfe und Tasten blenden direkt ein und aus, Vorschau nur noch im Vorschau-Modus; Buchstaben statt F-Tasten, einstellbar (`videotasten.cpp`, `video/tasten`); nicht verfügbare Einblendungen gesperrt (`VideoSteuerung::fehltFuer`); Szenarien `06-fahren` | Rückmeldung aus der Praxis |
| 2026-12-29 | Startgelder für mehrere Turniere auf einmal festlegen (5.2, 8.11): `startgeldzuweisung.*`, `setzeStartgelder`/`startgeldfolgen` in `kern/startgeld.*`; Tests `tst_startgeldzuweisung`, `tst_startgeld`, Netz-Selbsttest | Nutzerauftrag |
| 2026-12-29 | Lange Namen kürzen an einer Stelle (`src/kern/namensform.*`): Doppelnamen kurz, Nachnamen auf 10 Zeichen, Initialen bei gleichen Nachnamen, freiwilliger Kurzname je Starter (`Starter::kurzname`, additiv); für Videoausgabe und schmale Webtabellen; `docs/namenskuerzung.md`, Test `tst_namensform` | Nutzerauftrag |
| 2026-12-29 | Ersatz und Tausch von Wertungsrichtern nach Turnierbeginn auch ohne benannte Chairperson: Warnung statt Sperre (`Ersatzregel::OhneChairperson`), Pflichtangabe „Entschieden von“ (`Gerichtswechsel::entschiedenVon`, kein neues Feld), Vermerk; Druck und HTML nennen Ersetzte „ersetzt“ statt „ausgefallen“ (`wertungsrichterErsetzt`) | Nutzerentscheidung |
| 2026-12-29 | WDSF: Zahl der Wertungsrichter bleibt gleich (Annahme aus der Praxis). `ausgefalleneOhneErsatz` nennt, wer ohne Ersatz fehlt; `setzeErsatzwertungsrichter` lässt für ihn noch jemanden einrücken; Hochladen mit 0 bei absoluter Wertung. Gerechnet wird weiter nur mit den übrigen, DTV-Turniere unverändert, kein neues Dateifeld | Nutzerentscheidung |
| 2026-12-29 | Mac-Paket: Signieren mit „Developer ID“ und Notarisieren, sobald das Zertifikat hinterlegt ist (`paket/mac/paket.sh`, `docs/bauen.md`); Kennung `de.tanzturnier.tanzturnier`; Verknüpfung „Programme“ in der DMG. Update aus der DMG oder aus App Translocation installiert nach „Programme“, statt nur herunterzuladen; gescheiterter Tausch meldet sich (`docs/updates.md`); Test `tst_update` | Rückmeldung aus der Praxis |
| 2026-12-29 | Windows-Paket: Signieren mit einem Zertifikat von Certum vorbereitet (`paket/windows/signieren.ps1`, `zertifikat.ps1`, `docs/bauen.md`); ohne Zugang bleibt es unsigniert | Nutzerauftrag |
| 2026-12-29 | Veranstaltung prüfen (5.3, `docs/veranstaltung-pruefen.md`): `src/kern/veranstaltungspruefung.*` sammelt die Befunde aller Turniere, Fenster `pruefungsfenster.*`; Prüfung vor dem Start als Liste mit Thema (`starthindernisse`, `starthinweise` in `ablauf.h`), Ausgabe des Ablaufs unverändert (Vergleichslauf); Tests `tst_veranstaltungspruefung`, Selbsttest | Rückmeldung aus der Praxis |
| 2026-12-29 | Freie Fenster (5.3): Hauptfenster, Turniere, Check-in, Videoausgabe, Druckdialog und Ligatabelle lassen sich wechseln, ohne ein Fenster zu schließen (`freiesfenster.*`); Menü „Fenster“ auf allen Systemen; Tests `tst_freiesfenster`, `fensterwechsel`. Unter Windows noch nicht gelaufen | Rückmeldung aus der Praxis |
| 2026-12-29 | Grafiksätze von DTV und WDSF mitgeliefert, Vorlage je Turnier mit Vorschlag, neue Platzhalter (Startnummer, Nation, Punkte und Platz im Kiss and Cry), PNG-Grafiken aus einem Ordner einlesen (ADR-29) | Nutzerauftrag |
| 2026-12-29 | „Aufstellungen aus der ESV …“ vor jeder Runde: sieht für alle Teams nach, wer online aufgestellt hat, übernimmt nur diese (`schnittstelle-esv.md` 9.5c); auch ohne das Kennzeichen `digitaleStartaufstellung`, wenn Turnier und Team aus der ESV stammen; Tests `tst_aufstellung::digital`, Selbsttest | Rückmeldung aus der Erprobung |
| 2026-12-29 | Unterlagen im Ablauf: Auswahl „Aktueller Schritt“, „Turnier gesamt“ oder Runde (`AblaufSeite::fuelleUnterlagenWahl`, Angebot aus `Druckauswahl`); „Druckeinstellungen …“ (`DruckeinstellungenDialog`, `druckvorgaben`, je Rechner unter `druck/`) gelten für alle Druckwege; ein Turnierbericht mitten in den Runden gilt nicht mehr als erstellt (`ausdruckZaehlt`) | Rückmeldung aus der Praxis |
| 2026-12-29 | Zahl der Wertungsrichter vor dem Start (8.2, `docs/wettbewerbsarten/formation.md`): DM, Deutschland-Cup, Rangliste und DM Solo mit zu wenigen sperren den Start (TSO D 8.1.8 gilt dort nicht); Formation und Solo-Formation nur mit gerader Zahl, eine andere gerade nach Genehmigung (D 8.1.9); WDSF ohne D 11.10. Neues Feld `ablauf.genehmigteZahl` in der Veranstaltungsdatei; die Sperre gilt bis zum Check-in, solange nichts gewertet ist, danach roter Hinweis. Unter drei hält auch die erste Runde an. Der Vermerk entsteht beim Auswerten der ersten Runde aus deren Wertungsgericht, auch bei gerader Zahl im Einzel und unter der Mindestzahl der WDSF. Der Dialog „Wertungsrichter fällt aus“ und die Turnierdaten nennen dieselbe Regel, der Haken am Turnierende verlangt „wer, wann“. WDSF: unter der Mindestzahl roter Hinweis ohne Sperre; Pflicht ist die Chairperson statt Turnierleiter und Beisitzer. Breitensport: neutrale Hinweise statt Fehler nach der TSO. Wer in der Startaufstellung eines Teams steht, gilt auch im Turnierfenster als tanzend (D 11.10). Vergleichslauf: nur in den fünf WDSF-Ausgaben ohne benannten Turnierleiter entfällt dessen leere Unterschriftszeile, weil er dort freiwillig ist; Rechenwerte unverändert. Tests `tst_auswertung::wertungsrichterzahl…`, `tst_sonderfaelle::wertungsrichterzahlGenehmigung`, Szenarien `ablauf/wertungsrichterzahl.feature` | Regelprüfung von „Veranstaltung prüfen“ |
| 2026-12-29 | WDSF: AJS 24 (`onScaleSkating`, `ajs-skating@1`, `wdsf-2027` Revision 9) als Vorgabe der absoluten Wertung im Einzel: Werte werden Kreuze oder Plätze, gewertet nach Skating; AJS 3.0 unverändert in `ajsWeitere` und je Runde wählbar, laufende Turniere behalten ihren Stand (`docs/wdsf-ajs24.md`); Tests `tst_ajs24`, `tst_wdsf::hochladenAjs24`, Szenarien der Zertifizierung | Nutzerauftrag |
| 2026-12-29 | ESV nur noch Fassung 2.0: 1.6.2 samt Prüfsumme und Wahl in den Dialogen entfernt; Kennschlüssel der ESV beim Bauen aus `TANZTURNIER_ESV_TOKEN` (ADR-26), Felder dafür dann ausgeblendet; Tests `tst_esvclient::eingebauterToken`, Selbsttest „ESV-Zugang“ | Nutzerauftrag, 1.6.2 bei der ESV abgeschaltet |
| 2026-12-29 | Tabellen: gestreckte Spalten fallen nicht mehr unter die Breite ihres Inhalts (höchstens 40 Zeichen), sonst rollt die Tabelle waagerecht, auf dem Mac mit stehendem Rollbalken; Breiten lassen sich ziehen (`src/app/spaltenbreiten.h`, eingehängt in `tabellenoptik.cpp`, gilt für alle `QTableWidget` außer den Erfassungstabellen); Test `tst_spaltenbreiten` | Nutzerauftrag: Namen auf der Seite „Turnierleitung“ nicht lesbar |
| 2026-12-29 | Prüfung vor dem Start: Chairperson bei allen Turnieren wählbar statt nur bei der WDSF; außerhalb der WDSF freiwillig und als letzte Zeile (`AblaufSeite::fuellePruefung`, TSO D 6); Selbsttest „Chairperson vor dem Start wählbar“ | Rückmeldung aus der Erprobung |
| 2026-12-29 | Hoffnungsrunde als allgemeiner Baustein der Regel-Engine: Angabe `hoffnungsrunde` an einer Auswahlphase, Auswahl `aufsteiger@1`, `Runde::direktWeiter`, Dateiformat 4 nur mit diesem Feld, Dialog im Schritt „Qualifikation“, Zurücknehmen und Ändern; kein mitgeliefertes Regelwerk schaltet sie ein (`docs/regelwerk-format.md`); Tests `tst_hoffnungsrunde`, Selbsttest `hoffnungsrunde_ablauf` | Nutzerauftrag |
| 2026-12-29 | TAF als dritter Verband: `Turnier::verband`, `fassungsfelder` statt fester Paare `tso`/`wdsf`, Dateiformat 5 nur mit TAF-Turnier, Sendesperre für ESV und WDSF an der untersten Stelle, Supervisor statt Turnierleiter und Beisitzer, Protokollversion 4 im Netz (ältere Stände überlesen Verband und Hoffnungsrunde), Wahl an der Turnierseite mit Rückfrage bei Verlust, sobald eine TAF-Regeldatei geladen ist (noch keine mitgeliefert; `docs/wettbewerbsarten/taf-discofox.md`, Schritt 2); Tests `tst_taf`, Selbsttest `taf_ablauf` | Nutzerauftrag |
| 2026-12-29 | TAF-Regelwerk 2027 mitgeliefert (`regelwerk/taf-2027.json`): Discofox und die übrigen Disziplinen des Reglements, vier davon gesperrt (`docs/wettbewerbsarten/taf-disziplinen.md`). Neue Bausteine: `kreuzmehrheit@1`, `rundenstaerke@1`, `buchstaben@1`, `einstufung@1`, `begegnung@1`, `setzliste@1`, `aufsteiger@1` mit Rundenstärken; dazu Kleines und Großes Finale, Redance am Schnitt, Präsentationsrunde, Durchgänge und Partnerlosung (`kern/partnerlosung.*`). Startbuch mit Punkten und Aufstieg für Discofox (`kern/startbuchpunkte.*`). Tests `tst_tafablauf`, `tst_tafarten`, `tst_startbuchpunkte` | Nutzerauftrag |
| 2026-12-29 | Veranstaltung als einzelne Datei weitergeben: „Exportieren …“ und „Importieren …“ auf der Startseite (8.3, `docs/architektur/mehrplatz.md` 3.3); Test `tst_ordner::exportUndImport`, Selbsttest | Nutzerauftrag |
| 2026-12-29 | Videoausgabe: „Ergebnis nach Tanz“ auch für Endrunden im Skatingsystem (`tanzergebnis` in `videoszene.cpp`), mit eigener Freigabe je Tanz; der Knopf hieß „Punkte im Tanz“ und ging nur bei absoluter Wertung, Kennung `tanzpunkte` unverändert; Proben in `--video-beispiele` | Rückmeldung aus der Erprobung |
| 2026-12-29 | Vorläufige Sperre eines Starters (8.3, `kern/paarsperre.*`): aus allen öffentlichen Ausgaben, tritt nicht an, Wertungen bleiben, rücknehmbar; Sicherung vor dem Herausnehmen eines Starters mit Runden; Tests `tst_paarsperre`, `tst_sicherung`, Selbsttest | Nutzerauftrag nach einer Drohung gegen ein Paar |
| 2026-12-29 | Großturnier als wiederholbares Szenario: Drehbuch `docs/grossturnier-szenario.md`, neun Behave-Dateien mit mehreren Rechnern und gestörtem Netz (`tests/behave/grossturnier`), Prüfer `pruefer-grossveranstaltung`. Der Zertifizierungs-Prüfstand kennt dafür `netz`, `checkinBuchen`, `zufall`, `urkunden`; am Programm selbst nichts geändert | Nutzerauftrag |
| 2026-12-29 | Mehrplatz: Umsetzungsplan für das Turnierfenster am Arbeitsplatz, das Verhalten bei Verbindungsverlust und „Hauptrechner werden …“ (`mehrplatz.md` 16, zur Freigabe, nicht gebaut); Hilfe „Mehrere Rechner“ beschreibt den tatsächlichen Stand | Nutzerauftrag |
| 2026-12-29 | Mehrplatz: Turnier am Arbeitsplatz führen, Turniersperre ohne Verfall, Weiterwerten ohne Verbindung mit Stand auf der Platte, Freigabe je Rechner am Hauptrechner (`mehrplatz.md` 16.7; E5 bis E8 entschieden). Digis am Arbeitsplatz und „Hauptrechner werden …“ bleiben offen | Nutzerauftrag |
| 2026-12-29 | WDSF: Die Chairperson kann in einer Vor- oder Zwischenrunde einen Tanz weglassen (Rules E.8.1.1; `lasseTanzWeg` in `kern/ablaufnachruecken.cpp`, „Tanz weglassen …“ im Ablauf). Gespeichert als `taenze` und `tanzwahlVon` der Runde, im Turnierbericht mit Name. Vorbelegt ist der Vorschlag nach den Rules (`wdsfTaenzeDerRunde`), auch wenn das Management-Dokument § 3 ihnen widerspricht; er lässt den Tanz aus, den die Chairperson in der Runde davor gestrichen hat. „Tanzfolge ändern …“ ändert nur die Reihenfolge. Hinweise statt Sperren. Nach absoluter Wertung übernahm die Folgerunde die Tänze der Runde davor, jetzt nur noch eine geänderte Reihenfolge. Ergebnisse der WDSF mit vier Tänzen werden so eingelesen; Tests `tst_rundenablauf::tanzWeglassen`, `tst_wdsf::hochladenOhneEinenTanz`, `tst_esv::weggelassenerTanz`, Behave G1 | Szenario S7 |
| 2026-12-29 | Videoausgabe: Grafiksätze decken auch Wertungsgericht, Podest (Kopf), Ergebnis nach Tanz und beim DTV Wertung und Zwischenstand ab, „Tanz“ steht dort oben links (`tanzAlsTafel`); Hintergrundbild der Vorlage abschaltbar außer auf offiziellen Blättern (`ohneHintergrundbild`); Seiten blättern von selbst; Kiss and Cry blendet von selbst aus; Offizielle ohne Buchstaben, Land einmal und aus dem gleichnamigen Verein ergänzt; `erzeugen.py` läuft ohne Originale; Szenarien in `06-fahren` und `13-grafiksaetze` | Rückmeldung aus der Erprobung |
| 2026-12-29 | Videoausgabe: Hintergrundvideo statt des Hintergrundbilds der Vorlage (ADR-39), Wahl „Hintergrund der Vorlage“ im Reiter „Darstellung“; Qt Multimedia und FFmpeg in Paketen, CI und Lizenzhinweisen; Probe `--video-signale video`, Szenarien in `13-grafiksaetze.feature` | Nutzerauftrag |
| 2026-12-29 | Paar kommt nach der Auslosung der ersten Runde dazu: Check-in und Ablauf nennen es und den nächsten Schritt, „In die Runde aufnehmen …“ setzt es in jedem Tanz in die letzte Gruppe, die übrigen bleiben; über der Höchstzahl der Fläche nur eine Warnung (`src/kern/nachtrag.*`, Regeln in `docs/tso-2027-abgleich.md`); kein neues Dateifeld; Test `tst_nachtrag`, Szenarien G6 | Nutzerauftrag, gefunden mit dem Großturnier-Szenario |
| 2026-12-30 | WDSF: fünf Tänze sind in jeder Runde Vorgabe, auch über 60 Paaren und im Zeitplan; vier nur, wenn die Chairperson es unter „Tanz weglassen …“ festlegt. `wdsfTaenzeDerRunde` entfällt, `faelligerTanz` belegt den Dialog vor; `vierTaenze` im Regelwerk steuert nur noch die Hinweise. Angelegte Runden bleiben, wie sie sind | Entscheidung des Nutzers |
| 2026-12-30 | WDSF Ten Dance: „using AJS“ (E.8.1.2) gilt dem Turnier. Ist AJS für irgendeine Runde vorgesehen oder gewählt, kürzt schon die erste Runde unter die Hälfte (`irgendwoAjs` in `kern/rundenablauf.cpp`); `wdsf-2027` Revision 12 ändert nur Erläuterungen | Entscheidung des Nutzers |
| 2026-12-30 | Angetreten ist, wer zum ersten Tanz die Fläche betritt (F I 6.5.1.5; auch WDSF und TAF). `nieGestartet` gilt nur beim Vermerk „nicht angetreten“ ab dem ersten Tanz in jeder Runde des Paares, auch in einer direkten Endrunde; Aufgabe oder Verletzung ist ein Abbruch mit schlechtester Wertung; `werteEndrundeImTurnier` und `werteAjsRunde` rechnen ohne diese Paare, ihre Zeile bleibt leer. Ergebnisse alter Dateien werden beim Öffnen neu gerechnet | Entscheidung des Nutzers |
| 2026-12-30 | Punkteschnitt nach der Mehrheit (Formation DTV/WDSF, JMC, WDSF-Mannschaften): Passt keine Zahl zu den Vorgaben, wählt das Programm nicht mehr selbst. `punkteschnittAbwaegung` nennt die Grenzen ohne Gleichstand, die Chairperson bzw. Turnierleitung wählt eine mit Begründung (`Runde::schnittBegruendung`, Turnierbericht). „Mindestens die Hälfte“ zählt die Gewerteten. |
| 2026-12-30 | Vorläufige Sperre und Duell-Finale: Dateiformat 6 und Protokollversion 5 (8.2). Leere Wertungsrichterzettel ohne Paare, die nicht antreten (`nurAntretende`); `Dokument::warnung` zeigt in der Druckvorschau, dass eine Liste gesperrte Paare nennt, nie auf dem Blatt und ohne Grund. |
| 2026-12-30 | Druck und HTML: WDSF-Listen mit Spalte „Nation“ statt „LTV“ (`landTitel`, `land`), englischer HTML-Export mit englischen Tänzen, Startgruppen und Turnierarten, Vorstellungsliste mit den Duellen je Tanz, kein Kreuz-/Platzzettel für AJS-Runden. |
| 2026-12-30 | Format der Veranstaltungsdatei beschrieben (8.1): `dateiformat/` mit JSON Schema, Beispielen und Änderungsprotokoll, Test `tst_dateiformat`; Dateiformat unverändert | Nutzerauftrag: Hilfsprogramme sollen Änderungen am Datenmodell leichter nachziehen |
| 2026-12-30 | ESV-Import der Klasse E: Die ESV führt je Tanz ein Turnier mit dem Tanz als `turnierart` (`LW`, `TG`, `QU` …), abweichend vom veröffentlichten Schema. Der Import setzt Turnierart und Tanz (`esvEinzeltanz`); der Turniername nennt in der Klasse E den Tanz (`artImNamen`); Dateiformat unverändert, Test `tst_eklasse` | Fehler am echten System: E-Turniere ließen sich nicht übernehmen |
| 2026-12-30 | Antworten der ESV auf Wunsch im Wortlaut ablegen (`esv/esvaufzeichnung.*`, `schnittstelle-esv.md` 9.2a): Vorgabe aus, sieben Tage, ohne Zugangsdaten und ohne die Gesamtlisten der Lizenzträger und Starter; Dateiformat unverändert, Test `tst_esvclient` | Nutzerauftrag: Das echte System weicht vom Schema ab, ohne die Antwort ist das nicht nachzuvollziehen |
| 2026-12-30 | Antworten der WDSF auf Wunsch im Wortlaut ablegen, wie bei der ESV (`wdsf/wdsfaufzeichnung.*`, `schnittstelle-wdsf.md` „Antworten aufzeichnen“): ohne Token und ohne die Gesamtlisten der Personen und Paare. Gemeinsames liegt in `abgleich/antwortaufzeichnung.*` und `app/aufzeichnungskasten.*`; Dateiformat unverändert, Tests `tst_wdsf`, `tst_esvclient` | Nutzerauftrag: gleiche Möglichkeit wie bei der ESV |
| 2026-12-31 | Prüfrunde, P0 und P1 behoben: gemeinsame Sperre `aenderungGesperrt` für abgeschlossene Turniere und `taenzeGesperrt` für gewertete Tänze (`kern/stammdaten`), Merklisten für bestätigte Zahlungen und angelegte Turniere, Prüflistenbereich `startgeld`, Warnung und Nur-Ansicht bei zwei Hauptrechnern (`mehrplatz.md` 2 und 3) | `pruefung-2026-12-31.md`, Abschnitt 9 |
| 2026-12-31 | P2 der Prüfrunde behoben: Netzprotokoll 6 mit festgehaltener Feldliste (`tests/daten/netzfelder.txt`), Dateiformat 7 nur bei Bedarf, Kopfänderungen am Arbeitsplatz vor dem Senden auf der Platte, Beginn des Turniers erst mit der ersten Runde, Layouttests `app_layout_*` | `pruefung-2026-12-31.md`, Abschnitt 9; `mehrplatz.md` |
| 2026-12-31 | P3 der Prüfrunde behoben: beschädigte Zahlen in der Veranstaltungsdatei werden gemeldet statt als 0 gelesen, Rundenenden der Sicherung nach zwei Tagen auf eines je Stunde ausgedünnt, Installer bricht bei laufendem Programm ab, Hinweis auf die Obergrenze des Startgelds nach TSO C 14; sechs neue Prüfer | `pruefung-2026-12-31.md`, Abschnitt 9; `pruefer-personas.md` |
| 2026-12-31 | Veranstaltungen auf der Startseite umbenennen und dabei zur Testveranstaltung machen (8.3, `docs/testmodus.md`); Dateiformat unverändert, Test `tst_ordner` | Nutzerauftrag |
| 2026-12-31 | Videoausgabe: Kiss and Cry und „Ergebnis nach Tanz“ zählen nur den gewählten Tanz (`ajsPlaetzeImTanz` in `kern/ajs`), „Ergebnis nach Tanz“ ohne Kategorien; Land aus Vereins- oder LTV-Feld, eigene Funktion vor der Turnierrolle, Land getrennt vom Ort (WDSF-Übernahme setzt die Nation des Ausrichters); Grafiksätze mit Flagge vor dem Namen und festem Platz für Namen in Bauchbinden, größere Flaggen auf dem Podest; Dateiformat unverändert, Tests `tst_videotexte`, `02-absolute-wertung`, `13-grafiksaetze` | Rückmeldung aus dem Turnierbetrieb |
| 2026-12-31 | Testveranstaltungen senden nichts an ESV und WDSF (`esvTestsperre`, `hindernisse` der WDSF-Pläne; `docs/testmodus.md`); Dateiformat unverändert, Tests `tst_wdsf` und Selbsttest | Rückmeldung eines Anwenders |
| 2027-01-01 | Lizenzträger der ESV: Nach 400 auf einen Abruf mit Jahr fragt `EsvClient` einmal ohne Jahr. Das Jahr der Antwort geht durch Import, Bestand (`EsvBestand::beantwortet`) und Lizenzstand, abweichende Jahre sind gekennzeichnet; 400 nennt den Wortlaut der ESV (`schnittstelle-esv.md` 9.3, 9.8). Auslöser (Jahr im Pfad) für die Liste am Testsystem belegt; Dateiformat unverändert, Tests `tst_esvclient` und Selbsttest | Rückmeldung eines Anwenders |
| 2027-01-01 | Digi-App: Knopf „Trainingsmodus“ immer auf der Startseite, auch verbunden und neben der PIN-Eingabe; nur ein neu freigegebenes Turnier schließt das Training (`schonFrei`). Kein Schalter am Turnierrechner | Rückmeldung aus dem Test |
| 2027-01-01 | Digi-Apps: QR-Film überträgt offene Eingaben eines Digis ohne Netz auf das Ersatzgerät; öffnen kann ihn nur der Turnierrechner (`digifilm`, `POST /api/digi/v1/film`, `digi-kommunikation.md` 6.6a), gebucht wird auf dem bisherigen Weg. Kamera in beiden Apps, ZXing in der Android-App | Rückmeldung eines Anwenders |
| 2027-01-01 | Diamond Cup (TSO F I 4.12.3, 4.13.1.3): eigener Ablauf nach Startgruppe (`ablaufJeStartgruppe`), Auswahl `zielzahl@1`, `Runde::zielzahl` getrennt von der Kreuzvorgabe, `Runde::kreuzeAusRunden` mit `wertungskreuze` als einziger Quelle für Rang und Weiterkommen; begonnene Turniere behalten ihren Ablauf (`ablaufWieBegonnen`); Dateiformat 9, Protokollversion 10, DTV-Regeldatei Revision 18; Annahmen in `wettbewerbsarten/diamond-cup.md`; Tests `tst_diamondcup` | Nutzerauftrag |
| 2027-01-01 | Solo und Duo Standard/Latein: Die ESV gibt die Kennung vor, sie steht am Turnier (`esvWettbewerbsart`, additiv) und geht unverändert zurück; ohne ESV-Herkunft kein ESV-Upload für WDSF-Turniere; Netzprotokoll 12 | Entscheidung des Nutzers zu SD-1 |
| 2027-01-01 | Schreibende Aufrufe an ESV und WDSF gehen genau einmal hinaus (`http/einmalsenden.h`: Rumpf als nicht zurückspulbares Gerät ohne Puffer), weil Qt 6.8 nach einem Verbindungsabbruch selbst erneut sendet; Tests `tst_http::schreibendNurEinmal` | GitHub-Testlauf unter Linux, R2-ESV-7, R2-WS-2 |
| 2027-01-01 | Wächter meldet keinen Hänger, wenn der Rechner überlastet war und das Programm weiterläuft (ADR-36, `rechnerUeberlastet`, `docs/diagnose.md`); Test `tst_diagnose::ueberlastung`, `waechter(ueberlast)` | Fehlerbericht WZA-570 |
| 2027-01-01 | Digi-App Android: Update vom Turnierrechner, angeboten nur außerhalb der Veranstaltung (ADR-40 neu, ADR-33; `digi-app.md` „Updates“); Tests `UpdateTest`, `AblaufTest`, `tst_updatespiegel::digiApp`, `tst_digiverbindungen::appUpdate` | Rückmeldung eines Anwenders, Nutzerauftrag |
| 2027-01-01 | Turniere ohne Meldungen stehen mit ihrer Anfangszeit im ersten Zeitplan: `planrunden` rechnet bis zum Check-in vorläufig mit dem kleinsten Feld des Regelwerks (`Planrunde::vorlaeufig`, nicht gespeichert, Anzeige „–“); `docs/zeitplan.md`; Tests `tst_zeitplan::ersterPlanMitTurnierenOhneMeldungen`, `vorlaeufig…` | Nutzerauftrag |
| 2027-01-01 | Werkzeugleiste auf dem Mac (8.12): „Neues Turnier“ entfällt, dafür „Digis“ (Übersicht der Wertungsgeräte) | Nutzerauftrag |
| 2027-01-01 | Digi: Merkpunkte füllen Kreuze auf (`merkKreuze` im Auftrag, nicht bei der WDSF), der letzte Platz der Runde bleibt neben einem „L“ wählbar (`letzterPlatz`, `mehrereLetzte` in `digidienst.cpp`, `platzStand` in Seite und Apps); der Kern ist unverändert, gemeinsame Fälle in `tests/digi-regeln.json` und `digi-ablauf.json` | Rückmeldung aus dem Test |
| 2027-01-01 | WDSF: Die Chairperson lässt Kreuze für Paare, die nicht getanzt haben, auch nach der Abgabe umsetzen (`setzeKreuzeUm`, Annahme WDSF-K1; Begründung im Digi-Protokoll über `pruefeHandaenderungen`); Tests `tst_eingabemaske::kreuzeUmsetzenAufAnordnung`, `tst_digiablage::handaenderungImProtokoll`, `ablauf_wdsf_einzel` | Rückmeldung aus der Praxis |
| 2027-01-01 | Digi: Auffüllen mit Merkpunkten (`merkKreuze`) auch bei der WDSF, auch in der Rückfrage bei fester Kreuzzahl; 7.7 verbietet nach unserer Auslegung nur das Umwandeln von selbst | Entscheidung des Nutzers |
| 2027-01-02 | Prüfung der Codegröße (`werkzeuge/codegroesse.py`, auch in `nach-main.sh` und im Workflow `paket`): Funktionen und Klassen über der Grenze sind eingefroren und dürfen nur schrumpfen; `docs/codegroesse.md`; Test `codegroesse` | Nutzerauftrag |
| 2027-01-02 | Serienwertung Senioren Gold Cup und Senioren Diamond Cup über mehrere Veranstaltungsdateien (TSO 2027 F I 4.12.5 bis 4.12.7, 4.13.2, 9.1): `src/kern/serienwertung.*`, `src/daten/seriendatei.*` (`*.serie`), `src/druck/serienwertung.cpp`, „Turnier → Serienwertung …“ (`serienfenster.*`); Block `regeln.turnierserien` (Revision 19). Auslegungen: `wettbewerbsarten/senioren-serien.md` |
| 2027-01-02 | Bibliothek `netzbetrieb` aufgeteilt (5.3): `netzteile.*`, `netzstatus.*`, `netzablage.*`, `netzvergleich.*`, `netzeinstellungen.*`, `netzkopfverlauf.*`, `netzauftrag.*`, `netzhauptrechner.*`, `netzanzeige.*`; Fenster der `NetzAnbindung` in `netzfenster.*`; Verhalten, Netzprotokoll und Dateien unverändert; Test `tst_netzteile` | Codegröße |
| 2027-01-02 | Videoausgabe: Szenendaten von den Widgets gelöst (Bibliothek `videoszene`), `baueSzene` in kleine Funktionen zerlegt: `videoszene_ergebnis.cpp` (Ergebnis, Siegerehrung, Wertung), `videoszene_stand.cpp` (Zwischenstand, Kiss and Cry), `videoszene_einteilung.cpp` (Tanz, Gruppen, Weiterkommen), `videoszene_teile.cpp` (Gemeinsames). Verhalten unverändert, Test `tst_videoszenen` vergleicht alle Felder mit `tests/daten/videoszenen.txt`. | Nutzerauftrag Codegröße |
| 2027-01-02 | Videoausgabe: Regeln aus `VideoSteuerung`, `VideoEditor`, `videovorlage.cpp` und dem Prüfstand ohne Widgets herausgelöst (5.3): `videoauswahl`, `videofreigaben`, `videosendung`, `videoautomatiklauf`, `videovorlagenwahl`, `videogestaltung.h`, `videolayout`, `videoplatzhalter.cpp`, `videoelementlayout.cpp`, `videobeispiel.cpp`, `videolagen`, `demodaten`; der Aufbau der Fenster in Abschnitte zerlegt. Verhalten unverändert; Tests `tst_videoauswahl`, `tst_videofreigaben`, `tst_videosendung`, `tst_videolagen`, `tst_videolayout`, `tst_videoplatzhalter`, `tst_videobeispiel` (Layouts und Beispielszenen gegen `tests/daten/videovorlagen.txt`) | Nutzerauftrag Codegröße |
| 2027-01-02 | Bibliothek `ablauflogik` ohne Widgets (5.3): Regelwerksstand, Turnierfilter und Sperrbereich aus dem `Hauptfenster` gelöst und ohne Fenster getestet; `sprache` braucht nur noch `Qt6::Core` (Menü in `sprachmenue.*`); Konstruktor des Hauptfensters in benannte Methoden zerlegt. Verhalten unverändert | Nutzerauftrag |
| 2027-01-02 | `AblaufSeite` verkleinert (5.3): Texte, Listen und Prüfungen nach `ablauflogik`, Regeln zum Wertungsgericht und Vermerke in den Kern, Dialoge in eigene Dateien, übrige Methoden außer `weiter()` auf 80 Zeilen und Komplexität 25 gebracht. Verhalten unverändert | Nutzerauftrag Codegröße |
| 2027-01-02 | `Hauptfenster` in eigene Klassen aufgeteilt (5.3): Datei, Seitenleiste, Menüs, Turnierfenster, Sperrbereiche, Netzübernahme, Digis, Check-in, Druck, Ausgaben, Verbände; `ablauflogik` um sechs Teile mit Tests erweitert, sie bindet jetzt auch `server`. Verhalten unverändert | Nutzerauftrag Codegröße |
| 2027-01-02 | Ablauflogik des Kerns auf sieben Dateien verteilt (5.3, `kern/ablauf.h` bleibt die Schnittstelle), Übernahme, Abgleich, Upload und Ergebnisdatei von WDSF und ESV in kleine Funktionen zerlegt. Verhalten unverändert; Tests `tst_ablauftexte`, `tst_wdsfumbau`, `tst_esvumbau` | Nutzerauftrag Codegröße |
| 2027-01-02 | `DigiDienst` aufgeteilt: Zugang der Geräte in `DigiZugang`, Regeln, Eingabe, Auftrag, Freigabe, Bögen und Anzeige als freie Funktionen über `digidaten.h` (Übersicht: `digi-kommunikation.md`); öffentliches Ergebnis in `oeffentlichesergebnis.*`. Schnittstelle zu Geräten und Browsern unverändert; Protokolleinträge einer Freigabe werden gesammelt direkt nach der Standänderung geschrieben | Nutzerauftrag Codegröße |
| 2027-01-02 | HTML-Export zerlegt (5.1 htmlexport): Klasse `Exporter` in Seitenklassen, gemeinsame Bausteine und reine Logik geteilt (`src/html/seiten.h`, `seitenbau.*`, `seitenlogik.*`, `textfassung.*`), Test `tst_htmllogik`; große Funktionen in `daten`, `druck`, `feed` und `tvexport` in kleinere geteilt, ohne neue Bibliothek. Ausgaben und Dateiformat unverändert | Codegröße (`docs/codegroesse.md`) |
| 2027-01-02 | Übrige Fenster und der Assistent verkleinert (5.3): `digistand.*` aus der Digi-Seite gelöst, Übersicht, Prüfliste, Layoutdesigner, Zeitachse, Startgeld, Turnierfenster, Aufstellung, Liga, Serie, Export, WDSF-Übernahme und Assistent in kleine Funktionen zerlegt. Verhalten unverändert; neue Tests `tst_digistand`, `tst_pruefliste` | Nutzerauftrag Codegröße |
| 2027-01-02 | Seiten und Dialoge verkleinert (5.3): Zeitplan, Veranstaltung, Turnier, Startliste, Endrunde, Check-in, Personen, Runden, Eingabemaske, AJS und Personalplanung; Texte, Prüfungen und Listen nach `ablauflogik`, mit acht Tests ohne Fenster. Verhalten unverändert | Nutzerauftrag Codegröße |
| 2027-01-02 | Restliche große Funktionen zerlegt (5.1, 5.3): kleinere Dialoge, `netz`, `http` (neu `anfragekopf.*`), `upload`, `diagnose`, `online`, `lizenz`, Videoausgabe. Turniere ohne Uhrzeit behalten in `turniereNachTagen` auf allen Systemen dieselbe Folge | Nutzerauftrag Codegröße, GitHub-Lauf 53253392547 |
| 2027-01-02 | `Hauptfenster`, `TurnierSeite`, `ZeitplanSeite`, `AjsRundenDialog` und `NetzAnbindung` unter 1000 Zeilen gebracht (5.3). Verhalten unverändert | Nutzerauftrag Codegröße |
| 2027-01-02 | Anbindung an den Live-Dienst HeatDraw (3.2, 5.1 heatdraw, ADR-41 neu; `docs/heatdraw.md`): Feld `heatdraw` der Veranstaltungsdatei, Token aus `TANZTURNIER_HEATDRAW_TOKEN`; Tests `tst_heatdraw`, `tst_heatdrawsender`, `tst_heatdrawausgabe`, `tst_heatdrawecht` (echter Dienst), Selbsttest „HeatDraw“ | Nutzerauftrag |
| 2027-01-02 | HeatDraw 0.3.0: Testkennzeichen, Einsätze der Offiziellen, Senden als Vorgabe (3.2, 5.1, ADR-41) | Nutzerauftrag |

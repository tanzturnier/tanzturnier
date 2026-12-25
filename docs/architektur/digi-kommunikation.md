# Digi-Kommunikation (arc42)

| | |
|---|---|
| Stand | 2026-12-25 |
| Gegenstand | Verbindung zwischen Turnierrechner und den Geräten der Wertungsrichter, im Browser und in der Digi-App |
| Vorlage | arc42, alle 12 Abschnitte |
| Übergeordnet | [`arc42.md`](arc42.md) beschreibt das ganze Programm |

Dieses Dokument beschreibt, wie ein Digi den Turnierrechner findet, sich ausweist, Wertungen überträgt und Störungen übersteht. Es gibt den Stand des Quelltexts wieder. Die vollständigen Feldlisten der Nachrichten stehen in [`digitale-wertung.md`](../digitale-wertung.md), die Bedienung und Verteilung der App in [`digi-app.md`](../digi-app.md).

Die Kennzeichen [gebaut], [teilweise], [geplant] und [offen] bedeuten dasselbe wie in `arc42.md`. Nummern wie ADR-31 oder R5 verweisen dorthin, Risiken mit dem Kürzel DK gelten nur hier. Wer einen Port, eine Frist, eine Nachricht oder einen Fehlercode ändert, passt dieses Dokument im selben Arbeitsgang an.

---

## 1 Einführung und Ziele

### 1.1 Aufgabenstellung

Wertungsrichter setzen Kreuze, vergeben Plätze oder geben Punkte nach dem absoluten Verfahren (AJS) auf einem Handy oder Tablet ein. Der Turnierrechner gibt dafür Runden frei, nimmt die Bögen an und übernimmt sie in die Veranstaltung. Zwischen beiden liegt ein WLAN in einer Turnierhalle, das ausfallen, langsam sein oder Geräte voneinander trennen kann.

Es gibt zwei Wege. Im Browser öffnet der Wertungsrichter die Adresse des Turnierrechners über einen QR-Code. Die Digi-App für Android und iOS findet alle Turnierrechner im Netz selbst und zeigt danach dieselbe Wertungsseite. Anmeldung und Übertragung der Wertung laufen auf beiden Wegen über dieselbe Schnittstelle v1.

### 1.2 Qualitätsziele

| Rang | Ziel | Bedeutung für die Kommunikation |
|---|---|---|
| 1 | Keine Wertung geht verloren | Jede Eingabe liegt zuerst auf dem Gerät. Als gesichert gilt sie erst nach der Quittung des Turnierrechners. |
| 2 | Keine Wertung landet falsch | Das Gerät bestimmt nie selbst, für wen es wertet. Eine geänderte Runde nimmt keine alten Bögen mehr an. |
| 3 | Nachvollziehbarkeit | Anmeldung, Entwurf, Abgabe und Korrektur stehen in einem verketteten Protokoll. |
| 4 | Betrieb ohne Internet und ohne Einrichtung | Weder Cloud noch Namensauflösung noch Zertifizierungsstelle werden gebraucht. |
| 5 | Vertraulichkeit | PINs und Wertungen sind im WLAN nicht mitlesbar. In der App erfüllt, im Browser nicht. |

### 1.3 Stakeholder

| Rolle | Erwartung |
|---|---|
| Wertungsrichter | Werten ohne Wartezeit, auch wenn das WLAN kurz weg ist; klare Anzeige, ob der Bogen angekommen ist |
| Turnierleitung und Turnierbüro | Sehen, welches Digi verbunden ist, und ein ausgefallenes schnell ersetzen |
| Netzverantwortliche des Vereins | Wissen, welche Ports und welcher Multicast-Verkehr gebraucht werden |
| Entwickler von Server, Web-Seite und App | Feste Schnittstelle, weil die App getrennt vom Programm verteilt wird |

---

## 2 Randbedingungen

Das Hallennetz hat oft kein Internet. Android würde den Verkehr dann über Mobilfunk leiten, deshalb bindet die App ihren Prozess an das WLAN. Unter iOS ist Mobilfunk für die ständigen Verbindungen ausgeschlossen.

iOS erlaubt eigene Multicast-Pakete nur mit einer Sondergenehmigung von Apple, die Suche über Bonjour dagegen ohne. Dafür muss der Nutzer einmal den Zugriff auf das lokale Netzwerk erlauben.

Ein Browser gibt Wake Lock und Akkustand nur in einem sicheren Kontext frei, also über https oder localhost. Über `http://192.168.…` fehlen beide. Selbst ausgestellte Zertifikate lösen im Browser Warnungen aus, eine öffentliche Zertifizierungsstelle gibt es für Adressen im Hallennetz nicht.

Der Server im Turnierrechner verarbeitet alles in einem einzigen Qt-Ereignisfaden. Die HTTP-Schicht ist eine eigene (ADR-27): feste Routen, HTTP/1.0 und 1.1, kein WebSocket auf dem HTTP-Port. Suche und Adressliste arbeiten nur mit IPv4.

Die App erscheint nicht zusammen mit dem Turnierprogramm. Alte Apps treffen auf neue Rechner und umgekehrt. Aus diesem Grund steckt die Wertungsoberfläche in der Seite des Turnierrechners und nicht in der App.

---

## 3 Kontextabgrenzung

### 3.1 Fachlicher Kontext

```mermaid
flowchart LR
    WR["Wertungsrichter"]
    TL["Turnierleitung"]
    DIGI["Digi<br/>Browser oder App"]
    TR["Turnierrechner<br/>Digi-Kommunikation"]
    MODELL["Veranstaltung<br/>Ablauf und Auswertung"]

    WR -->|"PIN, Wertung, Absenden"| DIGI
    DIGI -->|"Runde, Quittung, Hinweise"| WR
    DIGI -->|"Anmeldung, Entwurf, Bogen"| TR
    TR -->|"Auftrag, Freigaben, Bogenstand"| DIGI
    TL -->|"PINs und Runde freigeben,<br/>Digi zuordnen, Bogen zurückgeben"| TR
    TR -->|"Gerätestatus, Live-Ansicht"| TL
    TR <-->|"abgesendeter Bogen, geänderte Runde"| MODELL
```

Nicht zu diesem Thema gehören die Auswertung der Bögen, die Verbindung der Turnierrechner untereinander ([`mehrplatz.md`](mehrplatz.md)) sowie Saalmonitor und Tablet der Turnierleitung. Die beiden letzten nutzen allerdings denselben Webserver.

### 3.2 Technischer Kontext

P ist der HTTP-Port des Turnierrechners. Das Programm versucht 8090, dann 8092 und so weiter, insgesamt 20 Paare. Der verschlüsselte Zugang liegt 100 höher; ist dort belegt, folgt wieder das nächste Paar.

| Kanal | Port | Partner | Inhalt | Schutz |
|---|---|---|---|---|
| HTTP | TCP P (ab 8090) | Browser der Digis | Seite `/digi`, Schnittstelle `/api/digi/v1/…` | keiner |
| WebSocket | TCP P+1 (ab 8091) | Monitore, Tablet der Turnierleitung | Meldungen `digistatus`, `geaendert`, `leitung` | keiner, auch keine Anmeldung |
| HTTPS | TCP P+100 (ab 8190) | Wertungsseite in der App | dieselben Routen wie HTTP | TLS ab 1.2, Fingerabdruck |
| WebSocket über TLS | TCP Port der App + 1 (ab 8191) | Digi-App | Lebenszeichen, Startseite, PIN-Frage, Bindung | TLS ab 1.2, Fingerabdruck |
| mDNS | UDP 5353, Gruppe 224.0.0.251 | Digi-App | Dienst `_tanzdigi._tcp` mit Adresse, Port und Fingerabdruck | keiner, nicht unterschrieben |

Weder die Seite `/digi` noch die Verwaltungsseite öffnet einen WebSocket. Beide fragen über HTTP nach, `/digi` auch in der App. Der Kanal auf P+1 ist hier aufgeführt, weil der Server darüber den Gerätestatus verteilt (DK-2).

---

## 4 Lösungsstrategie

Die Wertungsseite kommt immer vom Turnierrechner. Damit passen Oberfläche und Prüfregeln zusammen, und die App bleibt eine Hülle für Suche, Verschlüsselung und Sperre (ADR-04, ADR-31).

Gespeichert wird zuerst am Gerät, danach übertragen. Der Turnierrechner führt den gültigen Stand, das Gerät hält eine Kopie mit Revisionszähler. Der Abgleich läuft alle drei Sekunden und gleicht beide Seiten an, egal welche von ihnen gerade neu gestartet ist. Eine ständige Verbindung ist für das Werten nicht nötig.

Für die Startseite der App reicht das nicht. Dort soll ein freigegebenes Turnier sofort erscheinen, und der Rechner soll wissen, welche Digis im Saal sind. Diese Aufgabe übernimmt je Turnierrechner ein eigener WebSocket.

PINs verlassen den Turnierrechner nicht. Die App schickt die eingegebene PIN an die in Frage kommenden Rechner, der zuständige antwortet mit einem kurzlebigen Schein.

Vertrauen entsteht über den Fingerabdruck des selbst ausgestellten Zertifikats. Dasselbe Verfahren und dieselben Schlüsseldateien nutzt der Mehrplatzbetrieb (ADR-16).

---

## 5 Bausteinsicht

### 5.1 Überblick

```mermaid
flowchart TB
    subgraph Digi["Digi"]
        SEITE["Wertungsseite<br/>digi.js"]
        subgraph App["Digi-App"]
            HUELLE["Hülle mit WebView<br/>MainActivity, HauptController"]
            ZENTRALE["Zentrale<br/>Regeln ohne Netz"]
            NETZ["Netz<br/>Suche, TLS, WebSocket"]
        end
        HUELLE --- SEITE
        HUELLE --- ZENTRALE
        ZENTRALE --- NETZ
    end
    subgraph Rechner["Turnierrechner"]
        SUCHE["DigiSuche"]
        VERB["DigiVerbindungen"]
        WEB["Webserver + HttpServer"]
        DIENST["DigiDienst"]
        ABLAGE["Ablage und DigiProtokoll"]
        HF["Hauptfenster, Digiseite,<br/>Digi-Übersicht"]
        VERB --> DIENST
        WEB --> DIENST
        DIENST --> ABLAGE
        DIENST <--> HF
        HF --> VERB
    end
    SUCHE -.->|"mDNS"| NETZ
    NETZ <-->|"WebSocket über TLS"| VERB
    SEITE <-->|"HTTP oder HTTPS"| WEB
```

### 5.2 Turnierrechner

| Baustein | Quelltext | Aufgabe |
|---|---|---|
| DigiSuche | `src/server/digisuche.*` | Beantwortet mDNS-Fragen selbst, ohne Systemdienst. Meldet sich zusätzlich alle 10 s von sich aus, je Netzwerkadresse mit eigenem Namen. |
| DigiVerbindungen | `src/server/digiverbindungen.*` | Hält die WebSockets der Apps. Kennt nur, was mit der Verbindung vergeht: letztes Lebenszeichen, Netzdaten, Akku, fremde Bindung. |
| Webserver | `src/server/webserver.*` | Öffnet alle vier TCP-Ports, liefert die Seite aus und reicht die Aufrufe der Schnittstelle weiter. |
| HttpServer | `src/http/httpserver.*` | HTTP mit und ohne TLS über dieselben Routen, mit Grenzen für Größe, Zeit und Zahl der Verbindungen. |
| DigiDienst | `src/server/digidienst.*` | Fachlicher Kern: PINs, Scheine, Sitzungen, Freigaben, Entwürfe, Bögen, Bindungen. Kennt weder HTTP noch WebSocket. |
| Ablage | `src/server/digiablage.cpp` | Schreibt und lädt `<name>.digi`. |
| DigiProtokoll | `src/server/digiprotokoll.*` | Hängt Ereignisse an `<name>.digiprotokoll` an und prüft die Kette. |
| Hauptfenster | `src/app/hauptfenster.cpp` | Startet Server und Suche, prüft Abgaben am aktuellen Modell und übernimmt Bögen. |
| Digiseite, Digi-Übersicht | `src/app/digiseite.*`, `src/app/digiuebersicht.*` | Freigabe, Live-Ansicht, Korrektur; Benennen, Binden und Zuordnen der Geräte. |

### 5.3 Digi

| Baustein | Quelltext | Aufgabe |
|---|---|---|
| Wertungsseite | `src/server/web/digi/digi.js` | Anmeldung, Eingabe, lokaler Speicher, Abgleich und Nachsenden |
| Zentrale | `Zentrale.kt`, `Zentrale.swift` | Regeln der App: Bindung, PIN-Frage, Startseite, Wechsel zwischen Startseite und Wertung. Ohne Netz und Oberfläche, auf beiden Systemen mit gleichen Testfällen. |
| Netz | `Netz.kt`, `Netz.swift` | Suche, TLS mit Vergleich des Fingerabdrucks, WebSocket, WLAN-Daten |
| Hülle | `MainActivity.kt`, `HauptController.swift` | WebView, Prüfung des Zertifikats beim Laden der Seite, Startseite, Menü und Sperre |

Seite und Hülle sprechen über drei kleine Schnittstellen miteinander. Die Seite ruft `zurStartseite(text)` auf, sobald niemand mehr angemeldet ist. Die Hülle ruft `setzeAkku(stand, laedt)` und `abgleich()` auf. An `TanzturnierDigi/` in der Browserkennung erkennt die Seite, dass sie in der App läuft.

---

## 6 Laufzeitsicht

### 6.1 App findet Turnierrechner und verbindet sich [teilweise]

```mermaid
sequenceDiagram
    participant A as Digi-App
    participant S as DigiSuche
    participant V as DigiVerbindungen
    participant D as DigiDienst

    A->>S: mDNS-Frage nach _tanzdigi._tcp
    S-->>A: a = Adresse, p = HTTPS-Port, k = Fingerabdruck
    A->>V: TLS zu a, Port p + 1
    A->>A: Zertifikat gegen k prüfen
    A->>V: hallo (geraet, digi, Gerätedaten)
    V->>V: Kennung aus geraet ableiten
    V-->>A: hallo (rechner, veranstaltung)
    V->>D: digiStand(Kennung)
    V-->>A: stand (turniere, wr, bereit, freigaben)
    loop jede Sekunde
        A->>V: puls
        V-->>A: puls (fest)
    end
```

Die App verbindet sich mit jedem gefundenen Rechner. Einen Rechner erkennt sie an Fingerabdruck und Port, mehrere Adressen desselben Rechners fasst sie zusammen und probiert sie nacheinander. Schweigt eine Seite länger als fünf Sekunden, gilt sie als getrennt; zwei Sekunden später folgt der nächste Versuch. Ist 30 Sekunden lang kein Rechner verbunden, beginnt die Suche von vorn.

Kommt Multicast im WLAN nicht durch, trägt die Turnierleitung die Adresse im Menü der App ein. Dann übernimmt die App den Fingerabdruck, den sie beim ersten Kontakt sieht.

Geprüft ist die Suche im iOS-Simulator. Unter Android und auf echten Geräten steht die Probe aus.

### 6.2 PIN eingeben in der App [gebaut]

```mermaid
sequenceDiagram
    actor WR as Wertungsrichter
    participant A as Digi-App
    participant R1 as Rechner Saal 1
    participant R2 as Rechner Saal 2
    participant W as Wertungsseite

    WR->>A: PIN
    par an alle Rechner mit freigegebenen Turnieren
        A->>R1: pin (nr, pin)
        A->>R2: pin (nr, pin)
    end
    R1-->>A: nicht gefunden
    R2-->>A: gefunden, schein, wr, turniere
    A->>R1: tschuess (bei: Saal 2)
    A->>W: Seite /digi mit Schein in der Adresse öffnen
    W->>R2: POST anmelden (schein, geraet)
    R2-->>W: Sitzung, Wertungsrichter
    W->>R2: GET auftrag
```

Den Schein hängt die App hinter `#s=` an die Adresse. Sie wartet höchstens drei Sekunden auf Antworten. Passt die PIN in mehreren Sälen, wählt der Wertungsrichter. Der Schein gilt zwei Minuten, nur für dieses Digi und nur einmal. Während der Wertung bleibt allein die Verbindung zum zuständigen Rechner offen.

Ist das Digi einem Wertungsrichter fest zugeordnet, schickt die App statt der PIN die Nachricht `werten`, sobald der Rechner `bereit` meldet. Sie bekommt den Schein dann ohne Eingabe.

### 6.3 Anmelden im Browser [gebaut]

Der persönliche QR-Code enthält hinter `#t=` ein Einmal-Token. Dieser Teil der Adresse geht nicht an den Server; die Seite liest ihn aus, löscht ihn aus der Adresszeile und schickt das Token mit `anmelden`. Der allgemeine QR-Code führt nur zur Seite, dort folgt die PIN. Nach der Anmeldung ist das Token verbraucht, die PIN gilt weiter.

Die PIN-Freigabe je Turnier betrifft nur die App. Im Browser nimmt der Rechner eine gültige PIN jederzeit an.

### 6.4 Werten und absenden [gebaut]

```mermaid
sequenceDiagram
    actor WR as Wertungsrichter
    participant W as Wertungsseite
    participant D as DigiDienst
    participant P as .digi und Protokoll
    participant H as Hauptfenster

    WR->>W: Kreuz oder Platz
    W->>W: Revision + 1, localStorage
    W->>D: PUT entwurf (revision, werte)
    D->>P: Protokoll sofort, Zustand nach höchstens 250 ms
    D-->>W: revision bestätigt, Anzeige „gesichert“
    D-->>H: entwurfGeaendert
    WR->>W: Absenden
    W->>W: als ausstehend merken
    W->>D: POST absenden
    D->>H: pruefeAbgabe
    H-->>D: zulässig
    D->>P: Bogen mit Prüfsumme sofort schreiben
    D->>H: bogenAbgesendet
    H->>H: in die Veranstaltung übernehmen
    D-->>W: abgesendet
```

Je Runde läuft immer nur eine Übertragung von Entwürfen. Tippt der Wertungsrichter schneller, als das Netz antwortet, schickt die Seite danach gleich den neuesten vollständigen Bogen und lässt Zwischenstände aus.

Weicht die Zahl der Kreuze von der Vorgabe ab, antwortet der Server mit 409 `warnung`; die Seite fragt nach und sendet mit `bestaetigt`. Fehlende oder doppelte Plätze lehnt er mit 422 `plaetze` ab, unvollständige AJS-Bögen mit 422 `unvollstaendig`. AJS-Runden werden je Tanz freigegeben und abgesendet.

Die Quittung geht erst hinaus, nachdem Ablage und Übernahme durchlaufen sind, denn alles geschieht im selben Faden. Scheitert das Schreiben auf den Datenträger, quittiert der Rechner trotzdem und zeigt den Fehler im Reiter „Digis“ (DK-3).

In der App kehrt die Seite zehn Sekunden nach der Quittung oder mit „Fertig“ zur Startseite zurück und meldet sich ab, bei AJS erst nach dem letzten Tanz. Solange für eine freigegebene Runde etwas ungesendet ist, bleibt sie stehen.

### 6.5 Verbindung bricht während der Wertung ab [gebaut]

```mermaid
stateDiagram-v2
    [*] --> Gesichert
    Gesichert --> Lokal: Eingabe
    Lokal --> Gesichert: Quittung mit gleicher Revision
    Lokal --> Lokal: Netzfehler, nächster Versuch nach 3 s
    Lokal --> Ausstehend: Absenden
    Gesichert --> Ausstehend: Absenden
    Ausstehend --> Ausstehend: Netzfehler, nächster Versuch nach 3 s
    Ausstehend --> Abgesendet: Quittung
    Ausstehend --> Lokal: Ablehnung mit Hinweis
    Abgesendet --> Gesichert: Turnierrechner öffnet zur Korrektur
```

Eine Anfrage gilt nach sechs Sekunden ohne Antwort als gescheitert. Wiederholt wird nur nach Netzfehlern. Lehnt der Server ab, endet der Versuch mit einem Hinweis.

Geht nur die Quittung verloren, sendet das Gerät den Bogen noch einmal. Der Server erkennt gleiche Werte und antwortet mit `wiederholt: true`, ohne ein zweites Mal zu buchen. Ältere Entwürfe beantwortet er mit `veraltet: true`.

### 6.6 Digi fällt aus, Ersatzgerät übernimmt [gebaut]

Der Wertungsrichter meldet sich auf einem anderen Gerät mit seiner PIN an. Der Server antwortet mit 409 `bereits_angemeldet`, die Seite fragt nach und wiederholt die Anmeldung mit `ersetzen: true`. Das alte Gerät bekommt beim nächsten Abgleich 401 `verdraengt`. Das neue lädt den letzten Entwurf, den der Turnierrechner quittiert hat. Eingaben, die nur auf dem alten Gerät lagen, fehlen dort.

Ist der Wertungsrichter an ein bestimmtes Gerät gebunden, lehnt der Server ein anderes mit 409 `geraet_gebunden` ab. Die Bindung löst dann zuerst die Turnierleitung.

### 6.7 Korrektur eines abgesendeten Bogens [gebaut]

Nur der Turnierrechner kann einen Bogen wieder öffnen, und nur mit Begründung. Das Hauptfenster prüft vorher, ob die Werte im Modell noch unverändert dem Bogen entsprechen. Dann nimmt es sie heraus. Das Gerät sieht beim nächsten Abgleich `abgesendet: false` und zeigt den Hinweis zur Korrektur. In der App hat sich der Wertungsrichter meist schon abgemeldet und gibt die PIN neu ein; bei fester Zuordnung öffnet sich die Wertung von selbst.

### 6.8 Runde ändert sich nach der Freigabe [gebaut]

Jede Freigabe merkt sich Startnummern, Tänze, Wertungsrichter, die AJS-Festlegung und die Bausteine der Runde. Das Hauptfenster übergibt dem Server jede Änderung am Modell nach 300 ms. Passt die Runde nicht mehr zur Freigabe, liefert der Auftrag `passt: false`, und Entwürfe wie Abgaben enden mit 409 `runde_geaendert`.

Eine neue Freigabe erhält eine neue Kennung. Bögen mit gleichen Startnummern, Tänzen und gleicher AJS-Festlegung ziehen um, am Rechner und auf dem Gerät. Wechselt nur das Wertungsgericht, behält die Freigabe ihre Kennung, damit die übrigen Wertungsrichter ohne Unterbrechung weiterarbeiten.

### 6.9 Digi fest an einen Rechner binden [gebaut]

Der Turnierrechner beansprucht ein Digi mit `fest: true` in jedem `puls`. Entscheiden muss die App, weil nur sie alle Rechner kennt: Der erste behält das Digi. Den anderen meldet sie im `stand`, wem es gehört, worauf diese ihren Anspruch aufgeben.

Hört die App 60 Sekunden nichts vom Besitzer, ist das Digi frei. Kommt er zurück, gilt die Bindung wieder, sofern sie inzwischen kein anderer hat. Startet derselbe Rechner auf einem anderen Port neu, erkennt ihn die App am gleichen Fingerabdruck. Löst jemand die Bindung am Digi, während der Rechner nicht verbunden ist, holt die App die Meldung `loesen` beim nächsten Kontakt nach.

### 6.10 Turnierrechner startet neu [gebaut]

Beim Öffnen der Veranstaltung lädt der Dienst `<name>.digi`. PINs, Sitzungen, Freigaben mit ihren Kennungen, Entwürfe und Bögen sind wieder da, die Geräte arbeiten ohne neue Anmeldung weiter. Fehlt am Rechner ein Entwurf, den er schon quittiert hatte, setzt das Gerät seinen Zähler zurück und sendet erneut. Abgesendete Bögen, die nicht mehr in die Veranstaltungsdatei gelangt sind, meldet der Dienst ein zweites Mal an das Hauptfenster.

Scheine überstehen den Neustart nicht. Ohne gespeicherte Veranstaltungsdatei ist auch der übrige Zustand verloren.

---

## 7 Verteilungssicht

```mermaid
flowchart LR
    subgraph Halle["Hallennetz"]
        subgraph TR1["Turnierrechner Saal 1"]
            P1["tanzturnier<br/>TCP 8090, 8091, 8190, 8191<br/>UDP 5353"]
            F1[("name.digi<br/>name.digiprotokoll")]
            K1[("netz-schluessel.pem<br/>netz-zertifikat.pem")]
            P1 --- F1
            P1 --- K1
        end
        subgraph TR2["Turnierrechner Saal 2"]
            P2["tanzturnier"]
        end
        AP["WLAN Access Point"]
        B["Digi im Browser"]
        A["Digi-App"]
    end
    P1 --- AP
    P2 --- AP
    AP -->|"HTTP 8090"| B
    AP -->|"HTTPS 8190, WSS 8191, mDNS"| A
```

Auf dem Turnierrechner läuft alles in einem Prozess, zusätzliche Dienste sind nicht nötig. Die Firewall muss die vier TCP-Ports und UDP 5353 zulassen; unter Windows ist das nicht geprüft. Lässt sich der verschlüsselte Zugang nicht öffnen, arbeitet der Browserweg trotzdem weiter.

Die Begleitdateien liegen neben der Veranstaltungsdatei, Schlüssel und Zertifikat im Einstellungsordner des Rechners. Der Fingerabdruck bleibt deshalb über Veranstaltungen hinweg gleich.

Das WLAN muss Verkehr zwischen den Geräten erlauben. Eine Client-Isolation, wie sie Gastnetze oft haben, trennt Digi und Turnierrechner vollständig. Wird nur Multicast gefiltert, scheitert die Suche, der Zugang über die eingetragene Adresse funktioniert weiter.

Jeder Turnierrechner hat eigene PINs, Sitzungen und Freigaben. Wie Digis mit dem Turnier zu einem anderen Arbeitsplatz wandern, ist im Mehrplatzbetrieb festgelegt, aber nicht gebaut (`mehrplatz.md`, Abschnitt 8) [geplant].

---

## 8 Querschnittliche Konzepte

### 8.1 Schnittstelle v1 der Wertungsseite

| Aufruf | Zweck |
|---|---|
| `GET /api/digi/v1/start` | Sprache vor der Anmeldung, zugleich Prüfung der Erreichbarkeit |
| `POST /api/digi/v1/anmelden` | PIN, Token oder Schein gegen Sitzung tauschen |
| `GET /api/digi/v1/auftrag` | freigegebene Runden und eigener Bogenstand, nimmt den Akkustand mit |
| `PUT /api/digi/v1/runde/<freigabe>/entwurf` | Zwischenstand sichern |
| `POST /api/digi/v1/runde/<freigabe>/absenden` | Bogen verbindlich abgeben |
| `POST /api/digi/v1/abmelden` | Sitzung beenden |

Die Aufrufe unter `/api/digi/v1/verwaltung/…` nimmt der Server nur vom Turnierrechner selbst an.

Fehler kommen als JSON mit `fehler` und deutschem `text`. Der Code steuert das Verhalten des Geräts:

| Status | Codes | Reaktion des Geräts |
|---|---|---|
| 400 | `geraet_fehlt` | Meldung auf der Anmeldeseite |
| 401 | `pin_falsch`, `token_ungueltig`, `schein_ungueltig` | Eingabe wiederholen |
| 401 | `verdraengt`, `sitzung_beendet`, `sitzung_unbekannt` | Sitzung verwerfen, neu anmelden; Entwürfe bleiben auf dem Gerät |
| 403 | `nicht_eingeteilt`, `fremde_spalte` | Hinweis, kein neuer Versuch |
| 404 | `freigabe_unbekannt` | Hinweis, kein neuer Versuch |
| 409 | `bereits_angemeldet`, `warnung` | Rückfrage, dann mit `ersetzen` oder `bestaetigt` wiederholen |
| 409 | `geraet_gebunden`, `runde_geaendert` | Hinweis, die Turnierleitung muss eingreifen |
| 409 | `abgesendet` | Bogen als abgesendet führen |
| 409 | `entwurf_verworfen` | leeren Bogen übernehmen |
| 422 | `werte_ungueltig`, `plaetze`, `unvollstaendig` | Mängel anzeigen, zurück zur Wertung |
| 429 | `zu_viele_versuche` | Wartezeit anzeigen |

### 8.2 Nachrichten der App

Über den WebSocket laufen JSON-Texte mit dem Feld `art`. Die App sendet `hallo`, `stand`, `puls`, `pin`, `werten`, `loesen` und `tschuess`, der Rechner `hallo`, `stand`, `puls` und `pin`. Beide schicken `stand` nur, wenn sich etwas geändert hat. `werten` beantwortet der Rechner ebenfalls mit `pin`. Wertungen laufen nie über diesen Kanal.

### 8.3 Fristen und Grenzen

| Wert | Bedeutung | Stelle |
|---|---|---|
| 1 s / 5 s | Lebenszeichen der App / danach getrennt | `kDigiPulsMs`, `kDigiGetrenntMs`; `PULS_MS`, `GETRENNT_MS` |
| 2 s | Pause vor neuem Verbindungsversuch der App | `NOCHMAL_MS` |
| 60 s | so lange hält eine Bindung ohne Kontakt | `BINDUNG_MS` |
| 3 s | Warten auf Antworten zur PIN | `PIN_FRIST_MS` |
| 120 s | Gültigkeit eines Scheins | `DigiDienst::stelleScheinAus` |
| 3 s / 6 s | Abgleich der Seite / Abbruch einer Anfrage | `digi.js` |
| 9 s / 10 s | Seite zeigt „getrennt“ / Rechner zeigt das Gerät als getrennt | `digi.js`, `m_frist` |
| 10 s | Rückkehr zur Startseite nach der Quittung | `RUECKKEHR_MS` |
| 5 Fehler, 30 s | Sperre der Anmeldung je Adresse | `DigiDienst::anmelden` |
| 10 Fehler in 60 s, 30 s | Sperre der PIN-Fragen je Adresse | `DigiDienst::fragePin` |
| 250 ms | späteste Ablage eines Entwurfs | `m_ablageTakt` |
| 300 ms | Übergabe von Modelländerungen an den Server | `m_serverTakt` |
| 10 s / 1 s / 120 s | mDNS: eigene Meldung / Mindestabstand der Antworten / Gültigkeit | `digisuche.cpp` |
| 300, 8 KiB | WebSockets der App je Rechner, Größe einer Nachricht | `digiverbindungen.cpp` |
| 512, 256 | HTTP-Verbindungen insgesamt, je Adresse | `HttpGrenzen` |

### 8.4 Kennungen und Geheimnisse

| Name | Bildung | Lebensdauer | Verwendung |
|---|---|---|---|
| PIN | 6 Ziffern, zufällig, je Wertungsrichter | bis zu neuen PINs | Anmeldung |
| Einmal-Token | 16 Zeichen | bis zur Benutzung | persönlicher QR-Code |
| Schein | 24 Zeichen | 2 Minuten, einmalig | Übergabe von der App an die Seite |
| Sitzung | 32 Zeichen | bis Abmeldung, Ersatz oder neuer PIN, kein zeitlicher Ablauf | `Authorization: Bearer` |
| Freigabe-ID | 8 Zeichen | bis Sperre oder neuer Freigabe | Pfad der Aufrufe, Schlüssel im lokalen Speicher |
| Geheimnis der App | Android: Hash der `ANDROID_ID`; iOS: UUID im Schlüsselbund | übersteht die Neuinstallation | weist das Digi im `hallo` aus |
| Gerätekennung am Rechner | Kurzform und Teil eines SHA-256 über das Geheimnis | wie das Geheimnis | Bindung, Status, Protokoll |
| Digi-ID | 4 Zeichen aus dem Geheimnis | wie das Geheimnis | nur Anzeige |
| Fingerabdruck | SHA-256 über das Zertifikat | bis zu neuen Schlüsseldateien, Zertifikat 10 Jahre gültig | erkennt den Turnierrechner |

### 8.5 Widerspruchsfreie Bögen

Ein Bogen gehört zu Turnier, Runde, Wertungsrichter und bei AJS zum Tanz. Der Wertungsrichter ergibt sich allein aus der Sitzung; nennt die Anfrage einen anderen, wird sie abgelehnt. Jede Eingabe erhöht die Revision auf dem Gerät. Der Server nimmt einen Entwurf nur an, wenn dessen Revision höher ist als die gespeicherte, übertragen wird stets der ganze Bogen.

Ist ein Bogen abgesendet, ändert ihn kein Gerät mehr. Vor der Quittung prüft das Hauptfenster, ob für den Wertungsrichter schon etwas von Hand erfasst ist. So überschreibt ein Digi keinen Papierzettel.

### 8.6 Sicherheit

In der App läuft alles nach der Suche über TLS. Sie vergleicht das Zertifikat des Rechners mit dem Fingerabdruck, sowohl beim WebSocket als auch beim Laden der Seite; fremde Seiten blockt die Hülle. Im Browser gibt es keine Verschlüsselung, dort sind PIN, Sitzung und Wertung mitlesbar.

PIN-Liste, Verwaltungsseite und QR-Codes gibt der Server nur an Loopback-Adressen heraus. Schreibende Aufrufe der Verwaltung brauchen zusätzlich den Kopf `X-Tz-Verwaltung: 1`. Eine fremde Webseite im Browser des Turnierrechners löst damit eine Vorabprüfung aus, die der Server nie beantwortet.

Eingegebene PINs und Tokens stehen nie im Protokoll, auch nicht bei Fehlversuchen. In `<name>.digi` liegen PINs, Tokens und Sitzungen im Klartext (R22). Schwachstellen nennt Abschnitt 11.

### 8.7 Versionen

Die Version steht im Pfad und im Feld `version`, zurzeit 1. Neue Felder kommen additiv hinzu, unverträgliche Änderungen verlangen eine v2 neben v1. Für die Wertungsseite ist das unkritisch, weil Seite und Server aus demselben Programm stammen. Auf dem WebSocket nennen beide Seiten ihre Version im `hallo`, ausgewertet wird sie bisher weder vom Rechner noch von der App (DK-5).

### 8.8 Prüfung

| Test | Umfang |
|---|---|
| `tst_digi`, `tst_digiajs` | Schnittstelle v1 von der Anmeldung bis ins Modell |
| `tst_digisuche` | mDNS-Fragen und Antworten, defekte Pakete |
| `tst_digiverbindungen` | WebSocket, PIN-Frage, Schein, Bindung zwischen zwei Rechnern, Neustart |
| `tst_digiablage` | Neustart, Protokollkette, defekte Dateien |
| `tests/digi-live.mjs` | schnelle Eingaben, Netzverlust und verlorene Quittung in der Wertungsseite; in CTest als `digi_live`, wenn Node vorhanden ist |
| `ZentraleTest.kt`, `ZentraleTests.swift` | Regeln der App, auf beiden Systemen gleich |

`digi_testserver` stellt mehrere Turnierrechner nach. Mit dem Zusatz `suche` antwortet er auch auf Bonjour-Anfragen echter Geräte.

---

## 9 Architekturentscheidungen

Die Entscheidungen stehen mit Begründung und verworfenen Wegen in `arc42.md`. Diese hier prägen die Digi-Kommunikation:

| ADR | Entscheidung | Folge für die Kommunikation |
|---|---|---|
| ADR-04 | Werten auf einer Web-Seite | Eine Oberfläche für Browser und App |
| ADR-15 | Zustand und Protokoll in Begleitdateien | Sitzungen und Entwürfe überstehen den Neustart |
| ADR-16 | Selbst ausgestelltes Zertifikat, Vergleich des Fingerabdrucks | TLS ohne Zertifizierungsstelle; die App nutzt dieselbe Identität |
| ADR-27 | Eigene HTTP-Schicht | WebSocket braucht einen eigenen Port |
| ADR-31 | Suche über DNS-SD, ständige TLS-Verbindung zu allen Rechnern | Kein QR-Scan in der App, dafür UDP 5353 und zwei weitere TCP-Ports |

Zwei Festlegungen daraus sind im Quelltext leicht zu übersehen. Die Ports der App sind fest und werden nie zufällig gewählt, weil der Browserspeicher an Adresse und Port hängt; auf einem anderen Port fände die Seite ihre ungesendeten Wertungen nicht wieder. Und über die Bindung entscheidet die App, nicht der Rechner, weil zwei Rechner einander nicht kennen müssen.

---

## 10 Qualitätsanforderungen

| Nr. | Situation | Erwartetes Verhalten | Stand |
|---|---|---|---|
| DK-Q1 | WLAN fällt mitten in der Runde aus | Wertung geht am Gerät weiter und wird nach der Rückkehr des Netzes beim nächsten Abgleich gesendet | [gebaut], `digi_live` |
| DK-Q2 | Quittung einer Abgabe geht verloren | Zweites Senden bucht nicht doppelt | [gebaut], `tst_digi` |
| DK-Q3 | Digi fällt aus | Ersatzgerät setzt mit dem letzten quittierten Entwurf fort | [teilweise], auf echten Geräten offen |
| DK-Q4 | Turnierrechner startet neu | Geräte arbeiten ohne Anmeldung weiter | [gebaut], `tst_digiablage` |
| DK-Q5 | Startnummern ändern sich nach der Freigabe | Kein Wert gelangt in eine falsche Zelle | [gebaut], `tst_digi` |
| DK-Q6 | Zwei Säle im selben Netz | Eine PIN-Eingabe führt zum richtigen Rechner | [teilweise], im iOS-Simulator geprüft |
| DK-Q7 | Jemand probiert PINs durch | Pause nach 5 Fehlern bei der Anmeldung, nach 10 bei der PIN-Frage | [gebaut], `tst_digi`, `tst_digiverbindungen` |
| DK-Q8 | Jemand liest im WLAN mit | PIN und Wertung bleiben geheim | App [gebaut], Browser nicht erfüllt |
| DK-Q9 | Viele Digis gleichzeitig | Bis zu 300 App-Verbindungen je Rechner sind zugelassen | [offen], kein Lasttest belegt |

---

## 11 Risiken und technische Schulden

| Nr. | Risiko | Auswirkung | Gegenmittel |
|---|---|---|---|
| R5 | Kein TLS im Browser; mDNS-Antworten sind nicht unterschrieben | Mitlesen im Browserweg. Ein falscher Turnierrechner kann eingegebene PINs abgreifen. | App nutzen, Zugang zum WLAN beschränken |
| R6 | Auf echten Geräten kaum geprüft | Unerwartetes Verhalten von Suche und Energiesparen | Probe im Hallen-WLAN vor dem Turnier |
| R22 | Geheimnisse im Klartext in `<name>.digi` | Wer die Datei hat, kann sich anmelden | Begleitdateien nicht weitergeben, danach neue PINs |
| DK-1 | Die App schickt ihr Geheimnis im `hallo` an jeden gefundenen Rechner, auch bei fester Bindung | Ein falscher Turnierrechner könnte sich damit beim echten als dieses Digi ausgeben. Bei fester Zuordnung bekäme er ohne PIN einen Schein und könnte werten. Aus dem Quelltext abgeleitet, nicht erprobt. | Offen. Denkbar ist ein je Rechner anderes Geheimnis, abgeleitet aus Geheimnis und Fingerabdruck |
| DK-2 | Der WebSocket auf P+1 verlangt keine Anmeldung und verteilt `digistatus` an alle Verbundenen | Jedes Gerät im Netz sieht Namen, Adressen, Akku und Fortschritt der Wertungsrichter, aber keine Wertungen und PINs | Offen. Im Quelltext wertet außer einem Test niemand `digistatus` aus, die Meldung könnte entfallen |
| DK-3 | Der Rechner quittiert auch, wenn `<name>.digi` nicht geschrieben werden konnte | Nach einem Absturz kann ein Bogen fehlen, den das Gerät für abgesendet hält | Hinweis im Reiter „Digis“ beachten; der Bogen liegt dann noch im Speicher der Seite |
| DK-4 | Multicast-Filter oder Client-Isolation im WLAN | Suche oder Verbindung scheitert | Eigener Access Point; bei reinem Multicast-Filter Adresse von Hand |
| DK-5 | Version im `hallo` wird nicht ausgewertet | Eine unverträgliche Änderung fiele erst durch Fehlverhalten auf | Vor einer v2 Prüfung in Rechner und App ergänzen |
| DK-6 | Sperren zählen je IP-Adresse | Mehrere Geräte hinter einer Adressumsetzung sperren sich gegenseitig | Access Point als Bridge betreiben, nicht als Router |
| DK-7 | Sitzungen laufen nicht von selbst ab | Ein vergessenes Gerät im Browser bleibt angemeldet | Abmelden, Sitzung am Turnierrechner beenden oder neue PIN |

---

## 12 Glossar

| Begriff | Bedeutung |
|---|---|
| Abgleich | Regelmäßige Anfrage der Wertungsseite, die den Auftrag holt und Ungesendetes nachreicht |
| Auftrag | Antwort des Servers mit allen Runden, die der angemeldete Wertungsrichter werten soll |
| Bindung | Ein Digi gehört fest zu einem Turnierrechner |
| Bogen | Alle Werte eines Wertungsrichters für eine Runde, bei AJS für einen Tanz |
| Digi | Handy oder Tablet eines Wertungsrichters, mit Browser oder App |
| Entwurf | Noch nicht abgesendeter Bogen am Turnierrechner |
| Fingerabdruck | SHA-256 des Zertifikats eines Turnierrechners. Nicht zu verwechseln mit dem Abdruck einer Freigabe, der die Runde beschreibt |
| Freigabe | Erlaubnis, eine Runde oder einen AJS-Tanz digital zu werten |
| Puls | Lebenszeichen auf dem WebSocket der App |
| Revision | Zähler, den das Gerät mit jeder Eingabe erhöht |
| Schein | Kurzlebiger Ersatz für die PIN bei der Anmeldung aus der App |
| Zuordnung | Ein gebundenes Digi gehört zusätzlich fest zu einem Wertungsrichter |

## Änderungsverlauf

| Datum | Änderung | Anlass |
|---|---|---|
| 2026-12-25 | Erstfassung, aus Quelltext und Fachdokumenten abgeleitet | Nutzerauftrag |

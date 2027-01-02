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

Es gibt zwei Wege. Im Browser öffnet der Wertungsrichter die Adresse des Turnierrechners über einen QR-Code. Die Digi-App für Android und iOS findet alle Turnierrechner im Netz selbst. Danach zeigt sie eine eigene Wertungsmaske (ADR-32). Anmeldung und Übertragung der Wertung laufen auf beiden Wegen über dieselbe Schnittstelle v1.

### 1.2 Qualitätsziele

| Rang | Ziel | Bedeutung für die Kommunikation |
|---|---|---|
| 1 | Keine Wertung geht verloren | Jede Eingabe liegt zuerst auf dem Gerät. Solange das WLAN steht, geht sie sofort als Teilergebnis an den Turnierrechner. Als gesichert gilt sie erst nach dessen Quittung. |
| 2 | Keine Wertung landet falsch | Das Gerät bestimmt nie selbst, für wen es wertet. Eine geänderte Runde nimmt keine alten Bögen mehr an. |
| 3 | Nachvollziehbarkeit | Anmeldung, Entwurf, Abgabe und Korrektur stehen in einem verketteten Protokoll. |
| 4 | Betrieb ohne Internet und ohne Einrichtung | Weder Cloud noch Namensauflösung noch Zertifizierungsstelle werden gebraucht. |
| 5 | Vertraulichkeit | PINs und Wertungen sind im WLAN nicht mitlesbar. In der App erfüllt, im Browser nicht; der Browserweg lässt sich ausschalten (6.3). |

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

Die App erscheint nicht zusammen mit dem Turnierprogramm. Alte Apps treffen auf neue Rechner und umgekehrt. Seit die Wertungsmaske in der App steckt, vergleicht diese deshalb die Fassung der Schnittstelle und sagt, welche Seite zu alt ist (8.7).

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
    TL -->|"PINs freigeben,<br/>Digi zuordnen, Bogen zurückgeben"| TR
    TR -->|"Gerätestatus, Live-Ansicht"| TL
    TR <-->|"abgesendeter Bogen, geänderte Runde"| MODELL
```

Nicht zu diesem Thema gehören die Auswertung der Bögen, die Verbindung der Turnierrechner untereinander ([`mehrplatz.md`](mehrplatz.md)) sowie Saalmonitor und Tablet der Turnierleitung. Die beiden letzten nutzen allerdings denselben Webserver.

### 3.2 Technischer Kontext

P ist der HTTP-Port des Turnierrechners. Das Programm versucht 8090, dann 8092 und so weiter, insgesamt 20 Paare. Der verschlüsselte Zugang liegt 100 höher; ist dort belegt, folgt wieder das nächste Paar.

| Kanal | Port | Partner | Inhalt | Schutz |
|---|---|---|---|---|
| HTTP | TCP P (ab 8090) | Browser der Digis | Seite `/digi`, Schnittstelle `/api/digi/v1/…` | keiner |
| WebSocket | TCP P+1 (ab 8091) | Monitore, Tablet der Turnierleitung | Meldungen `geaendert`, `leitung`, ohne weiteren Inhalt | keiner, auch keine Anmeldung |
| HTTPS | TCP P+100 (ab 8190) | Wertungsmaske der App | dieselben Routen wie HTTP | TLS ab 1.2, Fingerabdruck |
| WebSocket über TLS | TCP Port der App + 1 (ab 8191) | Digi-App | Lebenszeichen, Startseite, PIN-Frage, Bindung | TLS ab 1.2, Fingerabdruck |
| mDNS | UDP 5353, Gruppe 224.0.0.251 | Digi-App | Dienst `_tanzdigi._tcp` mit Adresse, Port und Fingerabdruck | keiner, nicht unterschrieben |

Weder die Seite `/digi` noch die Verwaltungsseite öffnet einen WebSocket. Beide fragen über HTTP nach. Die App holt den Auftrag ebenfalls alle drei Sekunden über HTTPS und zusätzlich sofort, wenn der Rechner auf dem WebSocket eine Änderung meldet. Der Kanal auf P+1 gehört zu Monitoren und Tablet. Den Gerätestatus verteilt der Server dort nicht mehr (DK-2).

---

## 4 Lösungsstrategie

Im Browser kommt die Wertungsseite vom Turnierrechner, Oberfläche und Prüfregeln passen dort immer zusammen (ADR-04). Die Apps bringen ihre Maske selbst mit und bekommen vom Rechner nur Daten (ADR-32). So laufen sie nach einem Neustart auch ohne erreichbaren Turnierrechner weiter. Was gilt, entscheidet in beiden Fällen der Server: Er prüft jede Abgabe erneut.

Browser und App folgen denselben Regeln. Festgehalten sind sie in gemeinsamen Testfällen (`tests/digi-regeln.json`, `tests/digi-ablauf.json`), nicht in gemeinsamem Quelltext.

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
        SEITE["Wertungsseite<br/>digi.js (Browser)"]
        subgraph App["Digi-App"]
            HUELLE["Hülle<br/>MainActivity, HauptController"]
            WERTUNG["Wertung und Maske"]
            ZENTRALE["Zentrale<br/>Regeln ohne Netz"]
            NETZ["Netz<br/>Suche, TLS, WebSocket"]
        end
        HUELLE --- WERTUNG
        WERTUNG --- NETZ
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
    NETZ <-->|"HTTPS"| WEB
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
| Zugang | `src/server/digizugang.*` | PINs, Sitzungen, Bindungen und Zuordnungen der Geräte, Bremse gegen Ausprobieren; gehört dem `DigiDienst`. |
| Regeln ohne Dienst | `digifreigabe.*`, `digieingabe.*`, `digiauftrag.*`, `digianzeige.*`, `digibogen.*`, `digihandstand.*`, `digiregeln.*`, `digizustand.*` | Freie Funktionen über den Stand (`digidaten.h`): freigeben, Abgaben prüfen, Antworten bilden, Bögen eintragen und vergleichen. Buchen, Speichern und Melden bleibt im `DigiDienst`. |
| DigiProtokoll | `src/server/digiprotokoll.*` | Hängt Ereignisse an `<name>.digiprotokoll` an und prüft die Kette. |
| Hauptfenster | `src/app/hauptfenster.cpp`, `src/app/digianbindung.cpp` | Startet Server und Suche; `Digianbindung` prüft Abgaben am aktuellen Modell (`digiabgabe.cpp`) und übernimmt Bögen. |
| Digiseite, Digi-Übersicht | `src/app/digiseite.*`, `src/app/digiuebersicht.*` | Freigabe, Live-Ansicht, Korrektur; Benennen, Binden und Zuordnen der Geräte. |

### 5.3 Digi

| Baustein | Quelltext | Aufgabe |
|---|---|---|
| Wertungsseite | `src/server/web/digi/digi.js` | Anmeldung, Eingabe, lokaler Speicher, Abgleich und Nachsenden |
| Zentrale | `Zentrale.kt`, `Zentrale.swift` | Regeln der App: Bindung, PIN-Frage, Startseite, Wechsel zwischen Startseite und Wertung. Ohne Netz und Oberfläche, auf beiden Systemen mit gleichen Testfällen. |
| Wertung (Android) | `Wertung.kt`, `Regeln.kt` | Anmeldung, Auftrag, Eingabe, Entwurf, Abgleich, Absenden, Korrektur, Ende der Runde. Ohne Netz und Oberfläche. |
| Maske (Android) | `Maske.kt`, `Bausteine.kt`, `Texte.kt` | Anzeige und Tippflächen; Texte deutsch und englisch aus `mobil/gemeinsam/wertung.json` |
| Wertung und Maske (iOS) | `Wertung.swift`, `Regeln.swift`, `Maske.swift` | Gegenstücke zu den beiden Zeilen darüber |
| Dateiablage | `Dateiablage.kt`, `Altbestand.kt`; `Dateiablage.swift`, `Altbestand.swift`, `Altspeicher.swift` | Bögen, Auftrag und Sitzung als Dateien im Gerät; einmalige Übernahme aus dem Speicher der früheren WebView |
| Netz | `Netz.kt`, `Netz.swift`, `Http.swift` | Suche, TLS mit Vergleich des Fingerabdrucks, WebSocket, WLAN-Daten, Aufrufe der Schnittstelle v1 |
| Training | `Training.kt`, `Training.swift` | Übungen aus `mobil/gemeinsam/training.json` und ein nachgestellter Turnierrechner im Gerät, ohne Netz und Speicher |
| Hülle | `MainActivity.kt`, `HauptController.swift` | Startseite, Menü und Sperre |

iOS stellt die Anfragen der Maske über das Network-Framework (`NWConnection`), nicht über `URLSession`. Dessen Transportsicherheit (ATS) prüft Zertifikate zusätzlich selbst, und ein selbst ausgestelltes Zertifikat an einer IP-Adresse kann daran scheitern. So gilt für Anfragen dieselbe Prüfung wie für den WebSocket, und die App braucht keine ATS-Ausnahme.

In älteren Apps mit WebView sprechen Seite und Hülle über drei kleine Schnittstellen miteinander. Die Seite ruft `zurStartseite(text)` auf, sobald niemand mehr angemeldet ist. Die Hülle ruft `setzeAkku(stand, laedt)` und `abgleich()` auf. An `TanzturnierDigi/` in der Browserkennung erkennt die Seite, dass sie in der App läuft.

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
    participant W as Wertungsmaske<br/>oder Wertungsseite

    WR->>A: PIN
    par an alle Rechner mit freigegebenen Turnieren
        A->>R1: pin (nr, pin)
        A->>R2: pin (nr, pin)
    end
    R1-->>A: nicht gefunden
    R2-->>A: gefunden, schein, wr, turniere
    A->>R1: tschuess (bei: Saal 2)
    A->>W: mit Schein öffnen
    W->>R2: POST anmelden (schein, geraet)
    R2-->>W: Sitzung, Wertungsrichter
    W->>R2: GET auftrag
```

Die Maske bekommt den Schein direkt; ältere Apps mit WebView hängen ihn hinter `#s=` an die Adresse der Seite. Die App wartet höchstens drei Sekunden auf Antworten. Passt die PIN in mehreren Sälen, wählt der Wertungsrichter. Der Schein gilt zwei Minuten, nur für dieses Digi und nur einmal. Während der Wertung bleibt allein die Verbindung zum zuständigen Rechner offen.

Ist das Digi einem Wertungsrichter fest zugeordnet, schickt die App statt der PIN die Nachricht `werten`, sobald der Rechner `bereit` meldet. Sie bekommt den Schein dann ohne Eingabe.

### 6.3 Anmelden im Browser [gebaut]

Der persönliche QR-Code enthält hinter `#t=` ein Einmal-Token. Dieser Teil der Adresse geht nicht an den Server; die Seite liest ihn aus, löscht ihn aus der Adresszeile und schickt das Token mit `anmelden`. Der allgemeine QR-Code führt nur zur Seite, dort folgt die PIN. Nach der Anmeldung ist das Token verbraucht, die PIN gilt weiter.

Im Browser nimmt der Rechner eine gültige PIN jederzeit an, solange der Browserweg eingeschaltet ist. Zu werten gibt es dort wie in der App erst etwas, wenn die PINs des Turniers freigegeben sind: Daran hängt, ob sich die Runden öffnen.

Ausschalten lässt er sich in „Digis einrichten …“ mit „Werten im Browser erlauben (unverschlüsselt)“. Die Wahl gilt für den ganzen Rechner, bleibt nach einem Neustart erhalten und steht ab Werk auf an. Ist sie aus, beantwortet der HTTP-Port jede Anfrage der Geräteschnittstelle mit 403 `nur_app`; ausgenommen ist nur das Abmelden. Über TLS ändert sich für die App nichts. Einmal-Tokens aus älteren QR-Codes gelten dann auf keinem Weg mehr, und QR-Codes und Browseradressen verschwinden aus dem Reiter, der PIN-Liste und der Verwaltungsseite.

Mit dem Ausschalten enden alle Sitzungen, die seit dem Programmstart über HTTP gearbeitet haben. Sind gerade solche Geräte verbunden, fragt das Programm vorher nach. Die Wertungsseite behandelt `nur_app` wie einen Netzausfall: Entwürfe und ausstehende Abgaben bleiben auf dem Gerät, sie fragt nur noch ohne Sitzungskennung nach. Wird der Weg wieder eingeschaltet, meldet sich der Wertungsrichter neu an und die Seite sendet nach. Die offene Seite `/digi` bleibt erreichbar, damit sie auf die App verweisen kann.

Eine PIN, die vor dem Ausschalten mitgelesen wurde, gilt weiter. Dagegen helfen nur neue PINs (Verwaltungsseite); das beendet alle Sitzungen, auch die der App.

### 6.4 Werten und absenden [gebaut]

```mermaid
sequenceDiagram
    actor WR as Wertungsrichter
    participant W as Wertungsseite<br/>oder Maske
    participant D as DigiDienst
    participant P as .digi und Protokoll
    participant H as Hauptfenster

    WR->>W: Kreuz oder Platz
    W->>W: Revision + 1, auf dem Gerät speichern
    W->>D: PUT entwurf (revision, werte)
    D->>P: Protokoll sofort, Zustand nach höchstens 250 ms
    D-->>W: revision bestätigt, Anzeige „gesichert“
    D-->>H: entwurfGeaendert
    WR->>W: Absenden
    W->>W: als ausstehend merken
    W->>D: POST absenden
    D->>H: pruefeAbgabe
    H-->>D: zulässig
    D->>P: Bogen schreiben, danach Protokoll mit Prüfsumme
    D->>H: bogenAbgesendet
    H->>H: in die Veranstaltung übernehmen
    D-->>W: abgesendet
```

Je Runde läuft immer nur eine Übertragung von Entwürfen. Tippt der Wertungsrichter schneller, als das Netz antwortet, schickt die Seite danach gleich den neuesten vollständigen Bogen und lässt Zwischenstände aus.

Weicht die Zahl der Kreuze von der Vorgabe ab oder steht ein Kreuz bei einem Paar, das in dieser Runde gar nicht angetreten ist, antwortet der Server mit 409 `warnung`; das Gerät fragt nach und sendet mit `bestaetigt`. Eine im Tanz schon bestätigte Kreuzzahl schickt es gleich mit `bestaetigt`, aber nicht, wenn auch ein Kreuz für ein ausgefallenes Paar dabei ist: Danach wurde noch nicht gefragt. Fehlende oder doppelte Plätze lehnt er mit 422 `plaetze` ab, unvollständige AJS-Bögen mit 422 `unvollstaendig`. Jeden Tanz bestätigt der Wertungsrichter einzeln (`fest`), bei AJS jeden Heat. Ein bestätigter Tanz ist gesperrt; einen Entwurf, der ihn ändert, weist der Server mit 409 `tanz_bestaetigt` ab, und das Gerät übernimmt den bestätigten Stand. Mit der Abgabe geht die Unterschrift vom Gerät mit, der Server antwortet mit der WDSF-Prüfsumme der Runde (`digitale-wertung.md`). AJS-Runden werden je Tanz freigegeben und abgesendet.

Jede Eingabe löst eine Übertragung aus, nicht erst der Wechsel des Tanzes oder das Absenden. Bei AJS gilt das schon für den ersten der beiden Tipper. Bei stehendem WLAN liegt der Stand damit immer auch am Turnierrechner.

Die Quittung einer Abgabe geht erst hinaus, wenn der Bogen auf dem Datenträger des Turnierrechners liegt. Scheitert das Schreiben, antwortet der Server mit 503 `nicht_gespeichert` und führt den Bogen als Teilergebnis im Speicher weiter. Das Gerät behält die Abgabe als ausstehend, versucht es alle drei Sekunden erneut und bittet den Wertungsrichter, die Turnierleitung zu holen. Der Reiter „Digis“ nennt den Grund. Der Rechner versucht das Schreiben zusätzlich alle zwei Sekunden selbst.

Einen Entwurf quittiert der Server, sobald er ihn im Speicher hat. Stürzt der Rechner in den 250 ms bis zum Schreiben ab, sendet das Gerät ihn nach dem Neustart erneut (6.10).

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
    Ausstehend --> Ausstehend: Netzfehler oder 5xx, nächster Versuch nach 3 s
    Ausstehend --> Abgesendet: Quittung
    Ausstehend --> Lokal: Ablehnung mit Hinweis
    Abgesendet --> Gesichert: Turnierrechner öffnet zur Korrektur
```

Eine Anfrage gilt nach sechs Sekunden ohne Antwort als gescheitert. Wiederholt wird nach Netzfehlern und nach Fehlern des Servers (5xx). Lehnt der Server ab, endet der Versuch mit einem Hinweis.

Geht nur die Quittung verloren, sendet das Gerät den Bogen noch einmal. Der Server erkennt gleiche Werte und antwortet mit `wiederholt: true`, ohne ein zweites Mal zu buchen. Ältere Entwürfe beantwortet er mit `veraltet: true`.

### 6.5a App startet neu, der Turnierrechner ist weg [gebaut]

Die App legt nach jeder Eingabe den ganzen Bogen als Datei ab, bevor sie ihn sendet. Dazu speichert sie den letzten Auftrag und die Sitzung. Getrennt wird nach Fingerabdruck des Rechners, Veranstaltung, Wertungsrichter und Freigabe. Geschrieben wird in eine zweite Datei, die nach `fsync` die alte ersetzt; ein Abbruch mittendrin lässt den vorigen Stand gültig. Scheitert das Speichern, steht das über der Maske.

Nach dem Neustart öffnet sich die Maske ohne Anfrage an den Rechner und ist bedienbar. Ist er wieder da, gleicht sie ab und sendet nach. Ist die Sitzung inzwischen beendet und noch etwas ungesendet, bleibt die Maske bei der PIN-Eingabe stehen. Zur Startseite kehrt sie erst zurück, wenn nichts mehr offen ist.

Im Browser braucht die Seite nach einem Neustart den Turnierrechner. Die Eingaben selbst liegen auch dort weiter auf dem Gerät.

### 6.6 Digi fällt aus, Ersatzgerät übernimmt [gebaut]

Der Wertungsrichter meldet sich auf einem anderen Gerät mit seiner PIN an. Der Server antwortet mit 409 `bereits_angemeldet`, die Seite fragt nach und wiederholt die Anmeldung mit `ersetzen: true`. Das alte Gerät bekommt beim nächsten Abgleich 401 `verdraengt`. Das neue lädt den letzten Stand vom Turnierrechner und öffnet den ersten Tanz, der noch nicht fertig ist. Bis dieser Stand da ist, lässt die Seite keine Eingabe zu. Eingaben, die das alte Gerät ohne WLAN nicht mehr senden konnte, fehlen dort; zwischen zwei Apps überträgt sie der QR-Film (6.6a).

Kommt das alte Gerät später wieder zum Einsatz, kann auf ihm noch Älteres ungesendet liegen, sogar mit höherer Revision. Der Auftrag nennt deshalb zu jedem Bogen, ob sein Stand von diesem Gerät stammt (`eigen`). Hat seit der letzten Quittung ein anderes weitergewertet, gilt dessen Stand, und das Gerät weist darauf hin. Seite und Apps verhalten sich hier gleich.

Ist der Wertungsrichter an ein bestimmtes Gerät gebunden, lehnt der Server ein anderes mit 409 `geraet_gebunden` ab. Die Turnierleitung ordnet den Wertungsrichter dann dem neuen Digi zu oder löst die Bindung.

### 6.6a Altes Digi ohne Netz: QR-Film [gebaut, auf echten Geräten offen]

Liegt auf dem alten Digi noch Ungesendetes, zeigt die App es als Folge kleiner QR-Codes, die fünfmal je Sekunde wechseln. Das Ersatzgerät liest sie mit der Kamera ab. Es muss online und mit der PIN desselben Wertungsrichters angemeldet sein (6.6).

```mermaid
sequenceDiagram
    participant A as Altes Digi (offline)
    participant B as Ersatzgerät
    participant T as Turnierrechner
    B->>T: anmelden (PIN, ersetzen)
    A-->>B: QR-Film, Bild 1 bis n im Kreis
    B->>T: POST film (verschlüsselt)
    T-->>B: Inhalt: offene Bögen
    B->>T: auftrag (frischer Stand)
    B->>B: prüfen, bei eigenen Eingaben nachfragen, übernehmen
    B->>T: entwurf oder absenden wie sonst
```

- **Inhalt:** alle offenen Bögen als JSON, mit zlib gepackt, samt Unterschrift (als Differenzen von Punkt zu Punkt). Merkpunkte bleiben auf dem alten Gerät.
- **Verschlüsselung:** AES-256-GCM, Schlüssel und Kennung aus der Sitzung des alten Geräts (`digifilm.h`). Wer den Bildschirm abfilmt, kann damit nichts anfangen. Das Ersatzgerät kann den Film auch nicht öffnen, nur der Turnierrechner. Er kennt verdrängte und beendete Sitzungen noch, auch nach einem Neustart und nach neuen PINs.
- **Bilder:** `TZF1:<Kennung>:<i>:<n>:<Teil>`, höchstens 180 Zeichen Base64url je Bild, damit QR-Version 10 reicht. Die Reihenfolge ist egal, ein verpasstes Bild kommt im nächsten Durchlauf.
- **Buchung:** Das Lesen bucht nichts. Das Ersatzgerät setzt die Revision über die des Rechners und sendet auf dem gewohnten Weg, alle Prüfungen aus 6.4 gelten. Doppelt zählen kann ein Bogen nicht. War er schon abgesendet, geht er samt Unterschrift ohne neues Tippen hinaus.
- **Frischer Stand:** Nach dem Öffnen holt das Ersatzgerät den Auftrag noch einmal. Erst damit entscheidet es (`filmstand` in den Regeln beider Apps), ob ein Bogen übernommen wird.
- **Vorrang:** Hat das Ersatzgerät schon weitergewertet, fragt es nach. Abgesendete Bögen, am Rechner verworfene Entwürfe und anders bestätigte Tänze ersetzt der Film nicht.
- **Grenzen:** Ist der Bildschirm defekt oder der Akku leer, bleibt nur der Papierzettel. Wurde die Runde inzwischen neu freigegeben (neue Kennung), passt der Film nicht mehr. Ist das ganze WLAN aus, kann auch das Ersatzgerät nichts holen; einen Scan direkt am Turnierrechner gibt es noch nicht. Der Browser kann weder zeigen noch scannen, die Kamera gibt es dort nur über https. Zum Abschreiben zeigt die Filmseite die Werte auch als Text.

### 6.7 Korrektur eines abgesendeten Bogens [gebaut]

Nur der Turnierrechner kann einen Bogen wieder öffnen, und nur mit Begründung. Das Hauptfenster prüft vorher, ob die Werte im Modell noch unverändert dem Bogen entsprechen. Dann nimmt es sie heraus. Das Gerät sieht beim nächsten Abgleich `abgesendet: false` und zeigt den Hinweis zur Korrektur. In der App hat sich der Wertungsrichter meist schon abgemeldet und gibt die PIN neu ein; bei fester Zuordnung öffnet sich die Wertung von selbst.

### 6.8 Runde ändert sich nach der Freigabe [gebaut]

Jede Freigabe merkt sich Startnummern, Tänze, Wertungsrichter, die AJS-Festlegung und die Bausteine der Runde. Das Hauptfenster übergibt dem Server jede Änderung am Modell nach 300 ms. Passt die Runde nicht mehr zur Freigabe, liefert der Auftrag `passt: false`, und Entwürfe wie Abgaben enden mit 409 `runde_geaendert`.

Sind die PINs des Turniers frei, gibt der Dienst die geänderte Runde im selben Zug neu frei; bei AJS tut das die Turnierleitung je Tanz. Eine neue Freigabe erhält eine neue Kennung. Bögen mit gleichen Startnummern, Tänzen und gleicher AJS-Festlegung ziehen um, am Rechner und auf dem Gerät. Wechselt nur das Wertungsgericht, behält die Freigabe ihre Kennung, damit die übrigen Wertungsrichter ohne Unterbrechung weiterarbeiten.

### 6.9 Digi fest an einen Rechner binden [gebaut]

Der Turnierrechner beansprucht ein Digi mit `fest: true` in jedem `puls`. Entscheiden muss die App, weil nur sie alle Rechner kennt: Der erste behält das Digi. Den anderen meldet sie im `stand`, wem es gehört, worauf diese ihren Anspruch aufgeben.

Hört die App 60 Sekunden nichts vom Besitzer, ist das Digi frei. Kommt er zurück, gilt die Bindung wieder, sofern sie inzwischen kein anderer hat. Startet derselbe Rechner auf einem anderen Port neu, erkennt ihn die App am gleichen Fingerabdruck. Löst jemand die Bindung am Digi, während der Rechner nicht verbunden ist, holt die App die Meldung `loesen` beim nächsten Kontakt nach.

### 6.10 Turnierrechner startet neu [gebaut]

Beim Öffnen der Veranstaltung lädt der Dienst `<name>.digi`. PINs, Sitzungen, Freigaben mit ihren Kennungen, Entwürfe und Bögen sind wieder da, die Geräte arbeiten ohne neue Anmeldung weiter. Fehlt am Rechner ein Entwurf, den er schon quittiert hatte, setzt das Gerät seinen Zähler zurück und sendet erneut. Abgesendete Bögen, die nicht mehr in die Veranstaltungsdatei gelangt sind, meldet der Dienst ein zweites Mal an das Hauptfenster.

Übernimmt ein Ersatzrechner die Veranstaltung samt `<name>.digi`, sind auch dort alle Teilergebnisse da. Feste Bindungen der Apps gelten auf ihm nicht, weil sich jedes Digi bei jedem Rechner mit einer anderen Kennung meldet. Der Dienst löst sie beim Laden und vermerkt das im Protokoll. Die Wertungsrichter melden sich mit ihrer PIN an.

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

### 8.1 Schnittstelle v1

| Aufruf | Zweck |
|---|---|
| `GET /api/digi/v1/start` | Sprache vor der Anmeldung, zugleich Prüfung der Erreichbarkeit |
| `POST /api/digi/v1/anmelden` | PIN, Token oder Schein gegen Sitzung tauschen |
| `GET /api/digi/v1/auftrag` | freigegebene Runden und eigener Bogenstand, nimmt den Akkustand mit |
| `PUT /api/digi/v1/runde/<freigabe>/entwurf` | Zwischenstand sichern |
| `POST /api/digi/v1/runde/<freigabe>/absenden` | Bogen verbindlich abgeben |
| `GET /api/digi/v1/app`, `GET /api/digi/v1/app/<version>/<stueck>` | Update der Android-App: Version, Größe, SHA-256; Inhalt in Stücken zu 128 KB. 404 = keins da (ADR-40) |
| `POST /api/digi/v1/film` | QR-Film eines Digis ohne Netz öffnen (6.6a); bucht nichts |
| `POST /api/digi/v1/abmelden` | Sitzung beenden |
| `POST /api/digi/v1/geraeteprotokoll` | Protokoll der Browserseite für die Fehlersuche, höchstens 16 KB und alle 2 s je Adresse, nach vielen Zeilen seltener (höchstens 400 je Minute). Ohne Anmeldung, deshalb steht vor jeder Zeile „Browser“ mit Gerät und Adresse |

Die Aufrufe unter `/api/digi/v1/verwaltung/…` nimmt der Server nur vom Turnierrechner selbst an.

Fehler kommen als JSON mit `fehler` und deutschem `text`. Der Code steuert das Verhalten des Geräts:

| Status | Codes | Reaktion des Geräts |
|---|---|---|
| 400 | `geraet_fehlt` | Meldung auf der Anmeldeseite |
| 401 | `pin_falsch`, `token_ungueltig`, `schein_ungueltig` | Eingabe wiederholen |
| 401 | `verdraengt`, `sitzung_beendet`, `sitzung_unbekannt` | Sitzung verwerfen, neu anmelden; Entwürfe bleiben auf dem Gerät |
| 403 | `nicht_eingeteilt`, `fremde_spalte` | Hinweis, kein neuer Versuch |
| 404 | `freigabe_unbekannt` | Hinweis, kein neuer Versuch |
| 403, 404, 422 | `film_fremd`, `film_unbekannt`, `film_ungueltig` | Hinweis, nichts übernommen |
| 404 | `version` (mit Feld `version`) | App zeigt, ob sie oder der Turnierrechner zu alt ist; Eingaben bleiben auf dem Gerät |
| 409 | `bereits_angemeldet`, `warnung` | Rückfrage, dann mit `ersetzen` oder `bestaetigt` wiederholen |
| 409 | `geraet_gebunden`, `runde_geaendert` | Hinweis, die Turnierleitung muss eingreifen |
| 409 | `abgesendet` | Bogen als abgesendet führen |
| 409 | `entwurf_verworfen` | leeren Bogen übernehmen |
| 409 | `tanz_bestaetigt` | bestätigten Stand vom Turnierrechner holen |
| 422 | `werte_ungueltig`, `plaetze`, `unvollstaendig` | Mängel anzeigen, zurück zur Wertung |
| 429 | `zu_viele_versuche` | Wartezeit anzeigen |
| 503 | `nicht_gespeichert` | Abgabe bleibt ausstehend, neuer Versuch nach 3 s |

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
| 3 s / 6 s | Abgleich / Abbruch einer Anfrage | `digi.js`; `ABGLEICH_MS`, `Netz.kt` |
| 9 s / 10 s | Gerät zeigt „getrennt“ / Rechner zeigt das Gerät als getrennt | `digi.js`, `KONTAKT_MS`; `m_frist` |
| 30 Tage | so lange bleiben übertragene Bögen auf dem Gerät, Ungesendetes ohne Frist (Android) | `Dateiablage.raeumeAuf` |
| 10 s | Rückkehr zur Startseite nach der Quittung | `RUECKKEHR_MS` |
| 5 Fehler in 60 s, 30 s | Sperre der Anmeldung je Adresse; je Wertungsrichter mit gültiger PIN von dort (10 min) ein Fehler mehr | `DigiDienst::anmelden` |
| 10 Fehler in 60 s, 30 s | Sperre der PIN-Fragen je Adresse, ebenso | `DigiDienst::fragePin` |
| 250 ms / 2 s | späteste Ablage eines Entwurfs / neuer Versuch nach einem Schreibfehler | `kEntprelltMs`, `kNochmalMs` |
| 300 ms | Übergabe von Modelländerungen an den Server | `m_serverTakt` |
| 10 s / 1 s / 120 s | mDNS: eigene Meldung / Mindestabstand der Antworten / Gültigkeit | `digisuche.cpp` |
| 300, 8 KiB | WebSockets der App je Rechner, Größe einer Nachricht | `digiverbindungen.cpp` |
| 512, 256 | HTTP-Verbindungen insgesamt, je Adresse | `HttpGrenzen` |

### 8.4 Kennungen und Geheimnisse

| Name | Bildung | Lebensdauer | Verwendung |
|---|---|---|---|
| PIN | 6 Ziffern, zufällig, je Wertungsrichter | bis zu neuen PINs | Anmeldung |
| Einmal-Token | 16 Zeichen | bis zur Benutzung | persönlicher QR-Code |
| Schein | 24 Zeichen | 2 Minuten, einmalig | Anmeldung aus der App ohne erneute PIN |
| Sitzung | 32 Zeichen | bis Abmeldung, Ersatz oder neuer PIN, kein zeitlicher Ablauf | `Authorization: Bearer` |
| Schlüssel des QR-Films | SHA-256 über einen festen Text und die Sitzung | wie die Sitzung, beim Turnierrechner auch danach | verschlüsselt den QR-Film (6.6a) |
| Freigabe-ID | 8 Zeichen | bis Sperre oder neuer Freigabe | Pfad der Aufrufe, Schlüssel im lokalen Speicher |
| Geheimnis der App | Android: Hash der `ANDROID_ID`; iOS: UUID im Schlüsselbund | übersteht die Neuinstallation | bleibt im Gerät |
| Kennung je Rechner | SHA-256 über den Fingerabdruck des Rechners und das Geheimnis | wie beide | weist das Digi im `hallo` aus, nur bei diesem Rechner |
| Gerätekennung am Rechner | Kurzform und Teil eines SHA-256 über die Kennung je Rechner | wie diese | Bindung, Status, Protokoll |
| Digi-ID | 4 Zeichen aus dem Geheimnis | wie das Geheimnis | nur Anzeige |
| Fingerabdruck | SHA-256 über das Zertifikat | bis zu neuen Schlüsseldateien, Zertifikat 10 Jahre gültig | erkennt den Turnierrechner |

### 8.5 Widerspruchsfreie Bögen

Ein Bogen gehört zu Turnier, Runde, Wertungsrichter und bei AJS zum Tanz. Der Wertungsrichter ergibt sich allein aus der Sitzung; nennt die Anfrage einen anderen, wird sie abgelehnt. Jede Eingabe erhöht die Revision auf dem Gerät. Der Server nimmt einen Entwurf nur an, wenn dessen Revision höher ist als die gespeicherte, übertragen wird stets der ganze Bogen.

Ist ein Bogen abgesendet, ändert ihn kein Gerät mehr. Vor der Quittung prüft das Hauptfenster, ob für den Wertungsrichter schon etwas von Hand erfasst ist. So überschreibt ein Digi keinen Papierzettel.

### 8.6 Sicherheit

In der App läuft alles nach der Suche über TLS. Sie vergleicht das Zertifikat des Rechners mit dem Fingerabdruck, beim WebSocket ebenso wie bei jeder Anfrage der Maske; passt es nicht, geht nichts hinaus. Im Browser gibt es keine Verschlüsselung, dort sind PIN, Sitzung und Wertung mitlesbar. Wer das nicht will, schaltet den Browserweg aus (6.3).

PIN-Liste, Verwaltungsseite und QR-Codes gibt der Server nur an Loopback-Adressen heraus. Schreibende Aufrufe der Verwaltung brauchen zusätzlich den Kopf `X-Tz-Verwaltung: 1`. Eine fremde Webseite im Browser des Turnierrechners löst damit eine Vorabprüfung aus, die der Server nie beantwortet.

Eingegebene PINs und Tokens stehen nie im Protokoll, auch nicht bei Fehlversuchen. In `<name>.digi` liegen PINs, Tokens und Sitzungen im Klartext (R22). Schwachstellen nennt Abschnitt 11.

### 8.7 Versionen

Die Version steht im Pfad und im Feld `version`, zurzeit 1. Neue Felder kommen additiv hinzu, unverträgliche Änderungen verlangen eine v2 neben v1. Im Browser ist das unkritisch, weil Seite und Server aus demselben Programm stammen.

Die Android-App prüft `version` in jedem Auftrag und bei der Anmeldung. Ist die Zahl größer als ihre eigene, meldet sie, dass die App zu alt ist; ist sie kleiner oder fehlt sie, ist der Turnierrechner zu alt. Damit das auch nach einer v2 klappt, beantwortet der Rechner `anmelden` und `auftrag` unter jeder fremden Fassung mit 404 `version` und nennt seine. Eine Rundenart oder ein AJS-Verfahren, das die App nicht kennt, zeigt sie nicht an und bittet um eine Aktualisierung.

 Auf dem WebSocket nennen beide Seiten ihre Version im `hallo`, ausgewertet wird sie bisher weder vom Rechner noch von der App (DK-5).

### 8.8 Prüfung

| Test | Umfang |
|---|---|
| `tst_digi`, `tst_digiajs` | Schnittstelle v1 von der Anmeldung bis ins Modell |
| `tests/digi-film.json` | gemeinsame Fälle des QR-Films für `tst_digi`, `FilmTest.kt` und `FilmTests.swift`: Verschlüsselung, Bilder, Übernahme |
| `tst_digisuche` | mDNS-Fragen und Antworten, defekte Pakete |
| `tst_digiverbindungen` | WebSocket, PIN-Frage, Schein, Bindung zwischen zwei Rechnern, Neustart, mitgehörte Kennung, Ersatzrechner |
| `tst_digiablage` | Neustart, Protokollkette, defekte Dateien, Abgabe bei Schreibfehler, Tausch eines Digis |
| `tests/digi-live.mjs` | schnelle Eingaben, Netzverlust, verlorene Quittung, Tausch eines Digis und Schreibfehler am Rechner in der Wertungsseite; in CTest als `digi_live`, wenn Node vorhanden ist |
| `ZentraleTest.kt`, `ZentraleTests.swift` | Regeln der App, auf beiden Systemen gleich |
| `WertungTest.kt` | Regeln und Ablauf der Wertung aus `tests/digi-regeln.json` und `tests/digi-ablauf.json`: Netzausfall, Wiederanlauf, Tausch, Schreibfehler am Rechner, Versionen; dazu Dateiablage und Übernahme alter Entwürfe |
| `ProbelaufTest.kt` | ganze App gegen zwei echte `digi_testserver` über TLS, jede Rundenart; läuft nur mit gesetztem `DIGI_TESTSERVER` |

`digi_testserver` stellt mehrere Turnierrechner nach. Mit dem Zusatz `suche` antwortet er auch auf Bonjour-Anfragen echter Geräte.

---

## 9 Architekturentscheidungen

Die Entscheidungen stehen mit Begründung und verworfenen Wegen in `arc42.md`. Diese hier prägen die Digi-Kommunikation:

| ADR | Entscheidung | Folge für die Kommunikation |
|---|---|---|
| ADR-04 | Werten auf einer Web-Seite | Oberfläche für den Browser |
| ADR-15 | Zustand und Protokoll in Begleitdateien | Sitzungen und Entwürfe überstehen den Neustart |
| ADR-16 | Selbst ausgestelltes Zertifikat, Vergleich des Fingerabdrucks | TLS ohne Zertifizierungsstelle; die App nutzt dieselbe Identität |
| ADR-27 | Eigene HTTP-Schicht | WebSocket braucht einen eigenen Port |
| ADR-31 | Suche über DNS-SD, ständige TLS-Verbindung zu allen Rechnern | Kein QR-Scan zum Verbinden, dafür UDP 5353 und zwei weitere TCP-Ports |
| ADR-32 | Wertungsmaske in der App | Vom Rechner kommen nur Daten; Neustart ohne Rechner möglich, dafür Versionsprüfung nötig |

Zwei Festlegungen daraus sind im Quelltext leicht zu übersehen. Die Ports der App sind fest und werden nie zufällig gewählt, weil der Browserspeicher an Adresse und Port hängt; auf einem anderen Port fände die Seite ihre ungesendeten Wertungen nicht wieder. Das betrifft den Browser und ältere Apps mit WebView; die App speichert heute nach dem Fingerabdruck. Beim Umzug aus dem alten Speicher zählt die Adresse ein letztes Mal. Und über die Bindung entscheidet die App, nicht der Rechner, weil zwei Rechner einander nicht kennen müssen.

---

## 10 Qualitätsanforderungen

| Nr. | Situation | Erwartetes Verhalten | Stand |
|---|---|---|---|
| DK-Q1 | WLAN fällt mitten in der Runde aus | Wertung geht am Gerät weiter und wird nach der Rückkehr des Netzes beim nächsten Abgleich gesendet | [gebaut], `digi_live` |
| DK-Q2 | Quittung einer Abgabe geht verloren | Zweites Senden bucht nicht doppelt | [gebaut], `tst_digi` |
| DK-Q3 | Digi fällt aus | Ersatzgerät setzt mit dem letzten quittierten Entwurf fort | [gebaut], `tst_digiablage`, `digi_live`; auf echten Geräten offen |
| DK-Q3a | Digi ohne Netz wird getauscht | QR-Film bringt die offenen Eingaben auf das Ersatzgerät | [gebaut], `tst_digi`, `FilmTest`, `FilmTests`; mit echter Kamera offen |
| DK-Q4 | Turnierrechner startet neu | Geräte arbeiten ohne Anmeldung weiter | [gebaut], `tst_digiablage` |
| DK-Q5 | Startnummern ändern sich nach der Freigabe | Kein Wert gelangt in eine falsche Zelle | [gebaut], `tst_digi` |
| DK-Q6 | Zwei Säle im selben Netz | Eine PIN-Eingabe führt zum richtigen Rechner | [teilweise], im iOS-Simulator geprüft |
| DK-Q7 | Jemand probiert PINs durch | Pause nach 5 Fehlern bei der Anmeldung, nach 10 bei der PIN-Frage | [gebaut], `tst_digi`, `tst_digiverbindungen` |
| DK-Q8 | Jemand liest im WLAN mit | PIN und Wertung bleiben geheim | App [gebaut]; Browser nicht erfüllt, aber abschaltbar [gebaut], `tst_digi`, `tst_digiverbindungen`, `digi_live` |
| DK-Q10 | Turnierrechner kann nicht speichern | Keine Quittung, das Gerät sendet weiter | [gebaut], `tst_digiablage`, `digi_live` |
| DK-Q11 | App startet neu, während der Turnierrechner weg ist | Maske erscheint mit allen Eingaben und bleibt bedienbar | Android [gebaut], `WertungTest`, `ProbelaufTest`; iOS [gebaut], `WertungTests` |
| DK-Q12 | App und Turnierrechner sprechen verschiedene Fassungen | Meldung, welche Seite zu alt ist, keine falsche Maske | Android [gebaut], `WertungTest`, `tst_digi`; iOS [gebaut], `WertungTests` |
| DK-Q9 | Viele Digis gleichzeitig | Bis zu 300 App-Verbindungen je Rechner sind zugelassen | [offen], kein Lasttest belegt |

---

## 11 Risiken und technische Schulden

| Nr. | Risiko | Auswirkung | Gegenmittel |
|---|---|---|---|
| R5 | Kein TLS im Browser; mDNS-Antworten sind nicht unterschrieben | Mitlesen im Browserweg. Ein falscher Turnierrechner kann eingegebene PINs abgreifen. | Werten im Browser ausschalten (6.3), Zugang zum WLAN beschränken |
| R6 | Auf echten Geräten kaum geprüft | Unerwartetes Verhalten von Suche und Energiesparen | Probe im Hallen-WLAN vor dem Turnier |
| R22 | Geheimnisse im Klartext in `<name>.digi` | Wer die Datei hat, kann sich anmelden | Begleitdateien nicht weitergeben, danach neue PINs |
| DK-1 | Die App schickte ihr Geheimnis an jeden gefundenen Rechner; ein falscher Turnierrechner hätte sich damit als dieses Digi ausgeben können | Behoben 2026-12-25 | Jeder Rechner bekommt eine andere Kennung, abgeleitet aus Geheimnis und Fingerabdruck. Nach der Aktualisierung der App feste Bindungen einmal neu zuordnen |
| DK-2 | Der WebSocket auf P+1 verteilte Namen, Adressen und Akkustand der Wertungsrichter ohne Anmeldung | Behoben 2026-12-25 | Die Meldung `digistatus` ist entfallen. Unverschlüsselt bleibt der Weg über den Browser (DK-Q8) |
| DK-3 | Der Rechner quittierte eine Abgabe auch dann, wenn `<name>.digi` nicht geschrieben werden konnte | Behoben 2026-12-25 | Quittung erst nach dem Speichern, sonst 503 und neuer Versuch (6.4) |
| DK-4 | Multicast-Filter oder Client-Isolation im WLAN | Suche oder Verbindung scheitert | Eigener Access Point; bei reinem Multicast-Filter Adresse von Hand |
| DK-5 | Version im `hallo` des WebSockets wird nicht ausgewertet | Eine unverträgliche Änderung an diesen Nachrichten fiele erst durch Fehlverhalten auf. Für die Wertung selbst prüft die Android-App die Fassung (8.7). | Vor einer neuen Fassung der Nachrichten Prüfung in Rechner und App ergänzen |
| DK-6 | Sperren zählen je IP-Adresse | Mehrere Geräte hinter einer Adressumsetzung sperren sich gegenseitig | Access Point als Bridge betreiben, nicht als Router |
| DK-8 | Regeln der Wertung stehen in `digi.js` und in der App je einmal | Eine Änderung nur an einer Stelle führt zu verschiedenem Verhalten | Gemeinsame Testfälle zuerst ändern, dann beide Seiten |
| DK-7 | Sitzungen laufen nicht von selbst ab | Ein vergessenes Gerät im Browser bleibt angemeldet | Abmelden, Sitzung am Turnierrechner beenden oder neue PIN |

---

## 12 Glossar

| Begriff | Bedeutung |
|---|---|
| Abgleich | Regelmäßige Anfrage des Geräts, die den Auftrag holt und Ungesendetes nachreicht |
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
| 2027-01-01 | QR-Film von Digi zu Digi (6.6a, 8.1, 8.4, 8.8, DK-Q3a) | Rückmeldung eines Anwenders |
| 2026-12-27 | Digis geben ihr eigenes Protokoll an den Turnierrechner ab (8.1; Nachricht `protokoll` in `digitale-wertung.md`, `docs/diagnose.md`) | Nutzerauftrag |
| 2026-12-25 | Android-App mit eigener Wertungsmaske, Neustart ohne Rechner, Versionsprüfung (1.1, 2, 3.2, 4, 5, 6.2, 6.4 bis 6.6, 8, 9, DK-5, DK-8, DK-Q11, DK-Q12); Bestätigung je Tanz und Unterschrift in 6.4 | Nutzerauftrag |
| 2026-12-25 | Werten im Browser abschaltbar (6.3, 8.6, DK-Q8, R5) | Nutzerauftrag |
| 2026-12-25 | DK-1 bis DK-3 behoben: Kennung je Rechner, kein Gerätestatus auf P+1, Quittung erst nach dem Speichern; Rückkehr eines getauschten Digis (3.2, 6.4 bis 6.6, 6.10, 8) | Nutzerauftrag |
| 2026-12-25 | Erstfassung, aus Quelltext und Fachdokumenten abgeleitet | Nutzerauftrag |

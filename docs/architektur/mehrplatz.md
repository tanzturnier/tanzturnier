# Mehrplatzbetrieb – Konzept (Detail zu arc42 7.2)

Stand: 2026-12-19. Stufe 1: Konzept und Netzmodul `src/netz` sind gebaut und getestet. Die Verbindung ist mit TLS verschlüsselt (OpenSSL), der Fingerabdruck ist angeheftet. **Stufe 2a gebaut (2026-12-20):** Finden und Verbinden in der Oberfläche, Arbeitsplatz nur Ansicht (Abschnitt 15). **Stufe 2b fast vollständig gebaut (Stand 2026-12-29):** Am Arbeitsplatz gehen Check-in (§5.3), Stammdaten, Flächen, Turnierliste, Turnierseite und Startliste (§7.1), das Turnierfenster samt Weiterwerten ohne Verbindung (Abschnitt 16), dazu die Prüfliste (§7.2). Offen sind Digis am Arbeitsplatz und der Hauptrechnerwechsel in der Oberfläche (16.4).

Kennzeichnung in diesem Dokument:

- **[bestätigt]**: Vorgabe oder Entscheidung des Nutzers (Quelle: Nutzervorgaben vom 2026-12-19).
- **[Entwurf]**: Vorschlag des Entwicklers. Gebaut, aber vom Nutzer nicht ausdrücklich bestätigt.
- **[offen]**: Der Nutzer muss noch entscheiden.

---

## 1 Vorgaben

| Nr | Vorgabe | Status |
|---|---|---|
| V1 | Bis zu 30 Rechner, eigenes Netz vor Ort, Kabel und WLAN gemischt | [bestätigt] |
| V2 | Jeder Rechner kann jederzeit Hauptrechner werden. Dafür hält er laufend eine vollständige, aktuelle Kopie | [bestätigt] |
| V3 | Der neue Hauptrechner findet sich **nicht** selbst. Er wird von Hand bestimmt und bestätigt | [bestätigt] |
| V4 | Arbeitsplätze folgen einem neuen Hauptrechner von selbst | [bestätigt] |
| V5 | Anzeige an jedem Rechner: grün, gelb („holt Stand nach"), rot | [bestätigt] |
| V6 | Mehrere Hauptrechner werden erkannt und angezeigt. Nicht still weiterarbeiten | [bestätigt] |
| V7 | Turnier exklusiv: Ist das Turnierfenster an einem Rechner offen, kann kein anderer es öffnen. Frei erst nach dem Schließen | [bestätigt] |
| V8 | ~~Die Sperre gilt vorerst nur für die Durchführung, nicht für Check-in und Stammdaten~~ **geändert 2026-12-21 (Nutzervorgabe):** Im Netzbetrieb brauchen auch die Stammdaten der Veranstaltung, die Flächen, die Turnierliste und je Turnier Turnierseite und Startliste eine netzweite Sperre (Exklusivzugriff). Wer gerade bearbeitet, wird mit dem Rechnernamen angezeigt. Check-in, Starter, Wertungsrichter, Offizielle und Panels bleiben ohne Sperre (§7.1) | [bestätigt, geändert] |
| V9 | Eine hängende Sperre nach einem Absturz darf die Turnierleitung von Hand lösen | [bestätigt] |
| V10 | Bei Netzausfall darf der Rechner mit geöffnetem Turnier weiterwerten und später abgleichen | [bestätigt] |
| V11 | Check-in ohne Verbindung: „warten auf Verbindung" reicht. Kein Offline-Weiterarbeiten | [bestätigt] |
| V12 | Mehrere Veranstaltungen laufen im selben Netz, je Veranstaltung ein Hauptrechner | [bestätigt] |
| V13 | Ein Rechner nimmt nur an **einer** Veranstaltung teil, nicht an zwei gleichzeitig | [bestätigt] |
| V14 | Keine festen Netzvorgaben (VLAN, Isolation) bei Großveranstaltungen bekannt | [bestätigt] |
| V15 | Hauptrechner hält die Veranstaltungsdatei und verteilt Änderungen. Kein Netzlaufwerk, kein Datenbankserver | [Entwurf], vom Nutzer nicht widersprochen |
| V16 | Ankündigung im eigenen UDP-Format über Multicast **und** Broadcast, alle 2 s, kein mDNS. Ausweg: Adresse von Hand oder QR-Code | Vorgabe des Auftrags, [Entwurf] |
| V17 | Herzschlag 1 s, Stern, Kopplung über Kopplungscode, Amtszeit-Zähler | Vorgabe des Auftrags, [Entwurf] |
| V18 | E1: Bei verschiedener Amtszeit arbeitet der neu ernannte Hauptrechner weiter, der alte stoppt und tritt von Hand zurück. Bei gleicher Amtszeit stoppen beide | [bestätigt 2026-12-19] |
| V19 | E2: Digis sprechen mit dem Arbeitsplatz, der das Turnier geöffnet hat | [bestätigt 2026-12-19] |
| V20 | E3: OpenSSL einbinden, Verbindung verschlüsseln | [bestätigt 2026-12-19] |

---

## 2 Begriffe

| Begriff | Bedeutung |
|---|---|
| Veranstaltungskennung | Stabile UUID der Veranstaltung. Sie steht in der Veranstaltungsdatei, nicht im Namen. Alles im Netz hängt an ihr: Ankündigung, Kopplung, Amtszeit, Änderungsprotokoll, Sperren |
| Rechnerkennung | Stabile UUID je Installation (Stufe 2: in den Einstellungen des Rechners) |
| Hauptrechner | Ordnet und verteilt Änderungen, hält die Sperren. Von Hand ernannt |
| Arbeitsplatz | Jeder andere teilnehmende Rechner. Hält eine vollständige Kopie |
| Amtszeit | Zähler der Ernennungen je Veranstaltung. Jede Ernennung vergibt die höchste gesehene Amtszeit plus 1, mindestens die Uhrzeit in Sekunden. Die höchste steht auch in der Veranstaltungsdatei (`Veranstaltung::netz`) und bei jedem Teilnehmer, damit ein Ersatzrechner mit falsch gehender Uhr nicht darunter bleibt |
| Netzstand | `Veranstaltung::netz`: Amtszeit und je Turnier und Rechner die Prüfsumme des zuletzt übernommenen Stands (seit 2026-12-30). Damit erkennt ein Arbeitsplatz nach einem Neustart oder Wechsel des Hauptrechners, ob dessen Datei seine bestätigten Eingaben enthält. Fehlen sie, kommen sie in die Prüfliste; bestätigte Stände geschlossener Turniere liegen dafür 7 Tage unter `bestaetigt/`. Für Check-ins nennt er je Rechner die letzte übernommene Buchung (`checkins`); jeder Arbeitsplatz merkt sich seine bestätigten Buchungen 7 Tage unter `bestaetigt/…-checkin.jsonl`. Ein Hauptrechner ohne `checkins` ist ein älterer Programmstand, dann wird nichts geprüft. Seit 2026-12-31 ebenso für Startgeldbuchungen (`…-startgeld.jsonl`) und am Arbeitsplatz angelegte Turniere (`…-turniere.jsonl`): Fehlen sie nach einem Neustart oder Wechsel des Hauptrechners, kommen sie mit einer Meldung in die Prüfliste, Zahlungen unter dem Bereich `startgeld`. Welche Turniere von einem Arbeitsplatz kamen, vermerkt der Hauptrechner im Netzstand; ein dort absichtlich gelöschtes Turnier löst keine Meldung aus. Turniere, die am Hauptrechner oder an einem anderen Platz geführt wurden, deckt der Netzstand nicht ab: Dafür merkt sich jeder Arbeitsplatz im Speicher den zuletzt empfangenen Stand und die Prüfsummen der früheren (`merkeEmpfangene`). Zeigt eine neue Bereitstellung ein Turnier in einem früheren oder weniger weiten Stand (Runden, Zettel, Stichrunden, abgeschlossen), kommt der hier empfangene mit einer Meldung in die Prüfliste (`aeltererStandEmpfangen`). Was bei bestehender Bereitstellung zurückgenommen wird, meldet er nicht. Ebenso merkt er sich die empfangenen Zahlungen: Fehlen sie danach, gleich wo gebucht, kommen sie unter `startgeld` in die Prüfliste (`empfangeneZahlungenFehlen`); Zahlung und Rücknahme, die beide fehlen, heben sich auf. Wird der Arbeitsplatz im selben Programmlauf selbst Hauptrechner derselben Veranstaltung, prüft er beim Bereitstellen einmal seinen eigenen Stand genauso (`pruefeEigenenStand`), auch gegen `bestaetigt/`; danach ist nichts mehr vorgemerkt, ein absichtliches Wiederherstellen fragt nicht noch einmal. Buchen kann ein Arbeitsplatz erst, wenn er den ersten Stand der jetzigen Bereitstellung hat (`kannBuchen`). Grenzen: War der Arbeitsplatz zwischendurch mit einer anderen Veranstaltung verbunden, vergleicht er danach nur noch seine eigenen Buchungen. Wurde auf der älteren Fassung weitergearbeitet und dann zu einer weiter fortgeschrittenen gewechselt, meldet er die Änderungen aus der älteren nicht. Am Hauptrechner geänderte Wertungsrichter vergleicht er nicht. Nach einem Neustart des Arbeitsplatzes ist von Turnieren und Zahlungen anderer nichts mehr vorgemerkt, und wird er danach selbst Hauptrechner, prüft er auch `bestaetigt/` nicht. Check-ins und Nachmeldungen, die am Hauptrechner selbst gebucht wurden, meldet niemand: Ob „offen“ dort alt oder gerade zurückgenommen ist, lässt sich dem Stand nicht ansehen; die Plätze melden nur ihre eigenen. Eine Rücknahme, während der Arbeitsplatz getrennt war, mit anschließender neuer Bereitstellung sieht wie ein älterer Stand aus. Eine gleich weite Fassung, die der Arbeitsplatz nie gesehen hat, erkennt er nicht. Änderungen an Startern und Turnieren ohne Runden, die am Hauptrechner gemacht wurden, vergleicht er nicht. Stammdaten und Flächen vergleicht er seit 2027-01-01, gleich wo sie geändert wurden (`pruefeKopfverlauf`, §7.2); eine andere Reihenfolge oder ein Löschen in der Turnierliste nicht. Ein in der Kopie fehlendes Turnier lässt sich nur übernehmen, wenn es dort auch seine Starter gibt. Absichtliches Wiederherstellen legt an jedem Platz einen eigenen Eintrag an, der dort zu verwerfen ist |
| Änderung | Vom Hauptrechner geordneter Auftrag mit fortlaufender Nummer, Amtszeit und Urheber |
| Position | Nummer, Amtszeit und ordnender Rechner der letzten Änderung. Zusammen kennzeichnen sie einen Verlauf eindeutig, auch bei zwei getrennt ernannten Hauptrechnern mit gleicher Amtszeit |
| Abzug | Vollständiger Stand: optionale verdichtete Basis plus alle Änderungen danach |
| Übernahmeliste | Änderungen, die nach einem Hauptrechnerwechsel nicht in den gültigen Verlauf gelangt sind. Interne Liste des Netzmoduls; die Turnierleitung prüft nicht sie, sondern die Prüfliste (§7.2) |

---

## 3 Rollen und Zustände

### 3.1 Rollenautomat [Entwurf, Regeln aus V3/V4/V6]

Jeder Rechner hat innerhalb seiner einen Veranstaltung genau eine Rolle (`src/netz/rollenautomat.h`):

```mermaid
stateDiagram-v2
    [*] --> Getrennt: teilnehmen()
    Getrennt --> Arbeitsplatz: lebender Hauptrechner mit höchster Amtszeit gesehen
    Arbeitsplatz --> Getrennt: keine Ankündigung/kein Puls seit 7 s
    Arbeitsplatz --> Arbeitsplatz: Hauptrechner mit höherer Amtszeit -> folgt ihm
    Arbeitsplatz --> Konflikt: zwei lebende Hauptrechner mit gleicher höchster Amtszeit
    Konflikt --> Arbeitsplatz: einer verstummt oder wird neu ernannt
    Getrennt --> Hauptrechner: ernennen() von Hand
    Arbeitsplatz --> Hauptrechner: ernennen(trotzAktivem) von Hand, zweite Bestätigung
    Hauptrechner --> Konflikt: anderer Hauptrechner mit gleicher Amtszeit
    Konflikt --> Hauptrechner: ernennen(trotzAktivem) von Hand (neue, höhere Amtszeit)
    Hauptrechner --> Konflikt: höhere Amtszeit gesehen (abgelöst, bleibt dauerhaft)
    Konflikt --> Arbeitsplatz: zuruecktreten() von Hand
    Hauptrechner --> Getrennt: zuruecktreten() von Hand
```

Regeln:

1. Hauptrechner wird man **nur** durch `ernennen()`. Kein Zeitablauf und kein Ereignis macht einen Rechner von selbst zum Hauptrechner (V3). Getestet: `rolle_hauptrechnerVerlorenNieAutomatischUebernehmen`.
2. Sieht ein Rechner einen lebenden Hauptrechner mit höchster Amtszeit, lehnt `ernennen()` ab. Nur mit zweiter Bestätigung (`trotzAktivemHauptrechner`) geht es trotzdem.
3. Ankündigungen anderer Veranstaltungen werden ignoriert (V12). Sie erscheinen nur in der Auswahlliste.
4. Arbeitsplätze folgen dem lebenden Hauptrechner mit der **höchsten** Amtszeit. Einer älteren Amtszeit folgen sie nie mehr, auch wenn der neue ausfällt.
5. Gleiche höchste Amtszeit, verschiedene Rechner: **Konflikt bei allen**. Niemand nimmt Änderungen an. Am Hauptrechner rastet der Konflikt ein. Er löst sich nicht von selbst, auch nicht, wenn der andere verstummt (ein WLAN-Wackler darf ihn nicht beenden). Er endet nur von Hand: neu ernennen (zweite Bestätigung) oder zurücktreten. Getestet: `rolle_gleicheAmtszeitIstKonfliktBisAufloesungVonHand`.
6. Sieht ein Hauptrechner eine **höhere** Amtszeit, ist er abgelöst. Er geht in den Konflikt, nimmt nichts mehr an und lebt auch nicht wieder auf, wenn der andere verstummt. Er verlässt den Zustand nur von Hand: Rücktritt oder neue Ernennung. Einzige Ausnahme ist der fast gleichzeitige Start, siehe Abschnitt 15, Nachtrag. Getestet: `abgeloesterHauptrechnerBleibtEsBeiFunkstille`. Seit 2026-12-31 sagen es beide Rechner: Der neue Hauptrechner zeigt Gelb und nennt den abgelösten, solange dieser weiter bereitstellt, denn er könnte eine ältere Kopie geöffnet haben. Am abgelösten ist nur noch Ansicht möglich, auch in offenen Turnierfenstern, bis dort „Bereitstellung beenden“ gewählt wird. Wertungen, die ein Digi noch an den abgelösten Rechner schickt, sind davon nicht eigens gesperrt.

**Auflösung des Widerspruchs im Auftrag** [bestätigt 2026-12-19, E1]: Der Auftrag nennt zwei Regeln. Erstens: „verschiedene Kennung oder Amtszeit → beide nehmen nichts an". Zweitens: „höhere Amtszeit setzt sich durch". Gebaut ist Folgendes:

- Bei **gleicher** Amtszeit stoppen beide.
- Bei **verschiedener** Amtszeit arbeitet der höhere weiter. Er ist die jüngere, ausdrückliche Ernennung. Der niedrigere stoppt.

Damit legt ein zurückkehrender alter Rechner nicht die ganze Halle still. Der Nutzer hat das bestätigt (E1).

### 3.2 Ernennung und Wechsel des Hauptrechners

```mermaid
sequenceDiagram
    participant TL as Turnierleitung
    participant W1 as Arbeitsplatz W1 (wird HR)
    participant W2 as Arbeitsplatz W2
    participant M as alter HR M (Amtszeit 1)
    Note over M: fällt aus oder Netzteilung
    W1->>W1: keine Ankündigung seit 7 s: Rolle getrennt, Ampel rot
    W2->>W2: getrennt, Ampel rot
    TL->>W1: „Diesen Rechner zum Hauptrechner machen" (bestätigen)
    W1->>W1: ernennen(): Amtszeit 2, Dienst starten, Sperren aus Kopie
    W1-->>W2: Ankündigung (Amtszeit 2)
    W2->>W1: verbinden, herausforderung/hallo (Position)
    W1->>W2: willkommen, fehlende Änderungen oder Abzug
    Note over W2: folgt W1 von selbst, Ampel grün
    M-->>W1: M meldet sich wieder (Amtszeit 1)
    W1-->>M: Ankündigung (Amtszeit 2)
    M->>M: abgelöst: Konflikt, nimmt nichts an, Anzeige
    TL->>M: „Zurücktreten" (bestätigen)
    M->>W1: verbinden; Position passt nicht: Abzug
    M->>M: eigene Änderungen außerhalb des Abzugs in die Übernahmeliste
```

Gebaut und getestet in `tst_netzverbindung::hauptrechnerwechselVonHandUndRueckkehr`. Noch nicht bestätigte Aufträge im Ausgang des neuen Hauptrechners ordnet er selbst ein, sobald er ernannt ist.

### 3.3 Mehrere Veranstaltungen im selben Netz [bestätigt V12/V13]

- Jede Veranstaltung hat ihre eigene Kennung, ihren eigenen Hauptrechner, ihre eigene Amtszeit, ihren eigenen Kopplungscode und ihr eigenes Änderungsprotokoll.
- Zwei Hauptrechner im Netz sind **nur bei gleicher Veranstaltungskennung** ein Konflikt.
- Ein Arbeitsplatz wählt beim Verbinden die Veranstaltung aus der Liste der gefundenen (Name, Datum, Hauptrechner; `Netzuebersicht`). Danach folgt er nur dem Hauptrechner dieser Kennung.
- Ein Rechner nimmt an genau einer Veranstaltung teil. `Knoten::teilnehmen()` lehnt eine zweite Teilnahme ab, bis `verlassen()` gerufen wurde. Ports je Veranstaltung auf einem Rechner entfallen damit.
- Der Kopplungsschlüssel wird aus Kopplungscode **und** Veranstaltungskennung abgeleitet. Derselbe Code in zwei Veranstaltungen ergibt verschiedene Schlüssel.

| Fall | Verhalten |
|---|---|
| Zwei Veranstaltungen mit gleichem Namen | Verschiedene Kennungen, also kein Konflikt. Die Auswahlliste zeigt beide mit Datum und Hauptrechner-Name zur Unterscheidung. Getestet (`uebersicht_mehrereVeranstaltungen`, `zweiVeranstaltungenImSelbenNetz`) |
| Kopie derselben Veranstaltungsdatei wird auf einem zweiten Rechner als Hauptrechner geöffnet | Gleiche Kennung, also **Konflikt, gewollt**. Getestet (`gleicheKennungAufZweiHauptrechnernIstKonflikt`) |
| Ein Rechner will zwei Veranstaltungen gleichzeitig | Abgelehnt (V13). Getestet (`nurEineVeranstaltungJeRechner`) |
| „Speichern unter" / „Als neue Veranstaltung kopieren" | Erzeugt eine **neue** Kennung (Stufe 2, Modell und Speicher). „Sicherungskopie" und „Datei kopieren" im Dateisystem behalten die Kennung. „Exportieren …“ und „Importieren …“ auf der Startseite ebenso; nur wenn die Kennung auf dem Rechner schon vorhanden ist, bekommt die importierte eine neue. Wer eine Kopie mit gleicher Kennung als Hauptrechner öffnet, erzeugt den gewollten Konflikt |
| Arbeitsplatz verbindet sich per Adresse von Hand mit dem Hauptrechner einer anderen Veranstaltung | Abgelehnt („andere Veranstaltung"). Getestet |

---

## 4 Ankündigung im Netz [Entwurf, Format V16]

- Nur Hauptrechner kündigen sich an (auch im Konflikt, dann mit `nimmtAn = false`), alle `ankuendigungMs` = **2 s**.
- Der Hauptrechner sendet an die Multicast-Gruppe **239.255.42.99** (organisationslokal, TTL 1) **und** an jede Broadcast-Adresse der aktiven Schnittstellen sowie an 255.255.255.255. Er tritt der Gruppe auf jeder Schnittstelle bei, damit Kabel und WLAN gleichzeitig gehen. Doppelte Zustellung ist harmlos.
- Port **47800/UDP**, einstellbar. Kein mDNS.
- Format: kompaktes JSON, höchstens 1200 Byte (`Ankuendigung::kodieren`):

| Feld | Inhalt |
|---|---|
| `k` | Kennzeichen `TZNETZ` (fremde Pakete werden verworfen) |
| `p` | Protokollversion (`kProtokollVersion`, seit 2027-01-01: 13 – Netzstand mit `teams`, Dateiformat 10; 11 und 12 am selben Tag – Angaben aus dem Abgleich mit ESV und WDSF; 10 am selben Tag – Runden mit `zielzahl` und `kreuzeAusRunden`; 9 am selben Tag – ohne neue Felder, Startgeld und Plätze gemeinsam getanzter Turniere werden anders gerechnet; 8 seit 2026-12-31 – Stichrunden mit `ausfaelle`; 7 am selben Tag – Turnierteile mit `dqPlatzFrei`; 6 am selben Tag – Turnierteile mit `nachmeldungOffen`, `digitalAbgegeben` und `esvRanglistenId`, Netzstand mit angelegten Turnieren; 5 seit 2026-12-30 – Starter mit `gesperrt`, Ausfälle mit `sperre`, Runden mit `duell`; 4 seit 2026-12-29 – Turnierteile mit `verband` und `direktWeiter`; 3 seit 2026-12-21 – Turnierteile mit Phase und Schnappschuss, Veranstaltungsdatei Format 3). Jedes neue Feld eines Turniers oder Starters braucht eine neue Nummer, sonst schickt ein älterer Stand das Turnier ohne das Feld zurück; `tst_dateiformat::netzfelderJeProtokoll` hält die Feldliste je Nummer fest. Andere Versionen zählen nie für die Rollen; sie erscheinen aber in der Auswahlliste, mit dem Grund, warum sie sich nicht öffnen lassen. Mit `pv` bietet das Programm beim Öffnen an, die Version anzugleichen, ohne (Top-Turnier-Bridge, Stände vor ADR-34) nennt es nur den Rechner, der ein Update braucht. Seit Regel-Engine Schritt 8 (2026-12-21, ohne Anhebung) trägt der Kopf des vollständigen Stands die Liste `bausteine` (benötigte Bausteine Kennung@Version); fehlt einer im Programmstand des Arbeitsplatzes, lehnt er mit „Programmstand zu alt“ ab (`app/netzbetrieb.cpp`) |
| `v`, `vn`, `vd` | Veranstaltungskennung, Name, Datum |
| `r`, `rn` | Rechnerkennung, Rechnername |
| `a` | Amtszeit (> 0) |
| `port` | WebSocket-Port des Hauptrechners (Vorgabe 47801/TCP). Seit 2026-12-30: 0 = Abschied, der Hauptrechner hat die Bereitstellung beendet. Er steht unter `m`; ältere Stände verwerfen ihn und warten, bis der andere verstummt |
| `fp` | SHA-256-Fingerabdruck des TLS-Zertifikats des Hauptrechners, hex |
| `m` | HMAC-SHA256 mit dem Kopplungsschlüssel K über alle anderen Felder (kanonisches JSON). Nur wer den Kopplungscode hat, kann ihn bilden. Ohne gültigen `m` zählt eine Ankündigung **nicht** für den Rollenautomaten, sondern erscheint nur in der Auswahlliste |
| `s` | Letzte vergebene Änderungsnummer |
| `an` | Nimmt Änderungen an (false im Konflikt) |
| `pv` | Programmversion (seit 2026-12-26, ADR-34), nur zur Anzeige. Nicht unter `m`: Ältere Stände kennen das Feld nicht und hielten die Ankündigung sonst für unecht |

- Ein Hauptrechner gilt als verloren, wenn **7 s** keine Ankündigung und kein Puls kam (mehr als 3 verpasste Ankündigungen).
- **Mehrere Adressen** (2026-12-28): Kündigt sich der Hauptrechner über LAN und WLAN an, wechselt die gehörte Adresse mit jeder Ankündigung. Eine stehende Verbindung zu demselben Fingerabdruck bleibt, solange die Ampel nicht rot ist; vorher wurde etwa alle 2 s neu verbunden (Test `zweiAdressenTrennenDieVerbindungNicht`).
- **Ausweg ohne UDP** (Netz filtert Broadcast oder Multicast, z. B. WLAN mit Client-Isolation): Adresse und Port von Hand eingeben (`Knoten::manuelleAdresse`) oder per QR-Code am Hauptrechner (Stufe 2, QR-Erzeuger aus `src/server/qr` vorhanden). Der QR-Code enthält auch den Fingerabdruck. Dann ist er schon vor der ersten Verbindung angeheftet. Danach hält der Puls der bestehenden Verbindung die Rolle aufrecht (`Rollenautomat::lebenszeichen`). Getestet (`manuelleAdresseOhneAnkuendigung`).

---

## 5 Verbindung, Kopplung, Herzschlag

### 5.1 Aufbau [Entwurf, V17]

Stern: Jeder Arbeitsplatz hält genau eine verschlüsselte WebSocket-Verbindung (`wss://`, TLS 1.2 oder neuer, im Test TLS 1.3) zum Hauptrechner seiner Veranstaltung.

Alle Sockets des Mehrplatzbetriebs (UDP-Suche, Hauptrechnerdienst, Sondierung, Verbindung) und der eigene Webserver umgehen einen eingestellten System-Proxy (`QNetworkProxy::NoProxy`, 2026-12-25). Er gilt nur für Zugriffe ins Internet. Test: `proxyWirdImLokalenNetzUmgangen`.

```mermaid
sequenceDiagram
    participant AP as Arbeitsplatz
    participant HR as Hauptrechner
    AP->>HR: TLS-Aufbau (wss://adresse:47801/), Zertifikat des HR
    HR->>AP: herausforderung {protokoll, veranstaltung, rechner, amtszeit, nonceS}
    Note over AP: Fingerabdruck fp des Zertifikats ≠ angeheftet/angekündigt: ablehnen und melden
    Note over AP: andere Veranstaltung oder ältere Amtszeit: abbrechen
    AP->>HR: hallo {rechner, veranstaltung, amtszeit, stand, standAmtszeit, nonceC, nachweis}
    Note over HR: nachweis = HMAC(K, hallo|nonceS|nonceC|rechner|veranstaltung|fp)
    alt Nachweis falsch / andere Veranstaltung / AP kennt höhere Amtszeit
        HR->>AP: abgelehnt {grund}
    else in Ordnung
        HR->>AP: willkommen (erster geschützter Rahmen, beweist HR kennt K und hält das Zertifikat mit fp)
        Note over AP: erste Kopplung mit diesem HR: fp anheften
        HR->>AP: aenderungen ab Position oder abzug
        HR->>AP: puls {stand, amtszeit, nimmtAn, sperren}
        loop alle 1 s
            AP->>HR: herzschlag {stand}
            HR->>AP: puls
        end
    end
```

- K = PBKDF2-SHA256(Kopplungscode, „tz-netz|" + Veranstaltungskennung, 20 000 Runden, 32 Byte).
- Der Kopplungscode wird **nie** übertragen. Beide Seiten weisen nach, dass sie K kennen.
- Kopplungscode: 12 Zeichen aus 31 eindeutigen Zeichen (ohne I, L, O, 0, 1), etwa 59 Bit. Angezeigt als `ABC-DEF-GHJ-KMN`. Er gilt je Veranstaltung und wird am Hauptrechner angezeigt (Stufe 2: in der Veranstaltungsdatei, mit QR-Code).
- Sitzungsschlüssel = HMAC(K, „sitzung|" + nonceS + „|" + nonceC + „|" + fp). Jeder Rahmen trägt zusätzlich zu TLS einen HMAC und einen fortlaufenden Zähler. Verfälschte, fremde oder wiedereingespielte Rahmen beenden die Verbindung.
- **Kanalbindung**: Der Fingerabdruck fp des TLS-Zertifikats geht in Nachweis und Sitzungsschlüssel ein. Ein Mittelsmann mit eigenem Zertifikat hat einen anderen fp. Ohne K kann er weder den Nachweis des Arbeitsplatzes weiterverwenden noch ein gültiges `willkommen` bilden.
- **Anheften** (`ArbeitsplatzVerbindung`): Nach der ersten erfolgreichen Kopplung merkt sich der Arbeitsplatz fp je Hauptrechner-Kennung. Ein anderer fp für dieselbe Kennung (neues Zertifikat oder Fälschung) wird abgelehnt und gemeldet (`fingerabdruckAbgelehnt`, mit erwartetem und gesehenem Wert). Der Arbeitsplatz versucht es dann nicht automatisch weiter. Erst „Fingerabdruck vergessen" von Hand (`fingerabdruckVergessen`) lässt einen neuen zu. Ein fp aus Ankündigung oder QR-Code muss ebenfalls passen. Meldet sich unter der Adresse ein **anderer** Rechner (Ersatzrechner mit übernommener Adresse, seit 2026-12-31), wird nur getrennt und alle 6 s neu versucht; die Teilnahme und die gehaltenen Turniere bleiben. Beim zweiten Mal nennt eine Meldung beide Rechner und den nächsten Schritt (Verbindung trennen, neu suchen).
- **Identität je Rechner** (`identitaet.h`): Schlüsselpaar EC P-256 und selbstsigniertes X.509-v3-Zertifikat (10 Jahre, CN = Rechnername), erzeugt mit OpenSSL libcrypto. Abgelegt als `netz-schluessel.pem` (Rechte 0600, beim Anlegen gesetzt, zu offene Rechte werden eingeschränkt) und `netz-zertifikat.pem` in einem Verzeichnis, das der Aufrufer angibt. Den Ort legt Stufe 2 fest. Eine unlesbare Datei wird **nicht** still ersetzt, denn sonst wechselte der Fingerabdruck.
- Eine neue Sitzung desselben Rechners löst die alte ab. Wer sich nicht binnen 5 s anmeldet, wird getrennt.
- Nach falschem Kopplungscode versucht der Arbeitsplatz es nicht von selbst erneut, sondern erst nach einer neuen Eingabe.

### 5.1a Programmversion [gebaut 2026-12-26, ADR-34]

- `herausforderung`, `hallo` und `willkommen` tragen das Feld `programm`. Ältere Stände lassen es weg und überlesen es, die Protokollversion bleibt deshalb 3.
- Der Arbeitsplatz prüft in der `herausforderung` zuerst Veranstaltung und Zertifikat, dann die Protokollversion. So erfährt er die Version auch von einem Hauptrechner, mit dem er sich nicht verbinden kann. **Diese Felder dürfen sich in künftigen Protokollversionen nicht ändern:** `typ`, `protokoll`, `veranstaltung`, `rechner`, `name`, `amtszeit`, `programm`.
- `Netzbetrieb::programmVorgabe` meldet die Version bei jeder Anmeldung. Passt das Protokoll nicht oder kann der Arbeitsplatz die Daten nicht lesen („Programmstand zu alt“), endet die Teilnahme und die Oberfläche bietet die Version an. Teilt der Hauptrechner keine mit, bleibt es bei der bisherigen Fehlermeldung.
- Was der Arbeitsplatz daraus macht, steht in `docs/updates.md` („Hauptrechner gibt die Version vor“). Noch nicht übertragene Turniere bleiben beim Trennen in `laufend/` und gehen beim nächsten Verbinden hinaus (16.7), andere Eingaben kommen in die Prüfliste (7.2).

### 5.1b Protokolle für Fehlerberichte [gebaut 2026-12-27, ADR-36]

- „Problem melden“ schickt `diagnose` mit einer Nummer an alle verbundenen Rechner, sie antworten mit `diagnoseAntwort`. Ein Arbeitsplatz erreicht nur den Hauptrechner.
- Jede Antwort ist mit dem Berichtsschlüssel verschlossen, der fragende Rechner kann sie nicht lesen. Ohne Schlüssel ist sie leer. Dieselbe Antwort gilt 20 Sekunden lang, und je Verbindung gibt es höchstens alle 10 Sekunden eine; dazwischen und solange die vorige noch nicht abgeholt ist, kommt sie leer.
- Ältere Stände überlesen die Nachricht, die Protokollversion bleibt 3.

### 5.2 Verbindungsanzeige (Ampel) [bestätigt Farben V5; Schwellen Entwurf]

| Farbe | Bedingung (`src/netz/ampel.h`) |
|---|---|
| **grün** | Verbunden, letzte Antwort jünger als **2,5 s**, lokaler Stand = Stand des Hauptrechners. Der Hauptrechner selbst ist grün, solange kein Konflikt besteht |
| **gelb** | Verbunden, aber lokaler Stand < Stand des Hauptrechners (holt nach), **oder** letzte Antwort 2,5 s bis unter 6 s alt (Wackler, typisch im WLAN), **oder** ein zweiter Hauptrechner derselben Veranstaltung mit anderem Kopplungscode (Abschnitt 15 Nr. 7) |
| **rot** | Nicht verbunden, **oder** letzte Antwort 6 s oder älter, **oder** Konflikt (an allen Plätzen) |

Herzschlag alle **1 s**. Neuer Verbindungsversuch nach 1 s. Ein hängender Aufbau wird nach 6 s abgebrochen und neu versucht. Verstummt eine angemeldete Verbindung und wird rot, baut der Arbeitsplatz sie alle 6 s neu auf, statt auf die nächste Wiederholung von TCP zu warten (nach 60 s Ausfall waren das bis zu 48 s). Umgekehrt zählt der Hauptrechner einen Arbeitsplatz, von dem er 6 s nichts gehört hat, nicht mehr als verbunden (`verstummtePruefen`). Die Verbindung selbst bleibt offen, bis TCP oder der Arbeitsplatz sie beendet; kommt darüber wieder etwas, zählt er ohne neue Anmeldung. Große Nachrichten gehen in WebSocket-Rahmen von 16 KB hinaus, und jeder angekommene Rahmen gilt als Lebenszeichen: Ein ganzer Stand darf auf einer langsamen Leitung länger als 6 s dauern, der Arbeitsplatz zeigt dabei gelb. Sendet ein Arbeitsplatz etwas Großes, schickt der Hauptrechner währenddessen von sich aus seinen Puls. Kommt 6 s lang kein Rahmen, gilt die Gegenseite wie bisher als weg.

### 5.3 „Warten auf Verbindung" am Check-in [bestätigt V11]

- Check-in und Stammdaten arbeiten nur mit Verbindung.
- Bei Rot zeigt der Check-in „warten auf Verbindung" und nimmt keine Eingaben an. Ein Ausgang für den Check-in wird in Stufe 2 bewusst nicht genutzt.
- Das Netzmodul stellt dafür `Knoten::ampel()` und das Signal `ampelGeaendert` bereit. Eine Sperranfrage ohne Verbindung wird sofort mit „nicht erteilt, kein Inhaber" beantwortet.

---

**Anwesenheit über das Netz [gebaut 2026-12-28]**

- Der Arbeitsplatz ändert sein Modell nicht. Er stellt eine Buchung (`Checkinbuchung`, `kern/checkin.h`) im Bereich `checkin:s<StarterId>` oder `checkin:w<WertungsrichterId>`, ohne Sperre und ohne erwarteten Bereichsstand. Sie nennt je Turnier den gesehenen und den neuen Zustand oder eine Nachmeldung.
- Der Hauptrechner prüft vor dem Einordnen (`pruefeAuftrag`), bucht ganz oder gar nicht (`bucheCheckin`), speichert sofort und verteilt. Hat inzwischen jemand etwas Drittes eingetragen, lehnt er ab. Dieselbe Buchung zweimal schadet nicht.
- Hält ein anderer Rechner das Turnier, überschriebe dessen nächster Stand die Buchung. Der Sperrinhaber liest sie deshalb im Protokoll, trägt sie in seinen Arbeitsstand ein und nennt in jedem Turnier-Auftrag die Kennungen der eingetragenen Buchungen (`checkin` in der Hülle). Fehlt eine, trägt der Hauptrechner sie vor der Übernahme nach. Eine Anwesenheit, die der Sperrinhaber danach selbst ändert, bleibt geändert.
- Steht das Paar in einer begonnenen Runde, nimmt niemand mehr „anwesend“ zurück (`anwesenheitGesperrt`, 2026-12-31): Der Hauptrechner lehnt die Buchung ab. Weiß er vom Beginn noch nichts, lässt der Sperrinhaber sie beim Eintragen weg (`trageCheckinEin`), und sein nächster Stand gilt.
- Nachmeldungen in ein fremd gehaltenes Turnier lehnt der Hauptrechner ab: Sie vergeben eine Startnummer. Eine gebuchte Nachmeldung verteilt er sofort statt nach 400 ms. Sonst könnte ein Rechner das Turnier in der Zwischenzeit ohne das Paar übernehmen und es mit seinem nächsten Stand löschen.
- Maßgeblich für „warten auf Verbindung“ ist die Ampel (`checkinMoeglich`), nicht die Anmeldung: Ein eingefrorener Hauptrechner hält die Verbindung offen. Eine schon gestellte Buchung bleibt im Ausgang und geht nach der Rückkehr hinaus. Der Dialog bietet dann „Fenster schließen“ statt „Abbrechen“ an, weil sich die Buchung nicht zurückholen lässt.
- Scheitert am Hauptrechner das Speichern (Platte voll), nennt seine Bestätigung den Grund (`ungesichert`, 2026-12-31). Gebucht ist trotzdem: Der Check-in zeigt „Gebucht, aber am Hauptrechner nicht gespeichert“, beim Startgeld erscheint eine Meldung. Eine Ablehnung wäre falsch, die Buchung steht im Arbeitsstand des Hauptrechners und wird mit dem nächsten gelungenen Speichern geschrieben.
- Der Dialog schließt erst, wenn der Hauptrechner bestätigt hat und sein Stand angekommen ist, spätestens 4 s nach der Bestätigung.
- Der Kopf des Stands trägt `nimmtCheckin`. Fehlt es, ist der Hauptrechner älter, und der Arbeitsplatz stellt nichts.
- Self-Service-Terminals (`docs/checkin-terminal.md`) buchen am Hauptrechner selbst. `Netzbetrieb::checkinEinordnen` legt diese Buchung genauso ins Protokoll, damit auch ein fremder Sperrinhaber sie einträgt. Ebenso der Check-in am Hauptrechner für Turniere, die ein anderer Rechner hält (`PaarCheckinDialog::setzeEinordnung`).
- Tests: `tst_netzbetrieb::checkin*`, `::nachmeldungUeberDasNetz`, `tst_checkin::buchung*`, Selbsttest.

**Check-in-Platz [gebaut 2026-12-28]**: `tanzturnier --checkin` (`src/app/checkinplatz.*`) ist ein gewöhnlicher Arbeitsplatz mit verborgenem Hauptfenster. Er verbindet sich von selbst, wenn 3 s lang genau eine Veranstaltung zu sehen ist. Ein eigenes Programm wäre dieselbe Installation mit denselben Bibliotheken und einem zweiten Versionsstand, der zum Hauptrechner passen müsste. Die Startdatei „Tanzturnier Check-in“ (`checkinstarter_win.cpp`, `paket/mac/checkinstarter.c`, `tanzturnier-checkin` unter Linux) ruft deshalb nur `tanzturnier --checkin` auf. Der Arbeitsbereich steht an einem Turniertag auf diesem Tag und folgt über Nacht dem nächsten, solange am Platz nichts anderes gewählt ist (`Hauptfenster::zieheCheckintagNach`).

## 6 Änderungsmodell [Entwurf, V15]

- Ein Arbeitsplatz sendet **Aufträge**: Urheber, fortlaufende Auftragsnummer je Urheber, Bereich, optional erwarteter Bereichsstand, Nutzlast.
- Der Hauptrechner **ordnet** sie, vergibt eine fortlaufende **Nummer** und die **Amtszeit** und verteilt die **Änderung** an alle.
- Jeder Arbeitsplatz hält das vollständige Protokoll als Kopie. Darum kann jeder Rechner Hauptrechner werden (V2).
- **Doppelterkennung**: (Urheber, Auftragsnummer) ist eindeutig. Ein erneutes Senden nach einem Abbruch liefert „bereits angenommen" mit der alten Nummer. Den Auftragszähler setzt ein Rechner nach einem Neustart aus seiner Kopie fort (`hoechsterAuftrag`). Aufträge kommen nicht immer der Reihe nach an: Ist die Freigabe zum Führen noch offen, bleibt ein Turnierauftrag im Ausgang, spätere Buchungen gehen vor. Die Lücken in den Nummern übersteht deshalb auch das Verdichten (`basisLuecken`). Bis der erste Stand da ist, nimmt ein Arbeitsplatz keine Buchung an, denn erst daraus kennt er seine früheren Nummern (`kannBuchen`).
- **Bereiche**: `veranstaltung`, `starter:<id>`, `meldung:<turnier>/<startnr>`, `turnier:<id>[/…]` usw. Der Sperre unterliegen `turnier:*` und seit 2026-12-21 die Kopf-Ausschnitte `kopf:veranstaltung`, `kopf:flaechen`, `kopf:turniere` (V8 geändert, §7.1). Ein Auftrag `kopf:<x>` wird nur angenommen, wenn sein Urheber die Sperre `<x>` hält; ohne Sperre oder bei fremder Sperre: „wird gerade an X bearbeitet" bzw. „nicht (mehr) freigegeben".
- **Kopf-Ausschnitte** (2026-12-21): Der Sperrinhaber sendet nur die Felder seines Bereichs, mit erwartetem Bereichsstand je `kopf:<x>` (nicht `stand:kopf`, den der Hauptrechner selbst fortschreibt). Feldlisten als reine Funktionen (`kopfteil`, `wendeKopfteilAn` in `netzbetrieb.h`): `veranstaltung` = Titel, Datum, Turnierstätte, Veranstalter, Ausrichter, Startnummern-Modus, Aufstieg, Regelwerk; `flaechen` = Flächenliste; `turniere` = Reihenfolge der Turnier-IDs plus Inhalt neu angelegter Turniere. Der Hauptrechner wendet nur diesen Ausschnitt an, speichert sofort und verteilt `stand:kopf`. Zahlungen, WR-Anwesenheit, Starter und Check-in werden **nie** überschrieben (Test `zahlungUeberlebtKopfauftrag`). Querwirkungen: Startnummern-Modus „einheitlich" vergibt globale Nummern; eine gelöschte Fläche nimmt sie den Turnieren weg, außer bei Turnieren, die ein Dritter hält. Der Kopf-Wächter am Arbeitsplatz lässt die gehaltenen Ausschnitte durch und verwirft den Rest wie bisher.
- **Löschen eines Turniers**, das ein anderer Rechner hält: am Hauptrechner vor dem Einordnen abgelehnt (Auftragsprüfung `Netzbetrieb::pruefeAuftrag`, mit Rechnername); an der Turnierliste des Hauptrechners selbst mit Hinweis verweigert.
- **Versionen je Datensatz**: Der Hauptrechner führt je Bereich die Nummer der letzten Änderung (`bereichsstand`). Ein Auftrag mit `erwarteterBereichsstand` wird abgelehnt („inzwischen von anderer Stelle geändert"), wenn der Bereich sich seitdem geändert hat. Das ist die optimistische Sperre für Check-in und Stammdaten. Ohne Erwartung (−1) gilt die zuletzt eintreffende Änderung.
- **Grundlage des Arbeitsstands** (2026-12-30): Der Arbeitsplatz merkt sich je geführtem Turnier, auf welchem Bereichsstand sein Arbeitsstand beruht (`m_grundlage`). Steht der Bereich höher, stellt er nichts, bis `anwenden()` die Änderung von dort berücksichtigt hat. Das betrifft vor allem eine Bestätigung, die beim Trennen verloren ging: Der Auftrag galt, der Hauptrechner hat danach berichtigt, und die nächste Eingabe hier hätte die Berichtigung überschrieben. Jetzt gilt der Stand von dort, die weitere Eingabe kommt in die Prüfliste (Tests `korrekturVorVerlorenerBestaetigungBleibt`, `verloreneBestaetigungOhneKorrektur`). Für die Kopf-Ausschnitte (`kopf:<x>`) gilt seit 2027-01-02 dasselbe (`m_kopfGrundlage`, R5-NP-1): Beim Trennen merkt sich der Arbeitsplatz den Bereichsstand jedes gehaltenen Ausschnitts. Hat der Hauptrechner ihn inzwischen inhaltlich geändert, verliert der Arbeitsplatz die Sperre, eine eigene Eingabe kommt in die Prüfliste, und angezeigt wird der Stand von dort (Test `rueckkehrNachGeaendertenFlaechen`).
- **Auftrag aus der Zeit vor einem Neustart des Hauptrechners** (2026-12-28): Das neue Protokoll zählt wieder ab 0, ein erwarteter Bereichsstand 0 passte also immer. Turnier-Aufträge nennen deshalb die Amtszeit und die Prüfsumme des Turnierstands, von dem der Absender ausging. Stimmt die Amtszeit nicht, nimmt der Hauptrechner nur an, wenn sein Turnier noch diesem Stand entspricht. Sonst lehnt er ab, und der Arbeitsplatz sichert seine Eingabe (Test `auftragVonVorDemNeustart`).
- **Nachholen**: Beim Verbinden und bei einer Lücke sendet der Arbeitsplatz seine Position. Passt sie zum Verlauf des Hauptrechners (`passt`: an dieser Nummer gleiche Amtszeit und gleicher ordnender Rechner), kommen nur die fehlenden Änderungen. Sonst kommt ein vollständiger **Abzug**.
- **Abzug**: Eigene Änderungen, die im Abzug fehlen (Vergleich über Urheber und Auftragsnummer), kommen in die **Übernahmeliste** des Netzmoduls. Sie kennt nur Nummern, keine Inhalte. Was Anwender prüfen müssen, ermittelt der Netzbetrieb durch Vergleich der Inhalte und legt es in die Prüfliste (§7.2).
- Die Nutzlast ist im Netzmodul undurchsichtig (`QByteArray`). Was darin steht, legt Stufe 2 fest.

### 6.1 Wiedereinspielen nach Netzverlust am Turnierrechner [bestätigt V10, Regeln Entwurf]

1. Der Rechner, der das Turnier hält, wertet ohne Verbindung weiter. Seine Aufträge sammeln sich im **Ausgang**, die Oberfläche zeigt sie sofort an.
2. Der Hauptrechner sieht keinen Herzschlag mehr. Nach **5 s** ist die Sperre **hängend**, bleibt aber belegt. Kein anderer kann das Turnier öffnen. Eine Turniersperre verfällt nie von selbst (E6, 2026-12-29), nur die Sperren des Kopfs (Stammdaten, Flächen, Turnierliste) nach **30 s** ohne Herzschlag (`sperreVerfaelltAbMs`).
3. Kommt die Verbindung zurück, meldet der Rechner sich an und holt nach. Mit dem ersten Rahmen ist die Sperre wieder aktiv. Danach sendet er den Ausgang in der ursprünglichen Reihenfolge, und der Hauptrechner ordnet ihn hinter die inzwischen angefallenen Änderungen ein.
4. Hat die Turnierleitung die hängende Sperre inzwischen von Hand gelöst, werden die späten Turnier-Aufträge abgelehnt („Turnier ist bei X geöffnet") und in die **Prüfliste** (`abgelehnt()`) gestellt. Der Turnierleiter entscheidet, was davon gilt. In der Oberfläche (2026-12-21): Der Arbeitsplatz sichert den abgelehnten Stand als Datei unter `nicht-uebertragen/`; die Prüfliste (§7.2) zeigt sie zum Übernehmen oder Verwerfen. Die Liste `abgelehnt()` des Netzmoduls wird nicht angezeigt.
5. Nimmt der Hauptrechner gerade nichts an (Konflikt), bleiben die Aufträge im Ausgang und werden später gesendet.
6. Der Ausgang liegt nur im Speicher. Damit ein Absturz während des Netzausfalls nichts kostet, schreibt der Arbeitsplatz jeden noch nicht bestätigten Turnierstand vor dem Senden unter `laufend/` in seinen Datenordner (16.3, gebaut 2026-12-29).

Getestet: `weiterwertenOhneNetzUndAbgleich` (beide Fälle).

---

## 7 Turniersperre [bestätigt V7–V9, Mechanik Entwurf]

```mermaid
stateDiagram-v2
    [*] --> Frei
    Frei --> Aktiv: anfordern(bereich) beim Öffnen des Turnierfensters bzw. bei der ersten Eingabe auf der Seite (§7.1)
    Aktiv --> Aktiv: Herzschlag des Inhabers (jede Nachricht)
    Aktiv --> Haengend: 5 s kein Herzschlag
    Haengend --> Aktiv: Inhaber meldet sich wieder
    Aktiv --> Frei: freigeben() beim Schließen des Turnierfensters bzw. beim Verlassen der Seite
    Haengend --> Frei: Verfall nach 30 s, nur Kopfbereiche, nie ein Turnier
    Haengend --> Frei: vonHandLoesen() durch die Turnierleitung
```

- Die Turniersperre hängt am offenen Turnierfenster und an den Turnierseiten; seit 2026-12-21 gibt es zusätzlich Sperren für Stammdaten, Flächen und Turnierliste (§7.1, V8 geändert). Der Check-in fordert keine Sperre an. Hält ein anderer Rechner ein betroffenes Turnier, bucht er trotzdem: am Arbeitsplatz seit 2026-12-28, am Hauptrechner seit 2026-12-30 (§5.3). Eine Nachmeldung oder eine andere Startnummer lehnt der Hauptrechner in diesem Fall ab.
- Eine aktive Sperre läuft nicht von selbst ab. Eine hängende Turniersperre löst nur die Turnierleitung von Hand (E6). Eine hängende Sperre des Kopfs verfällt nach der Frist (`Zeiten::sperreVerfaelltAbMs`, im Netzbetrieb 30 s). Der Hauptrechner merkt sich fremde Turniersperren in `netz.json` und hält sie nach einem Neustart weiter belegt, wenn der letzte Betrieb der Veranstaltung keine 24 Stunden her ist. Eine aktive Sperre kann nur ihr Inhaber freigeben; die Turnierleitung kann am Hauptrechner jede fremde Sperre aufheben („Bearbeitung freigeben …").
- Fordert derselbe Rechner nach einem Abbruch erneut an, wird die Sperre wieder erteilt.
- Der Stand der Sperren geht mit jedem Puls und bei jeder Änderung an alle Kopien. Ein neuer Hauptrechner übernimmt ihn aus seiner Kopie. Die Frist für „hängend" beginnt dann neu.
- Rechte: „von Hand lösen" ist in Stufe 1 eine Funktion am Hauptrechner. Bedienen darf sie jeder am Hauptrechner, mit Bestätigung und Eintrag im Netzprotokoll (E5, 2026-12-29). Rollen und Rechte gibt es im Programm nicht (arc42 R16).

### 7.1 Sperrbereiche für Stammdaten, Flächen, Turnierliste und Turnierseiten [geändert 2026-12-21, V8]

- **Schlüssel** der Sperrverwaltung ist ein Text: `veranstaltung` (Stammdaten der Veranstaltung), `flaechen`, `turniere` (Turnierliste: Anlegen, Löschen, Reihenfolge), `turnier:<id>`. Turnierfenster, Turnierseite, Startliste, Runden- und Ergebnisseite teilen sich die Sperre `turnier:<id>` (eine Sperre je Schreibeinheit). Am selben Rechner zählt `Netzbetrieb` die Halter („fenster", „seite"); frei wird erst, wenn alle abgegeben haben.
- **Format**: JSON mit `bereich`; bei Turniersperren zusätzlich die alte Zahl `turnier`. Alte Stände ohne `bereich` werden als `turnier:<id>` gelesen (Test `sperre_altformatUndAuftragsbereiche`).
- **Auch der Hauptrechner fordert an** (lokal, sofort beantwortet). Im Einzelplatz (Netz aus) wird sofort erteilt; sichtbar ändert sich nichts.
- **Lebenszyklus „vorerst"**: angefordert wird bei der **ersten Eingabe** (Klick, Taste, Rad auf Eingabeelementen) auf einer Seite mit Sperrbereich – robuster als der Fokus, der auch beim Blättern wandert. Am Hauptrechner kommt die Antwort sofort, die Eingabe geht bei Erteilung durch. Am Arbeitsplatz wird die erste Eingabe geschluckt, bis die Antwort da ist (Hinweis „Bearbeiten wird beim Hauptrechner angefragt …"). Freigegeben wird beim Verlassen der Seite, beim Wechsel oder Schließen der Veranstaltung, beim Beenden des Programms und beim Trennen (ausdrücklich, vor dem Abmelden; Rahmen werden vor dem Schließen der Verbindung noch hinausgeschrieben). Fällt die Freigabe trotzdem aus, verfällt eine Kopfsperre nach der Frist (30 s), ein Turnier gibt der Rechner beim nächsten Anmelden frei oder die Turnierleitung hebt sie im Netzwerkstatus auf („Bearbeitung freigeben …", mit lesbaren Namen).
- **Anzeige**: Hält ein anderer Rechner den Bereich, steht über der Seite „Wird gerade an Rechner „X" bearbeitet – nur Ansicht", live über `sperrenGeaendert`; Eingaben werden geschluckt. Das Turnierfenster zeigt wie bisher, bei wem das Turnier offen ist.
- **Arbeitsplatz**: bleibt grundsätzlich „nur Ansicht". Hält er `veranstaltung`, `flaechen` oder `turniere`, ist genau diese Seite bearbeitbar; Änderungen gehen als `kopf:<x>` an den Hauptrechner, empfangene Stände werden mit dem gehaltenen Ausschnitt gemischt (`mitEmpfangenemKopf`). Lehnt der Hauptrechner ab (veraltet, Sperre weg, Löschen eines fremd gehaltenen Turniers), wird die Eingabe unter `nicht-uebertragen/` gesichert, die Sperre abgegeben und der Stand des Hauptrechners geladen.
- **Turnierseite und Startliste am Arbeitsplatz** (Nutzerentscheidung 2026-12-21): Hält der Arbeitsplatz `turnier:<id>`, sind die Turnierseite und die Startliste (im Hauptfenster: Starterseite, Ansicht „nach Turnieren“, eingebettete Startliste) bearbeitbar; Änderungen gehen als Turnier-Auftrag `turnier:<id>` (ganzes Turnier) an den Hauptrechner (`Hauptfenster::uebernehmeTurnier`, speichert sofort und verteilt). Empfangene Stände behalten das gehaltene Turnier, alles andere wird übernommen. In der Starterseite ist nur die eingebettete Startliste gesperrt; Umschalten der Ansicht und Turnierwahl sind frei, ein Turnierwechsel gibt die Sperre zurück. Runden und Ergebnis bearbeitet der Arbeitsplatz im Turnierfenster (Abschnitt 16).
- **Startnummern an alle vergeben** (Seite „Starter“) geht nur am Hauptrechner und nur, solange kein anderer Rechner ein Turnier hält; geprüft wird vor dem Dialog und noch einmal beim Vergeben. Hat sich die Vorschau seit dem Öffnen des Dialogs geändert, wird nichts vergeben und der Dialog neu gezeigt. Die neuen Nummern gehen sofort hinaus, nicht erst mit dem Sendetakt. Die Nummern je Turniertag und die WDSF-Einstellung kennen nur Programmstände ab 2026-12-25. Ein älterer liest `"jeTag"` als einheitlich und verliert die Einstellung beim Speichern. Protokoll 3 ist noch nicht ausgeliefert, deshalb keine neue Version: alle Rechner einer Veranstaltung auf denselben Stand bringen.
- **Starterdaten aus der Startliste** gehören zur zentralen Starterliste (Kopf) und damit dem Hauptrechner. Am Arbeitsplatz bewusst gesperrt, mit Hinweis: Namen/Verein in der Startliste, „Neuen Starter anlegen", bei einheitlichen Startnummern (und je Turniertag) das Ändern der Nummer und das Melden eines Starters ohne globale Nummer (beides schreibt `Starter::globaleNummer` bzw. Meldungen anderer Turniere). Erlaubt sind Melden vorhandener Starter, Herausnehmen und – bei Startnummern je Turnier – das Ändern der Nummer. Begründung: ein Kopf-Weg für Starter bräuchte eine Sperre je Starter oder für die ganze Liste; das ist nicht Teil dieser Vorgabe.
- **Annahmen** (dokumentiert, nicht mit dem Nutzer abgestimmt): Starter-, Wertungsrichter-, Offiziellen- und Panelseite sowie Check-in werden **nicht** gesperrt; dort gilt weiter die zuletzt eintreffende Änderung bzw. am Arbeitsplatz „nur Ansicht". Hält ein anderer Rechner das Turnier der Starterseite „nach Turnieren“, zeigt der Hinweis über der ganzen Starterseite; gesperrt ist dort aber nur die Startliste. Am Hauptrechner wirkt die Sperre nur über die Eingabe auf der Seite; Menü-, Import- und andere programmatische Wege (außer „Neues Turnier") prüfen sie nicht. Ein Turnier, das ein Dritter hält, behält beim Löschen seiner Fläche die Zuordnung (später am Hauptrechner nachziehen).
- **Störfälle** (Befunde Netzwerk-Prüfer, behoben 2026-12-21):
  - Gehaltenes Turnier am Hauptrechner geändert (2026-12-25): Verfällt die Sperre während einer Trennung und ändert der Hauptrechner das Turnier, gibt der zurückkehrende Arbeitsplatz die Sperre ab, meldet es und übernimmt den Stand des Hauptrechners. Offene Eingaben werden gesichert (Test `rueckkehrNachNummernvergabe`).
  - Check-in am Arbeitsplatz: eigene Buchung, auch in fremd gehaltene Turniere (2026-12-28, §5.3).
  - Check-in, Startnummern und Teilnahme am Hauptrechner (2026-12-25): Hält ein anderer Rechner ein betroffenes Turnier, wird die Eingabe mit Turnier- und Rechnername abgelehnt. Vorher ging sie mit dem nächsten Stand des Sperrinhabers still verloren. Einchecken ohne Änderung und Drucken bleiben möglich.
  - Abgelehnter Turnier-Auftrag: gesichert wird der aktuelle Arbeitsstand des Turniers (auch spätere, noch nicht gesendete Eingaben); der Arbeitsplatz meldet die Ablehnung mit Pfad und lädt den Stand des Hauptrechners.
  - Veraltete Kopf-Aufträge: Ändert der Hauptrechner einen Kopf-Ausschnitt selbst, zählt er dessen Bereichsstand mit einer leeren Stand-Marke `kopf:<x>` hoch (nicht, wenn die Änderung gerade aus dem Auftrag des Sperrinhabers stammt; seit 2027-01-02 auch ohne fremde Sperre, weil sie bei einer Unterbrechung verfallen sein kann, und immer nach dem Kopf selbst). Ein Auftrag auf älterem Stand wird abgelehnt und gesichert. Vor dem Freigeben einer Kopf-Sperre sendet der Hauptrechner seinen Stand. Die Turnierliste übernimmt nur Reihenfolge und neue IDs; Turniere, die der Absender nicht kannte (`bekannt`), bleiben.
  - Angenommen heißt angewendet: Der Hauptrechner prüft vor dem Einordnen, ob ein `turnier:<id>`- oder `kopf:<x>`-Auftrag anwendbar ist (Turnier vorhanden, lesbar, Probeanwendung), sonst Ablehnung. Löschen eines Turniers entfernt dessen Sperre. Ein Hochzählen von `turnier:<id>` beim Löschen ist nicht nötig, weil spätere Aufträge für das Turnier an der Prüfung „Turnier vorhanden" scheitern.
  - Verlust der Sperre mit gesendetem, unbeantwortetem Kopf-Auftrag: gesichert und als „nicht übernommen" gemeldet wird erst nach der Antwort des Hauptrechners (angenommen: kein Verlust).
  - Geistersperre: Nach Anmeldung und bei jedem neuen Sperrstand gibt der Arbeitsplatz Sperren frei, die der Hauptrechner ihm zuschreibt, die er aber nicht wünscht (z. B. Freigabe ohne Verbindung).
  - „Turnier löschen …" (Turnierseite) und „Neues Turnier" nur mit Sperre `turniere` (am Hauptrechner kurz gehalten, am Arbeitsplatz nur auf der Seite „Turniere").
  - Fremd gehaltene Turniere beim Anwenden eines Kopf-Ausschnitts werden nach Rechnerkennung bestimmt, nicht nach Namen.
  - Nicht übernommene Eingaben gehen in die Prüfliste (§7.2); die Sicherungsdateien tragen seit 2026-12-21 zusätzlich `bereich` (auch bei Turnieren), `rechner`, `rechnerKennung` und `hauptrechner`.
- Getestet: `tst_netzlogik` (`sperre_bereicheAlsText`, `sperre_altformatUndAuftragsbereiche`), `tst_netzbetrieb` (`kopfteilNurFelderDesBereichs`, `flaechenAmArbeitsplatzHauptrechnerAbgelehnt`, `hauptrechnerHaeltStammdatenUndGibtFrei`, `zahlungUeberlebtKopfauftrag`, `sperrenWerdenBeimTrennenFreigegeben`, `loeschenEinesFremdGehaltenenTurniersAbgelehnt`, `startlisteAmArbeitsplatzMitTurniersperre`), Selbsttest (Arbeitsplatz erhält Stammdaten bzw. Turnier, Eingabe kommt am Hauptrechner an, Hinweis am Hauptrechner, Starterdaten und neuer Starter am Arbeitsplatz abgewiesen, Freigabe beim Verlassen der Seite).

---

### 7.2 Prüfliste der nicht übertragenen Eingaben [gebaut 2026-12-21]

Auftrag: Eingaben, die der Arbeitsplatz unter `nicht-uebertragen/` gesichert hat, sollen nicht von Hand abgetippt werden müssen.

- **Einstieg**: Netzwerkstatus → „Nicht übertragene Eingaben (n) …“ (in jedem Modus, auch ohne Netz). Die Liste liest alle `*.json` direkt im Ordner `<datenOrdner>/nicht-uebertragen/`, älteste zuerst. Unlesbare Dateien stehen als „unlesbar“ in der Liste, sie werden nie still übergangen.
- **Je Eintrag**: Bereich (lesbarer Name), Zeit, Rechner (mit Hauptrechner zur Zeit der Sicherung; alte Dateien ohne diese Angabe: „dieser Rechner“), Grund, Zustand (offen / wird übertragen / andere Veranstaltung / nicht übernehmbar / unlesbar) und darunter der **Vergleich mit dem aktuellen Stand** in beiden Richtungen (aktuell → gesichert, mit Hinweis, was beim Übernehmen passiert).
- **Übernehmen** (nur für die offene Veranstaltung, gleiche Kennung):
  1. Sperre des Bereichs anfordern (`veranstaltung`, `flaechen`, `turniere`, `turnier:<id>`), eigener Halter `pruefliste`; die Seite im Hauptfenster bleibt davon unberührt. Hält ein anderer Rechner den Bereich: Hinweis mit Rechnername, nichts passiert. Am Arbeitsplatz ohne Verbindung: „Warten auf Verbindung“.
  2. Mit der Sperre: Datei neu lesen, Vergleich neu bilden, Rückfrage mit den Unterschieden. Nein → Sperre zurück.
  3. Anwenden auf den Arbeitsstand (`wendeGesicherteEingabeAn`): Kopf-Ausschnitte über `wendeKopfteilAn` (nur die Felder des Bereichs); Turnier: der ganze Turnierstand wird ersetzt (Warnung in der Rückfrage: auch seitdem eingegebene Runden und Wertungen).
  4. **Normaler Auftragsweg**: Am Arbeitsplatz `kopfBearbeitet`/`turnierBearbeitet`, dann Freigabe (sendet zuerst, gibt danach frei). Am Hauptrechner wie jede Bearbeitung: speichern, verteilen. Ohne Netz: lokal übernehmen und speichern.
  5. **Ablage erst nach Bestätigung**: Am Arbeitsplatz wird die Datei erst verschoben, wenn der Hauptrechner den Auftrag bestätigt hat (`Netzbetrieb::pruefeintragGestellt`, Signal `pruefeintragErledigt`). Lehnt er erneut ab, bleibt die Datei offen; ist der Stand unverändert, entsteht **keine zweite Datei** (sonst eine neue Datei mit dem weiteren Stand). Am Hauptrechner und ohne Netz wird sofort abgelegt.
- **Check-ins** (Bereich `checkin`, 2026-12-30): Öffnet der Hauptrechner einen älteren Stand, legt jeder Arbeitsplatz seine bestätigten, dort fehlenden Buchungen in **eine** Datei und meldet es (`checkinsFehlen`). Von selbst trägt sich nichts ein. „Übernehmen“ bucht sie einzeln und ohne Sperre wie einen gewöhnlichen Check-in. Was sich nicht buchen lässt (Paar oder Turnier fehlt, die ID gehört einem anderen Paar), wird genannt, und die Datei bleibt offen. Ältere Programmstände zeigen sie als „Unbekannter Bereich“.
- **Hinweis auf offene Einträge** (2026-12-31): Nach dem Verbinden nennt der Arbeitsplatz ihre Zahl, einmal je Programmlauf und Veranstaltung (`prueflisteOffen`). Wird er selbst Hauptrechner, kommt auch alles aus `laufend/` in die Liste.
- **Verwerfen**: nach Rückfrage, ohne Sperre (ändert keine Daten).
- **Ablage mit Vermerk**: `uebernommen/` bzw. `verworfen/` neben den offenen Dateien, ergänzt um `erledigt` (`aktion`, `zeit`, `rechner`, `vermerk`), eindeutiger Name (`-2`, `-3` …). Zusätzlich eine Zeile im Netzprotokoll („Prüfliste: …“).
- **Lesart von „nie still überschrieben“** (Annahme, nicht mit dem Nutzer abgestimmt): Weder der aktuelle Stand noch die Datei wird ohne Zutun ersetzt. Der aktuelle Stand ändert sich erst nach der Rückfrage mit Vergleich; die gesicherte Datei wird nie überschrieben oder gelöscht, nur mit Vermerk in einen Unterordner verschoben.
- **Turnierliste**: übernommen werden Reihenfolge und Turniere, die es nicht mehr bzw. noch nicht gibt (sie werden angelegt). Aus einer Sicherung wird **nichts gelöscht** (Turniere, die die Sicherung nicht kennt, bleiben). Hat ein Turnier der Sicherung dieselbe ID wie ein inzwischen vorhandenes, bleibt das vorhandene (Hinweis im Vergleich).
- **Flächen**: die Flächenliste ist ein Ausschnitt; übernehmen ersetzt sie ganz (im Vergleich sichtbar: „nur im aktuellen Stand“).
- **Stammdaten und Flächen nach älterer Fassung** (2027-01-01): Jeder Arbeitsplatz merkt sich je Ausschnitt den letzten Stand und die Prüfsummen der früheren, auch auf der Platte (`bestaetigt/…-kopf.json`, 7 Tage). Zeigt eine neue Bereitstellung einen Stand, den er schon ersetzt gesehen hatte, kommt der neuere mit einer Meldung in die Prüfliste (`pruefeKopfverlauf`, `aeltereKopfteileEmpfangen`). Vorher verschwanden bestätigte Änderungen dort ohne Hinweis. Grenzen: Einen Stand, den der Platz nie gesehen hat, erkennt er nicht. Haben mehrere Plätze den neueren Stand, meldet ihn jeder. Eine Rücknahme, während er getrennt war, sieht wie ein älterer Stand aus. Wird er nach einem Programmstart selbst Hauptrechner, vergleicht er nicht.
- **Übernahmeliste des Netzmoduls bewusst nicht angezeigt** (2027-01-01): `uebernahmeliste()` nennt nach jedem Neustart des Hauptrechners auch Änderungen, die in dessen Datei stehen, ist nach einem Neustart des Arbeitsplatzes leer und verliert verdichtete Einträge. Angezeigt, würde sie bei jedem Neustart falsch melden und echte Verluste übersehen. Den Zweck erfüllen die Inhaltsvergleiche: eigene Turniere, Check-ins, Startgeld und Anlagen über `bestaetigt/` und Netzstand, empfangene Turniere und Zahlungen über `merkeEmpfangene`, Stammdaten und Flächen wie oben. Ablehnungen (`abgelehnt()`) kommen über `auftragAbgelehnt` in die Prüfliste.
- **Offen**: Rechte, wer übernehmen darf (R16, E5).
- Getestet: `tst_netzbetrieb` (`prueflisteLiestBeideFormate`, `prueflisteTurnierlisteLoeschtNichts`, `prueflisteVerwerfenLegtAbMitVermerk`, `prueflisteUebernehmenNachAblehnung`, `prueflisteFremdeSperreLaesstDateiUnberuehrt`, `prueflisteErneuteAblehnungOhneDuplikat`, `bestaetigteCheckinsUndAeltereFassung`, `bestaetigteCheckinsOhneVerlust`, `stammdatenUndFlaechenNachAeltererFassung`, `zurueckgenommeneFlaecheIstKeinAeltererStand`, `flaecheNachNeustartZurueckgenommen`, `bestaetigteFlaecheSofortGemerkt`), Selbsttest (Netzwerkstatus zeigt den Eintrag, Vergleich, Übernehmen kommt am Hauptrechner an, Ablage, Freigabe).

---

## 8 Digis [bestätigt 2026-12-19, E2: Arbeitsplatz des Turniers]

Entscheidung: Die Geräte der Wertungsrichter sprechen mit dem **Arbeitsplatz, der das Turnier geöffnet hat**, nicht mit dem Hauptrechner. Abwägung, die dazu führte:

| | Arbeitsplatz des Turniers | Hauptrechner |
|---|---|---|
| Netzausfall zwischen Arbeitsplatz und Hauptrechner | Wertung läuft weiter (passt zu V10) | Wertung steht |
| Hauptrechnerwechsel | Digis merken nichts | Digis müssen umziehen (neue Adresse/PINs) |
| Last bei 30 Rechnern und vielen Flächen | verteilt | gebündelt auf einem Rechner |
| Heutiger Code | Digi-Dienst läuft im Turnierrechner (passt) | Umbau nötig |
| Absturz des Turnierrechners | Digi-Entwürfe am Rechner verloren (vgl. R4), Ersatzrechner braucht neue Verbindung | Entwürfe bleiben am Hauptrechner |

Folgen (Stufe 2, nicht gebaut):

1. **Adresse und QR-Code der Digis** zeigen auf den Arbeitsplatz mit dem offenen Turnierfenster, also auf dessen eingebetteten Webserver. Der Hauptrechner zeigt keinen Digi-QR-Code für fremde Turniere. Mehrere Turniere auf mehreren Flächen haben verschiedene Adressen. Das passt zur Sperre: genau ein Rechner je Turnier.
2. **Abgegebene Bögen** übernimmt der Arbeitsplatz wie heute ins Modell. Dann stellt er sie als Turnier-Auftrag (`turnier:<id>/…`) an den Hauptrechner. Sie liegen damit auf allen Kopien und überstehen einen Ausfall des Arbeitsplatzes. Fällt das Netz zum Hauptrechner aus, laufen die Digis ungestört weiter (V10, Ausgang).
3. **Turnierübergabe an einen anderen Rechner**, z. B. Rechnerwechsel oder Absturz:
   - Geplant: Turnierfenster schließen (Sperre frei), am neuen Rechner öffnen. Die Digis brauchen die neue Adresse; dafür einen neuen QR-Code oder die Adresse ausdrucken bzw. anzeigen. Laufende Runde vorher an den Digis abschließen oder die Freigabe am neuen Rechner neu erteilen.
   - Absturz: Die Turnierleitung löst die hängende Sperre von Hand, der neue Rechner öffnet das Turnier mit dem zuletzt verteilten Stand. Abgesendete Bögen, die schon als Auftrag beim Hauptrechner waren, sind da. Was nur am abgestürzten Rechner lag (Entwürfe, noch nicht verteilte Abgaben), ist dort zu bergen. Das hängt an der Ablage aus Punkt 4.
   - PINs: Ob die PINs der Wertungsrichter mit dem Turnier übergehen, damit die Geräte mit gleicher PIN weitermachen, ist in Stufe 2 zu klären. Vorschlag: Die PINs werden als Teil des Turniers verteilt, damit die WR am neuen Rechner nur die Adresse wechseln.
4. **Digi-Begleitdateien** (`<name>.digi`, `<name>.digiprotokoll`, entstehen gerade in `src/server` für R4/R17): Sie liegen beim Rechner, der das Turnier hält, neben **seiner** Kopie der Veranstaltungsdatei. In Stufe 2 ist zu klären:
   - Ob sie je Turnier statt je Veranstaltung geführt werden; mehrere Arbeitsplätze halten verschiedene Turniere derselben Veranstaltung.
   - Ob das Digi-Protokoll (Nachvollziehbarkeit) zusätzlich als Änderungen an den Hauptrechner geht, damit es nach einem Absturz nicht nur auf einem Rechner liegt.
   - Wie es bei der Übergabe mitgeht.

   Der Code in `src/server` bleibt in dieser Stufe unberührt.
5. **TLS für die Digis** ist ein eigenes Thema (R5) und hier nicht gelöst. Die Identität aus `identitaet.h` ließe sich für den Webserver des Arbeitsplatzes wiederverwenden, Browser warnen aber bei selbstsignierten Zertifikaten.

---

## 9 Sicherheit

| Bedrohung | Maßnahme in Stufe 1 | Rest-Risiko |
|---|---|---|
| Fremder Rechner gibt sich als Arbeitsplatz aus | Challenge-Response mit K aus dem Kopplungscode | Schwacher oder weitergegebener Code |
| Fremder Rechner gibt sich als Hauptrechner aus (gefälschte Ankündigung) | **Gebaut:** HMAC `m` mit K über jede Ankündigung. Ohne gültigen HMAC zählt sie nicht für die Rollen (`Knoten::unechteAnkuendigungen`). Zusätzlich angehefteter Fingerabdruck und Prüfung am `willkommen` | Wer den Kopplungscode nicht kennt, kann die Rollen nicht mehr stören. Ein Teilnehmer **mit** Code kann es weiterhin. Eine wörtlich wiederholte echte Ankündigung (Replay von anderer Adresse) lenkt Arbeitsplätze höchstens zu einer Adresse, deren Zertifikat nicht passt: Ablehnung und Meldung, keine Daten. Frühere Lage (vor dem HMAC): **Ankündigungen waren nicht authentifiziert.** Daten einschleusen kann eine Fälschung nicht. Sie kann den Betrieb aber stören: Ein einziges gefälschtes Paket mit gleicher Kennung und höherer Amtszeit setzt den echten Hauptrechner dauerhaft auf „abgelöst“. Die Arbeitsplätze folgen ihm dann nicht mehr und bleiben rot. Abhilfe [Entwurf, nicht gebaut]: ein HMAC mit K über die Ankündigung. Arbeitsplätze und Hauptrechner werten dann nur Ankündigungen mit gültigem HMAC für die Rolle aus, die Auswahlliste zeigt weiter alle |
| Verfälschen oder Einschleusen von Änderungen | HMAC je Rahmen mit Sitzungsschlüssel. Urheber = angemeldeter Rechner (der Server prüft das) | – |
| Wiedereinspielen alter Rahmen | Fortlaufender Zähler je Richtung | – |
| **Mitlesen** (Namen, Wertungen) im WLAN | TLS 1.2+ (`wss://`), selbstsigniertes Zertifikat je Rechner, Fingerabdruck angeheftet und in die Kopplung gebunden | Die erste Kopplung vertraut dem Fingerabdruck, den K bestätigt. Wer den Kopplungscode kennt, könnte bei der allerersten Verbindung einen Mittelsmann stellen. Abhilfe: Fingerabdruck per QR-Code vorab anheften |
| Diebstahl des Schlüssels | Schlüsseldatei 0600 | Wer Zugriff auf das Benutzerkonto hat, kann den Rechner nachahmen. Schlüssel nicht verschlüsselt abgelegt (Stufe 2: Schlüsselbund des Systems prüfen) |
| Offline-Raten des Codes aus einem mitgeschnittenen Handshake | PBKDF2 mit 20 000 Runden, etwa 59 Bit | Hoch angesetzt: 2^59 · 20 000 HMAC. Für das Einsatzszenario ausreichend [Entwurf] |
| Überflutung | Größe der Ankündigung ≤ 1200 Byte, Nachrichten ≤ 64 MiB, Anmeldefrist 5 s | Keine Ratenbegrenzung |

**TLS** [bestätigt 2026-12-19, E3, gebaut]: Die öffentliche Qt-API kann weder Schlüssel noch X.509-Zertifikate erzeugen. Geprüft in den QtNetwork-Headern 6.12: `QSslKey` und `QSslCertificate` haben keine Erzeugung. Darum erzeugt `src/netz/identitaet.cpp` sie mit **OpenSSL libcrypto** (Weg a). Qt betreibt TLS über sein OpenSSL-Backend.

- Bauen: `find_package(OpenSSL 3.0 COMPONENTS Crypto)` ist **Pflicht**. Fehlt OpenSSL, bricht CMake mit einer Anleitung ab. Begründung: Die Verschlüsselung ist eine Nutzerentscheidung, ein stilles unverschlüsseltes Bauen soll es nicht geben.
- macOS: Den Homebrew-Pfad fragt CMake über `brew --prefix openssl@3` ab, er steht nicht im Projekt. `-DOPENSSL_ROOT_DIR` geht vor.
- Laufzeit: Qt nutzt im Test das Backend „openssl" (verfügbar: securetransport, openssl, cert-only).

Damals erwogene Wege (Stand vor E3):

- (a) `libcrypto` von OpenSSL direkt einbinden. Qt lädt das OpenSSL-Backend ohnehin. Damit ein Zertifikat je Veranstaltung erzeugen und den Fingerabdruck in Ankündigung und QR-Code anheften.
- (b) Die Nutzlast mit einem aus K abgeleiteten Schlüssel selbst verschlüsseln. Davon wird abgeraten: eigene Kryptografie.
- (c) Unverschlüsselt bleiben und die Halle als vertrauenswürdig annehmen.

---

## 10 Fehlerfälle

„Übernahmeliste“ meint hier die interne Liste des Netzmoduls. Was Anwender davon sehen, steht in der Prüfliste (§7.2).

| Fall | Erkennung | Verhalten | Test |
|---|---|---|---|
| Hauptrechner fällt aus | 7 s keine Ankündigung und kein Puls | Arbeitsplätze: getrennt, rot. Turnierrechner werten weiter (Ausgang). Check-in wartet. **Kein** automatischer Ersatz. Die Turnierleitung ernennt von Hand einen neuen, die anderen folgen | `hauptrechnerwechselVonHandUndRueckkehr` |
| Netzteilung (Hauptrechner läuft isoliert weiter) | wie oben | Der isolierte Hauptrechner nimmt weiter an. Seine Änderungen kommen nach der Rückkehr und dem Rücktritt in die Übernahmeliste | ebd. |
| Doppelte Ernennung, gleiche Amtszeit | Zwei Ankündigungen gleicher Kennung und Amtszeit | Konflikt an allen Plätzen, niemand nimmt an. Der Konflikt rastet ein. Auflösung: am gewünschten Rechner neu ernennen (zweite Bestätigung), am anderen zurücktreten. Was der Unterlegene isoliert geordnet hat, landet in seiner Übernahmeliste | `gleicheKennungAufZweiHauptrechnernIstKonflikt` |
| Ernannter Rechner hatte einen veralteten Stand | – | Sein Stand wird der gültige Verlauf. Neuere Änderungen der anderen, die er nicht hatte, kommen bei ihnen in die Prüfliste, soweit §7.2 sie vergleicht. Darum vor der Ernennung den Rechner mit dem neuesten Stand wählen. Stufe 2: den Stand je Rechner im Ernennungsdialog anzeigen | Logik wie `protokoll_abweichenderVerlaufBrauchtAbzug` |
| Doppelte Ernennung, verschiedene Amtszeit | Höhere Amtszeit gesehen | Der höhere arbeitet weiter, der niedrigere ist abgelöst (Konflikt, Anzeige). Arbeitsplätze folgen dem höheren | `rolle_hoehereAmtszeitLoestAbDauerhaft` |
| Uhrzeitabweichung zwischen Rechnern | – | Wirkt nicht: Alle Fristen laufen mit der monotonen Uhr des jeweiligen Rechners (`Uhr`), die Reihenfolge mit den Nummern des Hauptrechners. Die Wanduhrzeit einer Änderung ist nur Anzeige und stammt vom Hauptrechner | Uhr ist im Test einstellbar |
| Alter Rechner kommt mit altem Stand zurück (als Arbeitsplatz) | Position beim Anmelden | Passt sie: Nachholen ab Nummer. Passt sie nicht, weil er z. B. einen anderen Verlauf hat: Abzug, eigene Abweichungen in die Übernahmeliste | `protokoll_abweichenderVerlaufBrauchtAbzug` |
| Alter Rechner kommt als Hauptrechner zurück | Höhere Amtszeit gesehen | Abgelöst, siehe oben. Arbeitsplätze lehnen ältere Amtszeiten bei der Herausforderung ab | ebd. |
| Turnierrechner stürzt ab | Sperre hängt nach 5 s, verfällt im Netzbetrieb nach 30 s | Die Turnierleitung löst die Sperre von Hand („Bearbeitung freigeben …“) oder wartet den Verfall ab. Ein anderer Rechner öffnet das Turnier mit dem Stand der letzten verteilten Änderung | `sperre_haengendLaeuftNieAb` |
| Falscher Kopplungscode | Nachweis falsch | Abgelehnt, kein automatischer neuer Versuch | `falscherKopplungscode` |
| WLAN wackelt | Antwort älter als 2,5 s | Gelb, bei 6 s rot. Neuverbindung automatisch, Nachholen | `ampel_schwellen` |
| UDP gefiltert | Keine Veranstaltung in der Liste | Adresse oder QR-Code von Hand | `manuelleAdresseOhneAnkuendigung` |

---

## 11 Nötige Änderungen am Datenmodell (Stufe 2; Punkt 1 gebaut in 2a)

1. **Veranstaltungskennung** (UUID) in `Veranstaltung` und in der Datei.
   - Beim Anlegen erzeugen. Alte Dateien bekommen sie beim ersten Laden; das ist additiv nach 8.1.
   - „Speichern unter als neue Veranstaltung" erzeugt eine neue.
   - **Gebaut 2026-12-20:** `Veranstaltung::kennung`, Feld `kennung` in der Datei (additiv, `kFormatVersion` bleibt 2). Vergabe bei „Neu“, „Duplizieren“, „Speichern unter“ (immer neu) und beim ersten Speichern alter Dateien. Eine Kopie im Dateisystem behält sie.
2. **Höchste bekannte Amtszeit** und **Position** (Nummer, Amtszeit) der Datei. Ein Neustart darf nicht hinter eine schon gesehene Amtszeit zurückfallen (`Rollenautomat::kenneAmtszeit`).
3. **Änderungsprotokoll neben der Datei** (z. B. `<datei>.aenderungen`, nur anhängen).
   - Dazu der **Ausgang** und die **Übernahmeliste**.
   - Verdichten mit Schnappschuss (`setzeBasis`). Die Basis muss dann Bereichsstände und Doppelterkennung mitführen.
4. **Urheber je Änderung**: Rechnerkennung und Name. Für den Turnierbericht genügt der Verweis aus den Vermerken auf die Änderungsnummer.
5. **Rechnerkennung und Rechnername** in den Einstellungen der Installation.
6. **Kopplungscode** je Veranstaltung (in der Datei; nur am Hauptrechner anzeigen).
7. **Nutzlast-Format**: Änderungen als fachliche Befehle je Bereich, z. B. „Meldung anwesend setzen" oder „Wertungsbogen der Runde R für WR A". Kein Datei-Diff. Dazu Anwenden im Kern als reine Funktion `Veranstaltung × Befehl → Veranstaltung`.

## 12 Anbindung der Oberfläche (Stufe 2)

Plan vor dem Bau. Gebaut sind 2a und 2b, der Stand steht am Anfang des Dokuments und in den Abschnitten 15 und 16.

1. Modell und Speicher: Punkte 1–7 aus Abschnitt 11. Tests: alte Dateien bekommen eine Kennung, neue Kennung bei Speichern unter.
2. Befehle im Kern: Die Bearbeitungen in `src/app` werden auf Befehle umgestellt, zuerst Check-in, Meldung und Stammdaten, dann Runden und Wertung. Einzelplatz läuft über denselben Weg (ein Knoten ohne Netz).
3. Hauptfenster: Dialog „Mehrplatz", darin:
   - Veranstaltung im Netz wählen (Liste aus `Netzuebersicht`) oder als Hauptrechner anbieten.
   - Kopplungscode und QR-Code.
   - Ampel in der Statusleiste.
   - Konfliktanzeige mit den beteiligten Rechnern.
   - Ernennen und Zurücktreten nur mit Bestätigung.
4. Turnierfenster: beim Öffnen `sperreAnfordern`, beim Schließen `sperreFreigeben`. Ist das Turnier belegt, wird angezeigt, bei wem.
4a. Seiten mit Sperrbereich (gebaut 2026-12-21, §7.1): Veranstaltung, Flächen, Turnierliste, Turnier-/Runden-/Ergebnisseite, Startliste (Starterseite „nach Turnieren“); am Arbeitsplatz mit Sperre bearbeitbar: Stammdaten, Flächen, Turnierliste, Turnierseite, Startliste fordern bei der ersten Eingabe an und geben beim Verlassen frei; Hinweis über der Seite; Hauptrechner übernimmt `kopf:<x>` (`Hauptfenster::uebernehmeKopfteil`); Netzwerkstatus „Bearbeitung freigeben …".
5. Check-in: „warten auf Verbindung" bei Rot.
6. Übernahmeliste und Prüfliste: Ansicht für die Turnierleitung mit „übernehmen" und „verwerfen" je Eintrag, mit Vermerk. **Prüfliste gebaut 2026-12-21** für die gesicherten Dateien unter `nicht-uebertragen/` (§7.2, Netzwerkstatus → „Nicht übertragene Eingaben …“). Übernahmeliste und `abgelehnt()` des Netzmoduls bekommen keine eigene Ansicht, Begründung in §7.2.
7. Digis nach Entscheidung E2.
8. Ort der Netz-Identität und der angehefteten Fingerabdrücke festlegen (Einstellungen des Rechners); Dialog „Fingerabdruck hat sich geändert – neuen annehmen?" mit beiden Werten.

## 13 Offene Entscheidungen für den Nutzer

| Nr | Frage | Vorschlag |
|---|---|---|
| E1 | Kommt ein alter Hauptrechner mit niedrigerer Amtszeit zurück, sollen dann **beide** stoppen (strenge Lesart des Auftrags), oder arbeitet der jüngere weiter (gebaut)? | **Entschieden 2026-12-19:** so wie gebaut |
| E2 | Digis an den Arbeitsplatz des Turniers oder an den Hauptrechner? | **Entschieden 2026-12-19:** Arbeitsplatz des Turniers (Abschnitt 8) |
| E3 | Verschlüsselung: OpenSSL `libcrypto` für ein selbst erzeugtes Zertifikat einbinden, oder unverschlüsselt im Hallennetz? | **Entschieden 2026-12-19:** OpenSSL einbinden, gebaut |
| E4 | Schwellen: Ankündigung 2 s, verloren 7 s, Herzschlag 1 s, gelb ab 2,5 s, rot ab 6 s, Sperre hängend ab 5 s. Passt das zu den Hallen-WLANs? | Erst in einer echten Halle messen |
| E5 | Wer darf ernennen, zurücktreten und Sperren lösen (Rollen, R16)? | **Entschieden 2026-12-29:** jeder am jeweiligen Rechner, mit Bestätigung und Eintrag im Netzprotokoll |
| E6 | Verfällt die Turniersperre ohne Verbindung? | **Entschieden 2026-12-29:** nein, nur die Turnierleitung löst sie |
| E7 | Dürfen Arbeitsplätze ohne Kopplungscode werten? | **Entschieden 2026-12-29:** ja, nach einer Freigabe je Rechner am Hauptrechner (16.6) |
| E8 | Digis am Arbeitsplatz gleich mitbauen? | **Entschieden 2026-12-29:** nein, eigene Etappe |

## 14 Gebaut in Stufe 1 (`src/netz`)

| Datei | Inhalt |
|---|---|
| `protokoll.h` | Protokollversion, Zeiten, Rollen, Ankündigungsformat, Kopplungscode, Schlüssel, Rahmenschutz |
| `uhr.h` | Einstellbare monotone Uhr (System, Test) |
| `identitaet.h` | Schlüsselpaar und selbstsigniertes Zertifikat über OpenSSL, Fingerabdruck, geschützte Ablage |
| `rollenautomat.h` | Rollenautomat, Netzübersicht (Auswahlliste) |
| `aenderungsprotokoll.h` | Aufträge, Änderungen, Position, Abzug, Doppelterkennung, Bereichsstände |
| `sperrverwaltung.h` | Turniersperren |
| `ampel.h` | Verbindungsanzeige |
| `ankuendigung.h` | Kanal-Schnittstelle, UDP (Multicast und Broadcast), In-Speicher-Netz für Tests |
| `verbindung.h` | Hauptrechnerdienst, Arbeitsplatzverbindung (`wss://`, Anheften, Kanalbindung, Anmeldung, Herzschlag, Nachholen, Ausgang) |
| `knoten.h` | Ein Rechner: Teilnahme an genau einer Veranstaltung, Rollenwechsel, Schnittstelle für Stufe 2 |

Tests:

- `tst_netzlogik`: Format, HMAC der Ankündigung, Identität (Erzeugen, Rechte 0600, stabiles Laden, kaputte Datei), Rahmenschutz, Rollenautomat, Sperren, Änderungsfolge, Ampel.
- `tst_netzverbindung`: alles über TLS. 1 Hauptrechner + 3 Arbeitsplätze auf localhost, Netzverlust, Wechsel, zwei Veranstaltungen, Konflikt, falscher Code, eine Veranstaltung je Rechner, Adresse von Hand. Dazu: verschlüsselt und angeheftet, falscher Fingerabdruck abgelehnt, Zertifikatswechsel abgelehnt bis zum Vergessen von Hand, gefälschte Ankündigung ohne Code zählt nicht.
- `tst_netzudp`: echte UDP-Ankündigung; überspringt, wenn die Umgebung UDP nicht zulässt.

## 15 Stufe 2a: Finden und Verbinden (gebaut 2026-12-20)

Auftrag des Nutzers: „Ja, anbinden“. Ehrlich abgegrenzt: Der Arbeitsplatz **sieht** die Veranstaltung, bearbeiten kann er sie noch nicht.

| Datei | Inhalt |
|---|---|
| `src/app/netzbetrieb.*` | Kopplung Modell ↔ Netz ohne Oberfläche (eigene Bibliothek): Einstellungen, Bereitstellen, Suchen, Sondieren, Verbinden, Stand senden/übernehmen, Fehlerarten, Status, Protokolldatei |
| `src/app/netzdialoge.*`, `src/app/netzfenster.*` | `NetzAnbindung`: Menü „Netzwerk“, Ampel in der Statusleiste, Nur-Ansicht des Hauptfensters; Fenster Bereitstellen / Suchen / Netzwerkstatus in `netzfenster.*` |
| `src/app/tst_netzbetrieb.cpp` | Zwei/drei Netzbetriebe im Prozess (In-Speicher-Netz + TLS auf localhost) und ein Test über echtes UDP (Port 47930) |
| `src/app/netzselbsttest.cpp` | Selbsttest-Schritt: zwei Hauptfenster im Prozess |
| `src/netz/knoten.*` | einzige Ergänzung: `Knoten::verdichten(stand)` |

Entscheidungen [Entwurf]:

1. **Nutzlast = vollständiger Stand** (`nachJson`, kompakt, `qCompress`) im Bereich `veranstaltung`, nach jeder Änderung (entprellt 400 ms, gleicher Stand wird nicht erneut gesendet). Begründung: In 2a ändert nur der Hauptrechner; ein Abschnitt je Turnier bräuchte Zusammenführungslogik im Kern, die erst mit den Befehlen aus Abschnitt 11.7 kommt. Damit das Protokoll nicht wächst, verdichten Hauptrechner und Arbeitsplatz sofort auf den jüngsten Stand (`Knoten::verdichten`). Ein Arbeitsplatz, der etwas verpasst hat, bekommt beim Nachholen einen Abzug = den jüngsten Stand. Kosten: je Änderung einmal die ganze Veranstaltung gepackt über das Netz.
2. **Amtszeit je Veranstaltung** wird am Hauptrechner gespeichert. Jede neue Bereitstellung bekommt eine höhere Amtszeit, wartende Arbeitsplätze holen dann einen Abzug statt einen alten Stand für aktuell zu halten.
3. **Kopplungscode – seit 2026-12-20 nur noch Option (Vorgabe aus).** Ursprünglich verlangt, jetzt nur noch auf Wunsch (Absatz „Nachtrag“ unten). Mit eingeschalteter Option gilt: Code je Veranstaltung am Hauptrechner in `netz.json` (AppData, Rechte 0600) im Klartext – dieselbe Schutzklasse wie der private TLS-Schlüssel daneben. Begründung: Nach einem Neustart des Hauptrechners verbinden sich alle Arbeitsplätze ohne neue Eingabe wieder. Nicht in der Veranstaltungsdatei, damit Kopien und Sicherungen ihn nicht tragen. Der Arbeitsplatz speichert den Code **nicht** (nur Adresse/Veranstaltung der letzten Kopplung); nach seinem Neustart ist der Code neu einzugeben. „Neuen Kopplungscode …“ am Hauptrechner trennt alle. Risiko in arc42 R3.
4. **Verbinden geht immer direkt** an die Adresse aus Liste, Sondierung oder Verbindungstext (`manuelleAdresse`). So meldet der Hauptrechner einen falschen Code ausdrücklich; über Ankündigungen allein bliebe es stumm.
5. **Fingerabdruck** wird seit 2026-12-20 bei der ersten Verbindung **still angeheftet** (Wert aus Ankündigung bzw. TLS-Zertifikat der Sondierung) und im Netzwerkstatus angezeigt. Vorher wurde er angezeigt und musste bestätigt werden. Ein geänderter angehefteter Fingerabdruck wird abgelehnt; „Alten Fingerabdruck verwerfen …“ ist eine bewusste Handlung mit zweiter Bestätigung.
6. **Adresse von Hand**: Eingabe `adresse[:port]` oder der Verbindungstext `tznetz:1?a=…&p=…&v=…&r=…&fp=…` (Inhalt des QR-Codes). Bei einer bloßen Adresse liest der Arbeitsplatz die Klartext-Herausforderung (Kennung, Rechner, Zertifikat) und fragt dann wie oben.
7. **Konfliktanzeige** zusätzlich aus der Netzübersicht: Kündigt ein zweiter Rechner dieselbe Kennung mit **anderem** Code an (kopierte Datei), zählt das im Netzmodul nicht als Konflikt (unechter HMAC). Status und Netzwerkstatus zeigen es trotzdem mit Erklärung; Auflösung in 2a: dort „Bereitstellung beenden“. Seit 2026-12-30 steht es auch in der Statuszeile, mit dem Namen des anderen, an beiden Hauptrechnern und ihren Arbeitsplätzen; die Ampel ist dort gelb. Angehalten wird nichts: Sonst könnte jeder ohne Code den Betrieb stören. Getestet: `zweiterHauptrechnerMitCodeStehtInDerStatuszeile`.
8. **Arbeitsplatz nur Ansicht**: keine eigene Datei, keine Sicherung, kein Digi-Betrieb (keine Freigaben ohne Turnierfenster); die Kopie im Speicher bleibt aktuell; gewählte Seite bleibt bei Aktualisierungen erhalten. Trennen führt zur Auswahl, damit die Kopie nicht unbemerkt bearbeitbar wird.
9. Netzbetrieb startet erst bei der ersten Netzfunktion (kein UDP-Socket und keine Firewall-Abfrage ohne Netznutzung). Programmschalter: `--netzprotokoll PFAD`, `--netz-datenordner PFAD`, `--netz-port-ankuendigung N`, `--netz-port-dienst N`, `--netz-rechnername NAME`.

**Nachtrag 2026-12-20: von selbst bereitstellen, ohne Kopplungscode.** Nutzervorgabe nach dem ersten Versuch Mac ↔ Windows, wörtlich: „bereitstellung im netzwerk immer“ und „den kopplungscode brauchen wir aktuell nicht das so umständlich auf einer veranstatlung das muss einfach laufen“.

- **Von selbst bereitstellen:** Ist an einem Rechner, der kein Arbeitsplatz ist, eine **gespeicherte** Veranstaltung offen, wird sie ohne Menüaufruf bereitgestellt (`Netzbetrieb::automatischBereitstellen`, Takt in `NetzAnbindung`).
  - Öffnen einer anderen Veranstaltung wechselt die Bereitstellung, Schließen beendet sie.
  - Ungespeicherte Veranstaltungen (Demo, frischer Import) werden nicht bereitgestellt. Die Statusleiste zeigt ruhig „○ nicht im Netz – erst speichern“.
  - Einstellung „Veranstaltungen von selbst im Netz bereitstellen“, Vorgabe an.
  - „Bereitstellung beenden“ von Hand gilt für diese Veranstaltung bis zum erneuten Öffnen bzw. Programmstart.
- **Keine zwei Hauptrechner durch bloßes Öffnen einer Kopie:**
  - Vor dem Start wartet der Rechner etwa 1,5 Ankündigungstakte (≈ 3,5 s) auf Ankündigungen.
  - Kündigt ein anderer Rechner dieselbe Kennung an, stellt er **nicht** bereit, sondern fragt „läuft schon auf ‹Rechner› – als Arbeitsplatz verbinden?“.
  - Bleibt trotzdem ein Konflikt, z. B. bei gleichzeitigem Start: Er ist ohne Code im Netzmodul echt, beide nehmen nichts an. Hört der andere auf, stellt der verbliebene Rechner mit neuer Amtszeit von selbst neu bereit.
  - Genauer seit 2026-12-30: Bei gleicher Amtszeit genügt, dass der andere verstummt. Ist der verbliebene Rechner **abgelöst** (der andere hat die höhere Amtszeit), macht er nur weiter, wenn beide höchstens 60 s auseinander gestartet sind **und** der andere sich verabschiedet hat (§4, `port` 0). Verabschiedet wird nur, wer seit dem Bereitstellen nichts Neues hat. In allen anderen Fällen bleibt der Konflikt, bis jemand hier beendet und neu bereitstellt: Der Verstummte kann ohne Netz mit dem neueren Stand weiterarbeiten, und ein zurückgekehrter alter Hauptrechner verdrängte ihn sonst.
- **Ohne Kopplungscode:**
  - Der Handshake bleibt technisch unverändert. Gerechnet wird mit einem festen Wert aus SHA-256 über die Veranstaltungskennung (`Netzbetrieb::offenerCode`), den jeder Arbeitsplatz selbst bildet. Es gibt keine Eingabe und keine Anzeige.
  - Die Option „Kopplungscode verlangen“ (Vorgabe aus) erhält den bisherigen Ablauf. Der Arbeitsplatz versucht zuerst ohne Code; lehnt der Hauptrechner ab, fragt er nach dem Code.
- **Adresse von Hand:**
  - Eine abgewiesene Verbindung meldet sich sofort (`errorOccurred`), nicht erst nach der Zeitgrenze von 6 s.
  - Die Meldung lautet „Unter ‹Adresse› ist keine Veranstaltung bereitgestellt (Grund)“, mit den häufigsten Ursachen. Vorher kam bei abgewiesener Verbindung keine verständliche Rückmeldung.
  - Während der Prüfung steht im Suchfenster „Prüfe … höchstens 6 Sekunden“.
- **Firewall:** Die Abfrage kommt jetzt beim ersten Öffnen einer gespeicherten Veranstaltung, nicht erst beim Menüaufruf.
- **Sicherheit (ehrlich):**
  - Ohne Code kann **jedes Gerät im selben Netz** mit diesem Programm die Veranstaltung mitlesen, mit Namen, Vereinen und Lizenznummern (DTV-ID, WDSF-ID) der Sportler.
  - Die Verbindung bleibt verschlüsselt (TLS, angehefteter Fingerabdruck), ist aber **nicht zugangsbeschränkt**. Wer im Netz ist, kann außerdem Rollen stören (Ankündigungs-HMAC ohne Geheimnis).
  - Empfehlung: eigenes Turniernetz, oder bei offenem Hallen-WLAN „Kopplungscode verlangen“ einschalten.
  - **Offener Punkt für Stufe 2b:** Sobald Arbeitsplätze bearbeiten dürfen, muss die Zugangsfrage neu entschieden werden. Ohne Geheimnis könnte dann jedes Gerät im Netz Änderungen einspielen. Entschieden mit E7 (16.6): Turniere führt ein Rechner erst nach Freigabe am Hauptrechner.

**Nachtrag 2026-12-20: Netzeinträge in der Startauswahl.** Nutzerauftrag, wörtlich: „auf der startzseite möchte ich dirket alles sehen was ich im netzwerk gefunden habe als anwendung parallel zu den "lokalen" turneiren“.

- **Suche von selbst:** Solange die Startauswahl sichtbar ist, lauscht der Rechner auf Ankündigungen, ohne selbst bereitzustellen (`NetzAnbindung::pruefeNetzsuche`, Takt 500 ms).
- **Darstellung:** Die Funde stehen in derselben Tabelle unter den lokalen Einträgen (`AuswahlSeite::setzeNetzeintraege`, Struktur `AuswahlNetzeintrag`; die Seite kennt kein Netzmodul). Sie sind blau, mit „⇄“ und „Im Netz · Hauptrechner ‹Name›“ und zeigen den Stand. Sie verschwinden mit der Ablaufzeit der Netzübersicht.
- **Bedienung:** Öffnen (Doppelklick, Enter, Knopf) verbindet als Arbeitsplatz, auf demselben Weg wie das Suchfenster. Umbenennen, Duplizieren und Papierkorb sind gesperrt.
- **Gleiche Kennung lokal:** Der lokale Eintrag zeigt „läuft auf ‹Rechner›“ (`Veranstaltungseintrag::kennung`). Öffnen folgt der bestehenden Regel: nicht selbst bereitstellen, Verbinden anbieten.
- **UDP-Port nicht belegbar:** ruhiger Hinweis unter der Liste.
- **Aus** unter `--selbsttest` und mit `TANZTURNIER_KEIN_NETZ=1`.
- **Folge:** Die Firewall-Abfrage kommt jetzt beim Programmstart.

Bekannte Lücken von 2a: Stand je Arbeitsplatz zeigt der Hauptrechner nicht (gibt `HauptrechnerDienst` nicht heraus); kein „Hauptrechner werden …“ (Plan: Abschnitt 16); Handprüfung zwischen zwei echten Rechnern steht aus (`docs/mehrplatz-erprobung.md`).

---

## 16 Stufe 2b, Rest: Turnier am Arbeitsplatz führen [gebaut 2026-12-29], Hauptrechnerwechsel [Entwurf]

Auftrag: Drei Protokollteams in drei Sälen führen gleichzeitig je ein Turnier derselben Veranstaltung (Großturnier-Szenario S12). Fällt der Hauptrechner aus, übernimmt ein Arbeitsplatz (S5 b). Etappe 1 und 2 sind gebaut, Etappe 3 ist nicht beauftragt. 16.2 und 16.3 sind der freigegebene Plan; wie er umgesetzt ist, steht in 16.7.

### 16.1 Ausgangslage (vor dem Bau)

| Baustein | Stand |
|---|---|
| Sperre `turnier:<id>`, Auftrag mit ganzem Turnier, Prüfung am Hauptrechner, Sicherung bei Ablehnung | gebaut und getestet (`Netzbetrieb`, `tst_netzbetrieb`), von Turnierseite und Startliste benutzt |
| Turnierfenster fordert die Sperre an, zeigt „Nur Ansicht“ und „Bearbeiten übernehmen“, gibt beim Schließen frei | gebaut, bisher nur am Hauptrechner erreichbar |
| Turnierfenster am Arbeitsplatz | gesperrt: `Hauptfenster::oeffneTurnierfenster` bricht bei `m_nurAnsicht` ab, `netzselbsttest.cpp` prüft das so |
| Eingaben am Arbeitsplatz | `Hauptfenster::bearbeitet` lässt sie nur zu, wenn die offene **Seite** gehalten wird. Eine Eingabe aus einem Turnierfenster würde heute zurückgesetzt |
| Eingehender Netzstand am Arbeitsplatz | `uebernehmeNetzstand` schützt nur die gehaltene Seite, sonst wird das ganze Modell ersetzt |
| Weiterarbeiten ohne Netz | die Sperre verfällt nach 30 s (`sperreVerfaelltAbMs`), der Ausgang liegt nur im Speicher |
| Ernennen und Zurücktreten | im Netzmodul gebaut und getestet (`Knoten::ernennen`, `zuruecktreten`), `Netzbetrieb` und Oberfläche kennen beides nicht |

Das Aufheben des Abbruchs in `oeffneTurnierfenster` allein genügt also nicht: Das Fenster ginge auf, und die Eingaben gingen verloren.

### 16.2 Etappe 1: Turnier sperren und am Arbeitsplatz bearbeiten

1. **Öffnen**: Das Turnierfenster öffnet am Arbeitsplatz auf denselben Wegen wie am Hauptrechner und fordert `turnier:<id>` an. Ist das Turnier frei, wird es bearbeitbar. Hält es ein anderer, öffnet es als „Nur Ansicht“ mit dem Rechnernamen und folgt dessen Stand. Bis die Antwort da ist, nimmt es keine Eingabe an.
2. **Mehrere Fenster**: Ein Arbeitsplatz kann mehrere Turniere zugleich halten, je Fenster eine Sperre. Turnierseite und Fenster desselben Turniers am selben Rechner teilen sich die Sperre; sie fällt erst, wenn beide zu sind.
3. **Eingaben**: `bearbeitet()` entscheidet je Turnier statt je Seite. Erlaubt ist, was über Seite oder Fenster gehalten wird; alles andere wird wie bisher zurückgesetzt. Gesendet wird über den vorhandenen Weg (`turnierBearbeitet`, ganzes Turnier, 300 ms gebündelt).
4. **Eingehender Stand**: `uebernehmeNetzstand` behält die gehaltenen Turniere und ersetzt den Rest. Das bearbeitete Fenster wird nicht neu aufgebaut, sonst springt beim Erfassen der Cursor. Fenster fremder Turniere laden nach.
5. **Was das Turnier verlässt**: Ein Auftrag trägt nur das eine Turnier. Kombinieren und Lösen, neue Wertungsrichter und einheitliche Startnummern sind am Arbeitsplatz schon abgefangen. „Paar nachmelden …“ im Reiter „Check-in“ des Turnierfensters ist es **nicht**: `AblaufSeite::nachmeldeDialog` legt einen neuen Starter in der zentralen Liste an, der beim Hauptrechner nie ankäme. Am Arbeitsplatz muss der Knopf den Buchungsweg des Check-ins nehmen (§5.3). Alle übrigen Schreibzugriffe des Turnierfensters werden vor dem Bau auf denselben Fall durchgesehen.
6. **Sicherung vor dem Ersetzen einer Runde**: Am Arbeitsplatz gibt es keine Datei. Die Sicherung legt der Hauptrechner an, bevor er einen Auftrag übernimmt, der eine gewertete Runde entfernt.
7. **Digis (E2)**: Tablets sprechen mit dem Rechner, an dem ihr Turnier offen ist. Dazu braucht der Arbeitsplatz eine eigene Ablage im Datenordner, die PINs des Turniers und das Digi-Protokoll. Wechselt das Turnier den Rechner, müssen die Tablets neu gekoppelt werden; das steht dann im Fenster.
8. **Beim Hauptrechner** bleibt, was die ganze Veranstaltung betrifft: Speichern, ESV und WDSF, zentrale Starterliste, Kombinieren.

### 16.3 Etappe 2: Verhalten bei Verbindungsverlust

| Lage | Verhalten |
|---|---|
| Verbindung weg, Turnier gehalten | Das Team wertet weiter (V10). Das Fenster zeigt „Ohne Verbindung, n Änderungen nicht übertragen“ |
| Verbindung weg, Turnier nicht gehalten | Nur Ansicht. „Bearbeiten übernehmen“ wartet auf die Verbindung |
| Verbindung kommt zurück | Der Arbeitsplatz meldet sich an und sendet den letzten Stand des Turniers. Niemand muss etwas tun |
| Arbeitsplatz stürzt ohne Netz ab | Der gehaltene Turnierstand liegt bei jeder Eingabe auf der Platte (Datenordner) und wird nach dem Neustart gesendet oder, falls das Turnier inzwischen weitergeführt wurde, in die Prüfliste gestellt |
| Turnierleitung braucht das Turnier an einem anderen Rechner | „Bearbeitung freigeben …“ am Hauptrechner, mit Warnung und Rechnername. Was der getrennte Rechner danach nachliefert, geht in die Prüfliste (§7.2) und überschreibt nichts |
| Hauptrechner startet neu | Die Halter fordern ihre Sperren erneut an und senden. Bis dahin hält er die Sperren aus dem letzten Lauf als hängend zurück, damit niemand schneller ist |

Der Verfall der **Turniersperre** nach 30 s entfällt nach diesem Vorschlag, denn er widerspricht V9 und V10: Nach einem Ausfall von einer Minute könnte sonst ein anderer das Turnier nehmen, und die Wertungen des getrennten Teams landeten in der Prüfliste. Für Stammdaten, Flächen und Turnierliste bleibt es bei 30 s.

### 16.4 Etappe 3: „Hauptrechner werden …“

1. **Menü** „Netzwerk → Hauptrechner werden …“, nur am Arbeitsplatz. Der Dialog nennt den bisherigen Hauptrechner, den Zeitpunkt des letzten empfangenen Stands und die Folgen. Ist der alte noch erreichbar, ist eine zweite, ausdrückliche Bestätigung nötig (V3: nur von Hand, nie von selbst).
2. **Ablauf** in `Netzbetrieb`: ernennen, Amtszeit sichern, den Stand als eigene Datei im Veranstaltungsordner speichern, Modus umschalten, Nur-Ansicht beenden. Offene Turnierfenster und Sperren bleiben. Schlägt das Speichern fehl, findet kein Wechsel statt.
3. **Die anderen** folgen von selbst (V4), wenn sie die Ankündigung empfangen. Wer per Adresse verbunden ist oder in einem Netz ohne UDP-Rundruf steht, bekommt die Meldung, wohin er sich verbinden muss.
4. **Der alte Hauptrechner kommt zurück**: Er nimmt nichts an und bietet an, sich als Arbeitsplatz zu verbinden. Hat er abgetrennt weitergearbeitet, werden seine abweichenden Stände vor dem Abzug gesichert und in der Prüfliste angezeigt. Die Übernahmeliste des Netzmoduls hilft dabei nicht, sie nennt nur Nummern (§7.2).
5. **Verlust**: Was der alte Hauptrechner in den letzten Sekunden vor dem Ausfall noch nicht verteilt hatte, fehlt am neuen. Der Dialog sagt das.

### 16.5 Nachweis

- `4-netz.feature`, „Drei Protokollteams führen gleichzeitig je ein Turnier“: drei Arbeitsplätze, jeder führt ein eigenes Turnier von der Auslosung bis zum Ergebnis, sieht die anderen und kann sie nicht ändern; am Ende steht alles in der Datei des Hauptrechners. Die Schritte fehlen noch in `steps/schritte.py`. `@offen` fällt erst, wenn das Szenario besteht.
- `3-rechnerausfall.feature`, „Ein anderer Rechner übernimmt als Hauptrechner“: Auch hier fehlen die Schritte. Der Prüfstand gibt jedem Prozess ein eigenes `Speichernetz`; für das Folgen von selbst braucht er einen gemeinsamen Ankündigungsweg.
- Neue Szenarien zu 16.3: Kabel zwei Minuten gezogen und weitergewertet; Absturz ohne Netz; Sperre von Hand gelöst, während der andere wertet.
- `netzselbsttest.cpp`: Die Prüfung „Turnierfenster am Arbeitsplatz gesperrt“ wird durch Öffnen, Halten und Ankommen am Hauptrechner ersetzt.
- `messungGrosseVeranstaltung` mit drei gleichzeitig schreibenden Arbeitsplätzen, weil der Hauptrechner je Auftrag speichert und verteilt.
- Danach die Prüfer für Netzstörungen, Protokollführung, Tablets und Datenschutz, dazu die Handprüfung mit echten Rechnern (`docs/mehrplatz-erprobung.md`). Hilfe und Drehbuch werden mit jeder Etappe nachgeführt.

Etappe 1 geht nicht allein an Anwender: Ohne Etappe 2 kostet ein Netzausfall mitten in der Wertung im schlechtesten Fall die Eingaben. Etappe 3 ist davon unabhängig und kann später folgen.

### 16.6 Entschieden vor dem Bau (2026-12-29, jeweils wie vorgeschlagen)

| Nr | Frage | Vorschlag |
|---|---|---|
| E6 | Verfällt die Turniersperre nach 30 s ohne Verbindung (heute), oder löst sie nur die Turnierleitung? | Nur die Turnierleitung, wie V9 |
| E7 | Dürfen Arbeitsplätze ohne Kopplungscode werten? Heute kommt jedes Gerät im Netz mit diesem Programm hinein und könnte dann Wertungen ändern (Abschnitt 15, „Offener Punkt für Stufe 2b“). | Mitlesen und Check-in wie heute. Beim ersten Turnierfenster eines Rechners fragt der Hauptrechner einmal „‹Rechner› darf Turniere führen?“ und merkt es sich für die Veranstaltung |
| E5 | Wer darf ernennen und Sperren lösen? Rollen gibt es im Programm nicht. | Jeder am jeweiligen Rechner, mit Bestätigung und Eintrag im Netzprotokoll |
| E8 | Digis am Arbeitsplatz schon in Etappe 1 oder danach? | Danach als eigene Etappe. Bis dahin werten Teams am Arbeitsplatz von Papier, digital gewertete Turniere bleiben am Hauptrechner |

### 16.7 Umsetzung der Etappen 1 und 2

- **Öffnen und Halten**: `Hauptfenster::oeffneTurnierfenster` öffnet auch am Arbeitsplatz. Nur eine Kopie ohne Teilnahme (Verbindung getrennt oder abgelehnt) bleibt gesperrt, denn dort gälte der Rechner als Einzelplatz.
- **Eingehender Stand**: `uebernehmeNetzstand` mischt über `mitEmpfangenemKopf` die hier geführten Turniere hinein und baut deren Fenster nicht neu. Ein nur angefragtes Turnier zeigt weiter den Hauptrechner. Solange ein modaler Dialog aus einem Turnierfenster offen ist, wartet die Übernahme (`Netzbetrieb::setzeAufschub`, `zeigeEmpfangenes`), weil der Dialog mit dem alten Turnier arbeitet. Das gilt auch, wenn die Sperre währenddessen verloren geht; was der Dialog dann noch einträgt, kommt in die Prüfliste. Eigene bestätigte Eingaben stehen auch im empfangenen Stand, und beim Übernehmen gilt immer der Stand des Hauptrechners: Sonst überschriebe ein wieder geöffnetes Turnier ihn mit einem alten. Am Hauptrechner lädt `uebernehmeTurnier` nur die Ansichten des betroffenen Turniers nach.
- **Freigabe (E7)**: `HauptrechnerDienst::setzeFreigabepruefung` entscheidet je Rechner vor der ersten Turniersperre. Bei „offen“ bekommt der Arbeitsplatz `sperreFragt` und wartet. „Ja“ steht je Veranstaltung in `netz.json`, „Nein“ gilt bis zum Ende der Bereitstellung. Mit Kopplungscode entfällt die Frage. Die Rechnerkennung nennt der Rechner selbst: Das schützt vor Versehen, nicht vor einem Angreifer im Hallennetz. Dafür ist der Kopplungscode da.
- **An der Freigabe vorbei**: Ganze Stände (`veranstaltung`, `stand:kopf`) nimmt der Hauptrechner von keinem Arbeitsplatz an, ebenso wenig anders geschriebene Turnierbereiche. Ein Turnier mit Runden löscht nur ein freigegebener Rechner. Turnierliste, Stammdaten und Flächen gehen sonst weiter ohne Freigabe, und ohne Kopplungscode kann ein verändertes Programm eine fremde Rechnerkennung angeben: Die Kennungen stehen in der Sperrliste, die alle Verbundenen erhalten.
- **Stand auf der Platte**: `laufend/<Veranstaltung>-<Turnier>.json` im Datenordner, nur für den angemeldeten Benutzer lesbar, geschrieben vor jedem Senden, gelöscht mit der Bestätigung. Nach einem Neustart fordert der Arbeitsplatz mit dem Verbinden die Sperre an (Halter „wiederaufnahme“). Ist die Datei nicht lesbar, kommt sie unverändert in die Prüfliste. Entspricht der Stand am Hauptrechner einem, auf dem die Datei aufsetzt, geht sie hinaus, sonst in die Prüfliste. Seit 2026-12-31 bleibt die Datei auch beim gewöhnlichen Trennen oder Beenden ohne Verbindung liegen; vorher stand schlechter da, wer das Programm ordentlich schloss. Ein offenes Turnierfenster führt das Turnier nach dem Verbinden wieder.
- **Stammdaten, Flächen, Turnierliste**: ebenso als `laufend/<Veranstaltung>-kopf-<Bereich>.json`. Nach einem Absturz kommen sie nicht von selbst hinaus, sondern mit einer Meldung in die Prüfliste, denn die Bereiche fasst inzwischen vielleicht ein anderer Rechner an. Steht die Änderung schon am Hauptrechner, wird die Datei still gelöscht.
- **Buchen und Startnummern bei Rot**: `kannBuchen()` richtet sich nach der Ampel, nicht nach der Anmeldung. Ein gezogenes Kabel merkt TCP erst nach Minuten; so lange fehlte der Hinweis im Turnierfenster, und Nachmeldungen bekamen Startnummern.
- **Nachmelden im Turnierfenster**: Der neue Starter reist mit dem Turnier-Auftrag (`starter`), mit einer ID aus einem eigenen Bereich. Das weicht vom Plan (16.2 Nr. 5, Buchungsweg) ab, denn der Check-in-Weg lehnt Nachmeldungen für gehaltene Turniere ab. Gelten Startnummern für mehrere Turniere, geht es nur mit Verbindung, und der Hauptrechner lehnt eine inzwischen vergebene Nummer ab.
- **Aktive und Startende eines Teams** (2026-12-31): Sie stehen am Starter, nicht am Turnier. Was „Aufstellungen …“ am Arbeitsplatz daran ändert, reist in derselben Liste `starter`, mit dem Feld `aktivenAenderung` (`frueher`, `jetzt`, `neu` je Person, `startende`, `vorher`). Der Hauptrechner trägt nur diese Änderung ein (`uebernimmTeamaenderung`), nicht den ganzen Starter, und meldet, was nicht geht. Ist jemand dort inzwischen entfernt oder anders berichtigt, legt er die Person nicht noch einmal an; eine dort geänderte Auswahl der Startenden bleibt (Vergleich mit `vorher`). Danach sendet er den Kopf in jedem Fall. Daran prüft der Arbeitsplatz, ob seine Änderung eingetragen ist (`teamaenderungWirkt`); sonst kommt sie in die Prüfliste, und er meldet es. Bis dahin bleibt auch der laufende Stand auf der Platte. Bis sein Kopf mit der Änderung zurück ist, legt `mitEmpfangenemKopf` sie über den empfangenen Stand. Stand auf der Platte und Prüfliste enthalten sie ebenso. Ein Hauptrechner mit älterem Programmstand übergeht das Feld.
- **Digis**: Turniere mit freigegebenen PINs oder Bögen hält der Hauptrechner selbst (Halter „digi“).
- **Sicherung**: Fallen durch einen Auftrag gewertete Runden weg, sichert der Hauptrechner vorher (R13).
- **Neustart des Hauptrechners**: Sein Protokoll zählt wieder ab 0. Kommt ein Auftrag aus der Zeit davor, zählt statt des erwarteten Bereichsstands die Prüfsumme des Turniers, von dem er ausgeht (`pruefeAuftrag`).
- **Nachweis**: sieben Szenarien in `4-netz.feature`, neue Fälle in `tst_netzbetrieb` und `tst_netzlogik`, Selbsttest „Turnierfenster am Arbeitsplatz führt das Turnier“.

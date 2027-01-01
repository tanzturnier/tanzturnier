# Fehlerberichte und Fernhilfe

Kommt ein Problem beim Turnier vor, sitzt meist niemand mit Computerkenntnissen am Rechner. Das Programm sammelt deshalb selbst, was für die Fehlersuche gebraucht wird, und schickt es verschlüsselt an den Hersteller. Entscheidung und Begründung: ADR-36 in `architektur/arc42.md`.

## Was die Leute vor Ort tun

| Lage | Vorgehen |
|---|---|
| Etwas geht nicht | „Hilfe → Problem melden …“ oder Strg+F1 (Windows, Linux; auch bei offenem Dialog, auf dem Mac geht dann der Menüpunkt), einen Satz schreiben, „Senden“, Nummer am Telefon durchgeben, zum Beispiel `KMT-427` |
| Ein Digi hat keine Verbindung | Turnierfenster, „Digis einrichten …“ → „Verbindung prüfen …“: Fehler stehen oben, darunter jeweils, was zu tun ist |
| Programm ist abgestürzt | Neu starten. Der Bericht geht von selbst hinaus, das Programm nennt die Nummer |
| Kein Internet in der Halle | „Senden“ geht trotzdem, der Bericht wartet auf dem Rechner und geht später hinaus. Eilt es: „Als Datei speichern …“ auf einen USB-Stick und per Handy schicken |
| Jemand soll auf den Bildschirm sehen | „Hilfe → Fernwartung …“ |

## Einrichten (einmalig)

Der Schlüssel liegt seit der Einrichtung in `src/diagnose/berichtschluessel.txt`; nötig ist dieser Abschnitt nur noch für einen Schlüsselwechsel oder einen eigenen Empfänger. Ohne diese Schritte sendet kein Programm etwas. „Problem melden“ bietet dann nur das Speichern als Datei an, unverschlüsselt.

1. Bauen und den Schlüssel anlegen: `cmake --build build/… --target berichtleser`, dann `build/…/src/diagnose/berichtleser --schluessel-anlegen`.
   - Der private Schlüssel liegt danach in `~/.config/tanzturnier/berichte.schluessel`. Eine Kopie gehört in den Passwortspeicher: Ohne ihn ist kein Bericht lesbar.
   - Der öffentliche steht in `src/diagnose/berichtschluessel.txt`. Diese Datei einchecken; ab dem nächsten Bau senden die Programme.
   - Der Befehl gibt die Prüfsumme des Serverzugangs aus, sie wird in Schritt 2 gebraucht.
2. Der Empfänger gehört zum Repository `webseite` und läuft unter https://error.tanzturnier.app. Einrichten wie in der README dort beschrieben, unter anderem mit diesen Secrets:
   - `TANZTURNIER_BERICHTE_ZUGANG_SHA256`: die Prüfsumme aus Schritt 1
   - `TANZTURNIER_BERICHTE_MAIL_AN`: Adresse für die Nachricht bei jedem neuen Bericht
3. Prüfen: `berichtleser --probe` schickt einen Probebericht und nennt die Nummer, `berichtleser --holen <Nummer>` holt ihn wieder. Kommt 403 oder 405 zurück, sperrt der Webserver oder dessen Firewall `PUT`.

Grenzen, Aufräumen und die Prüfung auf dem eigenen Rechner stehen in der README von `webseite`.

## Berichte lesen

| Befehl | Wirkung |
|---|---|
| `berichtleser --liste` | Berichte auf dem Server, neueste zuerst |
| `berichtleser --holen KMT-427` | holen, entschlüsseln und nach `berichte/KMT-427/` entpacken |
| `berichtleser datei.tzbericht` | dasselbe für eine Datei vom USB-Stick |

| Datei im Bericht | Inhalt |
|---|---|
| `problem.txt` | Beschreibung, Name und Telefon, soweit angegeben |
| `verbindung.txt` | Befunde der Verbindungsprüfung, Rechner im Mehrplatzbetrieb |
| `system.json`, `digis.json`, `veranstaltung-kurz.json` | Rechner, Drucker, Netze; Digis mit Akku und WLAN; Turniere mit Rundenzahl |
| `bild-1.png` … | alle Fenster des Programms beim Öffnen von „Problem melden“, nicht der übrige Bildschirm |
| `laeufe/<Zeit>/programm.log` | Programmablauf: Fenster, Knöpfe, Menüs, Meldungen, Öffnen, Speichern, Drucken |
| `laeufe/<Zeit>/netz.log`, `digis.log`, `digi-geraete.log` | Mehrplatzbetrieb; Verbindungen der Digis; was die Digis selbst aufgezeichnet haben |
| `laeufe/<Zeit>/absturz.txt`, `haenger.txt`, `absturz.dmp`, `system.ips` | Aufrufstapel; `.dmp` nur unter Windows, `system.ips` der Bericht von macOS |
| `laeufe/<Zeit>/windows-eintrag.txt` | nur Windows, nur ohne Aufrufstapel: fehlerhaftes Modul, Ausnahmecode und Stelle aus dem Windows-Protokoll |
| `laeufe/<Zeit>/waechter.log`, `beschreibung.txt` | was der Wächter gesehen hat, unter Windows mit dem Endcode des Programms |
| `rechner/<Name>/…` | dasselbe von jedem verbundenen Rechner |
| `digiprotokoll-kurz.jsonl` | Protokoll der digitalen Wertung ohne Namen, Wertungen und Unterschriften |
| `veranstaltung.json`, `.digiprotokoll` | nur mit ausdrücklichem Haken |

### Stapel auflösen

Die Pakete enthalten keine Zeilennummern. Jeder Lauf von `paket.yml` legt sie als Artefakt `symbole-…` ab, 90 Tage lang. Wer eine Version länger einsetzt, sichert deren Symbole selbst.

- Linux und Mac: `werkzeuge/stapel-aufloesen.sh absturz.txt <Symbole>`, den Mac-Stapel nur auf einem Mac.
- Windows: `absturz.dmp` mit Visual Studio oder WinDbg öffnen, der Ordner mit `tanzturnier.pdb` und `tanzturnier.exe` als Symbolpfad.

### Bericht „ohne Absturzmeldung“ (Windows)

Manche Abbrüche umgehen den Absturzfang, dann fehlen `absturz.txt` und `absturz.dmp`. Der Endcode zeigt, wo zu suchen ist:

| Endcode | Bedeutung |
|---|---|
| `0x00000001` | meist von außen beendet, etwa im Task-Manager |
| `0xFFFFFFFF` | meist von einem Skript oder anderen Programm beendet (`Stop-Process`, `Process.Kill`) |
| `0xC000027B` | Fehler in der WinUI-Oberfläche |
| `0xC0000374` | Speicherverwaltung beschädigt |
| `0xC0000409`, `0xC0000602` | Sofortabbruch durch eine Bibliothek oder Stapelprüfung |

Bei einem Fehlercode des Systems wartet der Wächter bis zu acht Sekunden auf den Eintrag „Application Error“ im Windows-Protokoll „Anwendung“ und legt ihn als `windows-eintrag.txt` bei. Steht in `waechter.log` „kein Eintrag im Windows-Protokoll“, ist womöglich die Windows-Fehlerberichterstattung abgeschaltet.

## Was das Programm aufzeichnet

- Der Flugschreiber läuft immer, außer bei Prüfläufen wie `--selbsttest` (Ausnahme: Abbruch beim Start, siehe unten). Die Bedienprobe `--video-bedienen` zählt nicht dazu: Sie zeichnet auf und meldet Abstürze, mit `werkzeuge/video-bedienen.py` in den Ordner `Benutzer` der Probe. Ordner: `diagnose` in den lokalen Programmdaten des Benutzers, je Programmlauf ein Unterordner. Alte Läufe und zu lange Protokolle räumt er selbst weg.
- Eingetippte Texte zeichnet er nicht auf. PINs, Kopplungscodes, Kennwörter und Tokens filtert er heraus.
- Ein zweiter Prozess ohne Fenster (`--waechter`) beobachtet das Programm. Er berichtet, wenn es abstürzt, beendet wird oder 20 Sekunden lang nicht reagiert. Gezählt wird nur Zeit, in der das Programm überhaupt lief: Ein Nebenfaden zählt in `puls.dat` im Ordner des Laufs hoch. Steht auch er, hat das System das Programm angehalten oder gedrosselt; das ist kein Hänger, `waechter.log` vermerkt nur „stand … ganz still“. Nach einem Stromausfall gibt es keinen Bericht, nur einen Vermerk im nächsten Protokoll.
- Ein überlasteter Rechner ist ebenfalls kein Hänger: Fehlten dem Wächter selbst mindestens 10 Sekunden (Uhrzeit seit dem letzten Lebenszeichen minus gezählte Takte) und läuft das Programm danach weiter, steht nur „Rechner überlastet“ in `waechter.log`, höchstens 20-mal je Lauf; danach hält er in diesem Lauf keinen Stapel mehr fest. Hängt das Programm 300 Sekunden oder wird es währenddessen beendet, geht der Bericht trotzdem hinaus. Die gemessenen Zeiten stehen immer dabei. Ein echter kurzer Hänger auf einem überlasteten Rechner bleibt so ohne Bericht. Anlass: Bericht WZA-570 aus einer virtuellen Maschine. **Unter Windows noch nicht geprüft.**
- Auf dem Mac meldet sich das Programm von App Nap ab, der Drosselung von Programmen im Hintergrund: Zeitgeber kämen sonst Sekunden zu spät, und Digis hielten den Rechner nach fünf Sekunden für tot. Der Rechner darf weiter in den Ruhezustand gehen. **Auf dem Mac noch nicht geprüft**; nachsehen lässt es sich in der Aktivitätsanzeige, Reiter „Energie“, Spalte „App Nap“. Anlass waren die Berichte TXT-244 und SRC-545 vom 2026-12-30.
- Der erste Zugriff auf den Veranstaltungsordner läuft beim Start in einem Nebenfaden (`ordner::warteAufZugriff`), nach einer Sekunde mit Hinweisfenster. Fragt macOS nach dem Zugriff auf „Dokumente“ oder antwortet ein Netzlaufwerk nicht, wartet das Programm, ohne als Hänger zu gelten; das Protokoll vermerkt beides. Anlass: Bericht CGC-303. **Auf dem Mac noch nicht geprüft.**
- Bricht Qt schon beim Start ab, bevor der Wächter läuft (etwa weil ein Plattform-Plugin fehlt), startet das Programm ihn im letzten Moment. Das gilt auch für Prüfläufe wie `--selbsttest`. Unter Windows zeigt Qt vorher ein Fenster mit der Fehlermeldung, der Bericht geht erst nach „OK“ hinaus (**unter Windows noch nicht geprüft**). `programm.log` nennt dann den Grund, die Schalter des Aufrufs und `QT_QPA_PLATFORM`. Nicht erfasst: Speicherfehler während des Qt-Starts und fehlende Bibliotheken, ohne die das Programm gar nicht erst anläuft. `--help` und `--version` antworten vor dem Qt-Start und lösen deshalb auch ohne Bildschirm keinen Bericht aus (Anlass: EXX-696 und FZS-749).
- Die Digi-App und die Wertungsseite im Browser führen ein eigenes kleines Protokoll und geben es ab, sobald sie wieder verbunden sind. Der Turnierrechner legt es in `digi-geraete.log`.
- „Problem melden“ fragt alle verbundenen Rechner nach ihren Protokollen und wartet höchstens acht Sekunden. Jeder Rechner verschließt seine Antwort selbst; der Rechner, der fragt, kann sie nicht lesen.

## Datenschutz

- Berichte sind mit dem öffentlichen Schlüssel verschlossen (X25519, HKDF-SHA-256, AES-256-GCM). Im Klartext stehen nur Nummer, Kennung, Art, Uhrzeit, Programmversion und Betriebssystem. Der Server sieht zusätzlich die IP-Adresse des Absenders. Die Protokolle auf dem Rechner selbst liegen unverschlüsselt im Benutzerkonto.
- Ein Bericht kann Namen enthalten: in Bildern, Dateinamen, Fenstertiteln und in der Beschreibung. Auf Bildern sind PINs, Kopplungscodes, der Lizenzschlüssel und die Adressen der Video-Fernsteuerung geschwärzt.
- Die Datei `.digi` mit den PINs wird nie mitgeschickt.
- `absturz.dmp` (Windows) enthält nur die Aufrufkette, der übrige Inhalt des Stapels ist genullt. `windows-eintrag.txt` enthält keine Pfade, also auch keinen Benutzernamen. `system.ips` (Mac) ist der Absturzbericht von macOS und wird unverändert mitgeschickt.
- Absturzberichte gehen ohne Rückfrage hinaus. Abschalten: „Hilfe → Absturzberichte automatisch senden“, je Rechner; auch noch wartende Absturzberichte werden dann gelöscht. Höchstens zehn am Tag, Hänger mitgezählt. „Problem melden“ sendet immer erst auf Knopfdruck.
- Der Server löscht nach 90 Tagen. Zur Begrenzung der Menge je Absender merkt er sich einen Tag lang einen Prüfwert der IP-Adresse, der sich ohne das Geheimnis aus `konfig.php` nicht zurückrechnen lässt.
- Die Datenschutzseite (`webseite`, `download/datenschutz.html`) beschreibt die Berichte. Ändert sich ihr Inhalt, gehört das auch dorthin.

## Fernwartung

Eigene Fernwartung ist nicht eingebaut. Sie bräuchte einen Vermittlungsserver und wäre ein lohnendes Angriffsziel; fertige Programme können das besser. „Hilfe → Fernwartung …“ öffnet, was installiert ist (RustDesk, TeamViewer, AnyDesk, unter Windows die Remotehilfe), und erklärt, was am Telefon durchzugeben ist.

Vor der Veranstaltung, solange noch jemand mit Kenntnissen da ist:

1. Auf dem Hauptrechner und möglichst jedem Arbeitsplatz dasselbe Programm installieren, zum Beispiel RustDesk.
2. Eine Verbindung von außen ausprobieren. Auf dem Mac verlangt das Fernwartungsprogramm Freigaben für Bildschirmaufnahme und Bedienungshilfen; ohne sie ist das Bild leer.
3. Prüfen, ob der Hauptrechner in der Halle Internet hat. Sonst einen Handy-Hotspot einplanen und die Digis im Turnier-WLAN lassen.
4. „Problem melden“ einmal auslösen und nachsehen, ob der Bericht ankommt.
5. Die Telefonnummer für den Notfall an den Rechner kleben.

Kein dauerhaftes Kennwort vergeben: Der Zugang soll nur bestehen, solange jemand am Rechner das Programm offen hat.

## Umgebungsvariablen

| Variable | Wirkung |
|---|---|
| `TANZTURNIER_DIAGNOSE` | Ordner statt der Programmdaten |
| `TANZTURNIER_BERICHT_URL` | anderer Empfänger, auch für `berichtleser` |
| `TANZTURNIER_KEIN_NETZ=1` | nichts senden |
| `TANZTURNIER_HAENGER_S` | Sekunden bis zum Hänger-Bericht |
| `TANZTURNIER_UEBERLAST_S` | Sekunden, die dem Wächter fehlen müssen, damit der Rechner als überlastet gilt; sonst die Hälfte davon |
| `TANZTURNIER_BERICHT_ABLAGE`, `TANZTURNIER_SCHLUESSELDATEI` | nur `berichtleser`: Ordner des privaten Schlüssels, Datei des öffentlichen |

## Prüfung

- `tst_diagnose`: Protokoll, Filter, Verschlüsselung, Versand, Verbindungsbefunde, Wächter mit echten Prozessen (Absturz, Abbruch beim Start, auch mit zerstörter Speicherverwaltung beim Beenden, Hänger, angehaltener Prozess, überlasteter Rechner, Beenden von außen)
- `tst_aufruf`: `--help` und `--version` ohne Bildschirm, ohne Bericht
- `tst_netzverbindung`, `tst_digiverbindungen`, `ZentraleTest` (Android), `ZentraleTests` (iOS): Protokolle über das Netz
- Selbsttest, Teil `diagnose` (`TANZTURNIER_SELBSTTEST_TEIL=diagnose`): Oberfläche, Schwärzung, Inhalt eines Berichts
- `berichte-pruefen.sh` in `webseite`: Server und Leser

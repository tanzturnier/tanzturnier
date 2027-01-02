# Updates und Download-Server

| Adresse | Zweck |
|---|---|
| `https://tanzturnier.app` | Webseite, zurzeit nur das Logo |
| `https://download.tanzturnier.app` | Seite zum Weitergeben, zeigt je System die aktuelle Version |
| `https://download.tanzturnier.app/<ordner>/aktuell.json` | Verzeichnis für das Programm, unterschrieben |
| `https://download.tanzturnier.app/<ordner>/<version>.json` | dasselbe je Version, bleibt liegen: Damit holt ein Rechner auch eine ältere Version (siehe „Hauptrechner gibt die Version vor“) |

Der Inhalt beider Seiten liegt im Repository [webseite](https://github.com/tanzturnier/webseite) und wird von dort hochgeladen.

Beides liegt auf `srv01.rudolphmedia.de` (Plesk, eigenes Abonnement `tanzturnier.app`). Zertifikate von Let's Encrypt, je eines für `tanzturnier.app` mit `www` und für `download.tanzturnier.app`.

## Ordner

| Ordner | Inhalt | Stand |
|---|---|---|
| `mac` | DMG für Apple-Chip | [gebaut] |
| `mac-intel` | DMG für Intel | kein Bau; der Ordner entsteht beim ersten Hochladen |
| `windows-x64`, `windows-arm64` | Installer | [gebaut], x64 in der CI; `windows-arm64` nur von Hand (`erstbau.ps1`) |
| `linux-deb` | `.deb` für x86-64 (Debian 13, Ubuntu 26.04) | [gebaut] |
| `linux-rpm` | `.rpm` für x86-64 (Fedora, openSUSE) | [gebaut 2026-12-26] |
| `linux-appimage` | AppImage für x86-64 | [gebaut 2026-12-26] |
| `android` | Digi-App als APK | `mobil/android/paket.sh` (`docs/digi-app.md`) |
| `ios` | Digi-App | nicht über diesen Server, sondern über TestFlight (`docs/digi-app.md`) |

Die Namen stehen im ausgelieferten Programm (`updateSystem()`) und lassen sich deshalb nicht mehr ändern. Alte Pakete bleiben liegen; aufgeräumt wird von Hand. Paket und `<version>.json` nur zusammen löschen, und nur, wenn keine Veranstaltung diese Version mehr benutzt.

## Hochladen

**Der übliche Weg ist GitHub Actions:** Jeder Push auf `main` testet, baut Mac, Windows, Linux und die Digi-App für Android und lädt die Pakete erst hoch, wenn alles grün ist (`docs/bauen.md` „CI“). **Damit bietet jeder Push auf `main` allen Anwendern ein Update an.** Zum Erproben den Workflow `paket` von Hand starten, er lädt nur in den Unterordner `test`.

Von einem eigenen Rechner geht es weiterhin. Die Paketskripte laden jede neue Version am Ende von selbst hoch, ebenfalls als Update für alle:

- `paket/mac/paket.sh`
- `paket/windows/erstbau.ps1`: wenn Bau und Installer in Ordnung sind; mit `-MitTests` müssen auch Tests und Selbsttest grün sein
- `paket/windows/bauen.ps1`
- `mobil/android/paket.sh`: APK der Digi-App; die Turnierrechner nehmen sie in ihren Vorrat auf und geben sie an die Digis weiter (`docs/digi-app.md` „Updates“)
- `paket/linux/pruefen.sh paket amd64` (oder `paket/linux/paket.sh` auf einem Debian-Rechner): `.deb`, `.rpm` und AppImage für x86-64, erst wenn alle drei gebaut sind; das `.deb` für ARM bleibt lokal, weil das Programm dort nicht nach Updates sucht

Voraussetzung sind diese Einträge in `.env` (Vorlage `.env.beispiel`), bei GitHub gleichnamige Secrets. Ohne FTP-Daten wird nur gebaut.

```
TANZTURNIER_FTP_HOST, TANZTURNIER_FTP_BENUTZER, TANZTURNIER_FTP_KENNWORT
TANZTURNIER_UPDATE_SCHLUESSEL
```

Als Umgebungsvariable vor dem Aufruf:

| Variable | Wirkung |
|---|---|
| `TANZTURNIER_HOCHLADEN=0` | nur bauen |
| `TANZTURNIER_UPDATE_HINWEISE="…"` | Text zu den Änderungen, erscheint in der Rückfrage |
| `TANZTURNIER_FTP_ORDNER=test` | in den Unterordner `test`; dort sucht das Programm mit `TANZTURNIER_UPDATE_URL=https://download.tanzturnier.app/test/` |

Die Arbeit macht `paketablage` (`src/update/ablage`): Paket per FTPS unter vorläufigem Namen hochladen, umbenennen, über HTTPS zurücklesen und vergleichen, danach das Verzeichnis (`<version>.json` und `aktuell.json`). Eine ältere Version ersetzt nie eine neuere. Das FTP-Konto sieht nur den Ordner des Download-Servers.

Die Versionsnummer kommt vom Git-Commit (`docs/bauen.md`). Deshalb gilt:

- **Erst einchecken, dann bauen.** Ein Paket mit nicht eingecheckten Änderungen lehnt `paketablage` ab; nur in einen Unterordner (`TANZTURNIER_FTP_ORDNER=test`) geht es zum Erproben. Es zählt nur, was ins Paket eingeht, nicht Doku und Tests.
- Mac, Windows und Linux vom selben Commit bauen, dann tragen alle dieselbe Nummer.
- Während des Baus nichts am Quellstand ändern, auch kein `git pull`: Das Paket mischt sonst alten und neuen Code. Das Linux-Skript erkennt das und bricht ab, Mac und Windows nicht.
- Zwei Commits in derselben Minute haben dieselbe Nummer; der zweite erscheint nicht als Update.

Eine schlechte Version zurückziehen: die Korrektur einchecken und neu bauen; die höhere Versionsnummer kommt vom neuen Commit. Ein erneuter Bau desselben Commits behält die Nummer und erscheint nicht als Update. Wer schon aktualisiert hat, bekommt nur so die Korrektur.

## Der Schlüssel

`TANZTURNIER_UPDATE_SCHLUESSEL` unterschreibt jedes Verzeichnis (Ed25519). Der öffentliche Teil steht in `src/update/update.cpp`.

- **Sichern**, zum Beispiel im Passwortspeicher. Ohne ihn nimmt kein ausgeliefertes Programm mehr ein Update an; alle müssten von Hand neu installieren. Eine zweite Kopie liegt auf dem Mac unter `~/.config/tanzturnier/update-signatur.pem`.
- Nie ins Repository. Bei GitHub liegt er als Secret; wer dort Schreibrechte hat, kann ihn über einen geänderten Workflow benutzen. Wer ihn und den FTP-Zugang hat, kann allen Anwendern Programme unterschieben.

## Im Programm

- Prüfung bei jedem Start, abschaltbar unter „Hilfe → Beim Start nach Updates suchen“. Ohne Internet oder ohne Neues erscheint nichts.
- Von Hand: „Hilfe → Nach Updates suchen …“, auf dem Mac im Menü „Tanzturnier“.
- Auf Wunsch lädt das Programm das Update, prüft es, installiert es und startet neu. Beim Herunterladen zeigt es geladene und gesamte Datenmenge, Tempo (Mittel der letzten 5 Sekunden) und Restzeit.
- **Nie während einer Veranstaltung:** Ist eine offen, gibt es nur einen Hinweis. Ausnahme ist ein Arbeitsplatz, dessen Hauptrechner eine andere Version benutzt (nächster Abschnitt).
- Übertragen werden Version und System (`User-Agent`), wie bei jedem Abruf auch die Internetadresse.
- Entwicklungsbauten prüfen, installieren aber nicht (`TANZTURNIER_PAKET` setzen nur die Paketskripte).

- Lässt sich das Programm nicht von selbst ersetzen (Linux, schreibgeschützter Ordner), lädt „Paket herunterladen“ das geprüfte Paket in den Ordner „Downloads“, auch dabei zuerst aus dem lokalen Netz.

| System | Ablauf | Geprüft |
|---|---|---|
| macOS | Programm neben das alte entpacken, Signatur prüfen, nach dem Beenden tauschen, neu starten | 2026-12-25 mit echtem Paket über den Server; `tst_update`, Ablauf und Zielordner auch unter Linux mit nachgestellten Befehlen |
| Windows | Nach dem Beenden startet der Installer still (Windows fragt nach Administratorrechten), danach das Programm | **noch nicht auf Windows**; Skript nur auf Syntax geprüft |
| Linux | Paket nach „Downloads“ laden oder Download-Seite öffnen, installiert wird von Hand; je nach Paket mit eigenem Verzeichnis (`linux-deb`, `linux-rpm`, `linux-appimage`) | nein |

Liegt das Programm in einem schreibgeschützten Ordner oder ist es ohne Installer eingerichtet, nennt es den Grund und bietet stattdessen das Paket oder die Download-Seite an.

**Mac, Start außerhalb von „Programme“:** Wer Tanzturnier im geöffneten Paket oder im Ordner „Downloads“ startet, führt nicht die Datei selbst aus: Eine DMG ist nur lesbar, und eine geladene App startet macOS aus einem Zufallsordner („App Translocation“), bis sie jemand im Finder verschiebt. Das hängt an der Herkunft aus dem Internet und gilt auch für signierte Programme. Das Update kommt dann nach „Programme“, ersetzt dort eine vorhandene `Tanzturnier.app` und startet von dort; die Rückfrage sagt das vorher. Von selbst, also nachts nach Vorgabe des Hauptrechners, geschieht das nicht. Darf der Benutzer in „Programme“ nichts ändern, bleibt es beim Herunterladen, mit Anleitung. Stände bis 2026-12-29 luden hier immer nur herunter; dort muss Tanzturnier einmal von Hand nach „Programme“.

**Mac, Tausch gescheitert:** Das bisherige Programm startet wieder, das Paket liegt in „Downloads“, eine Meldung nennt die Schritte.

**Mac, Signatur:** Geprüft wird, ob die Signatur zum Inhalt passt, nicht wer signiert hat. Der Wechsel von ad hoc auf „Developer ID“ (`docs/bauen.md`) geht deshalb ohne Zwischenschritt, auch zurück auf eine ältere Version. Die Herkunft belegt die Unterschrift des Verzeichnisses. **Noch nicht** geprüft: Tausch eines mit „Developer ID“ signierten Programms; macOS schützt solche Programme vor Änderungen durch fremde.

## Hauptrechner gibt die Version vor

Arbeiten mehrere Rechner an einer Veranstaltung, gilt die Version des Hauptrechners, auch wenn sie älter ist als die neueste (ADR-34). Einzustellen ist nichts.

1. **Verbinden:** Hat der Arbeitsplatz eine andere Version, nennt eine Rückfrage beide Nummern. Nach „Jetzt installieren“ holt er genau die Version des Hauptrechners, auch eine ältere: aus der eigenen Ablage, von einem Nachbarn oder vom Download-Server. Danach startet er neu und verbindet sich wieder. Einen Kopplungscode fragt er dabei noch einmal ab, weil der Code nicht gespeichert wird.
2. **„Später“** geht, solange beide Versionen sich verstehen. Dann arbeitet der Rechner mit seiner Version weiter; „Hilfe → Nach Updates suchen …“ holt die Vorgabe nach. Verstehen sie sich nicht, kommt ohne die Version keine Verbindung zustande.
3. **Nachts aktualisieren:** am Hauptrechner die Veranstaltung schließen, aktualisieren, Veranstaltung wieder öffnen. Arbeitsplätze, die noch laufen, verbinden sich von selbst wieder und bemerken die neue Version. Sitzt niemand davor, installieren sie sie nach 60 Sekunden. Das unterbleibt, wenn dort noch etwas zum Bearbeiten offen ist oder Eingaben nicht übertragen sind; dann wartet die Rückfrage.
4. **Neuere Version erscheint während der Veranstaltung:** Rechner, die in den letzten 3 Tagen mit einem Hauptrechner verbunden waren oder gerade einen im Netz sehen, bieten sie beim Start nicht an, sondern zeigen nur einen Hinweis. Von Hand geht es immer.

Unter „Netzwerk → Netzwerkstatus“ steht die Version jedes Rechners; abweichende sind rot. In der Auswahl steht sie beim Hauptrechner, wenn sie von der eigenen abweicht.

**Windows** fragt vor jeder Installation nach Administratorrechten. Nachts ohne Aufsicht bleibt der Arbeitsplatz dort stehen; nach Ablehnung oder Zeitablauf startet er mit der bisherigen Version neu, verbindet sich wieder und fragt nicht noch einmal von selbst. **Linux** lädt nur das Paket nach „Downloads“. Eine ältere Version installiert man dort mit `sudo apt install --allow-downgrades ./DATEI.deb` oder `sudo rpm -U --oldpackage DATEI.rpm`.

Voraussetzungen:

- Hauptrechner und Arbeitsplatz haben beide einen Stand nach 26.1226.1234. Ältere Hauptrechner teilen ihre Version nicht mit; auf einen älteren Stand geht auch kein Rechner zurück, weil er dort die Vorgaben nicht mehr verstünde.
- Die Version muss es für das System des Arbeitsplatzes geben. Also alle Systeme vom selben Commit bauen.
- Scheitert die Suche, versucht es ein verbundener Arbeitsplatz jede Minute wieder.

**Sicherheit:** Die Vorgabe zählt nur aus der verschlüsselten Verbindung, nach Prüfung des Zertifikats. Auch eine ältere Version braucht die gültige Unterschrift. Ein fremder Hauptrechner, mit dem sich jemand bewusst verbindet, kann also höchstens eine echte ältere Version anbieten.

Geprüft: `tst_netzbetrieb`, `tst_netzverbindung`, `tst_updatespiegel`; dazu am 2026-12-26 der ganze Ablauf mit zwei Programmen auf einem Linux-Rechner, dabei war nur der Tausch der Programmdateien nachgestellt. **Noch nicht** geprüft: Windows, macOS, mehrere echte Rechner.

## Was sich mit der Version ändert

- Alle Rechner einer Veranstaltung brauchen dasselbe Netzprotokoll, seit dem 1.1.2027 Nummer 13. Deshalb alle Rechner gemeinsam aktualisieren: Ein Rechner mit dem alten Stand würde Startgeld und Plätze gemeinsam getanzter Turniere anders rechnen oder Angaben von ESV und WDSF verlieren. Sonst lehnt der Hauptrechner die Verbindung ab und nennt beide Versionen. Verschiedene Versionen mit gleicher Protokollnummer verbinden sich; am sichersten ist überall dieselbe.
- Enthält eine Veranstaltung ein Duell-Finale oder ein gesperrtes Paar, speichert das Programm sie im Dateiformat 6. Mit einer noch nicht bestätigten Nachmeldung, am Gerät unterschriebenen Wertungsbögen oder einer ESV-Rangliste für die Sternchenpaare ist es Dateiformat 7. Mit einem Ausfall in einer Stichrunde oder einem abgeschlossenen DTV-Turnier mit Disqualifikation ist es Dateiformat 8, mit Runden nach dem Ablauf „Diamond Cup“ Dateiformat 9. Mit Angaben, die das Programm beim Abgleich mit ESV oder WDSF an Turnieren und Meldungen ablegt, oder nachdem ein Arbeitsplatz die Aufstellung eines Teams geändert hat, ist es Dateiformat 10. Ältere Versionen öffnen die Datei dann nicht mehr, sie würden diese Angaben sonst beim Speichern löschen. Vor dem Update eine Kopie aufheben, wenn ein Rückweg möglich sein soll.
- Seit dem 30.12.2026 bleibt beim DTV der Platz eines in Vor- oder Zwischenrunde Disqualifizierten frei (TSO C 19.1), auch nach TSO 2026. Turniere, die vorher abgeschlossen wurden, behalten ihre Plätze. Erst wer eines zur Korrektur wieder öffnet, bekommt die neue Zählung. Ausnahme: Wurde ein solches Turnier mit einem Stand vom 30. oder 31.12.2026 abgeschlossen, der das Feld `dqPlatzFrei` noch nicht kannte, oder danach mit so einem Stand nur gespeichert, erscheint es wieder mit der alten Zählung; wieder öffnen und neu abschließen stellt die neue her.
- Seit dem 1.1.2027 gilt das auch in der Liste eines gemeinsam getanzten Turniers, die neu durchnummeriert wird (TSO F I 7.1.10). Vor dem 30.12.2026 abgeschlossene Turniere behalten ihre Plätze. Ausnahme: Wurde ein gemeinsam getanztes Turnier am 31.12.2026 oder 1.1.2027 mit einem Stand abgeschlossen, der das Feld `dqPlatzFrei` schon schrieb, die Teilliste aber noch lückenlos zählte, zeigt sie nach dem Update die neuen Plätze. Die Datei unterscheidet beides nicht.
- Seit dem 1.1.2027 zählt bei „mindestens die Hälfte“ und „höchstens fünf“ (Formationen) und bei der Endrunde mit sieben nach einer Vorrunde mit höchstens zwölf Paaren (TSO F I 6.5.4.4) nicht mehr mit, wer nicht angetreten ist. Runden, die schon angelegt sind, bleiben. Passt ihre Zahl nicht zur neuen Rechnung, kann das Programm eine Begründung vermissen.
- Seit dem 1.1.2027 schuldet ein Paar im gemeinsam getanzten Turnier Startgeld und Nachmeldezuschlag seines eigenen Turniers, nicht mehr die des führenden. Offene Beträge und die Abrechnung je Turnier ändern sich dadurch auch in vorhandenen Veranstaltungen, die Buchungen nicht. Hatte dort nur das führende Turnier ein Startgeld, schulden die Paare der übrigen jetzt nichts, und was sie bezahlt haben, gilt als überzahlt. Die Startgeld-Übersicht und, solange das Turnier nicht begonnen hat, die Prüfung der Veranstaltung nennen diesen Fall, ebenso die Rückfrage beim Kombinieren. Dann im genannten Turnier das Startgeld eintragen; das Programm setzt keinen Betrag von selbst. Der Hinweis erscheint auch, wenn das Turnier absichtlich nichts kostet, denn die Datei unterscheidet 0 € und „nichts eingetragen“ nicht.
- Seit dem 1.1.2027 steht jede Meldung zu einem gemeinsam getanzten Turnier sofort im führenden. Hat ein älterer Stand eine Meldung im anderen Turnier liegen lassen, bleibt sie dort, bis jemand im führenden „Sonderfall …“, „Meldungen übernehmen …“ wählt; bei einem begonnenen Turnier geht das bis zur ersten Wertung. Bis dahin nennen sie jeder Schritt und der Abschluss, und der Turnierbericht zählt sie nicht mehr als angetreten. Steht ein Paar aus einem älteren Stand in beiden Turnieren, geht die Übernahme nicht: zuerst eine der beiden Meldungen austragen.
- Abgeschlossene Formationsturniere, in denen in einer Runde zugleich ein unterer und ein oberer Wertungsrichter ausgefallen sind, zeigen nach dem Update bei Gleichstand den geteilten Platz. Vorher entschied die unvollständige Gruppe. Die TSO nennt dafür keine Regel (`docs/wettbewerbsarten/formation.md`, F-A29). Urkunden und gemeldetes Ergebnis solcher Turniere prüfen.
- In schon abgeschlossenen Turnieren verliert ein Paar, das von Anfang an nicht angetreten ist, seinen Platz. Die übrigen haben dann ein geschlagenes Paar weniger, ihre Plätze bleiben gleich. Beim ersten Öffnen nennt das Programm die betroffenen Turniere und Startnummern einmal; das Feld `zaehlung` in der Datei hält fest, dass der Hinweis erledigt ist.

## Im lokalen Netz teilen

Damit auf einer Veranstaltung nicht jeder Rechner dieselben Pakete aus dem Internet holt, gibt jeder Rechner weiter, was er hat (ADR-33). Einen festen Server gibt es nicht. Abschaltbar unter „Hilfe → Updates im lokalen Netz teilen“: Dann verteilt der Rechner nichts und holt auch nichts bei anderen.

1. **Suchen:** Die Suche fragt weiter zuerst den Download-Server (rund 1 KB). Ist er nicht erreichbar, zählt das Verzeichnis eines Nachbarn. So geht ein Update auch ganz ohne Internet.
2. **Laden:** eigene Ablage, dann die Nachbarn mit dieser Version in zufälliger Folge, zuletzt das Internet. Fällt ein Nachbar aus oder liefert er Falsches, kommt der nächste dran.
3. **Absprechen:** Vor einem Download aus dem Internet meldet sich ein Rechner an und wartet 1,5 Sekunden. Melden sich mehrere, lädt nur einer; die übrigen zeigen seinen Stand an und holen das Paket danach bei ihm. Startet er für sein Update neu, warten sie bis zu 2 Minuten auf ihn. Kommt sein Download 90 Sekunden nicht voran, lädt der nächste.
4. **Vorrat:** Ist der Rechner selbst auf dem neuesten Stand, also auch nach dem Neustart durch ein Update, legt er im Hintergrund die Pakete aller Systeme und die Digi-App für Android in seine Ablage, das eigene zuerst. Auch das geht nach den Regeln aus 2 und 3: Im Netz lädt jedes Paket nur ein Rechner aus dem Internet, die anderen kopieren es.

Der Vorrat läuft einmal je Programmstart oder Suche von Hand. Er holt nichts aus dem Internet, wenn das System die Verbindung als getaktet meldet, und nichts, wenn danach weniger als 2 GB frei wären. Entwicklungsbauten legen keinen Vorrat an, außer mit `TANZTURNIER_UPDATE_VORRAT=1`. Die Digi-App für Android bekommen die Digis verschlüsselt über den Zugang der digitalen Wertung (ADR-40), nie neuer als das Programm selbst. Ist das Teilen abgeschaltet, gibt der Rechner auch sie nicht weiter.

**Anzeige:** Solange Pakete geladen werden, steht rechts in der Statusleiste „Pakete für andere Rechner: 3 von 6 · 45 %“. Gezählt werden nur Systeme, für die es ein Paket gibt. Danach erscheint für 15 Sekunden „Alle Pakete liegen bereit“. Fehlt etwas, bleibt die Anzeige stehen, der Tooltip nennt den Grund. Ein Klick oder „Hilfe → Pakete für andere Rechner …“ öffnet die Übersicht je System mit Version und Stand; „Fehlende laden“ sucht noch einmal.

**Datenmenge:** Ein einzelner Rechner lädt bei jeder neuen Version die Pakete aller Systeme und die Digi-App (rund 3 MB). Am meisten bringt es deshalb, einen Rechner schon zu Hause zu aktualisieren, laufen zu lassen, bis der Vorrat steht, und mitzunehmen.

| | |
|---|---|
| Meldungen | UDP 47802, Multicast 239.255.42.100 und Broadcast; alle 15 s, beim Laden alle 2 s |
| Pakete | HTTP, TCP 47802, sonst ein freier Port (steht in der Meldung) |
| Ablage | Zwischenspeicher des Benutzers, Unterordner `updates/<system>/`; je System die neueste Version und die gerade installierte, dazu kurzzeitig eine vom Hauptrechner vorgegebene. Darf jederzeit gelöscht werden |
| Inhalt der Meldung | zufällige Kennung (neu bei jedem Start), Port, Versionen je System. Kein Rechnername, nichts aus Veranstaltungen |
| Aus | Menüpunkt oder `TANZTURNIER_KEIN_NETZ=1` |

**Sicherheit:** Die Übertragung ist unverschlüsselt und braucht kein Vertrauen in die Nachbarn. Jedes Paket muss zum unterschriebenen Verzeichnis passen, sonst wird es verworfen. Ein böswilliger Rechner im Netz kann ein Update verzögern, aber keines unterschieben; Abbrechen geht jederzeit.

**Firewall:** Blockiert sie eingehende Verbindungen zum Programm, kann dieser Rechner nichts verteilen. Blockiert sie auch die Meldungen, lädt er wie bisher aus dem Internet. Ein WLAN, das Geräte voneinander trennt („Client-Isolation“), wirkt ebenso.

Geprüft: `tst_updatespiegel` mit mehreren Rechnern in einem Prozess unter Linux. **Noch nicht** geprüft: mehrere echte Rechner, Windows, macOS.

# Updates und Download-Server

| Adresse | Zweck |
|---|---|
| `https://tanzturnier.app` | Webseite, zurzeit nur das Logo |
| `https://download.tanzturnier.app` | Seite zum Weitergeben, zeigt je System die aktuelle Version |
| `https://download.tanzturnier.app/<ordner>/aktuell.json` | Verzeichnis für das Programm, unterschrieben |

Beides liegt auf `srv01.rudolphmedia.de` (Plesk, eigenes Abonnement `tanzturnier.app`). Zertifikate von Let's Encrypt, je eines für `tanzturnier.app` mit `www` und für `download.tanzturnier.app`.

## Ordner

| Ordner | Inhalt | Stand |
|---|---|---|
| `mac` | DMG für Apple-Chip | [gebaut] |
| `mac-intel` | DMG für Intel | kein Bau; der Ordner entsteht beim ersten Hochladen |
| `windows-x64`, `windows-arm64` | Installer | [gebaut], auf Windows noch nicht gelaufen |
| `linux-deb` | `.deb` für x86-64 (Debian 13, Ubuntu 26.04) | [gebaut] |
| `linux-rpm` | `.rpm` für x86-64 (Fedora, openSUSE) | [gebaut 2026-12-26] |
| `linux-appimage` | AppImage für x86-64 | [gebaut 2026-12-26] |
| `android` | Digi-App als APK | `mobil/android/paket.sh` (`docs/digi-app.md`) |
| `ios` | Digi-App | [geplant], Verteilweg offen |

Die Namen stehen im ausgelieferten Programm (`updateSystem()`) und lassen sich deshalb nicht mehr ändern. Alte Pakete bleiben liegen; aufgeräumt wird von Hand.

## Hochladen

Die Paketskripte laden jede neue Version am Ende von selbst hoch **und bieten sie damit allen Anwendern als Update an**:

- `paket/mac/paket.sh`
- `paket/windows/erstbau.ps1`: wenn Bau und Installer in Ordnung sind; mit `-MitTests` müssen auch Tests und Selbsttest grün sein
- `paket/windows/bauen.ps1`
- `mobil/android/paket.sh`: APK der Digi-App; die App sucht nicht selbst nach Updates, die neue Fassung steht nur auf der Download-Seite
- `paket/linux/pruefen.sh paket amd64` (oder `paket/linux/paket.sh` auf einem Debian-Rechner): `.deb`, `.rpm` und AppImage für x86-64, erst wenn alle drei gebaut sind; das `.deb` für ARM bleibt lokal, weil das Programm dort nicht nach Updates sucht

Voraussetzung sind diese Einträge in `.env` (Vorlage `.env.beispiel`). Ohne FTP-Daten wird nur gebaut.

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

Die Arbeit macht `paketablage` (`src/update/ablage`): Paket per FTPS unter vorläufigem Namen hochladen, umbenennen, über HTTPS zurücklesen und vergleichen, danach das Verzeichnis und die Seite aus `paket/web` samt Impressum und Datenschutzerklärung (`tanzturnier.app` verlinkt auf dieselben Dateien). Eine ältere Version ersetzt nie eine neuere. Das FTP-Konto sieht nur den Ordner des Download-Servers.

Die Versionsnummer kommt vom Git-Commit (`docs/bauen.md`). Deshalb gilt:

- **Erst einchecken, dann bauen.** Ein Paket mit nicht eingecheckten Änderungen lehnt `paketablage` ab; nur in einen Unterordner (`TANZTURNIER_FTP_ORDNER=test`) geht es zum Erproben. Es zählt nur, was ins Paket eingeht, nicht Doku und Tests.
- Mac, Windows und Linux vom selben Commit bauen, dann tragen alle dieselbe Nummer.
- Während des Baus nichts am Quellstand ändern, auch kein `git pull`: Das Paket mischt sonst alten und neuen Code. Das Linux-Skript erkennt das und bricht ab, Mac und Windows nicht.
- Zwei Commits in derselben Minute haben dieselbe Nummer; der zweite erscheint nicht als Update.

Eine schlechte Version zurückziehen: die Korrektur einchecken und neu bauen; die höhere Versionsnummer kommt vom neuen Commit. Ein erneuter Bau desselben Commits behält die Nummer und erscheint nicht als Update. Wer schon aktualisiert hat, bekommt nur so die Korrektur.

## Der Schlüssel

`TANZTURNIER_UPDATE_SCHLUESSEL` unterschreibt jedes Verzeichnis (Ed25519). Der öffentliche Teil steht in `src/update/update.cpp`.

- **Sichern**, zum Beispiel im Passwortspeicher. Ohne ihn nimmt kein ausgeliefertes Programm mehr ein Update an; alle müssten von Hand neu installieren. Eine zweite Kopie liegt auf dem Mac unter `~/.config/tanzturnier/update-signatur.pem`.
- Nie ins Repository. Wer ihn und den FTP-Zugang hat, kann allen Anwendern Programme unterschieben.

## Im Programm

- Prüfung bei jedem Start, abschaltbar unter „Hilfe → Beim Start nach Updates suchen“. Ohne Internet oder ohne Neues erscheint nichts.
- Von Hand: „Hilfe → Nach Updates suchen …“, auf dem Mac im Menü „Tanzturnier“.
- Auf Wunsch lädt das Programm das Update, prüft es, installiert es und startet neu. Beim Herunterladen zeigt es geladene und gesamte Datenmenge, Tempo (Mittel der letzten 5 Sekunden) und Restzeit.
- **Nie während einer Veranstaltung:** Ist eine offen, gibt es nur einen Hinweis. Im Mehrplatzbetrieb sollen alle Rechner dieselbe Version haben.
- Übertragen werden Version und System (`User-Agent`), wie bei jedem Abruf auch die Internetadresse.
- Entwicklungsbauten prüfen, installieren aber nicht (`TANZTURNIER_PAKET` setzen nur die Paketskripte).

| System | Ablauf | Geprüft |
|---|---|---|
| macOS | Programm neben das alte entpacken, Signatur prüfen, nach dem Beenden tauschen, neu starten | 2026-12-25 mit echtem Paket über den Server; `tst_update` |
| Windows | Nach dem Beenden startet der Installer still (Windows fragt nach Administratorrechten), danach das Programm | **noch nicht auf Windows**; Skript nur auf Syntax geprüft |
| Linux | nur Hinweis und Download-Seite, je nach Paket mit eigenem Verzeichnis (`linux-deb`, `linux-rpm`, `linux-appimage`) | nein |

Liegt das Programm in einem schreibgeschützten Ordner, noch in der DMG oder ohne Installer eingerichtet, öffnet es stattdessen die Download-Seite.

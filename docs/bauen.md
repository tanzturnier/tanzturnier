# Bauen und Paketieren

Stand: macOS, Linux und Windows werden in der CI gebaut und verpackt (Abschnitt „CI“). Die ganze Testreihe läuft dort nur unter Linux.

## Überblick

| System | Bauen/Tests | Paket | Geprüft |
|---|---|---|---|
| macOS (arm64) | Preset `mac` | `paket/mac/paket.sh` → `.app` + DMG | ja |
| Linux (Debian 13, aarch64 und x86_64, Container) | Preset `linux`, `paket/linux/pruefen.sh` | `paket/linux/paket.sh` → `.tar.gz`, `.deb`, `.rpm`, AppImage | ja, offscreen und Xvfb |
| Windows (MSVC / MinGW) | Presets `windows`, `windows-mingw` | `paket/windows/bauen.ps1` → ZIP und Installer | MSVC x64 in der CI, ohne Testreihe |
| CI (GitHub Actions) | `.github/workflows/paket.yml` | alle Pakete außer ARM, siehe „CI“ | **ja**, 2026-12-26 auf allen Systemen grün, Pakete nach `test/` geladen und geprüft |

## Gemeinsame Voraussetzungen

- CMake ≥ 3.21, Ninja (Windows/MSVC: Visual Studio 2022), C++20-Compiler.
- Qt ≥ 6.8 mit: Core, Gui, Widgets, PrintSupport, Network, Test, **WebSockets**.
  - **Multimedia** für das Hintergrundvideo der Einblendungen (ADR-39), ebenfalls ein Zusatzmodul (`qtmultimedia`), Debian/Ubuntu `qt6-multimedia-dev`. Zum Entwickeln entbehrlich: Fehlt es, meldet CMake das und die Wahl „Video statt Bild“ entfällt. Mit `TANZTURNIER_PAKET=ON` ist es Pflicht.
  - WebSockets ist im Qt-Installer ein „Zusatzmodul“ (Additional Libraries). Qt HTTP Server wird nicht gebraucht (ADR-27).
  - Dazu die privaten Header von Qt Gui (Ziel `Qt6::GuiPrivate`) für QRhi, die Videoausgabe über die Grafikkarte (ADR-24). Der Qt-Installer, aqtinstall und Homebrew liefern sie mit, Debian/Ubuntu im Paket `qt6-base-private-dev`. Fehlen sie, bricht CMake mit diesem Hinweis ab. Ein weiteres Qt-Modul (OpenGL, OpenGLWidgets, ShaderTools) ist nicht nötig; die Shader liegen fertig übersetzt in `src/app/assets/video/`.
  - Weil QRhi keine feste Binärschnittstelle hat, muss das Programm mit derselben Qt-Fassung laufen, mit der es gebaut wurde. Die Pakete bringen ihr Qt mit. Nach einem Qt-Update auf dem Entwicklungsrechner neu bauen. Übersetzt mit Qt 6.8.3 und 6.11.3.
  - Die 6.8 ergibt sich aus `find_package(Qt6 6.8 …)` in der obersten `CMakeLists.txt`.
- Übersetzungen (`docs/mehrsprachigkeit.md`): `lrelease` und `lupdate` aus Qt Linguist. Im Qt-Installer und bei Homebrew dabei, Debian/Ubuntu in `qt6-tools-dev` und `qt6-l10n-tools`. Fehlen sie, warnt CMake und das Programm gibt es nur auf Deutsch.
- Build-Ordner: `build/<preset>` (liegt in `.gitignore`).
- Versionsnummer: Zeitpunkt des ausgecheckten Git-Commits, Schema `JJ.MMTT.HHMM`, z. B. `26.1220.1835` (`cmake/Version.cmake`). Mac- und Windows-Paket desselben Commits heißen dadurch gleich, egal wann gebaut wird. Immer MEZ, auch im Sommer (dann eine Stunde hinter der Uhr), damit die Nummer nie rückwärts läuft. Pakete brauchen deshalb `git` und den Git-Verlauf; ein Paket mit nicht eingecheckten Änderungen wird gebaut, aber nicht hochgeladen (`docs/updates.md`). Andere Bauten ohne Git nehmen die Uhrzeit. Die Paketskripte konfigurieren vor jedem Bau neu; nach einem reinen `cmake --build` bleibt die Nummer des letzten Konfigurierens.
- Lizenzen: Die Umgebungsvariable `TANZTURNIER_LIZENZ_GEHEIMNIS` oder die gleichnamige Zeile in `.env` im Projektordner (Vorlage `.env.beispiel`, nicht im Repository) enthält das Geheimnis des Lizenzgenerators (nicht mit `-D`, sonst stünde es in `CMakeCache.txt`). Beim Konfigurieren steht nur sein Prüfzeichen da. Ohne Geheimnis nimmt das Programm keine Lizenz an (`docs/lizenzschluessel.md`).
- ESV: `TANZTURNIER_ESV_TOKEN`, ebenso als Umgebungsvariable oder Zeile in `.env`, enthält den Kennschlüssel (Software-Token) des DTV, ohne „Token=“ davor. Fehlt er, baut alles wie sonst, und der Kennschlüssel wird im Programm unter „Zugangsdaten DTV/WDSF“ eingetragen (`schnittstelle-esv.md` 9.2). Nach einer Änderung neu konfigurieren.
- HeatDraw: `TANZTURNIER_HEATDRAW_TOKEN`, ebenso als Umgebungsvariable oder Zeile in `.env`, enthält das Token des Programms für den Live-Dienst. Fehlt es, baut alles wie sonst; der Menüpunkt „HeatDraw …“ ist da, sagt aber, dass Senden nicht möglich ist (`heatdraw.md`). Nach einer Änderung neu konfigurieren.
- Hochladen (SFTP/FTPES, seit 2026-12-21): libcurl ≥ 7.84 mit libssh2 und TLS. Option `-DTANZTURNIER_UPLOAD=AUTO|ON|OFF` (Vorgabe `AUTO`: mit Hochladen, wenn ein passendes libcurl gefunden wird, sonst Warnung und ohne). `ON` bricht mit Anleitung ab, wenn libcurl fehlt oder kein SFTP/FTPS kann; `OFF` baut ohne. Beim Konfigurieren steht die Zeile `Hochladen: libcurl … mit SFTP und FTPS`. Die Paketskripte setzen `ON`. Den Abgleich prüft `tst_upload`; einen echten SFTP-Test gegen einen lokalen sshd beschreibt `docs/html-export.md` „Hochladen“.
- Warnungen: GCC/Clang `-Wall -Wextra -Wpedantic`; MSVC `/W4 /utf-8 /permissive- /Zc:__cplusplus` (+ `NOMINMAX`, `_USE_MATH_DEFINES`, `WIN32_LEAN_AND_MEAN`). Keine Warnung wird zum Fehler.

## macOS

```
brew install qt cmake ninja curl libssh2
cmake --preset mac
cmake --build --preset mac
ctest --preset mac
```

Paket (eigenständige App; ohne Zertifikat nur ad hoc signiert, siehe „Signieren und Notarisieren“):

```
paket/mac/paket.sh            # Ergebnis in build/plattform-mac-paket/; mit FTP-Daten in .env auch auf dem Download-Server (updates.md)
```

- Baut Release, ruft `macdeployqt`, entfernt nicht benötigte Plugins/Frameworks, signiert, prüft per `otool -L`, dass nichts mehr auf `/opt/homebrew` oder `/Users` zeigt, erzeugt die DMG.
- Hochladen: Das curl von macOS kann kein SFTP. CMake nimmt deshalb das Homebrew-curl (`brew --prefix curl`, keg-only; anderer Ort über `CURL_PREFIX=… paket/mac/paket.sh` bzw. `-DCURL_ROOT=…`). `macdeployqt` holt `libcurl`, `libssh2`, OpenSSL 3, nghttp2/ngtcp2 ins Bundle; das Skript bricht ab, wenn `libcurl`/`libssh2` dort fehlen. FTPES prüft Zertifikate gegen den Schlüsselbund des Systems.
- In der DMG liegen die Programme und eine Verknüpfung „Programme“ zum Hineinziehen. Wer das Programm im geöffneten Paket startet, bekommt Updates erst nach dem Umzug (`docs/updates.md`).
- Neben `Tanzturnier.app` liegt die kleine `Tanzturnier Check-in.app` (`paket/mac/checkinstarter.c`). Sie öffnet Tanzturnier mit `--checkin`. Ein Update ersetzt nur `Tanzturnier.app`, der Starter passt weiter dazu. **Nicht geprüft**, nur im Skript.
- `PAKET_KOPIE=0` lässt das Kopieren der DMG nach `build/` weg (für Probeläufe in einem eigenen Bauordner).
- `macdeployqt` meldet bei Homebrew-Qt „Cannot resolve rpath QtPdf/QtSvg/QtVirtualKeyboard…“. Das ist erwartet: Das Skript blendet genau diese Meldungen aus und entfernt die zugehörigen Plugins. Andere Meldungen bleiben sichtbar; fehlt am Ende eine eingebettete Bibliothek, auf die etwas verweist, bricht der Bau ab.
- Kennung `de.tanzturnier.tanzturnier` (bis 2026-12-29 der Platzhalter `com.yourcompany.tanzturnier`). Nicht mehr ändern: macOS merkt sich daran und an der Signatur, was der Benutzer erlaubt hat.
- Geprüft: `tanzturnier --selbsttest` aus der gepackten App bestanden, `codesign --verify --deep --strict` ok. 2026-12-21 mit Hochladen: App 85 MB (vorher 73), DMG 39 MB; `libcurl` lädt aus dem Bundle mit libssh2 1.11 und OpenSSL 3, Protokolle `sftp` und `ftps` vorhanden (Prüfprogramm im Bundle). Korrektur 2026-12-21: Das Programm trug einen Suchpfad (LC_RPATH) auf `/opt/homebrew/opt/qt/lib`, und die Aufräumschleife übersah die nicht ausführbar markierten Framework-Binärdateien, entfernte deshalb `QtDBus.framework` (von QtGui gebraucht). Auf dem Bau-Mac lud die App QtDBus und QtCore still aus Homebrew; auf einem Mac ohne Homebrew-Qt wäre sie vermutlich nicht gestartet. Jetzt: Suchpfade auf Homebrew werden entfernt, alle Mach-O-Dateien geprüft (auch LC_RPATH), QtDBus bleibt im Bündel. Danach `--selbsttest` aus der gepackten App bestanden (mit Fenstern, Cocoa), `DYLD_PRINT_LIBRARIES` ohne eine Bibliothek aus `/opt/homebrew`, `codesign --verify --deep --strict` ok. Bis Version 26.1229 fehlte im Paket das offscreen-Plugin: `QT_QPA_PLATFORM=offscreen` brach beim Start ab (SIGABRT in `createPlatformIntegration`). Seitdem legt das Skript es bei; am gepackten Programm **noch nicht geprüft**.

### Signieren und Notarisieren

Ohne Zertifikat signiert `paket.sh` ad hoc. Ein aus dem Internet geladenes Paket meldet macOS dann mit „Apple konnte nicht überprüfen, ob … frei von Schadsoftware ist“. Der Anwender muss es unter Systemeinstellungen → Datenschutz & Sicherheit → „Dennoch öffnen“ freigeben; Rechtsklick → Öffnen genügt seit macOS 15 nicht mehr. Updates aus dem Programm heraus sind nicht betroffen, sie tragen keine Herkunftsmarke.

Mit `TANZTURNIER_SIGNATUR` signiert das Skript jede Datei mit „Developer ID Application“, Zeitstempel und Hardened Runtime, lässt die DMG bei Apple notarisieren, heftet den Nachweis an („stapeln“) und prüft beides mit Gatekeeper. Lehnt Apple ab, steht dessen Protokoll in der Ausgabe und der Bau bricht ab.

- Einzige Ausnahme von der Hardened Runtime (`paket/mac/tanzturnier.entitlements`): fremd signierte Bibliotheken laden. NDI-Laufzeit, DeckLink-Treiber und ein selbst abgelegtes `libomt` brauchen das. `libomt` und `libvmx` aus `paket/omt` signiert `paket.sh` neu.
- `Tanzturnier Check-in.app` ist eigens signiert und liegt in derselben notarisierten DMG.
- Lokales Netz: Dafür braucht es kein Entitlement. macOS fragt den Benutzer mit dem Text aus `NSLocalNetworkUsageDescription`. Nach dem Wechsel auf „Developer ID“ kann die Frage einmal neu kommen, ebenso die nach dem Schlüsselbund.
- Ordner „Dokumente“: Dort liegt der Veranstaltungsordner. macOS fragt beim ersten Zugriff mit dem Text aus `NSDocumentsFolderUsageDescription` und hält ihn bis zur Antwort an. Ad hoc signierte Pakete haben mit jeder Fassung eine andere Signatur, die Frage kann deshalb nach jedem Update wiederkommen.

**Zertifikat anlegen**, einmalig auf einem Mac, nur als Inhaber des Entwicklerkontos (Account Holder):

1. Schlüsselbundverwaltung → Zertifikatsassistent → „Zertifikat einer Zertifizierungsinstanz anfordern …“: E-Mail-Adresse und Namen eintragen, „Auf der Festplatte sichern“.
2. https://developer.apple.com/account/resources/certificates/add → unter „Software“ **Developer ID Application** wählen, nicht „Developer ID Installer“ und nicht „Apple Distribution“. Fragt Apple nach der Zwischenstelle, „G2 Sub-CA“ nehmen. Die Anforderung aus Schritt 1 hochladen, Zertifikat laden und per Doppelklick in den Schlüsselbund „Anmeldung“ legen.
3. Schlüsselbundverwaltung → „Meine Zertifikate“: Der Eintrag „Developer ID Application: …“ muss sich aufklappen lassen und einen privaten Schlüssel zeigen. Rechtsklick auf das Zertifikat → exportieren, Format `.p12`, langes neues Kennwort.
4. `base64 -i Zertifikat.p12 | pbcopy` legt den Inhalt in die Zwischenablage.
5. GitHub → Settings → Secrets and variables → Actions → „New repository secret“, zwei Secrets nach der Tabelle.
6. `.p12` und Kennwort im Passwortspeicher sichern, die Datei löschen. Apple erlaubt höchstens fünf solcher Zertifikate.

| Secret | Inhalt |
|---|---|
| `MAC_P12_BASE64` | „Developer ID Application“ mit privatem Schlüssel, aus Schritt 4 |
| `MAC_P12_PASSWORT` | Kennwort der `.p12` |
| `DIGI_ASC_P8_BASE64`, `DIGI_ASC_KEY_ID`, `DIGI_ASC_ISSUER_ID` | vorhanden (`docs/digi-app.md`): Der Team-Schlüssel aus App Store Connect gilt auch für die Notarisierung |

`DIGI_IOS_*` hilft hier nicht: „Apple Distribution“ gilt nur für den App Store und TestFlight. Zertifikat und Team-Schlüssel müssen zum selben Entwicklerkonto gehören. Fehlt `MAC_P12_BASE64`, baut der Workflow wie bisher ad hoc und zeigt eine Warnung; ist es gesetzt und ungültig, bricht er ab.

Danach zuerst Actions → paket → Run workflow mit „nur bauen“ und System „mac“. Die allererste Notarisierung eines Kontos kann länger dauern als die 40 Minuten, die das Skript wartet; dann später noch einmal starten.

Am eigenen Mac: `xcrun notarytool store-credentials tanzturnier` fragt den Zugang ab und legt ihn in den Schlüsselbund, danach

```
TANZTURNIER_SIGNATUR="Developer ID Application" NOTAR_PROFIL=tanzturnier TANZTURNIER_HOCHLADEN=0 paket/mac/paket.sh
```

**Noch nicht gelaufen:** Signieren und Notarisieren, weil das Zertifikat fehlt. Danach auf einem Mac prüfen: Start der im Browser geladenen DMG ohne Warnung, NDI und DeckLink mit installierter Laufzeit, Suche im lokalen Netz, Update von einem signierten Stand auf den nächsten.

## Linux

Direkt (Distribution mit Qt ≥ 6.8, z. B. Debian 13, Fedora 41+, Ubuntu 25.04):

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-private-dev qt6-tools-dev qt6-l10n-tools qt6-translations-l10n qt6-websockets-dev qt6-multimedia-dev libgl-dev libcups2-dev \
                 libcurl4-openssl-dev libssh2-1-dev libsecret-1-dev
cmake --preset linux
cmake --build --preset linux
QT_QPA_PLATFORM=offscreen ctest --preset linux
QT_QPA_PLATFORM=offscreen build/linux/src/app/tanzturnier --selbsttest
```

- Hochladen: Debian 13 baut `libcurl4-openssl-dev` mit libssh2 (nach Paketangaben; nicht im Container geprüft). Andere Distributionen (z. B. Ubuntu) bauen libcurl teils mit libssh: CMake findet dann SFTP und baut, das Programm meldet aber zur Laufzeit „ohne SFTP über libssh2“ und lädt nicht hoch (Hostschlüssel-Pinning per SHA-256 gibt es nur mit libssh2). Ohne libsecret merkt sich das Programm Kennwörter nur für die Sitzung.
- Ubuntu 24.04 liefert nur Qt 6.4 → zu alt; Qt über den Qt-Installer oder `aqtinstall` holen und `CMAKE_PREFIX_PATH` setzen.
- Druckschrift: Gedruckt wird in Helvetica, ersatzweise Arial, Liberation Sans oder Nimbus Sans (gleiche Buchstabenbreiten). Unter Linux muss eine davon installiert sein, z. B. `sudo apt install fonts-liberation`, auch auf Rechnern, die nur das fertige Paket nutzen. Sonst druckt das Programm in einer breiteren Schrift und kürzt Text in schmalen Spalten; `tst_druck` schlägt dann in den Startgeld-Tests fehl.
- Pro Compiler-Job werden ca. 1,5 GB RAM gebraucht; bei wenig Speicher `cmake --build … -j2`.

Im Container (für Rechner ohne Linux, benötigt Docker):

```
paket/linux/pruefen.sh alles          # bauen, ctest, Selbsttest, Paket
paket/linux/pruefen.sh test           # nur bauen + ctest
paket/linux/pruefen.sh paket amd64    # Pakete für x86_64, auf Apple Silicon emuliert
```

- Image `paket/linux/Dockerfile` (Debian 13, Qt 6.8.2), Quellbaum nur lesend eingehängt, Build je Architektur im Docker-Volume `tanzturnier-linux-build-<arm64|amd64>`.
- Nur die Papiererfassung (Sekunden statt Minuten): `TANZTURNIER_SELBSTTEST_TEIL=erfassung` davor setzen; nur der Turnierablauf vom Start bis zum Abschluss mit 7 und 14 Paaren: `TANZTURNIER_SELBSTTEST_TEIL=ablauf`; nur ein Formationsturnier mit Startfolge: `TANZTURNIER_SELBSTTEST_TEIL=startfolge`; nur die Eingabe neuer Personen und das Kopieren der Turnierleitung: `TANZTURNIER_SELBSTTEST_TEIL=stammdaten`; nur Zugang, Abrufe und Lizenzen der WDSF: `TANZTURNIER_SELBSTTEST_TEIL=wdsf`; nur die ESV-Anbindung: `TANZTURNIER_SELBSTTEST_TEIL=esv`; nur kombinierte Turniere: `TANZTURNIER_SELBSTTEST_TEIL=kombiniert`; nur der Wechsel zwischen den Fenstern: `TANZTURNIER_SELBSTTEST_TEIL=fenster`; nur der Demo-Turniertag: `TANZTURNIER_SELBSTTEST_TEIL=turniertag`; nur Mehrplatz: `TANZTURNIER_SELBSTTEST_TEIL=netz`; nur Startseite, Veranstaltungsordner und Turniere anlegen: `TANZTURNIER_SELBSTTEST_TEIL=ordner`; nur Schutz begonnener Runden, Start über den Reiter „Runden“ und „Korrigieren …“: `TANZTURNIER_SELBSTTEST_TEIL=runden`.
- Codegröße: `werkzeuge/codegroesse.py` braucht auf dem Mac `brew install llvm` ([codegroesse.md](codegroesse.md)).
- Nach `main` pushen: `werkzeuge/nach-main.sh` (Regel in `CLAUDE.md`, Umgebung im Kopf des Skripts). Was als schneller Test gilt, liest es aus den Zeiten früherer `ctest`-Läufe im selben Bauordner.
- Läuft als normaler Benutzer. Als root scheitert der Selbsttest „Speichern in schreibgeschützten Ordner“, weil root dort schreiben darf; das ist kein Programmfehler.
- Zweite Angabe `arm64` oder `amd64`, sonst die Architektur des Rechners.
- `paket amd64` und `alles amd64` laden `.deb`, `.rpm` und AppImage hoch, sobald alle drei fertig sind, wenn FTP-Daten in `.env` stehen (`docs/updates.md`). Nur bauen: `TANZTURNIER_HOCHLADEN=0` davor.

Paket:

```
paket/linux/paket.sh [Quelle] [Bauordner] [Zielordner]     # oder über pruefen.sh paket
```

- Ergebnis: `tanzturnier-<Version>-linux-<Arch>.tar.gz`.
- Inhalt: `tanzturnier` (Startskript), `bin/`, `lib/` (Qt 6, ICU u. a.), `plugins/`, `qt.conf`. Entpacken, `./tanzturnier` starten.
- Hochladen (2026-12-21, **nicht geprüft**, Docker lief nicht): libcurl, libssh2 und libsecret kommen wie OpenSSL **vom System**, nicht aus dem Paket (libcurl zieht viele eigene Bibliotheken nach; ein Teil davon im Paket wäre brüchiger als keine). Das Programm ist fest gegen `libcurl.so.4` gebunden: ohne libcurl startet es nicht. Laufzeitpakete Debian 13 zusätzlich: `apt install libcurl4t64 libsecret-1-0` (libcurl4t64 bringt libssh2 mit; auf Desktops meist schon da). Kann das libcurl des Systems kein SFTP über libssh2, meldet der Reiter „Hochladen“ das. Zertifikate für FTPES: Pfad von libcurl, sonst die üblichen Orte (`/etc/ssl/certs/ca-certificates.crt`, `/etc/pki/tls/certs/ca-bundle.crt` …).
- `.deb` (2026-12-25): `tanzturnier_<Version>_<amd64|arm64>.deb`. Installieren mit `sudo apt install ./tanzturnier_….deb`; fehlende Systembibliotheken holt apt nach.
  - Programm samt Qt unter `/usr/lib/tanzturnier`, Startbefehl `tanzturnier`, Menüeintrag und Symbol.
  - Abhängigkeiten bestimmt `dpkg-shlibdeps`. Was im Paket liegt (Qt, ICU, libjpeg …), verlangt es nicht vom System, sonst wäre es nur auf Debian 13 installierbar.
  - Ändert sich der Quellstand während des Baus, bricht `paket.sh` ab.
- `.rpm` (2026-12-26, nur x86_64): `tanzturnier-<Version>-1.x86_64.rpm`, für Fedora und openSUSE. Gleicher Inhalt und gleiche Orte wie das `.deb`.
  - Installieren: `sudo dnf install ./tanzturnier-….rpm` bzw. `sudo zypper install --allow-unsigned-rpm ./tanzturnier-….rpm`. Das Paket ist nicht unterschrieben.
  - Abhängigkeiten stehen als Bibliotheksname im Paket (`libX11.so.6()(64bit)`), das lösen beide Distributionen auf. `paket.sh` bestimmt sie selbst; die Automatik von `rpmbuild` böte das mitgelieferte Qt dem ganzen System an.
  - Mindestens glibc 2.38, libstdc++ aus GCC 13 und OpenSSL 3.2. Ältere Systeme lehnen die Installation ab.
- AppImage (2026-12-26, nur x86_64): `tanzturnier-<Version>-x86_64.AppImage`. Ausführbar machen (`chmod +x`), starten. Mindestens glibc 2.34 (z. B. AlmaLinux, Rocky und RHEL 9, Debian 12, Ubuntu 22.04).
  - Entsteht nur mit Werkzeugen aus Debian (`mksquashfs`, `libsquashfuse`), ohne linuxdeploy und ohne die Laufzeit des AppImage-Projekts. Den Kopf der Datei bildet `paket/linux/appimage/laufzeit.c`.
  - Statt sich einzuhängen (FUSE), packt es sich beim ersten Start nach `~/.cache/tanzturnier-appimage` aus (131 MB). Spätere Starts prüfen die Größe der Dateien und ersetzen fehlende. Fassungen, die nicht laufen, löscht der nächste Start einer anderen.
  - `--checkin` startet nur den Check-in. `.deb` und `.rpm` haben dafür den Befehl `tanzturnier-checkin` und einen Menüeintrag, das `.tar.gz` ein Startskript.
  - `--appimage-extract` packt nach `./squashfs-root` aus, ohne zu starten.
  - Bibliotheken, die das `.deb` vom System verlangt (glib, X11, CUPS, OpenSSL, libsecret …), liegen unter `ersatz/`. `AppRun` (`apprun.c`) nimmt daraus nur, was dem System fehlt; passt das nicht zusammen, alle. `TANZTURNIER_APPIMAGE_ZEIGEN=1` zeigt, welche. Grafiktreiber kommen immer vom System.
  - glibc und libstdc++ kommen vom System, wenn sie neu genug sind (ab glibc 2.38 und GCC 13). Sonst nimmt `AppRun` die aus `grundlage/` und startet das Programm über den mitgelieferten Lader `usr/bin/tanzturnier-lader`; so heißt der Prozess dann auch. `.deb` und `.rpm` tun das nicht, sie verlangen weiter ein neueres System.
  - Liberation Sans zum Drucken ist dabei.
- libcurl in `.rpm` und AppImage: Fedora baut es mit libssh, openSUSE ohne SSH, beides reicht nicht für SFTP. Das Dockerfile baut deshalb ein schlankes libcurl (OpenSSL, libssh2, zlib) aus dem Quelltextpaket von Debian; es liegt mit libssh2 im Paket. Sicherheitskorrekturen dafür kommen nur mit einer neuen Version von Tanzturnier. Das Docker-Image dazu neu bauen: `docker build --no-cache --platform linux/amd64 -t tanzturnier-linux-amd64 -f paket/linux/Dockerfile paket`.
- Geprüft 2026-12-26 in frischen Containern, x86_64 emuliert, je ein kurzer Start offscreen und unter Xvfb: `.rpm` auf Fedora 45, openSUSE Leap 16.1 und Tumbleweed; AppImage auf Ubuntu 24.04, Debian 13, Fedora 45 und openSUSE Leap 16.1, auch ohne Desktop-Bibliotheken. Nicht geprüft: SFTP gegen einen Server mit dem schlanken libcurl. Emuliert startet ein AppImage nur, wenn man die drei Kennbytes ab Stelle 8 nullt; das ist eine Grenze der Emulation.
- AppImage mit eigener glibc, geprüft 2026-12-26 in Containern, x86_64 nicht emuliert: Start unter Xvfb auf AlmaLinux 9.9, Debian 12 und Ubuntu 22.04, als Gegenprobe Ubuntu 24.04 (nimmt weiter die glibc des Systems). Auf AlmaLinux 9.9 dazu `--selbsttest` und `--video-messen` mit dem OpenGL des Systems (Mesa ohne Grafikkarte). Nicht geprüft: echte Grafikkarte, NVIDIA-Treiber, Drucken.
- Das Paket bringt Qt mit, nicht aber System­bibliotheken (Fenstersystem, Schrift, GL, libproxy, OpenSSL …). Auf einem normalen Desktop sind sie da; sonst genügen die Laufzeitpakete von Qt, z. B. Debian: `apt install libqt6gui6 libqt6widgets6 libqt6printsupport6 libqt6network6 libxkbcommon-x11-0 libxcb-cursor0`.
- Geprüft: in einem frischen `debian:trixie-slim` (nur diese Laufzeitpakete, ohne Qt-Entwicklung) entpackt; `ldd` ohne „not found“, Qt-Bibliotheken kommen aus dem Paket, `--selbsttest` offscreen bestanden.
- Nicht geprüft: Start auf echtem Bildschirm, Wayland (ohne Wayland-Plugin, also über XWayland), Druck über CUPS. Die Bibliotheken stammen aus Debian 13; auf Systemen mit älterer glibc läuft das Paket nicht.

### Ganze Turnierabläufe

Ein Ablauf führt ein Turnier von der Meldung bis zum Abschluss durch, mit Ausfall, Disqualifikation, Gleichständen, Wertungskorrektur und Wechsel eines Wertungsrichters. Nach jedem Schritt liest er denselben Sachverhalt aus allen Ausgaben (Turnierfenster, Druck, Tablet, Digi, Saalmonitor, Webseite, Feed, Turnierbericht, Meldung) und vergleicht ihn mit einem von Hand gerechneten Sollwert und untereinander.

| Ablauf | `ctest` | `TANZTURNIER_SELBSTTEST_TEIL` | Datei |
|---|---|---|---|
| DTV-Einzel, Standard A, 15 Paare | `ablauf_dtv_einzel` | `ablauf-dtv-einzel` | `src/app/ablaufdtveinzelselbsttest.cpp` |
| Zwei gemeinsam getanzte DTV-Turniere, Hauptgruppe A und B Standard, 16 Paare (A mit Plätzen laut Gesamtergebnis, B neu durchnummeriert), einmal führt A, einmal B; je Turnier und gemeinsam verglichen, mit Startgeldabrechnung, geladen von einem Nachbau der ESV und dorthin gemeldet | `ablauf_dtv_kombiniert` | `ablauf-dtv-kombiniert` | `src/app/ablaufdtvkombiniertselbsttest.cpp` |
| WDSF-Einzel: Open Standard, 15 Paare (Kreuze und Skating, alle Störungen), und World Open Latein, 14 Paare (absolute Wertung, AJS 24); geladen von einem Nachbau der WDSF und dorthin gemeldet, dazu die englischen Ausdrucke | `ablauf_wdsf_einzel` | `ablauf-wdsf-einzel` | `src/app/ablaufwdsfeinzelselbsttest.cpp`, WDSF-Teil des Werkzeugs: `src/app/ablaufwdsfwerkzeugselbsttest.h` |
| DTV-Formation, Regionalliga Latein, 9 Mannschaften, Kleines und Großes Finale; danach Aufstiegsturnier mit Stichrunde | `ablauf_dtv_formation` | `ablauf-dtv-formation` | `src/app/ablaufdtvformationselbsttest.cpp` |
| WDSF-Formation, World Championship Latein, 13 Teams, drei Runden mit absoluter Wertung (AJS 3.0); geladen von einem Nachbau der WDSF und dorthin gemeldet, jede Liste und der Turnierbericht deutsch und englisch | `ablauf_wdsf_formation` | `ablauf-wdsf-formation` | `src/app/ablaufwdsfformationselbsttest.cpp`, Formations-Teil des Werkzeugs: `src/app/ablaufformationselbsttest.h` |

- Neuer Ablauf: eigene Datei mit Daten und Schritten, Aufrufe in `demo.cpp` (Teil und voller Selbsttest), Name in der Liste in `tests/CMakeLists.txt`. Benutzung des Werkzeugs: Kopf von `src/app/ablaufwerkzeugselbsttest.h`.
- Weicht eine Ausgabe ab: erst den Rechenweg neben dem Sollwert prüfen, dann den Fehler im Programm suchen, nie den Sollwert anpassen. Eine bekannte Abweichung steht einzeln und mit Grund als `Ausnahme` im Schritt.
- Was jede Ausgabe gerade sagt, zeigt `TANZTURNIER_ABLAUF_AUSGABEN=1`.
- Nicht erfasst: Der Druck wird als Text der Seiten gelesen, nicht aus dem PDF; der Feed aus den fertigen Dokumenten vor dem Hochladen.

## Windows

Voraussetzungen:

- Visual Studio 2022 mit Workload „Desktopentwicklung mit C++“ (oder MinGW aus dem Qt-Installer).
- Qt ≥ 6.8, Kit `msvc2022_64` (bzw. `mingw_64`), Zusatzmodule „Qt WebSockets“ und „Qt Multimedia“.
- CMake und Ninja (`winget install Kitware.CMake Ninja-build.Ninja`).

Befehle:

```
$env:QT_ROOT = "C:\Qt\6.8.3\msvc2022_64"
$env:PATH = "$env:QT_ROOT\bin;$env:PATH"      # für ctest: Qt-DLLs
cmake --preset windows
cmake --build --preset windows
ctest --preset windows
```

- Preset `windows`: Visual Studio 17 2022, x64, Konfiguration Release; Preset `windows-mingw`: Ninja mit g++ (MinGW-bin im `PATH`).
- Paket: `paket/windows/bauen.ps1 -QtRoot C:\Qt\6.8.3\msvc2022_64` (konfigurieren, bauen, ctest, Selbsttest, `windeployqt`, ZIP).
- Qt-Übersetzung: `qtbase_de.qm` wird beim Bauen als Ressource eingebettet (`src/app/CMakeLists.txt`), damit Standardknöpfe deutsch sind, auch wenn `windeployqt --no-translations` läuft.
- Videoausgabe über die Grafikkarte: Direct3D 11. Die Shader übersetzt `d3dcompiler_47.dll` beim ersten Bild; sie gehört zu Windows 10 und 11, deshalb bleibt `--no-system-d3d-compiler`. Fehlt sie, zeichnet die Ausgabe mit dem Prozessor.
- Microsoft-Laufzeit (`msvcp140.dll`, `vcruntime140*.dll`) und OpenSSL (`libcrypto-3*.dll`) legen beide Skripte neben die `.exe` (`laufzeit.ps1`; aus dem Redist-Ordner von Visual Studio bzw. der beim Bau benutzten OpenSSL-Fassung). Fehlt etwas, bricht `bauen.ps1` ab, `erstbau.ps1` meldet es im Bericht. `bauen.ps1` läuft in der CI. Offen: das Paket auf einem Rechner ohne Visual Studio probieren.
- Zweite Startdatei `Tanzturnier Check-in.exe` (Ziel `checkinstarter`): liegt neben `tanzturnier.exe` und startet es mit `--checkin`. Ohne Qt, Laufzeit fest eingebunden. Beide Skripte kopieren sie in den Programmordner, der Installer legt dafür einen Eintrag im Startmenü an. `paket.yml` prüft den Start nach der Installation.
- Installer: wird bei jedem Windows-Bau erzeugt (`bauen.ps1` neben dem ZIP, `erstbau.ps1` als `build\tanzturnier-<version>-windows-<arch>-Installer.exe`). Dafür muss NSIS installiert sein (`winget install --exact --id NSIS.NSIS`, auch über `abhaengigkeiten.ps1`); fehlt es, bauen beide Skripte nicht. Läuft das installierte Programm noch, wartet der Installer fünf Sekunden und fragt dann (still: Abbruch ohne Änderung). `tests/windows-installer.py` prüft das in ctest mit `makensis` und `wine`, wenn beide da sind, und `paket.yml` am echten Paket.
- Für Anwender liegt `paket/windows/LIESMICH.txt` im Paket (Voraussetzungen, Installation, Ablage der Daten). Ändert sich davon etwas, dort nachziehen.
- Hochladen (gebaut in der CI, Übertragung unter Windows nicht geprüft): libcurl mit SSH und TLS über vcpkg, `abhaengigkeiten.ps1` erledigt das (Schritt 4, `vcpkg install curl[ssh,ssl]:<triplet>`, `%VCPKG_ROOT%` oder `C:\vcpkg`). `bauen.ps1`/`erstbau.ps1` finden `<vcpkg>\installed\<triplet>` von selbst (sonst `-CurlRoot`), setzen `TANZTURNIER_UPLOAD=ON` und legen `libcurl*.dll`, `libssh2*.dll`, `libcrypto*`, `libssl*`, `zlib*`, `nghttp2*` neben die `.exe`; der Installer packt den ganzen Ordner. `bauen.ps1` bricht ab, wenn libcurl fehlt; `erstbau.ps1` warnt und baut ohne Hochladen. FTPES prüft gegen den Zertifikatspeicher von Windows (`CURLSSLOPT_NATIVE_CA`). Kennwörter in der Anmeldeinformationsverwaltung („Tanzturnier Hochladen/…“).
- Fortschritt: `erstbau.ps1` zeigt beim Bauen und Testen eine Zeile mit Balken, fertigen Zielen bzw. Tests, übersetzten Dateien, Laufzeit und aktueller Datei. Der Balken zählt Ziele, nicht Zeit; die volle Ausgabe steht weiter nur im Protokoll.
- Tests: `erstbau.ps1` baut ohne Angabe nur Programm und Installer. Mit `-MitTests` laufen zusätzlich alle Tests, der Selbsttest und die Messungen; rote Tests verhindern dann das Hochladen. Hochgeladen wird auch ohne Tests (abschalten: `$env:TANZTURNIER_HOCHLADEN = '0'`).
- Vorkompilierte Köpfe (`cmake/VorkompilierteKoepfe.cmake`): bei MSVC an, sonst aus; schaltbar mit `-DTANZTURNIER_PCH=ON|OFF`. Gelten für `kern`, `server`, `druck`, `wdsf` und das Programm. Quellen mit `windows.h` oder C++/WinRT im Programm sind ausgenommen (`src/app/CMakeLists.txt`); neue dort eintragen.
- Lange Pfade: bei tief verschachteltem Projektordner `git config core.longpaths true` und Projekt nahe an `C:\` ablegen.
- Die Anwendung ist ein GUI-Programm (`WIN32`): `--selbsttest` schreibt auf Windows nichts in die Konsole, nur der Exitcode zählt.

### Signieren (Windows)

Ohne Zertifikat bleiben Programm und Installer unsigniert: Windows nennt beim Installieren keinen Herausgeber, SmartScreen warnt, und manche Virenscanner prüfen jede neue Version ausführlich. Eine Signatur gibt allen Versionen denselben Herausgeber. Vertrauen baut sich damit erst mit der Zeit auf, sofort verschwindet die Warnung mit keinem Zertifikat.

Ist `TANZTURNIER_SIGNATUR` gesetzt (Fingerabdruck eines Zertifikats im Speicher des Benutzers), signiert `bauen.ps1` mit `signieren.ps1` sechs Dateien: `tanzturnier.exe`, `Tanzturnier Check-in.exe`, `libomt.dll`, `libvmx.dll`, `Uninstall.exe` und den Installer, je mit Zeitstempel. `erstbau.ps1` signiert nicht.

In GitHub Actions meldet `zertifikat.ps1` den Runner bei Certum an. Vorgesehen ist „Open Source Code Signing in the Cloud“ (49 € am 2026-12-29); das teurere „Standard Code Signing in the Cloud“ geht ohne Änderung am Code genauso.

**Vor dem Kauf klären:** Certum widerruft das Open-Source-Zertifikat, wenn damit kommerziell verbreitete Software signiert wird. Tanzturnier steht unter der EUPL, verkauft aber Lizenzen für das Senden an Verbände. Deshalb vorher schriftlich bei Certum anfragen. Ein Widerruf kann auch schon ausgelieferte Pakete treffen.

**Einrichten**, einmalig:

1. Bei Certum kaufen und die Person nachweisen (Ausweis, Rechnung eines Versorgers mit Anschrift, Adresse des Projekts). Certum verlangt, dass auf der Projektseite erkennbar ist, wie die Person zum Projekt gehört. Im Zertifikat steht „Open Source Developer“ mit ihrem Namen, sichtbar für alle Anwender.
2. Die App SimplySign auf dem Smartphone einrichten. Der QR-Code dabei enthält eine Zeile `otpauth://totp/…`. Ihn vor dem Schließen auch mit einem anderen QR-Leser auslesen und die ganze Zeile im Passwortspeicher sichern.
3. Zwei Secrets im Repository anlegen (GitHub → Settings → Secrets and variables → Actions):

| Secret | Inhalt |
|---|---|
| `CERTUM_EMAIL` | E-Mail-Adresse des SimplySign-Kontos |
| `CERTUM_OTPAUTH` | die ganze Zeile `otpauth://totp/…` aus dem QR-Code |

4. Actions → paket → Run workflow mit „nur bauen“ und System „windows“.

Mit beiden Angaben kann jeder im Namen des Inhabers signieren. Sie nie in Chat, Protokoll oder Repository schreiben; wer im Repository Schreibrechte hat, kann sie über einen geänderten Workflow benutzen. Bei Verdacht das Zertifikat bei Certum widerrufen.

- Fehlt `CERTUM_OTPAUTH`, baut der Workflow unsigniert und zeigt eine Warnung. Ist es gesetzt und die Anmeldung scheitert dreimal, bricht er ab, und kein System bekommt das Update. Notausgang: das Secret löschen und den Lauf wiederholen.
- **Ohne Zertifikat proben:** Ein Lauf von Hand nur für „windows“ nimmt dann ein Wegwerfzertifikat, dem nur der Runner vertraut. So läuft das Signieren aller Dateien samt Zeitstempel und Prüfung nach der Installation. Dieses Paket nicht weitergeben.
- Certum sieht das Anmelden ohne Smartphone nicht vor; `/autologin` von SimplySign Desktop ist nicht dokumentiert. Die Fassung ist deshalb mit Prüfsumme festgelegt. Neue Fassung erst im Probelauf.
- Certum erlaubt 5000 Signaturen im Monat, das sind rund 830 Bauten.
- **Noch nicht gelaufen:** die Anmeldung bei Certum, weil es kein Konto gibt.

### x64 auf Windows für ARM (Parallels auf Apple Silicon)

`erstbau.ps1` und `abhaengigkeiten.ps1` nehmen ohne Angabe immer x64, auch auf Windows für ARM (Cross-Compile mit MSVC); ARM64 nur mit `-Architektur ARM64`. Tests und Selbsttest laufen über die x64-Emulation von Windows 11.

- Zusätzlich nötig: VS-Komponente „MSVC x64/x86-Buildtools“, Qt-Kit „MSVC 2022 64-bit“, OpenSSL Toolkit `Win_x64`. Prüfen und nachinstallieren: `abhaengigkeiten.ps1`.
- Bauordner getrennt je Architektur: `%LOCALAPPDATA%\tanzturnier-bau` (ARM64), `...\tanzturnier-bau-x64` (x64).
- Ergebnis: `build\windows-programm-x64\` neben `build\windows-programm-ARM64\`.
- Grenze: Die Emulation ersetzt keinen Test auf echter x64-Hardware (Leistung, Grafiktreiber, Drucker).

## OMT

Die Pakete enthalten `libomt` und `libvmx` für die Videoausgabe über Open Media Transport. `paket/omt/bauen.sh` (macOS, Linux) und `paket\omt\bauen.ps1` (Windows) bauen beide aus festen Commits; die Paketskripte rufen sie auf, unter Linux das Dockerfile.

- Stände und Prüfsummen: `paket/omt/quellen.txt`. Zum Aktualisieren die drei Commits zusammen wechseln, sie müssen zueinander passen. Bei neuer Fassung des .NET SDK auch die fünf Prüfsummen und `lizenzen/dotnet.txt`.
- Voraussetzung: git und clang, unter Windows zusätzlich Visual Studio 2022. Das .NET SDK (etwa 200 MB) lädt das Skript in einen Hilfsordner und löscht es danach. Ein zweiter Aufruf mit gleichem Stand tut nichts (macOS und Windows: `build/omt`).
- Ohne OMT packen: macOS `PAKET_OMT=0`, Windows `-OhneOmt`, Linux `OMT_ORDNER=` (leer).
- `libvmx` wird anders übersetzt als vom Projekt selbst: AVX2 nur für `vmxcodec_avx2.cpp`. Mit AVX2 überall bricht sie auf Prozessoren ohne AVX2 ab (2026-12-29 mit QEMU, Modell Nehalem, nachgestellt); so gebaut liefert sie dort und auf neuen Prozessoren dieselben Bytes.
- Paket prüfen: `TZ_OMT_PAKET=1 tanzturnier --video-signale omt` sendet ein Bild an sich selbst, empfängt es zurück und vergleicht Farbe und Alpha. Fehlen die Bibliotheken, endet es mit Fehler. Braucht IPv6, unter Linux Avahi. Die CI macht das mit den fertigen Paketen.

## Hintergrundvideo (FFmpeg)

Qt Multimedia spielt unter Linux und Windows mit FFmpeg ab, unter macOS mit AVFoundation (Homebrew baut Qt dort ohne FFmpeg).

- Windows: `windeployqt` legt das FFmpeg aus dem Qt-Installer bei; `bauen.ps1` bricht ab, wenn etwas davon fehlt.
- Linux: Das Dockerfile baut ein schlankes FFmpeg aus dem Quelltextpaket von Debian nach `/opt/ffmpeg-schlank`, `paket.sh` legt es allen Paketen bei. Ohne Hintergrundvideo packen: `FFMPEG_SCHLANK=` (leer). Die Fassung muss zu der passen, gegen die Debians Qt Multimedia gebunden ist (`libavcodec.so.61`).
- Paket prüfen: `TZ_HINTERGRUNDVIDEO=tests/behave/daten/hintergrund.mp4 tanzturnier --video-signale video`. Die CI macht das mit den fertigen Paketen.

## CI

`.github/workflows/paket.yml` testet einmal unter Linux, baut gleichzeitig die Pakete für macOS, Linux, Windows, Android und iOS vom selben Commit und lädt sie gemeinsam hoch, die iOS-App zu TestFlight.

| Job | Ablauf |
|---|---|
| Tests (`ubuntu-24.04`, Container wie oben) | `pruefen.sh pruefung`: alle Tests und Selbsttest, ohne Optimierung übersetzt, weil das schneller geht |
| macOS (`macos-26`) | `paket/mac/paket.sh`, mit Zertifikat signiert und notarisiert; Start aus der DMG ohne Homebrew-Qt, OMT-Probe; `tst_update` spielt das Paket über ein ad hoc signiertes Programm ein |
| Linux (`ubuntu-24.04`, Container wie oben) | `pruefen.sh paket amd64`; `paket/ci/linux-starten.sh` installiert `.deb` auf Debian 13 und `.rpm` auf Fedora 45 und startet das AppImage auf Ubuntu 24.04, je in einem frischen Container, dazu die OMT-Probe |
| Windows (`windows-2022`, Qt 6.8.3) | libcurl aus vcpkg; `bauen.ps1 -OhneTests`, mit Zertifikat signiert; Installer still ausführen, starten, OMT-Probe, deinstallieren |
| Android (`ubuntu-24.04`) | `mobil/android/paket.sh`: Tests der App, signierte APK; das Zertifikat muss das der verteilten App sein |
| iOS (`xcode-27`: macOS 27, Xcode 27) | Tests im Simulator, signierte IPA (`mobil/ios/bauen.sh`) |
| Hochladen | nur wenn Tests, macOS, Linux, Windows und Android grün sind (iOS hält es nicht auf; bekam der Job keinen Rechner, im Lauf „Re-run failed jobs“, dann folgt auch TestFlight): `paket/ci/hochladen.sh` prüft, dass je System genau ein Paket mit derselben Version da ist, lädt mit `paketablage` hoch (das liest jedes Paket zurück) und prüft danach, dass alle Systeme dieselbe Version anbieten |
| TestFlight, TestFlight freigeben | nur bei einem Push auf `main` und nach dem Hochladen: IPA zu Apple, dann Beta-Prüfung und Testergruppe (`digi-app.md`) |

- **Push auf `main`:** baut, testet und bietet die Version allen Anwendern als Update an.
- **Ohne neue Version pushen** (etwa nur Doku): `[skip ci]` in die Nachricht des letzten Commits schreiben, dann startet kein Lauf.
- **Von Hand** (Actions → paket → Run workflow): Ziel `test` lädt in den Unterordner `test` (die iOS-App wird dabei nur gebaut), `nur bauen` lädt nichts hoch. Zur Fehlersuche lässt sich ein einzelnes System wählen. Für alle Anwender lädt ein Lauf von Hand nie hoch.
- **Fehler, die nur auf Mac oder Windows auftreten, findet die CI nicht**, die Tests laufen nur unter Linux. Offen: `tst_netzbetrieb` ist auf dem Mac-Runner rot (meist zu knappe Fristen im Test; `programmversionVomHauptrechner` auch mit längeren, Ursache unbekannt), am eigenen Mac grün. Unter Windows zuletzt `tst_digiverbindungen` rot, der Test ist seitdem korrigiert, dort aber nicht erneut gelaufen.
- Übersetztes und Bibliotheken liegen im Zwischenspeicher von GitHub (Linux, Mac, Android, libcurl für Windows, OMT für Mac und Windows).
- Läufe desselben Zweigs gehen nacheinander. Kommen während eines Laufs mehrere Pushes, baut danach nur der neueste.
- Ist nur das Hochladen gescheitert (Server nicht erreichbar) oder hat GitHub 15 Minuten lang keinen Mac zugeteilt: „Re-run failed jobs“. Dieselbe Version darf noch einmal hochgeladen werden.
- Bei einem roten Lauf bleibt auf dem Server alles, wie es ist.
- Secrets: `TANZTURNIER_LIZENZ_GEHEIMNIS`, `TANZTURNIER_ESV_TOKEN` und `TANZTURNIER_HEATDRAW_TOKEN` bekommt nur der Schritt, der das Paket baut (fehlt einer der beiden letzten, nur eine Warnung); FTP-Zugang und `TANZTURNIER_UPDATE_SCHLUESSEL` nur der Schritt, der hochlädt; `DIGI_KEYSTORE_BASE64` und `DIGI_KEYSTORE_PASSWORT` nur der Schritt, der die APK baut; `DIGI_IOS_*` nur der Schritt, der die Signierung einrichtet; `MAC_P12_*` und `CERTUM_*` nur der Schritt, der das jeweilige Zertifikat einrichtet; `DIGI_ASC_*` nur die Schritte, die mit Apple reden (TestFlight und der Mac-Bau). Fehlt eins, bricht der Lauf ab; nur ohne `MAC_P12_BASE64` und `CERTUM_OTPAUTH` geht es unsigniert weiter.
- Das Repository ist öffentlich. Deshalb: kein Lauf bei Pull Requests, kein `pull_request_target`, Leserechte für den Zugriffsschlüssel, fremde Actions auf einen Commit festgelegt.
- Zeilennummern für Absturzberichte liegen 90 Tage als Artefakt `symbole-…` am Lauf und kommen in kein Paket (`docs/diagnose.md`).
- Die Pakete liegen 7 Tage als Artefakt am Lauf, dazu Bilder des gestarteten Programms (Mac und Windows).

Weitere Workflows, nur von Hand: `optik.yml` (Bilder der Fenster), `mobil.yml` (Digi-App), `build.yml` (nur bauen und testen, mit Qt aus dem Installer; durch `paket.yml` überholt, noch kein erfolgreicher Lauf).

`.github/workflows/quelltext.yml`: zeichnet jede Nacht und von Hand die Grafik „Quelltext im Verlauf“ der `README.md` neu (`werkzeuge/quelltextverlauf.py`). Grafik und Tabelle liegen auf dem Zweig `statistik`, der immer genau einen Commit hat; auf `main` entsteht kein Commit. Als einziger Job darf er dafür in das Repository schreiben; Secrets bekommt er keine.

`.github/workflows/codeql.yml`: Code-Scanning mit CodeQL, montags und von Hand. Ersetzt die Standardeinrichtung von GitHub, deren Autobuild die Android-App unter `mobil/android` nicht findet. In den Einstellungen (Advanced Security → CodeQL analysis) muss dafür „Advanced“ statt „Default“ gewählt sein, sonst lehnt GitHub die Ergebnisse ab.

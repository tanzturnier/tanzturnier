# Release-Schritte – macOS-Paket und Windows-Erstbau

Geprüft am 2026-12-20 im Arbeitsverzeichnis. Der Quellstand blieb unverändert;
es wurden nur Build-Artefakte unter `build/` erzeugt.

## macOS

Aktueller Stand: `build/release-mac-current/tanzturnier-26.1220.1742-macos-arm64.dmg`.
Das DMG ist aus dem neuesten Quellstand erzeugt, 36,4 MB groß; die enthaltene
App ist ad-hoc signiert (`codesign --verify --deep --strict`).

Der Paketbau lief in einem eigenen Ordner:

```text
build/release-mac-final/
```

Erfolgreich:

- CMake-Konfiguration mit AppleClang, Ninja und Homebrew-Qt
- Release-Bau: 115/115 Ninja-Schritte, Linken der App erfolgreich
- App-Kopie nach `build/release-mac-final/paket/Tanzturnier.app`
- `macdeployqt` und Einbetten der Qt-/OpenSSL-Laufzeitbibliotheken
- Ad-hoc-Signatur; `codesign --verify --deep --strict` erfolgreich
- `otool`-Prüfung: keine Verweise auf Homebrew oder Benutzerordner

Nicht abgeschlossen:

- Die DMG-Erzeugung scheitert in dieser macOS-Umgebung mit
  `hdiutil: create failed - Gerät wurde nicht konfiguriert`. Das ist eine
  Einschränkung der verfügbaren Disk-Image-Umgebung, kein Compilerfehler.
- Der Selbsttest der kopierten App ist mit `QT_QPA_PLATFORM=offscreen` nicht
  startfähig, weil das Release-Bundle absichtlich nur den Cocoa-Plattformplug-in
  enthält. Der Versuch endet mit Qt-Fehler „Could not find ... offscreen“;
  dadurch ist der Selbsttest des finalen Bundles nicht als bestanden zu werten.

Beim Kompilieren blieb eine bereits bekannte Warnung in `src/app/demo.cpp`
(ignorierter `nodiscard`-Rückgabewert) bestehen.

## Windows-Skript

`paket/windows/erstbau.ps1` wurde mit PowerShell 7 geparst: **Syntax OK**.

Zusätzlich gibt es jetzt `paket/windows/tanzturnier.nsi`. Der aktuelle
Windows-Paketbau erzeugt mit

```powershell
paket\windows\bauen.ps1 -QtRoot C:\Qt\6.8.3\msvc2022_64 -Installer
```

neben dem ZIP auch eine `*-Installer.exe` (NSIS erforderlich). Die NSIS-Datei
wurde auf macOS mit `makensis` syntaktisch kompiliert. Ein Installer-Artefakt
aus dem vorhandenen älteren ARM64-Windows-Paket liegt unter
`build/windows-programm-ARM64/tanzturnier-0.1.0-windows-arm64-installer.exe`;
es enthält ausdrücklich nicht den allerneuesten Quellstand.

Ein echter Windows-Lauf war auf dem macOS-Arbeitsplatz nicht möglich. Ein
kontrollierter Trockenlauf mit vorgegebenem Bauordner erreichte die
Voraussetzungsprüfung und brach dort erwartbar ab. Es fehlen auf diesem Host:

- Windows-CIM (`Get-CimInstance`)
- Visual Studio/MSVC und `vswhere`
- Windows-Qt-MSVC-Kit
- Windows-OpenSSL-Pfad

Der Bericht des Trockenlaufs liegt unter:

```text
build/windows-protokoll/bericht-20261220-164259.txt
```

Ein Start ohne `-BauOrdner` scheitert zusätzlich schon an der Windows-Variablen
`LOCALAPPDATA`, die macOS nicht setzt. Das Skript ist für Windows gedacht; diese
macOS-Fehler sind keine Aussage über einen Windows-Build.

## Ergebnis

Der aktuelle macOS-App-Bau ist bis zur signierten, abhängigkeitsselbständigen
`.app` erfolgreich. Für die vollständige Release-Abnahme fehlen ein Lauf auf
einem echten Windows-System und ein macOS-System, auf dem `hdiutil` ein
Disk-Image-Gerät konfigurieren darf; außerdem sollte der GUI-Selbsttest aus dem
Bundle mit dem Cocoa-Plug-in auf einem sichtbaren macOS-Desktop erfolgen.

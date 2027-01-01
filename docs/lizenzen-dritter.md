# Lizenzen Dritter

Tanzturnier selbst steht unter der EUPL 1.2 (`LICENSE`). Diese Übersicht nennt fremde Bestandteile und Laufzeiten. Stand 2026-12-24, vor jeder Auslieferung mit dem tatsächlichen Paketinhalt abgleichen.

## Wo die Hinweise stehen

- Im Programm: „Hilfe → Lizenzen Dritter …“ zeigt alle Texte für die laufende Plattform, dazu „Über Qt“.
- Im Paket: Ordner `Lizenzen` neben dem Programm (macOS: `Tanzturnier.app/Contents/Resources/Lizenzen`) mit `LIESMICH.txt` und allen Texten.
- Quelle: `lizenzen/inhalt.tsv` (Datei, Bestandteil, Lizenz, Plattformen) und die Texte in `lizenzen/`. Der Bau (`src/app/CMakeLists.txt`) bettet sie ein, legt den Ordner neben das Programm und schreibt `LIESMICH.txt`. EUPL, Schrift, DeckLink und unter Windows die Bedingungen des Windows App SDK (aus dem NuGet-Paket) holt er aus ihren Quellorten.
- `lizenzen/qt-drittkomponenten.txt` entsteht mit `paket/lizenzen/qt_drittkomponenten.py` aus dem Qt-Quelltext; nach jedem Wechsel der Qt-Fassung neu erzeugen.

Vor einer Auslieferung den Paketinhalt (Bibliotheken im Ordner bzw. in `Contents/Frameworks`) mit `lizenzen/inhalt.tsv` abgleichen. Fehlt eine Bibliothek in der Liste, Text nach `lizenzen/` legen und eine Zeile ergänzen. Die Texte von curl, libssh2, OpenSSL, nghttp2/3, ngtcp2, zstd, Brotli, zlib, ICU, libb2 und MD4C stammen aus den Quellen dieser Projekte (Stand 2026-12-24).

| Bestandteil | Verwendung | Lizenz | Bemerkung |
|---|---|---|---|
| Qt 6 (Core, Gui, Widgets, PrintSupport, Network, WebSockets, Multimedia) | dynamisch gebunden, liegt den Paketen bei | LGPL 3 (oder kommerziell) | Lizenztext und Hinweis beilegen, Austausch der Bibliotheken möglich halten |
| OpenSSL 3 | `src/netz`, `src/update` | Apache 2.0 | liegt den Paketen für macOS und Windows bei, dem AppImage als Ersatz |
| libcurl, libssh2 | Hochladen (optional) | curl-Lizenz, BSD-3-Clause | macOS und Windows mit zlib, nghttp2, unter macOS auch nghttp3, ngtcp2, zstd, Brotli, libidn2 (LGPL 3), gegebenenfalls librtmp (LGPL 2.1); `.rpm` und AppImage nur mit OpenSSL und zlib |
| FFmpeg 7.1 (libavcodec, libavformat, libavutil, libswscale, libswresample) | Hintergrundvideo der Videoausgabe, über Qt Multimedia | LGPL 2.1 oder neuer | Windows: aus dem Qt-Installer. Linux: selbst gebaut (`paket/linux/Dockerfile`), ohne GPL-Teile, nur zum Abspielen. macOS: nicht dabei, dort spielt AVFoundation ab. H.264 und HEVC sind patentbehaftet; ob für die Verbreitung der Decoder eine Lizenz nötig ist, ist nicht geklärt |
| ICU, libb2, double-conversion, PCRE2, MD4C | Linux-Paket, mit Qt mitgenommen | Unicode-3.0, CC0, BSD-3-Clause, BSD-3-Clause, MIT | |
| libjpeg-turbo | Linux-Paket, für das Qt-Bildformat JPEG | IJG und BSD-3-Clause | Text in `qt-drittkomponenten.txt` |
| Microsoft-C++-Laufzeit | Windows | Microsoft Visual C++ Redistributable | Weitergabe erlaubt, kein eigener Hinweistext nötig |
| libsecret | Passwortablage unter Linux (optional) | LGPL 2.1 oder neuer | kommt vom System, im AppImage als Ersatz |
| Bibliotheken aus Debian 13 (glib, X11/xcb, CUPS, GnuTLS, Kerberos …) | nur AppImage, Ordner `ersatz/`, falls sie dem System fehlen; glibc und libstdc++ (GPL 3 mit Laufzeitausnahme) in `grundlage/`, falls die des Systems zu alt sind | je Paket, meist LGPL oder MIT | Rechtehinweise der Debian-Pakete unter `Lizenzen/debian`, von `paket/linux/paket.sh` gesammelt; dynamisch gebunden |
| Schrift Liberation Sans | nur AppImage, zum Drucken | SIL OFL 1.1 | Hinweis unter `Lizenzen/debian` |
| libsquashfuse, Zstandard | Kopf des AppImage, statisch gebunden | BSD-2-Clause, BSD-3-Clause | LZO (GPL) ist bewusst nicht dabei |
| Windows App SDK (WinUI 3) | Oberfläche unter Windows, Laufzeit liegt dem Paket bei | Lizenz von Microsoft | Bedingungen für die Weitergabe der Laufzeit beachten |
| DeckLink-Kopfdateien | `src/extern/decklink` | siehe `src/extern/decklink/LIZENZ.txt` | Treiber wird zur Laufzeit geladen, liegt nicht bei |
| NDI | `src/app/videondi.cpp`, Aufrufe nach den Kopfdateien des SDK | MIT (Kopfdateien) | Laufzeit liegt nicht bei. NDI ist eine Marke der Vizrt NDI AB |
| OMT (Open Media Transport) | `src/app/videoomt.cpp`, Aufrufe nach `libomt.h`; Bibliotheken `libomt` (mit `libomtnet`) und `libvmx` | MIT | liegen den Paketen bei, gebaut von `paket/omt` aus unverändertem Quelltext, zur Laufzeit geladen |
| .NET-Laufzeit | fest in `libomt` enthalten (NativeAOT) | MIT, Bestandteile Dritter je Hinweis | `lizenzen/dotnet.txt`; bei neuer SDK-Fassung in `paket/omt/quellen.txt` abgleichen |
| Schrift Inter 4.0 | Videoeinblendungen | SIL OFL 1.1 | `src/app/assets/schrift/OFL.txt` |
| Schriften Barlow Semi Condensed, Barlow Extra Condensed 1.408 | Grafiksätze der Videoausgabe | SIL OFL 1.1 | `src/app/assets/schrift/OFL-Barlow.txt`, im Paket `lizenzen/barlow-ofl.txt` |
| Grafiken von DTV und WDSF | `src/app/assets/videosaetze` | Rechte bei den Verbänden, nicht EUPL | Mitliefern von DTV und WDSF genehmigt. Eine andere Verwendung braucht deren Zustimmung |
| ESV-JSON-Schemata | Testdaten `tests/daten/esv` | Apache 2.0 | `LICENSE-esv-json-schema.txt` |
| ZXing (core) | nur Digi-App für Android, QR-Film | Apache 2.0 | wie OkHttp |
| OkHttp, AndroidX, Kotlin | nur Digi-App für Android (`mobil/android`) | Apache 2.0 | liegen der APK bei, Lizenztext bei der Verteilung mitgeben |
| Flaggen | `src/app/assets/flaggen` | je Vorlage | Herkunft in der README dort. Nutzungsrecht der Nationenflaggen aus dem WDSF-Dokument vor der Veröffentlichung klären |

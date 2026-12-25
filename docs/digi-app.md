# Digi-App für Wertungsrichter (Android und iOS)

Stand 2026-12-25. Quelltext in `mobil/android` (Kotlin) und `mobil/ios` (Swift). Verteilt wird außerhalb der Stores: APK und IPA.

## Was die App macht

Die App ist eine Hülle um die Digi-Seite des Turnierrechners (`/digi`, siehe `digitale-wertung.md`). Gewertet wird in der Seite, die Oberfläche passt damit immer zur Fassung des Turnierrechners und die App muss selten aktualisiert werden. Die App ergänzt:

- QR-Scan der Adresse oder der persönlichen PIN-Karte, sonst Adresse eintippen
- Sperre: App lässt sich nicht ohne Freigabe-PIN verlassen (Grenzen siehe unten)
- Bildschirm bleibt an, Akkustand geht an den Turnierrechner (im Browser fehlt beides ohne https)
- Ist der Turnierrechner weg, versucht sie es alle drei Sekunden erneut. Eine offene Seite bleibt bei einer Störung stehen, Eingaben liegen wie im Browser auf dem Gerät. Nach einem Neustart der App braucht die Seite den Turnierrechner wieder.
- Geladen werden nur Adressen aus dem Hallennetz (IPv4-Adresse, Rechnername, `.local`), fremde Seiten blockt sie.

## Bedienung für die Turnierleitung

Nach dem Verbinden sperrt sich die App von selbst, danach bei jedem Start.

**Menü öffnen: fünfmal kurz (innerhalb von drei Sekunden) in die Ecke oben links tippen, dann die Freigabe-PIN eingeben.** Dort: zurück zur Wertung, Seite neu laden, anderer Turnierrechner, Sperre für dieses Gerät ab- oder einschalten, App beenden (iOS: freigeben). Nach fünf falschen PINs 30 Sekunden Pause.

Die Freigabe-PIN ist fest eingebaut und auf allen Geräten gleich (`FREIGABE_PIN` in `Kern.kt`, `freigabePin` in `Kern.swift`). Ändern heißt: beide Stellen anpassen und die Apps neu verteilen. Aus der APK lässt sie sich mit Fachkenntnis auslesen; sie schützt vor Versehen und Neugier, nicht vor Angreifern. Mit der PIN des Wertungsrichters hat sie nichts zu tun.

## Wie fest die Sperre ist

| Gerät | Sperre | Was trotzdem geht |
|---|---|---|
| Android, als Vereinsgerät eingerichtet | vollständig: kein Home, keine Übersicht, keine Benachrichtigungen, kein Ausschaltmenü; nach einem Neustart wieder in der App | Ausschalten durch langes Drücken der Hardwaretaste, Werksreset über die Tastenkombination |
| Android, privat | Bildschirm anheften, Android fragt einmal nach | Lösen über die Android-Geste (Zurück und Übersicht halten bzw. hochwischen und halten); das lässt sich nicht abschalten |
| iOS, betreut mit Profil | vollständig, App sperrt und löst selbst | Ausschalten, Zurücksetzen |
| iOS, privat | keine eigene; Geführter Zugriff von Hand (Dreifachklick) | Ende nur mit dem Code des Geführten Zugriffs, nicht mit der Freigabe-PIN |

Mehr erlauben Android und iOS einer App auf einem privaten Gerät nicht.

## Vereinsgerät einrichten: Android

Einmalig je Gerät. Das Gerät muss frisch zurückgesetzt sein und darf **kein Google-Konto** haben, sonst lehnt Android ab.

1. Einrichtungsassistent ohne Konto durchlaufen, WLAN der Veranstaltung eintragen. Auf älteren Geräten Systemupdates einspielen: Die Digi-Seite braucht „Android System WebView“ ab Fassung 86, ohne Konto aktualisiert der Play Store sie nicht. Die App meldet eine zu alte Fassung.
2. Entwickleroptionen und USB-Debugging einschalten, Gerät an den Rechner.
3. App installieren und zum Geräteinhaber machen:

```
adb install tanzturnier-digi.apk
adb shell dpm set-device-owner de.tanzturnier.digi/.Geraeteverwaltung
```

4. USB-Debugging wieder ausschalten (sonst lässt sich die Sperre vom Rechner aus umgehen), App öffnen, verbinden.

Rückgängig: Menü → „Vereinsgerät-Einrichtung entfernen“. Ohne PIN hilft nur der Werksreset.

## Vereinsgerät einrichten: iOS

Braucht einen Mac mit dem Apple Configurator; das iPhone wird dabei gelöscht.

1. Im Configurator „Vorbereiten“ und „Geräte betreuen“ wählen.
2. `mobil/ios/vereinsgeraet.mobileconfig` auf das Gerät laden. Es erlaubt der App den autonomen Einzel-App-Modus. Bei anderer Bundle-ID die Zeile unter `autonomousSingleAppModePermittedAppIDs` anpassen.
3. App installieren, verbinden.

Privates iPhone: Einstellungen → Bedienungshilfen → Geführter Zugriff einschalten und Code setzen. In der App die Seitentaste dreimal drücken.

## Bauen

Workflow **mobil** von Hand starten (GitHub → Actions). Er baut beide Apps und legt sie als Artefakt ab.

Android am eigenen Rechner (JDK 17 oder 21, Android SDK 35): `cd mobil/android && ./gradlew testDebugUnitTest assembleRelease`. iOS auf dem Mac: `mobil/ios/bauen.sh`, Umgebungsvariablen stehen im Kopf der Datei.

### Signierung Android

Schlüssel einmal anlegen und sicher aufheben: Updates nimmt Android nur an, wenn sie mit demselben Schlüssel signiert sind.

```
keytool -genkeypair -keystore digi.jks -alias digi -keyalg RSA -keysize 4096 -validity 10000
base64 -w0 digi.jks
```

| Secret | Inhalt |
|---|---|
| `DIGI_KEYSTORE_BASE64` | Ausgabe von `base64` |
| `DIGI_KEYSTORE_PASSWORT` | Passwort des Schlüsselspeichers |

Von einer Test-APK auf die signierte Fassung zu wechseln geht nur mit Deinstallieren.

### Signierung iOS

| Secret/Variable | Inhalt |
|---|---|
| `DIGI_IOS_P12_BASE64`, `DIGI_IOS_P12_PASSWORT` | Zertifikat „Apple Distribution“ mit privatem Schlüssel |
| `DIGI_IOS_PROFIL_BASE64` | Bereitstellungsprofil, Ad-hoc oder App Store; Team und Bundle-ID liest der Workflow daraus |
| `DIGI_WEBADRESSE` (Variable) | https-Ordner auf dem Spiegelserver, nur Ad-hoc; dann entsteht `install.plist` |

## Verteilen

Android: `mobil/android/paket.sh` baut die signierte APK und lädt sie auf den Download-Server (`updates.md`), danach steht sie auf `https://download.tanzturnier.app`. Braucht `~/digi.jks`, `.env`, JDK 21, Android SDK und Qt. Jeder mit der Adresse kann sie installieren, Android fragt nach der Erlaubnis für unbekannte Quellen.

iOS, Stand der Seiten von Apple am 2026-12-25 ([Web Distribution](https://developer.apple.com/support/web-distribution-eu/), [Unlisted](https://developer.apple.com/support/unlisted-app-distribution/)):

| Weg | Wer kann installieren | Bedingung |
|---|---|---|
| Ad-hoc über den Spiegelserver | nur vorher registrierte Geräte, höchstens 100 iPhones je Jahr | `tanzturnier-digi.ipa` und `install.plist` über https, Link `itms-services://?action=download-manifest&url=https://…/install.plist` |
| TestFlight, öffentlicher Link | bis 10.000 Personen | Beta-Prüfung, jeder Build läuft 90 Tage |
| Nicht gelistete App | jeder mit dem Link | normale App-Prüfung |
| Web Distribution in der EU | jeder in der EU ab iOS 17.5 | Freischaltung durch Apple, Notarisierung jeder Fassung, eine Organisation mit **einem** der Nachweise: anerkannte Gemeinnützigkeit (Gebührenbefreiung), Dun-&-Bradstreet-Risiko „Low“ oder „Below Average“, uneingeschränktes Prüfungstestat der letzten drei Jahre, Börsennotierung, Wagniskapital, Bürgschaft über 1 Mio. USD oder 1 Mio. Erstinstallationen. Provision 5 % nur auf digitale Verkäufe |

## Tests

- `KernTest.kt` und `KernTests.swift`: Adressen, Fehlversuche, Geste; dieselben Fälle auf beiden Seiten. Änderungen immer in beiden nachziehen.
- `AblaufTest.kt`: Start sperrt, Zurück beendet nicht, nur Geste und PIN lösen, Einrichtung als Vereinsgerät.

## Offen

- Kein TLS: Die App spricht wie der Browser Klartext im Hallennetz.
- iOS: mit Xcode auf dem Mac gebaut, eine Wertung von Hand durchgespielt (Rückmeldung vom Anwender, 2026-12-25). Offen: Sperre auf einem betreuten iPhone, Workflow `mobil`.
- Android: Sperre als Vereinsgerät im Emulator geprüft (Android 9: Home, Übersicht, Zurück und fremde Apps blockiert, falsche und richtige PIN, Beenden, nach einem Neustart wieder gesperrt). Probe auf echten Geräten steht aus, ebenso QR-Scan mit Kamera.

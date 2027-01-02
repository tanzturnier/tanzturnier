# Digi-App für Wertungsrichter (Android und iOS)

Stand 2026-12-27. Quelltext in `mobil/android` (Kotlin) und `mobil/ios` (Swift). Verteilt wird Android als APK, iOS über TestFlight.

## Was die App macht

Die App findet den Turnierrechner, sperrt das Gerät und zeigt die Wertungsmaske. Die Maske ist Teil der App (ADR-32), vom Turnierrechner kommen nur Daten. Im Einzelnen:

- Suche: Sie findet alle Turnierrechner im Netz von selbst (Bonjour) und hält zu jedem eine verschlüsselte Verbindung. Kein QR-Scan, keine Adresseingabe. Technik: `digitale-wertung.md`, Abschnitt „Digi-App: Suche und Verbindung“
- Startseite: freigegebene Turniere aller Säle mit einem gemeinsamen PIN-Feld (die Tastatur ist gleich offen), sonst das Logo. Darunter Turnierrechner, Digi-ID, IP-Adresse und Version
- Suchstand: „Sucht Turnierrechner …“, nach 3 s ohne Fund rot „Kein Turnierrechner gefunden“, gesucht wird weiter. Der laufende Streifen zeigt, dass die App sucht oder noch sendet
- Hintergrund von Startseite, Warten und Quittung ist ein Saal mit Parkett und Scheinwerfer (`Buehne.kt`/`Buehne.swift`), der Text steht auf Glastafeln. Das Licht folgt dem Zustand, der Text nennt ihn immer auch: kühl und schwenkend sucht oder sendet, aus ohne Verbindung, warm verbunden oder angekommen. In der Wertung selbst gibt es nur das farbige Kopfband
- Drei Schriftgrade (`GRAD_…`/`Grad`) und Abstände im 8er-Raster (`r()`)
- Hell und dunkel nach der Einstellung des Geräts, in der Wertung unter „Aa“ änderbar
- Farben von Logo und Download-Seite (`Stil` in `Bausteine.kt`/`Bausteine.swift`): Marineblau für Schrift und Eingetragenes, Petrol für den nächsten Schritt und das aktive Feld, Rot für Fehlendes und Fehler, Gold nur für den Haken bei „gesichert“ und „abgesendet“
- Feste Bindung an einen Turnierrechner und feste Zuordnung zu einem Wertungsrichter
- Sperre: App lässt sich nicht ohne Freigabe-PIN verlassen (Grenzen siehe unten)
- Bildschirm bleibt an, Akkustand geht an den Turnierrechner (im Browser fehlt beides ohne https)
- Wertung über https; die App prüft das Zertifikat des Turnierrechners gegen dessen Fingerabdruck
- Ist der Turnierrechner weg, wird weiter gewertet und danach von selbst nachgesendet. Die Maske erscheint auch nach einem Neustart der App ohne Turnierrechner.

## Wertungsmaske

Vorlage ist `/digi`. Diese Funktionen und Sonderfälle der Seite sind übernommen:

- Startseite je Runde mit den Tänzen und ihrem Stand; die Übersicht folgt erst, wenn alle Tänze bestätigt sind
- Kreuze: alle Gruppen eines Tanzes auf einer Seite, nur bei fester Kreuzzahl (`kreuzzahlFest`) je Gruppe eine Seite; Zählleiste
- Plätze als Raster; den letzten Platz können sich mehrere Paare teilen, wenn sie abgebrochen haben (mit Rückfrage). Neben einem Lift bleibt der letzte Platz der Runde wählbar
- „L“ in der Fußzeile jeder DTV-Runde: danach das Paar antippen (`digitale-wertung.md`, „Lift“)
- Absolute Wertung mit Säule je Tanz und Heat: ganze Zahl, dann Bruchteil. Der Bruchteil ist nie vorbelegt. Im Solotanz ein Starter nach dem anderen, beide Werte nebeneinander
- Bestätigen je Tanz oder Heat, Übersicht, Unterschrift, WDSF-Prüfsumme, Countdown
- Formation: erst die Punkte je Wertungsgebiet in Startfolge, daraus vorbelegt Kreuze oder Plätze; Summen an den Tasten, „Punkte ändern“, Rückfrage, wenn die Wertung den Punkten widerspricht (`digitale-wertung.md`, „Punkte je Wertungsgebiet“). Die 0 (Lift) ist gesperrt, wo sie nicht erlaubt ist; die Seite blendet sie aus
- Rückfrage bei abweichender Kreuzzahl, Mängel bei Plätzen, Ablehnungen des Rechners, ausgefallene Paare
- Merkpunkte (WDSF 7.17), wenn der Auftrag `merkpunkte` nennt: Tipp auf die drei Kreise unter der Nummer, 0 bis 3 je Tanz und Paar. Sie bleiben auf dem Gerät und werden nie gesendet. Nennt der Auftrag `merkKreuze` (nicht im Battle), kreuzt ein Tipp auf die Zahl in der Zählleiste die Vorgemerkten an, und bei zu wenigen Kreuzen bietet die Rückfrage das Auffüllen an
- „Paar fehlt“ (WDSF 7.21), wenn der Auftrag `paarMelden` nennt: Startnummer über eigene Ziffern eingeben und melden
- Quittung, Rückkehr nach 10 s oder mit „Fertig“, bei AJS erst nach dem letzten Tanz; keine Rückkehr mit Ungesendetem. Wer sich danach noch einmal anmeldet, geht mit „Zurück zur Startseite“ hinaus
- Korrektur, geänderte und zurückgezogene Runde, neue Freigabe mit Übernahme der Eingaben, verworfener Entwurf
- Verdrängung und Übernahme eines Geräts, Tausch: Der neuere Stand eines anderen Geräts gilt, mit Hinweis
- Altes Digi ohne Netz: Übertragung der offenen Eingaben auf ein anderes Digi per QR-Film, siehe „Digi ohne Netz tauschen“
- Turnierrechner kann nicht speichern: Die Abgabe bleibt ausstehend, die Maske bittet, die Turnierleitung zu holen
- zeigt immer nur die Runde, die der Turnierrechner vorgibt, ohne Auswahl; nächster AJS-Tanz von selbst, Schutz vor Doppeltipp
- Deutsch und Englisch je Wertungsrichter, drei Schriftgrößen, hell und dunkel unter „Aa“

Neu gegenüber der Seite:

- Neustart ohne Turnierrechner, weil auch Auftrag und Sitzung auf dem Gerät liegen
- Meldung, ob App oder Turnierrechner zu alt ist; unbekannte Rundenarten und AJS-Verfahren werden nicht angezeigt
- Warnung, wenn das Gerät nicht speichern kann oder das Zertifikat nicht passt

Eingaben liegen als Dateien im Speicher der App, getrennt nach Turnierrechner (Fingerabdruck), Veranstaltung, Wertungsrichter und Freigabe. Übertragenes löscht die App nach 30 Tagen, Ungesendetes nie.

**Update von einer älteren App:** Noch nicht übertragene Bögen und die Anmeldung aus dem Speicher der WebView zieht die App beim ersten Öffnen desselben Turnierrechners um (`Altbestand.kt`, `Altbestand.swift`). Das geht nur, wenn er unter derselben Adresse erreichbar ist wie vorher, und nicht für Bögen aus sehr alten Fassungen, die keine Veranstaltung nennen. Sicherer ist es, vor dem Update alles abzusenden.

## Ablauf für Wertungsrichter

1. App öffnen. Solange nichts freigegeben ist, steht dort das Logo.
2. Die Turnierleitung gibt die PINs eines Turniers frei, das Turnier erscheint.
3. PIN eingeben. Die App findet selbst heraus, zu welchem Saal sie gehört; passt sie zu mehreren, fragt sie nach.
4. Werten und absenden. 10 s nach der Quittung oder mit „Fertig“ geht es zurück zur Startseite.
5. Für die nächste Runde die PIN neu eingeben, ebenso wenn die Turnierleitung einen Bogen zur Korrektur öffnet.

Ist das Digi einem Wertungsrichter fest zugeordnet, steht sein Name groß auf der Startseite und die Wertung öffnet sich ohne PIN, sobald sie freigegeben ist. Die App fragt nicht nach, ob das Gerät beim Richtigen liegt.

## Digi ohne Netz tauschen

Zuerst prüfen, ob das Digi wieder ins WLAN kommt: Dann sendet es alles von selbst. Sonst:

1. Auf dem Ersatzgerät die PIN des Wertungsrichters eingeben und die Übernahme bestätigen. Das Ersatzgerät braucht WLAN.
2. Auf dem alten Digi „Auf ein anderes Digi übertragen“ antippen: unter „Aa“ oder auf der Seite „Noch nicht übertragen“. Es läuft ein Film aus QR-Codes.
3. Auf dem Ersatzgerät „Wertung vom anderen Digi holen“ antippen (Startseite der Runde oder „Aa“) und die Kamera auf den Film halten. Beim ersten Mal den Zugriff auf die Kamera erlauben.
4. Warten, bis dort steht, dass die Wertung übernommen ist. War sie schon abgesendet, geht sie mit der Unterschrift gleich weiter an den Turnierrechner.

- Hat das Ersatzgerät schon eigene Eingaben, fragt es, ob sie ersetzt werden sollen.
- Klappt das Scannen nicht, stehen die Werte unter dem Film zum Abschreiben.
- Ein Foto oder Video vom Film verrät nichts, er ist verschlüsselt. Die Werte zum Abschreiben darunter sind lesbar.
- Im Browser gibt es den Film nicht. Ist der Bildschirm defekt oder der Akku leer, bleibt der Papierzettel.

Technik: `architektur/digi-kommunikation.md` 6.6a.

## Trainingsmodus

Der Knopf „Trainingsmodus“ steht immer auf der Startseite, auch mit verbundenem Turnierrechner. Sind Turniere freigegeben, steht er klein unter ihnen, abseits der PIN-Eingabe. So lässt sich die App einem Wertungsrichter auch während der Veranstaltung zeigen. Er führt zur Übersicht mit einem Knopf je Wertungsmodus und „Startseite“ zum Zurückgehen:

| Übung | Inhalt |
| --- | --- |
| Kreuze | DTV, Vorrunde in zwei Gruppen |
| Kreuze WDSF | genaue Kreuzzahl, je Gruppe eine Seite, „Paar fehlt“ |
| Plätze | DTV, Endrunde |
| Plätze WDSF | Endrunde, ein Tanz mit Solo |
| Absolute Wertung | AJS, Halbfinale: ein Wert je Paar, Countdown |
| Absolute Wertung mit Solo | AJS, Endrunde: im Solotanz zwei Werte, Paar für Paar |
| AJS 24, Halbfinale | zwei Werte je Paar in Zehnteln, Wahl bei Gleichstand an der Grenze |
| AJS 24, Endrunde | jeder Wert nur einmal, im Solotanz vier Werte |
| Formation, Kreuze / Plätze | erst Punkte je Wertungsgebiet, dann Kreuze oder Plätze |
| Formation, absolute Wertung | AJS, zwei Werte je Formation |

- Gewertet wird mit der echten Maske bis zur Unterschrift, danach geht es zurück zur Übersicht. „Abmelden“ gibt es nicht. Vorzeitig endet eine Übung mit „✕“ im Kopf, nach Rückfrage; ebenso über das Menü der Turnierleitung oder mit einem Neustart der App.
- Jede Seite ist mit „Training: …“ überschrieben. Nichts wird gesendet oder gespeichert.
- Das Turnier geht vor: Sobald eines neu freigegeben wird, erscheint statt der Übersicht die PIN-Eingabe, nach einer laufenden Übung ebenso. War es beim Öffnen des Trainings schon freigegeben, bleibt das Training offen. Öffnet sich auf einem fest zugeordneten Digi die Wertung, bricht sie die Übung ab.
- Die Übungen stehen in `mobil/gemeinsam/training.json` und gelten für beide Apps. Kommt ein Wertungsmodus dazu, gehört dort eine Übung hinein.

## Digis verwalten (Turnierrechner)

**Turnier → Digis …** oder **Alle Geräte …** in „Digis einrichten …“ des Turnierfensters zeigt alle Digis, die sich bei diesem Rechner gemeldet haben:

- Name vergeben („Tablet 3“)
- **Fest binden**: Das Digi hört nur noch auf diesen Rechner. Meldet er sich 60 s nicht, ist es frei; kommt er zurück, gilt die Bindung wieder, außer es wird gerade woanders gewertet. Ein zweiter Rechner sieht „fest zugeordnet bei …“ und kann es nicht wegnehmen.
- **Wertungsrichter zuordnen** bindet das Digi zugleich an diesen Rechner.
- Lösen: am ersten Rechner oder im Menü am Digi.

Die **Digi-ID** (etwa „K7M4“) steht auf der Startseite der App und in der Übersicht. Sie dient nur der Anzeige, intern zählt eine lange Gerätekennung. Vier Zeichen aus 28 ergeben 614.656 IDs: Bei 30 Digis haben mit 0,07 % Wahrscheinlichkeit zwei dieselbe, bei 100 mit 0,8 %. Dann hilft der vergebene Name. Auf iOS übersteht sie eine Neuinstallation (Schlüsselbund), auf Android bei gleichem Signaturschlüssel, nicht aber einen Werksreset.

## Bedienung für die Turnierleitung

Ab der ersten geglückten Verbindung sperrt sich die App von selbst, danach bei jedem Start.

**Menü öffnen: fünfmal kurz (innerhalb von drei Sekunden) in die Ecke oben links tippen, dann die Freigabe-PIN eingeben.** Das geht auch auf der Startseite. Dort: zurück, Wertung verlassen, feste Bindung lösen, Adresse des Turnierrechners (Notlösung, falls die Suche nichts findet; sie steht in der Digi-Übersicht), WLAN-Namen anzeigen, Sperre für dieses Gerät ab- oder einschalten, App beenden (iOS: freigeben). Nach fünf falschen PINs 30 Sekunden Pause.

Die Freigabe-PIN ist fest eingebaut und auf allen Geräten gleich (`FREIGABE_PIN` in `Kern.kt`, `freigabePin` in `Kern.swift`). Ändern heißt: beide Stellen anpassen und die Apps neu verteilen. Aus der APK lässt sie sich mit Fachkenntnis auslesen; sie schützt vor Versehen und Neugier, nicht vor Angreifern. Mit der PIN des Wertungsrichters hat sie nichts zu tun.

## Updates

**Android:** Das Update kommt vom Turnierrechner, das Digi braucht kein Internet. Ein Wertungsrichter soll davon nichts sehen.

1. Tanzturnier lädt die neue App mit seinem Paketvorrat (`updates.md` „Im lokalen Netz teilen“) und gibt sie nie neuer weiter, als es selbst ist.
2. Das verbundene Digi lädt sie still, 128 KB je Sekunde, und nur solange auf keinem Rechner ein Turnier freigegeben ist. Eine laufende Wertung hält den Download an.
3. Den Knopf „Update auf … installieren“ zeigt die Startseite erst, wenn seit **36 Stunden** kein Turnierrechner verbunden war, auch eine Minute Suche keinen findet und keine Wertung ungesendet ist. Funklöcher, Pausen und die Nacht zwischen zwei Turniertagen zählen also nicht. Die 36 Stunden sind eine Annahme (`UPDATE_RUHE_MS` in `Update.kt`).
4. Die Turnierleitung kann jederzeit: Menü (fünfmal in die Ecke, Freigabe-PIN) → „Update installieren“, auch verbunden, nur nicht in einer Wertung.

- Vereinsgerät: installiert ohne Rückfrage, startet danach von selbst und ist wieder gesperrt.
- Privates Gerät: Android fragt beim ersten Mal nach der Erlaubnis, Apps aus dieser Quelle zu installieren, und ob es aktualisieren soll. Google Play Protect kann zusätzlich anbieten, die App zu prüfen; dabei geht sie an Google.
- Es zählt die Unterschrift der App: Ein Paket mit anderem Schlüssel oder älterer Fassung verwirft das Digi, Android lehnt es ebenfalls ab.
- Stände vor dem 1.1.2027 können das noch nicht; sie müssen einmal von Hand aktualisiert werden.

**iOS:** Apple lässt das nicht zu. Updates kommen über TestFlight, samt dessen eigenen Mitteilungen; die App kann sie nicht unterdrücken. Abschalten lassen sie sich in TestFlight und in den Mitteilungs-Einstellungen des Geräts.

## Wie fest die Sperre ist

| Gerät | Sperre | Was trotzdem geht |
|---|---|---|
| Android, als Vereinsgerät eingerichtet | vollständig: kein Home, keine Übersicht, keine Benachrichtigungen, kein Ausschaltmenü; nach einem Neustart wieder in der App | Ausschalten durch langes Drücken der Hardwaretaste, Werksreset über die Tastenkombination |
| Android, privat | Bildschirm anheften, Android fragt einmal nach | Lösen über die Android-Geste (Zurück und Übersicht halten bzw. hochwischen und halten); das lässt sich nicht abschalten |
| iOS, betreut mit Profil | vollständig, App sperrt und löst selbst | Ausschalten, Zurücksetzen |
| iOS, privat | keine eigene; Geführter Zugriff von Hand (Dreifachklick) | Ende nur mit dem Code des Geführten Zugriffs, nicht mit der Freigabe-PIN |

Mehr erlauben Android und iOS einer App auf einem privaten Gerät nicht.

## WLAN-Name und Signalstärke

Beides steht nur in der Digi-Übersicht am Turnierrechner, nicht in der App.

| | Name | Signalstärke |
|---|---|---|
| Android | erst nach Freigabe des Standorts (Menü → „WLAN-Namen anzeigen“); auf Vereinsgeräten von selbst | ja |
| iOS | nur, wenn mit `DIGI_WLANNAME=1` gebaut (`bauen.sh`); braucht in Apples Entwicklerkonto die Berechtigung „Access Wi-Fi Information“ und den Standort | nein, Apple gibt sie nicht heraus |

Beide Systeme behandeln den WLAN-Namen als Standort. Ohne Freigabe steht dort ein Strich, alles andere funktioniert. iOS fragt beim ersten Start außerdem nach dem lokalen Netzwerk; ohne diese Erlaubnis findet die App keinen Turnierrechner.

## Vereinsgerät einrichten: Android

Einmalig je Gerät. Das Gerät muss frisch zurückgesetzt sein und darf **kein Google-Konto** haben, sonst lehnt Android ab.

1. Einrichtungsassistent ohne Konto durchlaufen, WLAN der Veranstaltung eintragen. Android 8 oder neuer genügt, auf die Fassung der „Android System WebView“ kommt es nicht mehr an.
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

Beide Apps baut der Workflow **paket** bei jedem Push auf `main` zusammen mit den Programmpaketen (`bauen.md` „CI“). Für iOS:

1. Job „iOS“: Tests im Simulator (`testen.py`), signierte IPA (`signierung.sh`, `bauen.sh`). Schlägt er fehl, gehen die übrigen Pakete trotzdem hinaus, nur TestFlight entfällt. Startet der Simulator auf dem Rechner von GitHub nicht, versucht `testen.py` es einmal mit einem frischen und nennt dann den Grund; ein gescheiterter Test wird nicht wiederholt.
2. Job „TestFlight“: lädt die IPA zu Apple hoch, sobald die übrigen Pakete auf dem Download-Server liegen.
3. Job „TestFlight freigeben“ (`testflight.py`): wartet auf Apples Verarbeitung, gibt den Build sofort intern frei, reicht zur Beta-Prüfung ein, ordnet der externen Gruppe „Wertungsrichter“ zu. Öffentlicher Link: <https://testflight.apple.com/join/R55pBQ3D>

- Auf der Startseite steht die Versionsnummer des Hauptprogramms (JJ.MMTT.HHMM, Zeitpunkt des Commits), auch in der Digi-Übersicht und in den Hinweisen von TestFlight.
- Bei Apple steht die Version fest im Workflow (`DIGI_FASSUNG`), nur die Buildnummer steigt: Apple prüft den ersten Build jeder neuen Version, weitere meist ohne volle Prüfung.
- Interne Tester bekommen jeden Build ohne Apples Prüfung. Gibt es keine interne Gruppe, legt das Skript „Intern“ mit automatischer Verteilung an. Tester (höchstens 100, nur Personen mit Zugang zum Team in App Store Connect) trägt man dort einmal von Hand ein.
- Prüft Apple noch einen früheren Build, endet der Lauf mit einer Warnung. Nach der Freigabe nur den Job „TestFlight freigeben“ wiederholen.
- Zertifikat und Profil „Digi TestFlight“ laufen am 2027-12-26 ab. Danach beide neu anlegen und die Secrets ersetzen.
- Gebaut wird mit Xcode 27: Ab April 2027 nimmt Apple nur noch Apps mit dem iOS-27-SDK an. Die App läuft weiter ab iOS 15.
- Der WLAN-Name fehlt in diesem Build, das Profil hat Apples Berechtigung dafür nicht.

Workflow **mobil** nur von Hand (GitHub → Actions): baut beide Apps und legt sie als Artefakt ab, dazu Bildschirmbilder der iOS-App (`digi-ios-bilder`).

Android am eigenen Rechner (JDK 17 oder 21, Android SDK 37): `cd mobil/android && ./gradlew testDebugUnitTest assembleRelease`. iOS auf dem Mac: `mobil/ios/bauen.sh`, Umgebungsvariablen stehen im Kopf der Datei.

### Signierung Android

Schlüssel einmal anlegen und sicher aufheben: Updates nimmt Android nur an, wenn sie mit demselben Schlüssel signiert sind.

Verteilt wird mit dem Schlüssel vom 2026-12-26; `mobil/android/paket.sh` prüft sein Zertifikat (`ZERTIFIKAT`). Die Fassung 26.1225.2331 trug einen anderen, sie muss einmal deinstalliert werden.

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
| `DIGI_ASC_P8_BASE64`, `DIGI_ASC_KEY_ID`, `DIGI_ASC_ISSUER_ID` | Team-Schlüssel aus App Store Connect, Rolle „App-Manager“, für die TestFlight-Jobs in `paket` und die Notarisierung des Mac-Pakets (`docs/bauen.md`) |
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

- `KernTest.kt`/`KernTests.swift` (Adressen, Digi-ID, Fehlversuche, Geste) und `ZentraleTest.kt`/`ZentraleTests.swift` (Bindung, 60-s-Regel, PIN-Frage, Startseite, Rückkehr): dieselben Fälle auf beiden Seiten. Änderungen immer in beiden nachziehen.
- `WertungTest.kt`/`WertungTests.swift`: Regeln und Ablauf der Wertung aus `tests/digi-regeln.json` und `tests/digi-ablauf.json`, Dateiablage, Übernahme alter Entwürfe, Texte. Neue Fälle kommen in die JSON-Dateien.
- `FilmTest.kt`/`FilmTests.swift`: QR-Film aus `tests/digi-film.json` (Verschlüsselung, Bilder, Übernahme), Sammler, Tausch ohne Netz. Die Kamera selbst lässt sich nur an echten Geräten prüfen.
- `UpdateTest.kt` (nur Android): Laden in Stücken, Prüfung, Regel für das Angebot; was die Startseite zeigt, prüft `AblaufTest.kt`. Am Turnierrechner `tst_updatespiegel::digiApp` und `tst_digiverbindungen::appUpdate`.
- `TrainingTest.kt`/`TrainingTests.swift`: jede Übung über die Oberfläche bis zur Unterschrift, Vorrang des Turniers. Bilder mit `BILDER` und `TEST_RUNNER_BILDER`.
- `ProbelaufTest.kt`: ganze App gegen zwei `digi_testserver` über TLS. Läuft nur mit `DIGI_TESTSERVER=<Pfad zum Programm>`; mit `BILDER=<Ordner>` legt er Bildschirmbilder ab.
- `AblaufTest.kt`: Start sperrt, Zurück beendet nicht, nur Geste und PIN lösen, Einrichtung als Vereinsgerät, Startseite.
- `AblaufTests.swift`: Startseite; mit `TEST_RUNNER_BILDER=<Ordner>` legt er Bildschirmbilder von Startseite, Kreuzen und Quittung ab.

## Offen

- Auf echten Geräten ist die neue Suche und Verbindung nicht geprüft: Bonjour im Hallen-WLAN (manche Access Points filtern Multicast oder trennen die Geräte voneinander), WLAN ohne Internet, Ausschalten des Bildschirms.
- Android: Suche per Bonjour ungeprüft, der Emulator empfängt kein Multicast. Ungeprüft sind auch mehrere Rechner zugleich, ein falsches Zertifikat, der Dunkelmodus und Android 8 und 9.
- Nur in Tests, nicht von Hand geprüft: Auswahl, wenn eine PIN zu mehreren Sälen passt, und das Lösen der Bindung.
- iOS: WLAN-Name mit Apples Berechtigung ungeprüft.

- iOS: mit Xcode auf dem Mac gebaut, eine Wertung von Hand durchgespielt (Rückmeldung vom Anwender, 2026-12-25), beides noch mit der Webseite. Bau und Simulatortests der eigenen Maske laufen in der CI. Offen: Probelauf von Hand mit der eigenen Maske, Übernahme alter Bögen, Sperre auf einem betreuten iPhone.
- Android: Sperre als Vereinsgerät im Emulator geprüft (Android 9: Home, Übersicht, Zurück und fremde Apps blockiert, falsche und richtige PIN, Beenden, nach einem Neustart wieder gesperrt). Probe auf echten Geräten steht aus.

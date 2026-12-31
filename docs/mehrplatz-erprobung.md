# Mehrplatz – Handprüfung Mac ↔ Windows (Parallels)

Geprüft werden Finden, Verbinden und das Führen eines Turniers am Arbeitsplatz. Der Mac stellt eine Veranstaltung bereit (Hauptrechner), Windows in Parallels verbindet sich als Arbeitsplatz. Was am Arbeitsplatz geht, steht in `hilfe-turniertag.md`.

Die Rollen lassen sich auch tauschen: Windows stellt bereit, der Mac sucht. Die Schritte bleiben gleich.

**Seit 2026-12-20 (Nutzervorgabe „bereitstellung im netzwerk immer“, „kopplungscode brauchen wir aktuell nicht“):**

- Eine **gespeicherte** Veranstaltung, die an einem Rechner offen ist, wird von selbst im Netz bereitgestellt. Es gibt keinen Menüaufruf und kein Fenster.
- Verbunden wird **ohne Kopplungscode**. Der Fingerabdruck wird beim ersten Mal still angeheftet. Nur ein **geänderter** Fingerabdruck wird gemeldet und muss bewusst bestätigt werden.
- Abschalten lässt sich beides im Menü „Netzwerk“: „Veranstaltungen von selbst im Netz bereitstellen“ und „Kopplungscode verlangen“.

> **Sicherheit:** Ohne Kopplungscode kann jedes Gerät im selben Netz mit diesem Programm die Veranstaltung mitlesen, darunter Namen, Vereine und Lizenznummern (DTV-ID, WDSF-ID) der Sportler. Die Verbindung bleibt verschlüsselt, ist aber nicht zugangsbeschränkt. In einem offenen Hallen-WLAN deshalb ein eigenes Turniernetz nutzen oder „Netzwerk → Kopplungscode verlangen“ einschalten.

## 1 Vorbereitung

1. Beide Rechner haben denselben Programmstand (Bau von heute).
2. Netzmodus der Parallels-VM wählen (Parallels: Konfiguration → Hardware → Netzwerk):
   - **Bridged (empfohlen):** Die VM bekommt eine Adresse im echten Netz (z. B. 192.168.x.y) und verhält sich wie ein zweiter Rechner in der Halle. Am Mac mit **Kabel** bridgen, wenn möglich. Über WLAN gebridgt lassen manche Router oder Access Points Multicast oder Broadcast nicht durch („Client-Isolation“, „Multicast-Optimierung“). Dann findet die Suche nichts. Das ist genau der Fall, für den „Adresse von Hand“ gedacht ist.
   - **Shared Network (Standard von Parallels):** Mac und VM liegen in einem virtuellen Netz (meist 10.211.55.x). Der Mac hat dort die Adresse 10.211.55.2. Broadcast in diesem Netz kommt in der Regel an, Multicast meistens auch. Das Programm sendet an beide Wege und an jede Schnittstelle. Findet die Suche trotzdem nichts, die Adresse von Hand nehmen: am Mac die 10.211.55.x-Adresse aus dem Bereitstellungsfenster.
   - **Host-Only:** wie Shared, nur ohne Internet. Für den Test auch geeignet.
3. Ports: UDP **47800** (Suche) und TCP **47801** (Verbindung). Sind sie belegt, lassen sie sich ändern, siehe Abschnitt 6. Updates teilen die Rechner über UDP und TCP **47802** (`updates.md`).
4. Programm **mit Protokoll** starten. Das Protokoll ist wichtig für die Fehlersuche.
   - Mac (Terminal):
     `…/tanzturnier.app/Contents/MacOS/tanzturnier --netzprotokoll ~/Desktop/netz-mac.txt`
   - Windows (Eingabeaufforderung im Programmordner):
     `tanzturnier.exe --netzprotokoll %USERPROFILE%\Desktop\netz-win.txt`

## 2 Hauptrechner (Mac)

1. Eine **gespeicherte** Veranstaltung öffnen, gern eine Beispielveranstaltung ohne echte Personendaten. Ein Menüaufruf ist nicht nötig.
   - Die Demo und ein frischer Import haben noch keine Datei. Die Statusleiste zeigt dann „○ nicht im Netz – erst speichern“. Nach dem Speichern wird die Veranstaltung von selbst bereitgestellt.
   - Für etwa 3 Sekunden steht dort „○ Netz: suche andere Rechner …“. Läuft dieselbe Veranstaltung (gleiche Datei-Kennung, z. B. eine Kopie) schon auf einem anderen Rechner, stellt dieser Rechner **nicht** bereit. Er fragt stattdessen „läuft schon auf ‹Rechner› – als Arbeitsplatz verbinden?“.
2. **Firewall:** Die Abfrage kommt jetzt beim **ersten Öffnen einer gespeicherten Veranstaltung**, unter macOS als „Eingehende Verbindungen erlauben?“. **Erlauben**, sonst finden die Arbeitsplätze nichts.
3. Wer Adresse, QR-Code und Fingerabdruck sehen möchte: Menü **Netzwerk → Bereitstellung im Netz …**. Das Fenster zeigt:
   - den Hinweis „ohne Kopplungscode“; der Code erscheint nur, wenn „Kopplungscode verlangen“ eingeschaltet ist
   - einen QR-Code
   - die Adressen des Mac und der Port
   - der **Fingerabdruck** in Vierergruppen
   - der Verbindungstext `tznetz:1?…`
4. Unten rechts in der Statusleiste erscheint grün: „● Hauptrechner · ‹Veranstaltung› · 0 Arbeitsplatz/-plätze“.

## 3 Arbeitsplatz (Windows)

1. Programm starten. **Die Startauswahl zeigt Veranstaltungen anderer Rechner von selbst** (seit 2026-12-20).
   - Sie stehen unter den lokalen Einträgen, blau mit „⇄“ und in der Spalte Ort mit „Im Netz · Hauptrechner ‹Name›“. Dazu kommen Datum und Stand.
   - **Doppelklick, Enter oder „Öffnen“** verbindet als Arbeitsplatz. Bei Netzeinträgen sind „Umbenennen …“, „Duplizieren“ und „Papierkorb“ gesperrt.
   - Endet die Bereitstellung, verschwindet der Eintrag nach wenigen Sekunden.
   - Liegt dieselbe Veranstaltung auch lokal, zeigt der lokale Eintrag „läuft auf ‹Rechner›“.
   - Die Firewall-Abfrage kommt deshalb schon beim **Programmstart**, weil die Startauswahl im Netz lauscht.
   - Ist der UDP-Port belegt oder gesperrt, steht unter der Liste ein ruhiger Hinweis.

   Der Weg über den Knopf **„Netz / Adresse …“**, früher „Im Netz suchen …“, bleibt für „Adresse von Hand …“. Alternativ geht auch das Menü **Netzwerk → Veranstaltung im Netz suchen …**. Ist dabei an Windows selbst eine gespeicherte Veranstaltung offen, stellt Windows sie von selbst bereit. Die Suche fragt dann, ob diese Bereitstellung beendet werden soll.
2. **Windows-Firewall-Abfrage:** Zugriff erlauben, mindestens für **private Netzwerke**.
   - Ist das Netz der VM als „Öffentlich“ eingestuft, blockiert Windows eingehendes UDP, und die Suche bleibt leer.
   - Dann unter Einstellungen → Netzwerk → Eigenschaften auf **Privat** stellen, oder in der Firewall „Tanzturnier“ für öffentliche Netze freigeben.
3. Nach höchstens etwa 2–4 Sekunden steht die Veranstaltung in der Liste: Name, Datum, Hauptrechner (Name des Mac), Adresse, Stand. Die Liste läuft live mit.
4. **Doppelklick** auf die Zeile oder **Verbinden**. Es gibt keine Rückfrage und keinen Code. Der Fingerabdruck wird still angeheftet und steht im Netzwerkstatus. Ist am Mac „Kopplungscode verlangen“ eingeschaltet, fragt Windows nach dem Code.
5. Erwartet:
   - Die Veranstaltung des Mac erscheint.
   - Oben ein gelber Balken: „Dieses Fenster zeigt nur an; geändert wird am Hauptrechner „‹Mac›“. Ein Turnier lässt sich hier im Turnierfenster führen.“
   - Im Fenstertitel steht „– Arbeitsplatz (nur Ansicht)“.
   - Die Statusleiste ist grün: „● Arbeitsplatz · … · Hauptrechner ‹Mac›“.
   - Am Mac steht „1 Arbeitsplatz/-plätze“.
6. Hauptfenster am Arbeitsplatz prüfen:
   - Menü „Turnier“ sowie „Speichern“ und „Speichern unter“ sind gesperrt.
   - Drucken (Vorschau) geht.
7. Turnier am Arbeitsplatz führen:
   - Doppelklick auf ein Turnier: Das Turnierfenster öffnet sich, am Mac erscheint die Frage „darf Turniere führen?“. Nach „Darf Turniere führen“ verschwindet in Windows der Hinweis „Nur Ansicht“.
   - Einchecken, auslosen und eine Runde eingeben. Am Mac steht der Stand nach etwa 1 Sekunde. Dort öffnet sich dasselbe Turnier nur zur Ansicht.
   - Netzwerkkabel der VM zwei Minuten trennen und weiterwerten: Das Fenster zeigt „Ohne Verbindung …“. Nach dem Verbinden steht alles am Mac.
   - Kabel trennen, weiterwerten, Programm in Windows über den Task-Manager beenden, neu starten, verbinden: Die Wertungen sind am Mac.

## 4 Änderungen und Abbrüche

1. Am Mac etwas ändern, z. B. den Titel oder einen Starter. Spätestens nach etwa 1 Sekunde ist die Änderung in Windows zu sehen, und die gewählte Seite bleibt.
2. **Netzwerkstatus:** Auf die Ampel in der Statusleiste klicken. Zu sehen ist die Liste der Rechner mit Rolle, Zustand, Stand und Version.
3. **Abbruch:** In Parallels das Netzwerkkabel der VM trennen (Geräte → Netzwerk → Verbindung trennen).
   - Windows wird nach einigen Sekunden **rot**, und der Balken zeigt „warten auf Verbindung …“. Es kommt kein Dialog.
   - Währenddessen am Mac etwas ändern.
   - Kabel wieder verbinden: Windows wird gelb, dann grün, und die Änderung ist da (Nachholen).
4. **Mit Code (Option):**
   - Am Mac „Netzwerk → Kopplungscode verlangen“ einschalten. Windows verliert die Verbindung.
   - Neu verbinden: Windows fragt nach dem Code. Er steht am Mac unter Netzwerk → Bereitstellung im Netz.
   - Ein falscher Code führt zur Meldung und erneuten Abfrage.
   - Danach die Option wieder ausschalten.
5. **Ein Rechner, eine Veranstaltung:** Am verbundenen Arbeitsplatz „Bereitstellung im Netz …“ wählen. Erwartet: Ablehnung mit Erklärung.
6. **Kopie öffnen:** Dieselbe Veranstaltungsdatei auf einen zweiten Rechner kopieren und dort öffnen, während der Mac sie bereitstellt. Erwartet: keine zweite Bereitstellung, sondern die Frage „läuft schon … als Arbeitsplatz verbinden?“.
7. **Bereitstellung beenden** am Mac (Netzwerk-Menü oder Bereitstellungsfenster): Windows wird rot. Von selbst stellt der Mac diese Veranstaltung erst nach erneutem Öffnen oder Programmstart wieder bereit. **Veranstaltung schließen** am Mac beendet die Bereitstellung ebenfalls.
8. **Adresse von Hand:**
   - In Windows: suchen → **Adresse von Hand …** → die Mac-Adresse aus dem Bereitstellungsfenster eingeben (z. B. `192.168.1.20` oder `10.211.55.2`). Alternativ den ganzen Verbindungstext `tznetz:1?…` einfügen.
   - Danach ist Windows direkt verbunden.
   - So geht es auch, wenn die Liste leer bleibt.
   - Ist unter der Adresse nichts bereitgestellt, erscheint nach höchstens 6 Sekunden, bei abgewiesener Verbindung sofort, die Meldung „Unter … ist keine Veranstaltung bereitgestellt …“ mit dem Grund. Häufigste Ursachen: Am Mac ist keine gespeicherte Veranstaltung offen, die macOS-Firewall blockiert, oder die Adresse ist falsch.
9. **Fingerabdruck geändert:** Am Mac die Dateien `netz-schluessel.pem` und `netz-zertifikat.pem` im AppData-Ordner umbenennen. Das ist der Ordner `~/Library/Application Support/Tanzturnier/Tanzturnier/`, siehe die Zeile `Start:` im Protokoll. Danach das Programm neu starten und die Veranstaltung wieder öffnen.
   - Windows meldet beim Verbinden „Fingerabdruck geändert“.
   - Nur mit „Alten Fingerabdruck verwerfen …“ und einer zweiten Bestätigung geht es weiter.
   - Danach die alten Dateien zurückbenennen, sonst bleibt der neue Fingerabdruck.
10. **Version des Hauptrechners** (`updates.md`): Braucht zwei freigegebene Paketversionen, beide neuer als 26.1226.1234. Den Mac auf der älteren lassen, Windows auf der neueren.
   - Verbinden: Windows nennt beide Versionen. „Jetzt installieren“, die Frage nach Administratorrechten bestätigen. Erwartet: Windows startet mit der älteren Version neu und ist wieder verbunden.
   - Am Mac die Veranstaltung schließen, aktualisieren und wieder öffnen, Windows dabei nicht anfassen. Erwartet: Rückfrage mit Countdown, nach 60 Sekunden beginnt die Installation und wartet auf die Administratorrechte.
   - Diese einmal ablehnen. Erwartet: Windows startet mit der bisherigen Version, verbindet sich wieder und fragt nicht erneut; „Nach Updates suchen …“ bietet die Version noch an.

## 5 Was mir bei Fehlschlag schicken

1. Die **beiden Protokolldateien** vollständig (`netz-mac.txt`, `netz-win.txt`). Besonders wichtig sind diese Zeilen:
   - `Start:` (Rechner, Datenordner, Ports, Qt- und Systemversion)
   - `UDP-Ankündigung auf Port … gebunden, Multicast …` oder `FEHLER UDP-Port … nicht belegbar`
   - `Eigener Fingerabdruck:`
   - `Automatische Bereitstellung: warte …`, `Bereitgestellt: … ohne Kopplungscode … Adressen …` oder `Nicht von selbst bereitgestellt: … läuft schon auf …` (Mac)
   - `Gefunden: …` (Windows). Fehlt die Zeile, kam keine Ankündigung an: Netzmodus, Firewall oder WLAN.
   - `Sondiere …` und `Sondierung …` (Adresse von Hand)
   - `Verbinde mit …`, `Angemeldet beim Hauptrechner`, `Anmeldung abgelehnt: …`
   - `MELDUNG …`, `FEHLER …`
   - `Stand N gesendet` (Mac) und `Stand N empfangen` (Windows)
   - `Rolle:` und `Ampel:`
2. Netzmodus der VM (Bridged über Kabel oder WLAN, Shared, Host-Only).
3. Adressen beider Seiten:
   - Windows: `ipconfig`
   - Mac: `ifconfig | grep "inet "`
4. Bei Windows: Netzwerkprofil (Privat oder Öffentlich) und ob die Firewall-Abfrage kam und was gewählt wurde.
5. Die Konsolenausgabe mit den Zeilen `Netz: … TLS-Backend …`, falls die Verbindung an TLS scheitert. Hintergrund: Unter Windows auf ARM gibt es nur Schannel, siehe arc42 R23.

## 6 Ports und zwei Instanzen auf einem Rechner

- Andere Ports: `--netz-port-ankuendigung N` (UDP) und `--netz-port-dienst N` (TCP). Alle Rechner einer Veranstaltung brauchen **denselben** UDP-Port. Den TCP-Port übermittelt die Ankündigung bzw. der Verbindungstext.
- Zwei Instanzen auf einem Mac zum Ausprobieren brauchen
  - denselben UDP-Port,
  - verschiedene TCP-Ports,
  - verschiedene Datenordner, sonst haben beide dieselbe Rechnerkennung.

  Beispiel:
  - Instanz 1: `--netz-datenordner /tmp/tz-a --netz-port-ankuendigung 47910 --netz-port-dienst 47911 --netz-rechnername A`
  - Instanz 2: `--netz-datenordner /tmp/tz-b --netz-port-ankuendigung 47910 --netz-port-dienst 47912 --netz-rechnername B`
- Einstellungen des Rechners stehen in `netz.json` im Datenordner. Dort liegen Rechnername, Rechnerkennung, angeheftete Fingerabdrücke, die beiden Schalter `vonSelbstBereitstellen` und `kopplungscodeVerlangen` und, nur mit Code-Option, die Kopplungscodes (Rechte 0600). Der Rechnername lässt sich dort ändern. Vorgabe ist der Name des Rechners im Netz.

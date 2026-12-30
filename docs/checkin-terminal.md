# Check-in-Terminal (Self-Service)

An einem Terminal checken sich Paare selbst ein. Es ist eine Seite im Browser, die der Hauptrechner ausliefert: Tablet, Notebook oder Rechner im Turniernetz genügen, installiert wird nichts. Gebucht wird am Hauptrechner, das Terminal speichert keine Meldedaten.

Für Helfer am Schalter gibt es „Tanzturnier Check-in“ (`docs/hilfe-turniertag.md`). Damit gehen auch Startgeld, Nachmeldung und Abmeldung.

## Einrichten

1. Am Hauptrechner die Veranstaltung öffnen und „Turnier → Check-in-Terminal …“ wählen.
2. Am Terminal die angezeigte Adresse öffnen (`http://<Hauptrechner>:<Port>/checkin`) und den Kopplungscode eingeben.
3. Den Browser in den Vollbildmodus bringen. Verlassen lässt sich die Seite nur im Kioskmodus oder mit geführtem Zugriff nicht.

Die Kopplung gilt bis 5 Uhr am Morgen nach dem letzten Veranstaltungstag. Sie endet auch, wenn das Programm am Hauptrechner neu startet oder eine andere Veranstaltung geöffnet wird; dann den neuen Code eingeben. Gekoppelte Geräte stehen im selben Fenster und lassen sich dort abmelden; danach gilt ein neuer Code, die übrigen Geräte bleiben gekoppelt.

Einchecken geht nur für Turniere des heutigen Tages. Wer das Terminal am Vorabend aufbaut, findet dort noch niemanden.

Vollbild:

| Gerät | Weg |
|---|---|
| Windows | Edge öffnen, koppeln, F11. Abgeschottet: `msedge --kiosk <Adresse> --edge-kiosk-type=fullscreen`, beenden mit Alt+F4 |
| iPad | Safari, dann „Bedienungshilfen → Geführter Zugriff“ |
| Android | Chrome, dann die App in den Einstellungen anheften |
| Linux | `chromium --kiosk <Adresse>` |

Im Kioskmodus läuft Edge immer als InPrivate-Sitzung. Die Kopplung überlebt dort das Neuladen der Seite, nicht aber das Schließen des Browsers; danach den Code neu eingeben. Die Wege sind an echten Geräten **nicht geprüft**.

## Ablauf am Terminal

Suchen, Turniere bestätigen, fertig. Gesucht wird nach Nachname, Startnummer, ID-Nummer oder dem gedruckten Code (siehe „Gedruckter Code“). Ein Handscanner funktioniert ohne Einrichtung, er tippt wie eine Tastatur. Umlaute sind egal: „Mueller“ findet „Müller“. Passen mehrere Paare, zeigt das Terminal bis zu sechs mit Name und Verein; bei mehr verlangt es eine genauere Eingabe. Tanzt ein Paar an diesem Tag mehrere Turniere, sind alle vorausgewählt.

Nach dem Check-in springt die Seite nach 12 s zurück, sonst nach 40 s ohne Bedienung. Der Knopf oben rechts schaltet auf Englisch um, bis zur nächsten Rückkehr.

## Was an den Schalter geht

Das Terminal vermerkt nur Anwesenheit. Es verweist an den Schalter, wenn

- das Startgeld offen ist (abschaltbar, siehe unten),
- das Paar schon als fehlend vermerkt ist,
- die erste Runde des Turniers angelegt ist,
- jemand für heute nicht gemeldet ist,
- sich ein Wertungsrichter meldet.

Rückgängig machen lässt sich ein Check-in nur am Hauptrechner oder am Schalter.

## Einstellungen

Sie gelten sofort und bleiben am Hauptrechner gespeichert.

| Einstellung | Vorgabe | Wirkung |
|---|---|---|
| Nur mit ID-Nummer oder gedrucktem Code suchen | aus | Name und Startnummer finden nichts. Wer nur den Namen eines Paars kennt, kann es nicht einchecken. Codes aus Listen von vor dem 28.12.2026 gelten dann am Terminal nicht, bitte neu drucken |
| Auch mit offenem Startgeld einchecken lassen | aus | Das Paar wird eingecheckt und am Ende an das Startgeld erinnert |
| Hinweis nach dem Check-in | leer | Freier Text auf der letzten Seite, z. B. wo es die Startnummern gibt |

## Zugriff und Daten

- Ohne Kopplung antworten die Terminal-Adressen (`/api/terminal/…`) mit 401 und leerem Inhalt. Fünf falsche Codes sperren die Adresse für 30 s (`leitungszugang.*`).
- Terminal und Tablet der Turnierleitung haben getrennte Codes und Sitzungen. Ein Terminal kann keine Wertungen lesen.
- Die Seite bekommt Name, Verein, Startnummer, die Turniere des Tages mit Stand und Uhrzeit des Check-ins, den Grund für den Schalter (auch „Abwesenheit vermerkt“) und ob Startgeld offen ist. Beträge und ID-Nummern bekommt sie nicht.
- Startlisten mit Name, Verein und Startnummer liefert derselbe Webserver ohnehin offen, etwa für den Saalmonitor. Ohne „Nur mit ID-Nummer …“ kann deshalb jeder am Terminal jedes Paar einchecken.
- Mit dieser Einstellung zählen nur ID-Nummern und Codes mit gültigem Zusatz (siehe unten). Beides kann weitergegeben oder abfotografiert werden. Ausweise prüft nur der Schalter.
- Zeigen und einchecken lässt das Terminal nur Paare aus der letzten Suche derselben Sitzung.
- Die Verbindung ist wie bei allen Browserseiten des Programms **nicht verschlüsselt** (HTTP). Wer im selben Netz mitliest, sieht Namen und die Kennung der Sitzung und kann damit vom eigenen Gerät aus suchen und einchecken. Das Turniernetz gehört deshalb nicht ins offene Gäste-WLAN.
- Eingaben gehen im Rumpf der Anfrage, nicht in der Adresse.

## Gedruckter Code

Der Code auf der Check-in-Liste lautet zum Beispiel `TZ-S-17KRMTX`: laufende Nummer und fünf Buchstaben. Die Buchstaben folgen aus einem Geheimnis, das in der Veranstaltungsdatei steht (`checkin.codeSchluessel`), und lassen sich ohne die Datei nicht berechnen. Es gibt rund 2,5 Millionen Möglichkeiten je Paar.

Bei älteren Dateien entsteht das Geheimnis am Hauptrechner, sobald dort Codes gedruckt oder Terminals gekoppelt werden. Druckt vorher ein Arbeitsplatz die Liste, fehlen die Buchstaben.

Eine Liste von früher hat Codes ohne Buchstaben (`TZ-S-17`). Sie gelten am Schalter weiter, am Terminal nur ohne „Nur mit ID-Nummer …“. Ein falscher Zusatz gilt nirgends. „Speichern unter“ behält das Geheimnis, eine duplizierte Veranstaltung bekommt ein neues; dort gelten die Codes des Originals nicht.

## Technik

- Seite: `src/server/web/checkin.*`, Regeln: `src/server/checkinterminal.*`, Routen: `Webserver::routenTerminal`.
- Gebucht wird über `Webserver::bucheCheckin` als `Checkinbuchung`, wie von einem Check-in-Arbeitsplatz, auch in Turniere, die ein anderer Rechner hält (`docs/architektur/mehrplatz.md` §5.3).
- Antwortet der Hauptrechner nicht innerhalb von 8 s, meldet das Terminal keinen Erfolg und schickt an den Schalter. Kam die Buchung doch an, zeigt die nächste Suche „eingecheckt“.
- Tests: `tst_terminal`, `tst_netzbetrieb::checkinDesHauptrechnersInFremdGehaltenesTurnier`, Selbsttest. Von Hand: `monitor_testserver`, Seite `/checkin`, Code `TESTCODE`.

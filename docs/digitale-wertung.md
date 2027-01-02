# Digitale Wertung („Digis“)

Wertungsrichter werten auf dem eigenen Handy oder Tablet, in der Digi-App oder im Browser. Der Browserweg ist unverschlüsselt und deshalb ab Werk aus; er wird in „Digis einrichten …“ erlaubt. Der Turnierrechner nimmt die Bögen an.
Mit der App für Android und iOS geht es verschlüsselt und mit Sperre gegen Verlassen (`digi-app.md`). Sie bringt dafür eine eigene Maske mit.
Architektur der Kommunikation zwischen Digi und Turnierrechner: `architektur/digi-kommunikation.md`.

## Im Turnierfenster

Im Turnierfenster unter **Digis einrichten …** die passende Netzwerkadresse wählen. Den QR-Code mit den Geräten scannen und die PINs über **PINs anzeigen** kurz einblenden. Beim Schließen des Dialogs werden sie ausgeblendet. **Digis …** zeigt die gemeldeten Geräte (`digi-app.md`).

**PINs freigeben** genügt einmal je Turnier, für die App wie für den Browser. Danach öffnet sich jede Runde von selbst für die eingeteilten Wertungsrichter, sobald der Ablauf bei „Wertungen erfassen“ steht; eine eigene Freigabe oder Sperre je Runde gibt es seit 2026-12-27 nicht mehr. Bei absoluter Wertung (AJS) öffnet sich der erste Tanz, die weiteren gibt **Tanz freigeben** im Takt der Musik frei. Kreuzrunden benötigen Einzelkreuze. Der erste übernommene Bogen markiert die Runde als digital. Bereits manuell ausgefüllte Zettel sind vor Überschreiben geschützt. Die Tabelle zeigt Verbindung, Kontakt, Akku, Tanzfortschritt und erfasste Bögen. **PIN-Freigabe zurücknehmen** beendet die Annahme, auch für schon angemeldete Geräte; die Bögen bleiben erhalten und stehen nach erneuter Freigabe wieder da.

Für eine Korrektur die Zeile auswählen, **Erneut freigeben …** anklicken, **Name am Turnierrechner** und **Begründung** (Pflicht) eintragen und bestätigen. Die bisherige Spalte wird aus der Wertung entfernt und der Bogen am Gerät zur Bearbeitung geöffnet. Erst die erneute Abgabe übernimmt die Werte wieder. Über **Zur Wertung im Ablauf** die Eingaben kontrollieren und mit **Weiter** auswerten. Beim Schrittwechsel endet die Freigabe.

**WR-PIN-Liste drucken …** öffnet die Vorschau: je Wertungsrichter eine Karte zum Ausschneiden mit Kürzel, Name, PIN und persönlichem QR-Code (gewählte Adresse + Einmal-Token; nach einer Anmeldung gilt nur noch die PIN). **Protokoll …** zeigt das Protokoll der digitalen Wertung mit Filter nach Wertungsrichter und Runde, das Ergebnis der Kettenprüfung und **Drucken …** („Protokoll der digitalen Wertung“ je Runde, über die Vorschau).

**Wertungsbögen drucken …** druckt die digital abgegebenen Bögen der laufenden Runde: je Wertungsrichter die Wertungen, die Uhrzeit der Abgabe, die WDSF-Prüfsumme und die am Gerät geleistete Unterschrift über der Linie. Ohne Unterschrift bleibt die Linie leer und kann von Hand unterschrieben werden.

**Countdown (nur AJS):** Unter der Tanzwahl die Sekunden prüfen und mit der Musik **Starten** drücken. Vorbelegt ist die Musikdauer nach dem Handbuch der WDSF: 1:50, bis 14 Paare 1:45, im Finale Solo 1:05 und Gruppe 1:45. Alle Geräte zeigen dieselbe Restzeit, die letzten 15 Sekunden rot. Der Countdown ist nur eine Anzeige: Er sperrt keine Eingabe und wird nicht gespeichert.

### Dauerhafter Zustand und Neustart (R4)

Sobald die Veranstaltung in einer Datei liegt, schreibt der Turnierrechner den Digi-Zustand daneben, in den Unterordner der Veranstaltung (`<name>/`, arc42 ADR-35):

| Datei | Inhalt |
|---|---|
| `<name>.digi` | PINs, Einmal-Tokens, Sitzungen, Freigaben (ID + Fingerabdruck), Entwürfe mit Revision und Gerät, abgesendete Bögen mit Zeit und Gerät, Anker des Protokolls (letzte Nummer, letzter Hash) |
| `<name>.digiprotokoll` | Protokoll der digitalen Wertung, nur anhängend (siehe unten) |

- `.digi` wird atomar ersetzt (`QSaveFile`), entprellt höchstens 250 ms nach einer Änderung; Absenden, Freigabe, Sperre, Entsperren und neue PINs sofort. Beim Beenden und beim Veranstaltungswechsel wird Ausstehendes noch geschrieben. Eine Abgabe wird erst quittiert, wenn sie in der Datei steht; nach einem Schreibfehler versucht es der Rechner alle 2 s erneut.
- Neustart oder erneutes Öffnen: PINs, Freigaben (gleiche Freigabe-ID), Entwürfe, abgesendete Bögen und Sitzungen sind wieder da. Geräte arbeiten ohne neue Anmeldung weiter; ein Browser-Entwurf (localStorage, Schlüssel mit Freigabe-ID) wird automatisch wieder zugeordnet. Ein neuerer lokaler Entwurf gewinnt über die Revision, ein älterer wird abgelehnt (`veraltet`). Hat der Rechner einen Entwurf quittiert, aber vor dem Schreiben verloren, sendet das Gerät ihn beim nächsten Abgleich erneut.
- Fehlt nach einem Absturz ein abgesendeter Bogen in der Veranstaltungsdatei, holt das Programm ihn beim Öffnen nach (gleiche Prüfungen wie beim Absenden, Eintrag `nachgeholt`).
- Veranstaltungswechsel und Öffnen laden den Zustand der Veranstaltung. Speichern lädt nie: erstes Speichern und „Speichern unter“ nehmen Zustand und Protokoll an den Namen mit; vorhandene (auch verwaiste) Begleitdateien am Ziel werden in `*.ersetzt-<zeit>` umbenannt. „In den Papierkorb“ in der Auswahl nimmt den Unterordner mit, bei einzeln liegenden Dateien `.digi` und `.digiprotokoll`.
- Ohne Datei (neue, noch nie gespeicherte Veranstaltung) bleibt der Zustand im Speicher und wird beim ersten Speichern samt Protokoll angelegt.
- Eine unlesbare `.digi` wird in `*.defekt-<zeit>` umbenannt, nie überschrieben; „Digis einrichten …“ und die Ansicht „Digis“ zeigen den Hinweis.
- WDSF-Prüfsummen (7.23) stehen in `.digi` nur verschlüsselt, Feld `summen`: je Wertungsrichter ein Block, AES-256-GCM, Schlüssel per PBKDF2-HMAC-SHA-256 (100 000 Runden) aus seiner PIN. Ein veränderter Block wird beim Laden verworfen und gemeldet. Das Protokoll nennt sie nicht mehr. Weil die PINs in derselben Datei stehen, schützt das nicht vor jemandem mit Zugriff auf den Turnierrechner. Ältere Dateien mit Klartext werden weiter gelesen.
- PINs stehen im Klartext in `.digi` (die WR-PIN-Liste muss jederzeit neu druckbar sein), die Datei wird nur für den Besitzer les- und schreibbar angelegt (unter Windows wirkungslos). Begleitdateien nicht mit der Veranstaltung weitergeben.

### Protokoll der digitalen Wertung (R17)

Eine JSON-Zeile je Ereignis mit `nr` (laufend), `zeit` (ISO mit Millisekunden und Zone), `ms`, `art`, `text` (lesbar) und `vorher` (SHA-256 über die Rohbytes der Vorzeile). Ereignisse:

| `art` | Inhalt |
|---|---|
| `anmeldung`, `anmeldung_fehlgeschlagen`, `anmeldung_gesperrt`, `anmeldung_abgewiesen`, `abmeldung` | Wertungsrichter, Weg (PIN/QR), Gerätekennung, Adresse, Fehlversuch-Nr.; eingegebene PINs/Tokens nie |
| `verdraengt` | altes und neues Gerät mit Adresse |
| `paar_fehlt`, `bogen_angepasst` | am Gerät gemeldetes Paar; offener Bogen nach neuen Paaren erweitert (Werte bleiben, Bestätigungen entfallen) |
| `freigabe`, `freigabe_ersetzt`, `sperre`, `bogen_verworfen` | Runde, Freigabe-ID, Fingerabdruck; verworfene Bögen mit Werten |
| `entwurf` | Revision, Zahl gesetzter Werte, Änderung je Zelle `{tanz, startnummer, alt, neu}` |
| `absendung`, `korrektur` | vollständiger Bogen und `pruefsumme` (`sha256:` über den kompakten Bogen), bestätigte Abweichung |
| `entsperrt` | `wer` (Name am Turnierrechner) und `begruendung` (Pflicht) |
| `handaenderung` | additiv 2026-12-29: Ein abgegebener und übernommener Bogen weicht in der Runde neu ab. `aenderungen` je Zelle `{tanz (Index), startnummer, alt, neu}` mit `alt`/`neu` = `{wert, wert2?, lift?}`, `wer` (Anmeldename am Turnierrechner oder „Rechner …“ im Mehrplatzbetrieb), `beimLaden`: erst beim Öffnen der Datei bemerkt, `wer` leer |
| `runde_ersetzt` | additiv 2026-12-29: Runde storniert oder an derselben Stelle neu angelegt, `boegen` = Zahl der abgegebenen Bögen. Sie zählen nicht zur neuen Runde und werden aus `.digi` entfernt, damit dort neu abgegeben werden kann; die Werte stehen weiter in `absendung` |
| `uebernahme`, `nachgeholt` | Übernahme ins Veranstaltungsmodell ja/nein |
| `abgabe_nicht_gespeichert` | Abgabe wegen eines Schreibfehlers nicht angenommen, einmal je Störung |
| `digi_bindungen_geloest` | Ablage stammt von einem anderen Rechner, Zahl der gelösten Zuordnungen |
| `ablage_*`, `pins_neu`, `protokoll_abgerissen` | Anlegen/Laden/Umzug der Ablage samt Prüfergebnis, neue PINs, beim Absturz abgerissene Zeile (abgetrennt, Inhalt base64 aufbewahrt) |

`pruefeDigiProtokoll(inhalt, ankerNr, ankerHash)` prüft die Kette: geänderte, entfernte oder eingefügte Zeilen fallen an der Folgezeile auf, ein abgeschnittenes oder geändertes Ende über den Anker in `.digi`. Geprüft wird beim Laden (ein Befund wird in `.digi` vermerkt und bleibt bei jeder späteren Prüfung sichtbar, auch nachdem stimmig weitergeschrieben wurde; eine beim Absturz abgerissene letzte Zeile gilt nicht als Befund), beim Öffnen des Protokolls und beim Drucken. Grenze: Wer beide Dateien gemeinsam neu schreibt, kann eine stimmige Kette erzeugen (keine Signatur, siehe arc42 R17).

### Abgleich der digitalen Wertung

Die Liste „Abgleich der digitalen Wertung“ (`digi-abgleich`, „Listen drucken“, Ebene Turnier) zeigt für jede Runde, ob die gültigen Wertungen mit dem jeweils letzten abgegebenen Bogen übereinstimmen. Rechenweg: `src/kern/digivergleich.*`, Daten: `DigiDienst::vergleichsdaten()` (`src/server/digiabgleich.cpp`), Blatt: `src/druck/digilisten.cpp`.

- Verglichen wird Zelle für Zelle, auch Lifts und bei der absoluten Wertung beide Werte. Ohne Unterschied steht dort „keine Abweichung“ mit der Zahl der verglichenen Bögen.
- Nicht verglichen und getrennt ausgewiesen sind Papierwertungen, fehlende Digi-Daten, nicht übernommene Bögen, Bögen mit inzwischen geänderten Tänzen oder Startnummern und bei der absoluten Wertung ausgefallene Wertungsrichter. „Vom Papier“ steht nur da, wenn das Protokoll lückenlos ist, sonst „liegt nicht vor“.
- Die Reihenfolge richtet sich nach der laufenden Nummer im Protokoll, nicht nach der Uhr.
- Bögen stornierter oder neu angelegter Runden zählen nicht mit; das Blatt nennt ihre Zahl.
- Korrekturen am Gerät nach dem Öffnen stehen mit Name, Begründung und beiden Fassungen in einer eigenen Tabelle, ebenso Änderungen am Turnierrechner, die nicht mehr gelten.
- Wird ein geöffneter Bogen am Turnierrechner zu Ende erfasst, nennt das Blatt den Zeitpunkt des Öffnens als „nach …“. Wer die Werte eingegeben hat, ist nicht festgehalten.
- Änderungen am Turnierrechner hält der Dienst seit 2026-12-29 bei jeder Übergabe der Veranstaltung fest (`pruefeHandaenderungen`, höchstens 0,3 s nach der Eingabe). Einen Grund fragt das Programm dabei nicht ab. Bei älteren Veranstaltungen und Änderungen außerhalb des Programms steht der Unterschied im Bericht, Name und Zeitpunkt fehlen; das Blatt sagt das.
- Die Daten liegen nur am Hauptrechner. Der Bericht ist vertraulich und erscheint nicht in Saalmonitor, HTML-Export oder Videoausgabe.

## Ablauf

1. Der Turnierrechner startet den eingebauten Webserver (HTTP auf Port P, WebSocket auf P+1).
2. Auf dem Turnierrechner unter `http://localhost:P/verwaltung/digis`:
   - QR-Code der Server-Adresse (alle LAN-Adressen, die bevorzugte zuerst, VPN-Tunnel zuletzt),
   - WR-PIN-Liste mit je einem QR-Code pro Wertungsrichter (Adresse + Einmal-Token),
   - PINs je Turnier freigeben, Stand der Runden, nächster AJS-Tanz,
   - Gerätestatus.
3. Der Wertungsrichter scannt den QR-Code mit der normalen Kamera-App, die Seite `/digi` öffnet sich.
   - Persönlicher QR-Code: sofort angemeldet.
   - Adress-QR-Code oder Adresse von Hand eingetippt: PIN (6 Ziffern) auf der eigenen Zifferntastatur der Seite eingeben.
4. Ist der Wertungsrichter schon auf einem anderen Gerät angemeldet, fragt die Seite nach. Erst nach „Dieses Gerät übernehmen“ wird das alte Gerät abgemeldet; es zeigt dann einen Hinweis. Ist das andere Gerät gerade verbunden, ist „Abbrechen“ die Haupttaste: Dann ist eher die PIN vertippt.
5. Mit „Wertungen erfassen“ im Ablauf öffnet der Turnierrechner die Runde, sofern die PINs des Turniers freigegeben sind. Das Gerät fragt alle 3 s nach und zeigt sie an.
   - Eine Auswahl gibt es auf dem Gerät nicht: Es zeigt immer genau die eine Runde, die der Turnierrechner vorgibt (`DigiDienst::vorgabe`).
   - Sind mehrere Runden freigegeben, gilt je Wertungsrichter: Eine begonnene Runde bleibt bis zum Absenden. Danach folgt eine zur Korrektur geöffnete, dann die am längsten freigegebene offene.
   - Hat der Turnierrechner die Wertung schon vom Papier und ist am Gerät nichts eingetragen, wird die Runde übergangen.
   - Nach dem Absenden bleibt die Quittung stehen. Wartet schon eine Runde, führt „Zur nächsten Runde“ dorthin, im Browser nach 10 s von selbst.
   - Wo nichts mehr zu werten ist (keine Runde frei, geänderte Runde oder erneute Anmeldung nach der letzten Abgabe), steht der Weg hinaus gleich da: im Browser „Abmelden“, in der App „Zurück zur Startseite“. Mit Ungesendetem fehlt er. Ein fest zugeordnetes Digi meldet sich danach von selbst wieder an, solange die Freigabe steht.
   - Während ein Finger aufliegt, bauen Browser und App die Maske nicht neu auf, sonst ginge der Tipp verloren. Ist inzwischen etwas anderes dran, etwa weil die Runde gesperrt wurde, wechselt die Anzeige sofort und der Tipp gilt nicht.
   - Annahme: Mehr als eine offene Runde ist die Ausnahme. Eine begonnene Runde verlässt ein Gerät, wenn der Ablauf weitergeht oder die PIN-Freigabe zurückgenommen wird.
   - Eine neue Runde beginnt mit ihrer Startseite: Turnier, Runde, Zahl der Paare, verlangte Kreuze oder Plätze, der Wertungsrichter und die Tänze mit ihrem Stand. Offene Tänze lassen sich in beliebiger Reihenfolge antippen. Wer schon gewertet hat, landet gleich im Tanz; AJS hat keine Startseite.
6. Kreuzrunde:
   - alle Gruppen eines Tanzes untereinander auf einer Seite, je Gruppe ein Band mit der Zahl der noch tanzenden Paare (gespeicherte Auslosung, sonst eine Gruppe nach Nummern). Nur bei fester Kreuzzahl (`kreuzzahlFest`, WDSF) je Gruppe eine Seite, dazwischen geht es frei vor und zurück, ab drei Gruppen auch direkt über die Leiste mit den Gruppennummern,
   - große Nummernfelder im Raster, ein Tipp setzt oder entfernt das Kreuz; Zahl der Paare und der Weiterkommenden,
   - Zählleiste unten: verlangte Kreuze, mit Merkpunkten vorgemerkte Paare ohne Kreuz (je 1, 2 und 3 Punkte), gesetzte Kreuze und was fehlt oder zu viel ist.
   - Auffüllen mit Merkpunkten (`merkKreuze`, nicht im Battle; Rückmeldung 2027-01-01). Auch bei der WDSF: 7.7 verbietet nach unserer Auslegung nur, dass Merkpunkte von selbst zu Kreuzen werden. Bei fester Kreuzzahl gibt es dort kein „Trotzdem bestätigen“: Ein Tipp auf die Zahl der Vorgemerkten in der Zählleiste kreuzt diese Paare an, auch wenn es dadurch zu viele werden. Fehlen beim Bestätigen Kreuze, bietet die Rückfrage „Mit Merkpunkten auffüllen“ an: von drei Punkten abwärts, nur ganze Gruppen, solange sie passen. Passt eine nicht mehr ganz, entscheidet der Wertungsrichter. Auffüllen bestätigt den Tanz noch nicht.
   - **Tanz bestätigen** macht den Tanz fest; er lässt sich dann nicht mehr ändern. Kreuzzahl ≠ Vorgabe: Warnung mit ausdrücklichem „Trotzdem bestätigen“ (Entscheidung des Nutzers: „warnen, trotzdem werten“), bei fester Kreuzzahl nur „Zurück zur Wertung“.
7. Endrunde:
   - Platzraster: je Paar eine Zeile mit den Plätzen 1…n. Ein vergebener Platz verschwindet bei den anderen Paaren, ein zweiter Tipp auf den eigenen gibt ihn wieder frei,
   - die Leiste unten nennt die vergebenen Plätze; bestätigen geht erst, wenn jeder Platz genau einmal vergeben ist (letzter Platz auch mehrfach, für Paare, die abgebrochen haben, mit Rückfrage; WDSF 7.20, TSO F I 6.7.5). Teilen sich mehrere den letzten Platz, steht das als Warnung in der Leiste („Platz 6 für 2 Paare“). Neben einem Lift siehe „Lift“,
   - auf dem Handy sind Kreuz- und Platzfelder mindestens 70 px breit und liegen 4 px auseinander; im Hochformat stehen dafür höchstens vier Plätze nebeneinander.
8. Erst wenn alle Tänze bestätigt sind, folgt die Übersicht. Der Wertungsrichter unterschreibt mit dem Finger und sendet ab. Die Quittung zeigt die WDSF-Prüfsumme der Runde; frühere stehen unter „Aa“.
   - AJS: je Tanz eine Abgabe. Die Komponente steht groß über den Paaren, vor dem Finale bei CP mit „nur Presentation“. Eingegeben wird an einer Säule: erst die ganze Zahl, dann der Bruchteil. Der Bruchteil ist nie vorbelegt: Bis er getippt ist, steht „7,–“ da und der Wert fehlt (nur die 10 ist gleich fertig). Quer auf dem Tablet hat jedes Paar seine eigene Säule, solange jede Taste 60 px breit bleibt (bei 1280 px bis sieben Säulen). Zehn Werte stehen in zwei Spalten, auf dem Handy quer in zwei Reihen; jede Taste ist mindestens 60 px hoch (`behave_webseiten_digi`). Im Solotanz erscheint ein Starter nach dem anderen mit seinen beiden Werten nebeneinander; „Nr. … bestätigen“ führt zum nächsten. Zu sehen ist nur die laufende Gruppe, ein Zurück gibt es nicht. Bestätigen geht erst mit einem Wert für jedes Paar. Unterschrieben wird mit dem letzten Tanz.
9. Nach dem Absenden ist der Bogen gesperrt, bei DTV-Turnieren auch gegen Eingaben am Turnierrechner (`wertungGesperrt`). Nur der Turnierrechner kann ihn mit „Korrektur …“ und Begründung freigeben; der Wertungsrichter unterschreibt dann neu. Fällt sein Gerät aus, unterschreibt er einen neuen Papierzettel; beim Eintragen verlangt das Programm eine Begründung und vermerkt sie im Turnierbericht. Eine Runde ganz zu ersetzen, bleibt mit Rückfrage und Sicherung möglich.
10. Der Server trägt den Bogen in seine Kopie der Veranstaltung ein (`Runde::wertungen`, Spalte des Wertungsrichters, `erfassteZettel`) und meldet `bogenAbgesendet`. Das Hauptfenster übernimmt den einzelnen Bogen mit `trageBogenEin` und stößt die übliche Speicherung an.

## Live-Ansicht und Geräteausfall

Im Reiter der laufenden Runde unter **Digis** links einen Wertungsrichter wählen. Rechts erscheint sein letzter empfangener Bogen mit Uhrzeit. Ein Entwurf zählt erst nach dem Absenden. Auch bei getrennter Verbindung bleibt der letzte Stand lesbar.

Meldet ein Gerät 15 % Akku oder weniger und lädt nicht, warnt der Turnierrechner: am Knopf „Digis“ über der Wertung, über der Liste und in der Zeile des Wertungsrichters. Geräte, die ihren Stand nicht melden (viele Browser), zeigen „unbekannt“.

Das Digi schickt Änderungen sofort. Läuft noch eine Übertragung, folgt direkt danach der neueste vollständige Stand. „Am Rechner gesichert“ bestätigt den Empfang im laufenden Programm. Bei Ausfall auf einem Ersatzgerät mit derselben PIN anmelden und die Übernahme bestätigen. Die alte Sitzung verliert den Schreibzugriff. Vor dem Weiterwerten die letzten Eingaben prüfen, besonders nach einem WLAN-Ausfall. Hatte das alte Digi kein Netz, holt die App seine Eingaben per QR-Film (`digi-app.md`, „Digi ohne Netz tauschen“).

## Verhalten des Geräts

Gilt für die Seite im Browser. Die Apps verhalten sich gleich, soweit `digi-app.md` nichts anderes nennt.

- Jede Eingabe liegt sofort im `localStorage` des Browsers, je Wertungsrichter und Freigabe-ID.
  - Bei verfügbarem Browserspeicher kann dieselbe Freigabe nach dem Neuladen fortgesetzt werden.
  - Entwürfe gehen mit Revisionszähler an den Server, verspätete ältere Stände werden verworfen.
- Ohne Verbindung wird lokal weitergewertet; Entwürfe und das Absenden werden automatisch nachgesendet.
  - Wiederholt wird nur bei Netzfehlern; Ablehnungen (gesperrt, verdrängt, Runde geändert) beenden den Versuch mit Hinweis.
- Kopfzeile: Grün/Rot-Anzeige der Serververbindung (grün = Antwort in den letzten 9 s); offline mit Zahl ungesendeter Bögen.
- Bricht die Verbindung länger als 5 s ab, steht wie in der App über der Maske, dass weiter gewertet werden kann. Nach dem Absenden ohne Verbindung steht „Noch nicht übertragen“ da und die Bitte, die Seite offen zu lassen. Rückt dabei die Maske, greift 350 ms lang kein Tipp, in der App wie im Browser.
- Die Zurück-Taste bleibt in der Wertung. Wer die Seite ohne Verbindung neu lädt oder schließt, wird vom Browser gefragt: Sie kommt erst wieder, wenn der Turnierrechner antwortet. Die Eingaben bleiben gespeichert.
- Ein neues Gerät desselben Wertungsrichters übernimmt den Entwurfsstand vom Server.
- Kein Zoom und keine Textmarkierung beim schnellen Tippen.
- Eigene PIN-Tastatur, kein Kontextmenü.
- Rückfrage beim Schließen, solange etwas ungesendet ist.
- Hell/dunkel (nach Gerät oder fest) und drei Schriftgrößen, unter „Aa“.
- Bildschirm wach halten (Wake Lock) und Akkustand nur, wo der Browser es erlaubt: beides nur in sicherem Kontext (https oder localhost), über `http://192.168.…` also nicht. Siehe Sicherheitsannahmen.
- Deutsch oder Englisch, umschaltbar auf der Anmeldeseite und unter „Aa“; bis zur PIN Englisch bei WDSF-Turnieren und Deutsch bei DTV-Turnieren, danach die Sprache des Wertungsrichters (hinterlegt oder nach der Nation). Alle Texte stehen in einer Tabelle in `digi.js` (`TEXTE`), siehe `docs/mehrsprachigkeit.md`.

## Punkte je Wertungsgebiet (Formation, additiv 2026-12-26)

DTV-Zertifizierung 1.9.2, TSO D 12.2 und G I 17.5. Gilt in Runden mit WR-Gruppen ohne absolute Wertung.

- `auftrag`: die Runde trägt `gebiete` (`kuerzel`, `name`, `null` = 0 erlaubt), `punkteMax` und `folge` (Startfolge); der Bogen `punkte` als `[Gebiet][Starter]`, -1 = offen.
- `entwurf` und `absenden`: zusätzlich `gebiete` (Kürzel) und `punkte`. Passen die Kürzel nicht mehr (WR-Gruppen neu gelost), gelten die Punkte als nicht erfasst.
- Gerät: erst die Punkte, dann Kreuze oder Plätze, aus den Summen vorbelegt. Bei gleicher Summe an der Grenze setzt das Gerät nichts, der Wertungsrichter entscheidet.
- Beim Absenden prüft der Turnierrechner die Zahl der Kreuze gegen die Vorgabe und Kreuze bzw. Plätze gegen die Summen. Abweichungen kommen als `409 warnung`; nach ausdrücklicher Bestätigung wird angenommen, die Turnierleitung sieht sie in der Runde.
- Gibt die Mehrzahl einer WR-Gruppe 0 Punkte in TQ, erscheint bei der Turnierleitung der Hinweis auf den Lift-Verstoß (G I 17.6). Disqualifizieren muss sie selbst.
- Beide Apps können die Punkteingabe wie die Seite (gemeinsame Fälle in `tests/digi-regeln.json` und `tests/digi-ablauf.json`). Ältere Apps ohne Punkteingabe schicken `gebiete` nicht mit. Am Gerät gibt es dann keine Rückfrage, die Turnierleitung sieht, dass die Punkte fehlen.
- Freigabe erst, wenn die WR-Gruppen gelost sind. Der Ausdruck „Wertungsbögen“ zeigt Punkte, Summe und Kreuz oder Platz.

### Lift

Erkennt ein Wertungsrichter einen Lift, wertet er in dem Tanz „L“ (TSO F I 6.7.2). Das geht in jeder Runde nach DTV-Regeln (Schalter `liftVermerkDurchWr` im Regelwerk). Die WDSF und die absolute Wertung kennen das nicht, bei Formationen sind es 0 Punkte in TQ.

- Bedienung: „L“ in der Fußzeile antippen, dann das Paar. Das gilt für einen Tipp, danach wird wieder normal gewertet. Genauso lässt sich „L“ zurücknehmen.
- Vor- und Zwischenrunde: „L“ steht an der Stelle des Kreuzes, das Paar bekommt in dem Tanz keins. Ein Kreuz löst „L“ wieder ab. Andere Kreuze ändert das Programm nicht (Annahme F6).
- Endrunde: Das Paar bekommt keinen Platz und zählt als Letztes, die übrigen teilen sich die Plätze davor. Wer hinter ihm lag, rückt am Gerät auf.
- Endrunde, letzter Platz neben einem Lift (Rückmeldung 2027-01-01): „L“ ist die schlechteste Wertung, also der letzte Platz der Runde. Ihn gibt es am Gerät weiter, auch für mehrere Paare, die aufgehört haben zu tanzen. Beispiel mit sechs Paaren und einem Lift: 1 bis 5, oder 1 bis 4 und einmal Platz 6, oder 1 bis 3 und zweimal Platz 6. Wie jeder geteilte letzte Platz geht das nur mit Rückfrage, und gerechnet wird erst, wenn die Turnierleitung den Ausfall einträgt. Wer schon auf dem geteilten letzten Platz stand, bleibt dort, wenn ein „L“ dazukommt.
- Die Turnierleitung sieht in der Runde, wie viele Wertungsrichter Lift werten. Ab der Mehrheit steht dort „Disqualifikation Pflicht“, in jeder Runde auch im Ablauf vor der nächsten Runde und als offener Punkt vor dem Abschluss. Disqualifizieren muss sie selbst.
- Protokoll: `lifts` im Bogen, in `entwurf` und in `absenden`, je Tanz die Startnummern, `[]` = keine. Fehlt das Feld (ältere App), bleiben die Lifts am Turnierrechner, wie sie sind.
- Für bestätigte Tänze ist auch „L“ fest.
- Am Turnierrechner lässt sich „L“ von Hand weiter nur in der Endrunde eintragen.

## Schnittstelle v1

Alle Antworten JSON. Fehler als `{"fehler": "<code>", "text": "<deutscher Text>"}` mit passendem HTTP-Status.
Geräte authentisieren sich mit `Authorization: Bearer <sitzung>`.

### Geräte

| Methode | Pfad | Inhalt | Antwort |
|---|---|---|---|
| GET | `/api/digi/v1/start` | ohne Anmeldung | 200 `{version, sprache}`: Sprache bis zur Anmeldung (`de`/`en`) |
| POST | `/api/digi/v1/anmelden` | `{pin \| token \| schein, geraet, ersetzen?}` | 200 `{version, sitzung, wertungsrichter:{id,kennung,name,sprache}}`; 401 `pin_falsch`/`token_ungueltig`/`schein_ungueltig`; 409 `bereits_angemeldet` `{andererVerbunden}`; 429 `zu_viele_versuche` `{sekunden}`; 400 `geraet_fehlt` |
| POST | `/api/digi/v1/abmelden` | – | 200 |
| POST | `/api/digi/v1/geraeteprotokoll` | `{geraet, zeilen}` | nur Browserseite, ohne Anmeldung: 200; 413 über 16 KB; 429 bei mehr als einem Aufruf in 2 s je Adresse, nach vielen Zeilen länger (0,15 s je Zeile) |
| GET | `/api/digi/v1/auftrag?akku=57&laedt=0` | – | 200 `{version, wertungsrichter, veranstaltung, vorgabe, runden:[Runde]}`; `vorgabe` = Freigabe-ID der einzigen Runde, die das Gerät zeigt (leer = keine), `runden` = alle Freigaben des Wertungsrichters zum Nachsenden und für die Prüfsumme; 401 `verdraengt`/`sitzung_unbekannt` |
| PUT | `/api/digi/v1/runde/<freigabe>/entwurf` | `{revision, werte}` | 200 `{revision, fertig}` oder `{veraltet:true}`; 403 `nicht_eingeteilt`/`fremde_spalte`; 404 `freigabe_unbekannt`; 409 `abgesendet`/`runde_geaendert`; 422 `werte_ungueltig` |
| POST | `/api/digi/v1/runde/<freigabe>/paar` | `{startnummer}` | Paar tanzt, fehlt aber auf dem Bogen (WDSF 7.21, nur Kreuzrunden von WDSF-Turnieren): 200 `{gemeldet:true}`; 409 `nicht_moeglich`/`runde_geaendert`; 422 `startnummer` (nicht gemeldet oder schon da). Aufgenommen wird es erst mit der Bestätigung am Turnierrechner |
| POST | `/api/digi/v1/runde/<freigabe>/absenden` | `{revision, werte, bestaetigt?}` | 200 `{abgesendet:true}` (wiederholt mit gleichen Werten: `wiederholt:true`); 409 `warnung` `{warnungen:[…]}`; 422 `plaetze` `{meldungen:[…]}`; 503 `nicht_gespeichert` (Gerät wiederholt); sonst wie Entwurf |

`Runde`:

    {freigabe, turnierId, runde, passt, turnier, turnierEn, rundenName, rundenNameEn, art: "kreuze"|"plaetze", kreuzvorgabe,
     startnummern: [..],            // Reihenfolge der Spalten in "werte"
     taenze: [{name, nameEn, gruppen: [[nr..]..], ausgefallen: [nr..]}],
     bogen: null | {revision, werte, abgesendet, fertig,
                    eigen}}       // Stand stammt von diesem Gerät; false: ein anderes hat weitergewertet

`werte[tanz][starter]` folgt der Reihenfolge `startnummern`:
- Kreuzrunde: 1 = Kreuz, 0 = keins.
- Endrunde: Platz 1…n, 0 = offen.

Die Spalte (Wertungsrichter) ergibt sich allein aus der Sitzung. Ein mitgeschicktes `wertungsrichterId`, das nicht passt, wird abgelehnt.

### Turnierrechner (nur Loopback)

| Methode | Pfad | Inhalt |
|---|---|---|
| GET | `/verwaltung/digis` | Verwaltungsseite; nur vom Turnierrechner und nur unter `localhost` oder IP-Adresse |
| GET | `/api/digi/v1/verwaltung/status` | `{status, runden, browser, adressen}`; `browser`: Werten im Browser erlaubt, sonst `adressen` leer |
| GET | `/api/digi/v1/verwaltung/pins` | `{pins:[{id,kennung,name,pin,anmeldeUrl}]}`; ohne `anmeldeUrl`, wenn der Browserweg aus ist |
| POST | `/api/digi/v1/verwaltung/freigabe` | `{turnierId, runde, frei}` → `{freigabe}` bzw. 422 mit `text`; nur noch für Tests, die Verwaltungsseite nutzt `pins_freigeben`/`pins_zuruecknehmen` |
| POST | `/api/digi/v1/verwaltung/entsperren` | `{turnierId, runde, wertungsrichterId, begruendung, wer}`; ohne `begruendung` 422 `begruendung_fehlt` |
| POST | `/api/digi/v1/verwaltung/pins/neu` | neue PINs, alle Sitzungen enden |
| GET | `/api/digi/v1/verwaltung/qr?text=…[&format=png]` | QR-Code als SVG/PNG |

- Schreibende Aufrufe brauchen zusätzlich den Kopf `X-Tz-Verwaltung: 1`. Das erzwingt bei fremden Webseiten im Browser des Rechners eine CORS-Vorabprüfung, die der Server nie beantwortet.
- Der WebSocket auf Port P+1 meldet nur `{"ereignis":"geaendert"}` und `{"ereignis":"leitung"}`. Der Gerätestatus geht dort nicht hinaus, weil ihn jeder im Netz lesen könnte.

#### Gerätevorgaben der WDSF (additiv seit 2026-12-25)

Gelten für Kreuze, Plätze und AJS, bei DTV- und WDSF-Turnieren. Alte Geräte ohne diese Felder arbeiten weiter.

- `kreuzzahlFest` (nur WDSF-Turniere): Die Kreuzzahl muss stimmen; der Server lehnt den Bogen sonst mit 422 `kreuzzahl` ab, auch mit `bestaetigt`.
- `merkpunkte` (überall außer bei Punkten je Wertungsgebiet): Das Gerät bietet Merkpunkte an (Tipp auf die drei Kreise unter der Nummer, 0 bis 3; bleiben auf dem Gerät).
- `merkKreuze` (Kreuzrunden, nicht im Battle; additiv 2027-01-01): Der Wertungsrichter darf Vorgemerkte auf einmal ankreuzen. Ohne das Feld wird aus Merkpunkten nie ein Kreuz.
- `paarMelden` (nur WDSF-Turniere): Das Gerät bietet „Paar fehlt“ an.
- `mehrereLetzte` (Endrunde): Der letzte Platz darf mehrfach stehen, neben einem „L“ der letzte Platz der Runde. Der Server warnt mit 409 `warnung` und nimmt ihn mit `bestaetigt` an.
- `lift` (nur DTV, nicht bei Formation und absoluter Wertung): Das Gerät bietet „Lift werten“ an, siehe „Lift“.
- `gebiete` (Formation Standard, Latein und JMC): Punkte je Wertungsgebiet, daraus Kreuz oder Platz.
- `bogen.fest`: bestätigte Wertungen. Kreuze und Plätze: je Tanz der bestätigte Stand `taenze[i].stand`, 0 = offen. Der Stand ändert sich, wenn ein Paar ausfällt oder die Kreuzzahl neu gesetzt wird; dann ist der Tanz wieder offen. AJS: je Startnummer 1 oder 0.
- Entwurf und Absenden nehmen `fest` und `unterschrift` an. Bestätigte Werte lassen sich nicht mehr ändern: 409 `tanz_bestaetigt`; Ausnahme AJS 24. Eine Freigabe zur Korrektur öffnet alles wieder und erhöht die `revision`. Eine Abgabe mit kleinerer Revision ist eine Wiederholung von vorher (Quittung verloren) und wird mit 409 `abgesendet` abgelehnt; `bogen.korrektur` sagt dem Gerät, dass es wieder öffnen soll (R4-WT-2).
- `unterschrift` im Auftrag: Das Gerät soll unterschreiben lassen. In der Abgabe: Liste von Strichen `[x0,y0,x1,y1,…]` in einem Feld von 1000 × 300.
- `wdsf` in Bogen, Quittung und Status: Prüfsumme der Runde, −1 = noch keine. Das Gerät rechnet sie selbst aus seinen Daten. Im AJS-Solotanz stehen beide Werte hintereinander; dafür gibt es keine Vorgabe der WDSF, das ist eine eigene Festlegung.
- AJS: `gruppen` nennt die Gruppen der Auslosung, `ajs.komponentenNamen` die Namen der Komponenten, `ajs.nurPraesentation` den Hinweis bei CP, `uhr: {restMs, dauerMs}` den laufenden Countdown.
- Verwaltungsaktionen `uhr_starten` (mit `sekunden`, 5 bis 600) und `uhr_stoppen`.

Versionierung: Pfad `/api/digi/v<N>/` und Feld `version`. Inkompatible Änderungen nur mit neuer Version; v1 bleibt dann eine Zeit lang parallel. Unter `/api/digi/<andere Fassung>/anmelden` und `…/auftrag` antwortet der Rechner 404 `{fehler:"version", version:1}`; daran erkennt die App, welche Seite zu alt ist.

## Digi-App: Suche und Verbindung

Gilt nur für die App (`mobil/`). Der Browserweg mit QR-Code oder PIN über http bleibt davon unberührt. Er ist seit 2026-12-30 ab Werk aus und lässt sich in „Digis einrichten …“ für den Rechner einschalten. Ist er aus, antwortet die Schnittstelle über http mit 403 `nur_app` (`architektur/digi-kommunikation.md`, 6.3).

### Suche

- Bonjour/DNS-SD, Dienst `_tanzdigi._tcp` in `local`. Der Rechner beantwortet die Suche selbst (`digisuche.cpp`), ohne Systemdienst.
- TXT-Einträge: `a` = IPv4-Adresse, `p` = HTTPS-Port, `k` = SHA-256-Fingerabdruck des Zertifikats (64 Hex-Zeichen, klein).
- WebSocket (TLS) liegt auf `p + 1`.
- Ein Rechner = `k` und `p`. Unter mehreren Adressen (Kabel und WLAN) nimmt die App eine davon.
- Ports: HTTP-Port + 100, also ab 8190. Sind sie belegt, das nächste Paar. Nie zufällig, weil die Seite nicht abgesendete Wertungen im Speicher ihres Ursprungs (Adresse und Port) hält.
- Vertrauen: Die App vergleicht das Zertifikat mit `k`. Bei der Adresseingabe von Hand (Notlösung) gilt der erste gesehene Fingerabdruck.

### Nachrichten

JSON als Text, Feld `art`. Beide Seiten senden jede Sekunde `puls`. Kommt 5 s lang nichts, gilt die Gegenseite als getrennt.

App → Rechner:

| `art` | Felder | Zweck |
|---|---|---|
| `hallo` | `version`, `geraet`, dazu alles aus `stand` | erste Nachricht, sonst trennt der Rechner nach 5 s |
| `stand` | `digi`, `name`, `system`, `app`, `ip`, `wlan`, `signal` (0–100, -1 unbekannt), `akku` (-1 unbekannt), `laedt`, `zustand` (`start`/`wertung`), `fest` (`null` oder `{kennung, rechner}`) | bei jeder Änderung |
| `puls` | – | Lebenszeichen |
| `pin` | `nr`, `pin` | Gehört diese PIN zu dir? |
| `werten` | `nr` | fest zugeordneter Wertungsrichter will ohne PIN beginnen |
| `loesen` | – | Bindung im Menü der Turnierleitung am Digi gelöst |
| `protokoll` | `ab`, `zeilen` | eigenes Protokoll für die Fehlersuche; `ab` = laufende Nummer der ersten Zeile. Das Gerät wiederholt, bis der Rechner den Empfang bestätigt |
| `tschuess` | `bei` | wertet jetzt bei einem anderen Rechner, die Verbindung endet |

Rechner → App:

| `art` | Felder | Zweck |
|---|---|---|
| `hallo` | `version`, `kennung`, `rechner`, `veranstaltung` | Antwort auf `hallo` |
| `stand` | `turniere` `[{id, name, flaeche}]` (nur mit freigegebenen PINs), `wr` (`null` oder `{kennung, name}`), `bereit`, `name`, `freigaben` | sofort nach `hallo` und bei jeder Änderung |
| `puls` | `fest` | Lebenszeichen, beansprucht zugleich das Digi oder gibt es frei |
| `protokoll` | `bis` | bis zu dieser Nummer angekommen |
| `pin` | `nr`, `gefunden`, `schein`, `wr`, `turniere` bzw. `sekunden` | Antwort auf `pin` und `werten` |

- `geraet` ist für jeden Rechner eine andere: SHA-256 (hex) über `tzdigi-rechner|<k>|<Geheimnis>`, `k` ist der Fingerabdruck des Rechners. Das Geheimnis selbst bleibt im Gerät. `digi` ist die daraus gebildete Kurzform mit vier Zeichen, überall gleich. Der Rechner speichert und protokolliert nur eine daraus abgeleitete Kennung.
- `name` im `stand` des Rechners ist der dort vergebene Name („Tablet 3“). Die App speichert ihn und meldet ihn allen Rechnern.
- `freigaben` ändert sich mit jeder Freigabe; die Wertungsseite holt dann sofort ihren Auftrag.

### PIN und Schein

- PINs verlassen den Rechner nie. Die App schickt die eingegebene PIN an alle verbundenen Rechner, der zuständige meldet sich mit einem Schein. Melden sich mehrere, wählt der Wertungsrichter den Saal.
- Zuständig ist ein Rechner nur, wenn der Wertungsrichter zu einem Turnier mit freigegebenen PINs gehört.
- Bremse: 10 Fehler je Adresse in 60 s, dann 30 s Pause. Sie zählt getrennt von der Anmeldung, Fehler verfallen nach denselben Regeln.
- Schein: zufällig, 2 Minuten gültig, an das Digi gebunden, mit der Anmeldung verbraucht. Die App meldet sich mit `{schein, geraet}` an.

### Feste Bindung an einen Rechner

- Der Rechner beansprucht das Digi mit jedem `puls` (`fest: true`), die App entscheidet: Der erste behält es, die anderen lesen im `stand`, wem es gehört.
- 60 s ohne Lebenszeichen des Besitzers: das Digi ist frei. Kommt er zurück, gilt die Bindung wieder, sofern sie niemand übernommen hat und gerade nicht woanders gewertet wird.
- Ein gebundenes Digi zeigt nur Turniere seines Besitzers und fragt nur ihn nach der PIN. Seinen Zustand meldet es weiter allen.
- Lösen: am Besitzer (`fest: false`) oder im Menü der Turnierleitung am Digi (`loesen`).
- Erfährt ein Rechner, dass das Digi einem anderen gehört, gibt er Anspruch und Zuordnung auf und schreibt es ins Protokoll.
- Einem Wertungsrichter fest zugeordnet: Das Digi ist damit auch gebunden. `wr` steht dauerhaft auf der Startseite; mit `bereit: true` beginnt die Wertung ohne PIN.

### Ende der Runde

- `Runde` trägt `rundeFertig`: Bogen abgesendet, bei absoluter Wertung die Bögen aller Tänze.
- Die Seite zeigt dann die Quittung und kehrt nach 10 s oder mit „Fertig“ zur Startseite zurück. Dabei meldet sie sich ab.
- Solange auf dem Gerät noch etwas Ungesendetes liegt, bleibt sie stehen.
- Während der Wertung hält die App nur die Verbindung zu diesem Rechner.

## Einbindung in die Oberfläche (C++)

`Webserver::digi()` liefert den `DigiDienst` (`src/server/digidienst.h`), ohne Widgets:

- `setzePinFreigabe(turnierId, frei, wer)`; bei freien PINs öffnet `setzeVeranstaltung` die Runde, die im Ablauf bei „Wertungen erfassen“ steht
- `gibFrei(turnierId, rundenIndex, &fehler)` / `sperre(...)` / `entsperreBogen(t, r, wr, begruendung, wer)`
- `setzeAblage(veranstaltungsPfad)`, `speichereAblage()`, `ablageFehler()`, `protokoll()`, `pruefeProtokoll()`, `meldeUebernahme(...)`, `meldeAbgesendeteNach()` und das Signal `protokollErweitert()` (Ablage in `digiablage.cpp`, Kette in `digiprotokoll.h`)
- Druck: `wrPinListe(...)` und `digiProtokollListe(...)` in `src/druck/digilisten.h`; die App reicht die QR-Modulmatrix hinein, `druck` hängt nicht von `server` ab.
- `freigaben()` und `bogen(t, r, wr)` (Entwurf/abgesendet je Wertungsrichter)
- `pinListe()`, `pin(wr)`, `anmeldeToken(wr)`, `erzeugePins()`
- `status()` als JSON (Schritt „Digis“: Wertungsrichter, verbunden, letzter Kontakt, Akku, Fortschritt, abgesendet) und das Signal `statusGeaendert()`
- Das Hauptfenster prüft Abgaben und Korrekturen am aktuellen Modell und verarbeitet die Signale `bogenAbgesendet` und `bogenEntsperrt`.
- freie Funktionen:
  - `digiAdressen(port)` (Adressen für den QR-Code),
  - `qr::erzeuge(text)` mit `qr::alsSvg`/`qr::alsPng` (`src/server/qr/qrcode.h`),
  - `trageBogenEin(v, bogen)`.

Jede Freigabe merkt sich einen Fingerabdruck: Startnummern, Tänze, Wertungsrichter, bei AJS die Festlegung und seit 2026-12-21 den Schnappschuss der Bausteine der Runde (`bausteinAbdruck`, Regel-Engine Schritt 6; nur am Rechner, die Geräte sehen ihn nicht, `kDigiSchnittstelle` bleibt 1; leer = nicht geprüft, z. B. Freigaben aus einer älteren `.digi`). Ändert die Oberfläche die Runde danach:
- Die Freigabe gilt als „geändert“.
- Geräte können nicht mehr absenden.
- Es wird nichts in falsche Zellen geschrieben.
- Der Turnierrechner öffnet sie von selbst neu (AJS: über **Tanz freigeben**). Das erzeugt eine neue ID; nicht mehr passende Bögen werden verworfen.

Kreuzsummen-Runden (`Eingabeart::Kreuzsumme`) lassen sich nicht freigeben.

## Sicherheitsannahmen und was für den Echtbetrieb fehlt

Annahmen:
- Geschlossenes lokales Netz (eigenes WLAN des Turniers). Browser: unverschlüsseltes HTTP, wer mitlauscht, sieht PINs, Sitzungen und Wertungen; der Weg ist abschaltbar. App: alles über TLS.
- Die Antworten der Suche sind nicht unterschrieben. Wer im Netz einen falschen Turnierrechner ausgibt, bekäme eingegebene PINs zu sehen. Den Zugang zum Netz regelt der Veranstalter; fest gebundene Digis fragen nur ihren Rechner, erkannt am Fingerabdruck.
- PIN: 6 Ziffern je Wertungsrichter, zufällig je Veranstaltung. Nach 5 Fehlversuchen je Adresse in 60 s 30 s Sperre. Eine gültige PIN löscht die Fehlversuche nicht, sonst probierte jemand mit eigener PIN fremde durch. Sitzen mehrere Wertungsrichter hinter einer Adresse, darf sie je Person, die sich dort in den letzten 10 Minuten mit gültiger PIN gemeldet hat, einen Fehler mehr machen.
- QR-Token: einmal gültig, steht im Adressteil hinter `#` und wird deshalb nicht in Server-Anfragen mitgeschickt. Die Seite entfernt es nach dem Lesen.
- PIN-Liste, Verwaltung und QR-Erzeugung nur vom Turnierrechner selbst (Loopback-Prüfung `istLokaleAdresse`, auch `::ffff:127.0.0.1`).
- Zustand (PINs, Tokens, Sitzungen, Freigaben, Bögen) dauerhaft in `<name>.digi`, PINs im Klartext mit Rechten nur für den Besitzer (siehe oben). Ohne gespeicherte Veranstaltungsdatei nur im Speicher.

Für den Echtbetrieb fehlt:
- TLS für den Browserweg (eigenes Zertifikat bzw. lokale CA). Erst damit gibt es dort Wake Lock, Akkustand und `crypto.randomUUID`. In der App ist TLS gebaut.
- Eigene Helpmarks (WDSF 7.6/7.7); ob die Merkpunkte (7.17) dafür genügen, ist eine Frage an die WDSF. Behandlung ausgefallener Paare in der Endrunde (zurzeit nur markiert).
- Signatur oder externe Verankerung des Protokolls (die Hash-Kette erkennt Änderungen, verhindert aber kein vollständiges Neuschreiben beider Begleitdateien).
- Eigener Zugang der Chairperson am Gerät (Einsicht, Korrektur). Am Turnierrechner gibt sie abgegebene Wertungen mit Kennwort frei.
- Mehrere Säle/Server im Browser: je Rechner eine eigene Adresse. In der App gebaut.

## Abgrenzung Browser ↔ App

- Die App (`mobil/`, `digi-app.md`) hat eine eigene Maske und nutzt dieselbe Schnittstelle v1. Nur ältere Fassungen der App zeigen noch die Webseite; diese erkennt sie an `TanzturnierDigi/` in der Browserkennung.
- Was die App zusätzlich kann: Turnierrechner selbst finden, mehrere Säle zugleich, TLS mit angeheftetem Zertifikat, feste Bindung und Zuordnung, Bildschirm wach halten, Akkustand, Sperre gegen Verlassen.
- Die Weboberfläche bleibt als Rückfall für fremde Geräte.

## Tests und Prüfungen

- `tst_qrcode`:
  - Reed-Solomon gegen das Norm-Beispiel „01234567“ 1-M,
  - Format- und Versionsbits gegen die Normtabellen,
  - Blocktabelle gegen die aus der Matrix gezählten freien Module,
  - Versionswahl,
  - Funktionsmuster,
  - eingefrorene Muster, die vorher mit Apple Vision dekodiert wurden: alle 8 Masken, Versionen 1, 6, 7 und 10 sowie eine URL.
- `tst_digi`: Anmeldung (PIN, Token, Verdrängen mit Rückfrage), Rechte, Kreuz- und Endrunde über HTTP bis ins Modell, Warnung, doppeltes Absenden, Sperre und Korrektur, geänderte Runde, Verbindung mit gestellter Uhr, Fehlversuche, WebSocket-Ereignis.
- `tst_digisuche`: DNS-SD-Fragen lesen, Antworten bauen, kaputte Pakete. Nicht auf Port 5353.
- `tst_digiverbindungen`: Begrüßung, Lebenszeichen, PIN-Frage mit Bremse, Schein, Bindung zwischen zwei Rechnern, Zuordnung.
- `digi_testserver`: mehrere Rechner nachstellen, Befehle über die Standardeingabe (Kopf der Datei). Antwortet nur mit `suche` im Netz.
- `tst_digiablage`: Neustart-Rundgang (Zustand schreiben, Dienst neu erzeugen, PINs/Freigabe-ID/Entwürfe/Bögen/Sitzung/Token gleich; älterer Entwurf abgelehnt, neuerer übernommen; Entprellung ≤ 1 s), Protokollinhalt (Zellen­änderungen, Prüfsumme, Pflichtbegründung, keine PINs), Manipulation (geänderte/entfernte Zeile, abgeschnittenes/geändertes Ende über den Anker), abgerissene Zeile, Veranstaltungswechsel, „Speichern unter“, defekte `.digi`.
- `tst_digilisten`: WR-PIN-Liste (8 Karten je Blatt, PIN, QR-Code je Wertungsrichter, PDF) und Protokolldruck.
- `tests/digi-live.mjs`: zusätzlich Neustart des Rechners mit verlorener Quittung (Gerät sendet erneut).
- Selbsttest „Digi-Ablage“: Öffnen → Freigabe/Entwurf/Abgabe → PIN-Liste und Protokoll über die Vorschau → Schließen/Öffnen mit gleichem Zustand → Absturzfall nachgeholt.
- `tests/digi-regeln.json`: gemeinsame Fälle für die Wertungsregeln (Kreuzzahl, Plätze, Bestätigung, Gruppen, Unterschrift, Prüfsumme samt den Beispielen der WDSF). `tests/digi-live.mjs` prüft damit die Webseite, die Apps nutzen dieselbe Datei.
- `tests/app-texte.mjs`: Die Texte der App (`mobil/gemeinsam/wertung.json`) stimmen mit denen der Seite überein, deutsch und englisch vollständig.
- `digi_testserver [port] [wdsf] [zu] [ajs|ajs24|formation]`: Testserver mit erfundener Veranstaltung für Browser-Prüfungen.

## Offene Punkte

- Echte Geräte (Android-Chrome, iOS-Safari, ältere Tablets) ungeprüft; geprüft nur mit headless Chrome in Handy- und Tabletgröße über die LAN-Adresse.
- „Direkt zum Ergebnis“, sobald alle Bögen da sind, ist nicht gebaut. Der Ablauf bleibt zur Kontrolle bei der Wertung.

## AJS auf dem Gerät

Je Tanz eine Freigabe. Der Wertungsrichter sieht nur die Komponenten seiner Gruppe, nie Werte anderer, Mediane oder die Toleranz. Eingegeben wird mit zwei Tippern (ganze Zahl, dann ,00 ,25 ,50 ,75), danach springt die Auswahl zum nächsten Paar. Gleiche Werte sind erlaubt, die volle Skala bleibt offen. Im Solotanz hat jedes Paar zwei Felder, je Komponente eines, und jeder Starter gilt als eigene Gruppe. Der Server prüft Vollständigkeit und Raster (`pruefeAjsWert`) und übernimmt über `setzeAjsWertung`.

### AJS 24

Ausführlich: `wdsf-ajs24.md`. Jeder Wertungsrichter wertet alles, ein bis vier Werte je Paar, in Zehnteln.

- **Auswahlrunde:** Stehen Paare an der Grenze gleich, zeigt die Übersicht sie an; der Wertungsrichter tippt an, wer weiter soll. Der Wert steigt dabei um 0,1. Erst danach lässt sich absenden.
- **Finale:** Ein vergebener Wert ist gesperrt, auf der Taste steht das Paar, das ihn hat.
- **Bestätigen** heißt nur „gewertet“. Frühere Gruppen und Starter lassen sich wieder öffnen und ändern, bis der Tanz abgesendet ist.
- **Ausreißer** stehen als Hinweis in der Übersicht.
- **Auftrag:** `ajs` hat zusätzlich `skating: true`, `finale`, `verlangt` (Kreuze, 0 im Finale); `werte` nennt die Zahl der Werte, `schritt` ist 10.
- **Bogen:** `werte` enthält die erste Zeile, `werte2` je weiterem Wert eine. Bei einem Wert je Paar (Team Match) fehlt `werte2`. Browser und Apps werten jedes Verfahren mit `ajs-3` oder `notensumme@1`, gemeinsame Prüfdaten `tests/digi-regeln.json` und `tests/digi-ablauf.json`.
- **Server:** 422 `unklar` bei Gleichstand an der Grenze oder doppeltem Wert im Finale, mit Klartext in `text` und `meldungen`. Eine App, die `ajs-skating@1` nicht kennt, zeigt die Runde nicht an.

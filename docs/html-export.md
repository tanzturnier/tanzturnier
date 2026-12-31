# HTML-Ergebnisexport

Statische Ergebnisseiten einer Veranstaltung für den Webserver des Vereins
(oder zum Öffnen aus dem Dateisystem). Bibliothek `htmlexport` in `src/html/`,
hängt nur vom Fachkern und Qt Core ab.

## Aufruf

```cpp
#include "html/htmlexport.h"

tz::HtmlExportOptionen o;            // Vorgaben siehe unten
o.logoPfad = gewaehltesLogo;         // optional
const tz::HtmlExportErgebnis e = tz::exportiereHtml(veranstaltung, zielordner, o);
if (!e.ok)
    zeigeFehler(e.fehler.join('\n'));
// e.dateien: geschriebene Dateien, e.entfernt: veraltete eigene Dateien, e.hinweise: nicht blockierend
```

`exportiereHtml` besteht aus zwei Schritten, die sich auch einzeln aufrufen lassen:

```cpp
tz::HtmlExportPlan plan = tz::planeHtmlExport(veranstaltung, zielordner, o); // liest Modell, schreibt nichts
tz::LokalerOrdner ziel;                                                      // tz::ExportZiel
tz::HtmlExportErgebnis e = ziel.uebernimm(plan);                             // schreibt nur Dateien
```

- `planeHtmlExport` erzeugt alle Inhalte (Bytes je Dateiname), die stehen bleibenden und die zu entfernenden eigenen Dateien und den neuen Inhalt von `.tanzturnier-html`. Er liest das übergebene Modell und den Regelwerks-Katalog des Kerns. In einem Arbeits-Thread darf er laufen, wenn er eine eigene Kopie der Veranstaltung bekommt; den Katalog schützt `Regelkataloglesung` (`src/kern/regelfassung.h`) vor Änderungen währenddessen.
- `ExportZiel::uebernimm(plan)` berührt nur Dateien und darf in einem Arbeits-Thread laufen. Umsetzung heute: `LokalerOrdner` (Zielordner auf diesem Rechner, auch Netzlaufwerk oder USB-Stick): schreibt atomar je Datei (`QSaveFile`), entfernt `plan.veraltet` (nur Namen nach dem eigenen Muster), schreibt das Verzeichnis.
- **Hochladen** (seit 2026-12-21): `ServerZiel` (`src/upload/upload.h`) ist eine weitere Umsetzung von `ExportZiel`. Sie lässt zuerst `LokalerOrdner` schreiben und gleicht dann den Server mit dem lokalen Ordner ab (Abschnitt „Hochladen“). `ExportZiel::abbrechen()` darf aus einem anderen Thread kommen.

Oberfläche (eingebunden, `src/app/exportdialoge.*`): „Datei → Ergebnisse als Webseiten exportieren …“, dazu im Ablauf-Schritt Turnierende „Webseiten für dieses Turnier …“. Im Dialog außerdem: Formate (Webseiten, Textdateien), Reiter „Eigenes Layout“ und der Schalter „Webseiten automatisch aktuell halten“ (`src/app/liveexport.*`).

## Optionen (`HtmlExportOptionen`)

| Feld | Vorgabe | Wirkung |
|---|---|---|
| `titel`, `untertitel` | leer | Kopfzeile; leer: Titel bzw. Datum und Ort der Veranstaltung |
| `logoPfad` | leer | png, jpg, gif, svg oder webp; wird als `logo.<endung>` in den Zielordner kopiert, der Quellpfad erscheint nirgends |
| `farbschema` | Blau | Blau, Grün, Rot, Grau oder Eigene |
| `farbe` | `#1d4f7a` | nur bei Farbschema „Eigene“: Akzentfarbe `#rrggbb` (ungültig: Blau); Schriftfarbe darauf und Linkfarbe werden nach Kontrast gewählt |
| `wertungenJeWertungsrichter` | ja | Einzelkreuze je Wertungsrichter und Wertungstabelle der Endrunde |
| `ergebnisErstNachAbschluss` | ja | Endergebnis, Sieger und Wertungstabelle erst, wenn das Turnier im Ablauf abgeschlossen ist (nach der Siegerehrung); gilt auch beim Export von Hand. nein: sobald die Endrunde ausgewertet ist |
| `suchmaschinen` | nein | nein: jede Seite trägt `robots noindex`; ja: ohne diese Angabe |
| `vereine` | ja | Verein unter dem Paar und bei den Offiziellen |
| `paarlisten` | ja | Verzeichnisse `paare.html` (A–Z) und `vereine.html` (nach Vereinen, nur mit `vereine`) |
| `zwischenstaende` | ja | nein: nur abgeschlossene (und ausgefallene) Turniere bekommen Seiten, die übrigen stehen ohne Link auf der Startseite |
| `phasen` | siehe unten | welche Inhalte vor dem Start, während und nach dem Ende erscheinen |
| `umfang`, `tag`, `turnierId` | ganze Veranstaltung | ein Turnier, ein Turniertag (ISO-Datum) oder alles; Seiten anderer Turniere bleiben unverändert stehen, die Übersicht wird immer neu geschrieben |
| `nurGeaenderte` | nein | nur Turniere neu schreiben, deren Inhalt (ohne Zeitstempel) sich seit dem letzten Export geändert hat; Inhalts-Hash je Turnier im Verzeichnis `.tanzturnier-html` |
| `nichtDurchgefuehrteAlsAusgefallen` | nein | Turniere ohne jede Runde gelten als „fällt aus“ (Export nach Ende der Veranstaltung) |
| `ausgefalleneNichtExportieren` | nein | ausgefallene Turniere weder auf der Übersicht noch als Seite |
| `sprache` | deutsch | feste Texte deutsch oder englisch; Tänze, Startgruppen und Turnierarten englisch wie in Druck und Feed, Namen, Titel und Klassen wie erfasst |
| `zeitstempel` | jetzt | „Stand“ im Fuß; Tests setzen ihn fest |
| `html`, `text` | ja, nein | Formate: Webseiten und/oder Textdateien (beide aus: Webseiten) |
| `vorlage` | leer | eigenes Layout, siehe „Eigenes Layout“ (nur Webseiten) |

### Phasen (`HtmlPhasen`)

Phase eines Turniers: vor dem Start (keine Runde; auch während des Check-ins
nach „Turnier beginnen“), nach dem Start (ab der ersten Runde; auch abgeschlossen ohne auswertbare letzte Runde wird wie
„beendet“ beschriftet), nach dem Ende (abgeschlossen oder Endrunde
ausgewertet). Vorgabe (Endergebnis und Endrundentabelle zusätzlich erst nach Abschluss, siehe `ergebnisErstNachAbschluss`):

| Inhalt | vor Start | nach Start | nach Ende |
|---|---|---|---|
| Deckblatt (Turnierleitung, Wertungsrichter) | ja | ja | ja |
| Startliste | ja | ja | ja |
| (Zwischen-)Ergebnis und Endrunde auf der Turnierseite | – | ja | ja |
| Kreuzrunden-Seiten | – | ja | ja |
| Wertungstabelle Endrunde, Wertungen je Paar | – | ausgeschiedene Runden | ja |

Einstellbar im Exportdialog (Gruppe „Inhalt“, Tabelle nach Turnierphase, 2026-12-25); gemerkt
allgemein und je Veranstaltung (`phasen` als „111/111/011/011/001“, `htmlPhasenText`). Export von
Hand und automatischer Export nutzen dieselbe Tabelle. Die Auswahl „‚Nach dem Ende‘ beginnt“ darunter
setzt `ergebnisErstNachAbschluss` (allgemeine Vorgabe immer: erst mit „Turnier abschließen“).
Solange das Ergebnis zurückgehalten wird, erscheint nichts aus einer Endrunde: keine Plätze (auch
nicht aus dem Kleinen Finale), keine Vermerke aus der Endrunde, keine Beschlüsse, auch nicht über die
Reihenfolge der Zeilen.

Die Turnierseite mit Kopf und Zustand gibt es immer; vor dem Start verweist
sie auf die Startliste. Die Übersicht (`index.html`, „Aufrufseite“) zeigt je
Turnier den Zustand: noch nicht begonnen, läuft mit Zwischenstand,
abgeschlossen, fällt aus.

## Freigabe: was wann erscheint

Wann eine Runde entschieden und das Ergebnis frei ist, steht in
`src/kern/freigabe.h`; der TV-Export (`src/tvexport`) hält sich an dieselben
Regeln. Was die Seiten daraus machen, entscheidet `Exporter`
(`src/html/htmlexport.cpp`) – `lage()` bestimmt je Turnier Zustand,
Phase und ob es eine Seite gibt (`zwischenstaende`, ausgefallene), `zeigt()`
prüft die Phasen-Schalter, `endrundentabelleZeigen()` die Wertungstabelle (nicht
vor dem Ende, nie bei AJS), und die Seitenfunktionen halten Runden in der
Eingabe (keine Teilsummen) und die Plätze der laufenden Runde zurück
(„noch im Turnier“). Textexport und automatischer Export nutzen diese Stelle
unverändert:

- Der **Textexport** liest die fertigen HTML-Seiten (nur das eigene, feste Markup) und schreibt sie als Text. Was die Seite nicht zeigt, kann im Text nicht stehen; eine Seite, die nicht entsteht, hat auch keine `.txt`.
- Der **automatische Export** ruft `planeHtmlExport` mit `liveExportOptionen(gespeichert, turnierId)` auf: dieselben gespeicherten Optionen (Phasen, Zwischenstände, Inhalt), nur Umfang „dieses Turnier“, „nur geänderte“ und Zeitstempel jetzt.

Zwei Regeln verhindern, dass das Netz schneller ist als der Saal:

- **Kreuze** einer Runde erscheinen erst, wenn die nächste Runde angelegt ist (`rundeEntschieden`). Sind schon alle Zettel eingegeben, der Schnitt aber noch nicht entschieden, steht auf der Seite nur, dass die Runde läuft.
- **Das Endergebnis** erscheint erst mit dem Abschluss des Turniers. Vorher ändert die Auswertung der Endrunde an den Seiten nichts außer dem Zeitstempel; niemand kann am geänderten Zustand ablesen, dass das Ergebnis feststeht.
- **Kleines und Großes Finale** gelten zusammen als eine offene Runde. Die Plätze des Kleinen stehen auch dann erst nach dem Abschluss im Netz, wenn es längst gewertet ist.
- **Vermerke** (Aufgabe, Disqualifikation) aus der offenen Runde erscheinen erst mit ihrer Entscheidung, „Aufstieg durch Beschluss“ nur neben dem Endergebnis: er nennt sonst die Treppchenplätze.
- **Vor dem Beginn:** Ist die erste Runde ausgelost, aber laut Zeitplan (sonst laut Ausschreibung) noch nicht dran, steht „Beginn voraussichtlich … Uhr“ statt „läuft“. Maßgeblich ist die Uhrzeit des Exports.

Plätze stehen überall aus derselben Rangliste (`rangliste`), auch auf den Rundenseiten: Rücken Paare nach einer Disqualifikation auf, zeigen beide Seiten denselben Platz.

Tests: `tst_html` `kreuzeErstMitFolgerunde`, `liveExportHaeltZurueck` (Runde in der Eingabe, laufende Endrunde, als abgeschlossen markiertes Turnier ohne Endrundenergebnis, Phase „nach Start“ ohne Ergebnis, „nur abgeschlossene“) und `textexport`.

## Textexport

Option `text`: zu jeder Seite eine Textdatei mit demselben Namen und `.txt`
(`index.txt`, `turnier-7.txt`, `turnier-7-runde-1.txt`, …). UTF-8 mit
Byte-Order-Mark (Browser und ältere Editoren erkennen den Zeichensatz auch ohne
Angabe des Webservers), Zeilenende LF. Aufbau: Titel und Untertitel, dann der
Seiteninhalt – Überschriften unterstrichen (`===`, `---`), Angaben als
„Schlüssel: Wert“, Tabellen mit fester Spaltenbreite (Breite je Spalte nach dem
längsten Eintrag, Zahlen rechtsbündig, Kopf mit Strichlinie), Paar und Verein in
einer Zelle durch „·“ getrennt, Hinweise als eigene Zeilen; am Ende „Stand: …“.
Navigation, Logo und Vorlage gehören nicht dazu. Daten stehen im Text
unmaskiert (es ist kein HTML), Begründungen erscheinen wie im HTML nie. Sprache
wie die Seiten. Nur Text (`html = false`): keine HTML-Dateien und kein
`ergebnisse.css`; eigene HTML-Dateien eines früheren Exports werden entfernt
(und umgekehrt).

## Eigenes Layout

`HtmlExportOptionen::vorlage` (`HtmlVorlage`), im Dialog Reiter „Eigenes Layout“:

| Feld | Wirkung |
|---|---|
| `ordner` | Vorlagenordner: `kopf.html`, `fuss.html`, `stil.css` (alle optional) und Bilder (png, jpg, jpeg, gif, svg, webp; Name nur aus Buchstaben, Ziffern, `.`, `-`, `_`; höchstens 5 MB) |
| `cssDatei` | eigenes CSS (geht `stil.css` des Ordners vor) |
| `kopfHtml`, `fussHtml` | HTML-Schnipsel (gehen `kopf.html`/`fuss.html` des Ordners vor) |
| `stilErsetzen` | nur das eigene CSS einbinden, `ergebnisse.css` entfällt (ohne eigenes CSS: Hinweis, Standardstil bleibt) |

Einsatz in jeder Seite: die Kopfzeile als `<div class="vorlage-kopf">…</div>`
direkt über dem Seitenkopf, die Fußzeile als `<div class="vorlage-fuss">…</div>`
über dem Seitenfuß; das CSS als `eigenes.css`, eingebunden nach
`ergebnisse.css` (überschreibt also einzelne Regeln). Den eingebauten Kopf
blendet z. B. `.kopf{display:none}` im eigenen CSS aus. Bilder des Ordners
werden als `vorlage-<Dateiname>` kopiert und so verlinkt:
`<img src="vorlage-logo.png" alt="">` (auch `url(vorlage-…)` im CSS).

Platzhalter in Kopf- und Fußzeile (`htmlVorlagenPlatzhalter()`):

| Platzhalter | Wert |
|---|---|
| `{{titel}}` | Titel des Exports, sonst der Veranstaltung |
| `{{untertitel}}` | Untertitel, sonst Datum und Ort |
| `{{seitentitel}}` | Titel der jeweiligen Seite (Übersicht: Titel) |
| `{{datum}}` | Datum der Veranstaltung (Sprache des Exports) |
| `{{ort}}` | Ort der Turnierstätte |
| `{{veranstalter}}`, `{{ausrichter}}` | Namen |
| `{{stand}}` | Zeitpunkt des Exports |
| `{{sprache}}` | `de` oder `en` |
| `{{startseite}}` | `index.html` |

Sicherheit: Die Vorlage stammt vom Nutzer und wird roh eingesetzt (auch Links
auf fremde Seiten, die unsere eigenen Seiten sonst nie enthalten). Die Werte
der Platzhalter kommen aus den Daten und werden immer maskiert; ersetzt wird in
einem Durchgang über den Text der Vorlage, sodass Daten, die selbst wie ein
Platzhalter oder `%1` aussehen, nie erneut ausgewertet werden. Unbekannte
Platzhalter bleiben stehen (Hinweis). Schnipsel und CSS höchstens 512 KB. Die
Vorlage geht in den Inhalts-Hash ein: Ändern der Vorlage schreibt die Seiten
neu. Ohne Vorlage verschwinden `eigenes.css` und `vorlage-*` beim nächsten
Export wieder (eigene Dateien).

## Automatisch nach jeder Runde

Schalter im Exportdialog: „Webseiten automatisch aktuell halten“.

- **Auslöser** (`Kontext::rundeAbgeschlossen`, gesetzt vom Hauptfenster, aufgerufen in `AblaufSeite`): „Weiter“ aus dem Schritt Qualifikation (Runde entschieden, nächste Runde angelegt), aus dem Schritt Endrundenergebnis, beim Abschluss des Turniers (auch „trotzdem abschließen“) und wenn der AJS-Dialog die nächste Runde anlegt. Nicht schon nach der Eingabe der Wertungen: dann stünde der Schnitt noch nicht fest.
- **Weitere Änderungen** (`LiveExport::aenderung`): Korrekturen, „Zurück“, „Turnier wieder öffnen“, Ausfall, neue und geänderte Meldungen. 20 s nach der letzten Änderung vergleicht das Programm einen Abdruck aller Seiten (mit festem Zeitstempel) mit dem letzten; nur wenn sich ein Inhalt geändert hat, wird die ganze Veranstaltung mit „nur geänderte“ exportiert. Dasselbe geschieht beim Schließen des Exportdialogs, also auch gleich nach dem Einschalten: Startlisten und Zeitplan stehen dann schon vor der ersten Runde im Netz. Das Öffnen einer Datei gilt nicht als Änderung. Der Abdruck enthält auch das Ziel und wird nach einem Fehlschlag verworfen.
- **Neuversuch:** Scheitert das Hochladen vorübergehend (Netz weg, einzelne Datei abgelehnt), versucht es das Programm nach 1, 2, 4, 8 und dann alle 10 Minuten erneut. Nicht nach abgelehnter Anmeldung, geändertem Hostschlüssel oder fremdem Inhalt: da muss jemand entscheiden.
- **Schließen der Veranstaltung** wartet auf einen laufenden Export und holt eine anstehende Änderung nach (mit „Abbrechen“).
- **„Speichern unter“** übernimmt die Einstellungen für die Kopie, schaltet das automatische Aktualisieren dort aber aus.
- **Umfang nach einer Runde:** nur das auslösende Turnier (bei kombinierten samt mitgeführten) und die Übersicht, mit „nur geänderte“. Freigabe wie oben – der automatische Export zeigt nie mehr als ein Export von Hand mit denselben Einstellungen.
- **Einstellungen:** je Veranstaltung auf diesem Rechner (QSettings unter `htmlExport/veranstaltung/<Kennung>/`): Zielordner, alle Dialogoptionen samt Titel, Untertitel, Formate und Vorlage, der Schalter selbst und das Ergebnis des letzten Laufs. Gespeichert beim Export aus dem Dialog, beim Umschalten und beim Schließen des Dialogs. **Nicht in der Veranstaltungsdatei:** der Zielordner ist ein Pfad dieses Rechners, und im Netzbetrieb würde sonst jeder Rechner exportieren, der die Datei öffnet. Ohne Kennung (Veranstaltung noch nie gespeichert) ist der Schalter gesperrt. Die allgemeinen Vorgaben des Dialogs (QSettings `htmlExport/…`) bleiben wie bisher und gelten, solange für eine Veranstaltung nichts gemerkt ist.
- **Ablauf** (`src/app/liveexport.*`): Der Thread der Oberfläche kopiert nur die Veranstaltung. Inhalte erzeugen, mit dem letzten Stand vergleichen und Schreiben über `ExportZiel` laufen in einem eigenen Arbeits-Thread (große Veranstaltungen und langsame Netzlaufwerke blockieren den Turnierablauf nicht). Nach einer sonstigen Änderung wird zuerst verglichen; hat sich etwas geändert, geht genau der verglichene Stand hinaus. Höchstens ein Export gleichzeitig; Auslöser während eines laufenden Exports warten in einer Schlange und werden danach neu geplant. Vor einem Export von Hand wartet das Programm auf einen laufenden automatischen (bedienbar, nach einer halben Sekunde mit Fortschrittsfenster und „Abbrechen“); solange der Dialog offen ist, werden Auslöser nur vorgemerkt und danach nachgeholt. Ist der Schalter an, übernimmt das Schließen des Dialogs geänderte Optionen auch ohne erneuten Export.
- **Selbsttest** (`ablaufTest` mit 14 Paaren in `src/app/demo.cpp`): Auslösung erst nach angelegter Folgerunde, Seiten und Textdateien im Zielordner, Schreibfehler als Meldung. Der Test wartet signalgesteuert (`fertig`, `untaetig()`) statt mit fester Zeit, nutzt eine je Lauf eindeutige Kennung (QSettings sind für alle gleichzeitig laufenden Prozesse desselben Benutzers gemeinsam) und räumt auch bei vorzeitigem Ende auf (Export abwarten, Verbindungen lösen, Einstellungen entfernen).
- **Threads:** Der Arbeits-Thread erhält nur Kopien (Veranstaltung, Optionen, Zielordner, zustandsloses `ExportZiel`); Rückmeldung per Queued-Aufruf. Die Warteschlange merkt sich Kennung und Turnier; Einträge einer anderen Veranstaltung verfallen. `~LiveExport` leert die Schlange, bricht ein laufendes Hochladen ab und wartet auf den Arbeits-Thread. Das Ziel (`LokalerOrdner` oder `ServerZiel`) wird je Lauf im Thread der Oberfläche gebaut (`exportZiel()`: Einstellungen, bestätigter Hostschlüssel, Kennwort ohne Rückfrage).
- **Rückmeldung:** Statuszeile des Hauptfensters („Webseiten automatisch aktualisiert …“ bzw. „… fehlgeschlagen …“, Fehler 20 s sichtbar), Zeile „Zuletzt: …“ im Exportdialog (Datum, Uhrzeit, auch Exporte von Hand) und Daueranzeige rechts in der Statusleiste („Im Netz: Stand 14:05“, bei einem Fehler rot „Webseiten: im Netz noch Stand 13:40!“) mit den Punkten „Jetzt aktualisieren“, „Im Internet ansehen“, „Link kopieren“ und „Einstellungen …“. Fehler halten den Ablauf nie an.

## Hochladen

Nach dem Export (von Hand oder automatisch nach jeder Runde) auf den Webserver des Vereins, per **SFTP** oder **FTPES** (FTP mit explizitem TLS, AUTH TLS, passiv). Unverschlüsseltes FTP gibt es bewusst nicht. Reiter „Hochladen“ im Exportdialog: Protokoll, Server, Port (Vorgabe 22 bzw. 21), Benutzer, Kennwort, bei SFTP wahlweise SSH-Schlüsseldatei (das Kennwortfeld ist dann die Passphrase), Zielverzeichnis, „Eigenes Unterverzeichnis für diese Veranstaltung“ (Vorgabe an, Titel → `grosser-preis-2026`), „Adresse im Internet“ mit „Ansehen“ und „Link kopieren“, Knopf „Verbindung testen“ (prüft auch das Schreibrecht mit einer Probedatei). Port, Schlüsseldatei, Identität des Servers und „Vom Server nehmen …“ stehen unter „Erweitert“. Gespeichert je Veranstaltung auf diesem Rechner wie die übrigen Exporteinstellungen (QSettings, `htmlExport/veranstaltung/<kennung>/upload/…`), **ohne Kennwort**.

- **Abgleich statt Dateiliste:** Was tatsächlich auf dem Server liegt, steht je Server und Verzeichnis in `.tanzturnier-hochgeladen` im lokalen Exportordner (Name→SHA-256; Schlüssel ist ein Hash aus Konto und Verzeichnis, Server und Benutzer stehen nicht im Klartext darin). Hochgeladen wird jede eigene Datei (`dateien` ∪ `behalten`), deren Inhalt davon abweicht; entfernt wird, was im Abgleichstand steht, aber nicht mehr erzeugt wird. Scheitert ein Lauf (Netz weg, Datei abgelehnt), holt der nächste das Fehlende nach – auch beim automatischen Export mit „nur geänderte“, der die alten Seiten lokal nicht neu schreibt. Wechsel von Server oder Verzeichnis lädt dort alles hoch.
- **Schutz fremder Inhalte:** Im Zielverzeichnis liegt `tanzturnier-kennung.txt` mit je einem Prüfwert der Veranstaltungskennung und einer zufälligen Rechnerkennung. Vor jeder Übertragung wird sie gelesen. Gehört das Verzeichnis einer anderen Veranstaltung oder füllt es ein anderer Rechner, oder liegt dort eine index.html ohne Kennung und ohne Abgleichstand, wird nichts übertragen und nichts entfernt. „Trotzdem überschreiben“ gibt es nur im Dialog. Übernimmt ein Ersatzrechner das Turnier, dort einmal von Hand exportieren und bestätigen; der erste Rechner lädt danach nicht mehr hoch.
- **Weitere Startseiten:** Auch `index.php`, `index.htm`, `default.html`, `default.htm` und gleichnamige Dateien des Exports (etwa `ergebnisse.css`) schützen ein Verzeichnis ohne Kennung.
- **Geleerter Server, Übernahme:** Fehlen dort Kennung und Übersicht oder übernimmt ein anderer Rechner, gilt der Abgleichstand nicht mehr. Er wird verworfen, bevor die Kennung geschrieben ist; bricht der Lauf danach ab, überträgt der nächste trotzdem alles.
- **Ersatzrechner:** Er kennt die Dateiliste des ersten nicht. Seiten, die nur dieser erzeugt hat, bleiben nach der Übernahme über alte Links erreichbar und sind über die Verwaltung des Anbieters zu löschen.
- **Kopie oder Sicherung geöffnet:** Kommt die geöffnete Datei nicht von dort, woher die Seiten bisher kamen, und gibt es jene Datei noch, hält der automatische Export an („Webseiten: angehalten“), bis „Jetzt aktualisieren“ bestätigt ist.
- **Unterverzeichnis:** Der Name entsteht beim ersten vollständigen Hochladen aus dem Titel und bleibt dann fest („Erweitert“, Feld „Unterverzeichnis“). Ein geänderter Titel ändert die Adresse nicht mehr.
- **Vom Server nehmen** schaltet Hochladen und automatisches Aktualisieren aus und verwirft vorgemerkte Neuversuche.
- **Entfernen** wirkt nur auf Dateien im Abgleichstand. Der Pfad ist immer absolut (Anmeldeverzeichnis aus `CURLINFO_FTP_ENTRY_PATH`), und ein abgelehntes Löschen ist ein Fehler, außer die Datei fehlt schon. Bis 2026-12-24 blieb Entfernen bei relativem Zielverzeichnis wirkungslos und meldete trotzdem Erfolg.
- **Reihenfolge:** Übersicht `index.*` zuletzt; entfernt wird erst, wenn alles hochgeladen ist. Fehlende Verzeichnisse werden angelegt (SFTP 0755, Dateien 0644). Fremde Dateien auf dem Server bleiben unberührt; es werden nur flache, eigene Dateinamen übertragen. Dateien werden nicht atomar ersetzt (SFTP v3 kann nicht überschreibend umbenennen); bei den kleinen Seiten ist das Fenster kurz.
- **Ergebnis:** Lokal geschrieben und hochgeladen = ok. Lokal geschrieben, Hochladen gescheitert = Fehler „Hochladen: …“ (Statuszeile bzw. Bericht im Dialog), der Turnierablauf läuft weiter. `HtmlExportErgebnis::server`, `hochgeladen`, `serverEntfernt`.
- **Threads, Zeitlimits, Abbruch:** Übertragen wird im Arbeits-Thread (automatisch: `LiveExport`; von Hand: eigener Thread des Dialogs, der Dialog bleibt bedienbar). Verbindungsaufbau 20 s, Antwort 30 s, Stillstand 30 s, je Datei höchstens 10 min. „Abbrechen“ (Dialog, Wartefenster vor einem Export von Hand) und das Schließen des Programms brechen binnen etwa einer Sekunde ab.

### Sicherheit

- **SFTP-Hostschlüssel (Trust on first use):** Beim ersten „Verbindung testen“ liest das Programm nur den Hostschlüssel (Abbruch vor der Anmeldung, kein Kennwort gesendet) und zeigt den Fingerabdruck wie OpenSSH (`SHA256:…`). Erst nach Bestätigung wird er je Server und Port gespeichert (QSettings `hochladen/hostschluessel/<server>:<port>`, kein Geheimnis). Danach prüft libcurl bei jeder Verbindung genau diesen Schlüssel (`CURLOPT_SSH_HOST_PUBLIC_KEY_SHA256`) vor der Anmeldung. Ohne bestätigten Schlüssel baut `ServerZiel` keine Verbindung auf. Ein **geänderter** Schlüssel bricht ab, ohne etwas zu übertragen; der Dialog zeigt eine harte Warnung mit altem und neuem Fingerabdruck, Übernehmen nur mit zweiter Bestätigung. Der automatische Export fragt nie nach und bestätigt nie.
- **FTPES:** TLS für Steuer- und Datenverbindung (`CURLUSESSL_ALL`), Zertifikat und Servername werden geprüft; macOS und Windows nehmen die Zertifikate des Systems (`CURLSSLOPT_NATIVE_CA`), Linux die Zertifikatsdatei der Distribution. Eine Abschaltung der Prüfung gibt es nicht. Bietet der Server kein AUTH TLS an, wird nicht übertragen.
- **Kennwort:** nie in der Veranstaltungsdatei, nie in QSettings, nie in URLs, Meldungen oder Protokollen (libcurl ohne ausführliche Ausgabe, Fehlertexte ohne Kennwort). Dauerhaft nur im Speicher des Systems (`src/upload/zugangsdaten.*`): macOS Schlüsselbund (Security.framework, „nur dieses Gerät, entsperrt“), Windows Anmeldeinformationsverwaltung, Linux Schlüsselring über libsecret; sonst oder auf Wunsch („Kennwort … speichern“ abwählen) nur für die laufende Sitzung. Gelesene Kennwörter bleiben für die Sitzung im Speicher; der automatische Export liest ohne Rückfrage des Systems (keine Schlüsselbund-Abfrage mitten im Turnier), fehlt das Kennwort, meldet er das. Kein Proxy aus Umgebungsvariablen.
- **Pfade:** Servername nur Name/Adresse; Pfadbestandteile kodiert, `.`/`..` verworfen, keine Steuerzeichen.

### Prüfen

- `tests/tst_upload.cpp` mit einer Attrappe statt eines Servers: erster Abgleich (Verzeichnisanlage, Übersicht zuletzt, Abgleichstand ohne Klartext-Zugangsdaten), nichts zu tun = keine Verbindung, Dateifehler wird nachgeholt, Verbindungsfehler lässt den Stand unverändert, Entfernen erst nach dem Hochladen, fremde Dateien bleiben, fremde Veranstaltung/anderer Rechner/fremde index.html werden nicht überschrieben, geleerter Server, Vom-Server-Nehmen, ohne bestätigten Hostschlüssel keine Verbindung, geänderter Hostschlüssel bricht ab, Abbruch, eigener Abgleich je Server, Geheimspeicher nur im Arbeitsspeicher.
- Echter SFTP-Transfer (`echterSftpServer`, sonst übersprungen) gegen einen sshd des Systems auf 127.0.0.1 mit eigenem Hostschlüssel und Schlüssel-Anmeldung:
  ```sh
  ssh-keygen -t ed25519 -N '' -f host_key; ssh-keygen -t ed25519 -N '' -f nutzer_key; cp nutzer_key.pub authorized_keys
  # sshd_config: Port 22222, ListenAddress 127.0.0.1, HostKey/PidFile/AuthorizedKeysFile auf diesen Ordner,
  #              PasswordAuthentication no, UsePAM no, StrictModes no, Subsystem sftp /usr/libexec/sftp-server
  /usr/sbin/sshd -D -e -f sshd_config &
  TZ_SFTP_PORT=22222 TZ_SFTP_BENUTZER=$USER TZ_SFTP_SCHLUESSEL=$PWD/nutzer_key TZ_SFTP_ZIEL=$PWD/ziel \
    TZ_SFTP_FINGERABDRUCK=$(ssh-keygen -lf host_key.pub | cut -d' ' -f2) build/…/tests/tst_upload
  ```
  `TZ_SFTP_ZIEL_RELATIV` (Verzeichnis unter dem eigenen Heimatverzeichnis, wird angelegt) prüft zusätzlich Hochladen und Entfernen relativ zum Anmeldeverzeichnis.
- Selbsttest: automatischer Export mit eingeschaltetem Hochladen, aber ohne bestätigten Hostschlüssel → lokal geschrieben, Meldung, keine Verbindung, kein Kennwort in den Einstellungen.

### Offene Punkte

- FTPES gegen einen echten Server nicht erprobt (kein lokaler FTPS-Dienst ohne Zusatzinstallation); SFTP mit Kennwort (statt Schlüssel) nur über die Attrappe geprüft.
- Bedienprüfung des Reiters „Hochladen“ am echten Bildschirm (Fingerabdruck-Dialog, Schlüsselbund-Abfrage beim ersten Lesen).
- Linux: Das libcurl der Distribution muss SFTP über libssh2 können (manche Distributionen bauen es mit libssh; dann meldet das Programm „ohne SFTP über libssh2“ und lädt nicht hoch). `.rpm` und AppImage bringen ein passendes libcurl mit.
- Hochladen von Hand während eines laufenden automatischen Exports ist ausgeschlossen (der Dialog wartet vorher).

## Aufbau des Exports

Flacher Ordner, nur relative Links, keine Skripte, keine externen Verweise,
UTF-8:

- `index.html` – Veranstaltung (Turnierstätte, Veranstalter, Ausrichter), Links zu Zeitplan, „Alle Paare A–Z“ und den Tagen, Turniere je Tag mit Uhrzeit, Zustand („abgeschlossen“, „läuft – Endrunde“, „fällt aus“, „noch nicht begonnen“), Zahl der Paare und nach dem Abschluss dem Sieger.
- `paare.html` – alle Paare nach Nachname, jedes unter beiden Namen, mit Startnummer, Link zu jedem Turnier (Zeile in der Rangliste, vor dem Start in der Startliste) und Stand (Platz, „noch im Turnier“, Beginn). Abgemeldete fehlen. Wie die Übersicht bei jedem Export neu.
- `vereine.html` – dieselben Paare nach Vereinen.
- `turnier-<id>.html` – Kopf (Zustand, „Als Nächstes“ aus dem veröffentlichten Zeitplan, Datum, Turnierform, Tänze, Paare), Navigation zu den Unterseiten, Rangliste gegliedert nach erreichter Runde (Platz/Platzbereich, Nr., Paar/Verein, Vermerk, geschlagene Paare nach C 16.2.2), Endrunde mit Summe und Plätzen je Tanz, Erklärung zum Aufklappen (bei der TAF mit deren Altersgruppen und Klassen, bei Battles mit Buchstaben und Stimmen statt Kreuzen), Turnierleitung und Wertungsrichter, Regelwerk. Beim führenden Turnier einer Kombination steht oben, mit wem gemeinsam getanzt wurde; die Rangliste heißt dort „Gesamtergebnis (gemeinsam mit …)“. Eine Sichtung zeigt nach dem Abschluss nur Klassen, keine Plätze und Punkte. Bei „fällt aus“ nur Kopf und Hinweis.
- `turnier-<id>-startliste.html` – Nr., Paar/Verein, Vermerk („nicht am Start“, nachgemeldet). Bleibt nach dem Start stehen, damit alte Links gelten.
- `turnier-<id>-wertungen.html` – je Paar alle Runden auf einen Blick: Kreuze je Tanz mit den Kennungen der Wertungsrichter, in der Endrunde Tanzplatz und Einzelplätze. Nur mit `wertungenJeWertungsrichter`, nie für AJS-Runden, nur entschiedene Runden. Die Paare der Rangliste verlinken dorthin.
- `turnier-<id>-runde-<n>.html` – je Vor-/Zwischenrunde: Paarzahl, Kreuzvorgabe, wie viele weiterkommen (auch gesetzte Paare) und ab wie vielen Kreuzen; eine Tabelle mit Summe, Platz bzw. „weiter“ und Kreuzen je Tanz, getrennt in weiter und ausgeschieden (tanzen die Übrigen im Kleinen Finale, in der Platzierungsrunde oder Hoffnungsrunde weiter: eigene Gruppe mit dieser Runde); optional Einzelkreuze je Wertungsrichter mit Spaltensummen. AJS: Punkte statt Kreuze.
- `turnier-<id>-endrunde.html` – optional: je Tanz Wertungen aller Wertungsrichter, Tanzplatz, Skating-Zwischenwerte (1, 1–2, …) bis zur entscheidenden Spalte, die Summe in Klammern nur bei gleicher Mehrheit, danach ein Punkt; Gesamttabelle mit Platz, Summe und entscheidender Regel (R10/R11, geteilt), bei gleicher Summe mit den Zahlen nach Regel 10 in Worten. Gibt es zwei Finals, heißt die Seite des Kleinen `turnier-<id>-endrunde-<runde>.html`.
- `ergebnisse.css` – eine Stildatei; `logo.*` falls gewählt; `eigenes.css` und `vorlage-*` bei eigenem Layout.
- `*.txt` – Textfassung jeder Seite, falls gewählt.
- `.tanzturnier-html` – Verzeichnis der eigenen Dateien (Zeilen `datei <name>`) und des Inhalts-Hashes je Turnier (`hash <id> <sha256>`). Beim nächsten Export werden nur dort genannte und zum Namensmuster passende Dateien entfernt, wenn sie nicht mehr erzeugt und nicht bewusst behalten werden (Umfang, nur geänderte). Fremde Dateien im Ordner bleiben unberührt. Gleiche Daten und gleicher Zeitstempel ergeben byte-gleiche Dateien.

Rechenwege: ausschließlich Kernfunktionen – `gesamtergebnisImTurnier`,
`werteEndrundeImTurnier` (Ausfälle und Lift angewandt), `kreuzsummenDerRunde`,
`effektiveKreuze`, `kreuzeLiegenVor`, `ausgeschiedenePaare`, `alleAusfaelle`,
`turnierstand`, `platzText`, `plaetzeAusEndrunde`. Für den Zwischenstand eines
laufenden Turniers ruft der Export `setzeGesamtergebnis` mit der laufenden
Runde als reiner Teilnehmerliste auf: Plätze gibt es nur für Paare, die in
entschiedenen Runden ausgeschieden sind; die Paare der laufenden Runde stehen
ohne Platz als „noch im Turnier“.

Fehlende Daten werden benannt statt abgeleitet: Runde ohne Kreuze („Die
Wertungen dieser Runde liegen nicht vor“, Ausgeschiedene teilen den Bereich der
Runde), Runde nur mit Kreuzsummen („Einzelkreuze liegen nicht vor“), Endrunde
ohne vollständige Wertungen („Ergebnis liegt noch nicht vor“, keine
Wertungstabelle).

Vermerke sind neutral: „nicht angetreten“, „Aufgabe“ (auch bei Verletzung),
„disqualifiziert“, jeweils mit Runde und ggf. Tanz. Begründungen erscheinen nie.

`zeitplan.html` (2026-12-24): nur wenn der Zeitplan veröffentlicht ist, bei jedem Export neu wie die Übersicht. Je Tag und Fläche die geplanten Zeiten, am Turniertag daneben die voraussichtlichen mit „Stand 14:35 Uhr“. Siehe docs/zeitplan.md.

`kombination-<id>.html` (2026-12-27): Ergebnis einer errechneten Kombination (TSO F I 6.8.3.2) mit beiden Plätzen, bereinigten Plätzen und Summe, verlinkt auf der Übersicht. Bei jedem Export neu, unabhängig vom Umfang, sobald beide Turniere abgeschlossen sind und ihr Ergebnis gezeigt wird; wird eines wieder geöffnet, entfällt die Seite.

## Layout und Barrierearmut

- Schlicht, Systemschrift, responsiv; Hauptfall Handy im Saal. „Stand“ und bei laufenden Turnieren „Neu laden“ stehen oben. Kein Nachladen von selbst: Bei schlechtem Netz ginge die geladene Seite verloren. Links und Reiter sind mindestens 44 px hoch, ein Schatten zeigt, dass eine Tabelle seitlich weitergeht, die angesprungene Zeile ist hervorgehoben. Breite Tabellen scrollen waagerecht in einem fokussierbaren Rahmen; Platz und Startnummer bleiben dabei links stehen (`position: sticky`). Paar und Verein stehen in einer Zelle, damit die Tabelle schmal bleibt.
- Echte Tabellen mit `caption`, `th scope="col"`/`scope="row"`, `lang` auf jeder Seite, Tanz- und Wertungsrichterkürzel als `abbr` mit vollem Namen, Kontrast der Akzentfarbe geprüft, Fokus sichtbar.
- Druck: ohne Navigation, ohne Scrollrahmen und feste Spalten, Kopf schwarz auf weiß.
- Alle Inhalte HTML-maskiert; Attribute stehen immer in doppelten Anführungszeichen.

## Bewusste Abgrenzung

Bewusst so gestaltet:

- kein JavaScript, keine von fremden Servern nachgeladenen Bibliotheken, keine Rahmenseiten – funktioniert offline und ohne Skript vollständig;
- ein flacher Ordner mit Dateinamen aus der Turnier-ID;
- Zustand je Turnier auf der Startseite, Zwischenstand bei laufenden Turnieren;
- Gesamtwertung je Runde mit Paaren als Zeilen;
- Einzelwertungen auf der Wertungstabelle und unter „Wertungen je Paar“, nicht als Ziffernfolge in der Ergebnisliste;
- AJS (WDSF): nur Plätze und Punkte, keine Einzelwertungen (Annahme AJS-A6);
- keine Rundenauslosung (Heats): Sie ändert sich noch auf der Fläche, und eine veraltete Seite schickt Paare zur falschen Zeit;
- keine Aufstiegspunkte: Sie rechnet der Verband ab.

## Beispiel und Tests

- `tests/tst_html.cpp` (Textexport, Vorlage, Plan/Ziel, automatischer Export: `textexport`, `vorlage`, `planUndZiel`, `liveExportHaeltZurueck`): erfundene Veranstaltung mit abgeschlossenem Turnier (Vorrunde mit Ausfall, Zwischenrunde nur mit Kreuzsummen und Disqualifikation, Endrunde mit geteiltem Platz und vierstelliger Startnummer), ausgefallenem, laufendem und nicht begonnenem Turnier. Geprüft: erwartete Dateien, alle Links und Anker vorhanden, keine fremden Hosts, Plätze/Summen gleich den Kernfunktionen, Escaping, keine Begründungen, wiederholter Export byte-gleich und ohne Verlust fremder Dateien, Optionen.
- Beispielexport: `ctest -R tst_html` schreibt nach `<build>/beispiel/` (Webseiten und Textdateien) (Umgebungsvariable `TZ_HTML_BEISPIEL`). Die Demo-Veranstaltung der Oberfläche liegt im Programm selbst (`src/app/demo.cpp`) und das Beispiel ist deshalb eine eigene erfundene Veranstaltung (`beispielveranstaltung()` in `tests/tst_html.cpp`).

## Offene Punkte

- Oberfläche: eingebunden; die Logo-Datei ist im Dialog noch nicht einstellbar.
- Hochladen: siehe Abschnitt „Hochladen“, offene Punkte dort.
- Automatischer Export im Netzbetrieb: sofort auf dem Rechner, auf dem die Runde entschieden wird, sonst 20 s nach der übernommenen Änderung am Hauptrechner; nur, wenn dort der Schalter für die Veranstaltung an ist.
- Weitere Exportarten (Pressebericht, XML) – nicht gebaut, siehe docs/offene-punkte.md. Text (UTF-8) ist gebaut.
- Vorlage je Sprache (eigene Kopfzeile für englische Seiten) – heute eine Vorlage, `{{sprache}}` als Platzhalter.
- Foto der Endrunde.
- Vorläufig gesperrte Starter (`Starter::gesperrt`, `kern/paarsperre.h`) stehen auf keiner Seite; die Plätze der übrigen bleiben, wie sie sind. Ein dauerhafter Vermerk „Namen nicht veröffentlichen“, bei dem das Paar weitertanzt, ist nicht gebaut.
- Datenschutz: ob Ausfälle öffentlich erscheinen dürfen und ob eine Einwilligung zur Veröffentlichung nötig ist (docs/offene-punkte.md).
- Formation/Team und Einzeltänzer: Namen kommen aus `anzeigename`, Spaltentitel folgen der Starterbezeichnung des Regelwerks; einzelne feste Texte („noch im Turnier“, „Paare geschlagen“) sprechen von Paaren.

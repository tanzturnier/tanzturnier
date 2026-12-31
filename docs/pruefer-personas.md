# Prüfer-Personas

Feste Prüfer für die Software. Jede Persona liegt als Helfer-Definition unter `.claude/agents/pruefer-<name>.md` und ist damit in jeder Claude-Code-Sitzung in diesem Projekt aufrufbar, zum Beispiel: „Lass den Prüfer Protokollführer die Wertungserfassung testen.“

Alle Prüfer ändern nichts am Projekt und liefern eine Befundliste mit Schweregrad (`blockiert`, `stört`, `Kleinigkeit`).

| Persona | Aufruf | Blickwinkel |
|---|---|---|
| Turnierleiter unter Zeitdruck | `pruefer-turnierleiter` | den Ablauf eines Turniers vom Anlegen bis zur Siegerehrung aus Sicht des Turnierleiters |
| Protokollführer an der Wertungserfassung | `pruefer-protokollfuehrer` | die Erfassung der Wertungen von Papierzetteln |
| Check-in-Helfer ohne Einweisung | `pruefer-checkin-helfer` | den Check-in aus Sicht eines ehrenamtlichen Helfers, der das Programm zum ersten Mal sieht |
| Wertungsrichter am Tablet | `pruefer-wertungsrichter-tablet` | die digitale Wertung (Web-App und Apps für iOS und Android) auf Bedienbarkeit im Stehen, Fehlauslösungen, Verhalten bei Verbindungsabbruch und Unterschiede zwischen den drei Fassungen. Einsetzen nach Änderungen an src/server, den Digi-Seiten, der Digi-Ablage oder mobil/ |
| Beisitzer / Chairperson | `pruefer-beisitzer-chairperson` | Prüft, ob die regelrelevanten Entscheidungen am Turniertag regelkonform geführt und dokumentiert werden |
| Moderator und Publikum | `pruefer-moderator-publikum` | alles, was den Saal und die Öffentlichkeit erreicht |
| DTV-Prüfer für die Zertifizierung | `pruefer-dtv-zertifizierer` | Geht den Anforderungskatalog des DTV Punkt für Punkt gegen den gebauten Stand durch und rechnet Ergebnisse nach. Einsetzen vor einer Abnahme und nach größeren Änderungen an Regelkern, Druck oder ESV-Schnittstelle |
| DTV-Regelwerk gegen die gesamte TSO | `pruefer-dtv-regelwerk` | Hält Regeldatei und Rundenabläufe Ziffer für Ziffer gegen den Volltext der TSO: fehlende Fälle, falsche Werte, falsche Fundstellen |
| Skating-Experte | `pruefer-skating-experte` | Sucht gezielt die schwierigen Fälle der Auswertung |
| WDSF-Chairperson | `pruefer-wdsf-chairperson` | den Einsatz bei internationalen Turnieren nach WDSF-Regeln |
| WDSF-Regelwerk | `pruefer-wdsf-regelwerk` | Gleicht die Originalregeln der WDSF mit den Rundenabläufen ab: Fehlt eine Wettbewerbsart, stimmt der Ablauf der vorhandenen? Fehlendes ist hier immer ein Fund, auch wenn es dokumentiert ist |
| TAF-Regelwerk | `pruefer-taf-regelwerk` | Hält Regeldatei und Abläufe gegen den Volltext des TAF-Reglements: Discofox, Battles, Jack & Jill, Sichtung und alle übrigen Disziplinen |
| Abgleich der Ausgaben | `pruefer-ausgaben-abgleich` | dasselbe Turnier in Fenster, Druck, HTML, Feed, Saalmonitor, Video und Meldung: Steht überall dasselbe? |
| Versionswechsel und Altdaten | `pruefer-versionswechsel` | alte Dateien, ältere Sicherungen, gemischte Programmversionen und Updates mitten in der Veranstaltung: Geht etwas verloren? |
| Vereins-Admin mit altem Laptop | `pruefer-vereins-admin` | Installation, Start und Betrieb auf schwacher, alter Hardware und ohne Fachkenntnis |
| Netzwerk-Pechvogel | `pruefer-netzwerk-pechvogel` | den Mehrplatzbetrieb unter Störungen |
| Leiter der Turnierorganisation einer Großveranstaltung | `pruefer-grossveranstaltung` | drei Tage, drei Säle, über 1.000 Paare: spielt das Drehbuch `grossturnier-szenario.md` mit seinen Störfällen durch, allein und mehrere zugleich |
| Datenschutz- und Sicherheitsprüfer | `pruefer-datenschutz-sicherheit` | den Umgang mit personenbezogenen Daten und Geheimnissen |
| UX aus der Turnierpraxis | `pruefer-ux-turnierpraktiker` | alle Oberflächen aus Sicht eines Wertungsrichters und Turnierleiters, mit jahrelanger Erfahrung mit bisherigen Turnierprogrammen: Was ist unklar, was ist zu viel, wo fehlt Führung |
| Fernsehgrafik bei Sportübertragungen | `pruefer-tv-grafik` | die Videoausgabe mit dem Anspruch von Olympia und internationalen Meisterschaften: Informationsgehalt, Darstellung, Effekte und Fahren in der Livesendung |
| Vereinsmitglied ohne Grafikkenntnisse | `pruefer-video-laie` | den Vorlageneditor der Videoausgabe am laufenden Programm: 16 feste Aufgaben, nur mit Maus und Tastatur, ohne Quelltext und Handbuch |
| Fensterlayout bei wechselndem Inhalt | `pruefer-fensterlayout` | Fenster und Dialoge, deren Inhalt sich ändert: abgeschnittener Text, überlappende Felder, unerreichbare Knöpfe, auch bei langen Namen, großer Schrift, Englisch und kleinem Bildschirm |
| ESV-Schnittstelle | `pruefer-esv-schnittstelle` | den Datenaustausch mit der ESV: Laden, Ergebnisdatei Feld für Feld, Senden und seine Fehlerfälle; nur gegen die Attrappe |
| WDSF-Schnittstelle | `pruefer-wdsf-schnittstelle` | den Datenaustausch mit der WDSF: Laden, Statusfolge, Hochladen je Wertungssystem und die Fehlerfälle; nur gegen die Attrappe |
| Informationen für Moderation und Turnierleitung | `pruefer-moderation-turnierleitung` | ob am Mikrofon und an der Fläche in jedem Moment alle Angaben da sind, auf Papier und auf dem Tablet, vollständig, rechtzeitig und ohne Widerspruch |
| Kassenwart | `pruefer-kassenwart` | Startgeld, Zahlungen, Rücknahmen, Quittungen und Tagesabschluss auf den Cent, auch an mehreren Kassen |
| Dauerbetrieb | `pruefer-dauerbetrieb` | drei Tage ohne Neustart: Speicher, Tempo, Festplatte, Verbindungen, Tageswechsel und Ruhezustand |
| Testqualität | `pruefer-testqualitaet` | baut in einer Kopie Fehler ein und sieht nach, ob ein Test sie bemerkt |

## Pflege

- Neue Persona: Datei nach demselben Muster anlegen und hier eintragen.
- Ändert sich, was gebaut ist, die Prüfaufträge anpassen (vor allem Netzwerk, WDSF, digitale Wertung).
- Befunde der Prüfer sind Hinweise, keine Tatsachen: vor einer Änderung nachprüfen.
- Nach jeder Prüfrunde `pruefstatistik.md` fortschreiben. Kommen Prüfer dazu, ihre Befunde dort getrennt ausweisen, damit die Runden vergleichbar bleiben. Seit dem 31.12.2026 neu: ESV- und WDSF-Schnittstelle, Informationen für Moderation und Turnierleitung, Kassenwart, Dauerbetrieb, Testqualität.

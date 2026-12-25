# Prüfung Papiererfassung und Turnierabwicklung – 2026-12-25

Auftrag: Turnierabwicklung und Eingabe der Wertungen von Papierzetteln unter Zeitdruck. Runde 1 mit sechs Prüfern (Protokollführer,
UX, Turnierleiter, Beisitzer/Chairperson, Skating, WDSF), alle zunächst nicht einverstanden.

## Befunde der ersten Runde

| # | Schwere | Befund | Lösung |
|---|---|---|---|
| P1 | blockierend | Ein disqualifiziertes Paar kam nach seinen Kreuzen in die nächste Runde. | `vorrundenergebnis` (kern/rundenablauf): Schnitt und Folgefeld ohne Disqualifizierte (TSO C 19.1); bei den Ausgeschiedenen am Ende, im DTV ohne Platz. |
| P2 | blockierend | Nach einer Korrektur galten Bericht, Ergebnisliste, ESV-Datei und Unterschriften weiter als erledigt. | `unterlagenVeraltet` an jeder Stelle, die Wertungen, Ausfälle oder Vermerke ändert; nach dem Rundenende dazu ein Vermerk „alt → neu“ (`vermerkeKorrektur`). |
| P3 | blockierend | Ein neuer Ausfallvermerk ersetzte eine Disqualifikation ohne Hinweis; Dialog mit vorgewähltem Paar. | Rückfrage und Vermerk; Paar und Art sind nicht vorgewählt. |
| P4 | stört | Schnitt blieb nach einer Korrektur alt; „Runde behalten“ ohne Begründung. | Vorschlag wird gespeichert (`Runde::schnittVorschlag`) und verglichen; Begründung mit abweichenden Startnummern im Bericht. |
| P5 | stört | Lücken, doppelte Plätze und abweichende Kreuzzahl fielen beim Blick aufs Papier nicht auf. | Signalton bei jeder Abweichung; die Meldung steht, bis alles stimmt, dann übernimmt Eingabe von jedem Feld. |
| P6 | stört | Taste zu viel überschrieb das letzte Feld; doppelte Eingabe verschob den nächsten Zettel. | Letztes Feld gesperrt bis Rücktaste oder Bewegung; 400 ms Sperre nach dem Zettelwechsel. |
| P7 | stört | Strg+Eingabe übernahm auch leere und falsche Zettel sofort. | Leer nie; eine Abweichung wird erst gemeldet, der zweite Druck übernimmt wie abgegeben. |
| P8 | stört | Falsche Gesamtsumme bei Kreuzsummen führte mit der nächsten Eingabetaste in die Auswertung. | Ton, Meldung, Fokus bleibt in der Tabelle; Strg+→ geht bewusst weiter. |
| P9 | stört | Stichrunde: eigener, langsamer Dialog, der sich vor dem Tanzen öffnete. | Erst ansetzen, dann erfassen; dieselbe Tabelle wie der Zettel. |
| P10 | stört | Rückzug vor der Runde und Ausfall eines Wertungsrichters mitten in der Runde nicht abbildbar. | „Paar zieht zurück …“ mit Nachrücker auf dem Platz in der Auslosung; Wertungen des Wertungsrichters in der laufenden Runde streichen. |
| P11 | stört | AJS-Zettel nicht in der Folge des Ausdrucks; rote Felder ließen sich übergehen; Verlust bei „Abbrechen“. | Druckfolge, rotes Feld hält an, jeder Wert sofort gespeichert. |
| P12 | stört | Turnierfenster höher als ein Notebook. | Hohe Schritte rollen; Mindesthöhe im Selbsttest geprüft (760). |

Nebenbefund: Verbindungen im Saalnetz liefen über den Internet-Proxy des Rechners, wenn einer eingetragen war, und kamen dann nicht zustande.
Sie umgehen ihn jetzt.

## Befunde der zweiten Runde

Zehn Prüfer (zusätzlich Wertungsrichter am Tablet, Moderation/Publikum, DTV-Zertifizierung, Netzbetrieb).

| # | Schwere | Befund | Lösung |
|---|---|---|---|
| Q1 | blockierend | Nach Disqualifikationen stimmten Plätze der Ausgeschiedenen nicht; bei der WDSF ging es ohne genug Paare nicht weiter. | Disqualifizierte zählen je Runde, stehen für sich am Ende; bleiben weniger Paare als vorgesehen, kommen alle weiter. |
| Q2 | blockierend | ESV-Datei ordnete Werte nach einem Wertungsrichterwechsel der falschen Person zu. | Zuordnung über die Kennung; wer eine Runde nicht gewertet hat, steht dort mit null. Disqualifikationen und Wechsel stehen in den Vorkommnissen. |
| Q3 | blockierend | Ausfall eines Wertungsrichters mitten in der Runde: Kreuzsummen enthielten seine Kreuze, Streichen war endgültig, mit Ersatz gar nicht möglich, bei absoluter Wertung brach die Einteilung. | Summen werden geleert; das Gestrichene wird gemerkt und mit der Rücknahme wiederhergestellt; bei absoluter Wertung bleibt er als ausgefallen in seiner Gruppe, auch in den folgenden Runden. |
| Q4 | blockierend | Rückzug vor der Runde ließ sich nicht zurücknehmen; Nachrücken galt danach als abweichendes Feld. | „Rückzug zurücknehmen …“ mit altem Platz in der Auslosung; Nachgerückte und mit Begründung behaltene Felder gelten als entschieden. |
| Q5 | blockierend | Korrekturvermerke gingen beim Übernehmen des AJS-Dialogs verloren. | Der Ablauf des Turniers bleibt der aktuelle, der Dialog liefert nur die Runde. |
| Q6 | blockierend | Netzbetrieb: Zettel nahmen in „Nur Ansicht“ Eingaben an; danach ließen sich Kreuzsummen nicht mehr tippen; ein anderswo gelöschtes Turnier verschob die Seite auf das nächste. | Sperre gilt auch für Zettel und „Weiter“; jede Tabelle bekommt ihre Eingabeart zurück; Seiten merken sich die Turnierkennung; Stand wird vor der Freigabe verteilt. |
| Q7 | stört | Korrektur einer früheren Runde änderte unbemerkt, wer weiterkommt. | Hinweis im Reiter „Runden“ und offener Punkt vor dem Abschluss. |
| Q8 | stört | Digi-Endrunde mit ausgefallenem Paar verlangte dessen Platz. | Plätze 1 bis n nur für die Paare, die den Tanz tanzen; gesetzte Kreuze bleiben löschbar. |
| Q9 | stört | Tastatur: Fokus nach Dialogen weg, Ende des Stapels sprang zum ersten Feld, Eingabe nach dem letzten Zettel lief in die Auswertung. | Fokus zurück auf den Zettel; Ton am Stapelende; 400 ms Sperre auch vor „Weiter“; halbe Zettel öffnen am ersten leeren Feld; Tab geht wie Eingabe weiter. |
| Q10 | stört | Dialoge mit Vorauswahl oder ohne Rückfrage beim Ersetzen (Schrittbegrenzung, AJS-Ausfall, „ab Tanz“); Rücknahme einer Disqualifikation ohne Begründung. | Nichts vorgewählt, Rückfrage beim Ersetzen, Begründung ist Pflicht. |
| Q11 | stört | Stichrunde nur vollständig speicherbar. | Jeder Platz ist sofort gespeichert. |
| Q12 | stört | Wer schnell tippte, schob das automatische Speichern immer weiter hinaus. | Gespeichert wird spätestens nach drei Sekunden. |

## Befunde der dritten Runde

| # | Schwere | Befund | Lösung |
|---|---|---|---|
| R1 | blockierend | Eine AJS-Korrektur löschte die schon angelegte nächste Runde ohne Rückfrage. | Bei gleichem Feld bleibt die Runde; sonst dieselbe Rückfrage mit Sicherung wie nach Kreuzrunden, auch „Runde behalten“ mit Begründung. |
| R2 | blockierend | Fielen zwei Wertungsrichter nacheinander aus, landeten beim Zurücknehmen Wertungen in der falschen Spalte; ein Ersatz rutschte in die begonnene Runde. | Zuordnung nach Kennung; eine Runde mit gestrichenen Wertungen gilt als begonnen. |
| R3 | blockierend | Nach dem Bereitstellen im Netz stand ein schon offenes Turnierfenster ohne Ausweg auf „Nur Ansicht“. | Das Fenster fordert das Bearbeiten neu an; Hinweis und „Bearbeiten übernehmen“ sind immer da, auch wenn das Turnier wieder frei ist. |
| R4 | stört | Eingabe übersprang leere Felder bei Kreuzsummen und AJS; halb eingegebene Kreuzzettel begannen vorn. | Die Marke hält am leeren Feld (Pfeiltasten lassen es offen); ein angefangener Zettel geht hinter dem letzten Kreuz weiter. |
| R5 | stört | Die Meldung unter dem Zettel verdeckte das gewählte Feld; die Tastenhilfe stimmte nicht. | Das gewählte Feld bleibt sichtbar; Hilfe mit allen Tasten, auch Alt+Buchstabe. |
| R6 | stört | Nachrücken ließ sich nicht zurücknehmen; Auslosung und Nummernliste enthielten Paare, die nicht antreten. | „Nachrücken zurücknehmen …“; Auslosung nur mit antretenden Paaren. |
| R7 | stört | Nicht angetretene Paare standen zwischen Paaren mit null Kreuzen und konnten über den Schnitt kommen; die Summenkontrolle schwieg, sobald jemand fehlte. | Sie stehen hinter allen Angetretenen; die Summe wird genau geprüft, wenn nur Nichtantritte vorliegen. |
| R8 | stört | Disqualifikation nach dem letzten Tanz war nicht möglich, ein Rückzug überschrieb sie. | „nach der Runde“ als Auswahl; eine Disqualifikation bleibt stehen. |
| R9 | stört | Digi-Korrekturen nach dem Rundenende fehlten im Turnierbericht; Beschlüsse und „Trotzdem abschließen“ machten einen gedruckten Bericht nicht ungültig. | Vermerk mit Grund, Person und jedem geänderten Wert; Unterlagen gelten als veraltet, der Bericht wird neu angeboten. |
| R10 | stört | Fiel vor dem Umstellen auf AJS jemand aus, passte die Zahl der Wertungsrichter zu keiner Gruppe. | Die Person bleibt als ausgefallen in ihrer Gruppe (AJS-A5); zurück auf Kreuze zählt sie nicht. |
| R11 | stört | WDSF-Turniere zeigten TSO-Fundstellen und leere Klammern. | Eigene Texte ohne TSO. |
| R12 | stört | Digi: Ein geändertes Wertungsgericht verlangte eine neue Freigabe, angefangene Bögen gingen verloren. | Die Freigabe folgt dem Gericht, der angefangene Bogen zieht um. |
| R13 | stört | Dauernde Eingabe hielt den Stand für die anderen Rechner zurück; „Zurück“ ging trotz „Nur Ansicht“. | Gesendet wird spätestens nach zwei Sekunden; „Zurück“ und alle Schritte sind gesperrt, Rollen geht. |

## Befunde der vierten Runde

Zehn Prüfer, zwei Fehler im Regelkern (S1, S2), beide nur bei WDSF-Turnieren.

| Nr. | Schwere | Befund | Lösung |
|---|---|---|---|
| S1 | blockierend | WDSF: Traten weniger Paare an, als weiterkommen sollten, gab es keinen wählbaren Schnitt. | Alle Angetretenen kommen weiter. |
| S2 | blockierend | WDSF-Endrunde: Bei einer Disqualifikation nach dem letzten Tanz behielt das Paar seinen Platz, auch Platz 1. | Es ist immer Letzter der Runde, die anderen rücken auf. |
| S3 | stört | WDSF: Ein vor der Runde zurückgezogenes Paar teilte den Platz mit einem, das mit null Kreuzen getanzt hat; eine falsche Kreuzsumme fiel nach einem übernommenen Rückzug nicht auf. | Der Zurückgezogene steht dahinter; die Summe wird wieder genau geprüft. |
| S4 | stört | Papierzettel: Mit einem ausgefallenen Paar begann ein leerer Zettel hinter dessen Feld. | Nur eingetragene Kreuze zählen, der leere Zettel beginnt beim ersten Feld. |
| S5 | stört | Endrunde: War eine Lücke gefüllt, musste der Zettel bis zum Ende durchlaufen werden. | Die Eingabetaste übernimmt ihn aus dem gerade gefüllten Feld. |
| S6 | stört | Ein Ersatz in der absoluten Wertung verwarf die Entwürfe aller Tablets. | Die Freigabe folgt dem Wechsel, solange jeder andere in seiner Gruppe bleibt. |
| S7 | stört | Nach dem Zurückstellen von der absoluten Wertung auf Kreuze saß ein ausgefallener Wertungsrichter in der Folgerunde wieder im Gericht. | Er verlässt das Wertungsgericht des Turniers; der Ausfall bleibt zurücknehmbar. |
| S8 | stört | Zwei gestrichene Wertungsrichter: Das Zurücknehmen des einen holte den anderen leer zurück. | Jede Rücknahme holt nur den eigenen zurück. |
| S9 | stört | Absolute Wertung: Eine Disqualifikation ließ sich ohne Begründung ersetzen oder zurücknehmen. | Begründung ist Pflicht, der Vermerk nennt alten und neuen Stand. |
| S10 | stört | Ein offenes „Nur Ansicht“-Fenster am Hauptrechner nahm jedes frei werdende Turnier an sich. | Nur wer vorher bearbeiten durfte, meldet sich selbst wieder an; sonst bleibt der Knopf. |
| S11 | stört | „Nur Ansicht“: Die Startliste blieb bedienbar, Tabellen im Ablauf ließen sich nicht rollen. | Neu angelegte Felder werden mitgesperrt, Tabellen bleiben rollbar. |
| S12 | stört | Nach „Trotzdem abschließen“ galt der alte unterschriebene Bericht weiter; nach einem geteilten ersten Platz oder einer Stichrunde auch der gedruckte. | Beides gilt als neu zu drucken, „unterschrieben“ lässt sich danach noch setzen. |
| S13 | stört | WDSF-Drucke und Dialoge verwiesen auf TSO und ESV oder zeigten leere Klammern. | Eigene Texte für die WDSF, Unterschriftslinien statt ESV-Hinweis. |
| S14 | klein | Meldungen zum Nachrücken und zur Folgerunde sagten nicht, was zu tun ist. | Sie nennen den nächsten Schritt. |
| S15 | klein | Nichtangetretene wurden als Nachrücker angeboten und trugen „Gleichstand am Schnitt“. | Beides entfällt; in der Qualifikationsübersicht stehen sie hinter den Angetretenen. |

## Befunde der fünften Runde

| # | Schwere | Befund | Lösung |
|---|---|---|---|
| T1 | blockierend | WDSF-Endrunde mit Disqualifikation: Ergebnisliste, Wertungstabelle und Bildschirm zeigten noch die Plätze vor dem Aufrücken, Siegerehrung und Urkunden die danach. | Alle nehmen den Platz aus dem Gesamtergebnis. |
| T2 | stört | Das disqualifizierte Paar stand je Ausgabe anders da; die Fußnote nannte auch bei der WDSF die TSO. | WDSF: „6. D“ und eigene Fußnote; DTV wie bisher „D“ ohne Platz. |
| T3 | stört | Ein abgeschlossenes Turnier ließ sich nach einer Freigabe im Netz ohne Vermerk ändern (Zuschauer, Genehmigung). | Nach der Freigabe gilt wieder der Stand des Turniers; nach dem Abschluss nehmen die Felder nichts an. |
| T4 | stört | „Nur Ansicht“: Qualifikation und Endrundenergebnis ließen sich nicht rollen. | Beide Tabellen bleiben rollbar. |
| T5 | stört | Digi: Ein Bogen vom letzten Turnier auf demselben Tablet löste „bitte neu werten“ aus. | Der Bogen merkt sich die Kennung der Veranstaltung; fremde werden still entfernt. |
| T6 | stört | Digi, absolute Wertung: „2 von 3 Bögen erfasst“ zählte Ausgefallene mit. | Sie zählen nicht mehr mit. |
| T7 | klein | Endrunde mit zwei Lücken: Strg+Eingabe legte den Zettel zurück, ohne die zweite zu zeigen. Nach dem Zurückholen übernahm die Eingabetaste nicht. | Strg+Eingabe springt zur nächsten Lücke, die Eingabetaste übernimmt auch nach dem Zurückholen. |
| T8 | klein | Kreuzsummen kamen nach zwei gestrichenen Wertungsrichtern für das falsche Gericht zurück. | Sie kommen nur zurück, wenn wieder dieselben werten, sonst bleiben sie leer. |
| T9 | klein | Absolute Wertung: Zurückgezogene galten als Gleichstand an der Grenze, die Folgerunde ließ sich nicht anlegen. | Es kommen höchstens die gewerteten Paare weiter. |
| T10 | klein | WDSF-Bericht ohne Unterschriftslinie der Chairperson; TSO in zwei Kurzhinweisen. | Linie ergänzt, Hinweise ohne TSO. |
| T11 | klein | Neustart der Bereitstellung: Ein „Nur Ansicht“-Fenster am Hauptrechner nahm dem anderen Rechner das Turnier weg; auf Startliste und Digis waren danach gesperrte Felder frei. | Es bleibt bei „Nur Ansicht“; die sichtbare Seite wird nach dem Stand des Turniers neu gefüllt. |

## Befunde der sechsten Runde

| # | Schwere | Befund | Lösung |
|---|---|---|---|
| U1 | stört | Videoausgabe, WDSF: Das disqualifizierte Paar stand auf dem letzten Platz, daneben seine Siegerzahlen. | Der Platz bleibt, die Zahlen entfallen; mit Probe. |
| U2 | klein | T7 wirkte nur halb: Auf einem zurückgeholten Endrundenzettel übernahm die Eingabetaste nach der letzten Lücke nicht; danach ging es durch die fertigen Zettel statt zu „Weiter“. | Eine Eingabetaste übernimmt und geht zum nächsten offenen Zettel oder zu „Weiter“. Der Selbsttest tippt jetzt eine ganze Endrunde. |
| U3 | klein | HTML „Plätze je Tanz“ und gedruckte Wertungstabelle nannten die Disqualifikation nicht oder ließen „geteilt“ stehen. | Beide wie die Ergebnisliste, mit Fußnote. |
| U4 | klein | Digi: Ein korrigiertes Datum der Veranstaltung konnte einen nicht übertragenen Bogen entfernen. | Es zählt die feste Kennung der Veranstaltung. |
| U5 | klein | Neustart der Bereitstellung: War am Hauptrechner nur ein „Nur Ansicht“-Fenster offen, blieb es ohne Sperre bedienbar. | Es geht sofort wieder auf „Nur Ansicht“. |

## Bewusst so

- Die Erfassung folgt dem Zettel, den dieses Programm druckt: 15 Paare je Seite, Tanz für Tanz. Wer fremde Zettel verwendet, kann mit den
  Pfeiltasten anders gehen.
- Einzelne Korrekturen werden vermerkt, aber nicht einzeln begründet.
- Abbruch innerhalb eines Tanzes der Endrunde: Die TSO regelt nicht, wie ein halb gewerteter Tanz zählt; Entscheidung der Turnierleitung.
- Zeigt das Turnierfenster „Nur Ansicht“ und wird das Turnier frei, übernimmt es das Bearbeiten erst auf Knopfdruck.
- Ein Paar, das nicht antritt, zählt bei der Obergrenze von zwölf Paaren (TSO F I 6.5.4.4) mit: Die TSO sagt nicht, ob gemeldete oder
  angetretene Paare gemeint sind.

## Selbst prüfen

`TANZTURNIER_SELBSTTEST_TEIL=erfassung` mit `--selbsttest` läuft in Sekunden und tippt eine ganze Vorrunde mit der Tastatur (docs/bauen.md).

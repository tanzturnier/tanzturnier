# UI/UX-Review Tanzturnier

## Rahmen

Review aus Sicht eines Turnierleiters mit TSO-Erfahrung und Vereinsalltag. Die aktuelle Oberfläche wurde über den eingebauten Oberflächen-Selbsttest gestartet und anhand der dabei erzeugten Screenshots der zentralen Abläufe geprüft.

Die Screenshots liegen in [audit/screenshots](./screenshots).

## Gesamturteil

Die Anwendung bildet den Turnierprozess fachlich plausibel ab und macht viele TSO-Sperren transparent. Die Oberfläche ist aber noch nicht intuitiv genug für den hektischen Turnierbetrieb: Sie zeigt häufig den internen Prozess statt der nächsten Entscheidung des Turnierleiters. Dadurch muss der Nutzer wissen, wo er sich im Ablauf befindet, welche Unterlage fehlt und warum ein Schritt gesperrt ist.

Die wichtigste Leitidee für die Überarbeitung sollte sein: **„Was ist jetzt als Nächstes zu tun, und was blockiert mich gerade?“**

## Ablauf und Gesundheitszustand

1. **Veranstaltung wählen — mittel**  
   Die Tabelle ist verständlich, aber „Neue Veranstaltung …“, „Duplizieren“ und „In den Papierkorb …“ sind gleichrangig. Der Pfad und der Status „Webserver: kein freier Port“ wirken wie interne Diagnoseinformationen und konkurrieren mit der eigentlichen Auswahl.

2. **Turniere der Veranstaltung — mittel**  
   Viele Turniere werden in einer langen Tabelle und zusätzlich in einer Baum-Navigation gezeigt. Die doppelte Informationsarchitektur ist leistungsfähig, aber für den Einstieg schwer lesbar. Ein Turnierstatus ist nur indirekt über Rundenzahl und Meldungen erkennbar.

3. **Check-in — gut**  
   Suche, Paarliste und Anwesenheitsstatus sind für den Einsatz vor Ort brauchbar. „0 von 1 anwesend“ und „anwesend seit …“ mischen jedoch zwei unterschiedliche Statuslogiken. Die wichtigste Aktion nach einem Treffer ist nicht deutlich genug hervorgehoben.

4. **Rundenermittlung / Auslosung — mittel**  
   Die Fachinformationen sind vorhanden. „Kreuzvorgabe“, „Einzelkreuze je Wertungsrichter“ und „Auslosung der Gruppen“ stehen aber ohne kurze Erklärung nebeneinander. Der große Leerraum und die rechte Unterlagenliste lassen den zentralen nächsten Schritt weniger prominent erscheinen.

5. **Wertungen erfassen — mittel**  
   Die Tabellenstruktur ist grundsätzlich passend. Für die laufende Eingabe fehlen jedoch ein deutlich sichtbarer Fortschrittsstatus pro Wertungsrichter und eine starke visuelle Rückmeldung, welche Zelle als Nächstes erwartet wird. Der Hinweistext ist klein und weit vom Eingabefeld entfernt.

6. **Qualifikation — gut mit Verständlichkeitsrisiko**  
   Die Entscheidung „weiter“ ist klar sichtbar. Die automatische Platzierung und das Feld „Begründung“ sollten noch stärker erklären, ob hier eine TSO-Entscheidung dokumentiert wird oder nur ein interner Hinweis.

7. **Endrundenergebnis — mittel**  
   Die Ergebnisliste ist kompakt, aber Spalten wie „LW“, „TG“, „WW“, „SF“, „QS“, „Summe“, „Regel“ und „Geschl.“ sind ohne Legende nicht selbsterklärend. Für Experten ist das erlernbar, unter Zeitdruck aber unnötig fehleranfällig.

8. **Turnierende — kritisch**  
   Die Ansicht zeigt offene Punkte, aber alle Kontrollkästchen erscheinen zunächst als bereits angehakt. Das erzeugt einen widersprüchlichen Eindruck: Die Oberfläche signalisiert zugleich „erledigt“ und „1 Fehler / Ergebnisliste nicht erstellt / Turnierbericht fehlt“. Der Abschluss-Button ist zwar vorhanden, aber die Konsequenz und die Reihenfolge der offenen Punkte sind nicht ausreichend priorisiert.

9. **Turnierfenster / Rundenübersicht — mittel**  
   Die Tabs sind logisch, aber die Oberfläche verteilt den Prozess auf Tabs, Breadcrumb und Unterlagenliste. Ein Turnierleiter muss mehrere Orientierungssysteme gleichzeitig lesen.

## Wichtigste UX-Probleme

### P0 — Abschlusszustand widersprüchlich

In `08-abschluss.png` sind Pflichtpunkte abgehakt, während darunter gleichzeitig offene Fehler aufgelistet werden. Für den Turnierleiter muss unmissverständlich sein:

- was bereits erledigt ist,
- was noch fehlt,
- was nur eine Warnung ist,
- ob der Abschluss erlaubt ist.

Empfehlung: offene Punkte als eigene, nicht abgehakte Liste mit Statusfarben und Aktionen darstellen. Oben eine klare Zusammenfassung: **„Noch nicht abschließbar — 3 Punkte offen“**. Den Abschluss-Button deaktivieren oder mit „Trotzdem abschließen …“ als ausdrücklich begründungspflichtige Ausnahme beschriften.

### P0 — Der nächste Schritt ist nicht dominant genug

In den Ablaufansichten steht der Prozess als Breadcrumb oben, während die wichtigste Aktion meist unten rechts steht. Das funktioniert, wenn man die Anwendung bereits kennt, nicht aber bei einem Turnier, das gerade live läuft.

Empfehlung: eine feste Kopfzeile mit `Aktueller Schritt`, `Status`, `Nächste Aktion` und `Blocker`. Beispiel: **„Wertung erfassen · 3/5 Wertungsrichter vollständig · 2 Zettel offen“**.

### P1 — TSO-Regeln sind technisch, aber nicht handlungsorientiert formuliert

Texte wie „Endrunde mit sechs Paaren (F I 6.7.3, 6.5.4.4)“ oder „Abweichende Zahl der Wertungsrichter genehmigt“ sind fachlich korrekt, beantworten aber nicht direkt die Handlungsfrage.

Empfehlung: zweistufige Darstellung: zuerst Klartext, danach Regelverweis. Beispiel: **„6 Paare qualifiziert — reguläre Endrunde nach TSO“** und daneben ein aufklappbarer Link `TSO-Begründung anzeigen`.

### P1 — Statusfarben und Statusformen fehlen

Viele Zustände werden nur über Text, Häkchen oder deaktivierte Buttons vermittelt. Im Betrieb sollte ein Turnierleiter auf einen Blick erkennen: bereit, läuft, wartet, blockiert, abgeschlossen.

Empfehlung: ein konsistentes Statussystem mit Symbol + Text + Farbe; Farbe nie allein verwenden. Zum Beispiel `Bereit`, `Läuft`, `Wartet auf Eingabe`, `Blockiert`, `Abgeschlossen`.

### P1 — Zu viele konkurrierende Navigationsebenen

Die Oberfläche kombiniert Hauptmenü, linke Navigation, Baum, Tabs, Breadcrumb und rechte Unterlagenliste. Jede Ebene ist für sich plausibel, zusammen entsteht aber Orientierungsarbeit.

Empfehlung: den Live-Turniermodus auf eine primäre Prozessnavigation reduzieren. Stammdaten und Druck/Export können in einem separaten Verwaltungsmodus bleiben.

### P2 — Tabellen benötigen Legenden und bessere Hierarchie

Die Endrunden- und Turnierlisten sind informationsreich, aber visuell gleichförmig. Spaltenkürzel und viele Zahlen erhöhen die kognitive Last.

Empfehlung: wichtige Spalten standardmäßig zeigen, Fachspalten über `Weitere Details` einblendbar machen und Kürzel mit Tooltip/Legende versehen. Die zentrale Identität eines Paares sollte stärker von den Auswertungswerten getrennt werden.

## Positive Ansätze

- Der Ablauf ist fachlich als Prozess erkennbar und bildet die TSO-relevanten Stationen ab.
- Die Check-in-Suche ist schnell auffindbar und für die Praxis gut angelegt.
- Die Anwendung verhindert kritische Übergänge bei unvollständigen Wertungen.
- Unterlagen sind kontextbezogen neben dem jeweiligen Schritt sichtbar.
- Die Ergebnisansicht zeigt die für die Entscheidung relevanten Daten kompakt.

## Barrierefreiheit und Bedienbarkeit

Aus Screenshots sichtbar:

- Viele Texte und Statushinweise sind klein und grau; im hellen Turnierbetrieb kann der Kontrast problematisch sein.
- Deaktivierte Buttons und abgehakte Kontrollkästchen sind nicht immer eindeutig voneinander zu unterscheiden.
- Die Bedienung scheint stark tabellen- und mausorientiert; die Tastaturführung und Fokusreihenfolge konnten aus Screenshots nicht belastbar geprüft werden.
- Farbliche Hervorhebungen sollten immer durch Text oder Symbol ergänzt werden.

Nicht aus Screenshots prüfbar: Screenreader-Namen, Tab-Reihenfolge, Tastaturbedienung aller Dialoge, Kontrastwerte und Skalierung bei großer Schrift.

## Empfohlene nächste Schritte

1. Turnierablauf auf die vier Zustände `Bereit`, `Läuft`, `Wartet`, `Abgeschlossen` reduzieren und pro Ansicht einen klaren nächsten Schritt zeigen.
2. Abschlussansicht neu strukturieren: offene Punkte zuerst, erledigte Nachweise darunter, Abschluss nur bei eindeutigem Zustand.
3. TSO-Hinweise in Klartext plus aufklappbaren Regelverweis umformulieren.
4. Status- und Fortschrittsanzeige für Check-in, Wertungszettel und Unterlagen vereinheitlichen.
5. Mit 2–3 echten Turnierleitern einen 30-Minuten-Test durchführen: „Lege ein Turnier an, checke Paare ein, führe eine Vorrunde durch, schließe das Turnier ab.“ Messen: Suchzeit, Fehlklicks, Rückfragen, Abbrüche.

## Testlauf-Hinweis

Der eingebettete Oberflächen-Selbsttest konnte die Ansichten erzeugen und viele Fachabläufe erfolgreich durchlaufen. Er endete jedoch mit Fehlern beim Netz-/Mehrplatz-Selbsttest: Webserver/Port und Live-Suche waren in der Umgebung nicht verfügbar. Diese Bereiche sind deshalb nicht als UX-validiert zu betrachten.

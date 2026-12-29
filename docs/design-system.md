# Tanzturnier Design System

Status: Version 0.1 – Grundlage aus dem UI/UX-Review

## Zweck

Das Design System unterstützt Turnierleiter im Live-Betrieb. Jede Ansicht soll drei Fragen schnell beantworten:

1. Wo bin ich im Turnierablauf?
2. Was ist der nächste sichere Schritt?
3. Was blockiert den Schritt – und wie kann ich das beheben?

## Designprinzipien

### 1. Nächster Schritt vor Fachdetails

Die primäre Aktion steht sichtbar und eindeutig an der Stelle, an der der Blick nach dem Lesen des Status landet. TSO-Details bleiben verfügbar, dominieren aber nicht die Arbeitsfläche.

### 2. Blocker sind handlungsfähig

Ein Blocker besteht immer aus Zustand, Ursache und möglicher Lösung:

`Wertung nicht vollständig` → `2 von 5 Zetteln fehlen` → `Wertungsrichter auswählen`

### 3. TSO in Klartext, Regelverweis als Beleg

Zuerst steht die praktische Aussage. Der Paragraph ist eine aufklappbare Begründung, kein alleinstehender UI-Text.

### 4. Ein Zustand hat eine Sprache

Die gleichen Zustände heißen in jeder Ansicht gleich und werden mit Symbol, Text und Farbe dargestellt. Farbe allein trägt nie die Bedeutung.

### 5. Live-Betrieb braucht Ruhe

Wichtige Informationen sind groß, kontrastreich und stabil. Sekundäre Informationen, technische Diagnosen und seltene Einstellungen treten zurück.

## Farbrollen

Die Rollen sind wichtiger als einzelne Hex-Werte. Die Werte unten gelten für den hellen Standardmodus.

| Rolle | Wert | Verwendung |
|---|---|---|
| `surface` | `#FFFFFF` | Arbeitsfläche, Tabellen |
| `surface-subtle` | `#F5F7FA` | Nebenflächen, ruhige Bereiche |
| `border` | `#D6DAE1` | Tabellen- und Komponentengrenzen |
| `text` | `#1B1F24` | Primärer Text |
| `text-muted` | `#5F6873` | Zusatzinformationen |
| `brand` | `#1769AA` | Auswahl, Primäraktion, Fokus |
| `brand-strong` | `#0E4F85` | Hover/aktive Primäraktion |
| `success` | `#207A45` | erledigt, freigegeben |
| `warning` | `#9A6700` | Aufmerksamkeit, noch prüfbar |
| `danger` | `#B3261E` | Blocker, Fehler, nicht abschließbar |
| `info` | `#496A8A` | erklärende Hinweise |

Kontrast: Text und Statuslabel müssen auch ohne Farbwahrnehmung unterscheidbar bleiben. Für Status immer zusätzlich ein Symbol oder eine eindeutige Bezeichnung verwenden.

## Typografie

Vier Stufen, alle relativ zur Systemschrift (macOS 13 pt, Windows 10,5 pt). Keine festen Pixelgrößen. Quelle ist `Schriftstufe` in `src/app/gestaltung.h`.

| Stufe | Faktor | Verwendung |
|---|---|---|
| `Klein` | 0,87 | Zusatz, Abschnitt der Seitenleiste, Statusleiste; nie die einzige Erklärung |
| `Text` | 1 | alles Übrige; Abschnitte, Zustand und Kartentitel halbfett |
| `Titel` | 1,3 | Seite, Turnier, Zettel, Wertungstabelle, Auslosung und andere Angaben zum Ansagen |
| `Zahl` | 2 | die eine Zahl des Schritts, Kennzahlen der Übersicht |

Regeln:

- Innerhalb einer Stufe wird mit Fettdruck oder gedämpfter Farbe unterschieden, nicht mit einer Zwischengröße.
- Größer als `Zahl` sind nur Codes zum Abtippen (Kopplung) und das Zeichen im Problemdialog.
- Hinweise, die eine Entscheidung verhindern, dürfen nicht kleiner oder kontrastärmer sein als der umgebende Standardtext.

## Die eine Zahl

Zählt ein Schritt etwas, steht die Zahl groß rechts neben der Überschrift: „2 von 9 Paare anwesend“, „3 von 5 Zettel erfasst“ (`#standzahl`). Sie kommt in Teilen aus `weiterHindernis` (`ist`, `soll`, `einheit`), nicht aus dem Text. In der Statuszeile neben „Weiter“ steht dann nur, was die Zahl nicht sagt: „Noch 7 offen“ (`rest`). Zählt der Schritt nichts, bleibt der Platz leer. Höchstens eine große Zahl je Seite, außer in der Übersicht.

## Abstände und Layout

- Raster 4 px mit fünf Stufen (`abstand` in `src/app/gestaltung.h`): 4 zusammengehörende Zeilen, 8 Teile einer Gruppe, 12 Karten und Felder nebeneinander, 16 zwischen Gruppen und am Fensterrand, 24 Einrückung. Kein reines 8er-Raster: In Tabellen und Masken kostet es zu viele Zeilen.
- Wo nichts gesetzt ist, gilt der Abstand des Systemstils.
- Komponentenhöhe: mindestens 32 px
- Primäre Aktion: mindestens 36 px Höhe
- Linke und rechte Hauptspalte: klare Trennung statt vieler verschachtelter Rahmen
- Eine Seite hat genau eine primäre Aktion

## Kopfband in Check-in und Übersicht

Das Check-in-Fenster und „Tanzturnier Check-in“ tragen oben ein randloses Band in Marineblau und Petrol (`Kopfband`), den Farben der Digi-App. Darauf stehen Veranstaltung, Verbindung und die Zahl des Arbeitsbereichs. Die Zahl gilt immer für den ganzen Arbeitsbereich, auch während einer Suche. Meldungen, die eine Handlung verlangen (unbekannter Code, doppelte Startnummer), stehen in einem Kasten unter der Liste, der sonst fehlt.

Die Übersicht trägt dasselbe Band: Veranstaltung und Zeit, darunter am Turniertag die erledigten Turniere und die Verspätung, vorher die Tage bis zum Beginn.

Sonst gibt es am Desktop keine Schmuckflächen, kein Glas und kein Stimmungslicht: Farbe bedeutet dort einen Zustand.

## Übersicht am Turniertag

- Hauptsache ist „Läuft jetzt“: je Turnier eine Karte mit nächstem Schritt, Runde, Fläche und großer Zahl. Ein Klick öffnet das Turnierfenster.
- Daneben schmaler „Als Nächstes“ und der Fortschritt. Läuft nichts, rückt „Als Nächstes“ in die breite Spalte.
- Hervorgehoben (`Wartet`) wird unter „Als Nächstes“ nur, was in höchstens 30 Minuten beginnt oder überfällig ist und noch offene Paare hat.
- Eingecheckt, Nachmeldungen und Startgeld stehen in einer ruhigen Zeile unter dem Band; „›“ zeigt, dass ein Klick etwas öffnet.

## Zustandsmodell

| Zustand | Symbol | Textbeispiel | Primäre Farbe |
|---|---|---|---|
| `Bereit` | Kreis | „Bereit für Start“ | `brand` |
| `Läuft` | Punkt/Spinner | „Wertung läuft“ | `brand` |
| `Wartet` | Uhr | „Wartet auf 2 Wertungszettel“ | `warning` |
| `Blockiert` | Ausrufezeichen | „4 Punkte vor dem Abschluss offen, davon 1 Fehler – erst korrigieren“ | `danger` |
| `Erledigt` | Haken | „Runde abgeschlossen“ | `success` |
| `Hinweis` | Info | „Nach TSO werden 6 Paare weitergenommen“ | `info` |

Abgrenzung `Wartet`/`Blockiert` im Ablauf: Die Art kommt aus der Prüfung selbst (`weiterHindernis` in `src/kern/ablauf.h`), nicht aus dem Text. `Wartet` = normaler Arbeitsstand, es fehlt noch eine Eingabe (Anwesenheit, Zettel, Auslosung, Begründung, Turnierleiter; am Turnierende fehlende Unterlagen wie Ergebnisliste, Turnierbericht, Bereitlegen der Zettel: „5 Punkte vor dem Abschluss offen“). `Blockiert` = Fehler oder Regelverstoß (z. B. zu wenige Wertungsrichter ohne Genehmigung, Auslosung passt nicht, Endrunde nicht auswertbar; am Turnierende Fehler im Wertungsgericht, Eingabefehler, keine Endrunde). Ist nichts offen, entfällt die Statuszeile; die Zahl steht im Kopf (siehe „Die eine Zahl“). Turnier, Runde und Paarzahl stehen nur in der Überschrift. Der Grund steht genau einmal, direkt neben dem gesperrten Knopf.

## Ablauf: so wenig Text wie möglich

Zielgruppe des geführten Ablaufs (Reiter „Check-in“, laufende Runde, „Abschluss“) ist, wer Turniere kennt (Entscheidung 2026-12-25). Der Bildschirm zeigt Daten, Zahlen und Knöpfe; er erklärt weder Regeln noch Bedienung.

- Kein Text, der wiederholt, was Knopf, Überschrift oder Tabelle schon sagen. Erklärungen gehören in den Tooltip, Tasten in die Hilfe hinter `?`.
- Sichtbar bleibt, was den nächsten Schritt sperrt, ein Regelverstoß oder eine Eingabe, die nicht stimmt, mit Zahl, Stelle und Fundstelle.
- Unterlagen: jede Liste des Schritts hat ihre Zeile: links der Name, rechts bündig ein quadratischer Knopf nur mit Druckersymbol (32 px, Name als Tooltip und für Vorlesehilfen). Keine wandert in ein Menü (Entscheidung 2026-12-25).
- Über den Unterlagen wählt ein Feld „Aktueller Schritt“ (Vorgabe), „Turnier gesamt“ oder eine angelegte Runde; der Ablauf bleibt stehen, jeder Schrittwechsel stellt zurück. Es zeigt nur, was es schon gibt; Fehlendes mit Grund steht unter „Drucken …“. Ein Reiterwechsel stellt ebenfalls zurück. Unter den Listen, in jedem Schritt: „Druckeinstellungen …“; rollt mit, damit die Mindesthöhe des Fensters nicht wächst (Entscheidung 2026-12-29). Darunter „Turnierbericht …“, jederzeit und mit dem bisherigen Stand; er fehlt nur, wenn die Listen darüber ihn schon nennen.
- Seltene Aktionen stehen im Menü „Sonderfall …“ neben „‹ Zurück“ und nur in den Schritten, in denen sie möglich sind (`aktualisiereSonderfaelle` in `src/app/ablaufseite.cpp`).
- Blau ist nur der nächste Handgriff: beim Check-in „Erste Runde festlegen“ erst, wenn kein Paar mehr offen ist (vorher mit Rückfrage); bei offenem Gleichstand um Platz 1 „Stichrunde …“, „Weiter“ wartet auf die Entscheidung; am Turnierende „Trotzdem abschließen …“, wenn kein offener Punkt mehr zu beheben ist (Entscheidung 2026-12-25).
- Gelbe Statuszeile und kein blaues „Weiter“, wenn es zwar weitergeht, aber etwas nicht aufgeht: offene Paare beim Check-in, Kreuzsummen neben dem Soll („Trotzdem auswerten“).
- Der Knopf nennt das Ziel: „Endrunde anlegen“, „Zwischenrunde anlegen“, „Wertungen erfassen“.
- Rückfragen vor Folgenreichem bleiben ausführlich: dort wird entschieden, nicht erklärt.

## Kernkomponente: Nächster Schritt / Blocker

### Aufbau

```text
[Statussymbol]  AKTUELLER STATUS
                Kurze Erklärung in Klartext
                [Primäre Aktion] [Details / TSO-Begründung]
```

### Regeln

- Im Ablauf steht der Status als eine Zeile unten zwischen „‹ Zurück“ und der Hauptaktion (`#ablaufstatus`), das Zustandswort nur für Vorlesehilfen.
- Die Erklärung nennt Zahlen, wenn sie die Entscheidung erleichtern.
- Der Primärbutton beschreibt die Handlung, nicht nur das Ziel: `Wertung fortsetzen` statt `Weiter`.
- Bei einem Blocker steht die Reparaturaktion direkt daneben.
- `Weiter` darf nur verwendet werden, wenn der Schritt wirklich eindeutig ist.

### Beispiele

```text
WARTET AUF EINGABE
3 von 5 Wertungszetteln vollständig · 2 Zettel fehlen
[Fehlende Zettel anzeigen] [Wertung fortsetzen]
```

```text
Ergebnisliste nicht erstellt (TSO D 5.5.5)               [Ergebnisliste erstellen …]
Turnierbericht fehlt (TSO C 16.3.2)                      [Turnierbericht erstellen …]
[‹ Zurück]  2 Punkte vor dem Abschluss offen  [Trotzdem abschließen …] [Turnier abschließen]
```

Fehlende Unterlagen sind am Turnierende normale Restarbeit (`Wartet`, gelb), kein zweiter roter Kasten. Nur ein Fehler (z. B. im Wertungsgericht, mit Knopf „Wertungsgericht prüfen …“) macht den Stand `Blockiert`.

### Startwarnung (Schritte Prüfung und Check-in)

Auffälligkeiten, die den Start nicht sperren, aber gesehen werden müssen, stehen in einem eigenen Kasten über dem Inhalt (`startwarnungen` in `src/kern/ablauf.h`):

- Voll rot, ohne Überschrift: Regelverstoß im Wertungsgericht, z. B. zwei Wertungsrichter eines Vereins, für den ein Paar startet (TSO D 8.3.3), oder Wertungsrichter, die am Turniertag nicht eingecheckt sind.
- Gelb, ohne Puls: am Turniertag ist noch gar kein Wertungsrichter eingecheckt. Wer den Check-in der Wertungsrichter nicht nutzt, bekommt keinen roten Kasten.
- Beim roten Kasten ist die Abhilfe blau (`Wertungsgericht ändern …`, sonst `Wertungsrichter einchecken …`); der Startknopf heißt „Trotzdem beginnen“ und ist nicht hervorgehoben.
- Der rote Kasten pulst dreimal im Sekundentakt, wenn er auftaucht oder sich sein Inhalt ändert, und bleibt dann ruhig stehen. Kein Dauerblinken.
- Daneben die Reparaturaktion: „Wertungsrichter einchecken …“ bzw. „Wertungsgericht ändern …“. Der Text steht nicht noch einmal in den Hinweisen unten.

## Komponentenregeln

### Buttons

- Eine primäre Aktion pro Bereich, gefüllt in der Akzentfarbe (`setzeHauptaktion` in `src/app/systemfarben.h`); gesperrt ohne Füllung.
- Sekundäre Aktionen als normale Buttons.
- Potenziell folgenreiche Aktionen mit Verb und Konsequenz benennen: `Neu auslosen …`, `Turnier abschließen`.
- Fachliche Aktionen tragen immer Text (`Neu auslosen …`, `PINs freigeben`). Für sie gibt es kein Symbol, das unter Zeitdruck sicher gelesen wird. Einzige Zugabe: ein Drucker vor dem Text an jedem Knopf, der druckt oder eine Druckvorschau öffnet (`setzeDrucksymbol` in `src/app/systemfarben.h`); „erstellen …“ in der Liste der offenen Punkte und `Vorschau …` im Druckdialog bleiben ohne.
- Nur Symbol: allein bei allgemein bekannten Werkzeugen (`?`, `−`, `+`) und beim Drucker in der Spalte „Unterlagen“, dort mit dem Namen der Liste davor; immer mit Tooltip und zugänglichem Namen.
- Ein Knopf klingt nie wie ein Zustand: `Start der Runde melden` statt `Runde läuft`. Ein Knopf, der nur einen sichtbaren Reiter öffnet, entfällt.
- Rückfragen im Ablauf antworten mit dem Verb der Aktion (`Neu auslosen` / `Abbrechen`), nicht mit Ja/Nein (`Systemmeldung::bestaetige`); Vorgabe und Esc sind der Abbruch, und der Abbruch ändert und vermerkt nichts. Ja/Nein bleibt nur bei echten Wissensfragen.
- Ganz rechts unten steht immer die Hauptaktion; Ausnahmewege (`Trotzdem abschließen …`) stehen links daneben, solange der normale Weg offen ist.
- Deaktivierte Buttons erhalten eine sichtbare Begründung in der Nähe.
- Drucken: je Liste ein eigener Knopf, der direkt die Vorschau öffnet (Spalte „Unterlagen“ im Ablauf, Zeilen im Dialog „Listen drucken“). Keine Auswahl in einer Liste mit gemeinsamem Knopf darunter; nur mehrere Listen zusammen laufen über Haken und „Angehakte zusammen …“.
- Knopf in einer Listenzeile: Text und Knopf in getrennte Zellen (`QTableWidget`) oder beides ins Widget. Nie Text der Zelle unter einem Widget (`setItemWidget`, `setCellWidget`): Qts Stil „windows11“ lässt ihn weg, unter macOS und Linux fällt das nicht auf. Der Selbsttest stellt das am Druckdialog nach.

### Tabellen

- Identität links: Startnummer, Paar, Verein.
- Entscheidung rechts: Status, Ergebnis, nächste Aktion.
- Kürzel mit Tooltip oder Legende.
- Keine Spalte schmaler als ihr Inhalt (sehr lange Texte: 40 Zeichen). Reicht der Platz nicht, rollt die Tabelle waagerecht. Das regelt `src/app/spaltenbreiten.h` für alle `QTableWidget`, auch für Spalten mit `QHeaderView::Stretch`; ausgenommen sind die Erfassungstabellen für Wertungen. Eine Spalte, die mit Absicht gekürzt wird, braucht eine Sprechblase und die Eigenschaft `kRestKuerzen`.
- Tabellenzeilen mindestens 32 px hoch.
- Status nie nur über Hintergrundfarbe markieren.

### Fenster und Dialoge

- Nach jeder Änderung des Inhalts ist alles lesbar, ohne dass jemand am Fenster zieht. Dialoge (`QDialog`) wachsen dafür von selbst (`src/app/fenstergroesse.h`), bis zur Höhe des Bildschirms. Lange Dialoge und andere Fenster brauchen `rollbar()` (`src/app/systemfarben.h`). Prüfen lassen: `pruefer-fensterlayout`.
- Jedes Fenster passt auf 1280 x 720 Punkte (1920 x 1080 bei 150 %). Lange Knopfreihen brechen um (`Umbruchzeile`), gestapelte Seiten liegen in einem `Seitenstapel` (`src/app/umbruchzeile.h`), damit eine verdeckte Seite das Fenster nicht verbreitert.
- Fenster, in denen länger gearbeitet wird, verdecken das Hauptfenster nicht dauerhaft: vor dem ersten `show()` `machFrei` aufrufen (`src/app/freiesfenster.h`) und mit `holeNachVorn` zeigen. Rückfragen und kurze Dialoge bleiben an ihrem Fenster.

### Hinweise und TSO-Begründungen

- Klartext zuerst.
- Regelwerk und Paragraph sekundär, z. B. `TSO D 8.1.8`.
- Warnungen beschreiben die Auswirkung: „Start bleibt gesperrt“, nicht nur „Warnung“.

### Checklisten

- Nur offene Punkte zeigen; Erledigtes verschwindet aus der Liste.
- Checkboxen nicht als Statusanzeige verwenden, wenn sie nicht vom Nutzer aktiv bearbeitet werden.
- Offene Punkte werden nicht abgehakt. Je Zeile die passende Aktion (z. B. „Ergebnisliste erstellen …“); Abschluss trotz offener Punkte nur über „Trotzdem abschließen …“ mit Pflicht-Begründung, die mit den offenen Punkten als Vermerk in den Turnierbericht geht.

## Prozessmuster für die Hauptabläufe

| Ablauf | Primärer Status | Primäre Aktion |
|---|---|---|
| Check-in | „2 von 9 Paaren anwesend“ | „Paar einchecken“ |
| Auslosung | „Auslosung fehlt“ | „Gruppen auslosen“ |
| Wertung | „3 von 5 Zetteln vollständig“ | „Wertung fortsetzen“ |
| Qualifikation | „6 Paare qualifiziert“ | „Endrunde anlegen“ |
| Ergebnis | „Ergebnis vollständig“ | „Ergebnis prüfen“ |
| Turnierende | „3 Punkte offen“ | „Offene Punkte bearbeiten“ |

## Erste Umsetzungsreihenfolge

1. Farbrollen und Zustandsbegriffe als zentrale Konstanten definieren.
2. Die bestehende Ablauf-Kopfzone durch `Nächster Schritt / Blocker` ersetzen.
3. Turnierende mit getrennten offenen und erledigten Punkten neu strukturieren.
4. Buttons mit unklarer Beschriftung konkretisieren (`Weiter`, `Drucken`, `Vorschau`).
5. Tabellenkürzel mit Tooltip/Legende ergänzen.

## Offene Entscheidungen für die nächste Runde

- Soll das Design System ausschließlich im hellen Modus starten?
- Soll der Live-Turniermodus eine reduzierte Navigation erhalten?
- Welche Statusinformationen müssen zusätzlich auf Tablet-Ansichten erscheinen?

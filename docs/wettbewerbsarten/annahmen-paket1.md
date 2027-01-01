# Annahmen Paket 1 (Equality, Doppelstart, Kombiniertes Turnier, JMC)

Stand: 2026-12-21. Was sich aus TSO 2027 und den Beschlüssen nicht eindeutig klären ließ, steht hier mit Fundstelle, Begründung und gewählter Lösung. Nummern AP1.n laufen über alle Arten von Paket 1.

## Equality (TSO 2027 Anhang 8, Pilot DVET)

### AP1.1 Fehlende Regeldaten: Hinweis, kein Fehler
- Fundstelle: TSO 2027 Anhang 8 (Pilot ab SK 09/2025); TSO 2026 kennt keinen Pilot; WDSF-Regeln kennen keine DVET-Zulassung.
- Begründung: `dtv-tso-2026.json` bleibt unverändert, eingebettete Stände (Revision 1) haben den Block nicht. Eine Sperre würde laufende Veranstaltungen blockieren.
- Lösung: Ohne Block `regeln.equality` heißt der Status „nicht prüfbar – … keine Equality-Prüfung möglich“. Er erscheint nur, wenn ein Equality-Paar gemeldet ist. Ob es sich um ein WDSF-Turnier handelt, prüft der Kern nicht; das entscheiden allein die Daten.

### AP1.2 Zeitraum des Pilots
- Fundstelle: Anhang 8 (Pilot bis 31.12.2027).
- Begründung: Die Regeldatei der TSO 2027 gilt ab 01.01.2027. Der Pilot gilt aber schon seit 01.01.2026 (DTV-Veröffentlichung „Pilotprojekt DVET“, SK 06/2025, und Anhang 8 aus SK 09/2025; siehe `dtv-webrecherche.md`).
- Lösung: `gueltigAb` = 2026-01-01, `gueltigBis` = 2027-12-31. Liegt das Turnier außerhalb, heißt es „nicht zugelassen“ (nur Hinweis).

### AP1.3 Meisterschaften und internationale Turniere
- Fundstelle: F I 5.2.2.1 i. V. m. Anhang 8 (nur OT und RLT); SK-Beschluss „Ergänzende Bestimmungen und Erläuterungen DVET-Pilot“ (SK 03/2026, beschlossen 19.05.2026, gültig ab 01.07.2026: keine Meisterschaften LM, RM, DM, keine internationalen Turniere), Quelle `docs/wettbewerbsarten/dtv-webrecherche.md` (Abschnitt DVET).
- Begründung: Die Positivliste (OT, RLT, Senioren-Serien) schließt Meisterschaften schon aus. Weil eine Senioren-Serie zusammen mit einer Meisterschaftsform vorkommen kann, braucht es eine ausdrückliche Ausschlussliste.
- Lösung: `ausgeschlosseneFormen` = DM, GM, RM, LM, IT. GM steht nicht ausdrücklich im Beschluss, ist aber ebenfalls eine Meisterschaft („keine Meisterschaften“). Die Liste wird zuerst geprüft und geht der Serien-Zulassung vor.

### AP1.4 Keine Aufstiegswertung, auch ohne Regeldaten
- Fundstelle: Anhang 8 i. V. m. F I 7 (keine Punkte und Platzierungen, kein Auf- und Abstieg).
- Begründung: Im Zweifel lieber gesperrt. Ein Aufstieg, den das Programm zu Unrecht vergibt, lässt sich im ESV-Portal schwerer zurücknehmen als ein fehlender.
- Lösung: `startnummernOhneAufstieg` nimmt gekennzeichnete Paare immer heraus. Ausnahme: Ein Regelblock setzt ausdrücklich `aufstiegswertung: true`. Folgen: Aufstieg durch Beschluss ist unzulässig (mit Fundstelle), die Pflichtaufstiege im Deutschland-Cup rücken nicht nach, die ESV schreibt `aufstieg = 0`, `aufstiegImTurnier` vergibt 0 Punkte und keine Platzierung. Turnierplatz und Platzierung im Ergebnis bleiben.

### AP1.5 Geschlagene Paare
- Fundstelle: Anhang 8 („analog mittanzender ausländischer Paare“); F I 7.1.
- Begründung: Der Kern behandelt ausländische Paare beim Zählen der geschlagenen Paare nicht gesondert. Ab 2027 rechnet ohnehin die ESV die Aufstiegspunkte.
- Lösung: Equality-Paare zählen für andere Paare als geschlagene Paare mit, genauso wie ausländische Paare. Kein eigener Code.

### AP1.6 ESV-Datei
- Fundstelle: Anhang 8 („Umsetzung im ESV-Portal wird nach Klärung des Prozederes beschrieben“); `docs/schnittstelle-esv.md`.
- Begründung: Die Schnittstelle hat kein Feld für eine DVET-Zulassung, und ein Feld zu erfinden würde den Import beim DTV gefährden.
- Lösung: Kein neues Feld. `aufstieg = 0`, dazu ein Hinweis im Befund („Equality-Paar Nr. …: in der ESV-Datei ohne eigenes Kennzeichen …“). Die DTV-ID-Pflicht bleibt unverändert, denn laut Pilot ist die Partnerschaft im ESV-Portal eingetragen (F I 5.1.1).

### AP1.7 Mindestalter
- Fundstelle: Anhang 8 (beide mindestens 18 Jahre am 31.12. des Wettkampfjahres).
- Begründung: Das Modell hat kein Geburtsdatum, und ein neues Pflichtfeld widerspräche der Vorgabe „keine Pflichteingabe“.
- Lösung: Nur ein Hinweis „Mindestalter 18 Jahre beider Personen am 31.12.JJJJ bestätigen“, einmal je Turnier beziehungsweise Check-in, bei jeder Meldung eines Equality-Paares.

### AP1.8 „Ab Hauptgruppe II auch die nächstjüngere Altersgruppe“
- Fundstelle: Anhang 8.
- Begründung: Die eigene Altersgruppe steht nur im Startbuch (ESV-Daten). Ohne Startbuch lässt sie sich nicht prüfen.
- Lösung: Geprüft wird nur, wenn das Startbuch eine Startgruppe liefert. Zulässig sind die eigene Gruppe, ältere Gruppen und, wenn das Paar mindestens Hauptgruppe II ist, genau eine Gruppe jünger. In Senioren-Serien (Gold, Diamond) entfällt diese Prüfung.

### AP1.9 Gold Cup und Diamond Cup
- Fundstelle: F I 4.12.1 i. V. m. Anhang 8.
- Begründung: In den Wettbewerbsarten der Regeldatei sind Gold und Diamond Startgruppen („Senioren Gold“, „Senioren Diamond“), keine Turnierformen.
- Lösung: Sie stehen in `serien` und in `startgruppen`. Ein Turnier dieser Startgruppen ist zugelassen, auch wenn seine Form nicht OT oder RLT ist, solange die Form nicht ausgeschlossen ist.

### AP1.10 Toter Verweis „E 6.14“
- Fundstelle: Anhang 8 verweist für die Paardefinition auf E 6.14; die Definition steht in E 6.1.
- Begründung: Das ist nur ein redaktioneller Fehler und für das Programm ohne Wirkung.
- Lösung: Im Kommentar der Regeldatei vermerkt. Dem DTV melden (offener Punkt, keine Programmfrage).

### Weitere Festlegungen ohne eigene Nummer
- Das Kennzeichen sitzt am Starter (`zulassung: "dvet-equality"`), nicht an der Meldung. Es gilt für alle Turniere der Veranstaltung. Unbekannte Werte in der Datei werden als regulär gelesen.
- Die Beschriftung „Partner/in“ gilt nur im Starterformular und nur für gekennzeichnete Paare. Druck und HTML bleiben bei „Paar“, damit Einzel bytegleich bleibt.
- Kennzeichen „(Equality)“ hinter dem Namen und die Legende erscheinen in Druck und HTML nur, wenn ein gekennzeichnetes Paar im Dokument steht. Urkunden und die Check-in-Codeliste (frei gesetzte Felder ohne Platz für eine Legende) bekommen kein Kennzeichen.

## Doppelstart (TSO 2027 F I 5.3, Anhang 6)

### AP1.11 Senioren I in der Hauptgruppe: Widerspruch TSO/Anhang 6
- Fundstelle: TSO 2027 F I 5.3.2 (Tabelle: Sen I startberechtigt in Hgr, Hgr II, Sen I) gegen Anhang 6 Tabelle 4 (Paare aus Deutschland: „Start in Hauptgruppe? Nein“, Hgr II: „Ja, Sen I in HGR II“).
- Begründung: Rückmeldung Johannes Koch vom 2026-12-30: Der Start ist nicht erlaubt, eine Meldung in der ESV ist nicht möglich. Bis dahin folgte das Programm F I 5.3.2 mit Hinweis.
- Lösung: Sen I → Hgr meldet das Programm als nicht zulässig (Anhang 6 Tabelle 4), Hgr II bleibt zulässig. Die gleiche Tabelle für Solo und Synchro Duo (F III 74.3.2) ist ebenso geändert; danach war nicht ausdrücklich gefragt. Es bleibt ein Hinweis, gesperrt wird nichts.

### AP1.12 Spalten der Tabellen F I 5.3.1/5.3.2
- Fundstelle: TSO 2027 F I 5.3.1 und 5.3.2. Der Textauszug hat keine Gitterlinien, die Kreuze stehen nur über Zeichenpositionen unter den Spaltenköpfen.
- Begründung: Wer die Kreuze dem nächstgelegenen Spaltenkopf zuordnet, liest Sen IV und Sen V falsch. Aus den Spaltenpositionen ergibt sich das Muster „eigene Gruppe und eine jüngere“. Es deckt sich mit Anhang 6 Tabelle 4 („Doppelstart Sen II bei Sen I … Sen V bei Sen IV“).
- Lösung: Kin I → Kin I, Kin II, Jun I; Kin II → Kin II, Jun I; Jun I → Jun I, Jun II; Jun II → Jun II, Jug; Jug → Jug, Hgr; Hgr → Hgr; Hgr II → Hgr, Hgr II; Sen I → Hgr II, Sen I (gedruckt auch Hgr, AP1.11); Sen n → Sen n−1, Sen n (n = II–V). Jede Zeile ist in `tst_doppelstart::matrixWieTso` festgenagelt.

### AP1.13 Eigene Einstufung, Einstufung unbekannt
- Fundstelle: TSO 2027 F I 5.3 („Doppelstart“ = Start in einer anderen als der eigenen Startgruppe); das Modell kennt die eigene Startgruppe nur aus dem Startbuch.
- Begründung: Ohne Startbuch ist jede Meldung zunächst regulär. Ein Hinweis „Einstufung unbekannt“ bei jedem Paar ohne Startbuch würde stören.
- Lösung: Eigene Einstufung = Eintrag in `Starter::startbuch` zur Turnierart des Turniers (Standard/Latein; Kombination wie in der Aufstiegsprüfung) mit nicht leerer Startgruppe. Weicht die Startgruppe des Turniers ab, ist es ein Doppelstart. Ohne passenden Eintrag gibt es keine Prüfung. Nur wenn das Paar in derselben Turnierart in mehreren Startgruppen gemeldet ist, kommt der Hinweis „Einstufung unbekannt – Doppelstart mit dem Startbuch prüfen“. Schreibweisen wie „Jun. II“, „Hgr.“, „Senioren 2“ werden auf die Namen der Regeldatei abgebildet. „Kinder“ ohne I/II ist keiner Zeile zuzuordnen („von Hand prüfen“).

### AP1.14 E-Klasse
- Fundstelle: TSO 2027 F I 5.3 („Der Doppelstart in der E-Klasse ist nicht gestattet“).
- Begründung: Der Satz sagt nicht, ob die eigene Klasse oder die des Turniers gemeint ist. Nach F I 5.3 gilt im Doppelstart dieselbe Klasse, also beides.
- Lösung: Unzulässig, wenn die eigene Startklasse oder die des Turniers in `ausgeschlosseneKlassen` steht (2027: `E`).

### AP1.15 Startklasse im Doppelstart
- Fundstelle: TSO 2027 F I 5.3 (Doppelstart in der eigenen Startklasse), F I 7.1.12.1 (Kinder C → Jun I B nach Aufstieg im Doppelstart), 7.1.12.3 (Jun II B → Jugend A), 7.1.12.5 (Jugend A → Hauptgruppe S).
- Begründung: Abweichende Klassen sind meistens ein Erfassungsfehler oder einer der Sonderfälle aus F I 7.1.12. Eine Sperre wäre zu hart.
- Lösung: Weicht die Klasse ab, gibt es nur einen Hinweis. Passt der Fall zu `klassenausnahmen` (Daten), nennt der Hinweis die Fundstelle aus F I 7.1.12 und „Startbuch prüfen“. Sonst heißt es „Doppelstart nur in der eigenen Startklasse“. Der Check-in zeigt nur die 7.1.12-Fälle, denn die allgemeine Klassenabweichung meldet dort schon die Startbuch-Kontrolle.

### AP1.16 Keine Prüfung möglich
- Fundstelle: TSO 2027 F I 5.3; `dtv-tso-2026.json` und die WDSF-Dateien bleiben unverändert und haben keinen Block. Senioren-Turnierserien (Gold/Diamond) und andere Turniere ohne Startbuchbezug (`hatStartbuchbezug`) werden nicht über das Startbuch geführt.
- Begründung: wie AP1.1, keine Sperre ohne Daten.
- Lösung: Ohne Block `regeln.doppelstart` heißt es „nicht prüfbar – das Regelwerk … enthält keine Doppelstart-Regeln“, aber nur bei einem tatsächlichen Doppelstart. Turniere ohne Startbuchbezug werden nicht geprüft. Gruppen, die nicht in der Matrix stehen: „von Hand prüfen“.

### AP1.17 Equality-Paare und Sonderstarts
- Fundstelle: TSO 2027 Anhang 8 (Equality: eigene Altersregel „ab Hgr II auch die nächstjüngere“); Sonderstarts (mittanzende Sieger, Aufsteiger) wie im Programm als `Meldung::sonderstart` geführt.
- Begründung: Für Equality-Paare regelt Anhang 8 die Startgruppe, die Prüfung dafür gibt es schon (AP1.8). Sonderstarts tanzen bewusst in einer anderen Gruppe oder Klasse.
- Lösung: Beide werden in der Doppelstartprüfung übergangen.

### AP1.18 ESV: Startgruppe und Startklasse des Starters
- Fundstelle: ESV-Schnittstelle 2.0.0 (Level 2), `starter[].startgruppe/startklasse` = „ursprüngliche Werte des Starters laut Startliste“.
- Begründung: Beim Doppelstarter ist das die eigene Einstufung, nicht die des Turniers. Bisher kam die des Turniers, weil das Modell keine andere kannte.
- Lösung: Liegt ein Startbuch zur Turnierart vor, kommen Startgruppe und Startklasse je für sich von dort, wenn es ein ESV-Schlüssel ist. Sonst kommt wie bisher die des Turniers. Für Senioren V gibt es keinen ESV-Schlüssel: dann wird die des Turniers übertragen, mit Hinweis. Der Hinweis kommt nur, wenn die Startbuch-Gruppe von der des Turniers abweicht. Das gilt für alle Starter mit Startbuch, nicht nur für Doppelstarter: ein veraltetes Startbuch geht so in den Export. Die Ausnahmen der Doppelstartprüfung (Equality, Sonderstart, ohne Startbuchbezug) gelten hier nicht, denn das Feld beschreibt die Einstufung, nicht die Zulässigkeit. Der Vergleichslauf ist unverändert, weil seine Testdaten kein Startbuch haben.

### AP1.19 Nachmeldung von Doppelstartern zu Meisterschaften
- Fundstelle: TSO 2027 C 12.4.1 (Ausnahme vom Meldeschluss für Doppelstarter bei Meisterschaften in Einzelwettbewerben).
- Begründung: Eine Nachmeldung zur Meisterschaft fällt sonst auf. Der Hinweis erklärt sie. Welche Formen Meisterschaften sind, steht in den Daten.
- Lösung: Nachgemeldeter, zulässiger Doppelstarter in einer Turnierform aus `meisterschaftsformen` (2027: DM, GM, RM, LM): Hinweis „auch nach Meldeschluss zulässig (TSO C 12.4.1)“. Der Hinweis erscheint beim Melden, im Check-in und in der Hinweisliste vor dem Start.

### Weitere Festlegungen ohne eigene Nummer (Doppelstart)
- Kennzeichen „(Doppelstart)“ in der Starterliste und „– Doppelstart (eingestuft …)“ in der Check-in-Tabelle gibt es nur in der Oberfläche. Druck und HTML bleiben unverändert, denn die TSO verlangt kein Kennzeichen, und Einzel bleibt so bytegleich.
- Die Hinweisliste vor dem Start zeigt nur Auffälliges (unzulässig, nicht prüfbar, Einstufung unbekannt, strittig, Klassenabweichung, Nachmeldung zur Meisterschaft), keine sonst unauffälligen zulässigen Doppelstarts.
- Startbuch- und Startgruppenprüfung (`startbuch.cpp`) melden keine Gruppenabweichung; ein zulässiger Doppelstarter erscheint dort also nicht zusätzlich als Fehler.
- Auswertung, Aufstiegsberechnung und Startbuchpunkte bleiben unverändert.

## Kombiniertes Turnier (TSO 2027 F I 6.1/6.2, 7.1.10)

### AP1.20 Modell: zwei verknüpfte Turniere
- Fundstelle: TSO 2027 F I 6.1 (zwei Turniere gemeinsam, getrennte Ergebnisse), F I 6.2.3 (höchstens zwei); ESV `kombiniertMit` (ESV-ID des anderen Turniers).
- Begründung: Die ESV erwartet je Turnier einen Upload und im Feld `kombiniertMit` die ID des Partners. Jedes Turnier bleibt also ein eigenes Turnier.
- Lösung: Das führende Turnier trägt `kombination` (Partner-ID, Genehmigung). Beim Kombinieren wandern die Meldungen des Partners ins führende Turnier und behalten ihr Ursprungsturnier (`Meldung::ursprung`). Getanzt wird nur im führenden Turnier. Das Partnerturnier zeigt die Verknüpfung, sein Ablauf ist gesperrt. Die Gegenrichtung wird abgeleitet; so ist jedes Turnier für sich vollständig (Netzabgleich je Turnier). Lösen geht nur, solange es keine Runden gibt.

### AP1.21 Teilergebnis wörtlich nach F I 7.1.10
- Fundstelle: TSO 2027 F I 7.1.10, 7.1.10.1 (Kinder bis Jugend: die ältere Gruppe behält die Plätze laut Gesamtergebnis), 7.1.10.2 (Hauptgruppe und Senioren: die jüngere), bei Klassenkombination die höhere Klasse.
- Begründung: Der Auftrag sprach von „neu durchnummeriert“. Die TSO sagt es genauer: eine Liste behält die Plätze laut Gesamtergebnis, mit Lücken; nur die andere wird in ihrer Startgruppe oder Klasse neu durchnummeriert. Geteilte Plätze bleiben geteilt.
- Lösung: Wer die Gesamtplätze behält, steht in den Daten (`altersbereiche[].gesamtergebnisGruppe`, `gesamtergebnisKlasse`). Die Teilliste nennt die Fundstelle, z. B. „TSO F I 7.1.10.1.2“. Seit 2027-01-01 lässt ein Disqualifizierter auch in der neu durchnummerierten Liste seines Turniers den Platz frei (C 19.1); wer im anderen Turnier disqualifiziert wird, ändert sie nicht.

### AP1.22 Kombination über die Altersbereiche hinweg
- Fundstelle: F I 6.2.4 (benachbarte Startgruppen) gegen F I 7.1.10.1/7.1.10.2 (Regel je Bereich).
- Begründung: Jugend und Hauptgruppe sind benachbart, liegen aber in verschiedenen Bereichen. Dafür nennt 7.1.10 keine Regel. Rückmeldung Johannes Koch vom 2026-12-31: Die Jugend bekommt Punkte für die Hauptgruppe, nicht umgekehrt. In beiden Regeln bekommt die Gruppe Punkte für beide, deren Liste neu durchnummeriert wird, also gilt 7.1.10.1.
- Lösung: Die Hauptgruppe behält die Plätze laut Gesamtergebnis und zählt nur eigene geschlagene Paare. Die Jugend wird neu durchnummeriert und zählt beide. Dass die Hauptgruppe die Gesamtplätze behält, ist aus der Antwort zu den Punkten abgeleitet. F III 76.1.10 (Solo, Synchro Duo) ebenso.

### AP1.23 ESV: ein Upload je Ursprungsturnier
- Fundstelle: ESV-Schnittstelle, Ergebnis Level 2: `kombiniertMit` (null/int), `ergebnis.platzTurnierVon/Bis`. Die Doku hat kein Beispiel für ein kombiniertes Turnier.
- Begründung: Jedes Turnier hat in der ESV eine eigene ID und eigene Starter.
- Lösung: Je Ursprungsturnier eine Datei. Sie enthält nur die eigenen Starter mit `startgruppe`/`startklasse` des Ursprungsturniers. Runden, Wertungsrichter und Turnierleitung kommen aus dem führenden Turnier. `platzGesamt` = Platz im gemeinsamen Ergebnis, `platzTurnier` = Platz im Teilergebnis. `kombiniertMit` = ESV-ID (Turniernummer) des anderen Turniers, Fehler, wenn sie nicht als Zahl vorliegt. Endrunden- und Skatingtabellen werden über alle Starter gerechnet und dann auf die eigenen gekürzt. Nicht kombinierte Turniere bleiben unverändert (`kombiniertMit: null`).

### AP1.24 Doppelstarter im kombinierten Turnier
- Fundstelle: F I 5.3 (Doppelstart), F I 6.1 (gemeinsam tanzen).
- Begründung: Dasselbe Paar kann nicht zweimal im selben Durchgang tanzen.
- Lösung: Steht dasselbe Paar in beiden Turnieren, lehnt „Kombinieren“ ab. Ein Doppelstarter mit Startbuch im anderen Turnier bekommt nur einen Hinweis „mit der Turnierleitung prüfen“; nichts wird umgebucht.

### AP1.25 Genehmigung vor dem Start, Vermerk bei der Ausgabe
- Fundstelle: F I 6.2.6 (Entscheidung vor Turnierbeginn), F I 6.2.7 (Vermerk im Turnierbericht, wer genehmigt hat).
- Begründung: Ohne Genehmigung darf nicht kombiniert getanzt werden; der Vermerk ist Pflicht.
- Lösung: Fehlt „Genehmigt von“, sperrt der Start im führenden Turnier (`genehmigungPflicht`). Der Vermerk „Kombiniertes Turnier … Genehmigt von … am …“ wird nicht in `vorkommnisse` gespeichert. Er wird bei der Ausgabe angehängt: Turnierbericht unter „Besondere Vorkommnisse“, ESV `vorkommnisse`. Deutsch und englisch.

### AP1.26 Startgruppen außerhalb der Folge
- Fundstelle: F I 6.2.4; die Folge in `gruppenfolge` enthält Kinder I bis Senioren V, nicht U21 und die Senioren-Serien (Gold/Diamond).
- Begründung: Für diese Gruppen sagt 6.2.4 nichts über Nachbarschaft.
- Lösung: „nicht prüfbar – von Hand prüfen“, keine Sperre. Ohne Regelblock (TSO 2026, WDSF) ebenso.

### AP1.27 Konflikte beim Verknüpfen, toter Verweis 7.1.7
- Fundstelle: F I 6.2 verweist für das Ergebnis auf „7.1.7“; die Regel steht in 7.1.10.
- Begründung: Der Verweis ist ein Überbleibsel einer älteren Nummerierung. Gleiche Startnummern in beiden Turnieren wären im gemeinsamen Durchgang nicht unterscheidbar.
- Lösung: Zitiert wird F I 7.1.10. Gleiche Startnummer oder dasselbe Paar in beiden Turnieren: „Kombinieren“ lehnt mit Begründung ab. Startnummern je Turnier also vorher umnummerieren.

### Weitere Festlegungen ohne eigene Nummer (kombiniertes Turnier)
- Unzulässige Kombinationen (z. B. D/C, zwei Gruppen Abstand) sind keine Sperre: „Kombinieren“ fragt „trotzdem?“, die Hinweisliste vor dem Start nennt den Grund mit Fundstelle. Die Genehmigung liegt beim LTV/DTV, nicht beim Programm.
- Ablaufplan: kein eigener Ablauf, der Einzel-Plan des führenden Turniers gilt.
- Druck: keine eigene Liste. Die Ergebnisliste des führenden Turniers bekommt die Teillisten angehängt, die des Partners zeigt nur seine Teilliste. HTML genauso. Nicht kombinierte Turniere bleiben bytegleich.

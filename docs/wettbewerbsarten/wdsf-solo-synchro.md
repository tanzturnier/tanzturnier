# WDSF: Solo, Synchro, Choreographic und Finale mit Solotänzen

Stand 2026-12-26, Regelwerksfassung WDSF 2027 (`regelwerk/wdsf-2027.json`, Revision 4). Quellen von
<https://www.worlddancesport.org/Rule>, in eigenen Worten: Solo Dance Competition Rules (Rules Teil I),
Synchro Dance Competition Rules, Choreographic Dance Competition Rules (Rule Q), Competition System
Overview 2026, Solo Dances 2026, Chairperson's Reference Handbook. Tests: `tests/tst_wdsfarten.cpp`.

## Was das Programm kann

| Wettbewerbsart | Starter | Wertung | Rundenfolge | Fundstelle |
|---|---|---|---|---|
| Solo weiblich, Solo männlich | eine Person | Skating in allen Runden | wie bei den Paaren | I.4, I.5, I.11.1 |
| Synchro Duo weiblich, männlich | zwei Personen | Skating in allen Runden | wie bei den Paaren | Synchro 4, 5, 14.1 |
| Synchro Trio weiblich, männlich, mix | Team aus drei | Skating in allen Runden | wie bei den Paaren | Synchro 4, 5, 14.1 |
| Synchro Small Team (4–12), Big Team (13–24) | Team | AJS, mit Genehmigung Kreuze und Plätze | bis 6 nur Finale; ab 7 davor eine Vorrunde; je Runde mindestens die Hälfte; Finale 6, bei Gleichstand 7 | Synchro 14.2–14.8 |
| Choreographic Small Team, Big Team | Team | AJS, mit Genehmigung Kreuze und Plätze | bis 8 nur Finale; ab 9 davor eine Vorrunde; je Runde mindestens die Hälfte; Finale höchstens 8 | Q 14.1–14.7 |

Juvenile I tanzt bei Solo, Duo und Trio drei Tänze: Langsamer Walzer, Tango, Quickstep oder Samba, Cha-Cha-Cha, Jive.
Teams tanzen einen Vortrag, einzeln, in jeder Runde neu gelost. Eine Aufstellung mit Namen lässt sich erfassen.

Kreuze und Plätze statt AJS wählt man bei den Teams über die Turnierform mit dem Zusatz „Skating“.

## Finale mit Solotänzen

In Weltmeisterschaften und Kontinentalmeisterschaften der Youth und Under 21 schlägt das Programm die Solotänze 2026 vor:
Tango und Slowfox, Samba und Paso Doble, über zehn Tänze alle vier. In anderen Turnieren sind sie im Finale wählbar
(„Solotänze …“). Grand Slams haben je Ort eine eigene Tanzfolge, im selben Dialog wählbar (Blackpool, Nanjing, Stuttgart, Rom; Liste 2026). Auf jeden Solotanz folgt derselbe Tanz in der Gruppe,
beide Auftritte ergeben eine Wertung (Handbook 1.8). Die Tanzfolge folgt der Solotanzliste, im Latein also
Cha-Cha-Cha vor der Samba. Am Rechner und auf den Listen steht die Reihenfolge der Auftritte.

Bei absoluter Wertung (AJS), etwa im Finale der World Open, hat das Finale immer Solotänze. Der Gruppentanz nach dem Solo
entfällt. Vorgabe sind dieselben Solotänze in der Folge Gruppe, Solo, Gruppe, Solo, Gruppe: Langsamer Walzer, **Tango**,
Wiener Walzer, **Slowfox**, Quickstep und Cha-Cha-Cha, **Samba**, Rumba, **Paso Doble**, Jive. Im Latein steht damit der
Cha-Cha-Cha vor der Samba. Hat die Fassung keine Liste der Solotänze (WDSF 2026), sind der zweite und der vierte Tanz solo,
ebenso, wenn das Turnier die Tänze der Liste nicht tanzt. Bei Grand Slam und Super Grand Prix ist zuerst dasselbe vorbelegt,
mit einem Hinweis; für die vier Orte der Grand Slams wählt man die Folge im Dialog, für den Super Grand Prix liegt keine Liste vor. Ein AJS-Finale, das vor dem 2026-12-29 angelegt wurde, behält seine
Solotänze.
Tanzfolge und Solotänze lassen sich ändern, bis in der Runde etwas erfasst ist.

Die WDSF legt die Solotänze jedes Jahr neu fest. Hinterlegt ist die Liste 2026 (`regeln.solofinale.jahr`). Findet das Turnier
in einem anderen Jahr statt, steht in der Rundenermittlung ein Hinweis, die Tänze zu vergleichen. Eine neue Liste kommt als neue
Revision der Regeldatei.

Die World Open hat im Regelwerk einen eigenen Ablauf (`einzel-world-open`): Kreuze bis vor dem Halbfinale, Halbfinale und
Endrunde absolut nach AJS 24 (mit AJS 3.0: Toleranz 1,5). In der Übersicht der Abläufe steht er als eigene Zeile. Die absolute Wertung gilt nur für die
Startgruppe Adult; andere Startgruppen tanzen nach Skating.

### Startfolge der Solotänze

Für jeden Solotanz wird eine eigene Startfolge gelost, unabhängig von der des anderen. Belegt ist, dass jeder Solotanz seine
eigene Startfolge hat (Rechentabelle zum AJS-Finale, `wdsf-ajs-berechnung.md` Abschnitt 1). Wie gelost wird und ob das zweite
Solo umgekehrt laufen soll, steht in keiner Unterlage (W-S7).

- **Losen:** Schritt „Rundenermittlung“, „Auslosen“. Ohne Startfolge geht es nicht weiter zur Wertung.
- **Von Hand:** „Startfolge festlegen …“, je Solotanz eine Liste zum Ziehen oder mit „Früher“ und „Später“. Der
  Turnierbericht vermerkt es.
- **Rückzug, Nachrücken:** Ein zurückgezogenes oder disqualifiziertes Paar fehlt in den Solotänzen danach, die übrigen behalten ihre Reihenfolge. Ein
  nachgerücktes Paar tanzt als letztes; wer das nicht will, lost neu.
- **Ausgabe:** Liste „Startfolge der Solotänze“, Startposition auf den AJS-Zetteln, Saalmonitor, Tablet der
  Turnierleitung, Wertungsgeräte und Videoausgabe („Einteilung“). Unter AJS rufen die Wertungsgeräte die Paare in dieser
  Folge einzeln auf. Im Revised Format zeigt nur die Web-Seite der Geräte die Folge an, die Apps für Android und iOS nicht.
- **Speicherung:** in `Runde::auslosung`. Ein Solotanz hat dort Gruppen zu je einer Startnummer, ein Gruppentanz eine Gruppe
  mit allen. Das Dateiformat bleibt gleich.

## Sehr große Felder

Die Rundentabellen der WDSF enden bei 192 Paaren (WDSF Open) und 280 Paaren (alle anderen). Darüber schlägt das Programm
bis 384 Paare eine Rundenfolge vor und nennt sie auch so. Belegt sind nur die Eckpunkte: mindestens die Hälfte kommt weiter
(Rules E.8.1.2), und ab der Runde mit 96 Paaren tanzen alle (Management 1.11). Freilose darüber hinaus bestätigt der Sports
Director. Ab 385 Paaren gibt es keinen Vorschlag.

## Annahmen, bis die WDSF antwortet

- **W-S1** Solo, Duo und Trio nutzen dieselben Rundentabellen wie die Paare. Die Regeln nennen keine eigenen.
- **W-S2** Zahl der Wertungsrichter bei Teams mit Kreuzen und Plätzen: wie bei AJS, die Regeln nennen nur diese.
- **W-S3** AJS-Toleranz für Teams: wie bei Formationen von Hand zu wählen, das Handbook nennt keine Vorgabe.
- **W-S4** Vorschlag der Rundenfolge über 192 bzw. 280 Paare: eigene Rechnung nach den genannten Eckpunkten.
- **W-S5** Widersprüche der Unterlagen zu den Solotänzen (Liste je Turnier, Blatt mit Solo und Gruppe auch für Adult):
  Solo und Gruppe nach Overview 2026, Tanzfolge nach der Solotanzliste, von Hand änderbar.
- **W-S6** Namen von Synchro und Choreographic in der WDSF-Schnittstelle sind unbekannt. Solche Turniere werden von Hand
  angelegt, Import und Upload sind dafür nicht gebaut.
- **W-S7** Startfolge der Solotänze: je Solotanz unabhängig gelost. Nicht belegt.

## Nicht gebaut

Redance (Widerspruch der WDSF-Dokumente). Duell-Finale und onScaleSkating sind seit 2026-12-29 gebaut (`docs/wdsf-ajs24.md`).

Auch nicht gebaut: Caribbean Dances (Skating in den Vorrunden, AJS im Finale einiger Disziplinen; bis 48 und bis 96 Starter
eigene Rundenfolge, 1.70 bis 1.77) und Stage DanceSport (AJS oder Skating, eigene Regel bei Punktgleichheit, 16.8). Beide
Regelwerke stehen auf der WDSF-Seite, betreffen aber andere Tänze. Ob sie zur Zertifizierung gehören, fragt die E-Mail an die WDSF.
Durchgesehen am 2026-12-26 ohne neue Angaben zu Rundentabellen, Duell-Finale oder onScaleSkating: Showdance, Bid Guide, Directive,
Operating Policies für Chairperson.

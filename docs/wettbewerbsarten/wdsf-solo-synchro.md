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
(„Solotänze …“), etwa für Grand Slams, deren Liste je Ort abweicht. Auf jeden Solotanz folgt derselbe Tanz in der Gruppe,
beide Auftritte ergeben eine Wertung (Handbook 1.8). Unter AJS entfällt der Gruppentanz nach dem Solo, dort gilt weiter die
Tanzfolge der AJS-Regeln. Am Rechner und auf den Listen steht die Reihenfolge der Auftritte, am Wertungsgerät ein Hinweis.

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
  Vorgabe nach Overview 2026, von Hand änderbar.
- **W-S6** Namen von Synchro und Choreographic in der WDSF-Schnittstelle sind unbekannt. Solche Turniere werden von Hand
  angelegt, Import und Upload sind dafür nicht gebaut.

## Nicht gebaut

Redance (Widerspruch der WDSF-Dokumente), Duell-Finale und onScaleSkating (Rechenweg nicht veröffentlicht).

Auch nicht gebaut: Caribbean Dances (Skating in den Vorrunden, AJS im Finale einiger Disziplinen; bis 48 und bis 96 Starter
eigene Rundenfolge, 1.70 bis 1.77) und Stage DanceSport (AJS oder Skating, eigene Regel bei Punktgleichheit, 16.8). Beide
Regelwerke stehen auf der WDSF-Seite, betreffen aber andere Tänze. Ob sie zur Zertifizierung gehören, fragt die E-Mail an die WDSF.
Durchgesehen am 2026-12-26 ohne neue Angaben zu Rundentabellen, Duell-Finale oder onScaleSkating: Showdance, Bid Guide, Directive,
Operating Policies für Chairperson.

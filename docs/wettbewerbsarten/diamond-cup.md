# Diamond Cup (DTV, Seniorenserie)

Stand 2027-01-01. Umgesetzt für die TSO-Fassung 2027.

Quellen: TSO 2027 F I 4.12.3 (Qualifikation) und 4.13.1.3 (Abschluss), Ausschreibung der Senioren-Turnierserie 2027.

## Ablauf

| Runde | Wer tanzt | Kreuzvorgabe | Weiter |
|---|---|---|---|
| Vorrunde | alle | 2/3 der Paare | alle |
| 1. Zwischenrunde | alle | 1/2 der Paare | die besten 14 nach den Kreuzen beider Runden, dazu alle mit gleich vielen wie Platz 14 |
| 2. Zwischenrunde | 14 oder mehr | 6 | 6, bei Gleichstand höchstens 7 |
| Endrunde | 6 oder 7 | – | Majorität und Skating wie beim Einzel |

- 24 Paare: Kreuzvorgabe 16 und 12. 21 Paare: 14 und 11.
- Fünf Wertungsrichter und fünf Tänze: höchstens 50 Kreuze in den ersten beiden Runden.
- Plätze ab 15: nach der Summe beider Runden, bei Gleichstand geteilt.
- Ausgeschiedene der 2. Zwischenrunde: nach den Kreuzen dieser Runde.
- Der Gold Cup tanzt die gewöhnlichen Runden der TSO.
- Die Übersicht der Abläufe nennt beide Cups mit Namen (`Ablaufvariante::cup`). Erkannt werden sie an den Turnierformen, die nur ihre Startgruppen zulassen (SQ, SA).

## Wo er gilt

- Wettbewerbsart „Einzel“, Startgruppe „Senioren Diamond“, Turnierformen SQ, SA und EL.
- EL, weil die ESV keine eigene Form für die Cups kennt und sie als Einladungsturnier liefert. Die fünf Wertungsrichter erzwingt das Programm dort nicht, EL erlaubt auch drei.
- Vom Nutzer am 2027-01-01 bestätigt: Jedes Einladungsturnier der Startgruppe „Senioren Diamond“ läuft so, auch außerhalb der Serie.
- Breitensportwettbewerbe (BSW) derselben Startgruppe sind nicht betroffen.
- Eine Veranstaltung, in der noch der Regelstand vor Revision 18 gespeichert ist, fragt beim Öffnen, ob sie auf den installierten Stand wechseln soll. Ohne Wechsel tanzt auch ein noch nicht begonnener Diamond Cup die gewöhnlichen Runden.
- Ein Turnier, das mit den gewöhnlichen Runden begonnen hat, geht so weiter. Maßgeblich ist die gespeicherte Phase der ersten Runde.

## Umsetzung

- Regeldatei: `ablaufJeStartgruppe`, Ablauf `diamond-cup`, Auswahl `zielzahl@1` (`docs/regelwerk-format.md`), Beispielrechnung mit 16 Paaren.
- `Runde::zuQualifizieren` ist die Kreuzvorgabe, `Runde::zielzahl` die Zahl der Weiterkommenden (-1 = alle).
- `Runde::kreuzeAusRunden` nennt die Runden, deren Kreuze mitzählen. Gerechnet wird immer neu, eine Korrektur der Vorrunde wirkt sofort.
- `wertungskreuze` in `src/kern/rundenablauf.*` liefert die Summe für Weiterkommen, Rang und Platz. `kreuzsummenDerRunde` bleibt die Summe einer Runde.
- Ausgaben zeigen die Summe mit ihren Teilen, zum Beispiel „23 (12 + 11)“: Bedienerauswahl, Ausdrucke, HTML, Tablet der Turnierleitung. Der Live-Feed nennt sie als `combinedTotal`.

## Annahmen

1. Brüche der Kreuzvorgabe werden kaufmännisch gerundet. Keine Quelle nennt eine Rundung.
2. Der Ablauf gilt für Qualifikation und Abschluss.
3. Mit höchstens 14 Paaren tanzen alle auch die 2. Zwischenrunde.
4. Mit höchstens 6 Paaren wählt die Turnierleitung vor dem Start zwischen Vorrunde und Endrunde. Mit Vorrunde folgt nach der 1. Zwischenrunde gleich die Endrunde.
5. Mit 7 Paaren wird die 2. Zwischenrunde getanzt.
6. Gleichstand über Platz 7 hinaus vor der Endrunde: die größte Zahl bis 6, die keinen Gleichstand trennt, wie beim übrigen Einzel. Gibt es keine, entscheidet die Turnierleitung mit Begründung, zum Beispiel für eine weitere Zwischenrunde.
7. Wer die 1. Zwischenrunde nicht antritt, kommt nicht weiter und wird mit den Kreuzen der Vorrunde platziert. Bei einem Abbruch zählen die Kreuze bis dahin.
8. Stichrunde um Platz 1 wie beim übrigen Einzel.
9. ESV-Rundentypen 1, 2, 3 und F, nicht 1A und 1B (`docs/schnittstelle-esv.md`).

## Nicht umgesetzt

- Startrecht zum Abschlussturnier. Die Serienwertung gibt es seit 2027-01-02 (`senioren-serien.md`).
- Mannschaftswettbewerbe der Serie

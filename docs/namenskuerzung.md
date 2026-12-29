# Lange Namen kürzen

Stand 2026-12-29. Die Kürzung steht einmal im Kern (`src/kern/namensform.h`, Test `tst_namensform`) und gilt für alle Verbände gleich. Die Namen in den Beispielen sind erfunden.

## Stufen

`kurznamen(Starter)` liefert kürzere Fassungen des Namens, die ausführlichste zuerst. Jede ist kürzer als die davor, was nichts spart, fällt weg. Welche passt, misst die Ausgabe selbst.

| Stufe | Beispiel |
|---|---|
| voll | Jan-Ole von der Beispielau / Änne Marie Probst-Musterfeld |
| 1 Initialen | J.-O. von der Beispielau / Ä. M. Probst-Musterfeld |
| 2 Nachnamen | von der Beispielau / Probst-Musterfeld |
| 3 Doppelnamen kurz | von der Beispielau / Probst-M. |
| 4 Nachnamen auf 10 Zeichen | von der B. / Probst-M. |

- Beide Partner stehen immer auf derselben Stufe.
- Wären die Nachnamen auf einer Stufe gleich, bleiben dort die Initialen stehen: „J. Muster / M. Muster“, nie „Muster / Muster“.
- Zusätze wie „von der“ und Namensteile bis drei Buchstaben („De“, „Al“) bleiben beim nächsten Teil. Von diesem bleibt mindestens der erste Buchstabe, auch wenn die Stufe 4 dadurch länger wird: „von und zu M.“.
- Umlaute und „ß“ bleiben erhalten.
- Beim Team fällt nur „e. V.“ weg, der Teambuchstabe bleibt.

## Eigener Kurzname

In den Starterangaben gibt es das freiwillige Feld „Kurzname“ (`Starter::kurzname`, in der Datei `kurzname`, fehlt wenn leer). Er ersetzt alle Stufen, sobald der volle Name nicht passt. Nützlich ist er vor allem für Teams, etwa „RW Beispielstadt A“ für „1. TSC Rot-Weiß Beispielstadt e. V. A“.

Auch bei Startern aus der ESV ist das Feld frei. Ändert ein erneuter Abruf den Namen des Starters, wird der Kurzname gelöscht, damit kein alter Name auf Sendung geht. Wer den Namen von Hand ändert, sieht das Feld daneben und passt es selbst an.

## Ausgaben

- Videoausgabe: verkleinert erst die Schrift, nimmt dann die nächste Fassung, zuletzt „…“. Auf dem Podest steht jeder Partner in einer eigenen Zeile; dort gilt dieselbe Reihenfolge je Zeile.
- Webseiten: In Tabellen mit vielen Spalten steht immer dieselbe Fassung, weil dort niemand die Breite misst (`schmalerName`): der eigene Kurzname, sonst Stufe 2. Teams ohne Kurznamen stehen dort mit vollem Namen.
- Druck, Urkunden, Saalmonitor und TV-Export zeigen den vollen Namen.

## Was die Namensregeln im olympischen Datenformat sagen

Gelesen wurde die Fassung für die Winterspiele 2026 vollständig, die für 2016 in einer Zusammenfassung; in der für 2024 wurden nur einzelne Stellen verglichen. Die Regeln stehen hier in eigenen Worten. Zur Lizenz siehe `live-ergebnisdaten.md`, Abschnitt „Lizenz des ODF“.

- Ein Sportler hat mehrere fertige Namensformen mit fester Zeichenzahl. Voll ausgeschrieben sind es 35 Zeichen, mit Initialen 18, nur der Nachname im Fernsehen ebenfalls 18 (2024 noch 25).
- In gedruckten Listen steht der Nachname vorn, im Fernsehen der Vorname. Der Nachname steht in Großbuchstaben, Zusätze wie „von“ oder „de“ bleiben klein. Für Sportler aus einigen asiatischen Ländern steht der Nachname auch im Fernsehen vorn.
- Reicht der Platz nicht, wird in fester Reihenfolge gekürzt: Vorname, dann Vorname weg, zuletzt der Nachname. Bei der Fernsehform mit Initialen fällt zuerst das Leerzeichen hinter dem Punkt weg.
- Bei zwei Sportlern mit gleichem Nachnamen aus demselben Land im selben Wettbewerb bleibt die Initiale stehen, nötigenfalls mit einem weiteren Buchstaben.
- Paare: Jeder Name wird für sich gekürzt, dann werden beide mit Schrägstrich verbunden, höchstens 73 Zeichen, in der kurzen Form 40. Für das Fernsehen bleiben je Partner 10 Zeichen vom Nachnamen. Die Reihenfolge ist alphabetisch, soweit die Sportart nichts anderes festlegt.
- Mannschaften heißen meist nach ihrem Land.
- Erlaubt sind nur Buchstaben ohne Akzente, dazu Apostroph, Bindestrich und Leerzeichen. Aus „ü“ wird „u“, nicht „ue“.
- Jede erzeugte Form darf von Hand überschrieben werden.

## Was davon übernommen ist

Übernommen sind die Reihenfolge der Kürzung, das getrennte Kürzen beider Partner, die Initiale bei gleichem Nachnamen und der Eintrag von Hand. Nicht übernommen:

- feste Zeichenzahlen, außer den 10 Zeichen der letzten Stufe: Die Ausgaben messen die wirkliche Breite, das nutzt den Platz besser.
- das Weglassen der Umlaute: Die Ausgaben können sie darstellen.
- die alphabetische Reihenfolge: Im Tanzsport steht der Partner vor der Partnerin.
- Nachnamen in Großbuchstaben und Nachname zuerst, auch nicht bei der WDSF.
- das Land als Mannschaftsname: Teams heißen nach ihrem Verein und brauchen den Teambuchstaben.

## Quellen

- [Language Guidelines and Participant Names, Winterspiele 2026](https://odf.olympictech.org/2026-MiCo/general/PDF/ODF_GEN_R-OWG2026-NAME-Language_Guidelines.pdf), OWG2026-NAME-3.0, 11. April 2025
- [Language Guidelines, Paris 2024](https://odf.olympictech.org/2024-Paris/general/PDF/Language_Guidelines_R-SOG-2024_LANG.pdf)
- [Language Guidelines and Participant Names, Rio 2016](https://odf.olympictech.org/2016-Rio/general/HTML/ODF2_Names_Policy_body.htm), 18. Dezember 2015

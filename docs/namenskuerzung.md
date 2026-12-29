# Lange Namen kürzen

Stand 2026-12-29: Die bisherige Kürzung der Videoausgabe liegt unverändert im Kern (`src/kern/namensform.h`, Test `tst_namensform`). Alles unter „Vorschlag“ ist noch nicht entschieden und nicht gebaut. Die Namen in den Beispielen sind erfunden.

## Heute

`kurznamen(Starter)` liefert kürzere Fassungen des Namens, die ausführlichste zuerst: erst Vornamen als Initialen, dann nur die Nachnamen; beim Team fällt „e. V.“ weg. Welche passt, misst die Ausgabe selbst.

- Videoausgabe: verkleinert erst die Schrift, nimmt dann die nächste Fassung und kürzt zuletzt am Ende mit „…“. Das trifft nur den zweiten Namen des Paars.
- Webseiten: in Tabellen mit vielen Spalten nur die Nachnamen (`kurzName` in `htmlexport.cpp`), sonst der volle Name.
- Listen im Druck: voller Name, bis zu drei Zeilen je Zelle.
- TV-Export: voller Name ohne Grenze.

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

## Vergleich

Die Reihenfolge der Stufen stimmt schon überein: Initialen, dann nur Nachnamen. Es fehlen die Kürzung beider Nachnamen, die Unterscheidung gleicher Nachnamen und das Überschreiben von Hand.

Übertragbar sind das getrennte Kürzen beider Partner, die Initiale bei gleichem Nachnamen und der Eintrag von Hand. Nicht übernommen werden sollten:

- feste Zeichenzahlen: Die Ausgaben messen die wirkliche Breite in ihrer Schrift, das nutzt den Platz besser aus.
- das Weglassen der Umlaute: Die Ausgaben können sie darstellen.
- die alphabetische Reihenfolge: Im Tanzsport steht der Partner vor der Partnerin.
- das Land als Mannschaftsname: Teams heißen nach ihrem Verein und brauchen den Teambuchstaben.

## Vorschlag

| Stufe | Jan-Ole von der Beispielau, Änne Marie Probst-Musterfeld |
|---|---|
| voll | Jan-Ole von der Beispielau / Änne Marie Probst-Musterfeld |
| 1 Initialen | J.-O. von der Beispielau / Ä. M. Probst-Musterfeld |
| 2 Nachnamen | von der Beispielau / Probst-Musterfeld |
| 3 Doppelnamen kurz (neu) | von der Beispielau / Probst-M. |
| 4 Nachnamen auf 10 Zeichen (neu) | von der B. / Probst-M. |

- Gleiche Nachnamen im Paar: „Jan Muster / Mia Muster“ wird höchstens zu „J. Muster / M. Muster“, nie zu „Muster / Muster“.
- Eigener Kurzname je Starter (neu, freiwillig): ersetzt die Stufen 1 bis 4, sobald der volle Name nicht passt. Für Teams ist das der einzige sichere Weg, etwa „1. TSC Rot-Weiß Beispielstadt e. V. A“ zu „RW Beispielstadt A“. Ohne Eintrag fällt wie bisher nur „e. V.“ weg.
- Umlaute und „ß“ bleiben in jeder Stufe stehen.
- Gleiche Regeln für alle Verbände. Nachnamen in Großbuchstaben und Nachname zuerst entfallen, auch bei der WDSF.
- Gelten soll das für die Videoausgabe und die schmalen Tabellen der Webseiten. Druck, Urkunden und TV-Export behalten den vollen Namen.

## Quellen

- [Language Guidelines and Participant Names, Winterspiele 2026](https://odf.olympictech.org/2026-MiCo/general/PDF/ODF_GEN_R-OWG2026-NAME-Language_Guidelines.pdf), OWG2026-NAME-3.0, 11. April 2025
- [Language Guidelines, Paris 2024](https://odf.olympictech.org/2024-Paris/general/PDF/Language_Guidelines_R-SOG-2024_LANG.pdf)
- [Language Guidelines and Participant Names, Rio 2016](https://odf.olympictech.org/2016-Rio/general/HTML/ODF2_Names_Policy_body.htm), 18. Dezember 2015

# language: de
@dtv14
Funktionalität: DTV 2014, 2 – Ergebnisermittlung
  Die Aufgaben stammen aus dem Lehrbuch „The Skating System“ (tests/daten/skating).

  @dtv14-2.1
  Szenario: Das Ergebnis folgt den Wertungen
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Wenn ich „Ausgeschiedene Paare“ der 1. Runde drucke
    Dann stehen dort die Startnummern 17 und 18 mit dem Platz „7.–8.“
    Wenn ich „Ergebnisliste“ drucke
    Dann steht dort Startnummer 11 mit dem Platz „1.“
    Und steht dort Startnummer 16 mit dem Platz „6.“

  @dtv14-2.2
  Szenario: Regeln 5 bis 8 je Tanz
    Wenn ich jeden Einzeltanz des Lehrbuchs als Endrunde eingebe
    Dann stimmen alle Plätze mit dem Lehrbuch überein

  @dtv14-2.2
  Szenario: Regeln 9 bis 11 über alle Tänze
    Wenn ich jede Endrunde des Lehrbuchs als Turnier eingebe
    Dann stimmen alle Plätze mit dem Lehrbuch überein

  @dtv14-2.3 @gegenstandslos
  Szenario: Aufstiegspunkte rechnet nur die ESV, das Programm nennt keine
    TSO 2027 E 8.3.1: Aufstiegsplätze und Aufstiegspunkte ermittelt nur noch die ESV. Die neuere Regel geht vor.
    Angenommen ein gelaufenes Turnier mit 8 Paaren
    Dann nennt weder die Ergebnisliste noch der HTML-Export Aufstiegspunkte

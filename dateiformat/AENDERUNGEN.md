# Änderungen am Format der Veranstaltungsdatei

Neueste oben. Ein Abschnitt mit Datum nennt Felder, die ohne neue Formatversion dazukamen: Ältere Leser übergehen sie. Ein Abschnitt „Format n“ nennt eine neue Version: Ältere Leser müssen die Datei ablehnen. Die Überschriften sind die Werte von `x-seit` im Schema. „Oben“ heißt: direkt an der Veranstaltung.

## 2027-01-02

- Oben: `heatdraw` mit `veranstaltung`, `eventId`, `an`, `test` und `offizielle` (Senden an den Live-Dienst HeatDraw). Fehlt das Feld, sendet Tanzturnier von sich aus. `eventId` ist vertraulich.

## Format 10

2027-01-01. Nur mit einem dieser Felder. Ein älteres Programm löschte sie beim Speichern: Die Kennung der ESV fehlte, eine Abmeldung von dort ließe sich nicht mehr von dort zurücknehmen, und angenommene Ergebnisse gälten als nicht gesendet. Die ersten drei Zeilen gab es am 2027-01-01 kurz ohne eigene Version.

- `ablauf`: `esvAngenommen` (die ESV hat das Ergebnis angenommen), `wdsfHochgeladen` (Stand des Hochladens zur WDSF)
- Turnier: `esvWettbewerbsart` (Kennung der ESV bei Solo und Duo Standard/Latein)
- Meldung: `abmeldungAusEsv` (die Abmeldung kam aus der ESV und wird von dort auch zurückgenommen)
- `netz`: `teams` (letzte je Rechner übernommene Aufstellung, für andere Programme ohne Bedeutung)

## Format 9

2027-01-01. Nur mit einem dieser Felder, also in einem Turnier mit dem Ablauf „Diamond Cup“. Ein älteres Programm hielte die Kreuzvorgabe für die Zielzahl und zählte nur die Kreuze der letzten Runde: Es kämen andere Paare weiter.

- Runde: `zielzahl` (so viele Paare kommen weiter, wenn es nicht `zuQualifizieren` ist; -1 = alle)
- Runde: `kreuzeAusRunden` (Indizes früherer Runden, deren Kreuze für Weiterkommen und Platz mitzählen)

## Format 8

2026-12-31. Nur mit einem dieser Felder. Ein älteres Programm hielte gemeinsame letzte Plätze in der Stichrunde für Eingabefehler und ließe sie nicht gelten. `dqPlatzFrei` löschte es beim Speichern, danach gälten andere Plätze; das Feld gab es am 2026-12-31 kurz ohne eigene Version.

- Stichrunde: `ausfaelle` (nicht angetreten oder abgebrochen, wie an der Runde)
- Turnier: `dqPlatzFrei` (abgeschlossen mit freiem Platz für Disqualifizierte in jeder Runde). Fehlt es bei einem abgeschlossenen DTV-Turnier mit Disqualifikation, sind die Paare hinter einem in Vor- oder Zwischenrunde Disqualifizierten aufgerückt.

## Format 7

2026-12-31. Nur mit einem dieser Felder. Ein älteres Programm löschte sie beim Speichern: Eine unbestätigte Nachmeldung hielte das Turnier nicht mehr auf, unterschriebene Bögen wären wieder von Hand änderbar. Die Felder gibt es seit 2026-12-30, bis dahin ohne eigene Version.

- Meldung: `nachmeldungOffen` (von Hand nachgemeldet, noch nicht bestätigt)
- Turnier: `esvRanglistenId` (Rangliste für die Sternchenpaare)
- Runde: `digitalAbgegeben` (am Gerät unterschriebene Bögen)

## Format 6

2026-12-30. Nur mit einer vorläufigen Sperre oder einem Duell-Finale. Ein älteres Programm zeigte das gesperrte Paar öffentlich und verlöre die Felder beim Speichern. Die Felder gibt es seit 2026-12-29, bis dahin ohne eigene Version.

- Starter: `gesperrt` (Der Starter darf in keiner öffentlichen Ausgabe stehen)
- Runde: `duell`; am Ausfall `sperre`

## 2026-12-30

- Oben: `netz` (Stände im Mehrplatzbetrieb, für andere Programme ohne Bedeutung), darin wahlweise `checkins`
- Oben: `zaehlung` (vermerkt, dass von Anfang an nicht angetretene Starter nicht mitzählen)
- Runde: `begegnungen` (K.-o., die Gruppen der Auslosung sind Paarungen), `partner` (zugeloste Partner je Tanz)

## Format 5

2026-12-29. Nur mit einem Turnier des TAF. Ein älteres Programm hielte es für ein DTV-Turnier.

- Turnier: `verband`
- `regelwerk`: `taf`, `tafPruefsumme`, `tafPruefsummeRechengrundlage`, `tafInhalt`, `tafMitgeliefert`

## Format 4

2026-12-29. Nur mit einer Hoffnungsrunde. Ein älteres Programm hielte die direkt Qualifizierten für ausgeschieden.

- Runde: `direktWeiter`

## 2026-12-29

- Oben: `startnummernDreistellig`
- Starter: `kurzname`
- Turnier: `losartGewaehlt`, `relegation`, `videovorlage`
- Ablauf: `genehmigteZahl`
- Runde: `tanzwahlVon`, `verwarnungen`, `siegerWeiter`; an `ajs` `kriterien`
- Stichrunde: `wrGruppen`, `gleichstandGruppe`, `siegerDisqualifiziert`, `wiederholung`; `zweck` kennt zusätzlich `Relegation`, `Qualifikation` und `Schnitt`

## 2026-12-28

- `checkin`: `codeSchluessel`
- Starter: `wdsfKennung`, `startkarte`, `startkarteEsv`; an Aktiven `vonHand`
- Turnier: `esvGesperrt`, `digitaleAufstellung`, `letzteAufstellungen`, `startkarten`, `ersatzleute`
- Runde: `digitaleAufstellungen`

## 2026-12-27

- Oben: `errechneteKombinationen` (mit `titel`, wenn abweichend), `assistentProtokoll`
- Turnier: `trickProbe`, `erwartetePaare`
- Runde: `trickvermerke`

## 2026-12-26

- Oben: `chairKennwort`, `esv`
- Wertungsrichter und Funktionäre: `ausEsv`, `wdsfLizenzen` (mit `status`, `division`, `gueltigBis`, `ranglisteGesperrtBis`, `meisterschaftGesperrtBis`, `unbekannt`), `verfuegbar` (mit `abwesend`, `von`, `bis`); an `esvLizenzen` `quelle`
- Starter: `ausEsv`, `aufstellung`; am Startbuch `verwarnungSchritt`
- Meldung: `ausEsv`
- Turnier: `losart`, `ausEsv`, `esvNachmeldung`; an `rollen` `protokollWeitere` und `musik`
- Ablauf: `esvStichrunden`
- Runde: `aufstellungen`, `folgeNachNummer`, `gebiete`, `solotaenze`

## 2026-12-25

- Oben: `startnummernWdsfZuerst`, `startnummernUebrigeAb`; `startnummernModus` kennt zusätzlich `jeTag`; an `layoutWahl` `werbebild`
- Turnier: `wdsfZuordnung`, deren `offizielle` je auf `wertungsrichter` oder `funktionaer` verweisen
- Meldung: `wdsfTeilnehmer`
- Ablauf: `platzGeteilt`, `ajsAusgefallen`, `gerichtswechsel` (mit `entschiedenVon`, `gestrichen`)
- Runde: `eingabemaske`, `erfassteTanzzettel`, `zettelsummen`, `nachgerueckt`, `feldBehalten`, `schnittVorschlag`; am Ausfall `gruppen`

## 2026-12-24

- Oben: `videovorlagen`, `videovorlage` und `zeitplan`. Im Zeitplan sind freigestellt `hinweise` (mit `textEn`, `bis`) und `veroeffentlichtUm`, an jeder Position `turnier`, `runde`, `tanz`, `titel`, `taenze`, `gruppen`, `paareJeGruppe`, `dauer`, `nichtVor`, `veroeffentlicht`, `startetVonSelbst`, `endetVonSelbst`, `mindestdauer` und `ist`
- Fläche: `maxPaare`
- Wertungsrichter: `sprache`; Wertungsrichter und Funktionäre: `wdsfId`, `esvLizenzen` (mit `unbekannt`)
- Starter: `trainer`, `musikthema`
- Meldung: `weltranglistenplatz`
- Turnier: `wdsfNummer`, `weltranglisteStand`, `siegerehrungIst`, `zeitvorgaben` (Abweichungen bei `faktorErsteRunde`, `faktorZwischenrunde`, `faktorEndrunde`, `faktorGeneralLook`, `paareJeGruppe`, `zuschlagVorstellung`, `siegerehrung`, `aufteilenAbGruppen`, `umziehpause`)
- Runde: `bezeichnung`, `auswertung`, `einzelvortrag`, `wrGruppen`, `gleichstandGruppe`, `istzeiten` (mit `ende`, `geschaetzt`)

## 2026-12-21

- `regelwerk`: `tsoMitgeliefert`, `wdsfMitgeliefert`, `tsoPruefsummeRechengrundlage`, `wdsfPruefsummeRechengrundlage`
- Starter: `zulassung`
- Meldung: `ursprung`
- Turnier: `kombination` (mit `genehmigtVon`, `genehmigtAm`)

## Format 3

2026-12-21. Je Runde steht, an welcher Stelle des Ablaufs sie liegt und womit sie gerechnet wird. In Dateien mit Format 2 ergänzt Tanzturnier das beim Laden.

- Runde: `phase`, `phasentyp`, `plaetze` (`ab`, `anschliessendAn`), `feldAus`, `schnappschuss` (`ablauf`, `wertung`, `abgeleitet`, je Baustein `parameter`)

## 2026-12-20

- Oben: `kennung`, `zahlungen` (mit `ruecknahmeVon`, `vermerk`), `layoutBilder`, `layoutWahl` und `layouts`. Ein eigenes Blattformat hat `breiteMm` und `hoeheMm`. Je nach Art hat ein Objekt `text`, `uebersetzbar`, `schrift`, `punkt`, `fett`, `kursiv`, `ausrichtung`, `farbe`, `bild`, `strichMm`
- `checkin`: `wertungsrichter`
- Starter: `startbuch`
- Meldung: `eingechecktUm`, `aufstiegDurchBeschluss`, `startgeld` (mit `betrag`)
- Turnier: `startgeld`
- Runde: `verfahren`, `ajs`

## 2026-12-19

- Oben: `regelwerk`

## Format 2

Starter und Wertungsrichter stehen einmal an der Veranstaltung, die Turniere verweisen mit Meldungen und IDs auf sie. In Format 1 standen sie in jedem Turnier. Freigestellte Felder aus der ersten Zeit, für die kein eigenes Datum belegt ist, tragen im Schema ebenfalls „Format 2“.

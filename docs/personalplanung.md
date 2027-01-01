# Personalplanung

Stand: 2026-12-26. Kern `kern/personalplan.h` (Tests `tests/tst_personalplan.cpp`),
Seite `app/personalplanseite.h` (geprüft im Selbsttest, `app/personalplanselbsttest.cpp`).

Die Seite steht in der Navigation unter dem Zeitplan. Dort lassen sich
Wertungsrichter, Turnierleiter, Beisitzer, Chairperson, Protokoll und Musik vorab
auf die Turniere verteilen. Bei jeder Person steht, ob sie darf und ob sie kann.

Eingeteilt wird direkt im Turnier (`wertungsrichterIds`, `rollen`). Einen zweiten
Plan daneben gibt es nicht. Wer am Turnier selbst zuteilt, sieht dasselbe hier.

## Bedienung

Reiter „Turniere“: links alle Turniere in der Reihenfolge des Beginns mit ihrem
Stand, rechts die Eingeteilten und darunter die Vorschläge.

| Zeichen | Bedeutung |
|---|---|
| ✓ | darf und kann |
| ? | aus den Daten nicht zu entscheiden, bitte klären |
| ✕ | darf oder kann nicht; Einteilen erst nach Rückfrage mit den Gründen |

Reihenfolge der Vorschläge: Eignung, dann laut Check-in Anwesende, dann die mit
den wenigsten Einsätzen am Tag. Alle Befunde stehen im Tooltip.

Ausfall vor dem Beginn: Person als nicht verfügbar eintragen (Reiter „Personen und
Verfügbarkeit“, auch für mehrere zusammen). Die Meldung nennt die Turniere, die
jetzt Ersatz brauchen. Dort die Person anklicken, einen Vorschlag wählen, „Statt …
einteilen“.

Ausfall nach dem Beginn: Turnierfenster, „Sonderfall …“ → „Wertungsrichter:
Ausfall / Tausch …“. Die Liste „Ersatz“ steht in derselben Reihenfolge, die Gründe darunter. Der
Tausch bekommt dort den Vermerk für den Turnierbericht.

Verfügbarkeit ist freiwillig. Je Tag gibt es höchstens eine Angabe: verfügbar ab/bis
oder nicht verfügbar. Ohne jede Angabe gilt eine Person als verfügbar. Hat sie nur für
andere Tage etwas angegeben, steht „?“.

Zum Aushängen gibt es unter „Listen drucken“ den Wertungsrichter-Einsatzplan und den
Einsatzplan der Turnierleitung. Beide zeigen, was hier eingeteilt ist.

Im Netz teilt nur der Hauptrechner ein, Arbeitsplätze sehen den Plan.

## Lizenzen

Grundlage ist TSO 2027 K 1. Der höhere Schein deckt den niedrigeren ab.

| Turnier | nötig (Schreibweise der ESV) |
|---|---|
| Paare bis C | WR-C, WR-A oder WR-S |
| Paare B und A | WR-A oder WR-S der Turnierart |
| Paare S | WR-S der Turnierart |
| Solo, Synchro Duo | bis C: WR-C, darüber WR-A |
| Kombination | Standard und Latein |
| Rangliste | WR-S-RL oder WR-S-DM |
| DM, Deutschlandpokal | WR-S-DM |
| JMC Solo und Duo | WR-J2 oder WR-J1 |
| JMC Small Group und Formation | WR-J1 |
| Formation in Landes-, Ober- und Regionalliga | WR-F2 oder WR-F1 |
| Formation in den Bundesligen, Solo-Formation | WR-F1 |
| Turnierleiter, Beisitzer | TL, bei JMC TL-JMC |
| WDSF | nach dem Bestand der WDSF auf diesem Rechner |

Startklasse unbekannt: maßgeblich ist die höchste Klasse der Startgruppe, sonst „?“.

Annahmen, die mit dem DTV noch nicht geklärt sind:

- WR-B und WR-D stehen nicht mehr in K 1. WR-B gilt bis C, darüber „?“. WR-D gibt „?“.
- WR-S-RL bei DM und Deutschlandpokal: „?“, weil die Nominierung je Turnier erfolgt.
- Die TSO nennt für die Chairperson eine eigene Lizenz (J 1.1). Einen Code der ESV
  dafür kennen wir nicht, geprüft wird sie deshalb nicht als solche.

Die Lizenzen kommen aus dem Abruf bei der ESV (je Person gespeichert) oder aus dem
örtlichen Bestand des Lizenzjahrs, bei Wertungsrichtern auch aus dem Export des
ZWE-Portals (`schnittstelle-esv.md` 9.9). Fehlt alles, steht „?“, nie „✓“.

Bei Breitensportwettbewerben ist die Lizenz nur empfohlen (Anhang 8 I.2.2): Fehlt sie,
steht „?“, ebenso bei zwei Wertungsrichtern eines Vereins und bei jemandem, der selbst
tanzt. Bei WDSF-Turnieren gilt die Leitung als besetzt, wenn die Chairperson benannt ist.

Bei WDSF-Turnieren zählt die WDSF-Lizenz: der an der Person gespeicherte Abruf
(höchstens sieben Tage alt) oder der heruntergeladene Bestand, je nachdem, was neuer ist.

## Zeiten

Maßgeblich ist der Zeitplan, am Turniertag die Prognose. Beendete Blöcke zählen
nicht mehr. Wertungsrichter sind in den Runden gebunden, die Turnierleitung auch in der
Siegerehrung. Verglichen werden die einzelnen Blöcke: Wechseln sich zwei Turniere auf
einer Fläche ab, darf dieselbe Person beide werten.

Turniere ohne Zeitplan bekommen eine Schätzung aus Beginn und Rundenzahl, in der
Tabelle mit „~“. Eine Überschneidung mit einer Schätzung ergibt nur „?“. Fehlt eine Uhrzeit ganz und ist die Person am selben Tag noch
woanders eingeteilt, steht ebenfalls „?“.

## Weitere Regeln

- D 8.3.1: bei DM, Deutschlandpokal und Rangliste höchstens ein Wertungsrichter je Landesverband
- D 8.3.3: Vereinsregel
- D 9.6: Wertungsrichter ohne DTV-Lizenz brauchen eine Genehmigung („?“)
- D 11.10: Wer am selben Tag tanzt, wertet nicht; auch in der Startaufstellung eines Teams, nicht in einem ausgefallenen Turnier
- niemand wertet und leitet zugleich
- zwei Aufgaben in der Turnierleitung: „?“; Turnierleiter und Beisitzer in einer Person sind nach der TSO erlaubt (D 4.4) und ohne Beanstandung

Nicht geprüft, weil die Daten fehlen: Verwandtschaft (D 8.3.4, 8.3.5), Einsätze bei
früheren Meisterschaften (D 8.3.2), Einschränkung für aktive Tänzer (K 4.2.2).

Dieselbe Prüfung für alle Turniere auf einmal, zusammen mit Startern und Zeitplan, macht
„Turnier → Veranstaltung prüfen …“ (`veranstaltung-pruefen.md`).

## Turnierleitung in andere Turniere kopieren

Turnier, Reiter „Turnierleitung“ → „In andere Turniere kopieren …“ (seit 2027-01-01,
`kopiereTurnierleitung`). Zur Wahl stehen die besetzten Aufgaben. „Zuteilung in andere
Turniere kopieren …“ im Reiter „Wertungsrichter“ nimmt auf Wunsch die ganze Turnierleitung mit.

- Im Ziel wird ersetzt, wer dort in der gewählten Aufgabe stand; die übrigen Aufgaben bleiben.
- Begonnene Turniere sind nicht wählbar (TSO D 2.2, D 8.2).
- Was der Verband des Ziels nicht kennt, wird dort nicht eingetragen: Turnierleiter und Beisitzer
  bei der WDSF, Beisitzer und Chairperson beim TAF. Annahme: Ein Turnierleiter ist bei der WDSF
  freiwillig und wird dort von Hand eingetragen; der Turnierleiter wird beim TAF Supervisor.
- Fehlt jemandem in einem Ziel die Turnierleiterlizenz, nennt das Programm nach dem Kopieren Turnier,
  Aufgabe und Person in einer Meldung, wie bei der Auswahl von Hand; bei der WDSF ebenso die DJ-Lizenz.
  Es warnt nur, kopiert ist trotzdem (Nutzerentscheidung 2027-01-01).
- Überschneidungen prüft das Kopieren nicht; das zeigen wie sonst diese Seite und „Veranstaltung prüfen …“.
  „Wertet und leitet zugleich“ steht als Hinweis im Reiter „Wertungsrichter“ und vor dem Start, nach der
  ersten Runde auch im Turnierbericht. Gesperrt wird nicht.

## Nicht gebaut

- Verteilung aller Turniere auf Knopfdruck
- Eintragen einer Lizenz von Hand

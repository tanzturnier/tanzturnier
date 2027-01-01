# Solo und Synchro Duo Standard/Latein (DTV)

Stand 2026-12-27. Umgesetzt für die TSO 2027 (`regelwerk/dtv-tso-2027.json`, Revision 7), Quelle: TSO ab 01.01.2027,
F Teil III (Ziffern 70 bis 79), D 8.1; Beschlüsse 46, 54, 129, 130, 131, 146, 147. Test: `tst_solosynchro`.

Für die TSO 2026 fehlen die Arten: Die Projektquelle belegt die alten Werte nicht (die Beschlüsse nennen nur, was sich
ändert). Turniere bis Ende 2026 legt der ESV-Import an, der Bericht verweist auf die TSO 2027.

## Bedienung

Turnierdaten → Wettbewerbsart „Solo Standard/Latein“ oder „Synchro Duo“. Starter sind Einzelpersonen bzw. zwei Personen.
Runden, Kreuze, Endrunde, Skating, Stichrunde, Ausfälle, Digis und Listen laufen wie bei den Paaren. Oberfläche, Druck,
HTML und Monitor schreiben Solist bzw. Synchro Duo und nennen die Fundstellen aus F III. Ohne eigenen Titel steht die Art vor der
Klasse („Solo Jugend A Latein“), sonst hieße das Turnier wie das der Paare (73.7.1 b).

„Solo“, „Solo männlich“, „Solo weiblich“ und „Duo“ sind weiter die JMC-Arten und unverändert.

## Werte

| Thema | Wert | Fundstelle |
|---|---|---|
| Startgruppen | Unter 8, Kinder I/II, Junioren I/II, Jugend, Hauptgruppe I/II, Senioren I–V | 70.1 |
| Startklassen | bis C: Unter 8 und Kinder; bis B: Junioren; bis A: Jugend; bis S: ab Hauptgruppe; Senioren V: E, D, C, S nur Standard | 71.1 |
| zusammen durchgeführt | „Kinder“ (Unter 8, Kinder I, II), Synchro Duo auch „Junioren I/II“; „B/A“ (nur Synchro Duo), „B/A/S“ | 70.6, 70.7, 71.6, 71.7 |
| Tänze | E: ein Tanz nach Wahl; D ohne Wiener Walzer bzw. Paso Doble; ab C alle fünf | 72.2 |
| Turnierformen | DM (nur Solo), RM, LM, OT, IT, EL, ET (nur E) | 73 |
| DM Solo, DM Synchro Duo | Kinder I/II C; Junioren I/II B; Jugend A; Hauptgruppe, Senioren I–IV A/S; Senioren V S | 73.2 |
| Wertungsrichter | DM 7; RM, LM 7 (5); OT, IT 5; EL, ET 5 (3) | D 8.1.2 ff. |
| Turnierrang | II. Ordnung: EL, ET; sonst I. Ordnung | 73 |
| Doppelstart | wie Paare, dazu Unter 8 bis Junioren I; nicht in der E-Klasse | 74.3, 76.1.12 |
| Zwischenrunden | höchstens 2, ab 49 Startern 3, ab 80 vier | 75.5.1.1 |
| Kreuze, Endrunde, Stichrunde | wie Paare | 75.5.4, 75.5.6 |
| Kombination | wie Paare | 75.1, 75.2, 76.1.10 |
| Schrittbegrenzung | Verwarnung, dann Disqualifikation | 78.2 |
| Aufstieg durch Beschluss | LM: A die ersten drei, D/C/B die Endrunde | 76.2.4 |

Sternchen und Equality-Pilot gibt es für diese Arten nicht.

Einzeln ausgeschriebene Turniere, die nach 70.6/70.7/71.6/71.7 zusammengehören, meldet der Schritt „Prüfung“ mit Fundstelle;
gesperrt wird nicht, weil der LTV die Trennung genehmigen kann. Ebenso Klassen, die eine Turnierform nicht vorsieht, und
eine falsche Zahl von Tänzen in der E-Klasse.

## Technik

- Interne Namen „SoloStdLat“ und „Synchro Duo“; die Namen „Solo“ und „Duo“ gehören JMC.
- Die Abweichungen stehen als `regeln` an der Wettbewerbsart (docs/regelwerk-format.md, „Eigene Regeln einer Art“). Der Kern
  bekommt über `regelnDesTurniers` das fertige Regelwerk der Art und fragt nicht nach dem Namen.
- Feste Texte nennen F I; `fundstellenErsatz` setzt F III ein (`mitFundstellen`, `starterText`, `regelText`, `kernsatz`).

## Annahmen

- **SD-1** (entschieden 2027-01-01) ESV: Das Turnier kommt aus dem Download der ESV, die Kennung (`Solo`, `SoloMaennlich`,
  `SoloWeiblich`, `Duo` mit Turnierart `Std`/`Lat`) ist damit vorgegeben und geht unverändert zurück. Die WDSF ergänzt nur
  Angaben, die Ergebnisse gehen an beide. Ein Turnier nur von der WDSF hat keinen ESV-Upload. Wertungstyp K/P, Feld
  `wettbewerbsart` je Starter leer (nur für JMC belegt). Nur bei einem von Hand angelegten DTV-Turnier ist die Kennung
  angenommen (`Solo`/`Duo`); die Datei trägt dann weiter den Hinweis.
- **SD-2** „Unter 8“ und die zusammengelegten Gruppen „Junioren I/II“, Klassen „B/A“, „B/A/S“, „A/S“ haben keinen
  ESV-Schlüssel. Übertragen wird die Einstufung laut Startbuch, sonst nichts, mit Hinweis.
- **SD-3** DM Synchro Duo nach demselben Schema wie die DM Solo (Rückmeldung Johannes Koch vom 2026-12-30): D 8.1.2.1 nennt sie, in F III 73.2 fehlt sie. Sie zählt deshalb auch bei den Doppelstartern als Meisterschaft (C 12.4.1), nur als Hinweis. Frage an den DTV in `offene-punkte.md`.
- **SD-4** 71.7 (B/A/S) steht ohne Einschränkung und gilt deshalb auch für Solisten.
- **SD-5** Bei der DM gehen die Klassen aus 73.2 den Zusammenlegungen vor (Kinder I und II getrennt, A und S zusammen).
- **SD-6** Senioren IV Latein ist zulässig (71.1, Beschluss 130), obwohl die Tabellen 73.3 und 73.4 dort leer sind. Dafür spricht auch die DM Solo: 73.2 führt Senioren IV Latein A/S, und 73.2.1 verlangt dafür die Landesmeisterschaft.
- **SD-7** GM nennt F III nicht, deshalb fehlt die Form. RM steht nur in 76.1.6.1 und folgt der LM.
- **SD-8** Aufstieg durch Beschluss bei zusammengelegten Klassen: Es gilt die eigene Klasse und der Platz im gemeinsamen Turnier
  (B: Endrunde, A: Plätze 1 bis 3, S: niemand). Das Programm nennt die Regel, prüft die Klasse des Einzelnen aber nicht.
- **SD-9** Kombination: Zusammengelegte Klassen schließen mit ihrer niedrigsten bzw. höchsten an („C“ mit „B/A/S“).
- **SD-10** Doppelstart in zusammengelegte Gruppen: Es genügt die Berechtigung für eine der enthaltenen; die eigene ist keiner.
- **SD-11** 75.1.1/75.1.2 verweisen auf 76.1.7; gemeint ist 76.1.10.
- **SD-12** Aufstiegsplätze: Die Tabelle des Programms gilt für Paare. Für Solo und Synchro Duo steht dort „nicht berechenbar“; ab 2027
  rechnet die ESV (E 8.3.1).

## Nicht enthalten

- WDSF-Turniere für Solisten (73.6) laufen über das WDSF-Regelwerk (`wdsf-solo-synchro.md`).
- Übernahme eines Aufstiegs aus einer anderen Wettbewerbsart (76.2.6, 76.2.7) führt die ESV.
- Tempi, Kleidung und Musik (77, 79) prüft das Programm auch sonst nicht.

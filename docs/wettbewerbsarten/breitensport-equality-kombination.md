# Regelanalyse: Breitensport, Equality, kombinierte Turniere, Doppelstart, Kombination, Basic Kombination

Stand: 2026-12-20. Quelle: DTV-TSO, gültig ab 01.01.2027, Stand Dezember 2026. Benutzt wurde der Textauszug `tso27.txt` aus dem Scratchpad. Zeilenangaben „Z.“ beziehen sich auf diesen Auszug, Seitenangaben auf die TSO.
Code-Stand: Arbeitsverzeichnis am 2026-12-20. Parallel arbeiten andere Agenten am Code, deshalb können Zeilennummern wandern. Jede Fundstelle nennt darum auch den Namen der Funktion oder des Feldes.
Ein Original-PDF lag nicht vor. Tabellen aus dem Textauszug sind deshalb in der Spaltenzuordnung ungeprüft, wo das so vermerkt ist.

Begriffe, die streng getrennt bleiben müssen:
- **Kombinationsturnier** (= 10-Tänze-Turnier, Turnierart „Kombination“): Standard und Latein in einem Wettbewerb.
- **Kombiniertes Turnier** (F I 6.1/6.2): zwei Turniere verschiedener Startgruppen oder Startklassen werden gemeinsam getanzt, aber getrennt ausgewertet.
- **Basic Kombination** (Anhang 8, Pilot): Kombination in der D- und C-Klasse, „getanzt“ oder „errechnet“.
- **Doppelstart:** Ein Paar startet zusätzlich in einer weiteren Startgruppe.
- **Breitensportwettbewerb (BSW):** außerhalb der TSO.
- **Breitensport-ID-Karte:** Breitensportpaar startet in D-Turnieren der TSO.

---

## 1. Breitensport

### 1.1 Fundstellen
- Glossar „Ziffernwertung“ (Z. 501–506): absolute Wertung mit den Ziffern 1, 1,5, 2, 2,5 und 3; die Ziffern werden addiert; Anwendung bei Mannschafts- und Breitensportwettbewerben.
- Anhang 8 „Breitensport: Verzahnung Breitensport – Leistungssport“ (S. 350 f., Z. 16948–17012), Beschluss AfS 2015.
- Anhang 8 „Breitensport: Richtlinien für Breitensportwettbewerbe im DTV“ (S. 352 f., Z. 17017–17103), Beschluss des AfS vom 13.10.2013.
- Zum Vergleich: H „Mannschaftswettbewerbe“ 10–12 (Z. 5455–5482), Ziffernwertung 1–3, ohne Stichrunde.
- Kleines und Großes Finale: nur in G Teil I 15.1.1 (Formation Standard/Latein, Z. 4699–4702) und im gleichlautenden Abschnitt G Teil II (Solo-Formation, Z. 5210–5212).

### 1.2 Erwartung der Aufgabenliste gegen die Quelle
- Erwartet war: zwei Vorrunden, kleines und großes Finale, Wahltänze.
- **Die TSO sagt das nicht.**
  - „Wahltanz“ oder „Wahltänze“ kommt im ganzen Text nicht vor.
  - „Kleines/Großes Finale“ steht nur bei Formationen (G Teil I/II), nicht beim Breitensport.
  - Zwei Vorrunden sind nirgends vorgesehen.
- Die Richtlinien legen keinen Rundenablauf fest. Sie verlangen nur:
  - Jedes Paar soll gleich oft tanzen können (II.4).
  - Die Ausschreibung muss die Zahl der Durchgänge angeben (II.7).
- Die Erwartung stammt vermutlich aus einer Landesregel, aus den „Leitlinien von Tanzsport Deutschland“ oder aus dem Discofox-Leitfaden. Beide sind in den Richtlinien genannt (I.1, VI 6.1), liegen aber nicht vor (→ offene Fragen).

### 1.3 Regeln: Breitensportwettbewerbe (BSW)
Stellung:
- BSW werden **nicht** nach der TSO durchgeführt (Richtlinien I.1).
- Zuständig sind die Landesverbände (I.1.1). BSW sind anmeldepflichtig (I.1.2).
- Empfehlung: DTV-Lizenzträger als Turnierleiter und Wertungsrichter einsetzen (I.2.2).

Verbindliche Vorgaben (II):
- keine Meisterschaften (II.1)
- **keine Startklassen** (II.2)
- Einsteiger- und Newcomer-Wettbewerbe sind zulässig (II.3)
- alle Paare gleich oft tanzen lassen (II.4)
- nur Tageskleidung (II.5)
- keine ID-Karten oder Startpässe (II.6)
- Die Ausschreibung nennt Teilnehmerkreis, Art der Wertung, Zahl der Durchgänge und Zeitrahmen (II.7).
- Turniertänzer ab der C-Klasse dürfen nie mehr in den Breitensport Standard/Latein zurück (II.8).
- Inhaber einer Breitensport- oder einer Leistungssport-ID-Karte der D-Klasse dürfen bei BSW mit anderen Partnern starten (II.9).

Empfehlungen (III):
- BSW sind in der Regel Mannschaftswettbewerbe. Es sollen mehr Paare tanzen dürfen als in die Wertung eingehen (Streichresultate) (III.1.1–1.2).
- Außer den zehn Turniertänzen sind weitere Tänze möglich, z. B. Discofox, Salsa, Tango Argentino oder Line Dance (III.1.3).
- Einzelwettbewerbe genehmigt der Landesverband (III.2).
- Wertung: Ziffernwertung, bewährt sind 1 / 1½ / 2 / 2½ / 3; gleiche Leistung bekommt gleiche Ziffer (III.3.2).
- **Keine** offene oder geschlossene Auswahl- oder Platzwertung (III.3.3).
- Einzelwertungen und Platzierungen einzelner Paare sollen nicht öffentlich bekanntgegeben werden (III.3.3).
- Die Regeln gelten sinngemäß auch für Formations-BSW (IV).
  - In der Praxis werden Formations-BSW trotzdem mit Kreuzen und Plätzen gewertet (Hobbyliga-Turnier vom 11.06.2023). Die Turnierform `BSW` bildet das ab, siehe F-B1 in `formation.md`.
  - Einzel-BSW laufen im Programm wie ein Einzelturnier nach der TSO (Auftraggeber, 2026-12-29), Form und Klasse `BSW`. Sie kommen nie aus der ESV und gehen nicht dorthin; Aufstieg, Startbuch und Equality-Zulassung prüft das Programm nicht (`istBreitensportwettbewerb`). Die Tänze legt die Ausschreibung fest. Zahl, Vereine und eigener Start der Wertungsrichter sind seit 2026-12-29 nur Hinweise ohne Fundstelle der TSO, die Lizenz ist nur empfohlen; mindestens drei Wertungsrichter braucht die Rechnung.
- Bei Breitensportwettbewerben gibt es keine Punkte und keine Platzierungen (Verzahnung 4.1).
- D-Paare dürfen von BSW nicht ausgeschlossen werden (Verzahnung 4.2).

Was daraus für die Umsetzung folgt:
- Ein BSW-Modul ist im Kern ein **Ziffernwertungs-Wettbewerb**, kein Kreuz- oder Skating-Turnier.
- Ablauf, Durchgänge und Mannschaftsbildung legt die Ausschreibung fest, nicht die TSO. Sie müssen also frei konfigurierbar sein.
- Mannschaftswertung mit Streichresultaten: wie viele Paare zählen, ist nur eine Empfehlung ohne Zahl → Einstellung je Wettbewerb.
- Die Ergebnisausgabe muss ohne Einzelplatzierungen und ohne Einzelwertungen auskommen können, denn öffentlich sollen sie nicht erscheinen.
- In der Ausschreibung (II.7) muss stehen, ob Equality-Paare teilnehmen dürfen (V, siehe Abschnitt 2).

### 1.4 Regeln: Breitensportpaare mit Breitensport-ID-Karte in D-Turnieren (TSO-geregelt)
- Breitensportpaare dürfen in der D-Klasse ihrer Altersgruppe an D-Turnieren teilnehmen (Verzahnung 1.2).
- Voraussetzung ist je eine Breitensport-ID-Karte für beide Partner, im DTV-Portal zu einer Partnerschaft verbunden; Doppelpartnerschaften gibt es nicht (2.1, 2.1.1).
- Sie werden bei Aufstiegsplätzen und -punkten wie D-Paare behandelt (3.1).
- Für sie gelten Schrittbegrenzung und Kleiderordnung der D-Klasse (3.2).
- Bei Landesmeisterschaften sind sie nicht startberechtigt (3.3).
  - Bei offen ausgeschriebenen LM dürfen sie mittanzen, werden aber wie Paare fremder Landesverbände behandelt, also nicht Landesmeister und nicht in die LM-Ehrung einbezogen (3.3.1).
- Gewinnt ein solches Paar ein D-Turnier, darf es nicht als Sieger im anschließenden C-Turnier mittanzen. Auch der Zweitplatzierte darf das nicht (3.4).
- Es hat dieselben Doppelstartmöglichkeiten wie Startbuchinhaber (3.5).
- Die Teilnahme wird **nicht** im Turnierbericht dokumentiert (3.6).
- Ein Aufstieg in die C-Klasse ist mit der Breitensport-ID-Karte nicht möglich. Bei Erreichen der Grenze: Umwandlung in Leistungssport-ID-Karten oder Rückkehr in den reinen Breitensport (5.1–5.3).
  - Das läuft über das Portal und ist für die Turniersoftware nicht relevant.

### 1.5 Was der Code heute kann
- `src/kern/startbuch.cpp:65` `hatStartbuchbezug`:
  - Startklasse „BSW“ (Z. 73) oder „breitensport“ in Wettbewerbsart, Titel oder Turnierform (Z. 76) → kein Startbuchbezug.
  - Breitensport wird damit nur **ausgeklammert**, nicht unterstützt.
- `src/esv/zuordnung.cpp:67`: Die ESV-Startklassenliste kennt „BSW“.
  - `docs/schnittstelle-esv.md:94`, `:134`: BSW ist ein ESV-Startklassenwert.
- `src/kern/modell.h:209` `enum class Wertungsverfahren { Kreuze, Ajs }`: **keine Ziffernwertung**.
- `regelwerk/dtv-tso-2027.json`: nur Wettbewerbsart „Einzel“. Hinweis im Kopf der Datei: weitere Wettbewerbsarten sind noch nicht erfasst.
- Es gibt keine Mannschaftsbildung mit Streichresultaten.
- Es gibt keine Kennzeichnung „Breitensport-ID-Karte“ an Starter oder Meldung. Damit fehlen:
  - der Ausschluss bei LM (3.3);
  - „wie fremder LTV“ bei offener LM (3.3.1);
  - das Mittanzverbot als Sieger (3.4);
  - der Ausschluss aus dem Turnierbericht (3.6).

### 1.6 Wiederverwendbar oder neu
Wiederverwendbar:
- Starter- und Meldungsverwaltung, Check-in, Startnummern
- Rundenauslosung in Gruppen (`auslosung.*`)
- Druck- und Monitorrahmen
- die Ziffernwertung, wenn sie für Mannschaftswettbewerbe (H 11–12) ohnehin gebaut wird; BSW und Mannschaft teilen das Verfahren

Neu:
- Wertungsverfahren „Ziffern“ (1–3 in halben Schritten, Summe, gleiche Ziffern erlaubt), Eingabe und Prüfung
- frei konfigurierbarer Ablauf: Zahl der Durchgänge, gleich oft tanzen lassen
- freie Tanzliste (Discofox usw.) statt der Liste aus der Turnierart
- Mannschaftsbildung und Mannschaftssumme mit Streichresultaten
- Ergebnisausgabe ohne Einzelwertungen und Einzelplätze
- Kennzeichen „Breitensport-ID-Karte“ an der Meldung, mit den Prüfungen aus 1.4
- Regeldaten: ein eigener Regelblock oder eine eigene Datei für BSW, weil BSW nicht TSO-geregelt sind

### 1.7 Offene Fragen
- Woher stammen „zwei Vorrunden, kleines/großes Finale, Wahltänze“? Landesregel, „Leitlinien von Tanzsport Deutschland“ oder Discofox-Leitfaden? Das Dokument wird gebraucht, bevor das Modul gebaut wird.
- Sollen Einzel-BSW (vom Landesverband genehmigt) und Mannschafts-BSW beide unterstützt werden?
- Wie viele Paare zählen je Mannschaft (Streichresultate)? Nur Empfehlung, keine Zahl.
- Ergebnisanzeige: Dürfen Mannschaftsplätze öffentlich sein, Einzelplätze aber nicht? III.3.3 nennt nur „Platzierungen einzelner Paare“.
- Beantwortet am 2026-12-29: Ein BSW läuft nie über die ESV. „BSW“ ist ein ESV-Startklassenwert, die Richtlinien verbieten aber Startklassen (II.2).
- Breitensport-ID-Paare in D-Turnieren: Wie kommt die Kennzeichnung ins Programm, über die ESV-Startliste oder von Hand?
- Zählen Breitensport-ID-Paare als „geschlagene Paare“ für die Aufstiegspunkte der anderen? Nach 3.1 ja, weil sie wie D-Paare behandelt werden. Seit 2027 rechnet ohnehin die ESV (`src/kern/aufstieg.h:1-6`).

---

## 2. Equality (gleichgeschlechtliche Paare)

### 2.1 Fundstellen
- E 6.1 (Z. 1544–1547): Ein Paar besteht in Standard/Latein aus einem männlichen Partner und einer weiblichen Partnerin.
- Anhang 8 „Einführung eines Pilotbetriebes zum Start von Equality-Tanzpaaren auf DTV-Turnieren“ (S. 354 f., Z. 17109–17185), Beschluss SK 09/2025.
- Anhang 8 BSW-Richtlinien V (Z. 17085–17093): Equality-Paare (Mitglieder im DVET) bei BSW.
- F I 5.2.2.1 (Z. 2521–2523): Zulassung ohne Grenzverkehr, nur bei offenen Turnieren und Ranglistenturnieren.
- F I 4.12.1 (Z. 2323): Senioren-Qualifikationsturniere Gold/Diamond Cup.
- Abgrenzungen:
  - Profi-TSO 2.1 (Z. 7212–7214): Profipaar = Mann und Frau; Wettbewerbe für gleichgeschlechtliche Paare führt der DVET durch.
  - Grenzverkehr Anhang 6 (Z. 16339–16340): gleichgeschlechtliche Paare aus ÖTSV und STSV können bei DTV-Turnieren **nicht** starten.
  - Formation G Teil I 2.1 (Z. 4371–4374): In Landes-, Regional- und 2. Bundesligen dürfen höchstens 50 % der Formationspaare gleichgeschlechtlich sein. Das gehört nicht zu diesem Thema, nur als Hinweis.

### 2.2 Regeln (Pilot, 01.01.2026 bis 31.12.2027)
Zeitraum:
- gilt vom 01.01.2026 bis 31.12.2027
- Evaluierung im 1. Halbjahr 2027, danach Verlängerung oder Regelbetrieb ab 01.01.2028 offen

Paardefinition:
- zwei Frauen* oder zwei Männer*, beide Mitglied im DVET
- Der Pilot verweist dafür auf „E 6.14“. Im Text steht die Paardefinition aber unter **E 6.1**. Das ist ein toter Verweis.

Rollen:
- führend oder folgend frei wählbar
- Wechsel innerhalb eines Tanzes erlaubt
- Keine Einschränkung, also auch keine Prüfung im Programm.

Kleidung:
- DTV-Kleiderordnung unverändert
- Jede Person wählt eine der beiden Varianten.

Wo DVET-Paare starten dürfen:
- Behandlung wie Grenzverkehr ohne Abkommen (F I 5.2.2.1 erweitert): nur bei **offenen Turnieren und Ranglistenturnieren**
- zusätzlich bei Senioren-Turnierserien (Erweiterung von F I 4.12.1)
- nur, wenn beide Partner am 31.12. des Wettkampfjahres mindestens 18 Jahre alt sind
- nur in den Startgruppen Hauptgruppe, Hauptgruppe II, Senioren I–V sowie bei Gold Cup und Diamond Cup (alle Klassen und Disziplinen)
- ab Hauptgruppe II auch in der nächstjüngeren Altersgruppe

Partnerschaft:
- Tanzpartnerschaft im ESV-Portal eingetragen (F I 5.1.1)
- keine mehrfache Partnerbindung, auch nicht über Turnierarten hinweg (F I 5.1.2)

Startklasse:
- legt der DVET-Sportwart mit dem LTV-Sportwart fest; Grundlage sind die DVET-Ergebnisse der letzten zwei Jahre
- Finalisten der A-Klasse bei DM/EM/WM können in der S-Klasse starten
- Für das Programm ist die Klasse einfach eine Vorgabe aus der Meldung.

Wertung:
- **keine Punkte und keine Platzierungen** im Sinne von Aufstiegspunkten und -platzierungen, analog zu mittanzenden ausländischen Paaren
- kein Auf- oder Abstieg nach F I 7; Neueinstufung nach F I 7.5 (Z. 2972) auf Initiative des DVET
- Ein Turnierergebnis mit Platz bekommen sie trotzdem. „Platzierung“ meint in der TSO die Aufstiegsplatzierung (vgl. F I 7.1.3/7.1.4).

Bei BSW:
- Equality-Paare dürfen nur an BSW teilnehmen, die ausdrücklich dafür ausgeschrieben sind: eigene Equality-BSW, auch am selben Tag neben anderen BSW, oder mit Hinweis „teilnehmen können auch Equality-Paare“ (Richtlinien V).

Umsetzung im ESV-Portal:
- „wird nach Klärung des Prozederes beschrieben“ (Z. 17183 f.) → ist noch offen.

Was daraus für die Umsetzung folgt:
- Auswertung (Kreuze, Skating) bleibt **unverändert**. Ein Equality-Paar ist ein gewöhnlicher Starter.
- Neu ist nur eine Zulassungsprüfung, und die ist eine Warnung, kein Rechenverfahren:
  - Turnierform OT oder RLT oder Senioren-Serie
  - Startgruppe Hgr/Hgr II/Sen I–V/Gold/Diamond
  - Alter ≥ 18 am 31.12.
- Das Kennzeichen „DVET-Paar“ wirkt beim Turnierergebnis und beim ESV-Export wie „ausländisches Paar ohne Aufstiegswertung“.
- Der Pilot ist befristet. Zulassungsregeln gehören deshalb als Daten in die Regeldatei der Fassung mit Gültigkeitszeitraum, nicht in den Code (ADR-17).

### 2.3 Was der Code heute kann
- `src/kern/modell.h:26` `struct Person`: vorname, nachname, dtvId, wdsfId, **kein Geschlechtsfeld**.
  - Ein Equality-Paar lässt sich also schon heute technisch erfassen. Die zweite Person steht dann im Feld `partnerin` (`modell.h:64`).
- Oberflächen-Beschriftung „Partnerin“ ist fest:
  - `src/app/stammseiten.cpp:416`
  - `src/app/ablaufseite.cpp:1374`
  - `src/app/seiten.cpp:1508`
  - Für Equality-Paare wäre eine neutrale Beschriftung angemessen, z. B. „Person 1 / Person 2“ oder „Partner/in“.
- Es gibt **kein** Kennzeichen „DVET“, „ausländisch“ oder „ohne Aufstiegswertung“ an Starter oder Meldung (`struct Meldung`, `modell.h:98`).
- `Verein::nation` (`modell.h`, `struct Verein`) gibt es, wird aber nicht für eine Zulassungsprüfung genutzt.
- Es gibt keine Prüfung „Turnierform erlaubt diese Paargruppe“.
- Gefunden wurde keine Stelle, die die Geschlechter eines Paares prüft. Es ist also nichts zu entfernen.

### 2.4 Wiederverwendbar oder neu
Wiederverwendbar:
- die gesamte Auswertung
- Starter-Modell (zwei Personen)
- Prüfrahmen in `ablaufhinweise.cpp` (Hinweisliste vor dem Start, siehe `klasseZulaessig`-Prüfung in `klasseUndForm`)

Neu:
- Starter-Kennzeichen „Zulassung über DVET“ (allgemeiner: Herkunft und Aufstiegswertung ja/nein)
- Zulassungsregel als Daten mit Gültigkeit:
  - erlaubte Turnierformen
  - erlaubte Startgruppen
  - Mindestalter 18 am 31.12.
  - nächstjüngere Gruppe ab Hgr II
- neutrale Personenbeschriftung in Erfassung, Listen, Urkunden und HTML
- ESV-Export: Behandlung wie ausländisches Paar. Das genaue ESV-Feld ist offen.

### 2.5 Offene Fragen
- Wie kennzeichnet die ESV ein DVET-Paar in der Startliste? Das Prozedere ist laut Pilot noch nicht beschrieben.
- Woher kommt das Alter für die Prüfung „≥ 18 am 31.12.“? Das Modell hat kein Geburtsdatum. Reicht ein Hinweis an die Turnierleitung?
- Werden DVET-Paare als „geschlagene Paare“ für Aufstiegspunkte anderer Paare mitgezählt? Der Pilot sagt nur „analog mittanzende ausländische Paare“. Ab 2027 rechnet die ESV.
- Welche Beschriftung wünscht der Nutzer: neutral überall oder nur bei gekennzeichneten Paaren?
- Was gilt nach dem 31.12.2027? Dann ist eine neue TSO-Fassung abzuwarten.
- Toter Verweis „E 6.14“ (richtig: E 6.1) dem DTV melden?

---

## 3. Kombinierte Turniere (F I 6.1/6.2, 7.1.10)

### 3.1 Fundstellen
- Glossar „Kombiniertes Turnier“ (Z. 401–404).
- F I 6.1.1–6.1.2, 6.2.1–6.2.7 (S. 55, Z. 2559–2589).
- F I 7.1.10 (S. 60, Z. 2844–2868): Ergebnisermittlung.
- F I 7.1.4 (Z. 2807–2809): Doppelstart und Platzierung, siehe Abschnitt 4.
- Toter Verweis: 6.1.1/6.1.2 verweisen auf „7.1.7“, die Regel steht aber in **7.1.10**. 7.1.7 betrifft Aufstiegsplatzierungen allgemein.
  - Auch `src/kern/aufstieg.h:24` und `docs/regelwerk-quellen.md:141` nennen noch „7.1.7“.
- Vergleich JMC: I 12 (Z. 5733–5743) und F III 75 (Solo/Duo, Z. 3758 ff.) mit analogen Regeln. Nicht Teil dieser Analyse.

### 3.2 Regeln
Zulassung:
- nur auf Antrag, wenn eines oder beide Turniere allein nicht durchführbar wären oder ausfallen müssten (6.2.2)
- immer nur **zwei** Turniere (6.2.3)
- Startgruppen kombinieren:
  - zwei aufeinanderfolgende Startgruppen in derselben Startklasse
  - ausnahmsweise über eine Gruppe hinweg, z. B. Jun I D mit Jug D (6.2.4)
- Startklassen kombinieren:
  - zwei aufeinanderfolgende Klassen derselben Startgruppe, nur bei gleicher Tanzzahl (6.2.5)
  - also C+B, B+A, A+S möglich, aber **nicht** E+D und **nicht** D+C
- Der Antrag ist auch kurzfristig möglich (beim LTV-Sportwart, DTV-Sportwart oder der Chairperson). Die Entscheidung muss vor Turnierbeginn vorliegen (6.2.6).
- Im Turnierbericht unter „besondere Vorkommnisse“ vermerken, mit dem Namen dessen, der genehmigt hat (6.2.7).

Durchführung:
- ein gemeinsamer Wettbewerb: gemeinsame Runden, gemeinsame Kreuze, gemeinsame Endrunde
- Die TSO sagt nichts Abweichendes zur Rundenabwicklung. Es gilt also F I 6.5 für die Gesamtzahl der Paare.

Ergebnisermittlung (7.1.10):
- Maßgeblich ist immer die eigene Startgruppe des Paares, **nie** die des Doppelstarts.
- Kinder bis Jugend (7.1.10.1):
  - Plätze für die ältere Gruppe bzw. höhere Klasse = Gesamtergebnis
  - Plätze für die jüngere Gruppe bzw. niedrigere Klasse = Rang unter den Paaren der eigenen Gruppe oder Klasse
  - Punkte für die ältere/höhere: geschlagene Paare der eigenen Gruppe oder Klasse
  - Punkte für die jüngere/niedrigere: geschlagene Paare der älteren/höheren **und** der eigenen Gruppe oder Klasse
- Hauptgruppe und Senioren (7.1.10.2):
  - spiegelbildlich: die **jüngere** Gruppe bzw. höhere Klasse bekommt das Gesamtergebnis
  - die ältere Gruppe bzw. niedrigere Klasse bekommt den Rang in der eigenen Gruppe
  - Punkte entsprechend gespiegelt
- Plätze und Aufstiegspunkte werden getrennt nach Startgruppe bzw. Startklasse ermittelt (6.1.1/6.1.2).

Was daraus für die Umsetzung folgt:
- Ein kombiniertes Turnier liefert **ein** getanztes Gesamtergebnis und daraus **zwei** Teilergebnislisten, je Ursprungsturnier eine.
- Jedes Paar braucht dafür seine Herkunft: Ursprungsturnier, also eigene Startgruppe und Startklasse.
- Der Platz in der „unteren“ Liste ist der Rang unter den Paaren der eigenen Gruppe. Geteilte Plätze bleiben geteilt (wie 6.8.4).
- „Geschlagene Paare“ werden je Liste nach 7.1.10.x gezählt. Seit 2027 rechnet die ESV die Aufstiegspunkte (`aufstieg.h:1-6`). Das Programm braucht dann nur Plätze, „geschlagene Teilnehmende“ (C 16.2.2) und den richtigen ESV-Export.
- ESV: Feld `kombiniertMit` (Turnier-ID des Partnerturniers), dazu Startgruppe und Startklasse je Starter (`docs/schnittstelle-esv.md:150`, `:153`).

### 3.3 Was der Code heute kann
- Es gibt keine Beziehung zwischen zwei Turnieren:
  - `struct Turnier` (`modell.h:358`) hat genau eine `startgruppe` und eine `startklasse` (Z. 363–364).
- `src/esv/ergebnis.cpp:966`: `kombiniertMit` wird immer als `null` exportiert.
- `src/esv/ergebnis.cpp:744-753`: Startgruppe und Startklasse je Starter werden aus dem **Turnier** übernommen. Der Kommentar dort sagt selbst, dass das Modell die ursprüngliche Gruppe des Starters nicht kennt.
- `src/kern/aufstieg.h:23-24`: kombinierte Turniere ausdrücklich „nicht abgedeckt“.
- Dokumentierte Lücke:
  - `docs/offene-punkte.md:28`, `:31`
  - `docs/tso-2027-abgleich.md:355` (offene Frage 7)
- Prüfung der Kombinierbarkeit (aufeinanderfolgend, gleiche Tanzzahl): fehlt.

### 3.4 Wiederverwendbar oder neu
Wiederverwendbar:
- Rundenablauf, Kreuzauswertung, Skating und Gesamtergebnis (`gesamtergebnis.*`) für das gemeinsame Turnier, unverändert
- Platzbereich und `platzText` für die Teillisten

Neu:
- Datenmodell: Verknüpfung Turnier ↔ Turnier („kombiniert mit“), Genehmigung (wer, wann), Vermerk im Turnierbericht
- je Meldung das Ursprungsturnier oder die eigene Gruppe und Klasse
- Funktion „Teilergebnis je Ursprungsturnier“: aus dem Gesamtergebnis die Teilnehmer der Gruppe filtern und neu rangieren, mit Regel ältere/jüngere je Altersbereich (7.1.10.1 gegen 7.1.10.2)
- Prüfung der Zulässigkeit nach 6.2.3–6.2.5
- ESV: `kombiniertMit` und Gruppe/Klasse je Starter füllen; Druck und HTML mit „Platz in der Klasse“ (vgl. `docs/html-export.md:128`)

### 3.5 Offene Fragen
- Wird ein kombiniertes Turnier als **ein** Turnier mit zwei Meldelisten geführt oder als zwei verknüpfte Turniere mit gemeinsamem Ablauf? Das ist eine Architekturentscheidung, siehe auch ESV-Datenmodell.
- Erwartet die ESV zwei Ergebnis-Uploads (je Turnier-ID, mit `kombiniertMit` aufeinander verweisend) oder einen? Das ist in `docs/schnittstelle-esv.md` nicht belegt (vgl. `docs/offene-punkte.md:28`).
- Welche Turnierform und welches Wertungsgericht gilt, wenn die Ursprungsturniere verschiedene Formen haben?
- Ab wann ist „aufeinanderfolgend“ bei Startgruppen gemeint, z. B. Kinder als Einheit nach F I 1.7, U21? Nur nach Tabelle F I 2.1?

---

## 4. Doppelstart

### 4.1 Fundstellen
- Glossar „Doppelstart“ (Z. 385–388).
- F I 5.3 mit 5.3.1/5.3.2 (S. 54, Z. 2528–2556): Matrizen der Startberechtigung; kein Doppelstart in der E-Klasse.
- Anhang 6, Tabelle 4 und Erläuterung (Z. 16580–16690): Senioren-Doppelstart und Grenzverkehr; Definition Z. 16688–16689.
- F I 5.2.1.3 (Z. 2516): Doppelstart für Grenzverkehrspaare analog.
- F I 6.6.1 (Z. 2731–2736): Aufsteiger darf in der im Doppelstart möglichen Startgruppe starten.
- F I 7.1.4 (Z. 2807–2809): Platzierung im Doppelstart zählt für die eigene Startgruppe.
- F I 7.1.10 (Z. 2844–2846): bei kombinierten Turnieren zählt nie die Doppelstartgruppe.
- F I 7.1.12–7.1.12.6 (Z. 2871–2917): Aufstieg in die höhere Altersgruppe mit Doppelstart.
- F I 4.2.1.1.6 (Z. 1953–1958): Ranglistenturniere für die DM-Startberechtigung aus eigener und Doppelstartgruppe gemischt.
- C 12.4.1 (Z. 814): Doppelstarter bei Meisterschaften dürfen nach Meldeschluss gemeldet werden.
- Verzahnung 3.5 (Z. 16973): Breitensport-ID-Paare haben dieselben Doppelstartmöglichkeiten.

### 4.2 Regeln
Definition:
- Jedes Paar hat eine Einstufung (Startgruppe und Startklasse).
- Beim Doppelstart startet es zusätzlich in einer weiteren Startgruppe.
- Anhang 6: beim selben Turnier in einer weiteren Altersgruppe starten.

E-Klasse:
- kein Doppelstart (5.3)

Matrix Kinder bis Hauptgruppe (5.3.1, Spaltenzuordnung aus Textauszug, plausibel):
- Kin I → Kin I, Kin II, Jun I
- Kin II → Kin II, Jun I
- Jun I → Jun I, Jun II
- Jun II → Jun II, Jug
- Jug → Jug, Hgr
- Hgr → Hgr

Matrix Hauptgruppe bis Senioren (5.3.2, **Spaltenzuordnung ungeprüft**):
- Hgr → Hgr
- Hgr II → Hgr, Hgr II
- Sen I → laut Textauszug Hgr, Hgr II, Sen I. **Widerspruch** zu Anhang 6 Tabelle 4: Senioren aus Deutschland können **nicht** in der Hauptgruppe starten, Sen I nur in Hgr II.
- Sen II → Sen I, Sen II
- Sen III → Sen II, Sen III
- Sen IV → Sen III, Sen IV
- Sen V → Sen IV, Sen V
- Anhang 6 nennt für Deutschland: Sen II bei Sen I, Sen III bei Sen II, Sen IV bei Sen III, Sen V bei Sen IV, Sen I in Hgr II. Das passt zur Matrix bis auf die Zeile Sen I.

Startklasse im Doppelstart:
- Die TSO sagt im Textauszug nicht ausdrücklich, in welcher Klasse in der Doppelstartgruppe gestartet wird. Die Matrix heißt „in ihren jeweiligen Startklassen“. Die Beispiele 7.1.12.1/7.1.12.3/7.1.12.5 setzen dieselbe Klasse voraus, z. B. Kinder C → Junioren I C.

Wertung:
- Die Auswertung des Turniers ändert sich nicht. Der Doppelstarter ist ein gewöhnlicher Teilnehmer.
- Aufstiegswirkung: Der erreichte Platz zählt für die eigene Startgruppe, auch wenn er in der Doppelstartgruppe keine Platzierung wäre (7.1.4).
- Aufstieg in die höhere Altersgruppe (7.1.12.x): Danach darf das Paar in der eigenen Gruppe in der alten Klasse weiterstarten, im Doppelstart aber **nur noch** in der neuen, höheren Klasse.
  - Beispiel: Kinder C mit Doppelstart Jun I C steigt in Jun I B auf → weiter Kinder C, Doppelstart nur Jun I B.
  - Dafür gelten eigene Punkte- und Platzierungsrücksetzungen.

Meldung:
- Doppelstarter bei Meisterschaften sind von der Meldeschlussregel ausgenommen (C 12.4.1).

Was daraus für die Umsetzung folgt:
- Für die **Auswertung** ist nichts zu tun.
- Gebraucht wird:
  - eine Zulässigkeitsprüfung beim Melden oder Einchecken: Turnierstartgruppe gegen Einstufung des Paares nach Matrix; E-Klasse ausgeschlossen
  - die Weitergabe der eigenen Gruppe und Klasse in Ergebnis und ESV-Export, wichtig für 7.1.4 und für 7.1.10
- Die Matrizen gehören als Daten in die Regeldatei, etwa `doppelstart: [{von, nach[]}]`, je Fassung.

### 4.3 Was der Code heute kann
- `Starter::startbuch` (`modell.h:70`) mit `Startbuchstand::startgruppe` (`modell.h:46`): Die eigene Startgruppe je Turnierart kann aus der Quelle schon vorliegen.
- `src/kern/startbuch.cpp:118-119`: Die Check-in-Kontrolle vergleicht nur die **Klasse** (`KlasseWeichtAb`), nicht die Startgruppe. Einen Doppelstarthinweis gibt es nicht.
- `src/kern/ablaufhinweise.cpp` `sonderstartDoppelmeldungen`: Das betrifft **mittanzende Sieger und Aufsteiger** (F I 6.6), nicht den Doppelstart. Nicht verwechseln.
- `Sonderstart` (`modell.h:78`) kennt nur Keine, MittanzenderSieger, Aufsteiger, keinen Doppelstart.
- `src/esv/ergebnis.cpp:744-753`: Gruppe und Klasse je Starter = die des Turniers. Für Doppelstarter ist das falsch, wenn die ESV die eigene Gruppe erwartet.
- `src/kern/aufstieg.h:24`: Doppelstart (7.1.4) „nicht abgedeckt“. Seit 2027 rechnet die ESV.
- `docs/schnittstelle-esv.md:67`: Die ESV-Aufstiegstabelle hat ein Feld `doppelstart`.
- `regelwerk/dtv-tso-2027.json`: keine Doppelstartmatrix.

### 4.4 Wiederverwendbar oder neu
Wiederverwendbar:
- `Startbuchstand` (eigene Gruppe und Klasse)
- Check-in-Kontrolle als Ort für den Hinweis
- Hinweisrahmen vor dem Start

Neu:
- Matrix 5.3.1/5.3.2 als Daten
- Prüfung „Doppelstart zulässig“ (Gruppe, E-Klasse, Klasse nach 7.1.12)
- Feld „eigene Startgruppe/Startklasse“ je Meldung, falls nicht aus `startbuch` ableitbar; Export in den ESV-Starterfeldern
- Meldeschluss-Ausnahme C 12.4.1 bei Nachmeldungen, nur Hinweis

### 4.5 Offene Fragen
- Zeile Sen I in 5.3.2: Gilt Hgr oder nur Hgr II? Am Original-PDF (S. 54) prüfen. Anhang 6 sagt: nicht Hgr.
- Startet ein Doppelstarter in der Doppelstartgruppe immer in derselben Klasse? Die TSO sagt das nicht ausdrücklich.
- Was erwartet die ESV in `startgruppe`/`startklasse` je Starter: die eigene Einstufung oder die des Turniers? Siehe Kommentar `ergebnis.cpp:744`.
- Liefert die ESV-Startliste die Einstufung des Paares (Startbuch), sodass „Doppelstarter“ automatisch erkannt werden kann?

---

## 5. Kombination (10-Tänze-Turnier), regulär

### 5.1 Fundstellen
- Glossar „Kombinationsturnier = 10-Tänze Turnier“ (Z. 398–400): je Runde fünf Standard- und fünf Lateintänze, zu einem Ergebnis addiert.
- F I 1.8 (Z. 1726–1729): Die Startgruppe in der Kombination richtet sich nach der älteren der beiden Startgruppen (Standard/Latein). Ist diese nicht vorgesehen, die älteste mögliche.
- F I 2.1 (Z. 1731–1745): Klassenpaare Standard/Latein, z. B. Jun I/II C/B, B/C, B/B; Jug B/A, A/B, A/A; U21 bis Sen II A/A, A/S, S/A, S/S. Sen III und IV im Auszug abgeschnitten, laut `docs/regelwerk-quellen.md:91` bis Sen III.
- F I 3.4 (Z. 1831): alle zehn Tänze.
- F I 4.2.2 und 4.2.2.1 (Z. 1976–2010): DM Kombination; Hgr II und U21 „errechnet“ nach 6.8.3.2, sonst „getanzt“ nach 6.8.3.1.
- F I 4.2.1.1.10 (Z. 1968–1972): Start bei der DM Kombination zählt als Rangliste ohne Punkte.
- F I 6.5.1.2 (Z. 2613–2614): **höchstens vier Runden**.
- F I 6.8.3.1/6.8.3.2 (Z. 2783–2795): Ergebnisermittlung.

### 5.2 Regeln
Getanzt (6.8.3.1):
- In jeder Runde werden die Ergebnisse Standard und Latein addiert.
- Aus der Summe ergibt sich die nächste Runde bzw. das Endergebnis.
- Bei gleichen Platzziffern in der Endrunde gilt das Skating.

Errechnet (6.8.3.2):
- aus zwei getrennten Turnieren Standard und Latein
- nur Paare, die in **beiden** gestartet sind
- deren **bereinigte** Plätze addieren, also die Reihenfolge nur unter den Kombinierern
- kleinste Summe gewinnt
- **kein Skating**, Gleichstand = geteilter Platz
- Ein Rechenbeispiel steht nur in Anhang 8 (C-Kombination), siehe Abschnitt 6.

Höchstens vier Runden (6.5.1.2). Alle übrigen F-I-Regeln gelten (Rundentabelle usw.).

Was daraus für die Umsetzung folgt:
- „Getanzt“ ist rechnerisch ein Turnier mit zehn Tänzen:
  - Vorrunden: Kreuzsumme über alle zehn Tänze, gleichwertig zu „Standard-Kreuze + Latein-Kreuze“
  - Endrunde: Summe der zehn Tanzplätze, gleichwertig zu „Standard-Platzsumme + Latein-Platzsumme“
- **Annahme:** Das Skating bei Gleichstand (Regel 10/11) läuft über alle zehn Tänze. Der Wortlaut „bei gleichen Platzziffern wird das Skatingsystem angewendet“ lässt das offen.
- „Errechnet“ ist ein eigenes, einfaches Verfahren ohne Wertungsrichterdaten. Es braucht die beiden Endergebnislisten und die Starter-Zuordnung.

### 5.3 Was der Code heute kann
- `regelwerk/dtv-tso-2027.json` (Turnierart „Kombination“, derzeit bei Z. 261): zehn Tänze, Standard vor Latein. Die Reihenfolge ist eine Annahme (`docs/regelwerk-quellen.md:60`, `:225`).
  - Stütze aus Anhang 8: Die Tanzliste der Basic Kombination steht ebenfalls Standard vor Latein.
- `src/kern/skating.h` (Kopf, `werteEndrunde`): beliebige Tanzzahl, Regel 9–11 über alle Tänze. Damit wird ein 10-Tänze-Turnier heute schon technisch ausgewertet.
- In `src/kern` gibt es **keine** eigene Kombinationslogik. Ob das Ergebnis 6.8.3.1 genau entspricht, ist offen, siehe Annahme oben.
  - `docs/tso-2027-abgleich.md:145`: 6.8.3.2 „fehlt“.
  - `docs/pruefung-regelkern.md:131`: Kombination ist nicht Teil der Prüfung.
- `startklassen` in der Regeldatei: nur Einzelklassen E…S. Die Kombinationsnotation „A/S“ (Standard-Klasse/Latein-Klasse) ist nicht abbildbar.
  - `klasseZulaessig` (`src/kern/regelwerk.h:86`) prüft nur die Startgruppe, nicht die Turnierart.
- Höchstens vier Runden (6.5.1.2) stehen nicht in den Daten. `zwischenrundenHoechstens` (`regelwerk.h`) gilt für alle Turnierarten gleich.
  - `docs/tso-2027-abgleich.md:129`: „nicht geprüft für Kombination“.
- `src/kern/aufstieg.cpp:89` `aufstiegsTurnierart`: nur Standard/Latein. Kombination hat keinen Startbuchbezug (`startbuch.cpp:65` ff.).
- F I 1.8 (Startgruppe = ältere der beiden): keine Prüfung.

### 5.4 Wiederverwendbar oder neu
Wiederverwendbar:
- Kreuzauswertung, Skating und Gesamtergebnis für „getanzt“, sofern die Annahme zum Skating über zehn Tänze bestätigt wird

Neu:
- Regeldaten: Rundenhöchstzahl je Turnierart, z. B. `runden.hoechstensJeTurnierart` oder ein Feld an der Turnierart
- Klassenpaare Standard/Latein je Startgruppe als Daten; Prüfung der Meldung (Klasse Std/Lat des Paares)
- Verfahren „errechnete Kombination“ (6.8.3.2) als eigenes Rechenverfahren mit Verfahrenskennung, siehe Abschnitt 6
- Anzeige und Druck: Zwischensummen Standard und Latein je Runde. Die TSO verlangt „addieren“; ob die Teilsummen ausgewiesen werden müssen, ist offen.

### 5.5 Offene Fragen
- Läuft das Skating bei Gleichstand der Endrunde über alle zehn Tänze (Regel 10/11 auf zehn Tänze)? Oder erst getrennt je Teil und dann addiert? Der Wortlaut legt das Erste nahe, ausdrücklich steht es nicht da.
- Ist die Tanzfolge Standard vor Latein verbindlich? Das ist weiter eine Annahme.
- Müssen Ausdrucke und ESV die Teilsummen Standard/Latein je Runde ausweisen?

---

## 6. Basic Kombination (Pilot, Anhang 8)

### 6.1 Fundstellen
- Anhang 8 „Basic Kombination Turniere (Pilotprojekt)“ (S. 348 f., Z. 16854–16946).
- F I 6.8.3.1/6.8.3.2 (siehe Abschnitt 5).
- C 12 Startmeldungen (Z. 800 ff.).

### 6.2 Regeln
Allgemein:
- Pilot für die D- und C-Klasse
- Ein Enddatum nennt der Anhang **nicht**.

Zwei Varianten:
- **errechnet:**
  - Ergebnis aus einem Latein- und einem Standardturnier der Altersgruppe
  - keine eigene Startmeldung; wer in beiden gemeldet ist, nimmt automatisch teil (C 12 a)
- **getanzt:**
  - eigene Startmeldung, über die ESV oder per E-Mail an den Ausrichter (C 12 b)
  - Ergebnisermittlung nach F I 6.8.3.1

Klassen (F 2, Tabelle; Spaltenzuordnung aus dem Textauszug, plausibel):
- D-Kombination: Klassenpaar Std/Lat nur D/D
- C-Kombination: D/C, C/D, C/C
- Startgruppen: Kinder I bis Senioren III
  - Unter 21 ohne Eintrag
  - Senioren IV und V ohne Eintrag (Zeilen leer bzw. abgeschnitten, Z. 16888–16904)

Tänze (F 3):
- D-Kombination: LW, TG, SF, QU, SB, CC, RU, JV, also **acht Tänze** (ohne WW und PD)
- C-Kombination: alle zehn

Turnierform (F 4):
- nur Landesmeisterschaft und Offenes Turnier
- Turnierrang I. Ordnung

Ergebnis „getanzt“:
- wie 6.8.3.1 (Std + Lat je Runde addieren, Skating in der Endrunde)

Ergebnis „errechnet“, D-Kombination:
- „analog DM Hgr II S-Kombination“, also 6.8.3.2:
  - bereinigte Plätze nur der Kombinierer addieren
  - kein Skating
  - Gleichstand geteilt
- Die Verbindung zu 6.8.3.2 steht nur als Analogie da, nicht als ausdrücklicher Verweis.

Ergebnis „errechnet“, C-Kombination:
- D-Paare sind startberechtigt. Deshalb wird das Ergebnis des D-Turniers **hinter** das Ergebnis des C-Turniers gehängt, je Turnierart getrennt.
- Mittanzende Sieger oder Aufsteiger, die in beiden Turnieren stehen: der bessere Platz zählt, der schlechtere wird gestrichen.
- Beispiel im Anhang (sinngemäß, Standard):
  - C-Std: 1. A, 2. B, 3. C
  - D-Std: 1. B, 2. D, 3. E
  - ergibt: 1. A, 2. B, 3. C, 4. D, 5. E
  - Der D-Sieg von B entfällt, weil sein C-Platz besser ist.
- Danach vermutlich wie D-Kombination: bereinigte Plätze der Kombinierer aus Std- und Lat-Liste addieren. Das steht so nicht ausdrücklich da, nur „wie D-Kombination“.

Solo und Synchro Duo (F III):
- Regeln 1–3 sind analog als „errechnete“ Basic Kombination anwendbar (Z. 16939–16942).

Algorithmus „errechnet“ (zur Umsetzung, Lesart):
1. Je Turnierart (Std, Lat) eine Gesamtliste bilden:
   - D-Kombination: Endergebnis des D-Turniers
   - C-Kombination: Endergebnis des C-Turniers, danach die D-Paare in D-Reihenfolge, Doppelauftritte mit dem schlechteren Platz streichen, fortlaufend neu nummerieren
2. Nur Paare behalten, die in beiden Listen stehen (Kombinierer). In jeder Liste unter ihnen neu rangieren, das sind die bereinigten Plätze.
3. Je Paar die Summe der bereinigten Plätze bilden. Aufsteigend sortieren. Gleiche Summe = geteilter Platz, kein Skating.

### 6.3 Was der Code heute kann
- `regelwerk/dtv-tso-2027.json`: Kombination nur mit zehn Tänzen.
  - `taenzeJeKlasse` (derzeit bei Z. 383) kennt nur Standard-D (ohne WW) und Latein-D (ohne PD).
  - Ein Eintrag „D, Kombination, ohne WW und PD“ fehlt.
  - Prüfung der Tänze gegen das Regelwerk: `tanzabweichung` in `ablaufhinweise.cpp` mit `taenzeFuer` (`regelwerk.h:68`). Ein D-Kombinationsturnier mit acht Tänzen würde heute die Warnung „Tänze weichen vom Regelwerk ab“ auslösen.
- Klassenpaare D/D, D/C, C/D, C/C: nicht abbildbar (siehe 5.3).
- Turnierform LM/OT als einzige zulässige Form für Basic Kombination: keine Regel je Turnierart in den Daten.
- „Errechnet“ (6.8.3.2): umgesetzt am 2026-12-27, siehe 6.6. Die D-Kombination entsteht damit aus zwei D-Turnieren.
- Das Anhängen der D-Liste für die C-Kombination fehlt weiter.
- „Getanzt“ mit acht Tänzen: Kreuz- und Skatingauswertung funktionieren für jede Tanzzahl.

### 6.4 Wiederverwendbar oder neu
Wiederverwendbar:
- „getanzt“ wie Abschnitt 5 (zehn bzw. acht Tänze)
- `Platzbereich` und Gesamtergebnislisten der Ursprungsturniere als Eingabe für „errechnet“

Neu:
- Regeldaten:
  - Turnierart „Basic Kombination D/C“ oder Kombination mit `taenzeJeKlasse`-Eintrag für D
  - zulässige Klassenpaare
  - zulässige Turnierformen LM/OT
  - Kennzeichen Pilot
- Verfahren „errechnete Kombination“ mit Variante „Liste der niedrigeren Klasse anhängen, besseren Platz behalten“
- Verknüpfung „dieses virtuelle Turnier wird aus Turnier X (Std) und Y (Lat), ggf. mit D-Turnieren X′/Y′, errechnet“
- Druck und HTML des virtuellen Ergebnisses
- ESV-Behandlung offen

### 6.5 Offene Fragen
- C-Kombination „errechnet“: Ist nach dem Anhängen wirklich 6.8.3.2 (bereinigte Plätze addieren) gemeint? Der Anhang sagt nur „wie D-Kombination“.
- Wer zählt als „mittanzender Sieger oder Aufsteiger“ in der D/C-Liste? Nur Paare mit Sonderstart-Meldung oder jedes Paar, das in beiden Turnieren steht?
- Wird ein „errechnetes“ Ergebnis an die ESV gemeldet, und wenn ja, wie? Ohne eigene Meldung gibt es keine Turnier-ID.
- Gilt die Basic Kombination für Senioren IV/V? Die Tabelle ist im Auszug leer bzw. abgeschnitten, am PDF prüfen.
- Laufzeit des Pilots: Der Anhang nennt kein Enddatum. Die Regeldatei sollte das Pilot-Kennzeichen tragen.
- Startgruppe der Kombination nach F I 1.8 (ältere der beiden): Gilt das auch für die Basic Kombination, wenn sich Std- und Lat-Gruppe eines Paares unterscheiden?

### 6.6 Errechnete Kombination nach 6.8.3.2 (umgesetzt am 2026-12-27)

Regel: F I 4.2.2 (DM Unter 21 und DM Hauptgruppe II S), 6.8.3.2, SK-Beschluss 95 (gültig ab 01.01.2026).

Umsetzung:
- Rechnung und Verknüpfung in `src/kern/errechnetekombination.*`. Gespeichert wird nur, welches Standard- und welches Lateinturnier zusammengehören (`errechneteKombinationen` in der Veranstaltungsdatei), nie das Ergebnis. Eine Korrektur wirkt deshalb sofort; ist eines der beiden Turniere wieder geöffnet, gibt es bis zum Abschluss kein Ergebnis.
- Bedienung: Menü „Turnier → Errechnete Kombination …“ oder Knopf auf der Seite „Turniere“. Vorgeschlagen werden Paarungen mit gleicher Wettbewerbsart, Turnierform, Startgruppe und Startklasse, die Meisterschaften nach 4.2.2 zuerst (Regeldatei, `regeln.errechneteKombination`).
- Ausgabe: Liste „Errechnete Kombination“, Siegerehrungsliste, Urkunden, Seite `kombination-<id>.html` im HTML-Export.
- Prüfung: Rechenbeispiel des Beschlusses 95 in `tests/tst_errechnetekombination.cpp`.

Annahmen (Beschluss und TSO sagen dazu nichts):
- **Geteilte Plätze in einem Ausgangsturnier** bleiben unter den Kombinierern geteilt und gehen mit dem Mittelwert in die Summe ein (2.–3. zählt 2,5). Vorbild: G I 20.2 und Skatingregel 7. Teilt ein Kombinierer nur mit einem Nicht-Kombinierer, hat er bereinigt einen eigenen Platz.
- **Disqualifizierte** eines der beiden Turniere zählen nicht als Kombinierer, die übrigen rücken auf (C 19.1: „als hätte es nicht am Turnier teilgenommen“). Dasselbe gilt für Paare, die nicht angetreten sind.
- **Aufgabe oder Verletzung während des Turniers:** Das Paar ist gestartet und zählt mit seinem erreichten Platz.
- **Dasselbe Paar** ist derselbe Eintrag der Starterliste, sonst gleiche Paar-ID der ESV, sonst gleiche DTV-ID beider Personen. Die Startnummer spielt keine Rolle.
- **Andere Standard-/Lateinpaarungen** (z. B. zwei D-Turniere, 6.2) sind erlaubt. Bei einer DM, die 4.2.2 nicht nennt, und bei verschiedenen Startgruppen oder Klassen steht ein Hinweis dabei.
- **ESV:** Die errechnete Kombination hat keine Turnier-ID und keine eigene Meldung. Das Programm erzeugt dafür keine Ergebnisdatei (offene Frage in 6.5).
- **TSO 2026:** Gerechnet wird genauso. In der Regeldatei 2026 fehlt der Block, der die Meisterschaften nennt; die Hinweise zu 4.2.2 gibt es dort nicht.

Für die C-Kombination (6.2) fehlt die Vorstufe „D-Liste anhängen, besseren Platz behalten“. `rechneKombination` nimmt fertige Ranglisten entgegen, die Vorstufe kann davor gesetzt werden.

---

## 7. Rollstuhltanz

- Suche im TSO-Text nach „Rollstuhl“: **kein Treffer**.
- Suche nach „DBS“:
  - Z. 11492: „Dried Blood Spot (DBS)“, Anti-Doping
  - Z. 15384: NADA-Kommentar, der Deutsche Behindertensportverband nimmt die Aufgaben des Nationalen Paralympischen Komitees in der Anti-Doping-Arbeit wahr
- Suche nach „Para“: nur Anti-Doping-Code bzw. NADA-Text („Paralympisch“, Z. 13775, 13803, 14775).
- Weitere Suche nach „Behinderten“: nur der genannte DBS-Kommentar.
- **Befund: Die DTV-TSO 2027 enthält keine Regeln zum Rollstuhltanz.** Keine Wettbewerbsart, keine Startklassen, keine Wertung.
- Die maßgebliche Rollstuhltanz-Ordnung des DBS liegt nicht vor. Ohne sie lässt sich keine Regel ableiten. Hier wird nichts angenommen.
- Code: kein Bezug zum Rollstuhltanz gefunden.
- Offene Frage: Soll Rollstuhltanz überhaupt unterstützt werden? Wenn ja, wird die DBS-Ordnung als Quelle gebraucht. Daraus ergäben sich vermutlich eigene Wettbewerbsarten (z. B. Kombi- oder Duo-Klassen). Das ist ausdrücklich nicht aus der TSO belegt.

---

## 8. Querschnitt: was das Datenmodell und die Regeldatei brauchen

Je Meldung:
- eigene Einstufung (Startgruppe, Startklasse) und Herkunft, für Doppelstart und kombinierte Turniere
- Kennzeichen „Aufstiegswertung ja/nein“ und Grund (ausländisch, DVET, Breitensport-ID)

Am Turnier:
- Verknüpfung „kombiniert mit“, für kombinierte Turniere
- Verknüpfung „errechnet aus“, für die errechnete (Basic) Kombination

In der Regeldatei (je Fassung, mit Gültigkeit):
- Doppelstartmatrix
- Klassenpaare der Kombination
- Rundenhöchstzahl je Turnierart
- Tänze je Klasse auch für Kombination
- zulässige Turnierformen je Turnierart
- Equality-Zulassung (befristet)
- BSW-Regelblock

Neue Rechenverfahren (Code, über Kennung gewählt):
- Ziffernwertung (BSW und Mannschaft)
- errechnete Kombination (6.8.3.2, mit Variante C-Kombination)
- Teilergebnis je Ursprungsturnier (7.1.10)

Gefundene Fehlverweise in der Quelle:
- Pilot Equality „E 6.14“ → richtig E 6.1
- F I 6.1.1/6.1.2 „7.1.7“ → richtig 7.1.10
- Im Code (`aufstieg.h:24`) und in `docs/regelwerk-quellen.md:141` steht ebenfalls noch „7.1.7“.

"""Das Großturnier: eine erfundene Veranstaltung in der Größe von danceComp und Dance Sport Festival.

Aufbau und Quellen: docs/grossturnier-szenario.md. Gleiche Eingabe, gleiche Veranstaltung: kein Zufall aus der Uhr.

Zum Öffnen im Programm:  python3 tests/behave/grossturnier/szenario.py grossturnier.json
"""
import json
import os
import random
import sys

STD = ["Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"]
LAT = ["Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"]
OHNE = {"Standard": "Wiener Walzer", "Latein": "Paso Doble"}  # tanzt die D-Klasse nicht (TSO F I 3.2)
TAGE = ["2027-07-02", "2027-07-03", "2027-07-04"]
SAELE = {"G": 1, "M": 2, "O": 3}  # Großer, Mittlerer, Oberer Saal
KUERZEL = {"Hgr": "Hauptgruppe", "Hgr2": "Hauptgruppe II", "Sen1": "Senioren I", "Sen2": "Senioren II", "Sen3": "Senioren III", "Sen4": "Senioren IV"}
GROSS = "World Open Latein"          # das Turnier mit mehr als 190 Paaren
GROSS_PAARE = 194

# Saal, Beginn, Turnier, Starter. Folge und Uhrzeiten nach dem Muster eines veröffentlichten Zeitplans, Starterzahlen erfunden.
# „WO“ World Open, „O“ WDSF Open, „F“ WDSF Open Solo weiblich; sonst DTV: Startgruppe Klasse, „Solo“ davor für Einzelstarter.
PLAN = [
    """G 09:30 O Senior III Standard 58 | G 11:30 O Under 21 Standard 31 | G 14:00 O Senior I Latein 26 | G 16:30 Hgr2 S Standard 9
       G 17:30 O Under 21 Latein 48 | G 19:30 O Senior II Latein 19
       M 10:15 Hgr B Standard 14 | M 11:00 Hgr D Standard 15 | M 11:45 Hgr A Latein 13 | M 13:15 F Youth Latein 34 | M 16:45 Hgr B Latein 18
       M 17:30 Hgr D Latein 21 | M 18:30 Hgr2 A Latein 8 | M 19:00 Hgr2 B Standard 9
       O 10:30 Solo Hgr D Standard 7 | O 11:00 Solo Hgr C Standard 6 | O 11:30 Hgr2 A Standard 10 | O 12:15 Sen2 A Latein 6 | O 13:00 Sen3 B Standard 14
       O 13:45 Hgr2 C Standard 9 | O 16:00 Sen4 A Standard 16 | O 16:30 Sen2 A Standard 17 | O 17:20 Sen2 D Latein 6 | O 18:15 Sen3 A Standard 20
       O 19:00 Hgr2 C Latein 7 | O 19:30 Hgr2 S Latein 6""",
    """G 09:00 O Youth Latein 44 | G 12:30 O Junior II Standard 27 | G 13:00 WO Adult Latein 194 | G 15:00 O Senior II Standard 62
       M 08:45 Hgr C Standard 16 | M 09:20 Sen2 C Standard 11 | M 09:50 Hgr2 A Standard 11 | M 12:30 Hgr B Standard 17 | M 13:50 Hgr A Standard 15
       M 18:45 Hgr2 C Standard 8 | M 19:30 Sen1 A Standard 13 | M 20:50 Hgr2 B Standard 8 | M 21:30 Sen2 A Standard 15
       O 09:15 Hgr2 B Latein 9 | O 09:40 Hgr2 D Standard 8 | O 11:00 Sen3 B Latein 6 | O 12:20 F Adult Latein 29 | O 12:40 Sen1 C Latein 7
       O 13:40 Hgr2 D Latein 9 | O 14:00 Sen1 B Latein 8 | O 15:10 Hgr C Latein 24 | O 15:50 Solo Hgr B Latein 9 | O 19:30 Sen1 A Latein 7
       O 19:50 Sen2 D Standard 8 | O 20:50 Solo Hgr A Latein 7 | O 21:15 Sen3 D Standard 7""",
    """G 09:00 O Junior II Latein 33 | G 09:25 O Youth Standard 29 | G 10:55 O Senior IV Standard 47 | G 16:00 O Senior I Standard 41 | G 18:00 WO Adult Standard 88
       M 09:00 Hgr C Latein 23 | M 09:40 Hgr2 A Latein 9 | M 12:00 Hgr B Latein 19 | M 13:00 Hgr2 C Latein 8 | M 16:30 Hgr A Latein 14 | M 17:45 Hgr2 B Latein 8
       O 09:00 Hgr D Latein 22 | O 09:30 Sen2 C Latein 6 | O 10:45 Sen3 C Standard 12 | O 12:15 Sen3 A Latein 6 | O 12:25 Hgr D Standard 14 | O 13:10 Sen2 B Latein 6
       O 13:40 Sen1 C Standard 9 | O 14:50 Sen1 B Standard 10 | O 15:30 Hgr2 D Standard 7 | O 17:00 Hgr2 B Standard 9 | O 17:50 Hgr2 D Latein 8 | O 18:10 Solo Sen1 A Standard 6"""]

VOR_M = ["Lukas", "Jonas", "Felix", "David", "Tim", "Paul", "Niklas", "Erik", "Jan", "Ben", "Matteo", "Jakub", "Hugo", "Pablo", "Daan", "Tomáš", "Mads", "Bence", "Luka"]
VOR_W = ["Mia", "Lea", "Sophie", "Emma", "Hannah", "Clara", "Ida", "Nora", "Marie", "Lotta", "Giulia", "Zofia", "Camille", "Lucía", "Sanne", "Tereza", "Freja"]
NACH = ["Berger", "Keller", "Sommer", "Winter", "Roth", "Müller-Lüdenscheidt", "Seidel", "Wolff", "Pohl", "Vogt", "Kraus", "Engel", "Fuchs", "Busch", "Kühl", "Groß", "Falk",
        "Jansen", "Krämer", "Bellini", "Kowalczyk", "Marchand", "Navarro", "de Wit", "Novotný", "Holm", "Szabó", "Kovačič", "Ærø", "Iñíguez de la Fuente"]
NATIONEN = ["GER", "ITA", "POL", "FRA", "ESP", "NED", "CZE", "DEN", "AUT", "LTU", "HUN", "SLO", "BEL", "SUI"]
LTV = ["TNW", "TBW", "Nds", "HH", "Bay", "Hes"]


def _zerlege(eintrag, tag):
    saal, beginn, *rest = eintrag.split()
    n, art, zahl = int(rest[-1]), rest[-2], None
    wdsf = rest[0] in ("O", "WO", "F")
    solo = rest[0] in ("Solo", "F")
    if wdsf:
        gruppe, klasse = " ".join(rest[1:-2]), ""
        if solo:
            wettbewerb = "SoloWeiblich"
        else:
            wettbewerb = "Einzel"
        form = "WDSF World Open" if rest[0] == "WO" else "WDSF Open"
        titel = "%s%s %s %s" % ("World Open " if rest[0] == "WO" else "Open ", "Solo Female" if solo else "", gruppe, art)
    else:
        gruppe, klasse = KUERZEL[rest[-4]], rest[-3]
        wettbewerb, form = "SoloStdLat" if solo else "Einzel", "OT"
        titel = "%s%s %s %s" % ("Solo " if solo else "", gruppe, klasse, art)
    taenze = [t for t in (STD if art == "Standard" else LAT) if not (klasse == "D" and t == OHNE[art])]
    return {"tag": tag, "saal": saal, "beginn": beginn, "wdsf": wdsf, "solo": solo, "gruppe": gruppe, "klasse": klasse, "art": art, "starter": n,
            "wettbewerb": wettbewerb, "form": form, "titel": " ".join(titel.split()), "taenze": taenze}


def plan():
    return [_zerlege(e.strip(), tag) for tag, text in enumerate(PLAN) for zeile in text.splitlines() for e in zeile.split("|")]


def _starter(i, z, z_plan):
    """Ein Paar oder eine Solistin; Namen aus Listen, die Nummer dahinter macht sie eindeutig."""
    def person(vornamen, k):
        p = {"vorname": z.choice(vornamen), "nachname": z.choice(NACH)}
        p["wdsfId" if z_plan["wdsf"] else "dtvId"] = str(10000001 + 2 * i + k) if z_plan["wdsf"] else "DE2%08d" % (2 * i + 1 + k)
        return p
    nation = z.choice(NATIONEN) if z_plan["wdsf"] and z.random() < 0.6 else "GER"
    s = {"id": i + 1, "art": "einzel" if z_plan["solo"] else "paar", "partner": person(VOR_W if z_plan["solo"] else VOR_M, 0), "globaleNummer": i + 1,
         "club": {"name": "TSC Erfunden %d" % z.randint(1, 160), "ltv": z.choice(LTV) if nation == "GER" else "", "nation": nation}}
    if not z_plan["solo"]:
        s["partnerin"] = person(VOR_W, 1)
    return s


def grossturnier(nur=None, titel="Test: Großturnier Musterstadt"):
    """Die ganze Veranstaltung; `nur` nimmt einzelne Turniere heraus (Teil des Titels), mit denselben Startern."""
    z = random.Random(20270702)
    starter, becken, turniere = [], {}, []
    richter = [{"id": i + 1, "name": "%s %s" % (z.choice(VOR_M + VOR_W), z.choice(NACH)), "kennung": chr(65 + i) if i < 26 else "A" + chr(39 + i),
                "club": {"name": "" if i < 26 else "TC Richter %d" % i, "nation": NATIONEN[i % 14] if i < 26 else "GER"},
                **({"wdsfId": str(10090001 + i)} if i < 26 else {"verbandsId": "DE1%08d" % i})} for i in range(47)]
    # Die WDSF lässt nur zwei- und dreistellige Startnummern zu (Rule D.4.5): Ihre Starter bekommen die kleinen.
    folge = sorted(range(len(plan())), key=lambda i: (not plan()[i]["wdsf"], i))
    for i in folge:
        p = plan()[i]
        topf = becken.setdefault((p["wdsf"], p["solo"], p["gruppe"], p["klasse"]), {})
        # Wer an einem anderen Tag in derselben Gruppe tanzt, startet zur Hälfte noch einmal.
        frei = [s for s, tage in topf.items() if p["tag"] not in tage]
        z.shuffle(frei)
        feld = frei[:p["starter"] // 2]
        while len(feld) < p["starter"]:
            starter.append(_starter(len(starter), z, p))
            feld.append(len(starter))
        for s in feld:
            topf.setdefault(s, set()).add(p["tag"])
        zahl = (10 if p["form"] == "WDSF World Open" else 7) if p["wdsf"] else 5
        # Je Saal ein eigenes Gericht: die WDSF aus den ersten 26, der DTV aus den übrigen 21.
        ab = {"G": 0, "M": 10, "O": 17}[p["saal"]] if p["wdsf"] else {"G": 26, "M": 33, "O": 40}[p["saal"]]
        r = [ab + (i + k) % (10 if ab == 0 else 7) + 1 for k in range(zahl)]
        turniere.append({"id": i + 1, "titel": p["titel"], "wettbewerbsart": p["wettbewerb"], "turnierform": p["form"], "startgruppe": p["gruppe"],
                         "startklasse": p["klasse"], "turnierart": p["art"], "taenze": p["taenze"], "datum": TAGE[p["tag"]], "uhrzeit": p["beginn"],
                         "turnierNummer": str((91000 if p["wdsf"] else 52000) + i), "zulassung": "WDSF" if p["wdsf"] else "offen", "flaeche": SAELE[p["saal"]],
                         "meldungen": [{"starter": s, "startnummer": s, "status": "regulaer", "anwesenheit": "offen"} for s in sorted(feld)],
                         "wertungsrichter": sorted(r), "runden": [],
                         "rollen": {"turnierleiter": SAELE[p["saal"]], "beisitzer": [3 + SAELE[p["saal"]]], "protokoll": 6 + SAELE[p["saal"]],
                                    **({"chairman": 10 if p["saal"] == "G" else 11} if p["wdsf"] else {})}})
    turniere.sort(key=lambda t: t["id"])
    if nur:
        turniere = [t for t in turniere if any(n in t["titel"] for n in nur)]
        dabei = {m["starter"] for t in turniere for m in t["meldungen"]}
        starter = [s for s in starter if s["id"] in dabei]
    aemter = ["Turnierleiter"] * 3 + ["Beisitzer"] * 3 + ["Protokoll"] * 3 + ["Chairman"] * 2
    return {"format": 3, "titel": titel, "ort": "Musterstadt", "datumVon": TAGE[0], "datumBis": TAGE[-1], "starter": starter, "wertungsrichter": richter,
            "startnummernModus": "einheitlich", "regelwerk": {"tso": "2027", "wdsf": "2027"},
            "funktionaere": [{"id": i + 1, "funktion": f, "name": "%s %s" % (f, "ABCDEFGHIJK"[i]), "club": {"nation": "GER"}} for i, f in enumerate(aemter)],
            "flaechen": [{"id": 1, "kuerzel": "G", "belag": "Parkett", "laenge": 20.5, "breite": 15, "halle": "Großer Saal", "maxPaare": 12},
                         {"id": 2, "kuerzel": "M", "belag": "Parkett", "laenge": 14, "breite": 13, "halle": "Mittlerer Saal", "maxPaare": 8},
                         {"id": 3, "kuerzel": "O", "belag": "Parkett", "laenge": 13, "breite": 12, "halle": "Oberer Saal", "maxPaare": 7}],
            "turniere": turniere}


def umfang(v):
    return {"turniere": len(v["turniere"]), "starter": len(v["starter"]), "paare": sum(s["art"] == "paar" for s in v["starter"]),
            "starts": sum(len(t["meldungen"]) for t in v["turniere"]), "groesstes": max(len(t["meldungen"]) for t in v["turniere"])}


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("Aufruf: szenario.py ZIELDATEI.json")
    if os.path.exists(sys.argv[1]):
        sys.exit("%s gibt es schon." % sys.argv[1])
    v = grossturnier()
    with open(sys.argv[1], "w", encoding="utf-8") as datei:
        json.dump(v, datei, ensure_ascii=False, indent=1)
    print("%(turniere)d Turniere, %(starter)d Starter (%(paare)d Paare), %(starts)d Starts, größtes Feld %(groesstes)d" % umfang(v))

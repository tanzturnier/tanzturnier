"""Bestand der nachgebauten WDSF passend zu modell.veranstaltung(wdsf=True): Teilnehmer, Offizielle, Weltrangliste."""


def wettbewerb(v):
    return int(v["turniere"][0]["wdsfNummer"])


def teilnehmer(v):
    """Die Paare des Turniers, wie sie vor dem Turnier bei der WDSF stehen."""
    liste = []
    starter = {s["id"]: s for s in v["starter"]}
    for m in v["turniere"][0]["meldungen"]:
        s = starter[m["starter"]]
        liste.append({"id": m["wdsfTeilnehmer"], "competitionId": wettbewerb(v), "art": "couple", "number": m["startnummer"],
                      "coupleId": s["wdsfKennung"], "status": "Present", "country": s["club"]["nation"],
                      "name": "%s, %s - %s, %s" % (s["partner"]["nachname"], s["partner"]["vorname"], s["partnerin"]["nachname"], s["partnerin"]["vorname"]),
                      "athletes": [{"name": p["vorname"], "surname": p["nachname"], "min": int(p["wdsfId"]), "country": s["club"]["nation"]}
                                   for p in (s["partner"], s["partnerin"])]})
    return liste


def offizielle(v):
    """Die Wertungsrichter mit den Buchstaben, die der WDSF gemeldet sind."""
    return [{"id": 9001 + i, "competitionId": wettbewerb(v), "task": "Adjudicator", "letter": w["kennung"], "name": w["name"],
             "country": w["club"]["nation"], "min": int(w["wdsfId"])} for i, w in enumerate(v["wertungsrichter"])]


def rangliste(v, plaetze):
    """Weltrangliste: Startnummer → Platz."""
    starter = {s["id"]: s for s in v["starter"]}
    nach = {m["startnummer"]: starter[m["starter"]] for m in v["turniere"][0]["meldungen"]}
    return [{"name": nach[nr]["partner"]["nachname"], "country": nach[nr]["club"]["nation"], "rank": platz, "points": 5000 - platz,
             "id": nach[nr]["wdsfKennung"], "manMin": int(nach[nr]["partner"]["wdsfId"]), "womanMin": int(nach[nr]["partnerin"]["wdsfId"])}
            for nr, platz in sorted(plaetze.items(), key=lambda x: x[1])]

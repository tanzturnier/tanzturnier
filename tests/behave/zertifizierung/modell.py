"""Erfundene Veranstaltungen im Dateiformat des Programms und das Fahren eines Turniers durch seinen Ablauf."""

DTV_TAENZE = ["Langsamer Walzer", "Tango", "Quickstep"]
WDSF_TAENZE = ["Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"]
VORNAMEN = ["Max", "Paul", "Nils", "Ole", "Jan", "Tom", "Udo", "Kai", "Lars", "Finn"]
VORNAMEN2 = ["Erika", "Tina", "Ida", "Eva", "Lea", "Pia", "Ute", "Kim", "Mia", "Fee", "Ria", "Ava", "Gil"]
NATIONEN = ["GER", "AUT", "ITA", "POL", "FRA"]


def paar(i, wdsf):
    p = {"vorname": VORNAMEN[i % 10], "nachname": "Muster%d" % (i + 1)}
    q = {"vorname": VORNAMEN2[i % 10], "nachname": "Beispiel%d" % (i + 1)}
    if wdsf:
        p["wdsfId"], q["wdsfId"] = str(10000001 + 2 * i), str(10000002 + 2 * i)
    else:
        p["dtvId"], q["dtvId"] = "DE2%08d" % (2 * i + 1), "DE2%08d" % (2 * i + 2)
    s = {"id": i + 1, "art": "paar", "partner": p, "partnerin": q,
         "club": {"name": "TSC Erfunden %d" % (i % 3 + 1), "ltv": "TBW", "nation": NATIONEN[i % 5]}}
    if wdsf:
        s["wdsfKennung"] = "rls-%d" % (i + 1)
    return s


def veranstaltung(paare=8, richter=5, wdsf=False, titel=None, **turnier):
    """Eine Veranstaltung mit einem Turnier; Startnummern ab 11, Wertungsrichter A, B, C …"""
    t = {"id": 7, "titel": titel or ("Adult Latein" if wdsf else "Hgr. D Standard"), "wettbewerbsart": "Einzel",
         "turnierform": "WDSF Open" if wdsf else "OT", "startgruppe": "Adult" if wdsf else "Hgr", "startklasse": "" if wdsf else "D",
         "turnierart": "Latein" if wdsf else "Standard", "taenze": WDSF_TAENZE if wdsf else DTV_TAENZE, "datum": "2027-03-13",
         "uhrzeit": "14:00", "turnierNummer": "" if wdsf else "9001", "zulassung": "WDSF" if wdsf else "DTV",
         "meldungen": [{"starter": i + 1, "startnummer": 11 + i, "status": "regulaer", "anwesenheit": "offen"} for i in range(paare)],
         "wertungsrichter": list(range(1, richter + 1)), "rollen": {"turnierleiter": 1, "beisitzer": [2], "protokoll": 3, "chairman": 4},
         "runden": []}
    if wdsf:
        t["wdsfNummer"] = "4711"
        t["wdsfZuordnung"] = {"wettbewerb": 4711, "offizielle": [{"id": 9001 + i, "wertungsrichter": i + 1} for i in range(richter)]}
        for i, m in enumerate(t["meldungen"]):
            m["wdsfTeilnehmer"] = 501 + i
    t.update(turnier)
    return {"format": 3, "titel": "WDSF Open Musterstadt" if wdsf else "Frühjahrsturnier Musterstadt", "ort": "Musterstadt",
            "datumVon": "2027-03-13", "datumBis": "2027-03-13", "starter": [paar(i, wdsf) for i in range(paare)],
            "wertungsrichter": [{"id": i + 1, "kennung": chr(65 + i), "name": "%s Wertung" % VORNAMEN2[i],
                                 "club": {"name": "TC Richter %d" % (i + 1), "nation": NATIONEN[i % 5]},
                                 "verbandsId": "DE1%08d" % (i + 1), **({"wdsfId": str(10090001 + i)} if wdsf else {})} for i in range(richter)],
            "funktionaere": [{"id": 1, "funktion": "Turnierleiter", "name": "Theo Leitung", "club": {"nation": "GER"}},
                             {"id": 2, "funktion": "Beisitzer", "name": "Britta Beisitz", "club": {"nation": "GER"}},
                             {"id": 3, "funktion": "Protokoll", "name": "Petra Protokoll", "club": {"nation": "GER"}},
                             {"id": 4, "funktion": "Chairman", "name": "Carl Vorsitz", "club": {"nation": "AUT"},
                              **({"wdsfId": "10090104"} if wdsf else {})}],
            "turniere": [t]}


def nummern(v, turnier=0, runde=-1):
    return v["turniere"][turnier]["runden"][runde]["startnummern"]


def _fertig(t, r):
    """Alle Wertungsrichterzettel gelten als eingegeben."""
    r["zettelstandBekannt"] = True
    r["erfassteZettel"] = list(r.get("wertungsrichter") or t["wertungsrichter"])


def taenze(t, r):
    return r.get("taenze") or t["taenze"]


def ajs24werte(t, r, folge):
    """AJS 24: Der Erste der `folge` bekommt überall 8,9 Punkte, jeder weitere 0,1 weniger."""
    a = r["ajs"]
    a["kriterien"] = a.get("kriterien") or 2
    a["wertungen"] = [[d, nr, wr, *[890 - 10 * folge.index(nr)] * (4 if art == "solo" else a["kriterien"])]
                      for d, art in enumerate(a["tanzarten"]) for nr in r["startnummern"] for wr in t["wertungsrichter"]]
    _fertig(t, r)


def solotaenze(t, r):
    """Tänze der Endrunde, die einzeln getanzt werden, mit ihrer Stelle in der Runde."""
    arten = r["ajs"]["tanzarten"] if r.get("verfahren") == "ajs" else []
    return [(i, name) for i, name in enumerate(taenze(t, r))
            if r["art"] == "endrunde" and (name in r.get("solotaenze", []) or arten[i:i + 1] == ["solo"])]


def ajswerte(t, r, folge=None):
    """Absolute Wertung: Der Erste der `folge` bekommt überall 9,00 Punkte, jeder weitere 0,25 weniger."""
    folge = folge or sorted(r["startnummern"])
    if r["ajs"]["regeln"]["fassung"] == "24":
        return ajs24werte(t, r, folge)
    r["ajs"]["toleranz"] = r["ajs"]["toleranz"] or 100  # beim Super Grand Prix legt sie die Chairperson fest
    r["ajs"]["wertungen"] = [[d, nr, wr, 900 - 25 * folge.index(nr), *([900 - 25 * folge.index(nr)] if art == "solo" else [])]
                             for d, art in enumerate(r["ajs"]["tanzarten"]) for nr in r["startnummern"] for wr in t["wertungsrichter"]]
    _fertig(t, r)


def kreuze(t, r, weiter):
    """Jeder Wertungsrichter kreuzt genau `weiter` Paare an, eindeutig die mit den kleinsten Startnummern."""
    if r.get("verfahren") == "ajs":
        return ajswerte(t, r)
    wr = len(r.get("wertungsrichter") or t["wertungsrichter"])
    vorn = sorted(r["startnummern"])[:weiter]
    r["wertungen"] = [[[1 if nr in vorn else 0] * wr for nr in r["startnummern"]] for _ in taenze(t, r)]
    r["zuQualifizieren"] = weiter
    _fertig(t, r)


def plaetze(t, r, folge=None):
    """Endrunde: alle Wertungsrichter gleich; `folge` nennt die Startnummern vom Ersten zum Letzten."""
    if r.get("verfahren") == "ajs":
        return ajswerte(t, r, folge)
    wr = len(r.get("wertungsrichter") or t["wertungsrichter"])
    folge = folge or sorted(r["startnummern"])
    r["wertungen"] = [[[folge.index(nr) + 1] * wr for nr in r["startnummern"]] for _ in taenze(t, r)]
    _fertig(t, r)


class Fahrt:
    """Führt ein Turnier über dieselben Schritte wie der Turnierleiter; Wertungen kommen wie vom Papierzettel."""

    def __init__(self, programm, turnier=0):
        self.p, self.t = programm, turnier

    def weiter(self):
        a = self.p.tu("weiter", turnier=self.t)
        assert a["ok"], "„Weiter“ geht nicht (%s, Runde %d): %s %s %s" % (a["schritt"], a["runde"], a["gesperrt"], a["hinweise"], self.p.fragen)
        return a

    def beginne(self):
        """Bis zur Auslosung der ersten Runde."""
        self.p.tu("antworten", vorgabe=True)
        self.weiter()
        self.p.tu("alleAnwesend", turnier=self.t)
        self.weiter()
        return self

    def zur_wertung(self, gruppen=1, startwert=4):
        a = self.p.tu("ablauf", turnier=self.t)
        r = self.runde()
        if r["art"] != "endrunde" or (not r.get("einzelvortrag") and solotaenze(self.p.stand()["turniere"][self.t], r)):
            self.p.tu("lose", turnier=self.t, gruppen=gruppen, startwert=startwert)
        self.weiter()
        return a

    def runde(self):
        t = self.p.stand()["turniere"][self.t]
        return t["runden"][t["ablauf"]["runde"]]

    def trage_ein(self, tue):
        def alles(v):
            t = v["turniere"][self.t]
            tue(t, t["runden"][t["ablauf"]["runde"]])
        self.p.aendere(alles)

    def werte_kreuze(self, weiter):
        self.trage_ein(lambda t, r: kreuze(t, r, weiter))

    def werte_plaetze(self, folge=None):
        self.trage_ein(lambda t, r: plaetze(t, r, folge))

    def naechste_runde(self, paare):
        """Aus der fertig gewerteten Kreuzrunde in die Auslosung der nächsten."""
        ajs = self.runde().get("verfahren") == "ajs"
        self.weiter()
        if ajs:  # die absolute Wertung entscheidet das schon in ihrem Ergebnis
            return
        self.p.tu("schnitt", turnier=self.t, paare=paare)
        self.weiter()

    def bis_ergebnis(self, folge=None):
        """Endrunde werten, das Endrundenergebnis steht."""
        self.zur_wertung()
        self.werte_plaetze(folge)
        self.weiter()

    def mit_finalen(self, letzte=None):
        """Formationen und JMC: alle Runden samt Kleinem Finale oder Platzierungsrunden bis zum letzten Ergebnis.

        `letzte` wertet statt der Vorgabe die letzte Endrunde.
        """
        for i in range(8):
            r = self.runde()
            auswahl = r["schnappschuss"]["wertung"].endswith("auswahl")
            self.p.tu("lose", turnier=self.t, gruppen=1, startwert=4 + i)
            self.weiter()
            if auswahl:
                self.werte_kreuze(r["zuQualifizieren"])
                self.naechste_runde(r["zuQualifizieren"])
                continue
            ende = min(r["startnummern"]) == min(self.p.stand()["turniere"][self.t]["runden"][0]["startnummern"])
            self.trage_ein(letzte) if ende and letzte else self.werte_plaetze()
            self.weiter()
            if ende:
                return self
            self.weiter()
        raise AssertionError("kein Ende nach acht Runden")

    def ganz(self, endrunde=6, folge=None):
        """Ein ganzes Turnier: Vorrunden, solange nötig, und die Endrunde."""
        self.beginne()
        while self.runde()["art"] != "endrunde":
            self.zur_wertung()
            self.werte_kreuze(endrunde)
            self.naechste_runde(endrunde)
        self.bis_ergebnis(folge)
        return self

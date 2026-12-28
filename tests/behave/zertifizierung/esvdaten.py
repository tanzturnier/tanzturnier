"""Erfundene Daten der nachgebauten ESV für ein Szenario ändern: holen wie ein Client, ändern, zurückstellen."""
import base64
import copy
import json
import urllib.request

from hilfen import ESV, esv
from unterbau import OHNE_PROXY

VERANSTALTUNG = 4711


def hole(context, pfad, name):
    kopf = {"Authorization": "Basic " + base64.b64encode(("%s:%s" % ESV[:2]).encode()).decode(),
            "User-Agent": "Pruefstand/1; Token=" + ESV[2],
            "Accept": "application/vnd.tanzsport.esv.v1.%s.l2+json" % name}
    with OHNE_PROXY.open(urllib.request.Request(esv(context).basis + "/api/v1" + pfad, headers=kopf), timeout=10) as r:
        return json.loads(r.read())


def aendere(context, pfad, name, tue):
    o = hole(context, pfad, name)
    tue(o)
    esv(context).stelle(ersatz={name: o}, leeren=True)


def aendere_startliste(context, tue):
    aendere(context, "/startliste/veranstaltung/%d" % VERANSTALTUNG, "startliste", tue)


def aendere_turniere(context, tue):
    aendere(context, "/turniere/%d" % VERANSTALTUNG, "veranstaltung", tue)


def starter(o, nachname):
    return next(s for s in o["starter"] if any(p["nachname"] == nachname for p in s["personen"]))


def melde_paare(anzahl, *turniere, gruppen=("Hgr",)):
    """Startliste mit `anzahl` Paaren „Muster1“, „Muster2“ …; mit mehreren Turnieren
    und Startgruppen reihum verteilt."""
    def tue(o):
        vorlage = starter(o, "Muster")
        paare = []
        for i in range(anzahl):
            s = copy.deepcopy(vorlage)
            s["id"] = 70100 + i
            for k, person in enumerate(s["personen"]):
                person["id"] = "DE2100%02d%03d" % (k, i)
                person["nachname"] = ("Muster%d" if k == 0 else "Beispiel%d") % (i + 1)
            s["meldungen"] = [dict(s["meldungen"][0], turnierId=turniere[i % len(turniere)], startNr=i + 1)]
            for b in s["startbuch"]:
                b["startgruppe"] = gruppen[i % len(gruppen)]
            paare.append(s)
        o["starter"] = [s for s in o["starter"] if s["team"]] + paare
    return tue


def melde_teams(anzahl, *turniere, vorlage=80001):
    """Startliste mit `anzahl` Teams, Startnummern ab 12; mit mehreren Turnieren reihum verteilt."""
    def tue(o):
        muster = next(s for s in o["starter"] if s["id"] == vorlage)
        teams = []
        for i in range(anzahl):
            s = copy.deepcopy(muster)
            s["id"] = 80100 + i
            s["team"]["name"] = "TSC Erfunden %s" % chr(65 + i)
            for k, person in enumerate(s["personen"]):
                person["id"] = "DE3%02d%06d" % (i, k)
                person["nachname"] = "Team%dAktiver%d" % (i + 1, k)
            s["meldungen"] = [dict(s["meldungen"][0], turnierId=turniere[i % len(turniere)], startNr=12 + i)]
            teams.append(s)
        o["starter"] = teams
    return tue


def melde_solisten(anzahl, *turniere):
    """Startliste mit `anzahl` Solisten, Startnummern ab 12, reihum auf die Turniere verteilt."""
    def tue(o):
        muster = next(s for s in o["starter"] if len(s["personen"]) == 1)
        liste = []
        for i in range(anzahl):
            s = copy.deepcopy(muster)
            s["id"] = 81100 + i
            s["personen"][0].update(id="DE4%08d" % i, nachname="Solist%d" % (i + 1))
            s["meldungen"] = [dict(s["meldungen"][0], turnierId=turniere[i % len(turniere)], startNr=12 + i)]
            liste.append(s)
        o["starter"] = liste
    return tue


def richter():
    """So viele Wertungsrichter, wie das Regelwerk in den Turnieren verlangt: Formation Standard/Latein 6, sonst 5."""
    def tue(o):
        liste = o["wertungsrichter"]
        while len(liste) < 6:
            n = len(liste) + 11
            liste.append(dict(copy.deepcopy(liste[0]), id="DE1000000%d" % n, vorname="Wera", nachname="Wertung%d" % n))
        for t in o["turniere"]:
            t["wertungsrichter"] = [w["id"] for w in liste[:6 if t["wettbewerbsart"] == "FormationStdLat" else 5]]
    return tue

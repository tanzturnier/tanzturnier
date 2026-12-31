"""Schritte des Großturniers. Jeder Rechner ist ein eigener Prozess, das Netz dazwischen lässt sich stören."""
import json
import random
import re
import signal
import statistics
import threading
import time

from behave import given, step, then, when

import modell
import szenario
from hilfen import text
from strecke import Strecke
from unterbau import Netzgeraet

HR = "Hauptrechner"


def hr(context):
    return context.rechner[HR]


def lade(context, v, name=HR):
    """Auf dem Rechner öffnen, wie sie in der Halle liegt: als gespeicherte Datei."""
    with open(context.datei, "w", encoding="utf-8") as d:
        json.dump(v, d, ensure_ascii=False)
    p = context.rechner.get(name) or context.starte(name)
    p.tu("oeffnen", pfad=context.datei)
    context.v = v
    return p


def datei(context):
    with open(context.datei, encoding="utf-8") as d:
        return json.load(d)


def index(context, titel, v=None):
    return next(i for i, t in enumerate((v or hr(context).stand())["turniere"]) if titel in t["titel"])


def meldungen(t):
    return {m["startnummer"]: m for m in t["meldungen"]}


def tag(v, nr):
    return [i for i, t in enumerate(v["turniere"]) if t["datum"] == szenario.TAGE[nr - 1]]


def ein_tag(nr=2):
    """Der zweite Tag mit dem großen Turnier, alle Starter und Wertungsrichter der Veranstaltung."""
    v = szenario.grossturnier()
    v["turniere"] = [v["turniere"][i] for i in tag(v, nr)]
    dabei = {m["starter"] for t in v["turniere"] for m in t["meldungen"]}
    v["starter"] = [s for s in v["starter"] if s["id"] in dabei]
    return v


def bis(pruefe, frist, was):
    """Wartet, bis `pruefe` etwas Wahres liefert; zurück kommt, wie lange es gedauert hat."""
    beginn = time.monotonic()
    while True:
        ist = pruefe()
        if ist:
            return time.monotonic() - beginn
        assert time.monotonic() - beginn < frist, "%s: nach %s s nicht" % (was, frist)
        time.sleep(0.1)


# --- G1 Das große Feld -----------------------------------------------------------------------

@given("das World Open Latein mit 194 gemeldeten Paaren am Hauptrechner")
def s(context):
    v = szenario.grossturnier(nur=["World Open Adult Latein"])
    assert len(v["turniere"][0]["meldungen"]) == szenario.GROSS_PAARE
    lade(context, v)
    context.t = 0
    a = hr(context).tu("weiter", turnier=0)
    assert a["schritt"] != "Prüfung" and a["ok"], a


def lege_erste_runde_an(context, fehlend=()):
    p = hr(context)
    p.tu("alleAnwesend", turnier=context.t)
    for nr in fehlend:
        p.tu("anwesenheit", turnier=context.t, nummer=nr, wert="unentschuldigt")
    a = p.tu("weiter", turnier=context.t)
    assert a["ok"], (a, p.fragen)


@when("{n:d} Paare unentschuldigt fehlen und die erste Runde angelegt wird")
def s(context, n):
    context.fehlend = sorted(meldungen(context.v["turniere"][0]))[5::20][:n]
    assert len(context.fehlend) == n
    lege_erste_runde_an(context, context.fehlend)


@then("tanzen {n:d} Paare die erste Runde")
def s(context, n):
    assert len(modell.nummern(hr(context).stand())) == n


@then("die Fehlenden stehen in keiner Gruppe und auf keinem Wertungsrichterzettel")
def s(context):
    p = hr(context)
    p.tu("lose", turnier=0, gruppen=16, startwert=4)
    r = p.stand()["turniere"][0]["runden"][0]
    blatt = p.tu("druck", liste="wr-zettel", turnier=0, runde=0)
    zettel = {n for z in blatt["zettel"] for n in z["nummern"]}
    gelost = set(re.findall(r"\d+", json.dumps(r["auslosung"]["gruppen"])))
    assert zettel and gelost, (len(zettel), len(gelost))
    for nr in map(str, context.fehlend):
        assert nr not in zettel and nr not in gelost, nr
    assert len(gelost) == 185, len(gelost)


@given("die erste Runde ist in {n:d} Gruppen ausgelost")
def s(context, n):
    lege_erste_runde_an(context)
    p = hr(context)
    assert p.tu("lose", turnier=0, gruppen=n, startwert=4)["ok"], p.fragen
    context.auslosung = p.stand()["turniere"][0]["runden"][0]["auslosung"]


@when("{n:d} Paare nach der Auslosung nicht zu ihrer Gruppe erscheinen")
def s(context, n):
    p = hr(context)
    assert p.tu("weiter", turnier=0)["ok"], p.fragen
    context.fehlend = modell.nummern(p.stand())[3::40][:n]
    for nr in context.fehlend:
        p.tu("ausfall", turnier=0, nummer=nr, abTanz=0, art="NichtAngetreten")


@then("bleiben die Gruppen der anderen Paare, wie sie ausgehängt sind")
def s(context):
    assert hr(context).stand()["turniere"][0]["runden"][0]["auslosung"] == context.auslosung


@then("die {n:d} Paare kommen nicht in die nächste Runde")
def s(context, n):
    p = hr(context)
    assert p.tu("zufall", turnier=0, startwert=7, bisEndrunde=True)["ok"], p.fragen
    zweite = p.stand()["turniere"][0]["runden"][1]["startnummern"]
    assert zweite and not set(context.fehlend) & set(zweite), context.fehlend


@when("das Turnier im Testmodus bis zur Endrunde durchläuft")
def s(context):
    beginn = time.monotonic()
    a = hr(context).tu("zufall", turnier=0, startwert=7, bisEndrunde=True)
    assert a["ok"], (a, hr(context).fragen)
    context.messwerte.append(("World Open mit 194 Paaren bis zur Endrunde", "%.1f s" % (time.monotonic() - beginn)))


@then("werden die Felder von Runde zu Runde kleiner und die Endrunde hat höchstens {n:d} Paare")
def s(context, n):
    felder = [len(r["startnummern"]) for r in hr(context).stand()["turniere"][0]["runden"]]
    context.messwerte.append(("Rundenfolge", "-".join(map(str, felder))))
    assert felder[0] == szenario.GROSS_PAARE and felder == sorted(set(felder), reverse=True) and 2 <= felder[-1] <= n, felder


def streiche(context, tanz):
    p = hr(context)
    a = p.tu("tanzWeglassen", turnier=0, tanz=tanz)
    assert a["bestaetigbar"] and a["vorgeschlagen"], (a, p.fragen)
    context.chair = a["vorgeschlagen"]  # die benannte Chairperson, vom Programm eingetragen
    return a


@when("die Chairperson für die erste Runde den {tanz} streicht")
def s(context, tanz):
    if not hr(context).stand()["turniere"][0]["runden"]:
        lege_erste_runde_an(context)
    context.tanz = tanz
    streiche(context, tanz)


@then("hat die erste Runde {n:d} Tänze und jeder Wertungsrichterzettel ebenso")
def s(context, n):
    p = hr(context)
    t = p.stand()["turniere"][0]
    context.uebrig = [x for x in t["taenze"] if x != context.tanz]
    assert len(t["taenze"]) == n + 1 and modell.taenze(t, t["runden"][0]) == context.uebrig, t["runden"][0].get("taenze")
    assert p.tu("lose", turnier=0, gruppen=17, startwert=4)["ok"], p.fragen
    assert len(p.stand()["turniere"][0]["runden"][0]["auslosung"]["gruppen"]) == n
    zettel = p.tu("druck", liste="wr-zettel", turnier=0, runde=0, sprache="de")["zettel"]
    # Bei großen Feldern hat jeder Tanz sein eigenes Blatt: Es zählt, was ein Wertungsrichter insgesamt bekommt.
    je_wr = {}
    for z in zettel:
        bisher = je_wr.setdefault(z["kuerzel"], [])
        bisher += [x for x in z["taenze"] if x not in bisher]
    assert len(je_wr) == len(t["wertungsrichter"]), (sorted(je_wr), t["wertungsrichter"])
    for wer, taenze in je_wr.items():
        assert taenze == context.uebrig, (wer, taenze)


@then("der Turnierbericht nennt den gestrichenen Tanz und wer es entschieden hat")
def s(context):
    chair = next(f["name"] for f in context.v["funktionaere"] if f["id"] == context.v["turniere"][0]["rollen"]["chairman"])
    assert context.chair == chair, (context.chair, chair)
    blatt = hr(context).tu("druck", liste="turnierbericht", turnier=0, sprache="de")
    for teil in ("Runden", "Entscheidungen und Vermerke"):
        a = next(x for x in blatt["abschnitte"] if x["ueberschrift"] == teil)
        assert any(context.tanz in " ".join(z) and chair in " ".join(z) for z in a["zeilen"]), a


@then("bleiben die Gruppen, wie sie für alle Tänze ausgelost sind")
def s(context):
    vorher = context.auslosung["gruppen"]
    assert len(vorher) == 5 and all(g == vorher[0] for g in vorher), len(vorher)  # über 96 Paare: eine Auslosung für alle Tänze
    jetzt = hr(context).stand()["turniere"][0]["runden"][0]["auslosung"]["gruppen"]
    assert jetzt == vorher[:4], len(jetzt)  # nur der gestrichene Tanz fehlt


@when("die erste Runde ohne Entscheidung der Chairperson angelegt wird")
def s(context):
    lege_erste_runde_an(context)


@then("hat die erste Runde alle Tänze und der Turnierbericht nennt keinen weggelassenen")
def s(context):
    p = hr(context)
    t = p.stand()["turniere"][0]
    assert modell.taenze(t, t["runden"][0]) == t["taenze"], t["runden"][0]
    blatt = p.tu("druck", liste="turnierbericht", turnier=0, sprache="de")
    a = next(x for x in blatt["abschnitte"] if x["ueberschrift"] == "Runden")
    assert not any("Ohne " in " ".join(z) for z in a["zeilen"]), a


@then("ein Digi zeigt {n:d} Tänze ohne den {tanz} und nimmt den Bogen an")
def s(context, n, tanz):
    p = hr(context)
    assert p.tu("weiter", turnier=0)["ok"], p.fragen
    gib_frei(context)
    kennung, g = next((k, digi(context, k)) for k in sorted(context.pins))
    r = g.runde()
    namen = [x["name"] for x in r["taenze"]]
    assert len(namen) == n and tanz not in namen, namen
    status, a = sende(g, r)
    assert status == 200, a
    wr = next(w["id"] for w in context.v["wertungsrichter"] if w["kennung"] == kennung)
    assert abgesendet(context, wr)
    t = p.stand()["turniere"][0]
    assert spalte(context, t["wertungsrichter"].index(wr)) == bogen(r)


@then("in den nächsten Runden sind es ohne neue Entscheidung alle {n:d} Tänze")
def s(context, n):
    p = hr(context)
    assert p.tu("zufall", turnier=0, startwert=7, bisEndrunde=True)["ok"], p.fragen
    t = p.stand()["turniere"][0]
    weg = [set(t["taenze"]) - set(modell.taenze(t, r)) for r in t["runden"]]
    assert weg[0] == {context.tanz} and len(weg) > 1, weg
    for i, r in enumerate(t["runden"]):
        assert (i == 0 or not weg[i]) and len(r["wertungen"]) == n - len(weg[i]), (i, weg)


@when("die Chairperson den {tanz} in der ersten und in der zweiten Runde streicht")
def s(context, tanz):
    lege_erste_runde_an(context)
    p = hr(context)
    context.hinweise = [streiche(context, tanz)["hinweis"]]
    p.tu("lose", turnier=0, gruppen=17, startwert=4)
    assert p.tu("weiter", turnier=0)["ok"], p.fragen
    assert p.tu("zufall", turnier=0, startwert=7)["ok"], p.fragen
    for _ in range(4):  # Auswertung, Qualifikation, zweite Runde
        if len(p.stand()["turniere"][0]["runden"]) > 1:
            break
        assert p.tu("weiter", turnier=0)["ok"], p.fragen
    assert len(p.stand()["turniere"][0]["runden"]) == 2, p.tu("ablauf", turnier=0)
    context.hinweise.append(streiche(context, tanz)["hinweis"])
    assert all(len(r["taenze"]) == 4 for r in p.stand()["turniere"][0]["runden"])


@then("weist das Programm nur beim zweiten Mal darauf hin, dass der Tanz wechseln soll")
def s(context):
    assert context.hinweise[0] == "" and "wechseln" in context.hinweise[1], context.hinweise


# --- G2 Wertungsrichter ------------------------------------------------------------------------

@given("der ganze Turniertag am Hauptrechner")
def s(context):
    lade(context, ein_tag())


@when("ein Wertungsrichter mit Einsätzen in mehreren Turnieren des Tages abgemeldet wird")
def s(context):
    p = hr(context)
    turniere = p.stand()["turniere"]
    context.wr = max((w["id"] for w in context.v["wertungsrichter"]), key=lambda i: sum(i in t["wertungsrichter"] for t in turniere if t["zulassung"] != "WDSF"))
    context.wrname = next(w["name"] for w in context.v["wertungsrichter"] if w["id"] == context.wr)
    p.aendere(lambda v: v["checkin"].update(wertungsrichter=[{"wertungsrichter": w["id"], "tag": szenario.TAGE[1], "zustand": "abgemeldet" if w["id"] == context.wr else "anwesend",
                                             "seit": ""} for w in v["wertungsrichter"]]))
    assert len(p.stand()["checkin"]["wertungsrichter"]) == len(context.v["wertungsrichter"])


def startwarnungen(context):
    p = hr(context)
    for i, t in enumerate(p.stand()["turniere"]):
        a = p.tu("ablauf", turnier=i)
        yield t, a["warnung"] + a["hinweise"] + " ".join(p.fragen)
        p.tu("fensterZu")


@then("warnt jedes seiner Turniere vor dem Start mit seinem Namen")
def s(context):
    context.warnungen = list(startwarnungen(context))
    seine = [(t["titel"], w) for t, w in context.warnungen if context.wr in t["wertungsrichter"]]
    ohne = [titel for titel, w in seine if context.wrname not in w]
    context.messwerte.append(("Turniere des Ausgefallenen an diesem Tag", len(seine)))
    assert len(seine) > 1 and not ohne, ("ohne Warnung vor %s: %s" % (context.wrname, ohne), seine[:1])


@then("die Turniere ohne ihn warnen nicht vor ihm")
def s(context):
    assert not [t["titel"] for t, w in context.warnungen if context.wr not in t["wertungsrichter"] and context.wrname in w]


def werte_teilweise(context, p, i, richter):
    """Nur die ersten `richter` Zettel der laufenden Runde sind eingegeben."""
    def tue(v):
        t = v["turniere"][i]
        r = t["runden"][t["ablauf"]["runde"]]
        modell.kreuze(t, r, r["zuQualifizieren"])
        r["wertungen"] = [[[x if k < richter else 0 for k, x in enumerate(z)] for z in tanz] for tanz in r["wertungen"]]
        r["erfassteZettel"] = r["erfassteZettel"][:richter]
    p.aendere(tue)


@given("ein Turnier mit fünf Wertungsrichtern, dessen Vorrunde halb gewertet ist")
def s(context):
    lade(context, szenario.grossturnier(nur=["Hauptgruppe C Latein"]))
    context.t = 0
    p = hr(context)
    assert p.tu("weiter", turnier=0)["ok"], p.fragen
    lege_erste_runde_an(context)
    p.tu("lose", turnier=0, gruppen=3, startwert=4)
    assert p.tu("weiter", turnier=0)["ok"], p.fragen
    werte_teilweise(context, p, 0, 3)
    context.vorher = p.stand()["turniere"][0]


@when("ein Wertungsrichter ausfällt und der Ersatz einspringt")
def s(context):
    p, gericht = hr(context), context.vorher["wertungsrichter"]
    namen = {w["id"]: w for w in context.v["wertungsrichter"]}
    context.weg = namen[gericht[3]]
    context.ersatz = next(w for w in context.v["wertungsrichter"] if w["id"] not in gericht and "verbandsId" in w)
    a = p.tu("wrAusfall", turnier=0, wer=context.weg["kennung"], ersatz=context.ersatz["kennung"], entschieden="Kim Muster, Bundessportwart")
    assert a["angenommen"], (a, p.fragen)


@then("sind die Wertungen der übrigen Wertungsrichter unverändert")
def s(context):
    vor, nach = (t["runden"][0]["wertungen"] for t in (context.vorher, hr(context).stand()["turniere"][0]))
    for k in (0, 1, 2):
        assert [[z[k] for z in tanz] for tanz in vor] == [[z[k] for z in tanz] for tanz in nach], k


@then("das Turnier läuft mit dem Ersatz bis zur Endrunde")
def s(context):
    p = hr(context)
    assert p.tu("zufall", turnier=0, bisEndrunde=True)["ok"], p.fragen
    gericht = p.stand()["turniere"][0]["wertungsrichter"]
    assert context.ersatz["id"] in gericht and context.weg["id"] not in gericht, gericht


@then("der Turnierbericht nennt den Ausgefallenen, den Ersatz und wer es entschieden hat")
def s(context):
    bericht = text(hr(context).tu("druck", liste="turnierbericht", turnier=0))
    for was in (context.weg["name"], context.ersatz["name"], "Kim Muster, Bundessportwart"):
        assert was in bericht, was


# --- G3 Rechnerausfall --------------------------------------------------------------------------

@given("der ganze Turniertag am Hauptrechner, eine Vorrunde ist gewertet")
def s(context):
    lade(context, ein_tag())
    p = hr(context)
    context.t = index(context, "Hauptgruppe C Latein")
    assert p.tu("weiter", turnier=context.t)["ok"], p.fragen
    lege_erste_runde_an(context)
    p.tu("lose", turnier=context.t, gruppen=3, startwert=4)
    assert p.tu("weiter", turnier=context.t)["ok"], p.fragen
    p.tu("zufall", turnier=context.t)
    context.vorher = p.stand()["turniere"][context.t]
    assert context.vorher["runden"][0]["erfassteZettel"], "nichts gewertet"
    bis(lambda: datei(context)["turniere"][context.t]["runden"] == context.vorher["runden"], 10, "automatisch gespeichert")


@when("der Hauptrechner hart ausgeht")
def s(context):
    p = hr(context)
    p.lauf.kill()
    p.lauf.wait()


@when("der Hauptrechner neu startet und dieselbe Datei öffnet")
def s(context):
    beginn = time.monotonic()
    p = context.starte(HR)
    p.tu("oeffnen", pfad=context.datei)
    context.messwerte.append(("Neustart bis zur geöffneten Veranstaltung", "%.1f s" % (time.monotonic() - beginn)))


@then("ist der gewertete Stand vollständig da")
def s(context):
    assert hr(context).stand()["turniere"][context.t] == context.vorher


@then("das Turnier läuft an derselben Stelle weiter")
def s(context):
    a = hr(context).tu("ablauf", turnier=context.t)
    assert a["runde"] == context.vorher["ablauf"]["runde"] and "ertung" in a["schritt"], a
    assert hr(context).tu("zufall", turnier=context.t, bisEndrunde=True)["ok"], hr(context).fragen


@when("der Hauptrechner {n:d}-mal zu zufälligen Zeiten während laufender Eingaben ausgeht")
def s(context, n):
    z = random.Random(3)
    context.ausfaelle = []
    for _ in range(n):
        p = hr(context)
        i = index(context, "Junior II Standard")
        t = p.stand()["turniere"][i]
        offen = [m for m in t["meldungen"] if m["anwesenheit"] == "offen"]
        eingaben, ende = [], time.monotonic() + z.uniform(1.0, 4.0)
        for m in offen:  # ein Klick je halbe Sekunde
            if time.monotonic() > ende:
                break
            p.tu("anwesenheit", turnier=i, nummer=m["startnummer"], wert="entschuldigt")
            eingaben.append((time.monotonic(), m["startnummer"]))
            time.sleep(z.uniform(0.05, 0.5))
        p.lauf.kill()
        p.lauf.wait()
        weg = time.monotonic()
        neu = context.starte(HR)
        antwort = neu.roh("oeffnen", pfad=context.datei)
        da = meldungen(neu.stand()["turniere"][i]) if "fehler" not in antwort else None
        context.ausfaelle.append((antwort.get("fehler"), [weg - wann for wann, nr in eingaben if da and da[nr]["anwesenheit"] == "offen"], len(eingaben)))


@then("ließ sich die Datei jedes Mal öffnen")
def s(context):
    assert not [a for a in context.ausfaelle if a[0]], context.ausfaelle


@then("es fehlten höchstens die Eingaben der letzten {n:d} Sekunden")
def s(context, n):
    aelteste = max([x for a in context.ausfaelle for x in a[1]], default=0)
    context.messwerte.append(("älteste verlorene Eingabe vor dem Ausfall", "%.1f s" % aelteste))
    assert sum(a[2] for a in context.ausfaelle) > 5 and aelteste <= n, context.ausfaelle


@when("die Veranstaltungsdatei nach dem Ausfall nur noch halb lesbar ist")
def s(context):
    with open(context.datei, "rb") as d:
        inhalt = d.read()
    with open(context.datei, "wb") as d:
        d.write(inhalt[:len(inhalt) // 2])


@then("meldet das Programm den Schaden, statt eine leere Veranstaltung zu zeigen")
def s(context):
    context.antwort = context.starte(HR).roh("oeffnen", pfad=context.datei)
    assert context.antwort.get("fehler"), context.antwort


@then("die neueste lesbare Sicherung enthält die gewertete Vorrunde")
def s(context):
    import glob
    gefunden = []
    for pfad in glob.glob(context.datei.rsplit(".", 1)[0] + "*sicherungen/*") + glob.glob(context.datei + "*sicherungen/*"):
        with open(pfad, encoding="utf-8") as d:
            gefunden.append((pfad, json.load(d)))
    assert gefunden, "keine Sicherung angelegt"
    neueste = max(gefunden)[1]["turniere"][context.t]
    assert neueste["runden"] and neueste["runden"][0]["erfassteZettel"] == context.vorher["runden"][0]["erfassteZettel"], neueste["runden"]


# --- G4 Netz und G8 Check-in ----------------------------------------------------------------------

@given("der Turniertag im Netz mit {n:d} Arbeitsplatz")
@given("der Turniertag im Netz mit {n:d} Arbeitsplätzen")
def s(context, n):
    ins_netz(context, ein_tag(), n)


def netz(context, name, **was):
    """Der Schlüssel des Rechners liegt neben seiner Datei und übersteht den Neustart."""
    return context.rechner[name].tu("netz", name=name, ordner="%s/netz-%s" % (context.ordner, name.replace(" ", "-")), **was)


def ins_netz(context, v, n):
    p = lade(context, v)
    verbindung = netz(context, HR, tun="bereitstellen")["text"]
    context.plaetze = ["Platz %d" % (i + 1) for i in range(n)]
    port = int(re.search(r"[?&]p(?:ort)?=(\d+)", verbindung).group(1))
    for name in context.plaetze:
        s = Strecke(port)
        context.strecken.append(s)
        context.starte(name)
        a = netz(context, name, tun="verbinden", text=verbindung, port=s.port)
        assert a["ampel"] == "grün", a
    offen(context)


def offen(context):
    """Paare des großen Turniers, die noch niemand eingecheckt hat; `nimm` gibt sie der Reihe nach heraus."""
    t = next(t for t in context.v["turniere"] if "World Open" in t["titel"])
    context.vorrat = [(m["starter"], t["id"]) for m in t["meldungen"]]


def nimm(context, n):
    jetzt, context.vorrat = context.vorrat[:n], context.vorrat[n:]
    assert len(jetzt) == n, "Vorrat an Paaren erschöpft"
    return [{"starter": a, "turniere": [b]} for a, b in jetzt]


def buche(p, stellen, frist=20000):
    return p.tu("checkinBuchen", stellen=stellen, frist=frist)["buchungen"]


def anwesend(v, stellen=None):
    da = {(m["starter"], t["id"]) for t in v["turniere"] for m in t["meldungen"] if m["anwesenheit"] == "anwesend"}
    return da if stellen is None else [(x["starter"], x["turniere"][0]) in da for x in stellen]


def zugleich(*aufgaben):
    """Mehrere Leute an mehreren Rechnern im selben Augenblick."""
    ergebnis, fehler = [None] * len(aufgaben), []

    def tue(i, f):
        try:
            ergebnis[i] = f()
        except BaseException as e:  # im Hauptfaden wieder werfen
            fehler.append(e)
    faeden = [threading.Thread(target=tue, args=x) for x in enumerate(aufgaben)]
    for f in faeden:
        f.start()
    for f in faeden:
        f.join()
    if fehler:
        raise fehler[0]
    return ergebnis


@when("die Strecken {von:d} bis {nach:d} Millisekunden je Richtung brauchen")
def s(context, von, nach):
    for x in context.strecken:
        x.stoere(von / 1000, (nach - von) / 1000)


@when("an jedem Arbeitsplatz {n:d} Paare eingecheckt werden")
def s(context, n):
    context.gestellt = [nimm(context, n) for _ in context.plaetze]
    context.antworten = zugleich(*[lambda p=p, x=x: buche(context.rechner[p], x, 30000) for p, x in zip(context.plaetze, context.gestellt)])


@then("sind alle {n:d} Paare am Hauptrechner anwesend, jede Buchung bestätigt")
def s(context, n):
    antworten = [a for x in context.antworten for a in x]
    gestellt = [a for x in context.gestellt for a in x]
    assert len(antworten) == n and all(a["gebucht"] for a in antworten), antworten
    grosses = gestellt[0]["turniere"][0]  # im nebenher laufenden Turnier sind ohnehin alle da
    da = {(a, t) for a, t in anwesend(hr(context).stand()) if t == grosses}
    assert da == {(x["starter"], grosses) for x in gestellt}, da
    context.messwerte.append(("langsamste Bestätigung", "%.1f s" % (max(a["ms"] for a in antworten) / 1000)))


@then("alle Arbeitsplätze zeigen denselben Stand wie der Hauptrechner")
def s(context):
    for name in context.plaetze:
        bis(lambda: anwesend(context.rechner[name].stand()) == anwesend(hr(context).stand()), 20, "gleicher Stand an " + name)


@when("die Strecke hängt")
def s(context):
    context.strecken[0].haengt = True


@when("die Strecke wieder läuft")
def s(context):
    context.strecken[0].haengt = False


@step("wird die Ampel am Arbeitsplatz spätestens nach {n:d} Sekunden {farbe}")
def s(context, n, farbe):
    p = context.rechner[context.plaetze[0]]
    try:
        dauer = bis(lambda: p.tu("netz")["ampel"] == farbe, n, "Ampel " + farbe)
    except AssertionError as e:
        raise AssertionError("%s; angezeigt: %s" % (e, p.tu("netz")["status"])) from None
    context.messwerte.append(("Ampel %s nach" % farbe, "%.1f s" % dauer))


@then("ein Check-in wird dort abgelehnt, mit dem Hinweis, dass nichts gespeichert wurde")
def s(context):
    a = buche(context.rechner[context.plaetze[0]], nimm(context, 1))[0]
    assert not a["gebucht"] and "nichts gespeichert" in a["grund"], a


@then("ein Check-in wird dort bestätigt")
def s(context):
    x = nimm(context, 1)
    a = buche(context.rechner[context.plaetze[0]], x)[0]
    assert a["gebucht"] and all(anwesend(hr(context).stand(), x)), a


@when("sofort {n:d} Paare am Arbeitsplatz eingecheckt werden")
def s(context, n):
    context.gestellt = nimm(context, n)
    context.antworten = buche(context.rechner[context.plaetze[0]], context.gestellt, 8000)


@then("gilt dort keiner der {n:d} als gespeichert")
def s(context, n):
    assert len(context.antworten) == n and not [a for a in context.antworten if a["gebucht"]], context.antworten


@then("stimmen Bestätigung am Arbeitsplatz und Anwesenheit am Hauptrechner für alle {n:d} überein")
def s(context, n):
    p = context.rechner[context.plaetze[0]]
    antworten = p.tu("checkinBuchen", frist=30000)["buchungen"]
    assert len(antworten) == n and all(a["antwort"] for a in antworten), "ohne Antwort geblieben: %s" % antworten
    ist = anwesend(hr(context).stand(), context.gestellt)
    assert [a["gebucht"] for a in antworten] == ist, (antworten, ist)
    context.messwerte.append(("davon gebucht", sum(ist)))


@when("das Kabel gezogen ist, während am Hauptrechner {n:d} Paare einchecken")
def s(context, n):
    context.strecken[0].ziehe_kabel()
    assert all(a["gebucht"] for a in buche(hr(context), nimm(context, n)))
    time.sleep(3)


@when("das Kabel wieder steckt")
def s(context):
    context.strecken[0].stecke_kabel()


@when("der Hauptrechner für {n:d} Sekunden einfriert")
def s(context, n):
    p = context.rechner[context.plaetze[0]]
    hr(context).lauf.send_signal(signal.SIGSTOP)
    time.sleep(n)
    context.ampel = p.tu("netz")["ampel"]
    hr(context).lauf.send_signal(signal.SIGCONT)


@then("war die Ampel am Arbeitsplatz rot")
def s(context):
    assert context.ampel == "rot", context.ampel


@when("er die Veranstaltung wieder bereitstellt")
def s(context):
    verbindung = netz(context, HR, tun="bereitstellen")["text"]
    port = int(re.search(r"[?&]p(?:ort)?=(\d+)", verbindung).group(1))
    for x in context.strecken:
        x.stecke_kabel(port)


@when("ein fremder Ersatzrechner die Datei öffnet und unter derselben Adresse bereitstellt")
def s(context):
    context.starte("Ersatzrechner").tu("oeffnen", pfad=context.datei)
    context.rechner[HR] = context.rechner["Ersatzrechner"]
    context.verbindung = netz(context, "Ersatzrechner", tun="bereitstellen")["text"]
    context.strecken[0].stecke_kabel(int(re.search(r"[?&]p(?:ort)?=(\d+)", context.verbindung).group(1)))


@then("nennt der Arbeitsplatz den Grund, warum er dem Ersatzrechner nicht von selbst folgt")
def s(context):
    p, gesehen = context.rechner[context.plaetze[0]], []

    def sieh():
        a = p.tu("netz")
        gesehen[:] = [*dict.fromkeys(gesehen + a["meldungen"] + [a["status"]])]
        text = " ".join(gesehen)  # der andere Rechner und der nächste Schritt, nicht ein Fingerabdruck (GV-01)
        return "antwortet jetzt ein anderer Rechner: „Ersatzrechner“" in text and "Verbindung trennen, dann neu suchen" in text
    try:
        bis(sieh, 25, "Grund")
    finally:
        context.messwerte.append(("am Arbeitsplatz zu sehen", gesehen))


@then("nach dem erneuten Verbinden von Hand wird dort ein Check-in bestätigt")
def s(context):
    name = context.plaetze[0]
    netz(context, name, tun="trennen")  # so steht es in der Meldung
    netz(context, name, tun="verbinden", text=context.verbindung, port=context.strecken[0].port)
    x = nimm(context, 1)
    a = buche(context.rechner[name], x)[0]
    assert a["gebucht"] and all(anwesend(hr(context).stand(), x)), a


@when("an allen Plätzen zusammen {n:d} Paare nacheinander einchecken")
def s(context, n):
    je = n // len(context.plaetze)
    context.gestellt = [nimm(context, je) for _ in context.plaetze]

    def platz(name, paare):
        return [buche(context.rechner[name], [x])[0] for x in paare]
    beginn = time.monotonic()
    context.antworten = zugleich(*[lambda p=p, x=x: platz(p, x) for p, x in zip(context.plaetze, context.gestellt)])
    context.messwerte.append(("Durchsatz ohne Bedienzeit", "%.0f Paare je Minute" % (n / (time.monotonic() - beginn) * 60)))


@then("sind {anteil:d} von 100 Check-ins in höchstens {n:d} Sekunden bestätigt")
def s(context, anteil, n):
    ms = [a["ms"] for x in context.antworten for a in x if a["gebucht"]]
    assert len(ms) == sum(map(len, context.gestellt)), context.antworten
    grenze = statistics.quantiles(ms, n=100)[anteil - 1] / 1000
    context.messwerte.append(("Check-in bestätigt, Mitte und %d %%" % anteil, "%.2f s, %.2f s" % (statistics.median(ms) / 1000, grenze)))
    assert grenze <= n, grenze


@then("am Hauptrechner sind genau diese {n:d} Paare anwesend")
def s(context, n):
    assert anwesend(hr(context).stand()) == {(x["starter"], x["turniere"][0]) for p in context.gestellt for x in p}
    assert len(anwesend(hr(context).stand())) == n


@when("zwei Plätze dasselbe Paar im selben Augenblick einchecken")
def s(context):
    context.gestellt = nimm(context, 1)
    context.antworten = zugleich(*[lambda p=p: buche(context.rechner[p], context.gestellt)[0] for p in context.plaetze[:2]])


@then("ist das Paar einmal anwesend und beide Plätze haben eine klare Antwort")
def s(context):
    assert all(a["antwort"] and (a["gebucht"] or a["grund"]) for a in context.antworten), context.antworten
    assert any(a["gebucht"] for a in context.antworten) and len(anwesend(hr(context).stand())) == 1, context.antworten


@when("am Hauptrechner ein Turnier bis zur Endrunde läuft und zugleich {n:d} Paare einchecken")
def s(context, n):
    i = index(context, "Senior II Standard")
    je = n // len(context.plaetze)
    context.gestellt = [nimm(context, je) for _ in context.plaetze]
    lauf, *context.antworten = zugleich(lambda: hr(context).tu("zufall", turnier=i, bisEndrunde=True),
                                        *[lambda p=p, x=x: buche(context.rechner[p], x, 60000) for p, x in zip(context.plaetze, context.gestellt)])
    assert lauf["ok"], (lauf, hr(context).fragen)


# --- S12 Mehrere Protokollteams -------------------------------------------------------------------

SAELE = ["Open Senior II Standard", "Hauptgruppe C Latein", "Hauptgruppe B Standard"]


def turnier(context, name, titel):
    v = context.rechner[name].stand()
    return v["turniere"][index(context, titel, v)]


def oeffne(context, name, titel, frist=10000):
    return context.rechner[name].tu("turnierOeffnen", turnier=index(context, titel, context.v), frist=frist)


def fuehre(context, name, titel, **was):
    p = context.rechner[name]
    a = p.tu("zufall", turnier=index(context, titel, p.stand()), **was)
    assert a["ok"], (a, p.fragen)


def beginne(context, name, titel):
    """Bis zur ausgelosten ersten Runde; gewertet wird sie im Szenario."""
    p = context.rechner[name]
    i = index(context, titel, p.stand())
    assert p.tu("weiter", turnier=i)["ok"], p.fragen
    p.tu("alleAnwesend", turnier=i)
    assert p.tu("weiter", turnier=i)["ok"], p.fragen
    p.tu("lose", turnier=i, gruppen=2, startwert=4)
    assert p.tu("weiter", turnier=i)["ok"], p.fragen


def werte(context, name, titel, startwert=1):
    p = context.rechner[name]
    p.tu("zufall", turnier=index(context, titel, p.stand()), startwert=startwert)
    context.gewertet = turnier(context, name, titel)["runden"]
    assert any(x for tanz in context.gewertet[0]["wertungen"] for z in tanz for x in z), "nichts gewertet"


@when("jedes Protokollteam an seinem Rechner ein Turnier öffnet")
@given("jedes Protokollteam hat an seinem Rechner ein Turnier geöffnet")
def s(context):
    context.saal = dict(zip(context.plaetze, SAELE))
    antworten = zugleich(*[lambda n=n, t=t: oeffne(context, n, t) for n, t in context.saal.items()])
    assert all(a["fuehrt"] and not a["hinweis"] for a in antworten), antworten
    fragen = [m for m in netz(context, HR)["meldungen"] if "führen" in m]
    assert len(fragen) == len(context.plaetze), fragen  # je Rechner einmal gefragt


@then("kann jedes Team sein Turnier führen und sieht die der anderen")
def s(context):
    beginn = time.monotonic()
    zugleich(*[lambda n=n, t=t: fuehre(context, n, t, bisEndrunde=True) for n, t in context.saal.items()])
    context.messwerte.append(("drei Turniere zugleich bis zur Endrunde", "%.1f s" % (time.monotonic() - beginn)))
    beginn = time.monotonic()
    for platz, titel in context.saal.items():
        soll = turnier(context, platz, titel)
        assert len(soll["runden"]) > 1, titel
        for name in context.rechner:
            bis(lambda: turnier(context, name, titel) == soll, 20, "%s an %s" % (titel, name))
    context.messwerte.append(("überall derselbe Stand nach", "%.1f s" % (time.monotonic() - beginn)))
    bis(lambda: all(turnier(context, p, t) == next(x for x in datei(context)["turniere"] if x["titel"] == turnier(context, p, t)["titel"])
                    for p, t in context.saal.items()), 20, "in der Datei des Hauptrechners")


@then("ein Turnier, das ein Team führt, öffnet sich an den anderen Rechnern nur zur Ansicht")
def s(context):
    platz, titel = next(iter(context.saal.items()))
    for name in [HR, *context.plaetze[1:]]:
        a = oeffne(context, name, titel, 1500)
        assert a["offen"] and not a["fuehrt"] and platz in a["hinweis"], a


@when("am ersten Arbeitsplatz das Kabel {n:d} Sekunden gezogen ist und das Team dort weiterwertet")
def s(context, n):
    platz = context.plaetze[0]
    beginne(context, platz, SAELE[0])
    context.strecken[0].ziehe_kabel()
    bis(lambda: netz(context, platz)["ampel"] == "rot", 15, "Ampel rot")
    ende = time.monotonic() + n
    werte(context, platz, SAELE[0], 1)
    time.sleep(max(0.0, ende - time.monotonic()))  # länger, als eine Sperre des Kopfs hält
    werte(context, platz, SAELE[0], 2)
    a = oeffne(context, platz, SAELE[0])
    assert a["fuehrt"] and "Ohne Verbindung" in a["ohneVerbindung"] and a["offeneAenderungen"] > 0, a


@then("bleibt sein Turnier für die anderen Rechner gesperrt")
def s(context):
    for name in (HR, context.plaetze[1]):
        a = oeffne(context, name, SAELE[0], 1500)
        assert not a["fuehrt"] and context.plaetze[0] in a["hinweis"], (name, a)


@then("steht sein Turnier am Hauptrechner so wie am Arbeitsplatz")
@then("steht sein Turnier am Hauptrechner so, wie es vor dem Absturz gewertet war")
def s(context):
    dauer = bis(lambda: turnier(context, HR, SAELE[0])["runden"] == context.gewertet, 30, "Wertungen am Hauptrechner")
    context.messwerte.append(("Wertungen am Hauptrechner nach", "%.1f s" % dauer))
    bis(lambda: turnier(context, context.plaetze[0], SAELE[0])["runden"] == context.gewertet, 10, "Wertungen am Arbeitsplatz")


@then("nichts liegt dort als nicht übertragen")
def s(context):
    assert context.rechner[context.plaetze[0]].tu("pruefliste")["eintraege"] == []
    a = oeffne(context, context.plaetze[0], SAELE[0])
    assert a["fuehrt"] and not a["ohneVerbindung"] and a["offeneAenderungen"] == 0, a


@when("am ersten Arbeitsplatz das Kabel gezogen ist und das Team weiterwertet")
def s(context):
    platz = context.plaetze[0]
    beginne(context, platz, SAELE[0])
    bis(lambda: turnier(context, HR, SAELE[0]) == turnier(context, platz, SAELE[0]), 20, "ausgeloste Runde am Hauptrechner")
    context.strecken[0].ziehe_kabel()
    bis(lambda: netz(context, platz)["ampel"] == "rot", 15, "Ampel rot")
    werte(context, platz, SAELE[0])
    time.sleep(2)


@when("am ersten Arbeitsplatz das Kabel gezogen ist, das Team weiterwertet und der Rechner hart ausgeht")
def s(context):
    context.execute_steps("Wenn am ersten Arbeitsplatz das Kabel gezogen ist und das Team weiterwertet")
    p = context.rechner[context.plaetze[0]]
    p.lauf.kill()
    p.lauf.wait()


@when("der Arbeitsplatz neu startet und sich wieder verbindet")
def s(context):
    name, strecke = context.plaetze[0], context.strecken[0]
    strecke.stecke_kabel()
    context.starte(name)
    netz(context, name, tun="verbinden", text=netz(context, HR)["text"], port=strecke.port)


@when("die Turnierleitung das Turnier am Hauptrechner freigibt und der zweite Arbeitsplatz es übernimmt")
def s(context):
    assert hr(context).tu("sperreAufheben", turnier=index(context, SAELE[0]))["ok"]
    a = oeffne(context, context.plaetze[1], SAELE[0])
    assert a["fuehrt"], a


@then("führt der zweite Arbeitsplatz das Turnier")
def s(context):
    erster, zweiter = context.plaetze
    bis(lambda: netz(context, erster)["ampel"] == "grün", 20, "Ampel grün")
    werte(context, zweiter, SAELE[0], 3)
    neu = context.gewertet
    bis(lambda: turnier(context, HR, SAELE[0])["runden"] == neu, 20, "Wertungen des zweiten am Hauptrechner")
    bis(lambda: turnier(context, erster, SAELE[0])["runden"] == neu, 20, "Wertungen des zweiten am ersten")
    a = oeffne(context, erster, SAELE[0], 1500)
    assert not a["fuehrt"] and zweiter in a["hinweis"], a


@then("die Wertungen des ersten liegen dort zum Nachtragen bereit")
def s(context):
    eintraege = context.rechner[context.plaetze[0]].tu("pruefliste")["eintraege"]
    assert len(eintraege) == 1 and any(x for tanz in eintraege[0]["stand"]["runden"][0]["wertungen"] for z in tanz for x in z), eintraege


@when("das erste Team sein Turnier bis zur Endrunde wertet und das Turnierfenster schließt")
def s(context):
    platz = context.plaetze[0]
    fuehre(context, platz, SAELE[0], bisEndrunde=True)
    context.gewertet = turnier(context, platz, SAELE[0])["runden"]
    assert len(context.gewertet) > 1
    bis(lambda: turnier(context, HR, SAELE[0])["runden"] == context.gewertet, 20, "Wertungen am Hauptrechner")
    context.rechner[platz].tu("turnierSchliessen", turnier=index(context, SAELE[0]))


@given("das erste Team hat seine erste Runde ausgelost")
def s(context):
    platz = context.plaetze[0]
    beginne(context, platz, SAELE[0])
    bis(lambda: turnier(context, HR, SAELE[0]) == turnier(context, platz, SAELE[0]), 20, "ausgeloste Runde am Hauptrechner")


@when("das erste Team weiterwertet")
def s(context):
    werte(context, context.plaetze[0], SAELE[0])


@when("das zweite Team sein Turnier weiterführt")
def s(context):
    platz = context.plaetze[1]
    beginne(context, platz, SAELE[1])
    soll = turnier(context, platz, SAELE[1])["runden"]
    bis(lambda: turnier(context, context.plaetze[0], SAELE[1])["runden"] == soll, 20, "Turnier des zweiten am ersten")


@when("das erste Team sein Turnier wieder öffnet")
def s(context):
    a = oeffne(context, context.plaetze[0], SAELE[0])
    assert a["fuehrt"], a


@then("steht sein Turnier an beiden Rechnern unverändert")
def s(context):
    for name in (context.plaetze[0], HR):
        assert turnier(context, name, SAELE[0])["runden"] == context.gewertet, name


@when("der Hauptrechner die Frage nach dem Führen von Turnieren verneint")
def s(context):
    hr(context).tu("antworten", antworten=[False], vorgabe=False)
    context.antwort = oeffne(context, context.plaetze[0], SAELE[0], 3000)


@then("öffnet sich ein Turnier dort nur zur Ansicht, mit dem Grund")
def s(context):
    a = context.antwort
    assert a["offen"] and not a["fuehrt"] and "keine Turniere führen" in a["hinweis"], a


# --- G5 Digis -------------------------------------------------------------------------------------

@given("eine Vorrunde auf fünf Digis")
def s(context):
    lade(context, modell.veranstaltung(14))
    fahrt = modell.Fahrt(hr(context))
    fahrt.beginne()
    fahrt.zur_wertung(gruppen=2)
    context.t = 0
    gib_frei(context)


def gib_frei(context):
    p = hr(context)
    context.digiport = p.tu("server")["port"]
    context.pins = {x["kennung"]: x["pin"] for x in p.tu("pins", turnier=0, frei=True)["pins"]}
    p.roh("freigeben", turnier=0, runde=0)  # im Schritt „Wertung“ kann die Runde schon von selbst offen sein


def digi(context, kennung, port=None, name=None):
    g = Netzgeraet(port or context.digiport, name or "digi-" + kennung)
    g.anmelden(context.pins[kennung])
    return g


def bogen(r):
    return [[1 if i < r["kreuzvorgabe"] else 0 for i in range(len(r["startnummern"]))] for _ in r["taenze"]]


def sende(g, r, werte=None, revision=9):
    return g.hole("POST", "runde/%s/absenden" % r["freigabe"], {"revision": revision, "werte": werte or bogen(r), "fest": [x["stand"] for x in r["taenze"]],
                                                                "unterschrift": [[100, 100, 300, 150, 500, 90, 700, 160]]})


def abgesendet(context, wr):
    a = hr(context).roh("digiBoegen", turnier=0, runde=0, wr=wr)
    return "fehler" not in a and a["abgesendet"]


def spalte(context, wr):
    r = hr(context).stand()["turniere"][0]["runden"][0]
    return [[z[wr] for z in tanz] for tanz in r["wertungen"]]


@when("Wertungsrichter B seinen Bogen absendet und das Digi ihn noch zweimal schickt")
def s(context):
    g = digi(context, "B")
    r = g.runde()
    context.bogen = bogen(r)
    context.antworten = [sende(g, r) for _ in range(3)]
    assert context.antworten[0][0] == 200, context.antworten


@then("zählt der Bogen einmal und unverändert")
def s(context):
    assert all(status in (200, 409) for status, _ in context.antworten), context.antworten
    assert abgesendet(context, 2) and spalte(context, 1) == context.bogen, spalte(context, 1)


def entwirf(context, g):
    """Der erste Tanz ist angekreuzt, der Rest offen."""
    r = g.runde()
    context.bogen = [z if i == 0 else [0] * len(z) for i, z in enumerate(bogen(r))]
    status, a = g.hole("PUT", "runde/%s/entwurf" % r["freigabe"], {"revision": 5, "werte": context.bogen, "fest": [r["taenze"][0]["stand"]] + [0] * (len(r["taenze"]) - 1)})
    assert status == 200, a
    return r


@when("Wertungsrichter B einen Tanz wertet und das Digi {n:d} Sekunden kein Netz hat")
def s(context, n):
    s = Strecke(context.digiport)
    context.strecken.append(s)
    context.digi = digi(context, "B", s.port)
    entwirf(context, context.digi)
    s.ziehe_kabel()
    try:
        context.digi.runde()
        raise AssertionError("trotz gezogenem Kabel verbunden")
    except OSError:
        pass
    time.sleep(n)
    s.stecke_kabel()


@then("steht sein Zwischenstand nach dem Wiederverbinden noch da")
def s(context):
    assert context.digi.runde()["bogen"]["werte"] == context.bogen, context.digi.runde()


@then("er kann den Bogen absenden")
def s(context):
    status, a = sende(context.digi, context.digi.runde())
    assert status == 200 and abgesendet(context, 2), a


@when("Wertungsrichter B einen Tanz wertet und sich danach auf einem Ersatzgerät anmeldet")
def s(context):
    context.alt = digi(context, "B")
    entwirf(context, context.alt)
    context.digi = digi(context, "B", name="ersatzgeraet")


@then("steht sein Zwischenstand auf dem Ersatzgerät")
def s(context):
    assert context.digi.runde()["bogen"]["werte"] == context.bogen, context.digi.runde()


@then("das alte Digi kann nichts mehr ändern")
def s(context):
    status, a = sende(context.alt, context.digi.runde())
    assert status in (401, 403, 409) and not abgesendet(context, 2), (status, a)


@when("alle fünf gleichzeitig über eine Strecke mit {n:d} Millisekunden je Richtung absenden")
def s(context, n):
    s = Strecke(context.digiport)
    context.strecken.append(s)
    s.stoere(n / 1000)

    def werte(kennung):
        g = digi(context, kennung, s.port)
        return sende(g, g.runde())
    antworten = zugleich(*[lambda k=k: werte(k) for k in "ABCDE"])
    assert all(a[0] == 200 for a in antworten), antworten


@then("liegen fünf vollständige Bögen vor")
def s(context):
    assert all(abgesendet(context, i + 1) for i in range(5))
    r = hr(context).stand()["turniere"][0]["runden"][0]
    assert all(sum(z[k] for z in tanz) == r["zuQualifizieren"] for tanz in r["wertungen"] for k in range(5)), r["wertungen"]


@when("Wertungsrichter A abgesendet hat und der Turnierrechner danach hart ausgeht und neu startet")
def s(context):
    g = digi(context, "A")
    r = g.runde()
    assert sende(g, r)[0] == 200
    context.bogen = bogen(r)
    time.sleep(3)  # der letzte Stand ist gespeichert
    hr(context).lauf.kill()
    hr(context).lauf.wait()
    context.starte(HR).tu("oeffnen", pfad=context.datei)
    hr(context).tu("ablauf", turnier=0)
    alt = context.pins
    gib_frei(context)
    context.messwerte.append(("PINs nach dem Neustart", "dieselben" if context.pins == alt else "neue"))


@then("liegt der Bogen von A vor und die anderen können absenden")
def s(context):
    assert abgesendet(context, 1) and spalte(context, 0) == context.bogen, spalte(context, 0)
    for k in "BCDE":
        g = digi(context, k)
        status, a = sende(g, g.runde())
        assert status == 200, a


# --- G6 Paar in der Tür ------------------------------------------------------------------------------

@given("ein Turnier des Turniertags vor dem Start")
def s(context):
    lade(context, szenario.grossturnier(nur=["Hauptgruppe C Latein"]))
    context.t = 0


@given("ein Turnier des Turniertags, dessen erste Runde ausgelost ist")
def s(context):
    context.execute_steps("Angenommen ein Turnier des Turniertags vor dem Start")
    p = hr(context)
    assert p.tu("weiter", turnier=0)["ok"], p.fragen
    lege_erste_runde_an(context)
    assert p.tu("lose", turnier=0, gruppen=3, startwert=4)["ok"]


@when("ein unbekanntes Paar beim Check-in nachgemeldet wird")
def s(context):
    context.antwort = hr(context).tu("nachmelden", turnier=0, paar={"vorname": "Neu", "nachname": "Türmann", "vorname2": "Nina", "nachname2": "Türfrau"})
    context.rueckmeldung = " ".join([context.antwort["grund"], context.antwort["meldung"], *hr(context).fragen])


def neues(context):
    return next((m for m in hr(context).stand()["turniere"][0]["meldungen"] if m["starter"] == context.antwort["starter"]), None)


@then("steht es mit eigener Startnummer als nachgemeldet und anwesend in der Startliste")
def s(context):
    m = neues(context)
    assert context.antwort["ok"] and m and m["status"] == "nachgemeldet" and m["anwesenheit"] == "anwesend", (context.antwort, m)
    nummern = [x["startnummer"] for x in hr(context).stand()["turniere"][0]["meldungen"]]
    assert m["startnummer"] > 0 and nummern.count(m["startnummer"]) == 1, m


@then("es tanzt die erste Runde mit")
def s(context):
    p = hr(context)
    assert p.tu("weiter", turnier=0)["ok"], p.fragen
    lege_erste_runde_an(context)
    assert neues(context)["startnummer"] in modell.nummern(p.stand())


@then("sagt das Programm, was mit der ausgelosten Runde ist, statt das Paar stillschweigend auszulassen")
def s(context):
    p, m = hr(context), neues(context)
    a = p.tu("ablauf", turnier=0)
    if m and m["startnummer"] in modell.nummern(p.stand()):
        return  # es tanzt mit
    gesagt = " ".join([context.rueckmeldung, a["hinweise"], a["gesperrt"], a["warnung"]])
    context.messwerte.append(("Antwort des Programms", gesagt.strip() or "keine"))
    assert "Runde" in gesagt or "Auslosung" in gesagt or "ausgelost" in gesagt, "Paar gemeldet: %s, gesagt: %r" % (m, gesagt)


def ablaufwarnung(context):
    """Der rote Kasten im Ablauf. Das Turnierfenster zieht eine Buchung vom Check-in erst nach 250 ms nach."""
    ende = time.monotonic() + 5
    while True:
        a = hr(context).tu("ablauf", turnier=0)
        if "Nächster Schritt" in a["warnung"] or time.monotonic() > ende:
            return a["warnung"]
        time.sleep(0.05)


@then("Check-in und Ablauf nennen die Startnummer und den nächsten Schritt")
def s(context):
    nr = "Nr. %d" % neues(context)["startnummer"]
    assert nr in context.antwort["meldung"] and "nächste Schritt" in context.antwort["meldung"], context.antwort
    warnung = ablaufwarnung(context)
    assert nr in warnung and "Nächster Schritt" in warnung, warnung


@when("die Turnierleitung es in die ausgeloste Runde aufnimmt")
def s(context):
    p = hr(context)
    ablaufwarnung(context)  # erst mit der Warnung ist der Knopf da
    context.gruppen = p.stand()["turniere"][0]["runden"][0]["auslosung"]["gruppen"]
    assert p.tu("nachtrag", turnier=0)["ok"], p.fragen


@then("alle anderen Paare tanzen in ihren bisherigen Gruppen")
def s(context):
    nr = neues(context)["startnummer"]
    jetzt = hr(context).stand()["turniere"][0]["runden"][0]["auslosung"]["gruppen"]
    assert [[[n for n in g if n != nr] for g in tanz] for tanz in jetzt] == context.gruppen, (context.gruppen, jetzt)


@then("es tanzt in jedem Tanz in der letzten Gruppe")
def s(context):
    nr = neues(context)["startnummer"]
    for tanz in hr(context).stand()["turniere"][0]["runden"][0]["auslosung"]["gruppen"]:
        assert [nr in g for g in tanz] == [False] * (len(tanz) - 1) + [True], tanz


@then("der Ablauf vermisst kein Paar mehr")
def s(context):
    a = hr(context).tu("ablauf", turnier=0)
    assert "in keiner Gruppe" not in a["warnung"], a["warnung"]


@when("die Turnierleitung zum Check-in zurückgeht und die Runde neu anlegt")
def s(context):
    p = hr(context)
    a = p.tu("zurueck", turnier=0)
    assert a["schritt"] == "Check-in", (a, p.fragen)
    assert p.tu("weiter", turnier=0)["ok"], p.fragen
    assert p.tu("lose", turnier=0, gruppen=3, startwert=5)["ok"], p.fragen


@then("tanzt das nachgemeldete Paar die erste Runde")
def s(context):
    r = hr(context).stand()["turniere"][0]["runden"]
    nr = neues(context)["startnummer"]
    assert len(r) == 1 and nr in r[0]["startnummern"] and str(nr) in re.findall(r"\d+", json.dumps(r[0]["auslosung"]["gruppen"])), r


# --- G7 Urkunden --------------------------------------------------------------------------------------

def mit_ergebnis():
    return szenario.grossturnier(nur=["Hauptgruppe C Latein"])


@given("ein Turnier mit feststehendem Ergebnis")
def s(context):
    lade(context, mit_ergebnis())
    fuehre_zu_ende(context)


def fuehre_zu_ende(context):
    p = hr(context)
    context.t = 0
    assert p.tu("zufall", turnier=0, bisEndrunde=True)["ok"], p.fragen
    p.tu("zufall", turnier=0)
    assert p.tu("weiter", turnier=0)["ok"], p.fragen
    context.platziert = len(context.v["turniere"][0]["meldungen"])


@given("ein Turnier mit feststehendem Ergebnis, ein Arbeitsplatz ist im Netz")
def s(context):
    v = ein_tag()
    v["turniere"] = [next(t for t in v["turniere"] if "Hauptgruppe C Latein" in t["titel"]), *[t for t in v["turniere"] if "World Open" in t["titel"]]]
    ins_netz(context, v, 1)
    fuehre_zu_ende(context)


@when("die Urkunden auf einen ausgefallenen Drucker gehen")
def s(context):
    context.druck = hr(context).tu("urkunden", turnier=0, pfad=context.ordner + "/gibt-es-nicht/drucker.pdf")


@then("meldet das Programm den Fehler und nennt keine gedruckten Seiten")
def s(context):
    assert context.druck["seiten"] <= 0 and context.druck["grund"], context.druck


@when("die Urkunden auf den anderen Drucker gehen")
def s(context):
    context.druck = hr(context).tu("urkunden", turnier=0, pfad=context.ordner + "/zweiter.pdf")


@when("die Urkunden der Plätze {von:d} bis {nach:d} nachgedruckt werden")
def s(context, von, nach):
    context.druck = hr(context).tu("urkunden", turnier=0, von=von, bis=nach, pfad=context.ordner + "/nachdruck.pdf")


@when("die Urkunden am Arbeitsplatz gedruckt werden")
def s(context):
    p = context.rechner[context.plaetze[0]]
    runden = hr(context).stand()["turniere"][0]["runden"]
    bis(lambda: p.stand()["turniere"][0]["runden"] == runden, 20, "Ergebnis am Arbeitsplatz")
    context.druck = p.tu("urkunden", turnier=0, pfad=context.ordner + "/arbeitsplatz.pdf")


@then("kommt dort eine Urkunde je platziertem Paar heraus")
def s(context):
    assert context.druck["seiten"] == context.platziert, (context.druck, context.platziert)


@then("kommen dort {n:d} Urkunden heraus")
def s(context, n):
    assert context.druck["seiten"] == n, context.druck


# --- G9 Drei Tage ----------------------------------------------------------------------------------------

@given("die ganze Veranstaltung am Hauptrechner")
def s(context):
    beginn = time.monotonic()
    lade(context, szenario.grossturnier())
    context.messwerte.append(("Start und Öffnen der ganzen Veranstaltung", "%.1f s" % (time.monotonic() - beginn)))


@then("hat sie {tage:d} Tage, {flaechen:d} Flächen, mindestens {turniere:d} Turniere, {paare:d} Paare und {starts:d} Starts")
def s(context, tage, flaechen, turniere, paare, starts):
    v = hr(context).stand()
    u = szenario.umfang(v)
    assert len({t["datum"] for t in v["turniere"]}) == tage and len({t["flaeche"] for t in v["turniere"]}) == flaechen
    assert u["turniere"] >= turniere and u["paare"] >= paare and u["starts"] >= starts, u


@then("jeder Starter hat in allen Turnieren dieselbe Startnummer, keine doppelt")
def s(context):
    paare = {(m["starter"], m["startnummer"]) for t in hr(context).stand()["turniere"] for m in t["meldungen"]}
    assert len(paare) == len({a for a, _ in paare}) == len({b for _, b in paare})


@then("Starter bei der WDSF haben höchstens dreistellige Startnummern")
def s(context):
    assert max(m["startnummer"] for t in hr(context).stand()["turniere"] if t["zulassung"] == "WDSF" for m in t["meldungen"]) <= 999


@when("alle Turniere am Tag {nr:d} im Testmodus bis zur Endrunde laufen")
def s(context, nr):
    p = hr(context)
    context.liegen, beginn = [], time.monotonic()
    context.tag = tag(p.stand(), nr)
    for i in context.tag:
        a = p.tu("zufall", turnier=i, startwert=100 + i, bisEndrunde=True)
        if not a["ok"]:
            context.liegen.append((p.stand()["turniere"][i]["titel"], a["schritt"], p.fragen[-2:]))
        p.tu("fensterZu")
    context.messwerte.append(("%d Turniere bis zur Endrunde" % len(context.tag), "%.0f s" % (time.monotonic() - beginn)))


@then("steht jedes davon vor der Wertung seiner Endrunde")
def s(context):
    assert context.tag and not context.liegen, "liegen geblieben: %s" % context.liegen


@then("die gespeicherte Datei enthält denselben Stand")
def s(context):
    ist = hr(context).stand()
    bis(lambda: datei(context)["turniere"] == ist["turniere"], 15, "gespeichert")

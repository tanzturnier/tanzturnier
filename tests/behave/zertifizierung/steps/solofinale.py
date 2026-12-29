"""Finale mit Solotänzen: Tanzfolge, Losung, Eingabe von Hand, Ausdruck."""
from behave import given, step, then, when

import modell

STANDARD = ["Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"]


def zahlen(text):
    return [int(x) for x in text.split(",")]


def turnier(context):
    return context.programm.stand()["turniere"][context.T]


def folgen(context):
    """Gespeicherte Startfolge je Solotanz."""
    t, r = turnier(context), context.fahrt.runde()
    return [[gruppe[0] for gruppe in r["auslosung"]["gruppen"][i]] for i, _ in modell.solotaenze(t, r)]


def gedruckte(context):
    a = context.programm.tu("druck", liste="auslosung-gruppen", turnier=context.T, runde=turnier(context)["ablauf"]["runde"])
    assert not a["druckfehler"], a["druckfehler"]
    assert a["titel"].startswith("Startfolge der Solotänze"), a["titel"]
    return a["abschnitte"]


@given("ein WDSF-Turnier der Form „{form}“, {gruppe} {art:w}, steht im Finale mit {n:d} Paaren")
def s(context, form, gruppe, art, n):
    v = modell.veranstaltung(n, richter=10, wdsf=True, turnierform=form, startgruppe=gruppe, turnierart=art,
                             taenze=STANDARD if art == "Standard" else modell.WDSF_TAENZE)
    v["regelwerk"] = {"wdsf": "2027"}
    context.programm.lade(v)
    context.fahrt = modell.Fahrt(context.programm).beginne()
    r = context.fahrt.runde()
    assert r["art"] == "endrunde", r
    assert (r.get("verfahren") == "ajs") == (form == "WDSF World Open"), r.get("verfahren")


@then("lautet die Folge der Auftritte „{auftritte}“")
def s(context, auftritte):
    context.programm.tu("lose", turnier=context.T, startwert=4)
    hinweise = " ".join(gedruckte(context)[-1]["hinweise"])
    soll = " · ".join("%d. %s" % (i + 1, x[:-5] + " (Solo)" if x.endswith(" solo") else x + " (Gruppe)")
                      for i, x in enumerate(auftritte.split(", ")))
    assert "Tanzfolge: " + soll in hinweise, hinweise


@then("geht es nicht weiter, weil die Startfolge der Solotänze fehlt")
def s(context):
    a = context.programm.tu("weiter", turnier=context.T)
    assert not a["ok"] and "Startfolge der Solotänze ist noch nicht gelost" in a["gesperrt"], a


@step("ich die Startfolge auslose")
def s(context):
    assert context.programm.tu("lose", turnier=context.T, startwert=4)["ok"]


@given("die Startfolge ist ausgelost")
def s(context):
    context.execute_steps("Wenn ich die Startfolge auslose")


@then("hat jeder der {n:d} Solotänze eine eigene Startfolge mit allen Paaren")
def s(context, n):
    f = folgen(context)
    feld = sorted(context.fahrt.runde()["startnummern"])
    assert len(f) == n and all(sorted(x) == feld for x in f), f
    assert f[0] != f[1], f


@step("der Ausdruck der Startfolge nennt je Solotanz die Paare in dieser Reihenfolge")
def s(context):
    a, f = gedruckte(context), folgen(context)
    assert [[int(z[1]) for z in x["zeilen"]] for x in a] == f, a
    assert all(z[2] for x in a for z in x["zeilen"]), a


@then("das Turnier lässt sich bis zum Ergebnis führen")
def s(context):
    context.programm.tu("antworten", vorgabe=True)
    context.fahrt.weiter()
    context.fahrt.werte_plaetze()
    assert context.fahrt.weiter()["schritt"] == "Endrundenergebnis"


@given("ein Grand Slam in {ort} steht im Finale mit {n:d} Paaren")
def s(context, ort, n):
    v = modell.veranstaltung(n, richter=11, wdsf=True, turnierform="WDSF Grand Slam", startgruppe="Adult", turnierart="Latein",
                             taenze=modell.WDSF_TAENZE)
    v["regelwerk"] = {"wdsf": "2027"}
    v.setdefault("turnierstaette", {})["ort"] = ort
    context.programm.lade(v)
    context.fahrt = modell.Fahrt(context.programm).beginne()
    assert context.fahrt.runde()["ajs"]["regeln"]["fassung"] == "24"


@when("ich den vorgeschlagenen Ablauf unter „Solotänze …“ übernehme")
def s(context):
    a = context.programm.tu("solotaenzeVorschlag", turnier=context.T)
    assert a["ok"], a
    assert context.fahrt.runde().get("duell") is True, context.fahrt.runde()


@then("geht es nicht weiter, weil die Duelle fehlen")
def s(context):
    a = context.programm.tu("weiter", turnier=context.T)
    assert not a["ok"] and "Die Duelle sind noch nicht gelost" in a["gesperrt"], a


@when("ich die Duelle auslose")
def s(context):
    assert context.programm.tu("lose", turnier=context.T, startwert=4)["ok"]


@then("trifft jedes Paar in den fünf Tänzen einmal auf jedes andere")
def s(context):
    r = context.fahrt.runde()
    los = r["auslosung"]["gruppen"]
    feld = sorted(r["startnummern"])
    assert len(los) == 5 and all(len(tanz) == 3 and sorted(sum(tanz, [])) == feld for tanz in los), los
    assert len({tuple(sorted(heat)) for tanz in los for heat in tanz}) == 15, los


@then("Auslosung und Wertungsrichterzettel nennen die Duelle")
def s(context):
    r = context.fahrt.runde()
    lauf = turnier(context)["ablauf"]["runde"]
    a = context.programm.tu("druck", liste="auslosung-gruppen", turnier=context.T, runde=lauf)
    assert not a["druckfehler"], a["druckfehler"]
    gedruckt = [[[int(x) for x in z[1].split(", ")] for z in x["zeilen"]] for x in a["abschnitte"]]
    assert gedruckt == r["auslosung"]["gruppen"], gedruckt
    z = context.programm.tu("druck", liste="ajs-zettel", turnier=context.T, runde=lauf)
    assert not z["druckfehler"], z["druckfehler"]
    heats = " · ".join(" – ".join(str(x) for x in heat) for heat in r["auslosung"]["gruppen"][0])
    assert len(z["abschnitte"]) == 11 and all(any(heats in h for h in x["hinweise"]) for x in z["abschnitte"]), z["abschnitte"][0]


@step("ich die Startfolgen „{a}“ und „{b}“ festlege")
def s(context, a, b):
    assert context.programm.tu("solofolge", turnier=context.T, folgen=[zahlen(a), zahlen(b)])["ok"]


@given("die Startfolgen sind „{a}“ und „{b}“")
def s(context, a, b):
    context.execute_steps("Wenn ich die Startfolgen „%s“ und „%s“ festlege" % (a, b))


@then("sind die Startfolgen „{a}“ und „{b}“ gespeichert")
def s(context, a, b):
    assert folgen(context) == [zahlen(a), zahlen(b)], folgen(context)


@then("ein Vermerk nennt „{text}“")
def s(context, text):
    vermerke = context.programm.tu("ablauf", turnier=context.T)["vermerke"]
    assert any(text in str(x) for x in vermerke), vermerke


@given("die Wertung läuft")
def s(context):
    assert context.fahrt.weiter()["schritt"] != "Rundenermittlung"


@when("Startnummer {nr:d} nach dem zweiten Tanz disqualifiziert wird")
def s(context, nr):
    a = context.programm.tu("ausfall", turnier=context.T, nummer=nr, abTanz=2, art="Disqualifikation", begruendung="Probe")
    assert a["ok"], a


@then("nennt der Ausdruck die Startfolgen „{a}“ und „{b}“")
def s(context, a, b):
    gedruckt = [[int(z[1]) for z in x["zeilen"]] for x in gedruckte(context)]
    assert gedruckt == [zahlen(a), zahlen(b)], gedruckt

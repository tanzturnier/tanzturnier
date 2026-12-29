"""Zahl der Wertungsrichter vor dem Start (TSO D 8.1) und was bei WDSF anders ist."""
from behave import given, then, when

import modell

TEAMS = {"Formation", "Solo-Formation", "FormationJMC"}


def stand(context):
    return context.programm.tu("ablauf", turnier=context.T)


@given("ein Turnier „{art}“ nach TSO {fassung}, Turnierform {form}, mit {n:d} Wertungsrichtern")
def s(context, art, fassung, form, n):
    team = art in TEAMS
    klasse = "Oberliga" if team else "S"
    v = modell.veranstaltung(8, richter=10, wettbewerbsart=art, turnierform=form, startgruppe="Hauptgruppe", startklasse=klasse,
                             turnierart="JMC" if art == "FormationJMC" else "Standard",
                             **({"taenze": ["Vortrag"]} if team else {}), wertungsrichter=list(range(1, n + 1)))
    v["regelwerk"] = {"tso": fassung}
    for x in v["starter"]:
        if team:
            x.pop("partner"), x.pop("partnerin")
            x.update(art="team", name="Team %d" % x["id"])
        elif art == "SoloStdLat":
            x.pop("partner")
            x["art"] = "einzel"
    context.programm.lade(v)
    context.fahrt = modell.Fahrt(context.programm)
    context.programm.tu("antworten", vorgabe=True)


@given("es läuft schon mit {n:d} Wertungsrichtern, die erste Runde ist gewertet")
def s(context, n):
    # Wie eine Datei von früher: begonnen, als die Zahl noch nicht aufhielt.
    f = context.fahrt.beginne()
    f.zur_wertung()
    f.werte_plaetze() if f.runde()["art"] == "endrunde" else f.werte_kreuze(6)

    def weniger(t):
        t["runden"][0]["wertungsrichter"] = t["wertungsrichter"]
        t["wertungsrichter"] = list(range(1, n + 1))
    context.programm.aendere(lambda v: weniger(v["turniere"][context.T]))


@given("es steht mit {n:d} Wertungsrichtern vor der ersten Runde")
def s(context, n):
    context.fahrt.beginne()

    def weniger(t):
        t["wertungsrichter"] = list(range(1, n + 1))
        for r in t["runden"]:
            r.pop("wertungsrichter", None)
            r.pop("wertungen", None)
    context.programm.aendere(lambda v: weniger(v["turniere"][context.T]))


@when("ich die erste Runde beginne")
def s(context):
    context.fahrt.zur_wertung()


@when("ich die erste Runde werte")
def s(context):
    f = context.fahrt
    f.werte_plaetze() if f.runde()["art"] == "endrunde" else f.werte_kreuze(6)
    context.programm.tu("weiter", turnier=context.T)


@then("steht kein Vermerk „{art}“ da")
def s(context, art):
    v = stand(context)["vermerke"]
    assert not any(x["art"] == art for x in v), v


@given("die Datei enthält dafür eine ältere Genehmigung")
def s(context):
    context.programm.aendere(lambda v: v["turniere"][context.T].setdefault("ablauf", {}).update(
        abweichungGenehmigt=True, genehmigungDurch="LTV-Sportwart, 12.03.2027"))


@given("ein WDSF-Turnier, bei dem ein Wertungsrichter selbst tanzt")
def s(context):
    v = modell.veranstaltung(8, richter=5, wdsf=True)
    p = v["starter"][0]["partner"]
    v["wertungsrichter"][0]["name"] = p["vorname"] + " " + p["nachname"]
    context.programm.lade(v)
    context.programm.tu("antworten", vorgabe=True)


@given("ein WDSF-Turnier der Form „{form}“ mit {n:d} Wertungsrichtern")
def s(context, form, n):
    context.programm.lade(modell.veranstaltung(8, richter=n, wdsf=True, turnierform=form))
    context.programm.tu("antworten", vorgabe=True)


@given("ein WDSF-Turnier nur mit Turnierleiter")
def s(context):
    context.programm.lade(modell.veranstaltung(8, richter=5, wdsf=True, rollen={"turnierleiter": 1}))
    context.programm.tu("antworten", vorgabe=True)


@when("nur die Chairperson benannt ist und ich das Turnier beginnen will")
def s(context):
    context.programm.aendere(lambda v: v["turniere"][context.T].update(rollen={"chairman": 4}))
    context.ablauf = context.programm.tu("weiter", turnier=context.T)


@when("ich das Turnier beginnen will")
def s(context):
    context.ablauf = context.programm.tu("weiter", turnier=context.T)


@when("ich {n:d} Wertungsrichter einteile und das Turnier beginnen will")
def s(context, n):
    context.programm.aendere(lambda v: v["turniere"][context.T].update(wertungsrichter=list(range(1, n + 1))))
    context.ablauf = context.programm.tu("weiter", turnier=context.T)


@when("ich die Genehmigung „{durch}“ eintrage und das Turnier beginnen will")
def s(context, durch):
    assert context.programm.tu("genehmigung", turnier=context.T, durch=durch)["ok"], "kein Kasten für die Genehmigung"
    context.ablauf = context.programm.tu("weiter", turnier=context.T)


@when("ich bis zur Prüfung zurückgehe")
def s(context):
    for _ in range(4):
        if stand(context)["schritt"] == "Prüfung vor dem Start":
            return
        context.programm.tu("zurueck", turnier=context.T)
    raise AssertionError(stand(context)["schritt"])


@then("bleibt es in der Prüfung mit „{grund}“")
def s(context, grund):
    a = context.ablauf
    assert not a["ok"] and a["schritt"] == "Prüfung vor dem Start" and grund in a["gesperrt"], (a["schritt"], a["gesperrt"])


@then("bleibt es vor der ersten Runde mit „{grund}“")
def s(context, grund):
    a = context.ablauf
    assert not a["ok"] and a["schritt"] == "Rundenermittlung" and grund in a["gesperrt"], (a["schritt"], a["gesperrt"])


@then("bleibt es im Check-in mit „{grund}“")
def s(context, grund):
    a = context.ablauf
    assert not a["ok"] and a["schritt"] == "Check-in" and grund in a["gesperrt"], (a["schritt"], a["gesperrt"])


@then("eine Genehmigung lässt sich nicht eintragen")
def s(context):
    assert not context.programm.tu("genehmigung", turnier=context.T, durch="LTV-Sportwart")["ok"]


@then("steht das Turnier im Check-in")
def s(context):
    a = context.ablauf
    assert a["ok"] and a["schritt"] == "Check-in", (a["schritt"], a["gesperrt"], a["hinweise"])


@then("der Vermerk „{art}“ nennt „{text}“")
def s(context, art, text):
    v = context.ablauf["vermerke"]
    assert any(x["art"] == art and text in x["text"] for x in v), v


@then("nennt der Vermerk „{art}“ auch „{text}“")
def s(context, art, text):
    v = stand(context)["vermerke"]
    assert any(x["art"] == art and text in x["text"] for x in v), v


@then("warnt die Prüfung mit „{text}“")
def s(context, text):
    a = stand(context)
    assert text in a["warnung"], (a["warnung"], a["hinweise"])


@then("warnt die Prüfung nicht mit „{text}“")
def s(context, text):
    a = stand(context)
    assert text not in a["warnung"] + a["hinweise"], (a["warnung"], a["hinweise"])


@then("die Hinweise nennen „{text}“")
def s(context, text):
    a = stand(context)
    assert text in a["hinweise"], a["hinweise"]

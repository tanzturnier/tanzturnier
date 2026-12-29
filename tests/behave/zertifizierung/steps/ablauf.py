"""Rundenfolge bei Formationen und Teams, Wahl der ersten Runde und Stornieren."""
from behave import given, step, then, when

import modell


def teams(v):
    """Aus den Paaren der erfundenen Veranstaltung werden Teams."""
    for s in v["starter"]:
        for k in ("partner", "partnerin"):
            s.pop(k)
        s.update(art="team", name="Team %d" % s["id"])
    return v


def lade(context, v):
    context.programm.lade(teams(v))
    context.fahrt = modell.Fahrt(context.programm)


def turnier(context):
    return context.programm.stand()["turniere"][context.T]


def namen(context):
    return [r["bezeichnung"] for r in turnier(context)["runden"]]


@given("ein Formationsturnier nach TSO {fassung}, Turnierform {form}, mit {n:d} Teams")
def s(context, fassung, form, n):
    v = modell.veranstaltung(n, richter={"DM": 10, "BSW": 5}.get(form, 6), wettbewerbsart="Formation", turnierform=form,
                             startklasse={"DM": "1. Bundesliga", "BSW": "BSW"}.get(form, "Oberliga"), turnierart="Latein", taenze=["Vortrag"])
    v["regelwerk"] = {"tso": fassung}
    lade(context, v)


@given("ein WDSF-Turnier „{art}“ mit {n:d} Teams")
def s(context, art, n):
    lade(context, modell.veranstaltung(n, richter=10, wdsf=True, wettbewerbsart=art, taenze=["Vortrag"]))


def lege_erste_an(context, wahl=""):
    context.programm.tu("entscheide", wahl=wahl)
    if context.programm.tu("ablauf", turnier=context.T)["schritt"] == "Check-in":  # nach dem Stornieren
        context.programm.tu("antworten", vorgabe=True)
        context.fahrt.weiter()
    else:
        context.fahrt.beginne()


@step("ich als erste Runde „{runde}“ wähle")
def s(context, runde):
    lege_erste_an(context, runde)


@step("ich habe als erste Runde „{runde}“ gewählt")
def s(context, runde):
    lege_erste_an(context, runde)


@when("ich die erste Runde im Regelfall anlege")
def s(context):
    lege_erste_an(context)


def werte(context):
    """Laufende Runde losen und werten; danach steht ihr Ergebnis."""
    r = context.fahrt.runde()
    context.programm.tu("lose", turnier=context.T, gruppen=1, startwert=4)
    context.fahrt.weiter()
    if r["schnappschuss"]["wertung"].endswith("auswahl"):
        context.fahrt.werte_kreuze(min(r["zuQualifizieren"], len(r["startnummern"])))
    else:
        context.fahrt.werte_plaetze()
    context.fahrt.weiter()


@when("ich das Turnier im Regelfall bis zum Ende führe")
def s(context):
    lege_erste_an(context)
    for _ in range(6):
        werte(context)
        if context.fahrt.weiter()["schritt"] == "Turnierende":  # den Vorschlag des Programms übernehmen
            return
    raise AssertionError("kein Ende nach sechs Runden: %s" % namen(context))


@then("wurden die Runden „{runden}“ getanzt")
def s(context, runden):
    assert ", ".join(namen(context)) == runden, namen(context)


@then("standen „{runden}“ zur Wahl")
def s(context, runden):
    angebot = context.programm.tu("angebot")["angebot"]
    assert ", ".join(angebot) == runden, angebot


@then("stand nichts zur Wahl")
def s(context):
    assert not context.programm.tu("angebot")["angebot"]


@step("die laufende Runde ist „{runde}“ mit {n:d} Teams")
def s(context, runde, n):
    r = context.fahrt.runde()
    assert (r["bezeichnung"], len(r["startnummern"])) == (runde, n), (r["bezeichnung"], r["startnummern"])


@then("ist die laufende Runde „{runde}“ mit {n:d} Teams")
def s(context, runde, n):
    context.execute_steps("Dann die laufende Runde ist „%s“ mit %d Teams" % (runde, n))


@then("ist der Knopf „Runde stornieren …“ zu sehen")
def s(context):
    assert context.programm.tu("ablauf", turnier=context.T)["stornoKnopf"]


@when("ich die Runde storniere und die Rückfrage {antwort}")
def s(context, antwort):
    ja = {"bestätige": True, "verneine": False}[antwort]
    context.programm.tu("antworten", antworten=[ja], vorgabe=ja)
    a = context.programm.tu("storniere", turnier=context.T)
    context.rueckfragen = context.programm.fragen
    assert a["ok"] == ja, a
    assert context.rueckfragen, "ohne Rückfrage"


@then("nannte die Rückfrage „{text}“")
def s(context, text):
    assert any(text in str(f) for f in context.rueckfragen), context.rueckfragen


@then("ist keine Runde mehr angelegt und das Turnier steht im Check-in")
def s(context):
    t = turnier(context)
    assert not t["runden"], namen(context)
    a = context.programm.tu("ablauf", turnier=context.T)
    assert a["schritt"] == "Check-in" and not a["stornoKnopf"], a


@given("die Vorrunde ist gewertet und beide Finale sind angelegt")
def s(context):
    lege_erste_an(context)
    werte(context)
    context.vorrunde = turnier(context)["runden"][0]["wertungen"]
    context.fahrt.weiter()
    assert namen(context) == ["Vorrunde", "Kleines Finale", "Großes Finale"], namen(context)


@then("ist nur noch die Vorrunde da, mit denselben Wertungen")
def s(context):
    assert namen(context) == ["Vorrunde"], namen(context)
    assert turnier(context)["runden"][0]["wertungen"] == context.vorrunde
    assert context.programm.tu("ablauf", turnier=context.T)["schritt"] == "Qualifikation"


@when("ich mit „Weiter“ die Finale neu anlege")
def s(context):
    context.fahrt.weiter()

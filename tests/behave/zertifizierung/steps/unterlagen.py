"""Spalte „Unterlagen“ und „Druckeinstellungen …“ im geführten Ablauf."""
from behave import given, step, then, when

import modell


def unterlagen(context, **was):
    context.unterlagen = context.programm.tu("unterlagen", turnier=context.T, **was)
    return context.unterlagen


def ablauf(context):
    return context.programm.stand()["turniere"][context.T]["ablauf"]


@given("die Zwischenrunde eines Turniers mit 14 Paaren wird gerade gewertet")
def s(context):
    context.programm.lade(modell.veranstaltung(14))
    context.fahrt = modell.Fahrt(context.programm)
    context.fahrt.beginne()
    context.fahrt.zur_wertung(gruppen=2)
    context.fahrt.werte_kreuze(context.fahrt.runde()["zuQualifizieren"])
    context.fahrt.naechste_runde(context.fahrt.runde()["zuQualifizieren"])
    context.fahrt.zur_wertung()
    context.ablauf = ablauf(context)
    assert context.ablauf["runde"] == 1 and context.fahrt.runde()["art"] != "endrunde", context.fahrt.runde()


@when("ich über den Unterlagen „{wahl}“ wähle")
def s(context, wahl):
    assert unterlagen(context, wahl=wahl)["gewaehlt"] == wahl


@step("ich dort „{liste}“ drucke")
def s(context, liste):
    context.vorschau = unterlagen(context, drucken=liste)["vorschau"]
    assert len(context.vorschau) == 1, context.vorschau


@when("ich unter den Unterlagen auf „Turnierbericht …“ klicke")
def s(context):
    context.vorschau = unterlagen(context, bericht=True)["vorschau"]
    assert len(context.vorschau) == 1, context.vorschau


@then("zeigt die Vorschau „{liste}“ der Runde „{runde}“")
def s(context, liste, runde):
    d = context.vorschau[0]
    assert (d["liste"], d["runde"], d["druckfehler"]) == (liste, runde, ""), d


@then("zeigt die Vorschau „{liste}“")
def s(context, liste):
    d = context.vorschau[0]
    assert (d["liste"], d["druckfehler"]) == (liste, ""), d


@then("der Ablauf steht weiter bei der Wertung der Zwischenrunde")
def s(context):
    a = ablauf(context)
    assert (a["schritt"], a["runde"]) == (context.ablauf["schritt"], 1), a


@then("„{liste}“ steht nicht unter den Unterlagen")
def s(context, liste):
    assert liste not in context.unterlagen["listen"], context.unterlagen


@then("der Turnierbericht gilt nicht als erstellt")
def s(context):
    assert not ablauf(context).get("berichtErstellt"), ablauf(context)


@when("ich mit „Zurück“ bis in die Qualifikation der Vorrunde gehe")
def s(context):
    for _ in range(4):
        a = context.programm.tu("zurueck", turnier=context.T)
        if a["schritt"] == "Qualifikation":
            return
    raise AssertionError(a)


@then("stehen über den Unterlagen „{namen}“ zur Wahl")
def s(context, namen):
    assert ", ".join(unterlagen(context)["auswahl"]) == namen, context.unterlagen


@when("ich in den Druckeinstellungen {n:d} Zettel je Blatt wähle")
def s(context, n):
    # Gilt je Rechner: für die übrigen Szenarien zurückstellen.
    context.add_cleanup(context.programm.tu, "druckeinstellungen", turnier=context.T, zettelJeBlatt=1)
    context.programm.tu("druckeinstellungen", turnier=context.T, zettelJeBlatt=n)


@then("stehen in der Vorschau {n:d} Zettel je Blatt")
def s(context, n):
    assert context.vorschau[0]["zettelJeBlatt"] == n, context.vorschau[0]["zettelJeBlatt"]

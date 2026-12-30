"""Schritte zu den ESV-Anforderungen des DTV von 2015 (docs/anforderungen-esv-2015.md); die übrigen stehen in dtv.py."""
import re

import esvdaten
from behave import given, then, when

from hilfen import drucke, esv, text, turnier
from steps.dtv import fahrt, lege_an, schliesse_ab, turnierindex


@then("hat das Programm vor dem Turnierstart auf den fehlenden finalen Meldestand hingewiesen")
def s(context):
    assert any("nicht der finale Meldestand" in f for f in context.programm.fragen), context.programm.fragen


@then("hat das Turnier begonnen")
def s(context):
    assert context.antwort["ok"] and turnier(context)["ablauf"]["zustand"] == "laeuft", context.antwort


@given("das Turnier „{name}“ läuft")
def s(context, name):
    context.programm.tu("antworten", vorgabe=True)
    assert context.programm.tu("weiter", turnier=turnierindex(context.programm.stand(), name))["ok"]
    esv(context).stelle(leeren=True)  # danach zählt nur, was der nächste Schritt fragt


# --- Sterne aus der Rangliste ------------------------------------------------------------

def stelle_rangliste(context):
    esv(context).stelle(ersatz={"ranglisten": [context.rangliste]})


@given("ein Ranglistenturnier der ESV mit {n:d} Paaren, in der Rangliste stehen sie in umgekehrter Reihenfolge")
def s(context, n):
    esvdaten.aendere_startliste(context, esvdaten.melde_paare(n, 9001))

    def form(o):
        t = next(t for t in o["turniere"] if t["id"] == 9001)
        t.update(turnierform="RLT", ranglistenId="Hgr-Std", startklasseLiga="S")
    esvdaten.aendere_turniere(context, form)
    liste = [{"id": 79999, "rang": {"rl": 1, "dm": 1}, "personen": [], "punkte": 999, "anzahlTurniere": 5}]
    liste += [{"id": 70100 + n - i, "rang": {"rl": i + 1}, "personen": [], "punkte": 900 - i, "anzahlTurniere": 5} for i in range(1, n + 1)]
    context.rangliste = {"id": "Hgr-Std", "stand": "2026-12-01T00:00:00+01:00", "starter": liste}
    stelle_rangliste(context)
    lege_an(context)


@given("die Startnummern {a:d} und {b:d} teilen sich ihren Platz in der Rangliste")
def s(context, a, b):
    platz = {x["id"]: x["rang"] for x in context.rangliste["starter"]}
    platz[70099 + a]["rl"] = platz[70099 + b]["rl"] = min(platz[70099 + a]["rl"], platz[70099 + b]["rl"])
    stelle_rangliste(context)


@when("ich die Sterne aus der Rangliste übernehme")
def s(context):
    context.T = turnierindex(context.programm.stand(), "Hauptgruppe S Standard")
    context.antwort = context.programm.tu("esvSterne", turnier=context.T)
    assert context.antwort["uebernommen"], context.antwort


@when("ich die Sterne aus der Rangliste übernehmen will")
def s(context):
    context.antwort = context.programm.roh("esvSterne", turnier=0)


def sterne(context):
    return {m["startnummer"]: m["gesetztFuerRunde"] - 1 for m in turnier(context)["meldungen"] if m.get("gesetztFuerRunde", 0) > 1}


@then("haben die Startnummern {a:d} bis {b:d} zwei Sterne und die Startnummern {c:d} bis {d:d} einen Stern")
def s(context, a, b, c, d):
    assert sterne(context) == {**{n: 2 for n in range(a, b + 1)}, **{n: 1 for n in range(c, d + 1)}}, sterne(context)


@then("haben die Startnummern {liste} einen Stern")
def s(context, liste):
    assert sterne(context) == {int(n): 1 for n in re.findall(r"\d+", liste)}, (sterne(context), context.antwort)


@then("der Turnierbericht nennt die Rangliste „{kennung}“ und {n:d} Paare mit einem Stern")
def s(context, kennung, n):
    bericht = text(drucke(context, "Turnierbericht"))
    assert "Rangliste %s vom 01.12.2026" % kennung in bericht and "Paare mit einem Stern: %d" % n in bericht, bericht[:3000]


# --- Aufstieg nur in der ESV ----------------------------------------------------------------

@when("das Turnier läuft und abgeschlossen wird")
def s(context):
    context.buecher = [x["startbuch"] for x in context.programm.stand()["starter"]]
    context.stand_vorher = {x["id"]: x for x in context.programm.stand()["starter"]}
    fahrt(context, context.T).ganz()
    schliesse_ab(context, context.T)


@then("ist das Startbuch der Starter unverändert wie aus der ESV")
def s(context):
    assert context.buecher and all(context.buecher), context.buecher
    assert [x["startbuch"] for x in context.programm.stand()["starter"]] == context.buecher


@then("die ESV wurde nie nach der Aufstiegstabelle gefragt")
def s(context):
    assert not [a for a in esv(context).stand()["anfragen"] if "aufstieg" in a.lower()], esv(context).stand()["anfragen"]


@then("die ESV hat nur das Ergebnis bekommen")
def s(context):
    gesendet = [a for a in context.gesendet["anfragen"] if not a.startswith("GET")]
    assert len(gesendet) == 1 and "/ergebnis/" in gesendet[0], gesendet


@then("nennt die korrigierte Startliste weder Punkte noch „LZ“")
def s(context):
    context.T = turnierindex(context.programm.stand(), "Hauptgruppe D Standard")
    inhalt = text(drucke(context, "Korrigierte Startliste"))
    assert "Muster" in inhalt and "Punkte" not in inhalt and not re.search(r"\bLZ\b", inhalt), inhalt


# --- Nachmeldung zu von Hand angelegten Turnieren ---------------------------------------------

def geh_weiter(context, bestaetigen):
    context.programm.tu("antworten", vorgabe=bestaetigen)
    context.antwort = context.programm.tu("weiter", turnier=0)
    context.gefragt = list(context.programm.fragen)


@when("ich das Turnier beginnen will und die Nachmeldung nicht bestätige")
def s(context):
    assert context.antwort["ok"], context.antwort
    geh_weiter(context, False)


@then("geht das Turnier nicht weiter und die Frage nennt „{name}“")
def s(context, name):
    assert not context.antwort["ok"] and turnier(context)["ablauf"].get("zustand") != "laeuft", context.antwort
    assert any("Nachmeldung" in f and name in f for f in context.gefragt), context.gefragt


@when("ich die Nachmeldung bestätige")
def s(context):
    geh_weiter(context, True)


@then("geht das Turnier weiter")
def s(context):
    assert context.antwort["ok"], context.antwort


@then("der Turnierbericht vermerkt die Nachmeldung ohne Freigabe der ESV und ihre Bestätigung")
def s(context):
    bericht = text(drucke(context, "Turnierbericht"))
    assert "ohne Freigabe der ESV nachgemeldet" in bericht and "nachträglich bestätigt" in bericht, bericht[:3000]


@then("nennt es den Grund „{grund}“")
def s(context, grund):
    assert grund in context.antwort["fehler"], context.antwort

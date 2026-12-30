"""Schritte zu den ESV-Anforderungen des DTV von 2015 (docs/anforderungen-esv-2015.md); die übrigen stehen in dtv.py."""
from behave import given, then

from hilfen import turnier
from steps.dtv import turnierindex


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

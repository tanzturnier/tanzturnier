"""Schritte, die DTV und WDSF teilen."""
import os

from behave import given, step, then, when

import modell
from hilfen import drucke

@when("ich „{liste}“ drucke")
def s(context, liste):
    drucke(context, liste)


@when("ich „{liste}“ der {runde:d}. Runde drucke")
def s(context, liste, runde):
    drucke(context, liste, runde - 1)


@given("eine Vorrunde mit {n:d} Paaren steht zur Wertung an")
def s(context, n):
    context.programm.lade(modell.veranstaltung(n))
    context.fahrt = modell.Fahrt(context.programm)
    context.fahrt.beginne().zur_wertung()


@given("die Runde ist gewertet, {n:d} Paare kommen weiter")
def s(context, n):
    context.fahrt.werte_kreuze(n)
    context.fahrt.naechste_runde(n)


@given("ein gelaufenes Turnier mit {n:d} Paaren")
def s(context, n):
    context.programm.lade(modell.veranstaltung(n))
    context.fahrt = modell.Fahrt(context.programm).ganz()


@step("ich die Veranstaltung speichere und wieder öffne")
def s(context):
    pfad = os.path.join(context.ordner, "veranstaltung-%d.json" % len(os.listdir(context.ordner)))
    context.programm.tu("speichern", pfad=pfad)
    context.programm.tu("oeffnen", pfad=pfad)


@then("Startnummer {nr:d} ist disqualifiziert")
def s(context, nr):
    z = next(z for z in context.programm.tu("ergebnis", turnier=context.T)["zeilen"] if z["startnummer"] == nr)
    assert z["disqualifiziert"], z


# Alle Turniere der Nachbauten sind am 13.03.2027.
PROGRAMMLIZENZEN = {
    "fehlt": {},
    "hat nur das Modul DTV": {"module": ["dtv"]},
    "hat nur das Modul WDSF": {"module": ["wdsf"]},
    "endet am Tag vor dem Turnier": {"module": ["dtv", "wdsf"], "bis": "2027-03-12"},
    "beginnt am Tag nach dem Turnier": {"module": ["dtv", "wdsf"], "ab": "2027-03-14"},
    "gilt nur am Turniertag": {"module": ["dtv", "wdsf"], "ab": "2027-03-13", "bis": "2027-03-13"},
    "ist gefälscht": {"module": ["dtv", "wdsf"], "fremd": True},
}


@given("die Programmlizenz {wie}")
def s(context, wie):
    context.programm.tu("programmlizenz", **PROGRAMMLIZENZEN[wie])


@then("das Programm verlangt eine Programmlizenz mit dem Modul {modul}")
def s(context, modul):
    hinweise = [f for f in context.programm.fragen if f.startswith("Programmlizenz fehlt")]
    assert len(hinweise) == 1 and "Modul " + modul in hinweise[0] and "13.03.2027" in hinweise[0], context.programm.fragen

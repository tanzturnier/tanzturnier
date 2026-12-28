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

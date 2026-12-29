"""Vertraulicher Bericht für die Chairperson: Wertungsabweichungen in Endrunden mit Plätzen und bei absoluter Wertung."""
import os

from behave import given, then, when

import modell
from hilfen import LISTEN


def lade(context, **mehr):
    context.programm.lade(modell.veranstaltung(8 if not mehr else 6, wdsf=True, **{"richter": 7, **mehr}))
    context.fahrt = modell.Fahrt(context.programm)
    return context.fahrt


def richter_id(kennung):
    return ord(kennung) - 64


@given("ein gelaufenes WDSF-Turnier, in dessen Endrunde Wertungsrichter {wr} Startnummer {nr:d} auf Platz 1 setzt")
def s(context, wr, nr):
    lade(context).ganz()

    def nach_vorn(t, r):
        assert r["art"] == "endrunde", r["art"]
        spalte, zeile = richter_id(wr) - 1, r["startnummern"].index(nr)
        for tanz in r["wertungen"]:
            alt = tanz[zeile][spalte]
            for paar in tanz:
                paar[spalte] += paar[spalte] < alt
            tanz[zeile][spalte] = 1
    context.fahrt.trage_ein(nach_vorn)


@given("ein gelaufenes AJS-Finale, in dem Wertungsrichter {wr} Startnummer {nr:d} überall 1,00 Punkte mehr gibt")
def s(context, wr, nr):
    lade(context, richter=12, turnierform="WDSF WM").beginne().zur_wertung()

    def mehr(t, r):
        modell.ajswerte(t, r)
        for w in r["ajs"]["wertungen"]:
            if w[1] == nr and w[2] == richter_id(wr):
                w[3:] = [x + 100 for x in w[3:]]
    context.fahrt.trage_ein(mehr)
    context.fahrt.weiter()


def uebersicht(context):
    """Je Wertungsrichter: auffällige Paare, größte Differenz, Startnummer, Nation, Paare der eigenen Nation, deren Differenz."""
    ab = 5 if "AJS" in context.blatt["titel"] + context.blatt["liste"] else 3  # AJS: dazu Gruppe und Niveau
    return {z[0]: z[ab:ab + 6] for z in context.blatt["abschnitte"][0]["zeilen"]}


@then("nennt die Übersicht für Wertungsrichter {wr} {n:d} auffälliges Paar: Startnummer {nr:d} aus {nation} mit „{differenz}“")
def s(context, wr, n, nr, nation, differenz):
    z = uebersicht(context)[wr]
    assert z[:4] == [str(n), differenz, str(nr), nation], z


@then("die eigene Nation von Wertungsrichter {wr} steht mit {n:d} Paar und „{differenz}“ da")
def s(context, wr, n, differenz):
    z = uebersicht(context)[wr]
    assert z[4:] == [str(n), differenz], z


@then("bei keinem anderen Wertungsrichter ist ein Paar auffällig")
def s(context):
    zeilen = uebersicht(context)
    assert len(zeilen) > 5 and [k for k, z in zeilen.items() if z[0] != "0"] == ["E"], zeilen


@then("lässt sich „Wertungsabweichungen {art}“ nicht drucken")
def s(context, art):
    a = context.programm.tu("druck", liste=LISTEN["Wertungsabweichungen " + art], turnier=context.T, runde=-1)
    assert a["druckfehler"] and not a["abschnitte"], a


@when("ich die Ergebnisse als HTML ausgebe")
def s(context):
    context.programm.tu("abschliessen", turnier=context.T)
    context.html = os.path.join(context.ordner, "html-abweichungen")
    assert context.programm.tu("html", ordner=context.html)["dateien"]


@then("erwähnt keine Seite eine Wertungsabweichung")
def s(context):
    seiten = [os.path.join(o, d) for o, _, dateien in os.walk(context.html) for d in dateien if d.endswith((".htm", ".html"))]
    assert seiten
    for pfad in seiten:
        with open(pfad, encoding="utf-8", errors="replace") as f:
            assert "abweichung" not in f.read().lower(), pfad

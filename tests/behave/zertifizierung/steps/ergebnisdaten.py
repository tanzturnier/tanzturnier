"""Ergebnisdaten für Grafik und Medien: gelesen wird wie von einer Grafik, nur aus dem Ordner."""
import hashlib
import json
import os
import tempfile

from behave import given, step, then, when

import modell


def lies(ordner):
    """Alle Dokumente über index.json, mit geprüfter Prüfsumme: {Dateiname ohne Endung: Dokument}."""
    with open(os.path.join(ordner, "index.json"), encoding="utf-8") as d:
        verzeichnis = json.load(d)
    dokumente = {}
    for x in verzeichnis["documents"]:
        with open(os.path.join(ordner, x["file"]), "rb") as d:
            roh = d.read()
        assert hashlib.sha256(roh).hexdigest() == x["sha256"], "Prüfsumme von " + x["file"]
        dokumente[x["file"][:-5]] = json.loads(roh)
    return dokumente


def roh(ordner):
    inhalt = {}
    for name in sorted(os.listdir(ordner)):
        with open(os.path.join(ordner, name), "rb") as d:
            inhalt[name] = d.read()
    return inhalt


def geschrieben(context):
    context.programm.tu("ergebnisdatenGeschrieben")


def oeffentlich(context):
    return lies(context.oeffentlich)


def regie(context):
    return lies(context.regie)


def platz_eins(dokument):
    return [z["number"] for z in dokument["results"] if z.get("rank") == 1]


def mit_wertungen(runde):
    return ["marks" in z or "total" in z for z in runde["results"]]


@given("ein Turnier mit {n:d} Paaren, das Ergebnisdaten öffentlich und vorab für die Regie schreibt")
def s(context, n):
    context.daten_ordner = tempfile.mkdtemp(dir=context.ordner)
    context.oeffentlich = os.path.join(context.daten_ordner, "web")
    context.regie = os.path.join(context.daten_ordner, "intern", "regie")
    v = modell.veranstaltung(n)
    v["kennung"] = "behave-" + os.path.basename(context.daten_ordner)
    context.programm.lade(v)
    context.fahrt = modell.Fahrt(context.programm)
    assert context.programm.tu("ergebnisdaten", public=context.oeffentlich, director=context.regie)["angenommen"], context.programm.fragen
    geschrieben(context)
    assert list(oeffentlich(context)) == ["t7.entries"], oeffentlich(context).keys()


@when("die Vorrunde fertig gewertet ist")
def s(context):
    context.fahrt.beginne().zur_wertung()
    context.fahrt.werte_kreuze(6)
    geschrieben(context)


@when("die Endrunde angelegt ist")
def s(context):
    context.fahrt.naechste_runde(6)
    geschrieben(context)


@when("die Endrunde begonnen hat")
def s(context):
    context.execute_steps("Wenn die Vorrunde fertig gewertet ist\nUnd die Endrunde angelegt ist")
    context.fahrt.zur_wertung()

    def erster_platz(t, r):
        modell.plaetze(t, r)
        r["wertungen"] = [[[0] * len(z) for z in tanz] for tanz in r["wertungen"]]
        r["wertungen"][0][0][0] = 1
        r["erfassteZettel"] = []
    context.fahrt.trage_ein(erster_platz)
    geschrieben(context)
    assert oeffentlich(context)["t7.r2.round"]["status"] == "live", oeffentlich(context)["t7.r2.round"]
    context.vorher = roh(context.oeffentlich)


@step("die Endrunde fertig gewertet ist, mit Startnummer {nr:d} vorn")
def s(context, nr):
    andere = [n for n in context.fahrt.runde()["startnummern"] if n != nr]
    context.fahrt.werte_plaetze([nr] + andere)
    context.fahrt.weiter()
    geschrieben(context)


@when("das Turnier abgeschlossen ist")
def s(context):
    context.programm.aendere(lambda v: v["turniere"][context.T]["ablauf"].update(zuschauer=80))
    context.programm.tu("abschliessen", turnier=context.T)
    geschrieben(context)


@when("ich für die Regie einen Ordner im öffentlichen Ordner wähle")
def s(context):
    context.antwort = context.programm.tu("ergebnisdaten", public=context.oeffentlich, director=os.path.join(context.oeffentlich, "regie"))


@when("ich die Regie ausschalte und den Ordner darüber als öffentlichen wähle")
def s(context):
    context.antwort = context.programm.tu("ergebnisdaten", public=os.path.dirname(context.regie), director="")


@then("ist die Vorrunde öffentlich „{status}“ {wie} Wertungen")
def s(context, status, wie):
    r = oeffentlich(context)["t7.r1.round"]
    assert r["status"] == status and "embargo" not in r, r["status"]
    assert set(mit_wertungen(r)) == {wie == "mit"}, r["results"]


@step("die Regie hat die Vorrunde „{status}“ mit Wertungen")
def s(context, status):
    r = regie(context)["t7.r1.round"]
    assert r["status"] == status and r["embargo"] and all(mit_wertungen(r)), r


@step("öffentlich haben nur die {n:d} ausgeschiedenen Paare einen Platz")
def s(context, n):
    zeilen = oeffentlich(context)["t7.ranking"]["results"]
    assert len([z for z in zeilen if "rank" in z]) == n, zeilen
    assert all(("rank" in z) != z.get("competing", False) for z in zeilen), zeilen


@then("hat sich an den öffentlichen Dateien nichts geändert")
def s(context):
    jetzt = roh(context.oeffentlich)
    anders = [n for n in set(jetzt) | set(context.vorher) if jetzt.get(n) != context.vorher.get(n)]
    assert not anders, anders


@step("die Regie sieht Startnummer {nr:d} vorab auf Platz 1")
def s(context, nr):
    r = regie(context)["t7.ranking"]
    assert r["status"] == "unofficial" and r["embargo"] and platz_eins(r) == [nr], r


@then("steht Startnummer {nr:d} öffentlich auf Platz 1")
def s(context, nr):
    r = oeffentlich(context)["t7.ranking"]
    assert r["status"] == "official" and platz_eins(r) == [nr], r


@then("lehnt der Dialog die Ordner ab")
def s(context):
    assert not context.antwort["angenommen"] and any("vorab öffentlich" in f or "nicht ineinander" in f for f in context.programm.fragen), context.programm.fragen


@step("im öffentlichen Ordner liegen keine Vorabdaten")
def s(context):
    geschrieben(context)
    for ordner, _, dateien in os.walk(context.oeffentlich):
        for name in dateien:
            with open(os.path.join(ordner, name), encoding="utf-8") as d:
                assert "embargo" not in d.read(), os.path.join(ordner, name)
